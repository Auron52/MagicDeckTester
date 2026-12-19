"""Short source82/e9 autonomous parity check; no timing or artifact admission claim."""
import atexit
import datetime
import fcntl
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

P = Path('/workspaces/MagicDeckTester')
R = P / '.claude/worktrees/coin-menu-bound-codex'
O = P / 'logs/Coin_Flip_generation/menu-autonomous-parity-20261215'
PHYSICAL = P / 'build/offmount/logs/Coin_Flip_generation' / O.name
BUILD = P / 'logs/Coin_Flip_generation/menu-bound-build-r2-20261215/receipt.json'
OLD = P / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215/receipt.json'
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
SOURCE = 'e9c42b3882477bd3afcfa90235f7724f636b6e6b'
TEST = 'c0c30e5669214c6c80f4ae0186f705d050ceaa16'
GIB = 1024 ** 3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *args: subprocess.check_output(['git', *args], cwd=R, text=True).strip()
build, old = json.loads(BUILD.read_text()), json.loads(OLD.read_text())
assert build['stage'] == 'COMPLETE_RELEASE_BUILD_REQUIRES_TESTS' and build['returncode'] == 0
assert build['trees']['src'] == SOURCE and build['trees']['test'] == TEST
assert old['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO'
BASE, B = OLD.parent / 'mtg', Path(build['images']['mtg']['path'])
assert sha(BASE) == old['binaries']['mtg']['sha256']
assert sha(B) == build['images']['mtg']['sha256']

jobs = []
def job(deck, depth, count, seed, heads=1):
    path = R / 'decks' / deck / (deck + '.cod')
    jobs.append(dict(name=f'{deck.replace(" ", "_")}_d{depth}_s{seed}_h{heads}',
                     deck=str(path), profile=str(path.with_suffix('.profile.json')),
                     games=count, seed=seed, depth=depth, budget_ms=0 if depth == 0 else 10 if depth == 3 else 20,
                     max_turns=8, starting_life=20 if heads == 1 else 30,
                     opponent_heads=heads, ignore_play_profile=True, weight=0))

job('Coin Flip', 0, 100, 2002)
job('Coin Flip', 3, 15, 2002)
for seed in (2002, 3003, 8003):
    job('Coin Flip', 5, 12, seed)
job('Coin Flip', 5, 8, 2002, heads=2)
job('CMC Burn', 3, 6, 2002)
job('CMC Burn', 5, 6, 2002)
job('Donate', 3, 4, 2002)

def worker():
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
    env.update(MTG_RSS_CAP_GB='14', MTG_DUMP_WINS='1', MTG_DUMP_UNITS='1')
    for arm, binary in (('source82-pgo', BASE), ('e9-release', B)):
        (O / 'worker-progress.json').write_text(json.dumps(dict(arm=arm, observed=now())))
        logs = O / arm
        logs.mkdir()
        with (logs / 'stdout.log').open('w') as out, (logs / 'stderr.log').open('w') as err:
            rc = subprocess.call([str(binary), '--batch', str(O / 'manifest.json'), '--threads', '0',
                                  '--game-log-dir', str(logs), '--resume'], cwd=R, env=env,
                                 stdout=out, stderr=err)
        assert rc == 0, (arm, rc)
        assert not list(logs.glob('*.abandoned'))
        footers = re.findall(r'^(.+?): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+).*? units=(\d+)',
                             (logs / 'stdout.log').read_text(), re.M)
        assert len(footers) == len(jobs), (arm, len(footers))
        assert {f[0]: int(f[1]) for f in footers} == {j['name']: j['games'] for j in jobs}
        for j in jobs:
            for suffix in ('wins', 'units'):
                path = logs / (j['name'] + '.' + suffix)
                rows = [line.split() for line in path.read_text().splitlines() if line.strip() and not line.startswith('#')]
                assert len(rows) == j['games'] and [int(r[0]) for r in rows] == list(range(j['games']))
    for j in jobs:
        for suffix in ('wins', 'units'):
            name = j['name'] + '.' + suffix
            assert (O / 'source82-pgo' / name).read_bytes() == (O / 'e9-release' / name).read_bytes(), name
    (O / 'reviewed.json').write_text(json.dumps(dict(
        stage='COMPLETE_SHORT_AUTONOMOUS_SAMPLE_BYTE_EXACT', source=SOURCE,
        baseline_source=old['trees']['src'], jobs_per_arm=len(jobs), games_per_arm=sum(j['games'] for j in jobs),
        per_game_turn_digest_units_byte_exact=True, generation_ready=False,
        compiler_timing_comparison=False, full_regression_or_mathematical_equivalence_proof=False,
        finished=now()), indent=2) + '\n')

if '--worker' in sys.argv:
    worker()
    sys.exit(0)

assert '--launch' in sys.argv and not O.exists() and not PHYSICAL.exists()
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
paths = [Path(__file__), BUILD, OLD, H, BASE, B, R / 'src/cards/data/cards.json']
for j in jobs:
    paths += [Path(j['deck']), Path(j['profile'])]
pins = {str(p): sha(p) for p in paths}
def frozen():
    assert git('rev-parse', 'HEAD:src') == SOURCE and git('rev-parse', 'HEAD:test') == TEST
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    assert all(sha(Path(p)) == h for p, h in pins.items())
def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}

