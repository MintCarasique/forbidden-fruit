#!/bin/bash
# Runs the phone's card driver (GalaxySSDHCI.cpp out of the patches, or $1) against QEMU's emulation of a Samsung SD host
# controller. Needs clang-18, lld-18 and qemu-system-arm (WSL). No xnu tree and no phone needed.
source "$(dirname "$0")/lib.sh"
if [ -n "${1:-}" ]; then cp "$1" "$(dirname "$1")/galaxys_fat.h" "$T"; else take "" GalaxySSDHCI.cpp galaxys_fat.h; fi
D=iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform
# the only changes: registers are read and written through the test, which delays the end of a transfer and spoils things
sed -i 's/uint32_t rd32(unsigned o) { .*/uint32_t rd32(unsigned o) { OSSynchronizeIO(); return test_read((uint32_t) (regs + o)); }/' "$T/GalaxySSDHCI.cpp"
sed -i 's/void wr32(unsigned o, uint32_t v) { .*/void wr32(unsigned o, uint32_t v) { test_write((uint32_t) (regs + o), v); OSSynchronizeIO(); }/' "$T/GalaxySSDHCI.cpp"
grep -q test_read "$T/GalaxySSDHCI.cpp"; grep -q test_write "$T/GalaxySSDHCI.cpp"
git -C "$REPO/references/xnu-hd2" show "HEAD:xnu/$D/IOS7LabSDProtocol.h" > "$T/IOS7LabSDProtocol.h"
echo 'static const char ios7labStoragePersonalities[] = "";' > "$T/IOS7LabStoragePersonalities.h"
echo 'static void ios7lab_sd_is_solid_state(IOService *) {}' > "$T/galaxys_solid_state.h"
mkdir -p "$T/arm"; echo 'enum { GALAXYS_FAST_DMA = 64 }; extern "C" int noFirstFlush; static inline int galaxys_fast(unsigned) { return noFirstFlush; }' > "$T/arm/galaxys_fast.h"
for h in IOKit/storage/IOBlockStorageDevice IOKit/IOLib IOKit/IOCatalogue IOKit/IOWorkLoop IOKit/IOTimerEventSource libkern/c++/OSArray \
         libkern/c++/OSUnserialize pexpert/pexpert kern/sched_prim vm/pmap; do mkdir -p "$T/$(dirname $h)"; echo '#include "stub.h"' > "$T/$h.h"; done
clang++-18 --target=armv7a-none-eabi -mcpu=cortex-a9 -mfloat-abi=soft -std=gnu++98 -ffreestanding -fno-exceptions -fno-rtti -O1 -mno-unaligned-access \
  -Wall -Wno-keyword-macro -Wno-misleading-indentation -Wno-overloaded-virtual -DBOARD_CONFIG_S5PV210_GALAXYS=1 -I"$T" -I"$HERE/sd" -c "$HERE/sd/sd-test.cpp" -o "$T/t.o"
ld.lld-18 -Ttext=0x40100000 -e _start "$T/t.o" -o "$T/t.elf"
python3 - "$T/card.img" <<'PY'
import sys, struct, array
def pattern(b): return array.array('I', [((b * 2654435761) ^ (w * 40503) ^ 0x5bd1e995) & 0xffffffff for w in range(128)]).tobytes()
f = open(sys.argv[1], 'wb'); f.truncate(64 << 20)
mbr = bytearray(512); mbr[446:462] = struct.pack('<B3sB3sII', 0, b'', 0xAF, b'', 2048, 60000); 
# a FAT32 partition with the log file in one piece: 1 sector a cluster, FAT 32 sectors behind its start
fat, size, spf = 70000, 40000, 320; mbr[462:478] = struct.pack('<B3sB3sII', 0, b'', 0x0C, b'', fat, size); mbr[510:512] = b'\x55\xaa'; f.write(mbr)
boot = bytearray(512); boot[11:17] = struct.pack('<HBHB', 512, 1, 32, 1); boot[36:40] = struct.pack('<I', spf); boot[44:48] = struct.pack('<I', 2)
boot[82:90] = b'FAT32   '; boot[510:512] = b'\x55\xaa'; f.seek(fat * 512); f.write(boot)
table = [0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF] + list(range(4, 3 + 2048)) + [0x0FFFFFFF, 0x0FFFFFFF]
# pieces.bin, 700 sectors in three pieces, the middle one last on the card
where = list(range(5000, 5300)) + list(range(9000, 9001)) + list(range(6000, 6399)); table += [0] * (9100 - len(table))
for a, b in zip(where, where[1:] + [0x0FFFFFFF]): table[a] = b
f.seek((fat + 32) * 512); f.write(struct.pack('<%dI' % len(table), *table))
for i, c in enumerate(where): f.seek((fat + 32 + spf + c - 2) * 512); f.write(pattern(i))
name = 'galaxys-xnulog.bin'.encode('utf-16le') + b'\0\0'; name += b'\xff' * (52 - len(name)); d = b''
for i in (1, 0): n = name[i * 26:][:26]; d += bytes([i + 1 | (i << 6)]) + n[:10] + b'\x0f\0\0' + n[10:22] + b'\0\0' + n[22:]
d += b'GALAXY~1BIN' + b'\x20' + bytes(8) + struct.pack('<HHHHI', 0, 0, 0, 3, 1 << 20)
# note.txt as Windows writes it: a short name only, with a mark for small letters; in the cluster behind the log
note = b'Some text\r\nand more'; d += b'NOTE    TXT' + b'\x20\x18' + bytes(7) + struct.pack('<HHHHI', 0, 0, 0, 3 + 2048, len(note))
d += b'PIECES  BIN' + b'\x20\x18' + bytes(7) + struct.pack('<HHHHI', 0, 0, 0, 5000, 700 * 512 - 100)
f.seek((fat + 32 + spf + 1 + 2048) * 512); f.write(note.ljust(512, b'\xEE'))
f.seek((fat + 32 + spf) * 512); f.write(d)
f.seek(2048 * 512); f.write(b''.join(pattern(b) for b in range(2048, 2048 + 60000)))
PY
timeout 120 qemu-system-arm -M smdkc210 -display none -serial none -monitor none -semihosting -kernel "$T/t.elf" \
  -drive "file=$T/card.img,if=sd,index=2,format=raw" 2>&1
