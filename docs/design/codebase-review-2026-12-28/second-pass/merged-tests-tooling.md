# Tests, scripts and tooling: merged recommendations

This joins 37 findings from 27 reports into 24 items. Each was checked by a second reviewer: 19 were confirmed and 18 corrected, and the corrections are applied here.
None is unchecked. A third pass added 11 of the findings, marked **(3rd pass)**. I read the code again for items 1 to 10 and mark what I added or changed. Nothing was built or run for this page.

Unless a path says otherwise, line numbers are for the snapshot in `build/scratch/review2/tree`. That export has no `decks/`, `references/` or `test/*.js`.
For the JavaScript tests I read file names from the commit checked out in the `shrines-rb` worktree; the 87 and 72 deck counts in item 2 come from the source reports.
Items were renumbered in this version.

Effort: S = one small change, M = several files or a new test, L = a project.

## Summary

1. **The main problem is checks that exist but never run.** Eleven engine-free self-tests, four viewer or mulligan page checks, and the engine's exactness checks are started by no script. Of the engine's 120 `MTG_*VERIFY*` flag names, no script sets any; unit tests mention 11.
2. **Some checks that do run can pass when they should fail (3rd pass).** Many unit tests build hand cards with more data than real play gives them, and that hid three rule faults. The plan-cache checks compare 23 of about 125 fields of an action.
3. **One failed game can throw away a whole tier run,** without saying which game it was.
4. **Some scripts compare a build with itself,** because the flags they set were deleted from the engine.
5. **The compiler is not asked for warnings on Linux.** Five functions that nothing calls went unnoticed.
6. **The largest test gap is executor against rollout.** Hundreds of comments ask people to keep the two in step. No test compares them card by card.

Nothing here changes how a deck plays by itself. A new check may find a real bug, and fixing that bug could. In item 13, the guard is safe but adding a field to a fold may change play.

**Suggested order:** items 1, 3 and 2 first (small, independent), then 4 together with the three rule fixes it covers. Do item 7 before any file is split, and item 8 before item 10. Then 5 and 6, then the larger tests (9, 10, 15).

## Ranked list

| # | What to do | Value | Effort | Size | Can play change? | Risk | Source |
|---|---|---|---|---|---|---|---|
| 1 | Name the game when a worker fails | High | S | +15 to 30 lines | No | Low | safety-3 |
| 2 | Run the self-tests and page checks that already exist | High | S-M | +100, about -150 | No | Low | scripts_b-3, scripts_b-13, viewer-14, viewer-6, scripts_a-19, scripts_b-17 |
| 3 | Delete scripts and skill steps that set deleted flags | High | S | -170 certain, -500 to 900 with old probes | No | None | flags_a-2 |
| 4 | **(3rd pass)** Build test hand cards the way real play does | High | M | about 60 lines to start | No; the fixes do | Some tests may turn red, which is the aim | DecisionProviders_cpp_1x-4 |
| 5 | Turn on compiler warnings, one at a time | High | S, then M | +10 CMake lines, plus fixes | No, unless a warning exposes a bug | Low; one full rebuild | style-1 |
| 6 | One small script for flag and style rules | High | M | +150 to 250 lines | No | False alarms; needs an allow-list | flags_a-14, style-8 |
| 7 | Make path-dependent checks survive code moves | Medium | S | about 30 lines | No | Low | architecture-10 |
| 8 | **(3rd pass)** Make the plan-cache checks compare whole actions | High | S, then triage | about -100 lines | No | First run may report mismatches to sort | TurnSolver_cpp_5y-2 |
| 9 | Test each card through both the executor and the rollout | High | M-L | over +250 lines | No; fixes it leads to may | Many small differences at first | exec_vs_rollout-10 |
| 10 | Run the engine's exactness checks on a few games | High | M | +60 lines and a script | No | Tier time; some known mismatches | TurnSolver_cpp_2-6 |
| 11 | Reconnect the cast-order trace; delete three dead diagnostics | Medium | S | about -210, +5 | No | None | unreferenced-9 |
| 12 | **(3rd pass)** Let seven diagnostic flags print by themselves | Medium | S | about 20 lines | No | None | TurnSolver_cpp_1x-5 |
| 13 | **(3rd pass)** Guard the two hand-kept fold field lists | Medium | S guard, M review | about 40 lines | Guard no; adding a field may | Low | TurnSolver_cpp_2y-7 |
| 14 | Unit tests for journal resume and batch manifests | Medium | M | about +150 lines (my estimate) | No | Touches generator code | unit_tests-7 |
| 15 | Card tests for Mirrorwing, Treefolk, CMC Burn, Buyback | Medium | M | about 25 cases | No; fixes may | None | unit_tests-8 |
| 16 | **(3rd pass)** Warn when a new card turns off the Creature Giving filter | Medium | S | one test, one warning | No | None | DecisionProviders_cpp_2y-8 |
| 17 | **(3rd pass)** Make a new action kind fail to compile in `IsTrailingActivation` | Medium | S | about 15 lines | No | None | TurnSolver_cpp_6y-14 |
| 18 | **(3rd pass)** Delete the fit crossover gate (tell you first) | Medium | S | about -50 lines | No; it is off | Low | TurnSolver_cpp_11y-10 |
| 19 | Tidy `mullgen.sh` | Medium | S | about -45 lines | No | Low | scripts_a-18 |
| 20 | One heavy-job lock; a memory floor that fits the machine | Medium | S | about 10 lines | No | Check for nested locks | scripts_a-17 |
| 21 | Remove leftovers of the old executor breakpoint path | Medium | S | about -40 lines | No | Low | ai_rest-3 |
| 22 | Count deeper passes that return a later win | Medium | S | under +25 lines | No | None | perf_algo-8 |
| 23 | Move test-only storage checks out of `TurnSolver.cpp` | Low | S or M | moves about 600 lines | No | Low | TurnSolver_cpp_10-3 |
| 24 | Small items (list at the end) | Low | S each | | No | Low | SpellEffects_h_4-16, DecisionProviders_cpp_1-16, analyzer-10, scripts_b-20; **3rd pass:** TurnSolver_cpp_1x-10, TurnSolver_cpp_12x-6, DecisionProviders_cpp_3y-9, DecisionProviders_cpp_5x-7 |

