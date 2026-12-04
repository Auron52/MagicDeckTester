# ctrl-perf report (2026-12-04)

Design doc with every number: `docs/design/control-replay-cost.md` (section 4).

## Fix 1: `MTG_STAGEB_CUT` (524f0b7d9, default ON, sound identity fold)
- Hinata gi10 / gi13 digests identical (69ba62b430a84231 / 5a028d5d937b043e), units identical.
- Census off, concurrent: gi10 398 -> 280 s, gi13 490 -> 351 s user (v4 PGO binary vs fix-1 Release binary, so
  understated). Stage B was 41% / 46.5% of v4 cpu; after: <1%.
- 195-game stratified sample (3 per deck x 65): 195/195 EE byte-identical, 195/195 goldfish byte-identical.
- Same binary, cut off vs on: sample cpu 1,101 -> 598 s (0.54x); 2.60 -> 1.83 cpu s per EE game; pass-7 remainder
  196 -> 138 core-h (8.2 -> 5.8 h at 24 threads; Release build, PGO ~1.3x faster on both).

## Remaining mechanisms (not Stage B)
- Budget overrun (Snow 92%, Alchemist 88%, Hinata 83% of units after the decision's budget is spent): USER question.
- Uncharged payment / payable-order search (Beasts 55.8M pay calls, 1.6 ms/unit; EDF 21 ms/unit, 80 s decisions
  billing ~100-300 units): charging it is allowed but moves budgeted play -> A/B; USER question whether to start.

## Fix 2 (emit-side Remand prefilter): deferred
dupc_remand = 100% of duplicate rejections, but the path is ~3-5% of a post-fix Hinata game and needs two callers'
accounting replayed to stay byte-identical.

## Tool defect fixed
`tools/repro_run.sh` ignored `NOCENSUS=1` (tested before the arg loop); every `_nc` run had the census on.
