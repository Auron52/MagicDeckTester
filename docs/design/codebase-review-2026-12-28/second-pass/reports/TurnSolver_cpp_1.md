# TurnSolver.cpp, lines 1-14537

Read-only review of the snapshot. Nothing was built or run. All lines are `src/ai/TurnSolver.cpp` in the snapshot unless a file is named.
**READ** = seen in the code. **COUNTED** = a grep or script over the snapshot. **INFERRED** = my reasoning, not reproduced.
Line savings are estimates.

## What the region is

| Lines | Contents | State |
|---|---|---|
| 1-3606 | Includes, about 235 counter declarations, census namespaces, `RolloutStatsReporter` (2425-3480, 1,056 lines) and four other exit reporters | About 2,500 code lines, almost all diagnostics (item 5) |
| 3607-4760 | Main-2 land rules, plan sorting, plan text, pools, greedy-walk charge, decision budget scope | Mostly healthy; item 1 is here |
| 4760-5070 | `cachecharge`: pricing of plan-cache hits | Dense but coherent; item 6 |
| 5070-8220 | Breakpoint condemnation, lazy put-back lists, continuation cache statistics, new-only continuations | Most of the dead experiments (items 2, 3) |
| 8220-9526 | Kitty park loop, second-main gate, horizon leaf grading, `SolveSecondMainInSearch` | Items 2, 3, 9 |
| 9531-11019 | Devotion bounds, 13 order-domain tests, same-turn reducer credits | Items 4, 7, 8 |
| 11020-12911 | Walk cuts and bounds, metalcraft, sacrifice-fodder menu, credit switches | Skimmed only |
| 12914-14537 | Payability probes, memos, `SubsetPayableWithFiltersWalk` (391 lines), executor-order payability | Item 8 |

COUNTED: 5,003 of the 14,537 lines are whole-line comments. The region reads 186 distinct `MTG_*` names. No function in it is
without a caller (every function name, comments stripped, searched over `src`, `test`, `tools`, `scripts`), so the dead code here
is behind switches, not orphaned.

## Findings

### TurnSolver_cpp_1-1. The self-funding debit leaves three mana counts behind -- bug
- **READ.** `PermAbilityTapDebitOf` (4185-4204) computes the mana a "{cost}, {T}" ability removes by tapping its own source.
  `SubtractPoolClamped` (4208-4218) applies it. Both list eight fields by hand: the six colours, `wild`, `wild_c`.
  `ManaPool` also has `wild_phantom`, `wild_conv` and `snow_units` (`src/core/ManaPool.h:37, 46, 53`). They are never debited.
- **Effect (INFERRED from `CanPayFlat`).**
  - `snow_units`: line 113 requires `snow_pips <= min(snow_units, Total())`. A debited snow source still counts, so on a board
    mixing snow and other lands, an ability such as Scrying Sheets' `{1}{S}, {T}` can still price its `{S}` from itself.
    The payer then drops it. An all-snow board hides this, because `Total()` caps the count.
  - `wild_phantom`: line 107 subtracts it from the payable amount. If the tapped source was what fed an Arcum's Astrolabe, the wild
    unit goes and its phantom count stays. The amount is then too small and a payable plan can be **refused at any budget**.
- **Reach.** `SubtractPoolClamped` is called at 24827-24920, 59937-60463 and 75730-75731 (the subset walk).
- **Change.** Put `ManaPool::DebitFrom(full, without)` and `SubtractClamped` beside `AddPool`, covering every field, and delete the
  two hand lists. `PoolCredit` (`ManaPayment.cpp:8855`) is a third such list and omits the same three plus `wild_c`; decide
  deliberately whether its caller needs them. A unit test that fills every field and checks the debit prevents a repeat.
- **Lines** about 30 removed, 25 added. **Play** may move (Snow above all). **Risk** low. **Effort** S plus an A/B on Snow.

