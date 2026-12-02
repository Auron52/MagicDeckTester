import json, re
M='/workspaces/MagicDeckTester/.claude/worktrees/maze-gen2/'
recs=[]
with open(M+'decks/Beasts/Beasts.keepmodel.exhaustive.raw.json.journal.bak1') as fh:
    for line in fh:
        if line.startswith('{"H"'):
            d=json.loads(line); recs.append((d['H'],d['s']))
log=open(M+'build/scratch/beasts-mulligan-scout.log').read().split('=== Beasts scout invocation')
runs=[[(int(m.group(1)),int(m.group(2))) for m in re.finditer(r'monitor: (\d+)s\s+phase=\S+.*?journal=(\d+)',p)] for p in log]
runs=[r for r in runs if r]; base=[0,631406]
W=[]
for ri,mons in enumerate(runs):
    pt,pj=0,0
    for t,j in mons:
        if pt>0 and j>pj:
            seg=recs[base[ri]+pj:base[ri]+j]
            H7=all(h==7 for h,_ in seg)
            ws=[s for _,s in seg]
            W.append(((t-pt)*32.0/len(seg), sum(ws)/len(ws), sum(1 for s in ws if s>=9)/len(ws), H7, len(seg)))
        pt,pj=t,j
from collections import Counter
print('s value histogram', sorted(Counter(s for _,s in recs).items()))
for c,m,nw,h7,n in sorted(W):
    print('cost %.3f  mean_wt %.2f  nonwin %.3f  %s n=%d'%(c,m,nw,'H7' if h7 else 'sub',n))
# simple correlation
import math
xs=[w[1] for w in W if w[3]]; ys=[w[0] for w in W if w[3]]
mx=sum(xs)/len(xs); my=sum(ys)/len(ys)
r=sum((a-mx)*(b-my) for a,b in zip(xs,ys))/math.sqrt(sum((a-mx)**2 for a in xs)*sum((b-my)**2 for b in ys))
print('H7 windows corr(cost, mean win turn) = %.3f'%r)
