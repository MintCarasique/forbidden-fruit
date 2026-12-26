"""Memory cards under Windows: find them, and write to one of them. A disk that Windows runs from, and any disk that is not a removable one or in a card
reader, is never offered."""
import ctypes, os, string, struct, sys, time
from ctypes import wintypes

MOST = 2 << 40
BUSES = {7: 'USB', 12: 'SD', 13: 'MMC'}
if sys.platform == 'win32':
    k32 = ctypes.WinDLL('kernel32', use_last_error=True)
    k32.CreateFileW.restype = k32.FindFirstVolumeW.restype = wintypes.HANDLE
    k32.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
    k32.DeviceIoControl.argtypes = [wintypes.HANDLE, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD), ctypes.c_void_p]
    k32.CloseHandle.argtypes = [wintypes.HANDLE]
    k32.SetFilePointerEx.argtypes = [wintypes.HANDLE, ctypes.c_longlong, ctypes.c_void_p, wintypes.DWORD]
    k32.ReadFile.argtypes = k32.WriteFile.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD, ctypes.POINTER(wintypes.DWORD), ctypes.c_void_p]
    k32.FindNextVolumeW.argtypes = [wintypes.HANDLE, wintypes.LPWSTR, wintypes.DWORD]
    k32.FindVolumeClose.argtypes = [wintypes.HANDLE]
    k32.FlushFileBuffers.argtypes = [wintypes.HANDLE]
    k32.VirtualAlloc.restype = ctypes.c_void_p
    k32.VirtualAlloc.argtypes = [ctypes.c_void_p, ctypes.c_size_t, wintypes.DWORD, wintypes.DWORD]
NONE = ctypes.c_void_p(-1).value
QUERY, GEOMETRY, NUMBER, LAYOUT = 0x2D1400, 0x700A0, 0x2D1080, 0x70140
LOCK, DISMOUNT = 0x90018, 0x90020


def _open(name, access=0, flags=0):
    h = k32.CreateFileW(name, access, 3, None, 3, flags, None)
    return None if h in (NONE, None) else h


def _ask(h, code, data=b'', room=1024):
    out, n = ctypes.create_string_buffer(room), wintypes.DWORD()
    return out.raw[:n.value] if k32.DeviceIoControl(h, code, data, len(data), out, room, ctypes.byref(n), None) else None


def _volumes():
    """{disk number: [volume names]} and {disk number: [letters]}"""
    names, letters = {}, {}
    buf = ctypes.create_unicode_buffer(300)
    find = k32.FindFirstVolumeW(buf, 300)
    todo = []
    while find not in (NONE, None):
        todo.append((buf.value.rstrip('\\'), names))
        if not k32.FindNextVolumeW(find, buf, 300): k32.FindVolumeClose(find); break
    todo += [('\\\\.\\%s:' % c, letters) for i, c in enumerate(string.ascii_uppercase) if k32.GetLogicalDrives() >> i & 1]
    for name, into in todo:
        h = _open(name)
        if not h: continue
        r = _ask(h, NUMBER); k32.CloseHandle(h)
        if r and struct.unpack('<I', r[:4])[0] == 7: into.setdefault(struct.unpack('<I', r[4:8])[0], []).append(name)
    return names, {d: [n[4:] for n in v] for d, v in letters.items()}


class Disk:
    def __init__(self, number, size, bus, model, letters):
        self.number, self.size, self.bus, self.model, self.letters = number, size, bus, model, letters

    def __str__(self):
        return '%.1f GB  %s  (%s%s, disk %d)' % (self.size / 1e9, self.model or 'card', self.bus, ', ' + ' '.join(self.letters) if self.letters else '', self.number)

    def same(self, other): return str(self) == str(other)


