"""Review completed CMC tiers, classifier results and corrected paired traces before GT promotion."""
import datetime, hashlib, importlib.util, json, re, shutil, tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
OUT = ROOT / 'logs/CMC_Burn_valueleaf/r3-shipping-tiers-20261215'
OVERNIGHT = ROOT / 'logs/CMC_Burn_valueleaf/r3-shipping-overnight-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
read = lambda p: json.loads(p.read_text())
spec = importlib.util.spec_from_file_location('gt_check', ROOT / 'test/check_gt_logs.py')
check = importlib.util.module_from_spec(spec); spec.loader.exec_module(check)
row_re = re.compile(r'^([^ :]+): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) .*? units=(\d+)', re.M)
counts = {'smoke': (4, 1175), 'regression': (5, 1450), 'overnight': (16, 11700)}
cases, slowers, digests, totals = [], [], 0, {'d0': [0, 0], 'd3': [0, 0], 'play': [0, 0], '2hg': [0, 0]}

def wins(path):
    return {int(p[0]): (int(p[1]), p[2]) for l in path.read_text().splitlines() if len(p := l.split()) >= 3}

for folder, stage in [(OUT, 'SCOPED_TIERS_TERMINATED_REQUIRES_PHYSICAL_AND_QUALITY_REVIEW'),
                      (OVERNIGHT, 'SCOPED_OVERNIGHT_TERMINATED_REQUIRES_PHYSICAL_AND_QUALITY_REVIEW')]:
    receipt = read(folder / 'receipt.json')
    assert receipt['stage'] == stage and receipt['returncode'] == 1 and not receipt.get('guard_fired')
    assert all(sha(Path(p)) == h for p, h in receipt['pins'].items())
for mode, expected in counts.items():
    folder = ROOT / 'test/logs' / mode
    jobs = read(folder / 'manifest.json')['jobs']
    assert (len(jobs), sum(j['games'] for j in jobs)) == expected
    batch = (folder / 'batch.log').read_text()
    footer_counts = (9, 2625) if mode in ('smoke', 'regression') else expected
    assert f'=== BATCH done ({footer_counts[0]} jobs, {footer_counts[1]} games) ===' in batch
    lines = row_re.findall(batch); rows = {r[0]: r for r in lines}
    assert len(lines) == len(jobs) and set(rows) == {j['name'] for j in jobs}
    for job in jobs:
        key = job['name']; p = folder / 'wins' / (key + '.wins')
        new, old = wins(p), wins(ROOT / 'test/gt_logs' / (key + '.wins'))
        assert set(new) == set(old) == set(range(job.get('game_index', 0), job.get('game_index', 0) + job['games']))
        turns, hashes = check.read_wins(p); row = rows[key]
        assert int(row[1]) == job['games']
        assert abs(check.avg_turns(turns, job.get('max_turns', 8)) - float(row[2])) <= 5e-5
        assert f'{check.fold(hashes):016x}' == row[3]
        diffs = {gi: (new[gi][0] if new[gi][0] > 0 else 9) - (old[gi][0] if old[gi][0] > 0 else 9) for gi in old}
        moved = sum(new[gi][1] != old[gi][1] for gi in old); digests += moved
        group = '2hg' if key.startswith('cmcburn2hg') else 'd0' if '_d0_' in key else 'd3' if '_d3_' in key else 'play'
        totals[group][0] += job['games']; totals[group][1] += sum(diffs.values())
        cases.append({'key': key, 'games': job['games'], 'net_turns': sum(diffs.values()),
                      'slower': sum(d > 0 for d in diffs.values()), 'faster': sum(d < 0 for d in diffs.values()),
                      'changed_digests': moved, 'units': int(row[4])})
        slowers.extend({'key': key, 'gi': gi, 'old': old[gi][0], 'new': new[gi][0]} for gi, delta in diffs.items() if delta > 0)
    report = (ROOT / 'test' / f'regression_result_{mode}.txt').read_text()
    assert 'Scenarios: 787 passed, 0 failed, 0 error  (787 total)' in report
