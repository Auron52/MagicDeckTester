"""Independently review the actual terminal of the original-allocator native15 census."""
import datetime, hashlib, json, os
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
O = P/'build/scratch/claude-orchard/current-recovery-20261216/triple-075-native-gi15-default-census'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
receipt = O/'receipt.json'
r = json.loads(receipt.read_text())
assert r['stage'] == 'DIAGNOSTIC_TERMINAL_REQUIRES_REVIEW', 'Wait for actual terminal'
assert all(sha(Path(p)) == v for p, v in r['pins'].items())
for pid, expected in ((r['pid'], None), (r['child_pid'], r['child_starttime'])):
    stat = Path(f'/proc/{pid}/stat')
    if stat.exists():
        fields = stat.read_text().split(') ', 1)[1].split()
        assert fields[0] == 'Z' or (expected is not None and fields[19] != expected), 'Owned process still live'
assert not any(k in r['environment'] for k in ('LD_PRELOAD', 'MALLOC_CONF'))
assert r['workers'] == 1 and r['target_original_gi'] == 15 and r['target_native_gi'] == 0
assert not list((O/'inputs').glob('*.profile.json')) and not list(O.glob('*.profile.json'))
stderr = (O/'run.stderr').read_text()
complete = r.get('stop_reason') == 'TARGET_NATIVE_GI0_COMPLETED'
if complete:
    observed = r['observed_slow_game']
    assert observed['gi'] == 0
    assert f"Card-score slow game: gi=0 elapsed={observed['elapsed_ms']}ms" in stderr
out = dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
           source=r['source'], case_completed=complete, profile_adoptable=False,
           result='ACTUAL_NATIVE_GI0_COMPLETED' if complete else 'ACTUAL_DIAGNOSTIC_STOP_NO_COMPLETION',
           stop_reason=r.get('stop_reason'), peak_bytes=r['peak_bytes'],
           receipt_sha256=sha(receipt), stdout_sha256=sha(O/'run.stdout'),
           stderr_sha256=sha(O/'run.stderr'), input_pins_verified=True,
           owned_processes_terminal=True, profiles_absent=True)
dest = O/'terminal-reviewed.json'
assert not dest.exists(), 'Preserve independent reviews'
dest.write_text(json.dumps(out, indent=2)+'\n')
print(json.dumps(out, indent=2))
