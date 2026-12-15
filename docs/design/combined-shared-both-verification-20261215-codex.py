"""Prepared full shared smoke+regression on current6b. Root launch/review only."""
import atexit,datetime,fcntl,hashlib,importlib.util,json,os,shutil,signal,subprocess,sys,time
from pathlib import Path
P=Path('/workspaces/MagicDeckTester')
R=P/'.claude/worktrees/triple-viewer-readiness-codex'
O=P/'logs/Triple_Triad_viewer/combined-shared-both-20261215'
PHYSICAL=P/'build/offmount/logs/Triple_Triad_viewer'/O.name
PGO=P/'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215'
HELPER=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
GIB=1024**3
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
sha=lambda p:hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
git=lambda *a:subprocess.check_output(['git',*a],cwd=R,text=True).strip()
if '--launch' not in sys.argv:
 print('PREPARED_NOT_LAUNCHED full shared --both; no GT acceptance or artifact generation');sys.exit(0)
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('shared_guard',HELPER);guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
source='6b63bd916d387fd7efb42ac3a848d19021efab8b'
build=json.loads((PGO/'receipt.json').read_text());review=json.loads((PGO/'terminal-reviewed.json').read_text())
assert build['stage']=='COMPLETE_CURRENT_SOURCE_PGO' and build['returncode']==0 and review['ready_for_combined_verification']
assert sha(PGO/'mtg')==build['binaries']['mtg']['sha256']=='ae7688ef18f3c1d31bde32c19192a4c4151531194a76c3f2952e58e9de839b5e'
trees={k:git('rev-parse','HEAD:'+k) for k in ('src','test','scripts','decks','references')}
assert trees['src']==source and trees['scripts']=='f7346342062bc4fc5d530ab0f7f9f4934c4eda46'
assert (R/'decks/Triple Triad/Triple Triad.profile.json').exists(), 'Finish/commit actual baseline first'
assert not git('status','--porcelain','--','src','test','scripts','decks','references')
assert not O.exists() and not O.is_symlink() and not PHYSICAL.exists()
links={mode:R/'test/logs'/mode for mode in ('smoke','regression')}
assert all(not p.exists() and not p.is_symlink() for p in links.values()), 'Preserve prior tier output; do not overwrite'
files=[Path(__file__),HELPER,PGO/'mtg',PGO/'receipt.json',PGO/'terminal-reviewed.json',P/'build.lock',P/'run4.pid',P/'decks/Triple Triad/Triple Triad.cod']
tracked=subprocess.check_output(['git','ls-files','-z','--','decks','references','test/regression_cases.sh','test/regression_gt.txt','test/gt_logs','test/regression.sh','test/lib','build.sh','CMakeLists.txt'],cwd=R).decode().split('\0')
files.extend(R/p for p in tracked if p and (R/p).is_file())
pins={str(p):sha(p) for p in files}
def frozen():
 assert {k:git('rev-parse','HEAD:'+k) for k in trees}==trees
 assert not git('status','--porcelain','--','src','test','scripts','decks','references')
 for p,h in pins.items():assert sha(Path(p))==h,p
def mem():
 return {a.rstrip(':'):int(b)*1024 for a,b,*_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}
frozen();PHYSICAL.mkdir(parents=True);O.parent.mkdir(parents=True,exist_ok=True);O.symlink_to(PHYSICAL,target_is_directory=True)
for mode,p in links.items():
 target=PHYSICAL/'tier-logs'/mode;target.mkdir(parents=True);p.parent.mkdir(parents=True,exist_ok=True);p.symlink_to(target,target_is_directory=True)
r={'owner':'/root','backup':'/root/postcompact_continuity_backup','pid':os.getpid(),'driver_starttime':Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],'boot_id':Path('/proc/sys/kernel/random/boot_id').read_text().strip(),'started':now(),'head':git('rev-parse','HEAD'),'trees':trees,'pgo_build_trees':build['trees'],'pins':pins,'stage':'WAITING_BIG','peak_committed_bytes':0,'gt_accepted':False,'generation_ready':False,'command':['bash','test/regression.sh','--both'],'resource_policy':'Whole14GiB, initial18GiB available, host4GiB/swap10GiB/disk4GiB floors, fullactualnproc, NO compiler/engine companion; source6b, canonical fullboth, no accept'}
def save():
 t=O/'receipt.json.tmp';t.write_text(json.dumps(r,indent=2)+'\n');t.replace(O/'receipt.json')
child,start,done=None,None,False
def cleanup():
 if not done:
  if child is not None and start is not None:r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
  r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup);signal.signal(signal.SIGTERM,lambda s,f:sys.exit(128+s));save();print(json.dumps({'READY':True,'pid':os.getpid()}),flush=True)
with (P/'build/scratch/claude_box.lock').open('a') as lock:
 fcntl.flock(lock,fcntl.LOCK_EX);m=mem()
 assert m['MemAvailable']>=18*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(P).free>=6*GIB
 env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS','REGRESSION_GT','REGRESSION_GT_LOGS','VPC_SKIP','VPC_ALWAYS','SCEN_SKIP','HUMAN_PLAY','UNPRUNED')}
 env.update(MTG_BIN=str(PGO/'mtg'),MTG_BUILD_JOBS='1',MTG_RSS_CAP_GB='14',THREADS='0',MTG_PGO_REQUIRE='1',MTG_FLAG_NONCONV='1',MTG_FD_ORACLE='1')
 r.update(actual_nproc=int(subprocess.check_output(['nproc'],text=True)),environment={k:v for k,v in env.items() if k.startswith('MTG_') or k=='THREADS'});frozen()
 with (O/'run.log').open('w') as log:
  child=subprocess.Popen(r['command'],cwd=R,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True);start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
  r.update(stage='RUNNING_FULL_SHARED_BOTH',child_pid=child.pid,child_starttime=start);save();print(json.dumps({'CHILD_READY':True,'pid':child.pid,'starttime':start}),flush=True)
  while child.poll() is None:
   members,m=guard.session_members(child.pid),mem();used=sum(p['rss_bytes']+p['swap_bytes'] for p in members)
   r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable'],host_swap_free_bytes=m['SwapFree'],host_disk_free_bytes=shutil.disk_usage(P).free);r['peak_committed_bytes']=max(r['peak_committed_bytes'],used)
   if used>14*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
    r.update(stage='GUARD_STOP_PRESERVE',guard_fired=now());save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();raise RuntimeError('Whole-session resource guard: review before recovery')
   save();time.sleep(.5)
  rc=child.wait()
 r.update(returncode=rc,process_finished=now());save();assert rc in (0,1) and not guard.session_members(child.pid);frozen()
 for mode in links:
  for p in (R/f'test/results/{mode}.env',R/f'test/regression_result_{mode}.txt'):shutil.copyfile(p,O/p.name)
 r.update(stage='FULL_SHARED_BOTH_TERMINATED_REQUIRES_PHYSICAL_CHANGED_GAME_AND_GT_REVIEW',finished=now(),tier_logs={mode:str(p.resolve()) for mode,p in links.items()});done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
