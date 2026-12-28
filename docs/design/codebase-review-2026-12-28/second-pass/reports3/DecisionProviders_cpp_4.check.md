# Check of DecisionProviders_cpp_4x.md and DecisionProviders_cpp_4y.md

Read-only check against the snapshot. Nothing was built or run, so "confirmed" means the code says what the finding claims, not that a game reproduced it.
Line numbers are `src/ai/DecisionProviders.cpp` unless another file is named.

**Result: 16 confirmed, 7 corrected, 0 refuted (23 findings).** None is already in `out/merged-*.md`, except the three known copies in 4y-8 (`merged-refactor.md:339`), which the report itself says.
The corrections that matter before anyone edits code:
1. **4y-6:** the pre-gate change it asks for is not strict enough and would leave the gate unsound.
2. **4y-7, Aura orders:** trying all orders raises the number of attempts from 14 to 50 on a four-Aura hand. Measure the cost first.
3. **4x-10:** `MTG_WORLDFIRE_BOLT_RACE` is not waiting on the USER. It can be deleted.

## First report (4x)

| Id | Verdict | Evidence and corrections |
|---|---|---|
| 4x-1 | confirmed | All four cases hold. 48368-48370 subtract the same constant from both sides. 48430 walks `rocks` forward although 48356 sorts Sol Ring first. Bolt (mana value 1) enters `enablers` at 48344 and is sorted before Tempest. The doc's payoff list is not in the code. The shipped list has 4 Bolt, 4 Tempest and 1 Sol Ring, so all four can occur. **One more gap:** the doc also ranks Mind Stone second for the enabler slot; the code never lets a rock compete for it (48343). Include it in the USER question |
| 4x-2 | confirmed | 46977 walks `threats` best first; 46980 walks it backwards. The USER revision (`pirates-discard-policy-proposal.md:158-190`) gives no order among unplayable cards, so state the choice when changing it. The test at `test_pirates_provider.cpp:630` compares only 3-drops with 1-drops and would still pass |
| 4x-3 | confirmed | The example works out by hand: `threat_need` stays 1, the `if` at 53974 blocks draw, five cards are kept and a Frost Augur is the first shed. The comment directly above the `if` states the opposite rule |
| 4x-4 | confirmed | I recomputed the Bruna example: `reach` goes 6 to 5 after the land, Mythic Proportions (mana value 7) drops from 56 to 26, below Mother of Runes at 35. The rollout and the executor then shed different second cards. COUNTED again: 20 classes define their own ranking without their own override. Pirates has a second, simpler route to the same fault: a surplus land that is the only source of a colour also decides `castable_ever` (46914). Changing the base default to false also makes decks on the generic ranking re-rank per shed; that costs time only |
| 4x-5 | corrected | The bug is real: 49988 reaches the virtual `CleanupDiscardCandidates`, which returns one bucket pick. **Scope:** only one recorded arm is affected, "discard alone" at `analysis-Worldfire.md:342`, not line 339. The Ponder and Preordain arms have the discard buckets off and return earlier, at 49979. Value is low rather than medium: the shipped default never runs this branch |
| 4x-6 | confirmed | Four choices per threat, checked only at the leaf. Reaching 4^8 needs eight castable threats and no other card in hand, so it is rare; five to seven threats (1,024 to 16,384 leaves) is the usual range. No timing exists |
| 4x-7 | confirmed | `is_payload` equals `IsWishPayloadAura` test for test; `prod_bits` equals `WishColourBits`. `BrunaAurasSuffice` sums hand and graveyard exactly as `gain_of(all_auras, ...)` does. `best_cast_gain` builds a vector per subset and per host |
| 4x-8 | confirmed | 49029-49047 and 50042-50058 count the same mana. They are not the same function: `OffersSuspend` also looks for a finisher and returns before the battlefield loop when there is none. Share only the count |
| 4x-9 | confirmed | The two pick-colour functions and the `legend_dead` bodies are identical. The table in the code has five entries, with 0.02 as the fallback beyond them; 44752 sits beside a second, softer curve, so share the constants, not the function. The project is C++20 (`CMakeLists.txt:17`), so the bit loops can be `std::popcount` |
| 4x-10 | corrected | The listed code is dead or diagnostic as described: Pirates `reach` has no reader, and no script or test sets the two LFE and Fluctuator flags. **Wrong in "Not dead":** `MTG_WORLDFIRE_BOLT_RACE` is an agent proposal, "MEASURED, NOT ADOPTED ... the USER's hold stands as shipped" (`analysis-Worldfire.md:139-143`). It is deletable, as `merged-dead-code.md:204` says. `MTG_EE_GROVE_PRELOCK` has a USER answer ("leave it off for now"); keep it, but it is not an open question. The Giants branch needs its G11 off-arm check removed in the same change |
| 4x-11 | confirmed | I checked the Worldfire, Pirates, Dragons, Harbinger, `pool_body_d`, Bruna accelerant and `DecisionProvider.h` rows; each comment contradicts the code |

