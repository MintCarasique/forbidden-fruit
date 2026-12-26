"""What is on the card, and the two things that can be done to it: write a new one, or make the partition for the data as large as the card allows.

  1  FAT32, 256 MiB     galaxys/booter.bin (U-Boot starts it), the kernel's log, the files of the modem
  2  HFSX, read only    the system of iOS out of the IPSW, 32 MiB larger
  3  HFSX, journaled    /private/var, all the rest of the card"""
import os, plistlib, struct, tempfile, zlib
import fat, hfs, ipsw
from ipsw import Problem

MIB = 1 << 20
FAT_START, FAT_SIZE = MIB, 256 * MIB
LOG = 'galaxys-xnulog.bin'
LEAST = 3 << 30


class Recorder:
    """Writes to a device and remembers the checksum of everything, for a second look."""
    def __init__(self, dev, progress, expected):
        self.dev, self.progress, self.expected, self.done, self.seen = dev, progress, expected, 0, []

    def read(self, at, n): return self.dev.read(at, n)

    def write(self, at, data):
        self.dev.write(at, data); self.seen.append((at, len(data), zlib.crc32(data)))
        self.done += len(data); self.progress(min(1, self.done / self.expected))

    def verify(self, progress):
        """What was written later on the same place counts."""
        self.dev.flush()
        total, done, newer = sum(n for _, n, _ in self.seen), 0, []
        for at, n, crc in reversed(self.seen):
            if not any(a < at + n and at < a + m for a, m in newer) and zlib.crc32(self.dev.read(at, n)) != crc:
                raise Problem('The card does not give back what was written to it (at %d MB). It is worn out or not genuine.' % (at // 10**6))
            if n <= 65536: newer.append((at, n))                # only small pieces are written twice
            done += n; progress(done / total)


def partitions(dev):
    """[(type, start, length)] in bytes, four of them"""
    m = dev.read(0, 512)
    if m[510:] != b'\x55\xAA': return [(0, 0, 0)] * 4
    return [(m[446 + 16 * i + 4], *(512 * x for x in struct.unpack('<II', m[446 + 16 * i + 8:462 + 16 * i]))) for i in range(4)]


def is_ours(dev, size):
    p = partitions(dev)
    return [x[0] for x in p] == [0x0C, 0xAF, 0xAF, 0] and p[0][1] + p[0][2] <= p[1][1] and p[1][1] + p[1][2] <= p[2][1] and p[2][1] + p[2][2] <= size


def write_table(dev, parts, old=None):
    m = bytearray(old or bytes(440) + os.urandom(4) + bytes(68))
    for i, (kind, start, length) in enumerate(parts):
        m[446 + 16 * i:462 + 16 * i] = b'\0\xFE\xFF\xFF' + bytes([kind]) + b'\xFE\xFF\xFF' + struct.pack('<II', start // 512, length // 512)
    m[510:] = b'\x55\xAA'
    dev.write(0, bytes(m))


def data_end(size):
    return min(size, (1 << 32) * 512) // MIB * MIB


def user_data(system):
    """The files of the data partition: /private/var of the system, and what iOS would only know after its first start (D-027, D-028, D-036)."""
    tree = hfs.Reader(system)
    root = tree.take(tree.find('/private/var'))
    folder = root.at('mobile')
    for name in ('Library', 'Preferences'):
        if hfs.u16(name) not in folder.children: folder.children[hfs.u16(name)] = hfs.Item.make(0o040755, 501, 501)
        folder = folder.children[hfs.u16(name)]
    for name, mode, values in (
            ('com.apple.backboardd.plist', 0o100644, {'BKNoWatchdogs': True, 'BKDataMigratorLastSystemVersion': ipsw.BUILD}),
            ('com.apple.purplebuddy.plist', 0o100600, {'SetupDone': True, 'SetupVersion': 3, 'SetupFinishedAllSteps': True})):
        folder.children[hfs.u16(name)] = hfs.Item.make(mode, 501, 501, plistlib.dumps(values, fmt=plistlib.FMT_BINARY))
    return root


class File:
    """An image on the disk of the computer."""
    def __init__(self, path, size=None):
        self.f = open(path, 'r+b' if os.path.exists(path) and size is None else 'w+b')
        if size: self.f.truncate(size)
        self.f.seek(0, 2); self.size = self.f.tell()

    def read(self, at, n):
        self.f.seek(at); b = self.f.read(n)
        if len(b) != n: raise OSError('short read at %d' % at)
        return b

    def write(self, at, data): self.f.seek(at); self.f.write(data)
    def flush(self): self.f.flush()
    def close(self): self.f.close()


def install(dev, size, ipsw_file, key, booter, keep, step):
    """Everything on the card is lost, but for the files of its first partition if keep is set. step(text) gives a function for the progress."""
    if size < LEAST: raise Problem('The card is too small: 4 GB are the least.')
    program = open(booter, 'rb').read()
    if not 1 << 20 <= len(program) <= 56 << 20 or b'galaxys_ios6=1' not in program:
        raise Problem('%s is not a booter for iOS from the card (tools/build-booter-sdcard.sh makes it).' % booter)
    ipsw.look(ipsw_file)
    files = {}
    if keep:
        if not is_ours(dev, size): raise Problem('This card was not written for this port, so there are no files to keep. Switch that off to go on; then EVERYTHING on it is lost.')
        try: files = fat.read_files(dev, partitions(dev)[0][1])
        except (fat.Broken, OSError, struct.error) as e: raise Problem('The files of the first partition cannot be kept: %s.' % e)
    files['galaxys/booter.bin'] = program
    if len(files.get(LOG, b'')) != MIB: files[LOG] = bytes(MIB)

    with tempfile.TemporaryDirectory(prefix='cardmaker-') as folder:
        path = ipsw.system_partition(ipsw_file, key, folder, step('Unpacking iOS'))
        old = os.path.getsize(path)
        new = (old + 32 * MIB + MIB - 1) // MIB * MIB
        with open(path, 'r+b') as f: f.truncate(new)
        image = File(path)
        try:
            system = hfs.Volume(image, 0, old)
            hfs.prepare_system(system)
            hfs.grow(system, new)
            image.flush()
            system = hfs.Volume(image, 0, new)
            root = user_data(system)

            system_start = FAT_START + FAT_SIZE
            data_start = system_start + new
            length = data_end(size) - data_start
            out = Recorder(dev, step('Writing the card'), new + 330 * MIB)
            out.write(0, bytes(MIB))                            # no table: until the end the card is empty, not half ready
            fat.write_partition(out, FAT_START, FAT_SIZE // 512, files, FAT_START // 512)
            for at in range(0, new, 4 * MIB): out.write(system_start + at, image.read(at, min(4 * MIB, new - at)))
            hfs.write_volume(out, data_start, length, root)
            write_table(out, [(0x0C, FAT_START, FAT_SIZE), (0xAF, system_start, new), (0xAF, data_start, length)])
            out.verify(step('Checking the card'))
        finally:
            image.close()
    return length


def enlarge(dev, size, backup, step):
    """The third partition grows to the end of the card. backup: a file for a copy of it, or None. Returns (length before, now)."""
    if not is_ours(dev, size): raise Problem('This card was not written for this port: it has other partitions.')
    parts = partitions(dev)[:3]
    kind, start, old = parts[2]
    new = data_end(size) - start
    try: volume = hfs.Volume(dev, start, old)
    except hfs.Broken as e: raise Problem('The data partition cannot be read: %s. Nothing was changed.' % e)
    old = volume.total * volume.block                           # smaller than the partition if an earlier try was cut short
    if new < old + 16 * MIB: raise Problem('The data partition already reaches to the end of the card.')
    if backup:
        progress = step('Saving the data partition')
        with open(backup, 'wb') as f:
            for at in range(0, old, 4 * MIB):
                f.write(dev.read(start + at, min(4 * MIB, old - at))); progress(min(1, (at + 4 * MIB) / old))
    out = Recorder(dev, step('Making the partition larger'), 24 * MIB)
    try: volume = hfs.Volume(out, start, old); hfs.replay(volume)
    except hfs.Broken as e: raise Problem('The journal of the data partition is damaged: %s. Start the phone once with this card and try again.' % e)
    parts[2] = (kind, start, new)
    write_table(out, parts, dev.read(0, 512))                   # first the partition, then the volume in it
    hfs.grow(volume, new)
    out.verify(step('Checking the card'))
    return old, new
