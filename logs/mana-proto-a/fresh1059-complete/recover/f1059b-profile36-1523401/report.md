# Profiled Alchemist 1523401 depth-8 recovery

Frozen i137 binary SHA-256 `9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`; source tree `af72a96edba169359c4d9b0ca5653be1109c6c9a`.
Job template matches the 30 GiB attempt byte-for-byte; one A-arm game at depth 8/unlimited.
Engine exit `137`; 1 CLI banner; 0 forecast divergences.
Published play: original T4, A T5. Depth-8 A: —; **inconclusive (no completed game)**.
A cap exit without a completed win/unit pair is inconclusive, not an A loss.

Jemalloc profiles: 320; largest estimated live heap: `heap.616248.319.i319.heap` (38,239.6 MB estimated; 8,402,343 raw sampled bytes).
`peak-profile.txt` is the symbolized in-use allocation sample for that interval; it does not itself establish a recovery verdict or prove a leak.
