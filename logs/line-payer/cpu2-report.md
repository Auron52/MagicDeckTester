# Line payer CPU, round 2 (2026-12-25)

Branch `wip/line-payer-cpu2-20261225`, from `91740a5b0` (shared head `461e7e8bc` + plan status). Only
`src/ai/LinePayProbe.cpp` changes. Default play is byte-identical to the branch base (proof in section 2).

USER stance for this work: *"I want any compromises on performance to be well-used to significantly speed up
convergence."*

## 1. What landed, what did not

| change | kind | share | proof | status |
|---|---|---|---|---|
| `d8b9dfa51` exact bookkeeping cuts: per-context stats cache in `S()`; `CKey`/`ClassOf` into warm buffers, dedup sets look a key up before copying it in; GenEnum's pre-tapped boards from a per-thread stack of warm boards (copy into the top slot, keep only when new); HookA builds its per-event text only when it is written; Transfer's erase list is a warm buffer | exact (no payer call, counter or cache touch moves) | ~2% of total CPU; ~6-13% of the HookA timer; perf: HookA samples -17% (-12% normalised to payer samples), `ExpandPretaps` -31% | digests AND work units identical: corpus 520 games, held-out 12,000 games (section 2); scenarios 797/797; memo verify 0 mismatches | **landed, default (no flag)** |
| walk verdict memo (`MTG_LINE_PAYER_WALKMEMO`): memoise the demand walk's and one-cast check's verdict on a library-less board | re-pricing (skipped walks no longer count `workctr::kPay`) | ~0.5% of total CPU (noise) | prof.json: digests and units unchanged, 74% hit rate | **parked** on `wip/line-payer-walkmemo-parked-20261225` (`git log` there has the numbers) |

### Why the walk memo was parked
On prof.json (6 decks, seed 9600001, 96 games) the memo hit 74% of lookups (demand walks 318K of 417K, one-cast
checks 49K of 77K) and left every digest and unit count unchanged. But it saved almost nothing: the demand walks'
own timer went 2.49 -> 2.43 s, the one-cast timer 2.43 -> 1.99 s, total CPU 84.0 -> 83.6 s (within noise). A
demand walk costs ~6 us, and hashing a library-less board for the lookup costs about the same. An earlier census
put 9 s on repeated demand walks; that timer was mis-scoped (the real demand-walk timer is ~2.5 s of ~84 s). It
re-prices the search, so adopting it would need the full held-out A/B, for about 0.5% CPU. Not worth it.

### Play-changing cuts
None proposed for adoption. One-cast option (b) (charge pass-2 backtrack nodes to the decision budget) touches a
timer worth 1.2% of total CPU on the held-out sample (286 s of 23,142 s); it cannot be "clearly worth" a play
change. See section 4 for where a worthwhile play-changing cut would have to come from.

## 2. Byte-identity proofs (final binary `mtg.fin` = `d8b9dfa51` vs `mtg.base` = `91740a5b0`, Release, MTG_PGO=0)

- Corpus (13 decks x 40, seed 7310001, 520 games): every job's digest and work units identical.
- Held-out `ab.json` (15 decks x 400 x seed blocks 9400001 and 9500001, 12,000 games): 30/30 jobs, digests
  identical, units identical.
- A second base run (`base2`) is also identical to `base`, as is the memo-verify run
  (`MTG_LINE_PAYER_MEMO_VERIFY=1`, hinata/niv/maze from prof.json: 12,816 hits verified, 0 mismatches; digests
  equal to base).
- Order independence (`--threads 1` vs `--threads 4`, per-game outcomes): identical on `leak/snowfull.json` (Snow, 150 games) and `leak/wide.json` (4 jobs x 40: alchemist, extraturns, five colour, niv): 0 games differ, job digests and units identical
- Scenarios (`test/scenarios.sh`, `MTG_BIN=mtg.fin`): 797 passed, 0 failed.
- Full `mtg-test` (built with `./build.sh release -- --target mtg-test`, run in full): 5416/5416 test cases, 3,893,351 assertions, 0 failed

## 3. CPU per deck (held-out ab.json, 12,000 games, 32 threads, one lock hold, arms back to back)

Arm order: base 05:39, fin 05:52, off 06:05, base2 06:18 UTC (each ~11-14 min wall). `off` = `mtg.fin` with
`MTG_LINE_PAYER=0`. CPU is the sum of per-job `cpu=` (ms), shown in seconds.

| deck | base | fin | base2 | off | fin/base | base2/base | fin/off | base/off |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| accomplished_alchemist | 1553.7 | 1540.5 | 1582.4 | 1311.8 | -0.8% | +1.9% | +17.4% | +18.4% |
| bruna | 914.7 | 884.3 | 924.6 | 810.7 | -3.3% | +1.1% | +9.1% | +12.8% |
| burn | 76.6 | 76.0 | 80.1 | 70.8 | -0.7% | +4.6% | +7.4% | +8.1% |
| elves | 152.0 | 149.3 | 151.4 | 121.5 | -1.8% | -0.4% | +22.9% | +25.1% |
| five_colour | 2107.1 | 1993.1 | 2166.8 | 1862.0 | -5.4% | +2.8% | +7.0% | +13.2% |
| hinata | 7686.3 | 7561.5 | 7793.9 | 6827.2 | -1.6% | +1.4% | +10.8% | +12.6% |
| jumbo_cactuar | 338.1 | 339.0 | 345.3 | 311.3 | +0.3% | +2.1% | +8.9% | +8.6% |
| maze_s_end | 2032.0 | 2004.0 | 2194.2 | 1616.4 | -1.4% | +8.0% | +24.0% | +25.7% |
| nivmizzetcombo | 2886.3 | 2797.1 | 2943.9 | 1936.7 | -3.1% | +2.0% | +44.4% | +49.0% |
| sea_creatures | 965.3 | 944.4 | 979.3 | 838.1 | -2.2% | +1.5% | +12.7% | +15.2% |
| selesnya_lifegain | 216.2 | 214.0 | 222.9 | 196.4 | -1.0% | +3.1% | +9.0% | +10.1% |
| shades | 533.0 | 524.0 | 554.5 | 473.4 | -1.7% | +4.0% | +10.7% | +12.6% |
| stompy_surprise | 191.6 | 188.1 | 199.0 | 181.3 | -1.8% | +3.9% | +3.7% | +5.7% |
| unpredictable_cyclone | 3046.3 | 2984.1 | 3175.3 | 2783.3 | -2.0% | +4.2% | +7.2% | +9.4% |
| walls | 949.7 | 942.3 | 1067.6 | 842.6 | -0.8% | +12.4% | +11.8% | +12.7% |
| **TOTAL** | **23648.7** | **23141.7** | **24381.3** | **20183.7** | **-2.1%** | **+3.1%** | **+14.7%** | **+17.2%** |

