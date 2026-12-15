"""Review actual expanded OFF baseline and measured, exact ten-game attribution.

Keeps the original exact-prefix audit intact. This forward review admits only
measured cache-clear digest changes, never changes to old win turns.
No engine or GT mutation. Saves final env/results before a later table-ON run.
"""
import datetime
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import shutil

ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex')
BASE = ROOT / 'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214'
OUT = BASE / 'baseline-off'
DIAG = OUT / 'digest-attribution'

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def wins(p):
    rows = [s.split() for s in p.read_text().splitlines() if s.strip()]
    assert all(len(r) == 3 and re.fullmatch('[0-9a-f]{16}', r[2]) for r in rows), p
    assert [int(r[0]) for r in rows] == list(range(len(rows))), p
    return {int(r[0]): (int(r[1]), r[2]) for r in rows}

def load(name, p):
    spec = importlib.util.spec_from_file_location(name, p)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod

original = load('cmc_original_auditor', BASE / 'audit_coverage_extension.py')
fnv = load('cmc_fingerprint', ROOT / 'test/check_gt_logs.py')
receipt = json.loads((OUT / 'receipt.json').read_text())
assert receipt['stage'] == 'CANONICAL_TIERS_TERMINATED_REQUIRES_COMPLETE_EVIDENCE_REVIEW'
assert receipt['returncode'] == 1 and not receipt.get('guard_fired')
assert receipt['source'] == 'c9aec00fb0c0af967049a904d9ab6256edc08f6b'
assert receipt['test'] == '439026659fda895bc4192a0fd46211f83f8864b9'
assert receipt['scripts'] == 'cc85d3c2546dd9365c53839b43aa6c0834a24f52'
assert receipt['environment']['MTG_EXHAUSTIVE_PROFILE'] == 'none'
assert receipt['actual_nproc'] == 32
for p, expected in receipt['pins'].items():
    assert sha(Path(p)) == expected, p
for p, expected in json.loads((OUT / 'tier-evidence-sha256.json').read_text()).items():
    assert sha(OUT / p) == expected, p
report = (OUT / 'phase.log').read_text()
assert 'Scenarios: 780 passed, 0 failed, 0 error' in report
assert '0 play-drift, 0 shuffle-dead, 0 board-diverged, 0 enum-gap, 0 mull-drift, 0 contract-fail' in report
assert 'REQUIRE-BEAT: all 2 game(s) strictly beaten' in report
assert 'Combined (smoke regression overnight): REGRESSION DETECTED' in report
index_path = BASE / 'original-gt-index.json'
assert sha(index_path) == '7ad2cdec6f49c87e7157a43f98faa80dd480220ad916085288f3b8c0779784f0'
index = json.loads(index_path.read_text())
for item in index['files']:
    assert sha(BASE / 'original-gt' / item['name']) == item['sha256']
expected_names = {Path(item['name']).stem for item in index['files']}
assert len(expected_names) == 25

# The only exception inventory comes from two actual fresh diagnostic arms.
diag = json.loads((DIAG / 'receipt.json').read_text())
assert diag['stage'] == 'ALL_TEN_DIGESTS_ATTRIBUTED_TO_EXISTING_POST_MULL_CACHE_CLEAR'
assert diag['default_reproduced'] == diag['legacy_digest_recovered'] == 10
assert not diag.get('guard_fired') and not diag['adoption'] and not diag['ground_truth_accepted']
for p, expected in diag['pins'].items():
    assert sha(Path(p)) == expected, p
allow = {}
for d in diag['differences']:
    key = (d['case'], d['game_index'])
    assert key not in allow and d['old'][0] == d['current'][0]
    allow[key] = (tuple(d['old']), tuple(d['current']))
    for arm, value in [('default-clear', d['current']), ('legacy-carry', d['old'])]:
        rows = (DIAG / arm / 'wins' / (d['name'] + '.wins')).read_text().splitlines()
        assert len(rows) == 1
        fields = rows[0].split()
        assert len(fields) == 3 and int(fields[0]) == d['game_index']
        assert (int(fields[1]), fields[2]) == tuple(value)
assert len(allow) == 10

