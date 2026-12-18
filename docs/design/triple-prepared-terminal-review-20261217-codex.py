"""Review completed PGO or standard baseline receipts; never launch games."""
import argparse
import datetime
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser()
p.add_argument('kind', choices=('pgo', 'baseline'))
p.add_argument('receipt', type=Path)
a = p.parse_args()
O = a.receipt.parent
r = json.loads(a.receipt.read_text())
W = Path(r['worktree'])
SOURCE = r['source']
EXPECTED = {
    'de473bf8db2d7102e069c52dc60a0baee83d0f25': (
        'ecc50a497ebcf9798f40d4bb45627066a7d886ee',
        'triple-prepared-endpoint-20261217-codex'),
    '9e0ac75b7c75b26dcbcb9b6151b4562ed609a310': (
        '248e78cd8dd29a3d8e553efbcac11e0cdd44480d',
        'triple-tutor-target-hash-20261218-codex'),
    'b023e4528f92245cac5e758e050664245f742928': (
        '2d630ed0af1eafcdde420aba80517efcbdc78e0e',
        'triple-tutor-target-hash-20261218-codex'),
}
TEST, WORKTREE = EXPECTED[SOURCE]
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
git = lambda *args: subprocess.check_output(['git', *args], cwd=W, text=True).strip()


def absent(pid, start):
    try:
        fields = Path(f'/proc/{pid}/stat').read_text().split(') ', 1)[1].split()
    except FileNotFoundError:
        return True
    return fields[19] != str(start)


def finite(value):
    if isinstance(value, dict):
        return all(finite(x) for x in value.values())
    if isinstance(value, list):
        return all(finite(x) for x in value)
    return not isinstance(value, (float, int)) or math.isfinite(value)


assert W.name == WORKTREE
assert r['source'] == SOURCE and r['returncode'] == 0
assert not r['adopted'] and not r.get('guard_fired')
assert git('rev-parse', 'HEAD:src') == SOURCE
assert git('rev-parse', 'HEAD:test') == TEST
assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts', 'CMakeLists.txt')
for name, expected in r['pins'].items():
    assert sha(Path(name)) == expected, name
driver = r if 'driver_starttime' in r else json.loads((O / 'driver-observer.json').read_text())
assert driver['pid'] == r['pid']
assert absent(r['pid'], driver['driver_starttime'])
assert absent(r['child_pid'], r['child_starttime'])
review = dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
              source=SOURCE, test=TEST, receipt_sha256=sha(a.receipt),
              all_pins_verified=True, verified_input_pin_count=len(r['pins']),
              all_source_trees_clean_and_exact=True, processes_terminal=True,
              peak_bytes=r['peak_bytes'], adopted=False)

if a.kind == 'pgo':
    assert r['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO'
    assert r['peak_bytes'] < r['whole_cap_gib'] * 1024**3
    if r.get('lane_slots'):
        assert r['lane_slots'] == 2 and r['whole_cap_gib'] == 8
        assert r['workers'] == 2 and r['compiler_workers'] == 2
        assert r['training_concurrency_exception']
    else:
        assert r['whole_cap_gib'] == 12
    assert r['trained_decks'] == ['decks/Coin Flip', 'decks/Accomplished Alchemist']
    for key, expected in r['trees'].items():
        assert git('rev-parse', 'HEAD:' + key) == expected
    assert (W / 'build/PGO/SRC_TREE').read_text().strip() == SOURCE
    assert (O / 'TRAIN_SRC_TREE').read_text().strip() == SOURCE
    assert (W / 'build/PGO/TRAINED_ON').read_text().splitlines() == r['trained_decks']
    assert (O / 'TRAIN_ARGS').read_bytes().split(b'\0') == [
        x.encode() for x in r['trained_decks']] + [b'']
    jobs = json.loads((O / 'train.manifest.json').read_text())['jobs']
    assert len(jobs) == 2 and all(j['games'] == 48 and j['ignore_play_profile'] for j in jobs)
    assert [j['deck'].rsplit('/', 1)[0] for j in jobs] == r['trained_decks']
    training = (O / 'train.log').read_text()
    assert '=== BATCH done (2 jobs, 96 games) ===' in training
    rows = re.findall(r'^(.+?): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) .*? units=(\d+)', training, re.M)
    assert len(rows) == 2 and {x[0] for x in rows} == {j['name'] for j in jobs}
    assert all(int(x[1]) == 48 for x in rows)
    log = (O / 'build.log').read_text()
    assert 'PGO+LTO' in log and '>>> done:' in log
    for name, info in r['binaries'].items():
        assert sha(Path(info['path'])) == sha(W / 'build/PGO' / name) == info['sha256']
    flags_path = W / 'build/pgo-work/build.ninja'
    flags = flags_path.read_text()
    assert '-O3' in flags and '-fprofile-use=' in flags and '-flto' in flags
    review.update(stage='INDEPENDENT_CURRENT_SOURCE_PGO_REVIEW_PASS',
                  source_and_training_stamps_exact=True,
                  official_pgo_lto_release_flags_verified=True,
                  training_jobs=2, training_games=96, training_is_compiler_only=True,
                  compiler_flags_path=str(flags_path), compiler_flags_sha256=sha(flags_path),
                  training_rows=rows, binaries=r['binaries'],
                  train_files_sha256={n: sha(O / n) for n in (
                      'train.log', 'train.err', 'train.manifest.json', 'TRAIN_SRC_TREE', 'TRAIN_ARGS')})
else:
    assert r['stage'] == 'ACTUAL_STANDARD_BASELINE_TERMINAL_REQUIRES_REVIEW'
    assert r['peak_bytes'] < 14 * 1024**3 and r['whole_cap_gib'] == 14
    assert r['workers'] == 1 and r['allocator'] == 'Original; no LD_PRELOAD or MALLOC_CONF'
    assert r['recipe'] == dict(games=1000, depth=5, budget_ms=20, max_turns=8,
                              seed=2215001, keep='static_default',
                              hand_score_gate='NO_GATE', exhaustive_mulligan=False)
    profile_path = O / 'Triple Triad.profile.json'
    profile = json.loads(profile_path.read_text())
    result = json.loads((O / 'run.stdout').read_text())
    stderr = (O / 'run.stderr').read_text()
    assert sha(profile_path) == sha(O / 'inputs/Triple Triad.profile.json') == r['profile_sha256']
    assert profile['hand_score_threshold'] == -1e18 and result['seed'] == 2215001
    assert profile['card_scores'] and profile['card_scores'] == result['card_scores']
    assert finite(profile) and finite(result)
    assert 'Card scores (1000 games, depth=5)' in stderr
    assert 'Card-score progress: 1000/1000 games' in stderr
    assert 'Profile written to ' in stderr and 'Warning: could not write' not in stderr
    assert not any('keepmodel' in x.name or 'valueleaf' in x.name
                   for x in O.rglob('*') if x.is_file())
    review.update(result='ACTUAL_STANDARD_BASELINE_REVIEWED', recipe=r['recipe'],
                  profile_sha256=sha(profile_path), stdout_sha256=sha(O / 'run.stdout'),
                  stderr_sha256=sha(O / 'run.stderr'), finite_profile_and_result=True,
                  no_mulligan_or_leaf_generated=True)

target = O / 'terminal-reviewed.json'
with target.open('x') as f:
    json.dump(review, f, indent=2)
    f.write('\n')
target.chmod(0o444)
print(json.dumps(review, indent=2))
