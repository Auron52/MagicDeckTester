#!/usr/bin/env python3
"""summarize.py <tag>: per block and arm vs off -- games, avg (unwon = 9), faster / slower / net, units (sum of chunks)."""
import re, sys, collections
S = "/workspaces/MagicDeckTester/build/scratch/castorder/"
tag = sys.argv[1]
win = re.compile(r"\[win\] job=(\S+)\.(\S+) gi=(\d+) wt=(-?\d+)")
res = {}
for line in open(S + tag + ".err", errors="ignore"):
    for m in win.finditer(line):
        wt = int(m.group(4)); res[(m.group(1), m.group(2), int(m.group(3)))] = 9 if wt < 0 else wt
units = collections.Counter(); ms = collections.Counter()
for line in open(S + tag + ".out", errors="ignore"):
    m = re.match(r"(\S+)\.(\S+): played=\d+ avg=\S+ digest=\S+ ms=(\d+) units=(\d+)", line)
    if m: units[(m.group(1), m.group(2))] += int(m.group(4)); ms[(m.group(1), m.group(2))] += int(m.group(3))
blocks = sorted({b for (_, b, _) in res})
print(f"{'block':6} {'arm':5} {'games':>5} {'avg off':>8} {'avg arm':>8} {'faster':>6} {'slower':>6} {'net':>5} {'units':>8} {'ms':>8}")
for b in blocks:
    for arm in [a for a in ("on", "both", "list", "listV", "listM", "listX", "listVX", "offNF") if any(k[0] == a for k in res)]:
        gis = sorted(g for (a, bb, g) in res if a == "off" and bb == b and (arm, b, g) in res)
        if not gis: continue
        off = [res[("off", b, g)] for g in gis]; on = [res[(arm, b, g)] for g in gis]
        f = sum(1 for x, y in zip(off, on) if y < x); s = sum(1 for x, y in zip(off, on) if y > x)
        net = sum(y - x for x, y in zip(off, on))
        u = units[(arm, b)] / units[("off", b)] - 1 if units[("off", b)] else 0
        t = ms[(arm, b)] / ms[("off", b)] - 1 if ms[("off", b)] else 0
        print(f"{b:6} {arm:5} {len(gis):5} {sum(off)/len(gis):8.4f} {sum(on)/len(gis):8.4f} {f:6} {s:6} {net:+5d} {u:+8.1%} {t:+8.1%}")
        for g, x, y in zip(gis, off, on):
            if y > x: print(f"   slower gi={g} off={x} {arm}={y}")
