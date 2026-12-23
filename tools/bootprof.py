#!/usr/bin/env python3
"""Read the profile of a start ("galaxys bp ..." lines of a kernel with galaxys_bootprof=<seconds>, D-053).

  bootprof.py <log> <mach_kernel.sys> [dyld_shared_cache] [--phase N] [--top N] [--stacks]

Prints for each phase who had the processor, what the kernel did (with everything it called), where the main threads of
SpringBoard and backboardd were. --stacks: every stack of those threads. Without the shared cache user addresses stay numbers.
Run in WSL (needs llvm-nm). mach_kernel.sys has all names, mach_kernel only the exported ones.
"""
import bisect, collections, re, struct, subprocess, sys

args = [a for a in sys.argv[1:] if not a.startswith('--')]
def option(name, default):
    return int(sys.argv[sys.argv.index(name) + 1]) if name in sys.argv else default
for name in ('--phase', '--top'):
    if name in sys.argv: args.remove(sys.argv[sys.argv.index(name) + 1])
if len(args) < 2: sys.exit(__doc__)
only, top = option('--phase', -1), option('--top', 14)

kernel = []
for line in subprocess.run(['llvm-nm-18', '-n', args[1]], stdout=subprocess.PIPE).stdout.decode('latin1').split('\n'):
    p = line.split()
    if len(p) == 3 and p[1] in 'tT': kernel.append((int(p[0], 16) & ~1, p[2].lstrip('_')))
kernel_at = [a for a, _ in kernel]
def kname(a):
    i = bisect.bisect_right(kernel_at, a) - 1
    if i < 0: return '%x' % a
    n = kernel[i][1]
    if n.startswith('ZN'):      # C++: Class::method is enough
        out, s = [], n[2:].lstrip('K')
        while s and s[0].isdigit():
            m = re.match(r'\d+', s); k = int(m[0]); out.append(s[len(m[0]):len(m[0]) + k]); s = s[len(m[0]) + k:]
        n = '::'.join(out) or n
    return n

class Cache:
    def __init__(self, path):
        self.f = open(path, 'rb'); h = self.f.read(0x200); mo, mc, io, ic = struct.unpack_from('<IIII', h, 16)
        self.f.seek(mo); self.maps = [struct.unpack('<QQQII', self.f.read(32))[:3] for _ in range(mc)]
        self.images = []; self.tables = {}
        for i in range(ic):
            self.f.seek(io + 32 * i); a, _, _, p, _ = struct.unpack('<QQQII', self.f.read(32)); self.f.seek(p)
            self.images.append((a, self.f.read(200).split(b'\0')[0].decode().split('/')[-1]))
        self.images.sort(); self.at = [a for a, _ in self.images]
    def read(self, a, n):
        for v, s, o in self.maps:
            if v <= a < v + s: self.f.seek(o + a - v); return self.f.read(n)
        return b''
    def table(self, base):
        if base in self.tables: return self.tables[base]
        q, st, end, out = base + 28, None, 0, []
        for _ in range(struct.unpack_from('<I', self.read(base, 28), 16)[0]):
            c, s = struct.unpack('<II', self.read(q, 8))
            if c == 1:
                b = self.read(q, 56)
                if b[8:24].strip(b'\0') == b'__TEXT': end = sum(struct.unpack_from('<II', b, 24))
            if c == 2: st = struct.unpack('<IIII', self.read(q + 8, 16))
            q += s
        if st:
            self.f.seek(st[0]); t = self.f.read(12 * st[1])
            for i in range(st[1]):
                sx, ty, _, _, va = struct.unpack_from('<IBBHI', t, 12 * i)
                if ty & 0xe == 0xe and not ty & 0xe0: out.append((va & ~1, sx))
        out.sort(); self.tables[base] = r = ([a for a, _ in out], [x for _, x in out], st, end)
        return r
    def name(self, a):
        i = bisect.bisect_right(self.at, a) - 1
        if i < 0: return None
        at, names, st, end = self.table(self.at[i])
        if a >= end: return None
        k = bisect.bisect_right(at, a) - 1
        if k < 0: return self.images[i][1]
        self.f.seek(st[2] + names[k])
        s = self.f.read(120).split(b'\0')[0].decode('latin1')
        return '%s`%s' % (self.images[i][1], s if s != '<redacted>' else '%x' % at[k])
cache = Cache(args[2]) if len(args) > 2 else None
slide, images = 0, collections.defaultdict(list)
def uname(a, who=None):
    n = cache.name((a & ~1) - slide) if cache else None
    if n: return n
    for base, path in reversed(sorted(images.get(who, []))):
        if base <= a < base + 0x1000000: return '%s+%x' % (path.split('/')[-1], a - base)
    return ('dyld %x' if 0x2fe00000 <= a < 0x30000000 else '%x') % a

