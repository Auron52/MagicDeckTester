# Candidate d8 recovery on older Alchemist later seeds

Five of the six older fresh1059 Accomplished Alchemist later A games now
have a candidate depth-8/unlimited recovery verdict. The runner
`../recover-old-aa.py` verifies the candidate source tree, binary SHA-256,
archived [candidate play template](../old-aa1059-play/report.md), each
seed's original play-turn threshold and live memory before launching one
A-only job. Both composite comparison flags are on. Every completed job
below exited 0 with one CLI depth/budget banner, one win/unit pair, no
forecast divergence and a turn no later than original play. Each used
one worker under a 12 GiB cap.

| Seed | Candidate play original / A | Candidate d8/b0 A | Units |
|---:|---:|---:|---:|
| 1523453 | 4 / 5 | **4** | 41,337 |
| 1523669 | 5 / 6 | **5** | 37,581 |
| 1523850 | 5 / 6 | **5** | 3,873 |
| 1523885 | 4 / 5 | **4** | 133,412 |
| 1523948 | 5 / 6 | **5** | 95,562 |

Seed **1523401** exhausted its candidate 12 GiB cap after 10 hours with exit
137 and no win/unit row. The exact manifest, metadata, streams and SHA-256
receipt are [archived](1523401/receipt.json). This is **inconclusive**;
an exact candidate retry under a 24 GiB cap is running. The frozen-i137
A-only profiled run of that seed previously exhausted its 36 GiB cap without
a win/unit row. Neither binary has a recovery verdict for this seed.
The five candidate results do not stand in for frozen-i137 outcomes:
the two binaries have different source trees. Separate frozen-i137
replays of these five seeds also recovered; its first seed 1523401
remains the open part of that six-seed gate.

Each seed directory preserves the exact one-game manifest, metadata,
batch streams, trace, win/unit pair and SHA-256 receipt. `summary.json`
lists the checked results. No shared defaults or adoption state changed.
