import json, re, random, sys, collections
S='/workspaces/MagicDeckTester/build/scratch/duel/exp2'
O='/workspaces/MagicDeckTester/build/scratch/duel/lossrc'
man={j['name']:j for j in json.load(open(S+'/manifest.json'))['jobs']}
duel={}
for l in open(S+'/batch.err'):
    if l.startswith('[duel] job=B__'):
        d=dict(kv.split('=',1) for kv in l.split()[1:])
        duel[d['job']]=d
focus={'stompy':7,'burn':6,'merfolk':6,'critter':6,'elementals':6,'spirits':3,'dragons':3,'antilife':3}
rng=random.Random(20261204)
jobs=[]; picked=collections.defaultdict(list)
for deck,n in focus.items():
    losses=sorted(k for k,d in duel.items() if k.split('__')[1]==deck and d['winner']!='A')
    sel=rng.sample(losses,min(n,len(losses)))
    for k in sorted(sel):
        j=dict(man[k]); j['duel']=dict(j['duel']); j['duel']['log']=True
        j['duel']['share_mulligan']=False
        jobs.append(j); picked[deck].append((k,duel[k]['round'],duel[k]['a_life'],duel[k]['a_play']))
json.dump({'jobs':jobs},open(O+'/manifest.json','w'),indent=1)
for d,v in picked.items(): print(d,v)
print(len(jobs))
