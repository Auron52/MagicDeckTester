# Tests, scripts and tooling: merged recommendations

This joins 26 findings from 17 reports into 17 items. Each was checked by a second reviewer: 13 were confirmed and 13 corrected, and the corrections are applied here.
None is unchecked. I read the code again for items 1 to 10 and mark what I added or changed. Nothing was built or run for this page.

Unless a path says otherwise, line numbers are for the snapshot in `build/scratch/review2/tree`. That export has no `decks/`, `references/` or `test/*.js`.
For the JavaScript tests I read file names from the commit checked out in the `shrines-rb` worktree; the 87 and 72 deck counts in item 2 come from the source reports.

Effort: S = one small change, M = several files or a new test, L = a project.

## Summary

1. **The main problem is checks that exist but never run.** Eleven engine-free self-tests, four viewer or mulligan page checks, and the engine's exactness checks are started by no script. Of the engine's 120 `MTG_*VERIFY*` flag names, no script sets any; unit tests mention 11.
2. **One failed game can throw away a whole tier run,** without saying which game it was.
3. **Some scripts compare a build with itself,** because the flags they set were deleted from the engine.
4. **The compiler is not asked for warnings on Linux.** Five functions that nothing calls went unnoticed.
5. **The largest test gap is executor against rollout.** Hundreds of comments ask people to keep the two in step. No test compares them card by card.

Nothing here changes how a deck plays. A new check may find a real bug, and fixing that bug could.

**Suggested order:** items 1, 3 and 2 first (small, independent). Do item 6 before any file is split. Then 4 and 5, then the larger tests (8, 9, 11).

## Ranked list

| # | What to do | Value | Effort | Size | Can play change? | Risk | Source |
|---|---|---|---|---|---|---|---|
| 1 | Name the game when a worker fails | High | S | +15 to 30 lines | No | Low | safety-3 |
| 2 | Run the self-tests and page checks that already exist | High | S-M | +100, about -150 | No | Low | scripts_b-3, scripts_b-13, viewer-14, viewer-6, scripts_a-19, scripts_b-17 |
| 3 | Delete scripts and skill steps that set deleted flags | High | S | -170 certain, -500 to 900 with old probes | No | None | flags_a-2 |
| 4 | Turn on compiler warnings, one at a time | High | S, then M | +10 CMake lines, plus fixes | No, unless a warning exposes a bug | Low; one full rebuild | style-1 |
| 5 | One small script for flag and style rules | High | M | +150 to 250 lines | No | False alarms; needs an allow-list | flags_a-14, style-8 |
| 6 | Make path-dependent checks survive code moves | Medium | S | about 30 lines | No | Low | architecture-10 |
| 7 | Reconnect the cast-order trace; delete three dead diagnostics | Medium | S | about -210, +5 | No | None | unreferenced-9 |
| 8 | Test each card through both the executor and the rollout | High | M-L | over +250 lines | No; fixes it leads to may | Many small differences at first | exec_vs_rollout-10 |
| 9 | Run the engine's exactness checks on a few games | High | M | +60 lines and a script | No | Tier time; some known mismatches | TurnSolver_cpp_2-6 |
| 10 | Unit tests for journal resume and batch manifests | Medium | M | about +150 lines (my estimate) | No | Touches generator code | unit_tests-7 |
| 11 | Card tests for Mirrorwing, Treefolk, CMC Burn, Buyback | Medium | M | about 25 cases | No; fixes may | None | unit_tests-8 |
| 12 | Tidy `mullgen.sh` | Medium | S | about -45 lines | No | Low | scripts_a-18 |
| 13 | One heavy-job lock; a memory floor that fits the machine | Medium | S | about 10 lines | No | Check for nested locks | scripts_a-17 |
| 14 | Remove leftovers of the old executor breakpoint path | Medium | S | about -40 lines | No | Low | ai_rest-3 |
| 15 | Count deeper passes that return a later win | Medium | S | under +25 lines | No | None | perf_algo-8 |
| 16 | Move test-only storage checks out of `TurnSolver.cpp` | Low | S or M | moves about 600 lines | No | Low | TurnSolver_cpp_10-3 |
| 17 | Small items (list at the end) | Low | S each | | No | Low | SpellEffects_h_4-16, DecisionProviders_cpp_1-16, analyzer-10, scripts_b-20 |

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

