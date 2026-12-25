#!/usr/bin/env python3
# inclusive share of every frame name (a sample counts once per name) in a folded file; filter by regex
import sys, re
from collections import Counter
tot = 0; c = Counter()
rx = re.compile(sys.argv[2]) if len(sys.argv) > 2 else None
for line in open(sys.argv[1]):
    st, n = line.rsplit(' ', 1); n = int(n); tot += n
    for x in set(st.split(';')):
        if rx is None or rx.search(x): c[x] += n
print('total', tot)
for k, v in c.most_common(int(sys.argv[3]) if len(sys.argv) > 3 else 60): print(f'{100.0*v/tot:6.2f}% {v:7d} {k[:110]}')
