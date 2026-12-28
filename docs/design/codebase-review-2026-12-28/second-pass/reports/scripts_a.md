# Review 2: scripts/ (a to m), scripts/attic, scripts/lib

Read-only review of the snapshot at `/workspaces/MagicDeckTester/build/scratch/review2/tree`. All paths below are relative to it.
No engine, build or test was run. A few small Python imports and greps were.

Callers were searched by whole-word grep of each script's name over the whole snapshot (src, test, tools, scripts, docs, skills, cards.json).
`decks/` and `references/` are not in the snapshot, so nothing here was checked against real decklists.

**Play impact:** no finding here changes play. They touch tooling, or engine code that is off by default (6, 9). "Lines" are `wc -l` counts.

Overall: the main pipelines (`mullgen.sh`, `valueleaf.sh`, `deck_compare.py`, `landing_scope.py`) are carefully guarded.
The problems are (a) a few helpers that report or do the wrong thing quietly, and (b) about 12,000 lines of finished experiments kept beside live code.

---

## scripts_a-1. `mullgen_progress.py` reports the size-7 side as 100% final when it cannot find the log (bug, high)

- `scripts/mullgen_progress.py:97` defaults to `logs/{stem}_mullgen/gen.log`. `scripts/mullgen.sh:105-106` builds that directory from a KEY in which every character outside `A-Za-z0-9._-` becomes `_`. A folder with a space ("Mirrorwing Dragon") therefore never matches.
- With no log, `last_heartbeat` returns `{}`, `frozen` is `None` (l.114), and `report(..., locked=None)` treats None as "all locked" and prints `R FINAL for all N cell-sides 100.0%` (l.81-83). The sub side correctly falls back to 0, so the whole-table "completion" figure is overstated by the entire size-7 side.
- `.claude/skills/mulligan-profile.md:465` tells agents to run it with no log argument.
- Smaller faults in the same function: `cap = 30` is fixed (l.104) although the `complete` recipe is R=40; convergence is the substring "conv" anywhere in the last 400 kB (l.115); `stem = deck.name` ignores decks whose file stem differs from the folder; an empty journal divides by zero (l.124).

**Change:** share the KEY rule; print "unknown (no heartbeat log at ...)" when there is no heartbeat; read R from the journal header. About 20 lines. Risk low. Effort S.

## scripts_a-2. `analyze_deck.py` can erase a deck profile's rules (bug, high)

- `scripts/analyze_deck.py:486-500` (`UpdateDeckProfile`): if the existing profile cannot be parsed, `except Exception: pass` continues with a blank `{"version": 1, "mulligan": {}}`, adds scores and writes it over the file. Mulligan rules and the `value_play` settings are lost with no message.
- The write is not atomic, and it reformats the whole file. `derive_mullgen_setting.py` (`write_mull_gen`) documents why reformatting is unwanted and avoids it.

**Change:** exit with an error on an unreadable profile; write a temp file and rename. About 10 lines. Risk low. Effort S.

## scripts_a-3. `_ShedCensus` runs an unlimited-budget depth-3 search (inefficiency, high)

- `scripts/analyze_deck.py:1060-1079` builds jobs with `depth: 3`, `ignore_play_profile: True` and no `budget_ms`.
- In `ResolvePlaySettings` (`src/ai/MulliganProfile.h`, about l.409-440, reached from `src/runner/BatchRunner.cpp:1048-1059`) an explicit depth with an omitted budget resolves to budget 0, meaning unlimited.
- The docstring of `RunCostDiagBatch` in the same file (from l.897) records this very mistake as a run that "never finished on Bruna".
- It runs whenever the evidence run has no labelled discards.

**Change:** add `"budget_ms": 10`, as the evidence run uses. One line. Diagnostic output only. Effort S.

## scripts_a-4. `analyze_deck.py` rebuilds with raw `cmake` (bug, high)

