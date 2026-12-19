"""Default scalar protocol sweep; e9 PGO engine and separately pinned source82 checker."""
from pathlib import Path
import atexit,datetime,hashlib,importlib.util,json,os,shutil,signal,subprocess,sys,time
ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-forward-readiness-codex');PRIMARY=Path('/workspaces/MagicDeckTester');OUT=PRIMARY/'logs/Coin_Flip_generation/menu-default-eight-20261215'
PGO=PRIMARY/'logs/Coin_Flip_generation/menu-current-source-pgo-20261215';ENGINE=PGO/'mtg'
WORKER=Path(__file__).with_name('coin-menu-default-eight-worker-20261215-codex.py')
HELPER=Path('/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py')
SOURCE='82fe9c4cabdb79991b4363ecc66f38fd036751fb';TEST='b1d427ac9b5a50d8934e7f5fdfe1d1e3920c482c';GIB=1024**3
CAP=3*GIB;RESERVE=4*GIB;SWAP_RESERVE=10*GIB
DECK=ROOT/'decks/Coin Flip/Coin Flip.cod';PROFILE=DECK.with_suffix('.profile.json')
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def git(*a):return subprocess.check_output(['git',*a],cwd=ROOT,text=True).strip()
def now():return datetime.datetime.now(datetime.timezone.utc).isoformat()
def mem():return {a.rstrip(':'):int(b)*1024 for a,b,*_ in [l.split()for l in Path('/proc/meminfo').read_text().splitlines()]}
if '--launch' not in sys.argv:
 print('PREPARED_NOT_LAUNCHED: requires COMPLETE_CURRENT_SOURCE_PGO receipt; corrected8 unique seeds, scalar decisions, finite selected-batch budget, three deterministic prefix rechecks per game');sys.exit(0)
assert not OUT.exists(), 'Immutable attempt; inspect failures before recovery'
pgo=json.loads((PGO/'receipt.json').read_text());assert pgo['stage']=='COMPLETE_CURRENT_SOURCE_PGO' and pgo['trees']['src']=='e9c42b3882477bd3afcfa90235f7724f636b6e6b' and pgo['trees']['test']=='c0c30e5669214c6c80f4ae0186f705d050ceaa16'
assert sha(ENGINE)==pgo['binaries']['mtg']['sha256']
paths=[Path(__file__),WORKER,HELPER,ENGINE,PGO/'receipt.json',PGO/'terminal-reviewed.json',ROOT/'test/viewer_protocol_check.py',ROOT/'scripts/play_invariants.py',ROOT/'scripts/test_play_invariants.py',ROOT/'src/cards/data/cards.json']+[p for p in DECK.parent.iterdir()if p.is_file()]
pins={str(p):sha(p)for p in paths};names=sorted(p.name for p in DECK.parent.iterdir()if p.is_file())
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
def load(name,path):
 s=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m
guard=load('coin_session_guard',HELPER)
record={'owner':'/root','pid':os.getpid(),'driver_starttime':Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19],'started':now(),'checker_source':SOURCE,'checker_test':TEST,'checker_scripts':'badc2d63d159f1a3156265e511459289fb08db91','engine_trees':pgo['trees'],'pins':pins,'stage':'PREFLIGHT','engine':str(ENGINE),'completed_games':[],'previous_attempt':'Original R10 bounded run stopped on HOSTdisk reserve after six normal games; preserved immutable. This NEW attempt uses default65536 and e9 engine; no old bounded result inherited','scope':'All8 fresh scalar walks with default65536 valve, no override; seeds7001..7004 and8001..8004, gi0..3; selected finite batch credits; three independent raw-prefix rechecks each; no search-quality or artifact-admission claim','peak_committed_bytes':0,'viewer_default_valve_positions':65536,'default_65536_viewer_gate_pass':False,'resource_policy':'own3GiB/session including checker,host4GiB,SwapFree10GiB; one small-lane worker for scalar protocol, no timing comparison; focused e9 complete-menu peak444MB, old longer bounded peak986MB'}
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
assert os.environ.get('MTG_LANE_SLOTS')=='1', 'Launch through box_lane.sh --slots 1 --cap-gb 3'
m=mem();assert m['MemAvailable']>=CAP+RESERVE and m['SwapFree']>=SWAP_RESERVE, 'Memory admission before protocol engine'
frozen();physical=PRIMARY/'build/offmount/logs/Coin_Flip_generation'/OUT.name;assert not physical.exists();physical.mkdir(parents=True);OUT.symlink_to(physical,target_is_directory=True);record['physical_output']=str(physical);record['output_storage']='NEW persistent BUILD volume; original R8/R9 host-backed attempts untouched';save();child=None;start=None;success=False

def cleanup():
 if child is not None and start is not None and guard.session_members(child.pid):record['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
 if not success:record.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup)
def interrupted(sig,frame):raise SystemExit(128+sig)
signal.signal(signal.SIGTERM,interrupted)
env={k:v for k,v in os.environ.items()if not k.startswith(('MTG_','PGO_'))and k not in ('LD_PRELOAD','MALLOC_CONF')};env.update(MTG_RSS_CAP_GB='3')

assert json.loads((PGO/'terminal-reviewed.json').read_text())['ready_for_coin_verification']
# Engine data read by the older checker must match the actual engine checkout exactly.
ENGINE_ROOT=PRIMARY/'.claude/worktrees/coin-menu-bound-codex'
assert sha(ROOT/'src/cards/data/cards.json')==sha(ENGINE_ROOT/'src/cards/data/cards.json')
for name in names:assert sha(DECK.parent/name)==sha(ENGINE_ROOT/'decks/Coin Flip'/name)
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
record.update(stage='COMPLETE_DEFAULT_8_GAME_WORKER_REQUIRES_STRICT_RAW_REVIEW',finished=now(),child_pid=None);success=True;save();print(json.dumps({'COMPLETE':True,'pid':os.getpid(),'games':8,'viewer_default_valve_positions':65536,'default_65536_viewer_gate_pass':False}),flush=True)
