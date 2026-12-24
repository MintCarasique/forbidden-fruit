#!/usr/bin/env python3
"""bt-chip.py HOST:PORT [seconds] - plays the Bluetooth half of a BCM4329 for the QEMU lab (run-lab-qemu.sh with BT=<port>, galaxys_bt=1).

It takes the firmware, answers HCI commands and, when asked to look around, finds one invented keyboard. Strict where it matters: it
starts only with the firmware of the Galaxy S, notices broken packets, and says every new command once."""
import socket, struct, sys, time

HOST, PORT = sys.argv[1].rsplit(':', 1); END = time.time() + float(sys.argv[2] if len(sys.argv) > 2 else 300)
NEIGHBOUR = bytes.fromhex('0a0000000002'); T0 = time.time()
say = lambda *a: print('%6.1f' % (time.time() - T0), *a, flush=True)
while True:
    try: line = socket.create_connection((HOST, int(PORT)), 5); break
    except OSError:
        if time.time() > END: sys.exit('no phone')
        time.sleep(0.5)
line.settimeout(0.5); line.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); say('chip connected')     # else 80 ms for every answer
state = dict(addr=bytes(6), name=b'BCM4329B1', cls=b'\0\0\0', ram=0, records=0, minidriver=False, launched=0, scan=b'\0'); seen = {}; later = []
def event(code, data): line.sendall(bytes([4, code, len(data)]) + data)
def done(op, *data): event(0x0E, struct.pack('<BH', 1, op) + b''.join(data))
def status(op, s=0): event(0x0F, struct.pack('<BBH', s, 1, op))
OK = b'\0'
FEATURES = bytes.fromhex('ffff8ffe9bff5983')
def command(op, d):
    if op not in seen: say('command %04x, %d bytes' % (op, len(d)))
    seen[op] = seen.get(op, 0) + 1
    if op == 0xFC2E: state.update(minidriver=True, ram=0, records=0); done(op, OK); line.sendall(b'00'); return
    if op == 0xFC4C:
        assert state['minidriver'], 'write to memory without download mode'
        if b'N90' in d or b'37.4 MHz' in d: sys.exit('WRONG FIRMWARE: the one of the iPhone')
        state['mine'] = state.get('mine') or b'38.4 MHz' in d
        state['ram'] += len(d) - 4; state['records'] += 1; done(op, OK); return
    if op == 0xFC4E: say('start: %d bytes in %d records, firmware of the Galaxy S: %s' % (state['ram'], state['records'], state.get('mine'))); state['launched'] += 1; state['minidriver'] = False; done(op, OK); return
    if op in (0xFC19, 0xFC1C, 0xFC61, 0xFFAA): sys.exit('command %04x is for the board of the iPhone' % op)
    if op == 0xFC01: state['addr'] = d; say('address set'); done(op, OK); return
    if op == 0xFC18: say('speed', struct.unpack_from('<I', d, 2)[0]); done(op, OK); return
    if op == 0x0C13: state['name'] = d.split(b'\0')[0]; say('name', state['name']); done(op, OK); return
    if op == 0x0C14: done(op, OK, state['name'].ljust(248, b'\0')); return
    if op == 0x0C24: state['cls'] = d; done(op, OK); return
    if op == 0x0C23: done(op, OK, state['cls']); return
    if op == 0x0C1A: state['scan'] = d; say('visible', d.hex()); done(op, OK); return
    if op == 0x0C19: done(op, OK, state['scan']); return
    if op == 0x1001: done(op, OK, struct.pack('<BHBHH', 4, 0x3FF, 4, 15, 0x4217)); return
    if op == 0x1002: done(op, OK, b'\xff' * 18 + bytes(46)); return
    if op == 0x1003: done(op, OK, FEATURES); return
    if op == 0x1004: done(op, OK, d[:1], b'\0', FEATURES); return
    if op == 0x1005: done(op, OK, struct.pack('<HBHH', 1021, 64, 8, 1)); return
    if op == 0x1009: done(op, OK, state['addr']); return
    if op == 0x0C58: done(op, OK, b'\4'); return                                    # strength of the search
    if op == 0x0401:
        status(op); say('looks around')
        eir = bytes([14]) + b'\x09Lab keyboard ' + bytes([3, 3, 0x24, 0x11])
        later.append((time.time() + 1, 0x2F, bytes([1]) + NEIGHBOUR + b'\1\0' + bytes.fromhex('400500') + b'\0\0' + bytes([0xC8]) + eir.ljust(240, b'\0')))
        later.append((time.time() + 4, 0x01, OK)); return
    if op == 0x0402: later.clear(); done(op, OK); return
    if op == 0x0419: status(op); later.append((time.time() + 0.1, 0x07, OK + d[:6] + b'Lab keyboard'.ljust(248, b'\0'))); return
    if op == 0x0405: status(op); say('wants a connection'); later.append((time.time() + 1, 0x03, b'\x04' + b'\0\0' + d[:6] + b'\1\0')); return
    if op >> 10 == 1: status(op, 1); return
    done(op, OK, bytes(8))

data = b''; noise = 0
while time.time() < END:
    for item in [x for x in later if x[0] <= time.time()]:
        later.remove(item); event(item[1], item[2])
    if hasattr(socket, 'TCP_QUICKACK'): line.setsockopt(socket.IPPROTO_TCP, socket.TCP_QUICKACK, 1)
    try: piece = line.recv(65536)
    except TimeoutError: continue
    except OSError: break
    if not piece: break
    data += piece
    while data:
        kind = data[0]; head = {1: 4, 2: 5, 3: 4}.get(kind)
        if head is None: noise += 1; say('BROKEN: byte %02x between packets' % kind); data = data[1:]; continue
        if len(data) < head: break
        n = data[3] if kind != 2 else data[3] | data[4] << 8
        if len(data) < head + n: break
        packet, data = data[:head + n], data[head + n:]
        if kind == 1: command(packet[1] | packet[2] << 8, packet[4:])
say('chip off: %d kinds of commands, %d broken bytes, started %d times' % (len(seen), noise, state['launched']))
