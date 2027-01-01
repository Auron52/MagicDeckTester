# TurnSolver.cpp 72688-87225, second pass, first half: the Orchard walks, combat doublers, and the middle of the batch prepay

- Snapshot `build/scratch/review2/tree`. Line numbers are `src/ai/TurnSolver.cpp` unless another file is named.
- **READ** = seen in the code. **COUNTED** = a search, stated. **INFERRED** = my reasoning. Nothing was built or run.
- "Byte-identical" means expected to be. Smoke must confirm it.
- "The prepay" is `BatchPrepayMainCasts` (80455-83783). It pays for all of a turn's casts in one joint solve.
- A "rung" is one attempt at that solve with some mana sources held back (kept untapped). The attempts are tried in order, and the first that pays wins.

**Overview**

| Id | Kind | Finding | Play | Effort |
|---|---|---|---|---|
| 1 | bug | With a Treasure up, the prepay can never keep only some of the mana creatures | moves (Mirrorwing) | S + A/B |
| 2 | dead code | Remains of the deleted `MTG_PREPAY_FLOAT_POOL`, with one lever that does nothing | same | S |
| 3 | bug, latent | Two pool sums forget which "wild" mana is restricted | rare | S |
| 4 | bug, latent | The joint bill forgets snow pips | none today | S |
| 5 | bug, latent | Four places look up the printed card, not the face being cast | rare | S |
| 6 | refactor | Nine copies of "which sources did this solve tap" | same | S |
| 7 | inefficiency | Every losing Orchard line is fully built before it is compared | same | S |
| 8 | inefficiency | Identical Orchards are walked in every order | may move ties | M |
| 9 | refactor | More hand-written rollbacks than reported | same | S |
| 10 | dead code | Rules fixes that still carry an "illegal again" switch | same | S |
| 11 | inefficiency | Rungs that cannot pay are still tried | same if done as described | S-M |
| 12 | refactor | One function uses two ideas of cast order | may move | M |
| 13 | style, docs | Small clean-ups and wrong comments | same | S |

---

### TurnSolver_cpp_6x-1. With a Treasure on the board, "keep some of the creatures" can never be chosen
- **Evidence (READ).** The rungs are added in this order when the board has mana creatures and a pay-and-sacrifice source, but no untapped depletion land:
  1. everything held (81778)
  2. creatures and Treasures (81806, a duplicate here), then creatures alone (81807), then the provider's narrower set (81818)
  3. **Treasures alone** (81846)
  4. the partial creature rungs: `hold | reserved_shot | reserved_depl` (81869-81873)
- Every rung in step 4 holds the Treasures plus some creatures, so it holds more than step 3. If step 3 pays, it wins first. If it fails, step 4 fails too.
- So the payer goes straight from "keep every creature" to "all creatures may be tapped, keep the Treasure". That contradicts the stated priority "creatures > one-shots > depletion" (81798).
- The single-attacker rung (81875) also comes after "Treasures alone", so a payable "Treasures alone" beats it too.
- **It is a known defect, half fixed.** The comment at 81822-81833 describes exactly this for depletion lands, and `MTG_HOLD_PARTIAL_DEPL` fixed it (`docs/design/badger-grant-defined-fungi-backtracker-gap.md`, item 2). The fix runs only `if (... && reserved_depl && ...)` (81834), so Treasures were left out.
- **Who is affected.** COUNTED from the live deck lists: one deck has both a Treasure maker and mana creatures, Mirrorwing Dragon (Gold Rush; Elvish Mystic, Ignoble Hierarch). It also runs Sandstone Needle, so the defect shows only when no Needle is untapped. At least two held creatures are needed.
- **Change.** Run the paired block at 81834 when `reserved_depl || reserved_shot`, and skip the later loop (81865) under the same condition. Then add a third step per creature that releases the Treasures as well.
- **Test.** Treasure + two mana creatures + lands, with a bill that needs exactly one creature. Expect one creature left untapped. `MTG_PREPAY_HOLD_TRACE=1` prints the rungs.
- **Size.** About 5 lines. **Play.** Moves Mirrorwing, so it needs an A/B.
- **Risk.** Low to medium. The comment at 81799 records that holding Treasures harder than creatures lost. This change goes the other way.
- **Effort.** S plus the A/B.

