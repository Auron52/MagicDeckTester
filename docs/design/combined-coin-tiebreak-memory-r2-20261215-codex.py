"""Versioned Coin tie-break memory recovery; unchanged full recipe,16 workers."""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os, shutil, signal, subprocess, sys, tarfile, time
from pathlib import Path

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/triple-viewer-readiness-codex'
PHASE = sys.argv[1] if len(sys.argv) > 1 else ''
assert PHASE == 'tiebreak', 'Memory recovery is scoped to this phase only'
if '--launch' not in sys.argv:
    print('PREPARED_NOT_LAUNCHED: final6b canonical ' + PHASE + '; no mulligan or leaf generation')
    sys.exit(0)
OUT = PRIMARY / 'logs/Coin_Flip_generation/combined-tiebreak-memory-r2-20261215'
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
assert trees['test'] == '692dfb8df0f672d9c9ef5bc83499fa8b813c4826'
assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
PRIOR = PRIMARY / 'logs/Coin_Flip_generation/combined-reviews-20261215/tiebreak-memory-stop/terminal-reviewed.json'
assert sha(PRIOR) == '9f7d15d3991747a90af7cecc0099a8177944d01c1c6dd555294d67ac9d37c765'
prior = json.loads(PRIOR.read_text())
assert prior['resource_review_passed'] and not prior['quality_review_passed']
assert prior['proceed_to'] == 'tiebreak_memory_r2' and prior['recovery_workers'] == 16
PRIOR_RECEIPT = PRIMARY / 'logs/Coin_Flip_generation/combined-tiebreak-20261215/receipt.json'
assert sha(PRIOR_RECEIPT) == prior['receipt_sha256']
assert prior['source'] == source and prior['test'] == trees['test'] and prior['scripts'] == trees['scripts']
paths = [Path(__file__), PRIOR, PRIOR_RECEIPT, HELPER, PGO / 'mtg', PGO / 'receipt.json',
         ROOT / 'build.sh', ROOT / 'CMakeLists.txt',
         ROOT / 'test/regression_gt.txt', ROOT / 'test/regression_cases.sh',
         PRIMARY / 'build.lock', PRIMARY / 'run4.pid', PRIMARY / 'decks/Triple Triad/Triple Triad.cod']
paths.extend(p for p in (ROOT / 'decks/Coin Flip').iterdir() if p.is_file())
if PHASE == 'both':
    # Regression's reference and suboptimal stages read the whole corpus.
    tracked = subprocess.check_output(['git', 'ls-files', '-z', '--', 'decks', 'references',
                                      'test', 'scripts', 'build.sh', 'CMakeLists.txt'], cwd=ROOT).decode().split('\0')
    paths.extend(ROOT / p for p in tracked if p and (ROOT / p).is_file())
pins = {str(p): sha(p) for p in paths}

def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in trees} == trees
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    if PHASE == 'both':
        assert not git('status', '--porcelain', '--', 'decks', 'references')
    assert all(sha(Path(p)) == h for p, h in pins.items())

def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}

def foreign(sid=None):
    found=[]
    for proc in Path('/proc').iterdir():
        if not proc.name.isdigit():
            continue
        try:
            fields=(proc/'stat').read_text().split(') ',1)[1].split()
            comm=(proc/'comm').read_text().strip()
        except (FileNotFoundError,ProcessLookupError):
            continue
        if fields[0]!='Z' and int(fields[3])!=sid and (comm.startswith('mtg') or comm in
                ('cc1','cc1plus','gcc','g++','clang','clang++','lto1','lto-wrapper','ld','ld.lld','ninja','make','cmake')):
            found.append(dict(pid=int(proc.name),starttime=fields[19],comm=comm))
    return found

assert int(subprocess.check_output(['nproc'],text=True)) >= 16, 'Recorded recovery must not oversubscribe this host'
assert not foreign(), 'Canonical verification must run alone'
PHYSICAL.mkdir(parents=True)
OUT.parent.mkdir(parents=True, exist_ok=True)
OUT.symlink_to(PHYSICAL, target_is_directory=True)
# Every large tier/batch log starts on BUILD, never host-first then copied.
log_modes = ('smoke', 'regression', 'combined') if PHASE == 'both' else (PHASE,)
log_links = {mode: ROOT / ('logs/leaf_tiebreak' if mode == 'tiebreak' else 'test/logs/' + mode)
             for mode in log_modes}
