"""HFS+: read a volume, change the two files the port needs changed, write a new volume from a tree of files, make a volume larger, replay a
journal. Everything on the disk is big-endian, except the journal, which has the order of the processor that wrote it.
Written after Apple's TN1150 and bsd/hfs, bsd/vfs/vfs_journal.c of xnu."""
import os, struct, time, zlib

FOLDER, FILE, FOLDER_THREAD, FILE_THREAD = 1, 2, 3, 4
HEADER = '>2sHI4sI4I2I3I5IQ32s'                  # up to the forks
UNMOUNTED, JOURNALED = 0x100, 0x2000


class Broken(Exception):
    pass


class Fork:
    def __init__(self, raw=bytes(80)):
        self.size, self.clump, self.blocks = struct.unpack('>QII', raw[:16])
        e = struct.unpack('>16I', raw[16:80])
        self.extents = [(e[i], e[i + 1]) for i in range(0, 16, 2) if e[i + 1]]

    def pack(self):
        if len(self.extents) > 8: raise Broken('a fork in more than 8 pieces')
        e = [x for p in self.extents for x in p]
        return struct.pack('>QII', self.size, self.clump, self.blocks) + struct.pack('>16I', *(e + [0] * (16 - len(e))))


class Volume:
    """dev: read(offset, length) and write(offset, data). start: where the volume begins, in bytes."""
    def __init__(self, dev, start, length):
        self.dev, self.start, self.length = dev, start, length
        self.header = bytearray(dev.read(start + 1024, 512))
        if self.header[:2] not in (b'H+', b'HX'): raise Broken('there is no HFS+ volume')
        v = struct.unpack(HEADER, self.header[:112])
        self.attributes, self.journal_info = v[2], v[4]
        self.block, self.total, self.free = v[11:14]
        self.allocation, self.extents, self.catalog, self.attributes_file = (Fork(self.header[o:o + 80]) for o in (0x70, 0xC0, 0x110, 0x160))
        if self.block < 512 or self.total * self.block > length: raise Broken('the volume is larger than its partition')

    def set(self, offset, fmt, value):
        struct.pack_into('>' + fmt, self.header, offset, value)

    def write_header(self):
        self.dev.write(self.start + 1024, bytes(self.header))

    def write_alternate(self):
        self.dev.write(self.start + self.length - 1024, bytes(self.header))

    def pieces(self, fork):
        """(offset on the volume, length) of the fork's data"""
        if sum(n for _, n in fork.extents) != fork.blocks: raise Broken('a file in more than 8 pieces')
        left = fork.size
        for at, n in fork.extents:
            n = min(n * self.block, left)
            if n: yield at * self.block, n
            left -= n

    def read(self, fork):
        return b''.join(self.dev.read(self.start + at, n) for at, n in self.pieces(fork))

    def write(self, fork, data):
        done = 0
        for at, n in self.pieces(fork):
            self.dev.write(self.start + at, data[done:done + n]); done += n


# ---------------------------------------------------------------------------------------------------------------- B-trees
def records(tree):
    """(key without its length, data) of all leaves, in order"""
    size = struct.unpack('>H', tree[32:34])[0]
    node, last = struct.unpack('>II', tree[24:32]) if len(tree) > 40 else (0, 0)
    seen = 0
    while node:
        n = tree[node * size:(node + 1) * size]
        if len(n) < size or n[8] != 0xFF: raise Broken('a node of a tree is damaged')
        count = struct.unpack('>H', n[10:12])[0]
        at = struct.unpack('>%dH' % (count + 1), n[size - 2 * (count + 1):])[::-1]
        for i in range(count):
            klen = struct.unpack('>H', n[at[i]:at[i] + 2])[0]
            yield n[at[i] + 2:at[i] + 2 + klen], n[at[i] + 2 + klen + (klen & 1):at[i + 1]]
        seen += 1
        if seen > len(tree) // size: raise Broken('a tree goes round in circles')
        node = struct.unpack('>I', n[:4])[0]


