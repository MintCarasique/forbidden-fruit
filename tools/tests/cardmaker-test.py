"""tools/cardmaker without a card and without anything of Apple's: volumes with invented files are written, read again, made larger; a journal is played
back; a FAT32 partition is written and read. With a folder as argument the volumes stay there, for fsck."""
import hashlib, os, random, struct, sys, tempfile
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'cardmaker'))
import card, fat, hfs

MIB, checks, failed = 1 << 20, 0, 0
rnd = random.Random(1)


def check(ok, text):
    global checks, failed
    checks += 1
    if not ok: failed += 1; print('FAILED:', text)


def refuses(what, kind, text):
    try: what()
    except kind: return check(True, text)
    check(False, text)


def invent(depth=0):
    root = hfs.Item.make(0o040755, 501, 501)
    for i in range(rnd.randrange(3, 60) if depth else 40):
        name = hfs.u16(''.join(rnd.choice('abcXYZ .-_\u0436\u4e2d') for _ in range(rnd.randrange(1, 60))) + str(i))
        if depth < 4 and rnd.random() < 0.08: root.children[name] = invent(depth + 1)
        else:
            f = hfs.Item.make(0o100644, 0, 0, rnd.randbytes(rnd.choice((0, 1, 100, 4096, 5000, 70000))))
            if rnd.random() < 0.3: f.attributes.append((hfs.u16('com.example.x'), struct.pack('>IQI', 0x10, 0, 6) + b'galaxy'))
            root.children[name] = f
    return root


def contents(volume):
    tree, out = hfs.Reader(volume), {}

    def walk(item, path):
        for name, x in item.children.items():
            here = path + '/' + name.decode('utf-16-be')
            if here.startswith('/.journal'): continue
            data = b''.join(get() for get, _ in x.data)
            out[here] = (x.folder, bytes(x.record[32:44]), hashlib.sha1(data).digest(), len(data), tuple(x.attributes))
            walk(x, here)
    walk(tree.take(b'\0\1\0\0' + bytes(4) + struct.pack('>I', 2) + bytes(76)), '')
    return out


def expected(item, path='', out=None):
    out = {} if out is None else out
    for name, x in item.children.items():
        here = path + '/' + name.decode('utf-16-be')
        data = b''.join(get() for get, _ in x.data)
        out[here] = (x.folder, bytes(x.record[32:44]), hashlib.sha1(data).digest(), len(data), tuple(x.attributes))
        expected(x, here, out)
    return out