## 1. Name the game when a worker fails

**Rechecked.** `src/runner` has no `catch`, and `set_terminate` appears nowhere in `src`. `RunGame` is called unprotected at `src/runner/BatchRunner.cpp:2701` and `src/runner/GoldFishRunner.cpp:1335`.
`throw std::` appears on 71 lines in `src/ai`, 29 in `src/core` and 39 in `src/cards`. Many are internal checks that a game can reach.

One exception therefore ends the whole process. Finished games are saved only for callers that pass `--resume` (`BatchRunner.cpp:1213`). The regression harness, `deck_compare` and `mullgen` do not, so they lose the run and get no deck, seed or game index.

**Change:** a `set_terminate` handler that prints the worker's job name, game index and a repro command. The job name and index are already set just before the call (`BatchRunner.cpp:2699`). This is smaller than catching around `RunGame`, and it does not carry on with a half-unwound game. Install it for the analyzer too, whose thread pools have the same gap. Never count the failed game as a loss.

## 2. Run the checks that already exist

**Rechecked: no script or CI job runs any of these.**

| Group | Files |
|---|---|
| Engine-free self-tests (11, in `test/`) | `check_plan_sig_lockstep.py`, `push_queue_test.py`, `test_suite_gate.py`, `audit_card_costs_selftest.py`, `explain_game_selftest.py`, `snapshot_replay_env_selftest.py`, `play_setting_beam_selftest.py`, `valueleaf_stage_selftest.py`, `viewer_protocol_check_unit.py`, `deck_modes_test.py`, `deck_case_resolution_check.py` |
| Page checks (4, in `test/`) | `viewer_modal_escape_check.js`, `viewer_upkeep_priority_check.js`, `mulligan_app_check.js`, `gods_coliseum_viewer_check.js` (the last is my addition) |
| Need the engine | `test/mtg_cli_selftest.py`, `test/batch_resume_check.sh`, `test/batch_shared_abandon_check.sh`, `test/lib/keepgen_check.sh` |

`check_plan_sig_lockstep.py` matters most: it compares two plan-signature builders that, by its own notes, drifted apart twice in two days. A reviewer ran it and it passes. The other ten were not run, so expect some to be out of date.

**Changes**
- Add `test/tooling_checks.sh`, which runs the engine-free tests and prints one line for each. Start it from `regression.sh`'s side stages. `push_queue_test.py` builds temporary git repositories, so it is slower than the rest.
- Rewrite `test/viewer_checks.sh` (544 lines) as one table of checks and one loop that prints PASS, FAIL or SKIPPED with a reason. Today a renamed check is skipped silently. This removes about 150 lines.
- Fail when a `*_check` file is neither in that table nor on a written exclusion list. Fourteen Python checks are missing from it now:
  - About nine are real candidates: `viewer_valve_cover_check`, `viewer_coin_counter_check`, `cantrips_protocol_check`, `gods_plan_menu_check`, `claude_play_menu_index_check`, `claude_play_trick_order_check`, `upkeep_priority_protocol_check`, `search_default_check`, `play_cap_coverage_check`.
  - Five belong on the exclusion list: `viewer_plan_space_check` (takes minutes, and says so), `viewer_step_latency` (a measurement), `viewer_cycle_seed_valve_check` and `viewer_menu_prefix_check` (need two binaries; probably finished one-offs), `viewer_cycle_pin_check` (takes a binary path).