### TurnSolver_cpp_6x-2. Remains of the deleted float-pool route
- **Evidence (READ).** Line 80771 returns whenever `floating_mana.Total() != 0`. The comment above it says the route that counted floating mana, `MTG_PREPAY_FLOAT_POOL`, was deleted on 2026-12-27. `Total()` covers all five colours, `{C}` and wild (`ManaPool.h:55`). So after that line the float is always zero, yet the code still handles a float:

| Lines | What is left | Now |
|---|---|---|
| 81350-81362, 81365 | `MTG_PREPAY_FLOAT_C_PHYS` and its per-job slot (`HeuristicArm.h:1134, 2372`) | Selects between 0 and 0 |
| 81433-81435 | `bt_start`, 8 uses after its declaration | Always the empty pool |
| 81178-81181, 81195 | Colours and units of the float in the Vial-dig test | Always 0 |
| 81939, 83216, 83625-83626 | Float terms in the storage bound, the walk comparison and the staged pool | Always 0 |
| 82141-82142, 82401 | "Not with a counted float" | No such case |

- **Change.** Delete the lever and its slot. Use `ManaPool{}` for `bt_start`. Drop the zero terms. Keep `fm_snap` for the rollbacks, or restore an empty pool.
- **Check first.** COUNTED: no test or script names `MTG_PREPAY_FLOAT_C_PHYS`. The lever was a real rules fix (Hinata s63003 gi548). If the float route ever comes back, the fix must come back with it, so leave one line in the design document.
- **Size.** About 35 lines, half of them comment. **Play.** Byte-identical. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_6x-3. Two pool sums drop the "restricted wild" counts, which switches off a safety test
- **Evidence (READ).** The big-spell stages (82182-82185) and the creature / noncreature stages (82328-82331) add two pools by hand: five colours, `{C}` and `wild`.
- `ManaPool` has four more counts: `wild_c`, `wild_phantom`, `wild_conv` and `snow_units`. `ManaPool::AddPool` adds all of them.
- The next line calls `PrepayColoursFit`, which must refuse a pool when any of the first three is non-zero (78796, reason at 78773-78775). The hand-written sum keeps stage one's counts and loses stage two's, so the refusal depends on which stage tapped the source.
- **Effect.** INFERRED: a unit that is not truly any-colour could be settled as a colour. I did not check whether the backtracker fills these counts in its output pool, so treat it as latent.
- **Change.** `ManaPool sum = p1; sum.AddPool(p2);` in both places.
- **Related.** 83117-83123 and 80712-80718 subtract pools by hand in the same way and leave these counts stale. One `SubPoolDelta` helper serves both.
- **Size.** 8 lines become 2, and 14 become 2. **Play.** Rare. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_6x-4. The joint bill loses snow pips
- **Evidence (READ).** `ManaCost::snow_pips` says how many generic pips need snow mana (`Card.h:300-313`). The prepay builds its bill field by field (81096-81098) without it, and `AddManaCost` (`ManaPayment.cpp:10169`) drops it too.
- So the joint solve may pay `{S}` from any source and use up the snow sources. The strict check lives only in the per-cast payer (`ManaPayment.cpp:1812-1833`). That payer then refuses to use floating mana for the pip (`SpellEffects.h:60047-60058`).
- **Result.** INFERRED: on a mixed board the snow spell can be dropped although the board could pay for it.
- **Today.** COUNTED: Arcum's Astrolabe is the only card with `{S}` in its cost, and only Snow plays it. Every land in that deck is a snow land, so the strict rule never applies. **Latent.**
- **Change.** Decline the prepay when a bill has `snow_pips` and the board is mixed, reusing the scan at `ManaPayment.cpp:1821-1832` as a function. Alternatively carry the count in both adders, but then the backtracker must learn the rule.
- **Size.** About 6 lines. **Play.** None today. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_6x-5. Four places read the printed card instead of the face being cast
- **Evidence (READ).** `PrepayCastFace` (14757-14780) exists because an adventure or bestow action carries only the card's name, and a plain lookup then returns the printed creature. The prepay uses it in 7 places. These still use the plain lookup:

| Line | Test | Wrong answer for an adventure or bestow cast |
|---|---|---|
| 80806 | Typed Cavern of Souls: "is this a creature outside the type?" | The spell counts as a creature |
| 81255 | Subtype-restricted mana: mana value of matching creatures | The spell counts towards the creature total |
| 83058 | Does the batch feed a scaled dork? | A noncreature cast counts as feeding it |
| 83183 | Per-cast walk on a copy | Pays as a creature spell and puts the creature on the copied board |

