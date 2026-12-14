# Dragonstorm losses: frozen control and explicit flag ablation

All focused candidate reruns match the complete 1525000 population
exactly in win turn, digest and units. All jobs exited 0 at the
Dragonstorm play profile (depth 5, 20 ms) with no forecast divergence.

| Seed | Arm | Frozen i137 | Candidate SEQ=0 | Candidate SEQ=1 |
|---:|---|---:|---:|---:|
| 1525305 | old | 5 | 5 | 4 |
| 1525305 | trial | 5 | 5 | 5 |
| 1525413 | old | 4 | 4 | 4 |
| 1525413 | trial | 5 | 5 | 5 |

`MTG_BP_DEV_SEQ_ALL=1` makes the original arm find a turn-4
win at 1525305; A remains turn 5. The second A-later game,
1525413, is present on frozen i137. Explicit guard 0/1 has no
effect on either seed. With both flags explicitly off, all four
candidate rows match frozen i137 in win turn, digest and units.
The composite fix improves the original arm on one seed but does
not close A’s finite-budget gap there. These two games leave
Dragonstorm net +0.002 on the full population, failing adoption.

An exploratory run with the flags unset is retained as evidence
of a setup error: this candidate source defaults SEQ_ALL to on,
so its four labels all measured the seq-on behavior. The explicit
ablation above is the valid comparison.
