#!/usr/bin/env python3
"""Cut WADs into 32 KB files the iPod app can read.  split_wad.py OUTDIR name=path.wad ..."""
import sys, pathlib, hashlib
C = 32768
out = pathlib.Path(sys.argv[1])
for a in sys.argv[2:]:
    name, path = a.split('=', 1); d = pathlib.Path(path).read_bytes()
    if d[:4] != b'IWAD': sys.exit(f'{path}: not an IWAD')
    n = (len(d) + C - 1) // C
    for i in range(n):
        p = out / name / f'{i >> 6:02x}' / f'{i & 63:02x}.bin'; p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(d[i * C:(i + 1) * C])
    back = b''.join((out / name / f'{i >> 6:02x}' / f'{i & 63:02x}.bin').read_bytes() for i in range(n))
    assert back == d
    (out / name / 'size.txt').write_text(f'{len(d)}\n'); print(name, len(d), n, hashlib.md5(d).hexdigest())
