#!/usr/bin/env python3
"""Monitor serie en directe del firmware de diagnostic (115200 8N1). Mira monitor.cmd.

    python monitor_viu.py [COM4]

Tecles: h ajuda, e estat, a ADC, m ADC continu, c avisos si/no, d canvia la
pantalla (nomes amb el firmware _DISPLAY), INTRO. Cap altra no s'envia
(p tampoc). Ctrl+C surt. Ho desa tot amb l'hora a registres/monitor_*.txt.
"""
import ctypes, msvcrt, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import flash_hc32l13x as F

OK_KEYS = "h?eamcd\r"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def why(name, err):
    if err == 2:
        return "%s no existeix. Connecta l'USB o mira el numero de port a l'Administrador de dispositius." % name
    if err in (5, 32):
        return "%s esta ocupat per un altre programa. Tanca'l i torna-ho a provar." % name
    return "no puc obrir %s (error %d de Windows)." % (name, err)


def send_key(p, k):
    """Nomes deixa passar les tecles de la llista. Torna el que cal ensenyar."""
    if k in ("\x00", "\xe0"):               # fletxes i tecles de funcio: venen en dues parts
        msvcrt.getwch()
        return ""
    k = k.lower()
    if k not in OK_KEYS:
        return "\n[la tecla %s no s'envia; valen: h e a m c d INTRO]\n" % ascii(k)
    p.write(k.encode())
    return ""


def main(argv):
    name = argv[1] if len(argv) > 1 else "COM4"
    F.BAUD = 115200
    try:
        p = F.Port(name)
    except F.Stop:
        print("ATURAT: " + why(name, ctypes.get_last_error()))
        return 1
    try:
        d = os.path.join(ROOT, "registres")
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, time.strftime("monitor_%Y%m%d_%H%M%S.txt"))
        print("%s obert. Ctrl+C per sortir. Es desa a %s\n" % (name, path))
        with open(path, "x", encoding="utf-8", newline="\n") as f:
            def log(l):
                f.write(time.strftime("%H:%M:%S ") + l + "\n")
                f.flush()

            line, got, start, warned = "", 0, time.monotonic(), False
            try:
                p.purge()
                for _ in range(3):
                    p.write(b"\r")
                    time.sleep(0.05)
                while True:
                    t = p.read(4096, 0.05).decode("ascii", "replace").replace("\r", "")
                    if t:
                        got += len(t)
                        sys.stdout.write(t.replace("\ufffd", "?"))
                        sys.stdout.flush()
                        *full, line = (line + t).split("\n")
                        for l in full:
                            log(l)
                    if not got and not warned and time.monotonic() - start > 5:
                        warned = True
                        print("[no arriba res: BOOT desconnectat? USB reconnectat? TXD/RXD be? Prem INTRO 3 cops]")
                    while msvcrt.kbhit():
                        k = msvcrt.getwch()
                        if k == "\x03":
                            raise KeyboardInterrupt
                        msg = send_key(p, k)
                        if msg:
                            print(msg, end="", flush=True)
                        elif k.lower() in "h?eamcd":
                            log("> " + k.lower())
            except KeyboardInterrupt:
                pass
            finally:
                if line:
                    log(line)
    except F.Stop as e:
        print("\nATURAT: s'ha perdut el port, potser s'ha desendollat l'USB: %s" % e)
        return 1
    finally:
        p.close()
        print("\n[%s alliberat]" % name)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
