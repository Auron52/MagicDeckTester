import sys, glob
cat = {'(i)':'stompy__e001_g04 stompy__e132_g03 merfolk__e096_g17 merfolk__e176_g13 critter__e120_g07 critter__e172_g07 elementals__e055_g06 elementals__e123_g04 elementals__e147_g14 elementals__e154_g13 elementals__e164_g15 spirits__e085_g18 spirits__e170_g01 dragons__e162_g15',
 '(i)w':'merfolk__e008_g17 merfolk__e181_g02 critter__e054_g15 spirits__e075_g00 dragons__e007_g06',
 '(ii)':'stompy__e017_g08 stompy__e024_g11 stompy__e041_g08 stompy__e046_g17 stompy__e103_g04 burn__e055_g14 burn__e062_g17 burn__e114_g09 burn__e139_g18 burn__e148_g03 burn__e151_g08',
 '(N)':'merfolk__e032_g03 critter__e122_g07 critter__e199_g18 elementals__e000_g15 antilife__e182_g19',
 '(iii)':'merfolk__e087_g10 critter__e004_g09 dragons__e052_g03', '(E)':'antilife__e025_g18 antilife__e067_g10'}
res = {}
for f in sys.argv[1:]:
    for l in open(f):
        if l.startswith('[duel] '):
            d = dict(kv.split('=', 1) for kv in l.split()[1:]); res[d['job']] = d
for c, js in cat.items():
    out = []
    for j in js.split():
        for arm in ('R', 'Ra'):
            d = res.get(arm + '__' + j)
            out.append(f"{arm}:{j.split('__')[1][:4]}:" + ('?' if d is None else ('WIN' if d['winner'] == 'A' else f"L{d['round']}({d['a_life']})")))
    print(c, ' '.join(out))