- Share one jsdom page loader, and use one rule when jsdom is missing. Today one check exits 0 and another exits 2.
- Add `viewer_decision_types_check.js` and `viewer_modal_escape_check.js` to CI. They need only Node.
- Rebuild the mulligan page's deck list, which has 72 of 87 tables. Missing: Beasts, Black Drain, CMC Burn, Clerics, Creatureless Burn, Elves, Keep Mana, Maze's End, Shades, Storage Lands, Stuffy Doll, Treefolk, Walls, Wellwisher Elves, Zombies. Have `mullgen.sh` run `node tools/mulligan/build_deck_list.js` when it adopts a table. CI alone would miss this, because its path filter excludes `decks/` and `tools/mulligan/`.
- Run `scripts/generate_opponent_deck_pool.py --check` as a warning only. A hard failure would trip on any edit to one of its 50 lists, and refreshing the pool may change play.
- Fix `test/lib/check_paths.sh` or delete it. It cannot read paths with spaces, it scans itself, and it skips `test/*.py`, so its output is mostly noise.

## 3. Delete scripts and skill steps that set deleted flags

**Rechecked.** None of the flags below has a string in `src/`, so setting them does nothing.

| Where | Deleted flag | Action |
|---|---|---|
| `test/discard_pick_bound.sh:30` (71 lines) | `MTG_DISCARD_PICK` | Delete. It runs smoke and regression for three decks three times and always compares equal play |
| `scripts/rollout_divergence_digest.py` (95 lines); `.claude/skills/analyze-deck.md:834` | `MTG_DIVERGENCE_LOG` | Delete the script and steps 1 and 2 of the "Rollout-quality diagnosis" section. Keep its two guardrails and the worked example |
| `scripts/wall_probe.sh:56-84` | `MTG_BP_CANON_*`, `MTG_BP_NO_GREEDY_CONT` | Delete. Arms `noderoot`, `screcipe`, `canonall`, `tightrecipe` and `recroot` are now one arm |
| `scripts/gen_canon_gate.py`, `gen_soundrecipe_gate.py`, `gen_tight_gate.py`, `gen_ef_gate.py`, `units_probe.sh` | the same | Delete, or move to `scripts/attic/` |
| `test/fd_overnight_ab.sh:47`, `test/fd_quick_ab.sh:48`, `test/ab_overnight.sh:17` | `MTG_FULL_DEPTH` | Remove the token or delete the scripts. `ab_overnight.sh` still compares something real through its other arm |
| `scripts/bp_open/lock3.sh`, `scripts/bp_open/make_ab.py`, `scripts/dig_choice_ab/*`, `scripts/lever_sweep.sh` | `MTG_BP_WAVE_NEW_LAST`, `MTG_DIG_DEFER_MAIN2`, `MTG_DIG_TWIN_LAST`, `MTG_BP_ARM_NEW` | Finished experiments: delete or move |

Two notes. Comments in `src/ai/EngineFlags.h` and `TurnSolver.cpp` name `wall_probe.sh` and `units_probe.sh`; fix them in the same change. Unit tests that mention a deleted flag are fine.

## 4. Build test hand cards the way real play does (3rd pass)

**Rechecked.** In real play a card in the hand, library or graveyard is built by `DeckLoader::MakePlaceholder` (`src/deck/DeckLoader.cpp:160`). It carries only its name, so `IsLand()` and the mana cost read as empty until the code looks up the definition. Many tests copy the full definition card instead, and code that forgets the lookup passes them.

This has hidden real faults. The rules are described in `DecisionProviders_cpp_1x.md`, findings 1 to 3:

| Fault | Code | Test that hides it |
|---|---|---|
| Burn scry does not count lands in hand | `src/ai/DecisionProviders.cpp:3273` | `test/unit/test_burn_scry.cpp:40` |
| Keep Mana treats Exploration as useless with a land in hand | `src/ai/DecisionProviders.cpp:6103` | `test/unit/test_keep_mana_search_prunes.cpp:324` |
| Stuffy Doll reads no printed power for a reflector in hand | `src/ai/DecisionProviders.cpp:4054` | `test/unit/test_rfx_pipeline.cpp:2329` |

It is a wide habit. By a rough script count of mine, 177 of 434 unit test files put definition cards into a hand, library or graveyard, and 82 files each define their own name-only helper.

**Change**
- Add one shared test helper, for example `ZoneTestCard(name, number)`. `MakePlaceholder` is private and sets no card number, so either make it public or copy `PhCard` (`test/unit/test_placeholder_reads.cpp:52`), which sets the name, its hash and the number.
- Convert the three files above first, with the rule fixes. Then convert tests of providers and discard rules. The other files can follow when someone edits them.
- Add the script check already advised in `merged-bugs.md`, and extend it to indexed reads such as `looked[i].IsLand()` and to bare hand cards copied into a permanent (`probe.card = c`). The earlier scan covered only range-for loops. It can live in the script from item 6.

## 5. Turn on compiler warnings

**Rechecked.** The only warning options in the build files turn one warning off (`CMakeLists.txt:850-851`). Five file-local functions are never called, which `-Wunused-function` would report:

