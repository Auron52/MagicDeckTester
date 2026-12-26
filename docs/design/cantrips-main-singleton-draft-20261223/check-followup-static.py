from pathlib import Path
import datetime, hashlib, json, subprocess
out=Path(__file__).resolve().parent
root=out.parents[2]
m=json.loads((out/'provenance.json').read_text())
base=Path(m['base'])
stage=root/'build/runs/cantrips-selected-early-play-cost-b454-1111-20261223-codex'
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def run(argv):
    p=subprocess.run(argv,cwd=base,text=True,capture_output=True)
    return dict(argv=argv,returncode=p.returncode,stdout=p.stdout,stderr=p.stderr)
identity=run(['git','rev-parse','HEAD','HEAD:src','HEAD:test'])
patches=[out/n for n in ('main-singleton.AUTHORED.patch','main-singleton-tests.AUTHORED.patch')]
checks=[run(['git','apply','--check','--verbose',str(p)]) for p in patches]
checks.append(run(['git','apply','--check','--verbose',*[str(p) for p in patches]]))
checks.append(run(['git','apply','--numstat',*[str(p) for p in patches]]))
source_files=['src/ai/AIEngine.h','src/ai/AIEngine.cpp','src/ai/TurnSolver.h','src/ai/TurnSolver.cpp','src/ai/EngineFlags.h','src/ai/DecisionProvider.h','src/ai/DecisionProviders.h','src/ai/DecisionProviders.cpp','src/ai/ManaPayment.cpp','src/ai/SearchBudget.h','src/ai/DecisionWorkMeter.h','src/core/GameSetup.h','src/core/GameState.h','src/core/GameEngine.h','src/core/GameEngine.cpp','src/core/UpkeepPriority.h','src/core/SpellEffects.h','src/core/SpellEffects.cpp','src/core/WorkCounters.h','src/cards/CardDatabase.h','src/runner/BatchRunner.cpp','src/runner/GoldFishRunner.cpp']
source_hashes={}
for name in source_files:
    actual=sha(base/name)
    blob=subprocess.run(['git','show','HEAD:'+name],cwd=base,capture_output=True,check=True).stdout
    source_hashes[name]=dict(actual_sha256=actual,head_blob_sha256=hashlib.sha256(blob).hexdigest())
