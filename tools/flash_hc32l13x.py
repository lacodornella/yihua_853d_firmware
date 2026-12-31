#!/usr/bin/env python3
"""Grava un HC32L130J8TA per UART (mode ISP: BOOT a VCC en donar tensio).

    python flash_hc32l13x.py COM4 --check             nomes mira si el xip respon
    python flash_hc32l13x.py COM4 --write fitxer.hex  esborra, grava i verifica

Per que no l'eina oficial: el controlador d'aquest CH340 torna l'error 31 en
configurar el port, tot i que el configura. Aqui l'error es tolera.

Protocol: https://github.com/kicer/hc32flash (extret de XHSC ISP V2.21, que hi
inclou "HC32L13xx8/HC32F030x8" a 9600 bauds amb el carregador m_flash.hc006).
El carregador s'ha extret de l'eina oficial V2.24 i es identic al d'aquell projecte.

No conte cap ordre de bloqueig, xifrat ni desbloqueig. Si el xip esta protegit, s'atura.
"""
import ctypes, hashlib, os, struct, sys, time
from ctypes import wintypes as w

BAUD = 9600
FLASH = 0x10000
PKT = 512
HERE = os.path.dirname(os.path.abspath(__file__))
RAMCODE = os.path.join(HERE, "xhsc-isp", "m_flash.hc006")
RAMCODE_SHA = "bbb37d0b1b3d75bf732153474903925a85cc6ab9fc718f6bd8f18da0ca0d58a2"


class Stop(Exception):
    pass


class DCB(ctypes.Structure):
    _fields_ = [("DCBlength", w.DWORD), ("BaudRate", w.DWORD), ("flags", w.DWORD),
                ("wReserved", w.WORD), ("XonLim", w.WORD), ("XoffLim", w.WORD),
                ("ByteSize", w.BYTE), ("Parity", w.BYTE), ("StopBits", w.BYTE),
                ("XonChar", ctypes.c_char), ("XoffChar", ctypes.c_char),
                ("ErrorChar", ctypes.c_char), ("EofChar", ctypes.c_char),
                ("EvtChar", ctypes.c_char), ("wReserved1", w.WORD)]


class Port:
    def __init__(self, name):
        k = self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.CreateFileW.restype = w.HANDLE
        k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]
        for f in ("GetCommState", "SetCommState", "SetCommTimeouts", "PurgeComm", "CloseHandle"):
            getattr(k, f).argtypes = [w.HANDLE] + ([] if f == "CloseHandle" else
                                                   [w.DWORD] if f == "PurgeComm" else [w.LPVOID])
        k.ReadFile.argtypes = k.WriteFile.argtypes = [w.HANDLE, w.LPVOID, w.DWORD, w.LPVOID, w.LPVOID]
        self.h = k.CreateFileW("\\\\.\\" + name, 0xC0000000, 0, None, 3, 0, None)
        if self.h == w.HANDLE(-1).value:
            raise Stop("no puc obrir %s (error %d)" % (name, ctypes.get_last_error()))
        d = DCB(DCBlength=ctypes.sizeof(DCB))
        k.GetCommState(self.h, ctypes.byref(d))
        d.BaudRate, d.ByteSize, d.Parity, d.StopBits, d.flags = BAUD, 8, 0, 0, 1
        if not k.SetCommState(self.h, ctypes.byref(d)):
            print("  avis: SetCommState error %d, continuo" % ctypes.get_last_error())
        # lectura: torna el que hi hagi, com a maxim 50 ms; write() no te limit
        t = (w.DWORD * 5)(0xFFFFFFFF, 0xFFFFFFFF, 50, 0, 5000)
        k.SetCommTimeouts(self.h, t)

    def purge(self):
        self.k.PurgeComm(self.h, 0x0008)            # buida la recepcio

    def write(self, data):
        n = w.DWORD()
        if not self.k.WriteFile(self.h, bytes(data), len(data), ctypes.byref(n), None) or n.value != len(data):
            raise Stop("error d'escriptura al port (%d)" % ctypes.get_last_error())

    def read(self, count, timeout):
        out, end = b"", time.monotonic() + timeout
        buf, n = ctypes.create_string_buffer(4096), w.DWORD()
        while len(out) < count and time.monotonic() < end:
            if not self.k.ReadFile(self.h, buf, count - len(out), ctypes.byref(n), None):
                raise Stop("error de lectura del port (%d)" % ctypes.get_last_error())
            out += buf.raw[:n.value]
        return out

    def close(self):
        self.k.CloseHandle(self.h)


def csum(b):
    return bytes([sum(b) & 0xFF])


def sync(p, tries=8):
    """Salutacio del bootloader: 0x18 0xFF -> 0x11. No escriu res al xip."""
    seen = b""
    for _ in range(tries):
        p.purge()
        p.write(b"\x18\xFF" * 25)
        ack = p.read(4096, 0.25)
        seen += ack
        if ack[-3:] == b"\x11" * 3:
            time.sleep(0.5)
            p.purge()
            return True
    print("  rebut: %s" % (seen[:40].hex(" ") or "res"))
    return False


