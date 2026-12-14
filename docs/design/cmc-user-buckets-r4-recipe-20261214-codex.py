"""R4 user-directed K17 bucket recipe; original K24 journals preserved on host. Each phase explicit."""
from pathlib import Path
import argparse,atexit,datetime,fcntl,hashlib,importlib.util,json,os,shutil,signal,subprocess,time
ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex');BASE=Path(__file__).parent
PGO=Path('/workspaces/MagicDeckTester/build/scratch/coin-runtime-readiness-20261214/guarded-pgo-r4-fallback-big')
HELPER=Path('/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py')
LOCK=Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock');GIB=1024**3;CAP=14*GIB;RESERVE=4*GIB;SWAP_RESERVE=10*GIB;DISK_RESERVE=4*GIB;DISK_ADMIT=6*GIB
RETIRED=ROOT/'logs/CMC_Burn_mullgen/r3-k24-intentional-retirement-20261214'
RETIRED_INDEX_SHA='958d5f43973370534e052e6e3587168b77e7d64bcc3868a72897ebdc8d87edd9'
SOURCE='c9aec00fb0c0af967049a904d9ab6256edc08f6b';TEST='0d3eef11ffbac83c515f868f3af1ec8789eb1d2a'
parser=argparse.ArgumentParser();parser.add_argument('deck',choices=['CMC Burn','Donate']);parser.add_argument('phase',choices=['settings','scout','generate']);parser.add_argument('--launch',action='store_true');args=parser.parse_args()
assert args.deck=='CMC Burn','This reviewed recipe is only for the user-directed CMC merge'
if not args.launch:print('PREPARED_NOT_LAUNCHED: matching PGO terminal, actual alone box and explicit phase launch required; inspect settings/K/scout before canonical fast generation');raise SystemExit(0)
OUT=BASE/args.deck.replace(' ','_')/args.phase;OUT.mkdir(parents=True,exist_ok=True);assert not(OUT/'receipt.json').exists(),'Immutable attempt; do not overwrite prior phase'
DECK=ROOT/'decks'/args.deck/(args.deck+'.cod');PROFILE=DECK.with_suffix('.profile.json');VALUE=DECK.with_suffix('.value.json');POLICY=DECK.with_suffix('.buckets.json')
def sha(p):
 with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def git(*a):return subprocess.check_output(['git',*a],cwd=ROOT,text=True).strip()
def now():return datetime.datetime.now(datetime.timezone.utc).isoformat()
def mem():return {a.rstrip(':'):int(b)*1024 for a,b,*_ in [l.split()for l in Path('/proc/meminfo').read_text().splitlines()]}
spec=importlib.util.spec_from_file_location('artifact_session_guard',HELPER);guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
pgo=json.loads((PGO/'receipt.json').read_text());assert pgo['stage']=='COMPLETE_FROZEN_PGO' and pgo['source']==SOURCE and pgo['test']==TEST
binaries={name:ROOT/'build/PGO'/name for name in ('mtg','mtg-analyze')}
for name,p in binaries.items():assert sha(p)==pgo['binaries'][name]['sha256']
assert(ROOT/'build/PGO/SRC_TREE').read_text().strip()==SOURCE
assert not VALUE.exists(),'This workflow must not introduce or use a value sidecar unexpectedly'
assert sha(RETIRED/'bank-index.json')==RETIRED_INDEX_SHA
assert json.loads((RETIRED/'bank-index.json').read_text())['complete_verified'] is True
assert RETIRED.stat().st_dev==ROOT.stat().st_dev
policy=json.loads(POLICY.read_text());expected_groups=[{'Autochthon Wurm','Emrakul, the Aeons Torn','Shadow of Mortality','Earthquake Dragon'},{'Mountain','Stomping Ground','Sacred Foundry','Blood Crypt'},{"Ziatora's Proving Ground",'Savai Triome'}]
assert [set(g['cards']) for g in policy['merge']]==expected_groups and all(g['why'] for g in policy['merge'])
profile_before=json.loads(PROFILE.read_text());shutil.copy2(PROFILE,OUT/'baseline-profile.before.json')
if args.phase!='settings':
 vp=profile_before.get('value_play',{});assert all(type(vp.get(k))is int and vp[k]>0 for k in ('mull_gen_depth','mull_gen_budget_ms','expected_buckets')),'Measured settings/K required'
