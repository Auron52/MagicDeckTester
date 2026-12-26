from pathlib import Path
import datetime, hashlib, json, subprocess
out=Path(__file__).resolve().parent
meta=json.loads((out/'provenance.json').read_text()); base=Path(meta['base'])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(args):
    p=subprocess.run(args,cwd=base,text=True,capture_output=True)
    return {'argv':args,'returncode':p.returncode,'stdout':p.stdout,'stderr':p.stderr}
before={p:sha(base/p) for p in meta['base_files']}
patches=[str(out/n) for n in ('singleton-upkeep.AUTHORED.patch','singleton-upkeep-tests.AUTHORED.patch')]
checks=[run(['git','apply','--check','--verbose',p]) for p in patches]
checks.append(run(['git','apply','--check','--verbose',*patches]))
checks.append(run(['git','apply','--numstat',*patches]))
identity=run(['git','rev-parse','HEAD','HEAD:src','HEAD:test'])
after={p:sha(base/p) for p in meta['base_files']}
source=(out/'singleton-upkeep.AUTHORED.patch').read_text();tests=(out/'singleton-upkeep-tests.AUTHORED.patch').read_text()
added='\n'.join(x[1:] for x in source.splitlines() if x.startswith('+') and not x.startswith('+++'))
text_checks={'source_hash_bound':sha(Path(patches[0]))==meta['patch_sha256'],'test_hash_bound':sha(Path(patches[1]))==meta['test_patch_sha256'],'full_collection_explicit': 'CollectUpkeepResponses(state, control, false)' in added,'exact_singleton': 'menu.size() != 1' in added,'blind_caller_guard': '!blindsearch::On()' in added,'no_new_env_flag':'EnvOn(' not in added and 'getenv(' not in added,'no_core_prefix_changes':'--- a/src/core/' not in source,'no_main_changes':'MainPreparationRestart' not in added and 'TakeTurn(' not in added,'authored_test_cases':sum(x.startswith('+TEST_CASE(') for x in tests.splitlines())==5,'base_file_hashes_unchanged':before==after==meta['base_files'],'base_identity_unchanged':identity['returncode']==0 and identity['stdout'].splitlines()==[meta['head'],meta['src_tree'],meta['test_tree']]}
receipt={'checked_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'status':'STATIC_APPLY_CHECK_PASS' if all(c['returncode']==0 for c in checks) and all(text_checks.values()) else 'STATIC_CHECK_FAILED','checks':checks,'identity':identity,'text_checks':text_checks,'before_sha256':before,'after_sha256':after,'patch_sha256':meta['patch_sha256'],'test_patch_sha256':meta['test_patch_sha256'],'build':'UNRUN','unit_tests':'UNRUN','runtime':'UNRUN','ast_or_compile_check':'UNRUN','saving_qualification_or_adoption_claim':False,'timer':meta['timer'],'goal':meta['goal']}
(out/'static-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps({'status':receipt['status'],'returncodes':[c['returncode'] for c in checks],'text_checks':text_checks}))
raise SystemExit(0 if receipt['status']=='STATIC_APPLY_CHECK_PASS' else 1)
