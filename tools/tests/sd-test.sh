#!/bin/bash
# Runs the phone's card driver (GalaxySSDHCI.cpp out of the patches, or $1) against QEMU's emulation of a Samsung SD host
# controller. Needs clang-18, lld-18 and qemu-system-arm (WSL). No xnu tree and no phone needed.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; REPO="$HERE/../.."; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
D=iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform
if [ -n "${1:-}" ]; then cp "$1" "$T/GalaxySSDHCI.cpp"; else
  mkdir "$T/x"; (cd "$T/x"; git init -q .; git apply --include="$D/GalaxySSDHCI.cpp" "$REPO"/patches/xnu/0006-*.patch
  for p in "$REPO"/patches/xnu/00{07,08,09,1?}-*.patch; do git apply --allow-empty --include="$D/GalaxySSDHCI.cpp" "$p"; done); cp "$T/x/$D/GalaxySSDHCI.cpp" "$T/"; fi
# the one change: registers are read through the test, which delays the end of a transfer
sed -i 's/uint32_t rd32(unsigned o) { .*/uint32_t rd32(unsigned o) { OSSynchronizeIO(); return test_read((uint32_t) (regs + o)); }/' "$T/GalaxySSDHCI.cpp"
grep -q test_read "$T/GalaxySSDHCI.cpp"
git -C "$REPO/references/xnu-hd2" show "HEAD:xnu/$D/IOS7LabSDProtocol.h" > "$T/IOS7LabSDProtocol.h"
echo 'static const char ios7labStoragePersonalities[] = "";' > "$T/IOS7LabStoragePersonalities.h"
echo 'static void ios7lab_sd_is_solid_state(IOService *) {}' > "$T/galaxys_solid_state.h"
for h in IOKit/storage/IOBlockStorageDevice IOKit/IOLib IOKit/IOCatalogue IOKit/IOWorkLoop IOKit/IOTimerEventSource libkern/c++/OSArray \
         libkern/c++/OSUnserialize pexpert/pexpert kern/sched_prim vm/pmap; do mkdir -p "$T/$(dirname $h)"; echo '#include "stub.h"' > "$T/$h.h"; done
clang++-18 --target=armv7a-none-eabi -mcpu=cortex-a9 -mfloat-abi=soft -std=gnu++98 -ffreestanding -fno-exceptions -fno-rtti -O1 -mno-unaligned-access \
  -Wall -Wno-keyword-macro -Wno-misleading-indentation -Wno-overloaded-virtual -DBOARD_CONFIG_S5PV210_GALAXYS=1 -I"$T" -I"$HERE/sd" -c "$HERE/sd/sd-test.cpp" -o "$T/t.o"
ld.lld-18 -Ttext=0x40100000 -e _start "$T/t.o" -o "$T/t.elf"
python3 - "$T/card.img" <<'PY'
import sys, struct, array
def pattern(b): return array.array('I', [((b * 2654435761) ^ (w * 40503) ^ 0x5bd1e995) & 0xffffffff for w in range(128)]).tobytes()
f = open(sys.argv[1], 'wb'); f.truncate(64 << 20)
mbr = bytearray(512); mbr[446:462] = struct.pack('<B3sB3sII', 0, b'', 0xAF, b'', 2048, 60000); mbr[510:512] = b'\x55\xaa'; f.write(mbr)
f.seek(2048 * 512); f.write(b''.join(pattern(b) for b in range(2048, 2048 + 60000)))
PY
timeout 120 qemu-system-arm -M smdkc210 -display none -serial none -monitor none -semihosting -kernel "$T/t.elf" \
  -drive "file=$T/card.img,if=sd,index=2,format=raw" 2>&1
