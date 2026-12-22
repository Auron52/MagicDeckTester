import json,glob,sys,re
# t1pass.py <dir> [arm...]: EE's FIRST turn: a one-mana mana piece (Exploration / Utopia Sprawl / Wild Growth) in hand
# with a green source available (Forest, Temple Garden, a fetch), and NO spell cast that turn.
D=sys.argv[1]; arms=sys.argv[2:] or ['draft','generic']
GREEN=('Forest','Temple Garden','Wooded Foothills','Windswept Heath')
PIECES=('Exploration','Utopia Sprawl','Wild Growth')
for arm in arms:
    rows=[]
    for f in sorted(glob.glob(f'{D}/out/trace/CO_{arm}__*_duel.json')):
        x=re.search(r'CO_\w+?__(\w+?__\d+)_gi',f).group(1)
        d=json.load(open(f)); st=d['steps']
        t=[s for s in st if s['actor']=='A' and s['kind']=='TURN']
        if not t: continue
        r=t[0]['round']; hand=[c['cardName'] for c in t[0]['boards']['A']['hand']]
        acts=[s for s in st if s['actor']=='A' and s['round']==r and s['kind'] in ('PLAY_LAND','CAST_SPELL','ABILITY','DRAW')]
        drawn=[(s.get('action') or {}).get('cardName') for s in acts if s['kind']=='DRAW']
        h=hand+drawn
        if any(p in h for p in PIECES) and any(g in h for g in GREEN) and not any(s['kind']=='CAST_SPELL' for s in acts):
            rows.append((x,d['result']['winner']=='A',[(s.get('action') or {}).get('cardName') for s in acts],sorted(h)))
    print(arm,len(rows))
    for r in rows: print('  ',r[0],'WIN' if r[1] else 'loss',r[2],r[3])