| Function | Where | Before deleting |
|---|---|---|
| `ExecFailedCastNoResolve` | `src/ai/AIEngine.cpp:596` | Do it with item 21; it is the only reader of a per-job flag |
| `ExecBindContinuationLine` | `src/ai/AIEngine.cpp:608` | Five comments call it the live executor route (`TurnSolver.cpp:95456`, `EngineFlags.h:746`, `ManaPayment.h:1330, 1341, 1452`). Confirm that the shared apply does this job now, then correct them |
| `BpResolveLandEnabled` | `src/ai/AIEngine.cpp:774` | Its long comment still says "default ON". Confirm that the land drop it guarded is handled by the shared apply |
| `BpNameOf` | `src/ai/AIEngine.cpp:3981` | Four comments elsewhere refer to it |
| `LegendLandOnlyEntryRouteParams` | `src/ai/TurnSolver.cpp:116770` | Named in a comment at line 116742 |

**Change:** make one reporting build with `-Wall -Wextra` and sort the output; the volume is unknown. Then make these errors one at a time, once each is clean: `-Wunused-function`, `-Wunused-variable`, `-Wreturn-type`, `-Wswitch`, `-Wparentheses`. Only report `-Wmaybe-uninitialized`. Leave `-Wshadow` and `-Wsign-conversion` off.

## 6. One script for flag and style rules

Two reports ask for nearly the same tool, so build one, for example `scripts/style_check.py`. It needs no install and can look only at added lines, so old code blocks nobody.

**Whole-tree rules. Make these fail first; they catch wrong statements, not taste.**
- A flag reader or other function that nothing calls. A quick version found `MTG_ACQ_DIG`, which a careful reading had missed.
- A per-job flag slot unused outside the flag table. Match whole files: this gave no false alarms on 1,229 slots, and found only the three slots already in the first review.
- A flag named in `test/`, `scripts/`, `tools/` or the skills with no string in `src/` (item 3).
- A comment whose "default on" or "default off" disagrees with the code. The report counts 49, a few of them false alarms.
- A `docs/design/` path that does not exist. The report counts 17.

**Report only:** a default-off flag whose comment says REJECTED, REFUTED, WITHDRAWN or NOT ADOPTED. A person must decide, because some wait for you.

**Added lines only, as warnings first:** over 120 columns, three or more statements on a line, comment blocks over 12 lines, three unnamed booleans in a row, empty `catch (...)`.

**Needed to keep it quiet:** judge each flag separately when a sentence names two, allow spaces in document paths, and allow-list build macros and script-only names.

Do not reformat the whole tree: it would conflict with every open branch and spoil `git blame`. Consider `clang-format` on changed lines later, and `clang-tidy` last.

## 7. Make path-dependent checks survive code moves

Do this before any large file is split. **Rechecked the first four rows.**

| Check | Depends on | If the code moves |
|---|---|---|
| `test/check_plan_sig_lockstep.py:16` | Both signature builders in `TurnSolver.cpp` | Stops with an error |
| `scripts/provider_audit.py:121` | Provider classes in `DecisionProviders.h` | Misses classes silently |
| `scripts/deck_compare.py:1536` | Card names in `DecisionProviders.cpp` and `.h` | Finds fewer, silently |
| `scripts/deck_compare.py:565` | `RawAt` call counts per file | Refuses |
| `test/explain_game_selftest.py:60` | Text of `src/main.cpp` | Fails |
| `cmake/EngineFingerprint.cmake:25`, `cmake/FlagRegistry.cmake:31` | Extensions `.h`, `.hpp`, `.cpp`, `.inl` | A `.inc` file would be missed, so do not use that extension |

**One is already out of date.** `deck_compare.py` registers 3 `RawAt` calls in `TurnSolver.cpp`; there are 11, and eight unlisted files also have calls. It therefore always refuses to carry finished games between arms. That is safe, but the saving is gone. Do not just raise the number: the script asks for a written soundness argument for each new call.

**Change:** have the scripts read all of `src/ai/`, and fail when they find nothing.

## 8. Make the plan-cache checks compare whole actions (3rd pass)

**Rechecked.** `solvememo::SamePlan` (`src/ai/TurnSolver.cpp:72057-72162`) decides whether a cached plan equals a fresh one. It is used by the checks for the solve memo, both main-phase memos, the enumeration memo and the greedy fold (72794, 72831, 131436, 163871, 164087, 167485, 173696-173698).

It lists the plan's own fields at length, but compares only 23 of about 125 fields of each action. Among those it ignores are `ability_mode`, `sac_source_id`, `sac_victim_id`, `chosen_float_color`, `enchant_target`, `player_target`, `alt_cost`, `kicked`, `bestow`, `cont_pins` and `cost`. A cached plan that enchants a different creature can therefore count as a match. A record of "0 mismatches" proves less than the comment at 72053 says.

