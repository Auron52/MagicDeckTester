#!/usr/bin/env python3
"""Compare two sets of .wins (dir or git rev) for creature_giving rows. Turn 0/-1 => loss (treated as 99)."""
import subprocess, sys, os, glob
def load_rev(rev, row):
    try: t = subprocess.check_output(['git','show',f'{rev}:test/gt_logs/{row}.wins'], stderr=subprocess.DEVNULL, text=True)
    except subprocess.CalledProcessError: return None
    return parse(t)
def parse(t):
    d={}
    for ln in t.splitlines():
        p=ln.split()
        if len(p)>=2: d[int(p[0])]=int(p[1])
    return d
def load(src,row):
    if os.path.isdir(src):
        f=os.path.join(src,row+'.wins')
        return parse(open(f).read()) if os.path.exists(f) else None
    return load_rev(src,row)
def eff(t): return 99 if t<=0 else t
ROWS=['creature_giving_smoke_d0_s1001','creature_giving_smoke_d3_s1001','creature_giving_smoke_d5_s1001','creature_giving2hg_smoke_d5_s1001',
 'creature_giving_regression_d0_s2002','creature_giving_regression_d3_s2002','creature_giving_regression_d5_s2002','creature_giving_regression_d5_s3003',
 'creature_giving_regression_d3_s30001','creature_giving_regression_d5_s30001']
if __name__=='__main__':
    a,b=sys.argv[1],sys.argv[2]; verbose='-v' in sys.argv
    for r in ROWS:
        A=load(a,r); B=load(b,r)
        if A is None or B is None: print(r,'MISSING',A is None,B is None); continue
        sl=[(g,A[g],B[g]) for g in sorted(A) if g in B and eff(B[g])>eff(A[g])]
        fa=[(g,A[g],B[g]) for g in sorted(A) if g in B and eff(B[g])<eff(A[g])]
        print(f"{r:42s} n={len(A)} slower={len(sl):3d} faster={len(fa):3d} sum(new-old)={sum(eff(B[g])-eff(A[g]) for g in A if g in B):+d}")
        if verbose:
            print('   slower:', ' '.join(f"{g}:{o}->{n}" for g,o,n in sl))
            print('   faster:', ' '.join(f"{g}:{o}->{n}" for g,o,n in fa))
