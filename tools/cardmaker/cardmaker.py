#!/usr/bin/env python3
"""The memory card for the port, from an IPSW, without any other program (Windows, Python 3.10 or newer).

  python tools/cardmaker/cardmaker.py                     a window
  python tools/cardmaker/cardmaker.py disks               the cards that are there
  python tools/cardmaker/cardmaker.py install --ipsw FILE --key FILE --booter FILE  (--disk N | --image FILE --size GB)  [--keep]
  python tools/cardmaker/cardmaker.py enlarge  (--disk N | --image FILE)  [--backup FILE]

install writes a new card: everything on it is lost. enlarge keeps everything and gives the data partition the rest of the card.
The key is that of the system image ("Root Filesystem") of the IPSW: a file with a line ROOTFS_KEY=, or its 72 digits. It does not come with this program."""
import argparse, os, sys, threading, time, traceback
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import card, fat, hfs
from ipsw import Problem, look, read_key

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WINDOWS = sys.platform == 'win32'
if WINDOWS: import windisk


def explain(e):
    if isinstance(e, Problem): return str(e)
    if isinstance(e, (OSError, hfs.Broken, fat.Broken)): return '%s: %s' % (type(e).__name__, e) if isinstance(e, OSError) else 'The file system is not as expected: %s.' % e
    return ''.join(traceback.format_exception(e))


def on_card(disk, work):
    c = windisk.Card(disk)
    try: return work(c, c.size)
    finally: c.close()


def newest_booter():
    folder = os.path.join(REPO, 'local', 'booters')
    found = [os.path.join(folder, f) for f in os.listdir(folder) if f.startswith('booter-') and f.endswith('.bin')] if os.path.isdir(folder) else []
    return os.path.normpath(max(found, key=os.path.getmtime)) if found else ''


def gb(n): return '%.1f GB' % (n / 1e9)


