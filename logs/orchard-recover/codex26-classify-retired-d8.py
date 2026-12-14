"""Explicit intentional retirement is incomplete, never a full comparator pass/failure."""
import datetime,importlib.util,json
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');Q=S/'codex25-validation-review';D=S/'codex26-d8-all-slower'
decision=json.loads((S/'codex26-d8-intentional-retirement-decision.json').read_text());assert decision['classification']=='INCOMPLETE_NOT_A_RECOVERY_FAILURE'
assert (D/'DONE').read_text().strip()=='-15' and (S/'codex26-d8-all-slower.status').read_text().splitlines()[-1].endswith('DONE rc=1')
result=json.loads((D/'result.json').read_text());assert result['rc']==-15 and result['guarded'] is False and result['maps_verified'] and result['environment_verified']
assert not(D/'guard-stop.json').exists() and not(D/'monitor-error.json').exists()
spec=importlib.util.spec_from_file_location('approved_d8',Q/'followups-d8-all-slower.py');f=importlib.util.module_from_spec(spec);spec.loader.exec_module(f);f.check_prerequisites('d8')
assert f.sha(D/'manifest.json')==decision['manifest_sha256'] and f.sha(S/'codex26-d8-all-slower-requirements.json')==decision['requirements_sha256']
bank=json.loads((S/'codex26-d8-all-slower-stopped-bank-audit.json').read_text());req=json.loads((S/'codex26-d8-all-slower-requirements.json').read_text())
assert len(req)==246 and sum(len(r['aliases']) for r in req.values())==264
assert bank['banked_job_indices']<246 and bank['manifest_sha256']==decision['manifest_sha256']
prefix=[];missing=[]
byname={r['name']:r for r in bank['rows']}
for name,r in req.items():
 if name not in byname:
  missing.append({'name':name,'strict_physical_key':r['strict_physical_key'],'required_turn':r['required_turn'],'aliases':[{'alias_id':a['alias_id'],'old_turn':a['old_turn']} for a in r['aliases']]});continue
 row=byname[name]
 for a in r['aliases']:prefix.append({'proof':name,'alias_id':a['alias_id'],'candidate':a['candidate'],'old_turn':a['old_turn'],'turn':row['turn'],'observed_recovered':0<row['turn']<=a['old_turn']})
report={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'classification':'INCOMPLETE_NOT_A_RECOVERY_FAILURE','intentional_priority_retirement':True,'normal_completion':False,'resource_guard':False,'pass_d8':None,'full_comparator_run':False,'complete':False,'required_jobs':246,'banked_jobs':len(byname),'unbanked_jobs':246-len(byname),'required_aliases':264,'observed_aliases':len(prefix),'unproved_aliases':264-len(prefix),'prefix':prefix,'observed_prefix_failures':[a for a in prefix if not a['observed_recovered']],'remaining':missing,'result':result,'decision':decision,'input_pins':'frozen candidate/OLD/card/deck/profile/all siblings/allocator/archive pins reverified after intentional terminal','rejected_preserved_partial_lines':bank['rejected_preserved_lines'],'unchanged_quality_blockers':{'hinata_heldout_base_old_net':12,'hinata_heldout_base_old_turn_sum':13,'census_hinata_net_turn_sum':[2,2],'census_stuffy_net_turn_sum':[2,2],'hinata_candidate_growth':114071,'stuffy_candidate_growth':14430,'candidate_native_folds_compared_dropped':[0,0]},'adoption':'NOT_ELIGIBLE; no GT change, no source optimization, no automatic BIG/retry'}
(S/'codex26-d8-intentional-retirement-classification.json').write_text(json.dumps(report,indent=1)+'\n')
print(report['classification'],'banked',len(byname),'/246; aliases',len(prefix),'/264; full pass_d8=None; observed prefix failures',len(report['observed_prefix_failures']))
