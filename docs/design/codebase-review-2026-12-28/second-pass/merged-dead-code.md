# Dead code and settled switches: a deletion plan

For the repository owner. Read-only review of the snapshot; nothing was changed, built or run. Act on it once other work has landed.
A third pass read the parts of the three largest source files that the second had not. Its items are marked **(3rd pass)**.

## 1. Summary

- **About 35,600 lines can go without the USER deciding anything.** About 21,300 are finished scripts (counted); about 14,300 are engine code
  and comments (estimated from the reports). Up to about 8,000 more depend on the USER.
- **The third pass added about 3,200 lines to the first group and 1,500 to the second.** Most of it is finished diagnostics (batch 3) and switches
  whose off side only brings back a known fault (batch 5). The largest single family is 17 attack-projection switches (section 3, item 8).
- **None of the deletions in batches 1-6 changes play at default settings.** They remove code nothing calls, or the side of a switch nobody plays.
- **Start with the scripts.** No play risk, the largest count, and it removes the last users of several engine switches.
- **Some "dead" code is a lost feature or a missing line. Do not delete it by mistake** (section 5). The two that matter most: blind search
  lost its re-decision of Brainstorm and Ponder when the old executor was removed, and `MTG_FREE_CAST_HOLD_LINE` is the only way to
  reach a line the shipped code deletes at any budget.
- **One question would release the largest family of switches.** On 2026-07-30 you chose to keep the `MTG_LEGACY_*` switches, and the same record leaves all
  `MTG_NO_*` switches alone. There are now 45 and 62. Section 6 proposes an expiry rule.
  The same rule would settle about 45 more switches: the off sides of deck rules you have already approved (3rd pass).
- **`HeuristicArm.h` needs a small check before slots are removed in bulk.** It holds two lists matched only by position. Removing
  a different entry from each would shift the names of every slot between them, and the start-up check would not notice.

### The batches, in order

| Batch | Contents | Lines | Rebuild | Risk | Effort |
|---|---|---:|---|---|---|
| 0 | Safety: slot-alignment check; tell the control-mode branch what is going | +20 | small | none | S |
| 1 | Finished scripts | 21,300 (counted) | none | very low | S-M |
| 2 | Functions, fields and parameters nothing uses; switches that do nothing | about 1,800 | yes | very low | M |
| 3 | One-off diagnostics whose question is answered | about 3,450 | yes | very low | M |
| 4 | Rejected experiments, default off: about 210 switches in three landings | about 5,350 | yes | low | L |
| 5 | Settled default-on switches: keep the behaviour, drop the switch (about 270 names) | about 3,050 | yes | low | L |
| 6 | Code kept alive only by tests (move the tests first) | about 650 | yes | low, tests moderate | M |
| 7 | After the USER's answers (section 6) | up to 8,000 | yes | low | M |

Line figures for batches 2-7 are sums of the reviewers' estimates, with duplicates between reports removed. Many of the lines are comments.

## 2. How to do each batch safely

1. **Wait for other branches.** `shrines-analysis` edits the escalation ladder. `feature/control-mode` still calls five of the "dead" switch
   readers in batch 2. Do not land during a value-leaf generation: its freeze keys on the `src` tree, so any engine commit triggers its play-identity check.
2. **One commit per family, one landing per batch**, so a digest change can be traced to a commit and other sessions rebuild once.
3. **Before deleting a switch, search for both spellings.** Tests use `heurarm::NAME`, not `MTG_NAME`. Several reports missed tests for this
   reason. Also search saved batch manifests; one naming a removed slot will then stop with an error, which is what you want.
4. **Remove a slot's enum entry and its name string together** in `src/ai/HeuristicArm.h`.
5. **Compile the full unit target before joining the push queue.** Smoke does not compile unit tests, so a test naming a removed slot fails later, in CI or overnight.
6. **Checks for each landing**
   - `mtg --list-flags` before and after: the difference must be exactly the names you meant to remove.
   - Full smoke: every play digest **and** work-unit total unchanged. Nothing should need accepting. A change means the code was not dead: revert that commit.
   - Decks with changed provider code that smoke does not cover well: run their regression rows.
   - Do not expect the binary's hash to stay the same. The build embeds the list of switch names.
7. **Keep the lesson, not the code.** Move a verdict that exists only in a comment to the deck's design document, in one or two lines.
8. **Fix a bug before removing the switch beside it (3rd pass).** The attack projection has open bugs (`TurnSolver_2x-1` to `2x-4`). While they are being
   fixed, the old arms are useful for comparison.
9. **Do not sweep by script.** About 470 other default-on switches look similar, but many are the comparison side of a policy the USER owns.

**Batch 0 in detail.** I compared the two lists: 1,229 slots, 1,229 names, all in line today. Twelve use a shortened name on purpose
(for example slot `EDF_CYCLE_SET` is `MTG_TAPAHEAD_CYCLE_SET`), so the check needs a short allow list. `ValidateHeuristicArmNames()`
(`src/core/FlagRegistry.cpp:39`) only tests that each name exists. Better still is the first review's idea of defining each slot once.
Also note `src/core/GameEngine.cpp:262`: a death diagnostic prints every slot from `PD_SECOND_MAIN` to the end, so its text changes. It is print-only.

## 3. The ten items I would do first (each re-checked in the code)

Changed since the last version: items 8 and 10 are new. The old single-key memo joined item 7, and the Minotaur discard arms moved to batch 4c.

| # | Item | Where | What I confirmed | Lines | Effort | Source |
|---|---|---|---|---:|---|---|
| 1 | Finished scripts | `scripts/`, `test/` | All files exist. I searched every name in `src test scripts tools .claude .github`: no live caller; a few comments and three skill mentions to fix | 21,300 | S-M | scripts_a-6, 7, 8; scripts_b-5, 6 |
| 2 | Switches that do nothing when set | `EngineFlags.h:221, 1429, 1992, 2001, 2399, 2572, 3293`; `AIEngine.cpp:596, 774` | Each reader has only its definition. Five are still accepted as per-job switches, so an A/B on them compares a build with itself | 150-200 | S | flags_a-1; ai_rest-2; unreferenced-3; architecture-11 |
| 3 | Second copy of the plan signature | `TurnSolver.cpp:109764-110513` | It runs only for human play, `MTG_PLAN_SIG_FAST=0` or the verifier. The human suffix must stay | 680 | S | TurnSolver_8-2 |
| 4 | Functions with no caller | list in batch 2 | More than 40 names searched again over `src test tools`; no call | 400 | S | unreferenced-11; architecture-11; Spell_3-8, 4-1; analyzer-4 |
| 5 | "Is the executor greedy?" counters that always print 0 | `AIEngine.cpp:797-934` | The recording functions have no call; only `Record` at 6619 runs. A report that "must read zero" now cannot read anything else | 125 | S | ai_rest-4 |
| 6 | Plan-dominance census | `TurnSolver.cpp` 127772-128084, counters 1319-1332, printout 3027-3045 | Off by default. Its size assertion stops the build whenever `Plan` changes size. **Keep `PlanDomKey`**: line 162505 uses it | 265 | S | TurnSolver_9-8 |
| 7 | Old escalation research paths, and the old single-key memo branch beside them | `TurnSolver.cpp:157142-157313, 156283-156306, 157435-157466, 153566-153578`; memo `149267-149378` | The escalation paths all read environment switches that are off. The per-deck `escalation_cap` path shares the code and must stay. The memo branch is the `else` of a default-on switch, and three more switches are read only inside it | 350 + 110 | M | TurnSolver_11-1, 11-2 |
| 8 | **(3rd pass)** 17 attack-projection switches | `TurnSolver.cpp:18233-20522`; `EngineFlags.h:260` | I searched all 17 names: every one defaults to the new behaviour, and no script or tool names one. The old arm only restores a projection its comment calls wrong. With re-projection always on, `lost_base` no longer matters (20138-20206) | 170, plus 150 of tests | M | TurnSolver_2x-5 |
| 9 | Accomplished Alchemist's first cast order | `DecisionProviders.cpp:69545-69960` | The adopted order returns first, so the nine old switches are never consulted | 200, plus 514 of tests | M | Decision_5-2; flags_a-4; unit_tests-6 |
| 10 | **(3rd pass)** One-off diagnostics around the breakpoint plan cache | `TurnSolver.cpp:163398-163457, 163756-163781, 165059-165178, 165202-165221, 165287-165357, 166150-166158, 166931-167066, 167125-167134, 167281-167295` | All six switches default to off, and no test, script or tool names one. **Keep `BP_VERIFY_WATCH` and `BP_VERIFY_STATE_SWAP`**: each found a real key fault | 470 | S-M | TurnSolver_12x-4 |

Item 7: the report's quoted verdict ("DEAD") was later retracted in the same document. The sound reason to delete is that `escalation_cap` replaced it.
Before deleting the predictor, confirm that its recorded 14% saving on Anti-Lifegain is superseded.

Item 8, in detail:
- `NO_ATK_TAP_DISCOUNT` works the other way round: it is off by default, and `=1` restores the old projection.
- Remove `ATTACK_TAP_REPROJECT` and `ATTACK_PLAN_LIFEGAIN` last, after the projection cache bug (`TurnSolver_2x-1`) is fixed.
- **Keep `ATTACK_LORD_CAST`.** You said it may come back.
- 15 cases in `test_attack_projection.cpp` pin an old arm; delete those and keep the others. Five more test files name some of the switches.
- Two notes in `cards.json` name `MTG_ATTACK_HERALD_TRIGGER` and `MTG_ATTACK_PLAN_LIFEGAIN`; the reports missed them. Update the text.
- The other names: `ATTACK_DOMAIN_DORK_YIELD`, `EXALTED_DS_PROJECTION`, `ATTACK_TAP_NEED_EXACT`, `_ABILITY_DISCOUNT`, `_ABILITY_KINDS`, `_ASTROLABE_CREDIT`,
  `_CREATURE_ONLY`, `_PAYER_ORDER`, `ATTACK_TEAM_PUMP_ETB`, `ATTACK_AURA_HOST_TAP`, `ATTACK_REPROJECT_INTENT`, `ATTACK_CANNONS_TRIGGER`, `ATTACK_HERALD_TRIGGER`, `ATTACK_FREECAST_DAMAGE`.

Item 10, the switches: `SOLVEKEY_CENSUS`, `BP_REENUM_CENSUS`, `ORACLE_DERIVE_CENSUS` (also `ManaOracle.cpp:8443`), `BP_DERIVE_ISOLATE_IN`, `BP_DERIVE_HIST` with `_DUMP`, and `BP_SCRATCH_KEEP`.
Ask the Hydras work before removing the second. `BP_DERIVE_SLOW_MS`, `BP_DERIVE_STATS` and `BP_ENUM_VERIFY` stay.

**How I checked the switches.** I ran one search over about 500 switch names from all reports. It listed every read, its default, whether a per-job slot
exists, and every mention in `test/`, `scripts/`, `tools/` and `.claude/`. No default contradicted the plan. A search of the committed reference games
on `shrines-rb` found none of the names then proposed for deletion, and `heuristic_defaults.env` turns on three switches, none of them listed here.
That search came before the third pass. For the new items I searched the names in items 8 and 10 and `LINE_KEEP_ALL`; the rest rely on the reports and their checkers.

