import gzip
import json
from pathlib import Path
import re

ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
REVIEW=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
OUT=ROOT/'build/scratch/mana-proto-a/candidate-combined/fresh1536000-later-traces'
FULL=REVIEW/'logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-complete/all-games.json.gz'
with gzip.open(FULL,'rt') as f: full=json.load(f)
manifest=json.loads((OUT/'manifest.json').read_text())
meta=json.loads((OUT/'meta.json').read_text())
assert meta['engine_exit']==0
assert '=== BATCH done (12 jobs, 12 games) ===' in (OUT/'batch.out').read_text()
assert not re.search(r'\[FD-(?:VIOLATION|DIVERGENCE)\]',(OUT/'batch.err').read_text())
rows={}
for j in manifest['jobs']:
    name=j['name']; seed=j['seed']; deck=name.split('__',1)[1].split('_hasteship')[0]
    arm=name.split('__',1)[0]
    stem=OUT/'wins'/name
    wt_line=(stem.with_suffix('.wins')).read_text().strip().split()
    units_line=(stem.with_suffix('.units')).read_text().strip().split()
    assert int(wt_line[0])==seed==int(units_line[0])
    wt=int(wt_line[1]); digest=wt_line[2]; units=int(units_line[1])
    expected=full[deck][arm][str(seed)]
    assert (wt,digest,units)==(expected['wt'],expected['digest'],expected['units']),(name,wt,digest,units,expected)
    trace=json.loads((OUT/'traces'/f'{name}_gi{seed}.json').read_text())
    assert trace['seed']==seed and trace['result']['turn']==wt
    rows[(seed,arm)]={'name':name,'wt':wt,'digest':digest,'units':units,'trace':trace}

def actions(phase):
    return [f"{a['type']}:{a.get('cardName','')}" for a in phase['actions']]
report=[]
for seed in meta['seeds']:
    o=rows[(seed,'old')]; a=rows[(seed,'trial')]
    ot=o['trace']; at=a['trace']
    assert ot['openingHand']==at['openingHand'],seed
    assert [(x['attempt'],x['kept']) for x in ot['mulliganSequence']]==[(x['attempt'],x['kept']) for x in at['mulliganSequence']]
    first=None
    for i,(x,y) in enumerate(zip(ot['turns'],at['turns'])):
        if (x['turn'],x['phase']) != (y['turn'],y['phase']):
            raise AssertionError((seed,i,'phase mismatch'))
        if x['actions']!=y['actions']:
            first={'phase_index':i,'turn':x['turn'],'phase':x['phase'],
                   'old_actions':actions(x),'trial_actions':actions(y)}
            break
    assert first is not None,seed
    report.append({'deck':ot['deckId'].split('__',1)[1].split('_hasteship')[0],
                   'seed':seed,'old_wt':o['wt'],'trial_wt':a['wt'],
                   'old_units':o['units'],'trial_units':a['units'],
                   'first_action_difference':first})
(OUT/'comparisons.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