extensions = {'cmcburn2hg_regression_d5_s2002': (50, 75)}
extensions.update({f'cmcburn_overnight_d5_s{s}': (300, 425) for s in (4004,5005,6006,7007)})
seen, changed, cases = set(), set(), []
finals = OUT / 'final-results'
assert not finals.exists(), 'Immutable review bank; preserve previous review'
finals.mkdir()
for tier in ('smoke','regression','overnight'):
    run = OUT / 'tier-evidence' / tier
    jobs = json.loads((run / 'manifest.json').read_text())['jobs']
    env_path = ROOT / f'test/results/{tier}.env'
    env = dict(line.split('=', 1) for line in env_path.read_text().splitlines() if line.strip())
    assert set(env) == {job['name'] for job in jobs}
    batch = (run / 'batch.log').read_text()
    shutil.copyfile(env_path, finals / f'{tier}.env')
    shutil.copyfile(ROOT / f'test/regression_result_{tier}.txt', finals / f'{tier}-result.txt')
    for job in jobs:
        name = job['name']
        assert name not in seen and name in expected_names
        seen.add(name)
        assert job['profile'] == 'decks/CMC Burn/CMC Burn.profile.json'
        assert 'exhaustive_profile' not in job and 'exhaustive_bottom' not in job
        old = wins(BASE / 'original-gt' / f'{name}.wins')
        new = wins(run / 'wins' / f'{name}.wins')
        assert len(new) == job['games']
        assert (len(old), len(new)) == extensions.get(name, (len(old), len(old)))
        diffs = []
        for gi, value in old.items():
            assert new[gi][0] == value[0], (name, gi, 'OLD WIN TURN MOVED')
            if new[gi] != value:
                key = (name, gi)
                assert allow.get(key) == (value, new[gi]), (key, 'UNATTRIBUTED DIGEST')
                changed.add(key)
                diffs.append(gi)
        avg = fnv.avg_turns([t for t,d in new.values()])
        digest = f'{fnv.fold([int(d,16) for t,d in new.values()]):016x}'
        assert env[name] == f'{avg:.4f}/{digest}'
        matches = re.findall(rf'^{re.escape(name)}: played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ', batch, re.M)
        assert len(matches) == 1 and matches[0] == (str(len(new)), f'{avg:.4f}', digest), name
        cases.append({'name':name,'tier':tier,'old_games':len(old),'new_games':len(new),
                      'attributed_digest_game_indices':diffs,'average':avg,'digest':digest,
                      'old_sha256':sha(BASE / 'original-gt' / f'{name}.wins'),
                      'run_sha256':sha(run / 'wins' / f'{name}.wins')})
assert seen == expected_names and changed == set(allow)
assert sum(c['old_games'] for c in cases) == 13800
assert sum(c['new_games'] for c in cases) == 14325
summary = {'reviewed_at':datetime.datetime.now(datetime.timezone.utc).isoformat(),
           'classification':'EXPANDED_OFF_REVIEW_PASS_WITH_TEN_MEASURED_EXISTING_CACHE_CLEAR_DIGEST_UPDATES',
           'coverage_only':False,'existing_games_exact':False,'existing_win_turns_exact':True,
           'old_physical_games':13800,'old_turn_and_digest_exact':13790,
           'attributed_existing_digest_updates':10,'new_physical_games':525,
           'normal_terminal_and_table_off_environment_reviewed':True,
           'baseline_receipt_sha256':sha(OUT / 'receipt.json'),
           'diagnostic_receipt_sha256':sha(DIAG / 'receipt.json'),
           'original_strict_auditor_sha256':sha(BASE / 'audit_coverage_extension.py'),
           'cases':cases,'ground_truth_accepted':False,'table_adopted':False}
(OUT / 'expanded-off-reviewed.json').write_text(json.dumps(summary,indent=2)+'\n')
inventory = {str(p.relative_to(OUT)):sha(p) for p in [*finals.rglob('*'),*DIAG.rglob('*'),OUT/'expanded-off-reviewed.json'] if p.is_file()}
(OUT / 'forward-review-sha256.json').write_text(json.dumps(inventory,indent=2)+'\n')
print(json.dumps({k:v for k,v in summary.items() if k != 'cases'},indent=2))