## 4. Turn on compiler warnings

**Rechecked.** The only warning options in the build files turn one warning off (`CMakeLists.txt:850-851`). Five file-local functions are never called, which `-Wunused-function` would report:

| Function | Where | Before deleting |
|---|---|---|
| `ExecFailedCastNoResolve` | `src/ai/AIEngine.cpp:596` | Do it with item 14; it is the only reader of a per-job flag |
| `ExecBindContinuationLine` | `src/ai/AIEngine.cpp:608` | Five comments call it the live executor route (`TurnSolver.cpp:95456`, `EngineFlags.h:746`, `ManaPayment.h:1330, 1341, 1452`). Confirm that the shared apply does this job now, then correct them |
| `BpResolveLandEnabled` | `src/ai/AIEngine.cpp:774` | Its long comment still says "default ON". Confirm that the land drop it guarded is handled by the shared apply |
| `BpNameOf` | `src/ai/AIEngine.cpp:3981` | Four comments elsewhere refer to it |
| `LegendLandOnlyEntryRouteParams` | `src/ai/TurnSolver.cpp:116770` | Named in a comment at line 116742 |

**Change:** make one reporting build with `-Wall -Wextra` and sort the output; the volume is unknown. Then make these errors one at a time, once each is clean: `-Wunused-function`, `-Wunused-variable`, `-Wreturn-type`, `-Wswitch`, `-Wparentheses`. Only report `-Wmaybe-uninitialized`. Leave `-Wshadow` and `-Wsign-conversion` off.

## 5. One script for flag and style rules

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

## 6. Make path-dependent checks survive code moves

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

## 7. Reconnect the cast-order trace; delete three dead diagnostics

**Rechecked: none of these has a caller.**

| Diagnostic | Where | Action |
|---|---|---|
| `MTG_USER_ORDER_TRACE` | `TraceUserCastOrder`, `src/ai/ManaPayment.cpp:7024`; its note hook, `src/ai/DecisionProviders.cpp:42099` | **Reconnect** to the shared applier, about 5 lines |
| `MTG_ELVES_CHOSEN_CENSUS` | `src/ai/DecisionProviders.cpp:88055-88148` | Delete, 94 lines |
| `MTG_TRACE=hostproof` | `src/ai/TurnSolver.cpp:173408-173499` | Delete, 92 lines |
| Stranded-equip count | `src/core/GameLogger.cpp:301-309, 338-355` | Delete, 25 lines, with the uncalled `ResetDroppedCastNumbers` and `WasCastDroppedThisPlan` and the list they use |

The first matters most. Several cast-order documents give it as the way to check your order in real play, and six files in `scripts/critter_order_ab/` use it. It now prints only one Dragonstorm refusal message (`DecisionProviders.cpp:22122`), so an empty trace can be mistaken for "no violations".

## 8. Test each card through both the executor and the rollout

The two are kept equal largely by comments: reviewers counted over 1,100 "lockstep" or "mirrors the executor" notes in five files. `docs/design/rollout-executor-lockstep.md` numbers 16 bugs of this kind. **Rechecked:** eight test files use `AdvanceToFirstMainForTest`, all for hand-written cases, and `cards.json` holds 1,122 cards.

**Change**
- A table-driven test: for each nonland card, build a fixed board, resolve the card both ways and compare.
- The same for a turn boundary: `AdvanceToFirstMainForTest` (`src/core/GameEngine.cpp:1616`) against `SimulateEndAndStartNextTurnForTest` (`src/ai/TurnSolver.cpp:100814`).

**Correction to the source report:** `BoardsEqual` is the wrong comparison. It requires every field to match and returns only true or false. The test needs a comparison that ignores harmless differences (step, stack, pins) and prints the first field that differs. `VerifyPaySnapRestore` (`src/ai/ManaPayment.cpp:520`) is a model for permanents. Keep known differences in a short list with reasons.

