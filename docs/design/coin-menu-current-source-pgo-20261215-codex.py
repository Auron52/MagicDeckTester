"""Official e9-source PGO build after focused viewer and autonomous sample checks."""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os, shutil, signal, subprocess, sys, time
from pathlib import Path

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/coin-menu-bound-codex'
OUT = PRIMARY / 'logs/Coin_Flip_generation/menu-current-source-pgo-20261215'
PHYSICAL = PRIMARY / 'build/offmount/logs/Coin_Flip_generation' / OUT.name
HELPER = PRIMARY / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
SOURCE = 'e9c42b3882477bd3afcfa90235f7724f636b6e6b'
SCRIPTS = '1608a9fd89e4c72312e2522eff78d6dd21c4495d'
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
assert '--launch' in sys.argv, 'Prepared helper: launch only after shared landing and ownership audit'
landing = json.loads((PRIMARY / 'logs/CMC_Burn_valueleaf/r3-shared-landing-20261215/shared-landed.json').read_text())
assert landing['shared_landing_complete'] and landing['source'] == '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
FOCUSED = PRIMARY / 'logs/Coin_Flip_generation/menu-focused-r3-20261215/reviewed.json'
PARITY = PRIMARY / 'logs/Coin_Flip_generation/menu-autonomous-parity-20261215/reviewed.json'
focused, parity = json.loads(FOCUSED.read_text()), json.loads(PARITY.read_text())
assert focused['source'] == parity['source'] == SOURCE
assert focused['stage'] == 'COMPLETE_FOCUSED_MENU_CHECKS_REQUIRES_BROADER_GATES'
assert parity['stage'] == 'COMPLETE_SHORT_AUTONOMOUS_SAMPLE_BYTE_EXACT'
assert parity['per_game_turn_digest_units_byte_exact'] is True
assert git('rev-parse', 'HEAD:test') == 'c0c30e5669214c6c80f4ae0186f705d050ceaa16'
assert not OUT.exists() and not PHYSICAL.exists(), 'Immutable build attempt; review before any recovery'
PHYSICAL.mkdir(parents=True)
OUT.symlink_to(PHYSICAL, target_is_directory=True)
trees = {key: git('rev-parse', 'HEAD:' + key) for key in ('src', 'test', 'scripts')}
paths = [Path(__file__), HELPER, FOCUSED, PARITY, ROOT / 'build.sh', ROOT / 'scripts/build_pgo.sh',
         ROOT / 'scripts/pgo_train_manifest.py', ROOT / 'test/regression_cases.sh',
         PRIMARY / 'build.lock', PRIMARY / 'run4.pid', PRIMARY / 'decks/Triple Triad/Triple Triad.cod']
for name in ('CMC Burn', 'Donate', 'Coin Flip'):
    paths.extend(p for p in (ROOT / 'decks' / name).iterdir() if p.is_file())
pins = {str(p): sha(p) for p in paths}

def frozen():
    assert {key: git('rev-parse', 'HEAD:' + key) for key in trees} == trees
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    assert all(sha(Path(p)) == digest for p, digest in pins.items())

def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}

def foreign(sid=None):
    found = []
    for path in Path('/proc').iterdir():
        if not path.name.isdigit(): continue
        try:
            stat = (path / 'stat').read_text().split(') ', 1)[1].split()
            comm = (path / 'comm').read_text().strip()
            if stat[0] != 'Z' and int(stat[3]) != sid and (comm.startswith('mtg') or comm in ('cc1plus', 'lto1', 'lto-wrapper', 'ninja')):
                found.append({'pid': int(path.name), 'comm': comm, 'starttime': stat[19]})
        except (FileNotFoundError, ProcessLookupError): pass
    return found

r = {'owner': '/root', 'backup': '/root/continuity_backup', 'driver_starttime': Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19], 'pid': os.getpid(), 'started': now(), 'head': git('rev-parse', 'HEAD'),
     'trees': trees, 'pins': pins, 'stage': 'WAITING_BIG', 'peak_committed_bytes': 0,
     'build_jobs_exception': 'Two compiler/LTO workers: prior one-worker PGO session peak5.074GB; planning estimate about10.15GB under guarded14GiB, not a proven bound; training uses full current affinity',
     'trained_decks': ['decks/Coin Flip', 'decks/CMC Burn', 'decks/Donate']}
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
    assert not foreign(), 'Foreign engine/compiler; no competing run'
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB and shutil.disk_usage(PRIMARY).free >= 6 * GIB
    workers = int(subprocess.check_output(['nproc'], text=True)); assert workers > 0
    env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS')}
    env.update(MTG_RSS_CAP_GB='14', MTG_BUILD_JOBS='2', PGO_COMPILE_JOBS='2', PGO_THREADS=str(workers))
    command = ['./build.sh', 'pgo', *r['trained_decks']]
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
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(PRIMARY).free < 4 * GIB or foreign(child.pid):
                r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now()); save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL); child.wait()
                raise RuntimeError('Own-session resource/alone guard; preserve and review')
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
