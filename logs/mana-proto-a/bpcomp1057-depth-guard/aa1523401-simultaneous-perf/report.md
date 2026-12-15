# AA 1523401 simultaneous fixed/variant perf snapshots (2026-12-15)

Two 20-second `perf record -F 19 -g --call-graph dwarf,16384` captures ended
at 06:50:08 UTC on the same host. Both engines were running the same pinned
Alchemist 1523401 A-only depth-8/unlimited manifest and shared flags. The
fixed candidate (`65b01c460`, binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`)
was sampled by exact PID 836550 at about 4 h 14 m engine age. The isolated
promotion-index variant (`b399ad4c3`, binary SHA-256
`df02cab21f3b757df3362e213fd2cbecc04f73bd71aefd33b5015424529a50b9`)
was sampled by exact PID 909441 at about 34 m engine age.

| Engine | Samples | Lost | `DevSeqOpen` lambda flat | `__memcmp_evex_movbe` flat | Largest flat symbol |
|---|---:|---:|---:|---:|---|
| Fixed candidate | 388 | 0 | 54.38% | 33.48% | `DevSeqOpen` lambda |
| Hash variant | 385 | 0 | no sample in this symbol | 1.36% | `BuildSimKeyBase`, 4.29% |

The fixed capture also assigned 2.15% to vector equality and 1.65% to
`memcmp@plt`, consistent with the two earlier fixed-candidate hotspot
captures. The variant capture has no dominant promotion scan. The raw perf
files are retained here, gzip-compressed, with SHA-256 hashes in
`receipt.json`.

The engines were at **different search stages** despite the simultaneous
capture. These short windows support the promotion-scan diagnosis and show
that the variant was spending CPU elsewhere at that moment; they do not
measure a causal end-to-end speedup, prove semantic identity beyond the
focused replay receipt, or settle the fixed candidate's recovery gate.
