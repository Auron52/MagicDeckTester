import json, glob, re, collections, sys
T='/workspaces/MagicDeckTester/build/scratch/duel/lossrc/trace'
ERR='/workspaces/MagicDeckTester/build/scratch/duel/lossrc/batch.err'
duel={}
for l in open(ERR):
    if l.startswith('[duel] '):
        d=dict(kv.split('=',1) for kv in l.split()[1:]); duel[d['job']]=d
rows=[]
for f in sorted(glob.glob(T+'/*_A.json')):
    job=re.sub(r'_gi\d+_A\.json$','',f.split('/')[-1]); a=json.load(open(f))
    # EE's own turn: life at the first snapshot of the turn vs the last one; in EE's state nothing of the opponent acts.
    byturn=collections.OrderedDict()
    for t in a['turns']: byturn.setdefault(t['turn'],[]).append(t['boardAfter']['playerLife'])
    # life entering each turn = previous turn's last minus damage taken in between; approximate self damage as
    # the drop within the turn's snapshots (first snapshot is after DRAW/upkeep)
    selfd=0; prev_end=None; per=[]
    for tn,lv in byturn.items():
        d=max(0,lv[0]-lv[-1]); selfd+=d; per.append(d)
    # first snapshot of turn 1 is already after the first land in MAIN_1? DRAW phase may be absent on the play T1
    fl=a['turns'][0]
    if fl['phase']!='DRAW':
        start=20 if duel[job]['a_play']=='1' else None
        if start is not None: selfd+=max(0,start-fl['boardAfter']['playerLife']); per[0]+=max(0,start-fl['boardAfter']['playerLife'])
    al=int(duel[job]['a_life'])
    wave_left=any(p['cardName']=='Parallax Wave' for p in a['turns'][-1]['boardAfter']['battlefield'])
    mull=len(a['mulliganSequence'])-1
    rows.append((job,duel[job]['round'],al,selfd,per,al+selfd>0,wave_left,mull))
deckagg=collections.defaultdict(lambda:[0,0,0,0])
for r in rows:
    print(f"{r[0]:28s} round={r[1]} a_life={r[2]:4d} self_dmg={r[3]:2d} per_turn={r[4]} survives_w/o_self={r[5]} wave_on_bf={r[6]} mulls={r[7]}")
    k=r[0].split('__')[1]; deckagg[k][0]+=1; deckagg[k][1]+=r[3]; deckagg[k][2]+=r[5]; deckagg[k][3]+=r[6]
for k,v in deckagg.items(): print(k,'n',v[0],'mean self',round(v[1]/v[0],1),'alive_wo_self',v[2],'wave_on_bf_at_death',v[3])