### TurnSolver_cpp_1-2. Rejected or withdrawn switches that can be deleted -- dead code
Each is default off, and its own comment or a design document records a verdict. Deleting them is byte-identical at default settings.
COUNTED: none of them is named under `test`, `scripts`, `tools` or `.claude` (whole-word grep).

| Switch | Read at | Verdict and where |
|---|---|---|
| `MTG_BP_VARIANT_FIRST` | 7016 | "REJECTED 2026-09-17: melira +0.36" (7018). Also frees `Plan::bp_sched`: 38795, 87553, 114109, 127990, 128267, 132437, 134844, 150124 and the last sort key at 3863 |
| `MTG_BP_NESTED_CANON_PLAYOUT` | 7028 | Stalled a smoke batch, 3 of 80 jobs in 11 min (7022-7027). Uses at 160370, 173379 |
| `MTG_BP_CONDEMN_TREASURE_SITE_POSITIVE` | 7128 | "MEASURED + REJECTED"; `breakpoint-condemnation-status.md:470` |
| `MTG_TREASURE_SITE_PROBE` | 7319 | "TEMPORARY DIAGNOSTIC" for the line above. Without both, `BpSiteAddedMana` needs no net-mana calculation |
| `MTG_BP_CONDEMN_LAND` | 8176, 8206 | "The rule is REJECTED", status document line 725. The reviewed land slots stay as data |
| `MTG_BP_CANDS_ORDER` | 6983 | "inert on averages", `greedy-continuation-deletion-route.md:336`. Uses at 165794, 165804 |
| `MTG_FS_PRE_STATE_SKIP` | 1314-1318, 20829, 151307 | "measured NEGATIVE", 1.0000x units, `snow-intractable-games.md` 6c |
| `MTG_LEAF_VALUE_RES`, `MTG_LEAF_TB_BOARD`, `_PERMS`, `_NONLAND` | 9195-9214 | "rejected, kept as instruments", `horizon-honest-leaf.md:254`. Also removes the board scan in `Quantity` (9310-9335) and one condition in each horizon fold (9363, 9381) |
| `MTG_LEAF_REDUCER_CREDIT` | 10421 | Turns 11 depth-0 wins into losses, `mana-affordability-arc-handoff.md:41` |
| `MTG_M2_SEARCH_DEPTH` | 9489 | Inert at caps 1 and 2, `antilife-main-phase-split.md:1504`. Keep the per-job `M2_CAP1` |
| `MTG_NO_M2_SOLVE` | 9398 | "TEMPORARY MEASUREMENT LEVER"; answered in `searched-second-main-unconditional.md:208` |
| `MTG_CCO_NONCREATURE_POOL` | 4079 and `ManaPayment.cpp` (`CcoNoncreaturePoolEnabled`) | "WITHDRAWN (user-directed)", 0.0000 over 6,600 games (4064-4078). 18 lines of comment for a branch that is off |
| `MTG_NO_STATE_REUSE`, `MTG_PAY_SCRATCH` | 1473, 1529 | Off arms of byte-identical storage reuse, 4.9-5.7% fewer instructions (1518-1521). `LoadPlanState` becomes an assignment |
| `MTG_BP_CONDEMN_DROP_MODE` 1-3 | 5540, 51174, 165229 | Mode 3 cost +26.99% against +25.76% for the shipped delete (5550). Read the status document from line 2040 before deleting |

- **Change.** One commit per row, also removing the slot in `HeuristicArm.h` and the counters printed for it.
- **Lines** roughly 500-700, comments included. **Risk** low. **Effort** M in total.

### TurnSolver_cpp_1-3. Switches that wait on the USER: do not delete, but close them
These look dead and are not. Each is a USER rule or a decision recorded as owed.

