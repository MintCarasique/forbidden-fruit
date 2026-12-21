#!/usr/bin/env bash
# M6: microSD image for the Galaxy S: iOS 6.1.3 with the root on the card (D-014).
#   MBR: p1 FAT32 256 MiB (U-Boot reads galaxys/booter.bin from mmc 0:1),
#        p2 HFS+ rootfs (as is, except /private/etc/fstab: disk0s1→disk0s2, disk0s2→disk0s3),
#        p3 HFS+ /private/var (var.hfs from make-labroot.sh; backboardd preferences get
#           BKNoWatchdogs = true (D-027: without a GPU, apps do not fit in the launch watchdog;
#           GALAXYS_BK_WATCHDOG=1 leaves var.hfs as is); also BKDataMigratorLastSystemVersion =
#           the rootfs build, so backboardd treats the first-boot migration as done (D-028: DataMigrator
#           hangs waiting for accountsd; GALAXYS_RUN_MIGRATION=1 omits this key).
#        Setup Assistant is skipped (D-036): p2 /Applications/Setup.app is renamed to Setup.app.off and p3 gets
#           com.apple.purplebuddy SetupDone/SetupVersion 3/SetupFinishedAllSteps; GALAXYS_KEEP_SETUP=1 keeps Setup.
#   make-sdcard.sh <booter.bin> [booter-ramdisk.bin] [out.img]
# Apple data stays in $WORK and in out.img (which must live in local/, outside git).
set -euo pipefail
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; SRC="$WORK/apple/10B329-n90"; LAB="$WORK/apple/labroot"
BOOTER="${1:?booter.bin}"; BOOTER_RD="${2:-}"; OUT="${3:-$WORK/sdcard/galaxys-sd-ios6.img}"
T="$WORK/sdcard"; mkdir -p "$T" "$(dirname "$OUT")"
[ -f "$LAB/var.hfs" ] || { echo "no $LAB/var.hfs: run tools/make-labroot.sh first" >&2; exit 1; }

# 1. rootfs with the edited fstab. The file in the rootfs is compressed (decmpfs), so it is replaced whole via hfsplus.
cp "$SRC/rootfs.hfs" "$T/rootfs.hfs"
printf '/dev/disk0s2 / hfs ro 0 1\n/dev/disk0s3 /private/var hfs rw,nosuid,nodev 0 2\n' > "$T/fstab"
docker run --rm -v "$T":/t galaxys-ipsw-tools bash -euo pipefail -c "
  hfsplus /t/rootfs.hfs cat /private/etc/fstab | grep -q '^/dev/disk0s1 / hfs'
  hdutil /t/rootfs.hfs grow $(( $(stat -c %s "$SRC/rootfs.hfs") + 32*1024*1024 )) >/dev/null   # the volume has no free space
  hfsplus /t/rootfs.hfs rm /private/etc/fstab
  hfsplus /t/rootfs.hfs add /t/fstab /private/etc/fstab
  hfsplus /t/rootfs.hfs chmod 644 /private/etc/fstab
  hfsplus /t/rootfs.hfs ls /private/etc | grep fstab
  if [ '${GALAXYS_KEEP_SETUP:-0}' != 1 ]; then   # D-036: without Setup.app SpringBoard has no setup application
    hfsplus /t/rootfs.hfs mv /Applications/Setup.app /Applications/Setup.app.off
    hfsplus /t/rootfs.hfs ls /Applications | grep Setup
  fi
  # xpwn mv leaves the parent folder valence one too high (fsck: Invalid directory item count): fsck repairs it;
  # the first pass leaves "Volume header needs minor repair", the second one finishes
  if [ '${GALAXYS_KEEP_SETUP:-0}' != 1 ]; then
    fsck.hfsplus -fy /t/rootfs.hfs | tail -1; fsck.hfsplus -fy /t/rootfs.hfs | tail -1
  fi
  # hdutil grow does not write the alternate volume header (alternate VHB = size-1024): copy the primary (offset 1024)
  python3 -c \"import sys; f=open('/t/rootfs.hfs','r+b'); f.seek(1024); h=f.read(512); f.seek(0,2); f.seek(f.tell()-1024); f.write(h)\"
  fsck.hfsplus -fn /t/rootfs.hfs | tail -1 | grep 'appears to be OK'"

# 1b. /private/var: a copy of var.hfs; BKNoWatchdogs in com.apple.backboardd (CFPreferences of user mobile).
cp "$LAB/var.hfs" "$T/var.hfs"
if [ "${GALAXYS_BK_WATCHDOG:-0}" != 1 ]; then
docker run --rm -v "$T":/t galaxys-ipsw-tools bash -euo pipefail -c "
  P=/mobile/Library/Preferences/com.apple.backboardd.plist
  hfsplus /t/var.hfs extract \$P /t/bk.plist 2>/dev/null || rm -f /t/bk.plist
  hfsplus /t/rootfs.hfs extract /System/Library/CoreServices/SystemVersion.plist /t/sv.plist
  python3 -c \"import plistlib, os
