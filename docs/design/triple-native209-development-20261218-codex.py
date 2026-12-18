"""Bounded native209 verification of a reviewed optimized development repair."""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--build-receipt', type=Path, required=True)
a = p.parse_args()
P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/triple-tutor-target-hash-20261218-codex'
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
B = a.build_receipt.resolve().parent
F = R / 'triple-standard-baseline-de473bf8db2d-20261217'
O = a.output.resolve()
GIB = 1024**3
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
sha = lambda x: hashlib.sha256(x.read_bytes()).hexdigest()
git = lambda *x: subprocess.check_output(['git', *x], cwd=W, text=True).strip()
b = json.loads(a.build_receipt.read_text())
v = json.loads((B / 'development-terminal-reviewed.json').read_text())
n = json.loads((B / 'native-terminal-reviewed.json').read_text())
f = json.loads((F / 'failure-terminal-reviewed.json').read_text())
assert b['stage'] == 'DEVELOPMENT_BUILD_COMPLETE_REQUIRES_TESTS' and b['returncode'] == 0
assert b['source'] == 'd05ac5bf783880f69528e03d82c0adf730762999'
assert v['actual_processes_terminal'] and n['actual_processes_terminal']
assert v['receipt_sha256'] == sha(a.build_receipt)
assert v['source'] == n['source'] == b['source']
b['trees'] = {k: git('rev-parse', 'HEAD:' + k) for k in ('src','test','scripts','CMakeLists.txt')}
assert b['trees']['src'] == b['source'] and b['trees']['test'] == b['test']
assert f['result'] == 'ACTUAL_BASELINE_RESOURCE_GUARD_FAILURE_REVIEWED'
assert f['in_flight_game_index'] == 209 and f['actual_processes_terminal']
assert f['receipt_sha256'] == sha(F / 'receipt.json')
image = Path(v['images']['mtg-analyze']['path'])
assert sha(image) == b['binaries']['mtg-analyze']['sha256']
assert not O.exists(), 'Preserve every attempt; no automatic retry'
O.mkdir(parents=True)
inputs = O / 'inputs'
inputs.mkdir()
for name in ('Triple Triad.cod', 'cards.json', 'heuristic_defaults.env'):
    shutil.copyfile(F / 'inputs' / name, inputs / name)
script = O / 'native-stop.gdb'
script.write_text('''set pagination off
set confirm off
set debuginfod enabled off
set breakpoint pending off
break GameEngine::RunGame(GameState&, int)
run
disable 1
printf "MDT_NATIVE_GAME_START\\n"
break *'PbLazyAppend(std::vector<TurnSolver::Plan, std::allocator<TurnSolver::Plan> >&, PbLazyLayout&, std::vector<TurnSolver::Plan, std::allocator<TurnSolver::Plan> >&&, PbLazyLayout&&)'
condition 2 *(unsigned long*)($rsi+272) > 800000
commands 2
silent
printf "MDT_INITIAL_STORAGE real=%lu fans=%lu protos=%lu actions=%lu lazy=%lu tail_real=%lu tail_fans=%lu tail_actions=%lu tail_lazy=%lu\\n", (*(unsigned long*)($rdi+8)-*(unsigned long*)$rdi)/880, (*(unsigned long*)($rsi+64)-*(unsigned long*)($rsi+56))/4, (*(unsigned long*)($rsi+136)-*(unsigned long*)($rsi+128))/880, (*(unsigned long*)($rsi+256)-*(unsigned long*)($rsi+248))/680, *(unsigned long*)($rsi+272), (*(unsigned long*)($rdx+8)-*(unsigned long*)$rdx)/880, (*(unsigned long*)($rcx+64)-*(unsigned long*)($rcx+56))/4, (*(unsigned long*)($rcx+256)-*(unsigned long*)($rcx+248))/680, *(unsigned long*)($rcx+272)
disable 2
continue
end
finish
printf "MDT_NATIVE_GAME_COMPLETE win_turn=%d\\n", (int)$eax
bt 3
quit
''')
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
archive = O / 'launcher-original.py'
archive.write_bytes(Path(__file__).read_bytes())
archive.chmod(0o444)
paths = [Path(__file__).resolve(), archive, H, image, script,
         a.build_receipt, B / 'development-terminal-reviewed.json', B / 'native-terminal-reviewed.json',
         F / 'receipt.json', F / 'failure-terminal-reviewed.json', *inputs.iterdir()]