paths=[Path(__file__),HELPER,DECK,POLICY,RETIRED/'bank-index.json',ROOT/'src/cards/data/cards.json',*binaries.values()]
if args.phase!='settings':paths.append(PROFILE)
pins={str(p):sha(p)for p in paths};script_tree=git('rev-parse','HEAD:scripts')
assert script_tree=='cc85d3c2546dd9365c53839b43aa6c0834a24f52'
if args.phase!='settings':assert profile_before['value_play']['expected_buckets']==17,'Expected actual user-directed K17 discovery'
def sibling_hashes():return {p.name:sha(p)for p in DECK.parent.iterdir()if p.is_file()}
def checked_scout():
 if args.phase!='generate':return
 scout=json.loads((OUT.parent/'scout/receipt.json').read_text())
 assert scout['stage']=='COMPLETE_SCOUT','Inspect completed scout before explicit generation launch'
 assert all(scout[k]==v for k,v in {'deck':args.deck,'source':SOURCE,'test':TEST,'script_tree':script_tree,'pins':pins}.items()),'Scout/current generation input mismatch'
 assert scout['deck_sibling_hashes']==sibling_hashes(),'Deck inventory changed after scout; preserve and inspect before generation'
checked_scout()
record={'owner':'/root','pid':os.getpid(),'started':now(),'deck':args.deck,'phase':args.phase,'source':SOURCE,'test':TEST,'script_tree':script_tree,'pins':pins,'stage':'WAITING_BIG','scope':'explicit serial alone-box settings/K, recommend scout, or canonical fast generation plus adoption; no generation auto-launch after scout','peak_committed_bytes':0,'session_cap_bytes':CAP,'host_reserve_bytes':RESERVE,'host_disk_reserve_bytes':DISK_RESERVE,'host_disk_admission_bytes':DISK_ADMIT,'journal_location':'canonical host-drive deck folder','retired_host_bank':str(RETIRED),'policy_sha256':sha(POLICY),'expected_K':17}
def save():(OUT/'receipt.json').write_text(json.dumps(record,indent=2)+'\n')
def frozen(require_scout=True):
 assert git('rev-parse','HEAD:src')==SOURCE and git('rev-parse','HEAD:test')==TEST and git('rev-parse','HEAD:scripts')==script_tree
 assert not git('status','--porcelain','--','src','test','scripts')
 for p,h in pins.items():assert sha(Path(p))==h,p
 assert(ROOT/'build/PGO/SRC_TREE').read_text().strip()==SOURCE
 assert not VALUE.exists()
 if require_scout:checked_scout()
def foreign_work(owned_sid=None):
 result=[]
 for p in Path('/proc').iterdir():
  if not p.name.isdigit():continue
  try:
   stat=(p/'stat').read_text().split(') ',1)[1].split();comm=(p/'comm').read_text().strip()
   if stat[0]=='Z' or int(stat[3])==owned_sid:continue
   if comm.startswith('mtg')or comm in ('cc1plus','lto1','lto-wrapper','ninja'):result.append({'pid':int(p.name),'comm':comm,'sid':int(stat[3]),'starttime':stat[19]})
  except(FileNotFoundError,ProcessLookupError):pass
 return result
frozen();save();child=None;start=None;done=False

def cleanup():
 if not done and child is not None and start is not None:record['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
 if not done:record.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup)
