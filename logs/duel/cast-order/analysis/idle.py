import json,glob,sys,re,collections
# idle.py <dir>: A turns (round>=2) with no spell cast and no non-fetch ability, per arm; lists paired cases where
# only one arm idled on the SAME round with the SAME hand+board at turn start.
D=sys.argv[1]; tot=collections.Counter(); per={}
FETCH='search for land'
for f in glob.glob(f'{D}/out/trace/CO_*_duel.json'):
    arm,opp,i=re.search(r'CO_(\w+?)__(\w+?)__(\d+)_gi',f).groups()
    st=json.load(open(f))['steps']; idle={}
    cur=None
    for s in st:
        if s['actor']=='A' and s['kind']=='TURN':
            b=s['boards']['A']; cur=s['round']
            idle[cur]={'hand':sorted(c['cardName'] for c in b['hand']),'bf':sorted(c['cardName'] for c in b['battlefield']),'act':0,'land':0}
        elif cur is not None and s['actor']=='A' and s['round']==cur:
            a=s.get('action') or {}
            if a.get('type')=='CAST_SPELL' or (a.get('type')=='ABILITY' and FETCH not in a.get('ability','')): idle[cur]['act']+=1
            if a.get('type')=='PLAY_LAND': idle[cur]['land']+=1
    per[(arm,opp,i)]=idle
    for r,v in idle.items():
        if r>=2: tot[arm,'turns']+=1; tot[arm,'idle']+=(v['act']==0)
print(dict(tot))
n=collections.Counter()
for (arm,opp,i),idl in per.items():
    if arm!='draft': continue
    g=per.get(('generic',opp,i),{})
    for r,v in idl.items():
        w=g.get(r)
        if not w or r<2 or w['hand']!=v['hand'] or w['bf']!=v['bf']: continue
        if (v['act']==0)!=(w['act']==0):
            who='draft-idle' if v['act']==0 else 'generic-idle'; n[who]+=1
            print(who,opp,i,'r',r,'hand',v['hand'])
print(dict(n))
