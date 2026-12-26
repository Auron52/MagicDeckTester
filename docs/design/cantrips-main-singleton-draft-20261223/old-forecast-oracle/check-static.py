from pathlib import Path
import ast,datetime,hashlib,json,subprocess
out=Path(__file__).resolve().parent
meta=json.loads((out/'provenance.json').read_text());base=Path(meta['base'])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(argv):
    p=subprocess.run(argv,cwd=base,text=True,capture_output=True)
    return dict(argv=argv,returncode=p.returncode,stdout=p.stdout,stderr=p.stderr)
# Execute ONLY the author's in-memory text construction, stopping before any
# artifact writer. This parses unified diffs; it does not apply to the worktree.
author=(out/'author.py').read_text();ast.parse(author)
ns={'__file__':str(out/'author.py')}
exec(compile(author.split("(out/'oracle-supplement.AUTHORED.patch').write_text",1)[0],str(out/'author.py')+' [memory-only]','exec'),ns)
original,candidate,final=ns['original'],ns['candidate'],ns['final']
supplement=(out/'oracle-supplement.AUTHORED.patch').read_text();combined=(out/'oracle-combined.CHECK-ONLY.patch').read_text()
composition=ns['apply_text'](candidate.copy(),supplement)
from_base=ns['apply_text'](original.copy(),combined)
source_delta='\n'.join(l[1:] for l in supplement.splitlines() if l.startswith('+') and not l.startswith('+++'))
helper_start='UpkeepResponseScriptRef AIEngine::CurrentMainSingleton('
helper_end='\nnamespace\n{\nstruct MainPreparationRestart'
def helper(s):return s.split(helper_start,1)[1].split(helper_end,1)[0]
checks=[run(['git','apply','--check','--verbose',str(out/'oracle-combined.CHECK-ONLY.patch')]),run(['git','apply','--numstat',str(out/'oracle-combined.CHECK-ONLY.patch')])]
identity=run(['git','rev-parse','HEAD','HEAD:src','HEAD:test'])
dirty=run(['git','diff','--numstat','--','src','test'])
source_names=set(meta['original_file_hashes'])|{'src/core/GameEngine.cpp','src/core/GameEngine.h','src/core/GameState.h','src/core/GameLogger.h','src/ai/TurnSolver.cpp','src/ai/BoardIdentity.h','src/ai/GameWorkMeter.h','src/ai/DecisionWorkMeter.h','src/core/UpkeepPriority.h','src/core/SpellEffects.h'}
source_hashes={}
for name in sorted(source_names):
    blob=subprocess.run(['git','show','HEAD:'+name],cwd=base,capture_output=True,check=True).stdout
    source_hashes[name]={'actual_sha256':sha(base/name),'head_blob_sha256':hashlib.sha256(blob).hexdigest()}
for path in [out/'author.py',out/'check-static.py']:ast.parse(path.read_text())
tests=(out/'tests.append.cpp').read_text()
assertions={
 'exact_frozen_base':identity['returncode']==0 and identity['stdout'].splitlines()==[meta['head'],meta['source_tree'],meta['test_tree']],
 'PRIVATE_source_test_clean':dirty['returncode']==0 and dirty['stdout']=='',
 'all_bound_source_files_match_HEAD':all(v['actual_sha256']==v['head_blob_sha256'] for v in source_hashes.values()),
 'five_original_target_file_hashes_unchanged':all(sha(base/n)==v for n,v in meta['original_file_hashes'].items()),
 'both_protected_parent_patch_hashes_unchanged':all(sha(out.parent/n)==v for n,v in meta['original_parent_patch_hashes'].items()),
 'supplement_sha_bound':sha(out/'oracle-supplement.AUTHORED.patch')==meta['supplement_sha256'],
 'combined_sha_bound':sha(out/'oracle-combined.CHECK-ONLY.patch')==meta['combined_sha256'],
 'supplement_preimage_and_composition_exact':composition==final==from_base,
 'supplement_exact_diff':supplement==ns['diff'](candidate,final),
 'combined_exact_diff':combined==ns['diff'](original,final),
 'candidate_helper_guards_and_payload_unchanged':helper(candidate['src/ai/AIEngine.cpp'])==helper(final['src/ai/AIEngine.cpp']),
 'original_mode_skips_entire_helper_call':'if (!observed_native && m_main_singleton_test_mode != 0)' in source_delta,
 'preflight_control_declines_fast_transport':'if (current && m_main_singleton_test_mode != 2)' in source_delta,
 'no_new_env_or_diagnostic_world_gameplay_gate':all(x not in source_delta for x in ['EnvOn(','getenv(','if (g_real_resolution']),
 'original_native_driver_and_unlimited_budget':'game.PlayOutFrom(result.board,initial.turn_number+1' in tests and 'AIEngine ai(MulliganProfile::DefaultProfile(),1,0)' in tests,
 'no_manual_prefix_reference_in_supplement':'ApplyUpkeepResponsePrefix(' not in tests and 'ApplyDrawnUpkeepResponse(' not in tests,
 'strict_complete_board_and_owner_comparisons':'CHECK(boardid::BoardsEqual(a.board,b.board));CHECK(a.owners==b.owners)' in tests,
 'four_proposed_cases':tests.count('TEST_CASE(')==4,
 'all_actual_readonly_apply_checks_zero':all(c['returncode']==0 for c in checks),
 'Python_AST_parse_only':True,
}
receipt=dict(checked_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),status='STATIC_COMPOSITION_APPLY_PASS' if all(assertions.values()) else 'STATIC_CHECK_FAILED',assertions=assertions,checks=checks,identity=identity,PRIVATE_diff_numstat=dirty,source_hashes=source_hashes,source_supplement_sha256=meta['supplement_sha256'],combined_sha256=meta['combined_sha256'],protected_parent_patch_hashes=meta['original_parent_patch_hashes'],timer=meta['timer'],goal_objective='Old complete TakeTurn forecast oracle supplemental draft',runtime='UNRUN',build='UNRUN',unit_tests='UNRUN',CXX_AST_compile_and_API_check='UNRUN',Python_AST='PARSE_PASS',whole_game_exactness='UNPROVEN',savings_and_opportunity='UNMEASURED',supplement_standalone_git_apply='NOT_APPLICABLE: preimage is virtual parent candidate; in-memory preimage validated',obstruction='No static whole-game certificate; strict root/future-pin/observer/old-original-binary runtime controls remain owed')
previous=out/'static-receipt.json'
if previous.exists():
    old=json.loads(previous.read_text())
    for key in ['timer_retirement','goal_completion']:
        if key in old:receipt[key]=old[key]
previous.write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(dict(status=receipt['status'],assertions=assertions,actual_apply_returncodes=[c['returncode']for c in checks],bound_source_files=len(source_hashes))))
raise SystemExit(0 if all(assertions.values()) else 1)
