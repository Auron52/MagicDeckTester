# Per-cell COST from the scout's own timing: journal records (completion order) x monitor windows.
import json, re, sys, collections
M='/workspaces/MagicDeckTester/.claude/worktrees/maze-gen2/'
probe=json.load(open(M+'decks/Beasts/Beasts.keepmodel.exhaustive.raw.json.probe'))
buckets=[b[0] for b in probe['buckets']]
comps={}; vals={}
for sz in probe['sizes']:
    H=sz['H']
    for i,e in enumerate(sz['entries']):
        comps[(H,i)]=e['comp']; vals[(H,i)]=e['sum']
del probe
recs=[]
with open(M+'decks/Beasts/Beasts.keepmodel.exhaustive.raw.json.journal.bak1') as fh:
    for line in fh:
        if not line.startswith('{"H"'): continue
        try: d=json.loads(line)
        except Exception: break
        recs.append((d['H'],d['i'],d['p'],d['s']))
print('records',len(recs))
# verify index->comp mapping by win-turn agreement
agree=sum(1 for (H,i,p,s) in recs[:200000] if (H,i) in vals and abs(vals[(H,i)][p]-s)<1e-9)
print('win-turn agreement on first 200k: %d'%agree)
log=open(M+'build/scratch/beasts-mulligan-scout.log').read().split('=== Beasts scout invocation')
runs=[]
for part in log:
    mons=[(int(m.group(1)),int(m.group(2))) for m in re.finditer(r'monitor: (\d+)s\s+phase=\S+.*?journal=(\d+)',part)]
    if mons: runs.append(mons)
print('runs',[len(r) for r in runs], [r[-1] for r in runs])
base=[0, 631406]
rows=[]  # (cost_per_rec_thread_s, list of recs)
for ri,mons in enumerate(runs):
    prev_t,prev_j=0,0
    for t,j in mons:
        n=j-prev_j; dt=t-prev_t
        if n>0 and prev_t>0:
            seg=recs[base[ri]+prev_j: base[ri]+j]
            rows.append((dt*32.0/n, seg, ri, t))
        prev_t,prev_j=t,j
# per-window summary + attribute
cell_cost=collections.defaultdict(float)
feat_cost=collections.defaultdict(float); feat_n=collections.defaultdict(float)
tot_cost=0; tot_n=0
for c,seg,ri,t in rows:
    H7=sum(1 for r in seg if r[0]==7)
    print('run%d t=%5d recs=%6d H7=%5.1f%% cost/rec=%.3f thread-s'%(ri,t,len(seg),100.0*H7/len(seg),c))
    for (H,i,p,s) in seg:
        comp=comps[(H,i)]
        tot_cost+=c; tot_n+=1
        for b,k in enumerate(comp):
            if k>0: feat_cost[b]+=c; feat_n[b]+=1
print('overall mean cost/rec %.3f'%(tot_cost/tot_n))
print('bucket: mean cost of records whose hand holds it (vs overall)')
for b in sorted(feat_n,key=lambda b:-feat_cost[b]/feat_n[b]):
    print('  %-28s n=%8d mean=%.3f'%(buckets[b],feat_n[b],feat_cost[b]/feat_n[b]))
