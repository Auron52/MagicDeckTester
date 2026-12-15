# EDF mirror: six-block original-arm control

The isolated suite-trained PGO+LTO mirror binary replayed the
original EDF arm with `MTG_EDF_EMPTY_M2_MIRROR=1` on all six
published 1,000-seed blocks. Engine and raw-row checker exit 0:
600 jobs, 6,000 games, complete per-game win, digest, unit,
fingerprint and CPU receipts. The already archived mirror-on A
run supplies the matching A arm on these exact seeds.
Source tree `11553d2f4f1c09c445d5637aed82efc909ada9bf`; PGO binary SHA-256
`7f1ab7512b29cc1cf476c67db852a68eac43126b04a52a961b1b3932c6903c92`.

| Seed block | Original-on vs original-off net turns | A-on vs original-on net turns | A later games |
| --- | ---: | ---: | ---: |
| 1524000–1524999 | +0 | -8 | 1 |
| 1525000–1525999 | +0 | -4 | 0 |
| 1526000–1526999 | -1 | -1 | 1 |
| 1532000–1532999 | +0 | -2 | 0 |
| 1533000–1533999 | +0 | -1 | 2 |
| 1534000–1534999 | +0 | -6 | 1 |

Pooled A-on minus original-on: **-22** summed turns;
27 earlier and 5 later games.
Original-on changes 1
win turns from original-off. There are no original-on-only
forecast divergences. Every A-on later game versus original-on
is in the archived exact depth-8/budget-0 replay and recovers
by the matching original-on play turn.

The original-on run uses PGO and the archived A-on run used
Release; their CPU totals are not a causal arm comparison.
This is a same-seed source comparison, not a new held-out block.
The fixed composite candidate, shared defaults, profiles,
ground truth, references and HOLD adoption verdict are unchanged.
