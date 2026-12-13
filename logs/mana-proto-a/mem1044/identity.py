#!/usr/bin/env python3
"""mem1044 identity check: every game of run B identical to run A (S8/mem1044/<name>/).

usage: identity.py <runA> <runB>   (dirs written by armrun.py)
Compares, for every job both runs finished: the batch.out line's played/avg/digest/units, the per-game .wins and .units
files (win turn and budget units per game), and the [mana-play] per-game (job, gi) -> (wt, fp) final-state
fingerprints. Prints counts and every difference; exit 1 on any difference.
"""
import re, sys
from pathlib import Path
a, b = Path(sys.argv[1]), Path(sys.argv[2])
def jobs(d):
    out = {}
    for ln in (d / 'batch.out').read_text().splitlines():
        m = re.match(r'(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=\d+ units=(\d+)', ln)
        if m: out[m.group(1)] = (m.group(2), m.group(3), m.group(4), m.group(5))
    return out
def games(d):
    out = {}
    for ln in (d / 'batch.err').read_text(errors='replace').splitlines():
        if ln.startswith('[mana-play] job='):
            m = re.search(r'job=(\S+) gi=(\d+) .* wt=(-?\d+) fp=(\d+)', ln)
            if m: out[(m.group(1), int(m.group(2)))] = (m.group(3), m.group(4))
    return out
ja, jb = jobs(a), jobs(b)
common = sorted(set(ja) & set(jb))
diffs = []
for j in common:
    if ja[j] != jb[j]: diffs.append(f'JOB {j}: {ja[j]} vs {jb[j]}')
    for ext in ('wins', 'units'):
        fa, fb = a / 'wins' / f'{j}.{ext}', b / 'wins' / f'{j}.{ext}'
        if fa.exists() != fb.exists() or (fa.exists() and fa.read_bytes() != fb.read_bytes()):
            diffs.append(f'FILE {j}.{ext} differs')
ga, gb = games(a), games(b)
cj = set(common)
gk = sorted(k for k in set(ga) & set(gb) if k[0] in cj)
for k in gk:
    if ga[k] != gb[k]: diffs.append(f'GAME {k}: {ga[k]} vs {gb[k]}')
ngames = sum(int(ja[j][0]) for j in common)
print(f'jobs compared={len(common)} (A {len(ja)}, B {len(jb)}) games={ngames} mana-play games compared={len(gk)} diffs={len(diffs)}')
for d in diffs[:50]: print(d)
sys.exit(1 if diffs else 0)