stage_files=['STAGED.json','STARTED.json','ENGINE_STARTED.json','manifest.json','driver.py','src/ai/data/heuristic_defaults.env','decks/Cantrips/Cantrips.cod','decks/Cantrips/Cantrips.profile.json']
stage_hashes={name:sha(stage/name) for name in stage_files}
started=json.loads((stage/'STARTED.json').read_text()); st=json.loads((stage/'STAGED.json').read_text()); manifest=json.loads((stage/'manifest.json').read_text())
assignments=[l.strip() for l in (stage/'src/ai/data/heuristic_defaults.env').read_text().splitlines() if l.strip() and not l.lstrip().startswith('#')]
cantrips=[j for j in manifest['jobs'] if j['deck']=='decks/Cantrips/Cantrips.cod']
profile=json.loads((stage/'decks/Cantrips/Cantrips.profile.json').read_text())
ai=(base/'src/ai/AIEngine.cpp').read_text(); h=(base/'src/ai/AIEngine.h').read_text(); dp=(base/'src/ai/DecisionProviders.h').read_text(); provider=(base/'src/ai/DecisionProvider.h').read_text()
cantrips_class=dp.split('class CantripsProvider : public DeckProvider',1)[1].split('\n};',1)[0]
assertions={
 'exact_base_identity':identity['returncode']==0 and identity['stdout'].splitlines()==[m['head'],m['src_tree'],m['test_tree']],
 'all_inspected_source_files_match_frozen_HEAD':all(v['actual_sha256']==v['head_blob_sha256'] for v in source_hashes.values()),
 'original_bound_source_test_bytes':all(sha(base/n)==v for n,v in m['base_files'].items()),
 'source_patch_bytes_frozen':sha(patches[0])==m['source_patch_sha256'],
 'test_patch_bytes_frozen':sha(patches[1])==m['test_patch_sha256'],
 'stage_manifest_binding':stage_hashes['STAGED.json']==started['stage_sha256']=='700dc3636aab14febaa2db0fed64dbaa07b87da2fcb0dda6974a73bd96b4aa0c',
 'stage_source_b454':st['source_tree']==m['src_tree'],
 'exact_started_environment_names':set(started['env'])=={'LD_LIBRARY_PATH','MTG_DUMP_UNITS','MTG_DUMP_WINS','MTG_ESC_SKIP_LOG','MTG_HEURISTIC_DEFAULTS_FILE','MTG_MEM_BUDGET_MB','MTG_RSS_CAP_GB'},
 'staged_defaults_only_three_unrelated_assignments':assignments==['MTG_STUFFY_ESCAPE_SCRY_LAST=1','MTG_CG_ORCHARD_HOLD_EVAL=1','MTG_HINATA_SOULFIRE_ORCHARD_PREP=1'],
 'four_cantrips_jobs_all_existing_1111':len(cantrips)==4 and all(j['flags']==st['candidate_flags'] and len(j['flags'])==4 and all(j['flags'].values()) for j in cantrips),
 'no_manifest_blind_or_nc_override':all('blind_salt' not in j and 'nc_search' not in j for j in manifest['jobs']),
 'common_cantrips_profile_has_no_play_model_or_policy':set(profile)=={'card_scores','hand_score_threshold','mulligan','version'},
 'd3_explicit_and_other_depths_omitted':cantrips[0]['depth']==3 and all('depth' not in j for j in cantrips[1:]),
 'no_cantrips_coin_route_override':'CoinRouteEnabled' not in cantrips_class and 'virtual bool CoinRouteEnabled() const { return false; }' in provider,
 'trial_guards_have_normal_defaults':'m_in_rollout          = false' in h and 'm_shared_tt           = nullptr' in h,
 'existing_restart_clears_line_and_recurses':'catch (const MainPreparationRestart& restart)' in ai and 'return TakeTurn(state, is_pre_combat_main, resolve_stack);' in ai,
 'all_readonly_apply_checks_zero':all(c['returncode']==0 for c in checks),
}
receipt=dict(checked_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),status='STATIC_AUDIT_PASS' if all(assertions.values()) else 'STATIC_AUDIT_FAILED',assertions=assertions,identity=identity,checks=checks,source_hashes=source_hashes,stage_directory=str(stage),stage_hashes=stage_hashes,started_env=started['env'],cantrips_jobs=cantrips,staged_defaults_assignments=assignments,source_patch_sha256=sha(patches[0]),test_patch_sha256=sha(patches[1]),audit_sha256=sha(out/'reachability-and-fallback-audit.md'),timer=dict(cell='54',verified_running=True,armed_utc='2026-12-23T08:17:13Z',next_utc='2026-12-23T08:42:13Z',interval_minutes=25,durability='active-turn only; no ended-conversation/host-failure guarantee'),goal=m['goal'],owner='/root/cantrips_forced_singleton_draft',backup_and_sole_repository_runtime_owner='/root',runtime='UNRUN',build='UNRUN',tests='UNRUN',AST_or_compile='UNRUN',actual_opportunity_and_savings='UNMEASURED',whole_game_exactness='UNPROVEN',negative_preflight_runtime_validation='UNRUN')
previous_path=out/'followup-static-receipt.json'
if previous_path.exists():
    previous=json.loads(previous_path.read_text())
    if 'retired_utc' in previous.get('timer', {}):
        receipt['timer'].update(previous['timer'])
    if 'goal_completion' in previous:
        receipt['goal_completion']=previous['goal_completion']
(out/'followup-static-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(dict(status=receipt['status'],assertions=assertions,apply_returncodes=[c['returncode'] for c in checks])))
raise SystemExit(0 if all(assertions.values()) else 1)