**Change:** start from the default `operator==` that `Action` and `Plan` already have (`src/ai/TurnSolver.h:1101, 2568`), so a new field is compared unless someone excludes it by name.

**Do not use it unmodified.** `Action` holds four shared pointers (`cont_pins`, `rec_line_hold`, `rec_payment_traits`, `rec_s9d_seg`), and `==` compares their addresses. A freshly solved plan has new objects, so equal plans would look different. In the checker, work on copies: clear the `rec_*` fields and pure bookkeeping such as `move_tier`, and compare `cont_pins` by content. Leave `Action::operator==` itself alone, because the search uses it.

Every caller is check or probe code, so play cannot change. Expect mismatches on the first run. Each is either a field to exclude, with a reason, or a real gap in a cache key.

## 9. Test each card through both the executor and the rollout

The two are kept equal largely by comments: reviewers counted over 1,100 "lockstep" or "mirrors the executor" notes in five files. `docs/design/rollout-executor-lockstep.md` numbers 16 bugs of this kind. **Rechecked:** eight test files use `AdvanceToFirstMainForTest`, all for hand-written cases, and `cards.json` holds 1,122 cards.

**Change**
- A table-driven test: for each nonland card, build a fixed board, resolve the card both ways and compare.
- The same for a turn boundary: `AdvanceToFirstMainForTest` (`src/core/GameEngine.cpp:1616`) against `SimulateEndAndStartNextTurnForTest` (`src/ai/TurnSolver.cpp:100814`).

**Correction to the source report:** `BoardsEqual` is the wrong comparison. It requires every field to match and returns only true or false. The test needs a comparison that ignores harmless differences (step, stack, pins) and prints the first field that differs. `VerifyPaySnapRestore` (`src/ai/ManaPayment.cpp:520`) is a model for permanents. Keep known differences in a short list with reasons.

Start with one deck's cards to learn how noisy it is.

## 10. Run the engine's exactness checks on a few games

Many speed-ups have a check mode that also runs the slow method and compares. The source report listed ten in `TurnSolver.cpp`.

**Rechecked and widened:** `src/` has 120 quoted flag names containing `VERIFY`, including modifiers such as `_WATCH` and `_DUMP`. No script sets one. Unit tests mention 11, and some other checks (the Vampires rules, the unlock-order tree) are compared with their slow twins in unit tests without the flag. A new card can therefore break an exactness claim unnoticed.

They also disagree on what a mismatch does. The Vampires check aborts (`TurnSolver.cpp:23683`), the payment memo prints the first ten (16810), and the unlock-order check prints and keeps the old answer (17375-17390).

**Change**
1. One helper that counts and prints mismatches and makes the process exit with an error.
2. One script that plays a few games per affected deck with the checks on. Run it with the occasional overnight tier, never per change. Keep it small, and leave out modifier flags.
3. When a check's slow method is deleted, delete the check as well.

**Do first**
- Items 8 and 12. Until then, a clean result from the plan-cache or no-win checks proves less than it seems.
- `MTG_UO_DFS_VERIFY` may report mismatches that are not faults in the new method, because only the old search gets a later payment repair (`TurnSolver_cpp_2.check.md`, item 3). Settle that before including it.

## 11. Reconnect the cast-order trace; delete three dead diagnostics

**Rechecked: none of these has a caller.**

| Diagnostic | Where | Action |
|---|---|---|
| `MTG_USER_ORDER_TRACE` | `TraceUserCastOrder`, `src/ai/ManaPayment.cpp:7024`; its note hook, `src/ai/DecisionProviders.cpp:42099` | **Reconnect** to the shared applier, about 5 lines |
| `MTG_ELVES_CHOSEN_CENSUS` | `src/ai/DecisionProviders.cpp:88055-88148` | Delete, 94 lines |
| `MTG_TRACE=hostproof` | `src/ai/TurnSolver.cpp:173408-173499` | Delete, 92 lines |
| Stranded-equip count | `src/core/GameLogger.cpp:301-309, 338-355` | Delete, 25 lines, with the uncalled `ResetDroppedCastNumbers` and `WasCastDroppedThisPlan` and the list they use |

The first matters most. Several cast-order documents give it as the way to check your order in real play, and six files in `scripts/critter_order_ab/` use it. It now prints only one Dragonstorm refusal message (`DecisionProviders.cpp:22122`), so an empty trace can be mistaken for "no violations".

## 12. Let seven diagnostic flags print by themselves (3rd pass)

These flags collect data, but their summary is printed only when `MTG_ROLLOUT_STATS` (or the turn census) is also on (`src/ai/TurnSolver.cpp:2429`): `MTG_BF_CENSUS`, `MTG_DEDUP_CENSUS`, `MTG_NOWIN_VERIFY`, `MTG_BP_CONDEMN_WHYNOT`, `MTG_BP_PATHDEP_PROBE`, `MTG_BP_CASTSET_PROBE`, `MTG_FREE_EQUIP_DIAG`.

