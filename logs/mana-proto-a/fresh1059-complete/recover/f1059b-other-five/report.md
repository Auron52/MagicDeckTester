# Frozen i137 fresh1059 Alchemist: five d8 recoveries

The first fresh1059 Alchemist later seed, 1523401, remains in its separate
one-worker profiled depth-8/unlimited run. The earlier 16 GiB two-worker
and 30 GiB one-worker attempts ended at caps before producing any result,
so the other five seeds were never reached. This archive gives those five
their own exact frozen-i137 A-only checks.

`../recover-frozen-other-aa.py` pins binary SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`,
source tree `af72a96edba169359c4d9b0ca5653be1109c6c9a`, and the
previous attempt's exact six-job manifest. It takes each original play
win turn from the published complete fresh1059 per-game archive. Every
replay below used one worker under a 4 GiB cap, exited 0, emitted one
depth-8/unlimited CLI banner and no forecast divergence, and produced
one complete win/unit pair.

| Seed | Original / A at play | A at d8/b0 | Units |
|---:|---:|---:|---:|
| 1523453 | 4 / 5 | **4** | 40,698 |
| 1523669 | 5 / 6 | **5** | 37,567 |
| 1523850 | 5 / 6 | **5** | 3,866 |
| 1523885 | 4 / 5 | **4** | 130,835 |
| 1523948 | 5 / 6 | **5** | 93,130 |

All five **recover** at the original play win turn. Candidate d8/b0
replays of these same five seeds also recover, but these frozen outcomes
stand on their own binary and source receipts. Seed **1523401 remains
unresolved** while its exact profiled run is live; an eventual memory-cap
exit without a win/unit pair will remain inconclusive, not a loss.

Each seed directory includes the exact one-game manifest, metadata,
batch streams, trace, win/unit pair and SHA-256 receipt. `summary.json`
lists the verified results. No shared defaults or adoption state changed.
