# Current combined-source Gods CPU profile

2026-12-16. The first 200 Gods seeds of the fresh 1536000 population were
replayed once per arm on the exact combined-source PGO binary (`c02173b86`,
source tree `8b8debb6`, SHA256
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`).
The runs used the same published per-job flags and global composite/repair
flags, 32 workers, and `perf record -F 19 -g --call-graph dwarf,16384`.
Both engines exited 0. The [archive verifier](verify-archive.py) matches
all 40 job win averages, digests and search units to the published full
population and reconciles every retained perf sample period to the report.
There were zero lost perf samples.

| Measure, 200 games per arm | Original | A | A/original |
|---|---:|---:|---:|
| Search units | 9,333,352 | 9,333,298 | 0.999994 |
| Job thread CPU | 928.097 s | 1,007.764 s | **1.08584** |
| Sampled user cycles | 3.4224 trillion | 3.6842 trillion | **1.07648** |
| Perf samples | 19,095 | 20,741 | — |

Flat sampled-cycle differences, expressed as percentage points of the
original's total, locate added A-side work: `std::string::append` +1.319,
`StepKey` +0.495, `AugBuildCand` +0.388, `BoardFingerprint` +0.280, and
`MakeStep` +0.226. In the A call stack, about 0.83% of A samples in
`std::string::append` come through `StepKey → AugBuildCand →
AugmentWalkExtra → EnumeratePlansCore`. Those are separate flat symbols;
the call-stack percentage identifies an overlapping subset, so the
figures must not be summed as an end-to-end saving estimate. Other common
functions also use more sampled cycles. This is a concrete key-construction
hotspot on a deck whose game results and search units barely change; it
does not yet identify a verified optimization that preserves coverage.

The original and A passes ran sequentially while a one-core Alchemist
recovery and a short small-lane trace ran on the machine. `perf` itself
adds overhead. The 200-game slice and those load differences limit the
CPU ratio's precision; the result is an attribution probe, not the
69-deck CPU adoption estimate. It does not change the current candidate
or the hold-adoption verdict.

The archive retains exact manifests, runner, per-job streams, analyzer,
the derived result, both complete symbolized perf sample stacks and both
`perf report` texts. Raw `perf.data` files remain only in the candidate
scratch area because they total about 633 MiB; their SHA256 receipt is
retained here. The symbolized sample stacks preserve all 19,095 and
20,741 sample periods and call chains for independent inspection. Run
`python3 verify-archive.py` to check the durable receipts.
