"""After root-reviewed Release, incremental full unit build and scoped runtime checks in SL2."""
import atexit,datetime,hashlib,importlib.util,json,os,shutil,signal,subprocess,sys,time
from pathlib import Path
P=Path('/workspaces/MagicDeckTester');R=P/'.claude/worktrees/triple-viewer-readiness-codex'
BASE=P/'build/scratch/triple-viewer-readiness-20261215/native-r1';O=BASE.parent/'unit-validation-r2'
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
GIB=1024**3
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
git=lambda *args:subprocess.check_output(['git',*args],cwd=R,text=True).strip()
FOCUSED='*test_triad_permissions.cpp,*test_free_cast_sources.cpp,*test_triad_land.cpp,*test_life_changes.cpp,*test_ordered_tutor.cpp,*test_searing_legacy_deaths.cpp,*test_coin*.cpp,*test_extra_turns_permanents.cpp,*test_courser.cpp,*test_manual_tap_sources.cpp,*test_terastodon_k.cpp'
if '--work' in sys.argv:
 def run(name,command):
  print(json.dumps({'BEGIN':name,'command':command,'time':now()}),flush=True)
  with (O/(name+'.log')).open('w') as log:q=subprocess.run(command,cwd=R,stdout=log,stderr=subprocess.STDOUT)
  info={'command':command,'returncode':q.returncode,'finished':now(),'log_sha256':sha(O/(name+'.log'))}
  (O/(name+'.json')).write_text(json.dumps(info,indent=2)+'\n');assert q.returncode==0,info
 run('official-unit-build',['./build.sh','release','--','--target','mtg-test'])
 shutil.copy2(R/'build/Release/mtg-test',O/'mtg-test');assert sha(O/'mtg-test')==sha(R/'build/Release/mtg-test')
 run('full-units',[str(O/'mtg-test'),'--no-colors'])
 run('focused-units',[str(O/'mtg-test'),'--no-colors','--source-file='+FOCUSED])
 run('priority-protocol',['python3','test/upkeep_priority_protocol_check.py','--bin',str(BASE/'release-reviewed/mtg')])
 # Root owns pure DOM/linebuild on this exact source with pinned existing jsdom.
 print(json.dumps({'WORK_COMPLETE':True,'time':now()}),flush=True);sys.exit(0)
assert '--launch' in sys.argv
assert sha(H)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('triple_unit_guard',H);guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
release=json.loads((BASE/'intentional-release-phase-transition.json').read_text());assert release['owned_session_empty'] and release['big_released']
assert not guard.session_members(release['child_sid'])
PRIOR=BASE.parent/'unit-validation-r1/receipt.json'
DISK=BASE.parent/'disk-guard-reviewed-20261215.json'
prior=json.loads(PRIOR.read_text());assert prior['stage']=='FAILED_PRESERVED_NO_AUTO_RETRY' and prior['host_disk_free_bytes']<4*GIB
assert not guard.session_members(prior['child_pid'])
assert json.loads(DISK.read_text())['attempts'][1]['exact_session_empty']
assert not O.exists(),'Immutable recovery; original failed attempt preserved'
O.mkdir(parents=True)
pins=dict(release['pins']);pins[str(PRIOR)]=sha(PRIOR);pins[str(DISK)]=sha(DISK);pins[str(Path(__file__))]=sha(Path(__file__))
for info in release['images'].values():pins[info['snapshot']]=info['sha256']
pins[str(BASE/'intentional-release-phase-transition.json')]=sha(BASE/'intentional-release-phase-transition.json')
def frozen():
 assert {k:git('rev-parse','HEAD:'+k) for k in release['trees']}==release['trees']
 assert not git('status','--porcelain','--','src','test','scripts')
 assert all(sha(Path(p))==h for p,h in pins.items())
def mem():return {a.rstrip(':'):int(b)*1024 for a,b,*_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}
r={'owner':'/root','backup':'/root/continuity_backup','driver_pid':os.getpid(),'driver_starttime':Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],'started':now(),'head':git('rev-parse','HEAD'),'trees':release['trees'],'pins':pins,'stage':'PREPARED_SMALL_LANE','peak_committed_bytes':0,'concurrency_exception':'Root explicitly permits final PGO BIG companion; this job uses SL2/8GiB whole session and host4GiB floor. No ALONE guard.'}
def save():
 q=O/'receipt.json.tmp';q.write_text(json.dumps(r,indent=2)+'\n');q.replace(O/'receipt.json')
child=None;start=None;done=False
def cleanup():
 if not done:
  if child is not None and start is not None:r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
  r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup);signal.signal(signal.SIGTERM,lambda s,f:sys.exit(128+s))
frozen();save();m=mem();assert m['MemAvailable']>=10*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(P).free>=6*GIB
assert not (R/'build/Release/mtg-test').exists() or (R/'build/Release/mtg-test').stat().st_mtime<datetime.datetime.fromisoformat(release['time']).timestamp(),'Unexpected already-complete unit binary; review first'
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS','REGRESSION_GT','REGRESSION_GT_LOGS')}
env.update(MTG_RSS_CAP_GB='8',MTG_BUILD_JOBS='2',MTG_BUILD_STAGED='0')
command=['bash','scripts/box_lane.sh','--slots','2','--cap-gb','4','--','python3',str(Path(__file__)),'--work']
r.update(command=command,environment={k:v for k,v in env.items() if k.startswith('MTG_')})
with (O/'driver.log').open('w') as log:
 child=subprocess.Popen(command,cwd=R,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
 start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19];r.update(stage='RUNNING_SMALL_LANE_UNIT_BUILD_AND_VALIDATION',child_pid=child.pid,child_starttime=start);save();print(json.dumps({'READY':True,'driver_pid':os.getpid(),'child_pid':child.pid,'child_starttime':start,'out':str(O)}),flush=True)
 while child.poll() is None:
  members,m=guard.session_members(child.pid),mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in members)
  r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable'],host_swap_free_bytes=m['SwapFree'],host_disk_free_bytes=shutil.disk_usage(P).free);r['peak_committed_bytes']=max(r['peak_committed_bytes'],used)
  if used>8*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
   r.update(stage='GUARD_STOP_PRESERVE',guard_fired=now());save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();raise RuntimeError('Own SL2 resource guard; preserve and review')
  save();time.sleep(.5)
 rc=child.wait()
assert not guard.session_members(child.pid);r.update(returncode=rc,process_finished=now());save();assert rc==0
frozen();r['unit_binary_sha256']=sha(O/'mtg-test');r['stage_receipts']={p.name:json.loads(p.read_text()) for p in O.glob('*.json') if p.name!='receipt.json'}
r.update(stage='COMPLETE_FRESH_FULL_FOCUSED_AND_PROTOCOL_CHECKS_DOM_OWNED_BY_ROOT',finished=now());done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
