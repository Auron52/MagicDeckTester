# Isolated promotion-index AA 1523401 perf snapshots (2026-12-15)

The isolated variant is commit `b399ad4c3`, source tree
`e4b0dd5d8126f931e8b0e9195e11cf4d8c439504`, Release engine SHA-256
`df02cab21f3b757df3362e213fd2cbecc04f73bd71aefd33b5015424529a50b9`.
Both captures sampled exact engine PID 896232 in its single-game AA 1523401
depth-8, unlimited-budget replay, with the candidate's manifest and flags.
The engine began at about 05:34 UTC and remained live after both samples.

| UTC capture end | Approximate engine age | Cycles sampled | Lost | Largest flat symbol | `__memcmp_evex_movbe` flat |
|---|---:|---:|---:|---|---:|
| 05:42:42 | 8 min | 388 | 0 | `std::_Hash_bytes`, 5.58% | 1.60% |
| 05:54:30 | 20 min | 390 | 0 | `BuildSimKeyBase`, 6.08% | 2.39% |

Each capture used `perf record -F 19 -g --call-graph dwarf,16384 -p 896232 -- sleep 20`.
The raw perf files are retained here, gzip-compressed, with the hashes in
`receipt.json`. In the fixed candidate's two earlier captures, 93–96% of flat
cycles landed in `BpWaveWalker::DevSeqOpen` and vector comparison; see the
[fixed-candidate hotspot report](../aa1523401-promote-hotspot/report.md).
The captures are at different elapsed times and search stages, and the variant
has not produced a terminal win row. They **do not establish a causal speedup**
or resolve the fixed candidate's recovery gate.
