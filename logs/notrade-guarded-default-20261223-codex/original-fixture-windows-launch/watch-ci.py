from pathlib import Path
import datetime,hashlib,json,os,subprocess,time
s=Path(__file__).resolve().parent
st=json.loads((s/'STAGED.json').read_text());stage_sha=hashlib.sha256((s/'STAGED.json').read_bytes()).hexdigest()
def utc():return datetime.datetime.now(datetime.timezone.utc).isoformat()
def write(name,item):
 with (s/name).open('x') as f:json.dump(item,f,indent=2);f.write('\n')
def invoke(name,argv):
 with (s/(name+'.stdout')).open('x') as out,(s/(name+'.stderr')).open('x') as err:
  p=subprocess.Popen(argv,stdout=out,stderr=err)
  write(name+'.STARTED.json',dict(pid=p.pid,parent_pid=os.getpid(),utc=utc(),argv=argv,stage_sha256=stage_sha))
  rc=p.wait()
 write(name+'.EXIT.json',dict(pid=p.pid,parent_pid=os.getpid(),utc=utc(),exit_code=rc,argv=argv,stage_sha256=stage_sha))
 return rc
write('HOST_STARTED.json',dict(pid=os.getpid(),utc=utc(),stage_sha256=stage_sha))
for attempt in range(100000):
 name='metadata-'+str(attempt).zfill(5)
 rc=invoke(name,['gh','run','view',str(st['run_id']),'--json','databaseId,headSha,status,conclusion,createdAt,updatedAt,jobs,url'])
 if rc==0:
  meta=json.loads((s/(name+'.stdout')).read_text())
  assert meta['headSha']==st['head'],meta
  (s/'LAST-STATUS.json').write_text(json.dumps(dict(utc=utc(),actual_attempt=name,metadata=meta),indent=2)+'\n')
  if meta['status']=='completed':break
 time.sleep(30)
else:raise RuntimeError('No terminal CI status')
terminal_attempt=name
for attempt in range(100000):
 name='logs-'+str(attempt).zfill(5)
 if invoke(name,['gh','run','view',str(st['run_id']),'--log'])==0:break
 time.sleep(30)
else:raise RuntimeError('No completed CI logs')
write('HOST_COMPLETE.json',dict(pid=os.getpid(),utc=utc(),exit_code=0,ci_conclusion=meta['conclusion'],metadata_attempt=terminal_attempt,logs_attempt=name,stage_sha256=stage_sha,status='TERMINAL_CI_CAPTURED_NOT_A_PASS_CERTIFICATE',notice='Original and probe diagnostic negatives expected; ROOT must interpret actual test logs.'))
