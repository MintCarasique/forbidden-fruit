#!/usr/bin/env bash
# Build XNU in the galaxys-darwin-toolchain Docker image. Run in WSL as root.
#   build-kernel.sh <tree> <kernel_config> <machine> [extra make args...]
#   <tree>: hd2 - references/xnu-hd2 (whole repository: xnu/, nokextd/, network-port/) + patches/xnu
#           doa - darwin-on-arm/xnu (reference for checking the toolchain)
#   FRESH=1 - recreate the working copy.  Example: build-kernel.sh hd2 release armpba8
set -euo pipefail
TREE="${1:?tree}"; KCONF="${2:?config}"; MACH="${3:?machine}"; shift 3
WORK="${GALAXYS_WORK:-/root/galaxys-work}"
REPO="$(cd "$(dirname "$0")/.." && pwd)"
case "$TREE" in
  hd2) GITDIR="$REPO/references/xnu-hd2"; KSUB="xnu"; PATCHES="$REPO/patches/xnu" ;;
  doa) GITDIR="$WORK/src/darwin-on-arm__xnu"; KSUB="."; PATCHES="" ;;
  *) echo "unknown tree $TREE"; exit 2 ;;
esac
DST="$WORK/xnu-$TREE"          # root of the working copy
KDIR="$DST/$KSUB"              # kernel tree inside it

if [ ! -d "$DST" ] || [ "${FRESH:-0}" = 1 ]; then
  rm -rf "$DST"; mkdir -p "$DST"
  # git archive: contents as in the repository (no CRLF from the Windows clone), into the native WSL FS
  git -c core.autocrlf=false -C "$GITDIR" archive --format=tar HEAD | tar -xf - -C "$DST"
  echo "source $(git -C "$GITDIR" rev-parse HEAD)" > "$DST/.galaxys-source"
  if [ "$TREE" = hd2 ]; then
    # the xnu-hd2 export lost the exec bits (all files 100644): take them from the darwin-on-arm/xnu reference
    git -C "$WORK/src/darwin-on-arm__xnu" ls-files -s | awk '$1=="100755"{print $4}' \
      | grep -v -E '^osfmk/man/|\.(html|h|cpp)$' \
      | while read -r f; do if [ -f "$KDIR/$f" ]; then chmod +x "$KDIR/$f"; fi; done
  fi
  if [ "$TREE" = hd2 ] && ls "$REPO/patches/root"/*.patch >/dev/null 2>&1; then
    for p in "$REPO/patches/root"/*.patch; do   # patches to files outside xnu/ (nokextd/, network-port/)
      echo "apply root/$(basename "$p")"
      patch -d "$DST" -p1 --forward --batch < "$p"
      echo "root/$(basename "$p")" >> "$DST/.galaxys-source"
    done
  fi
  if [ -n "$PATCHES" ] && ls "$PATCHES"/*.patch >/dev/null 2>&1; then
    for p in "$PATCHES"/*.patch; do
      echo "apply $(basename "$p")"
      patch -d "$KDIR" -p1 --forward --batch < "$p"
      echo "$(basename "$p")" >> "$DST/.galaxys-source"
    done
  fi
fi

SGXDIR="$KDIR/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/sgx"
if [ "$TREE" = hd2 ] && [ -d "$SGXDIR" ] && [ ! -d "$SGXDIR/ddk" ] && [ -d "$REPO/local/sgx/ddk/eurasia_km" ]; then
  bash "$REPO/tools/sgx-prep.sh" "$SGXDIR/ddk"   # D-038: PowerVR DDK sources, never in git
fi
W="$KDIR/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform"
if [ "$TREE" = hd2 ] && [ -f "$W/GalaxySWiFi.cpp" ]; then bash "$REPO/tools/wifi-prep.sh" "$W/galaxys_wifi_fw.h" "$W/galaxys_bt_fw.h"; fi   # D-063: firmware of the Wi-Fi chip, never in git
if [ "$TREE" = hd2 ] && [ -f "$KDIR/bsd/kern/galaxys_gx.c" ]; then   # D-043: our GL plugin is part of the kernel image
  bash "$REPO/tools/build-gleng.sh" "$KDIR/bsd/kern/galaxys_gleng.bin"
  A="$REPO/userland/gleng/galaxys_gx_abi.h"; cmp -s "$A" "$KDIR/bsd/kern/galaxys_gx_abi.h" || cp "$A" "$KDIR/bsd/kern/"
  H="$KDIR/bsd/kern/galaxys_gleng.h"
  { echo "/* sha256 $(sha256sum < "$KDIR/bsd/kern/galaxys_gleng.bin" | cut -d' ' -f1) */"
    echo "#define GALAXYS_GLENG_BIN \"/work/src/$KSUB/bsd/kern/galaxys_gleng.bin\""; } > "$H.new"
  if cmp -s "$H.new" "$H"; then rm "$H.new"; else mv "$H.new" "$H"; fi   # a changed plugin rebuilds galaxys_gx.c
fi
LOG="$WORK/logs/build-$TREE-$KCONF-$MACH.log"; mkdir -p "$WORK/logs"
echo "build $TREE $KCONF $MACH -> $LOG"
set +e
docker run --rm -v "$DST":/work/src -w "/work/src/$KSUB" galaxys-darwin-toolchain \
  bash -c "make TARGET_CONFIGS='$KCONF arm $MACH' NO_DTRACE_SYMS=YES -j\$(nproc) $*" > "$LOG" 2>&1
rc=$?
UMACH="$(echo "$MACH" | tr a-z A-Z)"; UKC="$(echo "$KCONF" | tr a-z A-Z)"
KERN="$KDIR/BUILD/obj/${UKC}_ARM_${UMACH}/mach_kernel"
if [ "$rc" = 0 ] && [ -f "$KERN" ] && ! grep -q -E 'error:|\*\*\* ' "$LOG"; then
  echo "OK $KERN"; file "$KERN"; sha256sum "$KERN"; exit 0
fi
echo "FAILED (make rc=$rc); first errors:"; grep -n -E 'error:|\*\*\* ' "$LOG" | head -15; exit 1