sec, procs, cpu, mains, ahead, places, stacks = {}, {}, collections.defaultdict(dict), {}, {}, collections.defaultdict(list), []
threads, step, ended = {}, 5, False
for line in open(args[0], encoding='latin1'):
    m = re.search(r'galaxys bp (\w+:?) ?(.*)', line)
    if not m: continue
    k, r = m[1], m[2].strip(); w = r.split()
    if k == 'start:': print(r); step = int(re.search(r'phases of (\d+)', r)[1]); slide = int(re.search(r'slide (\w+)', r)[1], 16)
    elif k == 'sec': sec[int(w[0])] = [int(w[i]) for i in (2, 4, 6, 8, 10)]
    elif k == 'proc':
        m = re.match(r'(\d+) (.*?\[\d+\])(.*)', r); procs[int(m[1])] = m[2]
        for x in m[3].split(): p, v = x.split(':'); cpu[int(p)][int(m[1])] = [int(y) for y in v.split('+')]
    elif k == 'main': mains[w[0], int(w[1])] = r.split(' ', 2)[2]
    elif k == 'ahead': ahead.setdefault(w[0], []).extend(r.split(' ')[1:])
    elif k == 'image': images[w[0]].append((int(w[1], 16), w[2] if len(w) > 2 else '?'))
    elif k == 'thread': threads[w[0]] = w[1]
    elif k == 'at': places[w[0], int(w[1]), int(w[2])] += [(int(a, 16), int(n)) for a, n in re.findall(r' ([0-9a-f]+)\*(\d+)', r)]
    elif k == 'st': stacks.append(w)
    elif k == 'end:': ended = True
if not ended: print('!! the profile has no end line: the log is cut off')

def by_function(items, name):
    c = collections.Counter()
    for a, n in items:
        if a >= 0x1000: c[name(a)] += n         # the link register may hold a plain number
    return c.most_common(top)
def show(title, items):
    print('  %s: %s' % (title, ', '.join('%s %d' % x for x in items)))
for p in range(max(sec) // step + 1 if sec else 0):
    if only not in (-1, p): continue
    s = [sum(sec.get(i, [0] * 5)[k] for i in range(p * step, (p + 1) * step)) for k in range(5)]
    print('\n=== %d-%d s: user %d, kernel %d, idle %d, idle with the card at work %d ms; %d KB read' % (p * step, (p + 1) * step, *s))
    print('  processes (user+kernel ms): ' + ', '.join('%s %d+%d' % (procs[i], *v) for i, v in sorted(cpu[p].items(), key=lambda x: -sum(x[1]))[:top]))
    for who in ('SpringBoard', 'backboardd'):
        if (who, p) in mains: print('  main thread of %s: %s' % (who, mains[who, p]))
    if ('K', p, 255) in places: show('kernel, itself', by_function(places['K', p, 255], kname))
    if ('I', p, 255) in places:      # one function returns to several places: the largest stands for it
        c = {}
        for a, n in places['I', p, 255]: c[kname(a)] = max(c.get(kname(a), 0), n)
        show('kernel, with what it calls', sorted(c.items(), key=lambda x: -x[1])[:top * 3])
    for i, v in sorted(cpu[p].items(), key=lambda x: -x[1][0])[:6]:
        who = procs[i].split('[')[0]
        if ('U', p, i) in places: show('in %s' % procs[i], by_function(places['U', p, i], lambda a: uname(a, who)))
        if ('C', p, i) in places: show('  called from', by_function(places['C', p, i], lambda a: uname(a, who))[:top // 2])
        if ('M', p, i) in places: show('kernel for its main thread', [(kname(a), n) for a, n in places['M', p, i][:top]])
print()
for who, v in ahead.items():
    v = [(a, int(n)) for a, n in re.findall(r'(\S+):(\d+)', ' '.join(v))]     # another thread's text may cut a line in two
    print('while %s was ready, the processor was with: %s' % (who, ', '.join('%s %d' % x for x in sorted(v, key=lambda x: -x[1])[:20])))
if '--stacks' in sys.argv:
    print('\nstacks: process thread(*: main) from-until s, times seen, state (4: runs or ready, 1: waits, 8: uninterruptible), priority')
    for w in stacks:
        who = 'SpringBoard' if w[0] == 'S' else 'backboardd'
        a, b = (int(x) / 1000 for x in w[2].split('-'))
        if only != -1 and not (a < (only + 1) * step and b >= only * step): continue
        names = [uname(int(x, 16), who) for x in w[6:]]
        print('%s %s%s %.1f-%.1f x%s st %s p%s: %s' % (who[:2], w[1], '*' if threads.get(who) == w[1] else '', a, b, w[3], w[4], w[5], ' < '.join(names)))
