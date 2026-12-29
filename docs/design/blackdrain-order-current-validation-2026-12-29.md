# Black Drain: current-source check of the reviewed cast order

The USER reviewed the complete Black Drain order through revision 5 on
2026-12-04, including Thoughtseize before Hymn and the main-2 removal
positions. It ships default ON as `MTG_BLACKDRAIN_CAST_ORDER`. The
current `--cast-order-report` has a distinct rank for each of its 21
nonland main-deck names. The cast positions, Liliana abilities and
Vito's activation follow the reviewed table in
`docs/design/blackdrain-cast-order-2026-12-04.md`. The earlier deck
integration accepted revision 5 with no slower suite game in any tier.

## Fresh paired pilot

Binary `build/scratch/phantom/mtg.ph4`, guarded source `1d37e0e50`.
The shipped profile and value play were used at depth 5 / 20 ms. Arms
differ only in `MTG_BLACKDRAIN_CAST_ORDER`. Standard had 1,000 pairs
from seed 9840001; 2HG had 500 pairs from seed 9850001, 30 starting
life and two opponent heads. Each pair shares seed and game index.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 0 | 1 | 156 | 0.95449 | 0.95931 |
| 2HG | 500 | 0 | 0 | 88 | 0.94666 | 0.95020 |

The standard slower game is index 777, T4 to T5. On current source,
both arms win T4 at depth 5 / 100 ms and at depth 8 / unlimited budget.
It is a budget-sensitive result, not a lost line. The pilot and exact
replay artifacts are in `build/scratch/blackdrain-order-current/`.

## Independent held-out paired check

The pilot was net one turn slower in standard, so it was insufficient
for the deck-level adoption bar despite the successful recovery check.
An independent 2,000-standard / 1,000-2HG holdout used seeds from
9880001 / 9890001. Only the order flag differed.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 2,000 | 2 | 0 | 297 | 0.96020 | 0.97301 |
| 2HG | 1,000 | 2 | 1 | 173 | 0.92013 | 0.96075 |

The 2HG slower game is index 372, T5 to T6 at the shipped depth-5 /
20 ms setting. The exact per-game seed is 9890373 (base 9890001 plus
index 372). On that seed, both arms win T5 at depth 5 / 100 ms and at
depth 8 / unlimited budget. A first replay used the next seed by
mistake and was discarded; `replay-exact.json` is the corrected run.
The holdout and replay artifacts are in
`build/scratch/blackdrain-order-holdout/`.

**Verdict:** the complete USER-reviewed order remains default ON and
passes current-source validation. Both sampled slow games recover with
more search, and the independent holdout is net faster in each format.
