#!/usr/bin/env python3
# For samples under frame A whose stack also holds a frame matching C (below A), count C's nearest caller (the frame
# just above the first C below A) -- e.g. who copies boards inside HookA.
import sys, re
from collections import Counter
f, a, cx = sys.argv[1], re.compile(sys.argv[2]), re.compile(sys.argv[3])
tot = 0; c = Counter()
for line in open(f):
    st, n = line.rsplit(' ', 1); n = int(n); tot += n
    fr = st.split(';')
    idx = next((i for i, x in enumerate(fr) if a.search(x)), None) if sys.argv[2] != '-' else -1
    if idx is None: continue
    for j in range(idx + 1, len(fr)):
        if cx.search(fr[j]):
            c[fr[j - 1][:100] + '  ->  ' + fr[j][:40]] += n; break
for k, v in c.most_common(int(sys.argv[4]) if len(sys.argv) > 4 else 30): print(f'  {100.0*v/tot:6.2f}% {v:6d} {k}')
