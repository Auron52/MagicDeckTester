"""One pooled existing smoke + Coin regression queue for the isolated DrawX repair.

The 307 smoke jobs plus nine existing Coin regression jobs share one tail.
No new seeds, settings, ground-truth acceptance, or automatic retry.
"""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

p = argparse.ArgumentParser()
p.add_argument('--pgo-receipt', type=Path, required=True)
p.add_argument('--owner', default='continuity_backup/ninth_backup')
p.add_argument('--backup', default='continuity_backup/tenth_backup')
a = p.parse_args()
P = Path('/workspaces/MagicDeckTester')
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
D = P / '.claude/worktrees/triple-orchard-delivery-20261216-codex'
W = P / '.claude/worktrees/coin-drawx-float-fix-20261216-codex'
source = '47f5d05d7dcb7cb2f8bab50c31ce3bdff473d6e2'
O = R / 'drawx-existing-smoke-coin-quality-47f5d05d7dcb'
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *x: subprocess.check_output(['git', *x], cwd=W, text=True).strip()
pg = json.loads(a.pgo_receipt.read_text())
assert pg['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and pg['returncode'] == 0 and pg['source'] == source
assert Path(pg['worktree']).resolve() == W
native_path = a.pgo_receipt.parent.parent / 'native-terminal-reviewed.json'
native = json.loads(native_path.read_text())
assert native['result'] == 'ACTUAL_FRESH_NATIVE_939_CASES_PASS' and native['source'] == source
quick_path = R / 'coin-existing-drawx-fix-47f5d05d7dcb/terminal-reviewed.json'
quick = json.loads(quick_path.read_text())
assert quick['result'] == 'ACTUAL_FOUR_EXISTING_WITNESSES_REVIEWED' and quick['source'] == source
raw_path = R / 'final-regression-ordinary-idle-repair/raw-per-game-deltas.json'
raw = json.loads(raw_path.read_text())
binary = Path(pg['binaries']['mtg']['path'])
assert binary.resolve().is_relative_to(P / 'build') and sha(binary) == pg['binaries']['mtg']['sha256']
trees = {k: git('rev-parse', 'HEAD:' + k) for k in ('src', 'test')}
assert trees['src'] == source and trees['test'] == native['test']
assert not git('status', '--porcelain', '--', 'src', 'test')
assert not O.exists(), 'Preserve attempts; changed-input review required before another launch'
pins = {str(f): sha(f) for f in (Path(__file__), a.pgo_receipt, native_path, quick_path, raw_path, binary)}
jobs = []
baseline = {}
coin_games = 0
for mode in ('smoke', 'regression'):
    manifest = D / ('test/logs/' + mode + '/manifest.json')
    assert sha(manifest) == raw['input_sha256'][str(manifest)]
    pins[str(manifest)] = sha(manifest)
    selected = [j for j in json.loads(manifest.read_text())['jobs']
                if mode == 'smoke' or j['name'].startswith(('coinflip_', 'coinflip2hg_'))]
    assert len(selected) == (307 if mode == 'smoke' else 9)
    for original in selected:
        job = dict(original)
        old = D / ('test/logs/' + mode + '/wins/' + job['name'] + '.wins')
        assert sha(old) == raw['input_sha256'][str(old)]
        pins[str(old)] = sha(old)
        gt = D / ('test/gt_logs/' + job['name'] + '.wins')
        assert sha(gt) == raw['input_sha256'][str(gt)]
        pins[str(gt)] = sha(gt)
        baseline[job['name']] = dict(mode=mode, path=str(old), sha256=sha(old),
                                    ground_truth=str(gt), ground_truth_sha256=sha(gt))
        for key in ('deck', 'profile'):
            if key in job:
                path = W / job[key]
                assert path.is_file()
                job[key] = str(path)
                for f in path.parent.iterdir():
                    if f.is_file(): pins[str(f)] = sha(f)
        if job['name'].startswith(('coinflip_', 'coinflip2hg_')): coin_games += job['games']
        jobs.append(job)
assert len(jobs) == 316 and coin_games == 2247 and len({j['name'] for j in jobs}) == 316
O.mkdir()
manifest = O / 'manifest.json'
manifest.write_text(json.dumps(dict(jobs=jobs), indent=2) + '\n')
pins[str(manifest)] = sha(manifest)
(O / 'baseline-map.json').write_text(json.dumps(baseline, indent=2) + '\n')
defaults = W / 'src/ai/data/heuristic_defaults.env'
pins[str(defaults)] = sha(defaults)
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
workers = int(subprocess.check_output(['nproc'], text=True))
command = [str(binary), '--batch', str(manifest), '--threads', str(workers),
           '--game-log-dir', str(O / 'wins')]
env = {k: v for k, v in os.environ.items()
       if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
env.update(MTG_RSS_CAP_GB='12', MTG_HEURISTIC_DEFAULTS_FILE=str(defaults))
r = dict(owner=a.owner, backup=a.backup,
         pid=os.getpid(), source=source, test=trees['test'], stage='WAIT_BIG', started=now(),
         pins=pins, jobs=316, smoke_jobs=307, coin_jobs=13, coin_games=2247,
         new_cohort=False, adopted=False, canonical_harness_run=False,
         recipe='Unchanged original307smoke plus9Coinregression jobs in ONE pooled queue; scenarios/reference replay are separate verification stages.',
         command=command, workers=workers, peak_bytes=0)
def save():
    f = O / 'receipt.tmp'; f.write_text(json.dumps(r, indent=2) + '\n'); f.replace(O / 'receipt.json')
def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in trees} == trees
    assert not git('status', '--porcelain', '--', 'src', 'test')
    assert all(sha(Path(f)) == v for f, v in pins.items())
def memory():
    return {k.rstrip(':'): int(v) * 1024 for k, v, *_ in
            (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
child = None; start = None; done = False; GIB = 1024 ** 3
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled'] = guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW', failed=now()); save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: exit(128 + s))
save(); frozen()
with (P / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    frozen(); m = memory()
    assert m['MemAvailable'] >= 16 * GIB and m['SwapFree'] >= 10 * GIB and shutil.disk_usage(P).free >= 5 * GIB
    with (O / 'run.stdout').open('w') as out, (O / 'run.stderr').open('w') as err:
        child = subprocess.Popen(command, cwd=W, env=env, stdout=out, stderr=err, start_new_session=True)
        stat = Path('/proc/' + str(child.pid) + '/stat').read_text()
        start = stat[stat.rfind(')') + 2:].split()[19]
        r.update(stage='RUNNING_EXISTING_SMOKE_AND_COIN_QUALITY', child_pid=child.pid, child_starttime=start); save()
        print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
        while child.poll() is None:
            m = memory(); used = sum(x['rss_bytes'] + x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(), bytes=used, host_available_bytes=m['MemAvailable'])
            r['peak_bytes'] = max(r['peak_bytes'], used); save()
            if used > 12 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(P).free < 4 * GIB:
                r['guard_fired'] = now(); save(); raise RuntimeError('Own-session resource stop; preserve and review')
            time.sleep(1)
        rc = child.wait()
    r.update(returncode=rc, finished=now()); save()
    assert rc == 0 and not guard.session_members(child.pid)
    frozen()
    assert '=== BATCH done (316 jobs,' in (O / 'run.stdout').read_text()
    assert len(list((O / 'wins').glob('*.wins'))) == 316
    r.update(stage='COMPLETE_REQUIRES_PER_GAME_REVIEW', finished=now()); done = True; save()
    print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