This has misled someone once: `slow-rollout-tail-and-the-uncharged-greedy-walk.md:300` records `MTG_BF_CENSUS` alone reading as zero.

`MTG_NOWIN_VERIFY` is a soundness check. It does print each failure at once (139684-139700). What stays hidden is the summary and its "NO POWER" line (2893), which says that nothing was tested. So a run that checked nothing looks like a pass.

**Change:** print each block when its own flag is on. The smallest version is one warning at start. Do it before item 10.

## 13. Guard the two hand-kept fold field lists (3rd pass)

Two functions in `src/ai/TurnSolver.cpp` decide when two things are the same, so that only one is searched. Each lists fields by hand.

| Function | Fields it does not read |
|---|---|
| `PermIsPlainForFoldImpl` (25766-25884) | `skip_next_untap`, `temp_indestructible`, `paired_with`, `islandize_target`, `lore_counters`, `created_by_number`, `pay_sac_eaten`, `etb_tap_pending`, `cond_haste` |
| `ActionFoldSig` (26329-26510) | 24 fields, among them `awaken`, `cast_from_top`, `haste_rider_hand`, `mint_gain`, `mint_hand_magnet`, `needs_cast_mask`, `cont_pins` |

`gained_control_this_turn` and `entered_this_turn` are also missing from the first, but on purpose. `created_by_number` belongs to tokens, which that function already refuses. `cast_from_top` is partly covered by the card number.

If two copies differ only in a field that is not read, one choice can be lost. No deck where this happens was found.

**Change**
- Add a unit test that sets each field in turn, and fails unless the fold reacts or the field is on an "ignored, because" list. A shared field list is the longer-term answer (`merged-refactor.md`, item 7).
- Do not rely on a size check. `src/ai/Dominance.h:250` already asserts the size of `Permanent`, and new fields are deliberately placed in padding, so the size does not change. At least name the fold in that message.
- Then decide the missing fields one at a time, starting with `paired_with`, `skip_next_untap` and `temp_indestructible`. Adding one may change play, always towards more options.

## 14. Unit tests for journal resume and batch manifests

**Rechecked.** No unit test covers `ExhaustiveKeep.cpp`, `BatchRunner.cpp` or `KeepModelTrainer.cpp`. Six such files total 13,673 lines. Existing tests cover only table reading, one batch record format and the probe-carry gate. The resume code is where a 5.6-million-record journal was once lost.

**Tests to write**
- Each field that must refuse a resume, and is named when it does (`ExhaustiveKeep.cpp:4138-4146`): bucket and deck fingerprints, seed, K, `max_mull`, `equiv_seed`. Then play identity, depth and budget.
- **A different R must resume and keep every rollout** (`ExhaustiveKeep.cpp:4147-4163`, your ruling of 2026-10-19). The source report had this backwards.
- A rejected journal is renamed, never truncated.
- An unknown manifest flag is an error (already true, `BatchRunner.cpp:981-986`), and one job's flags do not reach the next.

The code already names each differing field, so moving the check into its own function is a modest change. Do it when no generation is running.

## 15. Card tests for four decks

89 cards are never named in a unit test, and 75 of those are in a current decklist. About 62 to 64 card parameters belong only to such cards. The decks do have tier games; what is missing is a direct check of the rule.

| Deck | Rules to cover first |
|---|---|
| Mirrorwing Dragon | Gold Rush, Fists of Flame, Fortifying Draught, Ancestral Anger, Frontline Heroism |
| Treefolk | Dungrove Elder, Dauntless Dourbark, Scurry Oak, Wickerbough Elder, Great Oak Guardian, Leaf-Crowned Elder |
| CMC Burn | Blast of Genius, Calibrated Blast, Kaboom!, Shadow of Mortality, Earthquake Dragon |
| Buyback | Capsize, Spell Burst, Memory Crystal, Semblance Anvil |

Start with Mirrorwing and Treefolk, where most rules count something. Smaller gaps:
- Zombies: Death Baron, Cemetery Reaper.
- Minotaur: Sethron, Fanatic of Mogis, Slaughter-Priest of Mogis.
- Coin Flip and others: Stitch in Time, Chance Encounter, Yusri, Emeria, Rimescale Dragon, Boros Charm.

The providers for CMC Burn, Mirrorwing, Treefolk and Creatureless Burn are named by no test apart from the deck routing table. Item 9 would cover part of this, so choose the cases after it exists.

## 16. Warn when a new card turns off the Creature Giving filter (3rd pass)

The Orchard filter works only if every card in hand, library and graveyard is on a fixed list of names (`src/ai/DecisionProviders.cpp:26697-26708`; related code at 26554-26571, 26608 and 26784-26789). The list matches the shipped deck exactly. Any other card turns the filter off without a message.

In a deck comparison, the arm with the new card would then search a larger action list for the same budget. That would count against the new card. This effect is reasoned, not measured.

