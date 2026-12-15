"""Prepared final6b Coin canonical gates; no artifact generation. Root launch only."""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os, shutil, signal, subprocess, sys, tarfile, time
from pathlib import Path

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/triple-viewer-readiness-codex'
PHASE = sys.argv[1] if len(sys.argv) > 1 else ''
assert PHASE in ('overnight', 'tiebreak')
if '--launch' not in sys.argv:
    print('PREPARED_NOT_LAUNCHED: final6b canonical ' + PHASE + '; no mulligan or leaf generation')
    sys.exit(0)
OUT = PRIMARY / f'logs/Coin_Flip_generation/combined-{PHASE}-20261215'
PHYSICAL = PRIMARY / 'build/offmount/logs/Coin_Flip_generation' / OUT.name
PGO = PRIMARY / 'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215'
HELPER = PRIMARY / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
GIB = 1024**3
def sha(p):
    with p.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *a: subprocess.check_output(['git', *a], cwd=ROOT, text=True).strip()
source = '6b63bd916d387fd7efb42ac3a848d19021efab8b'
pgo = json.loads((PGO / 'receipt.json').read_text())
assert pgo['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and pgo['trees']['src'] == source
assert (ROOT / 'build/PGO/SRC_TREE').read_text().strip() == source
assert sha(PGO / 'mtg') == sha(ROOT / 'build/PGO/mtg') == pgo['binaries']['mtg']['sha256']
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('coin_verification_guard', HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
assert not OUT.exists() and not PHYSICAL.exists(), 'Immutable attempt; inspect any failure before recovery'
assert git('rev-parse', 'HEAD:src') == source
trees = {k: git('rev-parse', 'HEAD:' + k) for k in ('src', 'scripts', 'test')}
assert trees['scripts'] == 'f7346342062bc4fc5d530ab0f7f9f4934c4eda46'
assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
paths = [Path(__file__), HELPER, PGO / 'mtg', PGO / 'receipt.json',
         ROOT / 'build.sh', ROOT / 'CMakeLists.txt',
         ROOT / 'test/regression_gt.txt', ROOT / 'test/regression_cases.sh',
         PRIMARY / 'build.lock', PRIMARY / 'run4.pid', PRIMARY / 'decks/Triple Triad/Triple Triad.cod']
paths.extend(p for p in (ROOT / 'decks/Coin Flip').iterdir() if p.is_file())
pins = {str(p): sha(p) for p in paths}

def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in trees} == trees
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    assert all(sha(Path(p)) == h for p, h in pins.items())

def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}

PHYSICAL.mkdir(parents=True)
OUT.parent.mkdir(parents=True, exist_ok=True)
OUT.symlink_to(PHYSICAL, target_is_directory=True)
# Every large tier/batch log starts on BUILD, never host-first then copied.
log_link = ROOT / ('test/logs/overnight' if PHASE == 'overnight' else 'logs/leaf_tiebreak')
assert not log_link.exists() and not log_link.is_symlink(), 'Preserve prior canonical output; choose a fresh immutable attempt'
staged_logs = PHYSICAL / ('tier-logs' if PHASE == 'overnight' else 'leaf_tiebreak')
staged_logs.mkdir()
log_link.parent.mkdir(parents=True, exist_ok=True)
log_link.symlink_to(staged_logs, target_is_directory=True)
r = {'owner': '/root', 'backup': '/root/postcompact_continuity_backup', 'driver_starttime': Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19], 'pgo_build_trees': pgo['trees'], 'pid': os.getpid(), 'started': now(), 'stage': 'WAITING_BIG',
     'phase': PHASE, 'trees': trees, 'pins': pins, 'peak_committed_bytes': 0,
     'gt_accepted': False, 'generation_ready': False,
     'resource_policy': 'Whole14GiB cap, initial18GiB available, host4GiB/swap10GiB/disk4GiB floors, fullactual32, NO compiler/engine companion. Old production wholepeak13677154304 exceeded12GiB but stayedbelow14GiB; prior12GiB tightening was for a compiler companion absent here. Guard stops require explicit review, no automatic retry.',
     'concurrency': 'One BIG run under common lock; NO compiler or engine companion while this14GiB canonical verification runs'}

