# Keep Mana: amended static keep rule (curve check counts real early plays). MEASUREMENT ONLY

> **DELETED 2026-12-05 per USER.** The `MTG_CURVE_EARLY_PLAY` lever (and the `MTG_BATCH_MULL_STATS` diagnostic) has
> been removed from the engine. USER: *"We should not be changing the mulligans in order to get it below the gate."* /
> *"We don't need to optimize mulligans. That is what the mulligan profile does."* This document is kept as the record
> of what was measured.

The static keep rule (`curve_check`) is USER-owned policy. This document records a lever and its measurement. The
lever is **default OFF** and nothing has been adopted. Branch `keepmana-keep` (from `keepmana-prov` b6652e5c1, the
combined tree with the USER prunes and the discard buckets). Code commit 477e660e8.

USER (2026-12-04): *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting
it."*

## The amendment as built
- **`MTG_CURVE_EARLY_PLAY`** (heurarm slot `CURVE_EARLY_PLAY`, so it can be set per job; `EnvOn`; default OFF). In
  `AIEngine::KeepHand`'s curve check, a nonland counts at its **cheapest way to be started early**:
  `min(printed MV, suspend cost MV)` when the card has suspend (`suspend_time_counters > 0`; CR 702.62a: suspend is a
  special action from hand, for the suspend cost, any time the card could be cast). Everything else is unchanged: the
  `land_count >= 2` floor, `mulligan_count < 2`, and the one_drop / one_and_two variants, which read the same
  effective MV.
- **What it newly counts, across all of `cards.json`:** Search for Tomorrow (printed 3, suspend {G}), Rift Bolt
  (3, {R}), Keldon Halberdier (5, {R}). Lotus Bloom and Profane Tutor have printed MV 0 and were already counted.
- **"2-land ramp starts" needs no separate clause.** Both phase C hands (77015: Forest, Forest, Reclamation, Kruphix,
  Search, Stone x2; 77006: Misty, Forest x2, Reclamation, Ulamog, Kruphix, Search) already hold at least 2 lands. Their
  only missing "early play" is Search for Tomorrow's T1 suspend, which puts the third land in on T3. A Karoo (Simic
  Growth Chamber) is a land, not a nonland play. The deck's other ramp (Nature's Lore 2, Exploration 1, Omnath 2) is
  already at printed MV <= 2. Counting a Karoo or "a ramp spell castable off 2 lands" would add rules that no phase C
  game needed.
- **Diagnostic** `MTG_BATCH_MULL_STATS=1` (default off, never read by play) prints `[mull] job= gi= count=` per batch
  game, so the mulligan rate is read from the same pooled batch.
- Unit cases: `test/unit/test_keep_rule_early_play.cpp` covers the slot and its default OFF; both phase C hands flip
  from mulligan to keep at mulligan count 0 and 1; there is no change without Search, with a Karoo, or with Search and
  one land; one_drop reads the {G} suspend; and Rift Bolt counts under two_drop. `mtg-test`: 4586/4587 pass. The one
  failure is `tier2 overflow: concurrent per-thread stores`, which needs more than one core: it fails pinned to one
  core (`taskset -c 4`) and passes on two. It is unrelated to this change. `test/scenarios.sh`: 698/698.

## Decks it can touch
The only decks whose play can change are those that keep by the static curve check (no exhaustive keep table and no
keep model) and hold a newly counted card. **Only Keep Mana qualifies** (it is not in the suite yet). These suite decks
hold a newly counted card: 1 Drop Burn, Creature Burn, Midrange Burn, Modern RW Burn and Worldfire (Rift Bolt; Worldfire
also has Halberdier), and Hydras and Landfall (Search). All seven have keep tables, so the static path runs only for a
composition the table does not hold. Small A/B (40 games each, d3 b10, seed 64001, same pooled batch): **digests and
units are identical in all 7 decks.**

