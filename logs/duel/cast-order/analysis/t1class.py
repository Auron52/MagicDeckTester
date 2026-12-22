# Per deal/arm: was the played T1 (no ramp cast) an EXACT aggregate tie with a ramp candidate, a 1-sample-turn margin,
# or larger? Exact only where descs map 1:1 to keys (fetch+Aura deals flagged '?').
import sys
src=open('/workspaces/MagicDeckTester/build/scratch/duel/castorder/pg/t1agg2.py').read().split('for deal in sys.argv[2:]:')[0]
G={}; exec(src,G); NW=16; recs=G['g']['recs']; full=G['full']
PIECES=('Exploration','Utopia Sprawl','Wild Growth')
deals='burn__03 burn__05 burn__14 burn__33 cyclone__03 cyclone__05 cyclone__14 cyclone__17 cyclone__30 cyclone__33 cyclone__36 merfolk__03 merfolk__05 merfolk__14 merfolk__30 merfolk__33 merfolk__35 stompy__03 stompy__30 stompy__33 stompy__35'.split()
arms=sys.argv[1:] or ['CO_draft','PG_draft','CO_generic']
for deal in deals:
    row=[f'{deal:12s}']
    for arm in arms:
        out,acts=recs(arm,deal)
        cast=any(a.startswith('CAST') for a in acts)
        r=full(out)
        if r is None: row.append(f"{arm}:{'CAST' if cast else 'pass'} unanimous"); continue
        cand,vals,used,n=r; cand=[c for c in cand if c in vals and None not in vals[c]]
        fetch=any('Heath(x' in c or 'Foothills(x' in c for c in cand)
        key=lambda c:(-sum(1 for x in vals[c] if x<NW),sum(vals[c]))
        ramp=[c for c in cand if any(p in c for p in PIECES)]
        non=[c for c in cand if c not in ramp]
        if not ramp: row.append(f"{arm}:{'CAST' if cast else 'pass'} no-ramp-cand"); continue
        br=min(ramp,key=key); bn=min(non,key=key)
        kr,kn=key(br),key(bn)
        if kr==kn: cls='EXACT-TIE'
        elif kr[0]!=kn[0]: cls=('ramp' if kr<kn else 'land')+f'+{abs(kr[0]-kn[0])}win'
        else: cls=('ramp' if kr<kn else 'land')+f' by {abs(kr[1]-kn[1])}t'
        row.append(f"{arm}:{'CAST' if cast else 'pass'} {cls}{' ?' if fetch else ''}{'' if used==n else ' (parse '+str(used)+'/'+str(n)+')'}")
    print(' | '.join(row))
