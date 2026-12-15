"""Read-only live landing/continuity audit. Verify the goal with a separate tool."""
import datetime,hashlib,json,subprocess,time,urllib.request
from pathlib import Path
root=Path('/workspaces/MagicDeckTester');rb=root/'build/scratch/claude-triple-fold/rb'

def read(p):
 for attempt in range(10):
  try:return json.loads(p.read_text())
  except json.JSONDecodeError:
   if attempt==9:raise
   time.sleep(.01)
r=read(root/'logs/CMC_Burn_mullgen/r5-shared-landing-20261215/receipt.json')
terminal=r['stage']=='RELEASE_AND_FULL_SMOKE_TERMINATED_REQUIRES_PARITY_AND_GT_REVIEW'
assert r['stage']=='RUNNING' or terminal
assert not r.get('guard_fired')
processes={}
for pid,start in {4019788:'67159635',4095203:'68170506',110960:'70658088',368258:'75674097',r['child_pid']:r['child_starttime']}.items():
 p=Path(f'/proc/{pid}/stat');s=p.read_text().split(') ',1)[1].split() if p.exists() else None
 if (terminal and pid in (368258,r['child_pid'])) or (pid==r['child_pid'] and r['phase'] in r.get('phases',{})):
  assert s is None or s[19]!=start or s[0]=='Z'
  processes[str(pid)]={'expected_retired':True,'starttime':start}
 else:
  assert s and s[19]==start and s[0]!='Z'
  processes[str(pid)]={'live':True,'starttime':start}
now=datetime.datetime.now(datetime.timezone.utc)
a=read(rb/'observer-poll-20261214-1705-heartbeat.json');b=read(rb/'standby-direct-observer-20261214-1745-heartbeat.json')
assert (now-datetime.datetime.fromisoformat(a['observed'])).total_seconds()<60
assert (now-datetime.datetime.fromisoformat(b['observed_at'])).total_seconds()<60
git=lambda *args:subprocess.check_output(['git',*args],cwd=root,text=True).strip()
assert not git('status','--porcelain','--','src','scripts','test')
assert {k:git('rev-parse','HEAD:'+k) for k in r['trees']}==r['trees']
assert not git('status','--porcelain','--','references')
protected=read(rb/'cmc-primary-protected-before-landing-20261215.json')
assert all(hashlib.sha256((root/p).read_bytes()).hexdigest()==h for p,h in protected.items())
record={'checked':now.isoformat(),'owner':'/root','goal':'separate tool check required','processes':processes,
        'root_timer_fire':a['last_fire'],'standby_timer_fire':b['last_fire'],
        'primary_trees':r['trees'],'protected_files_exact':True,'primary_references_clean':True,
        'viewer_http':urllib.request.urlopen('http://localhost:8081',timeout=5).status,
        'stage':r['stage'],'phase':r['phase'],'memory_bytes':r.get('committed_bytes'),
        'peak_bytes':r['peak_committed_bytes'],'host_available_bytes':r.get('host_available_bytes'),
        'host_disk_free_bytes':r.get('host_disk_free_bytes'),'completion_cell':1366,'exec_session':16953,
        'reference_scan_completion_cell':1367,'reference_scan_session':38791,'closed_host_wake_guarantee':False}
with (rb/'codex-root-ownership-checks.jsonl').open('a') as f:f.write(json.dumps(record)+'\n')
print(json.dumps({k:v for k,v in record.items() if k!='processes'},indent=2))
