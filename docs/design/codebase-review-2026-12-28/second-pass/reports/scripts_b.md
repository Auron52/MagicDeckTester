# Review: scripts n-z, and the test/ shell harness

Read-only. Paths are relative to `/workspaces/MagicDeckTester/build/scratch/review2/tree`.
Evidence labels: READ (from the code), COUNTED (grep or a small script over the snapshot), RAN (a static checker I executed), INFERRED (not shown).
No engine run, build or test was done, so no failure below was reproduced by running the script that has it.
Nothing here changes play: every item touches tooling only (byte-identical), unless it says otherwise.
Last-touch dates were not collected. Before deleting a finished A/B script, check that its lever is not still waiting for a USER decision.

## Findings, most valuable first

### scripts_b-1. `vol_stage.py` puts "protected" runs on the container's throwaway disk
**Bug. Value high. Effort S (~5 lines). Risk low.**
- READ `scripts/vol_stage.py:34`: `VOLUME = "/workspaces/MagicDeckTester2/build/runs"`. This machine has only `/workspaces/MagicDeckTester`.
- READ `:37-42`: `fstype()` climbs to the nearest existing parent, here `/workspaces`. RAN `findmnt -T /workspaces`: `overlay`. The real volume, `/workspaces/MagicDeckTester/build`, is `ext4`.
- READ `:106`: the guard refuses only `""`, `9p` and `drvfs`, so overlay passes. The run directory is then created on the disk that is lost with the container. CLAUDE.md recommends this tool to avoid that loss.

**Change:** derive the primary checkout from `git rev-parse --git-common-dir`, use its `build/runs`, and add `overlay` and `tmpfs` to the refused types.
**Verify:** `--name x` without `--launch` prints a path under the primary `build/`.

### scripts_b-2. `confound_gate_check.sh` fails with its own defaults, and defaults to the rejected mode
**Bug. Value high. Effort S (~6 lines). Risk low.**
- READ `test/confound_gate_check.sh:33,46,52`: the default deck is `decks/Five Colour/Five Colour.cod`. It goes into one string, `ARGS`, which is expanded unquoted, so the path splits at the space. The engine's exit code is not checked; the script would end at `:73` with "INCONCLUSIVE: only 0 m=1 games -- raise GAMES", which is misleading advice.
- READ `:38`: `MODE` defaults to 1. `.claude/skills/mulligan-profile.md` says mode 1 "is NOT sufficient and must not be used to fail a table" and requires 3. The same passage sends the reader to this script.
- READ `:50`: any non-empty `.out` is reused, including one from a failed run, another binary or another `GAMES`.
- READ, same skill passage: it cites `test/keepmodel_burn_confound.sh` as the mode-3 example. That script uses mode 1 and flat deck paths that no longer exist.

**Change:** use a bash array for the arguments, default to mode 3, stop on a non-zero engine exit, and put `GAMES`, `SEED` and the binary hash in the cache name. Point the skill at `test/keepmodel_exhaustive_ab.sh`.
COUNTED: my grep for unquoted deck/profile/args expansions found no other script with this quoting fault.

### scripts_b-3. About a dozen engine-free self-tests exist and nothing runs them
**Missing check. Value high. Effort S. Risk none.**
COUNTED: searched each file name across `scripts test src tools docs .github`. These are named only in prose, or nowhere:
- `test/check_plan_sig_lockstep.py`: compares the two plan-signature builders, which its notes say drifted twice in two days. RAN: it passes today ("90 markers, 40 action kinds, 76 action fields").
- `test/push_queue_test.py`: covers the lease and gated-path logic.
- `test/test_suite_gate.py`: covers the cost-gate code.
- `audit_card_costs_selftest.py`, `explain_game_selftest.py`, `snapshot_replay_env_selftest.py`, `play_setting_beam_selftest.py`, `valueleaf_stage_selftest.py`, `viewer_protocol_check_unit.py`, `deck_modes_test.py`, `deck_case_resolution_check.py`.

The engine-using checks `mtg_cli_selftest.py`, `batch_resume_check.sh`, `batch_shared_abandon_check.sh` and `keepgen_check.sh` are not run automatically either.