- **Reach.** COUNTED: Brightcap Badger (adventure) and Gnarled Scarhide (bestow) are the only such cards. Minotaur plays Scarhide with Cavern of Souls, so 80806 is reachable there if its Cavern stores a type. The comment at 80795 says single-tribe Cavern decks store none. I found no deck that reaches the other three.
- **Change.** Call `PrepayCastFace(a)` in all four. **Size.** 4 lines. **Play.** Rare. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_6x-6. Nine copies of "which sources did this solve tap"
- **Evidence (READ).** Each copy loops over the battlefield, skips cards that were already tapped in `bf_snap`, and looks up the definition: 81366, 82188, 83066, 83266, 83397, 83494, 83552, 83643, 83740.
- Five run on every accepted prepay or on common branches. `pure_c_tapped` (81363) can also run several times.
- **Change.** `template<class F> void ForEachNewlyTapped(const std::vector<Permanent>& before, const GameState& now, F f)`, passing index, permanent and definition.
- After the final solve, one pass can collect everything the booking code needs: physical `{C}`, flex units, big-spell yield, restricted sources and Cavern units.
- **Watch.** The copies differ slightly: 83402 also compares card numbers, 83266 ignores `def_absent`, and 83070 filters on controller. Keep each as a condition in the callback.
- **Size.** Removes about 45 lines. **Play.** Byte-identical. **Risk.** Low. **Effort.** S for the helper, M for the single pass.

### TurnSolver_cpp_6x-7. Orchard lines are fully built before they are compared
- **Evidence (READ).** For each prepared board the greedy solve calls `AttachCollectedOrchardPrefix`, then checks whether the line beats the best: 74346-74348, 74395-74399, 74456-74460.
- Attaching is expensive. It makes a shared record and copies it again (74246, 74263), copies the action list, calls `WithPlanLandDrop` (a full `GameState` copy, 72457) and calls `AssignOrchardFloatColors`.
- That last function copies the state at least four more times (80291, 80311, 80319 per attempt, 80350) and runs the payer.
- The comparison needs only `wins_this_turn` and `value`. The new value is the tail's value plus the sum of the prefix scores (74265-74268).
- **Change.**
  1. Add `CollectedOrchardValue(tail, prefix)`, compare first, and attach only for a winner.
  2. Build `other` (80350-80355) only when `allocated` is false. It is not read otherwise (80360).
- **Watch.** The search also attaches prefixes, so keep the function itself unchanged. The tie rule at 74366 reads cast names from the attached plan; confirm that the helper ignores bank taps.
- **Size.** About 15 lines. **Play.** Byte-identical. **Risk.** Low. **Effort.** S.
- **Reach.** Decks with Forbidden Orchard: Coin Flip, Creature Giving, Hinata, Stuffy Doll. I have no profile for the gain.

### TurnSolver_cpp_6x-8. Interchangeable Orchards are walked separately, with no stop test
- **Evidence (READ).** `ForEachOrchardCollectionPrefix` (74118-74184) tries every order of every set of untapped Orchards, and each new board gets a full greedy solve (74451-74462).
- The state fold (74138-74160) merges two orders of the **same** Orchards. It does not merge "Orchard A" with "Orchard B", because the used ids and tapped flags differ.
- With four equal Orchards that leaves 15 boards where 4 would do (one per number tapped). Up to 64 ordered prefixes are generated to reach them.
- Each step copies the state once for the child (74171) and again for the table (74159). The walk repeats inside every `SolveCrackFirst` recursion.
- **Change.** At each step, offer only the lowest-numbered of several identical untapped Orchards: same name, no attachments, equal counters and flags. This is an identity fold, which the project rules favour.
- **Check first.** The comment at 74140-74146 refuses to assume that equal names commute. The proof must cover provider rules that read a source id, and the payer's later choice among the remaining Orchards.
- **Also.** `seen` and the recursive `std::function` are set up even when there is no Orchard. A first test for offers would avoid that on every greedy solve of every deck.
- **Size.** About 15 lines. **Play.** Could change ties. **Risk.** Medium. **Effort.** M. The early test alone is S and byte-identical.