def interrupted(sig,frame):raise SystemExit(128+sig)
signal.signal(signal.SIGTERM,interrupted)
print(json.dumps({'READY':True,'pid':os.getpid(),'stage':record['stage'],'deck':args.deck,'phase':args.phase}),flush=True)
with LOCK.open('a')as lock:
 while True:
  try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
  except BlockingIOError:time.sleep(1);continue
  other=foreign_work();m=mem()
  if not other and m['MemAvailable']>=CAP+RESERVE and m['SwapFree']>=SWAP_RESERVE and shutil.disk_usage(ROOT).free>=DISK_ADMIT:break
  fcntl.flock(lock,fcntl.LOCK_UN);record.update(stage='WAITING_ALONE_AND_MEMORY',foreign_work=other,host_disk_free_bytes=shutil.disk_usage(ROOT).free,updated=now());save();time.sleep(2)
 frozen();record['alone_admission']=now();record['actual_nproc']=int(subprocess.check_output(['nproc'],text=True))
 commands={'settings':['python3','scripts/mullgen_finalize.py',str(DECK.relative_to(ROOT)),'--write'],
           'scout':[str(binaries['mtg-analyze']),str(DECK.relative_to(ROOT)),'--cards-json','src/cards/data/cards.json','--gen-mulligan','recommend'],
           'generate':['bash','scripts/mullgen.sh','run',str(DECK.parent.relative_to(ROOT)),'fast']}
 command=commands[args.phase];env={k:v for k,v in os.environ.items()if not k.startswith(('MTG_','PGO_','MULLGEN_','KM_','H_'))and k not in ('LD_PRELOAD','MALLOC_CONF')}
 env.update(MTG_RSS_CAP_GB='14',MTG_BUILD_JOBS='1',MTG_PGO_REQUIRE='1',MTG_BIN=str(binaries['mtg']),MTG_ANALYZE_BIN=str(binaries['mtg-analyze']))
 record.update(stage='RUNNING_'+args.phase.upper(),command=command,environment={k:v for k,v in env.items()if k.startswith(('MTG_','PGO_','MULLGEN_','KM_','H_'))});save()
 with(OUT/'phase.log').open('w')as log:
  child=subprocess.Popen(command,cwd=ROOT,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True);start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19];record.update(child_pid=child.pid,child_starttime=start);save();print(json.dumps({'CHILD_READY':True,'pid':child.pid,'command':command}),flush=True)
  while child.poll()is None:
   members=guard.session_members(child.pid);committed=sum(x['rss_bytes']+x['swap_bytes']for x in members);m=mem();other=foreign_work(child.pid)
   record.update(last_observed=now(),members=members,committed_bytes=committed,host_available_bytes=m['MemAvailable'],host_disk_free_bytes=shutil.disk_usage(ROOT).free);record['peak_committed_bytes']=max(record['peak_committed_bytes'],committed)
   if committed>CAP or m['MemAvailable']<RESERVE or m['SwapFree']<SWAP_RESERVE or record['host_disk_free_bytes']<DISK_RESERVE or other:
    record.update(stage='GUARD_STOP_PRESERVE',foreign_work=other,guard_fired=now());save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();raise RuntimeError('Own memory/host reserve/free disk or foreign work invalidates alone-box phase; preserve journals; no automatic retry')
   save();time.sleep(.5)
  rc=child.wait()
 remaining=guard.session_members(child.pid)
 if remaining:
  record['unexpected_remaining_members']=remaining;save();raise RuntimeError('Owned session outlived leader; preserve attempt and do not report completion')
 record.update(returncode=rc,finished=now());assert rc==0,'Inspect actual stage failure, preserve all journals'
 # Generation intentionally creates new deck siblings. Recheck immutable inputs
 # without asserting that the successful generation left the scout inventory intact.
 frozen(require_scout=False)
 profile_after=json.loads(PROFILE.read_text())
 if args.phase=='settings':
  allowed={'mull_gen_depth','mull_gen_budget_ms','expected_buckets'}
  def without_gen(p):
   x=json.loads(json.dumps(p));vp=x.get('value_play',{});vp={k:v for k,v in vp.items()if k not in allowed}
   if vp:x['value_play']=vp
   else:x.pop('value_play',None)
   return x
  assert without_gen(profile_before)==without_gen(profile_after),'Unexpected play policy change'
  vp=profile_after['value_play'];assert all(type(vp.get(k))is int and vp[k]>0 for k in allowed)
  assert vp['expected_buckets']==17,'Measured discovery did not produce reviewed K17'
  record['measured_contract']={k:vp[k]for k in allowed};record['profile_after_sha256']=sha(PROFILE)
 stage='CANONICAL_GENERATE_RETURNED_ZERO_REQUIRES_EVIDENCE_REVIEW' if args.phase=='generate' else 'COMPLETE_'+args.phase.upper()
 record.update(stage=stage,deck_sibling_hashes=sibling_hashes())
 if args.phase=='generate':record['evidence_review_required']='Inspect actual keep/bottom A/B, artifact and regression outputs; canonical zero is not itself regression/GT PASS'
 done=True;save();print(json.dumps({k:v for k,v in record.items()if k not in ('pins','members')}),flush=True)