| Switch | What is owed |
|---|---|
| `MTG_CAND_DEDUP` (946) | Skips a candidate whose resulting state a sibling already reached. Measured on smoke and regression: 0 slower, 12 faster (888-890); Snow -2.7% to -5.8% units, -10.6% to -12.4% rollouts. Left off because time did not fall. The later ruling of 2026-10-01 ("collapse wasted search unconditionally ... judge on work removed and soundness") points to **on**. `per-decision-work-census.md:544` calls it a user decision. **Recommend: re-measure, then adopt** |
| `MTG_RESCUE_TAP_SOURCE` (12340) | `handoff-snow-tierpool-2026-11-14.md:93`: adoption is the USER's call after a re-test |
| `MTG_EQUIP_DS_GATE_CASTS` (11772) | Every measured cell better together with `MTG_EQUIP_DS_SWING_FIRST` (11755-11757); `kitty-one-host-rootcause.md:302` asks |
| `MTG_FOLD_LAND_ORDER` (4342) | `mazes-end-work-queue.md:35`: "decision owed" |
| `MTG_BP_NEW_ONLY_DEMOTE` (7800) | "DEFAULT OFF WHILE THE USER DECIDES" (7793) |
| `MTG_KE_PARK` (8275), `MTG_EQUIP_MINPOWER_LAST` (8269) | The USER's own Kitty rules. Measured: park changes 0 of 300 games; the other has no play effect and costs 0.3% (`analysis-Kitty Equipment.md:1062-1063`). Dropping the park frees about 150 lines (8223-8265, 8319-8591) and tests in both walkers (57544, 77349, 104731) |
| `MTG_BP_CONDEMN_ACTIVATION` (7524), `_NEWOPT_BYNAME` (7531), `_ALLPATHS` (5459) | Built from USER rules. The first is play-identical (`snow-breakpoint-degeneracy.md:510`). Mode 2 of it is, by its own comment, not the USER's rule and can go now |

- **Effort** S to put to the USER; each answer then deletes one side. **Play**: adopting any of them may move play.

### TurnSolver_cpp_1-4. One 13-part test written out twice, and three meanings of "cost reducer" -- refactor
- **READ.** "Does this line belong to the order search?" is a chain of 13 calls at **17558-17571** (joined by `||`) and again,
  negated, at **18004-18016**. Each test is a separate function in 9886-10109 plus `SpellReducerOrderDomain` (10855) and rescans
  the same selection. A rule added to one chain only makes the two sites disagree about which lines are payable.
- **READ.** "Is a cost reducer" exists three ways. `IsSpellReducerDef` (10843) requires `reduces_spell_subtype_amount > 0` for a
  card that chooses a creature type. `RitualReducerOrderDomain` (10018-10019) and `FleshbagReducerOrderDomain` (10102-10106) do
  not, so a type-choosing card that reduces nothing counts there.
- **Change.** One `NeedsOrderSearch(state, acts, order)` called by both sites, taking the haste flag as an argument. Then let it make
  one pass that gathers facts per cast, and use `IsSpellReducerDef` everywhere.
- **Lines** about 25 removed at once, 120 after merging the scans. **Play**: the shared function is byte-identical; the common reducer
  test narrows a search domain and may move play, so land it separately. **Risk** low. **Effort** S, then M.

### TurnSolver_cpp_1-5. Move the diagnostics out of the top of the file -- refactor
- **COUNTED.** Lines 1-3606 hold about 2,500 code lines before the first search function, including 235 lines declaring
  `std::atomic<long long> g_...`. The whole file has 1,546 `fetch_add` sites. A counter is declared here, printed 1,000-3,000 lines
  later, and incremented up to 170,000 lines away; several comments exist only to explain that distance (1258, 1312, 1352, 7834).
- **Change, in order.**
  1. Move `RolloutStatsReporter` and its four neighbours (2425-3606) into `TurnSolverStats.inc`, included in place. Byte-identical.
  2. Split its single 1,050-line destructor into one function per block (`PrintBfCensus`, `PrintCondemn`, `PrintEmulatedLadder`, ...).
  3. Give new counters one table of name, counter and group, so declaring one also prints it. The file records a counter that was
     never printed (`snow-intractable-games.md`, trap 2).