# ---------------------------------------------------------------------------------------------------------------- window
def window(start):
    import queue, tkinter as tk
    from tkinter import filedialog, messagebox, ttk
    root = tk.Tk(); root.title('Card for the Galaxy S port'); root.resizable(False, False)
    pad = dict(padx=8, pady=4)
    first = lambda *names: next((os.path.normpath(p) for n in names for p in [os.path.join(REPO, n)] if os.path.exists(p)), '')
    ipsw_dir = os.path.join(REPO, 'local', 'ipsw')
    found = [os.path.join(ipsw_dir, f) for f in sorted(os.listdir(ipsw_dir)) if f.endswith('.ipsw')] if os.path.isdir(ipsw_dir) else []
    values = {'what': tk.StringVar(value='enlarge'), 'ipsw': tk.StringVar(value=os.path.normpath(found[0]) if found else ''),
              'key': tk.StringVar(value=first('local/keys/10B329-iPhone3,1.txt')),
              'booter': tk.StringVar(value=newest_booter())}
    keep, backup = tk.BooleanVar(value=True), tk.BooleanVar(value=True)
    for k, v in start.items():
        if k in values: values[k].set(v)
    cards, events, busy = [], queue.Queue(), [False]

    ttk.Label(root, text='Card').grid(row=0, column=0, sticky='w', **pad)
    choice = ttk.Combobox(root, width=66, state='readonly'); choice.grid(row=0, column=1, sticky='we', **pad)

    def refresh(*_):
        cards[:] = windisk.disks()
        choice['values'] = [str(d) for d in cards]
        if len(cards) == 1: choice.current(0)
        elif not cards: choice.set('No memory card. Put it in and press Refresh.')
        else: choice.set('Choose the card')
    again = ttk.Button(root, text='Refresh', command=refresh); again.grid(row=0, column=2, **pad)

    ttk.Radiobutton(root, text='Enlarge: keep iOS and all data, give the data partition the rest of the card', variable=values['what'], value='enlarge',
                    command=lambda: show()).grid(row=1, column=0, columnspan=3, sticky='w', **pad)
    save = ttk.Checkbutton(root, text='Save a copy of the data partition on this computer first (it holds your data; local/backup)', variable=backup)
    save.grid(row=2, column=0, columnspan=3, sticky='w', padx=30)
    ttk.Radiobutton(root, text='Install: erase the whole card and write iOS from an IPSW', variable=values['what'], value='install',
                    command=lambda: show()).grid(row=3, column=0, columnspan=3, sticky='w', **pad)
    rows = []
    for i, (name, text, kinds) in enumerate((('ipsw', 'IPSW', [('IPSW', '*.ipsw')]), ('key', 'Key', [('Keys', '*.txt'), ('All', '*')]), ('booter', 'Booter', [('Booter', '*.bin')]))):
        a = ttk.Label(root, text=text); a.grid(row=4 + i, column=0, sticky='w', padx=30, pady=2)
        b = ttk.Entry(root, textvariable=values[name], width=68); b.grid(row=4 + i, column=1, sticky='we', **pad)

        def pick(name=name, kinds=kinds):
            f = filedialog.askopenfilename(filetypes=kinds)
            if f: values[name].set(os.path.normpath(f))
        c = ttk.Button(root, text='...', width=4, command=pick); c.grid(row=4 + i, column=2, **pad); rows += [b, c]
    k = ttk.Checkbutton(root, text='Keep the files of the first partition (modem, logs)', variable=keep)
    k.grid(row=7, column=0, columnspan=3, sticky='w', padx=30); rows.append(k)
    status = tk.StringVar(value='')
    ttk.Label(root, textvariable=status, wraplength=620, justify='left').grid(row=8, column=0, columnspan=3, sticky='w', **pad)
    bar = ttk.Progressbar(root, maximum=1000); bar.grid(row=9, column=0, columnspan=2, sticky='we', **pad)
    go = ttk.Button(root, text='Start'); go.grid(row=9, column=2, **pad)

    def show():
        install = values['what'].get() == 'install'
        for w in rows: w.state(['!disabled' if install and not busy[0] else 'disabled'])
        save.state(['!disabled' if not install and not busy[0] else 'disabled'])
        for w in (go, again): w.state(['disabled' if busy[0] else '!disabled'])

    def step(text):
        events.put(('text', text)); last = [-1.0]

        def progress(x):
            if x - last[0] >= 0.002 or x >= 1: last[0] = x; events.put(('bar', x))
        return progress

    def begin():
        if not 0 <= choice.current() < len(cards): return messagebox.showwarning('Card', 'Choose the card first.')
        disk, install, v = cards[choice.current()], values['what'].get() == 'install', {k: x.get() for k, x in values.items()}
        try:
            if install:
                look(v['ipsw']); read_key(v['key'])
                if not os.path.isfile(v['booter']): raise Problem('There is no booter: %s' % v['booter'])
        except Exception as e: return messagebox.showerror('This does not work', explain(e))
        text = ('EVERYTHING on this card will be erased' + (', except the files of its first partition' if keep.get() else '') if install
                else 'The data partition of this card will be made larger. iOS and the data stay') + ':\n\n%s\n\nGo on?' % disk
        if not messagebox.askyesno('Erase the card?' if install else 'Enlarge?', text, icon='warning', default='no'): return
        copy = None
        if not install and backup.get():
            folder = os.path.join(REPO, 'local', 'backup'); os.makedirs(folder, exist_ok=True)
            copy = os.path.join(folder, 'card-data-%s.hfs' % time.strftime('%Y-%m-%d-%H%M%S'))
        busy[0] = True; show()

        def work():
            try:
                if install:
                    n = on_card(disk, lambda c, size: card.install(c, size, v['ipsw'], v['key'], v['booter'], keep.get(), step))
                    text = 'The card is ready: %s for your data.' % gb(n)
                else:
                    a, b = on_card(disk, lambda c, size: card.enlarge(c, size, copy, step))
                    text = 'Done: the data partition had %s and has %s now.' % (gb(a), gb(b)) + ('\nThe copy: %s' % copy if copy else '')
                events.put(('done', text + '\nIf Windows offers to format a drive, say no.'))
            except BaseException as e: events.put(('failed', explain(e)))
        threading.Thread(target=work, daemon=True).start()
    go['command'] = begin

    def pump():
        while not events.empty():
            kind, x = events.get()
            if kind == 'text': status.set(x + ' ...'); bar['value'] = 0
            elif kind == 'bar': bar['value'] = 1000 * x
            else:
                busy[0] = False; show(); status.set(x); bar['value'] = 1000 if kind == 'done' else 0
                (messagebox.showinfo if kind == 'done' else messagebox.showerror)('Card', x); refresh()
        root.after(100, pump)

    def close():
        if not busy[0] or messagebox.askyesno('Stop?', 'The card is being written. If you stop now it will not start. Stop all the same?', icon='warning', default='no'): root.destroy()
    root.protocol('WM_DELETE_WINDOW', close)
    refresh(); show(); pump()
    return root


