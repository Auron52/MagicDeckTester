import json,glob,sys
D='/workspaces/MagicDeckTester/build/scratch/duel/castorder'
deal=sys.argv[1]; arms=sys.argv[2:] or ['CO_draft','CO_generic','PG_draft']
for arm in arms:
    dd='pg' if arm.startswith('PG') else 'ab'
    f=glob.glob(f'{D}/{dd}/out/trace/{arm}__{deal}_gi*_duel.json')[0]
    st=json.load(open(f))['steps']
    t=[s for s in st if s['actor']=='A' and s['kind']=='TURN'][0]; r=t['round']
    print('=====',arm,deal,'round',r)
    for s in st:
        if s['round']==r and s['actor']=='A' or (s['round']==r and s['active']=='A'):
            for w in s.get('why',[]):
                if w.startswith('[search] A') or w.startswith('[fd] A') or w.startswith('    '): print(' ',w[:230])
            print('  >>',s['kind'],(s.get('action') or {}).get('cardName'))
