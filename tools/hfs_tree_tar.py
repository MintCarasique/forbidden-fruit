#!/usr/bin/env python3
"""Снять поддерево HFS+ образа (через xpwn `hfsplus`) в ustar с сохранением mode/uid/gid/симлинков.
   hfs_tree_tar.py <image.hfs> <path-in-image> <out.tar>
xpwn extractall падает на decmpfs-сжатых файлах и теряет владельцев — поэтому поштучно."""
import io, os, re, subprocess, sys, tarfile, tempfile

IMG, ROOT, OUT = sys.argv[1], sys.argv[2].rstrip('/'), sys.argv[3]
LINE = re.compile(r'^(\d{6})\s+(\d+)\s+(\d+)\s+(\d+)\s+[ \d]?\d/[ \d]?\d/\d{4} [ \d]?\d:\d\d (.+)$')
problems = []

def hfs(*a, binary=False):
    r = subprocess.run(['hfsplus', IMG, *a], capture_output=True)
    return r.returncode, (r.stdout if binary else r.stdout.decode('utf-8', 'replace'))

def walk(path):
    rc, out = hfs('ls', path or '/')
    for ln in out.splitlines():
        m = LINE.match(ln)
        if not m: continue
        mode, uid, gid, size, name = int(m[1], 8), int(m[2]), int(m[3]), int(m[4]), m[5]
        yield f'{path}/{name}', mode, uid, gid, size

tf = tarfile.open(OUT, 'w', format=tarfile.USTAR_FORMAT)
def emit(path, mode, uid, gid, size):
    rel = './' + path[len(ROOT):].lstrip('/')
    ti = tarfile.TarInfo(rel); ti.mode = mode & 0o7777; ti.uid, ti.gid = uid, gid; ti.mtime = 1360435680
    kind = mode & 0o170000
    if kind == 0o040000:
        ti.type = tarfile.DIRTYPE; tf.addfile(ti)
        for e in walk(path): emit(*e)
    elif kind == 0o120000:
        _, tgt = hfs('readlink', path); ti.type = tarfile.SYMTYPE; ti.linkname = tgt.strip('\x00\n'); tf.addfile(ti)
    elif kind == 0o100000:
        with tempfile.TemporaryDirectory() as d:
            dst = os.path.join(d, 'f'); rc, _ = hfs('extract', path, dst)
            data = open(dst, 'rb').read() if os.path.exists(dst) else b''
        if rc != 0 or len(data) != size:
            problems.append(f'{path}: rc={rc} got {len(data)} of {size} bytes (decmpfs?)')
        ti.size = len(data); tf.addfile(ti, io.BytesIO(data))
    else:
        problems.append(f'{path}: skipped type {oct(kind)}')

rc, out = hfs('ls', os.path.dirname(ROOT) or '/')
top = [e for e in walk(os.path.dirname(ROOT)) if e[0] == ROOT]
assert top, f'{ROOT} not found'
emit(*top[0]); tf.close()
print(f'{OUT}: {len(tarfile.open(OUT).getmembers())} entries')
for p in problems: print('WARN', p)