def cmd(p, op, addr=0, data=b"", size=None, reply=0, timeout=3.0):
    """Ordre al carregador en RAM. Torna les dades de la resposta."""
    size = len(data) if size is None else size
    pkg = bytes([0x49, op]) + struct.pack("<IH", addr, size) + data
    p.purge()
    p.write(pkg + csum(pkg))
    r = p.read(9 + reply, timeout + (9 + reply) * 10 / BAUD)
    if len(r) != 9 + reply or r[0] != 0x49 or csum(r[:-1]) != r[-1:]:
        raise Stop("ordre %02X a %05X: resposta %s" % (op, addr, r.hex(" ") or "cap"))
    if r[1] != 0:
        raise Stop("ordre %02X a %05X: el xip torna l'error %02X" % (op, addr, r[1]))
    return r[8:-1]


def start_loader(p):
    if not os.path.exists(RAMCODE):
        raise Stop("falta %s (mira README.md, Flashing)" % RAMCODE)
    code = open(RAMCODE, "rb").read()
    if hashlib.sha256(code).hexdigest() != RAMCODE_SHA:
        raise Stop("el carregador m_flash.hc006 no es l'esperat")
    p.write(b"\x01\xFC\x0B\x00\x00\x02\x00\x00\x00\x0A")
    r = p.read(5, 1.5)
    print("  proteccio: %s" % (r.hex(" ") or "cap resposta"))
    if len(r) != 5 or r[:2] != b"\x01\x02" or csum(r[2:4]) != r[4:]:     # la suma es nomes de les dades
        raise Stop("resposta inesperada en consultar la proteccio")
    if r[2:4] != b"\xFF\xFF":
        raise Stop("el xip esta protegit; no el desbloquejo")
    hdr = struct.pack("<BII", 0, 0x20000000, len(code))
    p.write(hdr + csum(hdr))
    if p.read(1, 1.5) != b"\x01":
        raise Stop("el bootloader no accepta el carregador")
    p.write(code + csum(code))
    if p.read(1, 5) != b"\x01":
        raise Stop("el carregador no ha arribat be")
    p.write(b"\xC0" + b"\x00" * 8 + b"\xC0")
    r = p.read(11, 2)
    if b"happybaby" not in r:
        raise Stop("el carregador no arrenca: %s" % r.hex(" "))
    time.sleep(0.5)
    cmd(p, 0x01, 0, struct.pack("<I", BAUD))
    print("  carregador en marxa")


def read_flash(p, size):
    out = b""
    for a in range(0, size, PKT):
        out += cmd(p, 0x05, a, size=PKT, reply=PKT)
    return out


def load_hex(path):
    mem, base, eof = {}, 0, False
    for ln in open(path):
        b = bytes.fromhex(ln.strip()[1:])
        if sum(b) & 0xFF:
            raise Stop("suma incorrecta al .hex")
        n, a, t, d = b[0], b[1] << 8 | b[2], b[3], b[4:-1]
        if t == 0:
            for i in range(n):
                mem[base + a + i] = d[i]
        elif t == 1:
            eof = True
        elif t == 4:
            base = (d[0] << 8 | d[1]) << 16
        elif t == 2:
            base = (d[0] << 8 | d[1]) << 4
    if not eof or not mem or min(mem) != 0 or max(mem) >= FLASH:
        raise Stop(".hex incomplet o fora de la flash")
    size = (max(mem) // PKT + 1) * PKT
    img = bytearray(b"\xFF" * size)
    for a, v in mem.items():
        img[a] = v
    sp, pc = struct.unpack("<II", img[:8])
    if not (0x20000000 < sp <= 0x20002000 and pc & 1 and pc < FLASH):
        raise Stop("el .hex no sembla un programa per a aquest xip")
    return bytes(img)


def program(p, img, backup_dir):
    first = read_flash(p, PKT)
    if first != b"\xFF" * PKT:
        print("  el xip no es buit: en desa una copia (uns 80 s)...", flush=True)
        old = read_flash(p, FLASH)
        path = os.path.join(backup_dir, time.strftime("flash_anterior_%Y%m%d_%H%M%S.bin"))
        with open(path, "xb") as f:
            f.write(old)
        print("  copia: " + path)
    else:
        print("  el primer bloc del xip es buit")
    cmd(p, 0x02, timeout=10)
    print("  esborrat")
    for a in range(0, len(img), PKT):
        cmd(p, 0x04, a, img[a:a + PKT])
    print("  gravats %d bytes" % len(img))
    got = struct.unpack("<H", cmd(p, 0x06, 0, struct.pack("<I", len(img)), reply=2))[0]
    want = sum(img) & 0xFFFF
    print("  suma: xip %04X, fitxer %04X" % (got, want))
    back = read_flash(p, len(img))
    bad = [i for i in range(len(img)) if back[i] != img[i]]
    if got != want or bad:
        raise Stop("VERIFICACIO INCORRECTA: %d bytes diferents, el primer a %s"
                   % (len(bad), hex(bad[0]) if bad else "-"))
    print("  VERIFICAT: relectura identica byte a byte")


def main(argv):
    if len(argv) not in (3, 4) or argv[2] not in ("--check", "--write") or (argv[2] == "--write") != (len(argv) == 4):
        print(__doc__)
        return 2
    try:
        img = load_hex(argv[3]) if argv[2] == "--write" else None
        p = Port(argv[1])
        try:
            if not sync(p):
                raise Stop("el bootloader no respon")
            print("  el bootloader respon")
            if img:
                start_loader(p)
                program(p, img, os.path.dirname(HERE))
        finally:
            p.close()
    except Stop as e:
        print("ATURAT: %s" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
