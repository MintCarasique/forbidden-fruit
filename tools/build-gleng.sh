#!/usr/bin/env bash
# build-gleng.sh OUT: build our GL plugin for iOS (D-043) as an armv7 Mach-O dylib. Run in WSL as root.
# Needs clang (host) and the ld64 of the galaxys-darwin-toolchain image; no Apple SDK: libSystem is linked through a stub
# made from userland/gleng/libsystem.syms.
set -euo pipefail
OUT="${1:?output file}"; REPO="$(cd "$(dirname "$0")/.." && pwd)"; SRC="$REPO/userland/gleng"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
CC="clang --target=armv7-apple-ios6.0 -mcpu=cortex-a8 -mfpu=neon -mthumb -O2 -Wall -Wno-incompatible-library-redeclaration -ffreestanding -fno-stack-protector -fvisibility=hidden"
$CC -c -o "$T/gleng.o" "$SRC/gleng.c"
{ echo ".text"; grep -v '^#' "$SRC/libsystem.syms" | tr -d '\r' | while read -r s; do echo ".globl $s"; echo "$s: bx lr"; done; } > "$T/stub.s"
$CC -c -o "$T/stub.o" "$T/stub.s"
docker run --rm -v "$T":/t --entrypoint bash galaxys-darwin-toolchain -c '
  LD="/opt/Developer/Toolchains/DarwinARM.toolchain/usr/bin/ld -arch armv7 -dylib -ios_version_min 6.0 -segalign 0x1000"
  $LD -o /t/libSystem.B.dylib -install_name /usr/lib/libSystem.B.dylib -compatibility_version 1 -current_version 1 /t/stub.o &&
  $LD -o /t/GLENGINE -install_name /private/var/GLENGINE /t/gleng.o /t/libSystem.B.dylib' 2>&1 | { grep -v "^ld: warning: \(directory not found\|ARM function\)" || true; }
cp "$T/GLENGINE" "$OUT"
echo "build-gleng: $(stat -c %s "$OUT") bytes, sha256 $(sha256sum "$OUT" | cut -d' ' -f1)"