Start with one deck's cards to learn how noisy it is.

## 9. Run the engine's exactness checks on a few games

Many speed-ups have a check mode that also runs the slow method and compares. The source report listed ten in `TurnSolver.cpp`.

**Rechecked and widened:** `src/` has 120 quoted flag names containing `VERIFY`, including modifiers such as `_WATCH` and `_DUMP`. No script sets one. Unit tests mention 11, and some other checks (the Vampires rules, the unlock-order tree) are compared with their slow twins in unit tests without the flag. A new card can therefore break an exactness claim unnoticed.

They also disagree on what a mismatch does. The Vampires check aborts (`TurnSolver.cpp:23683`), the payment memo prints the first ten (16810), and the unlock-order check prints and keeps the old answer (17375-17390).

**Change**
1. One helper that counts and prints mismatches and makes the process exit with an error.
2. One script that plays a few games per affected deck with the checks on. Run it with the occasional overnight tier, never per change. Keep it small, and leave out modifier flags.
3. When a check's slow method is deleted, delete the check as well.

**Do first:** `MTG_UO_DFS_VERIFY` may report mismatches that are not faults in the new method, because only the old search gets a later payment repair (`TurnSolver_cpp_2.check.md`, item 3). Settle that before including it.

## 10. Unit tests for journal resume and batch manifests

**Rechecked.** No unit test covers `ExhaustiveKeep.cpp`, `BatchRunner.cpp` or `KeepModelTrainer.cpp`. Six such files total 13,673 lines. Existing tests cover only table reading, one batch record format and the probe-carry gate. The resume code is where a 5.6-million-record journal was once lost.

**Tests to write**
- Each field that must refuse a resume, and is named when it does (`ExhaustiveKeep.cpp:4138-4146`): bucket and deck fingerprints, seed, K, `max_mull`, `equiv_seed`. Then play identity, depth and budget.
- **A different R must resume and keep every rollout** (`ExhaustiveKeep.cpp:4147-4163`, your ruling of 2026-10-19). The source report had this backwards.
- A rejected journal is renamed, never truncated.
- An unknown manifest flag is an error (already true, `BatchRunner.cpp:981-986`), and one job's flags do not reach the next.

The code already names each differing field, so moving the check into its own function is a modest change. Do it when no generation is running.

## 11. Card tests for four decks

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

The providers for CMC Burn, Mirrorwing, Treefolk and Creatureless Burn are named by no test apart from the deck routing table. Item 8 would cover part of this, so choose the cases after it exists.

## 12 to 16. Shorter items

**12. `scripts/mullgen.sh`** (scripts_a-18)
- The path of the journal backup is written to the report and then erased by `: > "$REPORT"`. It survives only on stdout. Log it again after that line. Do not move the truncation earlier: a refused run would then wipe the previous validation report.
- The refusal text about R can never print, because R is never compared. Delete it, about 14 lines.
- `scripts/lib/membudget.sh` contains only comments and a `:`. Delete it, its two `source` lines (`mullgen.sh:129`, `valueleaf.sh:299`) and the stale comment at `mullgen.sh:123-128`.
- Old journal backups are never pruned. See the question below.

**13. Heavy-job lock** (scripts_a-17; adds to tooling item 7 of the first review)
- `scripts/box_lane.sh:4, 20` names a third lock, `build/scratch/claude_box.lock`. It appears only in comments and no committed script takes it, so it is misleading text rather than a third lock in code.
- `scripts/heavy_run.sh:38` hands the lock on early only when 13 GB is free. The 11 GB machine can never reach that, so jobs there wait longer than needed. Derive the figure from the machine's memory.

**14. Leftovers of the old executor breakpoint path** (ai_rest-3, with part of item 4)
- Delete `m_bp_resolves` (`src/ai/AIEngine.h:371`) and its accessor (`test/unit/mtg_test_seam.h:171`).
- Delete `ExecFailedCastNoResolve`, its flag slot (`src/ai/HeuristicArm.h:395, 1650`), and the arm and header comment in `test/unit/test_dragonstorm_ritual_order.cpp:18, 98, 105`. Update `docs/design/executor-ritual-payable-order.md`.
- `m_cast_riders` (`AIEngine.h:492`) is used only by the test seam. Pass the value directly, then delete the member and correct the comments that call it live.
- No test needs restating: the third Dragonstorm test was already removed.

