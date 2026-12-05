import json, copy, random, collections
S='/workspaces/MagicDeckTester/build/scratch/duel'
loss=collections.defaultdict(list)
for l in open(S+'/exp5/batch.err'):
    if l.startswith('[duel] job=RDW__'):
        d=dict(kv.split('=',1) for kv in l.split()[1:])
        arm,deck,pair=d['job'].split('__')
        if deck in ('stompy','critter','elementals') and not (d['winner']=='A' and int(d['round'])<=12): loss[deck].append(pair)
rng=random.Random(20261205); pick={}
for deck in sorted(loss):
    pick[deck]=sorted(rng.sample(sorted(loss[deck]),7)); print(deck,len(loss[deck]),pick[deck])
m=json.load(open(S+'/exp5/manifest.json')); out=[]
for j in m['jobs']:
    arm,deck,pair=j['name'].split('__')
    if arm=='RDW' and pair in pick.get(deck,[]):
        k=copy.deepcopy(j); k['duel']['log']=True; out.append(k)
json.dump({'jobs':out},open(S+'/s10/cls/manifest.json','w'),indent=0); print(len(out))
