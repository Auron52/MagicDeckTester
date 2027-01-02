# Extra Turns costs 2.7x more CPU than on 2026-12-27 (open)

Found 2027-01-02 while asking why smoke takes almost 3 h on the 12-thread laptop. Not being worked on.

First 16 games of `extraturns_smoke_d3_s1001` (each as its own one-game job, one thread per build, busy box):

| Build | Base | Work units | CPU |
|---|---|---:|---:|
| `bis/mtg.up1227` | shared branch, 2026-12-27 | 76,189 | 103 s |
| `mtg.rel-cost29` | Shrines branch, 2026-12-29, old base | 78,734 | 124 s |
| `mtg.int1` | first Shrines merge, 2026-12-31 | 92,313 | 233 s |
| `mtg.int8` | Shrines + Cipher on `533d16c726` | 114,145 | 281 s |

Binaries are in `build/scratch/claude/` of the `shrines-land` build tree, the runs in `bis/spd3/`.

- **Mostly a few games.** Seed 1003 `game_index` 2: 33 s -> 50 -> 146 -> 193. Seed 1002 `game_index` 1: 3 s -> 6 -> 15 -> 15.
- **Units since 2026-12-31 are not the Shrines work:** the row does 8,593 units a game on `mtg.int8`, exactly what
  `test/job_cost.tsv` holds for `533d16c726` (6,928 on 12-30, 7,441 on 12-31 23:39).
- **Not known:** who raised the cost between `rel-cost29` and `int1` (that merge holds both sides), and why a unit costs
  more (1.35 ms -> 2.46 ms in this sample). `MTG_AURA_LINE_BOUND=0 MTG_PAY_AURA_WASTE=0 MTG_PAY_SPARE_COUNTER=0` does
  not change it.
- **Next step:** build `ff56655c50` (shared branch without Shrines) and run seed 1003 `game_index` 2 on it against
  `mtg.int1`, then bisect whichever side is slow. Profile with `perf record -e task-clock:u --call-graph dwarf`.

Same comparison, other decks (d3, identical play): Gods 1.3x; Hinata and Elementals 1.05-1.08x; Snow 0.8-1.0x. Gods 2HG
smoke `game_index` 7 (seed 1008): 1,642 s on `up1227`, 2,672-2,838 s on `mtg.int8`, not timed side by side.
