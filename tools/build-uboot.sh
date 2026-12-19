#!/usr/bin/env bash
# Безопасная сборка U-Boot aries для телефона с разметкой CM7 galaxysmtd (D-011). Запускать в WSL от root.
#   build-uboot.sh            — собрать образ (при необходимости) и u-boot.bin
# Результат: $WORK/uboot/u-boot.bin, SHA256SUMS, config.txt. Прошивает ТОЛЬКО владелец (docs/hw/uboot.md).
set -euo pipefail
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; HERE="$(cd "$(dirname "$0")" && pwd)"
REPO_URL=https://github.com/xc-racer99/u-boot-aries.git
COMMIT=8a1e975fb7a86264471fdf01b18dabb770b314d2   # v2018.09-aries, 2019-10-26
SRC="$WORK/src/u-boot-aries"; OUT="$WORK/uboot"; BLD="$WORK/uboot-build"
[ -d "$SRC/.git" ] || git clone -q --branch v2018.09-aries "$REPO_URL" "$SRC"
git -C "$SRC" cat-file -e "$COMMIT" || git -C "$SRC" fetch -q origin
if ! docker image inspect galaxys-uboot >/dev/null 2>&1; then
  CTX="$WORK/docker-ctx-uboot"; rm -rf "$CTX"; mkdir -p "$CTX"
  cp "$HERE/docker/Dockerfile.uboot" "$CTX/Dockerfile"; docker build -q -t galaxys-uboot "$CTX"
fi
rm -rf "$BLD"; mkdir -p "$BLD" "$OUT"
git -C "$SRC" archive "$COMMIT" | tar -x -C "$BLD"
for p in "$HERE"/uboot/patches/*.patch; do echo "apply $(basename "$p")"; patch -d "$BLD" -p1 --batch < "$p"; done
cp "$HERE/uboot/galaxys-xnu.config" "$BLD/galaxys-xnu.config"
docker run --rm -v "$BLD":/src galaxys-uboot bash -c '
  set -e; export ARCH=arm CROSS_COMPILE=arm-linux-gnueabi-
  make -s s5p_aries_defconfig
  scripts/kconfig/merge_config.sh -m .config galaxys-xnu.config >/dev/null
  make -s olddefconfig
  make -s -j"$(nproc)" u-boot.bin 2>&1 | grep -v "^$" | tail -20'
# Проверка безопасности: ни одной команды записи во флеш, окружение не в OneNAND.
fail=0
for bad in CONFIG_CMD_ONENAND CONFIG_ENV_IS_IN_ONENAND CONFIG_CMD_UBI CONFIG_USB_FUNCTION_FASTBOOT \
           CONFIG_FASTBOOT_FLASH CONFIG_CMD_DFU CONFIG_CMD_THOR_DOWNLOAD CONFIG_CMD_GPT CONFIG_CMD_EXT4_WRITE; do
  if grep -q "^$bad=y" "$BLD/.config"; then echo "UNSAFE: $bad=y"; fail=1; fi
done
grep -q '^CONFIG_ENV_IS_NOWHERE=y' "$BLD/.config" || { echo "UNSAFE: env not nowhere"; fail=1; }
if strings "$BLD/u-boot.bin" | grep -q -E 'Fastboot=|UBI Boot=|Update SPL|Update u-boot'; then echo "UNSAFE: stock menu entries"; fail=1; fi
[ "$fail" = 0 ] || { echo "SAFETY CHECK FAILED — do not flash"; exit 1; }
SIZE=$(stat -c %s "$BLD/u-boot.bin")
[ "$SIZE" -le $((0x780000)) ] || { echo "u-boot.bin too big for KERNEL slot"; exit 1; }
cp "$BLD/u-boot.bin" "$OUT/u-boot.bin"; cp "$BLD/.config" "$OUT/config.txt"
( cd "$OUT"; sha256sum u-boot.bin > SHA256SUMS )
echo "OK $OUT/u-boot.bin ($SIZE bytes, limit KERNEL 0x780000)"; cat "$OUT/SHA256SUMS"
