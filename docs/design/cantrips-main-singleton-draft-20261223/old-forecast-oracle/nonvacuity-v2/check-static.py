from pathlib import Path
import ast, datetime, hashlib, json, subprocess

out = Path(__file__).resolve().parent
oracle, parent = out.parent, out.parent.parent
meta = json.loads((out/'provenance.json').read_text())
base = Path(meta['base'])
def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()
def run(argv):
    p = subprocess.run(argv,cwd=base,text=True,capture_output=True)
    return dict(argv=argv,returncode=p.returncode,stdout=p.stdout,stderr=p.stderr)

author = (out/'author.py').read_text()
ast.parse(author)
ns = {'__file__':str(out/'author.py')}
exec(compile(author.split('# All writers are below this marker;',1)[0],
             str(out/'author.py')+' [memory only]','exec'),ns)
old, before, after = ns['original'], ns['before'], ns['after']
supplement = (out/'nonvacuity-supplement.AUTHORED.patch').read_text()
combined = (out/'nonvacuity-combined.CHECK-ONLY.patch').read_text()
composed = ns['apply_text'](before.copy(),supplement)
from_base = ns['apply_text'](old.copy(),combined)
prior_from_base = ns['apply_text'](old.copy(),(oracle/'oracle-combined.CHECK-ONLY.patch').read_text())
checks = [run(['git','apply','--check','--verbose',str(out/'nonvacuity-combined.CHECK-ONLY.patch')]),
          run(['git','apply','--numstat',str(out/'nonvacuity-combined.CHECK-ONLY.patch')])]
identity = run(['git','rev-parse','HEAD','HEAD:src','HEAD:test'])
dirty = run(['git','diff','--numstat','--','src','test','scripts'])
old_receipt = json.loads((oracle/'static-receipt.json').read_text())
source_hashes = {}
for name in sorted(old_receipt['source_hashes']):
    blob = subprocess.run(['git','show','HEAD:'+name],cwd=base,capture_output=True,check=True).stdout
    source_hashes[name] = dict(actual_sha256=sha(base/name),head_blob_sha256=hashlib.sha256(blob).hexdigest())
protected = {name:sha(parent/name) for name in meta['protected_existing_artifacts']}
review = json.loads((oracle/'ROOT-REVIEW.json').read_text())
name = 'test/unit/test_cantrips.cpp'
previous, current = before[name], after[name]
def section(text,start,end):
    return text.split(start,1)[1].split(end,1)[0]
