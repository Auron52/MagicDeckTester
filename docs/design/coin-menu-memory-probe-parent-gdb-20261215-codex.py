"""One exact prefix diagnostic; capture stacks then stop before the preserved scalar cap.
No game completion, invariant, quality or generation verdict. One small-lane worker.
"""
import atexit,datetime,hashlib,importlib.util,json,os,shutil,signal,subprocess,sys,time
from pathlib import Path
P=Path('/workspaces/MagicDeckTester');R=P/'.claude/worktrees/coin-forward-readiness-codex'
O=P/'logs/Coin_Flip_generation/menu-8003-memory-probe-parent-gdb-20261215'
B=P/'logs/Coin_Flip_generation/r6-current-source-pgo-20261215/mtg'
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
G=1024**3
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
mem=lambda:{a.rstrip(':'):int(b)*1024 for a,b,*_ in (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}
assert '--launch' in sys.argv and os.environ.get('MTG_LANE_SLOTS')=='1'
assert not O.exists()
assert sha(B)=='b1dd92c0ff65aec518c5fc89b4334b5552ecbba5dfdaa7fcd7203e90cbe2b16d'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=R,text=True).strip()=='82fe9c4cabdb79991b4363ecc66f38fd036751fb'
assert mem()['MemAvailable']>=10*G and mem()['SwapFree']>=10*G
spec=importlib.util.spec_from_file_location('guard',H);guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
O.mkdir(parents=True)
deck=R/'decks/Coin Flip/Coin Flip.cod';profile=deck.with_suffix('.profile.json')
paths=[Path(__file__),B,H,deck,profile,P/'logs/Coin_Flip_generation/r7-runtime-invariants-20261215/protocol.jsonl']
r={'owner':'/root','pid':os.getpid(),'driver_starttime':Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19],'started':now(),'stage':'PREPARED','pins':{str(p):sha(p) for p in paths},'exception':'One short deterministic menu-memory diagnostic, one small-lane worker, gdb parent stack capture via owned inferior SIGINT at1GiB; emergency stop at1.5GiB; no scalar retry or pass','generation_ready':False,'snapshots':[],'peak_committed_bytes':0}
def save():
 q=O/'receipt.json.tmp';q.write_text(json.dumps(r,indent=2)+'\n');q.replace(O/'receipt.json')
child=None;start=None;done=False
def cleanup():
 if child is not None and start is not None and guard.session_members(child.pid):guard.signal_owned_session(child.pid,start,signal.SIGKILL)
 if not done:r.update(stage='DIAGNOSTIC_INTERRUPTED_PRESERVED',finished=now());save()
atexit.register(cleanup);signal.signal(signal.SIGTERM,lambda s,f:sys.exit(128+s))
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_')) and k not in ('LD_PRELOAD','MALLOC_CONF')}
env.update(MTG_RSS_CAP_GB='2',MTG_VIEWER_VALVE_DIAG='1',MTG_PLAY_STEP_TIMING='1')
cmd=[str(B),str(deck),'--claude-play','--seed','8003','--game-index','2','--max-turns','8','--reveal','6','--profile',str(profile),'--choices','1,0,0,0,0,0,0,18,0,0']
cmd=['gdb','-q','-batch','-ex','set debuginfod enabled off','-ex','set pagination off','-ex','set confirm off','-ex','run','-ex','thread apply all bt 35','--args']+cmd
r.update(command=cmd,environment={k:v for k,v in env.items() if k.startswith('MTG_')});save()
with (O/'out.txt').open('w') as out,(O/'err.txt').open('w') as err:
 child=subprocess.Popen(cmd,cwd=R,env=env,stdout=out,stderr=err,start_new_session=True)
 start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
 r.update(stage='RUNNING_PREFIX_DIAGNOSTIC',child_pid=child.pid,child_starttime=start);save();print(json.dumps({'READY':True,'pid':os.getpid(),'child_pid':child.pid,'start':start}),flush=True)
 while child.poll() is None:
  members=guard.session_members(child.pid);used=sum(x['rss_bytes']+x['swap_bytes'] for x in members);m=mem()
  r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable']);r['peak_committed_bytes']=max(used,r['peak_committed_bytes'])
  if used>int(1.5*G) or m['MemAvailable']<8*G or m['SwapFree']<10*G or shutil.disk_usage(P).free<4*G:
   r.update(stage='DIAGNOSTIC_STOP_PRESERVED',stop_reason='bounded memory/resource diagnostic, NOT full-game failure or pass',members=members,stopped=now());save();guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait();break
  if used>=G and not r['snapshots']:
   inferiors=[x for x in members if x['pid']!=child.pid and Path(f"/proc/{x['pid']}/exe").resolve()==B.resolve()]
   assert len(inferiors)==1,inferiors
   inferior=inferiors[0]
   fd=os.pidfd_open(inferior['pid'])
   try:
    fields=Path(f"/proc/{inferior['pid']}/stat").read_text().split(') ',1)[1].split()
    assert fields[19]==inferior['starttime'] and int(fields[3])==child.pid
    signal.pidfd_send_signal(fd,signal.SIGINT)
   finally:os.close(fd)
   r['snapshots'].append({'threshold_bytes':G,'observed_bytes':used,'utc':now(),'inferior':inferior,'method':'parent gdb batch, SIGINT owned inferior then bt; no attach-permission workaround'})
   save()
  save();time.sleep(.1)
 r.update(returncode=child.wait(),finished=now())
assert not guard.session_members(child.pid)
assert all(sha(Path(p))==h for p,h in r['pins'].items())
if r['stage']=='RUNNING_PREFIX_DIAGNOSTIC':r['stage']='PREFIX_DIAGNOSTIC_TERMINATED_REQUIRES_REVIEW'
done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
