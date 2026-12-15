# Matched composite CPU replay

Frozen i137 and guard-on composite ran the same 80 q1 jobs (800 games) serially in frozen/candidate/candidate/frozen order, one worker per pass.
Both source trees, both binary hashes and the archived job templates were pinned.
Every pass exited 0; all win turns, digests and units match published per-game data.

| Pass | In-game thread CPU ms |
|---|---:|
| frozen1 | 1,233,126 |
| candidate1 | 1,245,515 |
| candidate2 | 1,234,857 |
| frozen2 | 1,235,537 |

Candidate/frozen geometric ABBA ratio: **1.004734**.
Frozen repeat ratio: 1.001955; candidate repeat ratio: 0.991443.
Deterministic units: frozen 25,610,120, candidate 27,727,367 (ratio 1.082672); 0 win-turn and 6 digest changes.
This is a focused matched q1 CPU sample. It is not an all-deck CPU estimate or the adoption gate.
CPU passes were pinned to core 2. Alchemist d8 tail at start: {'status': 'RUNNING', 'pid': 676305, 'affinity': [0, 1]}.
The one-core background tail is recorded; ABBA repeat ratios show observed drift but cannot prove zero shared-cache interference.
`runs.tar.gz` preserves all pass streams and 640 win/unit files; `receipt.json` hashes the archive.
