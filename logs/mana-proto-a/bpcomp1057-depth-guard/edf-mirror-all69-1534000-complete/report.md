# EDF mirror: sixth-block all-deck integration screen

This is a same-seed source comparison against the published
1534000–1534999 shipped-settings block, not a new held-out
population. The isolated PGO+LTO mirror binary ran 69 trial
decks (6,900 jobs / 69,000 games), then the original EDF arm
(100 jobs / 1,000 games), with `MTG_EDF_EMPTY_M2_MIRROR=1`.
Both engine runs and the independent raw-row checkers exited 0.
Source tree `11553d2f4f1c09c445d5637aed82efc909ada9bf`; binary SHA-256
`7f1ab7512b29cc1cf476c67db852a68eac43126b04a52a961b1b3932c6903c92`.

Against the matching original arm, deck totals are
**6 better / 62 tied / 1 worse**.
EDF mirror-on A minus mirror-on original: **-6** summed turns
over 1,000 paired seeds (published A/original: -5).
The mirror changes 0
original-arm EDF win turns versus the published source.
All 4 mirror-on later games versus
the matching original arm recover at exact depth 8/budget 0;
the five pinned sixth-block replay jobs all exited 0 with no FD.
Additional forecast divergences: trial 0, original EDF 0.

The trial run uses PGO and the published baseline used Release;
cross-run CPU ratios are descriptive. The two mirror-on EDF
arms use the same PGO binary, but ran at different times.
Raw win/unit rows, engine streams, manifests, per-game CPU
records, depth-8 receipts and source scripts are archived here.
The fixed composite candidate and HOLD adoption verdict remain
unchanged; shared defaults, profiles, ground truth and references
were not changed.
