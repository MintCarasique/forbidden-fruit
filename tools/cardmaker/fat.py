"""A FAT32 partition: read all its files, and make a new one. 512-byte clusters and long names, as mkfs.vfat made the card so far; every file is in
one piece, which the kernel's log needs (D-030)."""
import os, struct, time

SECTOR = 512


class Broken(Exception):
    pass


def read_files(dev, start, limit=128 << 20):
    """{'folder/name': bytes}, without what Windows keeps there for itself"""
    b = dev.read(start, SECTOR)
    size, per, reserved, fats = struct.unpack('<HBHB', b[11:17])
    fat_size, root = struct.unpack('<I', b[36:40])[0], struct.unpack('<I', b[44:48])[0]
    if b[510:512] != b'\x55\xAA' or size != SECTOR or b[82:87] != b'FAT32' or not per: raise Broken('the first partition is not FAT32')
    table = dev.read(start + reserved * SECTOR, fat_size * SECTOR)
    data, cluster = start + (reserved + fats * fat_size) * SECTOR, per * SECTOR
    files, budget = {}, limit

    def chain(c, most):
        out, got = [], 0
        while 2 <= c < 0x0FFFFFF7 and got < most:
            first, n = c, 1
            while True:
                c = struct.unpack('<I', table[4 * c:4 * c + 4])[0] & 0x0FFFFFFF
                if c != first + n or got + n * cluster >= most or n * cluster >= 1 << 22: break
                n += 1
            out.append(dev.read(data + (first - 2) * cluster, n * cluster)); got += n * cluster
        return b''.join(out)

    def walk(c, path, depth):
        nonlocal budget
        long = {}
        folder = chain(c, 1 << 21)
        for i in range(0, len(folder), 32):
            e = folder[i:i + 32]
            if e[0] == 0: break
            if e[0] == 0xE5: long = {}; continue
            if e[11] == 0x0F: long[e[0] & 0x1F] = e[1:11] + e[14:26] + e[28:32]; continue
            name = b''.join(long[k] for k in sorted(long)).decode('utf-16-le', 'replace').split('\0')[0]
            long = {}
            if e[11] & 8: continue
            if not name:
                base, ext = e[:8].decode('latin1').rstrip(), e[8:11].decode('latin1').rstrip()
                name = (base.lower() if e[12] & 8 else base) + ('.' + (ext.lower() if e[12] & 16 else ext) if ext else '')
            first = struct.unpack('<H', e[20:22])[0] << 16 | struct.unpack('<H', e[26:28])[0]
            length = struct.unpack('<I', e[28:32])[0]
            if name in ('.', '..') or not path and name.lower() in ('system volume information', '$recycle.bin'): continue
            if e[11] & 16:
                if depth < 4: walk(first, path + name + '/', depth + 1)
            else:
                budget -= length
                if budget < 0: raise Broken('there is too much on the first partition to keep it')
                files[path + name] = chain(first, length)[:length]
                if len(files[path + name]) != length: raise Broken('%s cannot be read' % (path + name))
    walk(root, '', 0)
    return files