### TurnSolver_cpp_6x-9. More sites for the payment-snapshot object
- New sites for the known item (TurnSolver_cpp_6-4). COUNTED in the prepay: `NoncombatStateSnapshot(state)` 11 times, `= bf_snap` 9 times.
- **Roll back to the start, not listed before:** 83095-83100 and 83160-83163.
- **Save and restore a solved or stage-one board:** 82527-82555, 82567-82588, 82712-82724, 82967-82973 with 83018-83023, and 83088-83094 with 83233-83238.
- 82967 and 83088 are the same seven saves under the same names.
- **Differences to keep as options.** The stage-one group does not touch floating mana. The groups that return to a saved board always restore energy, while the start rollbacks do so only under `energy_restore`.
- **Size.** About 45 further lines. **Play.** Byte-identical with those options. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_6x-10. Rules fixes that keep a switch back to illegal play
COUNTED by name over `src test scripts tools`. All default to on, and each comment calls the off side illegal, a leak or a laundering of mana.

| Flag | Line | Users outside `src` | Action |
|---|---|---|---|
| `MTG_PREPAY_COUNTER_C` | 81392 | none | Drop the switch and its per-job slot |
| `MTG_PREPAY_FILTER_C_PHYS` | 81414 | none | Drop the switch |
| `MTG_PREPAY_GENERAL_SURPLUS` | 83671 | none | Drop the switch |
| `MTG_PREPAY_REPLICATE` | 81093 | none | Drop the switch and its slot |
| `MTG_PREPAY_COSTLY_C` | 81406 | `test_prepay_c_not_wild.cpp` | Drop it; adapt the test's off arm |
| `MTG_PREPAY_ENERGY_RESTORE` | 79595 | `test_edf_prepay_energy.cpp` | Same. It also simplifies finding 9 |
| `MTG_PREPAY_TRUE_COLOURS` | 83302, branch 83305-83312 | `test/prepay_recheck.py`, `test/gt_line_playable.py` | Retire after checking both scripts |

- `MTG_PREPAY_WILD_LITERAL` has the same shape. Its off side keeps the branches at 83600-83608 and 83717-83725 alive. `test_prepay_wild_true.cpp` uses it, so treat it as a second step.
- **Not dead:** `MTG_PAY_DEPLETION_HOLD` (81788) is off, but `docs/design/depletion-hold.md` says the A/B has not been run and the adoption is the USER's.
- **Size.** About 40 lines of code plus history comments. **Play.** Byte-identical. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_6x-11. Rungs that cannot pay are still tried
- **Evidence (READ).** If the solve fails with set H held, it also fails with any larger set. The ladder never uses that: `push` (81757) removes only exact duplicates.
- Each failed attempt runs a solve and copies the whole battlefield back (82029).
- The ladder can reach 256 rungs: the storage block multiplies every rung by every subset of up to ten storage lands (81943-81982). If no rung pays, the mixed stages repeat the list with two orders, then with one and with two reserved lands (82339-82368).
- **Change.** In `held_attempt`, remember masks for which `TapForCostBacktrack` itself returned false, and skip any rung that contains one.
- **Do not** record failures that come only from `PrepayColoursFit`. Those depend on which payment was found first, so a larger hold can still succeed.
- **Check first.** This needs the backtracker to be complete (no node limit). I did not verify that. Run a debug mode that still tries the skipped rungs and reports any that pay.
- **Also.** The partial loop writes `rungs[n_rungs++]` directly and stops at 13 (81869-81872). It skips the duplicate check, and it adds nothing when earlier rungs already fill 13 places. Use `push`.
- **Size.** About 10 lines. **Play.** Byte-identical if complete. **Risk.** Low to medium. **Effort.** S-M. The gain is INFERRED; an infeasible solve may already be cheap.

### TurnSolver_cpp_6x-12. The prepay uses two ideas of "cast earlier"
- **Evidence (READ).** While pricing one cast, the prepay credits other casts in the same line:
  - generic reducers: earlier in **`acts` order** (80951-80964)
  - coloured reducers: earlier in **`acts` order** (80988-81001)
  - affinity: lower **`CastOrderRank`**, "the order the executor casts them" (81033-81044)
