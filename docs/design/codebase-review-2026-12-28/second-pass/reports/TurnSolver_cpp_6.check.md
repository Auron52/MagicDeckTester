# Check of TurnSolver_cpp_6.md

All 14 findings were checked by reading the snapshot. Nothing was built or run. Lines are `src/ai/TurnSolver.cpp` unless a file is named.
None repeats the first review. Finding 4 extends mana 8 and says so; finding 8 fits the method in providers 5.

| Id | Verdict | Main point |
|---|---|---|
| 1 | corrected | Two of the three rules match one exact board; the third is looser. Unit tests pin at least two |
| 2 | confirmed | Step (c) will save less than claimed |
| 3 | corrected | Refactor good. **Drop the "add a life test" advice** |
| 4 | corrected | More copies than seven, and the two "best so far" halves differ in a second way (float) |
| 5 | confirmed | |
| 6 | confirmed | |
| 7 | confirmed | USER's decision |
| 8 | corrected | `MTG_PREPAY_PRODUCER`: only the flag and its test go, **not the path after it** |
| 9 | corrected | All duplicates real, but `route_win_j` cannot simply be computed unconditionally |
| 10 | corrected | Fix valid; **both stated effects are wrong** |
| 11 | corrected | Costs real but smaller than stated |
| 12 | confirmed | |
| 13 | corrected | **`MTG_TAPDBG=0` does not turn the trace on** |
| 14 | confirmed | |

## Details

**1.** The three blocks are at 80597-80677 as described, and the count of 19 in `ManaPayment.cpp` and 77 `MTG_WF_*` names both reproduce.
- The first two rules require `!other` and exact counts. The third (80655-80677) needs `skerries >= 2`, a Bloom and a Vents, and allows any other permanents. It is a small class of boards, not one.
- `test/unit/test_worldfire.cpp:376-411` and `:414` on test the Mystical and Halberdier rules through `BatchPrepayMainCasts` and read their flags. Keep these tests through the move to a hook; the general rule must still pass them.
- This file has further engine checks for the same provider name: 44613, 80489, 81293, 107532-107996 (eight), 117306, 117341. 80489 and 81293 concern the mana oracle's audit route, not play, so they do not belong in the hook.

**2.** I read both rule lists in full (75268-75391 and 105336-105468). They call the same functions in nearly the same order.
Differences a shared function must carry as parameters:
- `SubsetWastesAccelerant`: the greedy passes the storm-hold flag; the search passes false, `search_branch_list=true` and a reducer context. Deliberate, per the comment.
- `SubsetHasUncastHasteRider`: greedy only. `LodgeUntapDeadInSelection`: search only.
- Odometer test: `fold_from_odometer` against `fold_from_odometer || !sat_bypass` (four rules).
- `SubsetHasShroudBlockedAura`: search passes `dest_aura_ordered=true`.
- Idle equip move: `EquipInertFoldGreedyOn()` against `EquipInertFoldOn()`.
- The duplicate-source rule: site number and counters.

I saw no unexplained difference in the rule list. The credits differ more: the search's affinity credit is gated on `CostTricksEnabled()` (105966), its ritual-colour test has `exec_feas` rescues (107004), and its mint credit adds the fresh-spend axis.
So (a) and (b) are sound; treat "removes about 250 lines" as an upper limit.

**3.** The seven save/restore pairs are real and copy the same five variables. Correct two things.
- **The life test.** `OpponentHasLost` (`src/core/GameState.h:2772`) already returns false if we lost by a failed draw, and, when `own_death_live` is set, if our life is 0 or less. For decks without that model it deliberately ignores our life.
  So the cuts without a separate test follow the engine's own rule for a win. The extra tests in the storm and unprojected Displacer cuts are stricter than that rule. Do not add the test elsewhere as a bug fix.
- The board-lethal cut (76874-76895) restores only when `consider` projected a win and the check refused it. Otherwise it leaves `best` pre-seeded, on purpose. A shared helper needs that as an option, as well as the equip route's `keep_route`.

**4.** All seven rollbacks contain the same six statements, graveyard included. Corrections:
- There are further hand-written copies in the same function: the stage-2 check (about 82553), `rest_first_ok` (82564-82593) and its caller (82704-82716). They save and restore energy always and do **not** touch floating mana.
- The two "best so far" halves differ in **two** respects, not one. Besides energy, 82639-82690 never saves the float: `restore_st()` puts back the original float first. 82890-82949 saves and restores `best_fm`.
- So one object that always restores everything is not automatically byte-identical. Give it explicit options for float and energy, or show that each difference has no effect.

**5.** Function limits agree with the code (74495-78125, 80455-83783; `consider` starts at 75155). The advice extends search 7 without repeating it. Its warning about speed is right.

**6.** `CanonSubsetMaskLess` equals `mask < best_mask` for indices 0-31. I checked the cases by hand: both sets non-empty, index 31 in one or both, empty best with mask 0, and the `INT_MAX` sentinel.
The only other reader of `mask` in `consider` is the verdict-cache key (75487), and the cache is armed only for 32 candidates or fewer (77754). The project uses C++20 (`CMakeLists.txt:17`), so `1 << 31` is defined and only `j >= 32` is undefined, as the report says.
The comparator runs only on an exact tie, so it adds no real cost.

