"""Assemble strict original physical union after the reviewed remaining batch rc0."""
import datetime,hashlib,importlib.util,json,re,shutil
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard')
Q=S/'codex25-validation-review';R=S/'codex25-validation-r5';D=S/'codex25-validation-complete'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def folded(rows):
 h=1469598103934665603
 for gi in sorted(rows):
  d=rows[gi][1]
  for b in range(8):h=((h^((d>>(8*b))&255))*1099511628211)&((1<<64)-1)
 return format(h,'016x')
audit=json.loads((S/'codex23-handoff13-audit/coverage.json').read_text())
assert sha(S/'codex22-validation.json')==audit['original_manifest_sha256']
assert sha(S/'mtg-codex23-pgo')==audit['binary_sha256']
spec=importlib.util.spec_from_file_location('reviewed_r5_guard',Q/'run_guarded.py');guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
guard.verify(json.loads((Q/'coverage-audit.json').read_text()))
normal=json.loads((R/'result.json').read_text())
assert normal['rc']==0 and not normal['guarded'] and normal['maps_verified'] and normal['resume_verified']
assert 'POSTRUN_FROZEN_INPUTS_VERIFIED' in (R/'status').read_text()
assert 'RESUME_VERIFIED games=300 jobs=3' in (R/'status').read_text()
assert (R/'status').read_text().splitlines()[-1].endswith('DONE rc=0')
assert not D.exists(),'Refuse duplicate assembly'
jobs=json.loads((S/'codex22-validation.json').read_text())['jobs']
assert len(jobs)==len({j['name'] for j in jobs})==62
preserved={j['name']:j for j in audit['complete_jobs']}
remaining=json.loads((R/'manifest.json').read_text())['jobs']
assert len(preserved)==6 and len(remaining)==56
assert set(preserved).isdisjoint(j['name'] for j in remaining)
assert set(preserved)|{j['name'] for j in remaining}=={j['name'] for j in jobs}
assert all(j==next(x for x in jobs if x['name']==j['name']) for j in remaining)
receipts={}
for line in (R/'out.txt').read_text().splitlines():
 if ': played=' in line:
  name=line.split(':',1)[0];assert name not in receipts;receipts[name]=line
assert set(receipts)=={j['name'] for j in remaining}
checked=[];copies=[]
for j in jobs:
 name=j['name'];old=preserved.get(name);p=Path(old['path']) if old else R/'w'/(name+'.wins')
 if old:assert sha(p)==old['sha256']
 rows={}
 if p.exists():
  for line in p.read_text().splitlines():
   if not line.strip():continue
   parts=line.split();assert len(parts)==3 and re.fullmatch('[0-9a-f]{16}',parts[2]),(name,'bad win row')
   gi,turn=map(int,parts[:2]);assert gi not in rows,(name,'duplicate',gi)
   assert turn==-1 or 0<turn<=j.get('max_turns',8),(name,'invalid turn',turn)
   rows[gi]=(turn,int(parts[2],16))
 a=p.with_suffix('.abandoned');aband=[int(l) for l in a.read_text().splitlines() if l.strip()] if a.exists() else []
 assert len(aband)==len(set(aband));assert not set(rows)&set(aband)
 first=j.get('game_index',0);assert set(rows)|set(aband)==set(range(first,first+j['games'])),(name,'incomplete physical coverage')
 assert set(aband)<=({1} if name=='hinata_regression_d3_s30001' else set()),(name,'unexpected abandonment')
 receipt=old['receipt'] if old else receipts[name]
 m=re.fullmatch(re.escape(name)+r': played=(\d+) avg=([\d.]+) digest=([0-9a-f]{16}) ms=(\d+) units=(\d+) cpu=(\d+)',receipt)
 assert m,(name,'invalid receipt',receipt)
 assert int(m[1])==len(rows) and m[3]==folded(rows),(name,'receipt does not match wins')
 avg=sum(t if t>0 else j.get('max_turns',8)+1 for t,d in rows.values())/len(rows) if rows else 0
 assert abs(float(m[2])-avg)<=0.000051,(name,'receipt average mismatch')
 files=[]
 for f in (p,a):
  if f.exists():copies.append((f,f.name));files.append({'path':str(f),'sha256':sha(f)})
 checked.append({'name':name,'games':j['games'],'scored_rows':len(rows),'abandoned':aband,'source':'preserved' if old else 'r5','files':files,'receipt':receipt})
assert sum(x['games'] for x in checked)==23545
D.mkdir();(D/'w').mkdir()
for p,name in copies:shutil.copy2(p,D/'w'/name)
result={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source':audit['source'],'binary_sha256':audit['binary_sha256'],'original_manifest_sha256':audit['original_manifest_sha256'],'jobs':62,'games':23545,'coverage':'COMPLETE_DISJOINT','preserved_games':675,'remaining_jobs_games':22870,'quality_verdict':'PENDING_STRICT_COMPARATORS','cpu_census_coverage':'NOT_COMPLETE_FROM_RESUMED_RECORDS; separate fresh census required','rows':checked}
(D/'coverage.json').write_text(json.dumps(result,indent=1)+'\n')
print('UNION_COVERAGE_PASS jobs=62 games=23545 preserved=675 remaining=22870; quality comparators pending; no complete CPU/census claim')
