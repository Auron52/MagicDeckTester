# Positive-budget bounded wave reserve: Hydras closes on the same seeds

2026-12-16. Private comparison source `adeeac97f` (tree
`b686d64021ee8da4d445dd80f13f443af61205f5`) keeps the default-off
10% breakpoint-wave reserve A-only, permits it only when unscanned base
choices are no more numerous than known breakpoint slots, and never cuts
after the remaining budget reaches zero. The optimized Release binary
SHA-256 is
`a5ba43df9ef3408f6053de5c8b1895878fe6fb142b58a9439361f6aabfd39c62`.
It replays all 6,900 A jobs and 69,000 games from the [published paired
fresh block](../full-alpha-bloom-1541000-complete/report.md) with its deck
settings and candidate flags. The engine ran 20:48:39–21:48:37 UTC with
32 workers. This is a same-seed quality screen against the published
original arm, not a clean same-run CPU comparison.

| Same 1,000 seeds per deck | Prior A | Corrected A |
|---|---:|---:|
| Decks net better / tied / worse | 7 / 61 / 1 | **7 / 62 / 0** |
| A-earlier / A-later games against original | 33 / 5 | **33 / 4** |
| A minus original summed turns | −29 | **−30** |
| A-only forecast divergences | 0 | **0** |

The sole win-turn or digest change from prior A is Hydras 1541284,
T7→T6 with the exact original digest. Its deck is net zero across all
1,000 seeds. All 33 known A-earlier games remain, and no new later game
appears. The 13 A forecast-divergence seeds match the published original
arm; no A-only report appears. The previous [fixed 10% reserve](../bp-wave-reserve-all69-1541000-complete/report.md)
made seven decks net worse and produced an A-only divergence. The
[bounded predecessor](../bp-wave-balanced-focused-rejected/report.md)
still lost Blood Sun 1541895 at zero remaining budget. This corrected
source restores that seed and the full Blood Sun, Cyclone, Hinata and Snow
deck rows in win turn and digest.

There are **454** A row changes including deterministic search units;
453 change units only. Total A units fall from 1,593,529,632 to
1,593,496,137 (−33,495, about −0.0021%). A four-game same-source
original-arm control matches the published original win turn, digest
and units exactly; the controls include Hydras 1541284, Blood Sun
1541895, Cyclone 1541067 and EDF 1541453. The 11-game A focused control
preserves ten previously endangered lines and improves Hydras 1541284.
Neither the small unit change nor this Release-only A replay demonstrates
a CPU reduction against the original arm.

This is **one same-seed quality closure**, not adoption. A fresh 69-deck
paired PGO+LTO block is required to test whether the changed budget charges
cause a new held-out deficit and to measure A/original CPU on the same
source. Exact depth-8/unlimited recovery remains required for every
A-later game in that block. Published Goblins +1, selected coverage
usefulness and the CPU premium remain open. Keep the recommendation
**HOLD** and all levers comparison-only.

`verify.py` independently reconciles the archived 13,800 raw `.wins` and
`.units` files, all job summaries, deck sums, changes, costs and forecast
reports against the published paired block, plus 15 focused A/original
controls in `controls.tar.gz`. Run it and `sha256sum -c SHA256SUMS` here.
`main69-table.md` lists all decks; the pinned runner and analyzer live one
directory above.
