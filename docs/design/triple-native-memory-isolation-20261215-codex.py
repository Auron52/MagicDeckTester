"""Prepared NONADOPTABLE native first-game memory diagnostic. Never a baseline."""
import datetime
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import time

if '--launch' not in sys.argv:
    print('PREPARED_NOT_LAUNCHED: native seed-shift memory diagnosis only; no adoptable profile')
    raise SystemExit(0)
assert sys.argv[1:]==['--launch']
P=Path('/workspaces/MagicDeckTester')
R=P/'.claude/worktrees/triple-viewer-readiness-codex'
O=P/'logs/Triple_Triad_viewer/native-memory-isolation-20261215'
B=P/'build/offmount/logs/Triple_Triad_viewer/native-memory-isolation-20261215'
PGO=P/'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215'
HELPER=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
GIB=1024**3
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
def sha(p):
    with p.open('rb') as stream:
        return hashlib.file_digest(stream,'sha256').hexdigest()
git=lambda *a:subprocess.check_output(['git',*a],cwd=R,text=True).strip()
trees=dict(src='6b63bd916d387fd7efb42ac3a848d19021efab8b',
           test='692dfb8df0f672d9c9ef5bc83499fa8b813c4826',
           scripts='f7346342062bc4fc5d530ab0f7f9f4934c4eda46')
assert {k:git('rev-parse','HEAD:'+k) for k in trees}==trees
assert not git('status','--porcelain','--','src','test','scripts')
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('triple_isolation_guard',HELPER)
guard=importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
pgo=json.loads((PGO/'receipt.json').read_text())
assert pgo['stage']=='COMPLETE_CURRENT_SOURCE_PGO' and pgo['trees']['src']==trees['src']
image=PGO/'mtg-analyze'
assert sha(image)==pgo['binaries']['mtg-analyze']['sha256']
assert (R/'build/PGO/SRC_TREE').read_text().strip()==trees['src']
assert sha(R/'build/PGO/mtg-analyze')==sha(image)
deck=R/'decks/Triple Triad/Triple Triad.cod'
real_profile=deck.with_suffix('.profile.json')
assert not real_profile.exists()
sibling_pins={str(p):sha(p) for p in deck.parent.iterdir() if p.is_file()}
paths=[Path(__file__),HELPER,image,PGO/'receipt.json',R/'src/cards/data/cards.json',
       R/'src/ai/data/heuristic_defaults.env',P/'src/ai/data/heuristic_defaults.env']
assert sha(paths[-1])==sha(paths[-2])
pins={str(p):sha(p) for p in paths}
def frozen():
    assert {k:git('rev-parse','HEAD:'+k) for k in trees}==trees
    assert not git('status','--porcelain','--','src','test','scripts')
    assert all(sha(Path(p))==h for p,h in pins.items())
    assert {str(p):sha(p) for p in deck.parent.iterdir() if p.is_file()}==sibling_pins
    assert not real_profile.exists()
