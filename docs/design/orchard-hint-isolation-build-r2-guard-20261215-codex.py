"""Immutable short Release 59-counter diagnostic build; launch only after root resource admission."""
import atexit
import datetime
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/orchard-hint-isolation-codex'
OUT = PRIMARY / 'logs/Orchard_hint_isolation/build-r2-20261215'
SCRATCH = PRIMARY / 'build/scratch/codex-orchard-hint-isolation/build-r2-20261215'
HELPER = PRIMARY / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
TREES = {'src': 'f36cebff8f78a8f0074a6a963f817ec204e8e532',
         'test': '35e3cffe8f8f8f3647428c3ed2f5a19a6fac635b',
         'scripts': '6d493934546fa23fb797f7ca455aa5498e07c348'}
GIB = 1024 ** 3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *args: subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()

assert '--launch' in sys.argv and os.environ.get('MTG_LANE_SLOTS') == '1'
assert not OUT.exists() and not SCRATCH.exists(), 'Preserve immutable attempt; no automatic retry'
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('orchard_build_session_guard', HELPER)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
paths = [Path(__file__), HELPER, ROOT / 'build.sh', ROOT / 'CMakeLists.txt',
         ROOT / 'CMakePresets.json', ROOT / 'src/cards/data/cards.json']
pins = {str(p): sha(p) for p in paths}


def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts', 'cmake',
                   'CMakeLists.txt', 'CMakePresets.json', 'build.sh')
    assert all(sha(Path(p)) == h for p, h in pins.items())


def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}


frozen()
m = mem()
assert m['MemAvailable'] >= 14 * GIB, 'Need measured TS peak plus 8GiB host reserve'
assert m['SwapFree'] >= 10 * GIB and shutil.disk_usage(PRIMARY).free >= 4 * GIB
OUT.mkdir(parents=True)
SCRATCH.mkdir(parents=True)
receipt = {'owner': '/root/orchard_r4_counter_verdict', 'backup': '/root',
           'pid': os.getpid(),
           'pid_starttime': Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19], 'started': now(), 'stage': 'PREPARED',
           'commit': git('rev-parse', 'HEAD'), 'trees': TREES, 'pins': pins,
           'peak_committed_bytes': 0, 'build_only': True,
           'exception': 'One small-lane compiler; measured TS peak about4.5GB; host8GiB reserve',
           'log': str(SCRATCH / 'build.log'), 'adoption_or_quality_claim': False}


def save():
    temporary = OUT / 'receipt.json.tmp'
    temporary.write_text(json.dumps(receipt, indent=2) + '\n')
    temporary.replace(OUT / 'receipt.json')


child, start, done = None, None, False


def cleanup():
    if not done:
        if child is not None and start is not None:
            guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        receipt.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now())
        save()


atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
env = {k: v for k, v in os.environ.items()
       if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
env.update(MTG_BUILD_JOBS='1', MTG_PGO='0', MTG_RSS_CAP_GB='6', MTG_LANE_SLOTS='1')
command = ['./build.sh', 'release', '--', '--target', 'mtg', 'mtg-analyze', 'mtg-regression-test']
receipt['command'] = command
save()
print(json.dumps({'READY': True, 'pid': os.getpid()}), flush=True)
with (SCRATCH / 'build.log').open('w') as log:
    child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=log,
                             stderr=subprocess.STDOUT, start_new_session=True)
    start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
    receipt.update(stage='RUNNING_RELEASE_BUILD', child_pid=child.pid, child_starttime=start)
    save()
    print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'starttime': start}), flush=True)
    while child.poll() is None:
        members, m = guard.session_members(child.pid), mem()
        used = sum(p['rss_bytes'] + p['swap_bytes'] for p in members)
        receipt.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'])
        receipt['peak_committed_bytes'] = max(receipt['peak_committed_bytes'], used)
        if (used > 6 * GIB or m['MemAvailable'] < 8 * GIB or m['SwapFree'] < 10 * GIB
                or shutil.disk_usage(PRIMARY).free < 4 * GIB):
            receipt.update(stage='GUARD_STOP_PRESERVE', guard_fired=now())
            save()
            guard.signal_owned_session(child.pid, start, signal.SIGKILL)
            child.wait()
            raise RuntimeError('Own candidate build stopped by admitted resource guard; preserve before recovery')
        save()
        time.sleep(.5)
    rc = child.wait()
assert not guard.session_members(child.pid)
receipt.update(returncode=rc, process_finished=now())
save()
assert rc == 0
frozen()
images = {}
for name in ('mtg', 'mtg-analyze', 'mtg-regression-test'):
    destination = SCRATCH / name
    shutil.copy2(ROOT / 'build/Release' / name, destination)
    images[name] = {'path': str(destination), 'sha256': sha(destination)}
receipt.update(stage='COMPLETE_RELEASE_BUILD_REQUIRES_TESTS', images=images, finished=now())
done = True
save()
print(json.dumps({k: v for k, v in receipt.items() if k != 'pins'}), flush=True)