## A/B: Keep Mana, one pooled batch, 200 games per shape per arm
Binary 477e660e8 Release, 3 threads (cores 0-2), arms `MTG_CURVE_EARLY_PLAY` false/true via per-job `flags`. Held-out
seeds: d3 b10 61001, d5 b20 62001, 2HG d5 b20 (life 30, 2 heads) 63001. Unwon = 9. Scratch:
`build/scratch/kmkeep/ab/` (`mkab.py`, `ana.py`).

| shape | mull >= 1 (off -> on) | mull >= 2 | avg mulls | avg win turn off / on | paired on-off (se) | unwon | faster / slower | units/game off -> on |
|---|---|---|---|---|---|---|---|---|
| d3 b10 | 69.5% -> 45.5% | 46.5% -> 20.0% | 1.175 -> 0.655 | 6.025 / 6.010 | **-0.015 (0.043)** | 1 -> 2 | 24 / 19 | 126.4K -> 79.8K (**0.631x**) |
| d5 b20 | 69.5% -> 45.0% | 46.5% -> 21.0% | 1.175 -> 0.675 | 5.970 / 5.990 | **+0.020 (0.043)** | 3 -> 3 | 20 / 18 | 253.2K -> 149.3K (**0.590x**) |
| 2HG d5 b20 | 64.5% -> 44.5% | 40.5% -> 19.5% | 1.060 -> 0.645 | 6.250 / 6.305 | **+0.055 (0.046)** | 2 -> 4 | 16 / 19 | 325.7K -> 207.6K (**0.637x**) |

- Pooled over the three shapes: +0.020 turns (se ~0.026). This is inside noise, and the direction is not consistent
  across shapes. By comparison, `curve_check none` measured +0.180 (se 0.079) at 7.1x fewer units.
- **The gate's worst shape, 2HG d5 b20: 325.7K -> 207.6K units/game (0.637x).** Wall on this host was 26.9 -> 15.3
  s/game (noisy).

## Moved games: d8 b0 recovery (115 of 116 done)
Every moved game (56 slower, 60 faster) was replayed in both arms at d8 b0 (`build/scratch/kmkeep/rec/`, one pooled
batch, 4 threads). A keep-rule change does not take away an option; it changes the hand that is played. So the question
here is whether the moved games keep their sign when both arms play with perfect, clairvoyant search, and whether that
is symmetric.

| | slower at shape | faster at shape |
|---|---|---|
| keeps its sign at d8 b0 | 44 | 58 |
| tie at d8 b0 | 10 | 2 |
| flips at d8 b0 | 1 (2HG gi69: 7 -> 6 on) | 0 |

- Net turns over the moved games (on - off), shape -> d8 b0: d3 -3 -> **-11**; d5 +4 -> **-3**; 2HG +9 -> **+1**
  (gi98 excluded).
- **2HG gi98 (shape 5 -> 7): recovery pending.** At d8 b0 the off arm wins T5. The on arm was still running after
  2.7 h, and it was not killed.
- Most moved games keep their sign: the hand changes, so the game changes. Under perfect play the amended rule's hands
  are at least as good on d3 and d5 and about neutral on 2HG. The 10 slower games that tie at d8 b0 (d3 gi12/73/122/
  159/177, d5 gi19/176/185/190, 2HG gi131) are budget-limited at the shipped setting, not worse hands.
- **Not run: the shuffle-salt replays** of the 44 slower games that keep their sign
  (`docs/design/keepmana-perf.md` "Shuffle luck" method). The parent asked for the report before them. They are the
  next step if the USER wants per-game attribution beyond the symmetry above.

## USER decision (measurement only; nothing adopted)
The amended rule (Search for Tomorrow's {G} suspend counts as an early play) cuts the mulligan rate from about 67% to
about 45%. It cuts Keep Mana's units to 0.59-0.64x on every shape, including the gate's worst shape (2HG d5 b20, 0.637x).
Win turns are statistically unchanged: -0.015 / +0.020 / +0.055 (se about 0.045), pooled +0.020 (se about 0.026). At
d8 b0 the moved games net -11 / -3 / +1 (one 2HG game pending). The default stays OFF until the USER decides.
