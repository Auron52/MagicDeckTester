import json,glob,sys,re
D='/workspaces/MagicDeckTester/build/scratch/duel/castorder'
deal=sys.argv[1]; arms=sys.argv[2:] or ['CO_draft','PG_draft','CO_generic']
for arm in arms:
    dd='pg' if arm.startswith('PG') else 'ab'
    f=glob.glob(f'{D}/{dd}/out/trace/{arm}__{deal}_gi*_duel.json')[0]
    st=json.load(open(f))['steps']
    t=[s for s in st if s['actor']=='A' and s['kind']=='TURN'][0]; r=t['round']
    rows=[]
    for s in st:
        if s['round']!=r: continue
        for w in s.get('why',[]):
            m=re.match(r'\[fd\] A T\d+ full-line.*? d(\d): (\d+) pass.*?chose (.*) \((.*?)\)$',w)
            if m: rows.append(f"d{m.group(1)} {m.group(3)[:45]:45s} {m.group(4)}")
    acts=[f"{s['kind'][:4]}:{(s.get('action') or {}).get('cardName')}" for s in st if s['round']==r and s['actor']=='A' and s['kind'] in ('PLAY_LAND','CAST_SPELL','ABILITY')]
    print('=====',arm,deal,acts,len(rows),'fd solves')
    for i,x in enumerate(rows): print(f'  {i:2d} {x}')