**15. Deeper passes that return a later win** (perf_algo-8)
- When a deeper pass completes, it normally replaces the earlier result without a comparison (`TurnSolver.cpp:155427, 162230`). A later win is worth a look; it is not always a defect.
- `MTG_IDPROJ_TRACE` (155354-155373) already prints what is needed for `FullSearchLine`: select lines with `aborted=0` and `win` greater than `prev`. Only the `SolveWithLookahead` half and a total are missing.
- Do not simply keep the better number. That was tried and rejected (`sampled-gate-ladder.md:871`).

**16. Test-only storage checks** (TurnSolver_cpp_10-3)
- Seven `...ForTest` functions at `TurnSolver.cpp:133872-134343` and `135378-135505` are used only by `test/unit/test_triad_permissions.cpp`. Move them when the file is split. They are about 0.35% of it, so this helps reading, not compile time.

## 17. Small items

| Item | Where | Action | Source |
|---|---|---|---|
| Two "must read 0" counters are never read | `src/core/SpellEffects.h:46017, 48343` | Check them in those cards' tests, about 10 lines. Do not delete them: they guard the no-greedy rule. Copy `test_westvale_abbey.cpp:453-466` | SpellEffects_h_4-16 |
| Six testing-only discard-fan flags | `src/ai/DecisionProviders.cpp:9164, 15021, 27126, 69226, 78694, 83132` | One shared flag, about -15 lines. It must be a per-job slot, because `test_accomplished_alchemist.cpp:2959` sets one. Five analysis documents name the old flags | DecisionProviders_cpp_1-16 |
| Four one-off analyzer flags | `src/analyzer/main.cpp`: `MTG_SCORE_HANDS_FILE`, `MTG_SCORE_ROLLOUT_LOG`, `MTG_SCORE_STABLE_PAIR_DRAWS`, `MTG_SCORE_R_START` | Delete unless the Blood Sun pair study resumes | analyzer-10 |
| Three alias flags | `MTG_KEEP_BENCH_ALIAS_REUSE`, `MTG_KEEP_BENCH_ALIAS_EXTRA_VALE`, `MTG_KEEP_BLOODSUN_ALIAS_COUNT_ONLY` | Decide with item 7 of `analyzer.md` | analyzer-10 |
| Nine undocumented analyzer flags worth keeping | `MTG_KEEP_BENCH_WAIT_S`, `_SEQ`, `_DUMP`, `MTG_KEEP_SKIP_DIGEST`, `MTG_KEEP_REPLAY_PICK`, `MTG_KEEP_FLIP_SWEEP` (default on), `MTG_KEEP_MONITOR_S`, `MTG_KEEP_ALIAS_COUNT_ONLY`, `MTG_EQUIV_SIG_OUT` | List them in the mulligan skill | analyzer-10 |
| Batch exit codes 1 to 127 are never printed | `test/regression.sh:736-750` | Print the code. The missing cases already fail, but without a cause | scripts_b-20 |
| Hinata scheduling weight | `test/regression.sh:542` | Keep. It still applies to a new Hinata row with no measured cost | scripts_b-20 |
| Fixture count in a header is out of date | `test/scenarios.sh` | Says about 540; there are 873 | scripts_b-20 |

## Question for you

- **Journal backups:** may `mullgen.sh` keep only the newest few? Each resume adds a full copy and nothing removes them. My recommendation is to keep the newest three and delete none until the finished table is written. Until you answer, leave them all.

## Not covered

- Ten of the eleven self-tests were not run, so some may fail when first connected.
- The number of compiler warnings is unknown.
- I did not re-derive the style counts in item 5 or the card counts in item 11; the item 11 counts were reproduced by the checker.
- I did not trace whether the shared apply replaces `ExecBindContinuationLine` and `BpResolveLandEnabled`. Do that before deleting either.