## 4. Batch contents

Source ids are shortened: `TurnSolver_3-4` is finding 4 of `TurnSolver_cpp_3.md`; `Decision_` is `DecisionProviders_cpp_`; `Spell_` is `SpellEffects_h_`.
An `x` or `y` after the file number means the third pass, in `out3/`: `TurnSolver_2x-5` is finding 5 of `out3/TurnSolver_cpp_2x.md`.
Flag names drop the `MTG_` prefix in the long lists. Unless a row says otherwise, play cannot change.

### Batch 1: scripts (no engine rebuild)

`test/` counts as a gated path, so 1e goes through the push queue. The rest does not, unless `push_queue.py closure` names a file.

| | Group | Files | Lines | Before deleting | Source |
|---|---|---:|---:|---|---|
| 1a | `scripts/attic/`, except four live files | 60 | 3,979 | **Keep** `valueleaf_depth_matrix.py`, `valueleaf_table_to_metadata.py`, `train_eval_gbdt.py`, `train_eval_model.py`: `valueleaf.sh` uses them. Move them out first. Keep `ref_line_replay.py` if anyone replays by content | scripts_a-6 |
| 1b | One-off scripts, a to m | 35 | 4,179 | **Do `mullgen_memwatch.sh` first**: it kills the first process matching a name, which can be another session's generation. `mine_play_patterns.py` was your request, so it is not in this count | scripts_a-7 |
| 1c | Finished campaigns, n to z (`wk_*`, `tourney_*` and others) | 49 | 6,798 | `wk_*` and `tourney_*` are the recipes behind published results. Git keeps them; say which commit in the documents. Fix comments naming `wall_probe.sh` and `units_probe.sh` | scripts_b-6 |
| 1d | Five experiment folders: `bp_open`, `critter_order_ab`, `dig_choice_ab`, `burn_order_ab`, `burn_volley_ab` | 82 | 3,787 | They repeat one pattern; write one shared paired A/B tool (about 250 lines) first. **Keep `depletion_hold_ab`**: its A/B is still owed | scripts_a-8 |
| 1e | Finished or broken `test/` scripts | 31 | 2,589 | `patch_reference_mulligans.py` writes into reference files: remove it early. `keepmodel_burn_confound.sh` is named by the mulligan skill. The count leaves out `valueleaf_scale_ab.sh`, `label_bench.sh` and `nowin_cache_check.sh`, which are reusable | scripts_b-5 |

Twelve of the 1e scripts drive the old keep-model trainer (USER question 3); they can go before it.

### Batch 2: nothing uses it

| Item | Where | Lines | Note | Source |
|---|---|---:|---|---|
| Switch readers with no caller: `EXEC_FAILED_CAST_NO_RESOLVE`, `BP_RESOLVE_LAND`, `EXEC_SITE8_CONT_INLINE`, `DRAW_HELD_DROP_REPLAY`, `EXEC_PUT_DEFERRED`, `EXEC_CLEAN_BP_DEFERRED`, `ACQ_DIG`, `M2_FIXPOINT_CAP` | section 3, item 2 | 150-200 | Commit `1d53c873c` (2026-12-23) removed the callers. `ACQ_DIG` was adopted by you; the checker traced its replacement to `MTG_BP_ETB_DIG` (on). That comes from code, not a run. Keep the slots `M2_FIXPOINT` and `M2_FIX_RESOLVE`. One arm of `test_dragonstorm_ritual_order.cpp:98` goes. Tell the control-mode branch first | flags_a-1; ai_rest-2; architecture-11 |
| `LOOKUP_INTERNED` | `TurnSolver.cpp:49537-49549` | 6 | Both sides make the same call | TurnSolver_4-4 |
| `BOARS_HASTE_DORK_RANK` | `DecisionProviders.cpp:1653-1663` | 11 | Unreachable at the default. The dork and Lightning Greaves also share a rank, against the "no ties" rule: a separate, approved-order change | Decision_1-3 |
| `AA_WISH_ALCH_FIRST` | `DecisionProviders.cpp:68829` | 3 | Read only when the rule that replaced it is off | Decision_5-13 |
| `EXEC_DROP_REPLAN` | `AIEngine.cpp:4751, 5645` | 25 | Always returns false where it is called; also measured worse | ai_rest-8 |
| Functions in core headers: `EtbDestroyAnyLegal`, `OilCountersOn`, `ApplyConvokeTaps`, `ConvokePipColorOf`, `TopLibraryMV`, `ExileTopLibrary`, `StageTopLibraryCard`, `UntapManaSources`, `StealSourceTapCount`, `ResolveSacNamedSourceId`, `BigFloatUsableNow`, `BigFloatMayBeUsable`, `DefaultSagaChapterTarget`, `HasTriadUpkeepSource`, `TakeLandFromLibrary`, `EffectiveLandDefIf`, `CardOwnersHand`, `ComboOffFinishActive`; the empty hook `AddKnownTopDemand` | `SpellEffects.h:24802-64261, 53508`; `UpkeepPriority.h:577`; `LandSearch.h:703`; `LandAbilityLoss.h:48`; `CardOrigins.h:16`; `GameLogger.h:2077` | 190 | About 30 comments name `ComboOffFinishActive` as the live test; fix them | architecture-11; Spell_2-17, 3-8, 4-1, 5-15 |
| `TurnSolver` members: `PickBreakpointPlan`, `EnumerateBreakpointDemoted`, `RevelationRoundWinStopsForTest`, `PartitionCantrip`, `BpNodeSearch`, `BpNodeHostedSites`, `PlainCantripBreakpointClassOn`, `CanonPhantomHoldCount`, and the small ones in the report | `TurnSolver.cpp:164443, 164416, 173778, 44198-44200, 137952, 79478` | 60 | | TurnSolver_4-6, 6-12, 12-7; unreferenced-11 |
| `TraceAuraHostProof` | `TurnSolver.cpp:173408-173506` | 100 | Lost its call in the same commit, so `MTG_TRACE=hostproof` prints nothing. Restore one call, or delete it and correct `analysis-Bruna.md:1074` | TurnSolver_12-7 |
| Executor greedy counters | section 3, item 5 | 125 | Keep the per-depth count | ai_rest-4 |
| `process_tasks`; leftovers of the deleted mulligan optimiser | `ExhaustiveKeep.cpp:3859-3936`; `AnalyzerEngine.cpp:252-303, 335-425` | 155 | `analyze-deck.md:386` still tells agents to read the always-empty `mulligan_flags` | analyzer-4, 8 |
| `StackEntry::cast_with_flashback` | `GameState.h:167`; `EffectHandler.cpp:287, 322, 751`; `CardOrigins.h:69` | 10 | Read four times, never set | core_rest-2 |
| `Permanent::marked_for_destruction` | `Permanent.h:577` | 20 | Never set. Delete the field now. Merging the two death routines (about 90 lines) is a refactor, and can move 2HG play | exec_vs_rollout-9 |
| `consecutive_passes`, `priority_player_index`, `observes_opponent_top` | `GameState.h:550, 505`; `CardOrigins.h:160` | 16 | Control mode may want the first two. A size assertion in `Dominance.h:776` may need updating | core_rest-8 |
| Fields and locals written but never read | about 25, listed in the report | 45 | `th_in_hand`, `need_land` and `any_full` look like forgotten conditions: read the rule first | unreferenced-12 |
| Counters never reported | about 12, listed in the report | 30 | **Report the four pin counters instead of deleting them.** They check the no-greedy rule | unreferenced-10; Spell_3-8 |
| Eight card parameters no card uses; `CardTier`; `CardTemplateToString`; the `haste` template | `CardDatabase.h:372, 484, 920, 2029, 2207, 2660, 3782, 4999`; `CardTemplate.h` | 105 | Keep `bounce_all_creatures` and `phase_mana_source`. Keep `splice_cost` if such a card is likely soon | cards-11 |
| Database-wide doubler tests, always true | `SpellEffects.h:13069`; `CardDatabase.h:6919-6931` | 27 | The restricted-mana test is also always true. Replacing it with a per-game flag is a speed change (M), not a deletion | cards-5; Spell_1-11 |
| Conditions that cannot fail in the Mill, Merfolk, Sea and Hinata hooks | `DecisionProviders.cpp:2278-2321, 1779-1831, 750, 1307, 8230` | 30 | | Decision_1-11 |
| Superseded Merfolk helpers, `CreateTokenOnce` | `SpellEffects.h:2946, 3054, 13213` | 32 | Only tests call them; point those at the live functions | Spell_1-11; unreferenced-8 |
| Viewer: two functions, one branch, about ten CSS rules, `choiceOf`, `subOf`, `isSacOut`, unused exports | `tools/play/index.html`, `linebuild.js:100, 1298`, `server.js` | 40 | No engine rebuild | viewer-17 |
| Seam header: `BpResolves`, `m_bp_resolves`, `RolloutNestAdjustForTest` | `mtg_test_seam.h:171`; `AIEngine.h:371`; `TurnSolver.cpp:5070` | 10 | | unit_tests-13 |
| `untapkdom::g_kept`; unused locals and `(void)` lines | `TurnSolver.cpp:73217`; `SpellEffects.h:17035, 20093, 24680, 29034` | 15 | | TurnSolver_6-12; Spell_2-17 |
| **(3rd pass)** Remains of the deleted float-pool route: `PREPAY_FLOAT_C_PHYS` and its slot, `bt_start`, and several float terms | `TurnSolver.cpp:81178-81195, 81350-81365, 81433-81435, 81939, 82141, 83216, 83625`; `HeuristicArm.h:1134, 2372` | 35 | Line 80771 returns on any non-zero float, so these are always zero. Restore `fm_snap` in the rollbacks, not an empty pool: `Total()` leaves out some subset counts. Record in the design document that this lever was a real fix for Hinata, in case the route returns | TurnSolver_6x-2 |
| **(3rd pass)** Combo-off shortcut: a sort of which only the first entry is tried | `TurnSolver.cpp:143060-143255` | 40 | Use one pass that keeps the best, and the first on ties. `EDF_CO_AUDIT` and `EDF_CO_SCOPE_PROBE` go too if the Eldrazi work agrees. Remove the audit's effect on the final return at the same time | TurnSolver_10y-11 |
| **(3rd pass)** Small finds in `SpellEffects.h`: unused parameters, two duplicate predicates, needless card and permanent copies, two colour switches | `SpellEffects.h:38808, 39122, 40827, 42253, 42539, 42701, 43261, 43271` | 35 | In `ScaledManaCreatureCount` the second search must stay for sources with no chosen type; reuse the first only when no source is given | Spell_3y-12 |
| **(3rd pass)** `EnumerateBreakpointPlansRef` | `TurnSolver.cpp:164458-164469`; `TurnSolver.h:3766` | 30 | One caller, a debug print at 14585, and it holds a list copy that is never freed. Move its lifetime comment to `BpEnumEntryFor` | TurnSolver_12x-13 |
| **(3rd pass)** Ripple "take cap", always -1 from the search | `TurnSolver.cpp:48352, 26460, 48428, 91843, 92133, 102423, 110135`; `TurnSolver.h:1017, 1336, 1406`; `SpellEffects.h:73472-73497, 73612`; `AIEngine.cpp:8861` | 25 | Delete the one-value loop, then the field on `Action`, the record and the keys. Keep `RippleScript::take_cap` for the upkeep twin. Tests `test_shadowborn_int3.cpp` and `_int5.cpp` set it by hand | TurnSolver_4x-9; Spell_5y-11 |
| **(3rd pass)** Counters nobody prints: `cachecharge::g_replays`, `g_replay_refused`, `g_replayed_priced` | `TurnSolver.cpp:4812, 5022, 5039, 132108, 132116` | 20 | Delete these three. Put the other unconditional shared counters nearby, and the `[pb-lazy-cands]` print (6229), behind a switch | TurnSolver_1x-8 |
| **(3rd pass)** Eldrazi and Stompy fragments: `PayCand::want`, `::sink`, an always-true test, a constant in a key, two brace pairs | `DecisionProviders.cpp:55960, 56872-56918, 57673, 58300, 58641-58652, 60097-60103` | 17 | Keep the two-line finding about the rejected orders | Decision_4y-12 |
| **(3rd pass)** Old tutor axis, `mana_waived` tests, skipped Garth names | `TurnSolver.cpp:53046, 53184-53199, 54149-54151, 57746-57752` | 21 | Do the first with the tutor-axis switches in batch 4a. For Garth keep the mask positions. The `LEGACY_SHROUD` test at 53508 goes with question 1 | TurnSolver_4y-10 |
| **(3rd pass)** The menu valve's final sweep | `TurnSolver.cpp:67698-67710` | 13 | It retries only groups pass 1 already refused, and the estimate never falls. `viewer_plan_space_check.py` covers this menu | TurnSolver_5y-5 |
| **(3rd pass)** Leftovers of the deleted colour half | `TurnSolver.cpp:103883-103894, 103941, 106762-106764` | 12 | `colour_short` is a constant false | TurnSolver_8x-6 |
| **(3rd pass)** The "destroyed, not exiled" half of `ResolveCreatureRemovalAt` | `SpellEffects.h:72716-72736` | 10 | Every destroy spell returns at 72708. Give "exile" its own parameter instead of `damage > 0`, and stop on an unknown removal card | Spell_5y-8 |
| **(3rd pass)** Cast-seed sort that compares a number which is always 0 | `TurnSolver.cpp:141585-141609` | 10 | Delete the sort: identical play. A new sort key could change play at unlimited budget | TurnSolver_10y-14 |
| **(3rd pass)** Small items: `PonderOrderAxis()` always true, two almost equal emit loops, Pirates `reach` and `board_sources`, Bruna `value`, two wrong comments | `TurnSolver.cpp:35421, 35525, 120394-120452, 121300, 122454`; `DecisionProviders.cpp:46706-46741, 48205` | 30 | | TurnSolver_9x-11; Decision_4x-10 |
| **(3rd pass)** Heap Gate's second strict-rule block | `DecisionProviders.cpp:85385-85389` | 5 | I confirmed it cannot run: line 85350 makes the same test and returns. Move your quoted ruling up to that line. The rest of the old rule waits (question 18) | Decision_6y-1 |