p = plistlib.load(open('/t/bk.plist', 'rb')) if os.path.exists('/t/bk.plist') and os.path.getsize('/t/bk.plist') else {}
p['BKNoWatchdogs'] = True
if '${GALAXYS_RUN_MIGRATION:-0}' != '1':
    p['BKDataMigratorLastSystemVersion'] = plistlib.load(open('/t/sv.plist', 'rb'))['ProductBuildVersion']
plistlib.dump(p, open('/t/bk.plist', 'wb'), fmt=plistlib.FMT_BINARY); print('backboardd prefs:', p)\"
  hfsplus /t/var.hfs rm \$P 2>/dev/null || true
  hfsplus /t/var.hfs add /t/bk.plist \$P
  hfsplus /t/var.hfs chmod 644 \$P
  hfsplus /t/var.hfs chown 501 501 \$P 2>/dev/null || true
  hfsplus /t/var.hfs ls /mobile/Library/Preferences | grep backboardd
  rm -f /t/bk.plist /t/sv.plist
  if [ '${GALAXYS_KEEP_SETUP:-0}' != 1 ]; then   # D-036: Setup Assistant done (keys and version as Setup 10B329 writes them)
    B=/mobile/Library/Preferences/com.apple.purplebuddy.plist
    python3 -c \"import plistlib
plistlib.dump({'SetupDone': True, 'SetupVersion': 3, 'SetupFinishedAllSteps': True}, open('/t/pb.plist', 'wb'), fmt=plistlib.FMT_BINARY)\"
    hfsplus /t/var.hfs rm \$B 2>/dev/null || true
    hfsplus /t/var.hfs add /t/pb.plist \$B
    hfsplus /t/var.hfs chmod 600 \$B
    hfsplus /t/var.hfs chown 501 501 \$B 2>/dev/null || true
    hfsplus /t/var.hfs ls /mobile/Library/Preferences | grep purplebuddy
    rm -f /t/pb.plist
  fi
  fsck.hfsplus -fn /t/var.hfs | tail -1 | grep 'appears to be OK'"
fi

# 2. FAT32 with the booter
P1=2048; P1LEN=$((256*2048))
rm -f "$T/fat.img"; truncate -s $((P1LEN*512)) "$T/fat.img"
cp "$BOOTER" "$T/booter.bin"; [ -n "$BOOTER_RD" ] && cp "$BOOTER_RD" "$T/booter-ramdisk.bin"
docker run --rm -v "$T":/t galaxys-ipsw-tools bash -euo pipefail -c "
  mkfs.vfat -F 32 -n GALAXYS /t/fat.img >/dev/null
  mmd -i /t/fat.img ::/galaxys
  mcopy -i /t/fat.img /t/booter.bin ::/galaxys/booter.bin
  [ -f /t/booter-ramdisk.bin ] && mcopy -i /t/fat.img /t/booter-ramdisk.bin ::/galaxys/booter-ramdisk.bin || true
  # D-030: the kernel live log writes only into an existing 1 MiB galaxys-xnulog.bin in the FAT root
  head -c 1048576 /dev/zero > /t/galaxys-xnulog.bin && mcopy -i /t/fat.img /t/galaxys-xnulog.bin ::/galaxys-xnulog.bin && rm -f /t/galaxys-xnulog.bin
  mdir -i /t/fat.img :: | grep -i xnulog
  hfsplus /t/rootfs.hfs cat /private/etc/fstab
  mdir -i /t/fat.img ::/galaxys"

# 3. assemble the image
al() { echo $(( ( ($1 + 2047) / 2048 ) * 2048 )); }
ROOT=$(( $(stat -c %s "$T/rootfs.hfs") / 512 )); VAR=$(( $(stat -c %s "$T/var.hfs") / 512 ))
P2=$(al $((P1+P1LEN))); P3=$(al $((P2+ROOT))); TOTAL=$((P3+VAR))
rm -f "$OUT"; truncate -s $((TOTAL*512)) "$OUT"
printf 'label: dos\nstart=%d, size=%d, type=c\nstart=%d, size=%d, type=af\nstart=%d, size=%d, type=af\n' \
  $P1 $P1LEN $P2 $ROOT $P3 $VAR | sfdisk -q "$OUT"
dd if="$T/fat.img"     of="$OUT" bs=4M seek=$((P1*512)) oflag=seek_bytes conv=notrunc status=none
dd if="$T/rootfs.hfs"  of="$OUT" bs=4M seek=$((P2*512)) oflag=seek_bytes conv=notrunc status=none
dd if="$T/var.hfs"     of="$OUT" bs=4M seek=$((P3*512)) oflag=seek_bytes conv=notrunc status=none
sfdisk -l "$OUT"
sha256sum "$OUT"