**Change:** add `test/tooling_checks.sh` that runs the engine-free ones and prints one line each. Call it from regression.sh's side stages. I ran only the lockstep check, so run the others by hand first; some may have rotted.
**Related:** the prior review and `TurnSolver_cpp_8.md` discuss retiring one signature builder. Until then this check is the guard.

### scripts_b-4. Scripts still set flags the engine no longer reads, so their arms are identical
**Bug / dead code. Value high. Effort S. Risk low.**
COUNTED: compared the `MTG_*` names set by scripts with the quoted names in `src/`.

| Deleted flag | Scripts still using it |
|---|---|
| `MTG_FULL_DEPTH` | `test/ab_overnight.sh`, `test/fd_overnight_ab.sh`, `test/fd_quick_ab.sh` |
| `MTG_DISCARD_PICK` | `test/discard_pick_bound.sh` |
| `MTG_REPLICATE_DIM` | `test/probe_replicate_ab.py` |
| `MTG_ORDER_TRACE`, `MTG_STOMPY_TT_LITERAL`, `MTG_STOMPY_WT_LITERAL` | `scripts/stompy_order_counterexamples.py` |
| `MTG_BP_NO_GREEDY_CONT`, `MTG_BP_CANON_*` | `scripts/wall_probe.sh`, `scripts/units_probe.sh`, `gen_canon_gate.py`, `gen_ef_gate.py`, `gen_soundrecipe_gate.py`, `gen_tight_gate.py` |
| `MTG_BP_ARM_NEW` | `scripts/lever_sweep.sh:37` |
| `MTG_DIG_DEFER_MAIN2`, `MTG_DIG_TWIN_LAST` | `scripts/dig_choice_ab/` |
| `MTG_UNIT_SITES` | `scripts/fungus_slowgame_profile.sh:108` |

An A/B on a deleted flag reads as "no effect". The engine does warn (`WarnUnknownMtgFlags`, `src/core/FlagRegistry.cpp`), but drivers send stderr to a file nobody reads.
**Change:** (a) make `h_batch` in `test/lib/harness.sh`, `deck_compare.py` and the other batch drivers fail when stderr contains `[flags] WARNING`. (b) Delete the five `test/` scripts (380 lines) and the scripts whose only purpose was the deleted flag. In `wall_probe.sh`, only the arms I matched are dead; I did not check the others.
**Verify:** set a made-up `MTG_X=1` and confirm the driver stops.

### scripts_b-5. `test/`: 34 more finished or broken scripts, about 2,780 lines
**Dead code. Value high. Effort S. Risk low.**
COUNTED by the same name search; line totals from `wc`. No live tool calls any of them; a few call each other.

**a. Call `test/exhaustive_chunked_gen.sh`, which does not exist, or belong to that campaign (323 lines):**
`burn_mm6_overnight.sh`, `mm6_full_supervisor.sh`, `mm6_overnight_chain.sh`, `mm6_ab_chain.sh`, `mm6_newvsold_ab.sh`.

**b. Use flat paths such as `decks/burn.txt` that predate the per-deck folders, or only drive scripts that do (1,371 lines):**
`burn_new_vs_old_overnight.sh`, `d5_budget_sweep.sh`, `keepmodel_burn_3way.sh`, `keepmodel_burn_bottom_3way.sh`, `keepmodel_burn_confound.sh` (fix the skill first, see 2), `keepmodel_fix_probe.sh`, `keepmodel_insample_ab.sh`, `keepmodel_overnight.sh`, `keepmodel_overnight_chain.sh`, `keepmodel_score_ab.sh`, `keepmodel_score_ab_chain.sh`, `keepmodel_ab_widseeds.sh`, `keepmodel_select.sh`, `keepmodel_r_sweep.sh`, `regen_profiles_overnight.sh`, `patch_reference_mulligans.py`. The last one writes to reference files, so it is the one most worth removing.

