# Full reconstruction incl. budget-staged rounds (AIEngine.cpp K-sample block). Candidate identity = full desc, so it is
# exact only where descs map 1:1 to RootKeys (no fetch+Aura copies). Prints final aggregate, sorted.
import sys,importlib.util
src=open('/workspaces/MagicDeckTester/build/scratch/duel/castorder/pg/t1agg.py').read().split('def agg(out):')[0]
g={}; exec(src,g); K=8; NW=16
def full(out):
    own=[d for d,_ in out[:K]]; cand=[]
    for d in own:
        if d is not None and d not in cand: cand.append(d)
    if len(cand)<=1: return None
    cand.append('<pass>'); vals={}; i=K
    def score(frm):
        nonlocal i
        for c in cand[frm:]: vals[c]=[None]*K
        for k in range(K):
            for c in cand[frm:]:
                if own[k]==c: vals[c][k]=out[k][1]; continue
                vals[c][k]=out[i][1]; i+=1
    score(0)
    while i+K<=len(out):
        ex=[d for d,_ in out[i:i+K]]; i+=K
        before=len(cand)
        for d in ex:
            if d is not None and d not in cand and d!='<pass>': cand.append(d)
        if len(cand)==before: break
        if i+K*(len(cand)-before)>len(out): break
        score(before)
    return cand,vals,i,len(out)
for deal in sys.argv[2:]:
    out,acts=g['recs'](sys.argv[1],deal)
    r=full(out)
    if r is None: print(deal,'unanimous',acts); continue
    cand,vals,used,n=r
    print(deal,sys.argv[1],acts,f'records used {used}/{n}')
    for idx,c in sorted(enumerate(cand),key=lambda t:(-sum(1 for x in vals[t[1]] if x<NW),sum(vals[t[1]]),t[0])):
        v=vals[c]; print(f'   cand{idx} wins={sum(1 for x in v if x<NW)} sum={sum(v)} {v} {c}')
