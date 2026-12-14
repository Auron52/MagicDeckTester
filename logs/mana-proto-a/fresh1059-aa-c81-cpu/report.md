# Fresh1059 Accomplished Alchemist c81: CPU outlier

Frozen i137, held-out seeds 1523810–1523819, profile play settings (depth 5,
20 ms). `manifest.json` contains the two jobs copied from the live fresh1059
manifest; `batch.out`, `batch.err`, `.wins` and `.units` are exact paired
receipts captured after those jobs completed. `source.json` pins the population
manifest and binary hashes. The full fresh1059 population is still running.

| Arm | Ten-game thread CPU | Deterministic units | Average win turn |
|---|---:|---:|---:|
| Original | 81,193 ms | 718,326 | 5.5 |
| A | 1,374,619 ms | 779,239 | 5.5 |

A uses **16.93 times** the original's job thread CPU for only **1.085 times**
its charged units. Seed 1523817 accounts for most of the time: both arms have
no win by turn 8 and the same terminal fingerprint, but the per-game
`[mana-play]` lines report 47.1 seconds original versus 1,332.4 seconds A of
thread CPU. A's line records 110,150,041 budget-bind reads versus 3,135,235
original, 86,467,921 augment gate asks, and 116,645 payment-repair probes.
The repair timer alone records 1,050.7 seconds, about 79% of A's game CPU and
82% of the arm-to-arm difference. Those counters come from
`src/ai/manasolve/Play.cpp`; `cpu=` is per-job thread CPU in `BatchRunner`.
The ordinary-payment probe completes 110,870 of its 116,645 calls (95.0%);
each such call verifies the ordinary whole apply on a copy before the search
applies the plan itself. Its timer identifies repeated successful probes as
the costly site, without proving which work inside them dominates or that a
different repair schedule is safe.

This is a **cost attribution**, not a quality regression on c81 or a proven
root cause of the repeated repairs. The other nine games and all per-game
units are retained in the receipts. On the 39 complete fresh1059 deck slices
available at capture, A/original thread CPU is 1.1258 and deterministic units
are 1.0023; that population ratio is provisional and includes this outlier.
The full 69-deck result is needed before judging the population CPU bar.

## Complete Alchemist deck slice

`whole-slice/` preserves all 2,000 per-game `[mana-play]` lines and all 200
completed job lines, compressed without changing their contents. Its
`summary.json` was derived from exactly 1,000 games and 100 jobs per arm. A
uses 3,300,285 ms thread CPU versus 1,554,446 ms original (2.123×), while
charged units rise only 19,297,644→19,569,770 (1.014×). A's repair timer
sums to 1,219.7 seconds, about 70% of the 1,745.8-second arm-to-arm CPU
difference. Of 564,294 ordinary-payment probes, 547,331 complete (97.0%).
The c81 pair accounts for about 74% of the deck slice's CPU difference, but
the remaining jobs still cost more than original. These timers may overlap
other nested counters, so their categories should not be summed as disjoint
CPU costs. The full 69-deck population is still running.

## Earlier independent seed block

`previous-f1051-c22/` archives the same two-arm receipts from the already
complete fresh1051 population, using the same frozen i137 binary and seeds
1520220–1520229. Its ten-game jobs use 25,375 ms original versus 303,518 ms
A thread CPU (11.96×), while units rise 294,559→329,942 (1.12×). On seed
1520223, both arms win turn 5 with the same terminal fingerprint; A's
per-game line records 275.3 seconds in 31,056 payment-repair probes, against
287.1 seconds total game CPU; 30,922 probes complete ordinarily (99.6%).
Thus the repair-heavy tail is not unique to
fresh1059 c81. The c22 chunk has a separate A later game; its cost example
does not establish a quality result for that seed.

## Exact one-game call-stack diagnostic

`perf-1523817-run.py` replayed the A arm of seed 1523817 on the frozen i137
binary under a one-slot 8 GiB lane. It reproduced the published no-win result,
digest `9144ec004c839524`, and 487,906 units exactly. The finished 19 Hz
DWARF capture has 10,810 samples and zero lost samples. `perf-1523817/`
preserves the verified output, counters, symbol tables and a SHA-256 receipt
for the raw `perf.data` retained on the build volume. The one-worker replay
used 519.5 seconds of thread CPU; its time is a diagnostic and cannot be
compared directly with the 28-worker population's 1,332.4 seconds.

Direct sampled cycles are spread over `std::_Hash_bytes` (5.95%), `memmove`
(4.35%), mana `RunFlow` (7.48% across two symbols), `operator new` (3.49%)
and `Action` copying (3.21%). Symbolized inclusive stacks put 59.48% through
`AskImpl`, 49.36% through `ResourceSolver::SolveModel`, and 10.95% through
`AugmentAdmits`. These percentages overlap; they identify the repeated mana
solver path, not distinct buckets to sum. The replay itself reports 116,645
repair probes, 110,870 ordinary completions and 432.1 seconds inside the
ordinary-probe timer. Its sampled stacks attribute only 0.34% to
`CheckScript`, inconsistent with that direct timer: deep stack unwinding is
incomplete here. The timer remains the stronger site measurement. This
profile does not establish that skipping the verification apply would be safe
or that it accounts for all solver work. Preserve the useful payment lines
while investigating an exact reuse or a narrower, proven admission gate.
