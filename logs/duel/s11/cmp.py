# usage: cmp.py <batch.err A> <batch.err B> [name-map: "X=Y" rewrites job-name prefix X in A to Y before matching]
import re,sys
def load(p, rw=None):
    d={}
    for l in open(p):
        if not l.startswith('[duel] '): continue
        f=dict(kv.split('=',1) for kv in l.split()[1:] if '=' in kv)
        n=f['job']
        if rw:
            a,b=rw.split('=')
            if n.startswith(a+'__'): n=b+n[len(a):]
        d[n]=(f['winner'],f['round'],f['a_digest'],f['b_digest'],f['a_life'],f['b_life'])
    return d
A=load(sys.argv[1], sys.argv[3] if len(sys.argv)>3 else None); B=load(sys.argv[2])
common=sorted(set(A)&set(B)); same=[n for n in common if A[n]==B[n]]
dw=[n for n in common if A[n][0]!=B[n][0]]
print(f'common {len(common)} identical {len(same)} differ {len(common)-len(same)} winner-differs {len(dw)} onlyA {len(set(A)-set(B))} onlyB {len(set(B)-set(A))}')
for n in common:
    if A[n]!=B[n]: print(' ',n,'A',A[n][:2],A[n][4:],'B',B[n][:2],B[n][4:], 'adig' if A[n][2]!=B[n][2] else '', 'bdig' if A[n][3]!=B[n][3] else '')
