#!/usr/bin/env python3
"""Llegeix el firmware de diagnostic (115200 8N1), tambe si Windows dona l'error 31.

    python monitor.py COM4 [segons] [ordres]

Envia 3 INTRO, despres cada lletra d'"ordres" (nomes e, a, m, c, h) i mostra el que
arriba durant els segons indicats (15 si no se'n diuen). Mai no envia p ni d.
"""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import flash_hc32l13x as F


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    secs = float(argv[2]) if len(argv) > 2 else 15.0
    cmds = argv[3] if len(argv) > 3 else ""
    if set(cmds) - set("eamch"):
        print("ordre no permesa")
        return 2
    F.BAUD = 115200
    try:
        p = F.Port(argv[1])
    except F.Stop as e:
        print("ATURAT: %s" % e)
        return 1
    got = 0
    try:
        p.purge()
        for _ in range(3):
            p.write(b"\r")
            time.sleep(0.05)
        end = time.monotonic() + secs
        next_cmd = time.monotonic() + 4
        while time.monotonic() < end:
            r = p.read(4096, 0.1)
            got += len(r)
            sys.stdout.write(r.decode("latin-1").replace("\r", ""))
            sys.stdout.flush()
            if cmds and time.monotonic() > next_cmd:
                p.write(cmds[0].encode())
                cmds, next_cmd = cmds[1:], time.monotonic() + 3
    except F.Stop as e:
        print("\nATURAT: %s" % e)
        return 1
    finally:
        p.close()
    print("\n[rebuts %d bytes]" % got)
    return 0 if got else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
