# Unreferenced code across src/

Snapshot: `build/scratch/review2/tree`. All paths below are relative to `src/` unless they start with `test/`, `docs/` or
`scripts/`. Nothing was compiled or run; every statement comes from reading and counting.

**Overall:** the tree is cleaner than its size suggests. Of 12,071 function bodies, 85 were unreachable by name in the
first sweep and about 75 survive hand checks. No header is orphaned. Most of the dead code has one cause: the one-applier
change removed `AIEngine`'s own cast loops, but their helpers, flags, record fields, counters and comments stayed.
The costly part is small: three fields on `Action` that are filled during search and never read (item 1).

**How it was counted.** Inline python3 scripts strip comments and strings, find function bodies by brace matching, and run
a mark-and-sweep by name from `main`, namespace-scope initialisers, macros, operators and destructors. A second sweep adds
every identifier in `test/` and `tools/`, which separates "dead" from "used only by tests". Names were then grepped as
whole words (`grep -rnw`) in `src test scripts tools docs`. Matching is by name, so a dead overload or a dead method that
shares a common name (`Get`, `Size`) is missed: the list is a lower bound.

**Provenance check.** `git grep` on `origin/feature/control-mode` (older base) still shows the executor calling
`TraceUserCastOrder`, `HoldDeferredDropForLethal`, `PostDrawKeepLandName`, `OrderHoldsGyCast`, `UseSurplusLandAbilities`,
`PerformDigFull`, `NoteStrandedEquip`, `TraceAuraHostProof` and reading `rec_s9d_seg`. HEAD has none of those calls.
**Do the deletions after that branch has rebased onto the one applier**, or its rebase will conflict in each place.

"BI" = byte-identical play expected. Sizes are code lines, `+n` = attached comment lines.

---

## A. Dead code that costs time or hides a problem

### unreferenced-1. Three `Action` record fields are filled in search and never read (high)
- **Where:** `ai/TurnSolver.h:1066` `rec_payment_traits`, `:1072` `rec_line_hold`, `:1095` `rec_s9d_seg`; struct
  `LineHoldStamp` `ai/TurnSolver.h:84-100`.
- **Evidence:** all non-comment mentions were listed.
  - `rec_s9d_seg`: one write (`ai/TurnSolver.cpp:98752`), no reads.
  - `rec_line_hold`: three writes (`:90199`, `:91924`, `:95221`); the rest are size estimates (`:130996`, `:131017`,
    `:131026`) and the field list of a VERIFY-only census (`SPSX_FIELDS`, `:16638`, used by `CensusAll` under `Verify()`).
  - `rec_payment_traits`: writes (e.g. `:91899`, `:95211`), the same size estimates (`:130994`, `:131016`, `:131025`) and
    the same census.
  - `rec_mana_casts` and `rec_pump_target` are nearly dead: a diagnostic field diff (`:37144-37149`) and one hash
    (`ai/DecisionProviders.cpp:87973`).
  - The comments name the reader as `replay_recorded`, which no longer exists (item 5).
- **Cost now:** each recorded continuation cast allocates a `PlanTraits` and a `LineHoldStamp`. With a line sequence bound,
  the first record also copies the whole remaining `std::vector<Action>` (`LineSeqSharedActs`, `ai/ManaPayment.cpp:9740`;
  the passive path at `:91911-91919` copies it for every record). The three fields are about 56 of `Action`'s 544 bytes
  (`Tier1Ledger.h:112` gives 544; 56 is my arithmetic: 24 + 16 + 16), and they are copied with every `Action`.
- **Change:** delete the three fields, `LineHoldStamp`, their writes and size terms, and `CapturePlanTraitsForRecord` if
  nothing else uses it. Then decide on `rec_mana_casts` / `rec_pump_target`. Update `kActionB` and the asserted sizes.
- **Watch for:** `LineSeqSharedActs()` also **rebinds the live sequence and clears its order**. It says the content is the
  same, so removing the call should be neutral, but that is the one step to verify. Smaller entries also change what the
  byte-limited caches keep.
- **Play:** intended BI; budgeted games may move through cache retention. **Size:** ~80 lines. **Risk:** medium. **Effort:** M.

