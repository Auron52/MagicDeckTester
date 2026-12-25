#!/usr/bin/env python3
# usage: abtable.py DIR TAG arm1 arm2 ...   per-deck cpu (job lines merged by deck = name up to the last _sNNN) and
# digest+units identity vs the first arm.
import sys, re
from collections import defaultdict
d, tag, arms = sys.argv[1], sys.argv[2], sys.argv[3:]
def load(a):
    r = {}
    for l in open(f'{d}/{tag}.{a}.out'):
        m = re.match(r'(\S+): played=.*digest=(\S+).*?units=(\d+).*cpu=(\d+)', l)
        if m: r[m.group(1)] = (m.group(2), int(m.group(3)), int(m.group(4)))
    return r
R = {a: load(a) for a in arms}
deck = lambda n: re.sub(r'_s?\d+$', '', n)
cpu = defaultdict(lambda: defaultdict(int))
for a in arms:
    for n, v in R[a].items(): cpu[deck(n)][a] += v[2]
print('deck'.ljust(28) + ''.join(a.rjust(10) for a in arms) + ''.join(f'{a}/{arms[0]}'.rjust(12) for a in arms[1:]))
tot = defaultdict(int)
for k in sorted(cpu):
    row = cpu[k]
    for a in arms: tot[a] += row[a]
    print(k.ljust(28) + ''.join(f'{row[a]/1000:10.1f}' for a in arms) + ''.join(f'{100*(row[a]/row[arms[0]]-1):+11.1f}%' for a in arms[1:]))
print('TOTAL'.ljust(28) + ''.join(f'{tot[a]/1000:10.1f}' for a in arms) + ''.join(f'{100*(tot[a]/tot[arms[0]]-1):+11.1f}%' for a in arms[1:]))
b = R[arms[0]]
for a in arms[1:]:
    dd = [n for n in b if R[a].get(n, (None,))[0] != b[n][0]]
    du = [n for n in b if n in R[a] and R[a][n][1] != b[n][1]]
    print(f'{a} vs {arms[0]}: jobs={len(R[a])}/{len(b)} digest differs: {len(dd)} {dd[:8]}  units differ: {len(du)} {du[:8]}')
