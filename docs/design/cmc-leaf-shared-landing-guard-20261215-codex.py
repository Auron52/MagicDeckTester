"""One queue-held Release build + scoped CMC smoke; no PGO training or GT acceptance."""
import atexit,datetime,fcntl,hashlib,importlib.util,json,os,shutil,signal,subprocess,time
from pathlib import Path
ROOT=Path('/workspaces/MagicDeckTester')
OUT=ROOT/'logs/CMC_Burn_valueleaf/r3-shared-landing-20261215'
HELPER=ROOT/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
PIN={'src':'82fe9c4cabdb79991b4363ecc66f38fd036751fb','test':'b1d427ac9b5a50d8934e7f5fdfe1d1e3920c482c','scripts':'1608a9fd89e4c72312e2522eff78d6dd21c4495d'}
GIB=1024**3
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
git=lambda *a:subprocess.check_output(['git',*a],cwd=ROOT,text=True).strip()
assert '--launch' in __import__('sys').argv
assert not OUT.exists(),'Immutable landing attempt'
assert sha(ROOT/'logs/CMC_Burn_valueleaf/r3-shipping-tiers-20261215/shipping-evidence.tar.gz')=='8630509e17529f5093a394e2f8c7d4694f576ef5d652c9595fa9a09ccbf129cd'
assert sha(ROOT/'test/regression_gt.txt')=='c80b742847eec55b3e247e9b8409c7c4b225442368976af3f7b087a28b0dc889'
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('cmc_landing_guard',HELPER);guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
OUT.mkdir(parents=True)
paths=[Path(__file__),HELPER,*[p for p in (ROOT/'decks/CMC Burn').iterdir() if p.is_file()],ROOT/'test/regression_gt.txt',ROOT/'test/regression_cases.sh',ROOT/'build.lock',ROOT/'run4.pid',ROOT/'decks/Triple Triad/Triple Triad.cod']
pins={str(p):sha(p) for p in paths}

def frozen():
 assert {k:git('rev-parse','HEAD:'+k) for k in PIN}==PIN
 assert not git('status','--porcelain','--','src','scripts','test')
 assert all(sha(Path(p))==h for p,h in pins.items())

def mem():
 return {a.rstrip(':'):int(b)*1024 for a,b,*_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}

def foreign(sid=None):
 for p in Path('/proc').iterdir():
  if not p.name.isdigit():continue
  try:
   s=(p/'stat').read_text().split(') ',1)[1].split();c=(p/'comm').read_text().strip()
   if s[0]!='Z' and int(s[3])!=sid and (c.startswith('mtg') or c in ('cc1plus','lto1','lto-wrapper','ninja')):return True
  except(FileNotFoundError,ProcessLookupError):pass
 return False
r={'owner':'/root','pid':os.getpid(),'started':now(),'stage':'PREPARED','trees':PIN,'pins':pins,'peak_committed_bytes':0,'adoption_in_shared':False,'queue_id':'codex-cmc-leaf-20261215'}
save=lambda:(OUT/'receipt.json').write_text(json.dumps(r,indent=2)+'\n')
child,start,done=None,None,False

def cleanup():
 if not done and child is not None and start is not None:guard.signal_owned_session(child.pid,start,signal.SIGKILL)
 if not done:r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup);signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
frozen();save();print(json.dumps({'READY':True,'pid':os.getpid()}),flush=True)
with (ROOT/'build/scratch/claude_box.lock').open('a') as lock:
 fcntl.flock(lock,fcntl.LOCK_EX)
 m=mem();assert not foreign() and m['MemAvailable']>=18*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(ROOT).free>=6*GIB
 env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS','REGRESSION_GT','REGRESSION_GT_LOGS')}
 env.update(MTG_PGO='0',MTG_BIN=str(ROOT/'build/Release/mtg'),MTG_BUILD_JOBS='1',MTG_RSS_CAP_GB='14',THREADS='0')
 r.update(environment={k:v for k,v in env.items() if k.startswith(('MTG_','THREADS'))},actual_nproc=int(subprocess.check_output(['nproc'],text=True)),build_jobs_exception='One compiler: prior measured monolithic-TU memory; simulations use full affinity')
 for stage,cmd in [('release-build',['./build.sh']),('scoped-smoke',['bash','test/regression.sh','--smoke','--deck=cmcburn,cmcburn2hg']),('gt-consistency',['python3','test/check_gt_logs.py'])]:
  frozen()
  with (OUT/f'{stage}.log').open('w') as out:
   child=subprocess.Popen(cmd,cwd=ROOT,env=env,stdout=out,stderr=subprocess.STDOUT,start_new_session=True)
   start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
   r.update(stage='RUNNING',phase=stage,child_pid=child.pid,child_starttime=start,command=cmd);save()
   print(json.dumps({'CHILD_READY':True,'phase':stage,'pid':child.pid,'starttime':start}),flush=True)
   while child.poll() is None:
    members,m=guard.session_members(child.pid),mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in members)
    r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable'],host_disk_free_bytes=shutil.disk_usage(ROOT).free)
    r['peak_committed_bytes']=max(r['peak_committed_bytes'],used)
    if used>14*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(ROOT).free<4*GIB or foreign(child.pid):
     r.update(stage='GUARD_STOP_PRESERVE',guard_fired=now());save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();raise RuntimeError('Own-session guard; preserve and review')
    save();time.sleep(.5)
   rc=child.wait()
  assert not guard.session_members(child.pid)
  r.setdefault('phases',{})[stage]={'returncode':rc,'finished':now()};save()
  assert rc==0, 'Mandatory landing stage failed; requeue before debugging'
  frozen()
 for source,name in [(ROOT/'test/results/smoke.env','smoke.env'),(ROOT/'test/regression_result_smoke.txt','smoke-result.txt')]:shutil.copyfile(source,OUT/name)
 # Preserve physical wins/manifests/logs as one archive, without executing host copies.
 archive=ROOT/'build/scratch/cmc-leaf-shared-landing-smoke-20261215.tar.gz'
 assert not archive.exists()
 import tarfile
 with tarfile.open(archive,'w:gz',compresslevel=1) as tar:tar.add((ROOT/'test/logs/smoke').resolve(),arcname='smoke',recursive=True)
 shutil.copyfile(archive,OUT/archive.name);assert sha(archive)==sha(OUT/archive.name)
 r.update(stage='RELEASE_AND_SCOPED_SMOKE_COMPLETE_REQUIRES_PHYSICAL_PARITY_REVIEW',finished=now(),smoke_archive_sha256=sha(archive),binary_sha256=sha(ROOT/'build/Release/mtg'))
 done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
