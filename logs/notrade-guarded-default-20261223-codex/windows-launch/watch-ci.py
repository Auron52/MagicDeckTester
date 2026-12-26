from pathlib import Path
import datetime,hashlib,json,os,subprocess
stage=Path(__file__).resolve().parent
st=json.loads((stage/'STAGED.json').read_text());stage_sha=hashlib.sha256((stage/'STAGED.json').read_bytes()).hexdigest()
def write(name,item):
 with (stage/name).open('x') as f:json.dump(item,f,indent=2);f.write('\n')
def utc():return datetime.datetime.now(datetime.timezone.utc).isoformat()
write('HOST_STARTED.json',dict(pid=os.getpid(),utc=utc(),stage_sha256=stage_sha))
commands=[('watch',['gh','run','watch',str(st['run_id']),'--exit-status','--interval','30']),('metadata',['gh','run','view',str(st['run_id']),'--json','databaseId,headSha,status,conclusion,createdAt,updatedAt,jobs,url']),('logs',['gh','run','view',str(st['run_id']),'--log'])]
results=[]
for name,argv in commands:
 with (stage/(name+'.stdout')).open('x') as out,(stage/(name+'.stderr')).open('x') as err:
  child=subprocess.Popen(argv,stdout=out,stderr=err)
  write(name+'.STARTED.json',dict(pid=child.pid,parent_pid=os.getpid(),utc=utc(),argv=argv,stage_sha256=stage_sha))
  rc=child.wait()
 row=dict(pid=child.pid,parent_pid=os.getpid(),utc=utc(),exit_code=rc,argv=argv,stage_sha256=stage_sha);write(name+'.EXIT.json',row);results.append(row)
status=0 if all(item['exit_code']==0 for item in results) else 1
if results[1]['exit_code']==0:
 meta=json.loads((stage/'metadata.stdout').read_text())
 if meta['headSha']!=st['head'] or meta['status']!='completed' or meta['conclusion']!='success':status=1
write('HOST_COMPLETE.json',dict(pid=os.getpid(),utc=utc(),exit_code=status,stage_sha256=stage_sha))
raise SystemExit(status)
