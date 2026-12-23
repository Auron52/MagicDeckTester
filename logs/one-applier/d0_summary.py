#!/usr/bin/env python3
"""d0 speed summary, run vs GT, per config: slower / faster game counts and net turns.

usage: d0_summary.py <run wins dir> <gt wins dir> [--searched]
Net turns: sum of (run - gt) win turns over games won on both sides; a game won on one side only is counted in
'won->lost' / 'lost->won' (not in the net). --searched summarises the non-d0 configs instead.
"""
import os
import sys
from collections import defaultdict


def read(d):
    out = {}
    for f in os.listdir(d):
        if f.endswith('.wins'):
            for line in open(os.path.join(d, f)):
                p = line.split()
                if len(p) >= 2:
                    out[(f[:-5], int(p[0]))] = int(p[1])
    return out


run, gt = read(sys.argv[1]), read(sys.argv[2])
want_d0 = '--searched' not in sys.argv
agg = defaultdict(lambda: [0, 0, 0, 0, 0, 0])   # games, slower, faster, net, won->lost, lost->won
for (cfg, gi), t in run.items():
    if (('_d0_' in cfg) != want_d0) or (cfg, gi) not in gt:
        continue
    g = gt[(cfg, gi)]
    a = agg[cfg]
    a[0] += 1
    if t == g:
        continue
    if g > 0 and t > 0:
        a[3] += t - g
        a[1 if t > g else 2] += 1
    elif g > 0:
        a[4] += 1; a[1] += 1
    else:
        a[5] += 1; a[2] += 1
tot = [0] * 6
print(f"{'config':40s} {'games':>6s} {'slower':>6s} {'faster':>6s} {'net':>6s} {'w->l':>5s} {'l->w':>5s}")
for cfg in sorted(agg):
    a = agg[cfg]
    if a[1] or a[2]:
        print(f"{cfg:40s} {a[0]:6d} {a[1]:6d} {a[2]:6d} {a[3]:+6d} {a[4]:5d} {a[5]:5d}")
    tot = [x + y for x, y in zip(tot, a)]
print(f"{'TOTAL':40s} {tot[0]:6d} {tot[1]:6d} {tot[2]:6d} {tot[3]:+6d} {tot[4]:5d} {tot[5]:5d}")
