#!/usr/bin/env python3
"""Prova l'adaptador USB-serie SOL (sense la placa), amb el seu TXD unit al seu RXD.
    python loopback_ch340.py COM4"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import flash_hc32l13x as F

ok = True
for baud in (9600, 115200):
    F.BAUD = baud
    p = F.Port(sys.argv[1])
    try:
        for n, d in enumerate((b"\x18\xFF" * 25, bytes(range(256)), b"\x55\xAA" * 256)):
            p.purge(); p.write(d); r = p.read(len(d), 1.5)
            good = r == d; ok &= good
            print("%6d bauds, prova %d: enviats %d, rebuts %d %s" % (baud, n + 1, len(d), len(r), "OK" if good else "MALAMENT " + r[:16].hex(" ")))
    finally:
        p.close()
print("ADAPTADOR CORRECTE" if ok else "L'ADAPTADOR NO REP BE")
