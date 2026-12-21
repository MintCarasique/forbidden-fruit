# kc-kext-extract.py KERNELCACHE [regex]: list prelinked kexts (id, load addr, size); extract matching ones to ./kext-<name>
import re, sys, struct
d = open(sys.argv[1], 'rb').read()
i = d.find(b'<dict><key>_PrelinkInfoDictionary</key>')
x = d[i:d.find(b'</plist>', i) if d.find(b'</plist>', i) > 0 else len(d)].decode('latin1')
ids = {}
for m in re.finditer(r'<integer ID="(\d+)" size="\d+">(0x[0-9a-f]+)</integer>', x): ids[m.group(1)] = int(m.group(2), 16)
def val(chunk, key):
    m = re.search(r'<key>%s</key>(?:<integer(?: ID="\d+")? size="\d+">(0x[0-9a-f]+)</integer>|<integer IDREF="(\d+)"/>)' % key, chunk)
    if not m: return None
    return int(m.group(1), 16) if m.group(1) else ids.get(m.group(2))
# kernel segments for vm->file
ncmds = struct.unpack_from('<I', d, 16)[0]; o = 28; segs = []
for _ in range(ncmds):
    cmd, cs = struct.unpack_from('<II', d, o)
    if cmd == 1:
        vm, vs, fo, fs = struct.unpack_from('<IIII', d, o + 24); segs.append((vm, vs, fo, fs, d[o+8:o+24].rstrip(b'\0').decode()))
    o += cs
def v2f(v):
    for vm, vs, fo, fs, n in segs:
        if vm <= v < vm + fs: return v - vm + fo
pat = sys.argv[2] if len(sys.argv) > 2 else None
for chunk in re.split(r'(?=<dict><key>CFBundleName</key>)', x):
    bid = re.search(r'<key>CFBundleIdentifier</key><string>([^<]+)</string>', chunk)
    if not bid: continue
    la = val(chunk, '_PrelinkExecutableLoadAddr'); sz = val(chunk, '_PrelinkExecutableSize'); src = val(chunk, '_PrelinkExecutableSourceAddr')
    line = '%-60s load %s size %s' % (bid.group(1), hex(la) if la else '-', hex(sz) if sz else '-')
    if pat and re.search(pat, bid.group(1), re.I):
        print(line)
        if src and sz:
            f = v2f(src); name = bid.group(1).split('.')[-1]
            open('kext-' + name, 'wb').write(d[f:f+sz]); print('  extracted kext-%s from file 0x%x' % (name, f))
    elif not pat: print(line)
