"""Review completed table-ON data without promoting GT or judging adoption."""
import datetime
import hashlib
import importlib.util
import json
from pathlib import Path
import re
ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex')
BASE=ROOT/'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214'
OUT=BASE/'table-on'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
receipt=json.loads((OUT/'receipt.json').read_text())
assert receipt['stage']=='CANONICAL_TIERS_TERMINATED_REQUIRES_COMPLETE_EVIDENCE_REVIEW'
assert receipt['returncode'] in (0,1) and not receipt.get('guard_fired')
assert receipt['source']=='c9aec00fb0c0af967049a904d9ab6256edc08f6b'
assert receipt['test']=='7bcb318abd430688569c2bf2d46732fddfcbf98b'
assert receipt['scripts']=='cc85d3c2546dd9365c53839b43aa6c0834a24f52'
assert receipt['actual_nproc']==32
assert 'MTG_EXHAUSTIVE_PROFILE' not in receipt['environment']
assert 'MTG_EXHAUSTIVE_BOTTOM' not in receipt['environment']
assert not (ROOT/'decks/CMC Burn/CMC Burn.value.json').exists()
for p,h in receipt['pins'].items(): assert sha(Path(p))==h,p
for p,h in json.loads((OUT/'tier-evidence-sha256.json').read_text()).items(): assert sha(OUT/p)==h,p
report=(OUT/'phase.log').read_text()
assert 'Scenarios: 780 passed, 0 failed, 0 error' in report
assert '0 play-drift, 0 shuffle-dead, 0 board-diverged, 0 enum-gap, 0 mull-drift, 0 contract-fail' in report
assert 'REQUIRE-BEAT: all 2 game(s) strictly beaten' in report
assert 'Combined (smoke regression overnight): REGRESSION DETECTED' in report
spec=importlib.util.spec_from_file_location('cmc_gt_fingerprint',ROOT/'test/check_gt_logs.py')
fnv=importlib.util.module_from_spec(spec);spec.loader.exec_module(fnv)

def wins(p,n):
    rows=[s.split() for s in p.read_text().splitlines() if s.strip()]
    assert len(rows)==n and [int(r[0]) for r in rows]==list(range(n)),p
    assert all(len(r)==3 and re.fullmatch('[0-9a-f]{16}',r[2]) for r in rows),p
    return [(int(r[1]),r[2]) for r in rows]

score=lambda t:t if t>0 else 9
cases=[]
for tier in ('smoke','regression','overnight'):
    run=OUT/'tier-evidence'/tier
    oldrun=BASE/'baseline-off/tier-evidence'/tier
    jobs=json.loads((run/'manifest.json').read_text())['jobs']
    oldjobs=json.loads((oldrun/'manifest.json').read_text())['jobs']
    clean=lambda j:{k:v for k,v in j.items() if k!='weight'}
    assert {j['name']:clean(j) for j in jobs}=={j['name']:clean(j) for j in oldjobs}
    env=dict(s.split('=',1) for s in (OUT/'final-results'/f'{tier}.env').read_text().splitlines() if s.strip())
    assert set(env)=={j['name'] for j in jobs}
    batch=(run/'batch.log').read_text()
    for j in jobs:
        name,n=j['name'],j['games']
        old=wins(oldrun/'wins'/f'{name}.wins',n)
        assert wins(ROOT/'test/gt_logs'/f'{name}.wins',n)==old
        new=wins(run/'wins'/f'{name}.wins',n)
        avg=fnv.avg_turns([t for t,d in new])
        digest=f'{fnv.fold([int(d,16) for t,d in new]):016x}'
        assert env[name]==f'{avg:.4f}/{digest}'
        matches=re.findall(rf'^{re.escape(name)}: played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ',batch,re.M)
        assert len(matches)==1 and matches[0]==(str(n),f'{avg:.4f}',digest)
        changes=[{'game_index':i,'old_turn':a[0],'new_turn':b[0],'old_digest':a[1],'new_digest':b[1],
                  'score_delta':score(b[0])-score(a[0])} for i,(a,b) in enumerate(zip(old,new)) if a!=b]
        cases.append({'name':name,'tier':tier,'format':'2HG' if name.startswith('cmcburn2hg_') else 'solo',
                      'searched':'_d0_' not in name,'games':n,'old_mean':fnv.avg_turns([t for t,d in old]),
                      'new_mean':avg,'total_score_delta':sum(c['score_delta'] for c in changes),
                      'slower':sum(c['score_delta']>0 for c in changes),'faster':sum(c['score_delta']<0 for c in changes),
                      'same_score_digest_changed':sum(c['score_delta']==0 for c in changes),'changes':changes})
assert len(cases)==25 and sum(c['games'] for c in cases)==14325
summary={'reviewed_at':datetime.datetime.now(datetime.timezone.utc).isoformat(),
         'classification':'TABLE_ON_COMPLETE_FINGERPRINTS_AND_GATES_PASS_ATTRIBUTION_PENDING',
         'all_25_cases_14325_games_complete':True,'fingerprints_and_gates_reviewed':True,
         'receipt_sha256':sha(OUT/'receipt.json'),'cases':cases,'ground_truth_accepted':False,'table_adopted':False}
assert not (OUT/'terminal-reviewed.json').exists(),'Immutable review'
(OUT/'terminal-reviewed.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps({k:v for k,v in summary.items() if k!='cases'},indent=2))
for c in cases: print(json.dumps({k:v for k,v in c.items() if k!='changes'}))
