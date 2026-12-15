# Emission gate with A payment rescue: focused probes

Two isolated, default-off source probes tested whether the old mana gate
could run **after** A's widened scalar odometer and retain a selection
whenever A can pay it. Neither is ready as a candidate mitigation.

| Probe | Dragonstorm 1525305 / 1525413 / 1534607 / 1534904 | Elves gains | EDF 1525080 |
|---|---|---|---|
| Published A / both default controls | T5 / T5 / T4 / loss | 3 retained | T7 |
| Selection-exact check only | T5 / T5 / T4 / loss | 3 retained | T7 |
| Gate's total bound plus selection-exact check, with A payment rescue | T4 / T5 / T4 / T7 | 3 retained | **T8** |

The full-bound probe also repairs Goblins 1526322 (T4→T3) and
UnpredictableCyclone 1525752 (T5→T4). Both probes' default arms match
the published A turns, digests and units exactly on all ten seeds; every
arm exits 0 with no forecast divergence. The selection-only probe is
byte-identical to A on all ten. The full-bound probe has one useful A
gain lost on EDF and leaves Dragonstorm 1525413 later than original.
It is rejected before any broader population or CPU trial.

The selection-only probe is commit `4ff8709e3b0f388ed54694f4f3859f5e9dd54711`,
source tree `3deb905a8345132d63de5357f989961dca0faa9c`, Release binary
SHA-256 `9ab6ba6be133ae617cedeba84eae44660024f73a9ffbb325b9adf0adae0172d5`.
The full-bound probe is commit `f2ca6a7a6c06743050e54bda06a606db6bf3712c`,
source tree `8d43fbae457437c094b4bfae713c4e4ccb664097`, Release binary
SHA-256 `dbe1769a7a156d2e4dd44fa3f72482ea51a8e8503d8dc301921e9e7a2cbbd25e`.
Both used the same ten one-game jobs from the six published populations,
one lane slot and a 4 GiB cap per arm. `source.patch` is the full-bound
source diff against the prior Apex exception branch.

The archived per-game telemetry shows the full-bound arm spends 25.612 s
of in-game thread CPU on EDF 1525080 versus 14.508 s for default A,
while both have positive A payment admissions (147 versus 141). This
is one game, not a CPU estimate for the source change. The gate can
change finite-budget search even when it rescues payable selections.
The 10-seed screen is too small for a deck-level claim, and it already
contains a counterexample to preserving useful A play lines.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to
recheck the raw controls. The runner is `../run-emit-gate-pay-focused.py`;
its final pinned commit reproduces the full-bound probe.
