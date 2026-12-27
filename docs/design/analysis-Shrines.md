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
