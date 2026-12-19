#!/usr/bin/env bash
# M6: образ microSD для Galaxy S — iOS 6.1.3 с корнем на карте (D-014).
#   MBR: p1 FAT32 256 МиБ (U-Boot читает galaxys/booter.bin с mmc 0:1),
#        p2 HFS+ rootfs (как есть, кроме /private/etc/fstab: disk0s1→disk0s2, disk0s2→disk0s3),
#        p3 HFS+ /private/var (var.hfs из make-labroot.sh).
#   make-sdcard.sh <booter.bin> [booter-ramdisk.bin] [out.img]
# Apple-данные остаются в $WORK и в out.img (он должен лежать в local/, вне git).
set -euo pipefail
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; SRC="$WORK/apple/10B329-n90"; LAB="$WORK/apple/labroot"
BOOTER="${1:?booter.bin}"; BOOTER_RD="${2:-}"; OUT="${3:-$WORK/sdcard/galaxys-sd-ios6.img}"
T="$WORK/sdcard"; mkdir -p "$T" "$(dirname "$OUT")"
[ -f "$LAB/var.hfs" ] || { echo "нет $LAB/var.hfs: сначала tools/make-labroot.sh" >&2; exit 1; }

# 1. rootfs с правленым fstab. Файл в rootfs сжат (decmpfs), поэтому заменяется целиком через hfsplus.
cp "$SRC/rootfs.hfs" "$T/rootfs.hfs"
printf '/dev/disk0s2 / hfs ro 0 1\n/dev/disk0s3 /private/var hfs rw,nosuid,nodev 0 2\n' > "$T/fstab"
docker run --rm -v "$T":/t galaxys-ipsw-tools bash -euo pipefail -c "
  hfsplus /t/rootfs.hfs cat /private/etc/fstab | grep -q '^/dev/disk0s1 / hfs'
  hdutil /t/rootfs.hfs grow $(( $(stat -c %s "$SRC/rootfs.hfs") + 32*1024*1024 )) >/dev/null   # том без свободного места
  hfsplus /t/rootfs.hfs rm /private/etc/fstab
  hfsplus /t/rootfs.hfs add /t/fstab /private/etc/fstab
  hfsplus /t/rootfs.hfs chmod 644 /private/etc/fstab
  hfsplus /t/rootfs.hfs ls /private/etc | grep fstab
  # hdutil grow не пишет запасной заголовок тома (alternate VHB = size-1024): копируем основной (offset 1024)
  python3 -c \"import sys; f=open('/t/rootfs.hfs','r+b'); f.seek(1024); h=f.read(512); f.seek(0,2); f.seek(f.tell()-1024); f.write(h)\"
  fsck.hfsplus -fn /t/rootfs.hfs | tail -1 | grep 'appears to be OK'"

# 2. FAT32 с booter'ом
P1=2048; P1LEN=$((256*2048))
rm -f "$T/fat.img"; truncate -s $((P1LEN*512)) "$T/fat.img"
cp "$BOOTER" "$T/booter.bin"; [ -n "$BOOTER_RD" ] && cp "$BOOTER_RD" "$T/booter-ramdisk.bin"
docker run --rm -v "$T":/t galaxys-ipsw-tools bash -euo pipefail -c "
  mkfs.vfat -F 32 -n GALAXYS /t/fat.img >/dev/null
  mmd -i /t/fat.img ::/galaxys
  mcopy -i /t/fat.img /t/booter.bin ::/galaxys/booter.bin
  [ -f /t/booter-ramdisk.bin ] && mcopy -i /t/fat.img /t/booter-ramdisk.bin ::/galaxys/booter-ramdisk.bin || true
  hfsplus /t/rootfs.hfs cat /private/etc/fstab
  mdir -i /t/fat.img ::/galaxys"

# 3. сборка образа
al() { echo $(( ( ($1 + 2047) / 2048 ) * 2048 )); }
ROOT=$(( $(stat -c %s "$T/rootfs.hfs") / 512 )); VAR=$(( $(stat -c %s "$LAB/var.hfs") / 512 ))
P2=$(al $((P1+P1LEN))); P3=$(al $((P2+ROOT))); TOTAL=$((P3+VAR))
rm -f "$OUT"; truncate -s $((TOTAL*512)) "$OUT"
printf 'label: dos\nstart=%d, size=%d, type=c\nstart=%d, size=%d, type=af\nstart=%d, size=%d, type=af\n' \
  $P1 $P1LEN $P2 $ROOT $P3 $VAR | sfdisk -q "$OUT"
dd if="$T/fat.img"     of="$OUT" bs=4M seek=$((P1*512)) oflag=seek_bytes conv=notrunc status=none
dd if="$T/rootfs.hfs"  of="$OUT" bs=4M seek=$((P2*512)) oflag=seek_bytes conv=notrunc status=none
dd if="$LAB/var.hfs"   of="$OUT" bs=4M seek=$((P3*512)) oflag=seek_bytes conv=notrunc status=none
sfdisk -l "$OUT"
sha256sum "$OUT"
