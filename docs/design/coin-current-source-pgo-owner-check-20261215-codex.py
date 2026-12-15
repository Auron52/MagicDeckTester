"""Audit active Coin PGO ownership, forward pins, timers and viewer without engine work."""
import datetime, hashlib, json, subprocess, time, urllib.request
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
RB = ROOT / 'build/scratch/claude-triple-fold/rb'
OUT = ROOT / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215'
r = json.loads((OUT / 'receipt.json').read_text())
registration = json.loads((OUT / 'owner-registration.json').read_text())
now = datetime.datetime.now(datetime.timezone.utc)

def sha_file(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

def identity(pid, start):
    fields = Path(f'/proc/{pid}/stat').read_text().split(') ', 1)[1].split()
    assert fields[0] != 'Z' and fields[19] == str(start), (pid, start)

for key, expected in r['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + key], cwd=ROOT, text=True).strip() == expected
for path, expected in r['pins'].items():
    assert sha_file(path) == expected, path
assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'test', 'scripts', 'references'], cwd=ROOT, text=True).strip()
identity(4019788, 67159635)
identity(4095203, 68170506)
identity(110960, 70658088)
if r['stage'] == 'RUNNING_OFFICIAL_PGO':
    identity(registration['driver_pid'], registration['driver_starttime'])
    identity(r['child_pid'], r['child_starttime'])
    assert (now - datetime.datetime.fromisoformat(r['last_observed'])).total_seconds() < 15
heartbeats = {}
for name in ('observer-poll-20261214-1705-heartbeat.json', 'standby-return-observer-20261215-0547-heartbeat.json'):
    heartbeat = json.loads((RB / name).read_text())
    stamp = heartbeat.get('observed') or heartbeat.get('utc') or heartbeat.get('observed_at')
    assert stamp, heartbeat
    assert (now - datetime.datetime.fromisoformat(stamp)).total_seconds() < 90, heartbeat
    heartbeats[name] = heartbeat
with urllib.request.urlopen('http://127.0.0.1:8081', timeout=10) as response:
    assert response.status == 200
audit = {'observed': now.isoformat(), 'owner': '/root', 'stage': r['stage'],
         'phase': r.get('phase'), 'trees': r['trees'], 'pins_and_protected_files_exact': True,
         'viewer_http': 200, 'timer_heartbeats': heartbeats, 'backup': '/root/continuity_backup',
         'goal': 'ACTIVE', 'closed_host_wakeup_verified': False}
