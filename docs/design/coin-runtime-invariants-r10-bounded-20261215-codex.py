"""Forward scalar protocol sweep; official source82 PGO required, original R5 preserved."""
from pathlib import Path
import atexit,datetime,hashlib,importlib.util,json,os,shutil,signal,subprocess,sys,time
ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-forward-readiness-codex');PRIMARY=Path('/workspaces/MagicDeckTester');OUT=PRIMARY/'logs/Coin_Flip_generation/r10-bounded-runtime-invariants-20261215'
PGO=PRIMARY/'logs/Coin_Flip_generation/r6-current-source-pgo-20261215';ENGINE=PGO/'mtg'
WORKER=Path(__file__).with_name('coin-runtime-worker-r8-bounded-20261215-codex.py')
HELPER=Path('/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py')
SOURCE='82fe9c4cabdb79991b4363ecc66f38fd036751fb';TEST='b1d427ac9b5a50d8934e7f5fdfe1d1e3920c482c';GIB=1024**3
CAP=2*GIB;RESERVE=4*GIB;SWAP_RESERVE=10*GIB
DECK=ROOT/'decks/Coin Flip/Coin Flip.cod';PROFILE=DECK.with_suffix('.profile.json')
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def git(*a):return subprocess.check_output(['git',*a],cwd=ROOT,text=True).strip()
def now():return datetime.datetime.now(datetime.timezone.utc).isoformat()
def mem():return {a.rstrip(':'):int(b)*1024 for a,b,*_ in [l.split()for l in Path('/proc/meminfo').read_text().splitlines()]}
if '--launch' not in sys.argv:
 print('PREPARED_NOT_LAUNCHED: requires COMPLETE_CURRENT_SOURCE_PGO receipt; corrected8 unique seeds, scalar decisions, finite selected-batch budget, three deterministic prefix rechecks per game');sys.exit(0)
assert not OUT.exists(), 'Immutable attempt; inspect failures before recovery'
pgo=json.loads((PGO/'receipt.json').read_text());assert pgo['stage']=='COMPLETE_CURRENT_SOURCE_PGO' and pgo['trees']['src']==SOURCE and pgo['trees']['test']==TEST
assert sha(ENGINE)==pgo['binaries']['mtg']['sha256']
paths=[Path(__file__),WORKER,HELPER,ENGINE,PRIMARY/'logs/Coin_Flip_generation/r9-bounded-runtime-invariants-20261215/receipt.json',PRIMARY/'logs/Coin_Flip_generation/r9-bounded-runtime-invariants-20261215/worker-results.json',ROOT/'test/viewer_protocol_check.py',ROOT/'scripts/play_invariants.py',ROOT/'scripts/test_play_invariants.py',ROOT/'src/cards/data/cards.json']+[p for p in DECK.parent.iterdir()if p.is_file()]
pins={str(p):sha(p)for p in paths};names=sorted(p.name for p in DECK.parent.iterdir()if p.is_file())
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
def load(name,path):
 s=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m
guard=load('coin_session_guard',HELPER)
record={'owner':'/root','pid':os.getpid(),'driver_starttime':Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19],'started':now(),'source':SOURCE,'test':TEST,'pins':pins,'stage':'PREFLIGHT','engine':str(ENGINE),'completed_games':[],'previous_attempt':'r9 bounded observer failed on host-backed progress read ENODATA after FileNotFound fix; prior normal results retained, none inherited; all8 rerun with NEW persistent BUILD-volume output and transient-observation handling','scope':'viewer persistent transport with independent stateless prefix rechecks; all8 fresh games under existing REFERENCE-REPLAY8192 bound, NOT the full default65536 viewer-menu gate; scalar invariant walk; 7001..7004 and8001..8004, global gi0..3; selected finite coin batch credits, deterministic prefix samples; no quality/adoption/generation claim','peak_committed_bytes':0,'viewer_replay_valve_positions':8192,'default_65536_viewer_gate_pass':False,'resource_policy':'own2GiB/session,host4GiB,SwapFree10GiB; one worker; measured bounded-prefix peak424402944bytes, same hostreserve as production BIG; original default-mode failure preserved'}
def save():
 temporary=OUT/'receipt.json.tmp'
 temporary.write_text(json.dumps(record,indent=2)+'\n')
 temporary.replace(OUT/'receipt.json')
