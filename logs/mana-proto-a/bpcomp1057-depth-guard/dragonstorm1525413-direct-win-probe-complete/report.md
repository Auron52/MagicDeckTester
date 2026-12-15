# Dragonstorm 1525413 immediate-win trace scope (2026-12-15)

The isolated print-only flag `MTG_MANA_DIRECT_WIN_TRACE=1525413` was
placed before `SolveWithLookahead` returns a projected immediate winner.
It emitted **zero** menu lines at turn 4 in all four arms. This is a
negative diagnostic: it does **not** show that A drops an Apex of Power
winner from that menu. `MTG_PLAN_DUMP=4` and `=3` also emitted no
real-decision dump in separate scratch checks. The relevant search may
be hosted by value-play or by an earlier committed line; locate that
host before drawing a cause conclusion.

All four one-game runs used the exact Dragonstorm 1525413 job templates
from the pinned 1525000 population, common composite flags, one worker,
and the same isolated Release binary/source recorded in `meta.json`.

| Arm | Win turn | Digest | Units | FD | Trace lines |
|---|---:|---|---:|---:|---:|
| Original | 4 | `e6dd84a21e861709` | 15,026 | 0 | 0 |
| A default | 5 | `0d8c92ca96709aba` | 58,705 | 0 | 0 |
| A gate kept, Apex exempt | 4 | `e6dd84a21e861709` | 15,026 | 0 | 0 |
| A emission gate plus pay rescue | 5 | `0d8c92ca96709aba` | 58,570 | 0 | 0 |

The original and default A rows exactly match the [published population](../full-b24-1525000-complete/report.md).
The gate-kept and emission-gate rows agree with the earlier focused
comparison. `meta.json`, manifests, engine streams, wins, units and
action traces are retained here; `SHA256SUMS` covers those inputs and
outputs. No fixed candidate or shared default changed.
