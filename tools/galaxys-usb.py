#!/usr/bin/env python3
"""The phone at the USB cable (D-083): its log without taking the card out, and the ports of iOS.

  galaxys-usb.py devices                 what is at the cable
  galaxys-usb.py log [-f] [-o FILE]      the kernel's log since the start; -f: go on until Ctrl-C
  galaxys-usb.py info                    asks lockdownd for the version of iOS
  galaxys-usb.py forward LOCAL PORT      127.0.0.1:LOCAL on this computer leads to PORT of the phone
  galaxys-usb.py camera [FILE]           commands for the chip of the camera, one a line (docs/boot-args.md, galaxys_camera bit 64)

It speaks to the usbmux service of this computer: on Windows "Apple Mobile Device Service" (part of iTunes), elsewhere usbmuxd.
--lab HOST:PORT speaks usbmux itself, over the second serial port of the QEMU lab (tools/run-lab-qemu.sh, MUX=PORT).
The log can contain addresses and names of web sites: mask them before publishing it.
"""
import argparse, os, plistlib, socket, struct, sys, threading, time

LOG_PORT, CAMERA_PORT, LOCKDOWN_PORT = 5140, 5141, 62078


def exactly(sock, n):
    data = b''
    while len(data) < n:
        piece = sock.recv(n - len(data))
        if not piece:
            raise ConnectionError('the other side closed the connection')
        data += piece
    return data


class Service:
    """The usbmux service of this computer."""

    def _ask(self, message):
        sock = None
        try:
            if os.name == 'nt':
                sock = socket.create_connection(('127.0.0.1', 27015), 5)
            else:
                sock = socket.socket(socket.AF_UNIX)
                sock.connect('/var/run/usbmuxd')
        except OSError as e:
            sys.exit(f'the usbmux service does not answer ({e}); on Windows start "Apple Mobile Device Service"')
        body = plistlib.dumps(dict(message, ClientVersionString='galaxys-usb', ProgName='galaxys-usb'))
        sock.sendall(struct.pack('<IIII', len(body) + 16, 1, 8, 1) + body)
        length = struct.unpack('<IIII', exactly(sock, 16))[0]
        return sock, plistlib.loads(exactly(sock, length - 16))

    def devices(self):
        sock, answer = self._ask({'MessageType': 'ListDevices'})
        sock.close()
        return [d['Properties'] | {'DeviceID': d['DeviceID']} for d in answer.get('DeviceList', [])
                if d['Properties'].get('ConnectionType', 'USB') == 'USB']

    def connect(self, port):
        found = self.devices()
        # a real iPhone may be at the same computer: ours has a serial number no iPhone has
        ours = [d for d in found if d.get('SerialNumber', '').replace('-', '').startswith('9000900090009000')]
        if not ours:
            sys.exit('the phone is not at the cable' + (f' (but {len(found)} other device(s))' if found else ''))
        sock, answer = self._ask({'MessageType': 'Connect', 'DeviceID': ours[0]['DeviceID'], 'PortNumber': socket.htons(port)})
        if answer.get('Number'):
            raise ConnectionRefusedError(f'port {port} of the phone: refused ({answer.get("Number")})')
        sock.settimeout(None)
        return sock


class LabSocket:
    def __init__(self, mux, host, port):
        self.mux, self.host, self.port = mux, host, port
        self.state, self.seq, self.ack, self.their_ack, self.window, self.data, self.timeout = 0, 0, 0, 0, 0, b'', None

    def settimeout(self, seconds):
        self.timeout = seconds

    def recv(self, most):
        end = time.time() + self.timeout if self.timeout else None
        while not self.data and self.state == 1:
            if end and time.time() > end:
                raise TimeoutError('no answer')
            self.mux.pump()
        piece, self.data = self.data[:most], self.data[most:]
        return piece

    def sendall(self, data):
        while data:
            room = min(self.window - (self.seq - self.their_ack), 32768)
            if self.state != 1:
                raise ConnectionError('closed')
            if room <= 0:
                self.mux.pump()
                continue
            self.mux.segment(self, 16, data[:room])
            self.seq += len(data[:room])
            data = data[room:]

    def close(self):
        if self.state == 1:
            self.mux.segment(self, 4)
        self.state = 2


