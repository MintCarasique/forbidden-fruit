#!/usr/bin/env bash
# QEMU lab (M1): RealView DeviceTree + Image3 (kernel, DT, ramdisk) + GenericBooter for realview-pb-a8.
# Run in WSL as root after build-kernel.sh hd2 release armpba8 (KCONF=DEBUG: the debug kernel).
#   build-lab-booter.sh [kernel_tree=hd2] [ramdisk.dmg]
set -euo pipefail
TREE="${1:-hd2}"
WORK="${GALAXYS_WORK:-/root/galaxys-work}"
RAMDISK="${2:-$WORK/src/darwin-on-arm__ramdisk/ramdisk.dmg}"
case "$TREE" in hd2) KERN="$WORK/xnu-hd2/xnu/BUILD/obj/${KCONF:-RELEASE}_ARM_ARMPBA8/mach_kernel" ;;
                doa) KERN="$WORK/xnu-doa/BUILD/obj/${KCONF:-RELEASE}_ARM_ARMPBA8/mach_kernel" ;; esac
LAB="$WORK/lab-$TREE"; rm -rf "$LAB"; mkdir -p "$LAB"
for r in dtc-AppleDeviceTree DeviceTrees GenericBooter; do
  git -C "$WORK/src/darwin-on-arm__$r" archive --format=tar --prefix="$r/" HEAD | tar -xf - -C "$LAB"
done
cp "$KERN" "$LAB/mach_kernel"; cp "$RAMDISK" "$LAB/ramdisk.dmg"
# iOS 6 userland (libMobileGestalt, lockdownd) identifies the device by the DT root: present the
# iPhone 4 (N90AP) the rootfs is built for, as on the phone (booter/devicetree/galaxys.dtsi).
# AppleARMPE matches "AppleARM", which stays. LAB_N90AP=0 keeps the original RealView identity.
if [ "${LAB_N90AP:-1}" = 1 ]; then
  sed -i -e 's|compatible = "arm,realview-pb-a8", "AppleARM";|compatible = "N90AP", "iPhone3,1", "AppleARM", "arm,realview-pb-a8";|' \
         -e 's|model = "ARM RealView Platform Baseboard for Cortex-A8";|model = "iPhone3,1";\n    target-type = "N90";|' \
         "$LAB/DeviceTrees/ARM/RealView-PB-A8/devicetree.dtsi"
  grep -q '"N90AP"' "$LAB/DeviceTrees/ARM/RealView-PB-A8/devicetree.dtsi"
fi
docker run --rm -v "$LAB":/lab -w /lab -e PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:/opt/Developer/usr/bin \
  galaxys-darwin-toolchain bash -euo pipefail -c '
  # cc in the image PATH is the Darwin cross compiler; host tools are built with gcc
  make -C dtc-AppleDeviceTree -j"$(nproc)" CC=gcc dtc >/lab/dtc.log 2>&1 || { tail -30 /lab/dtc.log; exit 1; }
  make -C DeviceTrees RealView.devicetree CPP=clang DTC=/lab/dtc-AppleDeviceTree/dtc
  cd GenericBooter
  image3maker -t krnl -f /lab/mach_kernel -o images/Mach.img3
  image3maker -t dtre -f /lab/DeviceTrees/RealView.devicetree -o images/DeviceTree.img3
  image3maker -t rdsk -f /lab/ramdisk.dmg -o images/Ramdisk.img3
  yes "" | make ARCH=arm oldconfig >/lab/kconfig.log 2>&1 || true
  grep -E "^CONFIG_(PROC|BOARD|DT)_" .config
  make ARCH=arm CROSS_COMPILE=arm-none-eabi- >/lab/booter.log 2>&1 || { tail -40 /lab/booter.log; exit 1; }
  ls -la /lab/GenericBooter | grep -i -E "image|elf|bin" || true
'
echo "lab ready in $LAB"
