"""Resume final combined PGO use/link phase after reviewed host-disk-only stop."""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os, shutil, signal, subprocess, sys, time
from pathlib import Path

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/triple-viewer-readiness-codex'
OUT = PRIMARY / 'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215'
PHYSICAL = PRIMARY / 'build/offmount/logs/Triple_Triad_viewer' / OUT.name
HELPER = PRIMARY / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
SOURCE = '6b63bd916d387fd7efb42ac3a848d19021efab8b'
SCRIPTS = 'f7346342062bc4fc5d530ab0f7f9f4934c4eda46'
GIB = 1024**3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *args: subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('cmc_pgo_guard', HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
assert git('rev-parse', 'HEAD:src') == SOURCE
assert git('rev-parse', 'HEAD:scripts') == SCRIPTS
assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts', 'decks/CMC Burn', 'decks/Donate')
assert '--launch' in sys.argv, 'Prepared helper: launch only after root-reviewed native Release and ownership audit'
NATIVE = PRIMARY / 'build/scratch/triple-viewer-readiness-20261215/native-r1/release-reviewed.json'
native = json.loads(NATIVE.read_text())
assert native['source'] == SOURCE and native['official_default_release_returncode'] == 0
assert native['fresh_engine_and_analyzer_images_verified'] is True
assert git('rev-parse', 'HEAD:test') == '72527a521a6ff5bdbd0f5dddda29887d95047acf'
assert not OUT.exists() and not PHYSICAL.exists(), 'Immutable build attempt; review before any recovery'
PHYSICAL.mkdir(parents=True)
OUT.parent.mkdir(parents=True, exist_ok=True)
OUT.symlink_to(PHYSICAL, target_is_directory=True)
trees = {key: git('rev-parse', 'HEAD:' + key) for key in ('src', 'test', 'scripts')}
PRIOR = PRIMARY / 'logs/Triple_Triad_viewer/current-source-pgo-20261215/receipt.json'
DISK = PRIMARY / 'build/scratch/triple-viewer-readiness-20261215/disk-guard-reviewed-20261215.json'
prior = json.loads(PRIOR.read_text())
assert prior['stage'] == 'FAILED_PRESERVED_NO_AUTO_RETRY' and prior['guard_fired']
assert prior['host_disk_free_bytes'] < 4 * GIB and not guard.session_members(prior['child_pid'])
assert json.loads(DISK.read_text())['attempts'][0]['exact_session_empty']
train = ROOT / 'build/pgo-work'
assert (train / 'TRAIN_SRC_TREE').read_text().strip() == SOURCE
assert (train / 'TRAIN_ARGS').read_bytes().split(b'\0') == [b'decks/CMC Burn', b'']
assert '=== BATCH done (1 jobs, 48 games) ===' in (train / 'train.log').read_text()
paths = [Path(__file__), PRIOR, DISK, HELPER, NATIVE, ROOT / 'build.sh', ROOT / 'scripts/build_pgo.sh',
         ROOT / 'scripts/pgo_train_manifest.py', ROOT / 'test/regression_cases.sh',
         PRIMARY / 'build.lock', PRIMARY / 'run4.pid', PRIMARY / 'decks/Triple Triad/Triple Triad.cod']
for name in ('Triple Triad', 'CMC Burn', 'Donate', 'Coin Flip'):
    paths.extend(p for p in (ROOT / 'decks' / name).iterdir() if p.is_file())
paths.extend(train / name for name in ('TRAIN_SRC_TREE','TRAIN_ARGS','train.manifest.json','train.log','train.err'))
paths.extend(p for p in (train / 'profdata').rglob('*') if p.is_file())
assert any(p.suffix == '.gcda' for p in paths)
pins = {str(p): sha(p) for p in paths}

def frozen():
    assert {key: git('rev-parse', 'HEAD:' + key) for key in trees} == trees
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    assert all(sha(Path(p)) == digest for p, digest in pins.items())

def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}