**c. No mention anywhere (1,086 lines):**
`audit_overnight.sh` (see 7), `goblins_rank_ab.sh`, `goblins_tutor_states.py`, `keepmodel_3way_ab.sh`, `keepmodel_regression_audit.sh`, `keepmodel_turnregret.py`, `keepraw_hybrid_quad.py`, `label_bench.sh`, `nowin_cache_check.sh`, `nowin_depth_curve.sh`, `th_discard_power_ab.sh`, `valueleaf_scale_ab.sh`, `bloodsun_reference_firstturn.py`.

**d. Second pass, not yet safe to call dead.** These are cited by design docs, and some by comments in `src/`: the other `th_*`, `edf_*_ab`, `label_*`, `nowin_*`, `keepraw_*` (~2,100 lines), `goblins_*` trainers, `sv_hold_ab`, `subset_filter_ab`, `etb_gate_ab`, `fungus_cert_joint_ab`, `dup_legend_prune_ab`. Check each lever's status first.

**Keep:** `keepmodel_exhaustive_ab.sh`, `keepmodel_early_stop.py`, `keepmodel_pool_ab.py`, `keep_adoption_attribution.py`, `keep_reconstruct_ab.sh`, `tier_cost.py`, `ladder_value_leaf_check.sh`, `regression_deck.sh`. `combo_off_replay_hunt.py` looks like a one-off but nine live tools import it (see 12).

**Why the folder matters:** `push_queue.py` gates everything under `test/`, so each one-off there costs a lease. Put new one-offs in an ungated folder.

### scripts_b-6. `scripts/` n-z: finished campaigns, about 6,800 lines
**Dead code. Value high. Effort S. Risk low.**
COUNTED: no code or skill calls these, except where noted.

| Group | Files | Lines | Evidence |
|---|---|---:|---|
| WhiteKnights study | `wk_*` | 2,200 | Cited only by design docs. Eight shell files `cd` to the primary checkout, so from a worktree they test another tree. `wk_engine_neutrality.sh:39-43` creates a worktree in `/tmp`, which CLAUDE.md forbids. |
| Card tournament | `tourney_*` | 2,365 | Its input, `logs/tourney`, is absent on this box. The live route is `deck_compare.py`. |
| Mirrorwing, August | `overnight_mirrorwing.sh`, `overnight_analyse.py`, `nc_and_screen.sh`, `nc_rerun.sh`, `nc_analyse.py`, `slot_stratify.py`, `paysac_rank_sweep.sh`, `paysac_rank_report.py` | 861 | Hard-coded checkout; its input, `logs/overnight`, is absent on this box. The `paysac` pair calls itself throwaway scaffolding. |
| Stompy freeze | `stompy_build_candidate.py`, `stompy_h2h.py`, `stompy_h2h_score.py`, `stompy_order_counterexamples.py` | 417 | One comparison; the last also uses deleted flags. |
| Single files | `site9_post_gen_gates.sh`, `units_probe.sh`, `wall_probe.sh`, `rollout_divergence_digest.py`, `why_strata.py`, `why_diff.py`, `win_turn_histogram.py`, `stage1_census.sh`, `stage1_collect.py`, `vlq_supervisor.sh`, `vlq_heartbeat.sh` | 955 | One-off or broken. The `vlq_` pair is item 8 of the prior review. The digest script needs the skill edit in finding 8. |

**Change:** delete, or move to `scripts/attic/`. The `wk_` and `tourney_` groups are the reproduction recipe behind published results, so attic suits them better. Logs missing here may exist on another machine; check before deleting `tourney_*`.
`why_card.py` complements `deck_compare.py` and should stay.

### scripts_b-7. `audit_overnight.sh` prints an "accept-safe" verdict from the wrong column
**Bug. Value medium. Effort S (delete 25 lines). Risk none.**
READ `test/audit_overnight.sh:13-14`: `paste gt new | awk '{ow=$2; nw=$4}'`. Win files now have three columns (game, turn, digest), so `$4` is the new file's game number, not its win turn. Every count and the verdict are therefore meaningless. It also judges by win rate, which the repo no longer uses. Nothing references it; `audit_changed_games.py` replaced it.

