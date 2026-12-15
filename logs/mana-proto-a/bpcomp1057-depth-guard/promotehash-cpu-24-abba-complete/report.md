# Like-load 24-worker promotion-index CPU replay

The fixed composite candidate and the isolated promotion-index variant
replayed the same 80 shipped-setting jobs (800 games) per pass in
fixed/variant/variant/fixed order, each with 24 workers on cores 4–27.
All four passes exited 0. Every win turn, digest and search unit
matches the published fixed-candidate rows.

| Pass | In-game thread CPU ms | Started UTC | Ended UTC |
|---|---:|---|---|
| fixed1 | 3,997,079 | 2026-12-15T16:34:46.777996+00:00 | 2026-12-15T16:38:55.409590+00:00 |
| variant1 | 4,127,615 | 2026-12-15T16:38:55.410844+00:00 | 2026-12-15T16:43:02.993360+00:00 |
| variant2 | 3,967,112 | 2026-12-15T16:43:02.995001+00:00 | 2026-12-15T16:47:02.690061+00:00 |
| fixed2 | 3,973,801 | 2026-12-15T16:47:02.692260+00:00 | 2026-12-15T16:51:03.567984+00:00 |

Variant/fixed geometric ABBA ratio: **1.015342**.
Fixed repeat ratio: 0.994176; variant repeat ratio: 0.961115.
Every pass uses the same 24-worker configuration after the
sixth heldout run finished. Available memory and the two
concurrent Alchemist tail PIDs at each pass start are retained
in `result.json`. Repeat ratios show remaining timing drift.
Forecast-divergence lines per pass: 0.

Two-pass A/original CPU totals: fixed 4,242,145/3,728,735 ms; variant 4,308,192/3,786,535 ms.
A extra CPU over original: fixed 513,410 ms; variant 521,657 ms.
These arm totals are descriptive because pass timing can drift.

| Deck | Fixed A CPU ms (two passes) | Variant A CPU ms (two passes) | Variant/fixed A |
|---|---:|---:|---:|
| AccomplishedAlchemist | 255,409 | 254,931 | 0.998128 |
| EldraziDisplacerFlicker | 487,689 | 493,085 | 1.011064 |
| Gods | 1,914,313 | 1,938,001 | 1.012374 |
| Snow | 989,302 | 1,032,593 | 1.043759 |
| UnpredictableCyclone | 595,432 | 589,582 | 0.990175 |

This is a focused incremental CPU sample, not an all-deck
CPU estimate or a new held-out quality population. The full
same-seed identity archive establishes matching game rows;
this ABBA run measures incremental source cost at 24 workers.
`runs.tar.gz` preserves all pass streams and 640 win/unit files.
SHA-256 hashes are in `receipt.json`.