def save():
    temporary = OUT / 'receipt.json.tmp'
    temporary.write_text(json.dumps(r, indent=2) + '\n'); temporary.replace(OUT / 'receipt.json')

child, start, done = None, None, False

def cleanup():
    if not done:
        if child is not None and start is not None:
            guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now()); save()

atexit.register(cleanup); signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
frozen(); save(); print(json.dumps({'READY': True, 'pid': os.getpid(), 'phase': PHASE}), flush=True)
with (PRIMARY / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem()
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB and shutil.disk_usage(PRIMARY).free >= 6 * GIB
    env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_', 'DOCTEST_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS', 'VPC_SKIP', 'SCEN_SKIP')}
    env.update(MTG_BIN=str(PGO / 'mtg'), MTG_BUILD_JOBS='1', MTG_RSS_CAP_GB='14', THREADS='0', MTG_PGO_REQUIRE='1')
    if PHASE == 'overnight':
        env.update(MTG_FLAG_NONCONV='1', MTG_FD_ORACLE='1')
        command = ['bash', 'test/regression.sh', '--overnight', '--deck=coinflip,coinflip2hg']
    else:
        command = ['python3', 'scripts/leaf_tiebreak_check.py', 'decks/Coin Flip/Coin Flip.cod',
                   '--blocks', '12', '--games', '1000', '--tag', 'coinflip-combined-final-20261215']
    r.update(command=command, actual_nproc=int(subprocess.check_output(['nproc'], text=True)),
             environment={k: v for k, v in env.items() if k.startswith('MTG_') or k == 'THREADS'})
    frozen()
    with (OUT / 'run.log').open('w') as log:
        child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        r.update(stage='RUNNING_CANONICAL_VERIFICATION', child_pid=child.pid, child_starttime=start); save()
        print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'starttime': start, 'phase': PHASE}), flush=True)
        while child.poll() is None:
            members, m = guard.session_members(child.pid), mem()
            used = sum(p['rss_bytes'] + p['swap_bytes'] for p in members)
            r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'],
                     host_disk_free_bytes=shutil.disk_usage(PRIMARY).free)
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(PRIMARY).free < 4 * GIB:
                r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now()); save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL); child.wait()
                raise RuntimeError('Own-session resource guard; preserve before review')
            save(); time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(returncode=rc, process_finished=now()); save()
    assert rc in ((0, 1) if PHASE == 'overnight' else (0,))
    frozen()
    if PHASE == 'overnight':
        for path in (ROOT / 'test/results/overnight.env', ROOT / 'test/regression_result_overnight.txt'):
            shutil.copyfile(path, OUT / path.name)
        unit_logs = ROOT / 'build/scratch/unit-gate/mtg-regression-test'
        unit_image = ROOT / 'build/Release/mtg-regression-test'
        if not unit_image.is_file():
            unit_image = unit_image.with_suffix('.exe')
        unit_evidence = {}
        for source_path, name in ((unit_logs / 'build.log', 'unit-build.log'),
                                  (unit_logs / 'run.log', 'unit-run.log'),
                                  (unit_image, 'unit-image')):
            shutil.copyfile(source_path, OUT / name)
            unit_evidence[name] = sha(OUT / name)
        r['scoped_unit_evidence'] = unit_evidence
        r['tier_logs'] = str(staged_logs)
        r['tier_logs_are_original_build_backed_output'] = True
    else:
        for suffix in ('json', 'out'):
            shutil.copyfile(ROOT / f'logs/leaf_tiebreak/coinflip-combined-final-20261215.{suffix}', OUT / f'batch.{suffix}')
    r.update(stage='CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW', finished=now())
    done = True; save(); print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
