#!/bin/bash
# The answers for wifid (galaxys_air.h out of the patches, or $1), on the host
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$HERE/../.."; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
F=iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/galaxys_air.h
if [ -n "${1:-}" ]; then cp "$1" "$T/"; else (cd "$T"; git init -q .; git apply --include="$F" "$REPO"/patches/xnu/*-network.patch; cp "$F" .); fi
c++ -std=c++11 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -I "$T" -o "$T/air-test" "$HERE/air-test.cpp"
"$T/air-test"
