"""Read-only terminal review; never accepts GT or runs an engine."""
import datetime, hashlib, importlib.util, json, re, subprocess
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
NATIVE = ROOT / '.claude/worktrees/coin-viewer-controls-codex'
OLD = NATIVE / 'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214/table-on'
OUT = ROOT / 'logs/CMC_Burn_mullgen/r5-shared-landing-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
is_cmc = lambda k: k.startswith(('cmcburn_', 'cmcburn2hg_'))

def env(path):
    return dict(line.split('=', 1) for line in path.read_text().splitlines()
                if line and not line.startswith('#') and '=' in line)

receipt = json.loads((OUT / 'receipt.json').read_text())
assert receipt['stage'] == 'RELEASE_AND_FULL_SMOKE_TERMINATED_REQUIRES_PARITY_AND_GT_REVIEW'
assert not receipt.get('guard_fired')
assert receipt['phases']['release-build']['returncode'] == 0
assert receipt['phases']['full-smoke']['returncode'] in (0, 1)
for tree, expected in receipt['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + tree], cwd=ROOT, text=True).strip() == expected
spec = importlib.util.spec_from_file_location('gt_check', ROOT / 'test/check_gt_logs.py')
gt_check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gt_check)
got, gt = env(OUT / 'smoke.env'), env(ROOT / 'test/regression_gt.txt')
jobs = json.loads((ROOT / 'test/logs/smoke/manifest.json').read_text())['jobs']
assert {j['name'] for j in jobs} == set(got), 'Missing/extra smoke result'
assert all(k in gt for k in got), 'Unexpected new smoke case'
batch = (ROOT / 'test/logs/smoke/batch.log').read_text()
assert f"=== BATCH done ({len(jobs)} jobs, {sum(j['games'] for j in jobs)} games) ===" in batch
batch_rows = re.findall(r'^([A-Za-z0-9_]+): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) ', batch, re.M)
assert len(batch_rows) == len(jobs) and {row[0] for row in batch_rows} == set(got)
by_name = {job['name']: job for job in jobs}
for key, games, average, digest in batch_rows:
    assert int(games) == by_name[key]['games'] and got[key] == f'{average}/{digest}'
assert (ROOT / 'test/logs/smoke/side/scen.rc').read_text().strip() == '0'
scenario = re.search(r'Scenarios: (\d+) passed, 0 failed, 0 error  \((\d+) total\)',
                     (ROOT / 'test/logs/smoke/side/scen.out').read_text())
assert scenario and scenario[1] == scenario[2] and int(scenario[1]) > 0
assert sha(ROOT / 'test/logs/smoke/mtg.run') == receipt['binary_sha256']
assert sha(OUT / 'cmc-shared-landing-smoke-20261215.tar.gz') == receipt['smoke_archive_sha256']
native = env(OLD / 'final-results/smoke.env')
native_jobs = json.loads((OLD / 'tier-evidence/smoke/manifest.json').read_text())['jobs']
semantic = lambda j: {k: v for k, v in j.items() if k != 'weight'}
assert {j['name']: semantic(j) for j in jobs if is_cmc(j['name'])} == {j['name']: semantic(j) for j in native_jobs}
physical = 0
cases = {}
for job in jobs:
    key = job['name']
    path = ROOT / f'test/logs/smoke/wins/{key}.wins'
    rows = [l.split() for l in path.read_text().splitlines() if l.strip()]
    assert len(rows) == job['games']
    assert [int(r[0]) for r in rows] == list(range(job.get('game_index', 0), job.get('game_index', 0) + job['games']))
    assert all(len(row) == 3 for row in rows)
    turns, digests = gt_check.read_wins(path)
    average, digest = got[key].split('/')
    assert abs(gt_check.avg_turns(turns) - float(average)) <= 5e-5
    assert f'{gt_check.fold(digests):016x}' == digest
    if is_cmc(key):
        old_path = OLD / f'tier-evidence/smoke/wins/{key}.wins'
        old_rows = [l.split() for l in old_path.read_text().splitlines() if l.strip()]
        assert rows == old_rows, f'CMC physical parity failure: {key}'
        assert got[key] == native[key]
        physical += len(rows)
        cases[key] = {'games': len(rows), 'fingerprint': got[key], 'wins_sha256': sha(path), 'native_wins_sha256': sha(old_path)}
assert physical == 1175 and len(cases) == 4
mismatches = {k: {'expected': gt[k], 'got': v} for k, v in got.items() if gt[k] != v}
unrelated = {k: v for k, v in mismatches.items() if not is_cmc(k)}
summary = re.search(r'Result: (\d+) passed, (\d+) failed, (\d+) new', (OUT / 'smoke-result.txt').read_text())
assert summary and tuple(map(int, summary.groups())) == (len(jobs) - len(mismatches), len(mismatches), 0)
report = {'checked': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'measured_current_source': receipt['trees']['src'],
          'native_adoption_source': 'c9aec00fb0c0af967049a904d9ab6256edc08f6b',
          'smoke_jobs': len(jobs), 'scenarios_passed': int(scenario[1]), 'cmc_physical_games_exact': physical,
          'cmc_cases': cases, 'mismatches': mismatches, 'unrelated_mismatches': unrelated,
          'archive_sha256': receipt['smoke_archive_sha256'],
          'passed': not unrelated, 'gt_accepted': False}
(OUT / 'physical-parity-reviewed.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
assert not unrelated, 'Unrelated smoke mismatch needs investigation; do not accept'
