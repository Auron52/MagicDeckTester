# Dragonstorm 1534904: fallback candidate costs

2026-12-15. An isolated default-off `MTG_LA_CAND_TRACE=<seed>` probe on private source commit `c7e3d3e2b5a1e55e0d5c6b5d24d986764106d9cd` (source tree `e00093bda1335fb7066fb1dc949e95d7c220fa9d`, Release binary SHA-256 `5e225b72a18c035cd5477a88d2a3b771250a74c2ab2c1fade0106da823a5d2f3`) measured work units per root fallback candidate in depths 2 and 3. The [runner](../run-dragonstorm1534904-la-candidate-cost.py) pins the exact seed, profile and composite flags. `source.patch` holds the 27-line probe addition over the prior pass-cost source.

Three one-game controls—original and A with the candidate trace on, plus A with it off—all exit 0, emit no forecast divergence, and reproduce the published game turns, digests and total units exactly: original T7/46,753 and A loss/36,908. A with the candidate trace off emits no `[la-cand]` rows. The per-pass costs match the [previous pass-cost control](../dragonstorm1534904-la-pass-cost-complete/report.md).

| Fallback pass and candidate | Original units | A units | Extra A units |
| --- | ---: | ---: | ---: |
| depth 2, `ci=0` Medallion | 1 | 1 | 0 |
| depth 2, `ci=1` pass | 561 | 568 | 7 |
| depth 2, `ci=2` pass | 628 | 635 | 7 |
| depth 2, `ci=3` pass | 431 | 438 | 7 |
| depth 3, `ci=0` Medallion | 1 | 1 | 0 |
| depth 3, `ci=1` pass | 1,448 | 1,590 | 142 |
| depth 3, `ci=2` pass | 1,522 | 1,673 | 151 |
| depth 3, `ci=3` pass | 1,365 | 1,537 | 172 |

The four candidate costs sum exactly to each pass total. All **486** extra A units are spread across the three pass candidates: 21 at depth 2 and 465 at depth 3. The Medallion candidate itself has no extra cost. `PlanDesc` prints these three plans as `<pass>` because it omits land choices, so this trace does not identify their distinct land pins or the nested operation charging the extra units. The prior [flag ablation](../dragonstorm1534904-la-flag-ablation-complete/report.md) attributes the extra work to core mana augmentation on this seed. A change to candidate ordering or the start gate is not justified by this cost attribution alone.

The independent verifier recomputes every candidate and pass sum from the raw stderr and matches all three game rows to the published values. The SHA-256 receipt checks every archived file. No candidate source, shipped profile, shared default, ground truth, reference game or adoption verdict changed.
