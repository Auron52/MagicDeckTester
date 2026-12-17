import json,sys
D='/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete'
out=sys.argv[1]; names=sys.argv[2:]
for arm,pre in (('original','old__'),('sidecar','trial__')):
    m=json.load(open(f'{D}/published_pure_sidecar_{arm}/manifest.json'))
    byname={j['name']:j for j in m['jobs']}
    jobs=[byname[pre+n] for n in names]
    m2=dict(m); m2['jobs']=jobs
    json.dump(m2,open(f'{out}-{arm}.json','w'),indent=1)
    meta=json.load(open(f'{D}/published_pure_sidecar_{arm}/meta.json'))
    with open(f'{out}-{arm}.env','w') as f:
        for k,v in meta['flags'].items():
            if k!='MTG_RSS_CAP_GB': f.write(f'export {k}={v}\n')
print(json.dumps(m['same_seed_inflight']))