### Batch 3: one-off diagnostics

All are off by default and print or count only, unless noted. Before starting, ask open branches whether anyone is still using one.

| Item | Where | Lines | Note | Source |
|---|---|---:|---|---|
| Plan-dominance census | section 3, item 6 | 265 | Keep `PlanDomKey` | TurnSolver_9-8 |
| `--diag-depth` and its helpers | `main.cpp:11759-12015, 14054, 14308` | 265 | Keep `--trace` | runner_main-6 |
| `LOG_HAND`, `MULL_EV` | `analyzer/main.cpp:704-865` | 165 | They cannot read zipped tables, so most decks run on an empty hand or default profile. `coding-conventions.md:34` needs a new example | analyzer-6 |
| `EDF_ROUTE_DIAG` | `DecisionProviders.cpp:57977, 59771-59795, 60607-60700` | 150 | Its copy of the board key has drifted. Keep `EDF_ROUTE_STATS` | Decision_4-9 |
| `BP_WAVE_SHAPES`, `SB_MAIN1_STATS`, `CAST_DOM_STATS`, `CTT_DUMP` | `TurnSolver.cpp:128502-128633, 128951, 128665, 121177` | 170 | | TurnSolver_9-14 |
| `ENUM_DUPCENSUS`, `TREE_REUSE_PROBE`, `FSL_PASTCUT_PROBE`, `OF_WAVE_PROBE`, `ESC_P2_MEAS`, `EXHAUST_PROBE`, `ENUM_MEMO_REFUSE_HITS` | `TurnSolver.cpp:132738, 135572, 141851, 142668, 142633, 139431, 131404` | 400 | Some are also cleared, swapped or digested per game (148497, 173948, 174031, 174303). `OF_WAVE_PROBE` has more sites at 141791, 149008 and 152598 | TurnSolver_10-13 |
| Nonconvergence witness | `TurnSolver.cpp:14623-14663, 138570-138593, 161668` | 100 | **Keep `MTG_NONCONV_TRACE_SEED`**: the regression skill prescribes it | TurnSolver_10-13, 12-8 |
| `ROLLOUT_SUFFIX_PROBE` | `TurnSolver.cpp:138491-138527, 139787-139905` | 100 | **The shipped rollout cache uses its variables.** Rename those first, in a separate commit | TurnSolver_10-5 |
| `BP5_TRACE`, `SF_PUT_TRIAL`, `BP_DUP_SAMPLE`, `KOB_TIMING` | `TurnSolver.cpp:98590, 97542, 89694, 99917` | 110 | | TurnSolver_7-12 |
| `BLOODSUN_X_DIAG`, `BLOODSUN_WIDE_DIAG`, `XTURN_M2_FOLD_PROBE`, `EDF_HAND_GOFF_DEBUG` | `TurnSolver.cpp:52068, 160529, 161547, 163086` | 120 | The Debug switch has seven readers, one at `DecisionProviders.cpp:73491`. Decide `XTURN_DUP_CENSUS` with the fold probe | TurnSolver_4-6, 12-8 |
| `sacpoolprobe` | `TurnSolver.cpp:43030-43078, 62389-62431` | 85 | The third pass confirms it: the probe repeats the real loop at 62441, and its fix ships. Keep the result quoted at 43174. Move `vampaxis`, `nodekind` and `cantripattr` out of the file instead: `vampaxis` was extended for Buyback on 12-13 | TurnSolver_3-9, 5x-10 |
| `LACKEY_PREF` | `SpellEffects.h:33383-33389, 33419-33490` | 75 | `LACKEY_TRACE` was kept on purpose; leave it | Spell_3-5 |
| Fungus what-if counters, Snow certificate breakdown, `AA_ROUTE_APPLY_CLEARBP`, `DIAG_SELESNYA_SHED` | `DecisionProviders.cpp:64813-64986, 64173-64658, 72353, 73157` | 260 | The last two can change play when set. `test/fungus_cert_joint_ab.sh:99` reads one of the lines | Decision_5-4 |
| Single-incident traces: `DBG_JUMBO_OG`, `DBG_ORDER_PROBE`, `DIAG_PB_T1_ORDER`, `BLOODSUN_PAY_EXACT_CITY_DIAG`, `GORGER_TRACE`, `BLIND_TRACE`, `PUTBACK_PRICE_LOG`, `PD_BESEECH_DEBUG`, `SHADES_WINTURN_TRACE`, `CONCRETE_DBG` | in the reports | 100 | Mostly judged by name. Keep the accessor `PutBackPriceCharged()`: a test calls it. Keep `DBG_MULTI`, `DBG_SEQ` | flags_a-12; runner_main-7; Decision_3-4 |
| **(3rd pass)** Plan-cache diagnostics | section 3, item 10 | 470 | | TurnSolver_12x-4 |
| **(3rd pass)** `BB_AXIS_CENSUS`, `BP_USE_CENSUS`, `KE_PARK_STATS` | `TurnSolver.cpp:2345-2404, 6762-6821, 8348-8397` | 150 | After the Buyback, Eldrazi and Kemba work closes. The third goes with `KE_PARK` (section 5). **Not `BP_ENUM_LIBCHECK`**: it later found a real key hole, so correct its "question closed" comment (6833) instead | TurnSolver_1x-9 |
| **(3rd pass)** `ORDER_ORACLE`, `P16_ORACLE` with `_ARM` | `TurnSolver.cpp:142912-142944, 142179-142241` | 130 | Results are at 142804. Ask before deleting `TT_PROBE` (it has been reused) and `P17_LEAFLESS_NOHINT` (it may be unmeasured). `UPKEEP_OFFER_STATS` is current work: keep | TurnSolver_10y-12 |
| **(3rd pass)** Escalation confidence gate and dump | `TurnSolver.cpp:155867-155960, 157001-157023, 157857-157865, 71669` | 125, plus 206 of scripts | The one plan that used it is marked SUPERSEDED (2026-09-03). Also delete `esc_train_gate.py`, `esc_analyze.py` and `Hinata.escgate.json` | TurnSolver_11y-6 |
| **(3rd pass)** Morph probes in the plan census, and `sodo_fold` | `TurnSolver.cpp:111200-111257, 111349-111385`, with `odo_fold` at 69353 and 69424-69434 | 110-150 | **Keep `BRANCH_STATS`** and its general table (111172-111199), and `odo_copyfold`. Ask, then delete `ORCHARD_PREFIX_CENSUS` and `MC_WALK_DIAG` | TurnSolver_8y-3 |
| **(3rd pass)** `VAMP_CAND_CENSUS`, `ESC_MEASURE`, `CONDEMN_HONEST_PROBE`, unused `r_lv0` | `TurnSolver.cpp:158815-158870, 157716-157754, 156507-156513, 157558` | 90 | The answers are in design documents. **Keep `IDPROJ_TRACE`**. Move about 300 more lines of printing (155590-155865, 158466-158497, 158687-158728) to a diagnostics file | TurnSolver_11y-15 |
| **(3rd pass)** Bruna proof printing, `LFE_HARB_FORCE`, `FLUCT_ST_TRACE` | `DecisionProviders.cpp:47747-47773, 47888-47927, 52844-52856, 45912-45922`; `SpellEffects.cpp:598-602` | 90 | Keep `WISH_FULL_WIDTH` and `ARMORY_FULL_WIDTH`. Remove the printing only if no Wish or Armory study is planned | Decision_4x-10 |
| **(3rd pass)** Fold refusal census and `FOLD_TRACE` | `TurnSolver.cpp:25707-25883, 27104-27130` | 85 | The result is in `snow-intractable-games.md:280`. Keep `FOLD_VERIFY`. The counters in `FinalizeFoldTags` belong to `BF_CENSUS`: decide separately | TurnSolver_2y-8 |
| **(3rd pass)** `AA_ROUTE_ORIGIN` | `DecisionProviders.cpp:71239-71252, 72260-72275, 72391-72445`; `TurnSolver.cpp:4596, 63253, 96704` | 85 | Both causes it found are fixed. Do it with `AA_ROUTE_APPLY_CLEARBP`. Keep `BoardText` | Decision_5y-11 |
| **(3rd pass)** `REFLOAT_STATS`, `HASTE_TAP_STATS`, `WHIFF_TRACE` | `SpellEffects.h:42866-42942, 53972-54445, 11000-11045, 4439` | 100 | Ask before deleting `TOKEN_STATS`: it is the only throughput probe for the worst Fungus cells. Test the switch before counting in the soulbond audit (15580) | Spell_3y-12, 1y-8, 1x-5 |
| **(3rd pass)** Devour trace, `CONDEMN_M1_BP_PROBE`, ritual credit mode 3, `DORK_FORCE_HOLD_TURN` | `TurnSolver.cpp:55773-55801, 162794, 163258; 63945-63965; 106329-106336, 106375-106381`; `DecisionProviders.cpp:65275, 10265-10276`; `SpellEffects.h:27561` | 65 | Remove all five sites of the trace together; one of them forces the full plan list. For mode 3 decide what the value 3 then means, and edit `mana-affordability-arc-handoff.md:63` | TurnSolver_4y-10, 5x-10, 8x-5; Decision_1y-6 |

