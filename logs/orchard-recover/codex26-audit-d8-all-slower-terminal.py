"""Independent exact 246-job normal terminal/provenance/physical receipt audit."""
import datetime, hashlib, importlib.util, json, re
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');Q=S/'codex25-validation-review';D=S/'codex26-d8-all-slower'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def folded(d):
 h=1469598103934665603
 for b in range(8):h=((h^((d>>(8*b))&255))*1099511628211)&((1<<64)-1)
 return format(h,'016x')
spec=importlib.util.spec_from_file_location('approved_all_slower',Q/'followups-d8-all-slower.py');f=importlib.util.module_from_spec(spec);spec.loader.exec_module(f)
f.check_prerequisites('d8')
assert (S/'codex26-d8-all-slower.status').read_text().splitlines()[-1].endswith('DONE rc=0')
assert (D/'DONE').read_text().strip()=='0'
result=json.loads((D/'result.json').read_text());assert result['rc']==0 and not result['guarded'] and result['maps_verified'] and result['environment_verified']
events=[json.loads(x) for x in (D/'status.jsonl').read_text().splitlines()]
assert [x['kind'] for x in events]==['ENGINE_READY','COMPLETION_WAITER_READY','EXACT_CHILD_ENVIRONMENT_VERIFIED','ALLOCATOR_MAPS_VERIFIED','PROCESS_TERMINAL','POSTRUN_FROZEN_INPUTS_VERIFIED','DONE']
assert events[-1]['rc']==0
assert sha(D/'manifest.json')==sha(S/'codex26-d8-all-slower.json')
meta=json.loads((D/'provenance.json').read_text());assert meta['threads']==3 and meta['affinity']==list(range(32)) and meta['resume'] is True
assert meta['source']==f.SRC and meta['binary_sha256']==f.HASHES['candidate'] and meta['manifest_sha256']==sha(D/'manifest.json')
assert meta['environment']==json.loads((D/'verified-child-environment.json').read_text())=={'MTG_RSS_CAP_GB':'18','LD_PRELOAD':'/usr/lib/x86_64-linux-gnu/libjemalloc.so.2'}
assert meta['limits']==f.guard.LIMITS and 'libjemalloc' in (D/'maps.txt').read_text()
err=(D/'err.txt').read_text();assert not re.search(r'REUSED [1-9]\d* finished',err),'Fresh proofs must have no prior reuse'
assert not (D/'guard-stop.json').exists() and not (D/'monitor-error.json').exists()
receipts={}
for line in (D/'out.txt').read_text().splitlines():
 if ': played=' in line:
  name=line.split(':',1)[0];assert name not in receipts;receipts[name]=line
jobs=json.loads((D/'manifest.json').read_text())['jobs'];assert len(jobs)==246 and set(receipts)=={j['name'] for j in jobs}
rows=[]
for j in jobs:
 name=j['name'];p=D/'w'/(name+'.wins');lines=[l.split() for l in p.read_text().splitlines() if l.strip()]
 assert len(lines)==1 and len(lines[0])==3
 gi,turn=int(lines[0][0]),int(lines[0][1]);digest=lines[0][2]
 assert gi==j['game_index'] and (turn==-1 or 0<turn<=8) and re.fullmatch('[0-9a-f]{16}',digest)
 a=p.with_suffix('.abandoned');assert not a.exists() or not a.read_text().strip()
 m=re.fullmatch(re.escape(name)+r': played=(\d+) avg=([\d.]+) digest=([0-9a-f]{16}) ms=(\d+) units=(\d+) cpu=(\d+)',receipts[name]);assert m
 assert int(m[1])==1 and abs(float(m[2])-(turn if turn>0 else 9))<0.000051 and m[3]==folded(int(digest,16))
 rows.append({'name':name,'game_index':gi,'seed':j['seed'],'turn':turn,'wins_sha256':sha(p),'receipt':receipts[name]})
report={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'status':'ALL_246_FRESH_PHYSICAL_RECEIPTS_NORMAL_FULL_PROVENANCE_PASS','jobs':246,'aliases':264,'result':result,'provenance':meta,'rows':rows,'quality_verdict':'PENDING_EVERY_ALIAS_TARGET_COMPARATOR; heldout/branchFAIL remains'}
(S/'codex26-d8-all-slower-terminal-audit.json').write_text(json.dumps(report,indent=1)+'\n')
print('D8_ALL_SLOWER_NORMAL_TERMINAL_AUDIT_PASS jobs246 aliases264; target recovery comparator still required')