- `RebuildProject` (`scripts/analyze_deck.py:800-812`) runs `cmake --build build --config Release`. CLAUDE.md forbids raw cmake, and the comment at l.50-51 says the script uses `./build.sh`.
- It names no target, so it builds everything in the default set, including `mtg-test` (`CMakeLists.txt:330` has no EXCLUDE_FROM_ALL; the targets at 767 and 791 do). It ignores `MTG_BUILD_JOBS`, captures all output, and fails in a fresh worktree with no configured `build/`.
- Every documented invocation passes `--no-rebuild`.
- The same stale command is printed as advice in `test/snapshot_bin.sh:22`, `scripts/mine_heuristics.sh:41`, `test/keepmodel_overnight.sh:72`, `test/regression.sh:325` and `scripts/audit_viewer_decisions.py:3828`.
- Also in this file: the docstring (l.21) lists `--games N`, which has no `add_argument`; it cites the missing `test/tools/kitty_ab/gen_shed_suite_manifest.py`.

**Change:** call `./build.sh` / `build.cmd`, or drop the step; fix the five messages. About 25 lines. Effort S.

## scripts_a-5. `scripts/attic` holds live pipeline code (refactor, high)

- `scripts/attic/README.md` says "Nothing runnable references these". `valueleaf.sh` runs three of them and a fourth is imported:

| File | Lines | Used at |
|---|---|---|
| `attic/valueleaf_depth_matrix.py` | 1,772 | `valueleaf.sh:1154, 1191` |
| `attic/valueleaf_table_to_metadata.py` | 773 | `valueleaf.sh:1261, 1301` |
| `attic/train_eval_gbdt.py` | 281 | `valueleaf.sh:1073` |
| `attic/train_eval_model.py` | 344 | imported by the GBDT trainer |

- That is 3,170 live lines under a "do not build new work" label. A cleanup that trusted the README would break every value-leaf run.
- The matrix script still handles `MTG_VALUE_REDO_MODE` (l.153, 247, 1315), which src no longer reads.

**Change:** `git mv` the four to `scripts/valueleaf/`, and update `valueleaf.sh`, `value-leaf.md`, `wk_valueleaf_cost_probe.py` and the comments at `src/runner/BatchRunner.cpp:382, 2304` and `src/ai/AIEngine.cpp:704`. The push queue computes its gated set, so check `push_queue.py closure` afterwards. Risk: a missed path; do it when no value-leaf run is in flight. Effort S.

## scripts_a-6. The rest of the attic can be deleted (dead-code, medium; after 5)

- No runnable caller was found for the remaining files: 59 files and about 3,900 lines (README included). Git history keeps them.
- Sixteen read flags that no longer appear in `src` (attic `MTG_*` names compared against src): `beam_depth_probe.sh`, `beam_growth_ab.sh`, `dragon_payoffprune_ab.sh`, `dragon_payoffprune_heldout.sh`, `dragon_prune_baseline_ab.sh`, `dragonstorm_keepgen.sh`, `esc_fallback_ab.py`, `single_climb_ab.sh`, `single_depth_ab.sh`, `single_nopredict_ab.sh`, `single_r_sweep.sh`, `valueleaf_adopt_lp.py`, `valueleaf_calibrate_trust.py`, `valueleaf_depth_mismatch.py`, `valueleaf_fallback_ab.py`, `valueleaf_startgate.py`. With the flags gone, their arms no longer select what the scripts say.
- `feature_collision` and `linear_ceiling` only import each other. `valueleaf_score_rows.py` is used only by `hinata_valueleaf_pipeline.sh` (finding 7).
- `ref_line_replay.py`: only a comment (`test/viewer_protocol_check.py:1285`) and docs name it. It imports the check, not the reverse. Its own usage text gives the old path. It is a general tool, so keep it if anyone still uses content-matched replay.

**Change:** delete, leaving one README line naming the last commit that had them. Risk low. Effort S.

## scripts_a-7. One-off scripts at the top level with no runnable caller (dead-code, high)

Superseded, broken or single-investigation. "Broken" means it names something that is gone.

