"""Explicit canonical scout/generation, guarded and alone; review each predecessor."""
import argparse, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('phase',choices=('scout','generate'))
p.add_argument('--review',type=Path,required=True)
a=p.parse_args()
P=Path('/workspaces/MagicDeckTester')
W=P/'.claude/worktrees/donate-k18-20261216-codex'
R=P/'build/scratch/claude-orchard/current-recovery-20261216'
O=R/('donate-k18-'+a.phase+'-20261217')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
git=lambda *x:subprocess.check_output(['git',*x],cwd=W,text=True).strip()
profile=W/'decks/Donate/Donate.profile.json'
prior=json.loads(a.review.read_text())
assert prior['review_passed'] and prior['proceed_to']==a.phase
assert prior['profile_sha256']==sha(profile)
assert all(sha(Path(path))==value for path,value in prior['bindings'].items())
vp=json.loads(profile.read_text())['value_play']
assert vp['expected_buckets'] in (17,18) and vp['mull_gen_depth']==1 and vp['mull_gen_budget_ms']==1
source='82fe9c4cabdb79991b4363ecc66f38fd036751fb'
assert git('rev-parse','HEAD:src')==source
assert not git('status','--porcelain','--','src','test','scripts','references')
assert (W/'build/PGO/SRC_TREE').read_text().strip()==source
images={n:W/'build/PGO'/n for n in ('mtg','mtg-analyze')}
assert sha(images['mtg'])=='b1dd92c0ff65aec518c5fc89b4334b5552ecbba5dfdaa7fcd7203e90cbe2b16d'
assert sha(images['mtg-analyze'])=='01eacbfdba5013dede42bb3e1856a98cd807905e823b0aa2b279b543aa78b98e'
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
spec=importlib.util.spec_from_file_location('guard',H)
guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
assert not O.exists(),'Preserve every attempt'
O.mkdir(parents=True)
pins={str(path):sha(path) for path in (Path(__file__),a.review,profile,W/'decks/Donate/Donate.cod',W/'decks/Donate/Donate.buckets.json',W/'src/cards/data/cards.json',W/'src/ai/data/heuristic_defaults.env',W/'scripts/mullgen.sh',H,*images.values())}
trees={x:git('rev-parse','HEAD:'+x) for x in ('src','test','scripts')}
starttime=lambda pid:Path('/proc/'+str(pid)+'/stat').read_text().split(') ',1)[1].split()[19]
command=([str(images['mtg-analyze']),'decks/Donate/Donate.cod','--cards-json','src/cards/data/cards.json','--gen-mulligan','recommend'] if a.phase=='scout' else ['bash','scripts/mullgen.sh','run','decks/Donate','fast'])
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS','REGRESSION_GT','REGRESSION_GT_LOGS')}
env.update(MTG_RSS_CAP_GB='12',MTG_PGO_REQUIRE='1',MTG_BIN=str(images['mtg']),MTG_ANALYZE_BIN=str(images['mtg-analyze']),MTG_HEURISTIC_DEFAULTS_FILE=str(W/'src/ai/data/heuristic_defaults.env'),MTG_DECISION_WORK_X='1000')
# Normal validation can compile the regression target; limit compiler memory.
# Simulation concurrency still comes from the machine's full CPU affinity.
if a.phase=='generate':env['MTG_BUILD_JOBS']='2'
r=dict(owner='/root',pid=os.getpid(),driver_starttime=starttime(os.getpid()),started=now(),stage='WAIT_BIG_LOCK',phase=a.phase,source=source,trees=trees,pins=pins,command=command,workers=int(subprocess.check_output(['nproc'],text=True)),whole_cap_gib=12,peak_bytes=0,adopted=False,long_processes={},environment={k:v for k,v in env.items() if k.startswith('MTG_')})
def save():
    temp=O/'receipt.tmp';temp.write_text(json.dumps(r,indent=2)+'\n');temp.replace(O/'receipt.json')
def memory():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
def frozen():
    assert all(sha(Path(path))==value for path,value in pins.items())
    assert {x:git('rev-parse','HEAD:'+x) for x in trees}==trees
    assert not git('status','--porcelain','--','src','test','scripts','references')
def foreign(sid=None):
    found=[]
    for proc in Path('/proc').iterdir():
        if not proc.name.isdigit():continue
        try:
            s=(proc/'stat').read_text().split(') ',1)[1].split();comm=(proc/'comm').read_text().strip()
            if s[0]!='Z' and int(s[3])!=sid and (comm.startswith('mtg') or comm in ('cc1plus','lto1','lto-wrapper','ninja')):found.append(int(proc.name))
        except (FileNotFoundError,ProcessLookupError):pass
    return found
save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX);frozen();m=memory()
    assert not foreign() and m['MemAvailable']>=16*1024**3 and m['SwapFree']>=10*1024**3
    child=None
    try:
        with (O/'phase.log').open('w') as log:
            child=subprocess.Popen(command,cwd=W,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
            child_start=starttime(child.pid);r.update(child_pid=child.pid,child_starttime=child_start,stage='RUNNING_'+a.phase.upper());save();print(json.dumps(dict(pid=r['pid'],child_pid=child.pid,stage=r['stage'])),flush=True)
            while child.poll() is None:
                members=guard.session_members(child.pid);used=sum(x['rss_bytes']+x['swap_bytes'] for x in members);m=memory()
                for member in members:
                    if member['state']=='Z':continue
                    try:comm=Path('/proc/'+str(member['pid'])+'/comm').read_text().strip()
                    except (FileNotFoundError,ProcessLookupError):continue
                    if comm.startswith('mtg'):r['long_processes'][str(member['pid'])]=dict(child_pid=member['pid'],child_starttime=member['starttime'])
                r.update(observed=now(),bytes=used,peak_bytes=max(used,r['peak_bytes']),host_available_bytes=m['MemAvailable']);save()
                if used>12*1024**3 or m['MemAvailable']<4*1024**3 or m['SwapFree']<10*1024**3 or shutil.disk_usage(P).free<4*1024**3 or foreign(child.pid):
                    r['guard_fired']=now();raise RuntimeError('Resource/alone-box guard; preserve artifacts')
                time.sleep(.5)
            r.update(returncode=child.wait(),finished=now());save();assert r['returncode']==0
        assert not guard.session_members(child.pid);frozen()
        r.update(stage='CANONICAL_'+a.phase.upper()+'_TERMINAL_REQUIRES_REVIEW',log_sha256=sha(O/'phase.log'));save();print(json.dumps(dict(stage=r['stage'],finished=r['finished'])),flush=True)
    except BaseException:
        if child is not None:r['cleanup_signalled']=guard.signal_owned_session(child.pid,child_start,signal.SIGKILL);child.wait()
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',finished=now());save();raise
