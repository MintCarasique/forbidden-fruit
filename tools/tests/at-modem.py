#!/usr/bin/env python3
"""at-modem.py HOST:PORT [seconds] [pin] - plays the terminal of the phone's modem for the QEMU lab (run-lab-qemu.sh with AT=<port>, galaxys_modem=8).

It answers as the real one did in phone run 0185 (docs/hw/logs/phone-ios6-0185-modem.log), its multiplexer (3GPP TS 27.010, basic option)
included. The SIM card and the network are invented: test network 001 01, test number of a phone. With "pin" the card wants its PIN first:
1234. It never answers where the real one did not, and says every new command once."""
import re, socket, sys, time

HOST, PORT = sys.argv[1].rsplit(':', 1); END = time.time() + float(sys.argv[2] if len(sys.argv) > 2 else 300)
locked = 'pin' in sys.argv[3:]; T0 = time.time()
say = lambda *a: print('%6.1f' % (time.time() - T0), *a, flush=True)
while True:
    try: port = socket.create_connection((HOST, int(PORT)), 5); break
    except OSError:
        if time.time() > END: sys.exit('no phone')
        time.sleep(0.5)
port.settimeout(0.2); port.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); say('modem connected')

UNKNOWN = '+xdrv +xciph +xsigstr +xpow +xsms +xdns +xgauth +xlock +xcellinfo +xdatachannel? +xdev +xmux +xtdev +xlgexti +xencr'.split()
SILENT = '+xemc=1 +xtrlev=1 +xcfc'.split()
WANT_PIN = '+csq +xcops +cops? +clip +ccwa +cnap +cusd +csvm +cpbs +cgatt +cgdcont +cgdata +cgact +xpincnt +xcspaging +cnum +cimi'.split()
CONST = {
    'i': 'XMM6180', '+cgmi': 'Infineon', '+cgmm': 'XMM6180', '+cgmr': 'I9000LAB', '+cgsn': '004999010640000', '+cimi': '001010123456789', '+xsimstate?': '+XSIM: %(sim)d', '+creg?': '+CREG: 2,%(reg)s',
    '+cgreg?': '+CGREG: 2,%(reg)s', '+csq': '+CSQ: 21,99', '+cops?': '+COPS: 0,0,"Lab",2', '+xcops=7': '+XCOPS: 7,"",3', '+xcops=10': '+XCOPS: 10,"001","01"', '+cpin?': '+CPIN: %(pin)s',
    '+cfun?': '+CFUN : 1 0', '+cgatt?': '+CGATT: 1', '+ccid': '+CCID: "8900100000000000000"', '+cnum': '+CNUM: "","+10000000000",145', '+xpincnt': '+XPINCNT: 3, 3, 10, 10', '+csca?': '+CSCA: "+10000000001",145',
}
quiet, typed, text, seen, wants, oper, muxed = {}, {}, {}, {}, {}, {}, False
later = []


def check(data):
    c = 0xFF
    for b in data:
        c ^= b
        for _ in range(8): c = c >> 1 ^ (0xE0 if c & 1 else 0)
    return 0xFF - c


def frame(line, kind, data=b'', command=False):
    head = bytes([line << 2 | 1 | (2 if command else 0), kind]) + (bytes([len(data) << 1 | 1]) if len(data) < 128 else bytes([len(data) << 1 & 0xFF, len(data) >> 7]))
    port.sendall(b'\xf9' + head + data + bytes([check(head), 0xF9]))


def out(line, t):
    t = t.encode('latin-1')
    if not muxed: port.sendall(t); return
    for i in range(0, len(t), 1400): frame(line, 0xEF, t[i:i + 1400])


def news(name, t):
    for line in wants.get(name, ()): out(line, '\r\n%s\r\n' % t)


def values(): return dict(sim=1 if locked else 7, pin='SIM PIN' if locked else 'READY', reg='2' if locked else '1,"0001","00000001"')


def registered(after): later.append((time.time() + after, lambda: (news('+creg', '+CREG: ' + values()['reg']), news('+cgreg', '+CGREG: ' + values()['reg']))))


