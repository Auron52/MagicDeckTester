"""Review and preserve canonical phase0 evidence without executing another game."""
import datetime, hashlib, importlib.util, json, re, shutil, subprocess, sys, tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
QUEUE = ROOT / 'logs/vlq_cmc_burn'
OUT = ROOT / 'logs/CMC_Burn_valueleaf' / (sys.argv[1] if len(sys.argv) > 1 else 'r3-current-source-20261215')
BASE = ROOT / 'logs/CMC_Burn_mullgen/r5-shared-landing-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()

def env(path):
    return dict(line.split('=', 1) for line in path.read_text().splitlines()
                if line and not line.startswith('#') and '=' in line)

assert (QUEUE / 'done/00_freeze').exists(), 'Canonical fingerprint still pending'
receipt = json.loads((OUT / 'receipt.json').read_text())
assert not receipt.get('guard_fired')
for tree, expected in receipt['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + tree], cwd=ROOT, text=True).strip() == expected
runtime = (ROOT / 'test/logs/smoke').resolve()
assert runtime.is_relative_to(ROOT / 'build')
got, gt = env(ROOT / 'test/results/smoke.env'), env(ROOT / 'test/regression_gt.txt')
jobs = json.loads((runtime / 'manifest.json').read_text())['jobs']
assert len(jobs) == 303 and sum(j['games'] for j in jobs) == 93285
assert {j['name'] for j in jobs} == set(got)
assert all(k in gt and gt[k] == value for k, value in got.items()), 'Smoke mismatch; preserve and investigate'
batch = (runtime / 'batch.log').read_text()
assert '=== BATCH done (303 jobs, 93285 games) ===' in batch
rows = re.findall(r'^([A-Za-z0-9_]+): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) ', batch, re.M)
assert len(rows) == len(jobs) and {row[0] for row in rows} == set(got)
by_name = {job['name']: job for job in jobs}
for key, games, average, digest in rows:
    assert int(games) == by_name[key]['games'] and got[key] == f'{average}/{digest}'
assert (runtime / 'side/scen.rc').read_text().strip() == '0'
scenario = re.search(r'Scenarios: (\d+) passed, 0 failed, 0 error  \((\d+) total\)',
                     (runtime / 'side/scen.out').read_text())
assert scenario and int(scenario[1]) == int(scenario[2]) == 787
summary = re.search(r'Result: (\d+) passed, (\d+) failed, (\d+) new',
                    (ROOT / 'test/regression_result_smoke.txt').read_text())
assert summary and tuple(map(int, summary.groups())) == (303, 0, 0)
assert sha(runtime / 'mtg.run') == receipt['pins'][str(ROOT / 'build/PGO/mtg')]
baseline_receipt = json.loads((BASE / 'receipt.json').read_text())
baseline_archive = BASE / 'cmc-shared-landing-smoke-20261215.tar.gz'
assert sha(baseline_archive) == baseline_receipt['smoke_archive_sha256']
spec = importlib.util.spec_from_file_location('gt_check', ROOT / 'test/check_gt_logs.py')
check = importlib.util.module_from_spec(spec); spec.loader.exec_module(check)
physical = 0
with tarfile.open(baseline_archive, 'r:gz') as tar:
    previous_jobs = json.load(tar.extractfile('smoke/manifest.json'))['jobs']
    semantic = lambda j: {k: v for k, v in j.items() if k != 'weight'}
    assert {j['name']: semantic(j) for j in jobs} == {j['name']: semantic(j) for j in previous_jobs}
    for job in jobs:
        key = job['name']; path = runtime / f'wins/{key}.wins'
        assert path.read_bytes() == tar.extractfile(f'smoke/wins/{key}.wins').read(), key
        data = [line.split() for line in path.read_text().splitlines() if line.strip()]
        assert len(data) == job['games'] and all(len(row) == 3 for row in data)
        first = job.get('game_index', 0)
        assert [int(row[0]) for row in data] == list(range(first, first + job['games']))
        turns, digests = check.read_wins(path); average, digest = got[key].split('/')
        assert abs(check.avg_turns(turns) - float(average)) <= 5e-5
        assert f'{check.fold(digests):016x}' == digest
        physical += len(data)
assert physical == 93285
dest = OUT / 'fingerprint-evidence'; assert not dest.exists(); dest.mkdir()
archive = runtime.parent / 'cmc-valueleaf-fingerprint-complete.tar.gz'
assert not archive.exists()
with tarfile.open(archive, 'w:gz', compresslevel=1) as tar: tar.add(runtime, arcname='smoke')
copied = dest / archive.name; shutil.copyfile(archive, copied); assert sha(copied) == sha(archive)
preserved = {'archive': {'path': str(copied), 'sha256': sha(copied)}}
for path in (ROOT / 'test/results/smoke.env', ROOT / 'test/regression_result_smoke.txt',
             QUEUE / 'freeze.play', QUEUE / 'freeze.src', QUEUE / 'freeze.decks'):
    target = dest / path.name; shutil.copyfile(path, target); assert sha(path) == sha(target)
    preserved[path.name] = {'path': str(target), 'sha256': sha(target)}
report = {'reviewed': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'source': receipt['trees']['src'], 'fingerprint_threads': receipt['fingerprint_threads'],
          'normal_jobs': 303, 'physical_games_exact_release_and_gt': physical,
          'scenarios_passed': 787, 'pgo_binary_sha256': sha(runtime / 'mtg.run'),
          'baseline_archive_sha256': sha(baseline_archive), 'preserved': preserved,
          'passed': True, 'gt_accepted': False, 'value_leaf_complete': False}
(OUT / 'fingerprint-reviewed.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
