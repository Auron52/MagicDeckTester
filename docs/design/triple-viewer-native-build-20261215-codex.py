"""Root-admitted current combined Triple/Coin official Release development build."""
import atexit,datetime,fcntl,hashlib,importlib.util,json,os,shutil,signal,subprocess,sys,time
from pathlib import Path
PRIMARY=Path('/workspaces/MagicDeckTester')
ROOT=PRIMARY/'.claude/worktrees/triple-viewer-readiness-codex'
OUT=PRIMARY/'build/scratch/triple-viewer-readiness-20261215/native-r1'
HELPER=PRIMARY/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
TREES={'src':'6b63bd916d387fd7efb42ac3a848d19021efab8b','test':'72527a521a6ff5bdbd0f5dddda29887d95047acf','scripts':'f7346342062bc4fc5d530ab0f7f9f4934c4eda46'}
GIB=1024**3
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
git=lambda *args:subprocess.check_output(['git',*args],cwd=ROOT,text=True).strip()
assert '--launch' in sys.argv
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('triple_native_guard',HELPER)
guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
assert not OUT.exists(),'Immutable attempt; preserve and review any earlier output'
OUT.mkdir(parents=True)
paths=[Path(__file__),HELPER,ROOT/'build.sh',ROOT/'CMakeLists.txt',PRIMARY/'build.lock',PRIMARY/'run4.pid',PRIMARY/'decks/Triple Triad/Triple Triad.cod']
for name in ('Triple Triad','Coin Flip','CMC Burn','Donate','Hinata'):
 paths.extend(p for p in (ROOT/'decks'/name).iterdir() if p.is_file())
pins={str(p):sha(p) for p in paths}
def frozen():
 assert {k:git('rev-parse','HEAD:'+k) for k in TREES}==TREES
 assert not git('status','--porcelain','--','src','test','scripts')
 assert all(sha(Path(p))==h for p,h in pins.items())
def mem():
 return {a.rstrip(':'):int(b)*1024 for a,b,*_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}
def foreign(sid=None):
 found=[]
 for p in Path('/proc').iterdir():
  if not p.name.isdigit():continue
  try:
   s=(p/'stat').read_text().split(') ',1)[1].split();comm=(p/'comm').read_text().strip()
   if s[0]!='Z' and int(s[3])!=sid and (comm.startswith('mtg') or comm in ('cc1plus','lto1','lto-wrapper','ninja')):found.append({'pid':int(p.name),'comm':comm,'starttime':s[19]})
  except(FileNotFoundError,ProcessLookupError):pass
 return found
r={'owner':'/root/triple_viewer_integration','backup':'/root','driver_pid':os.getpid(),'driver_starttime':Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],'head':git('rev-parse','HEAD'),'started':now(),'trees':TREES,'pins':pins,'stage':'WAITING_BIG','peak_committed_bytes':0,'build_jobs_exception':'Root admitted two compiler workers for OOM safety; staged heavy objects; no simulation worker reduction','resource_limits':{'owned_committed_bytes':12*GIB,'host_available_floor':4*GIB,'swap_free_floor':10*GIB,'host_disk_floor':4*GIB,'initial_available_floor':16*GIB,'initial_disk_floor':6*GIB}}
def save():
 tmp=OUT/'receipt.json.tmp';tmp.write_text(json.dumps(r,indent=2)+'\n');tmp.replace(OUT/'receipt.json')
child=None;start=None;done=False

def cleanup():
 if not done:
  if child is not None and start is not None:r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
  r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:sys.exit(128+s))
frozen();save();print(json.dumps({'READY':True,'pid':os.getpid(),'out':str(OUT)}),flush=True)
with (PRIMARY/'build/scratch/claude_box.lock').open('a') as lock:
 fcntl.flock(lock,fcntl.LOCK_EX)
 m=mem();assert not foreign(),foreign()
 assert m['MemAvailable']>=16*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(PRIMARY).free>=6*GIB
 workers=int(subprocess.check_output(['nproc'],text=True));assert workers>0
 env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS','REGRESSION_GT','REGRESSION_GT_LOGS')}
 env.update(MTG_RSS_CAP_GB='12',MTG_BUILD_JOBS='2',MTG_BUILD_STAGED='1')
 command=['bash','-c','set -e\n./build.sh release\n./build.sh release -- --target mtg-test']
 r.update(actual_nproc=workers,command=command,environment={k:v for k,v in env.items() if k.startswith('MTG_')});frozen()
 with (OUT/'build.log').open('w') as log:
  child=subprocess.Popen(command,cwd=ROOT,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
  start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
  r.update(stage='RUNNING_OFFICIAL_RELEASE_AND_EXPLICIT_UNIT_BUILD',child_pid=child.pid,child_starttime=start);save()
  print(json.dumps({'CHILD_READY':True,'pid':child.pid,'starttime':start,'workers':workers}),flush=True)
  while child.poll() is None:
   members,m=guard.session_members(child.pid),mem();used=sum(p['rss_bytes']+p['swap_bytes'] for p in members)
   r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable'],host_swap_free_bytes=m['SwapFree'],host_disk_free_bytes=shutil.disk_usage(PRIMARY).free)
   r['peak_committed_bytes']=max(r['peak_committed_bytes'],used)
   if used>12*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(PRIMARY).free<4*GIB or foreign(child.pid):
    r.update(stage='GUARD_STOP_PRESERVE',guard_fired=now(),foreign=foreign(child.pid));save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();raise RuntimeError('Root-admitted resource/alone guard; preserve and review')
   save();time.sleep(.5)
  rc=child.wait()
 assert not guard.session_members(child.pid)
 r.update(returncode=rc,process_finished=now());save();assert rc==0
 frozen();r['binaries']={}
 for name in ('mtg','mtg-analyze','mtg-test'):
  source=ROOT/'build/Release'/name;dest=OUT/name;shutil.copy2(source,dest);assert sha(source)==sha(dest)
  r['binaries'][name]={'path':str(dest),'sha256':sha(dest)}
 r.update(stage='COMPLETE_CURRENT_SOURCE_OFFICIAL_RELEASE_BUILD',finished=now());done=True;save()
 print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