- This is a cheaper first cut than the four seams in `search.md` item 7, and does not change them.
- **Lines** 1,180 moved. **Risk** very low. **Effort** S for step 1, M for the rest.

### TurnSolver_cpp_1-6. Shared counters written on hot paths even when nobody reads them -- inefficiency
- **READ.** Most counters test `s_rollout_stats` first. These do not, and write one process-wide value from every worker thread:
  - `leafeval::Publish` (9257-9262), once per graded leaf; landfall recorded 17,898,674 in one game (`landfall-perf.md:202`).
    `g_ties`, `g_life_ties` and `g_flips` at 161728-161732 beside it. They are neighbours in memory (9239-9242).
  - `cachecharge`: `g_computations`, `g_charging`, `g_unstorable` (4906-4908), `g_hits_refused`, `g_hits_replayed`, `g_replays`,
    `g_units_replayed` (5029-5052): every plan-cache store and hit.
  - `castdom::PayStore::Payable` `g_asked` (14228), once per payment question.
- **Why it may matter (INFERRED).** Threads writing one cache line slow each other. The first review leaves open why 12 threads do only
  about 2.5x the work of one (README section 3, item 2). This is a cheap candidate to rule out, not a claimed cause.
- **Change.** Gate them on their existing print switches, or count per thread and add up at game end.
  The `[leaf-eval]` line then appears only on request; today it prints whenever a leaf was graded.
- **Lines** about 15 touched. **Play** byte-identical. **Risk** none beyond a missing log line. **Effort** S.
- **Verify.** Same batch at 1 and 12 threads, before and after, on a quiet machine.

### TurnSolver_cpp_1-7. Two provider names and two card names inside the engine -- style
- **COUNTED.** 27 `strcmp(...Name()...)` tests in the file, two in this region.
- **READ.** `LandAuraOrderDomain` (9922) is on only for "SeaCreatures". `BeastsLordReducerOrderDomain` (9975) is on only for "Beasts"
  and compares against "Kaheera, the Orphanguard" and "Krosan Warchief" (9981-9982). A new deck with the same cards does not get
  the rule, and renaming a provider turns it off without an error. `providers.md` reports the same shape at 66222.
- **Change.** Provider hooks, as `PostCombatCannotKillOptIn` already does. For Beasts, test parameters: a creature-type lord and
  `IsSpellReducerDef`. Check first whether `SpellReducerOrderDomain`, which is general, already covers the Beasts case.
- **Lines** about 20. **Play** byte-identical with hooks set for those two decks. **Risk** low. **Effort** S.

### TurnSolver_cpp_1-8. Payment probes: one avoidable copy and one 391-line function -- inefficiency, refactor
- **Copy, READ.** `SubsetPayableAsExecutedImpl` (14289) starts by copying every selected `Action` into a new vector. An `Action` is
  480 bytes (`TurnSolver.h:368`) and owns strings. `castdom::PayStore::Payable` (14218-14227) already holds exactly that vector and
  passes the identity selection, so this caller copies the whole list for nothing. The copy is changed only when the line has a
  Forbidden Orchard tap. **Change:** an overload taking a ready `const std::vector<Action>&`, copying only in that branch.
- **Function, READ.** `SubsetPayableWithFiltersWalk` (13608-13998) does five jobs: board setup, land-growth detection, choosing the
  order, paying each cast, and placing the result. It places a permanent in five blocks (13915, 13927, 13936, 13960, 13985); the
  second and third differ only in which card they store. **Change:** extract `DetectLandGrowth`, `WalkOrder`, `PayWalkCast`
  and one `PushWalkPermanent(cp, card)`.
