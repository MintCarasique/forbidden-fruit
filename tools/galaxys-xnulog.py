#!/usr/bin/env python3
"""Decode the phone's RAM log dump (U-Boot "Dump RAM log" -> galaxys-xnulog.bin).

  python tools/galaxys-xnulog.py F:/galaxys-xnulog.bin docs/hw/logs/<run>-xnulog.txt [N]

Writes the kernel text log (ANSI colours removed) and, if present, the last N (default 400)
kernel events from the crumb ring (patch 0023) to <out> with "-crumbs" before the extension.
"""
import os
import re
import struct
import sys

SIZE = 0x100000
CRUMB_SIZE = 0x10000
LOG_MAGIC = 0x474C5347
CRUMB_MAGIC = 0x43425347
HERE = os.path.dirname(os.path.abspath(__file__))
MASTER = os.path.join(HERE, '..', 'references', 'xnu-hd2', 'xnu', 'bsd', 'kern', 'syscalls.master')


def syscall_names():
    names = {}
    try:
        for line in open(MASTER, encoding='latin1'):
            m = re.match(r'^(\d+)\s+\S+\s+\S+\s+\{\s*[^}]*?\b(\w+)\s*\(', line)
            if m:
                names[int(m.group(1))] = m.group(2)
    except OSError:
        pass
    return names


def main():
    src, out = sys.argv[1], sys.argv[2]
    count = int(sys.argv[3]) if len(sys.argv) > 3 else 400
    data = open(src, 'rb').read()
    magic, length = struct.unpack_from('<II', data, 0)
    if magic != LOG_MAGIC:
        sys.exit('no GSLG log at offset 0')
    text = re.sub(r'\x1b\[[0-9;]*m', '', data[8:8 + length].decode('latin1'))
    open(out, 'w', encoding='utf-8', newline='\n').write(text)
    print(f'log: {length} bytes, {len(text.splitlines())} lines -> {out}')

    off = SIZE - CRUMB_SIZE
    if len(data) < SIZE or struct.unpack_from('<I', data, off)[0] != CRUMB_MAGIC:
        print('no crumb ring (kernel without patch 0023)')
        return
    _, nxt, ticks, total = struct.unpack_from('<IIII', data, off)
    n = (CRUMB_SIZE - 16) // 16
    entries = [struct.unpack_from('<IIII', data, off + 16 + 16 * i) for i in range(n)]
    order = entries[nxt:] + entries[:nxt] if total >= n else entries[:nxt]
    order = order[-count:]
    names = syscall_names()
    threads = {}
    lines = [f'crumbs: {total} events recorded, last tick {ticks}; showing last {len(order)}']
    for tag, a, b, c in order:
        kind, tick = tag >> 24, tag & 0xFFFFFF
        if kind == 1:
            desc = f'syscall pid {a} {names.get(b, "#%d" % b)} pc {c:08x}'
        elif kind == 2:
            desc = f'mach_msg option {a:x} msg {b:08x} rcv_name {c:x}'
        elif kind in (3, 4):
            mode = {0x10: 'usr', 0x13: 'svc', 0x17: 'abt', 0x12: 'irq', 0x1b: 'und'}.get((c >> 16) & 0x1F, hex((c >> 16) & 0x1F))
            desc = f'{"data" if kind == 3 else "prefetch"} abort far {a:08x} pc {b:08x} fsr {c & 0xFFFF:x} {mode} nest {c >> 24}'
        elif kind == 5:
            pid = 'kernel' if c == 0xFFFFFFFF else f'pid {c}'
            threads[b] = pid
            desc = f'switch {a:08x} ({threads.get(a, "?")}) -> {b:08x} ({pid})'
        else:
            desc = f'type {kind} {a:08x} {b:08x} {c:08x}'
        lines.append(f'{tick:8d} {desc}')
    cout = re.sub(r'(\.\w+)?$', r'-crumbs\1', out, count=1)
    open(cout, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
    print(f'{lines[0]} -> {cout}')


if __name__ == '__main__':
    main()
