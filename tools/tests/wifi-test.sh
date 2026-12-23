#!/bin/bash
# Runs the part of the Wi-Fi driver that talks to the chip (galaxys_wifi_chip.h out of the patches, or $1) against a model of controller and chip.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$HERE/../.."; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
F=iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/galaxys_wifi_chip.h
if [ -n "${1:-}" ]; then cp "$1" "$T/"; else (cd "$T"; git init -q .; git apply --include="$F" "$REPO"/patches/xnu/*-wifi.patch; cp "$F" .); fi
clang++-18 -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wno-misleading-indentation -Wno-unused-function -I"$T" "$HERE/wifi-test.cpp" -o "$T/t"
"$T/t" ${VERBOSE:+-v}