### scripts_b-8. The analyze-deck skill teaches a loop on an instrument that was deleted
**Docs / dead code. Value medium. Effort S (~100 lines). Risk none.**
READ `.claude/skills/analyze-deck.md:833-837` and `scripts/rollout_divergence_digest.py` (95 lines): both depend on `MTG_DIVERGENCE_LOG`. A comment at `src/ai/AIEngine.cpp:6545` records its removal on 2026-09-30. An agent following the skill gets an empty log, which looks like "no divergence".
**Change:** remove the skill step and the script together. The design doc can stay as history.

### scripts_b-9. regression.sh: no per-tier lock, and accept trusts leftovers
**Bug. Value high. Effort S (~20 lines). Risk low.**
- READ: two runs of one tier in one checkout share `test/logs/<mode>/batch.log`, the results file and the wins folder. COUNTED: no `flock` in `regression.sh`. `suite_gate.py --cost` also launches tier runs. INFERRED: this could explain the batch.log "truncated to zero" noted beside `BATCH_BACKUP`.
- READ `:466`: the results file is emptied at the start. READ `:177`: accept checks only that it exists. After an aborted run, accept can succeed with nothing to promote and still rewrite the ground-truth header.
- READ: that header names HEAD at accept time, not the commit stored in `mtg.run.meta`.
- READ: `mtg.run.diff` from an earlier dirty run is not removed by a later clean run. Accept copies it to the baseline, and `explain_game.py` applies any `.diff` it finds without checking `git_state`. It can then replay the baseline with the wrong card data.

**Change:** take `flock -n` on `$LOGDIR/.lock`; refuse an empty results file; delete the old `.diff` at snapshot time; write the header from the meta file.
**Verify:** abort a run, then `--accept` must refuse. The prior review's lock item covers cross-session heavy jobs, not this.

### scripts_b-10. Ten parsers of `regression_cases.sh`; four break on current rows
**Refactor / bug. Value medium. Effort M. Risk low.**
- READ: `deck, depth, seed, games, budget = spec.split()` appears in `test/karoo_tap_in_response_ab.sh`, `mana_tap_order_ab.sh`, `restricted_mana_rank_ab.sh` and `goblins_swing_lethal_ab.sh`. Eight case rows now carry a sixth field (a game index), and any such row raises `ValueError`.
- READ: separate parsers also live in `scripts/suite_gate.py`, `verify_deck.py:499-530`, `landing_scope.py:46`, `mana_oracle.py:75`, `test/explain_game.py:33-56` and an awk block at `scripts/mullgen.sh:281`.
- READ `scripts/verify_deck.py` (~line 645): "in suite" is a substring test over the whole file, comments included, so a deck merely mentioned in a comment counts. It affects a disclosure only.

**Change:** move `suite_gate.py`'s parser to `test/lib/suite_cases.py`, which `pgo_train_manifest` already reuses in effect. Give it a manifest-writing mode, and use `deck_key` for the "in suite" test. Delete the four A/B scripts instead if their questions are settled.

### scripts_b-11. No shared code for reading results, and the copies disagree
**Refactor. Value medium. Effort M. Risk low if done per caller.**
COUNTED across the snapshot's Python files:

| Task | Files doing it themselves |
|---|---:|
| Read `.wins` | 25 (18 named reader functions) |
| Parse `[win]` lines | 28 |
| Paired t / standard error | about 48 |
| Parse the `played=` job line | 64 |

They differ in ways that change answers: a loss is `turn < 0` in some and `turn <= 0` in others; the loss score is a hard-coded 9 in about 20 places, which is right only for `max_turns` 8; some skip two-column rows silently. `h_wins_diff` in `test/lib/harness.sh` ignores games missing from the variant.
**Change:** add `scripts/lib/results.py` with `read_wins`, `read_win_lines`, `parse_job_line`, `score(turn, max_turns)` and `paired(a, b)`, which reports unmatched games. Convert live tools only, after the deletions in 5 and 6. `scripts/paired_wins.py`, `win_divergence.py` and `test/paired_arms.py` can then become one tool.

### scripts_b-12. The claude-play client library is hidden inside a "hunt" script
**Refactor. Value medium. Effort M. Risk low.**
COUNTED: about 40 Python files drive `--claude-play`, and about 15 define their own step or session code. READ: nine live tools import `Session`, `REPLAY_ENV` or `result_of` from `test/combo_off_replay_hunt.py` (1,846 lines), among them `ref_handoff`, `ref_promote`, `ref_review` and `search_default_check`.
**Change:** move those names to `test/lib/claude_play.py`, leave a re-export behind, then convert the private copies as they are touched. The hunt logic can then retire separately.

