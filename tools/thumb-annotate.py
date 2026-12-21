# thumb-annotate.py KEXT OBJDUMP_OUT: annotate arm-none-eabi-objdump thumb output of a kext with PC-relative string and import refs
import re, sys, struct
d = open(sys.argv[1], 'rb').read()
ncmds = struct.unpack_from('<I', d, 16)[0]; o = 28; secs = []
for _ in range(ncmds):
    cmd, cs = struct.unpack_from('<II', d, o)
    if cmd == 1:
        vm, vs, fo, fs = struct.unpack_from('<IIII', d, o+24); ns = struct.unpack_from('<I', d, o+48)[0]
        for k in range(ns):
            so = o+56+68*k; sn = d[so:so+16].rstrip(b'\0').decode(); a, sz, off = struct.unpack_from('<III', d, so+32); secs.append((sn, a, sz))
    o += cs
base = [s for s in secs if s[0] == '__text'][0][1] - 0xcc8  # kext vm base (file offset 0)
def rd(a): 
    f = a - base
    return struct.unpack_from('<I', d, f)[0] if 0 <= f < len(d)-4 else None
def what(a):
    for sn, sa, sz in secs:
        if sa <= a < sa+sz:
            if sn == '__cstring':
                f = a - base; e = d.find(b'\0', f); return '"%s"' % d[f:e].decode('latin1')[:90]
            return '%s+%x' % (sn, a-sa)
    return None
regs = {}
for line in open(sys.argv[2]):
    line = line.rstrip('\n')
    m = re.match(r'\s*([0-9a-f]+):\s+(?:[0-9a-f]{4}(?: [0-9a-f]{4})?\s+)?(\S+)\s*(.*)', line)
    if not m: print(line); continue
    pc = int(m.group(1), 16); op = m.group(2); args = m.group(3); note = ''
    mm = re.match(r'(r\d+|ip|lr), \[pc, #(\d+)\]', args)
    if op.startswith('ldr') and mm:
        la = ((pc+4) & ~3) + int(mm.group(2)); v = rd(la); regs[mm.group(1)] = v
        w = what(v) if v else None
        if w: note = w
    mm = re.match(r'(r\d+|ip), #(\d+)', args)
    if op.startswith('movw') and mm: regs[mm.group(1)] = int(mm.group(2))
    elif op.startswith('movt') and mm and mm.group(1) in regs and regs[mm.group(1)] is not None: regs[mm.group(1)] = (regs[mm.group(1)] & 0xffff) | (int(mm.group(2)) << 16)
    mm = re.match(r'(r\d+|ip), pc$', args)
    if op.startswith('add') and mm and regs.get(mm.group(1)) is not None:
        t = (regs[mm.group(1)] + pc + 4) & 0xffffffff; w = what(t); note = '-> %08x %s' % (t, w or '')
        if w and w.startswith('__nl_symbol_ptr'): note += ' [%08x]' % (rd(t) or 0)
        regs[mm.group(1)] = None
    if op.startswith('push') and 'lr' in args: print('\n%08x <fn>:' % pc)
    print('%08x: %-8s %-40s %s' % (pc, op, args[:40], ('; ' + note) if note else ''))
