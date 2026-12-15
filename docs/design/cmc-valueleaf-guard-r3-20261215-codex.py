"""Canonical CMC leaf resume after measured fullsmoke memory failure; leaf batches remain all cores."""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os, shutil, signal, subprocess, sys, time
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
OUT = ROOT / 'logs/CMC_Burn_valueleaf/r3-current-source-20261215'
QUEUE = ROOT / 'logs/vlq_cmc_burn'
HELPER = ROOT / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
SOURCE = '25e8bfb96a4b328d3ea800ba13ae843796f99181'
TREES = {'src': SOURCE, 'test': '6ef2c6bc2b24970408f5dc4257b1eb4a42f6be61',
         'scripts': '1608a9fd89e4c72312e2522eff78d6dd21c4495d'}
GIB = 1024**3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *args: subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
assert '--launch' in sys.argv, 'Prepared only; actual PGO review and ownership audit must precede launch'
pgo_path = ROOT / 'logs/CMC_Burn_mullgen/r5-current-source-pgo-20261215/receipt.json'
pgo = json.loads(pgo_path.read_text())
assert pgo['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and pgo['returncode'] == 0
assert pgo['trees'] == TREES and not pgo.get('guard_fired')
assert (ROOT / 'build/PGO/SRC_TREE').read_text().strip() == SOURCE
assert sha(ROOT / 'build/PGO/mtg') == pgo['binaries']['mtg']['sha256']
assert not OUT.exists(), 'Immutable attempt; preserve and review before recovery'
prior = ROOT / 'logs/CMC_Burn_valueleaf/r2-current-source-20261215'
review_path = prior / 'failure-reviewed-before-resume.json'
review = json.loads(review_path.read_text())
failed = json.loads((prior / 'receipt.json').read_text())
assert failed['stage'] == 'FAILED_PRESERVED_NO_AUTO_RETRY' and failed['committed_bytes'] > 14 * GIB
assert review['failed_receipt_sha256'] == sha(prior / 'receipt.json')
assert review['all_frozen_inputs_exact'] and not review['rows_started'] and not review['leaf_model_exists']
assert all(sha(Path(v.get('archive', v.get('file')))) == v['sha256'] for v in review['preserved'].values())
assert QUEUE.exists() and not any((QUEUE / 'done').iterdir()) and not any((QUEUE / 'rows').iterdir())
assert (ROOT / 'test/logs/smoke').is_symlink()
assert (ROOT / 'test/logs/smoke').resolve().is_relative_to(ROOT / 'build')
assert not (ROOT / 'decks/CMC Burn/CMC Burn.value.json').exists()
spec = importlib.util.spec_from_file_location('cmc_leaf_guard', HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
paths = [Path(__file__), HELPER, review_path, prior / 'receipt.json', ROOT / 'scripts/valueleaf.sh', ROOT / 'build/PGO/mtg',
         ROOT / 'build/PGO/mtg-analyze']
paths.extend(ROOT / 'decks/CMC Burn' / name for name in (
    'CMC Burn.cod', 'CMC Burn.profile.json', 'CMC Burn.buckets.json',
    'CMC Burn.keepmodel.exhaustive.profile.json.gz', 'CMC Burn.keepmodel.exhaustive.raw.json.gz'))
pins = {str(path): sha(path) for path in paths}

def frozen():
    assert {key: git('rev-parse', 'HEAD:' + key) for key in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'scripts', 'test')
    assert all(sha(Path(path)) == digest for path, digest in pins.items())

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

frozen(); OUT.mkdir(parents=True)
r = {'owner': '/root', 'pid': os.getpid(), 'started': now(), 'head': git('rev-parse', 'HEAD'),
     'trees': TREES, 'pins': pins, 'pgo_receipt_sha256': sha(pgo_path),
     'stage': 'WAITING_BIG', 'peak_committed_bytes': 0,
     'queue': str(QUEUE), 'value_leaf_complete': False, 'artifact_adopted': False,
     'resumed_from_review_sha256': sha(review_path),
     'scope': 'Canonical resume; measured-memory exception THREADS=one eighth affinity applies only to regression fingerprint, leaf batches remain auto/all cores'}
save = lambda: (OUT / 'receipt.json').write_text(json.dumps(r, indent=2) + '\n')
child, start, done = None, None, False

def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled'] = guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now()); save()

atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
save(); print(json.dumps({'READY': True, 'pid': os.getpid()}), flush=True)
with (ROOT / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem()
    assert not foreign(), 'Foreign engine/compiler; generation must own the box'
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB and shutil.disk_usage(ROOT).free >= 6 * GIB
    workers = int(subprocess.check_output(['nproc'], text=True)); assert workers > 0
    env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS',
                         'VLQ', 'WORKERS', 'MATRIX_TARGET', 'MATRIX_REF', 'SLOW_GAME_MS', 'SLOW_GAME_LOG',
                         'VDEPTHS', 'HDEPTHS', 'INTRACTABLE_SPG', 'AB_GAMES', 'AB_SEEDS', 'PLAY_GAMES',
                         'PLAY_SEEDS', 'ROW_K', 'ROW_GAMES', 'DECK_DIR', 'NEVER_CONDEMN',
                         'ROWS_WALL_SEC', 'ROWS_PREDICT_SEC')}
    env.update(MTG_RSS_CAP_GB='14', MTG_BUILD_JOBS='1', THREADS=str(max(1, workers // 8)))
    r['fingerprint_threads'] = int(env['THREADS'])
    r['memory_exception'] = '32 and16-worker PGO fullsmokes exceeded14GiB; one eighth affinity fingerprint only, no leaf worker cap'
    command = ['bash', 'scripts/valueleaf.sh', 'run', 'decks/CMC Burn']
    r.update(actual_nproc=workers, command=command,
             environment={k: v for k, v in env.items() if k.startswith(('MTG_', 'PGO_')) or k == 'THREADS'})
    frozen()
    with (OUT / 'run.log').open('w') as log:
        child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        r.update(stage='RUNNING_CANONICAL_VALUELEAF', child_pid=child.pid, child_starttime=start); save()
        print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'starttime': start, 'workers': workers, 'fingerprint_workers': r['fingerprint_threads']}), flush=True)
        while child.poll() is None:
            members, m = guard.session_members(child.pid), mem()
            used = sum(p['rss_bytes'] + p['swap_bytes'] for p in members)
            r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'],
                     host_swap_free_bytes=m['SwapFree'], host_disk_free_bytes=shutil.disk_usage(ROOT).free)
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(ROOT).free < 4 * GIB or foreign(child.pid):
                r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now(), guard_members=members, foreign_processes=foreign(child.pid)); save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL); child.wait()
                raise RuntimeError('Own-session resource/alone guard; preserve queue and review')
            save(); time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(returncode=rc, process_finished=now()); save()
    assert rc == 0
    frozen()
    r.update(stage='CANONICAL_VALUELEAF_RETURNED_ZERO_REQUIRES_REVIEW', finished=now(),
             completed_markers=sorted(p.name for p in (QUEUE / 'done').iterdir() if p.is_file()),
             decisions=str(QUEUE / 'DECISIONS.txt'))
    done = True; save()
    print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
