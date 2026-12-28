# Check of architecture.md

Snapshot `build/scratch/review2/tree`. Read only; nothing compiled or run. I rebuilt the include graph, the churn table, a
top-level entity scan and the name counts with my own scripts, then read the code behind each claim.

**Overall:** the counts are reliable. The include graph (31 engine `.cpp`, 434 tests, 24/18/16/18/25/20/22/11) and the churn table
(557 commits, 10.8 rebuilt per commit, 245 at 15+, 415/288, 1,220/355/354/188/101/141/22/20) reproduce **exactly**.
The errors are in the change recipes: four steps would not work as written (2, 8, 9, 11).

| Id | Verdict | One line |
|---|---|---|
| 1 | confirmed, details corrected | engine uses about 60 names, not 15; hash equality is likely, not certain |
| 2 | corrected | more whole-array and slot-order readers; gaps in the slot space abort at startup |
| 3 | confirmed, range corrected | the block starts at :167521, not :167376 |
| 4 | confirmed, details corrected | 15 engine files gain; the test edit is optional |
| 5 | confirmed | totals agree; per-deck "shared" counts are low |
| 6 | confirmed | |
| 7 | confirmed, stage B corrected | `KeepModel.cpp` needs board functions too |
| 8 | corrected | `AIEngine.h` needs nested types other than `Plan` |
| 9 | corrected | the four moves do not break the cycle |
| 10 | confirmed | |
| 11 | confirmed dead; proof and history corrected | the binary changes; the ACQ_DIG question is answered |
| 12 | confirmed | |

## 1. Provider header split: confirmed
- Only `GoldFishRunner.cpp` (:75, :107, :199, :209) names a deck class. I count 248 of 434 tests, against 254. Same conclusion.
- "About 15 functions" is low. Outside `DecisionProviders.*`, about 60 header names declared after `GenericProvider` are used, most
  only by `TurnSolver.cpp` (the `EdfCombo*`, `EquipRoute*`, `AlchemistCombo*`, `CoinRoute*`, `EotHold*`, `Cert*` groups,
  :7678-7818). All must be in `ProviderAccess.h`.
- Two small classes must go with them: `IdealOrderSuppressScope` (:7518, `ManaPayment.cpp:5553`) and `ManlandReserveReleaseScope`
  (:7549, `TurnSolver.cpp:91088`). `GoldFishRunner.cpp` keeps the full header.
- Equal SHA-256 is plausible but not promised: moving inline functions and `thread_local`s changes declaration order. The report's own
  rule ("a different hash must be explained") covers it.

## 2. Lever blocks: evidence confirmed, recipe corrected
Ownership reproduces exactly: 1,229 slots, 607 / 306 / 28 in one `.cpp`, 14 in several files. **The trap list is incomplete:**
- **Startup abort.** `ValidateHeuristicArmNames` (`FlagRegistry.cpp:39-54`) walks `0..COUNT` and calls `std::abort()` when `Name(i)` is
  null. `SlotOf` calls `strcmp(Name(i), name)` on the same range. Fixed-capacity blocks leave unused slots, so both must walk used
  ranges only. As written, the design aborts at startup.
- **`BpEnumBuildKey` (`TurnSolver.cpp:164587-164600`)** is not in the "five places". It does `memcmp` over the whole arm for every key
  and has a cached fold because the loop was once 1.8% of a game. 2,048 bytes instead of 1,229 makes that compare longer.
- **Order dependence:** `GameEngine.cpp:262` prints slots from `PD_SECOND_MAIN` to `COUNT`. Diagnostic only, but it stops meaning anything.
- `heurarm::Slot` is a type in about 15 test helpers and at `DecisionProviders.cpp:12330`. Keep `using Slot = int;`.
- Slots read in `EngineFlags.h` (159) and `SpellEffects.h` (69) stay in widely included headers. The report's 101 of 107 concerns last
  month's commits, not all levers.

