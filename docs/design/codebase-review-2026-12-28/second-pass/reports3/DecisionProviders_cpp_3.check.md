# Check of DecisionProviders_cpp_3x.md and DecisionProviders_cpp_3y.md

Read-only. Every finding was opened in the snapshot; nothing was built or run. DP = `src/ai/DecisionProviders.cpp`, TS = `src/ai/TurnSolver.cpp`,
MP = `src/ai/ManaPayment.cpp`. No finding repeats an item of `out/merged-*.md`; the partial overlaps are named below.

**Result: 20 findings. 12 confirmed, 7 corrected, 1 refuted.** The refuted one (3x-7) would undo a working fix, so do not apply it.

## Refuted

### 3x-7. Spirits: "return early if the original order already pays"
The proposed one-line change would switch the rule off in the case it was written for.
- `ArrangeCastOrder` handles one situation: a Vialed White Orchid Phantom destroys our own untapped land before Millicent pays.
- The probe cannot see that. `OrderPaysSequentiallyImpl` skips every Vial put (TS, "Vial deploys cost no mana"), and `SeqWalkFixedOrderImpl` only
  replays a put that makes Treasures (TS 15544-15555). The land destruction is never modelled.
- For {Vial put, Millicent}, the original and moved orders therefore reduce to the same walk. If the moved order "pays", so does the original,
  and the early return always fires.
- The existing test would fail: `test_spirits_geist_wanderer.cpp:395` expects `{1, 0}`. The 12 `APPLY-DROP-ORDER` flags of seed 30021365 would return
  (`docs/design/spirits-souls-line-payment-2026-11-16.md`).

The observation is fair: Millicent also moves when spare mana would have paid either way. A correct test must remove the pinned land from a copy and
then ask whether Millicent can still be paid. The recorded A/B had identical play in 2,000 games, so this is not worth doing now.

## Corrected

### 3y-1. Mirrorwing's Gold Rush gate (still high value; the best item of the two reports)
The four gaps are real: the `d &&` at DP 41577, clause (a) accepting magnets only, no magnet-in-hand case, and three pumps missing from the projection.
- **Extra evidence.** The enumerator already has code for this case: TS 54602-54618 builds a Gold Rush variant when Heroism is in play *or in hand*. The gate at
  TS 51294 skips the card first, so in the refused states that code cannot run.
- **Board 1 is right.** Pot 3, gas 1, attack power read as 0: every clause fails. Removing `d &&` alone makes clause (e) pass.
- **Board 2 is refused, but the stated line does not work.** Zada (4) plus Gold Rush (2) leaves 1 mana, and Zada alone gives one Treasure: 2 mana, not the 3 Heroism
  costs. The line that is lost is Heroism (3), Gold Rush on her Soldier (2), two Treasures, then Zada with the 2 lands left plus the 2 Treasures. All three are
  cast. After Heroism resolves the gate still refuses (gas 4 is not over pot 4), so the Heroism clause is the one that matters. Use this board for the test.
- The gate does open under `MTG_UNPRUNED` and `MTG_UNPRUNE=treasuretrickcast`, which gives an easy comparison.

### 3y-7. Dragons fallback ranks (low; one example is wrong)
- "Generic rank 10 (creatures) lands in slot 10" cannot happen. `DragonsFullOrderSlot` gives **every** creature a slot of 9 or more, so none reaches the fallback.
- The fallback serves unlisted noncreatures. Their generic ranks can still fall among the user's slots: 0, 4, 8 and 15 (DP 10903-10920). An unlisted mana ritual (15)
  lands on Bolt's slot, usually just after it because the mana value and hash are added.
- The creature overflow is real. A 9-drop gets exactly 14 * 64, a true tie with Greaves; a 10-drop ties with Bolt.
- The hash point is right. The fix stands.

### 3x-2. Fiery Gambit (confirmed bug, two details)
- The title understates the gap: every count above 4 except 6, 8, 10, 16 and 32 is missing, so 17-31 too.
- A stronger example is Chance Encounter. If it needs exactly 5 more luck and the flips are five wins then a loss, the search is offered 4 and misses the win condition.
- The human list does add the luck need (TS 55108-55119), so a viewer user **can** choose 5 in that case. The human gap is only the Treasure case.
- With Krark's copy the real start of the original's flips can differ from the prediction. That limit exists today and the fix does not change it.

### 3x-3. Walls and Flooded Strand (confirmed, effect narrower in one place)
- The approved policy text says "a fetchland counts as a source of its fetchable colours" (`analysis-Walls.md:236`). The discard code breaks it for Strand, so this is a
  deviation from the written rule, not only an estimate.
