#!/usr/bin/env python3
"""census_view.py <census.tsv> [col,col,...] [min_units]: print chosen columns of each decision row."""
import sys
path = sys.argv[1]
cols = sys.argv[2].split(",") if len(sys.argv) > 2 and sys.argv[2] else None
minu = float(sys.argv[3]) if len(sys.argv) > 3 else 0
hdr = None
for line in open(path):
    if line.startswith("#"):
        continue
    f = line.rstrip("\n").split("\t")
    if hdr is None:
        hdr = f
        if cols is None:
            print(" ".join(hdr)); sys.exit()
        idx = [hdr.index(c) for c in cols]
        print("\t".join(cols)); continue
    r = dict(zip(hdr, f))
    try:
        u = float(r.get("units", 0))
    except ValueError:
        u = 0
    if u < minu:
        continue
    print("\t".join(f[i] if i < len(f) else "" for i in idx))