- The last helper is also where the known unnumbered-permanent fix (`mana.md` item 1) should go, once instead of five times.
- **Lines** about 40 removed. **Play** byte-identical. **Risk** low, but on a hot path: compare instruction counts. **Effort** S for the
  copy, M for the split. Coordinate with payment step 2.

### TurnSolver_cpp_1-9. Comments that state the wrong default or the wrong decks -- docs
READ, each checked against the code next to it.

| Line | Says | Code |
|---|---|---|
| 6992 | `MTG_BP_NODE_HOST2` "Default OFF" | on (6995) |
| 7008 | `MTG_BP_NESTED_CANON` "Default OFF; measured as an arm" | on (7011) |
| 7048 | `MTG_BP_BASE_CANON` "default 0 = off" | 1 (7059) |
| 5546 | `MTG_BP_CONDEMN_NOWIN_TRUNC` "DEFAULT ON = the shipped behaviour" | off (5618); corrected only 40 lines later |
| 5300-5306 | Breakpoint condemnation is live "nowhere by default"; `MTG_KE_CONDEMN` is off | on for Kitty and Snow (`DecisionProviders.h:3120, 3839`) |
| 7434-7437 | "Inert for the suite as it stands" | same |
| 8310-8311 | Kitty "is not in the regression tiers" | it is (`test/regression_cases.sh:63`) |
| 9120 | Horizon-honest leaf "all DEFAULT OFF -> byte-identical" | `MTG_LEAF_GRADE_NOWIN` on (9181) |
| 9178 | No deck opts out of leaf grading | Snow does (`DecisionProviders.h:3634`), so `MTG_LEAF_NOWIN_FORCE` is not dead |
| 8601 | Second-main gate is "two int compares, no scan" | `SecondMainUnproductive` (8629-8783) makes six pending checks and scans the hand and battlefield |

- Two comments sit on the wrong code. 7444-7475 explains `MTG_BP_CONDEMN_NEWOPT_BYNAME` but precedes
  `BpActivationAbilityUnambiguous`; its function is at 7531. 8258-8268 mixes the park and O-Naginata rules above one function.
- **Why it matters.** A reader deciding what is live would conclude the opposite for three search switches.
- **Change.** Correct these, and add a script that compares "default on/off" in the comment above each `EnvOn` with its argument.
  A rough version found the first three; it also gave about ten false hits, so it should warn, not fail.
- **Play** byte-identical. **Effort** S.

### TurnSolver_cpp_1-10. A third of the region is history; keep the rule, move the story -- docs
- **COUNTED.** 5,003 comment lines of 14,537. Examples: 60 lines above the two-line `CandDedupOn` (880-938) and 24 more on a deleted
  variant (951-975); 68 above `BpCondemnTailExemptEnabled` (5142-5208); 76 above `BpCondemnNoWinTrunc` (5545-5615);
  60 inside `SolveSecondMainInSearch` (9425-9486), which itself has about 60 lines of code.
- **Cost.** Item 9 is the result: corrections are appended below the old claim instead of replacing it.
- **Change.** At each switch keep at most eight lines: what it does, why it is sound, its default, the date, the document. Move the rest
  to that document. Keep every USER quote that states a rule. Do it as each switch is touched, not as one sweep.
- **Lines** perhaps 2,500 over time. **Play** byte-identical. **Risk** losing a warning, so move text rather than delete it. **Effort** M.

### TurnSolver_cpp_1-11. Three copies of the "what mana do I have" loop -- refactor
- **READ.** `BuildNonCreaturePool` (4083-4139), `AvailableManaPool` (`ManaPayment.cpp:8732`) and `AvailableManaPoolNoAttackers` (8776)
  repeat one loop. The comments record a rule that reached two copies and missed this one (4103-4110, the Treasure case), and
  another says "keep the two loops in lockstep". They have drifted harmlessly: the third lacks the `LandAuraMemoScope` the others
  open, so it recomputes each land's Aura answer.
