# DecisionProviders.cpp, lines 61036-76294: the stretches part 5 did not read (first half)

Read-only. Nothing was built or run. `DP` = `src/ai/DecisionProviders.cpp`, `TS` = `src/ai/TurnSolver.cpp`. "Same play" means I
expect no change from reading the code; none was tested. Items already in part 5 or the merged pages are left out.

**Overall.** Most of this code is healthy: small provider hooks with the reason stated. I found one real rule error in a shipped deck
(5x-1), one gap in a combo rule (5x-2), three places that repeat work, and a few small deletions.

## Findings

### DecisionProviders_cpp_5x-1. Living Wish never counts the Forests in hand
- **Theme / value:** bug, high. Accomplished Alchemist (AA), a current deck.
- **Evidence**
  - `AaTakeWishCensus` counts Forests with `is_forest` (DP:68692-68695), which reads `k.m_subtypes` of the card itself.
  - That works for the battlefield. A hand card is a placeholder holding only its name (`DeckLoader::MakePlaceholder`), and
    `docs/design/placeholder-card-reads.md` lists `m_subtypes` among the empty fields. So the hand always adds 0.
  - The count decides Forest or Island: `island_not_forest = c.forests >= 2` (DP:68935). The USER's rule, quoted there, is the Forest
    "until two Forests are held (in play + in hand)".
  - Result: with one Forest in play and one in hand, the wish offers a third Forest, not the Island.
  - The discard code asks the same question correctly, through the definition (DP:69395).
  - Unit tests cannot see it: `HandAa` (`test/unit/test_accomplished_alchemist.cpp:76`) puts full definition cards in hand.
- **Not on the known list:** the merged bug page covers this pattern, but names no line in this function.
- **Change:** in the hand loop, use `LookupCached(h)` and `CardHasSubtype(d->card, "Forest")`. Add a test whose hand is built with
  `MakePlaceholder`. About 4 lines.
- **Play:** changes, only when the wish is choosing a land, no blue source is held, and a hand Forest makes the difference. It puts an
  approved rule into force, so treat it as a play change and accept ground truth. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5x-2. The AA combo rule credits only the first untapped land in hand