# ---------------------------------------------------------------------------------------------------------------- command line
def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest='command')
    sub.add_parser('disks')
    for name in ('install', 'enlarge'):
        q = sub.add_parser(name)
        where = q.add_mutually_exclusive_group(required=True)
        where.add_argument('--disk', type=int); where.add_argument('--image')
        if name == 'install':
            for a in ('--ipsw', '--key', '--booter'): q.add_argument(a, required=True)
            q.add_argument('--size', type=float, help='of a new image, in GB (10^9 bytes)'); q.add_argument('--keep', action='store_true')
        else: q.add_argument('--backup')
    a = p.parse_args()
    if not a.command:
        if not WINDOWS: p.error('the window is for Windows; use --image here')
        if not windisk.is_admin():
            if not windisk.as_admin([os.path.abspath(__file__)]): sys.exit('Writing to a card needs the rights of an administrator.')
            return
        try: ctypes_dpi(); window({}).mainloop()
        except Exception as e:                                  # there is no console to print it on
            windisk.ctypes.windll.user32.MessageBoxW(None, explain(e), 'Card', 0x10)
        return
    if a.command == 'disks':
        if not WINDOWS: p.error('only under Windows')
        for d in windisk.disks(): print('%d: %s' % (d.number, d))
        return

    def step(text):
        last = [-1]

        def progress(x):
            if int(20 * x) != last[0]: last[0] = int(20 * x); print('\r%-32s %3d %%' % (text, 100 * x), end='\n' if x >= 1 else '', flush=True)
        return progress

    def work(dev, size):
        if a.command == 'install': print('The card is ready: %s for the data.' % gb(card.install(dev, size, a.ipsw, a.key, a.booter, a.keep, step)))
        else: print('The data partition had %s and has %s now.' % tuple(map(gb, card.enlarge(dev, size, a.backup, step))))
    try:
        if a.image:
            size = int(getattr(a, 'size', None) and a.size * 1e9 or 0) // 512 * 512
            if a.command == 'install' and not a.keep and not size: p.error('a new image needs --size')
            dev = card.File(a.image, size or None)
            try: work(dev, dev.size)
            finally: dev.close()
        else:
            if not WINDOWS: p.error('--disk works only under Windows')
            disk = [d for d in windisk.disks() if d.number == a.disk]
            if not disk: raise Problem('Disk %d is not a memory card. The cards that are there: %s' % (a.disk, '; '.join(map(str, windisk.disks())) or 'none'))
            print(disk[0])
            if input('%s Type the number of the disk to go on: ' % ('EVERYTHING on it will be erased.' if a.command == 'install' else 'Its data partition will be made larger.')).strip() != str(a.disk):
                sys.exit('Nothing was done.')
            on_card(disk[0], work)
    except (Problem, OSError, hfs.Broken, fat.Broken) as e: sys.exit('\n' + explain(e))


def ctypes_dpi():
    import ctypes
    try: ctypes.windll.shcore.SetProcessDpiAwareness(1)
    except OSError: pass


if __name__ == '__main__': main()