r = {'owner': '/root', 'backup': '/root/continuity_backup', 'driver_starttime': Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19], 'pid': os.getpid(), 'started': now(), 'head': git('rev-parse', 'HEAD'),
     'trees': trees, 'pins': pins, 'stage': 'WAITING_BIG', 'peak_committed_bytes': 0,
     'build_jobs_exception': 'Two compiler/LTO workers for measured OOM safety; prior e9 PGO peak8.183GB under guarded12GiB, estimate not bound. Root-admitted incremental native unit compilation may share smalllane2; training full actual affinity. Selected CMC48 compiler training is not a Triple/Coin quality measurement.',
     'trained_decks': ['decks/CMC Burn'], 'recovery': 'Reviewed host-disk-only stop; official --resume-use retains completed training and original fixed guards', 'prior_receipt': str(PRIOR)}
def save():
    temporary = OUT / 'receipt.json.tmp'
    temporary.write_text(json.dumps(r, indent=2) + '\n')
    temporary.replace(OUT / 'receipt.json')
child, start, done = None, None, False

def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled'] = guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now()); save()

atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
frozen(); save(); print(json.dumps({'READY': True, 'pid': os.getpid()}), flush=True)
with (PRIMARY / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem()
    assert m['MemAvailable'] >= 16 * GIB and m['SwapFree'] >= 10 * GIB and shutil.disk_usage(PRIMARY).free >= 6 * GIB
    workers = int(subprocess.check_output(['nproc'], text=True)); assert workers > 0
    env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS')}
    env.update(MTG_RSS_CAP_GB='12', MTG_BUILD_JOBS='2', PGO_COMPILE_JOBS='2', PGO_THREADS=str(workers))
    command = ['./build.sh', 'pgo', '--resume-use', *r['trained_decks']]
    r.update(actual_nproc=workers, command=command,
             environment={k: v for k, v in env.items() if k.startswith(('MTG_', 'PGO_'))})
    frozen()
    with (OUT / 'build.log').open('w') as log:
        child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        r.update(stage='RUNNING_OFFICIAL_PGO', child_pid=child.pid, child_starttime=start); save()
        print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'starttime': start, 'workers': workers}), flush=True)
        while child.poll() is None:
            members, m = guard.session_members(child.pid), mem()
            used = sum(p['rss_bytes'] + p['swap_bytes'] for p in members)
            r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'],
                     host_swap_free_bytes=m['SwapFree'], host_disk_free_bytes=shutil.disk_usage(PRIMARY).free)
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            if used > 12 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(PRIMARY).free < 4 * GIB:
                r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now()); save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL); child.wait()
                raise RuntimeError('Own-session resource guard; preserve and review')
            save(); time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(returncode=rc, process_finished=now()); save()
    assert rc == 0
    frozen()
    assert (ROOT / 'build/PGO/SRC_TREE').read_text().strip() == SOURCE
    assert (ROOT / 'build/PGO/TRAINED_ON').read_text().splitlines() == r['trained_decks']
    train = ROOT / 'build/pgo-work'
    assert (train / 'TRAIN_SRC_TREE').read_text().strip() == SOURCE
    assert '=== BATCH done ' in (train / 'train.log').read_text()
    r['training_receipts'] = {}
    for name in ('train.manifest.json', 'train.log', 'train.err', 'TRAIN_SRC_TREE', 'TRAIN_ARGS'):
        shutil.copyfile(train / name, OUT / name)
        assert sha(train / name) == sha(OUT / name)
        r['training_receipts'][name] = sha(OUT / name)
    r['binaries'] = {}
    for name in ('mtg', 'mtg-analyze'):
        dest = OUT / name
        subprocess.check_call(['bash', '-c', 'set -e; source test/lib/harness.sh; harness_install_bin "$1" "$2"',
                               'cmc-pgo-preserve', str(ROOT / 'build/PGO' / name), str(dest)], cwd=ROOT)
        assert sha(dest) == sha(ROOT / 'build/PGO' / name)
        r['binaries'][name] = {'snapshot': str(dest), 'resolved_build_path': str(dest.resolve()), 'sha256': sha(dest)}
    r.update(stage='COMPLETE_CURRENT_SOURCE_PGO', finished=now()); done = True; save()
    print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
