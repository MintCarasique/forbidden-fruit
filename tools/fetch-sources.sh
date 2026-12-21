#!/usr/bin/env bash
# Clones external repositories (darwin-on-arm etc.) into the WSL work dir and records versions.
set -u
WORK="${GALAXYS_WORK:-/root/galaxys-work}"
mkdir -p "$WORK/src"; cd "$WORK/src"
export GIT_TERMINAL_PROMPT=0
repos=(
  darwin-on-arm/darwin-sdk
  darwin-on-arm/image3maker
  darwin-on-arm/dtc-AppleDeviceTree
  darwin-on-arm/DeviceTrees
  darwin-on-arm/ramdisk
  darwin-on-arm/GenericBooter
  darwin-on-arm/xnu
  darwin-on-arm/xnu-deps-linux
  HTC-Leo-Revival-Project/GenericBooter
  xc-racer99/u-boot-aries
  planetbeing/xpwn
  tpoechtrager/cctools-port
)
for r in "${repos[@]}"; do
  d="${r//\//__}"
  if [ -d "$d/.git" ]; then echo "have  $r"; continue; fi
  if git clone -q "https://github.com/$r.git" "$d" 2>/dev/null; then echo "clone $r"; else echo "FAIL  $r"; rm -rf "$d"; fi
done
echo "--- versions"
for d in */; do d="${d%/}"; [ -d "$d/.git" ] || continue
  printf '%-45s %s %s\n' "$d" "$(git -C "$d" rev-parse --short=12 HEAD)" "$(git -C "$d" log -1 --format=%cs)"
done | tee "$WORK/versions.txt"