**Noise band.** The repeat of the base arm came out +3.1% (walls +12%, maze +8%), with identical digests: the box
drifted slower during the hour. fin ran between the two base arms and beat both (-2.1% vs base, -5.1% vs base2),
on 14 of 15 decks vs base and 15 of 15 vs base2. The line payer's own timers agree: HookA 1312.7 s (base) /
1232.7 s (fin) / 1417.1 s (base2); one-cast 295.9 / 286.3 / 327.4 s.

**The line payer costs more than the brief's figures.** On this held-out sample the line payer (default) costs
**+17.2% CPU** over `MTG_LINE_PAYER=0` at base and **+14.7%** after the cuts. Play barely moves: average win
turns are equal to 3 decimals on most decks, and work units differ by < 1% except niv (+2.8%). So the cost is
per unit of search, not more search: CPU per unit is +7% to +40% higher (niv +40%, elves +24%, maze +23%,
alchemist +18%). The brief's "+6.6% search" must have come from a different sample or comparison; this one is
12,000 games, same binary, back to back.

## 4. Where the remaining +14.7% goes (fin arm, line payer timers, seconds over 800 games per deck)

| deck | fin - off | HookA | one-cast | live applies | restarts | demand walks |
|---|---:|---:|---:|---:|---:|---:|
| nivmizzetcombo | 860 | 445 | 37 | 12.8M | 1.25M | 10.7M |
| hinata | 734 | 165 | 47 | 24.5M | 238K | 22.5M |
| maze_s_end | 388 | 252 | 137 | 2.4M | 63K | 0.5M |
| accomplished_alchemist | 229 | 95 | 6 | 4.1M | 251K | 1.0M |
| unpredictable_cyclone | 201 | 42 | 35 | 8.5M | 173K | 3.7M |
| five_colour | 131 | 47 | 2 | 7.3M | 100K | 0 |
| all 15 | 2958 | 1233 | 286 | | | |

- **HookA (the backtracker) is 42% of the overhead** (1233 s; 128M nodes, ~10 us per node). After the cuts it is
  mostly the payer's own calls plus board copies at each node; the remaining bookkeeping is spread thin (no item
  over ~0.5% of samples).
- **One-cast checks are 10%** (286 s), 48% of them in maze.
- **The other ~48% is untimed**: recording on every live apply (`SnapCopy` of the board before and after each cast,
  ~1.2% of all samples in the base profile), the demand walks (hinata 22.5M, niv 10.7M; ~5 us each), restarts
  (each re-applies the plan from the entry: niv 1.25M), and the wrapper's frames.

Every payer call counts `workctr::kPay` and touches the mana caches, so cutting any of this WORK (not just its
bookkeeping) re-prices the search and needs the held-out A/B. The candidates, by size:
1. **Restart resume** (niv first): resume a restart at the failing cast with the new payment, instead of
   re-applying the plan prefix. Structural; it could be exact if re-applying the prefix is deterministic. Timed
   with a temporary diagnostic build (not committed; prof.json, 2 threads in the lane, digests equal to base). Time
   spent in attempts that ended in a Restart, as a share of the deck's CPU: **niv 11.1%** (5.47 s of 49.1 s),
   hinata 3.3%, five colour 0.6%, maze 0.8%, walls and elves ~0. That is an upper bound: it includes the HookA run
   that decided each restart. The wrapper's entry copy and save/restore cost almost nothing (niv 0.2 s, 0.4%). So
   resume could remove up to about a quarter of niv's +44%, and little elsewhere.
2. **HookA work per drop**: 1.09M drops on niv over 47M nodes. The verdict memo exists (21% hit rate on
   hinata/niv/maze); its key is the expensive part.
3. **Recording**: snapshot only the fields the payer and HookA read, instead of the whole board less libraries.
   Exact if done right, but GameState has ~1,900 lines of fields; the probe's `MTG_LINEPAY_PROBE_SNAPCHECK` can
   check the payer side, not HookA's other readers. Worth at most ~1% of total CPU.

## 5. Validation run on the final binary
- Scenarios 797/797 (`MTG_BIN=mtg.fin`).
- Memo verify: 0 mismatches.
- Held-out and corpus byte identity: above.
- Order independence and full unit run: section 2.
- Windows CI on the pushed branch: see the final message.

Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-cpu2/` (`ab.{base,fin,off,base2}.*`, `corp.*`,
`oi_*`, `mv.*`, `scen.out`, `ut_all.out`). Scripts: `logs/line-payer/cpu2-scripts/` (`abtable.py` makes the
section 3 table).