| Script | Lines | Why |
|---|---|---|
| `after_valueleaf_mullgen.sh` | 173 | Pipeline order reversed (USER 2026-10-18); waits on `done/F_mullgen`, a phase that moved to `mullgen.sh`; defaults to recipe `complete` |
| `fungus_post_valueleaf_chain.sh` | 218 | Same old order, one deck |
| `dragons_chain.sh` | 69 | One finished chain; named only in `mullgen.sh` comments |
| `hinata_valueleaf_pipeline.sh` | 207 | Superseded by `valueleaf.sh`; cites missing `valueleaf_row_dump.sh` |
| `hinata_valueleaf_batch_dump.sh` | 94 | Same |
| `hinata_gen_next3.sh` | 18 | Broken: calls `scripts/hinata_gen_chunks.sh`, now in the attic |
| `mirrorwing_overnight.sh`, `ab2_report.py` | 92, 121 | One finished night; the report's only caller is that script |
| `fungus_regression_add.sh` | 187 | One finished suite addition |
| `fungus_slowgame_profile.sh` | 111 | Broken: removed flag `MTG_UNIT_SITES`, missing checkout |
| `beam_growth_merged_ab.sh` | 41 | Needs `/tmp/mtg_origin` |
| `gen_canon_gate.py`, `gen_ef_gate.py`, `gen_soundrecipe_gate.py`, `gen_stage1_gate.py`, `gen_tight_gate.py` | 327 | Manifest writers for finished gates; the last uses removed `MTG_BP_CANON_REC` |
| `mullgen_comps.py`, `mullgen_isocost.py`, `mullgen_isocost.sh`, `mullgen_cost_probe.sh` | 572 | Superseded by `derive_mullgen_setting.py` |
| `mullgen_memwatch.sh` | 104 | See below |
| `mw_libation_classify.py`, `mw_libation_logs.sh`, `mw_libation_setups.py` | 629 | One card study; a `GoldFishRunner.cpp` comment names it |
| `myconid_stratify.py`, `myconid_why.py`, `fists_stratify.py` | 270 | One card study each |
| `census_diff.py`, `census_priced.py` | 227 | One investigation; usage text names an old path |
| `diff_game_lines.py`, `defer_ab_report.py`, `ab_x_report.py`, `mode_screen_verdicts.py` | 422 | Reports bound to one run's job-name format |
| `mullgen_label_concentration.py`, `bottom_argmin_noise.py`, `mine_play_patterns.py` | 473 | Study or prototype |

About 4,350 lines (36 files).

- `mullgen_memwatch.sh` is worth removing for safety: it finds its target with `pgrep -f "gen-mulligan fast" | head -1` and kills it, so with two sessions it can kill another session's generation. The engine's own RSS cap replaced it, and its resume hint names a script that does not exist.

**Judge before deleting:**
- `keep_rbatch_screen.py` + `keep_rbatch_shared_screen.py` (411) and `cantrip_rec_diag.py` (191): December work.
- `lever_report.py` + `lever_sweep.sh` (179): one design doc. The sweep starts one process per arm per chunk, which the pooled-batch rule forbids.
- `board_exposure.py` (161): general purpose, two docs.
- `divergence_report.py` (180): the built first tier of `docs/design/divergence-analysis-step.md`, whose selection rule is the user's. Lean keep.
- `esc_analyze.py` + `esc_train_gate.py` (206): tied to the engine's `MTG_ESCALATION_GATE` code (`src/ai/TurnSolver.cpp:71666, 155867-155936`), described as "env-only, default OFF, dormant" (`docs/design/search-recoverability-audit.md:371`). `hinata-gate-generation.md` still plans work on it, so the scripts and engine code should go or stay together, by the user's decision.

**Keep:** `cmp_runs.py`, `cost_fit.py`, `check_keep_subtables.py`, `canon_audit.sh`, `hand_entry_census.sh`, `heavy_run.sh`, `box_lane.sh`.

Risk low; design docs that cite a deleted script should name the commit. Effort S-M.

## scripts_a-8. Six finished experiment directories; extract one shared tool, then delete (dead-code, high)

