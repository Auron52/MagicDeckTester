import collections,datetime,hashlib,json,re,shutil
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');Q=S/'codex25-validation-review';D=S/'codex26-d8-all-slower';L=Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude/logs/orchard-recover')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def fold(d):
 h=1469598103934665603
 for b in range(8):h=((h^((d>>(8*b))&255))*1099511628211)&((1<<64)-1)
 return format(h,'016x')
bank=json.loads((S/'codex26-d8-all-slower-stopped-bank-audit.json').read_text());classification=json.loads((S/'codex26-d8-intentional-retirement-classification.json').read_text());jobs={j['name']:j for j in json.loads((D/'manifest.json').read_text())['jobs']};receipts={}
for line in(D/'out.txt').read_text().splitlines():
 if ': played=' in line:
  name=line.split(':',1)[0];assert name not in receipts;receipts[name]=line
assert set(receipts)=={r['name'] for r in bank['rows']}
checked=[]
for r in bank['rows']:
 name=r['name'];m=re.fullmatch(re.escape(name)+r': played=(\d+) avg=([\d.]+) digest=([0-9a-f]{16}) ms=(\d+) units=(\d+) cpu=(\d+)',receipts[name]);assert m
 assert int(m[1])==1 and float(m[2])==(r['turn'] if r['turn']>0 else 9) and m[3]==fold(int(r['digest'],16))
 assert int(m[5])==r['units'];checked.append({'name':name,'receipt':receipts[name],'flags':jobs[name].get('flags',{}),'game_index':r['game_index'],'seed':r['seed'],'turn':r['turn']})
counts=collections.Counter(x['candidate'] for x in classification['prefix']);assert counts=={'pay':35}
assert all(x['flags']=={'MTG_GREEDY_ORCHARD_READER_PAY_FIRST':True} for x in checked)
assert not(S/'codex26-d8-all-slower-results.json').exists(),'Full comparator must not run on prefix'
r={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'status':'INTENTIONAL_INCOMPLETE_PREFIX_29_PHYSICAL_RECEIPTS_35_PAY_ALIASES_VALIDATED','jobs':29,'alias_arm_counts':dict(counts),'base_nr_ns_proofs':0,'checksum_rejected':len(bank['rejected_preserved_lines']),'observed_target_failures':classification['observed_prefix_failures'],'files':{str(p):sha(p) for p in [D/'manifest.json',D/'out.txt',D/'err.txt',D/'provenance.json',D/'result.json',D/'status.jsonl']},'receipts':checked,'full_comparator':'NOT_RUN;pass_d8null;completefalse','source_runtime_candidate_OLD_allocator_archives':'FULL_FROZEN_POSTPINS_VERIFIED_BY_CLASSIFIER','result':classification['result']}
p=S/'codex26-d8-intentional-retirement-prefix-receipts.json';p.write_text(json.dumps(r,indent=1)+'\n')
paths=[Q/'intentionally-retire-d8-after-instrumented.py',Q/'intentionally-retire-d8-after-instrumented.patch',S/'codex26-d8-intentional-retirement-after-instrumented-authorization.json',S/'codex26-d8-intentional-retirement-decision.json',S/'codex26-d8-intentional-retirement-classification.json',S/'codex26-d8-all-slower-stopped-bank-audit.json',p,S/'codex26-root-instrumented-build-terminal-snapshot.log',S/'codex26-root-pgo-running-receipt-snapshot.json',Q/'audit-retirement-prefix-receipts.py']
for p in paths:
 name=p.name if p.name.startswith('codex26-') else 'codex26-'+p.name
 shutil.copy2(p,L/name)
print(json.dumps({k:v for k,v in r.items() if k!='receipts'},indent=1))