assert all(not p.exists() and not p.is_symlink() for p in log_links.values()), 'Preserve prior canonical output; choose a fresh immutable attempt'
staged = {mode: PHYSICAL / ('leaf_tiebreak' if mode == 'tiebreak' else
                           'tier-logs/' + mode if PHASE == 'both' else 'tier-logs')
          for mode in log_modes}
for mode, log_link in log_links.items():
    staged[mode].mkdir(parents=True)
    log_link.parent.mkdir(parents=True, exist_ok=True)
    log_link.symlink_to(staged[mode], target_is_directory=True)
r = {'owner': '/root', 'backup': '/root/postcompact_continuity_backup', 'driver_starttime': Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19], 'pgo_build_trees': pgo['trees'], 'pid': os.getpid(), 'started': now(), 'stage': 'WAITING_BIG',
     'phase': PHASE, 'trees': trees, 'pins': pins, 'peak_committed_bytes': 0,
     'gt_accepted': False, 'generation_ready': False,
     'worker_count': 16, 'worker_exception': 'Measured32-worker wholepeak15033159680bytes exceeded14GiB cap. Use16 workers for memory recovery; all24000 games/12k pairs, seeds, d5b20 and both flags unchanged. No partial reuse.',
     'resource_policy': 'Whole14GiB cap, initial18GiB available, host4GiB/swap10GiB/disk4GiB floors;16-worker measured memory exception, NO compiler/engine companion. Guard stops require explicit review, no automatic retry.',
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
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    m = mem()
    assert not foreign()
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB
    assert min(shutil.disk_usage(PRIMARY).free,shutil.disk_usage(PHYSICAL).free) >= 6 * GIB
    env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_', 'DOCTEST_', 'VPC_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS',
                         'VPC_SKIP', 'VPC_ALWAYS', 'VIEWER_PROTOCOL_SAMPLE', 'SCEN_SKIP', 'SCEN_JOBS',
                         'SIDE_STAGES_SERIAL', 'HUMAN_PLAY', 'UNPRUNED')}
    env.update(MTG_BIN=str(PGO / 'mtg'), MTG_BUILD_JOBS='1', MTG_RSS_CAP_GB='14', THREADS='16', MTG_PGO_REQUIRE='1')
    if PHASE in ('both', 'overnight'):
        env.update(MTG_FLAG_NONCONV='1', MTG_FD_ORACLE='1')
        command = ['bash', 'test/regression.sh', '--' + PHASE, '--deck=coinflip,coinflip2hg']
    else:
        command = ['python3', 'scripts/leaf_tiebreak_check.py', 'decks/Coin Flip/Coin Flip.cod',
                   '--blocks', '12', '--games', '1000', '--tag', 'coinflip-combined-memory-r2-20261215',
                   '--threads', '16']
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
                     host_swap_free_bytes=m['SwapFree'],host_disk_free_bytes=shutil.disk_usage(PRIMARY).free,
                     build_disk_free_bytes=shutil.disk_usage(PHYSICAL).free)
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            companions=foreign(child.pid)
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or min(r['host_disk_free_bytes'],r['build_disk_free_bytes']) < 4 * GIB or companions:
                r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now(),foreign_companions=companions); save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL); child.wait()
                raise RuntimeError('Own-session resource guard; preserve before review')
            save(); time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(returncode=rc, process_finished=now()); save()
    assert rc in ((0, 1) if PHASE in ('both', 'overnight') else (0,))
    frozen()
    if PHASE in ('both', 'overnight'):
        for mode in (('smoke', 'regression') if PHASE == 'both' else ('overnight',)):
            for path in (ROOT / f'test/results/{mode}.env', ROOT / f'test/regression_result_{mode}.txt'):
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
        r['tier_logs'] = ({mode: str(path) for mode, path in staged.items()}
                          if PHASE == 'both' else str(staged['overnight']))
        r['tier_logs_are_original_build_backed_output'] = True
    else:
        for suffix in ('json', 'out'):
            shutil.copyfile(ROOT / f'logs/leaf_tiebreak/coinflip-combined-memory-r2-20261215.{suffix}', OUT / f'batch.{suffix}')
    r.update(stage='CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW', finished=now())
    done = True; save(); print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
