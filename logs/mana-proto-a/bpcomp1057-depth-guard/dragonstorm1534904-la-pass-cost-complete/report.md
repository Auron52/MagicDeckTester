# Dragonstorm 1534904: measured fallback start gate

2026-12-15. A 29-line print-only probe on isolated private source commit `f53f6daa99f2168a7123ee795a4ec7ad5976ad19` (source tree `8d6ecd66fdab600c431e273a29e7f5f04ec3d3e2`, Release binary SHA-256 `59e248bb6f30415fc0569312605cf9b73a9a4c7db553ba8648a4642cb14ba8e4`) measured per-pass work inside `TurnSolver::SolveWithLookahead`. `MTG_LA_PASS_TRACE=<seed>` defaults off; the archived `source.patch` contains the entire change. It prints the actual completed-pass units and the next-pass estimate and threshold, without changing the decision. The main prototype and pinned composite candidate source were untouched.

Three exact one-game controls used the published sixth-population per-job flags, shared composite flags, and seed 1534904: original with the probe on, A with it on, and A with it off. All engines exited 0, emitted no forecast divergence, and exactly reproduced the published original T7/digest `65e7f85dfebdb38d`/46,753 units and A loss/digest `9c02c8132daa2c40`/36,908 units. The probe-off A control emits zero `[la-pass]` lines. A fourth control pins a comparison-only 24 ms A budget and reproduces the earlier budget grid's T7/original digest/50,706 units.

The shipped 20 ms profile gives this fallback root an 18,000-unit budget. Its complete pass costs are:

| Turn-2 fallback pass | Original units | A units |
| ---: | ---: | ---: |
| depth 0 | 40 | 40 |
| depth 1 | 360 | 360 |
| depth 2 | 1,621 | 1,642 |
| depth 3 | 4,336 | 4,801 |
| depth 4 | 18,237, **T7 Territory line** | **skipped** |

After depth 3, original has spent 6,357 units; its extrapolated depth-4 cost is **11,598.33** against a start gate of **12,807.30**, so it enters and completes depth 4 with the permitted overrun (24,594 total). A has spent 6,843 units; its extrapolated cost is **14,037.52** against a gate of **12,272.70**, so it stops at depth 3 and chooses the no-win Medallion line. The difference arises from 21 additional units in A's depth-2 pass and 465 in depth 3, amplified by the gate's `previous_cost² / prior_cost` estimate. This is a measured *decision threshold*, not evidence that those 486 units are unnecessary work.

At 24 ms, A's root budget is 21,600 units. Its depth-0 through depth-3 costs are unchanged; the depth-4 estimate remains 14,037.52, now below the **16,232.70** gate. It enters, spends 21,622 more units (28,465 total), and finds the T7 Territory line. The earlier [exact candidate budget grid](../dragonstorm1534904-fallback-gate-complete/report.md) shows the same win turn and digest at 24 ms. A deck-wide budget increase remains unsupported: the other two Dragonstorm later seeds still fail at 24 ms, and at 32 ms the original loses its T4 line on 1525305. The next source investigation should apportion A's 486 extra units across the depth-2/3 fallback candidates and seek an exact saving that retains A's useful lines.

The independent archive verifier rechecks the four raw game rows against the published population or pinned 24 ms control and recomputes every pass-cost start-gate inequality from the archived streams. `SHA256SUMS` checks all files. No profile, adoption candidate, shared default, ground truth or reference game changed.
