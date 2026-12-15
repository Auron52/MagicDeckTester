"""Short private R4 Release development build, only after Coin PGO and in one small-lane slot."""
import atexit, datetime, hashlib, importlib.util, json, os, shutil, signal, subprocess, sys, time
from pathlib import Path

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/orchard-recover-claude'
OUT = PRIMARY / 'logs/Orchard_fold_path/r4-native-release-build-r2-20261215'
HELPER = PRIMARY / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *a: subprocess.check_output(['git', *a], cwd=ROOT, text=True).strip()
TREES = {'src': 'bd4f32512d0eb1e928a573a2754aae17ff0e1f7e',
         'test': 'aa3bbe323cbdf11fca02f4348d5b994c1a3f7c6c',
         'scripts': '6d493934546fa23fb797f7ca455aa5498e07c348'}
GIB = 1024**3
assert '--launch' in sys.argv and os.environ.get('MTG_LANE_SLOTS') == '1'
pgo = json.loads((PRIMARY / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215/terminal-reviewed.json').read_text())
assert pgo['ready_for_coin_verification'], 'Never compile beside the active strict PGO guard'
overnight=json.loads((PRIMARY/'logs/Coin_Flip_generation/r6-overnight-20261215/receipt.json').read_text())
assert overnight['stage']=='CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW','Wait for the completed Coin overnight before diagnostic retry'
previous=PRIMARY/'logs/Orchard_fold_path/r4-native-release-build-20261215/receipt.json'
old=json.loads(previous.read_text())
assert old['stage']=='FAILED_PRESERVED_NO_AUTO_RETRY' and old['guard_fired']
assert old['committed_bytes']<6*1024**3 and old['host_available_bytes']<8*1024**3
assert not OUT.exists(), 'Immutable attempt; preserve a guard stop before recovery'
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('orchard_r4_build_guard', HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
paths = [Path(__file__), previous, HELPER, ROOT / 'src/ai/TurnSolver.cpp', ROOT / 'build.sh',
         ROOT / 'src/cards/data/cards.json']
pins = {str(p): sha(p) for p in paths}
assert pins[str(ROOT / 'src/ai/TurnSolver.cpp')] == 'fb4c1a00063e2b6101ca3f0340525e9495fa13b9d3cdf2b2064b6299b32b3e08'

def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'scripts', 'test')
    assert all(sha(Path(p)) == h for p, h in pins.items())

def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}

frozen()
m = mem(); assert m['MemAvailable'] >= 14 * GIB and m['SwapFree'] >= 10 * GIB
OUT.mkdir(parents=True)
r = {'owner': '/root', 'pid': os.getpid(), 'started': now(), 'stage': 'PREPARED',
     'trees': TREES, 'pins': pins, 'peak_committed_bytes': 0, 'build_only': True, 'previous_attempt_receipt':str(previous),
     'exception': 'Short diagnostic Release build; one measured-memory compiler, one admitted small-lane slot'}

def save():
    p = OUT / 'receipt.json.tmp'; p.write_text(json.dumps(r, indent=2) + '\n'); p.replace(OUT / 'receipt.json')

child, start, done = None, None, False

def cleanup():
    if not done:
        if child is not None and start is not None: guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now()); save()

atexit.register(cleanup); signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
env.update(MTG_BUILD_JOBS='1', MTG_PGO='0', MTG_RSS_CAP_GB='6', MTG_LANE_SLOTS='1')
save(); print(json.dumps({'READY': True, 'pid': os.getpid()}), flush=True)
with (OUT / 'build.log').open('w') as log:
    child = subprocess.Popen(['./build.sh'], cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
    start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
    r.update(stage='RUNNING_SHORT_DIAGNOSTIC_RELEASE_BUILD', child_pid=child.pid, child_starttime=start); save()
    print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'starttime': start}), flush=True)
    while child.poll() is None:
        members, m = guard.session_members(child.pid), mem()
        used = sum(p['rss_bytes'] + p['swap_bytes'] for p in members)
        r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'])
        r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
        if used > 6 * GIB or m['MemAvailable'] < 8 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(PRIMARY).free < 4 * GIB:
            r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now()); save()
            guard.signal_owned_session(child.pid, start, signal.SIGKILL); child.wait()
            raise RuntimeError('Optional diagnostic yielded resources; preserve before recovery')
        save(); time.sleep(.5)
    rc = child.wait()
assert not guard.session_members(child.pid)
r.update(returncode=rc, process_finished=now()); save(); assert rc == 0
frozen()
subprocess.check_call(['bash', '-c', 'set -e; source test/lib/harness.sh; harness_install_bin "$1" "$2"',
                       'orchard-r4-preserve', str(ROOT / 'build/Release/mtg'), str(OUT / 'mtg')], cwd=ROOT)
r.update(stage='COMPLETE_SHORT_DIAGNOSTIC_RELEASE_BUILD', binary_sha256=sha(OUT / 'mtg'),
         resolved_build_image=str((OUT / 'mtg').resolve()), finished=now(), runtime_parity_verified=False)
done = True; save(); print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