## Second report (4y)

| Id | Verdict | Evidence and corrections |
|---|---|---|
| 4y-1 | confirmed | World War Hulk's parameters are Saga fields only, so it matches no test at 54114-54128. The sweep at 54376 names it after Turntimber. The shipped list plays two. The bucket is the USER's decision |
| 4y-2 | confirmed | 59623-59635 takes the highest mana value with no colour test, and the loop leaves on a repeated state or after 40 stalled blinks. `min_creature` in the pre-gate is already a lower bound, so the fix keeps it sound |
| 4y-3 | confirmed | `CastCreature` taps ahead, then takes its undo. `Blink` does it in the right order. A failed cast also keeps any painland life or energy it spent |
| 4y-4 | confirmed | Both examples check out: with n ready attackers the old form is n + 1 too low, and for 4 creatures of which 2 are new it gives 25 against 20. When writing the helper, count only creatures that can attack: a dork tapped to pay for the plan is still counted today. The Call of the Wild price of 3 is also wrong; `cards.json` has {2}{G}{G} |
| 4y-5 | confirmed | All five sites are as described. The early return is sound: only two creatures have a blink cost and two have the untap trigger, and with no new piece the pairs are those the board scan rejected. Every use I read of a loop that is not `ok` either returns or only prints. Besides `MTG_EDF_TURN_TRACE`, three more debug prints show sink fields without a loop (62973, 73377, 73546), so their output changes too |
| 4y-6 | corrected | The bug is real: 59161-59172 have no colour test. **The gate change is not enough.** The pre-gate's own "payable" is optimistic (it counts Auras and lands still in hand), while `Decide` uses `CanMakeColor` on the board as it stands. A drainer could be payable for the gate and refused by `Decide`, and the gate would then refuse a board the route can develop. Safe form: at 61046, let only a drainer **on the battlefield** set `drainer_held`, or one whose colour the current board already makes |
| 4y-7 | corrected | All six rows match the code. **Aura orders:** the claim is right (four different Auras in the list, five orders tried, all starting with the same Aura), but the change is not a small one. Attempts go from 14 to 50 on such a hand, each with a deploy and possibly a full loop, less those skipped as repeats. Measure units and wall, and keep the USER's order first. **Orchard:** latent only, no Eldrazi list plays it |
| 4y-8 | corrected | The fourth copy at 57744-57771 is real. It is not a plain scan: it skips a land whose draws cannot be afforded and takes the next one. The cheapest land is affordable whenever any is, so the helper still works, but the count changes. The first three copies are already in `merged-refactor.md:339`; add only the fourth |
| 4y-9 | confirmed | The two loops share the bookkeeping, with the differences the report lists. One more to keep: the hand path restores only when `attempt > 0`, and skips attempts 0 and 1 once a DEVELOP is held |
| 4y-10 | confirmed | I checked the rows for 57372, 56485, 57416 and 57654, `GameLogger.h`, 57432, 54830, 54403, 54719, 58455 and 58621. The suite has had `edf` rows since 2026-10-17 (`regression_cases.sh:874-882`). This is a different place from the similar entry in `merged-style.md:93` |
| 4y-11 | corrected | The sites are real. **`EnvOn`:** it builds a string only when the variable is set (`EnvFlags.h:24-29`); normally the cost is one `getenv`. Still worth a `static`. **Finding the card again:** the present code takes the first copy with that name, so using `hand_idx` can change which copy leaves the hand. Treat that one as a play change |
| 4y-12 | corrected | The table rows hold. The first clause of `cheat_secured` is redundant because 55915 marks the kept enabler. **Ask-first group:** no test or script sets these flags, but the Eldrazi documents use several as documented control arms. `MTG_COMBO_OFF_OUTLET_SWITCH` is read at 57327 as well as in `SpellEffects.h` (52004, 52391), so remove it on both sides together |

The report's three questions to the USER are fair. Question 2 rests on a recorded status line (`stompy-order-2026-10-14.md:3-8`: on in code, no ruling on record).

## Not checked
- The smaller cost rows of 4y-11 (59816, 59920, 60346, 54615) beyond confirming the code is there. None has a measurement.
- The equivalence of `PregateRefuses` as a whole; I read only the parts items 4y-2 and 4y-6 depend on.
- The colour-ladder sites of 4x-9 outside the range, beyond a one-line look at each. At least one (12471) uses its own bit order, so check each before merging.
- Line-saving estimates in both reports.
