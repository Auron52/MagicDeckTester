"""Quick development check of final prepared-action storage; existing30games per arm, no new cohort."""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import signal, subprocess, time

p=argparse.ArgumentParser()
p.add_argument('--build-receipt',type=Path,required=True)
p.add_argument('--source',required=True)
p.add_argument('--worktree', type=Path)
p.add_argument('--single-current-arm', action='store_true', help='Replay only the current default arm against an archived earlier result')
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
P=Path('/workspaces/MagicDeckTester')
W=(a.worktree or P/'.claude/worktrees/triple-prepared-endpoint-20261217-codex').resolve()
assert W.is_relative_to(P/'.claude/worktrees')
R=P/'build/scratch/claude-orchard/current-recovery-20261216'
O=a.output
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
git=lambda *x:subprocess.check_output(['git',*x],cwd=W,text=True).strip()
b=json.loads(a.build_receipt.read_text())
assert b['stage']=='DEVELOPMENT_BUILD_COMPLETE_REQUIRES_TESTS' and b['returncode']==0
assert a.build_receipt.with_name('development-terminal-reviewed.json').is_file()
assert b['source']==a.source and len(a.source)==40
assert Path(b['worktree']).resolve()==W.resolve()
native=json.loads(a.build_receipt.with_name('native-terminal-reviewed.json').read_text())
assert native['source']==a.source and native['actual_processes_terminal']
review=json.loads(a.build_receipt.with_name('development-terminal-reviewed.json').read_text())
image=Path(review['images']['mtg']['path'])
assert sha(image)==b['binaries']['mtg']['sha256']
assert git('rev-parse','HEAD:src')==b['source'] and not git('status','--porcelain','--','src','test')
prior=R/'drawx-existing-smoke-coin-quality-47f5d05d7dcb'
original={j['name']:j for j in json.loads((prior/'manifest.json').read_text())['jobs']}
assert not O.exists(),'Preserve attempts; no automatic retry'
O.mkdir(parents=True)
launcher=O/'launcher-original.py'
launcher.write_bytes(Path(__file__).read_bytes());launcher.chmod(0o444)
pins={str(p):sha(p) for p in (launcher,a.build_receipt,a.build_receipt.with_name('development-terminal-reviewed.json'),
                             image,prior/'manifest.json',prior/'terminal-reviewed.json')}
jobs=[]
for key in ('mazesend','coinflip','coinflip2hg','hinata','cyclone','fivecolour','galadriel'):
    j=dict(original[key+'_smoke_d5_s1001']);j['games']=4;j['weight']=1
    for field in ('deck','profile'):
        old=Path(j[field]);path=W/'decks'/old.parent.name/old.name
        assert path.is_file();j[field]=str(path)
        for f in path.parent.iterdir():
            if f.is_file():pins[str(f)]=sha(f)
    jobs.append(j)
jobs.append(dict(name='triple_storage_d3_s7001',deck=str(W/'decks/Triple Triad/Triple Triad.cod'),
                 games=2,seed=7001,depth=3,budget_ms=10,ignore_play_profile=True,weight=1))
for f in (W/'decks/Triple Triad').iterdir():
    if f.is_file():pins[str(f)]=sha(f)
defaults=W/'src/ai/data/heuristic_defaults.env';pins[str(defaults)]=sha(defaults)
manifest=O/'manifest.json';manifest.write_text(json.dumps(dict(jobs=jobs),indent=2)+'\n');pins[str(manifest)]=sha(manifest)
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
pins[str(H)]=sha(H)
spec=importlib.util.spec_from_file_location('guard',H)
guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
r=dict(owner='/root',pid=os.getpid(),started=now(),source=b['source'],stage='WAIT_BIG',pins=pins,
       jobs=len(jobs),games_per_arm=sum(j['games'] for j in jobs),workers=1,
       machine_nproc=int(subprocess.check_output(['nproc'],text=True)),whole_cap_gib=2,
       concurrency_exception='Quick development cycle: single-worker paired census isolates work/cache counters. Same30 existinggames/arm previously measured<=1.2GiB. One2GiB small lane beside exact native witness, separateCPU1; not timing evidence.',
       new_cohort=False,single_current_arm=a.single_current_arm,adopted=False,arms={})
r['driver_starttime']=Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19]
def save():
    t=O/'receipt.tmp';t.write_text(json.dumps(r,indent=2)+'\n');t.replace(O/'receipt.json')
def frozen():
    assert all(sha(Path(p))==v for p,v in pins.items())
    assert git('rev-parse','HEAD:src')==b['source'] and not git('status','--porcelain','--','src','test')
def mem():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
child=None;start=None;done=False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
save()
with open(os.devnull) as lock:
    for value in (('1',) if a.single_current_arm else ('0','1')):
        frozen();m=mem();assert m['MemAvailable']>=6*1024**3 and m['SwapFree']>=10*1024**3
        out=O/('lever'+value);out.mkdir()
        env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
        env.update(MTG_PB_LAZY_PREPARED_ACTIONS=value,MTG_RSS_CAP_GB='2',MTG_HEURISTIC_DEFAULTS_FILE=str(defaults),
                   MTG_TURN_CENSUS=str(out/'turn-census.csv'),MTG_PLAN_POOL_STATS='1',MTG_SLOW_GAME_MS='1')
        command=['bash',str(P/'scripts/box_lane.sh'),'--slots','1','--cap-gb','2','--','taskset','--cpu-list',str(sorted(os.sched_getaffinity(0))[1]),str(image),'--batch',str(manifest),'--threads','1','--game-log-dir',str(out/'wins')]
        arm=dict(command=command,started=now(),peak_bytes=0,stage='RUNNING',lever=value)
        r['arms'][value]=arm;r['stage']='RUNNING_LEVER_'+value
        with (out/'run.stdout').open('w') as stdout,(out/'run.stderr').open('w') as stderr:
            child=subprocess.Popen(command,cwd=W,env=env,stdout=stdout,stderr=stderr,start_new_session=True)
            start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
            arm.update(child_pid=child.pid,child_starttime=start);save();print(json.dumps(arm),flush=True)
            while child.poll() is None:
                m=mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
                arm.update(observed=now(),bytes=used);arm['peak_bytes']=max(used,arm['peak_bytes']);save()
                if used>2*1024**3 or m['MemAvailable']<4*1024**3 or m['SwapFree']<10*1024**3:
                    arm['guard_fired']=now();save();raise RuntimeError('Own runtime-pair resource guard')
                time.sleep(.5)
            arm.update(returncode=child.wait(),finished=now(),stage='ACTUAL_TERMINAL_REQUIRES_REVIEW');save()
        assert arm['returncode']==0 and not guard.session_members(child.pid)
        assert '=== BATCH done (8 jobs,' in (out/'run.stdout').read_text()
        for j in jobs:
            assert len((out/'wins'/(j['name']+'.wins')).read_text().splitlines())==j['games']
        frozen()
    done=True;r.update(stage=('ACTUAL_SINGLE_CURRENT_TERMINAL_REQUIRES_REVIEW' if a.single_current_arm else 'ACTUAL_PAIRED_TERMINAL_REQUIRES_REVIEW'),finished=now());save()
    print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
