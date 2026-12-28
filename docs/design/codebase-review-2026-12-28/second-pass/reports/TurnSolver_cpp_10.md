# TurnSolver.cpp 130838-145375: plan-cache hosts, main preparation, rollout, leaf caches, line-cache support, crossing pins

All line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. READ = seen in the code. COUNTED = grep
or line arithmetic. INFERRED = my reasoning. Nothing was compiled or run, so no speed gain below is measured.
"Byte-identical" means: by reading, no play or work-unit change; confirm with smoke digests.

## What is in the range

About 300 top-level items (COUNTED with a column-zero outline). The large ones:

| Lines | Item | Size | Callers / role |
|---|---|---|---|
| 131114-131340 | `plancache` | 227 | shared byte pool for the plan caches, with statistics |
| 131341-131484 | `enummemo` | 144 | per-decision enumeration memo |
| 131632-131859 | `FoldPhysicalCards` | 228 | plan-cache key: physical cards and context |
| 131976-132270 | `pledger` | ~295 | virtual cache that keeps priced work independent of memory pressure |
| 132542-132852 | `EnumeratePlansWithLandBase` | 311 | main-1 memo host; one caller, `EnumeratePlansWithLand` |
| 132861-133053 | `EnumeratePlansM2MemoizedBase` | 193 | main-2 memo host; one caller, `EnumeratePlansM2Memoized` |
| 133872-134343, 135378-135505 | seven `...ForTest` storage checks | ~600 | unit tests only |
| 134344-135374 | `MainPreparationPlans` | 1,031 | walk of instant-speed preparation before a main |
| 135916-136980 | `BuildSimKeyBase` | 1,065 | leaf / line-cache state key (search.md item 2 covers its completeness) |
| 138561-139151 | `SimulateToEndImplBody` | 591 | the rollout |
| 139520-140087 | `SimulateToEnd` | 568 | leaf caches around the rollout |
| 141104-141417 | `winlesscert` | ~310 | flags and counters for the no-win certificate |
| 142267-142621 | `p18` | 355 | ladder price experiments |
| 143811-144308 | "uncovered pending" tests and their censuses | ~500 | next-turn pin axes |
| 144869-145375 | `BoundaryFan` | ~500 | fan over next-turn choices |

## Findings, most valuable first

### TurnSolver_cpp_10-1. The main-1 and main-2 plan memo hosts are one function written twice (refactor, high)
- **Evidence (READ both in full).** `EnumeratePlansWithLandBase` (132542-132852) and `EnumeratePlansM2MemoizedBase`
  (132861-133053). Matching blocks:

  | Block | main 1 | main 2 |
  |---|---|---|
  | epoch clear | 132586-132588 | 132876-132878 |
  | ledger lookup (`diff` says identical) | 132609-132624 | 132894-132909 |
  | hit test and forced-miss count | 132625-132630 | 132910-132915 |
  | cost verify | 132634-132642 | 132919-132927 |
  | content verify and dump | 132643-132690 | 132928-132968 |
  | side-counter replay | 132691-132703 | 132969-132979 |
  | snapshots, compute, own deltas | 132717-132736, 132808-132811 | 132986-133014 |
  | promote / marker | 132816-132850 | 133017-133050 |

- **The copies have already drifted.** The route-in-progress bug recorded at 131835-131840 came from this: "The m1 memo already
  refused to trade across this line (memo_ok); the m2 memo and the bp continuation cache did not." It was fixed in the key, not in
  the second gate. Differences still present:
  - Main 1 refuses in a route walk or under `t_rollout_narrow` (132560-132568); main 2 relies on the key's route bits and folds narrow (132891).
  - Only main 1 folds `t_enum_unseen_blind` (132606). Its comment calls this a guard, not a fix.
  - Only main 1 drops lazy storage under the verifier (132547) and counts bypass reasons (132576-132581).
