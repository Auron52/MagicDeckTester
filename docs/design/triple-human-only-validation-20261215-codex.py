"""Prepared human-only supplement. ROOT alone may launch after normal unit R2 completes."""
import atexit
import datetime
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import time

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/triple-viewer-readiness-codex'
BASE = PRIMARY / 'build/scratch/triple-viewer-readiness-20261215'
OUT = BASE / 'human-only-validation-r1'
UNIT = BASE / 'unit-validation-r2'
HELPER = PRIMARY / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
TREES = {'src': '6b63bd916d387fd7efb42ac3a848d19021efab8b',
         'test': '72527a521a6ff5bdbd0f5dddda29887d95047acf',
         'scripts': 'f7346342062bc4fc5d530ab0f7f9f4934c4eda46'}
NAMES = [
    'native human priority: quiet preview certifies an announced prefix and restores capture sinks',
    'native human priority: preview refuses to certify queued steps beyond the pending trigger',
    'native human priority: actual viewer host answers a cost trigger and returns to a fresh main',
    'native human priority: incomplete menu proofs preserve proposals without escaping into real play',
    'free cast source: Aura protection injection preserves a Human Greaves release and restricted enabler',
    'free cast source: a Human live sacrifice override opens priority before the parent effect',
    'literal land untappers: human production menu exposes every physical legal target',
    'literal land untappers: an untapped target does not silently tap for mana',
]
BRANCH_MARKERS = ['preview.priority_pending', 'preview.unpayable', 'saw_parent_pending',
                  'CHECK(single)', 'selected!=nullptr', 'sacrifice_prompts==1',
                  'targets==expected', 'actual->floating_mana.Total()==0']
SOURCE_FILES = ['test/unit/test_triad_permissions.cpp', 'test/unit/test_free_cast_sources.cpp',
                'test/unit/test_manual_tap_sources.cpp']
EXPECTED_STAGES = {'official-unit-build.json', 'full-units.json', 'focused-units.json',
                   'priority-protocol.json'}
GIB = 1024**3
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *args: subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()


def normal_unit_ready():
    receipt = json.loads((UNIT / 'receipt.json').read_text())
    assert receipt['stage'] == 'COMPLETE_FRESH_FULL_FOCUSED_AND_PROTOCOL_CHECKS_DOM_OWNED_BY_ROOT'
    assert not receipt.get('guard_fired') and receipt['returncode'] == 0
    assert receipt['trees'] == TREES
    assert set(receipt['stage_receipts']) == EXPECTED_STAGES
    for name, stage in receipt['stage_receipts'].items():
        assert stage['returncode'] == 0, name
        assert sha(UNIT / name.replace('.json', '.log')) == stage['log_sha256'], name
    assert sha(UNIT / 'mtg-test') == receipt['unit_binary_sha256']
    assert all(sha(p) == digest for p, digest in receipt['pins'].items())
    assert {key: git('rev-parse', 'HEAD:' + key) for key in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    return receipt


def command():
    assert len(NAMES) == 8 and all(',' not in name and '*' not in name for name in NAMES)
    return [str(UNIT / 'mtg-test'), '--no-colors=true', '--success=true', '--duration=true',
            '--test-case=' + ','.join(NAMES)]


def inspect_output(output):
    cases = re.search(r'\[doctest\] test cases:\s*(\d+)\s*\|\s*(\d+) passed\s*\|\s*(\d+) failed', output)
    assertions = re.search(r'\[doctest\] assertions:\s*(\d+)\s*\|\s*(\d+) passed\s*\|\s*(\d+) failed', output)
    assert cases and tuple(map(int, cases.groups())) == (8, 8, 0), 'Missing exact8 normal footer'
    assert assertions, 'Missing assertion footer'
    total, passed, failed = map(int, assertions.groups())
    assert total > 0 and total == passed and failed == 0
    assert '[doctest] Status: SUCCESS!' in output
    sections = {}
    starts = list(re.finditer(r'^TEST CASE:\s+(.+)$', output, re.M))
    assert {m.group(1).strip() for m in starts} == set(NAMES)
    for index, match in enumerate(starts):
        name = match.group(1).strip()
        body = output[match.end():starts[index + 1].start() if index + 1 < len(starts) else len(output)]
        count = len(re.findall(r'\bSUCCESS:', body))
        marker = BRANCH_MARKERS[NAMES.index(name)]
        assert count > 0 and marker in re.sub(r'\s+', '', body), (name, marker)
        sections[name] = {'successful_assertions_printed': count, 'guarded_branch_marker': marker}
    return {'test_cases': 8, 'assertions': total, 'failed': 0, 'cases': sections}


if '--work' in sys.argv:
    normal_unit_ready()
    verified = {key: os.environ.get(key) for key in ('MTG_HUMAN_PLAY', 'MTG_UNPRUNED')}
    assert verified == {'MTG_HUMAN_PLAY': '1', 'MTG_UNPRUNED': '1'}
    info = {'command': command(), 'verified_child_environment': verified,
            'binary_sha256': sha(UNIT / 'mtg-test'), 'started': now()}
    print(json.dumps({'BEGIN': 'fresh-human-only-exact8', **info}), flush=True)
    with (OUT / 'human-only.log').open('w') as log:
        child_result = subprocess.run(command(), cwd=ROOT, env=dict(os.environ), stdout=log,
                                      stderr=subprocess.STDOUT)
    info.update(returncode=child_result.returncode, finished=now(),
                log_sha256=sha(OUT / 'human-only.log'))
    (OUT / 'human-only.json').write_text(json.dumps(info, indent=2) + '\n')
    assert child_result.returncode == 0, info
    info['result'] = inspect_output((OUT / 'human-only.log').read_text())
    (OUT / 'human-only.json').write_text(json.dumps(info, indent=2) + '\n')
    print(json.dumps({'WORK_COMPLETE': True, **info}), flush=True)
    sys.exit(0)

assert sys.argv[1:] == ['--launch'], 'Prepared only; root must launch explicitly after normal R2'
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('human_only_guard', HELPER)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
unit = normal_unit_ready()
assert not guard.session_members(unit['child_pid'])
assert not OUT.exists(), 'Immutable attempt; preserve and review any existing output'
pins = dict(unit['pins'])
for path in [Path(__file__).resolve(), HELPER, UNIT / 'receipt.json', UNIT / 'mtg-test',
             *(UNIT / name for name in EXPECTED_STAGES), *(ROOT / name for name in SOURCE_FILES),
             PRIMARY / 'build.lock', PRIMARY / 'run4.pid', PRIMARY / 'decks/Triple Triad/Triple Triad.cod']:
    pins[str(path)] = sha(path)


def frozen():
    assert {key: git('rev-parse', 'HEAD:' + key) for key in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    assert all(sha(path) == digest for path, digest in pins.items())


def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}


frozen()
OUT.mkdir(parents=True)
receipt = {'owner': '/root', 'backup': '/root/continuity_backup', 'driver_pid': os.getpid(),
           'driver_starttime': Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19],
           'started': now(), 'head': git('rev-parse', 'HEAD'), 'trees': TREES, 'pins': pins,
           'stage': 'PREPARED_HUMAN_ONLY_SMALL_LANE', 'peak_committed_bytes': 0,
           'exact_test_cases': NAMES, 'unit_binary_sha256': unit['unit_binary_sha256']}