- **Change.** One internal builder with three options: skip a source, exclude creature-only mana, exclude attackers.
- **Lines** about 70 removed. **Play** byte-identical. **Risk** low; compare instruction counts, since this is hot. **Effort** S-M.

### TurnSolver_cpp_1-12. Two devotion bounds that are one algorithm -- refactor
- **READ.** `DevotionGrowthBoundPrePaid` (9729-9801) and `DevotionGrowthBoundSpwf` (9816-9880) share the feed scan, the per-colour
  greedy fill and the sort. A comment-free diff shows the real differences are the weight of each cast (coloured pips or whole bill)
  and the starting bound.
- **Change.** One `DevotionFillBound(dev, weight, n, cap, start)` for the shared fill, with each caller keeping its own early exits.
- **Lines** about 35. **Play** byte-identical. **Risk** low if the exits stay separate. **Effort** S.

### TurnSolver_cpp_1-13. Small consistency items -- style
- `MTG_NO_COST_TRICKS` (10401) uses `getenv` and compares with "1", so `=true` is ignored. Use `!EnvOn(...)`.
- `MTG_NO_M2_PRODUCTIVE` and `MTG_M2_PRODUCTIVE` (8631-8632) are two switches for one three-way setting.
- `MTG_ROOT_PUTBACK_WAVE`, `_WAVE6` and `_WAVE_W` (2229-2237) are three switches for one number; a numeric per-job value replaces them.
- `a.def ? a.def : CardDatabase::Instance().LookupInterned(a.card_name)` appears 10 times here and about 195 times in the file.
  Add `Action::Def()`.
- `BpNewOnlyActive(const GameState&)` (7764) ignores its argument and only forwards. `CountLands` (4141) has an unused `ap`.
- `MTG_NO_MOVE_ORDER`, `MTG_LEGACY_SHROUD` and `MTG_NO_HASTE_DORK_CREDIT` keep old behaviour behind negative names. The shroud one
  restores a known rules error and can go.
- **Lines** about 40, plus the 195 mechanical edits. **Play** byte-identical. **Effort** S.

## Healthy; leave alone
- `cachecharge` (4760-5055): complicated, but the reasons are stated and each condition is used.
- `StableSortPlans`, `AnytimeStop`, `DecisionBudgetScope`, the route tape and `PayScratch`: small, clear and scoped safely.
- The horizon folds (9356-9384): each states why it is an identity and stands down when that fails.
- The greedy boundary in `SolveSecondMainInSearch`: greedy only at depth 0 or below, as the rule requires.

## Suggested order
1. Item 1 (a likely bug), then 6 and 9: small, and they make later measurements and reading more trustworthy.
2. Item 3: put the open switches to the USER.
3. Items 2, 4 (first half), 5 (first step) and 13: byte-identical clean-up.
4. Items 8, 11 and 12 with the payment work. Item 10 as code is touched.

## Coverage
- **Outlined by script:** every function and block in the range, with caller counts for functions and file-level variables.
- **Read closely:** 1-345, 560-700, 878-1780, 3606-4755, 4755-5700 (a few gaps), 6950-7860, 8206-8345, 8522-8800, 9120-9526, 9886-10109,
  10837-10905, 13608-13998, 14205-14357; the pool builders in `ManaPayment.cpp`.
- **Skimmed (names, sizes, switches only):** 1780-3606 (reporter: first 130 and last 40 lines read), 5700-6950 (lazy put-back lists and
  cache statistics), 7860-8206, 8800-9120, 9531-9880 (9729-9880 compared by diff).
- **Not reached:** the bodies of 10111-10836, 10910-12911 (walk cuts, metalcraft, sacrifice-fodder menu, reveal costs), 12914-13606 (supply
  gate, payment memos) and 14357-14537. Item 2 therefore covers only switches whose verdict was found, not every settled one.
- **Not verified by a run:** everything. The effect of item 1 and the speed effect of item 6 are inferences.