frozen()
PHYSICAL.mkdir(parents=True)
O.symlink_to(PHYSICAL, target_is_directory=True)
(O / 'manifest.json').write_text(json.dumps(dict(jobs=jobs), indent=2) + '\n')
pins[str(O / 'manifest.json')] = sha(O / 'manifest.json')
spec = importlib.util.spec_from_file_location('coin_auto_guard', H)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
r = dict(owner='/root', backup='/root/continuity_backup', pid=os.getpid(), started=now(),
         driver_starttime=Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19],
         stage='WAITING_BIG', source=SOURCE, test=TEST, baseline_source=old['trees']['src'], pins=pins,
         peak_committed_bytes=0, generation_ready=False,
         exception='Short development parity sample; Release candidate versus PGO baseline, no timing comparison')
def save():
    tmp = O / 'receipt.json.tmp'
    tmp.write_text(json.dumps(r, indent=2) + '\n')
    tmp.replace(O / 'receipt.json')
child, start, done = None, None, False
def cleanup():
    if child is not None and start is not None and guard.session_members(child.pid):
        guard.signal_owned_session(child.pid, start, signal.SIGKILL)
    if not done:
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', finished=now())
        save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
save()
with (P / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem()
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB and shutil.disk_usage(P).free >= 6 * GIB
    frozen()
    r['actual_nproc'] = int(subprocess.check_output(['nproc'], text=True))
    with (O / 'worker.log').open('w') as log:
        child = subprocess.Popen([sys.executable, str(Path(__file__)), '--worker'], cwd=R,
                                 stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        r.update(stage='RUNNING_SHORT_PARITY', child_pid=child.pid, child_starttime=start)
        save()
        print(json.dumps(dict(READY=True, pid=os.getpid(), child_pid=child.pid, starttime=start)), flush=True)
        next_pin = 0
        while child.poll() is None:
            if time.monotonic() >= next_pin:
                frozen()
                next_pin = time.monotonic() + 10
            used = sum(p['rss_bytes'] + p['swap_bytes'] for p in guard.session_members(child.pid))
            m = mem()
            r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'])
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(P).free < 4 * GIB:
                r.update(guard_fired=now())
                save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL)
                child.wait()
                raise RuntimeError('Owned parity check stopped by resource guard; preserve before recovery')
            save()
            time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(returncode=rc, worker_finished=now())
    save()
    assert rc == 0, 'Inspect preserved outputs; no automatic retry'
    frozen()
    r.update(stage='COMPLETE_SHORT_PARITY_REQUIRES_MANUAL_REVIEW', finished=now())
    done = True
    save()
    print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