pins = {str(x): sha(x) for x in paths}
env = {k: v for k, v in os.environ.items()
       if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
env.update(MTG_RSS_CAP_GB='14', MTG_HEURISTIC_DEFAULTS_FILE=str(inputs / 'heuristic_defaults.env'),
           MTG_PLAN_POOL_STATS='1', MTG_PREP_CENSUS='3', MTG_AXES_MEM_TRACE='1',
           MTG_TURN_CENSUS=str(O / 'turn-census.csv'))
command = ['taskset', '--cpu-list', str(min(os.sched_getaffinity(0))),
           'gdb', '--batch', '-nx', '-x', str(script), '--args', str(image),
           str(inputs / 'Triple Triad.cod'), '--cards-json', str(inputs / 'cards.json'),
           '--seed', '2215210']
r = dict(owner='/root', pid=os.getpid(), started=now(), stage='WAIT_BIG',
         worktree=str(W), source=b['source'], trees=b['trees'], command=command, pins=pins,
         original_index=209, native_index=0, native_seed=5215210,
         workers=1, machine_nproc=int(subprocess.check_output(['nproc'], text=True)),
         whole_cap_gib=14, wall_cap_seconds=1200, peak_bytes=0,
         profile_adoptable=False, adopted=False,
         allocator='Original; no LD_PRELOAD or MALLOC_CONF',
         mapping='Unmodified analyzer1000/d5/b20/max8/staticDefault/NO_GATE. Analyzer seed2215210+SCORING_OFFSET3000000=5215210 equals original2215001+3000000+209. SetupGame index affects only inactive legacy lands; analyzer does not add GoldFishRunner wrapper spawns. GDB finish stops after its first native RunGame. No profile.',
         concurrency_exception='Same failed native209, optimized development repair,20minute/14GiB bound; one actual regression witness, no new cohort/fullbaseline.',
         environment={k: v for k, v in env.items() if k.startswith('MTG_')})
r['driver_starttime'] = Path(f'/proc/{os.getpid()}/stat').read_text().rsplit(')', 1)[1].split()[19]

def save():
    temp = O / 'receipt.tmp'
    temp.write_text(json.dumps(r, indent=2) + '\n')
    temp.replace(O / 'receipt.json')

def frozen():
    assert all(sha(Path(x)) == h for x, h in pins.items())
    assert {k: git('rev-parse', 'HEAD:' + k) for k in b['trees']} == b['trees']
    assert not git('status', '--porcelain', '--', *b['trees'])

def mem():
    return {k.rstrip(':'): int(v) * 1024 for k, v, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}

child = None
start = None
done = False

def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled'] = guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW', failed=now())
        save()

atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: exit(128 + s))
frozen()
save()
with (P / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    frozen()
    m = mem()
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB
    assert shutil.disk_usage(P).free >= 5 * GIB
    with (O / 'run.stdout').open('w') as out, (O / 'run.stderr').open('w') as err:
        child = subprocess.Popen(command, cwd=W, env=env, stdout=out, stderr=err, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().rsplit(')', 1)[1].split()[19]
        r.update(stage='RUNNING_EXACT_NATIVE_GAME', child_pid=child.pid, child_starttime=start)
        save()
        print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
        deadline = time.monotonic() + r['wall_cap_seconds']
        while child.poll() is None:
            m = mem()
            members = guard.session_members(child.pid)
            used = sum(x['rss_bytes'] + x['swap_bytes'] for x in members)
            r.update(observed=now(), bytes=used, host_available_bytes=m['MemAvailable'])
            if used > r['peak_bytes']:
                r.update(peak_bytes=used, peak_members=members)
            save()
            if time.monotonic() > deadline:
                r['wall_guard_fired'] = now()
                save()
                raise RuntimeError('Bounded native209 wall limit')
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(P).free < 4 * GIB:
                r['guard_fired'] = now()
                save()
                raise RuntimeError('Own native209 resource guard')
            time.sleep(.25)
        r.update(returncode=child.wait(), finished=now())
        save()
    cleanup_deadline = time.monotonic() + 5
    while guard.session_members(child.pid) and time.monotonic() < cleanup_deadline:
        time.sleep(.05)
    assert not guard.session_members(child.pid)
    frozen()
    stdout = (O / 'run.stdout').read_text()
    stderr = (O / 'run.stderr').read_text()
    assert r['returncode'] == 0
    assert stdout.count('MDT_NATIVE_GAME_START') == stdout.count('MDT_NATIVE_GAME_COMPLETE') == 1
    assert 'AnalyzerEngine::RunForRecords' in stdout and 'received signal' not in stdout
    assert 'Card scores (1000 games, depth=5)' in stderr
    assert not list(inputs.glob('*.profile.json'))
    r.update(stage='ACTUAL_NATIVE_GAME_TERMINAL_REQUIRES_REVIEW', game_completed=True, finished=now())
    done = True
    save()
    print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