assert digests == 214 and len(slowers) == 21
assert totals == {'d0': [10000, 0], 'd3': [1725, 10], 'play': [2100, 4], '2hg': [500, 1]}
for folder, pairs in [(OUT, 22), (OVERNIGHT, 192)]:
    traced = read(folder / 'changed-traces-reviewed.json')
    assert traced['proper_baseline_verified'] and traced['traces_recorded']
    assert traced['paired_games_exact_shipping_and_committed_gt'] == pairs
    assert all(r['same_opening_and_mulligan'] for r in traced['details'])
for mode, expected in [('regression', 3), ('overnight', 18)]:
    folder = ROOT / 'test/logs' / mode / 'classify'
    jobs = read(folder / 'manifest.json')['jobs']; assert len(jobs) == 2 * expected
    assert f'=== BATCH done ({2 * expected} jobs, {2 * expected} games) ===' in (folder / 'batch.out').read_text()
    results = {j['name']: wins(folder / 'wins' / (j['name'] + '.wins')) for j in jobs}
    for slow in (s for s in slowers if f'_{mode}_' in s['key']):
        scores = [results[f"{slow['key']}_gi{slow['gi']}_x{mult}"][slow['gi']][0] for mult in (4, 16)]
        assert any(0 < score <= slow['old'] for score in scores), slow
        slow['recovery_4x_16x'] = scores
unit = (ROOT / 'build/scratch/unit-gate/mtg-regression-test/run.log').read_text()
assert re.search(r'test cases:\s+344 \|\s+344 passed \| 0 failed', unit)
assert re.search(r'assertions:\s+3360439 \|\s+3360439 passed \| 0 failed', unit)
side = ROOT / 'test/logs/combined/side'
assert (side / 'vpc.rc').read_text().strip() == (side / 'subopt.rc').read_text().strip() == '0'
assert 'Viewer protocol: 456 ok, 645 repaired, 1 beaten, 0 play-drift, 0 shuffle-dead, 0 board-diverged, 0 enum-gap, 0 mull-drift, 0 contract-fail  (1102 refs)' in (side / 'vpc.out').read_text()
assert 'REQUIRE-BEAT: all 2 game(s) strictly beaten' in (side / 'subopt.out').read_text()
preserved = {}
for label, paths in [('shipping-evidence', [ROOT / 'test/logs/smoke', ROOT / 'test/logs/regression', ROOT / 'test/logs/overnight', ROOT / 'test/logs/combined/side', ROOT / 'build/scratch/unit-gate/mtg-regression-test']),
                     ('changed-traces', [ROOT / 'build/scratch/cmc-valueleaf-changed-lines-20261215', ROOT / 'build/scratch/cmc-valueleaf-overnight-changed-lines-20261215'])]:
    path = OUT / (label + '.tar.gz'); assert not path.exists()
    with tarfile.open(path, 'w:gz', compresslevel=1) as tar:
        for i, item in enumerate(paths): tar.add(item.resolve(), arcname=f'{i}-{item.name}')
    preserved[label] = {'path': str(path), 'sha256': sha(path)}
report = {'reviewed': datetime.datetime.now(datetime.timezone.utc).isoformat(), 'source': read(OUT / 'receipt.json')['trees']['src'],
          'normal_jobs': 25, 'physical_games': 14325, 'cases': cases, 'totals_games_and_net_turns': totals,
          'searched_slower_games': slowers, 'all_21_slower_games_recover': True,
          'all_214_changed_games_exact_proper_baseline': True, 'units_smoke_old_new': [676823, 467027],
          'unit_cases_assertions': [344, 3360439], 'scenarios': 787, 'references': 1102,
          'verdict': 'Canonical cost-first adoption retained: all 21 slowers recover; full play rows +4/2100, 2HG +1/500, d3 +10/1725, d0 unchanged. This is a small quality/cost trade, not a quality improvement.',
          'preserved': preserved, 'ready_for_deliberate_gt_acceptance': True, 'gt_accepted': False, 'artifact_landed': False}
target = OUT / 'shipping-reviewed.json'; assert not target.exists()
target.write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({k: v for k, v in report.items() if k not in ('cases', 'searched_slower_games')}, indent=2))