- **Change.** One template `MemoizedEnumerate(state, pre, traits, body, lazy)`. The two hosts supply: gate, key tags, statistics
  category, body, and lazy policy (main 1: the caller's; main 2: on the promotion visit, always handed back whole).
  Move the verify dump into a helper. Decide each difference above explicitly and state it in the traits.
- **Size.** Removes about 150 lines. **Play.** Byte-identical if each difference is carried over as it is.
- **Risk.** Medium: the order of counter reads and restores matters. **Effort** M.
- **Verify.** Smoke digests and units; `MTG_ENUM_MEMO_VERIFY=1` and `MTG_PLAN_CACHE_COST_VERIFY=1` on a few games.

### TurnSolver_cpp_10-2. `SimulateToEnd` is mostly diagnostics wrapped around five leaf caches (refactor, high)
- **Evidence (READ in full, 139520-140087).** The function consults or feeds the leaf table, its no-win half, `xmmemo` (spent budget),
  `rgc` (game cache) and `sfxprobe`. The production logic is hard to find between these inline blocks:
  - leaf verify: 139564-139600 and 139959-139982
  - no-win verify: 139650-139711 and 140013-140046
  - transposition probe: 139554, 139714-139716, 139724, 139909-139945
  - exhaustion probe: 139767-139772, 140081-140084
  - suffix probe: 139860-139905
  Together that is about 230 lines (COUNTED from those ranges).
- **Repeated rules inside it.** The "is the answer clean" test is written with different members each time: 139842 (truncation, binds, condemnation,
  mute, no-store), 139865 (truncation, binds), 139951 (plus `decisionwork::Exceeded`), 139993. Save/restore of the three side
  counters around a verify replay appears three times (139653-139666, 139675-139681, 140017-140026).
- **Change.** (a) `struct SideCounters { Take(); Restore(); }`. (b) `struct LeafFrame` holding the entry counters, with named
  tests such as `CleanForTable()` and `CleanForGameCache()`, so each difference is deliberate and visible. (c) Move each verify and
  probe body to a cold function outside the hot one. (d) What is left reads: look up, run, store.
- **Size.** Touches ~450 lines; the hot function drops to roughly 250. **Play.** Byte-identical. **Risk.** Low to medium: keep the
  lookup order (table, no-win, spent, game cache) and the unit-meter reads. **Effort** M.

### TurnSolver_cpp_10-3. Move about 600 lines of test-only code out of the hot file (tests-tooling, high)
- **Evidence (COUNTED).** 133872-134343 is 472 lines of four `...StorageMatchesForTest` functions; 135378-135505 adds about 128 lines
  for three more. Their only users outside this file are declarations and unit tests in `test/unit/test_triad_permissions.cpp:4190-4410`.
- **Why.** They compile into every engine build, in the file whose compile time is the project's bottleneck (search.md item 7). They also separate
  the lazy-storage helpers from `MainPreparationPlans`, which uses them.
- **Change.** Move them to a test-seam source built only for the unit targets, or, as a first step, to the cold end of the file with the
  other seams. They call file-static helpers (`PbLazyCompact...`, `PbLazyAppend`), so those need declarations in the internal header that
  item 7 already proposes. This is a concrete, low-risk first piece of that item's seam 1.
- **Play.** Byte-identical. **Risk.** Low. **Effort** S for the move within the file, M for a separate source.

### TurnSolver_cpp_10-4. Delete the refuted general end-of-turn dedup (`MTG_FSW_EOT_DEDUP`) (dead-code, high)
- **Evidence.** Default 0 (143576). `docs/design/fungus-token-search-cost.md:604`: "NOT a lever, run and refuted:
  `MTG_FSW_EOT_DEDUP=2` ... `units_total` identical to the digit". No script or test names the flag (grep over `src test scripts tools`).
- **Change.** Delete `namespace fswdedup` (143537-143611, with its comment), the `general` member and branch of `EotStateSet`
  (143768-143802), and the general arm at 150265-150272.
- **Keep** `EotStateSet` itself: the proven-stuck closure uses it (150262 onwards). After this change its `collapse` member is always true
  and can go too.
- **Size.** About 110 lines. **Play.** Byte-identical at the default. **Risk.** Low. **Effort** S.

### TurnSolver_cpp_10-5. The shipped rollout cache runs on the probe's variables; separate them, then delete the probe (dead-code / refactor, medium)
- **Evidence (READ).** `MTG_ROLLOUT_GAME_CACHE` is default ON (138488) and was adopted by the USER on 2026-11-11 (138429). It records turn
  boundaries through `sfxprobe::t_collect`, `t_pending`, `t_pending_u` and `SfxProbeCtx` (138631-138645, 139787-139858). A reader who sees "probe" and
  deletes the namespace breaks a shipped cache.
- The probe proper (`MTG_ROLLOUT_SUFFIX_PROBE`, 138493) did its job: its numbers are quoted as the reason the cache was built (138433). It is
  also known to be unsound as an instrument: `cross-turn-cache-experiments.md:92` says the probe itself moves Extra Turns from 961,979 to 961,601 units, cause not found.
- **Change.** Rename the four shared pieces into `rgc` (for example `t_boundaries`). Then delete the probe: its map, counters and reporter
  (138491-138527), the `sfx_on` branches (139787, 139791, 139829-139830, 139860-139905), and the references at 173970-174059 and 174308 after reading them.
- **Size.** About 100 lines. **Play.** Byte-identical. **Risk.** Low, if the rename lands first. **Effort** S.

### TurnSolver_cpp_10-6. Delete `MTG_ROLLOUT_HORIZON` (dead-code, medium)
- **Evidence.** Three documents record it as worse: `fivecolour-search-waste.md:136` "**REJECTED** K=2"; `bruna-mullgen-cost-tree.md:48` 1.2x speed for
  +0.159 turns; `unbudgeted-leaf-memo-and-edf-cost.md:133` lists it as a case that disarms the no-win memo. The only script using it is `scripts/attic/rollout_horizon_sweep.sh`.
- It is parsed twice, separately: `RollHorizonSet` (137674) and `s_roll_horizon` (138600).
- **Change.** Delete both parses, the truncated tail (138716-138733), the test in the memo gate (137688) and the attic script.
- **Size.** About 40 lines plus comments. **Play.** Byte-identical when unset. **Risk.** Low. It also violates the current rule that a line must
  stay findable at any budget, so it cannot come back in this form. **Effort** S.

### TurnSolver_cpp_10-7. End-of-turn dominance pruning was closed by its own re-open test; retire it with the USER's agreement (dead-code, medium)
- **Evidence.** `MTG_DOM_PRUNE` and `MTG_DOM_CENSUS` default off (140624-140626). `snow-intractable-games.md:1081-1088`: shelved, re-open condition later met,
  measured 2.91% on Snow, "the evidence closed it again". The same passage records one deck where it did help: Five Colour, 1.59x.
- **Reach (COUNTED).** 30-odd mentions in this file: `namespace domin` (140627-140769), application sites 146746, 146992-147000, 147788-147810, 148104-148262, 150739, 161609-161697,
  plus `src/ai/Dominance.h`.
- **It is a USER proposal** (`eot-dominance-pruning.md`, 2026-08-14), so deletion is the USER's call. Put it as one question: keep for
  Five Colour, or delete.
- **Caution.** `dominance::Build` also carries the `static_assert` size guards that search.md item 2 describes. If the pruning goes, keep those guards.
- **Size.** Over 300 lines here, more in `Dominance.h` (not sized). **Play.** Byte-identical at the default. **Risk.** Low. **Effort** M.

### TurnSolver_cpp_10-8. `MainPreparationPlans` is 1,031 lines; split it into five parts (refactor, medium)
- **Evidence (READ in full, 134344-135374).** One function holds 20-odd lambdas, four local structs, five folds, three diagnostics and two emission paths.
- **Natural pieces.**
  1. Census and trace output: the level-4 dump at 134661-134850 is 190 lines, over 120 of them one `field("name", &Plan::name)` call each, and it runs only at `MTG_PREP_CENSUS>=4`.
     Also 135056-135091 and 135171-135182.
  2. Folds: run order, unspent tap and `covers` (134409-134535, 134964-135012).
  3. Postponement replay (135096-135129).
  4. Endpoint emission: `emit_end`, `emit_point` (134628-134910).
  5. Pool dominance and replay (135283-135372).
- **Change.** A `struct PrepWalk` with the shared state as members and these as methods. Do piece 1 first: cold, no shared state.
  The field list is a hand-kept copy of `Plan`'s members; share one member table with the plan comparison code or drop the dump, whose investigation ("native209") is finished.
- **Also.** The step "new `AIEngine`, new `GameEngine`, context scope, apply" is written four times (135046-135051, 135104-135112, 135218-135223, 135361-135364). One helper `StepOnce(board, choice, last)` covers them.
- **Size.** Moves ~900 lines, deletes up to 190. **Play.** Byte-identical. **Risk.** Low for piece 1, medium for the rest (board capacities are
  read by an accounting path, per the comments at 134605 and 135028). **Effort** S for piece 1, L for all.

### TurnSolver_cpp_10-9. An `AIEngine` and a `GameEngine` are built for every step of the preparation walk (inefficiency, medium, unmeasured)
- **Evidence (READ).** 135046-135047 builds both for every child, and the postponement replay builds a pair per run tap (135104). `AIEngine`'s constructor
  takes a `MulliganProfile` by value and moves it (`AIEngine.cpp:1429`); `DefaultProfile()` makes a fresh one each time (`MulliganProfile.h:380`).
  The class has roughly 70 members (approximate grep of `AIEngine.h`).
- **Reach.** Only games where main preparation is live (134344's callers), so Triple Triad and the owned-stack decks. The code's own comments cite 14.4M replays in one call before a fold removed them.
- **Change.** Reuse one pair per `MainPreparationPlans` call, if `ApplyUpkeepResponseStep` leaves no state in them; the comment at 134607
  says each step has "its own fresh AIEngine", so check that first, or give the step a light response interface.
- **Play.** Should be byte-identical; the constructor also calls `SetSearchedPlay(true)` (`AIEngine.cpp:1434`), which must still hold.
- **Risk.** Medium until the reuse question is answered. **Effort** S to check, S-M to change. Profile first.

### TurnSolver_cpp_10-10. Four unpinned-decision censuses are copies of one (refactor, medium)
- **Evidence (READ).** `faceupcensus` (144121-144172), `crossinglandcensus` (~144182-144235), `shrinecensus` (~144240-144270) and
  `championcensus` (~144277-144306) each hold the same counters, the same classification and the same installer. A fifth, for Stoneforge-style tutors, sits at 143931-143961.
- **The classification is what matters.** These counters assert "searched-frame ... must be 0". The copies already differ: champion has no edge case (144284-144287 against 144248),
  and face-up tests the real game after the width while the others test it first.
- **Change.** `struct UnpinnedCensus { const char* tag; const char* flag; bool Classify(const GameState&); ... }` with one instance per axis.
  Keep the champion test accessor (144307) and `ArmChampionCensusForTest`.
- **Size.** Removes about 100 lines and makes the next axis a two-line addition. **Play.** Byte-identical. **Risk.** Low. **Effort** S.

### TurnSolver_cpp_10-11. Card names compared as strings inside the shared rollout (style, medium)
- **Evidence (READ).** 138930-138942 compares every cast in the plan with "Emrakul, the Aeons Torn" and "Ulamog, the Ceaseless Hunger", then passes three booleans to
  `ExtraTurnChainFinisherPlanAllowed`. Only the Extra Turns provider overrides it (`DecisionProviders.cpp:9781`).
- **Change.** Pass the plan to the hook and let the provider look at it. Deck knowledge then lives in the provider, where the project's rules put it,
  and `Emrakul` can be recognised by `cast_trigger_extra_turns`, which the loop at 138918 already uses.
- **Also there.** 138942 returns `max_turns + 1` without `leafeval::Publish(kInvalid)`. Every neighbouring exit publishes; the comment at 137035 relies on every return of a full run doing so.
  It is reached only in the chain trial, so I expect no effect today (INFERRED).
- **Size.** ~15 lines. **Play.** Byte-identical. **Risk.** Low. **Effort** S.

### TurnSolver_cpp_10-12. Two small helpers would remove the most repeated text in the rollout (style, medium)
- **Evidence (COUNTED).** `leafeval::Publish(leafeval::kInvalid)` appears on 20 lines of `SimulateToEndImplBody`, nearly always followed by `return`. The
  test `GradeNoWinEnabled() && (ForceNoWin() || ResolveProvider(state).GradesNoWinLeaf())` is written out at 138729, 139140, 139916, 140007 and 140060.
- **Change.** `NoWinReturn(max_turns)`, `WinReturn(state)` (which also copies `inf_life_turn`), and `GradesNoWinHere(state)`. An exit that forgets to publish then stands out, as in finding 11.
- **Size.** Removes about 40 lines. **Play.** Byte-identical. **Risk.** Low. **Effort** S.

### TurnSolver_cpp_10-13. Retire one-off instruments whose question is answered (dead-code, medium)
All are default off and change no play when off. No script or test names them (grep over `src test scripts tools`). Results are recorded where the note says so.

| Flag | Lines | Note |
|---|---|---|
| `MTG_ENUM_DUPCENSUS` | 132738-132807 (70) | sits inside the main-1 memo host and ends the process with `_Exit(0)`; result in `lfe-plan-fan-explosion.md:53` |
| `MTG_ENUM_MEMO_REFUSE_HITS` | 131404-131421 | built for one Hinata game (2026-11-11); no document names it |
| "Temporary diagnostic" nonconvergence witness | 14623-14663, 138570-138593, 138981-139083, 161668-161673 | `MTG_NONCONV_TRACE_SEED`, read in `AIEngine.cpp`; the rollout part is fixed to turn 4, depth 1; used in one Coin Flip hand-off, and 138251 shares the seed test |
| `MTG_TREE_REUSE_PROBE` | 135572-135688, 135778, 148806, 156043 | result in `cross-decision-tree-reuse.md` |
| `MTG_FSL_PASTCUT_PROBE` / `_VERIFY` | 141851-141901 and seven other sites | same document, line 165 |
| `MTG_OF_WAVE_PROBE` | 142668-142715, 149226-149256, 152612 | the wave it sized was adopted 2026-09-10 |
| `MTG_ESC_P2_MEAS` | 142633-142644, 148921, 157725-157735 | result in `sparse-heuristic-ladder.md:257` |
| `MTG_EXHAUST_PROBE` | 139431-139507 and nine other lines | result in `vampires-search-cost-2.md:84` |

- **Keep** the verifiers (`MTG_ENUM_MEMO_VERIFY`, `MTG_LEAF_VERIFY`, `MTG_LEAF_KILL_ONLY_VERIFY`, `MTG_PLAN_CACHE_COST_VERIFY`, the no-win verify): they check a standing contract.
  Keep `MTG_PLAN_REFUSE_MOD`: it is the only way to exercise pool refusals in a single game.
- **Before deleting the Coin Flip and ladder ones**, check no open branch still uses them.
- **Size.** Roughly 500 lines. **Play.** Byte-identical. **Risk.** Low. **Effort** S each.

### TurnSolver_cpp_10-14. Lossy label levers, default off (dead-code, low; needs a decision)
- **Evidence.** `MTG_LABEL_WAVES` (141236, one use at 150297): `analysis-Snow.md:490` "is lossy and stays OFF"; its own comment reports "no measurable wall". It is deletable.
- `MTG_LABEL_HORIZON` and its three settings (141162-141165; uses 141404, 158082-158277) is **not** dead: `test/label_horizon_ab.sh` drives it, and `boars-valueleaf-memory-2026-11-17.md:25`
  shows it finishing a stalled seed while moving 5 of 109 labels. Leave it for the USER.
- `MTG_LAZY_LEAF_BUDGETED` (142138) and `value_play.fit_gate` / `MTG_FIT_GATE_LADDER[_REM]` (142950) are prototypes with written findings and no adoption decision that I found. Ask before removing. Deck sidecars are not in the snapshot, so I could not check that no deck sets `fit_gate`.
- **Size.** About 40 lines for the first. **Play.** Byte-identical. **Effort** S.

### TurnSolver_cpp_10-15. Settled default-on switches whose old side can go (dead-code, medium)
- **Evidence.** Each is default ON with an `=0` that restores a known bug or a slower identical path. No test, script or per-job slot names them (grep over `src test scripts tools`):
  - Key holes: `MTG_PLAN_CACHE_ROUTE_KEY` (131624), `MTG_PLAN_CACHE_TRAITS_KEY` (131629), `MTG_ENUM_MEMO_HOSTTAG` (132598, 132884). `=0` brings back a wrong cache hit.
  - Preparation folds described as sound: `MTG_PREP_UNSPENT_TAP_FOLD`, `MTG_PREP_MANA_RUN_FOLD`, `MTG_PREP_POOL_DOMINANCE`, `MTG_PREP_KEEP_ENDPOINT_BOARD`, `MTG_PREP_STEAL_LAST_CHILD`, `MTG_PREP_EMIT_CUT` (134409-135338).
  - Storage: `MTG_PLAN_CACHE_STORED_PRICE`, `MTG_PB_LAZY_PREPARED_ACTIONS`, `MTG_PB_LAZY_LANDSEARCH_ACTIONS`, `MTG_PB_LAZY_ETBC_TWINS_EARLY`.
  - Extra-turn chain: `MTG_ET_FORCE_EARLY_LAND`, `MTG_ET_CHAIN_TRUE_D0`, `MTG_ET_ROLLOUT_TRUE_D0`, `MTG_ET_ROLLOUT_PRELAND`, `MTG_ET_CHAIN_WALK`.
- **Largest simplification.** Removing `MTG_PREP_POOL_DOMINANCE=0` deletes the inline emission and the 25-line board rebuild at 135206-135231, except that a decided game also takes that path, so keep a small branch for it.
- **Keep** the ones a unit test sets, such as `MTG_PLAN_CACHE_PERM_KEY`, `MTG_PLAN_CACHE_SCALAR_KEY` and `MTG_ORDER_SIG_TAP_BIND`, until the test is changed. The two preparation folds with test overrides (133291-133296) keep those overrides.
- **Size.** 16 flags, roughly 120 lines. **Play.** Byte-identical at the defaults. **Risk.** Low; it removes A/B controls, so do it after the related work is quiet. **Effort** S-M.

### TurnSolver_cpp_10-16. Comments that contradict the code (docs, low)
- 142071-142077: "DEFAULT OFF on top of that", followed by "DEFAULT ON since 2026-10-02", for `MTG_LAZY_LEAF`. The code is ON.
- 135211: names `MTG_PREP_POOL_FOLD=0`. The flag is `MTG_PREP_POOL_DOMINANCE`; the wrong name occurs nowhere else (grep of all .cpp/.h/.md).
- 135334-135337: main preparation is "TRIPLE-ONLY BY STRUCTURE", because the first test in `MainPreparationLive` "is triad_rules_observable". The first test is now `HasOwnedStackRules()` (133264), which is
  `triad_rules_observable || stack_rules_observable` (`GameState.h:490`), so other decks reach it. The conclusion drawn there, that no other deck shares the emission cost, should be re-checked.
- 137000-137018: `MTG_TT_NOWIN_CACHE` is introduced as "DEFAULT OFF" with 18 lines on why it does not pay. The same memo is now ON for every game: `NoWinLeafMemoArmed` (137686) returns `TTNoWinCacheOn() || UnbudgetedLeafMemoOn()`,
  and the second is default ON (`EngineFlags.h:3352`). So the flag does nothing unless `MTG_UNBUDGETED_LEAF_MEMO=0`. Delete it and its comment. The other flag's name, and the bullet at 137682 calling it an "UNBUDGETED-PLAY latch", are outdated too, as the comment inside the function says.
- 131120 and 131199: "UNSET = derived from RAM" against "0/unset = unbounded". Only an explicit 0 is unbounded.
- **Effort** S. No play change.

### TurnSolver_cpp_10-17. Small tidy-ups (style, low)
- 143081-143096: `RootOn` and `LookOn` are the same function for two flags, each reading its variable under both defaults. One helper, `ProviderDefaultFlag(name, slot, default)`, would do; the pattern is useful elsewhere.
- 140557-140604: `PlanCopySig` builds a string field by field. I did not trace whether it runs on a hot path; if it does, hash the fields instead.
- 133156-133157: `prepplymemo` defines its own `KeyHash` and `KeyEq`, while the rest of the range uses `TranspositionTable::KeyHash`.
- 144173: `FaceUpSearchedFrameUnpinnedForTest` has a declaration (`TurnSolver.h:3665`) and a body, and no caller. Its counter "must be 0" but nothing asserts it: add that test, as the champion axis has, or delete it.
- 134575: `s_pool_fold` only renames `s_pool_fold_env`.
- 135021 and 135045: the "borrowed" path runs only when a test sets the override to 1 (133298), and its comment says it "showed no useful timed gain". Delete the path, the counter and its test (about 20 lines).

## Checked and healthy
- **Pool accounting** (`plancache::Acquire` / `Release`): every clear I read in the two hosts releases first or alongside, and thread exit is covered.
- **Priced ledger** (`pledger`): long, but its rule is clearly written and the pins it restores are listed in one place.
- **Pool dominance**: the chain of larger pools cannot loop (strict increase), and "do nothing more" is always kept.
- **Doing nothing** is preserved at 134362, 134644 and in the preparation walk's budget cuts.
- **Budget cuts in the preparation walk** are inert at an unlimited budget, as the project rule requires.

## Coverage
- **Read closely, line by line:** 131114-131485, 131867-132000, 132130-132316, 132542-133053, 133110-133312, 134344-135374.
- **Read closely with comments removed:** 138561-139151, 139520-140087, 144089-144308.
- **Read in part:** 131632-131859 (the end), 135552-135575, 137000-137095, 138425-138541, 140557-140626, 141225-141243, 142070-142140, 142633-142685, 142940-142955, 143078-143122, 143560-143612, 143768-143802.
- **Outline and flag list only:** the rest, including `BuildSimKeyBase` (135916-136980), the lazy compaction helpers and their tests (133510-134343), `ObservedNativeBreakpointContext`, `kov`, `winlesscert`, the line cache (140627-141934), `p16`, `p18`, `HybridLearnedState`, and `BoundaryFan` (144869-145375). Finding nothing listed there means "not reviewed", not "clean".
- **Flags.** Every `EnvOn` / `EnvInt` / `getenv` in the range was listed and searched in `src test scripts tools docs`. Deck files are not in the snapshot.
- **Functions with no caller.** I counted every declared name in the range over `src test scripts tools` and checked the rare ones. One function has no caller (finding 17). The check cannot see a function whose name is shared with another.