def build_tree(recs, size, nodes, max_key, flags, clump, compare=0, fill=1.0):
    """The used nodes of a tree with these records, which are in order. The rest of its nodes has to be cleared."""
    def pack(kind, height, items, back, forward):
        n, at = bytearray(size), 14
        ends = []
        for r in items:
            ends.append(at); n[at:at + len(r)] = r; at += len(r)
        ends.append(at)
        struct.pack_into('>IIBBH', n, 0, forward, back, kind, height, len(items))
        n[size - 2 * len(ends):] = struct.pack('>%dH' % len(ends), *ends[::-1])
        return bytes(n)

    def level(items):
        groups, used = [], size
        for key, r in items:
            if used + len(r) + 2 > (size - 2 if fill == 1 or not groups or len(groups[-1]) < 3 else int(size * fill)):
                groups.append([]); used = 14
            groups[-1].append((key, r)); used += len(r) + 2
            if used > size - 2: raise Broken('a record is too large for a node')
        return groups

    out, height, first_leaf, last_leaf, root, count = [], 0, 0, 0, 0, 0
    items = []
    for key, data in recs:
        k = struct.pack('>H', len(key)) + key
        items.append((k + bytes(len(k) & 1), k + bytes(len(k) & 1) + data + bytes(len(data) & 1))); count += 1
    while items:
        height += 1
        groups, base = level(items), len(out) + 1
        for i, g in enumerate(groups):
            out.append(pack(0xFF if height == 1 else 0, height, [r for _, r in g], base + i - 1 if i else 0, base + i + 1 if i + 1 < len(groups) else 0))
        if height == 1: first_leaf, last_leaf = base, base + len(groups) - 1
        root = base
        if len(groups) == 1: break
        items = [(g[0][0], g[0][0] + struct.pack('>I', base + i)) for i, g in enumerate(groups)]
    used = len(out) + 1
    if used > nodes or nodes > 8 * (size - 256): raise Broken('a tree does not fit: %d of %d nodes' % (used, nodes))
    head = bytearray(size)
    struct.pack_into('>IIBBH', head, 0, 0, 0, 1, 0, 3)
    struct.pack_into('>HIIIIHHIIHIBBI', head, 14, height, root, count, first_leaf, last_leaf, size, max_key, nodes, nodes - used, 0, clump, 0, compare, flags)
    set_bits(memoryview(head)[248:], 0, used, 1)
    head[size - 8:] = struct.pack('>4H', size - 8, 248, 120, 14)
    return bytes(head) + b''.join(out)


