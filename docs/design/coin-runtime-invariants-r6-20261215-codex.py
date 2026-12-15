"""Forward scalar protocol sweep; official source82 PGO required, original R5 preserved."""
from pathlib import Path
import atexit,datetime,hashlib,importlib.util,json,os,shutil,signal,subprocess,sys,time
ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-forward-readiness-codex');PRIMARY=Path('/workspaces/MagicDeckTester');OUT=PRIMARY/'logs/Coin_Flip_generation/r6-runtime-invariants-20261215'
PGO=PRIMARY/'logs/Coin_Flip_generation/r6-current-source-pgo-20261215';ENGINE=PGO/'mtg'
HELPER=Path('/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py')
SOURCE='82fe9c4cabdb79991b4363ecc66f38fd036751fb';TEST='b1d427ac9b5a50d8934e7f5fdfe1d1e3920c482c';GIB=1024**3
CAP=3*GIB;RESERVE=8*GIB;SWAP_RESERVE=10*GIB
DECK=ROOT/'decks/Coin Flip/Coin Flip.cod';PROFILE=DECK.with_suffix('.profile.json')
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def git(*a):return subprocess.check_output(['git',*a],cwd=ROOT,text=True).strip()
def now():return datetime.datetime.now(datetime.timezone.utc).isoformat()
def mem():return {a.rstrip(':'):int(b)*1024 for a,b,*_ in [l.split()for l in Path('/proc/meminfo').read_text().splitlines()]}
if '--launch' not in sys.argv:
 print('PREPARED_NOT_LAUNCHED: requires COMPLETE_CURRENT_SOURCE_PGO receipt; corrected8 unique seeds, scalar decisions, finite selected-batch budget, three deterministic prefix rechecks per game');sys.exit(0)
assert not OUT.exists(), 'Immutable attempt; inspect failures before recovery'
OUT.mkdir(parents=True)
pgo=json.loads((PGO/'receipt.json').read_text());assert pgo['stage']=='COMPLETE_CURRENT_SOURCE_PGO' and pgo['trees']['src']==SOURCE and pgo['trees']['test']==TEST
assert sha(ENGINE)==pgo['binaries']['mtg']['sha256']
paths=[Path(__file__),HELPER,ENGINE,ROOT/'scripts/play_invariants.py',ROOT/'scripts/test_play_invariants.py',ROOT/'src/cards/data/cards.json']+[p for p in DECK.parent.iterdir()if p.is_file()]
pins={str(p):sha(p)for p in paths};names=sorted(p.name for p in DECK.parent.iterdir()if p.is_file())
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
def load(name,path):
 s=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m
check=load('coin_check',ROOT/'scripts/play_invariants.py');guard=load('coin_session_guard',HELPER);check.BIN=ENGINE
record={'owner':'/root','pid':os.getpid(),'driver_starttime':Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19],'started':now(),'source':SOURCE,'test':TEST,'pins':pins,'stage':'PREFLIGHT','engine':str(ENGINE),'completed_games':[],'scope':'full corrected8-game scalar invariant walk; 7001..7004 and8001..8004, global gi0..3; selected finite coin batch credits, deterministic prefix samples; no quality/adoption/generation claim','peak_committed_bytes':0}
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
frozen();save();child=None;start=None;success=False

def cleanup():
 if child is not None and start is not None and guard.session_members(child.pid):record['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
 if not success:record.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup)
def interrupted(sig,frame):raise SystemExit(128+sig)
signal.signal(signal.SIGTERM,interrupted)
env={k:v for k,v in os.environ.items()if not k.startswith(('MTG_','PGO_'))and k not in ('LD_PRELOAD','MALLOC_CONF')};env['MTG_RSS_CAP_GB']='3'

def invoke(deck,profile,seed,gi,max_turns,reveal,choices):
 global child,start
 command=[str(ENGINE),str(deck),'--claude-play','--seed',str(seed),'--game-index',str(gi),'--max-turns',str(max_turns),'--reveal',str(reveal),'--profile',str(profile),'--choices',','.join(map(str,choices))]
 record.update(stage='RUNNING_SCALAR_PROTOCOL',current_seed=seed,current_gi=gi,prefix_length=len(choices),choices=choices,step_started=now());save()
 with(OUT/'current.stdout').open('w')as so,(OUT/'current.stderr').open('w')as se:
  child=subprocess.Popen(command,cwd=ROOT,env=env,stdout=so,stderr=se,start_new_session=True);start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19];record.update(child_pid=child.pid,child_starttime=start);save()
  while child.poll()is None:
   members=guard.session_members(child.pid);committed=sum(x['rss_bytes']+x['swap_bytes']for x in members);m=mem();record['peak_committed_bytes']=max(committed,record['peak_committed_bytes'])
   record.update(last_observed=now(),committed_bytes=committed,host_available_bytes=m['MemAvailable']);save()
   if committed>CAP or m['MemAvailable']<RESERVE or m['SwapFree']<SWAP_RESERVE or shutil.disk_usage(PRIMARY).free<4*GIB:
    record.update(stage='RESOURCE_GUARD_STOP',guard_fired=now(),members=members);save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();raise RuntimeError('own session or conservative host reserve; no retry')
   try:child.wait(timeout=.25)
   except subprocess.TimeoutExpired:pass
  rc=child.wait()
 body=(OUT/'current.stdout').read_text();stderr=(OUT/'current.stderr').read_text()
 with(OUT/'protocol.jsonl').open('a')as f:f.write(json.dumps({'utc':now(),'seed':seed,'gi':gi,'choices':choices,'rc':rc,'stdout':body,'stderr':stderr})+'\n')
 record.update(last_step_finished=now(),last_returncode=rc,child_pid=None);save();child=None;start=None
 return rc,body
check.invoke=invoke
print(json.dumps({'READY':True,'pid':os.getpid(),'engine':str(ENGINE)}),flush=True)
for base in (7001,8001):
 for gi in range(4):
  frozen();result=check.drive_game(str(DECK),str(PROFILE),base+gi,gi,8,6);frozen();record['completed_games'].append(result);save();print(json.dumps({'GAME_COMPLETE':{k:result[k]for k in ('seed','gi','decisions','ordinary_decisions','batch_decisions','flags')}}),flush=True)
  assert not result['flags'],'Inspect full protocol/result; no automatic retry'
frozen();assert len(record['completed_games'])==8
record.update(stage='COMPLETE_CORRECTED_8_GAME_INVARIANTS',finished=now());success=True;save();print(json.dumps({'COMPLETE':True,'pid':os.getpid(),'games':8}),flush=True)