lanes = {}
for path, active, checkout in (
    ('logs/Coin_Flip_generation/r6-overnight-20261215/receipt.json',
     'RUNNING_CANONICAL_VERIFICATION', ROOT),
    ('logs/Coin_Flip_generation/r6-tiebreak-20261215/receipt.json',
     'RUNNING_CANONICAL_VERIFICATION', ROOT),
    ('logs/Coin_Flip_generation/r6-runtime-invariants-20261215/receipt.json',
     'RUNNING_SCALAR_PROTOCOL', ROOT / '.claude/worktrees/coin-forward-readiness-codex'),
    ('logs/Coin_Flip_generation/r7-runtime-invariants-20261215/receipt.json',
     'RUNNING_SCALAR_PROTOCOL', ROOT / '.claude/worktrees/coin-forward-readiness-codex'),
    ('logs/Coin_Flip_generation/r8-bounded-runtime-invariants-20261215/receipt.json',
     'RUNNING_SCALAR_PROTOCOL', ROOT / '.claude/worktrees/coin-forward-readiness-codex'),
    ('logs/Coin_Flip_generation/r9-bounded-runtime-invariants-20261215/receipt.json',
     'RUNNING_SCALAR_PROTOCOL', ROOT / '.claude/worktrees/coin-forward-readiness-codex'),
    ('logs/Coin_Flip_generation/r10-bounded-runtime-invariants-20261215/receipt.json',
     'RUNNING_SCALAR_PROTOCOL', ROOT / '.claude/worktrees/coin-forward-readiness-codex'),
    ('logs/Coin_Flip_generation/menu-current-source-pgo-20261215/receipt.json',
     'RUNNING_OFFICIAL_PGO', ROOT / '.claude/worktrees/coin-menu-bound-codex'),
    ('build/scratch/triple-viewer-readiness-20261215/native-r1/receipt.json',
     'RUNNING_OFFICIAL_RELEASE_AND_EXPLICIT_UNIT_BUILD', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/current-source-pgo-20261215/receipt.json',
     'RUNNING_OFFICIAL_PGO', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/current-source-pgo-r2-20261215/receipt.json',
     'RUNNING_OFFICIAL_PGO', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/baseline-profile-20261215/receipt.json',
     'RUNNING_STANDARD_BASELINE_PROFILE', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/baseline-profile-r2-20261215/receipt.json',
     'RUNNING_STANDARD_BASELINE_PROFILE', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/baseline-profile-r3-20261215/receipt.json',
     'RUNNING_STANDARD_BASELINE_PROFILE', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/baseline-profile-r4-20261215/receipt.json',
     'RUNNING_STANDARD_BASELINE_PROFILE', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/baseline-profile-r5-20261215/receipt.json',
     'RUNNING_STANDARD_BASELINE_PROFILE', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/combined-all-references-r1-20261215/receipt.json',
     'RUNNING_FULL_REFERENCE_PROTOCOL', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Triple_Triad_viewer/combined-all-references-r2-20261215/receipt.json',
     'RUNNING_FULL_REFERENCE_PROTOCOL', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Coin_Flip_generation/combined-default-eight-20261215/receipt.json',
     'RUNNING_SCALAR_PROTOCOL', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('build/scratch/triple-viewer-readiness-20261215/unit-validation-r1/receipt.json',
     'RUNNING_SMALL_LANE_UNIT_BUILD_AND_VALIDATION', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('build/scratch/triple-viewer-readiness-20261215/unit-validation-r2/receipt.json',
     'RUNNING_SMALL_LANE_UNIT_BUILD_AND_VALIDATION', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('build/scratch/triple-viewer-readiness-20261215/human-only-validation-r1/receipt.json',
     'RUNNING_FRESH_HUMAN_ONLY_EXACT8', ROOT / '.claude/worktrees/triple-viewer-readiness-codex'),
    ('logs/Coin_Flip_generation/menu-bound-build-r1-20261215/receipt.json',
     'RUNNING_RELEASE_BUILD', ROOT / '.claude/worktrees/coin-menu-bound-codex'),
    ('logs/Coin_Flip_generation/menu-bound-build-r2-20261215/receipt.json',
     'RUNNING_RELEASE_BUILD', ROOT / '.claude/worktrees/coin-menu-bound-codex'),
    ('logs/Orchard_hint_isolation/build-r1-20261215/receipt.json',
     'RUNNING_RELEASE_BUILD', ROOT / '.claude/worktrees/orchard-hint-isolation-codex'),
    ('logs/Orchard_hint_isolation/build-r2-20261215/receipt.json',
     'RUNNING_RELEASE_BUILD', ROOT / '.claude/worktrees/orchard-hint-isolation-codex'),
    ('logs/Orchard_fold_path/r4-native-release-build-20261215/receipt.json',
     'RUNNING_SHORT_DIAGNOSTIC_RELEASE_BUILD', ROOT / '.claude/worktrees/orchard-recover-claude'),
    ('logs/Orchard_fold_path/r4-native-release-build-r2-20261215/receipt.json',
     'RUNNING_SHORT_DIAGNOSTIC_RELEASE_BUILD', ROOT / '.claude/worktrees/orchard-recover-claude'),
    ('logs/Orchard_fold_path/r4-native-controls-20261215/receipt.json',
     'RUNNING_SHORT_DIAGNOSTIC_CONTROLS', ROOT / '.claude/worktrees/orchard-recover-claude'),
):
    receipt_path = ROOT / path
    if not receipt_path.exists():
        continue
    lane = json.loads(receipt_path.read_text())
    historical_ref = lane.get('commit') or lane.get('head')
    if (not historical_ref and lane.get('engine_trees')
            and path.startswith('logs/Coin_Flip_generation/combined-default-eight-')):
        # The eight-game receipt pins the exact PGO receipt rather than copying
        # its commit field. Preserve the original build's test-tree identity.
        pgo_receipt = ROOT / 'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215/receipt.json'
        historical_ref = json.loads(pgo_receipt.read_text())['head']
    lane_pins = lane.get('pins')
    if lane_pins is None:
        pins_file = receipt_path.with_name('input-pins.json')
        assert sha_file(pins_file) == lane['input_pins_sha256']
        lane_pins = json.loads(pins_file.read_text())
    for pinned_path, digest in lane_pins.items():
        if sha_file(pinned_path) == digest:
            continue
        # Only the independently corrected Python checker may advance while
        # these terminal source6b receipts remain historical evidence. Verify
        # the actual old committed bytes, never mutate or relabel a receipt.
        rel = Path(pinned_path).relative_to(checkout)
        assert lane['stage'] != active and historical_ref
        assert str(rel) in ('test/viewer_protocol_check.py', 'test/viewer_protocol_check_unit.py'), pinned_path
        old_bytes = subprocess.check_output(['git', 'show', historical_ref + ':' + str(rel)], cwd=checkout)
        assert hashlib.sha256(old_bytes).hexdigest() == digest, pinned_path
    expected_trees = lane.get('trees') or lane.get('engine_trees') or {'src': lane['source'], 'test': lane['test']}
    # A terminal candidate build is historical evidence once its owner advances
    # to the reviewed successor. Verify its recorded commit, never relabel its
    # immutable images as the successor's source. Active builds remain HEAD-bound.
    tree_ref = 'HEAD'
    if (lane['stage'] != active and historical_ref
            and path.startswith(('logs/Coin_Flip_generation/menu-bound-build-',
                                 'logs/Coin_Flip_generation/menu-current-source-pgo-',
                                 'logs/Coin_Flip_generation/combined-default-eight-',
                                 'build/scratch/triple-viewer-readiness-20261215/native-',
                                 'build/scratch/triple-viewer-readiness-20261215/unit-',
                                 'build/scratch/triple-viewer-readiness-20261215/human-',
                                 'logs/Triple_Triad_viewer/baseline-profile-',
                                 'logs/Triple_Triad_viewer/combined-all-references-',
                                 'logs/Triple_Triad_viewer/current-source-pgo-',
                                 'logs/Orchard_hint_isolation/build-'))):
        tree_ref = historical_ref
    for key, expected in expected_trees.items():
        assert subprocess.check_output(['git', 'rev-parse', tree_ref + ':' + key], cwd=checkout, text=True).strip() == expected
    for observation_attempt in range(3):
        lane = json.loads(receipt_path.read_text())
        if lane['stage'] != active:
            break
        try:
            driver_pid = lane.get('pid') or lane['driver_pid']
            driver = Path(f"/proc/{driver_pid}/stat").read_text().split(') ', 1)[1].split()
            assert driver[0] != 'Z'
            if lane.get('driver_starttime'):
                identity(driver_pid, lane['driver_starttime'])
            if lane.get('child_pid'):
                identity(lane['child_pid'], lane['child_starttime'])
        except FileNotFoundError:
            # Serial controls can retire one child between our receipt snapshot
            # and /proc read. Require a newer receipt/identity; never bless the
            # vanished snapshot merely because a transition was possible.
            if observation_attempt == 2:
                raise
            time.sleep(.5)
            continue
        last = lane.get('last_observed') or lane.get('step_started')
        if path.endswith('r4-native-controls-20261215/receipt.json'):
            # Immutable short-control helper saves at arm boundaries; its inner
            # .25s guard does not flush every observation. Use live driver/child
            # identities above, not its old boundary timestamp, for this lane.
            lane['live_identity_observed'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        else:
            assert last and (datetime.datetime.now(datetime.timezone.utc) - datetime.datetime.fromisoformat(last)).total_seconds() < 15, path
        break
    lanes[path] = {k: lane.get(k) for k in ('stage', 'pid', 'child_pid', 'last_observed', 'phase', 'current_seed', 'prefix_length', 'deck', 'arm')}
audit['lanes'] = lanes
with (RB / 'codex-root-ownership-checks.jsonl').open('a') as output:
    output.write(json.dumps(audit) + '\n')
print(json.dumps(audit))