class Lab:
    """usbmux itself, for the QEMU lab; every number is checked."""

    def __init__(self, where):
        host, port = where.rsplit(':', 1)
        self.sock = socket.create_connection((host, int(port)), 10)
        self.sock.settimeout(0.2)
        self.buffer, self.version, self.tx, self.rx, self.connections, self.next = b'', 0, 0, 0, {}, 1
        end = time.time() + 20
        self.sock.sendall(struct.pack('>IIIII', 0, 20, 2, 0, 0))
        while not self.version:
            if time.time() > end:
                sys.exit('the mux of the kernel does not answer')
            self.pump()

    def send(self, protocol, body):
        self.sock.sendall(struct.pack('>IIIHH', protocol, len(body) + 16, 0xFEEDFACE, self.tx & 0xFFFF, (self.rx - 1) & 0xFFFF) + body)
        self.tx += 1

    def segment(self, c, flags, data=b''):
        self.send(6, struct.pack('>HHIIBBHHH', c.host, c.port, c.seq, c.ack, 5 << 4, flags, 131072 >> 8, 0, 0) + data)

    def pump(self):
        try:
            piece = self.sock.recv(65536)
            if not piece:
                raise ConnectionError('the lab has gone')
            self.buffer += piece
        except TimeoutError:
            return
        while len(self.buffer) >= 8:
            protocol, length = struct.unpack('>II', self.buffer[:8])
            assert protocol in (0, 6) and 8 < length <= 65536, (protocol, length)
            if len(self.buffer) < length:
                return
            packet, self.buffer = self.buffer[:length], self.buffer[length:]
            if protocol == 0:
                self.version = struct.unpack('>I', packet[8:12])[0]
                assert self.version == 2
                self.send(2, b'\x07')
                continue
            magic, number = struct.unpack('>IH', packet[8:14])
            assert magic == 0xFEEDFACE and number == self.rx & 0xFFFF, (magic, number, self.rx)
            self.rx += 1
            port, host, seq, ack, _, flags, window = struct.unpack('>HHIIBBH', packet[16:32])
            c = self.connections[host]
            assert c.port == port
            if flags & 4:
                c.state = 2
                continue
            c.their_ack, c.window = ack, window << 8
            if c.state == 0:
                assert flags == 18 and seq == 0 and ack == 1
                c.state, c.seq, c.ack = 1, 1, 1
                self.segment(c, 16)
            elif c.state == 1:
                assert flags == 16 and seq == c.ack, (flags, seq, c.ack)
                c.data += packet[36:]
                c.ack += length - 36
                if length > 36:
                    self.segment(c, 16)

    def devices(self):
        return [{'DeviceID': 0, 'ConnectionType': 'lab', 'ProductID': 0x1297}]

    def connect(self, port):
        c = self.connections[self.next] = LabSocket(self, self.next, port)
        self.next += 1
        self.segment(c, 2)
        end = time.time() + 20
        while c.state == 0 and time.time() < end:
            self.pump()
        if c.state != 1:
            raise ConnectionRefusedError(f'port {port} of the phone: refused')
        return c


def lockdown(sock, message):
    body = plistlib.dumps(dict(message, Label='galaxys-usb'))
    sock.sendall(struct.pack('>I', len(body)) + body)
    return plistlib.loads(exactly(sock, struct.unpack('>I', exactly(sock, 4))[0]))


def reach(way, port, patient):
    """Connects; patient: waits up to a minute for the phone to come back."""
    end = time.time() + (60 if patient else 0)
    while True:
        try:
            return way.connect(port)
        except (SystemExit, OSError):
            if time.time() >= end:
                raise
            time.sleep(0.5)


def read_log(way, follow):
    """The log of the phone in pieces. After a break (cable, reset by the computer) the phone sends it from its start again: what we have is left out."""
    total, last = 0, b''
    while True:
        sock, skip, again = reach(way, LOG_PORT, total), total, b''
        sock.settimeout(2)
        while True:
            try:
                piece = sock.recv(65536)
            except TimeoutError:
                if follow and not skip:
                    continue
                sock.close()
                if skip:
                    sys.exit('the phone has started anew; the log up to there is complete')
                return
            except OSError:
                piece = b''
            if not piece:
                break
            if skip:
                again = (again + piece[:skip])[-len(last):]
                piece, skip = piece[skip:], max(0, skip - len(piece))
                if not skip and again != last:
                    sys.exit('the phone has started anew; the log up to there is complete')
            if piece:
                total += len(piece)
                last = (last + piece)[-200:]
                yield piece
        sock.close()
        print('the connection broke, connecting again', file=sys.stderr)
        time.sleep(0.5)


