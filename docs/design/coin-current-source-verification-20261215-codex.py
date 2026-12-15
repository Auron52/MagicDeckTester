"""Prepared canonical Coin overnight+detectors or production tie-break; separate immutable attempts."""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os, shutil, signal, subprocess, sys, tarfile, time
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
PHASE = sys.argv[1] if len(sys.argv) > 1 else ''
assert PHASE in ('overnight', 'tiebreak') and '--launch' in sys.argv
OUT = ROOT / f'logs/Coin_Flip_generation/r6-{PHASE}-20261215'
PGO = ROOT / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215'
HELPER = ROOT / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
GIB = 1024**3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *a: subprocess.check_output(['git', *a], cwd=ROOT, text=True).strip()
source = '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
pgo = json.loads((PGO / 'receipt.json').read_text())
assert pgo['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and pgo['trees']['src'] == source
assert (ROOT / 'build/PGO/SRC_TREE').read_text().strip() == source
assert sha(PGO / 'mtg') == sha(ROOT / 'build/PGO/mtg') == pgo['binaries']['mtg']['sha256']
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('coin_verification_guard', HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
assert not OUT.exists(), 'Immutable attempt; inspect any failure before recovery'
assert git('rev-parse', 'HEAD:src') == source
trees = {k: git('rev-parse', 'HEAD:' + k) for k in ('src', 'scripts', 'test')}
assert trees['scripts'] == '1608a9fd89e4c72312e2522eff78d6dd21c4495d'
assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
paths = [Path(__file__), HELPER, PGO / 'mtg', PGO / 'receipt.json',
         ROOT / 'test/regression_gt.txt', ROOT / 'test/regression_cases.sh',
         ROOT / 'build.lock', ROOT / 'run4.pid', ROOT / 'decks/Triple Triad/Triple Triad.cod']
paths.extend(p for p in (ROOT / 'decks/Coin Flip').iterdir() if p.is_file())
pins = {str(p): sha(p) for p in paths}

def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in trees} == trees
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    assert all(sha(Path(p)) == h for p, h in pins.items())

def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}

OUT.mkdir(parents=True)
r = {'owner': '/root', 'pid': os.getpid(), 'started': now(), 'stage': 'WAITING_BIG',
     'phase': PHASE, 'trees': trees, 'pins': pins, 'peak_committed_bytes': 0,
     'gt_accepted': False, 'generation_ready': False,
     'concurrency': 'One BIG run under common lock; guarded one-slot protocol work may use the small lane'}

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
with (ROOT / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem()
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB and shutil.disk_usage(ROOT).free >= 6 * GIB
    env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS', 'VPC_SKIP', 'SCEN_SKIP')}
    env.update(MTG_BIN=str(PGO / 'mtg'), MTG_BUILD_JOBS='1', MTG_RSS_CAP_GB='14', THREADS='0', MTG_PGO_REQUIRE='1')
    if PHASE == 'overnight':
        env.update(MTG_FLAG_NONCONV='1', MTG_FD_ORACLE='1')
        command = ['bash', 'test/regression.sh', '--overnight', '--deck=coinflip,coinflip2hg']
    else:
        command = ['python3', 'scripts/leaf_tiebreak_check.py', 'decks/Coin Flip/Coin Flip.cod',
                   '--blocks', '12', '--games', '1000', '--tag', 'coinflip-current-r6-20261215']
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
                     host_disk_free_bytes=shutil.disk_usage(ROOT).free)
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(ROOT).free < 4 * GIB:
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
        archive = OUT / 'tier-evidence.tar.gz'
        with tarfile.open(archive, 'w:gz', compresslevel=1) as tar:
            tar.add((ROOT / 'test/logs/overnight').resolve(), arcname='overnight')
        r['tier_archive_sha256'] = sha(archive)
    else:
        for suffix in ('json', 'out'):
            shutil.copyfile(ROOT / f'logs/leaf_tiebreak/coinflip-current-r6-20261215.{suffix}', OUT / f'batch.{suffix}')
    r.update(stage='CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW', finished=now())
    done = True; save(); print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