- The land-Aura comment (82384-82386) says the realised order is **not** `acts` order and gives an example. The per-cast walk (83134, 83179) calls its `acts` loop "apply order".
- **Effect.** INFERRED: when the two orders differ, a reducer can be credited to a cast that resolves before it, or missed. The casts reprice when they are paid, so the cost is a worse tap choice or a wrong decline, not an illegal play.
- **Change.** Compute the apply order once at the top (one index list) and use it in all four places. First count how often the orders differ on accepted batches.
- **Size.** About 30 lines. **Play.** May move, so it needs an A/B. **Risk.** Medium. **Effort.** M.

### TurnSolver_cpp_6x-13. Small clean-ups
**Repeated code**
- "This plan beats that plan" is written out five times: 74347, 74398, 74422, 74458 and, with a tie rule, 74367. Use one `PlanBeats(a, b)`.
- "Is this name still in hand?" is written four times: 80960, 80994, 81008, 81045. Use one helper (the last also reads the graveyard).
- "An ordinary hand cast" (`CastFromHand`, no `sacrifice_land`, no `alt_cost`) is written five times: 80867, 81134, 81254, 81280, 81319.
- `MTG_DORK_HOLD_PARTIAL` is read into two statics, 81732 and 81863. Keep the first.
- Colour sums written by hand: 80854-80862, 81096-81098, 81113-81115, 81144-81147, 82148-82150. `AddManaCost` and `SubCostCarryingHybrids` exist.

**Dead bits**
- `rsum` (83412, 83442, 83445) is only cast to void at 83473.
- In `idle` (82250-82259), the tests for X, hybrid, twobrid and phyrexian pips cannot fire. Both bills are plain field sums (81113-81115) that never carry them.

**Engine code that asks for a deck by name**
- 80367 compares the provider name with "Hinata" to reserve colours for cards in hand. The rule itself is general. Make it a provider hook, like the Worldfire rules.

**Comments that no longer match**

| Line | Says | Code |
|---|---|---|
| 83530 | "The haste tag never outgrows the {C} it marks" | The next line books big-spell mana; there is no tag here |
| 83354-83356 | "the haste give-back below declines that case" | COUNTED: nothing below in the function does this |
| 81099-81101, 82401, 78780 | At most four hybrid pips | The limit is six (81106, `Card.h`) |
| 83536-83538 | "A mixed batch cannot tap such a source at all" | The next paragraph calls that note false. Delete the first |

**Fixed limits (payment quality only; no line is lost, because the per-cast payer follows)**
- Four restricted subtypes (81243: a fifth is silently skipped), eight pending casts (81282), eight runner-up attackers (81602), six partial steps (81839), two reserved lands (82356-82369), ten storage lands (81936).
- All holds are switched off above 64 permanents (`n <= 64`). A counter would show whether token decks reach that.

- **Size.** About 60 lines. **Play.** Byte-identical. **Risk.** Low. **Effort.** S.

---

## What looked healthy
- **Combat doublers (79978-80228).** The same `start` function runs on the copy and on the real board, so the two cannot drift. Re-payment options are fully enumerated.
- **Orchard state fold.** It uses the hash only to find candidates and compares complete states.
- **Storage subsets.** They only reorder attempts; the original rungs still follow.
- **Land-Aura stages.** Both cast orders are checked before anything is committed, and probes leave the board untouched.
- **`{C}` and wild booking (83313-83480).** Long, but each step keeps the total and says which rule it serves.

## Suggested order
1. Findings 2, 3, 5 and 13.
2. Finding 1 with its test and A/B.
3. Findings 6 and 9 together, then 10.
4. Finding 7, then the early test of finding 8.
5. Findings 11 and 12 after their checks. Finding 4 before a deck mixes snow and other lands.

## Coverage
**Stretches the first reviewer did not read closely, by its own coverage note** (about 7,000 lines): 73990-74493, 79978-80453, 80736-80979, 81041-82599, 82691-82791, 82956-83783, 83801-84890, 84911-85320, 85334-86021, 86048-86508, 86516-87225. I took the first six, about 3,700 lines.

- **Read in full:** 73985-74494, 79978-80453, 80736-82600, 82690-82792, 82950-83783.
- **Also read for context:** 50470-50640, 78773-78910, 80455-80580, 80700-80735.
- **Not read (the colleague's half):** 83801 onwards.
- **Not verified:** whether the backtracker is complete, whether it fills the restricted-wild counts, and any speed gain.
- Deck contents come from the live tree (`shrines-rb/decks`), because the snapshot has no `decks/` folder. The Orchard deck list was matched by card name in the deck files.