def journal(volume, transactions, order, size, first, torn=False):
    """A journal as the kernel leaves it. transactions: [[(offset on the volume, data)]]"""
    unit, room = 512, 4096
    info = volume.dev.read(volume.start + volume.journal_info * volume.block, 52)
    at = struct.unpack('>Q', info[36:44])[0]
    log, here = bytearray(rnd.randbytes(size)), first

    def put(data):
        nonlocal here
        k = min(len(data), size - here)
        log[here:here + k] = data[:k]
        log[unit:unit + len(data) - k] = data[k:]
        here = here + k if here + k < size else unit + len(data) - k
    for n, blocks in enumerate(transactions):
        used = room + sum(len(d) for _, d in blocks)
        head = bytearray(room)
        struct.pack_into(order + 'HHiIi', head, 0, 255, len(blocks) + 1, used, 0, 3)
        struct.pack_into(order + 'qiI', head, 16, 0, 0, 1000 + n)
        for i, (o, d) in enumerate(blocks): struct.pack_into(order + 'qiI', head, 32 + 16 * i, o // unit, len(d), hfs._sum(d))
        struct.pack_into(order + 'I', head, 8, hfs._sum(head[:32]))
        if torn and n == len(transactions) - 1: head[16:24] = b'\x55' * 8
        put(bytes(head))
        for _, d in blocks: put(d)
        last = here
    end = last
    top = bytearray(struct.pack(order + 'IIqqqiiii', 0x4A4E4C78, 0x12345678, first, end, size, room, 0, unit, 0))
    log[:len(top)] = top
    volume.dev.write(volume.start + at, bytes(log))
    volume.dev.write(volume.start + volume.journal_info * volume.block, struct.pack('>I', 1))


def main(folder):
    # a volume, at an offset as on the card
    start, length, whole = 5 * MIB, 300 * MIB, 1100 * MIB
    path = os.path.join(folder, 'volume.img')
    dev = card.File(path, whole)
    root = invent(); want = expected(root)
    hfs.write_volume(dev, start, length, root)
    v = hfs.Volume(dev, start, length)
    check(contents(v) == want, 'the files of a new volume'); check(len(want) > 100, 'enough files')
    check(dev.read(start + 1024, 512) == dev.read(start + length - 1024, 512), 'the second header')

    # a journal: later blocks win, both byte orders, around the end of the journal
    for order in '<>':
        for first in (512, 4 * MIB, 8 * MIB - 6000):
            place = (v.total - 100) * v.block                   # free blocks
            a, b, c = rnd.randbytes(4096), rnd.randbytes(8192), rnd.randbytes(4096)
            journal(v, [[(place, a), (place + 8192, b)], [(place, c)]], order, 8 * MIB, first)
            check(hfs.replay(v) == 3, 'three blocks played back')
            check(dev.read(start + place, 4096) == c and dev.read(start + place + 8192, 8192) == b, 'the newest block counts')
            check(hfs.replay(v) == 0, 'a journal is played back once')
            # a damaged entry before the end: as in the kernel the transaction before it does not count either, it may not have been complete
            journal(v, [[(place, a)], [(place, b)], [(place, c)]], order, 8 * MIB, first, torn=True)
            check(hfs.replay(v) == 1 and dev.read(start + place, 4096) == a, 'what came before a damaged entry')
            journal(v, [[(place, a)], [(place, b)]], order, 8 * MIB, first, torn=True)
            refuses(lambda: hfs.replay(v), hfs.Broken, 'a journal without a good transaction')
    refuses(lambda: (journal(v, [[(length, bytes(4096))]], '<', 8 * MIB, 512), hfs.replay(v)), hfs.Broken, 'a journal that writes behind the end')
    dev.write(start + v.journal_info * v.block, struct.pack('>I', 5))

    # larger: with room in the bitmap, and with a new bitmap
    for bigger in (length + 64 * MIB, whole - start):
        was = dev.read(start, 65536)
        free, total = v.free, v.total
        hfs.grow(v, bigger); v = hfs.Volume(dev, start, bigger)
        check(v.total == bigger // 4096, 'the size after growing'); check(contents(v) == want, 'the files after growing')
        bits = v.read(v.allocation)
        check(v.free == v.total - hfs.ones(bits, v.total), 'the free blocks after growing')
        check(dev.read(start + 1024, 512) == dev.read(start + bigger - 1024, 512), 'the second header after growing')
    refuses(lambda: hfs.grow(v, bigger), hfs.Broken, 'growing by nothing')
    big = hfs.Item.make(0o040755, 0, 0)
    big.children[hfs.u16('big')] = hfs.Item(hfs.Item.make(0o100644, 0, 0, b'').record, data=[(lambda: b'', 270 * MIB)])
    refuses(lambda: hfs.write_volume(dev, start, 256 * MIB, big), hfs.Broken, 'a file that does not fit')
    hfs.write_volume(dev, start, whole - start, root); dev.close()
    with open(path, 'rb') as f, open(os.path.join(folder, 'fsck.hfs'), 'wb') as g:
        f.seek(start)
        while b := f.read(4 * MIB): g.write(b)
    v2 = card.File(os.path.join(folder, 'grown.hfs'), 400 * MIB); hfs.write_volume(v2, 0, length, root)
    hfs.grow(hfs.Volume(v2, 0, length), 400 * MIB); v2.close()

    # FAT32
    files = {'galaxys/booter.bin': rnd.randbytes(3 * MIB + 17), 'galaxys-xnulog.bin': bytes(MIB), 'empty.txt': b'', 'wifi.txt': b'x',
             'A long name, \u0436.txt': rnd.randbytes(513), 'a/b/c.bin': rnd.randbytes(512)}
    files.update({'many/file number %d.dat' % i: bytes([i % 256]) * i for i in range(300)})
    d = card.File(os.path.join(folder, 'fat.img'), 64 * MIB)
    fat.write_partition(d, 0, 64 * MIB // 512, files, 2048)
    check(fat.read_files(d, 0) == files, 'the files of the FAT32 partition')
    whole_disk = d.read(0, d.size); at = whole_disk.find(files['galaxys/booter.bin'])
    check(at > 0 and at % 512 == 0, 'the booter is in one piece'); d.close()
    d = card.File(path); refuses(lambda: fat.read_files(d, 0), fat.Broken, 'something that is not FAT32'); d.close()

    # a card that is not ours is left alone
    d = card.File(os.path.join(folder, 'other.img'), 64 * MIB); card.write_table(d, [(0x07, MIB, 32 * MIB)])
    before = d.read(0, d.size); step = lambda text: lambda x: None
    refuses(lambda: card.enlarge(d, d.size, None, step), card.Problem, 'enlarging the card of somebody else')
    refuses(lambda: card.install(d, d.size, 'none', 'none', 'none', False, step), card.Problem, 'a card that is too small')
    check(d.read(0, d.size) == before, 'nothing was written to it'); d.close()

    # a whole card is enlarged; also one where that was cut short after the partition table
    for cut_short in (False, True):
        d = card.File(os.path.join(folder, 'card.img'), 700 * MIB)
        parts = [(0x0C, MIB, MIB), (0xAF, 2 * MIB, MIB), (0xAF, 3 * MIB, 300 * MIB)]
        hfs.write_volume(d, 3 * MIB, 300 * MIB, root)
        card.write_table(d, parts[:2] + [(0xAF, 3 * MIB, 697 * MIB)] if cut_short else parts)
        check(card.enlarge(d, d.size, os.path.join(folder, 'copy.hfs'), step) == (300 * MIB, 697 * MIB), 'the sizes before and after')
        check(contents(hfs.Volume(d, *card.partitions(d)[2][1:])) == want, 'the files of the enlarged card')
        check(os.path.getsize(os.path.join(folder, 'copy.hfs')) == 300 * MIB, 'the copy')
        refuses(lambda: card.enlarge(d, d.size, None, step), card.Problem, 'enlarging twice'); d.close()

    print('cardmaker-test: %d checks, %d failed' % (checks, failed))
    return failed


if len(sys.argv) > 1: sys.exit(1 if main(sys.argv[1]) else 0)
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as t: result = main(t)
sys.exit(1 if result else 0)