def set_bits(bits, first, count, on):
    end = first + count
    while first < end and first % 8:
        bits[first // 8] = bits[first // 8] | 0x80 >> first % 8 if on else bits[first // 8] & ~(0x80 >> first % 8); first += 1
    whole = (end - first) // 8
    bits[first // 8:first // 8 + whole] = (b'\xFF' if on else b'\0') * whole; first += 8 * whole
    while first < end:
        bits[first // 8] = bits[first // 8] | 0x80 >> first % 8 if on else bits[first // 8] & ~(0x80 >> first % 8); first += 1


def ones(bits, count):
    whole = int.from_bytes(bits[:count // 8], 'big').bit_count()
    return whole + (bin(bits[count // 8] >> 8 - count % 8).count('1') if count % 8 else 0)


# ---------------------------------------------------------------------------------------------------------------- a tree of files
def catalog_key(parent, name): return struct.pack('>IH', parent, len(name) // 2) + name
def attribute_key(cnid, name): return struct.pack('>HIIH', 0, cnid, 0, len(name) // 2) + name
def u16(s): return s.encode('utf-16-be')
def now(): return int(time.time()) + 2082844800


class Item:
    """A file or folder that is not bound to a volume: its catalog record, extended attributes, and where its data comes from."""
    def __init__(self, record, attributes=(), data=(), resource=()):
        self.record, self.attributes, self.children = bytearray(record), list(attributes), {}
        self.data, self.resource = data, resource           # lists of (function, length); the function gives the bytes

    @property
    def folder(self): return self.record[1] == FOLDER

    @staticmethod
    def make(mode, owner, group, data=None):
        t = now()
        r = struct.pack('>HHII5I', FOLDER if data is None else FILE, 0x10 if data is None else 2, 0, 0, t, t, t, t, 0)
        r += struct.pack('>IIBBHI', owner, group, 0, 0, mode, 1) + bytes(32) + bytes(8)
        return Item(r) if data is None else Item(r + bytes(160), data=[(lambda: data, len(data))] if data else [])

    def at(self, path):
        for part in filter(None, path.split('/')): self = self.children[u16(part)]
        return self


class Reader:
    """The tree of a volume, read at once."""
    def __init__(self, volume):
        self.volume, self.folders, self.names = volume, {}, {}
        for key, data in records(volume.read(volume.catalog)):
            parent, n = struct.unpack('>IH', key[:6])
            kind = data[1]
            if kind in (FOLDER, FILE): self.folders.setdefault(parent, []).append((key[6:6 + 2 * n], data))
        self.attributes = {}
        for key, data in records(volume.read(volume.attributes_file)):
            _, cnid, start, n = struct.unpack('>HIIH', key[:12])
            self.attributes.setdefault(cnid, []).append((key[12:12 + 2 * n], data))

    def find(self, path):
        cnid, data = 2, None
        for part in filter(None, path.split('/')):
            data = dict(self.folders.get(cnid, ())).get(u16(part))
            if data is None: raise Broken('%s is not there' % path)
            cnid = struct.unpack('>I', data[8:12])[0]
        return data

    def pieces(self, raw):
        v = self.volume
        return [(lambda at=at + d, n=min(n - d, 1 << 22): v.dev.read(v.start + at, n), min(n - d, 1 << 22))
                for at, n in v.pieces(Fork(raw)) for d in range(0, n, 1 << 22)]

    def take(self, record):
        cnid = struct.unpack('>I', record[8:12])[0]
        attributes = self.attributes.get(cnid, [])
        if any(d[:4] != b'\0\0\0\x10' for _, d in attributes): raise Broken('an attribute with a fork of its own')
        if record[1] == FILE:
            if record[48:56] in (b'hlnkhfs+', b'fdrpMACS'): raise Broken('a hard link')
            return Item(record[:88] + bytes(160), attributes, self.pieces(record[88:168]), self.pieces(record[168:248]))
        item = Item(record[:88], attributes)
        for name, data in self.folders.get(cnid, ()): item.children[name] = self.take(data)
        return item


def write_volume(dev, start, length, root, name='Data', journal=8 << 20):
    """A new volume, HFSX as on an iPhone, with this tree. Returns the bytes that were written."""
    B = 4096
    total = length // B
    if length % B or length < 256 << 20: raise Broken('the partition has a length that does not do')
    share = lambda part, low, high: max(low, min(high, length // part)) // (1 << 20) * (1 << 20)
    size_catalog, size_attributes, size_extents = share(400, 4 << 20, 64 << 20), share(800, 2 << 20, 32 << 20), share(3200, 1 << 20, 8 << 20)
    size_bitmap = (total + 8 * B - 1) // (8 * B) * B
    next_block, used = 1, 0

    def place(size):
        nonlocal next_block
        f = Fork(); f.size, f.blocks = size, (size + B - 1) // B
        if f.blocks: f.extents = [(next_block, f.blocks)]
        next_block += f.blocks
        if next_block >= total: raise Broken('the partition is too small for the files')
        return f

    bitmap, info, log = place(size_bitmap), place(B), place(journal)
    extents, attributes, catalog = place(size_extents), place(size_attributes), place(size_catalog)
    for f in (bitmap, extents, attributes, catalog): f.clump = min(f.size, 4 << 20)

    # numbers, places, records
    recs, attrs, files, folders, cnid, contents = [], [], 0, 0, 16, []

    def add(item, parent, name, number):
        nonlocal cnid, files, folders
        r = item.record
        struct.pack_into('>I', r, 8, number)
        if item.attributes: struct.pack_into('>H', r, 2, struct.unpack_from('>H', r, 2)[0] | 4)
        if item.folder:
            sub = sum(c.folder for c in item.children.values())
            struct.pack_into('>H', r, 2, struct.unpack_from('>H', r, 2)[0] | 0x10)
            struct.pack_into('>I', r, 4, len(item.children)); struct.pack_into('>I', r, 84, sub)
            folders += number != 2
        else:
            files += 1
            struct.pack_into('>H', r, 2, struct.unpack_from('>H', r, 2)[0] | 2)
            for o, source in ((88, item.data), (168, item.resource)):
                f = place(sum(n for _, n in source)); r[o:o + 80] = f.pack()
                if f.blocks: contents.append((f, source))
        recs.append((catalog_key(parent, name), bytes(r)))
        recs.append((catalog_key(number, b''), struct.pack('>HHIH', FOLDER_THREAD if item.folder else FILE_THREAD, 0, parent, len(name) // 2) + name))
        attrs.extend((attribute_key(number, n), d) for n, d in item.attributes)
        for n, c in sorted(item.children.items()):
            cnid += 1; add(c, number, n, cnid - 1)

    hidden = []
    for n, f in (('.journal', log), ('.journal_info_block', info)):
        j = Item.make(0o100000, 0, 0, b''); j.record[48:56] = b'jrnlhfs+'; struct.pack_into('>H', j.record, 56, 0x5000)
        root.children[u16(n)] = j; hidden.append((n, f))
    add(root, 1, u16(name), 2)
    for i, (k, r) in enumerate(recs):                           # the forks of the journal have their places already
        for n, f in hidden:
            if k == catalog_key(2, u16(n)): recs[i] = (k, r[:88] + f.pack() + r[168:])
    recs.sort(key=lambda x: (x[0][:4], x[0][6:])); attrs.sort(key=lambda x: (x[0][2:6], x[0][12:]))

    def put(fork, data, whole=None):
        nonlocal used
        at = start + fork.extents[0][0] * B
        whole = whole or fork.blocks * B
        if len(data) < whole: data = data + bytes(min(whole - len(data), -len(data) % (1 << 20)))
        for o in range(0, len(data), 1 << 22): dev.write(at + o, data[o:o + (1 << 22)])
        for o in range(len(data), whole, 1 << 22): dev.write(at + o, bytes(min(1 << 22, whole - o)))
        used += whole

    dev.write(start, bytes(1024))
    put(info, struct.pack('>I32sQQ', 5, b'', log.extents[0][0] * B, journal))   # 5: on this volume, the kernel has to set it up
    put(log, b'')
    put(extents, build_tree([], 4096, size_extents // 4096, 10, 2, extents.clump))
    put(attributes, build_tree(attrs, 8192, size_attributes // 8192, 266, 6, attributes.clump, fill=0.8))
    put(catalog, build_tree(recs, 8192, size_catalog // 8192, 516, 6, catalog.clump, 0xBC, 0.8))
    for fork, source in contents:
        at = start + fork.extents[0][0] * B
        for get, n in source:
            data = get()
            if len(data) != n: raise Broken('a file could not be read')
            dev.write(at, data + bytes(-n % B)); at += n
        used += fork.blocks * B
    bits = bytearray(size_bitmap)
    set_bits(bits, 0, next_block, 1); set_bits(bits, total - 1, 1, 1)
    put(bitmap, bytes(bits))
    t = now()
    head = struct.pack(HEADER, b'HX', 5, 1 << 31 | JOURNALED | UNMOUNTED, b'HFSJ', info.extents[0][0], t, t, 0, t, files, folders, B, total,
                       total - next_block - 1, next_block, 65536, 65536, cnid, 1, 1, bytes(24) + os.urandom(8))
    head += b''.join(f.pack() for f in (bitmap, extents, catalog, attributes, Fork()))
    dev.write(start + length - 1024, head); dev.write(start + 1024, head)
    return used


# ---------------------------------------------------------------------------------------------------------------- changes to a volume
def prepare_system(volume):
    """The partitions are numbered from 2 on the card, so /etc/fstab changes; without Setup.app iOS starts at the home screen (D-036). The files of
    the catalog and of the attributes are written again, nothing else moves."""
    v = volume
    tree = Reader(v)
    cat, att = v.read(v.catalog), v.read(v.attributes_file)
    number = lambda r: struct.unpack('>I', r[8:12])[0]
    fstab, setup, applications = tree.find('/private/etc/fstab'), tree.find('/Applications/Setup.app'), tree.find('/Applications')

    raw = [d for n, d in tree.attributes.get(number(fstab), ()) if n == u16('com.apple.decmpfs')]
    if not raw or raw[0][16:24] != b'fpmc' + struct.pack('<I', 3): raise Broken('/etc/fstab is not packed as expected')
    size = struct.unpack('>I', raw[0][12:16])[0]
    packed = raw[0][32:16 + size]
    text = zlib.decompress(packed) if packed[0] != 0xFF else packed[1:]
    new = text.replace(b'/dev/disk0s2 ', b'/dev/disk0s3 ').replace(b'/dev/disk0s1 ', b'/dev/disk0s2 ')
    if text.count(b'/dev/disk0s') != 2 or new == text: raise Broken('/etc/fstab is not as expected')
    value = b'fpmc' + struct.pack('<IQ', 3, len(new)) + zlib.compress(new, 9)
    changed = raw[0][:12] + struct.pack('>I', len(value)) + value
    fstab_key = attribute_key(number(fstab), u16('com.apple.decmpfs'))

    old, off = u16('Setup.app'), u16('Setup.app.off')
    recs, renamed = [], 0
    for key, data in records(cat):
        if key == catalog_key(number(applications), old): key = catalog_key(number(applications), off); renamed += 1
        elif key == catalog_key(number(setup), b''): data = data[:8] + struct.pack('>H', len(off) // 2) + off; renamed += 1
        recs.append((key, data))
    if renamed != 2: raise Broken('Setup.app is not as expected')
    recs.sort(key=lambda x: (x[0][:4], x[0][6:]))
    attrs = [(k, changed if k == fstab_key else d) for k, d in records(att)]
    for fork, content, r in ((v.catalog, cat, recs), (v.attributes_file, att, attrs)):
        size, max_key, nodes = struct.unpack('>HHI', content[32:40])
        clump, _, compare, flags = struct.unpack('>IBBI', content[46:56])
        b = build_tree(r, size, nodes, max_key, flags, clump, compare)
        v.write(fork, b + bytes(len(content) - len(b)))
    return new.decode()


def grow(volume, length):
    """The volume gets the length (in bytes) of its partition, which has been made larger. The order of the writes: until the header is written, the
    old volume is as it was."""
    v = volume
    old_total, B = v.total, v.block
    total = length // B
    if total <= old_total: raise Broken('nothing to gain')
    bits = bytearray(v.read(v.allocation))
    fork, need = v.allocation, (total + 7) // 8
    if need > len(bits):
        blocks = (need + B - 1) // B
        bits += bytes(blocks * B - len(bits))
        for at, n in fork.extents: set_bits(bits, at, n, 0)
        fork = Fork(); fork.size, fork.clump, fork.blocks, fork.extents = blocks * B, blocks * B, blocks, [(old_total, blocks)]
        set_bits(bits, old_total, total - old_total, 0); set_bits(bits, old_total, blocks, 1)
    else: set_bits(bits, old_total, total - old_total, 0)
    set_bits(bits, old_total - 1, 1, 0); set_bits(bits, total - 1, 1, 1)        # the last block belongs to the second header
    v.length, v.total, v.free = length, total, total - ones(bits, total)
    v.allocation = fork
    v.header[0x70:0xC0] = fork.pack()
    v.set(44, 'I', v.total); v.set(48, 'I', v.free)
    v.write(fork, bytes(bits))
    v.write_alternate(); v.write_header()
    return v.free * B


def _sum(data):
    c = 0
    for b in data: c = ((c << 8) ^ (c + b)) & 0xFFFFFFFF
    return ~c & 0xFFFFFFFF


def replay(volume):
    """What the kernel does with a journal when it mounts a volume that was not unmounted (replay_journal in xnu), with the same checks. Afterwards the
    journal is marked as to be set up again. Returns the number of blocks written."""
    v = volume
    if not v.attributes & JOURNALED: return 0
    info = v.dev.read(v.start + v.journal_info * v.block, 512)
    flags, _, at, size = struct.unpack('>I32sQQ', info[:52])
    if flags & 4: return 0
    if not flags & 1: raise Broken('the journal is on another disk')
    log = v.dev.read(v.start + at, size)
    order = '<' if log[:4] == b'xLNJ' else '>'
    magic, endian, first, end, jsize, hsize, _, unit = struct.unpack(order + 'IIqqqiii', log[:44])
    if magic != 0x4A4E4C78 or endian != 0x12345678 or jsize != size or not 512 <= unit <= 4096 or not 0 < hsize <= size or not unit <= first <= size or not unit <= end <= size:
        raise Broken('the header of the journal is damaged')
    first, end = (unit if x == size else x for x in (first, end))

    def take(o, n):
        if o + n <= size: return log[o:o + n], o + n if o + n < size else unit
        k = size - o
        return log[o:] + log[unit:unit + n - k], unit + n - k

    complete, open_, here, last, beyond, walked = [], [], first, 0, False, 0        # open_: the transaction that is being read
    while first != end and walked <= 2 * size:
        try:
            head, o = take(here, hsize)
            most, count, used, check, what = struct.unpack(order + 'HHiIi', head[:16])
            sequence = struct.unpack(order + 'I', head[28:32])[0]
            if _sum(head[:8] + bytes(4) + head[12:32]) != check:
                if beyond: break                                # behind the end there may be more, or old things
                raise Broken('a header in the journal is damaged')
            if last and sequence and sequence not in (last, last + 1): break
            if beyond and not sequence: break
            last = sequence
            if not 0 < count <= most or 16 + 16 * count > hsize or used <= 0: raise Broken('an entry of the journal is damaged')
            if what & 2: complete += open_; open_ = []
            for i in range(1, count):
                number, n, check = struct.unpack(order + 'qiI', head[16 + 16 * i:32 + 16 * i])
                if number < -1 or not 0 <= n <= size: raise Broken('an entry of the journal is damaged')
                data, o = take(o, n)
                if number == -1: continue
                if what & 1 and check and _sum(data) != check: raise Broken('a block in the journal is damaged')
                if number * unit + n > v.length: raise Broken('the journal writes behind the end')
                open_.append((number * unit, data))
            here += used; walked += used
            if here >= size: here = here % size + unit
            beyond = beyond or here == end
        except Broken:
            if not complete: raise
            open_ = []; break                                   # as the kernel: what was complete before is good
    writes = complete + open_
    for o, data in writes: v.dev.write(v.start + o, data)       # in order: a later one is the newer one
    v.dev.write(v.start + v.journal_info * v.block, struct.pack('>I', flags | 4) + info[4:])
    v.__init__(v.dev, v.start, v.length)
    return len(writes)
