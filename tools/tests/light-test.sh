#!/bin/bash
# Runs the light and proximity code (galaxys_light.h and galaxys_i2c.h out of the patches, or from the directory $1) against a model of the chip.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$HERE/../.."; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
F=iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform
if [ -n "${1:-}" ]; then cp "$1"/galaxys_light.h "$1"/galaxys_i2c.h "$T/"
else (cd "$T"; git init -q .; for p in "$REPO"/patches/xnu/*.patch; do git apply --include="$F/galaxys_light.h" --include="$F/galaxys_i2c.h" "$p" 2>/dev/null || true; done; cp "$F"/galaxys_light.h "$F"/galaxys_i2c.h .); fi
clang++-18 -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wno-unused-function -I"$T" "$HERE/light-test.cpp" -o "$T/t"
"$T/t"
