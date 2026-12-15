# AA 1523401 candidate depth-8 promotion hotspot (2026-12-15)

Two independent 20-second `perf record -F 19 -g --call-graph dwarf,16384 -p PID` captures attach to the **still-running** exact candidate A-only depth-8/unlimited replays of seed 1523401. They do not change either batch, flags, or binary. The binary is `S8/bpcomp1057/mtg-bpc1-dg`, SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`, source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`. Original captures remain in each scratch run; gzip copies are here.

| Capture | Engine PID | Cache budget / RSS cap | Samples / lost | Flat cycles in `__memcmp_evex_movbe` | Flat cycles in `DevSeqOpen` lambda |
|---|---:|---|---:|---:|---:|
| default-cache | 836550 | default / 24 GiB | 391 / 0 | 52.43% | 43.13% |
| 8g-cache | 857130 | 8192 MiB / 12 GiB | 394 / 0 | 53.85% | 39.46% |

The `memcmp` call stacks in both captures pass through `std::vector<int>::operator==` in `BpWaveWalker::DevSeqOpen`'s duplicate-slot promotion path. Together the two columns account for 95.56% and 93.31% of each narrow capture's sampled cycles. This is a **local hotspot**, not an all-game CPU estimate or a recovery result. Source inspection finds that `PromoteComposite` scans every waiting composite slot on a duplicate key even when no matching slot is pending. A separate source variant will test a negative hash filter; the measured candidate and both running replays remain fixed.
