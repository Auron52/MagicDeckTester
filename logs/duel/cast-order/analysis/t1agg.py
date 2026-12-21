# Reconstruct the K=8 aggregate (stage 1 + stage-2 score(0)) of EE's FIRST main-1 decision from the duel trace's
# [fd] why-lines (AIEngine.cpp K-sample block: own answers in sample order, cand = unique own keys + <pass>,
# scored sample-major skipping each sample's own answer). nw = max_turns+1 = 16.
import json,glob,sys,re
D='/workspaces/MagicDeckTester/build/scratch/duel/castorder'
K=8; NW=16
def recs(arm,deal):
    dd='pg' if arm.startswith('PG') else 'ab'
    fs=glob.glob(f'{D}/{dd}/out/trace/{arm}__{deal}_gi*_duel.json')
    if not fs: return None,None
    st=json.load(open(fs[0]))['steps']
    t=[s for s in st if s['actor']=='A' and s['kind']=='TURN'][0]; r=t['round']
    out=[]
    for s in st:
        if s['round']!=r: continue
        for w in s.get('why',[]):
            m=re.match(r'\[fd\] A T\d+ full-line.*? d(\d): (\d+) pass.*?chose (.*) \((.*?)\)$',w)
            if m:
                desc=m.group(3); wt=m.group(4)
                v=NW if wt=='no win' or not wt.startswith('win T') else int(wt[5:])
                if desc=='no cast': desc=None
                out.append((desc,v))
    acts=[f"{s['kind'][:4]}:{(s.get('action') or {}).get('cardName')}" for s in st if s['round']==r and s['actor']=='A' and s['kind'] in ('PLAY_LAND','CAST_SPELL','ABILITY')]
    return out,acts
def agg(out):
    own=out[:K]; ownk=[d for d,_ in own]
    cand=[]
    for d in ownk:
        if d is not None and d not in cand: cand.append(d)
    if len(cand)<=1: return cand,None
    cand.append('<pass>')
    vals={c:[None]*K for c in cand}
    i=K
    for k in range(K):
        for c in cand:
            if ownk[k]==c: vals[c][k]=own[k][1]; continue
            if i>=len(out): return cand,None
            vals[c][k]=out[i][1]; i+=1
    return cand,vals
for deal in sys.argv[1:]:
    for arm in ('CO_draft','PG_draft','CO_generic'):
        out,acts=recs(arm,deal)
        if out is None: continue
        cand,vals=agg(out)
        if vals is None:
            print(f'{deal:12s} {arm:10s} unanimous {cand} -> {acts}'); continue
        print(f'{deal:12s} {arm:10s} -> {acts}')
        for c in cand:
            v=vals[c]; w=sum(1 for x in v if x<NW)
            print(f'      wins={w} sum={sum(v):3d} {v} {c}')
