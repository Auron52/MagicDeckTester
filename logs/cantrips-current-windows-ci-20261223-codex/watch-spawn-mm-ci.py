"""Own an already-pushed exact-head Windows CI run; no Git mutations."""
import datetime,hashlib,json,os,subprocess,sys,time
from pathlib import Path
primary=Path('/workspaces/MagicDeckTester');root=primary/'.claude/worktrees/cantrips-convergence-20261222-codex';out=primary/'build/scratch/cantrips-analysis-20261222/convergence-reorder'
head=sys.argv[1];branch=sys.argv[2]
assert len(head)==40 and branch=='wip/cantrips-convergence-20261222-codex'
assert not (out/'spawn-mm-windows-ci.pid').exists()
(out/'spawn-mm-windows-ci.pid').write_text(str(os.getpid())+'\n')
def gh(*args):return subprocess.check_output(['gh',*args],cwd=root,text=True)
run_id=None
for attempt in range(12):
 runs=json.loads(gh('run','list','--branch',branch,'--event','push','--limit','8','--json','databaseId,headSha,status,workflowName'))
 matches=[r for r in runs if r['headSha']==head and r['workflowName']=='build']
 assert len(matches)<=1,matches
 if matches:run_id=matches[0]['databaseId'];break
 time.sleep(10)
assert run_id,'No exact-head Windows run discovered; owner must inspect; never claim CI result.'
start={'run_id':run_id,'head':head,'branch':branch,'started_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'pid':os.getpid(),'scope':'Spawn-MM repair source4dd8/teste7b; all10 fresh checks including full5484 baseline/default/allfourON PASS. Historical negatives and API corrections retained separately; no adoption/full-convergence claim.'}
(out/'spawn-mm-windows-ci.STARTED.json').write_text(json.dumps(start,indent=2)+'\n');print(json.dumps(start),flush=True)
rc=subprocess.run(['gh','run','watch',str(run_id),'--interval','60','--exit-status'],cwd=root).returncode
(out/'spawn-mm-windows-ci.rc').write_text(str(rc)+'\n')
status=json.loads(gh('run','view',str(run_id),'--json','status,conclusion,headSha,jobs,url'))
assert status['headSha']==head
(out/'spawn-mm-windows-ci.status.json').write_text(json.dumps(status,indent=2)+'\n')
if status['conclusion']=='failure':
 log=out/'spawn-mm-windows-ci.failed.log';log.write_text(gh('run','view',str(run_id),'--log-failed'))
receipt=dict(start,watch_rc=rc,status=status['status'],conclusion=status['conclusion'],url=status['url'],status_sha256=hashlib.sha256((out/'spawn-mm-windows-ci.status.json').read_bytes()).hexdigest())
(out/'spawn-mm-windows-ci.receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt),flush=True)
raise SystemExit(rc)
