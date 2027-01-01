# Check of TurnSolver_cpp_9x.md and TurnSolver_cpp_9y.md

Read-only: nothing built or run. TS = `src/ai/TurnSolver.cpp`, SE = `src/core/SpellEffects.h`, both in the snapshot.
Decklists were read from the shrines-rb worktree. "Holds" = I read the cited code and could not refute it.

**In short.** No finding is refuted. Six need a correction before anyone acts:
- **9y-1:** promoting Oboro or The Grey Havens through `land_bonus` would hide the other land. Put them in the signature.
- **9x-7:** the Athreos and Xenagos blocks are not the same code. They count creatures differently, so the merge as written changes play.
- **9x-3:** a new mask goes against merged item E14, which says to extend the existing `deck_has_*` flags.
- **9x-8 and 9x-11:** a wrong test count, and one part already reported.
- **9y-2:** real, but "high" is not supported. Call it medium until measured.

## 9x

**9x-1 World War Hulk (high): holds.** `cand_slots` is in hand order (SE 64386-64407). The unpinned pick is the best score (64422-64447). A pin takes
`cand_slots[k]` (64463). The axis emits only 1..W-1 and the decline (TS 121867-121876). With candidates A then B and B scoring higher, A is never offered.
The scoring keeps the first card on a tie, so the loss needs a strictly better later card. The pin is a scoped guard, consumed once and not part of
the state, so an extra rank equal to the base should fold after the apply (reasoned, not run). Only Stompy Surprise plays the card. No test covers the pin.

**9x-2 Land's Edge (high): holds.** The flag exists, covers both zones (`GoldFishRunner.cpp:1842`), is widened at 2854 and defaults to true (`GameState.h:1848`).
The comment at TS 121432 deliberately leaves the hand loop ungated, but only because it counts `lands_now`, which nothing outside the block uses.
Moving `PlanOpensBreakpoint` is also right: `draws` matters only when `le_reachable`, or when `L == 0`. The gain is unmeasured.

**9x-3 Ten axes (medium): holds, change the remedy.** All ten scans are there, and the name-compare counts (4 and 7) match. But `merged-inefficiency.md` E14 already covers
"plan axes" at TS 119449-126955, which includes these lines, and says: extend the `deck_has_*` flags, do not add a new mask. Treat this as the site list for E14.
Athreos and Xenagos already cost Gods nothing, because its provider prunes both; every other deck pays the scans.

**9x-4 Mill names (medium): holds.** `period` is constant for the call, and at 0 the block emits nothing. Leaving early also skips a needless `tutor_fan_barrier`. Do it before the board name test.

**9x-5 Fixed limits (medium): holds.** Every cited `min(...)` was read. Two notes: the Karoo limit is lifted by `DecisionUnpruned` (audit only), and the code records
the Lackey width as "measured identical to W=3 and W=4" (TS 36068). Counting how often each limit binds first is the right order.

**9x-6 Inherited pins (low): holds.** Neither fan reads the inherited value, and Bloodline's synthesised pass lacks the front variant. The reach is a little better supported than the report says:
the comment above `StatePinVariantRanks` (TS 116330) names the executor's breakpoint re-solve as a case where a pin is already live. Still no known failing game.

**9x-7 Athreos / Xenagos (medium): corrected.** They are close, not "line for line":
- Athreos counts creatures of **both** players (122132-122137: only `source_now` tests the controller).
- Xenagos skips permanents the player does not control (124406) and runs only before combat (124396).

A helper with the parameters the report lists would change one side's width. It also needs a "count both players" argument and the pre-combat gate. The missing base-only filter is real.
No current deck pays the product: only Gods plays either card (Accomplished Alchemist has *Scholar of Athreos*, a different card).

**9x-8 Lackey legacy shape (medium): corrected in detail.** The branch and conditions are as described, and `LackeyCandidateCountNow` has one caller.
- The adoption notes the report left unread support deletion: `analysis-goblins.md`, section of 2026-10-29, gives 0 slower and 2 faster on Goblins, 0 slower and 5 faster on 2HG,
  and explains that the old shape broke the no-greedy rule.
- `test_lackey_axis.cpp` sets these two switches on 3 lines (153, 198, 199), not 5. The others set `LACKEY_DECLINE`, which stays.
- The `MTG_LACKEY_ORDINALS` off side is also read at SE 33373, so that code goes in the same change.

**9x-9 Extort (medium): holds** for the repeats at 123735 / 123952 and 123692 / 123751 / 123780. The third test also accepts draws and loyalty abilities, so a shared helper must leave those terms outside.
I did not trace the proposed four-way split.

**9x-10 Idle plan helper (low): holds.** I read all four copies (Ilharg at 124378).

