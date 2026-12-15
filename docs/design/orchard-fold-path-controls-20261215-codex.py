"""Prepared short R4 diagnostic: four physical games, old/OFF/ON parity, one small slot."""
import atexit, datetime, hashlib, importlib.util, json, os, re, shutil, signal, subprocess, sys, time
from pathlib import Path

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/orchard-recover-claude'
OUT = PRIMARY / 'logs/Orchard_fold_path/r4-native-controls-20261215'
BUILD = PRIMARY / 'logs/Orchard_fold_path/r4-native-release-build-r2-20261215'
OLD = PRIMARY / 'build/scratch/claude-orchard/mtg-codex23-pgo'
INPUT = PRIMARY / 'build/scratch/claude-orchard/codex26-census-r2'
HELPER = PRIMARY / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
GIB = 1024**3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *a: subprocess.check_output(['git', *a], cwd=ROOT, text=True).strip()
TREES = {'src': 'bd4f32512d0eb1e928a573a2754aae17ff0e1f7e',
         'test': 'aa3bbe323cbdf11fca02f4348d5b994c1a3f7c6c',
         'scripts': '6d493934546fa23fb797f7ca455aa5498e07c348'}
assert '--launch' in sys.argv and os.environ.get('MTG_LANE_SLOTS') == '1'
assert not OUT.exists(), 'Immutable attempt; inspect a failure before recovery'
build = json.loads((BUILD / 'receipt.json').read_text())
assert build['stage'] == 'COMPLETE_SHORT_DIAGNOSTIC_RELEASE_BUILD'
NEW = BUILD / 'mtg'
assert sha(NEW) == build['binary_sha256']
assert sha(OLD) == '5d7b6af5bbdb21a4fa785d49c9906081b9aca2cab2d56cab381420e72c7e9eb7'
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('orchard_control_guard', HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)

selected = {}
paths = [Path(__file__), HELPER, OLD, NEW, BUILD / 'receipt.json', ROOT / 'src/cards/data/cards.json']
for deck in ('hinata', 'stuffy'):
    path = INPUT / f'{deck}-base/manifest.json'
    paths.append(path)
    jobs = json.loads(path.read_text())['jobs']
    selected[deck] = [next(j for j in jobs if j.get('opponent_heads', 1) == heads
                         and j.get('depth', 5) == 5) for heads in (2, 1)]
    for job in selected[deck]:
        paths.extend(p for p in (ROOT / job['deck']).parent.iterdir() if p.is_file())
pins = {str(p): sha(p) for p in paths}

def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'scripts', 'test')
    assert all(sha(Path(p)) == h for p, h in pins.items())

def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}

frozen()
m = mem(); assert m['MemAvailable'] >= 12 * GIB and m['SwapFree'] >= 10 * GIB
OUT.mkdir(parents=True)
r = {'owner': '/root', 'pid': os.getpid(), 'started': now(), 'stage': 'PREPARED',
     'trees': TREES, 'pins': pins, 'completed': [], 'peak_committed_bytes': 0,
     'scope': 'Four distinct games across solo/2HG, each old PGO / R4 Release OFF / R4 Release ON; diagnostic only',
     'exception': 'Short development controls, one small-lane worker; compare deterministic work, never compiler wall time',
     'adoption_or_quality_gate': False}

def save():
    p = OUT / 'receipt.json.tmp'; p.write_text(json.dumps(r, indent=2) + '\n'); p.replace(OUT / 'receipt.json')

child, start, done = None, None, False

def cleanup():
    if not done:
        if child is not None and start is not None: guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now()); save()

atexit.register(cleanup); signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
base_env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
            and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
base_env.update(MTG_RSS_CAP_GB='4', MTG_DUMP_UNITS='1')
save(); print(json.dumps({'READY': True, 'pid': os.getpid()}), flush=True)
for deck, jobs in selected.items():
    for arm, binary, enabled in (('old-off', OLD, False), ('r4-off', NEW, False), ('r4-on', NEW, True)):
        frozen(); work = OUT / f'{deck}-{arm}'; work.mkdir()
        manifest = work / 'manifest.json'; manifest.write_text(json.dumps({'jobs': jobs}, indent=2) + '\n')
        env = dict(base_env)
        if enabled:
            env.update(MTG_BF_CENSUS='1', MTG_ROLLOUT_STATS='1', MTG_ORCHARD_TAP_SAME_STATE_CENSUS='1',
                       MTG_ORCHARD_ROUTE_DEDUP_VERIFY='1')
        command = [str(binary), '--batch', str(manifest), '--threads', '1', '--game-log-dir', str(work / 'wins')]
        with (work / 'out.txt').open('w') as out, (work / 'err.txt').open('w') as err:
            child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=out, stderr=err, start_new_session=True)
            start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
            r.update(stage='RUNNING_SHORT_DIAGNOSTIC_CONTROLS', deck=deck, arm=arm, child_pid=child.pid,
                     child_starttime=start, command=command, child_environment={k: v for k, v in env.items() if k.startswith('MTG_')}); save()
            print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'deck': deck, 'arm': arm}), flush=True)
            while child.poll() is None:
                members, m = guard.session_members(child.pid), mem()
                used = sum(p['rss_bytes'] + p['swap_bytes'] for p in members)
                r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'])
                r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
                if used > 4 * GIB or m['MemAvailable'] < 8 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(PRIMARY).free < 4 * GIB:
                    r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now()); save()
                    guard.signal_owned_session(child.pid, start, signal.SIGKILL); child.wait()
                    raise RuntimeError('Own diagnostic session stopped to preserve resources; inspect before recovery')
                time.sleep(.25)
            rc = child.wait()
        assert not guard.session_members(child.pid)
        r.update(last_returncode=rc); save(); assert rc == 0
        output = (work / 'out.txt').read_text()
        assert '=== BATCH done (2 jobs, 2 games) ===' in output
        for job in jobs:
            wins = (work / 'wins' / (job['name'] + '.wins')).read_text().splitlines()
            units = (work / 'wins' / (job['name'] + '.units')).read_text().splitlines()
            assert len(wins) == len(units) == 1
            assert int(wins[0].split()[0]) == int(units[0].split()[0]) == job['game_index']
        stderr = (work / 'err.txt').read_text()
        counters = re.findall(r'^\[orchard-fold-path\] (\w+)=(\d+)$', stderr, re.M)
        assert len(counters) == (47 if enabled else 0)
        (work / 'counters.json').write_text(json.dumps({k: int(v) for k, v in counters}, indent=2) + '\n')
        r['completed'].append({'deck': deck, 'arm': arm, 'games': 2, 'counters': dict(counters)})
        save(); child = None; start = None
    for job in jobs:
        for suffix in ('.wins', '.units'):
            expected = (OUT / f'{deck}-old-off/wins' / (job['name'] + suffix)).read_bytes()
            for arm in ('r4-off', 'r4-on'):
                assert (OUT / f'{deck}-{arm}/wins' / (job['name'] + suffix)).read_bytes() == expected, (deck, arm, job, suffix)
frozen()
r.update(stage='COMPLETE_SHORT_CONTROLS_REQUIRES_COUNTER_INTERPRETATION', finished=now(), physical_games=12,
         distinct_games=4, turns_digests_and_work_byte_exact=True, production_gate_pass=False)
done = True; save(); print(json.dumps({k: v for k, v in r.items() if k not in ('pins', 'completed')}), flush=True)