def camera(way, lines, data):
    """Sends each line, prints what comes until ".". The bytes of "get" go into the file "data"."""
    sock = way.connect(CAMERA_PORT)
    sock.settimeout(40)
    rest = b''

    def line():
        nonlocal rest
        while b'\n' not in rest:
            piece = sock.recv(65536)
            if not piece:
                raise ConnectionError('the phone closed the connection')
            rest += piece
        one, _, rest = rest.partition(b'\n')
        return one.decode('ascii', 'replace')

    for command in lines:
        command = command.strip()
        if not command or command.startswith('#'):
            continue
        sock.sendall(command.encode('ascii') + b'\n')
        said = []
        while (one := line()) != '.':
            if one.startswith('data '):
                n = int(one.split()[1])
                while len(rest) < n:
                    piece = sock.recv(65536)
                    if not piece:
                        raise ConnectionError('the phone closed the connection')
                    rest += piece
                with open(data, 'wb') as f:
                    f.write(rest[:n])
                rest = rest[n:]
                one = f'{n} bytes in {data}'
            said.append(one)
        print(f'{command:<28} {" | ".join(said)}', flush=True)
    sock.close()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--lab', metavar='HOST:PORT')
    sub = p.add_subparsers(dest='command', required=True)
    sub.add_parser('devices')
    sub.add_parser('info')
    log = sub.add_parser('log')
    log.add_argument('-f', action='store_true', help='go on')
    log.add_argument('-o', metavar='FILE')
    forward = sub.add_parser('forward')
    forward.add_argument('local', type=int)
    forward.add_argument('port', type=int)
    talk = sub.add_parser('camera')
    talk.add_argument('file', nargs='?', help='without it: from the keyboard')
    talk.add_argument('-o', metavar='DATA', default='camera.bin', help='for the bytes of "get"')
    a = p.parse_args()
    if a.lab and a.command == 'forward':
        p.error('forward works only through the usbmux service, not with --lab')
    way = Lab(a.lab) if a.lab else Service()

    if a.command == 'devices':
        for d in way.devices():
            print(f"{d.get('ConnectionType')}: product {d.get('ProductID', 0):04x}, speed {d.get('ConnectionSpeed', '?')}, "
                  + ('our phone' if d.get('SerialNumber', '').startswith('9000900090009000') else 'another device'))
    elif a.command == 'info':
        sock = way.connect(LOCKDOWN_PORT)
        sock.settimeout(30)
        print('service:', lockdown(sock, {'Request': 'QueryType'}).get('Type'))
        for key in ('ProductType', 'ProductVersion', 'BuildVersion', 'DeviceName', 'ActivationState'):
            r = lockdown(sock, {'Request': 'GetValue', 'Key': key})
            print(f"{key}: {r.get('Value', 'error ' + str(r.get('Error')))}")
        sock.close()
    elif a.command == 'log':
        to = open(a.o, 'wb') if a.o else sys.stdout.buffer
        total = 0
        try:
            for piece in read_log(way, a.f):
                total += len(piece)
                to.write(piece)
                to.flush()
        except KeyboardInterrupt:
            pass
        if a.o:
            print(total, 'bytes in', a.o)
    elif a.command == 'camera':
        with open(a.file, encoding='ascii') if a.file else sys.stdin as f:
            camera(way, f, a.o)
    else:
        server = socket.create_server(('127.0.0.1', a.local))
        print(f'127.0.0.1:{a.local} -> port {a.port} of the phone; Ctrl-C ends it')

        def pipe(x, y):
            try:
                while piece := x.recv(65536):
                    y.sendall(piece)
            except OSError:
                pass
            for s in (x, y):
                try:
                    s.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
        while True:
            here, _ = server.accept()
            try:
                there = way.connect(a.port)
            except ConnectionRefusedError as e:
                print(e)
                here.close()
                continue
            for x, y in ((here, there), (there, here)):
                threading.Thread(target=pipe, args=(x, y), daemon=True).start()


if __name__ == '__main__':
    main()
