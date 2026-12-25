#!/usr/bin/env python3
# Samples under frame A, excluding those under an excluded frame X (regex), bucketed by the INNERMOST frame matching P
# plus the leaf.
import sys, re
from collections import Counter
f, a, x, p = sys.argv[1], re.compile(sys.argv[2]), re.compile(sys.argv[3]), re.compile(sys.argv[4])
tot = 0; c = Counter(); c2 = Counter()
for line in open(f):
    st, n = line.rsplit(' ', 1); n = int(n); tot += n
    fr = st.split(';')
    idx = next((i for i, y in enumerate(fr) if a.search(y)), None)
    if idx is None: continue
    below = fr[idx:]
    if any(x.search(y) for y in below[1:]): continue
    inner = next((y for y in reversed(below) if p.search(y)), '?')
    c[inner[:70]] += n
    c2[(inner[:50], fr[-1][:55])] += n
for k, v in c.most_common(25): print(f'  {100.0*v/tot:6.2f}% {v:6d} {k}')
print('---')
for (k, l), v in c2.most_common(30): print(f'  {100.0*v/tot:6.2f}% {v:6d} {k:50s} {l}')
