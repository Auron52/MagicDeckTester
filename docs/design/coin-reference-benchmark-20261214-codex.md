# Coin Flip ten-reference benchmark — 2026-12-14

Search matches or beats all ten user references: mean turn4.4 versus human4.9,
zero shortfalls and zero opening-hand mismatches. Seed1 improves5→3 and seed4
improves7→4; the other eight win on the same turn. This completes this reference
comparison, not the remaining artifact-generation gates.

Source c9aec00fb0c0af967049a904d9ab6256edc08f6b; immutable officialRelease engine
SHA256 a939463ee45ac9c74e3431cea1e74813b6a5192989a97bb03dd8c439d9ba0a33.
One pooled batch, two small-job slots, maxturns8, committed play policy (no explicit
--depth override). Quick ten-game development comparison; no wall-cost/PGO claim.
Exact reference mulligan/bottoming is forced and every opening hand is checked;
physical seeds1–10/globalindices0–9 stay paired. Cards/deck/profile and all ten
reference hashes match before and after execution. The companion JSON retains
these hashes, command, source, binary, summary and per-game rows. Originals intact.

Command in coin-viewer-controls-codex, using MTG_BIN pointing to the immutable
attempt4 engine:

```sh
bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- \
  python3 scripts/ref_bench.py --deck coin_flip --threads 2 \
  --json <scratch>/refbench/summary.json --log-root <scratch>/refbench/traces
```

Scratch root: build/scratch/coin-viewer-controls-20261214. Normal receipt
13:22:58UTC, launcher79943/driver79956, completionobserver305 delivered and drained.
The runtime test/ref_bench.json cache was not modified during the active landing
freeze; this tracked report preserves the measured result. The strict protocol
replay separately reproduces all ten recorded wins/turns with438interactive steps,
zero fallbacks/drift/divergence/enumgaps/contractfailures. These tests answer
different questions: reference reproducibility and autonomous search quality.

Next: finish viewer shared smoke/landing/deployment, then continue remaining Coin
readiness/settings and mulligan stages on a frozen source under the repository
workflow. No keep/value artifact has been generated or adopted by this benchmark.
