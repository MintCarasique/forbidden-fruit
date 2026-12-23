#!/bin/bash
# Runs the part of the Wi-Fi driver that talks to the chip (galaxys_wifi_chip.h out of the patches, or $1) against a model of controller and chip.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$HERE/../.."; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
F=iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/galaxys_wifi_chip.h
if [ -n "${1:-}" ]; then cp "$1" "$T/"; else (cd "$T"; git init -q .; git apply --include="$F" "$REPO"/patches/xnu/*-wifi.patch; cp "$F" .); fi
D="$T/drv"; mkdir "$D"
if [ -n "${1:-}" ]; then cp "$(dirname "$1")/GalaxySWiFi.cpp" "$D/" 2>/dev/null || true; else (cd "$T"; git apply --include="${F%/*}/GalaxySWiFi.cpp" "$REPO"/patches/xnu/*-wifi.patch; cp "${F%/*}/GalaxySWiFi.cpp" "$D/"); fi
# GPH2 and GPH3 are the buttons and the card detect of this phone (0133 held Home down for ever)
if [ -f "$D/GalaxySWiFi.cpp" ] && sed 's|/\*.*\*/||' "$D/GalaxySWiFi.cpp" | grep -nE 'GPH[0-9] *=|(pin|level)\(GPH|0xC[46]0'; then echo "wifi-test: the driver touches pins of the buttons"; exit 1; fi
clang++-18 -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wno-misleading-indentation -Wno-unused-function -I"$T" "$HERE/wifi-test.cpp" -o "$T/t"
"$T/t" ${VERBOSE:+-v}
