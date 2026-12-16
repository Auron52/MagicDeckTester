import collections
import json
from pathlib import Path
import re
import tarfile

ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
OUT=ROOT/'build/scratch/mana-proto-a/candidate-combined/conv-current-20261216'
OLD=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/diagnostics885-901/evidence.tar.gz')
with tarfile.open(OLD,'r:gz') as tf:
    old=json.load(tf.extractfile('conv896/result.json'))
manifest=json.loads((OUT/'manifest.json').read_text())
meta=json.loads((OUT/'meta.json').read_text())
job_re=re.compile(r'^(\S+): played=(\d+) ')
issue_re=re.compile(r'^\[mana-oracle\] ([A-Z-]+) seed=\d+ job=(\S+)')
played={}
for line in (OUT/'run.out').open(errors='replace'):
    m=job_re.match(line)
    if m: played[m[1]]=int(m[2])
expected={j['name']:j['games'] for j in manifest['jobs']}
problems={j:(expected[j],played.get(j)) for j in expected if played.get(j)!=expected[j]}
by_deck=collections.defaultdict(lambda:collections.defaultdict(lambda:collections.Counter()))
by_job=collections.defaultdict(collections.Counter)
for line in (OUT/'run.err').open(errors='replace'):
    m=issue_re.match(line)
    if m:
        cls,job=m.groups()
        if job not in expected:
            raise SystemExit(f'unexpected job: {job}')
        by_job[job][cls]+=1
for job,cls in by_job.items():
    deck_arm=job.split('__')[0]
    deck,arm=deck_arm.split('@')
    by_deck[deck][arm].update(cls)
selected=set(old['selected_totals']['off'])|set(old['selected_totals']['augideal'])
selected|={'CAPPED-DECISION','UNMODELED'}
result={'status':'COMPLETE' if not problems and meta.get('engine_exit')==0 else 'INCOMPLETE',
        'source':meta['source'],'source_tree':meta['source_tree'],'binary_sha256':meta['binary_sha256'],
        'engine_exit':meta.get('engine_exit'),'expected_jobs':len(expected),'completed_jobs':len(played),
        'expected_games':sum(expected.values()),'completed_games':sum(played.values()),
        'job_problems':problems,'selected_classes':sorted(selected),
        'selected_totals':{},'all_class_totals':{},'by_deck':{}}
for arm in ('off','augideal'):
    result['selected_totals'][arm]=dict(sum((collections.Counter({c:n for c,n in by_deck[d][arm].items() if c in selected}) for d in by_deck),collections.Counter()))
    result['all_class_totals'][arm]=dict(sum((by_deck[d][arm] for d in by_deck),collections.Counter()))
for d in sorted({j.split('@')[0] for j in expected}):
    result['by_deck'][d]={}
    for arm in ('off','augideal'):
        c=by_deck[d][arm]
        result['by_deck'][d][arm]={'played':sum(n for j,n in played.items() if j.startswith(d+'@'+arm+'__')),
                                  'selected_issues':{k:v for k,v in c.items() if k in selected},
                                  'all_classes':dict(c)}
(OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n')
print('status',result['status'],'jobs',len(played),'/',len(expected),'games',sum(played.values()),'/',sum(expected.values()))
print('selected classes',sorted(selected))
for arm in ('off','augideal'):
    print(arm,'old',old['selected_totals'][arm],'new',result['selected_totals'][arm])
for d in sorted(result['by_deck']):
    oldd=old['by_deck'][d]; newd=result['by_deck'][d]
    if any(oldd[arm]['selected_issues']!=newd[arm]['selected_issues'] for arm in ('off','augideal')):
        print(d,'old',oldd['off']['selected_issues'],oldd['augideal']['selected_issues'],
              'new',newd['off']['selected_issues'],newd['augideal']['selected_issues'])
