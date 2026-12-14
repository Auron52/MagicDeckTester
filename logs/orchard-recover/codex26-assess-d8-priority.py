import datetime,json,os,time,hashlib
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');D=S/'codex26-d8-all-slower';W=Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude')
jobs={j['name']:j for j in json.loads((D/'manifest.json').read_text())['jobs']};req=json.loads((S/'codex26-d8-all-slower-requirements.json').read_text());bank=[]
for name,j in jobs.items():
 p=D/'w'/(name+'.wins')
 if p.exists():
  a=[x.split() for x in p.read_text().splitlines() if x.strip()]
  if a:
   assert len(a)==1 and len(a[0])==3 and int(a[0][0])==j['game_index'];t=int(a[0][1]);assert t==-1 or 0<t<=8
   bank.append({'job':name,'seed':j['seed'],'full_game_index':j['game_index'],'turn':t,'required_turn':req[name]['required_turn'],'recovered':0<t<=req[name]['required_turn'],'sha256':hashlib.sha256(p.read_bytes()).hexdigest()})
heartbeat=(W/'logs/batch/heartbeat.txt').read_text();running=[]
for line in heartbeat.splitlines():
 if line.startswith('#') or '[RUNNING]' not in line:continue
 name=line.split()[-2];assert name in jobs
 running.append({'job':name,'already_completed_since_heartbeat':name in {x['job'] for x in bank},'job_spec':jobs[name],'old_target':req[name]['required_turn'],'aliases':[{k:a[k] for k in ['origin','row','candidate','reference','old_turn','new_turn','searched']} for a in req[name]['aliases']],'heartbeat_duration':line})
def ticks():
 d={}
 for p in (Path('/proc/157167/task')).iterdir():
  a=(p/'stat').read_text().split(') ',1)[1].split();d[int(p.name)]={'state':a[0],'cpu_ticks':int(a[11])+int(a[12])}
 return d
before=ticks();time.sleep(2);after=ticks();rate=os.sysconf('SC_CLK_TCK')
progress={str(t):{'before':before[t],'after':v,'cpu_seconds_delta':(v['cpu_ticks']-before[t]['cpu_ticks'])/rate,'total_cpu_seconds':v['cpu_ticks']/rate} for t,v in after.items() if t in before}
r={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'status':'READ_ONLY_PRIORITY_ASSESSMENT_NO_RUN_CHANGE','banked':len(bank),'required_jobs':246,'bank':bank,'running_from_latest_heartbeat':running,'heartbeat_mtime_utc':datetime.datetime.fromtimestamp((W/'logs/batch/heartbeat.txt').stat().st_mtime,datetime.timezone.utc).isoformat(),'current_thread_cpu_observation_2_seconds':progress,'live_memory':json.loads((D/'memory.jsonl').read_text().splitlines()[-1]),'limits':'No d8 time/work caps, no automatic stop/retry, process/source unchanged; early rows cannot bound remainder','assessment':'Three workers actively consume CPU; no hang/starvation inferred. D8 remains a recovery diagnostic and cannot repair heldout+13 or zero folded duplicates/positive branching. Digest-only proof supplies recovery outcome rather than full action-line diagnosis. If artifact priority supersedes this still-incomplete diagnostic after root PGO, intentional retirement can preserve all banked prefix/indices as INCOMPLETE rather than failure; no stop authorized/performed by this audit.'}
p=S/'codex26-d8-all-slower-priority-assessment.json';p.write_text(json.dumps(r,indent=1)+'\n');(W/'logs/orchard-recover'/p.name).write_bytes(p.read_bytes());print(json.dumps({k:v for k,v in r.items() if k not in ('bank',)},indent=1))