def save():
    temp = OUT / 'receipt.json.tmp'
    temp.write_text(json.dumps(receipt, indent=2) + '\n')
    temp.replace(OUT / 'receipt.json')


child, start, done = None, None, False


def cleanup():
    if not done:
        if child is not None and start is not None:
            receipt['cleanup_signalled'] = guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        receipt.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now())
        save()


atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
save()
initial = mem()
assert initial['MemAvailable'] >= 8 * GIB and initial['SwapFree'] >= 10 * GIB
# Root-approved admission adjustment: exactly8 existing tests, no compile or
# binary copy, and a small success-assertion log; retain the actual4GiB floor.
assert shutil.disk_usage(PRIMARY).free >= 5 * GIB
env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS')}
env.update(MTG_RSS_CAP_GB='4', MTG_HUMAN_PLAY='1', MTG_UNPRUNED='1')
assert env['MTG_HUMAN_PLAY'] == env['MTG_UNPRUNED'] == '1'
launch = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
          'python3', str(Path(__file__).resolve()), '--work']
receipt.update(command=launch, environment={k: v for k, v in env.items() if k.startswith('MTG_')})
frozen()
with (OUT / 'driver.log').open('w') as log:
    child = subprocess.Popen(launch, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT,
                             start_new_session=True)
    start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
    receipt.update(stage='RUNNING_FRESH_HUMAN_ONLY_EXACT8', child_pid=child.pid, child_starttime=start)
    save()
    print(json.dumps({'READY': True, 'driver_pid': os.getpid(), 'child_pid': child.pid,
                      'child_starttime': start, 'out': str(OUT)}), flush=True)
    while child.poll() is None:
        members, current = guard.session_members(child.pid), mem()
        used = sum(member['rss_bytes'] + member['swap_bytes'] for member in members)
        disk = shutil.disk_usage(PRIMARY).free
        receipt.update(last_observed=now(), committed_bytes=used, host_available_bytes=current['MemAvailable'],
                       host_swap_free_bytes=current['SwapFree'], host_disk_free_bytes=disk)
        receipt['peak_committed_bytes'] = max(receipt['peak_committed_bytes'], used)
        if used > 4 * GIB or current['MemAvailable'] < 4 * GIB or current['SwapFree'] < 10 * GIB or disk < 4 * GIB:
            receipt.update(stage='GUARD_STOP_PRESERVE', guard_fired=now())
            save()
            guard.signal_owned_session(child.pid, start, signal.SIGKILL)
            child.wait()
            raise RuntimeError('Own SL1 resource guard; preserve and review')
        save()
        time.sleep(.5)
    rc = child.wait()
assert not guard.session_members(child.pid)
receipt.update(returncode=rc, process_finished=now())
save()
assert rc == 0
frozen()
result = json.loads((OUT / 'human-only.json').read_text())
assert result['returncode'] == 0 and result['binary_sha256'] == unit['unit_binary_sha256']
assert result['verified_child_environment'] == {'MTG_HUMAN_PLAY': '1', 'MTG_UNPRUNED': '1'}
assert sha(OUT / 'human-only.log') == result['log_sha256']
assert inspect_output((OUT / 'human-only.log').read_text()) == result['result']
receipt.update(stage_receipts={'human-only.json': result}, stage='COMPLETE_FRESH_HUMAN_ONLY_EXACT8',
               owned_session_empty=True, finished=now())
done = True
save()
print(json.dumps({key: value for key, value in receipt.items() if key != 'pins'}), flush=True)