**Keep every `_VERIFY` mode whose fold is on.** They are the only way to re-check a sound collapse. Nothing runs most of them, so one script that runs a few would be worth more than deleting any.

### Batch 4: rejected experiments (default off)

Three landings: 4a and 4b together, 4c, 4d. "Tell" means the idea came from you, or an earlier note chose to keep the switch, so the commit report should mention it.

**4a. Search**

| Switches | Where (`TurnSolver.cpp` unless named) | Verdict and conditions | Source |
|---|---|---|---|
| `BP_VARIANT_FIRST`, `BP_NESTED_CANON_PLAYOUT`, `BP_CANDS_ORDER`, `BP_CONDEMN_TREASURE_SITE_POSITIVE`, `TREASURE_SITE_PROBE`, `BP_CONDEMN_DROP_MODE` 1-3 | 7016, 7028, 6983, 7128, 7319, 5540 | Rejected, stalled or inert. Removing the field `Plan::bp_sched` is a separate commit | TurnSolver_1-2 |
| `LEAF_VALUE_RES`, `LEAF_TB_BOARD`, `_PERMS`, `_NONLAND`, `LEAF_REDUCER_CREDIT`, `M2_SEARCH_DEPTH` | 9195-9214, 10421, 9489 | "Rejected, kept as instruments". Four comments cite the reducer rule by name: move it to a comment that stays | TurnSolver_1-2; flags_b-2 |
| `PO_DAMAGE_ORDER`, `ATK_FORFEIT_GATE`, `COLOR_RESERVE`, `EVAL_CAST_TOKENS` | 15362, 21686, 25506, 20843 | Failed or refuted; about 260 lines. The token gap is real: note it in a document | TurnSolver_2-8 |
| `EQUIP_DRAW_BP_DEFER`, `EQUIP_DRAW_BP_INLINE` | 40957, 44202 | Six arms over 1,800 games played the same and cost more. **Tell** for `INLINE` | TurnSolver_3-4, 4-7 |
| `BP_PARTITION_CANTRIP`, `BP_NODE_D56`, `BP_NODE_KEEPWAVE`, `_KEEPWAVE3`, `BP_NODE_D0ONLY`, `BP_NEST_FANOUT`, `BP_PREFIX_PREPAY` | 36241-36409, 84705, 41054, 84745 | Superseded or worse. Edit `test_observed_continuation.cpp:518` and `test_passive_bp_records.cpp:77`. The scripts naming `D56` and `D0ONLY` go in batch 1 | TurnSolver_3-4, 6-8 |
| `M2_KEY_COARSE` | 36098, 163787, 163830, 135902 | Closed: one mode unsound, the other merges nothing | TurnSolver_3-4, 12-6 |
| `SAC_COLOR_CAP`, `PONDER_PARTIAL`, `CANTRIP_FIRST` (the switch only; the rule is live) | 43150, 35500, 43484 | Finished or never adopted. `PONDER_PARTIAL` is also read at 120416 (3rd pass) | TurnSolver_3-4, 9x-11; flags_a-11 |
| `PREPAY_PRODUCER`, `RESCUED_COLOR_GATE` | 78756, 75928 | **Remove only the switch and its test at 80912.** The code after that line is live | TurnSolver_6-8 |
| `BP_NSKIP_GLOBAL`, `_VERIFY`, `_CAP`, `BP_NSKIP_ATPLAY` | 114769-114868, 115344, 115458, 114606 | About 220 lines. Delete because it could skip a slot whose empty plan was never scored. The quoted "dud" figures come from older wiring. **Tell** | TurnSolver_8-5 |
| `BP_KEY_CASTS_NONE`, `_SNAPSHOT_NONE`, `_CASTS_CANON`, `_CASTS_NARROW`, `BP_KEY_NARROW` | 164570-164810 | Unsound, or worth 0.1%. About 110 lines on a hot path. Keep `BP_ENUM_EPOCH` | TurnSolver_12-5 |
| Escalation research paths | section 3, item 7 | Also remove `ESC_PREDICT_AUDIT`, `g_climb_*`, `g_hlad_*`, `g_esc_R`. Keep `g_probe_recording` and the clear at 156321 | TurnSolver_11-1 |
| Old single-key memo: `FSL_SPLIT_KEYS`, `WARMUP_MEMO_ORDERFREE`, `MEMO_WIN_ORDERFREE`, `MEMO_ORDERFREE_VERIFIED_ONLY` | section 3, item 7 | Also three `ValueArm` fields. Keep `g_orderfree_off` | TurnSolver_11-2 |
| `FIT_CLIMB_CACHE`, `LABEL_COLD_CACHE`, `P18_LEAFFREE` | 156798, 157983, 148427 | No measured gain. The last is sound but removes no work: **tell** | TurnSolver_11-10 |
| `FSW_EOT_DEDUP` | 143537-143611, 143768, 150265 | Sound, but removed no work on Fungus. Keep `EotStateSet` | TurnSolver_10-4 |
| `ROLLOUT_HORIZON` | 137674, 138600, 138716 | Later results are worse, and it breaks the large-budget rule. One older document calls it lossless on two decks; correct it. Keep `roll_start` | TurnSolver_10-6 |
| Old tutor axis: `TUTOR_AXIS_RESOLVE`, `_POSTLAND`, `_REBASE`, `TUTOR_PREFIX_STATS` | 118479-118635 | Off since 2026-08-05. Simplify `DecisionProviders.cpp:25090, 25429, 25613, 25677` | TurnSolver_9-7; flags_b-4 |
| `FORCED_EARLY_LAND` and `_TURNS`, `LAND_FAN_CAP`, `FETCH_FAN_CAP`, `COLOR_BLIND_TIEBREAK` | 129672, 129690, 130067, 130527 | Withdrawn, or width caps you have ruled out | TurnSolver_9-9 |
| `TT_PUT_WIDTH`, `EDF_ETB_CREDIT`, `UNLOCK_HOST_GREEDY`, the force arm of `PHASE_CLASSIFY` | 53134, 55260, 57266, 45080 | Width cap, unsound, old defect, rejected | TurnSolver_4-6 |
| `SAC_SPAWN_GATE_DRAIN`, `_REFETCH` | 53004 | You already ruled; correct the overhaul document | TurnSolver_4-7 |
| `SPORE_HOLD_WIDE`, `_NONE`, `_SECOND`, `EDF_BLINK_CREDIT`, `FADE_K_FLOOR`, `XWASTE_EARLY` | 61085, 59715, 61462, 70081 | Identical play or not adopted. **Tell** for `_WIDE`. Keep the searched spore branch | TurnSolver_5-3; flags_b-4 |
| `COMBO_OFF_STANDALONE`, `ID_HINT_STATIC_TIE`, `FREE_CAST_WATCHER_CARVE` | 162914, 150321, 33907 | For the second, delete the switch only. For the third, settle section 5 item 2 first | flags_a-5, 10; TurnSolver_3-4 |
| `TT_NOWIN_CACHE` | 137019 | Not rejected: another default-on switch already provides it. Delete the switch, keep the cache | flags_b-2 |
| `LEAF_CACHE`, `SAC_FODDER_TAP_MAKER`, `DECISION_PRICED_GATE`, `FD_ALWAYS_RESEARCH`, `BOTTOM_POST_CLEAR` | `AIEngine.h:427`; `EngineFlags.h:1915`; `DecisionWorkMeter.h:79`; `AIEngine.cpp:6301, 1680` | Unsound, inert, or restores an old leak | flags_b-2; flags_a-5; ai_rest-8 |

**4b. Payment**

| Switches | Where | Conditions | Source |
|---|---|---|---|
| `COLOR_SEQ`, the force switch `LINE_HOLD` | `ManaPayment.cpp:8841, 9547, 9582, 10443` | Also remove the unused `prod_mv`. Keep the human-play rule | mana-9 |
| `REFLOAT_NEED` | `SpellEffects.h:52780-52809, 53950, 54323, 54417` | Lost on all 8 seeds. A note says to keep the slot for a re-measure: **tell**. Keep `ComputeRefloatDemand` | Spell_4-3; flags_b-2 |
| `TAPAHEAD_CYCLE_SET`, `HUMAN_CONCRETE_TAPAHEAD` | `SpellEffects.h:53981-54043, 53807` | Not adopted; loses two references. **Tell** for the first | Spell_4-4; flags_a-10 |
| `RESERVE` with `ReservableSpecialMask` | `SpellEffects.h:59052, 70983-71026` | The function always returns 0. Seven comments cite it | flags_b-2 |
| `TAP_COLOR_PROBE`, `TAP_MEMO_BF_GATE`, `MANA_CACHE_BF_GATE`, `FLOW_PRUNE_MEMO_GATED`, `MANA_CACHE_SRC128`, `COIN_TREASURE_CAP_OLD` | `SpellEffects.h:70025-70041`; `SpellEffects.cpp:7877, 5462, 7879, 4849` | The last two are on: keep the behaviour, drop the switch | Spell_5-13; core_rest-11 |
| `TECTONIC_KEEP_LAND`, `PROTECT_RETRACE`, `LE_RANKED_PITCH` | `SpellEffects.h:32843, 561, 1117` | **Tell** for the first. Three scripts set the last | Spell_3-7, 1-11 |
| **(3rd pass)** `LINE_KEEP_ALL` | `EngineFlags.h:567-580`; `TurnSolver.cpp:84025-84030, 84057`; `HeuristicArm.h:992, 2230`; `test_line_keep_all.cpp` | About 170 lines with its test. You said to adopt it only if positive on average; it measured +3 turns over 36,000 pairs. The code comment still quotes the older figures and calls it your decision. **Tell.** Keep `kLineKeepFull`, which `LINE_KEEP_ROCK` uses. Drop the pins in three other tests | TurnSolver_6y-11 |

**4c. Goblins, Anti-Lifegain, Snow, Hinata, Treasure Hunt and other providers** (`DecisionProviders.cpp`)

