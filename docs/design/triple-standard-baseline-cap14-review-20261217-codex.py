"""Review the real standard baseline after completion; never launch games."""
import datetime
import hashlib
import json
import math
from pathlib import Path
import subprocess

P = Path('/workspaces/MagicDeckTester')
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
O = R / 'triple-standard-baseline-aaba0cc64f97-cap14-20261217'
W = P / '.claude/worktrees/triple-tutor-storage-20261216-codex'
SOURCE = 'aaba0cc64f97f0e4d9219aca2d1add76d391763d'
TEST = 'dd60d1a53190e90b1d28542fb484c6460d554c28'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def finite(value):
    if isinstance(value, dict):
        return all(finite(x) for x in value.values())
    if isinstance(value, list):
        return all(finite(x) for x in value)
    return not isinstance(value, (float, int)) or math.isfinite(value)


def identity_absent(pid, starttime):
    try:
        fields = Path(f'/proc/{pid}/stat').read_text().split(') ', 1)[1].split()
    except FileNotFoundError:
        return True
    return fields[19] != str(starttime)


receipt_path = O / 'receipt.json'
receipt = json.loads(receipt_path.read_text())
assert receipt['stage'] == 'ACTUAL_STANDARD_BASELINE_TERMINAL_REQUIRES_REVIEW'
assert receipt['returncode'] == 0 and not receipt.get('guard_fired')
assert receipt['source'] == SOURCE and not receipt['adopted']
assert receipt['peak_bytes'] < 14 * 1024**3
assert receipt['workers'] == 1 and receipt['whole_cap_gib'] == 14
assert receipt['resource_retry']['previous_peak_bytes'] == 13014011904
assert receipt['resource_retry']['previous_host_available_bytes'] == 7655677952
assert receipt['allocator'] == 'Original; no LD_PRELOAD or MALLOC_CONF'
assert receipt['recipe'] == dict(games=1000, depth=5, budget_ms=20,
    max_turns=8, seed=2215001, keep='static_default',
    hand_score_gate='NO_GATE', exhaustive_mulligan=False)
assert identity_absent(receipt['pid'], receipt['driver_starttime'])
assert identity_absent(receipt['child_pid'], receipt['child_starttime'])
for name, expected in receipt['pins'].items():
    assert sha(Path(name)) == expected, name
for name, expected in [('src', SOURCE), ('test', TEST)]:
    assert subprocess.check_output(['git', 'rev-parse', f'HEAD:{name}'],
        cwd=W, text=True).strip() == expected
assert not subprocess.check_output(['git', 'status', '--porcelain', '--',
    'src', 'test', 'scripts', 'CMakeLists.txt'], cwd=W, text=True).strip()

profile_path = O / 'Triple Triad.profile.json'
input_profile = O / 'inputs/Triple Triad.profile.json'
profile = json.loads(profile_path.read_text())
result = json.loads((O / 'run.stdout').read_text())
stderr = (O / 'run.stderr').read_text()
assert sha(profile_path) == sha(input_profile) == receipt['profile_sha256']
assert profile['hand_score_threshold'] == -1e18
assert result['seed'] == 2215001
assert profile['card_scores'] and profile['card_scores'] == result['card_scores']
assert finite(profile) and finite(result)
assert 'Card scores (1000 games, depth=5)' in stderr
assert 'Card-score progress: 1000/1000 games' in stderr
assert 'Profile written to ' in stderr and 'Warning: could not write' not in stderr
assert not any('keepmodel' in p.name or 'valueleaf' in p.name
    for p in O.rglob('*') if p.is_file())

review = dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
    result='ACTUAL_STANDARD_BASELINE_REVIEWED', source=SOURCE, test_tree=TEST,
    receipt_sha256=sha(receipt_path), profile_sha256=sha(profile_path),
    stdout_sha256=sha(O / 'run.stdout'), stderr_sha256=sha(O / 'run.stderr'),
    pins_verified=len(receipt['pins']), recipe=receipt['recipe'],
    peak_bytes=receipt['peak_bytes'], whole_cap_gib=14, resource_retry=receipt['resource_retry'], exact_processes_absent=True,
    finite_profile_and_result=True, no_mulligan_or_leaf_generated=True,
    adopted=False)
target = O / 'terminal-reviewed.json'
assert not target.exists(), 'Preserve the existing terminal review'
temporary = target.with_suffix('.tmp')
temporary.write_text(json.dumps(review, indent=2) + '\n')
temporary.replace(target)
print(json.dumps(review, indent=2))