**Change:** keep the strict list, because the proof was made card by card. Add a unit test that the shipped list is covered, and a warning in `deck_compare.py --preflight` when an arm of this deck holds a card outside it.

## 17. Make a new action kind fail to compile in `IsTrailingActivation` (3rd pass)

`IsTrailingActivation` (`src/ai/TurnSolver.cpp:84846-84884`) lists 30 of the 41 action kinds and ends with `default: return false`. A comment asks people to keep it in step with the dispatcher. Today they agree, but a kind added only to the dispatcher would quietly count as "not an activation". The source report counts about 25 places that rely on the answer.

`HumanStepVerbFor`, a little further down (85257-85324), already turns a missing case into a compile error. **Change:** name the other 11 kinds, remove `default`, and put that guard in a macro pair that both functions use.

## 18. Delete the fit crossover gate (3rd pass)

`MTG_ESC_FIT_CROSSOVER` (`src/ai/TurnSolver.cpp:156697-156715, 156782-156794`) is off "pending the A/B", and `docs/design/shape-adoption-decisions.md:369` has said so since September. No script or test sets it.

The planned A/B would test the wrong thing. Of the 32 decks that ship this ladder shape, only 12 carry a crossover table, and all 32 ship without a learned leaf. The table was measured for a learned leaf, so it does not fit them.

**Change:** delete the gate, its counter and its report line, about 50 lines. Keep `TakeAtForCommitted` (156016), which other code uses, and correct its comment. See the questions below, since the record calls this owed work.
- Leave the "ladder" value of `fit_gate` (156840-156891). `fit-climb-fleet-screen.md:158-160` leaves that decision to you.
- `MulliganProfile::FallbackTakeAt` has no callers. Its deletion is already listed in `merged-style.md` (ai_rest-12).

## 19 to 23. Shorter items

**19. `scripts/mullgen.sh`** (scripts_a-18)
- The path of the journal backup is written to the report and then erased by `: > "$REPORT"`. It survives only on stdout. Log it again after that line. Do not move the truncation earlier: a refused run would then wipe the previous validation report.
- The refusal text about R can never print, because R is never compared. Delete it, about 14 lines.
- `scripts/lib/membudget.sh` contains only comments and a `:`. Delete it, its two `source` lines (`mullgen.sh:129`, `valueleaf.sh:299`) and the stale comment at `mullgen.sh:123-128`.
- Old journal backups are never pruned. See the question below.

**20. Heavy-job lock** (scripts_a-17; adds to tooling item 7 of the first review)
- `scripts/box_lane.sh:4, 20` names a third lock, `build/scratch/claude_box.lock`. It appears only in comments and no committed script takes it, so it is misleading text rather than a third lock in code.
- `scripts/heavy_run.sh:38` hands the lock on early only when 13 GB is free. The 11 GB machine can never reach that, so jobs there wait longer than needed. Derive the figure from the machine's memory.

**21. Leftovers of the old executor breakpoint path** (ai_rest-3, with part of item 5)
- Delete `m_bp_resolves` (`src/ai/AIEngine.h:371`) and its accessor (`test/unit/mtg_test_seam.h:171`).
- Delete `ExecFailedCastNoResolve`, its flag slot (`src/ai/HeuristicArm.h:395, 1650`), and the arm and header comment in `test/unit/test_dragonstorm_ritual_order.cpp:18, 98, 105`. Update `docs/design/executor-ritual-payable-order.md`.
- `m_cast_riders` (`AIEngine.h:492`) is used only by the test seam. Pass the value directly, then delete the member and correct the comments that call it live.
- No test needs restating: the third Dragonstorm test was already removed.

**22. Deeper passes that return a later win** (perf_algo-8)
- When a deeper pass completes, it normally replaces the earlier result without a comparison (`TurnSolver.cpp:155427, 162230`). A later win is worth a look; it is not always a defect.
- `MTG_IDPROJ_TRACE` (155354-155373) already prints what is needed for `FullSearchLine`: select lines with `aborted=0` and `win` greater than `prev`. Only the `SolveWithLookahead` half and a total are missing.
- Do not simply keep the better number. That was tried and rejected (`sampled-gate-ladder.md:871`).

**23. Test-only storage checks** (TurnSolver_cpp_10-3)
- Seven `...ForTest` functions at `TurnSolver.cpp:133872-134343` and `135378-135505` are used only by `test/unit/test_triad_permissions.cpp`. Move them when the file is split. They are about 0.35% of it, so this helps reading, not compile time.

## 24. Small items