| Deck | Switches | Conditions | Source |
|---|---|---|---|
| Goblins (500-700 lines, mostly comments) | `PENDING_LAND`, `DOMINATED_BURN`, `CUT_WIDTH`, `ROLE_CUT` 2-3, `PLAN_AWARE`, `IMPULSE_PER`, `LACKEY_REPEAT` and `_PCT`, all in 24487-25931 | The documents reject all of them. Afterwards nothing reads the contents of `PlanContext`; removing it is a separate change, because cache keys test its pointer. Keep the `TUTOR_FORCE_*` and dump tools | Decision_2-1 |
| Anti-Lifegain | `AL_FETCH_ATK`, `AL_RED_ENABLER`, `AL_PHASE_ROOT`, `AL_BP_CONDEMN` (13281-13818) | **Tell** for `AL_PHASE_ROOT` | Decision_1-2 |
| Sea, Stuffy Doll | `SEA_MAIN1_KRAKEN_ATTACKER` (1038), `STUFFY_LETHAL_PULL_LEGACY`, `_ORCHARD_LEGACY` (4390, 4732) | `credit_pulls` must stay: line 4687 uses it | Decision_1-2 |
| Snow | `SNOW_SCRY`, `_OUTLOOK`, `_USER_ABLATE` (12122-12170, 12742-12804) | Three pure variant tests go; three others test the adopted rule | Decision_1-6, 1-2; unit_tests-6 |
| Treasure Hunt | `TH_DISCARD` with nine unused variants, `TH_LEGACY_SCRY` (16374-16919, 16007) | 150-250 lines. Keep the shared sort and Tower rules at the end. Five scripts set the first | Decision_2-5 |
| Hinata | `FIND_LATE`, `DORK_TIE`, `GAMBLE_LATE` (20096-20139), `ORCHARD_JOINT_EVAL` (7892, 8236-8282) | **Not `PAY_TIE`**: it alone recovers an open game. Check two witness games before removing the joint arm; five test cases use it | Decision_2-6, 1-12; flags_a-6 |
| Minotaur | the 12 `MINOTAUR_DISCARD_*` arms (44418-44980) | About 200 lines, S-M; I re-checked this one. All are off; the adopted rule forces some on and makes others unreachable. **Tell**: Vial, playability and Reducer were your ideas; the honest result is "no measurable effect". Frees `GameState::m_card_scores` | Decision_3-2; flags_b-3 |
| Prevent Damage | the old ladder behind `PD_DISCARD_USER` (38934-39055), `PD_QUAKE_NO_UNDERSHOOT`, `PD_LEAF_OWN_LIFE` | Restate the 14 test cases for the new ladder; do not drop them | Decision_3-3, 3-4 |
| Shades, Coin Flip, Buyback, Gods, Mirrorwing | `SHADES_TUTOR_NEXTTURN_NIRKANA`, `COIN_GEYSER_SPLIT`, `_FORCE_CAP`, `_FORCE_KEEP`, `COIN_COMBO_VALUE`, `BUYBACK_CAPSIZE_TARGETS`, `GODS_WINLESS_REACH5`, `GODS_PHENAX_TARGET`, `MW_CANTRIP_ORDER`, `MW_GR_LADDER_POSITIVE` | | Decision_3-4; flags_a-5 |
| Cyclone | `CYCLONE_CAST_ORDER` with its seven companions (51604-51765), `PUTBACK_USABLE`, `PB_PLAIN_RANK`, `PONDER_FIRST_T2`, `_T2_HAND` | You closed the order on 2026-11-17. Close ledger items Q63 and Q64. `CycUsableBeforeRedraw` must stay. **Tell** for `PUTBACK_USABLE` | Decision_4-1, 4-3 |
| Worldfire, Kitty, Landfall Elementals | `WORLDFIRE_BOLT_RACE`, `_BAZAAR_T1`, `_PREORDAIN_AGGR_DIG_BLUE`, `KE_GROUP_CAP`, `LFE_HARBINGER_CHAIN`, `LFE_HARB_FURY_SOULSTOKE` | Cite `worldfire-followup.md` for the Worldfire pair. **Tell** for `HARBINGER_CHAIN` | Decision_4-3 |
| **(3rd pass)** Five Colour, storage lands, Goblins, Anti-Lifegain | `FIVECOLOUR_TRIOME_BESIDE` (27638-27653, 27864-27879, 28167-28175), `STORAGELANDS_DROP_LAST` with `DropThresholds()` (23285-23299, 23374-23394), `GOBLIN_ECHO_DRAW_LAND` (23832-23862), `AL_SWORDS_RANK` (13717) | About 85 lines. You chose Rule 6 over the first and the hard prune over the second; four "pending" comments need correcting. The third goes because echo is searched now, not because of its A/B. Replace the last by the number 21 | Decision_2y-6, 1y-6 |

**4d. Remaining providers**

| Deck | Switches | Conditions | Source |
|---|---|---|---|
| Accomplished Alchemist | section 3, item 9 | Keep `AaCastOrderSlot`, `AaCastOrderSlotName`, `SortedCastsAa`, `FlexArmsAa`, and the generic halves of the tests at 3621, 3744 and 4046 | Decision_5-2; flags_a-4; unit_tests-6 |
| Eldrazi Displacer | `EDF_LIB_ROUTE` (the autonomous switch only; the button uses the route), `EDF_WISH_SINK_FLOOR`, `_SCARCE`, `EDF_VAL_RAMP`, `EDF_VAL_FROM_TURN`, `EDF_FLICKER_COUNTER`, `EDF_SEARCH_ETB_COUNTER`, `EDF_M2` | Remove `test/edf_valtb_ab.sh` too. You closed `EDF_M2` on 2026-09-08. Keep `EDF_HAND_GOFF_REFUND` | Decision_4-3, 5-5; flags_a-5; runner_main-7 |
| Equipment | `EQUIP_ROUTE_LATEMAIN_UNITS`, `_PAYLOAD`, `_CHAIN` (61509-62897) | Slower, or replaced by the search. About 170 lines | Decision_5-3 |
| Fungus | `FUNGUS_SHRINK_SAC_PAYER`, `_DEVOUR_BIG_EXEMPT`; then `_DEVOUR_LANDMARKS` | The third is named in CLAUDE.md: edit that too. `_SAC_DRAW_CLOCK` and `_M2_ROOT` go with USER question 4 | Decision_5-1 |
| Vampires, Creature Burn | `VAMP_FREE_DISCARD_DEAD`, `CB_BROWBEAT_M2_RESTRICT` | The second is also read at `GoldFishRunner.cpp:106`; remove both readers together | flags_b-2; flags_a-5 |
| Irencrag rules 1 and 2 | `IRENCRAG_PAYOFF`, `_FINISHER` (`EngineFlags.h:2257`) | You chose rule 3. Remove `IRENCRAG_NEEDS` with them, and another 12 lines at `DecisionProviders.cpp:19978-20015` (3rd pass) | flags_a-5; Decision_2x-8 |
| Donate | `DONATE_PUTBACK_BUCKETS`, `_BRAINSTORM_NO_SHUFFLE_FULL`, `_M2_ON_DAMAGE` | **Tell** for the last: reports disagree on whether it is settled, but the hand-off records it as superseded and worse (8 to 3) | Decision_6-3; runner_main-7 |
| Lifegain Heliod | `LHC_MARTYR_LATE`, `_PAYOFFS_FIRST`, `_HELIOD_BEFORE_PAYOFFS`, `_BALLISTA_SINK_WAIT`, and the off side of `_MARTYR_CAST_LATE` | `test_lhc_rules.cpp` arms three. flags_b-6 warns that some of these were listed to stay as test arms: **tell** | Decision_6-3 |
| Others | `SHADOWBORN_FREE_INTENT_TAKE`, `MAZE_FETCH_TIER_FULL`, `ELVES_NONEPAY_IDEAL`, `BLOODSUN_PLAN_PRICE` (its override only; **tell**), `DIG_DRAWN_LAND_D0`, `UTVARA_M2` | | Decision_6-3; flags_a-5; runner_main-7 |
| No recorded result | `DONATE_PONDER_CANTRIP_FIRST`, `_KEEP_SHUFFLE` | Agent trials. Ask the Donate work, then delete. `T1_ISLAND_PONDER` follows the keep buckets | Decision_6-3 |
| **(3rd pass)** Eldrazi Displacer | `EDF_WISH_CAST_GATE` (75336-75361) | About 75 lines. The ledger now has a verdict: "the wrong remedy as written". With the two `WISH_SINK` levers gone, the hand and library scans at 75392-75411 go too; they run on every call for nothing. Record "castable within a turn or two" as deferred work | Decision_5y-10 |

### Batch 5: settled default-on switches

Keep the behaviour, delete the switch and its off side. Do one group per commit. Read each comment first: the reviewers sampled these rather than reading every one.