### scripts_b-13. viewer_checks.sh skips silently and misses fourteen checks
**Missing check. Value medium. Effort M. Risk low.**
- READ `test/viewer_checks.sh` (544 lines): repeated `if tool exists and file exists` blocks. A renamed check is skipped with no message.
- READ: `--help` prints a fixed line range that stops before the usage text.
- COUNTED, not called by it: `viewer_valve_cover_check`, `viewer_coin_counter_check`, `viewer_cycle_pin_check`, `viewer_cycle_seed_valve_check`, `viewer_menu_prefix_check`, `viewer_plan_space_check`, `viewer_step_latency`, `cantrips_protocol_check`, `gods_plan_menu_check`, `claude_play_menu_index_check`, `claude_play_trick_order_check`, `upkeep_priority_protocol_check`, `search_default_check`, `play_cap_coverage_check` (all `.py`).
- `viewer_cycle_seed_valve_check` and `viewer_menu_prefix_check` need a second, older binary, so they are probably one-offs to delete.
- READ `.github/workflows/build.yml`: CI runs two node checks. Nothing runs `viewer_checks.sh` itself.

**Change:** one table of (name, needs, command) and one loop that prints PASS, FAIL or SKIPPED with the reason. Fail if a `*_check.py` file is neither in the table nor on an explicit exclusion list.

### scripts_b-14. 112 scripts choose their engine binary by hand
**Refactor. Value medium. Effort M. Risk low.**
COUNTED: 117 files in my area name `build/Release/mtg`; 112 of them use neither `harness_bin` nor `scripts/engine_bin.py`. They ignore the faster PGO build, and most ignore `MTG_BIN`. Live examples: `verify_deck.py`, `scenarios.sh`, `snapshot_bin.sh`, `play_invariants` and the viewer checks.
**Change:** convert the live ones only; the deletions above remove many. Quick checks run straight after an edit should keep Release, which `harness_bin` already selects when `src/` is dirty.

### scripts_b-15. classify_turn_later.sh may grade a different engine from the run
**Bug. Value medium. Effort S. Risk none.**
READ `test/classify_turn_later.sh`: its comment requires the same binary the run used, but it calls `harness_bin`, which returns the current build. The run's own copy is `test/logs/<mode>/mtg.run`.
**Change:** use that copy; fall back to `harness_bin` only with a printed warning.

### scripts_b-16. The changed-game audit runs one game at a time
**Inefficiency. Value medium. Effort M. Risk low.**
READ `test/audit_changed_games.py`: it explains up to 20 games, each on two binaries, serially and single-threaded. MEASURED from existing logs: usually 2-90 s, but 540 s and 600 s when many games moved.
**Change:** build one manifest per binary and run two pooled batches, then diff. INFERRED: the slow cases should fall to roughly the longest single game.

### scripts_b-17. check_paths.sh reports so much noise that it cannot be used
**Tooling. Value low. Effort S. Risk none.**
RAN `test/lib/check_paths.sh`: "601 dead path(s) across 145 file(s)". Its README says 52 across 11. The snapshot omits most of `decks/` and all of `references/`, which inflates my number. Independently of that, READ: its pattern cannot hold a space, so every deck with a spaced name looks dead; it scans itself; and it skips `test/*.py`.
**Change:** after the deletions, accept quoted paths with spaces, skip comments and itself, include Python, and add it to `tooling_checks.sh`. Otherwise remove it.