def mem():
    return {a.rstrip(':'):int(b)*1024 for a,b,*_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
def companions(owned_sid=None):
    forbidden={'mtg','mtg.exe','mtg-analyze','mtg-analyze.exe','cc1plus','cc1',
               'g++','c++','clang','clang++','lto1','lto-wrapper','ld','ld.lld',
               'ninja','make','cmake'}
    found=[]
    for proc in Path('/proc').iterdir():
        if not proc.name.isdigit(): continue
        try:
            name=(proc/'comm').read_text().strip()
            stat=(proc/'stat').read_text().split(') ',1)[1].split()
        except (FileNotFoundError,ProcessLookupError): continue
        if stat[0]!='Z' and int(stat[3])!=owned_sid and (name in forbidden or name.startswith('mtg')):
            found.append({'pid':int(proc.name),'name':name,'sid':int(stat[3]),'starttime':stat[19]})
    return found

assert not O.exists() and not O.is_symlink() and not B.exists()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    assert not companions(), 'Engine/compiler companion forbidden'
    frozen()
    m=mem()
    assert m['MemAvailable']>=18*GIB and m['SwapFree']>=10*GIB
    assert shutil.disk_usage(P).free>=6*GIB and shutil.disk_usage(P/'build').free>=6*GIB
    B.mkdir(parents=True); O.parent.mkdir(parents=True,exist_ok=True)
    O.symlink_to(B,target_is_directory=True)
    copied=O/'input'/deck.name
    copied.parent.mkdir(); shutil.copyfile(deck,copied)
    assert sha(copied)==sibling_pins[str(deck)]
    defaults=O/'heuristic_defaults.env'
    shutil.copyfile(R/'src/ai/data/heuristic_defaults.env',defaults)
    assert sha(defaults)==pins[str(R/'src/ai/data/heuristic_defaults.env')]
    pins.update({str(copied):sha(copied),str(defaults):sha(defaults)})
    affinity=sorted(os.sched_getaffinity(0))
    env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_'))
         and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
    env.update(MTG_PREP_CENSUS='4',MTG_RSS_CAP_GB='14',MTG_HEURISTIC_DEFAULTS_FILE=str(defaults))
    command=['taskset','--cpu-list',str(affinity[0]),str(image),str(copied),
             '--cards-json',str(R/'src/cards/data/cards.json'),'--seed','2215055']
    r=dict(owner='/root',backup='/root/postcompact_continuity_backup',started=now(),
           pid=os.getpid(),driver_starttime=Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],
           stage='PREPARED_NATIVE_DIAGNOSTIC',trees=trees,pins=pins,sibling_pins=sibling_pins,
           command=command,environment={k:v for k,v in env.items() if k.startswith('MTG_')},
           actual_nproc=int(subprocess.check_output(['nproc'],text=True)),workers=1,
           worker_exception='Measured R6 whole-memory stop; isolate one native game, not throughput',
           target_original_gi=54,target_native_gi=0,target_actual_seed=5215055,
           profile_adoptable=False,baseline_recipe=False,whole_r6_peak_reproduced=False,
           peak_committed_bytes=0,wall_bound_seconds=2700,defaults_sha256=sha(defaults),
           peak_scope='Whole owned session through stop; may include next game dispatch, not exact target-only RSS')
    def save():
        tmp=O/'receipt.json.tmp'; tmp.write_text(json.dumps(r,indent=2)+'\n')
        tmp.replace(O/'receipt.json')
    save(); child=None; start=None; done=False
    signal.signal(signal.SIGTERM,lambda s,f:sys.exit(128+s))
    try:
        frozen()
        with (O/'engine.log').open('wb') as log:
            child=subprocess.Popen(command,cwd=R,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
            start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
            r.update(stage='RUNNING_NATIVE_DIAGNOSTIC',child_pid=child.pid,child_starttime=start); save()
            print(json.dumps({'CHILD_READY':True,'pid':child.pid,'starttime':start,'target_seed':5215055}),flush=True)
            began=time.monotonic(); pending=b''; reason=None
            with (O/'engine.log').open('rb') as reader:
                while child.poll() is None:
                    pending+=reader.read()
                    lines=pending.split(b'\n'); pending=lines.pop()
                    assert len(pending)<1024*1024, 'Unexpected unterminated log record'
                    for line in lines:
                        match=re.fullmatch(rb'Card-score slow game: gi=(\d+) elapsed=(\d+)ms',line.strip())
                        if match:
                            gi,elapsed=map(int,match.groups())
                            r['observed_slow_game']={'gi':gi,'elapsed_ms':elapsed}
                            reason='TARGET_GI0_COMPLETED' if gi==0 else 'TARGET_COMPLETION_UNIDENTIFIED'
                        if b'Card-score progress:' in line and reason is None:
                            reason='TARGET_COMPLETION_UNIDENTIFIED'
                    members=guard.session_members(child.pid); m=mem()
                    used=sum(p['rss_bytes']+p['swap_bytes'] for p in members)
                    r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable'])
                    r['peak_committed_bytes']=max(r['peak_committed_bytes'],used)
                    foreign=companions(child.pid)
                    if foreign:
                        r['foreign_companions']=foreign
                        reason='COMPANION_APPEARED_STOP_OWN_SESSION_ONLY'
                    elif used>14*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB or shutil.disk_usage(P/'build').free<4*GIB:
                        reason='RESOURCE_BOUND'
                    elif time.monotonic()-began>=2700:
                        reason='WALL_BOUND'
                    save()
                    if reason is not None:
                        r.update(stop_reason=reason,stop_requested=now()); save()
                        guard.signal_owned_session(child.pid,start,signal.SIGTERM)
                        try: child.wait(timeout=5)
                        except subprocess.TimeoutExpired:
                            guard.signal_owned_session(child.pid,start,signal.SIGKILL); child.wait()
                        break
                    time.sleep(.25)
            r.update(returncode=child.wait(),stage='DIAGNOSTIC_TERMINATED_REQUIRES_REVIEW',finished=now())
            if reason is None: r['stop_reason']='ENGINE_EXIT_BEFORE_IDENTIFIED_TARGET'
        assert not guard.session_members(child.pid)
        frozen()
        r['scratch_profiles']={str(p):sha(p) for p in copied.parent.glob('*.profile.json')}
        r['engine_log_sha256']=sha(O/'engine.log'); save()
        done=True
        print(json.dumps(r,indent=2),flush=True)
    finally:
        if child is not None and start is not None and guard.session_members(child.pid):
            guard.signal_owned_session(child.pid,start,signal.SIGKILL); child.wait()
        if not done:
            r.update(stage='DIAGNOSTIC_FAILED_PRESERVE_NO_RETRY',failed=now()); save()
