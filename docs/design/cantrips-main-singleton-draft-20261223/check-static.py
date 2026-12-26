from pathlib import Path
import datetime,hashlib,json,subprocess
out=Path(__file__).resolve().parent;m=json.loads((out/'provenance.json').read_text());base=Path(m['base'])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(argv):
 p=subprocess.run(argv,cwd=base,text=True,capture_output=True)
 return {'argv':argv,'returncode':p.returncode,'stdout':p.stdout,'stderr':p.stderr}
before={p:sha(base/p)for p in m['base_files']}
patches=[str(out/n)for n in ('main-singleton.AUTHORED.patch','main-singleton-tests.AUTHORED.patch')]
checks=[run(['git','apply','--check','--verbose',p])for p in patches]
checks+=[run(['git','apply','--check','--verbose',*patches]),run(['git','apply','--numstat',*patches])]
identity=run(['git','rev-parse','HEAD','HEAD:src','HEAD:test']);after={p:sha(base/p)for p in m['base_files']}
s=Path(patches[0]).read_text();t=Path(patches[1]).read_text();added='\n'.join(x[1:]for x in s.splitlines()if x.startswith('+')and not x.startswith('+++'))
text_checks={'source_hash_bound':sha(Path(patches[0]))==m['source_patch_sha256'],'test_hash_bound':sha(Path(patches[1]))==m['test_patch_sha256'],'full_actual_menu_explicit':'CollectUpkeepResponses(state, control, false)'in added,'only_exact_singleton':'menu.size() != 1'in added,'empty_stack_excluded':'state.stack.empty()'in added,'existing_restart_reused':'restart_main_preparation(forced)'in added,'preforecast_insertion':'SearchBudget budget = DecisionBudget();'not in added,'no_diagnostic_world_gate':'g_real_resolution'not in added,'no_new_env_flag':'EnvOn('not in added and 'getenv('not in added,'no_core_or_solver_patch':'--- a/src/core/'not in s and '--- a/src/ai/TurnSolver'not in s,'catch_unchanged':'catch (const MainPreparationRestart'not in added,'six_proposed_cases':sum(x.startswith('+TEST_CASE(')for x in t.splitlines())==6,'base_bytes_unchanged':before==after==m['base_files'],'base_identity_unchanged':identity['returncode']==0 and identity['stdout'].splitlines()==[m['head'],m['src_tree'],m['test_tree']]}
r={'checked_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'status':'STATIC_APPLY_CHECK_PASS'if all(c['returncode']==0 for c in checks)and all(text_checks.values())else'STATIC_CHECK_FAILED','checks':checks,'identity':identity,'text_checks':text_checks,'before_sha256':before,'after_sha256':after,'source_patch_sha256':m['source_patch_sha256'],'test_patch_sha256':m['test_patch_sha256'],'build':'UNRUN','unit_tests':'UNRUN','runtime':'UNRUN','AST_or_compile_check':'UNRUN','quality_saving_adoption_claim':False,'timer':m['timer'],'goal':m['goal']}
(out/'static-receipt.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps({'status':r['status'],'returncodes':[c['returncode']for c in checks],'text_checks':text_checks}));raise SystemExit(0 if r['status']=='STATIC_APPLY_CHECK_PASS'else 1)
