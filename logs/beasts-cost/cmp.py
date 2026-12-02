#!/usr/bin/env python3
"""Compare two ibench.sh runs: cmp.py <tagA> <tagB> -- play identity (bench digest, per-rollout win turn, units) and
cost (instructions:u from the bench window, CPU ms/rollout)."""
import re, sys
R = '/workspaces/MagicDeckTester/build/scratch/beasts-cost/runs/'
def load(tag):
    rows = [l.rstrip('\n').split('\t') for l in open(R + tag + '.dump.tsv')]
    err = open(R + tag + '.err').read()
    dg = re.search(r'digest=(\w+)', err); pd = re.search(r'play digest: (\w+)', err)
    ins = None
    try:
        for l in open(R + tag + '.pstat'):
            if 'instructions' in l: ins = int(l.split(',')[0])
    except FileNotFoundError: pass
    return rows, (dg.group(1) if dg else None), (pd.group(1) if pd else None), ins
a, b = sys.argv[1], sys.argv[2]
ra, da, pa, ia = load(a); rb, db, pb, ib = load(b)
n = min(len(ra), len(rb))
wt_diff = sum(1 for i in range(n) if ra[i][3] != rb[i][3])
u_diff = sum(1 for i in range(n) if ra[i][4] != rb[i][4])
ca = sum(float(r[2]) for r in ra[:n]); cb = sum(float(r[2]) for r in rb[:n])
ua = sum(int(r[4]) for r in ra[:n]); ub = sum(int(r[4]) for r in rb[:n])
print(f"{a} vs {b}: n={n}  play digest {pa} / {pb}  bench digest {da} / {db}")
print(f"  rollouts with a different win turn: {wt_diff}   with different units: {u_diff}   units {ua} -> {ub} ({ub/ua:.4f}x)")
print(f"  CPU ms/rollout {ca/n:.1f} -> {cb/n:.1f} ({cb/ca:.4f}x)")
if ia and ib: print(f"  instructions:u {ia/1e9:.1f}G -> {ib/1e9:.1f}G ({ib/ia:.4f}x)")