### unreferenced-2. The executor greedy counter reports fixed zeros (high)
- **Where:** `ai/AIEngine.cpp:794-958` (`namespace execgreedy`, printed under `MTG_M2_YIELD_STATS`).
- **Evidence:** `execgreedy::` appears once outside the namespace: `Record(...)` at `:6619`. Never called:
  `RecordBpCause` (`:930`), `RecordReSolvePins` (`:852`), `RecordReSolveRealized` (`:861-922`). `g_bp_searched` (`:813`) is
  never incremented. The one `Record` caller passes `m_lookahead_depth`, while the breakpoint counter needs a negative depth.
- **Why it matters:** the line prints `breakpoint-fallback`, `base`, `MISMATCH`, `searched-resolve`, `CARRIED`,
  `UNREALIZED` and `DIG-UNRUN`. All are now constant 0. `docs/design/no-greedy-in-search-window.md:443-450` and the comment
  at `:816-823` use "UNREALIZED must read zero" as evidence for the no-greedy rule, so it now passes without testing anything.
- **Change:** delete those counters and functions (with `CarriesPostApplyPin` `:827`, `PaymentPairDiffers` `:850`) and
  print only in-rollout and by-depth. If the check is still wanted, re-attach it to the applier's hook
  (`live_resolve_impl`, `:5697`). Note in the design doc that readings taken after the one applier are void.
- **Play:** BI. **Size:** ~125 lines. **Risk:** none. **Effort:** S to delete, M to re-attach.

### unreferenced-3. Eight switches no longer switch anything (high)
The first review's providers 6 found three such flags. These are additional. Each reader function has no caller:

| Flag | Reader | Documented default |
|---|---|---|
| `MTG_EXEC_SITE8_CONT_INLINE` | `ai/EngineFlags.h:221` | ON |
| `MTG_DRAW_HELD_DROP_REPLAY` | `ai/EngineFlags.h:1429` | ON |
| `MTG_EXEC_PUT_DEFERRED` | `ai/EngineFlags.h:2399` | ON |
| `MTG_ACQ_DIG` | `ai/EngineFlags.h:2572` | ON |
| `MTG_EXEC_CLEAN_BP_DEFERRED` | `ai/EngineFlags.h:3293` | ON |
| `MTG_BP_RESOLVE_LAND` | `ai/AIEngine.cpp:774` | ON |
| `MTG_EXEC_FAILED_CAST_NO_RESOLVE` | `ai/AIEngine.cpp:596` | OFF |
| `MTG_SEARCH_BLIND_CHOOSER` | `ai/AIEngine.cpp:2442` | ON |

- **Why it matters:** an A/B on any of them compares a build with itself. `test/unit/test_dragonstorm_ritual_order.cpp:98`
  sets the seventh, and its header (`:18-19`) promises a third check that no `TEST_CASE` in the file performs.
- **Change:** delete the readers, their comments, the five job-flag slots with their name strings (`HeuristicArm.h:395`,
  `461`, `489`, `582`, `931`), and the test's use. Mark the design docs that call them live.
- **Related:** `MTG_LINE_SEQ_LAND_AURA` and `MTG_DIG_DRAWN_LAND_D0` are read only in code that only tests reach (items 6, 7).
- **Play:** BI. **Size:** ~45 lines + ~80 comment. **Risk:** low; enum and name table must shrink together. **Effort:** S.

### unreferenced-4. Four provider hooks with deck logic that play never asks (high; one USER question)
- **Where and evidence:** a scan of the ~570 virtuals in `ai/DecisionProvider.h` for hooks with no call site, each hit
  checked by hand:

| Hook | Declared | Deck logic |
|---|---|---|
| `PostDrawKeepLandName` | `:2950` (pure virtual) | Treasure Hunt, `ai/DecisionProviders.cpp:17118-17139` |
| `HoldDeferredDropForLethal` | `:3450` | Treasure Hunt, `:17141-17178` |
| `HoldDeferredDropForFurtherDig` | `:3464` | Treasure Hunt, `:17180-17224` |
| `HeldDropOpensDrawContinuation` | `:2928` | Burn, `:19392` |

- **Meaning:** these were depth-0 rules: play the drawn Reliquary Tower when flooding, hold lands as Land's Edge damage,
  play the held land right after Light Up the Stage. `ai/AIEngine.cpp:5713` says the Burn rule was "not ported"; I found no
  such note for the three Treasure Hunt rules. The general second-pass replay (`:6636-6670`) covers some of the same cases.
  I did not establish whether any depth-0 game plays worse.