| Group | Switches | Lines | Conditions | Source |
|---|---|---:|---|---|
| 5a. Plan signature | `PLAN_SIG_FAST`, `_VERIFY` | 680 | Run the verifier once more, with human play through both builders. Then also delete `test/check_plan_sig_lockstep.py` | TurnSolver_8-2 |
| 5b. Enumeration folds | `ENUM_AURA_SORT_SKIP`, `ENUM_PLAN_RESERVE`, `LAND_AURA_PREFOLD`, `RH_MOVED_MEMO`, `RH_MOVED_VIA_CANDS`, `ENUM_DEDUP_STREAM` | 150 | For `PREFOLD` and `DEDUP_STREAM`, the unfolded path still runs for human play: keep it | TurnSolver_8-10 |
| 5c. Unlock search | `UO_DFS*`, `LIB_SEAL`, `UO_FOLD`, `SPS_XMEMO`, `SPSX_GAME`, `SPS_WALK_MEMO`, `WALK_PRETEST`, `RANGE_RESCUE_KINDGATE`, `VAMP_RULE_PRE`, `VAMP_PREFILTER`, `SAC_FODDER_AGG`, `SAC_WASTE_AGG`, and the old order-by-order search (17125-17223) | 290 | Keep the `else` branch of `UO_FOLD` whole. The old search now repairs failed payments and the tree does not, so its verifier may report false mismatches. **Settle that difference first** | TurnSolver_2-2, 2-3 |
| 5d. Solve and cache keys | `PREPAY_FASTDECLINE`, `SOLVE_AURA_PAYER_DEFER`, `SOLVE_RESCUE_DEFER`, `PREPLAN_SHARE`, `GREEDY_TUTOR_TARGET_TIE`, `PLAN_CACHE_ROUTE_KEY`, `PLAN_CACHE_TRAITS_KEY`, `ENUM_MEMO_HOSTTAG` (third reader at 163843), `PREP_UNSPENT_TAP_FOLD`, `PREP_MANA_RUN_FOLD`, `PREP_POOL_DOMINANCE`, `PREP_KEEP_ENDPOINT_BOARD`, `PREP_STEAL_LAST_CHILD` | 110 | Not `PREP_EMIT_CUT` or the five `ET_*` play switches: those are policies | TurnSolver_6-8, 10-15 |
| 5e. Cost savers | `PAY_SCRATCH`, `M2_SKIP_EMPTY_APPLY`, `M2_EMPTY_FAST`, `TAP_MEMO_SKIP_EMPTY`, `TT_MULTI_DEDUP`, `ET_ROLLOUT_LAND_RANKER`, `ORDER_DROP_LABEL`, `FB_SBA` | 70 | **Keep `PAY_BOUND`**: turning it off found a real Bruna bug. `ORDER_DROP_LABEL` also gates a human land-drop probe | flags_b-10; TurnSolver_7-10 |
| 5f. Core rules | Placeholder, pin-fold and Lackey levers; `COMBAT_STABLE_SOURCES`, `TECTONIC_ORDINALS`, `ATTACK_TAP_BEFORE_PUMP`, `TAP_BURST_RESERVE_EXACT`, `UNTAP_BURST`, `_SEED`, `REFLOAT_WILD_C`, `EDF_LOOP_DRAW`, `LORD_LEAVE_SBA`, `FADE_FODDER_LIVE`, `XBURN_TARGET_SETS` | 230 | Ten or so have tests of the off side. Extra readers at `SpellEffects.h:33084-33096`, `Combat.cpp:307, 588`, `TurnSolver.cpp:119291` | Spell_1-12, 3-6, 2-19 |
| 5g. Displacer loop and tap-ahead | the 22 names in the report | 125 | None in a test, script or tool; I confirmed all 22 | Spell_4-5 |
| 5h. Payment holds | the 21 names in the report, less six spelled `NO_*` (question 1) | 200 | Ask about `M2_RELEASE` (its comment mentions 1v1). `PAY_HAND_SURPLUS_FIRST` has a test of both sides | Spell_5-14 |
| 5i. Prevent Damage payment | 12 `PD_*` switches | 90 | **Not `PD_PAIN_PAY`**: awaiting you. `test_prevent_damage.cpp` names 11 of the 12 | core_rest-10 |
| 5j. Bug-fix hatches | the remaining names of flags_a-8 | 300 | Keep `ETB_COLOR_LOCK` (control for two fixtures). `FILTER_FEED_STRICT` has a test. For `BLOODSUN_NO_FAILED_GRIM_BP`, keep writing the text `bloodsun-failed-grim-bp-v1:on` into the fingerprint, or Blood Sun journals will refuse to resume. Seven are adopted policies, not fixes. Two have a second reader: `HELD_FETCH_CRACK_FIRST` (`TurnSolver.cpp:127334`) and `BP_FADE_POST_ENTRY` (5o; 40347). For `BP_DIG_HEUR_GATE` keep the on side, which you allowed (3rd pass) | flags_a-8; TurnSolver_8y-4 |
| 5k. Goblins, burn folds, wish rules, fixed constants | 12 names used nowhere else; the losing sides in the Goblins tutor rank; seven burn folds; the settled wish rules | 200 | Keep `TUTOR_RANK_DUMP_MAX` | Decision_2-1, 2-10, 5-13, 6-3 |
| 5l. Generation schedule | ten `KEEP_*` switches | small | Not `KEEP_SPEC_UNLATCH`. Several off branches are live fallbacks (2 GB limit, trace, rollout wall): keep them. Run `keepgen_check.sh` before and after | analyzer-9 |
| 5m. Creature-coloured mana parameter | `honor_legacy_cco`, 170 lines touched, 25 removed | 25 | Its switch restores a wrong rule. Strictly it belongs to question 1, but it shortens every payer signature: **do it before the payment refactor** | mana-3 |
| **(3rd pass)** 5n. Attack projection | the 17 names of section 3, item 8; then `PUMP_WASTE_GATE`, `UNBACKED_ETB_GIFT`, `POD_HAND_PAIR`, `FREECAST_X_ZERO` (21650, 21720, 22337, 20485) | 195 | The last has a slot, and pins in `test_freecast_x_zero.cpp` | TurnSolver_2x-5 |
| **(3rd pass)** 5o. Off side unsound, or hides a line | `TRUNC_COMPLETE` (seven readers), `GW_PARITY`, `DEV_SEQ_DIRTY_READ`, `BP_ABILITY_DELTA`, `POST_ENTRY_PING_ALL`, `BP_FADE_POST_ENTRY`, `BP_CASCADE_CLAUSE`, `LAND_SIG_COMPLETE`, `BP_AXIS_W0_CLEAR`, `SOULBOND_DECLINE_AXIS` with `_AUDIT` | 110 | None is in a test, script or tool | TurnSolver_3y-11, 8y-4, 9y-12 |
| **(3rd pass)** 5p. Exact cuts, memos and folds | `MC_WALK_BOUND`, `MC_WALK_CUT`, `MANA_WALK_CUT`, `MANA_GATE_WALK_CUT`, `WALK_DFS`, `PAY_PROBE_MEMO`, `_CANON`, `_INPLACE`, `SPWF_CANON_MEMO`, `AURA_HOLD_MEMO`, `SPWF_SUPPLY_GATE`, `SPWF_DEVOTION_PREPAID`, `BP_NODE_EMPTYSKIP`, `ETBC_FOLD_VIEW`, `ETBC_TWIN_INPLACE`, `PB_LAZY_LOOKTOP`, `PB_LAZY_TUTOR_RUNS` | 150 | Keep all the verifiers and the carry walk. Keep `MANA_WALK_CUT_VERIFY`: it also audits the gate cut, which is not exact by inspection. **Keep `CASTDOM_INDEX` and `CASTDOM_LAZY_PAY`** (`test_shrines_rest.cpp:975` compares both sides), `COST_REFRAME` and `NO_COST_TRICKS` | TurnSolver_1y-10, 3y-11, 9x-11, 9y-12 |
| **(3rd pass)** 5q. Label and first-solve cuts | `WINLESS_DEVELOP`, `WINLESS_SEED`, `WINLESS_CASTSEED`, `LABEL_GOFF`, `LABEL_LADDER_DEDUP`, `LABEL_EDGE_TAIL`, `FS_STRICT_CUT`, `_O1`, `PROBE_INCLUSIVE_CUT`, `DEAD_TAIL_FAN_SKIP` | 60 | Keep `FSL_OF_WAVE` and `WINLESS_CERT` as controls. Ask about `HEAVY_FAN_GATE` and `PROVISIONAL_NOWIN` | TurnSolver_10y-12 |
| **(3rd pass)** 5r. Payment fixes whose off side is illegal play | `PREPAY_COUNTER_C`, `_FILTER_C_PHYS`, `_GENERAL_SURPLUS`, `_REPLICATE`, `_COSTLY_C`, `_ENERGY_RESTORE` | 40 | `test_edf_prepay_energy.cpp` uses the last. `PREPAY_TRUE_COLOURS` is part of the old-engine arm of two scripts: retire those first. `PREPAY_WILD_LITERAL` is a second step. `PAY_DEPLETION_HOLD` is off but not dead | TurnSolver_6x-10 |
| **(3rd pass)** 5s. Rules in `SpellEffects.h` | `PROFANE_RESOLVE_FAN`, `TERA_DRAIN_DOOMED`, `FADE_PREFLOAT_DOOMED`, `PLAY_TUTOR_FAN_COLLAPSE` | 50 | Five test files set an off side. Check the deck documents first. Keep `NO_SEARCH_SHUFFLE` | Spell_1x-5 |
| **(3rd pass)** 5t. Morph's approximate doubler payment | `DOUBLER_COMBAT_PAY`: `TurnSolver.cpp:79806-79862`; `SpellEffects.h:40131, 40228`; `GameEngine.cpp:2093-2107`; three `GameState` fields | 60 | The tests are the work: 11 places arm the off side, and most must be rewritten, not dropped. Keep `dbl_defer_n` and `DOUBLER_AFTER_EXALTED`. Update the size note in `Dominance.h:776` | Spell_3y-2 |
| **(3rd pass)** 5u. Gods and Buyback rules that a stricter ruling of yours made unreachable | `GODS_PHARIKA_CLASS`, `_NOGOD`, `_GOD_ONE`, `GODS_BANK_FACE` (33802-33875); `BUYBACK_CAPSIZE_PRUNE`, `_SELF_COUNTER_PRUNE`, `_HEATH_FIRST`, the Anvil fallback and `_ANVIL_FODDER`'s off side (34346-34601, 35073-35110); `SHADES_LILIANA_PLUS1` (31384) | 140 | None is in a test, script or tool. I confirmed the two early returns in Gods. Keep the Spell Burst argument at 34576. Say in the comments that `=0` now restores the full menu | Decision_3x-4, 3x-5 |
| **(3rd pass)** 5v. Eldrazi helpers | `EDF_BLINK_UNTAPPER_ONLY` (73207-73277); `COMBO_OFF_PROSPECTIVE`, `_BANKABLE`, `_EXACT`, `_FLOAT_ING`, `_UB_AURA` | 160 | You settled the first ("flickers should only target untappers"). The ledger (7366) lists `_FLOAT_ING` and `_PROSPECTIVE` as "keep or delete", never answered: say so when you remove them | Decision_5y-8, 5y-9 |
| **(3rd pass)** 5w. Goblin Lackey's old axis; `FIVEC_UNITE_ALLIN` | `LACKEY_CAST_AXIS`, `LACKEY_ORDINALS` (`TurnSolver.cpp:121524-121558, 36136`; `SpellEffects.h:33373`); `DecisionProviders.cpp:55355` | 65 | Three lines of `test_lackey_axis.cpp` set the first two. `LACKEY_DECLINE` is separate | TurnSolver_9x-8; Decision_4y-12 |
| **(3rd pass)** 5x. Viewer's line check | `CHECKLINE_ETB_UNTAP`, `LINE_HAND_CAST_MIRROR`, `LINE_COLOR_GATE` (171857, 168871, 167801) | 25 | Leave `SPLICE_PROMPT` | TurnSolver_12y-11 |
| **(3rd pass)** 5y. Martyr's two sub-switches | `MARTYR_PRUNE_KAMI`, `MARTYR_PRUNE_FARM` (`DecisionProviders.cpp:77807-77822`) | 16 | Added so that you could pick a variant; your ruling became `MARTYR_PRUNE_FARM_AT30`. Keep that one and the umbrella `MARTYR_PRUNE_SACS` | Decision_6x-4 |

**Eldrazi route (Decision_4-2).** Drop the ten old-path switches but keep the nine verify modes: comments make them the check for new state fields. One
field is already missing: `SigPool` (`DecisionProviders.cpp:58173`) omits `ManaPool::wild_conv`, harmless for this deck today. Add it. Run the verify modes as a
separate batch, because each switch is read once per process.

### Batch 6: only tests keep it alive

| Item | Where | Lines | Do first | Source |
|---|---|---:|---|---|
| The executor's own dig and its land census | `AIEngine.cpp:608, 6951-7371`; calls at `GameEngine.cpp:285, 365` | 420 | Five test files pass by exercising a dig the game never performs. Point them at the live applier. Keep `SelectDigSource` and `DropOpenLandEnablesCast` | TurnSolver_7-2 = unreferenced-6 |
| `LineSeqRestAmountBound` | `ManaPayment.cpp:13509-13710` | 225 | Refused payable lines. Check the payment redesign does not want it | unreferenced-7 |
| Three headers used only by tests (`DelayedGainResults.h`, `OrderedTutorFrontier.h`, `OrderedTutorChoices.h`) | `src/core/` | 333 | Added 2026-12-19. **Ask the Coin Flip and Triple work first**: they may be unfinished. Not in the total | core_rest-8; unreferenced-8 |
| Other test-only helpers | listed in the reports | 60 | Low value. Keep `HumanStepVerbFor` and the two `Ring` functions | unreferenced-8; mana-9 |

## 5. Do not delete: it looks dead but is not

**Fix or turn on**

1. **Blind search lost its chooser.** `ChooserOn` has no caller because nothing builds the chooser scope since `1d53c873c` (`AIEngine.cpp:2442-2485`; I confirmed
   the engine never builds it). Blind play therefore no longer re-decides a Brainstorm put-back or Ponder order after the reveal, though the comment says it does.
   Blind results on cantrip decks since 2026-12-23 are suspect. Normal play is not affected. Source: ai_rest-2.
