import json,glob,sys
D='/workspaces/MagicDeckTester/build/scratch/duel/castorder'
deals=sys.argv[1:]
for deal in deals:
    for arm,dd in (('CO_draft','ab'),('CO_generic','ab'),('PG_draft','pg')):
        fs=glob.glob(f'{D}/{dd}/out/trace/{arm}__{deal}_gi*_duel.json')
        if not fs: print(deal,arm,'missing'); continue
        d=json.load(open(fs[0])); st=d['steps']
        ts=[s for s in st if s['actor']=='A' and s['kind']=='TURN']
        out=[]
        for t in ts[:2]:
            r=t['round']
            acts=[s for s in st if s['actor']=='A' and s['round']==r and s['kind'] not in ('TURN','END_TURN')]
            out.append(' '.join(f"{s['kind'][:4]}:{(s.get('action') or {}).get('cardName')}" for s in acts))
        hand=sorted(c['cardName'] for c in ts[0]['boards']['A']['hand'])
        print(f"{deal:12s} {arm:10s} {'WIN ' if d['result']['winner']=='A' else 'loss'} rnd{d['result'].get('round','?')} | T1: {out[0]} | T2: {out[1] if len(out)>1 else ''}")
    print('   hand:',hand)
