# Haste-pair augmentation split: seven-block Jumbo screen

The isolated source branch at `b578c2b0aa8fd2511e2212d8212c57dfdbf5d5b9`
adds default-off `MTG_AUGMENT_HASTE_SPLIT=1` to the A enumerator. It bounds
selections omitting a haste grant or a mana dork separately, while retaining
unbounded exploration for selections that contain the pair. The paired runs
used the same candidate PGO+LTO binary (`SHA256
5981d590ed3b3339911a6e3cc939913d49ed6061116629afb0671875a3f7fc9b`),
32 workers, and seven 1,000-seed Jumbo blocks: 1519–1523, 1533, 1534.
This branch descends from review commit `c1de990b1` and uses its simplified
hard composite scope, not the published fixed candidate at `841e0598e`.
Its quality totals must not be pooled with the published candidate.
All jobs exited 0. No run emitted forecast divergence or a haste-split
verification violation. `runs.tar.gz` contains the manifests, full engine
streams, per-game win/digest/unit rows, and job summaries.

| Jumbo setting | Paired seeds | A earlier / later | A minus original summed turns | A/original thread CPU |
|---|---:|---:|---:|---:|
| Shipped 20 ms, cut enabled | 7,000 | 0 / 1 | **+1** | 1.266 |
| Comparison-only 24 ms, cut enabled | 7,000 | 0 / 0 | **0** | 1.246 |

At shipped 20 ms, seed 1520125 remains original T3 / A T4. An exact
new-source depth-8/unlimited replay gives T3 in both arms with the same
digest and no forecast divergence. The source-off A-only control on the same
7,000 seeds confirms the cut's direct effect: it repairs 1519021 and 1533316
from A T5 to T4, with two further digest-only changes and no new A-later
turn. Relative to source-off A, the enabled cut reduces deterministic search
units 2.59% (55,026,133 to 53,601,954) and has 2.07% more observed thread CPU
(1,686,529 to 1,721,373 ms). These sequential full-core passes were not
ABBA-repeated, so this small source-on/off CPU difference can include drift. Without the cut, A's paired Jumbo turn sum is
+3; with the cut it is +1. Thus it is a partial source repair, not deck closure.

The 24 ms comparison ties all seven blocks, but the known focused 24 ms
control already tied the remaining witness without this source cut. The
budget increase is therefore an alternative comparison, not evidence that
the source change alone closes Jumbo. Its CPU cost and the remaining
Dragonstorm/Goblins deficits still matter to adoption.

The 69-deck ten-seed-per-deck verification mode evaluated would-be cuts and
found zero emitted-plan violations or forecast divergences in 1,380 paired
games. The enabled mode changed no win-turn or play-digest row in that sample;
only two Jumbo unit rows changed (aggregate A units 17,421,830 to 17,421,647).
The original arm was byte-identical in every per-game row and unit count.
The verification mode is an empirical soundness check, not a formal proof.

This is comparison-only. The candidate source branch is pushed; no shared
source, profile, default, ground truth, or reference has been adopted.