def one(line, c):
    """None: no answer at all; else (text, result)"""
    global locked
    if c in SILENT: return None
    if any(c.startswith(u) for u in UNKNOWN): return '', 'ERROR'
    if c.startswith('+cpin='):
        if not locked or c != '+cpin="1234"': return '', '+CME ERROR: 16'
        locked = False; say('PIN right')
        later.append((time.time() + 1, lambda: (news('+xsimstate', '+XSIM: 7'),))); registered(3)
        return '', 'OK'
    if locked and any(c.startswith(w) for w in WANT_PIN): return '', '+CME ERROR: 11'
    m = re.match(r'(\+\w+)=', c)
    if m:
        wants.setdefault(m[1], set()).add(line)
        if m[1] == '+xsimstate': later.append((time.time() + 0.1, lambda: news('+xsimstate', '+XSIM: %(sim)d' % values())))
        if m[1] in ('+creg', '+cgreg') and not locked: registered(3)
        if c == '+cops=0': say('+cops=0 reached the modem')       # the real one lost the network
        if c == '+cfun=4': later.append((time.time() + 0.5, lambda: (news('+creg', '+CREG: 0'), news('+cgreg', '+CGREG: 0'))))
        if c == '+cfun=1' and not locked: later.append((time.time() + 1, lambda: news('+xsimstate', '+XSIM: 7'))); registered(4)
        if m[1] == '+clck' and re.search(r',2(,|$)', c): return '+CLCK: %d' % (locked and '"sc"' in c), 'OK'
        if m[1] == '+xmer' and not locked: later.append((time.time() + 0.5, lambda: news('+xmer', '+XCIEV: 5,')))
    if m and c.startswith('+cops=3,'): oper['format'] = c[8:]
    if re.match(r'\+xcops=\d,', c): return '', 'ERROR'
    if c == '+cops?' and oper.get('format') != '0': return '+COPS: 0,2,"00101",2', 'OK'
    if c.startswith('+cusd=1,'): later.append((time.time() + 2, lambda: news('+cusd', '+CUSD: 0,"Lab",15')))
    for name, a in CONST.items():
        if c == name: return a % values(), 'OK'
    if c.startswith('+crsm') or c.startswith('+csim'): return '+CRSM: 106,130', 'OK'
    return '', 'OK'


def command(line, t):
    global muxed
    low = t.lower()
    if low not in seen: say('line %d: %s' % (line, re.sub(r'(?i)(cpin|clck|cpwd)=.*', r'\1=#', t)))
    seen[low] = seen.get(low, 0) + 1
    if not low.startswith('at'): return
    low = low[2:]
    if low.startswith('e'):
        quiet[line] = low.startswith('e0'); out(line, '\r\nOK\r\n')
        return
    if low.startswith('+cmux='): out(line, '\r\nOK\r\n'); muxed = True; quiet.clear(); typed.clear(); say('multiplexer'); return
    if low.startswith('d') and low.endswith('#'): out(line, '\r\nERROR\r\n'); return
    if low.startswith('d'): out(line, '\r\nNO CARRIER\r\n'); return
    parts, quoted, cut = [], False, 0
    for i, ch in enumerate(low + ';'):
        if ch == '"': quoted = not quoted
        if ch == ';' and not quoted: parts.append(low[cut:i]); cut = i + 1
    for p in parts:
        a = one(line, p)
        if a is None: say('silent'); return
        if a[0]: out(line, '\r\n%s\r\n' % a[0])
        if a[1] != 'OK': out(line, '\r\n%s\r\n' % a[1]); return
    out(line, '\r\nOK\r\n')


def heard(line, data):
    if not quiet.get(line): out(line, data.decode('latin-1'))
    t = typed.get(line, '') + data.decode('latin-1')
    while '\r' in t:
        c, t = t.split('\r', 1)
        if c.strip(): command(line, c.strip())
    typed[line] = t


raw = b''
while time.time() < END:
    for due in [x for x in later if x[0] <= time.time()]: later.remove(due); due[1]()
    try: d = port.recv(4096)
    except socket.timeout: continue
    except OSError: break
    if not d: break
    if 0 in d and not muxed: d = d[d.rindex(0) + 1:]; quiet.clear(); typed.clear(); say('terminal opened again')
    raw += d
    while raw:
        if not muxed: r, raw = raw, b''; heard(0, r); continue
        while raw[:2] == b'\xf9\xf9': raw = raw[1:]
        if raw[0] != 0xF9: raw = raw[1:]; continue
        if len(raw) < 6: break
        head = 3 if raw[3] & 1 else 4
        n = raw[3] >> 1 if raw[3] & 1 else raw[3] >> 1 | raw[4] << 7
        if len(raw) < 1 + head + n + 2: break
        h, data, c = raw[1:1 + head], raw[1 + head:1 + head + n], raw[1 + head + n]
        raw = raw[1 + head + n + 1:]
        if check(h) != c: say('a frame with a wrong check'); continue
        line, kind = h[0] >> 2, h[1]
        if kind == 0x3F: frame(line, 0x73); continue
        if kind != 0xEF: say('frame kind %02x' % kind); continue
        if line: heard(line, data)
        elif data[:1] == b'\xc3': muxed = False; raw = b''; say('multiplexer ends')
        elif data[:1] == b'\xe3': frame(0, 0xEF, b'\xe1' + data[1:])
say('end: %d different commands; asked most: %s' % (len(seen), ', '.join('%s %d' % (re.sub(r'(?i)(cpin|clck|cpwd)=.*', r'\1=#', k), v) for k, v in sorted(seen.items(), key=lambda x: -x[1])[:12])))
