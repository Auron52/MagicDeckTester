# Three cost decks: walk setup is only part of the CPU premium

2026-12-16. The current alpha-1.26/Bloom PGO+LTO binary (SHA-256
`83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39`)
replayed ten preselected seeds per deck, every hundredth from 1541000 to
1541900. Both arms used the [fresh population's](../full-alpha-bloom-1541000-complete/report.md)
job and process-wide flags, profiles and game indices. Each ran separately,
one thread under `box_lane`, sampled by `perf record -e cpu-clock:u -F 199
-g --call-graph dwarf,4096`. The archive retains every sample stack as
`*.perf.script.gz`, compact `perf report` tables, manifests, game logs and
stderr. **All 60 raw win-turn, digest and unit rows match the published
fresh block**, and all six profiles report zero lost samples.

| Deck | Original CPU | A CPU | Sample premium | Full-block premium | A `AugmentWalkExtra` inclusive CPU |
| --- | ---: | ---: | ---: | ---: | ---: |
| Blood Sun | 43.169 s | 44.572 s | +3.25% | +1.73% | 0.89% (~0.397 s) |
| Gods | 22.424 s | 22.996 s | +2.55% | +8.03% | 1.44% (~0.331 s) |
| Unpredictable Cyclone | 12.632 s | 14.999 s | +18.74% | +22.50% | 2.56% (~0.384 s) |

Blood Sun's A/original units are identical at 1,824,603; Gods' are
identical at 249,487. Cyclone A uses **959 fewer units** (860,741 vs
861,700) but 2.367 s more CPU. Its A `AskImpl` call tree accounts for
another 2.05% (~0.307 s) of sampled CPU. These are inclusive sampled
shares, not measured removable time. Even a hypothetical removal of both
trees would leave most of this Cyclone sample's premium. The
[block-wide route audit](../full-alpha-bloom-1541000-cpu-routes/report.md)
likewise found that removing all timed gate work would leave a 6.05%
overall premium. No source changed and no CPU saving was measured here.

A print-only `MTG_ENUM_STATS=1` rerun on the ten Cyclone seeds keeps all
20 raw rows exact. It reports 7,928,670 original vs 7,697,556 A
**projected odometer positions**, and 155,490 vs 155,409 entered subsets.
The projected positions are a sum of possible walk widths, not actual
visits. This sample does not support blaming Cyclone's CPU premium on a
larger candidate odometer alone.

The earlier [one-game Gods profile](../gods-cpu-profile-1541804/report.md)
put 9.72% of A CPU under `AugmentWalkExtra`; a focused Blood Sun 1541640
replay also put 4.68% there. The ten-seed shares above are smaller,
especially Gods, whose sampled premium underrepresents the full block.
This sample identifies limits of a walk-only cost fix, **not** a
population CPU forecast or a reason to drop useful A lines. A cost repair
still needs an exact source optimization and a measured matched population
screen. Adoption remains **HOLD**.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here. The
verifier checks exact raw game rows against the fresh archive, sample
counts, zero-lost receipts and the print-only Cyclone controls.
