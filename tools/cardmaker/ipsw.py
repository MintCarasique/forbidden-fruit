"""The system partition out of an IPSW: unzip, decrypt (encrcdsa, AES-128-CBC in pieces of 512 bytes), unpack (UDIF). No other program is needed;
AES comes from Windows (bcrypt.dll) or from OpenSSL's libcrypto."""
import bz2, ctypes, ctypes.util, hashlib, hmac, os, plistlib, re, struct, sys, zipfile, zlib
from concurrent.futures import ThreadPoolExecutor

BUILD, VERSION, PRODUCT = '10B329', '6.1.3', 'iPhone3,1'


class Problem(Exception):
    """Something the user has to know; the text is for them."""


class Aes:
    """AES-128 ECB, decryption only, whole blocks."""
    def __init__(self, key):
        self.windows = sys.platform == 'win32'
        if self.windows:
            self.lib = ctypes.WinDLL('bcrypt')
            alg, self.key = ctypes.c_void_p(), ctypes.c_void_p()
            mode = 'ChainingModeECB'
            self._check(self.lib.BCryptOpenAlgorithmProvider(ctypes.byref(alg), ctypes.c_wchar_p('AES'), None, 0))
            self._check(self.lib.BCryptSetProperty(alg, ctypes.c_wchar_p('ChainingMode'), ctypes.c_wchar_p(mode), 2 * len(mode) + 2, 0))
            self._check(self.lib.BCryptGenerateSymmetricKey(alg, ctypes.byref(self.key), None, 0, key, len(key), 0))
        else:
            self.lib = ctypes.CDLL(ctypes.util.find_library('crypto'))
            self.lib.EVP_CIPHER_CTX_new.restype = self.lib.EVP_aes_128_ecb.restype = ctypes.c_void_p
            self.key = key

    @staticmethod
    def _check(status):
        if status: raise OSError('bcrypt: %08x' % (status & 0xFFFFFFFF))

    def decrypt(self, data):
        out = ctypes.create_string_buffer(len(data) + 32)
        if self.windows:
            done = ctypes.c_ulong()
            self._check(self.lib.BCryptDecrypt(self.key, data, len(data), None, None, 0, out, len(data), ctypes.byref(done), 0))
        else:
            ctx, done = ctypes.c_void_p(self.lib.EVP_CIPHER_CTX_new()), ctypes.c_int()
            ok = self.lib.EVP_DecryptInit_ex(ctx, ctypes.c_void_p(self.lib.EVP_aes_128_ecb()), None, self.key, None)
            self.lib.EVP_CIPHER_CTX_set_padding(ctx, 0)
            ok = ok and self.lib.EVP_DecryptUpdate(ctx, out, ctypes.byref(done), data, len(data))
            self.lib.EVP_CIPHER_CTX_free(ctx)
            if not ok: raise OSError('libcrypto: decryption failed')
        return out.raw[:len(data)]


class EncryptedImage:
    """encrcdsa, version 2: read(offset, length) of what is inside."""
    def __init__(self, f, key_hex):
        self.f = f
        key_hex = re.sub(r'\s', '', key_hex)
        if not re.fullmatch('[0-9a-fA-F]{72}', key_hex):
            raise Problem('The key of the system image has 72 digits (0-9, a-f).')
        raw = bytes.fromhex(key_hex)
        f.seek(0); head = f.read(0x48)
        if head[:8] != b'encrcdsa' or struct.unpack('>I', head[8:12])[0] != 2:
            raise Problem('The system image in this IPSW is not of the expected kind.')
        self.piece, self.size, self.start = struct.unpack('>IQQ', head[0x34:0x48])
        self.aes, self.mac = Aes(raw[:16]), hmac.new(raw[16:], b'', hashlib.sha1)

    def _iv(self, n):
        m = self.mac.copy(); m.update(struct.pack('>I', n)); return m.digest()[:16]

    def read(self, at, n):
        first, end = at // self.piece, min(at + n, self.size)
        last = (end + self.piece - 1) // self.piece
        self.f.seek(self.start + first * self.piece)
        data = self.f.read((last - first) * self.piece)
        data += bytes(-len(data) % 16)
        chain = bytearray(16) + bytearray(data[:-16])           # what CBC adds: the block before, or the vector of the piece
        for i in range(first, last):
            chain[(i - first) * self.piece:(i - first) * self.piece + 16] = self._iv(i)
        plain = (int.from_bytes(self.aes.decrypt(data), 'little') ^ int.from_bytes(chain, 'little')).to_bytes(len(data), 'little')
        return plain[at - first * self.piece:end - first * self.piece]