- `bp_open` (37 files, 993 lines), `critter_order_ab` (995), `dig_choice_ab` (875), `burn_order_ab` (546), `burn_volley_ab` (378), `depletion_hold_ab` (174): 3,961 lines, last changed 2026-11-13, cited only by design docs.
- Many cannot run as they stand: they hard-code worktrees that no longer exist (`agent-a239469ed898c5c26`, `agent-a9469f45bff622cfb`, `agent-ac800b84e49fb7cf6`) and `build/scratch/boxlock/boxrun.sh`, also gone. `dig_choice_ab/make_twinlast_ab.py`, `bp_open/make_ab.py` and `bp_open/lock3.sh` set removed flags (`MTG_DIG_TWIN_LAST`, `MTG_BP_WAVE_NEW_LAST`).
- They repeat one pattern: build a paired two-arm manifest, run it, list slower games, re-check them at d8 b0. `run_batch.sh` alone exists three times, near-identical, each with a fixed `--threads 6`.
- That pattern is CLAUDE.md's adoption bar, so it will be written again.

**Change:** one `scripts/paired_ab.py` (decks, arms, seeds in; paired table and recovery list out) of perhaps 250 lines, then delete the six directories.
**Check first:** `docs/design/depletion-hold.md:4, 95` says that A/B "has not been run" and names `depletion_hold_ab/run_ab.sh` as the way to run it. Keep that directory until it is run or the shared tool covers it.
Effort M.

## scripts_a-9. The index carry in `deck_compare.py` can no longer run (dead-code, medium)

- `carry_sites_unchanged()` compares the engine's raw-attribute sites with a fixed registry (`scripts/deck_compare.py:565-570`). I ran it against the snapshot and it returns False: `TurnSolver.cpp` has 13 sites where the registry says 3, and eight files are new to it (AIEngine.cpp, BoardIdentity.h, DecisionProviders.cpp, ManaOracle.cpp, EquivProbe.h, GameEngine.cpp, SpellEffects.h, main.cpp).
- A spec with `"index_carry": true` therefore always exits with that message (l.2088-2091). The refusal is correct and safe. Default is off.
- Cost of keeping it: about 450 lines here (roughly l.520-1032), `src/core/IndexCarry.h` (131), and hooks in `EffectHandler.cpp:32-56`, `BatchRunner.cpp:2137, 2620` and `TurnSolver.cpp:16719, 136412`.
- `docs/design/index-carry-screening.md:3` still says "BUILT AND MEASURED ... opt-in" and lists owed work.

**Change:** a user choice: re-argue each new site and refresh the registry, or delete both halves. Either way, correct the doc's status. Removal is about 600 lines, byte-identical with the feature off. Effort M.

## scripts_a-10. `audit_viewer_decisions.py`: data in code, and gaps found only per deck (refactor, high)

4,113 lines, of which about 2,600 are tables.

- **Uncovered parameters.** Importing the tables and comparing with `cards.json` (1,122 cards, 1,293 parameters), 20 parameters are in no table: `alt_lifegain_each_player`, `ascend`, `attack_dig_hand_count`, `attack_dig_hand_types`, `aura_grants_vigilance`, `destroy_target_creature`, `draw_on_other_subtype_enter_once_each_turn`, `endstep_tokens_equal_descend`, `equip_grants_tap_mana_any`, `equip_scale_power_per_artifact`, `equip_scale_tough_per_artifact`, `etb_put_creature_cards_from_hand`, `exile_opponent_top_cost`, `exile_opponent_top_may_bounce_on_land`, `kicked_creates_tokens`, `pt_equals_creatures_you_control_subtypes`, `return_target_from_graveyard`, `static_self_pump_subtype_is_noncreature`, `storied_permanents`, `tap_token_exerts`. Some are plainly choices (`destroy_target_creature`, `return_target_from_graveyard`). The guard runs per deck, so they surface only when a deck holding them is audited.
- **Stale or conflicting keys.** Four inert keys are in no card: `landfall_token_keywords`, `hand_size_anthem_tough`, `equip_scale_tough_per_equipment`, `bounce_all_creatures`. `cant_be_countered` appears twice (l.1970, 2077; the second silently wins). `is_equipment` is in two tables.
- **Serial and slow.** `step()` (l.3216) starts a process that replays the game from its start for each decision, and `run_sweep` (l.3673) plays its games one after another.
- **Binary.** l.57 fixes `./build/Release/mtg`, relative to the caller's directory.

