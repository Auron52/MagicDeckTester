# Gods StepKey batching: isolated CPU probe, rejected

2026-12-16. An isolated source variant buffered the writes in
`StepKey` before appending to its string. It replaced the 36 `KeyInt` and
seven `KeyStr` calls without changing their order or arguments. The source
diff is `source.patch`; it was committed only on the private
`wip/mana-proto-a-keybatch-20261216` branch at `a300a776a`. The combined
adoption candidate and its defaults were not changed.

The base is combined candidate source tree
`8b8debb67739aa68da565f1373a0bb8537c32a28`, PGO binary SHA-256
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`.
The variant is source tree `69a34b75a979688b7a9c3a26a75076392d0cf0e8`,
PGO binary SHA-256
`24d9cb36dd0d782489c51c114809e1f359bcd34808b0352682a0542cc99e8a3e`.
Both were built with `./build.sh pgo`; the variant's training completed
360 jobs and 9,526 games. The trial used the same 200 Gods seeds, manifest,
global flags, 32 workers and 28 GiB RSS cap as the [published Gods CPU
profile](../gods-current-cpu-profile-complete/report.md). The runs were
serialized under the big-run lock on the same machine.

The variant Release build first reproduced all 20 published A-side job
results: 200 games, win averages, digests, 9,333,298 units and three
forecast-divergence messages. Four alternating PGO passes also reproduced
all 20 published job results, units and divergence counts each time:

| Pass | Thread CPU, ms |
|---|---:|
| Base 1 | 970,621 |
| Variant 1 | 980,642 |
| Variant 2 | 989,946 |
| Base 2 | 1,014,505 |

The variant/base mean CPU ratio is 0.99268, an apparent 0.73% saving.
The two base passes themselves differ by 4.52%, which is larger than the
apparent saving. A following paired `perf stat` run found 6.0919 trillion
retired user instructions and 3.7026 trillion user cycles for base versus
6.0293 trillion instructions and 3.6592 trillion cycles for the variant:
1.03% fewer instructions and 1.17% fewer cycles. Its recorded user+system
CPU time **increased** from 974.7 s to 993.9 s. This shows a small
instruction-count reduction, but does not show a reliable end-to-end CPU
saving. It cannot close the current candidate's roughly 8–9% Gods A-side
premium or establish an all-deck cost improvement. **Reject this source
variant for the combined candidate.**

The raw job output, stderr, `perf stat` counters, manifest, run scripts,
metadata and source patch are archived here. `identity.json` was written
before the variant commit, so its `source_tree` field records the previous
HEAD rather than the dirty source that was actually built; the variant
source tree above is the committed `HEAD:src` and matches its PGO
`SRC_TREE` receipt. `cpu.json` has the correct committed source tree.
Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to check
the archived measurements.
