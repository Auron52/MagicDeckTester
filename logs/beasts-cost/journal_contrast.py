import json, re, collections
M='/workspaces/MagicDeckTester/.claude/worktrees/maze-gen2/'
probe=json.load(open(M+'decks/Beasts/Beasts.keepmodel.exhaustive.raw.json.probe'))
buckets=[b[0] for b in probe['buckets']]
comps={}
for sz in probe['sizes']:
    for i,e in enumerate(sz['entries']): comps[(sz['H'],i)]=e['comp']
del probe
recs=[]
with open(M+'decks/Beasts/Beasts.keepmodel.exhaustive.raw.json.journal.bak1') as fh:
    for line in fh:
        if line.startswith('{"H"'):
            d=json.loads(line); recs.append((d['H'],d['i']))
log=open(M+'build/scratch/beasts-mulligan-scout.log').read().split('=== Beasts scout invocation')
runs=[[(int(m.group(1)),int(m.group(2))) for m in re.finditer(r'monitor: (\d+)s\s+phase=\S+.*?journal=(\d+)',p)] for p in log]
runs=[r for r in runs if r]; base=[0,631406]
W=[]
for ri,mons in enumerate(runs):
    pt,pj=0,0
    for t,j in mons:
        if pt>0 and j>pj:
            seg=recs[base[ri]+pj:base[ri]+j]
            if all(h==7 for h,_ in seg):
                mean=[sum(comps[(h,i)][b] for h,i in seg)/len(seg) for b in range(len(buckets))]
                W.append(((t-pt)*32.0/len(seg),mean,len(seg)))
        pt,pj=t,j
print('windows',len(W))
W.sort(key=lambda w:w[0])
for tag,grp in (('cheapest5',W[:5]),('dearest5',W[-5:])):
    m=[sum(w[1][b] for w in grp)/5 for b in range(len(buckets))]
    print(tag,'cost',['%.2f'%w[0] for w in grp]); print('   ', ', '.join('%s %.2f'%(buckets[b][:12],m[b]) for b in range(len(buckets)) if m[b]>0.05))