## 3. LineCheck.cpp: confirmed, wrong start line
- :167376 is inside `BpCanonFront` (:167351-167518), a **search** memo using `pledger`, `bpcanon` and `BpEnumBuildKey`. Cutting there
  splits a function. The block starts at **:167521** (forward declaration of `SubChoiceHostLabel`) and ends at :172239: 4,719 lines.
- From there the imports are exactly the nine helpers named, plus `TapForCostDirect`. The only export is `LineSummaryOfPlan`.
- `CheckLine` is called only from `main.cpp` (:8389, :12720, :12721, :13130) and tests.
- `EffectiveCost` and `PlayLandByName` have several `static` forward declarations (:14261, :14713; :72317, :78182). Change all, and
  move the default arguments to the header.

## 4. json_fwd: confirmed
- Three `nlohmann` lines in the header; v3.11.3 ships `json_fwd.hpp`.
- The gain is 15 engine files, not about 20. The other 10 that include `CardDatabase.h` get the full library anyway.
- `test_placeholder_reads.cpp` already gets it through `ai/MulliganProfileIO.h`, so that edit is tidiness, not a requirement.

## 5. Provider files: confirmed
- My count: 1,342 helpers (19,529 lines) reached by one class, 110 (1,886) by several, 509 (8,484) by none. Agrees within 10%.
- Class + private lines agree (Cyclone 2,356, Maze's End 1,831, Fungus 1,363, Niv-Mizzet 788).
- The per-deck "Shared" column looks like direct use. Following calls I get more: Cyclone 25, Maze's End 18, Shades 15, Stompy 13,
  Niv-Mizzet 3. The first step (`ProviderCommon`) covers these, so the order still holds. "Niv-Mizzet needs 0" does not.

## 6. Four functions: confirmed
Line counts match exactly (16,063 / 11,341 / 9,798 / 7,885). I count 236 / 254 / 185 / 537 local names and 1,108 in the union. File
variables: 447 `thread_local`, as reported.

## 7. SpellEffects.h: confirmed, stage B corrected
- 1,954 functions and 54,731 lines against 1,949 and 54,480.
- Stage C direction holds. Counting only direct single users, I get 79 functions for `TurnSolver.cpp`, 12 for `DecisionProviders.cpp`, 15 for
  `SpellEffects.cpp`, 10 for `ManaPayment.cpp`, 4 for `Combat.cpp`. The report's larger numbers include chains, so a helper must move
  **with** its caller: `SamePlanLandTapMirrorCredit` is called at `SpellEffects.h:53298`, not from `TurnSolver.cpp`.
- **Stage B:** `KeepModel.cpp` also uses `CombatPowerOf`, `EffectiveProducesInHand`, `LandFaceDefOf`, `CanTapNow`,
  `ProjectedEntryCdaPower/Toughness` and `UnconditionalProduces`. A small `ZoneCard.h` is not enough for it.
  `KeepModelTrainer.cpp` and `BatchRunner.cpp` are fine, and neither gets the header by another route.
- Line references: `:149, :155` are lines of `SpellEffects.h` (the uses are `KeepModelTrainer.cpp:191, :195`); the `BatchRunner.cpp` counters
  are at :2657 and :3062-3066, not :2054-2056.

## 8. Action and Plan: corrected
- `Plan` uses only `PreTap`, `OrchardCollectionPrefixRef` and `MainSetupPrefixRef` from the class, so it can move with those two. This
  answers the report's open question. `Action` uses no nested type; `ContPins` and `LineHoldStamp` are file-level.
- 213 of 341 static members are named only in `TurnSolver.*` and tests, 58 in no test. Agrees.
- **But `AIEngine.h` does not need only `Action`, `Plan` and `PreTap`.** It declares members with `TurnSolver::PhasePlan`,
  `ObservedContinuation` and `ObservedPhase` (:438-445). Those must move too, or it keeps `TurnSolver.h`.
- Files that would still include `TurnSolver.h`: 9 of 20 if all three headers drop it (the best case), 15 if
  `AIEngine.h` keeps it. "Up to 188 a month" is the ceiling for never touching the header, not the gain.

## 9. core -> ai cycle: corrected
- **The four moves leave `SpellEffects.h:31` -> `ai/EngineFlags.h`.** `SpellEffects.h` uses about two dozen of its readers
  (`AutoLineGenericOn` :1846, `FireblastFloatOn` :34313, `DoublerAfterExaltedOn` :40085, `BounceUserRuleOn` :63965). The proposed check
  "no `core/*.h` includes `ai/`" would fail. A fifth move is needed: the flags `core` reads go to a `core` flags header.
- `FreeTurns.h` uses **five** readers, not one: `FreeTurnsOn` (:64), `FreeTurnSireFairOn` (:166), `FreeTurnHurdlesOn` (:460),
  `OppOpeningBounceBasicOn` (:462) and `OppSpawnNeedsLandEnv`. It also includes `SpellEffects.h`, so dropping its own include saves nothing.
- `FreeTurnHurdlesOn` calls `FreeTurnsOn`, which reads a lever and a `GameLogger.h` switch. They move together.
- The target `cards <- core` is also broken today: `cards/CardDatabase.h` includes `core/Card.h`. The report does not mention it.
- `UpkeepPriority.h` (four `.cpp` users) and the `DamageEvents.h` claim are right.

## 10. Path-dependent checks: confirmed
All rows read and correct. `carry_sites_unchanged` (`deck_compare.py:581`) compares counts and sweeps the tree. `TurnSolver.cpp` has 11 sites
against 3 registered, and eight unlisted files have calls, so it always refuses. The remedy is a written argument per new site; the script says
not to just raise the count.

## 11. Dead functions: all 26 confirmed dead; three corrections
Whole-snapshot `grep -w` including tests, scripts, tools and `cards.json`: no caller for any of them.
1. **"Same SHA-256" is wrong for this step.** `cmake/FlagRegistry.cmake` collects every quoted `"MTG_..."` under `src/` into
   `kKnownMtgFlags`, which is linked into `mtg`. Deleting the readers removes `MTG_ACQ_DIG` and `MTG_M2_FIXPOINT_CAP` from it, and
   deleting the four slots changes the arm's size. Play is unchanged; the hash is not. Land the 18 non-flag functions with the hash proof
   and the 8 flag readers separately with smoke.
2. **Delete the slots with the readers.** `EXEC_SITE8_CONT_INLINE`, `DRAW_HELD_DROP_REPLAY`, `EXEC_PUT_DEFERRED` and
   `EXEC_CLEAN_BP_DEFERRED` are in both lists of `HeuristicArm.h`. If only the readers go, manifests still accept the names silently.
3. **The ACQ_DIG question is answered: replaced, not lost.** All five default-ON readers were called only by the old executor in
   `AIEngine::TakeTurn`. `origin/feature/control-mode` still has those calls (`AIEngine.cpp:7009, 7626, 10267, 10480, 10627, 10723`).
   The "one applier" work deleted that executor (`docs/design/handoff-one-applier-to-codex-2026-12-22.md`, step 4). Successors:
   - ETB dig: site 10 through `MTG_BP_ETB_DIG`, default ON; `TurnSolver.cpp:92948` says "SUPERSEDED". The depth-0 runner has the inline
     breakpoint (`live_d0_inline_arm`, :88611).
   - Held land drop: `AIEngine.cpp:5913` and :6647 now do it unconditionally.
   - The other three kept the executor in step with the rollout; there is now one applier.

   This comes from code and documents, not a run. **Tell the control-mode branch before deleting:** it still calls five of them.

## 12. Test precompiled header: confirmed
246 of 557 commits touch the closure (128,015 lines; I count 52 headers, not 53), 152 without the two headers. The gain needs 1 and 2 first.

## Migration table
- Step 3 (item 11) cannot use the hash proof as a whole; see above.
- Step 6 needs the extra moves in 8 and 9 to reach the stated layout.
- "Steps 1-4 are worth doing even if nothing else is" holds: items 4, 1, 11 and 3 have the best return for the risk.
- Nothing here breaks a project rule. Items 2, 5 and 6 build on the first review's providers 7, 8 and search 7 with new counts.
