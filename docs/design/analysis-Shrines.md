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
- Unverified: Puca's Mischief's searched exchange may be dead in real play (UpkeepPinExpiry clears its pin first).
