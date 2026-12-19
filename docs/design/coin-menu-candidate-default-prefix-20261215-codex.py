"""One exact DEFAULT65536 prefix check of the frozen Coin menu candidate.
No game completion, invariant, quality or generation verdict. One small-lane worker.
"""
import atexit,datetime,hashlib,importlib.util,json,os,re,shutil,signal,subprocess,sys,time
from pathlib import Path
P=Path('/workspaces/MagicDeckTester');R=P/'.claude/worktrees/coin-menu-bound-codex'
O=P/'logs/Coin_Flip_generation/menu-8003-candidate-default-r1-20261215'
BUILD=P/'logs/Coin_Flip_generation/menu-bound-build-r1-20261215/receipt.json'
build=json.loads(BUILD.read_text());assert build['stage']=='COMPLETE_RELEASE_BUILD_REQUIRES_TESTS' and build['returncode']==0 and not build.get('guard_fired')
B=Path(build['images']['mtg']['path'])
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
G=1024**3
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
mem=lambda:{a.rstrip(':'):int(b)*1024 for a,b,*_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}
assert '--launch' in sys.argv and os.environ.get('MTG_LANE_SLOTS')=='1'
assert not O.exists()
assert sha(B)==build['images']['mtg']['sha256']
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=R,text=True).strip()=='f15a1ddeab641a56381863ca92fdc8dfbcd93fba'
assert not subprocess.check_output(['git','status','--porcelain','--','src','test','scripts'],cwd=R,text=True).strip()
assert sha(H)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
assert mem()['MemAvailable']>=10*G and mem()['SwapFree']>=10*G and shutil.disk_usage(P).free>=6*G
spec=importlib.util.spec_from_file_location('guard',H);guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
physical=P/'build/offmount/logs/Coin_Flip_generation'/O.name;assert not physical.exists();physical.mkdir(parents=True);O.symlink_to(physical,target_is_directory=True)
deck=R/'decks/Coin Flip/Coin Flip.cod';profile=deck.with_suffix('.profile.json')
control=P/'logs/Coin_Flip_generation/menu-8003-bounded-replay-20261215'
paths=[Path(__file__),BUILD,B,H,deck,profile,R/'src/cards/data/cards.json',control/'out.txt',control/'err.txt',P/'logs/Coin_Flip_generation/r7-runtime-invariants-20261215/protocol.jsonl']
r={'owner':'/root','pid':os.getpid(),'driver_starttime':Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19],'started':now(),'stage':'PREPARED','pins':{str(p):sha(p) for p in paths},'exception':'One short deterministic menu-memory diagnostic, one small-lane worker, DEFAULT65536 viewer valve (unset override), own2GiB and8GiB hostreserve; exactprefix only, no fullgame/pass/adoption','generation_ready':False,'snapshots':[],'peak_committed_bytes':0}
def save():
 q=O/'receipt.json.tmp';q.write_text(json.dumps(r,indent=2)+'\n');q.replace(O/'receipt.json')
child=None;start=None;done=False
def cleanup():
 if child is not None and start is not None and guard.session_members(child.pid):guard.signal_owned_session(child.pid,start,signal.SIGKILL)
 if not done:r.update(stage='DIAGNOSTIC_INTERRUPTED_PRESERVED',finished=now());save()
atexit.register(cleanup);signal.signal(signal.SIGTERM,lambda s,f:sys.exit(128+s))
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_')) and k not in ('LD_PRELOAD','MALLOC_CONF')}
env.update(MTG_RSS_CAP_GB='2',MTG_VIEWER_VALVE_DIAG='1',MTG_PLAY_STEP_TIMING='1')
assert 'MTG_VIEWER_PLAN_CAP_POSITIONS' not in env
cmd=[str(B),str(deck),'--claude-play','--seed','8003','--game-index','2','--max-turns','8','--reveal','6','--profile',str(profile),'--choices','1,0,0,0,0,0,0,18,0,0']
r.update(command=cmd,environment={k:v for k,v in env.items() if k.startswith('MTG_')});save()
r.update(source=build['trees']['src'],test=build['trees']['test'],physical_output=str(physical))
with (O/'out.txt').open('w') as out,(O/'err.txt').open('w') as err:
 child=subprocess.Popen(cmd,cwd=R,env=env,stdout=out,stderr=err,start_new_session=True)
 start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
 r.update(stage='RUNNING_PREFIX_DIAGNOSTIC',child_pid=child.pid,child_starttime=start);save();print(json.dumps({'READY':True,'pid':os.getpid(),'child_pid':child.pid,'start':start}),flush=True)
 while child.poll() is None:
  members=guard.session_members(child.pid);used=sum(x['rss_bytes']+x['swap_bytes'] for x in members);m=mem()
  r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable']);r['peak_committed_bytes']=max(used,r['peak_committed_bytes'])
  if used>2*G or m['MemAvailable']<8*G or m['SwapFree']<10*G or shutil.disk_usage(P).free<4*G:
   r.update(stage='DIAGNOSTIC_STOP_PRESERVED',stop_reason='bounded memory/resource diagnostic, NOT full-game failure or pass',members=members,stopped=now());save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();break
  save();time.sleep(.1)
 r.update(returncode=child.wait(),finished=now())
assert not guard.session_members(child.pid)
assert all(sha(Path(p))==h for p,h in r['pins'].items())
if r['stage']=='RUNNING_PREFIX_DIAGNOSTIC':r['stage']='PREFIX_DIAGNOSTIC_TERMINATED_REQUIRES_REVIEW'
if r['returncode']==70:
 body=(O/'out.txt').read_text().split('<<<CLAUDE_DECISION>>>',1)[1].split('<<<END_DECISION>>>',1)[0]
 decision=json.loads(body)
 old=json.loads((control/'out.txt').read_text().split('<<<CLAUDE_DECISION>>>',1)[1].split('<<<END_DECISION>>>',1)[0])
 assert (decision['turn'],decision['phase'],decision['me'],decision['opponent'])==(old['turn'],old['phase'],old['me'],old['opponent']), 'Prefix reached a different physical state'
 def ledger(path):
  tail=path.read_text().rsplit('[valve] KEPT/DROPPED ledger',1)[1]
  rows=re.findall(r'^\[valve\]\s+(KEEP|DROP)\s+(.+?)\s+kind=\d+.*?afford=(\d+)',tail,re.M)
  assert rows, 'Missing final valve ledger'
  return {name for status,name,afford in rows if status=='KEEP' and afford=='1'}
 required=ledger(control/'err.txt');retained=ledger(O/'err.txt')
 assert required<=retained, ('Lost affordable distinct card families',sorted(required-retained))
 r.update(physical_state_exact=True,required_distinct_affordable_cards=sorted(required),retained_distinct_affordable_cards=sorted(retained),plans_total=decision.get('plans_total'),plans_truncated=decision.get('plans_truncated'))
 r['decision_summary']={'type':decision.get('type'),'turn':decision.get('turn'),'offered_plans':len(decision.get('plans',[])),'plan_space':decision.get('plan_space')}
 r['default_65536_prefix_decision_returned']=True
 r['full_default_menu_pass']=False
 r['stage']='DEFAULT_PREFIX_RETURNED_REQUIRES_COVERAGE_REVIEW'
done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