- **Theme / value:** bug (missed line), medium. Not reproduced.
- **Evidence:** `ComboOffPossible` adds this turn's land drop to the mana pool (DP:70579-70595). It takes the first suitable land in
  hand order, and only that land's first colour (`produces.front()`), then stops.
  - With Forest and Island in hand, the Forest is usually first: the main deck has 18 Forests, and the one Island arrives by Living Wish.
    A line that needs {U} from the drop (Crab Umbra's cast, Stroke) is then judged without it.
  - The answer depends on the order the cards were drawn.
  - A "no" here also stops the route: `TS:143206` returns early and `DP:72238` tests it before walking.
- **Second point:** the drop test is `lands_played_this_turn < 1 + bonus_land_drops_this_turn`. The census in the same deck uses
  `LandDropsAvailable()` (DP:68691). Use one form.
- **Change:** try each distinct hand land once, and accept if any passes. Or credit one mana of any colour those lands make; that is
  looser, but the route proves every kill before it is used.
- **Open question:** how often the ordinary search finds the same kill anyway. Count refusals with `MTG_AA_CO_WHY=1` first.
- **Play:** may move AA games. **Risk:** more route walks, a known cost. **Effort:** S, plus a check on AA.

### DecisionProviders_cpp_5x-3. Shrines cast dominance recomputes board facts for every plan
- **Theme / value:** inefficiency, medium. Cost not measured.
- **Evidence:** `TS:128694-128719` calls `CastDominanceClass` for every cast of every plan, and `CastDominanceKeep` for most plans. The state is
  the same throughout, yet:
  - `CastDominanceClass` (DP:67093-67101) runs `ShrinesHandAllPayable` for each Sterling Grove cast: a whole mana pool plus the effective
    cost of every hand card (67070-67091). For Shattered Heights it first builds a name list and runs the discard rule.
  - `CastDominanceKeep` (67108-67171) walks the battlefield, compares hand names as strings, and in the Heights case runs the discard rule
    (which looks names up in the card database) and `ShrinesHandAllPayable(s, heights)`.
- **Change:** work out once per list: "hand all payable" with and without Heights, Heights in play, an attacker, Calm Waters in play, and the
  dominance class of each hand card. Pass them in, or cache them for one call of the fold. Compare `InternedName`, not `.str()`.
- **Play:** same. **Risk:** low if the facts live only as long as the list; a cache keyed on anything looser could go stale.
  **Effort:** S-M. **Measure:** instruction count on Shrines first.

### DecisionProviders_cpp_5x-4. The AA combo rule repeats the same subset work for every loop option
- **Theme / value:** inefficiency, medium. Cost not measured.
- **Evidence:** DP:70691-70720 tries every subset of up to 6 lifegain cards (64) for every loop option (up to nine blocks, 70600-70671).
  - The subset's cost, its `CanPay` answer and the mana left (70696-70719) do not depend on the loop option. Only the storm gain does.
  - For a Staff option, the inner loop also searches the battlefield for the Staff once per subset (70746-70753).
  - `FinOpt::name` is copied into a `std::string` and compared by text for each finisher (70815-70816).
- **Change:** per Alchemist, build one table of affordable subsets (cost, casts, mana left, green/white used). Then loop over options and
  that table. Find each option's Staff when the option is built. Give `FinOpt` a small enum beside its name.
- **Play:** same, if options and subsets keep their order (the first match names the rule). **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5x-5. The pre-cap AA discard order is a second copy of the rule
- **Theme / value:** dead code, medium.
- **Evidence:** `MTG_AA_DISCARD_MANA_CAP` is on, the USER's decision of 2026-10-21 (DP:69252-69255: "Let's cap it at 6"). With it on, the
  function returns at 69510, so 69512-69542 never runs.
  - 69514-69531 repeats 69477-69494 except for the test that skips the second-tier cards.
  - `mana_rank` and its sort (69370-69378) serve only the old path: the live path sorts a copy again by `base_rank` (69431-69432), and both
    functions separate the same four kinds of card.
- **Change:** delete the flag, the old tail and `mana_rank`, and un-nest the live path. About 45 lines, one slot in `HeuristicArm.h` (636 and
  1880), and the off arm in `test_accomplished_alchemist.cpp:2987` on.
- **Keep:** `MTG_AA_DISCARD_STAFF_FIRST`, which still awaits the USER.
- **Play:** none at defaults. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5x-6. The Cultivate / Reach fold copies plans before it needs to
- **Theme / value:** inefficiency, low.
- **Evidence:** `PanglacialRampProvider::PlanIdentityFold` (DP:67966-68025) makes a full `TurnSolver::Plan` copy for every plan that casts either
  spell, then hashes it. The hash reads only fields that `erased` leaves alone: land, fetch target, action kind, sacrifice source, X,
  breakpoint choice, search slot.
- **Change:** hash the original plan; copy only inside buckets holding both a plan to drop and one to keep.
- **Play:** same. **Risk:** low. **Effort:** S. It runs only when the hand holds both spells, so the total gain is limited.

### DecisionProviders_cpp_5x-7. Two colour prunes ignore the "show me every colour" audit switch
- **Theme / value:** tests-tooling, low.
- **Evidence:** `MTG_UNPRUNE=etbcolor` is meant to restore every colour. Six providers honour it: Sea Creatures, Beasts, Shades,
  Buyback, Hydras (66552) and Green Stompy (68125). Jumbo Cactuar (66520-66529) and Accomplished Alchemist (68572-68582) do not, so an audit of
  those two decks compares the prune with itself.
- **Change:** one line each. Jumbo also lacks the "is every cost green?" proof that Hydras and Green Stompy have, so a screening list with an
  off-colour card would still get green only. Reuse the Green Stompy scan there.
- **Play:** none at defaults for the current lists. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5x-8. Green Stompy re-proves "only green is needed" for every Utopia Sprawl choice
- **Theme / value:** inefficiency, low. New site of the known pattern in `DecisionProviders_cpp_5-8`.
- **Evidence:** `GreenStompyListSpendsNonGreen` (DP:68096-68118) looks up every card in hand, graveyard, exile, library and play. For the
  shipped list the proof holds, so it always scans to the end.
- **Change:** answer once per game, with the same reset rules proposed for the Snow list check. **Play:** same. **Effort:** S.

### DecisionProviders_cpp_5x-9. Small clean-ups
- **Theme / value:** refactor / docs, low. All same play, effort S.

| Where | What |
|---|---|
| 66862-66891 | The Shrines order is written twice: 15 names, then 15 tier labels matched only by position. Use one table of (name, label), as the AA V2 order does. |
| 66921-66987, 67054-67065, 67145-67149 | The discard rule takes card names as strings, so three callers build a string list. Pass `InternedName`. |
| 68552-68553 | Hydras: the first loop is marked "cannot fire". The second hides the spare-Greaves rule in a one-line `first` flag; use `take` with an index like the other groups. |
| 68674 | The "Forests in play + in hand" comment sits on `land_aura`; it belongs to `forests`, one line up. |
| 68742-68750 | For each land, the census walks the whole battlefield for its Auras. One pass over the Auras is enough. |
| 70606-70671 | Nine hand-written `LoopOpt` blocks. A helper `add(name, shape, deploy, casts, c_untap)` saves about 25 lines and makes gaps visible: only the in-play rows use `EffectiveActivationCost`. |
| 70786, 70806, 70831 | The LIFE-HAND / LIFE-GAINED / LIFE-STAFF label is computed three times. |
| 70958-71066 | About 110 lines of route counters and printing between the constants and the walk. Move to their own file, or delete those whose question is closed (ask the AA work). |

## Healthy, no action
- **EDF pre-gate** (61036-61234): bounds are one-sided, every overflow gives up safely, and the 64-step loop cannot stop early in
  practice because each step must admit a new card.
- **Shrines edge bound** (67175-67304): I checked the six-Shrine doubling, extra upkeeps, summoning sickness and the second head, and found no
  unsafe case. The one raw hand read (67267) is already on the bug page and only weakens the bound.
- **Panglacial land and discard rules, Green Stompy destroy order:** full orders, each rung tied to a USER quote. Do not change without the USER.
- **AA activation order and payoffs** (70089-70246): clear.

## Coverage
- **Unread stretches I listed:** 61036-61235; 64072-64160; 66831-66909; 66966-67299; 67440-68793; 69236-69544; 70075-71488; 71814-76294.
  That is about 8,260 lines, so the first half ends near 72165.
- **Read:** 61036-61234, 64068-64165, 66819-67304, 67436-68793, 69236-69546, 70075-70850. From 68331 on, long comments were shortened.
- **Outlined, comments removed:** 70856-71165 (route scopes, counters, tape and `Walk` struct).
- **Not reached in my half:** 71166-71488 (AA route ranking helpers) and 71814-72165 (after the AA walk). The second half was not my task.
- **Limits:** no timing or replay. The AA card counts in 5x-2 come from the deck file in the `shrines-rb` worktree. For 5x-1 I read the
  placeholder loader and its design note, not a live game.
