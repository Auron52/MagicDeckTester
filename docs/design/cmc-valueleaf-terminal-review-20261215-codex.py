"""Read-only canonical leaf terminal review; writes a review receipt, never runs games."""
import datetime, hashlib, importlib.util, json, re, subprocess
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
QUEUE = ROOT / 'logs/vlq_cmc_burn'
OUT = ROOT / 'logs/CMC_Burn_valueleaf/r3-current-source-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
read = lambda p: json.loads(p.read_text())
receipt = read(OUT / 'receipt.json')
assert receipt['stage'] == 'CANONICAL_VALUELEAF_RETURNED_ZERO_REQUIRES_REVIEW'
assert receipt['returncode'] == 0 and not receipt.get('guard_fired')
for key, expected in receipt['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + key], cwd=ROOT, text=True).strip() == expected
assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'test', 'scripts', 'references'], cwd=ROOT)
assert all(sha(Path(p)) == h for p, h in receipt['pins'].items())
registration = read(OUT / 'owner-registration.json')
for pid, start in [(receipt['pid'], registration['driver_starttime']),
                   (receipt['child_pid'], receipt['child_starttime'])]:
    path = Path(f'/proc/{pid}/stat')
    stat = path.read_text().split(') ', 1)[1].split() if path.exists() else None
    assert stat is None or stat[19] != start or stat[0] == 'Z'
markers = {'00_freeze', 'A_rows', 'A_split', 'B_train', 'B_train_cmc_burn',
           'C0_leafcal', 'C_matrix', 'C_riskgate', 'D_meta', 'E0_emulcal',
           'E_measure', 'E_adopt', 'E7_playset', 'E7b_trust', 'E6_skipcal', 'E8_sparse'}
assert markers <= {p.name for p in (QUEUE / 'done').iterdir()}
assert '=== COMPLETE -- review the A/B + sweep reports above ===' in (QUEUE / 'driver.log').read_text()
fingerprint = read(OUT / 'fingerprint-reviewed.json')
assert fingerprint['passed'] and fingerprint['physical_games_exact_release_and_gt'] == 93285
spec = importlib.util.spec_from_file_location('gt_check', ROOT / 'test/check_gt_logs.py')
check = importlib.util.module_from_spec(spec); spec.loader.exec_module(check)
line_re = re.compile(r'^([^ :]+): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) ', re.M)


def physical(job, path, summary=None):
    data = [line.split() for line in path.read_text().splitlines() if line.strip()]
    first = job.get('game_index', 0)
    assert len(data) == job['games'] and all(len(row) >= 3 for row in data), path
    assert [int(row[0]) for row in data] == list(range(first, first + job['games'])), path
    if summary:
        turns, digests = check.read_wins(path)
        assert abs(check.avg_turns(turns, job.get('max_turns', 8)) - float(summary[2])) <= 5e-5, path
        assert f'{check.fold(digests):016x}' == summary[3], path
    return len(data)


def batch(manifest, log, wins=None, expected=None):
    jobs = read(manifest)['jobs']; text = log.read_text()
    count = sum(j['games'] for j in jobs)
    if expected: assert (len(jobs), count) == expected
    assert f'=== BATCH done ({len(jobs)} jobs, {count} games) ===' in text, log
    rows = line_re.findall(text); by_name = {r[0]: r for r in rows}
    assert len(rows) == len(jobs) and set(by_name) == {j['name'] for j in jobs}, log
    for job in jobs:
        assert int(by_name[job['name']][1]) == job['games'], job['name']
    measured = sum(physical(j, wins / (j['name'] + '.wins'), by_name[j['name']]) for j in jobs) if wins else 0
    return {'jobs': len(jobs), 'games': count, 'physical_games_verified': measured,
            'manifest_sha256': sha(manifest), 'log_sha256': sha(log)}


batches = {}
batches['measure'] = batch(QUEUE / 'measure.manifest.json', QUEUE / 'measure.log', QUEUE / 'measure_wins', (48, 48000))
batches['playset'] = batch(QUEUE / 'playset/grid.manifest.json', QUEUE / 'playset/grid.log', expected=(160, 160000))
# E.7's canonical driver deliberately records aggregate job lines, not individual wins.
batches['playset']['limit'] = 'Canonical E.7 did not request per-game wins; no physical parity claim for this grid.'
matrix_jobs = read(QUEUE / 'matrix.txt.manifest.json')['jobs']
assert len(matrix_jobs) == 832 and sum(j['games'] for j in matrix_jobs) == 20800
assert '832 batches, 52 cells (0 intractable)' in (QUEUE / 'matrix.log').read_text()
batches['matrix'] = {'jobs': 832, 'games': sum(physical(j, QUEUE / 'wins' / (j['name'] + '.wins')) for j in matrix_jobs)}
assert 'CLEAN --' in (QUEUE / 'riskgate.txt').read_text()
for directory in ('skipcal', 'trustre', 'sparse'):
    folder = QUEUE / directory
    if not folder.exists(): continue
    for manifest in folder.glob('*.manifest.json'):
        label = manifest.name.removesuffix('.manifest.json')
        log = folder / (label + '.log')
        wins = folder / (label + '.wins')
        batches[directory + '/' + label] = batch(manifest, log, wins if wins.is_dir() else None)
live_path = ROOT / 'decks/CMC Burn/CMC Burn.value.json'
live = read(live_path); profile = read(ROOT / 'decks/CMC Burn/CMC Burn.profile.json')
for key in ('mull_gen_depth', 'mull_gen_budget_ms', 'expected_buckets'):
    assert live['value_play'][key] == profile['value_play'][key], key
assert live['value_play']['expected_buckets'] == 17
staged = read(ROOT / 'logs/eval/CMC Burn.value.STAGED.json')
assert staged['eval_model']['featurizer'] == 2 and len(staged['eval_model']['trees']) == 120
assert staged['provenance']['regenerated_commit'] == receipt['head'][:9]
assert staged['provenance']['rows'] == 10685
# E.7 actually selected NLFIT, which deliberately has no learned evaluator.
assert 'eval_model' not in live and live['value_play']['leaf'] == 'none'
assert live['value_play']['ladder'] == 'single' and live['value_play']['alpha'] == 'relaxed'
assert live['value_play']['enabled'] and live['value_play']['target_depth'] == 6
assert live['value_play']['budget_ms'] == 20
decisions = (QUEUE / 'DECISIONS.txt').read_text()
report = {'reviewed': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'terminal_receipt_sha256': sha(OUT / 'receipt.json'), 'normal_returncode': 0,
          'frozen_inputs_exact': True, 'all_canonical_markers_present': True,
          'batches': batches, 'value_sha256': sha(live_path), 'value_play': live['value_play'],
          'canonical_live_provenance': live.get('provenance'), 'staged_provenance': staged['provenance'],
          'live_shape': 'leafless NLFIT; no learned evaluator installed',
          'decisions_sha256': sha(QUEUE / 'DECISIONS.txt'),
          'sparse_residual_loser': 'RESIDUAL LOSER' in decisions,
          'canonical_mechanical_review_passed': True,
          'shipping_quality_review_required': True, 'shipping_tiers_complete': False,
          'artifact_landed': False, 'goal_complete': False}
target = OUT / 'terminal-reviewed.json'; assert not target.exists()
target.write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
