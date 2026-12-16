"""Standard Triple viewer profile alongside the existing two-case recovery tail."""
import atexit, datetime, hashlib, importlib.util, json, os, shutil, signal
import subprocess, time
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/triple-orchard-delivery-20261216-codex'
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
B = R / 'plan-owned-build-4b93020531b5-native-orchard-combined/pgo'
O = P / 'logs/Triple_Triad_viewer/baseline-native-bank-lane-4b93020531b5'
assert not O.exists(), 'Preserve all attempts; no automatic retry'
assert os.environ.get('MTG_LANE_SLOTS') == '2', 'Launch through box_lane.sh --slots 2 --cap-gb 4'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *a: subprocess.check_output(['git', *a], cwd=W, text=True).strip()
b = json.loads((B / 'receipt.json').read_text())
assert b['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and b['returncode'] == 0
assert git('rev-parse', 'HEAD:src') == b['source'] and not git('status', '--porcelain', '--', 'src')
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
O.mkdir(parents=True); inputs = O / 'inputs'; inputs.mkdir()
pins = {str(p): sha(p) for p in (Path(__file__), H, B / 'receipt.json')}
for item in b['binaries'].values():
    p = Path(item['path']); assert p.resolve().is_relative_to(P / 'build') and sha(p) == item['sha256']; pins[str(p)] = sha(p)
for p, name in ((W/'src/cards/data/cards.json', 'cards.json'), (W/'src/ai/data/heuristic_defaults.env', 'heuristic_defaults.env'), (W/'decks/Triple Triad/Triple Triad.cod', 'Triple Triad.cod')):
    shutil.copyfile(p, inputs/name); pins[str(inputs/name)] = sha(inputs/name)
for p in (P/'build.lock', P/'run4.pid', P/'decks/Triple Triad/Triple Triad.cod'):
    pins[str(p)] = sha(p)
recovery = json.loads((R/'combined-recovery-4b93020531b5/receipt.json').read_text())
sid, start = recovery['child_pid'], recovery['child_starttime']
env = {k:v for k,v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
env.update(MTG_RSS_CAP_GB='8', MTG_HEURISTIC_DEFAULTS_FILE=str(inputs/'heuristic_defaults.env'))
cpus = sorted(os.sched_getaffinity(0))[:2]; assert len(cpus) == 2
cmd = ['taskset', '--cpu-list', ','.join(map(str,cpus)), b['binaries']['mtg-analyze']['path'], str(inputs/'Triple Triad.cod'), '--cards-json', str(inputs/'cards.json'), '--seed', '2215001']
r = dict(owner='/root', backup='/root/resume_continuity_backup', pid=os.getpid(), started=now(), source=b['source'], test=git('rev-parse','HEAD:test'), stage='PREPARED', command=cmd, pins=pins, workers=2, machine_nproc=int(subprocess.check_output(['nproc'],text=True)), whole_cap_gib=8, combined_cap_gib=12, peak_bytes=0, peak_combined_bytes=0, recovery_sid=sid, recovery_starttime=start, recipe=dict(games=1000,depth=5,budget_ms=20,max_turns=8,seed=2215001,keep='static_default',hand_score_gate='NO_GATE',exhaustive_mulligan=False), concurrency_exception='Existing recovery is at two Hinata d8/b0 tail cases, measured 2GiB. Two-slot small lane preserves progress without another full-core job; own8GiB/combined12GiB and host floors protect both.', adopted=False)
def save():
    t=O/'receipt.tmp'; t.write_text(json.dumps(r,indent=2)+'\n'); t.replace(O/'receipt.json')
def frozen():
    assert all(sha(Path(p)) == v for p,v in pins.items())
def mem():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
child=None; child_start=None; done=False
def cleanup():
    if not done:
        if child is not None and child_start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,child_start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
frozen(); assert mem()['MemAvailable'] >= 12*1024**3; save()
with (O/'run.stdout').open('w') as out, (O/'run.stderr').open('w') as err:
    child=subprocess.Popen(cmd,cwd=W,env=env,stdout=out,stderr=err,start_new_session=True)
    child_start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
    r.update(stage='RUNNING_BASELINE',child_pid=child.pid,child_starttime=child_start);save();print(json.dumps(r),flush=True)
    while child.poll() is None:
        members=guard.session_members(sid)
        assert all(m['pid'] != sid or m['starttime'] == start for m in members), 'Recovery PID reuse'
        used=sum(m['rss_bytes']+m['swap_bytes'] for m in guard.session_members(child.pid))
        combined=used+sum(m['rss_bytes']+m['swap_bytes'] for m in members)
        m=mem();r.update(observed=now(),bytes=used,combined_bytes=combined,host_available_bytes=m['MemAvailable'])
        r['peak_bytes']=max(r['peak_bytes'],used);r['peak_combined_bytes']=max(r['peak_combined_bytes'],combined);save()
        if used>8*1024**3 or combined>12*1024**3 or m['MemAvailable']<4*1024**3 or m['SwapFree']<10*1024**3 or shutil.disk_usage(P).free<4*1024**3:
            r['guard_fired']=now();save();raise RuntimeError('Own baseline session resource stop; preserve recovery')
        time.sleep(1)
    r.update(returncode=child.wait(),finished=now());save()
assert r['returncode']==0 and not guard.session_members(child.pid)
frozen()
profile=inputs/'Triple Triad.profile.json'; generated=json.loads(profile.read_text()); result=json.loads((O/'run.stdout').read_text()); stderr=(O/'run.stderr').read_text()
assert result['seed']==2215001 and generated['hand_score_threshold']==-1e18
assert generated['card_scores'] and generated['card_scores']==result['card_scores']
assert 'Card scores (1000 games, depth=5)' in stderr and 'Card-score progress: 1000/1000 games' in stderr
assert 'Profile written to ' in stderr and 'Warning: could not write' not in stderr
shutil.copyfile(profile,O/profile.name);r.update(profile_sha256=sha(profile),stage='COMPLETE_REQUIRES_RESULT_REVIEW',finished=now());done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
