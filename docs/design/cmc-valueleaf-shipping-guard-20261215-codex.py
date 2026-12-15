"""Prepared scoped smoke+regression gate after the canonical CMC leaf's terminal review."""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os, shutil, signal, subprocess, sys, time
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
OUT = ROOT / 'logs/CMC_Burn_valueleaf/r3-shipping-tiers-20261215'
LEAF = ROOT / 'logs/CMC_Burn_valueleaf/r3-current-source-20261215'
HELPER = ROOT / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
TREES = {'src': '25e8bfb96a4b328d3ea800ba13ae843796f99181',
         'test': '6ef2c6bc2b24970408f5dc4257b1eb4a42f6be61',
         'scripts': '1608a9fd89e4c72312e2522eff78d6dd21c4495d'}
GIB = 1024**3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *a: subprocess.check_output(['git', *a], cwd=ROOT, text=True).strip()
assert '--launch' in sys.argv, 'Prepared only; inspect canonical terminal evidence and DECISIONS first'
assert not OUT.exists(), 'Immutable attempt; preserve and review before recovery'
review = json.loads((LEAF / 'terminal-reviewed.json').read_text())
assert review['canonical_mechanical_review_passed'] and not review['sparse_residual_loser']
assert sha(LEAF / 'receipt.json') == review['terminal_receipt_sha256']
metadata = json.loads((LEAF / 'provenance-finalized.json').read_text())
assert metadata['canonical_terminal_review_sha256'] == sha(LEAF / 'terminal-reviewed.json')
assert metadata['canonical_before_sha256'] == review['value_sha256']
assert sha(ROOT / 'decks/CMC Burn/CMC Burn.value.json') == metadata['final_value_sha256']
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('cmc_ship_guard', HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
assert (ROOT / 'build/PGO/SRC_TREE').read_text().strip() == TREES['src']
leaf_receipt = json.loads((LEAF / 'receipt.json').read_text())
assert sha(ROOT / 'build/PGO/mtg') == leaf_receipt['pins'][str(ROOT / 'build/PGO/mtg')]
paths = [Path(__file__), HELPER, LEAF / 'terminal-reviewed.json', LEAF / 'provenance-finalized.json', ROOT / 'build/PGO/mtg',
         ROOT / 'test/regression_gt.txt', ROOT / 'test/regression_cases.sh',
         ROOT / 'build.lock', ROOT / 'run4.pid', ROOT / 'decks/Triple Triad/Triple Triad.cod']
paths.extend(p for p in (ROOT / 'decks/CMC Burn').iterdir() if p.is_file())
pins = {str(p): sha(p) for p in paths}

def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    assert all(sha(Path(p)) == h for p, h in pins.items())

def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}

def foreign(sid=None):
    found = []
    for path in Path('/proc').iterdir():
        if not path.name.isdigit(): continue
        try:
            st = (path / 'stat').read_text().split(') ', 1)[1].split(); comm = (path / 'comm').read_text().strip()
            if st[0] != 'Z' and int(st[3]) != sid and (comm.startswith('mtg') or comm in ('cc1plus', 'lto1', 'lto-wrapper', 'ninja')):
                found.append({'pid': int(path.name), 'comm': comm, 'starttime': st[19]})
        except (FileNotFoundError, ProcessLookupError): pass
    return found

frozen(); OUT.mkdir(parents=True)
r = {'owner': '/root', 'pid': os.getpid(), 'started': now(), 'stage': 'WAITING_BIG',
     'trees': TREES, 'pins': pins, 'peak_committed_bytes': 0, 'gt_accepted': False,
     'artifact_landed': False, 'value_leaf_complete': False}
save = lambda: (OUT / 'receipt.json').write_text(json.dumps(r, indent=2) + '\n')
child, start, done = None, None, False

def cleanup():
    if not done:
        if child is not None and start is not None: guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now()); save()

atexit.register(cleanup); signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
save(); print(json.dumps({'READY': True, 'pid': os.getpid()}), flush=True)
with (ROOT / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem(); assert not foreign() and m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB
    assert shutil.disk_usage(ROOT).free >= 6 * GIB
    env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS', 'VPC_SKIP', 'SCEN_SKIP')}
    env.update(MTG_BIN=str(ROOT / 'build/PGO/mtg'), MTG_BUILD_JOBS='1', MTG_RSS_CAP_GB='14', THREADS='0')
    command = ['bash', 'test/regression.sh', '--both', '--deck=cmcburn,cmcburn2hg']
    r.update(actual_nproc=int(subprocess.check_output(['nproc'], text=True)), command=command,
             environment={k: v for k, v in env.items() if k.startswith('MTG_') or k == 'THREADS'})
    frozen()
    with (OUT / 'run.log').open('w') as log:
        child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        r.update(stage='RUNNING_SCOPED_SMOKE_AND_REGRESSION', child_pid=child.pid, child_starttime=start); save()
        print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'starttime': start}), flush=True)
        while child.poll() is None:
            members, m = guard.session_members(child.pid), mem(); used = sum(p['rss_bytes'] + p['swap_bytes'] for p in members)
            r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'],
                     host_swap_free_bytes=m['SwapFree'], host_disk_free_bytes=shutil.disk_usage(ROOT).free)
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(ROOT).free < 4 * GIB or foreign(child.pid):
                r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now(), guard_members=members, foreign_processes=foreign(child.pid)); save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL); child.wait(); raise RuntimeError('Own-session resource guard')
            save(); time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(returncode=rc, process_finished=now()); save()
    assert rc in (0, 1), 'Unexpected harness failure; preserve before investigation'
    frozen()
    for mode in ('smoke', 'regression'):
        for path in (ROOT / 'test/results' / (mode + '.env'), ROOT / 'test' / ('regression_result_' + mode + '.txt')):
            dest = OUT / path.name; shutil.copyfile(path, dest); assert sha(dest) == sha(path)
    r.update(stage='SCOPED_TIERS_TERMINATED_REQUIRES_PHYSICAL_AND_QUALITY_REVIEW', finished=now())
    done = True; save(); print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
