#!/usr/bin/env python3
"""pairdiff.py <batch.err> <armA> <armB> <block>: per-game differences (unwon = 9), B minus A."""
import re, sys
pat = re.compile(r"^\[win\] job=(\S+)\.(\S+) gi=(\d+) wt=(-?\d+)")
res = {}
for line in open(sys.argv[1], errors="ignore"):
    m = pat.match(line)
    if m:
        res[(m.group(1), m.group(2), int(m.group(3)))] = 9 if int(m.group(4)) < 0 else int(m.group(4))
a, b, blk = sys.argv[2], sys.argv[3], sys.argv[4]
gis = sorted(g for (ar, bl, g) in res if ar == a and bl == blk and (b, blk, g) in res)
d = [(g, res[(a, blk, g)], res[(b, blk, g)]) for g in gis if res[(a, blk, g)] != res[(b, blk, g)]]
print(f"{a} vs {b} [{blk}] paired={len(gis)} changed={len(d)} "
      f"{b}-faster={sum(1 for _, x, y in d if y < x)} {b}-slower={sum(1 for _, x, y in d if y > x)} "
      f"net={sum(y - x for _, x, y in d):+d}")
for g, x, y in d:
    print(f"  gi={g} {a}={x} {b}={y}")
