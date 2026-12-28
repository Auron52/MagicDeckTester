# Check of TurnSolver_cpp_6x.md and TurnSolver_cpp_6y.md

All 27 findings were checked by reading the code. Nothing was built or run. Line numbers are `src/ai/TurnSolver.cpp` unless another file is named.
None of the 27 is already in `out/merged-*.md` as the same item. 6x-9 and 6y-9 extend merged items and say so.

**Result:** 19 confirmed (some with a caution or a duplicate noted), 8 corrected, 0 refuted.
**Corrections that change what to do:** 6x-5 (no known deck reaches it), 6x-11 (almost no gain), 6y-1 (latent, not high today), 6y-5 (the payment cache already absorbs part of the cost).

## First half (6x)

| Id | Verdict | Evidence and correction |
|---|---|---|
| 6x-1 | confirmed | See note 1. |
| 6x-2 | confirmed, one caution | 80771 returns on any non-zero total, and nothing adds float before `fm_snap` (81339). Restore `fm_snap`, not an empty pool: `Total()` leaves out the subset counts (`wild_c`, `wild_phantom`, `wild_conv`, `snow_units`), so an "empty" float can still carry stale ones. |
| 6x-3 | confirmed, latent | See note 2. |
| 6x-4 | confirmed, latent | Astrolabe is the only card with `{S}` in its cost. Every mana source in the Snow deck is snow: lands, Boreal Druid, Coldsteel Heart, Astrolabe. The first proposal (decline on a mixed board) is the right one. |
| 6x-5 | corrected | See note 3. |
| 6x-6 | confirmed | All nine loops exist, and the listed differences are real. 6y-10 row 2 is the same item, so count it once. |
| 6x-7 | confirmed | See note 4. |
| 6x-8 | corrected | See note 5. |
| 6x-9 | confirmed | Counts repeated: 11 snapshots, 9 `= bf_snap;`. The two rollback sites and the save/restore groups are as described. |
| 6x-10 | corrected | See note 6. |
| 6x-11 | corrected | See note 7. |
| 6x-12 | confirmed as a question | The two orders are both in the code. See note 8 for the missing risk. |
| 6x-13 | confirmed | `rsum`, the dead `idle` tests, the second static, the "Hinata" name test and the wrong comments were all read. `ManaCost` holds six hybrid pairs (`Card.h`:269). |

### Notes

**1. 6x-1.** Every rung built at 81869-81873 contains `reserved_shot`, and `reserved_shot` alone is pushed earlier (81846). With no untapped depletion land the paired block at 81834 is skipped, so the partial rungs cannot win.
- Both reserve flags are on by default (`SpellEffects.h`:55137, 59190).
- **Smaller reach than stated:** `SpendOneShotsFreely` (`DecisionProvider.h`:4439) clears the Treasure hold on every turn whose plan has a live copy magnet and a trick. Those turns, Mirrorwing's main ones, are not affected.
- The recorded "do not flip" result (81799-81805) is about holding Treasures *harder* than creatures. This change holds creatures harder, so it does not contradict it.

**2. 6x-3.** The report left open whether the backtracker can fill these counts. It can: `AddLensMana` (`SpellEffects.h`:59580-59600) adds `wild_c`, and the backtracker calls it (`SpellEffects.cpp`, just after 5975).
- It needs Extraplanar Lens on a land that makes both `{C}` and a colour, plus a two-stage solve. I know of no such deck.

**3. 6x-5.** The report says 80806 is reachable in Minotaur. It is not, for two reasons:
- Gnarled Scarhide **is** a Minotaur, so the test at 80807 gives "no decline" for the creature face and for the bestowed Aura alike.
- Every creature in that deck is a Minotaur, and a Cavern stores no type when all creature cards share it (`SpellEffects.h`:15050).

So no current deck is known to reach any of the four lines. The change is still right as a consistency fix. Expected play change: none.

**4. 6x-7.** The value is final before the attach, apart from the prefix sum and the idle rule at 74268-74269.
- The helper must copy that idle rule.
- `other` (80350) is used only through `allocated ? paid : other`.
- A full greedy solve runs before each attach, so expect a small share of the cost, not a large one.
- The attach calls at 112078, 112122 and 112154 keep every plan and gain nothing.

**5. 6x-8.** The counts are right: 64 ordered prefixes, 15 boards, 4 classes.
- **The early test saves almost nothing.** `CollectBankManaActions` already leaves after two short battlefield scans when there is no offer (50504-50520). An empty map and one `std::function` are trivial beside the solve.
- Forbidden Orchard decks are the only ones that gain, and only from the identity fold.
- The same walk also serves the search (112133), so the fold changes search menus too. Test it as a play change.

**6. 6x-10.** The names and lines are right. Two corrections:
- `test_prepay_c_not_wild.cpp` has **no off arm**. It names `MTG_PREPAY_COSTLY_C` only in a comment (331). Nothing needs adapting there.
- `MTG_PREPAY_TRUE_COLOURS=0` is not idle in the two scripts. It is part of their `LEGACY_ENV`, the "old engine" arm (`prepay_recheck.py`:70, `gt_line_playable.py`:129). Removing the switch ends that comparison, so retire the scripts first or keep this one.

**7. 6x-11.** The logic is right: a larger hold cannot pay where a smaller one failed. The gain is close to nil:
- The ladder runs from large holds to small ones, so a failed small hold is rarely followed by a larger one. The clear case is finding 1's own rungs, and fixing finding 1 removes it.
- The storage block sorts fewest-released first, so it also goes from large to small.
- Failed solves are already cached ("Negative (unpayable) results are always cacheable", `SpellEffects.cpp`:6602 onwards).

