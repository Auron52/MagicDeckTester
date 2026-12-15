"""Record ALL canonical attribution verdicts and every searched slower game.

Mirrors the canonical classification from the pinned unmodified test tool.
Unexplained cases are inputs for the prescribed bottom-method residue replay;
this report cannot accept GT or approve a table.
"""
import collections
import datetime
import hashlib
import json
from pathlib import Path

ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex')
BASE=ROOT/'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214'
OUT=BASE/'table-attribution-forward'
SCRATCH=Path('/workspaces/MagicDeckTester/build/scratch/cmc-adoption-attribution-r5-20261215')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
r=json.loads((OUT/'receipt.json').read_text())
assert r['stage']=='CANONICAL_ATTRIBUTION_REPLAYS_COMPLETE_REQUIRES_RESIDUE_REVIEW'
assert all(d['baselines_reproduced'] for d in r['decks'].values())
assert not r.get('guard_fired')
for p,h in r['pins'].items():assert sha(Path(p))==h,p
jobs=json.loads((OUT/'pooled-run/manifest.json').read_text())['jobs']
assert len(jobs)==25 and sum(j['games'] for j in jobs)==14325

def wins(p,n):
    rows=[s.split() for s in p.read_text().splitlines() if s.strip()]
    assert len(rows)==n and [int(s[0]) for s in rows]==list(range(n)),p
    return {int(i):(int(t),d) for i,t,d in rows}

def trace(deck,arm,key,gi):
    d=json.loads((SCRATCH/deck/arm/'trace'/f'{key}_gi{gi}.json').read_text())
    seq=d['mulliganSequence'];kept=next(m for m in seq if m.get('kept'))
    return {'mulls':kept['attempt'],'kept':sorted(c['card'] for c in d['openingHand']),
            'decisions':[(m['attempt'],m['kept'],[c['card'] for c in m.get('bottomed',[])]) for m in seq],
            'hands':[[c['card'] for c in m['hand']] for m in seq],
            'turns':json.dumps(d['turns'],sort_keys=True)}

score=lambda t:t if t>0 else 9
cases=[];unexplained=[];grand=collections.Counter();slower=[]
for j in jobs:
    key,n=j['name'],j['games'];deck='cmcburn2hg' if key.startswith('cmcburn2hg_') else 'cmcburn'
    tier=next(t for t in ('smoke','regression','overnight') if f'_{t}_' in key)
    off=wins(SCRATCH/deck/'off/wins'/f'{key}.wins',n)
    on=wins(SCRATCH/deck/'on/wins'/f'{key}.wins',n)
    assert off==wins(ROOT/'test/gt_logs'/f'{key}.wins',n)
    assert on==wins(BASE/'table-on/tier-evidence'/tier/'wins'/f'{key}.wins',n)
    counts=collections.Counter();changes=[]
    for gi in range(n):
        if off[gi]==on[gi]:counts['unchanged']+=1;continue
        a,b=trace(deck,'off',key,gi),trace(deck,'on',key,gi)
        if a['kept']!=b['kept']:
            reason='different_mulligan_count' if a['mulls']!=b['mulls'] else 'different_bottom'
        elif (a['hands']==b['hands'] and a['decisions']!=b['decisions'] and
              [(x,y,sorted(z)) for x,y,z in a['decisions']]==[(x,y,sorted(z)) for x,y,z in b['decisions']]):
            reason='bottom_order_only_same_play' if a['turns']==b['turns'] else 'bottom_order_reached_by_play'
        else:reason='UNEXPLAINED_SAME_KEPT_HAND'
        counts[reason]+=1
        record={'case':key,'game_index':gi,'physical_seed':j['seed']+gi,
                'old_turn':off[gi][0],'new_turn':on[gi][0],'old_digest':off[gi][1],'new_digest':on[gi][1],
                'score_delta':score(on[gi][0])-score(off[gi][0]),'classification':reason,
                'old_mulls':a['mulls'],'new_mulls':b['mulls'],'old_kept':a['kept'],'new_kept':b['kept'],
                'old_decisions':a['decisions'],'new_decisions':b['decisions'],
                'hands_identical':a['hands']==b['hands'],'turns_identical':a['turns']==b['turns']}
        changes.append(record)
        if reason.startswith('UNEXPLAINED'):unexplained.append(record)
        if '_d0_' not in key and record['score_delta']>0:slower.append(record)
    grand.update(counts)
    cases.append({'name':key,'tier':tier,'format':deck,'games':n,'counts':dict(counts),'changes':changes})
assert sum(grand.values())==14325
summary={'reviewed_at':datetime.datetime.now(datetime.timezone.utc).isoformat(),
         'classification':'ALL_CANONICAL_VERDICTS_RECORDED_RESIDUE_PENDING' if unexplained else 'ALL_CHANGED_GAMES_ATTRIBUTED',
         'receipt_sha256':sha(OUT/'receipt.json'),'both_sides_reproduced':True,
         'canonical_tool_sha256':sha(ROOT/'test/keep_adoption_attribution.py'),
         'games':14325,'counts':dict(grand),'unexplained':unexplained,'cases':cases,
         'searched_slower_games':slower,'searched_slower_count':len(slower),
         'ground_truth_accepted':False,'table_adopted':False}
assert not (OUT/'all-game-review.json').exists(),'Immutable review'
(OUT/'all-game-review.json').write_text(json.dumps(summary,indent=2)+'\n')
# Residue manifest keeps table keep policy ON and changes only bottom method.
residue_jobs=[]
lookup={j['name']:j for j in jobs}
for d in unexplained:
    j=lookup[d['case']]
    residue_jobs.append(dict(j,name=f"{d['case']}__gi{d['game_index']}",seed=d['physical_seed'],game_index=d['game_index'],games=1))
(OUT/'residue-manifest.json').write_text(json.dumps({'jobs':residue_jobs},indent=2)+'\n')
print(json.dumps({k:v for k,v in summary.items() if k not in ('cases','searched_slower_games','unexplained')},indent=2))
print(json.dumps({'residue_jobs':len(residue_jobs),'searched_slower_by_reason':dict(collections.Counter(d['classification'] for d in slower))}))