def disks():
    names, letters = _volumes()
    system = os.environ.get('SystemDrive', 'C:').upper()
    out = []
    for n in range(64):
        h = _open('\\\\.\\PhysicalDrive%d' % n)
        if not h: continue
        d, g = _ask(h, QUERY, struct.pack('<III', 0, 0, 0)), _ask(h, GEOMETRY)
        k32.CloseHandle(h)
        if not d or not g: continue
        removable, bus = d[10], struct.unpack('<I', d[28:32])[0]
        size = struct.unpack('<Q', g[24:32])[0]
        text = lambda o: d[o:].split(b'\0')[0].decode('latin1').strip() if o else ''
        model = ' '.join(filter(None, map(text, struct.unpack('<II', d[12:20]))))
        if bus not in BUSES or not (removable or bus in (12, 13)) or not 0 < size <= MOST or system in letters.get(n, []): continue
        out.append(Disk(n, size, BUSES[bus], model, letters.get(n, [])))
    return out


class Card:
    """The whole card, opened for reading and writing. Windows lets go of its volumes first; as long as one of them is in use, nothing is written."""
    UNIT = 4096
    ROOM = 1 << 22

    def __init__(self, disk, write=True):
        now = [d for d in disks() if d.same(disk)]
        if len(now) != 1: raise OSError('The card is not there any more, or it is another one.')
        self.size, self.locked, self.h = disk.size, [], None
        try:
            if write:
                for name in _volumes()[0].get(disk.number, []):
                    v = _open(name, 0xC0000000)
                    if not v: raise ctypes.WinError(ctypes.get_last_error())
                    self.locked.append(v)
                    for _ in range(20):                         # the Explorer and virus scanners let go after a moment
                        if (free := _ask(v, LOCK)) is not None: break
                        time.sleep(0.25)
                    if free is None: raise OSError('A program is using the card (%s). Close it and try again.' % ' '.join(disk.letters))
                    _ask(v, DISMOUNT)
            self.h = _open('\\\\.\\PhysicalDrive%d' % disk.number, 0xC0000000 if write else 0x80000000, 0xA0000000 if write else 0x20000000)
            if not self.h: raise ctypes.WinError(ctypes.get_last_error())
            self.buffer = k32.VirtualAlloc(None, self.ROOM, 0x3000, 4)
        except BaseException:
            self.close(); raise

    def _go(self, call, at, n):
        done = wintypes.DWORD()
        if not k32.SetFilePointerEx(self.h, at, None, 0) or not call(self.h, self.buffer, n, ctypes.byref(done), None): raise ctypes.WinError(ctypes.get_last_error())
        if done.value != n: raise OSError('The card stopped at %d.' % at)

    def _pieces(self, at, n):
        end = at + n
        while at < end:
            a = at // self.UNIT * self.UNIT
            b = min(self.size, -(-end // self.UNIT) * self.UNIT, a + self.ROOM)
            stop = min(end, b)
            yield a, b - a, at - a, stop - at
            at = stop

    def read(self, at, n):
        if at < 0 or at + n > self.size: raise OSError('outside of the card')
        out = []
        for a, whole, skip, part in self._pieces(at, n):
            self._go(k32.ReadFile, a, whole); out.append(ctypes.string_at(self.buffer + skip, part))
        return b''.join(out)

    def write(self, at, data):
        if at < 0 or at + len(data) > self.size: raise OSError('outside of the card')
        done = 0
        for a, whole, skip, part in self._pieces(at, len(data)):
            if part != whole: self._go(k32.ReadFile, a, whole)
            ctypes.memmove(self.buffer + skip, data[done:done + part], part)
            self._go(k32.WriteFile, a, whole); done += part

    def flush(self): k32.FlushFileBuffers(self.h)

    def close(self):
        if self.h: k32.FlushFileBuffers(self.h); _ask(self.h, LAYOUT); k32.CloseHandle(self.h); self.h = None
        for v in self.locked: k32.CloseHandle(v)
        self.locked = []


def is_admin(): return bool(ctypes.windll.shell32.IsUserAnAdmin())


def as_admin(arguments):
    """Starts the program again with the rights to write to a disk. False: the user said no."""
    import subprocess
    exe = sys.executable
    gui = os.path.join(os.path.dirname(exe), 'pythonw.exe')
    return ctypes.windll.shell32.ShellExecuteW(None, 'runas', gui if os.path.exists(gui) else exe, subprocess.list2cmdline(arguments), None, 1) > 32
