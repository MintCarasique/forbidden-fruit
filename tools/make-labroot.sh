#!/usr/bin/env bash
# M3.3: SD-образ для QEMU realview (PL181) из rootfs iOS 6.1.3, раскладка как у iPhone:
#   MBR: disk0s1 = rootfs (HFS+, ro, как есть), disk0s2 = /private/var (новый HFS+, rw).
# Это совпадает со стоковым /etc/fstab (disk0s1 / ro, disk0s2 /private/var rw) — rootfs не правим.
# Размер образа — степень двойки (требование QEMU к SD). Apple-данные остаются в $WORK (вне git).
#   make-labroot.sh [size_mib=2048]
set -euo pipefail
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; SRC="$WORK/apple/10B329-n90"; OUT="$WORK/apple/labroot"
SIZE_MIB="${1:-2048}"
mkdir -p "$OUT"
ROOT_BYTES=$(stat -c %s "$SRC/rootfs.hfs"); ROOT_SECT=$((ROOT_BYTES/512))
P1=2048; P2=$(( ( (P1+ROOT_SECT+2047)/2048 )*2048 )); TOTAL=$((SIZE_MIB*2048)); P2LEN=$((TOTAL-P2))
echo "rootfs $ROOT_SECT sect; p1 @$P1, p2 @$P2 len $P2LEN"
docker run --rm -v "$SRC":/src -v "$OUT":/o -v "$(cd "$(dirname "$0")/.." && pwd)":/repo:ro -w /o galaxys-ipsw-tools bash -euo pipefail -c "
  rm -f var.tar var.hfs
  python3 /repo/tools/hfs_tree_tar.py /src/rootfs.hfs /private/var var.tar
  truncate -s $((P2LEN*512)) var.hfs
  mkfs.hfsplus -v Data var.hfs >/dev/null
  hdutil var.hfs untar var.tar >/dev/null
  hfsplus var.hfs ls / | head -30
"
IMG="$OUT/sd-ios6.img"; rm -f "$IMG"; truncate -s $((TOTAL*512)) "$IMG"
printf 'label: dos\nstart=%d, size=%d, type=af\nstart=%d, size=%d, type=af\n' $P1 $ROOT_SECT $P2 $P2LEN | sfdisk -q "$IMG"
dd if="$SRC/rootfs.hfs" of="$IMG" bs=1M seek=$((P1*512)) oflag=seek_bytes conv=notrunc status=none
dd if="$OUT/var.hfs" of="$IMG" bs=1M seek=$((P2*512)) oflag=seek_bytes conv=notrunc status=none
sfdisk -l "$IMG"; ls -la "$IMG"