2. **`MTG_FREE_CAST_HOLD_LINE` closes a gap at every budget.** The comment above it says the shipped free-cast rule makes "play the land, hold the Equipment"
   impossible to list (`TurnSolver.cpp:33850-33943`). Your completeness rule makes this a fix to turn on, at one extra plan per affected position. It changes play. Two test games did
   not pick the line, which does not show it is never best. Source: TurnSolver_3-4.
3. **Sound folds that are off:** `CAND_DEDUP` (decide `FS_PRE_STATE_SKIP` with it), `BP_W0_CHAIN_COLLAPSE`, `EMIT_PRUNE`, `FOLD_COUNTER_SOURCES`. Your rule keeps sound
   collapses, so re-measure and turn them on. The last can move budgeted play. Sources: TurnSolver_1-2, 2-8, 3-5, 4-7.
4. **Four provider hooks nobody calls** (`DecisionProvider.h:2928, 2950, 3450, 3464`): Treasure Hunt and Burn depth-0 land rules. Compare depth-0 games with a build from
   before the change; then delete them (about 160 lines, with `NO_LE_HOLD_LETHAL` and `NO_TH_HOLD_FOR_DIG`) or port them. Part comes from your approved Burn order. Source: unreferenced-4.
5. **`CCO_NONCREATURE_POOL`**: you approved it for human menus; that work is owed. Source: TurnSolver_1-2.

**Awaiting you or a measurement**

- Search: `METALCRAFT_EQUIP_HOIST`, `EQUIP_DS_SWING_FIRST` and `_GATE_CASTS`, `BP_DERIVE_METER`, `BP_NEW_ONLY_DEMOTE`, `BP_DEV_SEQ_*`, `BP_W0_FSW`, `BP_NOBP_SITE9`,
  `SCRY_SEARCH_TRIGGERED`, `FOLD_LAND_ORDER`, `RESCUE_TAP_SOURCE`, `LOTUS_PREFIX`, `RITUAL_SEQ_CREDIT`, `KE_PARK`, `BP_CONDEMN_ACTIVATION`, `LAND_AURA_HOST_PICK` (no longer blocked), `DOUBT_MAIN2`,
  `ACT_HOLD_OUTER`, `SAC_DRAIN_LETHAL` (it adds a line, so measure it), `ATTACK_LORD_CAST` (you said "off for now").
- Decks: `GODS_LOAM_GREEN_HOLD`, `PD_ALL_M2` with `PD_M2_ROOT_ONLY`, `SNOW_ORDER_DRAW_EARLY` (its result was never put to you), `HINATA_PAY_TIE`, `HINATA_ORDER_FULL`,
  `HINATA_GAMBLE_SEARCHED` (both on, no approval recorded), `HINATA_PAYOFF_ORCHARD_PREP`, `EDF_HAND_GOFF_REFUND`, the Cyclone put-back and keep proposals, Galadriel scry,
  Vampires orders, Niv-Mizzet orders, `MARTYR_MAIN_SPLIT`.
  (3rd pass) `GODS_PHARIKA_NOGOD` left this list: a later rule makes it unreachable (5u). Added: `FLUCT_ORDER_FUNDED` (on, still without your word), `FLUCT_KEEP_NEEDED`, `AA_DISCARD_STAFF_FIRST`,
  `MARTYR_TUTOR_FARM` with `_DRY`, Burn Volley (question 19). `EE_GROVE_PRELOCK` has your answer, "leave it off for now": keep it. Fuller lists: flags_a-9, flags_b-6, Decision_3-4, 4-3, 6-3.
- Search (3rd pass): `PUTBACK_PRICE` is owed a re-measure once a better order lands. `RITUAL_SEQ_CREDIT` above is now question 20.
- Payment: `SAC_SPARE_ATTACKERS`, `TAP_TRIM`, `TAP_SCALED_LAST`, `ETB_TAP_YIELD`, `FETCH_HINT_TAPPED`, `FLOAT_COMMIT_NET` (goes with the payment work), `OMNITOOL_M2` (your ruling keeps it off),
  and `MANA_CACHE_X_TRAITS` / `_X_PAYCTX`: an open question about 40 cache hits returning different colours. Sources: Spell_3-7, 4-4, 5-13; core_rest-11.

**Tools in use:** `CONDEMN_TRANCHE` with `TRANCHE_VACSKIP`, `NONCONV_TRACE_SEED`, `NO_M2_SOLVE` (used in at least five analyses; correct its "temporary" comment), `PLAN_REFUSE_MOD`, `DISCARD_NODE`,
`FOLD_LEGACY_SRC_COND`, `TAPDBG` (mana-9 would delete its oracle counter; the TurnSolver_6 check found it in use, so keep it).
Also in use (3rd pass): `BP_ENUM_LIBCHECK`, `BP_VERIFY_WATCH`, `BP_VERIFY_STATE_SWAP`, `BRANCH_STATS`, `IDPROJ_TRACE`, `LA_HIST`, `DUP_DIFF`, `NO_SEARCH_SHUFFLE`, `PONDER_SEARCH`, `COST_REFRAME`.

**`GALADRIEL_LAND_TIMING` is your live rule**, not a trace, although one report listed it.

## 6. Decisions for the USER, when you take this up

| # | Question | Recommendation | If yes | Source |
|---|---|---|---:|---|
| 1 | May a `MTG_LEGACY_*` or `MTG_NO_*` switch expire once its change has passed an accepted overnight run? This replaces your 2026-07-30 "keep". **(3rd pass)** May the same rule cover the off side of a deck rule you approved? | Yes to both, with the exceptions below | 300+, and about 450 for the deck rules | flags_b-7; TurnSolver_7-10, 6-7; Decision_2y-6 |
| 2 | Delete the end-of-turn dominance prune (`DOM_PRUNE`)? You chose on 2026-08-15 to keep it, off | Yes. New evidence: 180 commits have had to maintain `Dominance.h` since, and its gain exists only at unlimited budget. Keep `ModelFeatureMask` until its two calls go; rehome the size assertions and the state-key tests | up to 2,200 | ai_rest-5; TurnSolver_10-7 |
| 3 | Delete the old keep-model trainer? | Yes. The exhaustive table replaced it, and it would now train on the wrong play. Keep the part that reads models | 1,450 | analyzer-5 |
| 4 | Fungus no-win certificate: extend or delete? It does not know 27 of the deck's 60 cards, so it almost never works | Delete, unless label speed on Fungus matters soon. The archived v1 list still benefits | 690 | Decision_5-1 |
| 5 | `EQUIP_ROUTE_TOPMAIN`: your rules call its shape wrong, but its own document contradicts itself | Delete; keep the idea in the document | 15 | Decision_5-3 |
| 6 | Shades win-turn projection, kept as an option | Delete | 280 | Decision_3-5 |
| 7 | `PB_STRAND_FOLD` (Cyclone Q54). The first review wrongly listed it as settled | Delete: it is not exact | 400 | TurnSolver_3-5; flags_b-2 |
| 8 | Fungus sacrifice-victim rules, yours, measured flat over 9,600 games | Delete with their probe | 120 | Spell_2-19 |
| 9 | Index carry in `deck_compare.py`, your idea. Its guard refuses every run, and each public library read still pays a small check | Delete, or ask for the guard to be renewed | 600 | scripts_a-9 |
| 10 | Maze's End: `MAZE_ACTIVATE_FIRST` (no gain), three Talon readings (+17, +6, +10, worse) | Delete all four | 60 | Decision_6-3; flags_b-4 |
| 11 | Your ideas or rules, measured without gain: `EQUIP_POWER_FIRST`, `ZERO_POWER_EQUIP_FREE_ONLY`, `CANTRIP_ORDER` (removes a win even at 100x budget), `POD_VICTIM_TOP`, `TAP_POWER_ORDER`, `DONATE_M2_ONLY`, `HINATA_ALL_MAIN2` | Delete | 350 | TurnSolver_3-4, 4-5, 5-3; flags_a-9; Spell_5-13 |
| 12 | `BP_CONDEMN_LAND` and `DIG_MANA_LAST`: your rules, measured worse | Keep the first until the cast-order weakness behind it is fixed; delete the second | 80 | TurnSolver_1-2, 2-8 |
| 13 | Payment levers kept "to re-test": `FLOW_ORDER` with `FLOW_SCARCITY`, `LINE_C_HOLD` | Delete. Keep `PlanTraits::act_c_pips` | 170 | Spell_5-13 |
| 14 | `PD_PAIN_PAY`, provisional and on | Adopt, then drop the switch | 8 | core_rest-10 |
| 15 | `HUMAN_AUTOCASH`: restores the old turn-3 win of reference `claude_s1_gi0` | An agent first makes that game replay without it; then delete | 5 | Spell_4-4 |
| 16 | **(3rd pass)** Sampled gate modes 1, 2 and 5, used by no deck. Mode 5 was your design; its gate never acts after turn 1. Three decks use mode 3 and six use the sparse ladder (mode 4) | Delete. Keep modes 3 and 4, and `Knobs()`, which they use. The parse test and the loader change too. Someone should first read `TurnSolver.cpp:153262-154494` closely | 500 | TurnSolver_11y-4 |
| 17 | **(3rd pass)** Two escalation shapes no deck uses: no-leaf with a value pass (your design of 2026-09-09, never a win in units) and single-pass "reserve" | Delete. `ladder_emul_commit` also serves the emulated ladder, so remove only the `nl_esc` combination. `shape_menu.py` changes too | 100 | TurnSolver_11y-5 |
| 18 | **(3rd pass)** Maze's End: confirm the strict Heap Gate rule? It is on and follows your words, but two notes still say "sign-off pending" | Confirm, then delete the older "leftover or binds" rule and its switch | 120 | Decision_6y-1 |
| 19 | **(3rd pass)** Burn: is `BURN_VOLLEY_NOLAND_RANK` your final choice? It is on, citing your 2026-10-14 words, but the proposal still asks | Yes. Then four switches and the older dry-Blaze rule go; none of them can run while it is on. Your two rulings stay as one sentence | 90 | Decision_2x-3 |
| 20 | **(3rd pass)** Sequenced ritual credit, mode 2, for Hinata only? It was measured twice and refused both times for general use | No. Then the whole block goes. Keep mode 1 | 85 | TurnSolver_8x-5 |
| 21 | **(3rd pass)** Shadowborn's full ripple menus run only in the `MTG_UNPRUNED` audit and in five test files | Keep, unless you no longer want that audit: they are the complete form of the choice | 70 | TurnSolver_4x-9; Spell_5y-11 |
| 22 | **(3rd pass)** Selesnya Lifegain discard rules still describe the list replaced on 2026-10-22. New cards tie: Feed the Clan with Heroes' Reunion, three elves, four lands | An agent drafts a full order for the current list, one card per line, for you to approve. Re-measure the three waiting discard proposals on this list. Do not simply delete: the Alchemist and Elves off sides and the archived v1 references still use the old rules | 60 | Decision_5y-3 |

**Question 1, the deck rules (3rd pass).** All of these are on, and the rules themselves stay. The figure of 450 lines does not include tests.

