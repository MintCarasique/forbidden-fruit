#!/bin/bash
# Booter for iOS 6 on microSD (root on disk0s2). Output is laid out like the card:
# copy local/flash/sdcard-ios6/card/galaxys/booter.bin to galaxys/booter.bin on the card as is.
set -e
R=$(cd "$(dirname "$0")/.." && pwd)
cd "$R"
BOOTARGS="rd=disk0s2 galaxys_sd_rw=1 -v debug=0x8 serial=3 ios7lab_vmabi=1 galaxys_ios6=1 -galaxys-kprintf-fb${GALAXYS_EXTRA_BOOTARGS:+ $GALAXYS_EXTRA_BOOTARGS}" \
  bash tools/build-booter.sh 2>&1 | tail -2
D="$R/local/flash/sdcard-ios6"
mkdir -p "$D/card/galaxys"
cp /root/galaxys-work/booter-galaxys/out/booter.bin "$D/card/galaxys/booter.bin"
rm -f "$D/booter-sdroot.bin"
cd "$D" && sha256sum galaxys-sd-ios6.img card/galaxys/booter.bin booter-ramdisk.bin > SHA256SUMS && cat SHA256SUMS
