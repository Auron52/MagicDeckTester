"""Unchanged native baseline after both current-source memory witnesses are reviewed."""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

p = argparse.ArgumentParser()
p.add_argument('--build-receipt', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/triple-landsearch-lazy-20261216-codex'
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
O = a.output
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *x: subprocess.check_output(['git', *x], cwd=W, text=True).strip()
b = json.loads(a.build_receipt.read_text())
assert b['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and b['returncode'] == 0
assert b['source'] == '21d55dd8cf77e1c8c6aeeaee24f8f44a3c85b8d1'
assert git('rev-parse', 'HEAD:src') == b['source']
assert not git('status', '--porcelain', '--', 'src', 'test')
image = Path(b['binaries']['mtg-analyze']['path'])
assert sha(image) == b['binaries']['mtg-analyze']['sha256']
pins = {str(x): sha(x) for x in (Path(__file__), a.build_receipt,
        a.build_receipt.with_name('terminal-reviewed.json'), image)}
peaks = []
for index in (15, 48):
    d = R / f'lazy-native-{index}-21d55dd8cf77'
    receipt, review = d/'receipt.json', d/'terminal-reviewed.json'
    n, v = json.loads(receipt.read_text()), json.loads(review.read_text())
    assert n['source'] == b['source'] and n['returncode'] == 0
    assert n['stage'] == 'ACTUAL_NATIVE_GAME_TERMINAL_REQUIRES_REVIEW'
    assert v['case_completed'] and v['source'] == b['source']
    assert v['receipt_sha256'] == sha(receipt)
    assert n['peak_bytes'] < 10*1024**3
    peaks.append(n['peak_bytes'])
    pins.update({str(receipt): sha(receipt), str(review): sha(review)})
assert max(peaks) > 4*1024**3, 'Reassess worker count if both measured cases fit multiple workers'
assert not O.exists(), 'Preserve every attempt; no automatic retry'
O.mkdir(parents=True)
inputs = O/'inputs'; inputs.mkdir()
for source, name in ((W/'decks/Triple Triad/Triple Triad.cod', 'Triple Triad.cod'),
                     (W/'src/cards/data/cards.json', 'cards.json'),
                     (W/'src/ai/data/heuristic_defaults.env', 'heuristic_defaults.env')):
    shutil.copyfile(source, inputs/name)
    pins[str(inputs/name)] = sha(inputs/name)
H = P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
pins[str(H)] = sha(H)
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
env = {k:v for k,v in os.environ.items()
       if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
env.update(MTG_RSS_CAP_GB='12', MTG_HEURISTIC_DEFAULTS_FILE=str(inputs/'heuristic_defaults.env'))
command = ['taskset', '--cpu-list', str(min(os.sched_getaffinity(0))), str(image),
           str(inputs/'Triple Triad.cod'), '--cards-json', str(inputs/'cards.json'), '--seed', '2215001']
r = dict(owner='/root', pid=os.getpid(), started=now(), stage='WAIT_BIG', source=b['source'],
         command=command, pins=pins, workers=1, machine_nproc=int(subprocess.check_output(['nproc'],text=True)),
         whole_cap_gib=12, peak_bytes=0, adopted=False, worktree=str(W),
         recipe=dict(games=1000, depth=5, budget_ms=20, max_turns=8, seed=2215001,
                     keep='static_default', hand_score_gate='NO_GATE', exhaustive_mulligan=False),
         measured_native_peak_bytes=peaks,
         concurrency_exception='One worker: current exact native witnesses exceed4GiB, old native48 exceeded12GiB alone; retain headroom for larger/retained working sets. No recipe change.',
         allocator='Original; no LD_PRELOAD or MALLOC_CONF')
r['driver_starttime'] = Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19]
def save():
    t=O/'receipt.tmp'; t.write_text(json.dumps(r,indent=2)+'\n'); t.replace(O/'receipt.json')
def frozen():
    assert all(sha(Path(x)) == v for x,v in pins.items())
    assert git('rev-parse', 'HEAD:src') == b['source']
    assert not git('status', '--porcelain', '--', 'src', 'test')
def mem():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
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
    assert m['MemAvailable']>=16*1024**3 and m['SwapFree']>=10*1024**3 and shutil.disk_usage(P).free>=5*1024**3
    with (O/'run.stdout').open('w') as out,(O/'run.stderr').open('w') as err:
        child=subprocess.Popen(command,cwd=W,env=env,stdout=out,stderr=err,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_STANDARD_BASELINE',child_pid=child.pid,child_starttime=start);save()
        print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
        while child.poll() is None:
            m=mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable'])
            r['peak_bytes']=max(used,r['peak_bytes']);save()
            if used>12*1024**3 or m['MemAvailable']<4*1024**3 or m['SwapFree']<10*1024**3 or shutil.disk_usage(P).free<4*1024**3:
                r['guard_fired']=now();save();raise RuntimeError('Own baseline resource guard')
            time.sleep(.5)
        r.update(returncode=child.wait(),finished=now());save()
    assert r['returncode']==0 and not guard.session_members(child.pid)
    frozen()
    profile=inputs/'Triple Triad.profile.json'
    generated=json.loads(profile.read_text());result=json.loads((O/'run.stdout').read_text())
    stderr=(O/'run.stderr').read_text()
    assert result['seed']==2215001 and generated['hand_score_threshold']==-1e18
    assert generated['card_scores'] and generated['card_scores']==result['card_scores']
    assert 'Card scores (1000 games, depth=5)' in stderr and 'Card-score progress: 1000/1000 games' in stderr
    assert 'Profile written to ' in stderr and 'Warning: could not write' not in stderr
    shutil.copyfile(profile,O/profile.name);r['profile_sha256']=sha(profile)
    r.update(stage='ACTUAL_STANDARD_BASELINE_TERMINAL_REQUIRES_REVIEW',finished=now())
    done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
