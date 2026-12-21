#!/usr/bin/env python3
"""List every SEARCHED (non-d0) game whose loss-penalized win turn moved, run vs GT.

usage: speed_moves.py <run wins dir> <gt wins dir> [--all]   (--all: d0 too)
A loss (win_turn <= 0) scores 99. Prints 'slower' / 'faster' rows: config gi old->new.
"""
import os
import sys


def read(d):
    out = {}
    for f in os.listdir(d):
        if f.endswith('.wins'):
            for line in open(os.path.join(d, f)):
                p = line.split()
                if len(p) >= 2:
                    out[(f[:-5], int(p[0]))] = int(p[1])
    return out


def score(t):
    return t if t > 0 else 99


run, gt = read(sys.argv[1]), read(sys.argv[2])
rows = []
for k, t in sorted(run.items()):
    if k not in gt or ('_d0_' in k[0] and '--all' not in sys.argv):
        continue
    a, b = score(gt[k]), score(t)
    if a != b:
        rows.append(('slower' if b > a else 'faster', k[0], k[1], gt[k], t))
for r in rows:
    print('%-6s %s gi=%d %d->%d' % r)
print('slower=%d faster=%d' % (sum(r[0] == 'slower' for r in rows), sum(r[0] == 'faster' for r in rows)))