**Change:** (1) a static `--all-cards` mode checking every parameter, duplicate and stale key, wired into a tier or CI; it needs no engine. (2) Move the tables to a data module (five entries use lambdas). (3) Play sweep games in a thread pool. (4) Use `engine_bin`. Classifying the 20 needs card reading. Effort S for (1), M for the rest.

## scripts_a-11. Decklist reading is written nine times, with different answers (refactor, medium)

- Seven `.cod` parsers in scripts: `analyze_deck.py:200` (the full one), `deck_list_diff.py:18`, `keep_rbatch_screen.py:45`, `keep_margin.py:87`, `keep_delta.py:132`, `audit_viewer_decisions.py:2818`, `generate_opponent_deck_pool.py:54`. Two in test: `combo_off_sweep.py:129`, `aa_combo_off_sweep.py:81`.
- Differences seen in the code:
  - Only `analyze_deck` maps alias names to the card's name and strips set codes. `keep_margin` and `keep_delta` match raw names against bucket names, so an aliased card counts as zero.
  - `keep_delta`'s `.txt` branch assigns rather than adds, so a card listed on two lines keeps only the last count.
  - `audit_viewer_decisions` (l.2810-2836) includes the sideboard for `.txt` but excludes it for `.cod`.
- Finding the decklist in a folder is also written at least eight times (`deck_registry.py:52-105`, `mullgen.sh:59-94`, `suite_gate.py:222`, `keep_margin.py:65`, `shape_probe.py:41`, `provider_audit.py:68`, `turn_census_run.sh:43`, `viewer_step_latency.py:86`).
- I could not test whether any shipped deck hits a difference (`decks/` is not in the snapshot).

**Change:** `scripts/lib/decklist.py` holding `LoadDeckCounts` and the registry's resolver, plus `deck_registry.py --resolve <dir>` for shell callers. `deck_compare.py` and `audit_card_costs.py` already import `LoadDeckCounts`. Touches about 150 lines. Risk: compare old and new output for every deck once. Effort M.

## scripts_a-12. Batch output parsing is duplicated widely (refactor, medium)

- Counted over scripts and test: a regex for `played=... avg=... digest=` in 29 Python files, a `[win]` line parser in 12, a SLOW-GAME parser in 15, and `def read_wins` in 11 (three byte-identical: `wk_shape_screen`, `wk_matrix_h_cost`, `wk_sidecar_activation`).
- They disagree on a loss: -1, a constant 9, or `max_turns + 1`. The constant (`analyze_deck.py` `LOSS_TURN`, `defer_ab_report.py`) ranks a loss ahead of a turn-10 win whenever the horizon is longer than 8.

**Change:** `scripts/lib/batchlog.py` with `jobs()`, `wins()`, `slow_games()` and one loss convention. Do findings 6-8 first: they remove many of the copies. Effort M.

## scripts_a-13. `auto_heuristics.py` adopts play changes without approval (refactor, medium)

- 343 lines. `activate_adoption` writes a winning setting into `src/ai/data/heuristic_defaults.env` under an "adopt-then-review" policy. CLAUDE.md now says an agent never settles a user-owned decision, and the heuristic-optimization skill adopts only on approval.
- It appears never to have adopted anything: its ledger `docs/design/heuristic-adoptions.md` does not exist, and one experiment is registered (`MTG_TAP_LEGACY`). `--parse-file`, described as offline, also writes the ledger.
- References: comments in `HeuristicDefaults.h`, the `.env` header, two docs.

This adds to the first review's `providers.md`, which keeps the defaults mechanism with this script in mind.