**9x-11 Small items (low): corrected.**
- Part 3 (`MTG_PONDER_PARTIAL`) is already in `merged-dead-code.md` line 161. The one document naming it (`cantrips-bucket-review-20261222-codex.md:117`) only lists it as off by default.
- Parts 1, 2, 4, 5, 6 and 7 hold. For part 6, the comment at `TurnSolver.h` just above the field already explains the move to `int32_t`.

**9x-12 Well probe loop (low): holds.** There is no charge or stop test in 124034-124172.

## 9y

**9y-1 Land fold (high): the bug holds, the remedy needs correcting.** I checked all eight decks' cards and copies: each pair is present, and none of the differing parameters is read by `land_sig` or `land_bonus`.
Two of the proposed `land_bonus` uses are unsafe, because a bonus land **replaces** the plain one on the menu (TS 129622-129634):
- **Oboro does not dominate Island in Mill.** Drowned Catacomb enters untapped only beside an Island or a Swamp (`checkland_subtypes`), and Oboro has no land type. Promoting it would make Island unplayable while both are held.
- **The Grey Havens is legendary; Zhalfirin Void is not.** Galadriel plays two Havens. With one in play, promoting the second hides the Void, and the legend rule then costs a land.

So use the signature for both. Other points:
- The test in (b) has a base: `test_bloodsun_suppression.cpp` already fails when a land parameter is not classified in `src/cards/LandAbilityClasses.h`. Add a "read by land_sig / land_bonus / harmless" class there.
- `land_condemned` (129532) receives the same signature, so its results can change with it. Test that too.
- Legendary and basic land types should be part of the comparison, not only parameters.

**9y-2 Plan sort (reported high, medium here): holds.** The lookups and the two name lists are inside the comparator. The land lookups run only for plans tied on value that both play a land; the name lists only while
`HoldFuelWhileComboing` is true. The list is also memoised. No profile was cited. The change is safe and small.

**9y-3 Banked hold (medium): holds.** In the list test, `tutor_to_battlefield` and `impulse_exile` set only `haste_reach`; `pump_live` still needs a pump card in hand or play (125524-125558). `plan_reaches` counts the same cast as a pump.
So the list test refuses plans the plan test accepts. Dropping it only adds variants. Keep the battlefield facts `plan_reaches` reads (`team_bf`, `self_pump_bf`, `self_pump_now`, `haste_bf`, `attacker_now`).

**9y-4 Land options twice (reported high, medium here): holds.** The narrower second copy is as described, but every gap is latent by the report's own count. One trap for step one: the two copies test in a different order
(hand: fetch before as-enters choice and shock; second copy: the reverse), and with no admitted pins the hand copy falls through where the second emits a plain land. "Identical" needs those cases checked.

**9y-5 Catacomb (medium): holds.** `PreferFetchHoldWhenCastUnaffected` is overridden only by Mill. `land_search_before_land` is set only here, so no other deck can crack before its land drop. My own count gives the same six decks.
`test_mill_rules.cpp:694-718` pins the current behaviour.

**9y-6 Long function (medium): holds.** 1,178 non-comment lines confirmed. It is advice; I did not check each seam's shared variables.

**9y-7 Land-search fan (medium): holds.** Only Gods plays Karametra. `karametra_sources` is changed inside the plan loop, so hoist the board count and copy it per plan. `tw` values are never used, only its size.
The leftover gate is dead: all three inner blocks test `deck_has_land_search` (124752, 124864, 125216), so opening the block for `upkeep_tutor_due` alone does nothing.

**9y-8 PreferMillFetchHold (medium): holds.** The whole-plan copy and the hand map are rebuilt for every key. Mill only.

**9y-9 Known patterns (list): holds** for the sites I read: 130424-130456, 127397-127453, 125431, 125319, 124836 and the look-top filter's missing terms. Whether a deck mixes those terms is still open.

**9y-10 Landfall classes (low): holds.** The two bodies match except for the `multi` result.

**9y-11 Small items (low): holds.** For 4, `docs/design/land-signature-completeness.md` lines 105 and 280 also use the old switch name. For 3, all three sites do read printed parameters.

**9y-12 Switches (low): holds.** None is named in `test/`, `scripts/` or `tools/`, or in the merged reports. The documents present them as fixes or storage changes, not as open user decisions.
The `CASTDOM_INDEX` caution is right: `test_shrines_rest.cpp:975-979` compares both sides.

## Suggested order
9x-2, 9x-1, 9y-3, then 9y-1 with the signature remedy, then 9y-2. Fold 9x-3 into E14.

## Not checked
The full extort block, the Karoo-first loop's cost, and every "lines saved" estimate. No timing exists for any of the inefficiency items.