Keep only the small fix: the loop at 81869-81872 should use `push`, not a direct write with a limit of 13.

**8. 6x-12.** The comments at 80945 and 80973 say these credits copy the enumerator's own prices. Changing the order in the prepay alone would break that agreement. Check the enumerator's order first and change both together, or leave it.

## Second half (6y)

| Id | Verdict | Evidence and correction |
|---|---|---|
| 6y-1 | corrected | See note 9. |
| 6y-2 | confirmed | 84262 uses the unkicked definition and ignores `a.cost`, X, buyback, `free_cast` and `alt_cost`. The native walk reads all of them (15606, 15647-15698). `for_creature` (84263) also reads the printed face. Human play only. |
| 6y-3 | confirmed | See note 10. |
| 6y-4 | confirmed, low | `counted` and both loops accept `CastFromHand` only. `LineCastCostTotal` also adds graveyard casts, paid suspends and `SacNamedTutorPut`. The hold only orders payments. |
| 6y-5 | corrected | See note 11. |
| 6y-6 | confirmed | The board scan and hand searches repeat per plan, and `local` (86234) is built each time although only the test hook uses it. |
| 6y-7 | corrected | `LineReducerCredit` and the two `PrePlan...Keys` copies are real. `LineNoncreatureMv(acts)` runs only when a credit or bound exists, so its vector is not built on every apply. |
| 6y-8 | confirmed | The two `add` lambdas are identical and the third adds only snow. The comment blocks at 85562 and 85709 match. Keep the four switch differences as options. |
| 6y-9 | corrected | See note 12. |
| 6y-10 | confirmed | `burst_left` is written only at 85357 and 85489 (0 or -1), so 85453 cannot run. Row 2 duplicates 6x-6. |
| 6y-11 | confirmed | See note 13. |
| 6y-12 | confirmed | The names at 86844 and 86885 exist nowhere in `AIEngine.cpp`, and `OwedActsJointPrepay` has one caller (98041). `per-deck-search-shape.md` records the changed digest. **Add 98037**, which repeats the false "executor's twin" claim. |
| 6y-13 | confirmed | My count is 85, not 82. The difference is comment handling. |
| 6y-14 | confirmed | 41 kinds, 30 listed, 11 to name. All 30 names occur in the 1,600 lines from the dispatcher (96380) on. The guard at 85257-85263 works as described and can be reused. |

### Notes

**9. 6y-1.** All three gaps are in the code:
- 86211 and 86140 sum with `AddManaCost`, which drops hybrid pairs, and `ok_cost` does not test for them.
- 86174 always pays with `for_creature=false`.
- The gate (`DecisionProviders.cpp`:85178-85185) lacks the three reducers that 83976-83978 lists.

**Corrected value: latent, medium.** Only `MazesEndProvider` uses the prune, and its current list has none of these cards. It is still worth fixing early, because the function's name and comment promise a proof and a dropped plan cannot come back at any budget.

**10. 6y-3.** I repeated the member comparison with a script. The same six fields are missing, and nothing else that matters. All but `return_at_end_step` were also seen being set to true in `SpellEffects.h` or `.cpp`. The existing test (`test_human_sequence_pin.cpp`:269) takes one line per field.

**11. 6y-5.** The second call at 98043 does repeat the first at 85955 with equal inputs. Two things make it cheaper than "solved twice on every line that owes an activation":
- Two gates (85889, 85927) return before the probe, so many such lines never reach it.
- The payment cache (`MTG_MANA_CACHE`, on by default) stores exactly these whole-turn solves, so the repeat often replays the taps. The bookkeeping around the solve is still repeated.

The 16.1 s to 7.2 s figure belongs to a different duplicate that is already gone; do not use it as an estimate. **Measure the share before restructuring.** Otherwise leave it, since the change is the riskiest in this half.

**12. 6y-9.** The six seeding sites are real, and `MainSetupPayment.h` does compute the credit and the bound twice.
- The remark on `BpPrefixSnap` is right that `g_line_hold_has_acts` is not saved. `LineUnpaidCostScope` clears it (`ManaPayment.h`:1244).
- Changing what the snapshot carries can therefore change budgeted play. Do the shared seeding first (no play change) and treat the snapshot as a separate play change.

**13. 6y-11.** This is not an open user decision. The document records the rule "USER 2026-11-19: adopt only if positive on average on the Alchemist" and the result, +3 turns over 36,000 pairs.
- `line-keep-crit-2026-11-24.md`:34 calls it "parked default OFF by USER ruling", so tell the USER when it goes.
- Keep `kLineKeepFull`: the ROCK lever still returns it.
- In `test_line_keep_crit.cpp` the middle block (140-144) tests the lever itself and must go, not only its pins.

## Order I would use
1. No play change: 6y-3, 6y-2, 6y-14, 6y-12, 6y-10 with 6x-6, 6x-2, 6x-13.
2. Safety of the prune: 6y-1 with its three tests.
3. Consistency, latent: 6x-3, 6x-4, 6x-5.
4. Dead switches: 6x-10 (without `TRUE_COLOURS`), 6y-11.
5. Play change with an A/B: 6x-1, then 6y-4.
6. Only after a measurement or a proof: 6y-5, 6x-8, 6x-12. Drop 6x-11 except for its `push` fix.

## Not checked
- No game was run, so 6x-1 and 6y-1 to 6y-4 still have no reproduction.
- I did not prove the backtracker complete, and I did not measure any speed claim.
- The other lists of "new sites" at the end of 6y and the fixed limits in 6x-13 were only sampled.
