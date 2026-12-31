#!/usr/bin/env python3
"""Desa en un fitxer nou de registres/ el que diu el firmware, amb l'hora de l'ordinador.
    python registre.py COM4 [segons]        (180 si no se'n diuen)
Tambe ho ensenya en directe per pantalla; Ctrl+C per acabar abans. Nomes envia 3 INTRO. Cap ordre. En acabar deixa anar el port."""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import flash_hc32l13x as F

secs = float(sys.argv[2]) if len(sys.argv) > 2 else 180.0
d = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "registres")
os.makedirs(d, exist_ok=True)
path = os.path.join(d, time.strftime("registre_%Y%m%d_%H%M%S.txt"))
F.BAUD = 115200
try:
    p = F.Port(sys.argv[1])
except F.Stop as e:
    sys.exit("ATURAT: %s" % e)
n, line = 0, b""
try:
    with open(path, "x", encoding="utf-8", newline="\n") as f:
        p.purge()
        for _ in range(3):
            p.write(b"\r"); time.sleep(0.05)
        end = time.monotonic() + secs
        while time.monotonic() < end:
            line += p.read(4096, 0.1)
            *full, line = line.split(b"\n")
            for l in full:
                t = time.strftime("%H:%M:%S ") + l.decode("ascii", "replace").rstrip("\r")
                f.write(t + "\n"); n += 1
                print(t.encode("ascii", "replace").decode(), flush=True)
            f.flush()
except F.Stop as e:
    print("ATURAT: %s" % e)
except KeyboardInterrupt:
    pass
finally:
    p.close()
print("%d linies a %s" % (n, path))
