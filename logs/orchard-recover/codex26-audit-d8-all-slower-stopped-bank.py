"""Read-only terminal preservation audit. Never retries or treats a stop as quality evidence."""
import datetime, hashlib, json, os, re, select
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');D=S/'codex26-d8-all-slower'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def fnv(b):
 h=1469598103934665603
 for c in b:h=((h^c)*1099511628211)&((1<<64)-1)
 return h
assert 'DONE rc=' in (S/'codex26-d8-all-slower.status').read_text(),'Audit only terminal stage'
pid=int((D/'engine.pid').read_text())
try:
 fd=os.pidfd_open(pid);poll=select.poll();poll.register(fd,select.POLLIN);assert poll.poll(0),'Decline mutable live bank';os.close(fd)
except ProcessLookupError:pass
jobs=json.loads((D/'manifest.json').read_text())['jobs'];byname={j['name']:j for j in jobs};rows={};rejected=[];files=[];identities={}
for p in sorted((D/'w').glob('*')):
 if not p.is_file():continue
 files.append({'path':str(p),'sha256':sha(p),'bytes':p.stat().st_size})
 if p.suffix!='.partial':continue
 data=p.read_bytes();lines=data.splitlines(keepends=True);assert lines
 m=re.fullmatch(rb'#mtg-batch-partial v1 ([0-9a-f]{16}) (.+)\n',lines[0]);assert m,(p,'Malformed header preserved')
 name=m[2].decode();assert p.stem==name and name in byname;identities[name]=m[1].decode();j=byname[name]
 for index,line in enumerate(lines[1:],1):
  try:
   assert line.endswith(b'\n');body,crc=line[:-1].rsplit(b' *',1);assert re.fullmatch(rb'[0-9a-f]{8}',crc)
   h=fnv(body);assert ((h^(h>>32))&0xffffffff)==int(crc,16)
   a=body.decode().split(' ');assert len(a)==9 and all(a) and a[0]=='g'
   gi,seed,turn=int(a[1]),int(a[2]),int(a[3]);assert gi==j['game_index'] and seed==j['seed'] and(turn==-1 or 0<turn<=8)
   assert re.fullmatch('[0-9a-f]{16}',a[4]) and int(a[5])>=0 and int(a[6])>=0 and a[7:] == ['0','-']
   r={'name':name,'game_index':gi,'seed':seed,'turn':turn,'digest':a[4],'units':int(a[5]),'partial_identity':identities[name]}
   assert name not in rows or rows[name]==r,'Conflicting same-job record';rows[name]=r
  except (AssertionError,ValueError) as e:rejected.append({'file':str(p),'line':index+1,'error':repr(e)})
for name,j in byname.items():
 p=D/'w'/(name+'.wins')
 if not p.exists():continue
 a=[line.split() for line in p.read_text().splitlines() if line.strip()]
 if not a:continue
 assert len(a)==1 and len(a[0])==3
 gi,t=int(a[0][0]),int(a[0][1]);assert gi==j['game_index'] and(t==-1 or 0<t<=8)
 if name in rows:assert (rows[name]['game_index'],rows[name]['turn'],rows[name]['digest'])==(gi,t,a[0][2])
 else:rows[name]={'name':name,'game_index':gi,'seed':j['seed'],'turn':t,'digest':a[0][2],'source':'whole wins; no partial record'}
report={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'status':'TERMINAL_BANK_PRESERVED_NO_AUTOMATIC_RETRY_NO_QUALITY_PASS','banked_job_indices':len(rows),'total_jobs':len(jobs),'unbanked':[n for n in byname if n not in rows],'rows':list(rows.values()),'rejected_preserved_lines':rejected,'files':files,'manifest_sha256':sha(D/'manifest.json'),'result':json.loads((D/'result.json').read_text()) if(D/'result.json').exists() else None,'guard':json.loads((D/'guard-stop.json').read_text()) if(D/'guard-stop.json').exists() else None,'monitor_error':json.loads((D/'monitor-error.json').read_text()) if(D/'monitor-error.json').exists() else None,'claim':'Bank checksum/index/seed/wins consistency only, no new run or resume eligibility/adoption claim; strategy review required before further resource work'}
(S/'codex26-d8-all-slower-stopped-bank-audit.json').write_text(json.dumps(report,indent=1)+'\n');print(report['status'],'banked',len(rows),'/',len(jobs),'rejected preserved',len(rejected))