same_comparisons = section(previous,'void OFSameEnd(', 'std::vector<const OFEvent*> OFAt(') == section(current,'void OFSameEnd(', 'std::vector<const OFEvent*> OFAt(')
same_actual = section(previous,'void OFSameActual(', 'GameState OFFixture(') == section(current,'void OFSameActual(', 'GameState OFFixture(')
same_driver = section(previous,'OFResult OFRun(', 'void OFSameEnd(') == section(current,'OFResult OFRun(', 'void OFSameEnd(')
delta = '\n'.join(l[1:] for l in supplement.splitlines() if l.startswith('+') and not l.startswith('+++'))
engine = (base/'src/core/GameEngine.cpp').read_text()
source_semantics = {
    'resume_turn_finishes_before_round_loop': engine.index('RunTurnFrom(state, from);') < engine.index('while (state.turn_number < max_turns'),
    'RunTurn_uses_normal_NewTurn': 'RunTurnFrom(state, ResumeAt::NewTurn);' in engine,
    'counter_advanced_before_upkeep': engine.index('state.AdvanceTurnCounter();',engine.index('void GameEngine::RunTurnFrom')) < engine.index('UpkeepStep(state);',engine.index('void GameEngine::RunTurnFrom')),
    'BeginMainPhase_stamps_phase_and_step': 'state.phase = is_pre_combat ? Phase::PreCombatMain : Phase::PostCombatMain;' in engine and 'state.step  = Step::MainPhase;' in engine,
    'failed_draw_early_return_remains': 'if (state.player_lost_on_draw)      { return -1; }' in engine,
    'main2_cleanup_before_owned_terminal_guard': engine.index('CleanupStep(state);',engine.index('void GameEngine::RunTurnFrom')) < engine.index('if (state.HasOwnedStackRules() && (SelfHasLost(state) || OpponentHasLost(state)))',engine.index('void GameEngine::RunTurnFrom')),
}
assertions = {
    'exact_frozen_PRIVATE':identity['returncode']==0 and identity['stdout'].splitlines()==[meta['head'],meta['source_tree'],meta['test_tree']],
    'PRIVATE_src_test_scripts_clean':dirty['returncode']==0 and dirty['stdout']=='',
    'bound_source_files_match_HEAD_and_original_receipt':all(v['actual_sha256']==v['head_blob_sha256']==old_receipt['source_hashes'][n]['actual_sha256'] for n,v in source_hashes.items()),
    'all_preexisting_artifact_hashes_preserved':protected==meta['protected_existing_artifacts'],
    'ROOT_review_original_oracle_artifact_pins_preserved':all(sha(oracle/n)==v for n,v in review['artifact_pins'].items()),
    'ROOT_review_parent_patches_preserved':all(sha(parent/n)==v for n,v in review['protected_parent_patch_hashes'].items()),
    'virtual_prior_oracle_exact':prior_from_base==before,
    'pure_memory_supplement_and_combined_composition':composed==after==from_base,
    'both_exact_generated_diffs':supplement==ns['diff'](before,after) and combined==ns['diff'](old,after),
    'supplement_only_changes_test_cantrips':meta['changed_files']==[name] and all(before[n]==after[n] for n in before if n!=name),
    'supplement_hash_bound':sha(out/'nonvacuity-supplement.AUTHORED.patch')==meta['supplement_sha256'],
    'combined_hash_bound':sha(out/'nonvacuity-combined.CHECK-ONLY.patch')==meta['combined_sha256'],
    'existing_full_state_owner_counter_comparisons_byte_identical':same_comparisons and same_actual,
    'existing_normal_epoch_unlimited_driver_byte_identical':same_driver,
    'positive_requires_no_exception': 'REQUIRE(r.exception.empty());' in delta,
    'positive_requires_nonempty_applied_with_exact_one_choice_receipt':'REQUIRE_FALSE(applied.empty());' in delta and 'REQUIRE(event->receipt);REQUIRE(event->receipt->choices.size()==1);' in delta,
    'all_AA_AB_reverse_runs_get_success_check':'for(const auto* run:{&a0,&a1,&a2,&a3,&b0,&b1,&b2})' in delta,
    'next_native_main_witness_requires_live_exact_round_phase_step':all(s in delta for s in ['e->board.turn_number==initial.turn_number+1','e->board.phase==Phase::PreCombatMain && e->board.step==Step::MainPhase','!SelfHasLost(e->board) && !OpponentHasLost(e->board)']),
    'failed_draw_uses_actual_terminal_receipt':'return e->board.player_lost_on_draw;' in delta,
    'boundary_win_is_separate_not_applied_credit':'variant!=6 && variant!=7 && variant!=9' in delta and 'OFAt(r,OFPoint::Invalidated)' in delta and 'OFAt(r,OFPoint::Unwound)' in delta,
    'negative_preflight_cold_and_warm_get_positive_actual_checks':'for(const auto* run:{&warm_a0,&warm_a1,&warm_c0,&warm_c1})' in delta and 'for(const auto* run:{&a0,&a1,&a2,&c0,&c1})' in delta,
    'owner_cursor_negatives_explicitly_separate':'owner/cursor acceptance negatives never qualify continuation' in delta,
    'source_bound_max_turn_and_terminal_semantics':all(source_semantics.values()),
    'actual_readonly_combined_apply_checks_zero':all(c['returncode']==0 for c in checks),
    'Python_AST_parse_only':all(ast.parse((out/n).read_text()) is not None for n in ['author.py','check-static.py']),
}
receipt = dict(checked_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
    status='STATIC_COMPOSITION_APPLY_PASS' if all(assertions.values()) else 'STATIC_CHECK_FAILED',
    assertions=assertions,checks=checks,identity=identity,PRIVATE_diff_numstat=dirty,
    protected_existing_artifact_hashes=protected,source_hashes=source_hashes,source_semantics=source_semantics,
    supplement_sha256=meta['supplement_sha256'],combined_sha256=meta['combined_sha256'],timer=meta['timer'],
    supplement_standalone_apply='NOT_APPLICABLE: virtual prior oracle preimage validated in memory',
    build='UNRUN',CXX_AST_compile_API='UNRUN',tests_runtime='UNRUN',whole_game_exactness='UNPROVEN',
    opportunity_and_savings='UNMEASURED',
    remaining='Fixture acceptance, source/runtime terminal expectations, strict full-pin equality, finite-budget quality and original-binary/observer controls all remain owed; owner/cursor negative exceptions must be reviewed as exact baseline admission receipts, never positive continuation.')
(out/'static-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(dict(status=receipt['status'],assertions=assertions,apply_returncodes=[c['returncode'] for c in checks],bound_source_files=len(source_hashes),protected_artifacts=len(protected))))
raise SystemExit(0 if all(assertions.values()) else 1)