- For `PutTargetPolicy`, a mana count that is one too low mostly **loosens** the menu: the Jaddi, Blossoms and Arcades prunes all need a minimum. It can hide a target
  only through the "is the spare mana spent" window (32360-32366). With 4 real mana counted as 3 and a two-mana spell in hand, Jaddi is pruned although the rule keeps it.
  Expect the discard half to matter more.

### 3x-9. Walls library scans (low; the count is wrong)
One call walks the library at most **three** times, not five: the 0/4 test, then *either* the Arcades *or* the Tree test (opposite branches of `enabler`), then the payable
test. Three of them stop at the first hit. The hand is walked up to three times, as stated. The gain is smaller than claimed; do it only if 3x-3 opens the function.

### 3x-10. Discard ties (confirmed, one tie missed)
Gods and Spirits are as described. Spirits also ties **Unclaimed Territory with Secluded Courtyard**, four copies each: same class (2) and same colour mask. That is a more
common pair than the ones listed, so include it when asking for the order.

### 3y-6. Repeated helpers (confirmed, count is higher)
- The seven wrappers are as described: six equal `ActionCastDef`, and 81631 also filters.
- By script I count 60 written-out copies using `Lookup` and 14 more using `LookupInterned`, not 51. The seven wrapper bodies are inside the 60.
- `CritPips` equals `ManaCostDevotionPips` for one colour, as argued. The Critter colour strings are single letters.

## Confirmed, with notes

| Id | Note |
|---|---|
| 3x-1 | Both sites read `m_subtypes` of name-only cards. Not in the merged table, so add them there. The Buyback effect needs an early hand with no Forest-type land in play and no fetchland; I would call the value medium. Bounced lands (Simic Growth Chamber) may carry real types, so it can look intermittent |
| 3x-4 | The two early returns at 33744 and 33777 cover both action kinds, and nothing between them and the four blocks lets one through. No name is in `test/`, `scripts/` or `tools/`. `merged-dead-code.md:275` lists `GODS_PHARIKA_NOGOD` under "do not delete"; this is the reason to move it |
| 3x-5 | All six rows hold at defaults. Slots in `HeuristicArm.h`: `SELF_COUNTER_PRUNE`, `HEATH_FIRST` and `ANVIL_FODDER`, so three, not two. `CAPSIZE_PRUNE` has none. `ANVIL_FODDER=0` is an off side, not a replaced rule. `CAPSIZE_TARGETS` is already on the merged page |
| 3x-6 | `EvalCard` returns the provider's value first, so nothing downstream corrects it. The Formation line beside it is the exact precedent |
| 3x-8 | The pairs I opened are equivalent: Walls = Black Drain loop, both Tavern lambdas, `BuybackPoolInLibrary`. The near copy at 979 tests only what is attached *to* the permanent, not what it is attached to, so it cannot use the shared helper unchanged |
| 3x-11 | All four read as stated |
| 3y-2 | The ties are real and neither tie hook is set. Q112 is at line 712 of the review document (713 is Q113). Cheapest interim step: `CastOrderTiesByName`, which puts Ancestral Anger before Oracle's Restoration by alphabet and moves no rank. The one-rank-per-card rule still asks for the full table, and the order is the user's |
| 3y-3 | The skip is exact: slots 1 and 2 move to 328 and 336, above slots 3-5 (192-320) and below slot 6 (384), and keep their own order. The note on work units is right |
| 3y-4 | None of the four is in Batch 5. `MTG_CRITTER_WATCHER_ORDER` is tested through the `CRITTER_ORDER` arm at the lines given, so the tests at 268, 310 and 339 go with it. Leaving `FLUCT_ORDER_FUNDED` for the user is correct |
| 3y-5 | Checked: the four misplaced blocks, the `MwBodyCount` and "Default OFF" comments, the five "routes to Generic" comments, and 809 of 1,403 comment lines. The Surrak tutor at 95 is written down on purpose (`analysis-Jumbo Cactuar.md:55`), so the comment is loose and the rank is fine. No question to the user is needed |
| 3y-8 | True, one deck each, unprofiled. Low is the right rating |
| 3y-9 | List contents checked in the worktree's `decks/`. "Do not delete" is right |

## Order I would use

1. 3y-1, tested on the two boards above, with 3y-2 in the same Mirrorwing A/B.
2. 3x-1 with the other name-only sites, one deck at a time.
3. 3x-4, 3x-5 and 3x-8 as one batch that should not change play.
4. 3x-2 with the other Coin Flip fixes, and 3x-3 with 3x-6.
5. Drop 3x-7.

## Not checked

Line totals ("about 170", "about 150", and so on) were not recounted. The Angels and Jumbo "healthy" notes were read only where a finding touched them.
