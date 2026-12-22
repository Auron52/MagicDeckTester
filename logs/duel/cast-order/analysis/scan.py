import json,glob,sys,collections
D=sys.argv[1]
pres=[]; grove=collections.Counter(); gex=[]
for f in sorted(glob.glob(f'{D}/out/trace/CO_*_duel.json')):
    arm=f.split('/')[-1].split('__')[0][3:]; name=f.split('/')[-1].split('_gi')[0]
    st=json.load(open(f))['steps']
    for i,s in enumerate(st):
        a=s.get('action') or {}
        if s['actor']!='A' or a.get('type')!='CAST_SPELL': continue
        rnd,ph=s['round'],s['phase']
        same=[t for t in st[i+1:] if t['round']==rnd and t['phase']==ph and t['actor']=='A']
        if a.get('cardName')=="Enchantress's Presence":
            for k,t in enumerate(same):
                ta=t.get('action') or {}
                if ta.get('type')=='CAST_SPELL' and ta.get('cardName') in ('Wild Growth','Utopia Sprawl','Exploration'):
                    nxt=same[k+1] if k+1<len(same) else {}
                    drew=(nxt.get('action') or {}).get('type')=='DRAW'
                    pres.append((arm,name,rnd,ta['cardName'],drew,(nxt.get('action') or {}).get('cardName')))
        if a.get('cardName')=='Sterling Grove':
            if any((t.get('action') or {}).get('type')=='ABILITY' and (t.get('action') or {}).get('cardName')=='Sterling Grove' for t in same[:4]):
                # was the tutor before a later cast in the same main?
                idx=[k for k,t in enumerate(same) if (t.get('action') or {}).get('type')=='ABILITY' and (t.get('action') or {}).get('cardName')=='Sterling Grove'][0]
                later=[t for t in same[idx+1:] if (t.get('action') or {}).get('type')=='CAST_SPELL']
                grove[(arm, bool(later))]+=1
                if later: gex.append((arm,name,rnd,later[0]['action']['cardName']))
print('Presence then Aura/Exploration in one main (arm, job, round, card, Presence drew next):')
c=collections.Counter((p[0],p[4]) for p in pres); print(dict(c))
for p in pres:
    if p[0]=='draft' and p[4]: print('  ',p)
print('Grove cast + sacrificed in the same main (arm, a later cast followed):', dict(grove))
for g in gex[:10]: print('  ',g)