| Deck | Switches | Before deleting | Source |
|---|---|---|---|
| Morph | nine of fifteen `MORPH_*`: start with `CAST_ORDER_R8`, `REDIRECT_GROUP`, `DEN_FLIP_INLINE`, `VINES_KICKED_ONLY`, `TBR_OTHER`, `TIE_NONMANA` | `test_morph_pumps.cpp` uses the other six | Decision_1y-7 |
| Mirrorwing, Dragons, Critter Lifegain | `MW_ORDERED`, `DRAGONS_ORDER`, `CRITTER_WATCHER_ORDER`, `LEGEND_KEEP_LOYALTY` | Three cases in `test_critterlifegain_cast_order.cpp` compare with the old order | Decision_3y-4 |
| Five Colour, Creature Giving | `5C_ORDER`, `5C_PHASE`, `5C_CONDEMN`, `5C_BUCKET_DISCARD`, `CG_ORDER`, `ORCHARD_BEFORE_FETCH` | None is in a test or script | Decision_2y-6 |
| Accomplished Alchemist | `AA_DISCARD_MANA_CAP` (69370-69378, 69512-69542) | Your decision ("Let's cap it at 6"). `test_accomplished_alchemist.cpp:2987` tests the off side | Decision_5x-5 |
| Colossus, Martyr, Niv-Mizzet | `COLOSSUS_TUTOR_HAMMER`, `_LIZARD_FIRST`, `_LIZARD_EQUIP_COUNT`, `_AID_LETHAL`, `_NO_PATH`; `MARTYR_JITTE_GAIN`, `_GAIN_GATE`, `MARTYR_TUTOR_PRUNE`; `NIV_CANTRIP_AMEND` | `test_path_to_exile.cpp` needs another way to offer the card. `NIV_PONDER_SINGLE` (off, an agent's variant) can go too; `test_cantrips.cpp` arms it | Decision_6x-4 |
| One-drop Burn, Shadowborn, Pod | `ONEDROPBURN_ORDER`, `_DEVIL_SPECTACLE_ORDER`; `SB_RITUAL_AFTER_STONE`, `SB_RITUAL_PAYOFF`; `POD_PUT_NARROW`, `POD_FODDER_GATE` | `mana_tap_order_ab.sh` sets the first. Do `SB_CAST_ORDER` and `SB_MAIN1_RULE` last: three test files arm them | Decision_6x-4 |
| Midrange | `MIDRANGE_INC_ORDER`, `_LEGEND_KEEP` | For `_SPECTACLE_ORDER`, `_SELF_BURN_PRUNE` and `_PASSIVE_BURN_PRUNE` no ruling was found: ask that work first | Decision_6x-4 |
| Giants, Hinata | `GIANTS_ROCK_AFTER_LANDS`; `HINATA_HOLD_LETHAL_BURN` (21539-21571), `LEGACY_MAGMA` | Giants test G11, and eight places in `test_hinata_crackle_count.cpp` | Decision_4x-10, 2x-7 |
| Extra Turns | `ET_FINISHER_VALUE` (6.2552 on, 6.9413 off, 10,000 games) | For `ET_T1_TAPPED_FIRST`, `_T3_MYRIAD_PREFER`, `_EARLY_RAMP_VALUE` and `_MASTERY_BEFORE_NEXUS` no A/B was found: ask that work first | Decision_1y-6 |

**Question 1, exceptions and order.** Go first: `LEGACY_CCO_PAY` and `LEGACY_SHROUD`, which restore rules errors. `LEGACY_SHROUD` has **five** reads (`main.cpp:4674, 4770`; `SpellEffects.h:7841, 27039`;
`TurnSolver.cpp:3751`) and 12 uses in `TurnSolver.cpp`; remove all or the search and the game would follow different rules when it is set.
`LEGACY_SOLVE` (`TurnSolver.cpp:77133-77178`, 38 lines) can no longer match the default route.
Then: `LEGACY_MANA_BOUND`, `_BLOODSUN_CTT_OPP_WIDTH`, `_KAROO_SELFBOUNCE`, `_MILL_FETCH_TIMING`, `_CAST_TIER_ORDER`, `_WHIFF_NO_SHUFFLE`, `_UNNUMBERED`, `_2ND_MAIN_LAND`, `_M2_KILL_UNSTAGED`,
`_ROLLOUT_KEEP_CACHE_CARRY`, `_MANA_CACHE_ACROSS_GAMES`, `_STAGED_HANDLIMIT`, `_NO_AURA_NEW_CREATURE`, `_NO_SEQ_AURA`, `_DONATE_SEARCH`, `_EDF_WILD_FIRST`, `_RP_ANCHOR_ORDER`, and four in the
payment files that duplicate another switch; `NO_KAROO_DEFER`, `NO_DEFER_CANTRIP`, `NO_EXALTED_ATTACK`, `NO_ELDRAZI_GOFF`, `NO_TRICK_RIDER_FALLBACK`, `NO_COLOR_COLLAPSE`, `NO_TAP_DUP_COLLAPSE`,
`NO_ENTER_WATCHERS`, `NO_FLOAT_FEEDS_FILTER`, `NO_STATE_REUSE`, `NO_FLOW_PRUNE`, `NO_MAXMANA_GATE` and the four payment-hold `NO_*` names in Spell_5-14.
Keep `LEGACY_KAROO` and `LEGACY_SHUFFLE` until references are checked. `LEGACY_STAGED_SUSPEND`, `_RITUAL_WILD`, `_BESTOW_SIG` and `NO_LINE_HOLD` are set by `test/prepay_recheck.py` and
`test/gt_line_playable.py`: retire those scripts and the switches together. `LEGACY_SEARCH` is used by three A/B scripts and the triage recipe in the regression skill, which needs rewriting first.

**Not questions yet: finish the work first**

- **Blood Sun Grim Tutor**: 15 off switches, three versions of one rule (`DecisionProviders.cpp:85615-85730, 86441-86768`). The test of your 11-22 version died with only its d5 results complete. Finish it and
  the recovery runs, then choose; 150-200 lines go. Source: Decision_6-5.
- **`BLOODSUN_LOTUS_SAC_MANA3`**: about 130 lines for a blind trial with no recorded result. Ask the Blood Sun work. Source: Decision_6-3.
- **Blood Sun mulligan alias**: 160 lines, unfinished. One reviewer called the generic merge rule a replacement; it cannot express this rule. Source: analyzer-7.
- **`ET_NODE_CHAIN_PROOF`** (`TurnSolver.cpp:146846-146916`): undocumented. Ask the Extra Turns work, and keep its default-on neighbour `ET_ROLLOUT_CHAIN_PROOF`. Source: TurnSolver_11-10.
- **(3rd pass) Six Eldrazi corrections**: `EDF_GOFF_C_ITERS`, `_GOFF_PHASES`, `_GOFF_LIB_DEPTH`, `_OUTLET_NETC`, `COMBO_OFF_GORGE_SLOT`, `COMBO_OFF_DIG_OUTLET`. All are on and look settled, but the deck's documents
  use several as control arms. Ask that work. `DIG_OUTLET` and `OUTLET_SWITCH` are also read in `SpellEffects.h` (51719, 52004, 52391), so change both sides together. Source: Decision_4y-12.
- **`TUTOR_RANKED_DEFAULT`**, **`EQUIP_PAY_GUARD`**, **`BP_CLASSIFY`**, **`BP_ENUM_CANON`**, **`BP_W4`**: no verdict found, or a re-measure is owed. `EQUIP_LOG_TRUTH` only corrects a
  false log line: adopt it. Sources: Decision_3-4; flags_a-5, 11.

## 7. Small items not listed above

- `main.cpp`: `--timeout-ms`, a misleading alias of `--budget-ms`; a comment printed twice in `on_job_done`; `--eval-hand`, `--eval-mull`, `--eval-draw` if nobody uses them by hand (runner_main-7).
- `SpellEffects.h:3371`: a comment says `MTG_STABLE_SHUFFLE` is honoured; nothing reads it (Spell_1-11).
- `Permanent.h:56, 88-156`: the counter overflow path cannot run, but it is a deliberate tripwire. Keep it unless space matters (core_rest-8).
- `TurnSolver.cpp:57963-58069`: three `own_creatures` counters, never read (TurnSolver_4-6).
- `SpellEffects.h:38389`: a test-only overload of `FireAttackCreateTokens` (Spell_3-8).
- `TurnSolver.cpp:78253`: `DropLandEnablesCost` is used by one unit test; test its two parts instead (TurnSolver_6-12).
- `AXIS_CENSUS`, `ECHO_AXIS_STATS`, `DOTH_AXIS_STATS`, `VAMP_PLAN_DUMP`: documented, so keep; two of the plan dumps overlap (TurnSolver_9-14).
- `PB_EXACT_WIDTH_DEBUG` belongs to its verifier: keep both or drop both (TurnSolver_7-12).
- `SnowProvider::CastOrderRank`'s older order (`DecisionProviders.cpp:13026-13044`) can go once the Snow order is final (Decision_1-11).
- `NO_DEVELOP_TIEBREAK`, `BRUNA_GATHER_FULL`, `AURA_SWAP_BRANCH`, `LHC_MARTYR_THREE_NO_EARLY`: keep or ask first (TurnSolver_9-9).
- `NoteHiddenEvent` (`LinePayProbe.h:55`) has no caller here; the control-mode branch uses it. Keep (mana-9).

## 8. To stop it growing back

1. **Fail the build check when a switch reader has no caller**, or a slot is out of line with its name. Both checks are short scripts, and the first would have caught batch 2's switches in December.
2. **Close each switch in the commit that records its verdict**: delete the losing side, its slot and its tests together. Tests name 138 switches that are off, in 303 cases (unit_tests-6).
3. **Turn on unused-code warnings** (`-Wunused-function`, `-Wunused-but-set-variable`) for the Linux build, first as warnings only. No such option is set today.

## 9. How sure this is

- **Third pass:** it added 55 findings to this theme after refuted ones were removed. The checkers confirmed 23 as written and corrected 32; the corrections are applied here.
  I re-checked section 3 items 8 and 10, `LINE_KEEP_ALL`, the Heap Gate block, the Gods early returns, the float-pool return, the blink helper, the valve sweep and the sampled-gate deck counts.
  The new line figures are estimates. Not verified: whether the re-enumeration census misreports Blood Sun, and the deck documents behind group 5s.
- **Checked by me:** the ten items in section 3; the reads, defaults, slots and test mentions of about 500 switches; the callers of about 55 functions; the existence, size and callers of the scripts in batch 1;
  the alignment of the two slot lists.
- **From the reports and their checkers:** the recorded verdicts, and most line estimates for batches 2-7. All findings used here were checked by a second reader; none was left "unclear", but the checkers did not
  read every off branch in flags_a-8, flags_b-10 or Spell_4-5.
- **Not done:** no build or run, so "play cannot change" is a reading of the code until smoke confirms it. I did not search saved batch manifests or branches other than the snapshot.
- **Corrections to the first review:** `MTG_PB_STRAND_FOLD` is an open question, not a settled switch.
- **Corrections from the third pass:** `FIVECOLOUR_TRIOME_BESIDE` is answered, not waiting for you. `GODS_PHARIKA_NOGOD` can go. `EDF_WISH_CAST_GATE` has a verdict. `cachecharge::g_replays` should be deleted, not put behind a switch.
