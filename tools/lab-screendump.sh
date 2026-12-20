#!/usr/bin/env bash
# Снимок экрана QEMU-лаборатории (PL111) через монитор: lab-screendump.sh <unix-сокет MON> <out.png|ppm>
# Запускать в WSL рядом с run-lab-qemu.sh, запущенным с MON=<сокет>.
set -eu
SOCK="$1"; OUT="$2"; PPM="${OUT%.*}.ppm"
python3 - "$SOCK" "$PPM" <<'P'
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); time.sleep(0.3); s.recv(65536)
s.sendall(('screendump %s\n' % sys.argv[2]).encode()); time.sleep(1.5); s.close()
P
case "$OUT" in *.png) python3 - "$PPM" "$OUT" <<'P'
import sys, zlib, struct
d = open(sys.argv[1], 'rb').read()
parts = d.split(b'\n', 3); w, h = map(int, parts[1].split()); px = parts[3]
raw = b''.join(b'\0' + px[y*w*3:(y+1)*w*3] for y in range(h))
def chunk(t, b): return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b) & 0xffffffff)
open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))
P
  rm -f "$PPM";; esac
echo "$OUT"