def unpack_udif(image, out, progress):
    """The HFS partition of the disk image into the file out."""
    koly = image.read(image.size - 512, 512)
    if koly[:4] != b'koly':
        raise Problem('The key does not fit this IPSW: the system image cannot be decrypted with it.')
    at, n = struct.unpack('>QQ', koly[0xD8:0xE8])
    base = struct.unpack('>Q', koly[0x18:0x20])[0]
    tables = [t for t in plistlib.loads(image.read(at, n))['resource-fork']['blkx'] if 'Apple_HFS' in (t.get('Name') or t.get('CFName'))]
    if len(tables) != 1: raise Problem('The system image has %d HFS partitions, not one.' % len(tables))
    mish = tables[0]['Data']
    sectors, start = struct.unpack('>QQ', mish[16:32])
    kind, _, crc_want = struct.unpack('>III', mish[0x40:0x4C])
    runs = [struct.unpack('>IIQQQQ', mish[0xCC + 40 * i:0xF4 + 40 * i]) for i in range(struct.unpack('>I', mish[0xC8:0xCC])[0])]

    def one(run, data):
        what, want = run[0], run[3] * 512
        if what == 0x80000005: data = zlib.decompress(data)
        elif what == 0x80000006: data = bz2.decompress(data)
        elif what in (0, 2): data = bytes(want)
        elif what != 1: raise Problem('The system image is packed in a way that is not known here (%08x).' % what)
        if len(data) != want: raise Problem('The system image is damaged (sector %d).' % run[2])
        return data

    crc = done = 0
    out.seek(0)
    with ThreadPoolExecutor() as pool:
        waiting = []
        for run in runs + [None]:
            if run and run[0] in (0xFFFFFFFF, 0x7FFFFFFE): continue
            if run:
                if run[2] != done + sum(r[3] for r, _ in waiting): raise Problem('The system image has a gap at sector %d.' % run[2])
                waiting.append((run, pool.submit(one, run, image.read(base + start + run[4], run[5]) if run[0] not in (0, 2) else b'')))
            while waiting and (not run or len(waiting) > 32):
                r, job = waiting.pop(0)
                data = job.result(); out.write(data); done += r[3]
                if r[0] != 2: crc = zlib.crc32(data, crc)       # what is only left out does not count
            progress(done / sectors)
    if done != sectors or kind == 2 and crc != crc_want: raise Problem('The system image is damaged: the checksum is wrong.')
    return sectors * 512


def read_key(text_or_file):
    """72 digits, or a file with a line ROOTFS_KEY=... (as tools/extract-rootfs.sh reads it)."""
    if os.path.isfile(text_or_file):
        m = re.search(r'^ROOTFS_KEY=([0-9a-fA-F]{72})\s*$', open(text_or_file, encoding='utf8', errors='replace').read(), re.M)
        if not m: raise Problem('There is no line ROOTFS_KEY=<72 digits> in %s.' % text_or_file)
        return m[1]
    return text_or_file.strip()


def look(path):
    """The name of the system image, after making sure that it is the IPSW this port is made for."""
    try:
        with zipfile.ZipFile(path) as z:
            m = plistlib.loads(z.read('BuildManifest.plist'))
            name = m['BuildIdentities'][0]['Manifest']['OS']['Info']['Path']
            z.getinfo(name)
    except (OSError, KeyError, IndexError, zipfile.BadZipFile, plistlib.InvalidFileException):
        raise Problem('This is not an IPSW, or it is damaged: %s' % path)
    if m.get('ProductBuildVersion') != BUILD or PRODUCT not in m.get('SupportedProductTypes', []):
        raise Problem('This IPSW is iOS %s (%s) for %s. The port needs iOS %s (%s) for %s.' % (m.get('ProductVersion'), m.get('ProductBuildVersion'),
                      ', '.join(m.get('SupportedProductTypes', [])), VERSION, BUILD, PRODUCT))
    return name


def system_partition(path, key, folder, progress):
    """Writes folder/system.hfs and returns its name. progress(0..1)"""
    name, key = look(path), read_key(key)
    packed, plain = os.path.join(folder, 'system.dmg'), os.path.join(folder, 'system.hfs')
    try:
        with zipfile.ZipFile(path) as z, z.open(name) as s, open(packed, 'wb') as d:
            total, done = z.getinfo(name).file_size, 0
            while b := s.read(1 << 22):
                d.write(b); done += len(b); progress(0.3 * done / total)
        with open(packed, 'rb') as f, open(plain, 'wb') as out:
            unpack_udif(EncryptedImage(f, key), out, lambda x: progress(0.3 + 0.7 * x))
    except zipfile.BadZipFile:
        raise Problem('The IPSW is damaged: a checksum is wrong.')
    finally:
        if os.path.exists(packed): os.remove(packed)
    return plain