def write_partition(dev, start, sectors, files, hidden, label='GALAXYS'):
    reserved, fat_size = 32, 0
    while True:                                                 # the size of the table depends on what it leaves
        clusters = sectors - reserved - 2 * fat_size
        need = (4 * (clusters + 2) + SECTOR - 1) // SECTOR
        if need <= fat_size: break
        fat_size = need
    table, contents, next_cluster = [0x0FFFFFF8, 0x0FFFFFFF], [], 2
    t = time.localtime()
    stamp = struct.pack('<HH', t.tm_hour << 11 | t.tm_min << 5 | t.tm_sec // 2, (t.tm_year - 1980) << 9 | t.tm_mon << 5 | t.tm_mday)

    def give(data):
        nonlocal next_cluster
        n = (len(data) + SECTOR - 1) // SECTOR
        if not n: return 0
        first = next_cluster; next_cluster += n
        if next_cluster - 2 > clusters: raise Broken('the files do not fit on the first partition')
        table.extend(range(first + 1, first + n)); table.append(0x0FFFFFFF); contents.append((first, data))
        return first

    def entry(short, attribute, first, size):
        return short + bytes([attribute, 0, 0]) + stamp + stamp[2:] + struct.pack('<H', first >> 16) + stamp + struct.pack('<HI', first & 0xFFFF, size)

    def folder(tree, parent, root):
        n = 1 if root else 2                                    # entries: first count them, the folder comes before its files
        names, short = [], set()
        for i, name in enumerate(sorted(tree)):
            base, _, ext = name.upper().rpartition('.') if '.' in name else (name.upper(), '', '')
            clean = lambda s, k: ''.join(c if c.isascii() and c.isalnum() or c in '_-' else '_' for c in s)[:k]
            for k in range(1, 100000):
                tail = '~%d' % k
                s = (clean(base, 8 - len(tail)) + tail).ljust(8) + clean(ext, 3).ljust(3)
                if s not in short: break
            short.add(s); s = s.encode()
            check = 0
            for c in s: check = ((check & 1) << 7) + (check >> 1) + c & 0xFF
            wide = name.encode('utf-16-le') + b'\0\0'
            wide += b'\xFF' * (-len(wide) % 26)
            parts = [wide[j:j + 26] for j in range(0, len(wide), 26)]
            longs = b''.join(bytes([j + 1 | (0x40 if j + 1 == len(parts) else 0)]) + p[:10] + bytes([0x0F, 0, check]) + p[10:22] + b'\0\0' + p[22:]
                             for j, p in reversed(list(enumerate(parts))))
            names.append((name, longs, s)); n += len(parts) + 1
        me = give(bytes(SECTOR * ((n * 32 + SECTOR - 1) // SECTOR)))
        place = len(contents) - 1
        out = entry(label.ljust(11).encode(), 8, 0, 0) if root else entry(b'.          ', 16, me, 0) + entry(b'..         ', 16, parent, 0)
        for name, longs, s in names:
            x = tree[name]
            out += longs + (entry(s, 16, folder(x, 0 if root else me, False), 0) if isinstance(x, dict) else entry(s, 32, give(x), len(x)))
        contents[place] = (me, out.ljust(len(contents[place][1]), b'\0'))
        return me

    tree = {}
    for path, data in files.items():
        *up, name = path.split('/'); d = tree
        for u in up: d = d.setdefault(u, {})
        d[name] = data
    if folder(tree, 0, True) != 2: raise Broken('the root folder is not where it should be')
    boot = bytearray(SECTOR)
    boot[:90] = struct.pack('<3s8sHBHBHHBHHHII', b'\xEB\x58\x90', b'galaxys ', SECTOR, 1, reserved, 2, 0, 0, 0xF8, 0, 63, 255, hidden, sectors) + \
        struct.pack('<IHHIHH12sBBBI11s8s', fat_size, 0, 0, 2, 1, 6, b'', 0x80, 0, 0x29, struct.unpack('<I', os.urandom(4))[0], label.ljust(11).encode(), b'FAT32   ')
    boot[510:] = b'\x55\xAA'
    info = bytearray(SECTOR); info[:4] = b'RRaA'; info[510:] = b'\x55\xAA'
    info[484:496] = b'rrAa' + struct.pack('<II', clusters - (next_cluster - 2), next_cluster)
    head = bytearray(reserved * SECTOR)
    for at in (0, 6): head[at * SECTOR:(at + 2) * SECTOR] = boot + info
    dev.write(start, bytes(head))
    fat = struct.pack('<%dI' % len(table), *table).ljust(fat_size * SECTOR, b'\0')
    dev.write(start + reserved * SECTOR, fat + fat)
    for first, data in contents:
        dev.write(start + (reserved + 2 * fat_size + first - 2) * SECTOR, data + bytes(-len(data) % SECTOR))
