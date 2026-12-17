"""Bounded completed-endpoint native96 check, optimized development image; never a profile."""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

p = argparse.ArgumentParser()
p.add_argument('--index', type=int, choices=(96,), required=True)
p.add_argument('--source', required=True)
p.add_argument('--field-census-only', action='store_true', help='Stop after the first actual T5 field histogram; no game/profile completion claim')
p.add_argument('--collector-stack-only', action='store_true', help='Capture the actual caller when the real collector exceeds1GB; no game/profile claim')
p.add_argument('--build-receipt', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
assert not (a.field_census_only and a.collector_stack_only)
P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/triple-prepared-endpoint-20261217-codex'
O = a.output
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *x: subprocess.check_output(['git', *x], cwd=W, text=True).strip()
b = json.loads(a.build_receipt.read_text())
assert b['stage'] == 'DEVELOPMENT_BUILD_COMPLETE_REQUIRES_TESTS' and b['returncode'] == 0
assert a.build_receipt.with_name('development-terminal-reviewed.json').is_file()
assert a.build_receipt.with_name('native-terminal-reviewed.json').is_file()
assert b['source'] == a.source and len(a.source) == 40
assert git('rev-parse', 'HEAD:src') == b['source']
assert not git('status', '--porcelain', '--', 'src', 'test')
review = json.loads(a.build_receipt.with_name('development-terminal-reviewed.json').read_text())
image = Path(review['images']['mtg-analyze']['path'])
assert sha(image) == b['binaries']['mtg-analyze']['sha256']
assert not O.exists(), 'Preserve every attempt; no automatic retry'
O.mkdir(parents=True)
inputs = O / 'inputs'; inputs.mkdir()
for source, name in ((W/'decks/Triple Triad/Triple Triad.cod', 'Triple Triad.cod'),
                     (W/'src/cards/data/cards.json', 'cards.json'),
                     (W/'src/ai/data/heuristic_defaults.env', 'heuristic_defaults.env')):
    shutil.copyfile(source, inputs/name)
script = O / 'native-stop.gdb'
script.write_text('''set pagination off
set confirm off
set debuginfod enabled off
set breakpoint pending off
break GameEngine::RunGame(GameState&, int)
run
disable 1
printf "MDT_NATIVE_GAME_START\\n"
finish
printf "MDT_NATIVE_GAME_COMPLETE win_turn=%d\\n", (int)$eax
bt 3
quit
''')
if a.collector_stack_only:
    script.write_text('''set pagination off
set confirm off
set debuginfod enabled off
set breakpoint pending off
break GameEngine::RunGame(GameState&, int)
run
disable 1
printf "MDT_NATIVE_GAME_START\\n"
break *'PbLazyAppend(std::vector<TurnSolver::Plan, std::allocator<TurnSolver::Plan> >&, PbLazyLayout&, std::vector<TurnSolver::Plan, std::allocator<TurnSolver::Plan> >&&, PbLazyLayout&&)'
condition 2 (*(unsigned long*)($rdi+8) - *(unsigned long*)$rdi) > 1000000000
continue
printf "MDT_ACTUAL_COLLECTOR_STACK real_bytes=%lu\\n", (*(unsigned long*)($rdi+8) - *(unsigned long*)$rdi)
bt 20
quit
''')
H = P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
launcher_archive=O/'launcher-original.py'
shutil.copyfile(Path(__file__),launcher_archive)
launcher_archive.chmod(0o444)
pins = {str(p): sha(p) for p in (launcher_archive, a.build_receipt,
        a.build_receipt.with_name('development-terminal-reviewed.json'),
        a.build_receipt.with_name('native-terminal-reviewed.json'), image, H, script, *inputs.iterdir())}
env = {k:v for k,v in os.environ.items()
       if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
env.update(MTG_RSS_CAP_GB='12', MTG_HEURISTIC_DEFAULTS_FILE=str(inputs/'heuristic_defaults.env'),
           MTG_PLAN_POOL_STATS='1', MTG_PREP_CENSUS='4', MTG_AXES_MEM_TRACE='1',
           MTG_TURN_CENSUS=str(O/'turn-census.csv'))
cpu = min(os.sched_getaffinity(0))
command = ['taskset', '--cpu-list', str(cpu), 'gdb', '--batch', '-nx', '-x', str(script),
           '--args', str(image), str(inputs/'Triple Triad.cod'),
           '--cards-json', str(inputs/'cards.json'), '--seed', str(2215001+a.index)]
r = dict(owner='/root', pid=os.getpid(), started=now(), stage='WAIT_BIG', source=b['source'],
         command=command, pins=pins, workers=1, machine_nproc=int(subprocess.check_output(['nproc'],text=True)),
         whole_cap_gib=12, peak_bytes=0, original_index=a.index, native_index=0,
         native_seed=5215001+a.index, profile_adoptable=False, adopted=False,
         allocator='Original; no LD_PRELOAD or MALLOC_CONF',
         concurrency_exception='Single native96 working set diagnoses the actual reproduced resource failure;20minute wall bound, no new baseline.',
         mapping='Unmodified analyzer1000/d5/b20/max8/staticDefault/NO_GATE. Seed shifted by original index; SetupGame gi affects only inactive legacy land mode. No ordinary batch spawns. GDB finish ends after its first actual RunGame; no profile produced.',
         environment={k:v for k,v in env.items() if k.startswith('MTG_')})
r['wall_cap_seconds']=1200
r['field_census_only']=a.field_census_only
r['collector_stack_only']=a.collector_stack_only
field_observed=False
r['driver_starttime']=Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19]
def save():
    t=O/'receipt.tmp'; t.write_text(json.dumps(r,indent=2)+'\n'); t.replace(O/'receipt.json')
def mem():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
def frozen():
    assert all(sha(Path(p)) == v for p,v in pins.items())
    assert git('rev-parse', 'HEAD:src') == b['source']
    assert not git('status', '--porcelain', '--', 'src', 'test')
child=None; start=None; done=False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
frozen();save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    frozen();m=mem()
    assert m['MemAvailable']>=16*1024**3 and m['SwapFree']>=10*1024**3
    with (O/'run.stdout').open('w') as out,(O/'run.stderr').open('w') as err:
        child=subprocess.Popen(command,cwd=W,env=env,stdout=out,stderr=err,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_EXACT_NATIVE_GAME',child_pid=child.pid,child_starttime=start);save()
        print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
        deadline=time.monotonic()+r['wall_cap_seconds']
        while child.poll() is None:
            if a.field_census_only and '[prep-census] FIELD_DIFF T5 ' in (O/'run.stderr').read_text():
                field_observed=True
                r['field_census_observed']=now()
                r['diagnostic_completion_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
                save()
                break
            m=mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable'])
            r['peak_bytes']=max(used,r['peak_bytes']);save()
            if time.monotonic()>deadline:
                r['wall_guard_fired']=now();save();raise RuntimeError('Bounded diagnostic wall limit')
            if used>12*1024**3 or m['MemAvailable']<4*1024**3 or m['SwapFree']<10*1024**3 or shutil.disk_usage(P).free<4*1024**3:
                r['guard_fired']=now();save();raise RuntimeError('Own diagnostic resource guard')
            time.sleep(.25)
        r.update(returncode=child.wait(),finished=now());save()
    # The debugger can exit before its killed inferior has been reaped.
    cleanup_deadline=time.monotonic()+5
    while guard.session_members(child.pid) and time.monotonic()<cleanup_deadline:
        time.sleep(.05)
    assert not guard.session_members(child.pid)
    frozen()
    stdout=(O/'run.stdout').read_text();stderr=(O/'run.stderr').read_text()
    if a.collector_stack_only:
        assert r['returncode']==0 and stdout.count('MDT_ACTUAL_COLLECTOR_STACK')==1
        assert stdout.count('MDT_NATIVE_GAME_START')==1 and 'MDT_NATIVE_GAME_COMPLETE' not in stdout
        assert 'PbLazyAppend' in stdout and 'MainPreparationPlans' in stdout and 'received signal' not in stdout
        r.update(game_completed=False,diagnostic_complete=True)
    elif a.field_census_only:
        assert field_observed and '[prep-census] FIELD_DIFF T5 ' in stderr
        assert stdout.count('MDT_NATIVE_GAME_START')==1 and 'MDT_NATIVE_GAME_COMPLETE' not in stdout
        r.update(game_completed=False,diagnostic_complete=True)
    else:
        assert r['returncode']==0
        assert stdout.count('MDT_NATIVE_GAME_START')==1 and stdout.count('MDT_NATIVE_GAME_COMPLETE')==1
        assert 'AnalyzerEngine::RunForRecords' in stdout and 'received signal' not in stdout
    assert 'Card scores (1000 games, depth=5)' in stderr
    assert not list(inputs.glob('*.profile.json'))
    r.update(stage='ACTUAL_COLLECTOR_STACK_TERMINAL_REQUIRES_REVIEW' if a.collector_stack_only else 'ACTUAL_FIELD_CENSUS_TERMINAL_REQUIRES_REVIEW' if a.field_census_only else 'ACTUAL_NATIVE_GAME_TERMINAL_REQUIRES_REVIEW',finished=now())
    done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