def frozen():
 assert git('rev-parse','HEAD:src')==SOURCE and git('rev-parse','HEAD:test')==TEST
 assert git('rev-parse','HEAD:scripts')=='badc2d63d159f1a3156265e511459289fb08db91'
 assert not git('status','--porcelain','--','src','test','scripts')
 assert sorted(p.name for p in DECK.parent.iterdir()if p.is_file())==names
 for p,h in pins.items():assert sha(Path(p))==h,p
assert os.environ.get('MTG_LANE_SLOTS')=='1', 'Launch through box_lane.sh --slots 1 --cap-gb 2'
m=mem();assert m['MemAvailable']>=CAP+RESERVE and m['SwapFree']>=SWAP_RESERVE, 'Memory admission before protocol engine'
frozen();physical=PRIMARY/'build/offmount/logs/Coin_Flip_generation'/OUT.name;assert not physical.exists();physical.mkdir(parents=True);OUT.symlink_to(physical,target_is_directory=True);record['physical_output']=str(physical);record['output_storage']='NEW persistent BUILD volume; original R8/R9 host-backed attempts untouched';save();child=None;start=None;success=False

def cleanup():
 if child is not None and start is not None and guard.session_members(child.pid):record['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
 if not success:record.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup)
def interrupted(sig,frame):raise SystemExit(128+sig)
signal.signal(signal.SIGTERM,interrupted)
env={k:v for k,v in os.environ.items()if not k.startswith(('MTG_','PGO_'))and k not in ('LD_PRELOAD','MALLOC_CONF')};env.update(MTG_RSS_CAP_GB='2',MTG_VIEWER_PLAN_CAP_POSITIONS='8192')

assert json.loads((PGO/'terminal-reviewed.json').read_text())['ready_for_coin_verification']
command=[sys.executable,str(WORKER),str(ROOT),str(ENGINE),str(OUT)]
with(OUT/'worker.log').open('w')as log:
 child=subprocess.Popen(command,cwd=ROOT,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
 start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
 record.update(stage='RUNNING_SCALAR_PROTOCOL',command=command,child_pid=child.pid,child_starttime=start,step_started=now());save()
 print(json.dumps({'READY':True,'pid':os.getpid(),'child_pid':child.pid,'child_starttime':start,'engine':str(ENGINE)}),flush=True)
 next_freeze=0
 while child.poll()is None:
  if time.monotonic()>=next_freeze:frozen();next_freeze=time.monotonic()+10
  members=guard.session_members(child.pid);committed=sum(x['rss_bytes']+x['swap_bytes']for x in members);m=mem();record['peak_committed_bytes']=max(committed,record['peak_committed_bytes'])
  record.update(last_observed=now(),committed_bytes=committed,host_available_bytes=m['MemAvailable'])
  progress=OUT/'worker-progress.json'
  try:
   record.update(json.loads(progress.read_text()))
  except (OSError,json.JSONDecodeError) as error:
   if isinstance(error,OSError) and error.errno not in (2,61,116):raise
   # Windows-backed host files can briefly disappear during replace. Progress
   # is observational only; retain last snapshot while resource checks continue.
   record['progress_read_races']=record.get('progress_read_races',0)+1
   record['last_progress_read_exception']={'utc':now(),'type':type(error).__name__}
  if committed>CAP or m['MemAvailable']<RESERVE or m['SwapFree']<SWAP_RESERVE or shutil.disk_usage(PRIMARY).free<4*GIB:
   record.update(stage='RESOURCE_GUARD_STOP',guard_fired=now(),members=members);save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();raise RuntimeError('own session or conservative host reserve; no retry')
  save()
  try:child.wait(timeout=.25)
  except subprocess.TimeoutExpired:pass
 rc=child.wait()
assert not guard.session_members(child.pid)
record.update(returncode=rc,worker_finished=now());save()
assert rc==0,'Inspect preserved worker/protocol evidence before recovery'
record['completed_games']=json.loads((OUT/'worker-results.json').read_text())
frozen();assert len(record['completed_games'])==8
assert not any(result['flags']for result in record['completed_games'])
record.update(stage='COMPLETE_BOUNDED_8_GAME_INVARIANTS_DEFAULT_VIEWER_ISSUE_OPEN',finished=now(),child_pid=None);success=True;save();print(json.dumps({'COMPLETE':True,'pid':os.getpid(),'games':8,'viewer_replay_valve_positions':8192,'default_65536_viewer_gate_pass':False}),flush=True)