- **Change:** compare depth-0 Treasure Hunt and Burn games against a build from before the one applier. If equal, delete all
  four. If not, port the ones that matter.
- **For the USER, once measured:** the Burn placement comes from the approved Burn order, so dropping it is the USER's call.
- **Play:** deletion is BI; porting moves depth-0 play. **Size:** ~115 lines + ~45 comment. **Risk:** low. **Effort:** S + a probe.

### unreferenced-5. About 135 comment lines explain code by naming functions that are gone (medium)
- **Evidence:** lines in `src/` containing each name, with zero uses in code: `resolve_draw_breakpoint` 38, `cast_by_name` 27,
  `replay_recorded` 24, `note_draw_engine` 16, `put_in_hand_armed` 11, `equip_bp_truncates` 6, `replay_segment` 5,
  `cast_alt` 5, `adopt_resolve_post_apply` 5. Most are in `TurnSolver.cpp` and `TurnSolver.h`.
- **Why it matters:** many are lockstep arguments ("executor twin: ..."). With one applier that twin does not exist, so
  readers look for a second implementation. It also hid item 1.
- **Change:** a comment-only pass over the hits of those nine names. Delete the twin argument, or name the applier.
- **Play:** BI. **Risk:** none. **Effort:** M.

---

## B. Code reached only by tests

### unreferenced-6. The executor's dig: 346 lines plus five test files (high; already planned)
- **Where:** `ai/AIEngine.cpp:6951-7070` `UseSurplusLandAbilities` (120), `:7072-7075` `PerformDig` (4), `:7077-7288`
  `PerformDigFull` (212), `:7327-7336` `LandDrawCensusAfterDig` (10).
- **Evidence:** callers outside the group are only `test/unit/mtg_test_seam.h:175-186`. The deletion is already listed as a
  follow-up in `docs/design/handoff-one-applier-to-codex-2026-12-22.md:112`; this confirms it is still owed.
