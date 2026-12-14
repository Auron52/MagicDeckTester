# Matched composite instruction-count screen

Frozen i137 and guard-on composite binaries ran the same 20 q1 jobs (200 games)
serially in frozen/candidate/candidate/frozen order, one worker per pass.
Both source trees, both binary hashes and the exact archived q1 job templates were pinned.
Every pass exited 0, and all 200 win turns, digests and unit counts in each pass match
the published frozen or candidate q1 per-game data. No shared default changed.

| Pass | User-space instructions |
|---|---:|
| frozen1 | 2,927,123,102,554 |
| candidate1 | 2,781,327,205,474 |
| candidate2 | 2,781,325,088,265 |
| frozen2 | 2,927,146,878,562 |

Candidate/frozen geometric ABBA ratio: **0.950187**.
Frozen repeat ratio: 1.000008; candidate repeat ratio: 0.999999.
Deterministic units on the same 200 games: frozen 8,391,488, candidate 8,654,012 (ratio 1.031285); 0 win-turn and 4 play-digest changes.
This counts user-space instructions in the engine, box wrapper and perf child tree;
the wrapper is small relative to the games. It is a focused matched q1 sample,
not a candidate-vs-frozen all-deck CPU estimate. It does not replace the serial
CPU replay prepared for after the long-tail d8 jobs or the strict quality gate.

`runs.tar.gz` preserves each pass stream, perf CSV and all 160 win/unit files;
`receipt.json` hashes the archive and summaries.