### scripts_b-18. New evidence on two items of the prior review
**Bug. Value medium. Effort S. Risk none to play.**
- **Item 7 (two heavy locks): there is a third.** READ `scripts/box_lane.sh:4,20`: it names `build/scratch/claude_box.lock`.
- **Item 8 (value-leaf "play unchanged"): a second route to the same false result.** READ `scripts/valueleaf.sh:878-891`: only `phase_freeze` builds Release, and it is skipped on a resume. `harness_pgo_ensure` (`test/lib/harness.sh:104`) does nothing with `MTG_PGO=0` and falls back to Release if the PGO build fails. `harness_bin` does not check Release's age. So after `src/` moves, a resume in that state fingerprints the OLD binary, gets "PLAY UNCHANGED", and re-stamps every chunk as the new source. **Change:** rebuild Release in `check_freeze` before calling `play_fingerprint`.

### scripts_b-19. Comment bulk, misplaced code and dangling names
**Docs / style. Value low. Effort M. Risk low.**
- COUNTED: `test/regression_cases.sh` has 1,146 comment lines out of 3,308; `scripts/valueleaf.sh` has 887 out of 1,998. Some case comments describe the retired 3x cost rule. Move the history to each deck's analysis doc; keep the reason for the current row.
- COUNTED: `docs/design/` holds 63 Python files (8,376 lines) of one-shot drivers. Move them to an attic.
- READ: `scripts/attic/README` says nothing references the folder, but `valueleaf.sh` and `hinata_valueleaf_pipeline.sh` use `train_eval_gbdt.py` / `train_eval_model.py`. Move those two back out, or a cleanup of the attic will break value-leaf training.
- COUNTED: 54 script names in comments no longer resolve, for example `valueleaf_table_to_metadata.py`, `tier_helper.py`, `ref_line_replay.py`.
- READ `scripts/suite_gate.py`: a 115-line docstring argues both sides of units versus ms while the constant is `"ms"`. Keep the current rule and a pointer.

### scripts_b-20. Small items
**Low value. Effort S each.**
- `regression.sh` handles a batch exit code of 128 or more, but never prints codes 1-127. The missing cases still fail, without the cause.
- `regression.sh`'s Hinata weight special case has no effect for jobs already in `job_cost.tsv`, which covers the known keys.
- `test/scenarios.sh`'s header says about 540 fixtures; there are 873. From existing timings, nine account for 30-35% of the 1,011-1,292 summed seconds (`hinata_remand_cantrip_after_karoo` alone about 90 s). This is about 1% of a full smoke's CPU, so it is not a priority.

## Suggested order
1. Small fixes that prevent wrong results or lost runs: 1, 2, 9, 15, 18, and part (a) of 4.
2. Deletions: 5, 6, 7, 8. Batch those under `test/` into one landing.
3. Wire up the checks: 3, 13, 17.
4. Shared libraries last, on the smaller code base: 10, 11, 12, 14.

## Healthy; leave alone
Tier result parsing and `--deck` accept filtering; `job_cost.py`; `play_rows_check.py`; `check_gt_logs.py` (its average assumes `max_turns` 8); `push_queue.py`; `suite_gate.py`'s stale-log guard; `scenarios.sh` scheduling; `ref_bench.py` pooling; `verify_deck.py`'s treatment of checks that did not run; `harness.sh`'s announced PGO fallback; batch resume.

## Coverage
- **Read closely:** `regression.sh`, `lib/harness.sh`, `lib/job_cost.py`, `lib/play_rows_check.py`, `lib/check_paths.sh`, `audit_changed_games.py`, `check_gt_logs.py`, `explain_game.py`, `classify_turn_later.sh`, `scenarios.sh`, `confound_gate_check.sh`, `audit_overnight.sh`, `vol_stage.py`, `units_probe.sh`, `wall_probe.sh`, `safe_worktree_remove.sh`, `worktree_audit.py`; most of `ref_bench.py`; the first half of `suite_gate.py` and `verify_deck.py`; the landing, hook and closure parts of `push_queue.py`; the freeze and fingerprint parts of `valueleaf.sh`.
- **Skimmed (header, grep, references):** all other scripts in range, including the viewer checks, `wk_*`, `tourney_*`, `keepraw_*` and `keepgen_check.sh`.
- **Not reached:** the other `valueleaf.sh` phases; internals of `ref_promote`, `ref_review`, `turn_census`, `prepay_recheck`, `gt_line_playable`, `viewer_protocol_check` and `combo_off_sweep`; last-touch dates; whether each finished A/B's lever still awaits a USER decision.