**Change:** delete the script and its mentions. Keep the engine's defaults mechanism and the user-approved lines in the `.env`. Effort S.

## scripts_a-14. The card cost audit repeats an offline check over the network (inefficiency, medium; needs the user's OK)

- `audit_card_costs.py` (224 lines) asks Scryfall about each card on every `verify_deck.py` run, at 0.5 s per card, and sweeps every card beside the overnight tier (`test/regression.sh:357`, about 10 minutes).
- `audit_card_fields.py` already compares mana cost with the committed `src/cards/data/scryfall_reference.json` (1,116 entries). I checked: no card with a cost is missing from it.
- The only extra check is cascade's limit against the card's mana value (six cards), and the snapshot holds `cmc`.

**Change:** move the cascade check into the field audit, make the per-deck gate offline, and keep the nightly sweep as the snapshot drift check. The user set the per-deck plus overnight arrangement on 2026-12-04, so this is their decision. About 60 lines. Effort S.

## scripts_a-15. Hard-coded checkout paths (bug, medium)

- `cd /workspaces/MagicDeckTester2` in `canon_audit.sh:26`, `hand_entry_census.sh:21`, `fungus_slowgame_profile.sh:27`, `hinata_gen_next3.sh:8`, `site9_post_gen_gates.sh:18` and six attic files. That directory does not exist on this machine. The ones I read use `set -u` without `-e`, so a failed `cd` carries on in the caller's directory.
- About 11 others fix `/workspaces/MagicDeckTester` (including `mirrorwing_overnight.sh:18` and several `wk_*`). Run from a worktree, they measure the primary checkout instead, without saying so.

**Change:** `cd "$(dirname "$0")/.." || exit 1` in the ones that stay (`canon_audit.sh` and `hand_entry_census.sh` in this range). Findings 6-8 remove most others. Effort S.

## scripts_a-16. Binary and core count chosen outside the shared helper (refactor, medium)

- `build/Release` is fixed in `analyze_earliest_wins.py` (usage text), `audit_viewer_decisions.py:57`, `board_exposure.py`, `defer_ab_report.py`, `keep_delta.py:47`, `leaf_tiebreak_check.py`, `mullgen_label_concentration.py`, `canon_audit.sh`, `hand_entry_census.sh`, `lever_sweep.sh`, `mine_heuristics.sh`. These ignore `MTG_BIN`, `MTG_PGO` and the freshness stamp that `scripts/engine_bin.py` applies.
- `os.cpu_count()` ignores CPU affinity, which CLAUDE.md requires honouring: `deck_compare.py:441`, `mana_clean.py:547`, `mana_oracle.py:265`, `board_exposure.py:115`, `analyze_deck.py:1181` (whose own `AvailableThreads()` is correct).

**Change:** put `available_threads()` in `engine_bin.py` and use both helpers. About 30 lines. Effort S.

## scripts_a-17. More box locks than the first review listed (tests-tooling, medium)

New evidence for tooling-7:
- `box_lane.sh`'s header names `build/scratch/claude_box.lock` as the lock; `bp_open` and others used `build/scratch/boxlock/`, now gone. Jobs holding different locks do not exclude each other.
- `heavy_run.sh` waits for `MIN_AVAIL_GB`, default 13. A machine with about 11 GB of memory can never reach that, so its early hand-off never fires there.

**Change:** name one lock path in one sourced file; derive the memory floor from MemTotal. Effort S.

## scripts_a-18. `mullgen.sh` clean-up (tests-tooling, medium)

Beyond tooling-1, -2 and -11:
- Lines logged before l.664, including the path of the journal backup (l.605), are erased by `: > "$REPORT"` at l.664. The one record of where the backup went is lost. Truncate before the first `log`.
- The preflight branch at l.646-655 cannot fire: R is never put in `want` (l.621-634). Its message also says R blocks a resume, which l.617 contradicts. About 14 lines.
- Every resume leaves another full journal copy (l.598-606; "nothing prunes it"). Keep-newest-N would bound it, but these copies protect days of compute, so ask the user first.
- `scripts/lib/membudget.sh` is 23 lines of comment and a `:`. Delete it with its two `source` lines (`valueleaf.sh:299`, `mullgen.sh:129`) and the stale comment at `mullgen.sh:123-128`.

