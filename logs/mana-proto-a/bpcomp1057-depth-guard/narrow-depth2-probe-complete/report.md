# Earlier nested breakpoint admission: depth 1 versus depth 2

**2026-12-17 diagnostic, not an adoption candidate.** On the same
suite-trained PGO binary and source tree as the fresh A block, we set
`MTG_BP_WAVE_RESERVE_PCT=0` in both arms and changed only `MTG_BP_DEPTH` from
1 to 2. Depth 2 puts rank-zero choices at the second breakpoint into the
ordinary node candidate list; deeper ranks remain in deferred waves. All
jobs used the A arm's shipped play profile. The verifier checks source and
binary identity, every manifest, and every win/digest/unit row.

| Focused witness | Depth 1 | Depth 2 | Depth-2 units |
|---|---:|---:|---:|
| Hydras 1541284 | T7 | T7 | 90,486, up from 77,389 |
| Storage Lands 1542271 | T6 | T6 | 57,283, up from 53,978 |
| Storage Lands 1542473 | T6 | T6 | 35,110, up from 32,090 |
| Blood Sun 1542373 | T7 | T7 | 86,785, up from 75,426 |
| Goblins 1526322 | T4 | **T3** | **1,800**, down from 109,782 |
| EDF 1542488 | T3 | T3 | 739, up from 650 |
| Elves 1542919 | T3 | T3 | 552, up from 521 |

The Goblins depth-2 T3 digest is `34b1c87e556b9bf2`, exactly the
published original-arm T3 digest. This is a strong witness that earlier
admission of a nested breakpoint choice can eliminate the separate
Goblins deficit; the prior continuation-cache charge diagnosis remains a
possible cause of why depth 1 reaches that choice too late. Depth 2 does
not restore either Hydras or Blood Sun without the reserve, and it did not
move the two sampled Storage wins.

On **all 34 fresh A-earlier seeds**, the two depth settings produce the
same win turns and play digests. Both reproduce 33 of the 34 fresh A wins;
reserve-off Blood Sun 1542373 remains T7 in both. Depth 2 changes search
units in 26/34 games and increases their pooled units from 283,254 to
320,095 (**+13.0%**). Thread CPU across these 34 short PGO jobs is
8,652→9,032 ms (**+4.4%**); this small selected set is not a block-wide
cost estimate. The focused seven-job CPU sum falls because Goblins ends
quickly, which shows why selecting only the repaired witness would misstate
cost.

This probe supports *targeted* earlier nested admission as part of a
same-node candidate stream, but a global depth increase spends more work
across the gain cohort and leaves the Hydras/Blood Sun scheduling conflict.
It does not justify a broad 69-deck run or a default change by itself. The
next private prototype should price eligible nested/wave candidates when
their base is scored, preserving the original base sequence and every rank
at unlimited budget. Its focused gate includes these seven witnesses before
population quality and CPU measurement.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here to check both
paired batches, their runner scripts and all raw receipts. No profile,
ground truth, reference, or shared-branch change follows from this probe.
