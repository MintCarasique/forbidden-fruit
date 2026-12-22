#!/usr/bin/env bash
# Booter for the Galaxy S (M4): GenericBooter + galaxys board + DeviceTree + Image3 (kernel, DT, ramdisk).
# Run in WSL as root after build-kernel.sh hd2 release s5pv210_galaxys (KCONF=DEBUG: the debug kernel).
#   build-booter.sh                 - booter.bin (jumps into XNU) and booter-dry.bin (stops before the jump)
#   RAMDISK=<file> BOOTARGS="..."    - custom ramdisk / XNU command line
# Output: $WORK/booter-galaxys/out/{booter.bin,booter-dry.bin,SHA256SUMS}. On microSD: galaxys/booter.bin.
set -euo pipefail
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; REPO="$(cd "$(dirname "$0")/.." && pwd)"
KERN="$WORK/xnu-hd2/xnu/BUILD/obj/${KCONF:-RELEASE}_ARM_S5PV210_GALAXYS/mach_kernel"
B="$WORK/booter-galaxys"; rm -rf "$B"; mkdir -p "$B/out"
if [ "${RAMDISK:-}" = darwin ]; then RAMDISK="$WORK/src/darwin-on-arm__ramdisk/ramdisk.dmg"; BOOTARGS="${BOOTARGS:-rd=md0 -v debug=0x8 serial=3 -galaxys-kprintf-fb}"; fi
for r in dtc-AppleDeviceTree DeviceTrees GenericBooter; do
  git -C "$WORK/src/darwin-on-arm__$r" archive --format=tar --prefix="$r/" HEAD | tar -xf - -C "$B"
done
python3 "$REPO/booter/apply_galaxys.py" "$B/GenericBooter"
cp -r "$REPO/booter/plat-galaxys" "$B/GenericBooter/arch/arm/plat-galaxys"
cp "$B/GenericBooter/arch/arm/plat-htchd2/consolefont.c" "$B/GenericBooter/arch/arm/plat-galaxys/"
# kernel command line -> header (spaces cannot go through make -D)
if [ -n "${BOOTARGS:-}" ]; then printf '#define GALAXYS_BOOTARGS "%s"\n' "$BOOTARGS"; else echo "/* default command line in init/main.c */"; fi \
  > "$B/GenericBooter/arch/arm/plat-galaxys/bootargs.h"
cp "$REPO/booter/devicetree/galaxys.dtsi" "$B/DeviceTrees/galaxys.dtsi"
cp "$KERN" "$B/mach_kernel"
if [ -n "${RAMDISK:-}" ]; then cp "$RAMDISK" "$B/ramdisk.dmg"; else head -c 4096 /dev/zero > "$B/ramdisk.dmg"; fi
cat > "$B/GenericBooter/.config.in" <<'CFG'
CONFIG_PROC_CORTEX_A8=y
CONFIG_BOARD_SAMSUNG_GALAXYS=y
CONFIG_DT_SUPPORT_APPLE_FDT=y
CFG
docker run --rm -v "$B":/b -w /b \
  -e PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:/opt/Developer/usr/bin \
  galaxys-darwin-toolchain bash -euo pipefail -c '
  make -C dtc-AppleDeviceTree -j"$(nproc)" CC=gcc dtc >/b/dtc.log 2>&1 || { tail -30 /b/dtc.log; exit 1; }
  cd DeviceTrees
  clang -E -P -nostdinc -IInclude -undef -x assembler-with-cpp galaxys.dtsi -o galaxys.p
  /b/dtc-AppleDeviceTree/dtc -O dtb -o /b/galaxys.devicetree galaxys.p
  cd /b/GenericBooter
  image3maker -t krnl -f /b/mach_kernel -o images/Mach.img3 >/dev/null
  image3maker -t dtre -f /b/galaxys.devicetree -o images/DeviceTree.img3 >/dev/null
  image3maker -t rdsk -f /b/ramdisk.dmg -o images/Ramdisk.img3 >/dev/null
  build() {   # $1 = output name, $2 = 1 for dry run
    make ARCH=arm distclean >/dev/null 2>&1 || true
    cp .config.in .config; yes "" | make ARCH=arm oldconfig >/b/kconfig.log 2>&1 || true
    grep -q "^CONFIG_BOARD_SAMSUNG_GALAXYS=y" .config || { echo "board not selected"; cat .config | grep BOARD; exit 1; }
    make ARCH=arm CROSS_COMPILE=arm-none-eabi- GALAXYS_DRY_RUN=$( [ "$2" = 1 ] && echo 1 ) >/b/booter-$1.log 2>&1 || { tail -40 /b/booter-$1.log; exit 1; }
    cp vmlinux.raw /b/out/$1.bin
    arm-none-eabi-nm vmlinux | grep -E " (_start|start|corestart_main|galaxys_caches_off)$" | head -4
  }
  build booter 0
  build booter-dry 1
'
for f in booter booter-dry; do
  sz=$(stat -c %s "$B/out/$f.bin")
  [ "$sz" -le $((0x34000000-0x30800000)) ] || { echo "$f.bin = $sz bytes > 56 MiB: would overlap the framebuffer/heap in bank0"; exit 1; }
done
( cd "$B/out"; sha256sum booter.bin booter-dry.bin > SHA256SUMS; ls -la; cat SHA256SUMS )
