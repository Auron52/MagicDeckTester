# Matched Jumbo 20 ms versus 24 ms CPU replay

The candidate binary replayed 400 matched shipped Jumbo seeds per arm in
serial 20/24/24/20 order, one worker per pass. Both known 20 ms loss
seeds are included. The source, binary, manifest templates and shared
flags were pinned. Every 20 ms win turn, digest and unit row matches
the published 5,000-seed candidate population; repeats at each budget
are identical. All passes exited 0.

| Pass | In-game thread CPU ms |
|---|---:|
| b20_1 | 106,753 |
| b24_1 | 117,751 |
| b24_2 | 113,067 |
| b20_2 | 105,712 |

24/20 ms geometric ABBA CPU ratio: **1.086171**.
20 ms repeat ratio 0.990249; 24 ms repeat ratio 0.960221.
At 20 ms: A earlier 0, later 2, paired turn sum +2.
At 24 ms: A earlier 0, later 0, paired turn sum +0.
Deterministic units old/A: 20 ms 2,819,474/2,982,382; 24 ms 3,095,688/3,265,923.
Budget changes: original []; A [{'seed': 1519021, 'b20_wt': 5, 'b24_wt': 4}, {'seed': 1520125, 'b20_wt': 4, 'b24_wt': 3}].
This focused CPU sample measures the budget change on these 400 seeds.
It is not an all-deck CPU estimate or an adoption decision.
CPU passes were pinned to core 2. Alchemist d8 tail at start: {'status': 'RUNNING', 'pid': 676305, 'affinity': [0, 1]}.
The one-core background tail is recorded; ABBA repeat ratios show observed drift but cannot prove zero shared-cache interference.
`runs.tar.gz` preserves every pass stream and win/unit row.
