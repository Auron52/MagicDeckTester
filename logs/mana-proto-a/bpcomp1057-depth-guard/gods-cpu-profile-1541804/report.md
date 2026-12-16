# Current-source Gods CPU profile: walk setup is a concrete cost target

2026-12-16. The [fresh 69-deck block](../full-alpha-bloom-1541000-complete/report.md) source `6385e446b` and its stamped PGO+LTO binary SHA-256 `83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39` were used for a one-game matched profile. Each job keeps the full block's arm flags, deck, play profile, seed 1541804, game index 1541804, depth and budget; only the chunk was reduced from ten games to one. `perf record -e cpu-clock:u -F 99 -g --call-graph dwarf,4096` sampled each arm separately, one engine thread in the small-job lane. No engine source was changed.

| Arm | Win turn | Per-game digest | Units | Game thread CPU |
|---|---:|---|---:|---:|
| Original | 5 | `2f0d1040577398e9` | 90,503 | 4.502 s |
| A | 5 | `2f0d1040577398e9` | 90,503 | 5.236 s |

Both game rows match the fresh archive exactly. In A's 566 user-CPU samples (zero lost), the `manasolve::play::AugmentWalkExtra` call tree has **9.72% inclusive sampled CPU**; `AugBuildCand` has 7.77% inclusive and overlaps that tree. The original arm has 494 samples (zero lost) and no A walk call. At this sample's 5.236-second CPU, the 9.72% share is about 0.51 s, roughly 69% of its 0.734-second A premium. This is a profiling estimate for one seed, not a block-wide attribution or a measured saving. The block-wide [route audit](../full-alpha-bloom-1541000-cpu-routes/report.md) separately shows Gods' 61.77 million prefilter rebuilds and only 1.7 seconds in the measured A gate across 1,000 seeds.

The next source candidate should reduce the repeated exact setup under `AugmentWalkExtra` while leaving its capacity bound, candidate set and payment gate semantics unchanged. It needs an off/on same-source digest and unit check, a matched PGO CPU screen, and the known A-gain controls before it can count toward the December 22 cost gate. This profile alone does not improve CPU or close a deck deficit.

The raw `perf.data` files are gzip-compressed beside this report, along with exact manifests, batch output and `.wins`/`.units` rows. To inspect a profile, decompress its `*.perf.data.gz` to a scratch file and run `perf report --stdio --children --sort symbol --call-graph none -i <scratch-file>`.
