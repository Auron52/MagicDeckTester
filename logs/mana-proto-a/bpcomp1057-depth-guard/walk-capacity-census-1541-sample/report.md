# Walk-capacity census: zero candidate gain can still require board widening

2026-12-16. A print-only `MTG_AUGMENT_WALK_CENSUS` diagnostic on isolated source `12efb9d919810fe486bfc784e58dfa1a4d58ad4f` (`HEAD:src` `7320d643454ae3eb12c458c2040b395a77cd9195`) records how `ResourceAugmentWalkExtra` returns. The source includes the earlier **default-off** group-bound probe; that flag stayed off. Built by `./build.sh` as optimized Release, binary SHA-256 `1c7c8721bbfab1982438b86a3231341f7b8e1ab9784d58266fa8d32a755ab7e4`. No source was integrated into prototype A.

The first two batches use ten preselected seeds per deck, every hundredth seed from 1541000 through 1541900, with the verified fresh block's flags and shipped play profile. Focused controls use Gods 1541804, Blood Sun 1541640, Hydras 1541284 and the EDF A-earlier seed 1541001. Every run uses one engine thread and the same per-game depth/budget as the fresh block. The archive verifier checks **all 25 win-turn, digest and unit rows** (including one flag-off Gods control) against the [published fresh population](../full-alpha-bloom-1541000-complete/report.md); every row matches.

| A sample | Walk calls | Returned zero | Positive bound | Candidate raw gain zero | Board supply above old bound |
|---|---:|---:|---:|---:|---:|
| Gods, ten seeds | 151,302 | 151,081 | 221 | 151,302 | 221 |
| Blood Sun, ten seeds | 93,659 | 79,661 | 13,998 | 93,659 | 13,998 |
| Gods 1541804 | 352,751 | 352,751 | 0 | 352,751 | 0 |
| Blood Sun 1541640 | 103,907 | 103,907 | 0 | 103,907 | 0 |
| Hydras 1541284 | 3,423 | 629 | 2,794 | 569 | 0 |
| EDF 1541001 (A earlier) | 287 | 101 | 185 | 56 | 0 |

In the ten-seed cost-deck samples, **every candidate contribution is zero**, but some calls still widen the scalar ceiling because the modeled *board* supply exceeds it by one or two. The first Gods examples have a lone untapped Reflecting Pool with old bound 0 and model board supply 1. The first Blood Sun examples have City of Brass, two tapped bounce lands, Copperline Gorge and Graven Cairns with old bound 4 and model board supply 5. These are observed boards, not proofs that the extra unit is engine-payable or useful. In contrast, Hydras has 2,854 calls with positive raw candidate contribution (2,794 positive final bounds), and EDF's known A-earlier seed has 230 such calls (185 positive finite bounds, one unbounded result).

This **rejects a generic candidate-only early exit**: it would discard board-only widening even when candidate gain is zero, and could discard useful lines without a proof. The one-game zero results from the prior [Gods profile](../gods-cpu-profile-1541804/report.md) were not representative of every sampled position. The next cost design needs either an exact cheap board-supply test plus a sound candidate-neutral proof, or a different way to reuse the full computation. Neither exists in this probe; there is **no measured CPU saving or deck closure**. The pattern makes the December 22 CPU gate more concrete while preserving the HOLD recommendation.

`verify-archive.py` checks the six enabled census summaries, the flag-off silence and all 25 raw rows in `rows.tar.gz`. `SHA256SUMS` checks the retained manifests, outputs and archive. The source diagnostic is default-off and remains only on the isolated probe branch.
