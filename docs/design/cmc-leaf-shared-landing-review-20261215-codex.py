"""Read-only Release landing review against the archived, reviewed PGO shipping run."""
import datetime, hashlib, importlib.util, json, re, subprocess, tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
OUT = ROOT / 'logs/CMC_Burn_valueleaf/r3-shared-landing-20261215'
OLD = ROOT / 'logs/CMC_Burn_valueleaf/r3-shipping-tiers-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
receipt = json.loads((OUT / 'receipt.json').read_text())
assert receipt['stage'] == 'RELEASE_AND_SCOPED_SMOKE_COMPLETE_REQUIRES_PHYSICAL_PARITY_REVIEW'
assert not receipt.get('guard_fired')
assert all(v['returncode'] == 0 for v in receipt['phases'].values())
assert set(receipt['phases']) == {'release-build', 'scoped-smoke', 'gt-consistency'}
for name, value in receipt['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + name], cwd=ROOT, text=True).strip() == value
for name, value in receipt['pins'].items():
    assert sha(Path(name)) == value
assert sha(OLD / 'shipping-evidence.tar.gz') == '8630509e17529f5093a394e2f8c7d4694f576ef5d652c9595fa9a09ccbf129cd'
assert sha(ROOT / 'build/Release/mtg') == receipt['binary_sha256']
assert sha(OUT / 'cmc-leaf-shared-landing-smoke-20261215.tar.gz') == receipt['smoke_archive_sha256']
folder = ROOT / 'test/logs/smoke'
manifest = json.loads((folder / 'manifest.json').read_text())['jobs']
assert len(manifest) == 4 and sum(j['games'] for j in manifest) == 1175
batch = (folder / 'batch.log').read_text()
assert '=== BATCH done (4 jobs, 1175 games) ===' in batch
rows = re.findall(r'^([^ :]+): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) .*? units=(\d+)', batch, re.M)
assert len(rows) == 4 and {r[0] for r in rows} == {j['name'] for j in manifest}
assert (folder / 'side/scen.rc').read_text().strip() == '0'
report = (OUT / 'smoke-result.txt').read_text()
assert 'Scenarios: 787 passed, 0 failed, 0 error  (787 total)' in report
assert 'STALE: 0' in (OUT / 'gt-consistency.log').read_text()
assert 'missing: 0' in (OUT / 'gt-consistency.log').read_text()
spec = importlib.util.spec_from_file_location('cmc_gt_check', ROOT / 'test/check_gt_logs.py')
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
cases = []
with tarfile.open(OLD / 'shipping-evidence.tar.gz') as tar:
    old_jobs = json.loads(tar.extractfile('0-smoke/manifest.json').read())['jobs']
    semantic = lambda j: {k: v for k, v in j.items() if k != 'weight'}
    assert {j['name']: semantic(j) for j in manifest} == {j['name']: semantic(j) for j in old_jobs}
    for job in manifest:
        key = job['name']
        path = folder / 'wins' / (key + '.wins')
        before = tar.extractfile('0-smoke/wins/' + key + '.wins').read()
        assert path.read_bytes() == before, key
        assert path.read_bytes() == (ROOT / 'test/gt_logs' / (key + '.wins')).read_bytes(), key
        turns, digests = check.read_wins(path)
        assert len(turns) == job['games']
        row = next(r for r in rows if r[0] == key)
        assert int(row[1]) == job['games']
        assert abs(check.avg_turns(turns, job.get('max_turns', 8)) - float(row[2])) <= 5e-5
        assert f'{check.fold(digests):016x}' == row[3]
        cases.append({'key': key, 'games': job['games'], 'units': int(row[4]), 'physical_sha256': sha(path)})
result = {'reviewed': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'source': receipt['trees']['src'], 'test': receipt['trees']['test'],
          'release_build_and_scoped_smoke_exit_zero': True, 'physical_games': 1175,
          'all_turns_and_digests_exact_reviewed_source25_pgo_shipping_and_gt': True,
          'scenarios': 787, 'global_gt_consistent': True, 'cases': cases,
          'ready_to_land': True, 'landed': False}
target = OUT / 'parity-reviewed.json'
assert not target.exists()
target.write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result, indent=2))