**7.** Default off. A whole-snapshot grep finds the flag only here and in the backlog document. The block returns before grouping, auto-equip and the folds; the short cuts above it still run. The backlog's rule makes this the USER's call.

**8.** Grep results reproduce for every flag in the table.
- **`MTG_PREPAY_PRODUCER`:** the flag is read once, at 80912, inside `if (producer && !etb_treasure_only && !conversion_only)`. Treasure makers, credited land-puts and colour converters pass that test by default and continue through the same code. Delete the flag and make the decline unconditional: about 3 lines and some comment. **Deleting "the path past 80912" would change play.**
- `MTG_BP_PREFIX_PREPAY`: "REJECTED" confirmed in `bp-node-partition.md:320-343`. Deletable.
- `MTG_BP_NODE_D0ONLY`: the document's words are that the affordable form "does not exist as a quality improvement once its NGC is removed", and "no validated adoption candidate". Deletable, with the script arms.
- `MTG_LOTUS_PREFIX`: also set by `scripts/attic/dragonstorm_keepgen.sh:39`. Not deletable, agreed.
- `MTG_GREEDY_ORCHARD_FLAT_FOLD` has a per-job slot (`HeuristicArm.h:2494`), so removing it also removes an enum entry.

**9.** `diff -w` confirms the 73813 pair is identical apart from indentation. The body-value, reducer, source-list, hazard and `flex` pairs are equivalent as described.
- **`route_win_j`:** its sign also controls behaviour at 76289, 76479, 76771 and 77587. Filling it when `MTG_SOLVE_VERIFIED_WIN` is off would break that lever's off arm. Use a second variable (`win_route_idx`) for the search and keep `route_win_j` behind the lever.

**10.** The six hand-written sums exist and the helpers are the right replacement. The explanation is wrong.
- **Not free.** `Card.h:257-267` states that a hybrid symbol's first colour is already counted in the plain colour fields. A field-by-field sum therefore charges it as that first colour. The error is too strict (it can refuse a payable line), never too generous.
- **At 76381** the subtraction does remove the symbol's cost, because it is in the plain fields. What stays is the "may be paid in the second colour" note. `CanPay` accepts if any assignment works, and the plain one is still correct. So the left-over note can only make the reduced bill look **easier**: a red symbol of another spell could be read as payable with green.
  The possible error is a Manamorphose wrongly called surplus and its plan rejected, not a wasted one kept.
- COUNTED in `cards.json`: Manamorphose is the only hybrid-cost card with `ritual_floating_mana`, `mana_rock`, `creates_treasures` or `etb_creates_treasures`. So the rock and Treasure sites are not affected today. In the live tree, Cantrips is the only deck file found that holds Manamorphose.
- Severity: low. May move play in that deck only.

**11.**
- Item 1: real, but the inner call at 73341 happens only for `b.eval > a.eval` and stops at the first match, so at most about n(n-1)/2 + n copies, not n(n-1).
- Item 3: `HandCardPayableExact(state, hd)` is asked only after the same card proved payable on the scratch board (78232). Only the caller at 99087 lets one call try several lands. 99076 passes one land name; `AIEngine.cpp:7319` loops over lands outside the function, so an answer remembered inside one call does not help it. The gain is small.
- Items 2, 4, 5: as described. Item 4 is tidiness, not speed.

**12.** `CanonPhantomHoldCount` has a declaration and a definition and no caller. `DropLandEnablesCost` is called only by `test_fluctuator_order.cpp:349-352`. `untapkdom::g_kept` is never incremented (all uses of that namespace: 73230, 77409-77434). The three "keep" items are used by tests.

**13.** Twelve printers: reproduced. `greedyaurahost` under the other fold's flag, and the double counting in verify mode: confirmed.
- **Wrong:** "`MTG_TAPDBG=0` turns it on". Both `getenv` tests (78139, 78154) also need `g_tapdbg_oracle_apply > 0`. The only code that raises it is `ManaOracle.cpp:6527`, inside `if (s_tdbg)`, and `s_tdbg` is `EnvOn("MTG_TAPDBG")` (6499). With `=0` nothing prints.
  The raw `getenv` is still against the project rule, and redundant: testing the counter alone is enough.
- The trace is in use (`test/manual_tap_check.py:529`; `test_cantrips.cpp:26, 259, 271` reads the counter). Remove the "TEMP" label rather than the trace.

**14.** All four rows confirmed. For 82762, the switch is `EnvOn("MTG_PREPAY_SHRINK", true)` at 82792. `prepay-payment-path-recheck.md:432` also still says "default OFF".

## Not checked
- The line-saving totals, beyond a plausibility check.
- The equality proofs behind the default-on switches in finding 8, other than `MTG_PREPAY_FASTDECLINE`'s comment.
