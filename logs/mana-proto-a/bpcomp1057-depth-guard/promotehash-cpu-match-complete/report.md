# Matched promotion-index CPU replay

The fixed composite candidate and the isolated promotion-index variant
replayed the same 80 shipped-setting jobs (800 games) per pass in
fixed/variant/variant/fixed order, serially on core 2.
All four passes exited 0. Every win turn, digest and search unit
matches the published fixed-candidate rows.

| Pass | In-game thread CPU ms |
|---|---:|
| fixed1 | 2,873,946 |
| variant1 | 5,701,387 |
| variant2 | 5,346,848 |
| fixed2 | 4,844,955 |

Variant/fixed geometric ABBA ratio: **1.479636**.
Fixed repeat ratio: 1.685820; variant repeat ratio: 0.937815.
This ABBA ratio is **load-confounded**, so it is not a causal
source cost estimate. The first fixed pass began before the
fifth 28-worker population; its first eight Gods jobs finished
at 2026-12-15T11:24:27.418741+00:00, before that population started at
2026-12-15T11:42:02.307277+00:00. Both variant passes ran under a 28-worker
population, and the fixed repeat began under the sixth.
A separate like-load
24-worker ABBA follow-up is prepared after the sixth finishes.
Forecast-divergence lines per pass: 0.

Two-pass A/original CPU totals: fixed 4,126,850/3,592,051 ms; variant 5,821,064/5,227,171 ms.
A extra CPU over original: fixed 534,799 ms; variant 593,893 ms.
These arm totals are descriptive because the serial passes can drift.

| Deck | Fixed A CPU ms (two passes) | Variant A CPU ms (two passes) | Variant/fixed A |
|---|---:|---:|---:|
| AccomplishedAlchemist | 222,224 | 327,658 | 1.474449 |
| EldraziDisplacerFlicker | 408,130 | 590,065 | 1.445777 |
| Gods | 1,974,593 | 2,660,365 | 1.347298 |
| Snow | 995,708 | 1,486,292 | 1.492699 |
| UnpredictableCyclone | 526,195 | 756,684 | 1.438030 |

This is a focused incremental CPU sample, not an all-deck
CPU estimate or a new held-out quality population. The two
repeat ratios show observed timing drift. The full same-seed
identity archive establishes matching game rows, while the
load timeline prevents a source-only CPU conclusion here.
`runs.tar.gz` preserves all pass streams and 640 win/unit files.
SHA-256 hashes are in `receipt.json`.
