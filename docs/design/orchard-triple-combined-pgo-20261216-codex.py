"""Build one official PGO of the combined candidate after its fresh native pass."""
import argparse, atexit, contextlib, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

p=argparse.ArgumentParser()
p.add_argument('--build-receipt',type=Path,required=True)
p.add_argument('--deck',action='append')
p.add_argument('--games',type=int,default=48)
p.add_argument('--training-workers',type=int)
p.add_argument('--training-reason',default='')
p.add_argument('--owner',default='/root')
p.add_argument('--backup',default='/root/resume_continuity_backup')
p.add_argument('--lane',type=int,choices=(1,2))
p.add_argument('--lane-cap-gb',type=int,choices=(4,6),default=4)
a=p.parse_args()
P=Path('/workspaces/MagicDeckTester')
build=json.loads(a.build_receipt.read_text())
W=Path(build['worktree'])
assert W.resolve().is_relative_to(P/'.claude/worktrees') and (W/'CLAUDE.md').is_file()
machine_workers=int(subprocess.check_output(['nproc'],text=True))
training_workers=a.training_workers or machine_workers
assert a.games>0 and 0<training_workers<=machine_workers
assert training_workers==machine_workers or a.training_reason, 'Record the measured concurrency exception'
assert not a.lane or training_workers <= a.lane
whole_cap_gib=a.lane*a.lane_cap_gb if a.lane else 12
assert build['stage']=='DEVELOPMENT_BUILD_COMPLETE_REQUIRES_TESTS' and build['returncode']==0
native=json.loads(a.build_receipt.with_name('native.json').read_text())
assert native['returncode']==0 and native['source']==build['source'] and native['test']==build['test']
O=a.build_receipt.parent/'pgo'
assert not O.exists(), 'Preserve prior attempts; no automatic retry'
O.mkdir()
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
git=lambda *x:subprocess.check_output(['git',*x],cwd=W,text=True).strip()
trees={k:git('rev-parse','HEAD:'+k) for k in ('src','test','scripts','CMakeLists.txt')}
assert trees['src']==build['source'] and trees['test']==build['test']
decks=a.deck or ['decks/Coin Flip','decks/Hinata','decks/Stuffy Doll','decks/Creature Giving']
assert all((W/d).is_dir() for d in decks)
paths=[Path(__file__),a.build_receipt,a.build_receipt.with_name('native.json'),W/'build.sh',W/'scripts/build_pgo.sh',W/'scripts/pgo_train_manifest.py']
for d in decks: paths.extend(x for x in (W/d).iterdir() if x.is_file())
pins={str(x):sha(x) for x in paths}
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('guard',H)
guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
GIB=1024**3
def frozen():
    assert {k:git('rev-parse','HEAD:'+k) for k in trees}==trees
    assert not git('status','--porcelain','--',*trees)
    assert all(sha(Path(x))==v for x,v in pins.items())
def mem():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
r=dict(owner=a.owner,backup=a.backup,pid=os.getpid(),started=now(),worktree=str(W),
       source=trees['src'],trees=trees,pins=pins,stage='WAIT_BIG',peak_bytes=0,adopted=False,
       trained_decks=decks,training_games_per_deck=a.games,machine_nproc=machine_workers,
       training='Official named-deck compiler training in one pooled queue; not quality evidence. Untrained code optimized normally with partial-training.',
       whole_cap_gib=whole_cap_gib,lane_slots=a.lane,compiler_workers=a.lane or 2,training_concurrency_exception=a.training_reason,
       compiler_exception='Measured compiler peaks require bounded parallelism.')
def save():
    t=O/'receipt.tmp';t.write_text(json.dumps(r,indent=2)+'\n');t.replace(O/'receipt.json')
child=None;start=None;done=False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
frozen();save()
with (contextlib.nullcontext() if a.lane else (P/'build/scratch/claude_box.lock').open('a')) as lock:
    if lock is not None: fcntl.flock(lock,fcntl.LOCK_EX)
    frozen();m=mem()
    assert m['MemAvailable']>=(whole_cap_gib+2 if a.lane else 16)*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(P).free>=6*GIB
    workers=training_workers
    env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
    env.update(MTG_RSS_CAP_GB=str(whole_cap_gib),MTG_BUILD_JOBS=str(a.lane or 2),PGO_COMPILE_JOBS=str(a.lane or 2),PGO_THREADS=str(workers),PGO_GAMES=str(a.games))
    command=['bash','build.sh','pgo',*decks]
    if a.lane:
        command=['bash',str(P/'scripts/box_lane.sh'),'--slots',str(a.lane),'--cap-gb',str(a.lane_cap_gb),'--']+command
    with (O/'build.log').open('w') as log:
        child=subprocess.Popen(command,cwd=W,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_OFFICIAL_PGO',command=command,workers=workers,child_pid=child.pid,child_starttime=start);save();print(json.dumps(r),flush=True)
        while child.poll() is None:
            m=mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable']);r['peak_bytes']=max(used,r['peak_bytes']);save()
            if used>whole_cap_gib*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
                r['guard_fired']=now();save();raise RuntimeError('Own-session resource stop; review required')
            time.sleep(1)
        rc=child.wait()
    r.update(returncode=rc,finished=now());save()
    assert rc==0 and not guard.session_members(child.pid)
    frozen()
    assert (W/'build/PGO/SRC_TREE').read_text().strip()==trees['src']
    assert (W/'build/PGO/TRAINED_ON').read_text().splitlines()==decks
    r['binaries']={}
    for name in ('mtg','mtg-analyze'):
        image=W/'build/PGO'/name;dest=O/name
        shutil.copy2(image,dest);dest.chmod(0o555)
        assert sha(image)==sha(dest)
        r['binaries'][name]=dict(path=str(dest),sha256=sha(dest))
    for name in ('train.log','train.err','train.manifest.json','TRAIN_SRC_TREE','TRAIN_ARGS'):
        shutil.copyfile(W/'build/pgo-work'/name,O/name)
    r.update(stage='COMPLETE_CURRENT_SOURCE_PGO',finished=now());done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
