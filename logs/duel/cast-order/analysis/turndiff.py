import json,glob,sys,re,collections
# turndiff.py <dir> [-v]: for every A turn reached in BOTH arms from an identical start (same round, hand, battlefield,
# life, opp board), classify the difference in A's actions: same / sequence-only (same multiset, different order) /
# cast-set / land-or-fetch only / other. Outcome-paired tallies.
D=sys.argv[1]; V='-v' in sys.argv
per={}; res={}
def key(b): return (sorted(c['cardName'] for c in b['A']['hand']), sorted(c['cardName'] for c in b['A']['battlefield']),
                    b['A']['life'], sorted(c['cardName'] for c in b['B']['battlefield']), b['B']['life'])
for f in glob.glob(f'{D}/out/trace/CO_*_duel.json'):
    arm,opp,i=re.search(r'CO_(\w+?)__(\w+?)__(\d+)_gi',f).groups()
    d=json.load(open(f)); st=d['steps']; T={}; cur=None
    res[(arm,opp,i)]=d['result']['winner']=='A'
    for s in st:
        if s['actor']=='A' and s['kind']=='TURN': cur=s['round']; T[cur]={'k':key(s['boards']),'acts':[]}
        elif cur is not None and s['round']==cur and s['actor']=='A' and s['kind'] in ('PLAY_LAND','CAST_SPELL','ABILITY','REVEAL','DECLARE_ATTACK'):
            a=s.get('action') or {}
            if s['kind']=='REVEAL': T[cur]['acts'].append(('REVEAL',a.get('source'),tuple(x['cardName'] for x in a.get('lookedAt',[]))))
            elif s['kind']=='DECLARE_ATTACK': T[cur]['acts'].append(('ATTACK',s.get('text','')))
            else: T[cur]['acts'].append((a.get('type'),a.get('cardName'),a.get('ability','')[:20]))
        elif s['kind']=='TURN' and s['actor']!='A': cur=None
    per[(arm,opp,i)]=T
cls=collections.Counter(); ex=collections.defaultdict(list)
for (arm,opp,i),T in per.items():
    if arm!='draft': continue
    G=per.get(('generic',opp,i),{})
    for r in sorted(T):
        if r not in G or G[r]['k']!=T[r]['k']: break   # only the identical prefix of the game
        a,b=T[r]['acts'],G[r]['acts']
        if a==b: cls['same']+=1; continue
        ca=[x for x in a if x[0]!='PLAY_LAND' and not (x[0]=='ABILITY' and x[2].startswith('sacrifice it: search for l'))]
        cb=[x for x in b if x[0]!='PLAY_LAND' and not (x[0]=='ABILITY' and x[2].startswith('sacrifice it: search for l'))]
        if sorted(a)==sorted(b): c='sequence-only'
        elif ca==cb: c='land/fetch-only'
        elif sorted(ca)==sorted(cb): c='spell-sequence (+land diff)'
        else: c='cast-set'
        cls[c]+=1; ex[c].append((opp,i,r,res[('draft',opp,i)],res[('generic',opp,i)],a,b))
print(dict(cls))
for c,L in ex.items():
    w=sum(x[3] for x in L); g=sum(x[4] for x in L)
    print(f'== {c}: n={len(L)} draft wins {w} generic wins {g}')
    if V or c in ('sequence-only','spell-sequence (+land diff)'):
        for x in L: print('  ',x[0],x[1],'r',x[2],'D' if x[3] else 'd','G' if x[4] else 'g','\n      DRFT',x[5],'\n      GEN ',x[6])
