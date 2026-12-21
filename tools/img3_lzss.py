#!/usr/bin/env python3
"""Extract DATA from an img3 (already decrypted with xpwntool -decrypt) and decompress complzss.
   img3_lzss.py in.img3 out.bin"""
import struct, sys

def img3_data(b):
    magic, full, data_size, sig_off, ident = struct.unpack_from('<4sIII4s', b, 0)
    assert magic == b'3gmI', magic
    off = 20
    while off < full:
        tag, tsize, tdsize = struct.unpack_from('<4sII', b, off)
        if tag[::-1] == b'DATA':
            return b[off + 12: off + 12 + tdsize]
        off += tsize
    raise SystemExit('no DATA tag')

def lzss(src, out_len):
    N, F, TH = 4096, 18, 2
    text = bytearray(b' ' * (N + F - 1)); r = N - F
    out = bytearray(); i = 0; flags = 0
    while i < len(src) and len(out) < out_len:
        flags >>= 1
        if not flags & 0x100:
            flags = src[i] | 0xff00; i += 1
        if flags & 1:
            c = src[i]; i += 1; out.append(c); text[r] = c; r = (r + 1) & (N - 1)
        else:
            if i + 1 >= len(src): break
            a, b = src[i], src[i + 1]; i += 2
            pos = a | ((b & 0xf0) << 4); ln = (b & 0x0f) + TH
            for k in range(ln + 1):
                c = text[(pos + k) & (N - 1)]; out.append(c); text[r] = c; r = (r + 1) & (N - 1)
    return bytes(out)

b = open(sys.argv[1], 'rb').read()
d = img3_data(b)
assert d[:8] == b'complzss', d[:16]
adler, ulen, clen = struct.unpack_from('>III', d, 8)
raw = lzss(d[0x180:0x180 + clen], ulen)
import zlib
if len(raw) < ulen:   # happens: the stream ends before the declared size; pad the tail with zeros
    print(f'note: stream short by {ulen - len(raw)} bytes, zero-padding')
    raw = raw + bytes(ulen - len(raw))
ok = zlib.adler32(raw) & 0xffffffff
print(f'adler32 header {adler:08x} computed {ok:08x} {"OK" if ok == adler else "MISMATCH"}')
open(sys.argv[2], 'wb').write(raw)
print(f'complzss: compressed {clen}, uncompressed {ulen}, magic {raw[:4].hex()}')