Effort S.

## scripts_a-19. The opponent deck pool's staleness check is never run (tests-tooling, medium)

- `generate_opponent_deck_pool.py --check` exists, but only `OpponentDeckPool.h`'s header and docs mention it. The 50 decks are compiled into the binary, so an edited list goes unnoticed. I could not check whether it is stale now.

**Change:** call it from a tier or CI. One line. Refreshing a stale pool may move play for anything that reads it, so treat that as a separate play change. Effort S.

## scripts_a-20. Smaller items (docs, low)

- **Missing scripts still cited:** `scripts/hinata_gen_chunks.sh`, `scripts/valueleaf_row_dump.sh`, `test/tools/kitty_ab/gen_shed_suite_manifest.py`.
- **Known path collision:** `deck_registry.discover`'s docstring records that a variant and its parent share `logs/eval/<stem>.value.STAGED.json`. The path is fixed at seven places in `valueleaf.sh` and in three chain scripts; finding 7 removes the three, which makes the fix smaller.
- **`CheckExistingCoverage`** (`analyze_deck.py`, about 170 lines of text patterns) admits that a card with two triggers and one missing half reads as clean. Its result is a hint, not a gate.
- **`LoadCardEntry`** re-reads the 1.6 MB `cards.json` twice per card (0.043 s each); `_CardsIndex` already exists.
- **`deck_compare.py` `DeckLock`** treats PermissionError (a live process of another user) as a dead owner, and checks then writes.
- **`mullgen_finalize.py`** `discover_k` ignores the return code (l.68-75).

---

## Healthy

`landing_scope.py` (strict, defaults to the full smoke), `check_references_safe.py`, `engine_bin.py`, `deck_registry.py`, `derive_mullgen_setting.py`, `build_pgo.sh` (stamp written last), `box_lane.sh`'s logic, `deck_compare.py`'s batch and provider pinning. `alias_card_into_bucket.py`, `deck_list_diff.py`, `md_to_print_html.py`, `ab_wall.py`, `deck_avg_arms.py`, `leaf_tiebreak_check.py`, `esc_skip_calibrate`, `esc_skip_stage` and `matrix_risk_gate` all have live callers or a skill that names them.

## Suggested order

1. Findings 1-4: small fixes to live tools.
2. Finding 5, then 6 and 7; then 8 once the shared A/B tool exists.
3. Findings 11, 12 and 16 on what remains.
4. For the user: 9, 14, the journal-copy limit in 18, and the escalation-gate scripts in 7.

## Coverage

- **Read closely:** `mullgen.sh`, `landing_scope.py`, `check_references_safe.py`, `engine_bin.py`, `mullgen_progress.py`, `mullgen_finalize.py`, `after_valueleaf_mullgen.sh`, `keep_delta.py`, `board_exposure.py`, `audit_card_costs.py`, `box_lane.sh`, `heavy_run.sh`, `mullgen_memwatch.sh`, `scripts/lib`; most of `analyze_deck.py` and `derive_mullgen_setting.py`.
- **Read in part:** `audit_viewer_decisions.py`, `deck_compare.py`, `audit_card_fields.py`, `deck_registry.py`, `auto_heuristics.py`.
- **Headers, callers and flags only:** most one-off scripts in finding 7, the attic, the six experiment directories. Their deletion rests on having no caller, not on a line-by-line reading.
- **Not read:** the bodies of `keepstore.py`, `keep_margin.py` (beyond its parser), `mana_clean.py`, `mana_oracle.py`, `md_to_print_html.py`, `ab_wall.py`, `deck_avg_arms.py`, `leaf_tiebreak_check.py`, and the internals of the attic's depth matrix.
- **Not verified:** anything needing real decklists (11, 19), and no behaviour was confirmed by running the engine (1 and 3 come from reading the code).
