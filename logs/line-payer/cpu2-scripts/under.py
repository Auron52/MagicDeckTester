#!/usr/bin/env python3
# Within samples whose stack holds frame A (regex), split by the first matching child bucket below A.
import sys, re
from collections import Counter
f, a = sys.argv[1], re.compile(sys.argv[2])
buckets = [re.compile(x) for x in sys.argv[3:]]
tot = 0; inA = 0; c = Counter(); leaf = Counter()
for line in open(f):
    st, n = line.rsplit(' ', 1); n = int(n); tot += n
    fr = st.split(';')
    idx = next((i for i, x in enumerate(fr) if a.search(x)), None)
    if idx is None: continue
    inA += n
    below = fr[idx + 1:]
    tag = 'self/other'
    for b in buckets:
        if any(b.search(x) for x in below): tag = b.pattern; break
    c[tag] += n
    if tag == 'self/other': leaf[fr[-1][:90]] += n
print(f'total {tot}  in {sys.argv[2]}: {inA} ({100.0*inA/tot:.2f}%)')
for k, v in c.most_common(): print(f'  {100.0*v/tot:6.2f}% {v:6d} {k}')
print('  leaves of self/other:')
for k, v in leaf.most_common(25): print(f'    {100.0*v/tot:6.2f}% {v:6d} {k}')
