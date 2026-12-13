#!/usr/bin/env python3
"""steps.py <src1> <src2> ...  (dirs or git revs; label=path allowed) -> per-step slower/faster table + lists."""
import sys,os
sys.path.insert(0,os.path.dirname(__file__))
from winsdiff import load, eff, ROWS
args=[a for a in sys.argv[1:] if a!='-v']; verbose='-v' in sys.argv
arms=[(a.split('=',1) if '=' in a else (a,a)) for a in args]
short={r:r.replace('creature_giving','cg').replace('_regression','_reg') for r in ROWS}
for (la,a),(lb,b) in zip(arms,arms[1:]):
    print(f"## {la} -> {lb}")
    print(f"| row | slower | faster | sum |"); print("|---|---:|---:|---:|")
    tot=[0,0,0]
    for r in ROWS:
        A=load(a,r); B=load(b,r)
        if A is None or B is None: print(f"| {short[r]} | missing | | |"); continue
        sl=[g for g in A if g in B and eff(B[g])>eff(A[g])]; fa=[g for g in A if g in B and eff(B[g])<eff(A[g])]
        s=sum(eff(B[g])-eff(A[g]) for g in A if g in B)
        tot[0]+=len(sl); tot[1]+=len(fa); tot[2]+=s
        print(f"| {short[r]} | {len(sl)} | {len(fa)} | {s:+d} |")
        if verbose and (sl or fa):
            print(f"|  slower: {' '.join(f'{g}:{A[g]}->{B[g]}' for g in sorted(sl))} | faster: {' '.join(f'{g}:{A[g]}->{B[g]}' for g in sorted(fa))} |||")
    print(f"| **total** | {tot[0]} | {tot[1]} | {tot[2]:+d} |\n")
