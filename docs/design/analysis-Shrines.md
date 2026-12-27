# Shrines: deck analysis ledger

List: `decks/Shrines/Shrines.cod` (60 cards, USER's list of 2026-12). Branch `shrines-analysis`, worktree `.claude/worktrees/shrines`,
cut from origin bbe256c68. USER 2026-12-27: "Yes, we should be analyzing Shrines on the side." Artifact generation (mulligan profile,
value leaf) is not part of this work until the USER says so.

## Coverage (2026-12-27)
14 cards missing: Honden of Infinite Rage, Honden of Night's Reach, Honden of Life's Web, Honden of Cleansing Fire, Paradox Haze,
Serra's Sanctum, Sphere of Safety, Vivid Meadow, Sanctum of Fruitful Harvest, Sanctum of Calm Waters, Sanctum of All,
Sanctum of Stone Fangs, Sanctum of Tranquil Light, Sanctum of Shattered Heights. Everything else is full.
Oracle data as fetched from Scryfall: `logs/shrines/research/scryfall.json`.

## Design areas (one research file each under `logs/shrines/research/`, then ONE integrator)
- A `upkeep.md`: the four Hondens, Paradox Haze (extra upkeep), Sanctum of All (search/graveyard put, trigger doubling at six Shrines).
- B `firstmain.md`: Sanctum of Fruitful Harvest (mana), Calm Waters (draw X, discard), Stone Fangs (drain).
- C `rest.md`: Serra's Sanctum, Sphere of Safety, Tranquil Light, Shattered Heights, Vivid Meadow, legend rule, the two-Aura lands,
  provider sketch and viewer decisions.

## Checkpoint 2026-12-27 04:45 UTC
- Research agents A, B, C launched. No code written yet.

## Design decisions (parent, 2026-12-27)
- Research copied to `docs/design/shrines/{upkeep,firstmain,rest}.md`. Where `upkeep.md` and `firstmain.md` differ on the search pin, use
  firstmain.md's ONE shared Shrine digit (`scripted_shrine_crossing`) for Infinite Rage targets, Sanctum of All's put and Calm Waters.
- Integration is serial: part 1 = card data, both trigger functions, the shared pin; part 2 = Serra's Sanctum payment, Vivid Meadow,
  Shattered Heights, legend-rule fold, Sterling Grove, ShrinesProvider.

## USER decisions, open (default taken)
1. Cast order (draft in `shrines/rest.md` section 6). Parent recommends Sanctum of All at 5, ahead of Stone Fangs and the three-drops. Provisional: 5.
2. Honden of Night's Reach can lock the opponent (free turns, like Sire of Insanity). Provisional: yes.
3. Sanctum of All's preference order beyond the horizon (`shrines/upkeep.md` section 10). Provisional: as drafted.
4. Calm Waters discard order (orders only, prunes nothing). Provisional: as drafted.
5. Viewer: Fruitful Harvest's colour is chosen when first spending the mana. Provisional: yes.
6. Deferrals: Sphere of Safety's attack tax; Sanctum of Tranquil Light's tap ability. Provisional: deferred, both bracket-noted.
7. Grove targets: only legends already in play or in hand are dropped. Land / fetch order, no fetch holding, Sprawl colour fully searched. Provisional.

## Checkpoint 2026-12-27: part 1 integrated
Commits `e058c518d` (card data), `2bcbb96b2` (engine, viewer, tests), then the test follow-ups.
- Done: 14 cards; upkeep Shrines with Paradox Haze; first-main Sanctums; the shared pin `scripted_shrine_crossing`; viewer prompts;
  `test/unit/test_shrines.cpp`; ten `test/scenarios/shrines_*.json`.
- Data only until part 2: Serra's Sanctum, Shattered Heights' ability, Vivid Meadow. The viewer audit's self-guard therefore still
  fails on Shattered Heights' `discard_damage_*` and Serra's Sanctum's `mana_per_own_enchantment`.
- Until part 2 the list selects EnchantedEveningProvider, and nothing prunes the crossing fan. Part 2's ShrinesProvider owns
  `ShrineDamageFaceOnly` and `ShrineTutorOrder`.
- OPEN, performance: with no keep table, single games at depth 3 / 10 ms took 17 s (seed 1), 22 s (seed 2) and 280 s (seed 3); seed 4 was stopped unfinished after about 6 min. Cause
  not diagnosed; a sampled profile was spread over plan enumeration, mana payment and rollouts. Do this before the suite cost gate.
- Passed: all 866 scenarios; 300 unit tests in the 15 most affected files.
- NOT run: smoke / regression (shared code moved: StampMain1Hand's position, sizeof(GameState) and Plan +8), `MTG_MANA_ORACLE`, the
  fd-diverge / nonconv harnesses, a full `mtg-test`, the viewer prompts by hand.
- General defect found, not fixed (it would move other decks): `SecondMainUnproductive` and the empty-second-main shortcut do not test
  `HornUncoveredPending`, so Herald's Horn, kinship and Forgotten Ancient take their front option unsearched there.
- Puca's Mischief's searched exchange was dead in real play (`UpkeepPinExpiry` cleared its pin first): fixed in 2ec48ef09, its own commit; it moves the Donate deck.

## Slowness diagnosis (part 2 step 1, 2026-12-27; binary 017abc6a1, d3 b10, one game per seed, box shared with a smoke tier)
Instruments: `MTG_TURN_CENSUS`, `MTG_BRANCH_SHAPE`, `MTG_BRANCH_STATS`, `MTG_BRANCH_HEAVY`, `MTG_ROLLOUT_STATS`, `perf`, and a `--batch`
run for its `bottom_work=` split. Wall figures are contended (part 1's idle-box seed 1 was 17 s, here 44 cpu-s); units are exact.
- **Seeds 3 and 4 are slow in the mulligan.** Every census row of the first minutes carries `probe=1`: bottom-trial games (no keep table),
  each a full game. Seeds 1 and 2 keep seven cards: `bottom_work=0`, 40,989 and 68,907 units. The cost bar excludes bottoming, but
  the same two multipliers below run inside both.
- **Multiplier 1, the playout's subset walk (wall, not billed).** Seed 1: 1,306,258 subsets scored by the greedy solve, 1,296,861 of
  them on turn 6 (beyond the horizon), and 100% of them payable. By then every card in hand is castable at once (Fruitful Harvest,
  Auras, eight-plus lands), so n cards give 2^n subsets that all pass; the full set is the only one that matters. Turn 4's one
  decision: 2,296 walks, 464 subsets each, 456,947 payment calls, 49 s for 27,690 units (1.8 ms a unit).
- **Multiplier 2, crossings x plans (billed).** Same decision: 16 boundary fans, 596 crossings (37 each: Sanctum of All's names x Infinite
  Rage's targets x Calm Waters' discards), about 31 plans after each = 18,581 of its 27,690 units. Neither factor is large alone.
- **Overrun.** Budget 9,000 units; one identity pass costs 27,690 and is not cut inside, so the decision ends at 3.1x budget.
- Smaller: duplicate hand copies are separate option groups (the two Sanctum of All; interchangeable-copy fold priced at 1.65x of the
  search odometer); Utopia Sprawl emits 5 colours x hosts x 2 (up to 528 combinations, but only on turns 1-2, 2,749 billed units).
  Not drivers: Sterling Grove targets, Harvest colours (no game branch), the Aura host fold (1.09x).
Fixes that follow: (a) cast-dominance premise for the list (existing `CastDominanceFold`) and the same premise in the greedy walk, full
set first; (b) provider prunes of the crossing options; (c) the duplicate-legend fold. Baseline units: s1 40,989; s2 68,907.

## Part 2 (2026-12-27): in the tree
Built and tested. The draft's "cast everything first" playout is gone; the playout's walk now has an exact value bound
(`MTG_GREEDY_VALUE_BOUND`, checked by `MTG_GREEDY_VALUE_BOUND_VERIFY=1`). `ShrinesProvider` owns the cast order and the prunes.

Findings of the first test run, and what each was:
- Unit "idle pass missing" (5 checks): the test read the bare enumeration. With the land drop spent it never lists the pass, for any deck;
  every searched host appends it (`IdlePassMissing`). The tests now read the root menu a host scores, and also check that no fold removes
  the enumeration's own pass while the drop is open. `shrines_idle_pass_drop_spent` checks it in play.
- Three scenarios one turn late (Grove, Shattered Heights, Serra's Sanctum growth): fixture error. They resumed in main 2, which this deck
  does not play. They now resume in main 1. `shrines_all_decline_prune_on` had only Plains for a {2}{U} card.
- Behind the Heights fixture was a real gap: its target is our own creature, so discarding before combat costs an attacker, and the
  line "attack, then discard" was unfindable at any budget. `RestrictedSecondMainLive` opens a second main for that activation only.
- `ShrineTutorMenu(human)` let the provider narrow a person's menu when only a chooser was bound: fixed.
- The value bound had two defects, found by its verify mode (1,937 of 68,141 solves): it kept "nothing" where the walk takes a selection
  worth 0, and it could take the second of two identical Groves without the first.
- The cast-dominance fold missed every plan holding a Grove sacrifice or a Shattered Heights cast (seed 1, turn 4: 225,540 units).

## Chain 8 and the held-out comparison (2026-12-27, build of 6abbc212b; "before" is mtg.6, two builds earlier)
**Cost: not settled, probably over the bar.** Bar about 51.6K units a real game at d5 b20, bottoming excluded.

| Sample | Games | Units/game | Standard error |
|---|---|---|---|
| Cost seeds 101-124 | 24 | 46,709 | 9,472 |
| Held-out seeds, no mulligan | 200 | 59,993 | 8,204 |

- The cost seeds alone read as a pass; the larger sample does not. It holds only games without a mulligan, and those cost more in the 24 too
  (53,499 against 38,685), so neither figure is the deck's average. A few games carry it: the five dearest are 27% of the 200-game total
  (seeds 2033, 2231, 2168, 2134, 2135). 59 of the 200 are over the bar.
- CPU, held-out: 191 s a game (median 26), from 358 (median 128). Cost seeds with bottoming included: 452 s a game.

**Quality, paired held-out:** 200 seeds from 2005 to 2276, d5 b20: 14 a turn faster, 1 slower (seed 2184, T7 to T8), net -13 turns,
mean -0.065 (se 0.019), sign test p 0.001. Only games without a mulligan, so it says nothing about bottom choices. 60 games changed play.
Seeds 103 and 118 of the cost set are still a turn slower. Seed 2184 has no large-budget replay.

**Checks, all on this build:** units 215 of 215 (11 Panglacial); scenarios 873 of 873; edge bound 5,663 proofs checked, 0 unsound; value bound
34,720 solves, 0 diffs; mana oracle MISS 0, ORACLE-GAP 0; fd / nonconv 24 games, 0 lines; viewer-decision audit PASS (stand-in empty profile:
the deck has none).

**Seed 103 (T6 to T7) is budget, not the edge bound.** In every pass that ran, the bound gives the same estimate for all five turn-1 openings. It
makes the first pass cheaper, so b20 affords a second one, where the two Wild Growth openings tie at T7 and the first listed is taken. Without the
bound, b60 picks the same. At d3 with no budget limit the T1 dumps are identical and both arms win on T6.

**CPU no unit bills** (seed 103: 72K units, 406 CPU s). Turn-6 lists: 3.4M plans built, 118K kept. Each Utopia Sprawl offers every Forest-type
land times five colours, each combination is payment-checked, and the dedup then ignores which land was enchanted. The existing identical-host
fold rarely applies because the lands have different names. eac49644a (integrator 9) folds this earlier; not measured here.

**Not done:** the prune on/off comparison and the Panglacial bucket comparison (both wait for mtg.9); seed 118's cause; seed 114's turn 2
(83K units in one decision on mtg.7).