- **New evidence:** `MTG_LANDDRAW_CENSUS` now always reports nothing, because `t.lands` is filled only at `:7334`. So the
  rest of `ldcensus` (`:7290-7370`), its two calls in `core/GameEngine.cpp` (`:285`, near `:363`), `DigOutcome`
  (`AIEngine.h:562`), slot `DIG_DRAWN_LAND_D0` (`HeuristicArm.h:503`) and `m_bp_resolves` (`AIEngine.h:371`, never
  incremented; read only by the seam's `BpResolves`, which no test calls) go too. `ai/TurnSolver.h:2427` still says this
  code honours `Plan::dig_choice`.
- **Before deleting:** the tests `test_cyclone_phase1/phase3/stage5/remand_chain` and `test_sacdraw_refind` describe real card
  rules. Move the ones the applier's dig lacks onto `ApplyPlan`; as they stand they give no protection to real play.
- **Play:** BI. **Size:** ~430 lines in `src`, plus tests. **Risk:** low. **Effort:** M.

### unreferenced-7. `LineSeqRestAmountBound` and its helpers (medium)
- **Where:** `ai/ManaPayment.cpp:13560-13710` (151 + 13), helpers `:13509-13545` (37 + 24), declaration `:11939` marked `(unit)`.
- **Evidence:** the only callers are `test/unit/test_worldfire_cont_line.cpp:214` and `:254`. The four helpers
  (`LineSeqLandAuraOn`, `LineSeqReleaseReservedHost`, `LineSeqIsHostedLandAura`, `LineSeqAttachLandAura`) have no other
  live caller. `MTG_LINE_KEEP_SEQ_WALK_BOUND`, the flag in its heading, is not read anywhere.
- **Change:** delete with that test case and slot `LINE_SEQ_LAND_AURA` (`HeuristicArm.h:1199`). First check with the payment
  redesign that the bound is not about to be reused.
- **Play:** BI. **Size:** ~225 lines. **Risk:** low. **Effort:** S.

### unreferenced-8. Other code only tests use (low)
Not test seams by name, so they look like live rules:

| Where | Name | Lines | Note |
|---|---|---|---|
| `core/DelayedGainResults.h` | whole header | 132 | included only by `test_searing_legacy_deaths.cpp` |
| `core/OrderedTutorFrontier.h` | whole header | 87 | included only by `test_ordered_tutor.cpp`; check whether Blood Sun work still needs it |
| `ai/TurnSolver.cpp:85264` | `HumanStepVerbFor` | 56 | one test use |
| `core/SpellEffects.h:31887` | `QueueDeclaredAttackTriggers` | 18 | |
| `core/Ring.h:100`, `:107` | `RingCanBeBlockedBy`, `RingBecameBlocked` | 16 | comment reserves it for a blocking host: **keep** |
| `core/SpellEffects.h:2946`, `:3054` | `MayCastTopMerfolk`, `PlayableTopMerfolkNumber` | 20 | `cast_merfolk_from_library_top` is read otherwise only by the look permission |
| `core/SpellEffects.h:13213` | `CreateTokenOnce` | 12 | comment claims "~20 call sites"; production has none |
| `core/SpellEffects.h:19162` | `CountDistinctNamedGates` | 5 | |
| `core/SpellEffects.h:46084` | `SeahunterLibraryCandidate` | 7 | |
| `core/GameEngine.cpp:837`, `:880` | `CastUpkeepTutorResponse`, `CastUpkeepSpellResponse` | 16 | |
| `core/TriadPermissions.h:57` | `ExpireExilePlayPermissions` | 5 | not a bug: `ExilePermissionFor` checks the expiry turn |
| `ai/DecisionProviders.cpp:61342` | `EdfComboRouteFirstAuraPick` | 8 | |
| `ai/ManaPayment.cpp:5112`, `:10136` | `SurgeCostLive`, `SeedPaySplitHoldMask` | 7 | |

- **Merfolk row:** check that casting the top Merfolk works in play before deleting; I did not trace it.
- About 100 functions named `...ForTest` are deliberate seams. They are clearly named and I do not recommend a sweep.
- **Play:** BI. **Size:** ~370 lines. **Effort:** S.

---

## C. Diagnostics that went silent

### unreferenced-9. Four diagnostics are still documented but never run (medium)

| Diagnostic | Where | Lines | State |
|---|---|---|---|
| `MTG_USER_ORDER_TRACE` | `TraceUserCastOrder` `ai/ManaPayment.cpp:7024`; `CastOrderTraceNote` `ai/DecisionProviders.cpp:42099`, `DecisionProvider.h:2468` | 105 | the per-main trace has no caller; only a refusal print at `ai/DecisionProviders.cpp:22125` remains |
| `MTG_ELVES_CHOSEN_CENSUS` | `ai/DecisionProviders.cpp:88055-88148` | 94 | no caller; comment says "called by the executor once per main phase" |
| `MTG_TRACE=hostproof` | `ai/TurnSolver.cpp:173408-173499` | 92 | no caller |
| stranded-Equip count in the affordability audit | `core/GameLogger.cpp:338-355` and report at `:301-309` | 25 | `NoteStrandedEquip` never called, so it always prints 0; the list behind it (`:274`) is filled at `ai/AIEngine.cpp:8540` and never cleared or read |

- **Why it matters:** the first is how a USER cast order is checked in real play, and six files under
  `scripts/critter_order_ab/` use it. An empty trace can be taken for "no violations".
- **Change:** re-attach the cast-order trace to the applier (its inputs, the action list and order, exist there). Delete the
  other three unless someone wants them.
- **Play:** BI. **Size:** 211 lines deleted, ~5 added. **Risk:** none. **Effort:** S.

### unreferenced-10. Counters written but never reported (low)
Each has a declaration and increments, and no read in `src` or `test`:
`ai/TurnSolver.cpp:4812` `g_replays`, `g_replay_refused` (`g_replayed_priced` is not even written); `:5089`
`t_walk_edge_rolls`; `:140341` `g_flo_seen_canon`; `ai/DecisionWorkMeter.h:83` `t_pr_gate_refusals`;
`core/SpellEffects.h:28159` `g_madness_unpaid`; `:38166` `g_attack_put_pin_miss`; `:46017` `g_tap_target_pump_unpinned`;
`:48343` `g_sac_named_unpinned`; `:69876-69877` `g_acf_prune`, `g_acf_interior_prune`; `ai/LinePayProbe.cpp:84` `drops_unrec`
(the reverse: printed, never written); `analyzer/ExhaustiveKeep.cpp:2139` `spec7_used`.
- **Note:** `core/SpellEffects.h:50585` says `g_tap_target_pump_unpinned` "must read 0 inside the search window", but nothing
  can read it. For the four pin counters, prefer one shared report line over deletion: they are no-greedy checks.
- **Play:** BI. **Size:** ~30 lines. **Effort:** S.

---

## D. Plain deletions

### unreferenced-11. Dead functions, by file (medium)
No caller in `src`, `test` or `tools`. All BI. About 385 lines with declarations and comments.

| File | Functions (line, code lines) |
|---|---|
| `ai/AIEngine.cpp` | `ExecBindContinuationLine` 608 (16+6), `BpNameOf` 3981 (9+12) |
| `ai/EngineFlags.h` | `M2FixpointEnabled` 1958 (6+12), `M2FixpointMode` 1992 (6+12), `M2FixpointCap` 2001 (5+3) |
| `ai/LinePayProbe.cpp` | `LiveFrameWhy` 2972 (13), `InnermostFramePlan` 2985 (5) |
| `ai/ManaPayment.cpp` | `OrderHoldsGyCast` 5471 (5) |
| `ai/MulliganProfile.h` | `FallbackTakeAt` 373 (6+2) |
| `ai/TurnSolver.cpp` | `BpChainCandIndex` 36568 (11+3), `PartitionCantrip`, `BpNodeSearch`, `BpNodeHostedSites` 44198-44200 (3), `CanonPhantomHoldCount` 79478, `LegendLandOnlyEntryRouteParams` 116770 (5+3), `FoldName` 131574 (4), `PlainCantripBreakpointClassOn` 137952 (2), `EnumerateBreakpointDemoted` 164416 (5+2), `PickBreakpointPlan` 164443 (14+1), `RolloutNestAdjustForTest` 5070, `FaceUpSearchedFrameUnpinnedForTest` 144173, `RevelationRoundWinStopsForTest` 173778 |
| `analyzer/AnalyzerEngine.cpp` | `AverageWinTurn` 116 (10) |
| `analyzer/ExhaustiveKeep.cpp` | lambda `process_tasks` 3859-3936 (78); its last caller became the fused pool, per the comment at 4910 |
| `cards/CardDatabase.cpp` | `CardTemplateToString` 52 (19), `IsImplemented` 1486 (4) |
| `core/CardOrigins.h` | `CardOwnersHand` 16 (5) |
| `core/GameLogger.h` | `ComboOffFinishActive` 2077 (1) |
| `core/IndexCarry.h` | `BeginTurn` 92 with fields `at_turn_start`, `touched_this_turn` (never read) |
| `core/LandAbilityLoss.h` | `EffectiveLandDefIf` 48 (4+1) |
| `core/LandSearch.h` | `TakeLandFromLibrary` 703 (25+2) |
| `core/SpellEffects.h` | `EtbDestroyAnyLegal` 24802 (5, declared at 1600), `OilCountersOn` 28671 (6+2), `ApplyConvokeTaps` 30484 (4), `ConvokePipColorOf` 30623 (1), `TopLibraryMV` 42367 (8+2), `ExileTopLibrary` 42378 (5+2), `StageTopLibraryCard` 42389 (10+5), `UntapManaSources` 42773 (23+2), `StealSourceTapCount` 45859 (1), `ResolveSacNamedSourceId` 48313 (12+3), `BigFloatUsableNow` 58593 (6+5), `BigFloatMayBeUsable` 58601 (6+2), `DefaultSagaChapterTarget` 64261 (5) |
| `core/UpkeepPriority.h` | `HasTriadUpkeepSource` 577 (11) |

- **M2 fixpoint:** the feature is live through `M2FixModeFor` (`ai/DecisionProviders.h:7618`). Only these three older readers
  are dead, so `MTG_M2_FIXPOINT_CAP` does nothing: the real limit is `fp < 8` in `core/GameEngine.cpp:1731`. Comments at
  `ai/AIEngine.cpp:3861` and `ai/TurnSolver.cpp:137696` should name `M2FixModeFor`.
- **Keep:** `NoteHiddenEvent` (`ai/LinePayProbe.h:55`) has no caller here, but its comment reserves it for the control-mode
  branch. Until then the `t_hidden_epoch` half of the guard at `ai/LinePayProbe.cpp:2650` and `:2971` never triggers.
- **Risk:** low; a compile proves it. **Effort:** S.

### unreferenced-12. Fields and locals written but never read (low)

| Where | Name |
|---|---|
| `ai/TurnSolver.h:5233` | `boundary_dredge` (superseded by `boundary_dredge_pins` on the next line) |
| `ai/TurnSolver.cpp:82998` | `alt_pr` |
| `ai/TurnSolver.cpp:122834` | `any_full` |
| `ai/TurnSolver.cpp:138980` | `life_before_pl` |
| `ai/TurnSolver.cpp:153250` | `walk_k` (its neighbour `walk_win` is read) |
| `ai/TurnSolver.cpp:1628` | `kFirstMeterOnly` |
| `ai/ManaPayment.cpp:2522` | `best_hold` |
| `ai/ManaPayment.h:1681` | `chosen_type` |
| `ai/LinePayProbe.cpp:720` | `final_key` (computes a board key at `:1793` for nobody) |
| `ai/MulliganProfile.h:130-131`, `:353` | `leaf_cost_ms`, `heur_cost_ms`, `value_fallback_max_depth` (parsed only) |
| `ai/DecisionProviders.cpp:16080` | `th_in_hand` |
| `ai/DecisionProviders.cpp:21225` | `need_land` |
| `ai/DecisionProviders.cpp:63813` | `can_tutor_lib` |
| `ai/DecisionProviders.cpp:80009` | `kLhcMartyrEarly` |
| `core/DamageReflection.h:1354`, `:1557` | `enkor`, `puller` |
| `core/HandEntry.h:298-299` | `offered_numbers`, `selected_number` |
| `core/SpellEffects.h:36782` | `lib_slots` |
| `core/EffectHandler.cpp:941` | `mp_before` (marked `maybe_unused`) |
| `analyzer/AnalyzerEngine.cpp:303` | `opt_seed`, `OPT_SEED_OFFSET` |
| `analyzer/ExhaustiveKeep.cpp:409`, `:2403` | `arm_mask`, `arm_names` |

- `th_in_hand`, `need_land` and `any_full` look like conditions someone meant to use. Read the surrounding rule before
  deleting; I did not judge intent.
- **Play:** BI. **Size:** ~45 lines. **Effort:** S. **To keep it clean:** `-Wunused-but-set-variable` and
  `-Wunused-function` would report most of the locals and static functions here. A grep of `CMakeLists.txt` and `cmake/` for
  `Wall` or `Wunused` finds nothing, so the build does not ask for them.

### unreferenced-13. Card parameters that are loaded but never read (low; mostly keep)
Adds to rules 8 of the first review. Each has one card and no engine reader: `attack_trigger_impulse_playable`,
`iroas_combat_guard`, `attack_may_pay_tap_permanents`, `destroy_target_creature`, `unblockable` (`cards/CardDatabase.h:3391`),
`grants_temp_hexproof`, `cast_trigger_untap_pump_grants_trample`, `cast_trigger_team_pump_trample`, `resolve_team_pump_trample`.
- Seven are recorded as inert in `scripts/audit_viewer_decisions.py`: a deliberate record, so **keep**.
- **Two have no such entry:** `destroy_target_creature` (`:2131`; a comment at `:113` calls it "parsed-but-unread") and
  `unblockable` (nested key). Add an entry for each.
- **Play:** BI. **Effort:** S.

### unreferenced-14. Hooks no deck overrides, and arguments no caller varies (low)
- **Constant hooks** in `ai/DecisionProvider.h`, one definition and no override: `CastCheapestFirstWithinTier` `:4603`
  (true), `DefaultUpkeepResponseTakesFirst` `:267` (true), `TopLandSourceFirstOnTie` `:2990` (true), `DemonstrateCopy`
  `:1795` (true), `FungibleSacSourceCap` `:4524` (64), `SkipsUnproductiveSecondMain` `:3912` (false).
  - The last makes the code after `ai/TurnSolver.cpp:8776` reachable only with `MTG_M2_PRODUCTIVE=1`. It follows a USER
    request of 2026-08-19 and no deck opted in, so **report its status to the USER rather than deleting it**.
  - The others could become plain constants. Low value: leave them unless the file is being edited anyway.
- **Default arguments no production call sets:** `RampLaterPayable(amount_short)` `ai/ManaPayment.cpp:10818`,
  `LineBillPayable(rock)` `:11797`, `Scaled(floor_games)` `analyzer/AnalyzerEngine.cpp:55`, `CountHandSides(skip)`
  `core/OpponentDeck.h:332`, `ApplyConvokeTapsEx(emit_event)` `core/SpellEffects.h:30437`, `CanApplyBlink(permanents_ok)`
  `:43477`. Set only by tests: `FlipCoin(prefer_win)` `:32100`, `ChampionVariantTargets(prune)` `:45321`,
  `FindBestOwnAttacker(exclude_redirector)` `:6866`. The scan took names with at most two declarations; confirm by compiling.
- **Play:** BI. **Effort:** S.

### unreferenced-15. Unused standard includes (low)
Found by matching each header against the names it provides; a compile must confirm. 28 candidates:
`ai/AIEngine.cpp` numeric, ctime; `ai/AIEngine.h` cstdlib; `ai/DecisionProvider.h` tuple; `ai/LinePayProbe.cpp` functional,
deque; `ai/ManaOracle.cpp` ctime, tuple; `ai/ManaPayment.cpp` exception, unordered_set; `ai/Profiler.h` iomanip;
`ai/TranspositionTable.h` functional; `ai/TurnSolver.cpp` ctime; `analyzer/AnalyzerEngine.cpp` limits, sstream;
`analyzer/BucketPolicy.h` iostream; `analyzer/KeepModelTrainer.cpp` array, fstream; `analyzer/main.cpp` stdexcept;
`core/GameLogger.h` cstdlib; `core/MemBudget.cpp` atomic; `core/Tier2Overflow.h` cstdio; `core/UpkeepPriority.h` functional,
memory, optional; `runner/BatchRunner.cpp` ctime; `runner/GoldFishRunner.cpp` cmath, numeric.
Included twice: `ManaPayment.h` in `DecisionProviders.cpp`, `EngineFlags.h` in `ManaPayment.cpp`, `MemBudget.h` in `TurnSolver.cpp`.
- **Benefit:** tidiness only; no useful compile-time gain expected. MSVC may rely on some of them, so watch Windows CI.
- **Play:** BI. **Effort:** S.

---

## Suggested order
1. Item 2 and the cast-order trace in item 9, because both give false assurance today.
2. Item 4's depth-0 comparison, so the USER question is ready.
3. After control-mode has rebased: items 3, 6, 7, 9, 11 and 12 as one byte-identical batch (~1,500 lines plus comments and tests).
4. Item 1 alone, with a full smoke and a CPU measurement, since it touches cache sizes and a live rebinding call.
5. Item 5 last.

## Looked dead but is not
`Library::KnownErase`, `KnownInsert`, `NoteCastingTopChange`, `NotePlacedBottom`; `IndexCarry` `NoteNumber`, `MarkAll`,
`BitForNumber`, `NoteWholeLibraryRead`; `NoteWholeLibraryReadSite`; `FslPoolRelease`; `MainPreparationNeutralPlan`;
`UpkeepResponseScriptsEqual`; `m_ext_main_ordinal`; `EnumGapVerdict` (defined; tests only); `BounceUserRuleActive` (called unqualified);
the `CYCLONE_CO_*` and `MAZE_*` job-flag slots (read through a table or alias); the ~100 global `g_*_dumper` / `g_*_printer` /
`s_*_installer` objects (they work by constructor or destructor); counters bumped as `(cond ? a : b).fetch_add`; and
`Certificate()` on 91 providers (534 lines). Only tests call that last one, but its comment says the pure virtual exists to
make each new deck answer the question at compile time.

## Coverage
- **Whole `src/` by script:** function reachability, single-mention identifiers, written-never-read and read-never-written
  names, job-flag slots, provider hooks, default arguments, includes.
- **Read by hand:** every function in items 1-4, 6, 7, 9 and 11 at least at its head and all its mentions; surrounding code for
  items 1, 2, 4 and the M2 fixpoint. Items 8, 12 and 14 were checked by their mentions, not by reading each body.
- **Skimmed:** the `...ForTest` seams.
- **Not reached:** dead overloads and dead methods with common names; unused enum values beyond single-mention ones; unused
  function parameters; branches that are dead because a flag is settled (other reviewers' area); `tools/` and `scripts/` code.
- **Not verified:** nothing was compiled. `git log -S` was too slow on the loaded box and was abandoned, so "removed by the one
  applier" rests on the comparison with `origin/feature/control-mode` and the design documents, not on specific commits.
