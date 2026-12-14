# Gods 1519162: per-pass composite handouts

2026-12-14. This is a diagnostic on the private composite candidate branch,
not a proposed default. Candidate commit `f48cb46d1` adds two print-only fields
to `MTG_P17_LEDGER`, after its charged-unit site fields: shipped-scope and
composite breakpoint handouts. It uses the existing `BpCompCensus` counters.
The Release binary is `S8/bpcomp1057/mtg-bpc1-p17h`, SHA-256
`ee2d41ca02408779af9e5fae82031628fd21fd67acc0fd051345ee75ec05d30c`;
`HEAD:src` is `27bea7356560f785a129c6887bb02d3722b06b97`.

`run.py` copied the archived one-game Gods 1519162 original-arm manifest at
depth 6 and 20 ms. Separate processes set `MTG_BP_DEV_SEQ_ALL=0/1` with
`MTG_P16_TRACE=1`, `MTG_P17_LEDGER=1`, the unit dump and FD oracle. Both
completed, emitted no FD, and exactly reproduced the previously archived
win turn, digest and units:

| Lever | Win turn | Digest | Units |
| --- | ---: | --- | ---: |
| Off | 7 | `acc05fecc262009e` | 57,019 |
| On | 8 | `52fbf903f45d52f8` | 79,930 |

The same turn-3 main-phase decision has state key `b6c9479239172ee9` in
both arms. Its first H4 pass costs 3,281 units with the lever off and 16,042
on, as in the earlier P17 ledger. **Neither H4 pass hands out a composite
variant.** The lever-on game's 437 composite handouts are accounted for by
other recorded passes: turn 1 H4 10 and H5 318, turn 3 later H3 29, turn 4
H2 7, and turn 5 H3 73. The 437 total matches the earlier whole-game census.
Therefore the H4 cost increase cannot be attributed to composite variants
handed out *inside that pass*. Earlier search/cache history and the candidate's
soft latent records remain possible contributors; this count does not prove
which one is responsible.

`P17_HANDOUT_ISOLATE=1` repeats the pair with `MTG_P17_ISOLATE=1`, which clears
the decision caches at each decision entry. Those runs are diagnostic because
they change the search context. Both still have the same win turns and digests
as above, at 66,076 off and 98,302 on units. Their turn-3 H4 passes both cost
16,042 units, visit 1,077 nodes, record 612 no-win game-line-cache hits, and
hand out zero composite variants. Lever-off then commits depth 4 at 17,668
turn-3 units; lever-on runs a later H3 deferred pass (383 units, 18 composite
handouts), reaches 18,073 turn-3 units and commits depth 3. The isolated
pair shows that prior decision cache state accounts for the *difference in
H4 cost* between the default off/on runs. It does not establish that the
cache is incorrect or that disabling it is a safe production change.

The candidate remains on hold. A repair needs to retain EDF's recovered
composite line and the original Gods T7 result at its shipped 20 ms setting,
then pass a broad held-out quality and CPU check.
