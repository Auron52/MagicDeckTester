# Like-load 24-worker fast-empty promotion CPU replay

The fixed composite candidate and the isolated fast-empty promotion variant
replayed the same 80 shipped-setting jobs (800 games) per pass in
fixed/variant/variant/fixed order, each with 24 workers on cores 4–27.
All four passes exited 0. Every win turn, digest and search unit
matches the published fixed-candidate rows.

| Pass | In-game thread CPU ms | Started UTC | Ended UTC |
|---|---:|---|---|
| fixed1 | 3,351,927 | 2026-12-15T17:19:51.549156+00:00 | 2026-12-15T17:23:31.717968+00:00 |
| variant1 | 3,385,951 | 2026-12-15T17:23:31.726398+00:00 | 2026-12-15T17:27:00.223368+00:00 |
| variant2 | 3,360,023 | 2026-12-15T17:27:00.224802+00:00 | 2026-12-15T17:30:29.541650+00:00 |
| fixed2 | 3,396,410 | 2026-12-15T17:30:29.544790+00:00 | 2026-12-15T17:34:02.801704+00:00 |

Variant/fixed geometric ABBA ratio: **0.999664**.
Fixed repeat ratio: 1.013271; variant repeat ratio: 0.992342.
Every pass uses the same 24-worker configuration and 12 GiB
RSS safety cap. Both Alchemist tails had exited before this
run; available memory and empty background PID maps at each
pass start are retained in `result.json`. Repeat ratios show
remaining timing drift.
Forecast-divergence lines per pass: 0.

Two-pass A/original CPU totals: fixed 3,590,514/3,157,823 ms; variant 3,578,081/3,167,893 ms.
A extra CPU over original: fixed 432,691 ms; variant 410,188 ms.
These arm totals are descriptive because pass timing can drift.

| Deck | Fixed A CPU ms (two passes) | Variant A CPU ms (two passes) | Variant/fixed A |
|---|---:|---:|---:|
| AccomplishedAlchemist | 204,903 | 211,150 | 1.030488 |
| EldraziDisplacerFlicker | 399,305 | 408,396 | 1.022767 |
| Gods | 1,649,072 | 1,627,495 | 0.986916 |
| Snow | 859,148 | 861,551 | 1.002797 |
| UnpredictableCyclone | 478,086 | 469,489 | 0.982018 |

This is a focused incremental CPU sample, not an all-deck
CPU estimate or a new held-out quality population. This
ABBA checker verifies every game row against the published
fixed candidate and screens incremental cost at 24 workers.
`runs.tar.gz` preserves all pass streams and 640 win/unit files.
SHA-256 hashes are in `receipt.json`.
