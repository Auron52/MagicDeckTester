#!/usr/bin/env python3
"""mkgames.py <out.json> <row:gi,...> [key=value ...]  -- one single-game job per (row, gi), fields from cg_manifest.
Overrides: depth=8 budget_ms=0 (ints), drop abandon keys when budget_ms=0 given unless keep_abandon=1."""
import json,sys
S='/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard'
rows={j['name']:j for j in json.load(open(S+'/cg_manifest.json'))['jobs']}
out=sys.argv[1]; specs=sys.argv[2].split(','); ov={}
for kv in sys.argv[3:]:
    k,v=kv.split('='); ov[k]=int(v) if v.lstrip('-').isdigit() else v
jobs=[]
for sp in specs:
    r,gi=sp.rsplit(':',1); gi=int(gi)
    if not r.startswith('creature_giving'): r='creature_giving_'+r
    j=dict(rows[r]); base=j['seed']
    j.update(seed=base+gi, game_index=gi, games=1, name=f"{r}__gi{gi}")
    for k in ('weight',): j.pop(k,None)
    if 'depth' in ov:
        j['depth']=ov['depth']; j['ignore_play_profile']=True
    if 'budget_ms' in ov: j['budget_ms']=ov['budget_ms']
    if ov.get('budget_ms')==0 and not ov.get('keep_abandon'):
        j.pop('abandon_units',None)
    jobs.append(j)
json.dump({'jobs':jobs},open(out,'w'),indent=1)
print(len(jobs),'jobs')
