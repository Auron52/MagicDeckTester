"""Review complete physical Coin overnight evidence and expose every detector/GT change."""
import datetime, hashlib, importlib.util, json, re, shutil, subprocess, tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
OUT = ROOT / 'logs/Coin_Flip_generation/r6-overnight-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
r = json.loads((OUT / 'receipt.json').read_text())
assert r['stage'] == 'CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW'
assert r['returncode'] in (0, 1) and not r.get('guard_fired')
assert r['environment']['MTG_FLAG_NONCONV'] == r['environment']['MTG_FD_ORACLE'] == '1'
for name, value in r['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + name], cwd=ROOT, text=True).strip() == value
assert all(sha(Path(p)) == h for p, h in r['pins'].items())
assert sha(OUT / 'tier-evidence.tar.gz') == r['tier_archive_sha256']
# harness_bin_kind infers from the path spelling; our PGO snapshot lives outside
# build/PGO. Verify the actual image instead of trusting the Release display label.
tier_binary = ROOT / 'test/logs/overnight/mtg.run'
pgo_binary = ROOT / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215/mtg'
assert sha(tier_binary) == sha(pgo_binary) == r['pins'][str(pgo_binary)]
spec = importlib.util.spec_from_file_location('coin_gt_check', ROOT / 'test/check_gt_logs.py')
gt = importlib.util.module_from_spec(spec); spec.loader.exec_module(gt)
rows_re = re.compile(r'^([^ :]+): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) .*? units=(\d+)', re.M)

def physical(body):
    lines = [line.split() for line in body.splitlines() if line.strip()]
    assert all(len(line) == 3 and re.fullmatch('[0-9a-f]{16}', line[2]) for line in lines)
    d = {int(a): (int(b), c) for a, b, c in lines}
    assert len(d) == len(lines), 'Duplicate physical game indices'
    return d

cases, changes, flags, new_cases = [], [], [], []
with tarfile.open(OUT / 'tier-evidence.tar.gz') as archive:
    def read(name):
        f = archive.extractfile('overnight/' + name); assert f is not None, name
        return f.read().decode()
    jobs = json.loads(read('manifest.json'))['jobs']
    assert len(jobs) == 13 and sum(j['games'] for j in jobs) == 9237
    assert len({j['name'] for j in jobs}) == len(jobs)
    assert all(j['deck'] == 'decks/Coin Flip/Coin Flip.cod' for j in jobs)
    batch = read('batch.log')
    assert '=== BATCH done (13 jobs, 9237 games) ===' in batch
    rows = rows_re.findall(batch); by_name = {row[0]: row for row in rows}
    assert len(rows) == len(jobs) and set(by_name) == {j['name'] for j in jobs}
    for job in jobs:
        name = job['name']; new_body = read('wins/' + name + '.wins')
        new = physical(new_body)
        assert set(new) == set(range(job.get('game_index', 0), job.get('game_index', 0) + job['games']))
        assert all(t == -1 or 1 <= t <= job.get('max_turns', 8) for t, _ in new.values())
        old_path = ROOT / 'test/gt_logs' / (name + '.wins')
        old = physical(old_path.read_text()) if old_path.exists() else None
        if old is None:
            new_cases.append(name)
        else:
            assert set(old) == set(new)
        row = by_name[name]
        assert int(row[1]) == job['games']
        score = sum(t if t > 0 else job.get('max_turns', 8) + 1 for t, _ in new.values()) / job['games']
        assert abs(score - float(row[2])) <= 5e-5
        assert f'{gt.fold([int(new[gi][1], 16) for gi in sorted(new)]):016x}' == row[3]
        moved = []
        for gi in sorted(new):
            if old is not None and old[gi] != new[gi]:
                delta = (new[gi][0] if new[gi][0] > 0 else 9) - (old[gi][0] if old[gi][0] > 0 else 9)
                moved.append({'key': name, 'gi': gi, 'old': old[gi], 'new': new[gi], 'delta': delta})
        changes.extend(moved)
        cases.append({'key': name, 'games': job['games'], 'average': score, 'units': int(row[4]),
                      'baseline': 'existing committed GT' if old is not None else 'NEW first overnight row; no prior GT',
                      'wins': sum(t > 0 for t, _ in new.values()),
                      'win_turn_histogram': {str(t): sum(v[0] == t for v in new.values()) for t in sorted({v[0] for v in new.values()})},
                      'net_turns': sum(x['delta'] for x in moved), 'changed': len(moved),
                      'slower': sum(x['delta'] > 0 for x in moved), 'faster': sum(x['delta'] < 0 for x in moved)})
    for file in ('batch.log', 'batch.err'):
        flags.extend({'file': file, 'line': n, 'text': line}
                     for n, line in enumerate(read(file).splitlines(), 1)
                     if re.search(r'\[(?:nonconv|fd-diverge)\]', line))
    archive_binary = archive.getmember('overnight/mtg.run')
    assert archive_binary.issym(), 'Canonical harness immutable binary image expected'

report = (OUT / 'regression_result_overnight.txt').read_text()
scenario = re.search(r'Scenarios: (\d+) passed, (\d+) failed, (\d+) error\s+\((\d+) total\)', report)
assert scenario and tuple(map(int, scenario.groups())) == (787, 0, 0, 787)
unit = ROOT / 'build/scratch/unit-gate/mtg-regression-test'
unit_run = (unit / 'run.log').read_text()
unit_summary = re.search(r'test cases:\s+(\d+) \|\s+(\d+) passed \| 0 failed', unit_run)
assert unit_summary and int(unit_summary[1]) == int(unit_summary[2]) > 0
assert '[stage] unit mtg-regression-test' in report
for name in ('build.log', 'run.log'):
    target = OUT / ('unit-' + name); assert not target.exists(); shutil.copyfile(unit / name, target)
result = {'reviewed': datetime.datetime.now(datetime.timezone.utc).isoformat(), 'source': r['trees']['src'],
          'actual_tier_binary_sha256': sha(tier_binary), 'verified_current_pgo_image': True,
          'physical_games': 9237, 'normal_jobs': 13, 'cases': cases, 'changed_games': changes,
          'new_baseline_rows': new_cases,
          'detector_flags': flags, 'searched_slower': [x for x in changes if x['delta'] > 0 and '_d0_' not in x['key']],
          'scenarios': 787, 'scoped_unit_cases': int(unit_summary[1]), 'canonical_returncode': r['returncode'],
          'gt_accepted': False, 'generation_ready': False,
          'entry_correctness_pass': not changes and not flags and r['returncode'] == 0,
          'review_requirement': 'NEW overnight rows need deliberate initial-baseline review/GT promotion; every existing-GT change and detector flag needs interpretation. Generation also requires scalar runtime and production tie-break gates.'}
target = OUT / 'physical-reviewed.json'; assert not target.exists()
target.write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({k: v for k, v in result.items() if k not in ('cases', 'changed_games', 'detector_flags', 'searched_slower')}, indent=2))
print(json.dumps({'changed_games': len(changes), 'detector_flags': len(flags)}))