| Item | Where | Action | Source |
|---|---|---|---|
| Two "must read 0" counters are never read | `src/core/SpellEffects.h:46017, 48343` | Check them in those cards' tests, about 10 lines. Do not delete them: they guard the no-greedy rule. Copy `test_westvale_abbey.cpp:453-466` | SpellEffects_h_4-16 |
| Six testing-only discard-fan flags | `src/ai/DecisionProviders.cpp:9164, 15021, 27126, 69226, 78694, 83132` | One shared flag, about -15 lines. It must be a per-job slot, because `test_accomplished_alchemist.cpp:2959` sets one. Five analysis documents name the old flags | DecisionProviders_cpp_1-16 |
| Four one-off analyzer flags | `src/analyzer/main.cpp`: `MTG_SCORE_HANDS_FILE`, `MTG_SCORE_ROLLOUT_LOG`, `MTG_SCORE_STABLE_PAIR_DRAWS`, `MTG_SCORE_R_START` | Delete unless the Blood Sun pair study resumes | analyzer-10 |
| Three alias flags | `MTG_KEEP_BENCH_ALIAS_REUSE`, `MTG_KEEP_BENCH_ALIAS_EXTRA_VALE`, `MTG_KEEP_BLOODSUN_ALIAS_COUNT_ONLY` | Decide with item 7 of `analyzer.md` | analyzer-10 |
| Nine undocumented analyzer flags worth keeping | `MTG_KEEP_BENCH_WAIT_S`, `_SEQ`, `_DUMP`, `MTG_KEEP_SKIP_DIGEST`, `MTG_KEEP_REPLAY_PICK`, `MTG_KEEP_FLIP_SWEEP` (default on), `MTG_KEEP_MONITOR_S`, `MTG_KEEP_ALIAS_COUNT_ONLY`, `MTG_EQUIV_SIG_OUT` | List them in the mulligan skill | analyzer-10 |
| Batch exit codes 1 to 127 are never printed | `test/regression.sh:736-750` | Print the code. The missing cases already fail, but without a cause | scripts_b-20 |
| Hinata scheduling weight | `test/regression.sh:542` | Keep. It still applies to a new Hinata row with no measured cost | scripts_b-20 |
| **(3rd pass)** `MTG_DUP_DIFF` can call different plans identical | `src/ai/TurnSolver.cpp:1780-1889` | It does not compare 21 choice fields, among them `putback_choice` and `ponder_choice`. Use `PbPlanMemberDiff` (132317), which compares over 100 plan members by name, if its output is short enough to group on; otherwise add the fields. About -45 lines | TurnSolver_cpp_1x-10 |
| **(3rd pass)** Two checks disturb the caller's counters | `src/ai/TurnSolver.cpp:166656-166659, 167480-167483` | A run with either check on may play differently from the run it checks (reasoned, not seen). Use one helper that derives quietly and restores everything, with an option to mute the work counters. It can replace about ten hand-written copies, about -40 lines. First delete the finished diagnostics in this area (TurnSolver_cpp_12x-4) | TurnSolver_cpp_12x-6 |
| **(3rd pass)** About 150 lines of Mirrorwing code serve only archived lists | `src/ai/DecisionProviders.cpp:41441-41485, 43608-43636, 43849-43931` | **Do not delete:** deck-update comparisons replay those lists. They cover Twinflame, Expedite, Luxurious Libation and Impolite Entrance, and no suite row plays them. Add one unit case per hook, or mark each block "archived list only" | DecisionProviders_cpp_3y-9 |
| **(3rd pass)** Two colour prunes ignore `MTG_UNPRUNE=etbcolor` | `src/ai/DecisionProviders.cpp:66520-66529, 68572-68582` | Jumbo Cactuar and Accomplished Alchemist need the one-line test that six other providers have. Until then an audit of those decks compares the prune with itself. Jumbo also lacks the "are all costs green?" test, so an off-colour screening card still gets green only; reuse the Green Stompy test (68125) | DecisionProviders_cpp_5x-7 |
| Fixture count in a header is out of date | `test/scenarios.sh` | Says about 540; there are 873 | scripts_b-20 |

## Questions for you

- **Journal backups:** may `mullgen.sh` keep only the newest few? Each resume adds a full copy and nothing removes them. My recommendation is to keep the newest three and delete none until the finished table is written. Until you answer, leave them all.
- **Fit crossover gate (3rd pass, item 18):** may it be deleted without its A/B? My recommendation is yes, because the table it reads was measured for a leaf these decks do not use. It stays off until you answer.

## Not covered

- Ten of the eleven self-tests were not run, so some may fail when first connected.
- The number of compiler warnings is unknown.
- I did not re-derive the style counts in item 6 or the card counts in item 15; the item 15 counts were reproduced by the checker.
- I did not trace whether the shared apply replaces `ExecBindContinuationLine` and `BpResolveLandEnabled`. Do that before deleting either.
- For the third-pass items outside the top ten (12, 13, 16, 17, 18 and the four in item 24), I rely on the checker for most counts and for facts about `decks/`. I opened most of the cited code.
- The effects in item 16 and in the counter row of item 24 are reasoned, not measured. No deck was found that shows the fold gap in item 13.
- The counts of 177 and 82 test files in item 4 come from a text search and are approximate.
