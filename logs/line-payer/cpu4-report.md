# Line payer CPU, round 4 (2026-12-25)

Branch `wip/line-payer-cpu4-20261225`, from `wip/line-payer-cpu3-20261225` (`c553fdea1`, whose `src/` is round 3's
`89e3a53e4`). Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-cpu4/`. Base binary `mtg.base` = round 3's
`mtg.fin` (`89e3a53e4`). Arms: `mtg.c1` = `f01c37849` (candidate 1 alone), `mtg.c12` = `b810c6ad9` (both). All Release,
`MTG_PGO=0`.

USER, verbatim (2026-12-25): "Remember that we still need to be careful about the non-clairvoyant case, but otherwise I
tend to agree with this route. We can try to see if there is additional headroom to optimize, but I do expect to pay some
cost for this no matter what we do and 15% is not totally out of the realm of expectation."

Round 3 named two exact candidates. Both are implemented, both are exact (digests and work units identical everywhere
below), and both are kept. Neither changes what the budget buys: no work counter moves.

## 1. What landed

| commit | cut |
|---|---|
| `f01c37849` | **The enumeration's offer lookups, once per board.** `ApplyEnginePreTap` asks the source's offer (`ManaTapOfferFor`'s legality walk) before every pre-tap. `GenEnum` pre-taps one source on copies of one board once per face and per feed colour, and its classification has just asked that offer on that board. The offer is now asked once per (board, source) and handed in (`ApplyEnginePreTapKnownOffer`): the classification's one-face test, every non-feeder variant of `ExpandPretaps` (the board itself, or the board with floating colours set aside: the offer reads no floating pool), and the feeders' own pre-taps (a fresh copy of the board). A fed face after a feeder still asks its own offer (the feeder's tap changes the board). Diagnostic `MTG_LINE_PAYER_OFFER_VERIFY=1` re-asks on the pre-tap's own board and counts differences. |
| `b810c6ad9` | **A restart on the apply's top-level cast chain returns instead of throwing.** On the chain ApplyPlanDirect's restart loop -> `ApplyPlanDirectOnce` -> `ApplyPlanDirectBody` -> its top-level `apply_plan_actions` -> a cast loop's `apply_one` wrapper -> `apply_one` -> `CastPost`, `CastPost` returns the restart (`t_restart_unwinding` set) and each frame returns at once to the loop, which rewinds exactly as its `catch` did. Every other route to a cast (nested casts, continuations, `apply_gy_in_seq`, walks, demand walks) still throws. `[linepay-live] rs_ret=` counts the returned restarts. |

**The RAII lesson, applied.** Returning runs the same destructors in the same order as unwinding. What differs is any
scope exit that asks whether an exception is in flight. There are five such tests in `src/` (16 `uncaught_exceptions`
/ `ResolutionExitMayDrain` sites): `ResolutionExitMayDrain` (the drain gate of `DepletionSbaAtResolution`,
`MiracleResolutionScope`, `NoncombatTriggerScope`, the draw-trigger flush, the graveyard-shuffle batch, `ConcretiseHumanFloat`, the
AIEngine scope at 4160), `OrchardPaymentTriggerScope`, `FrameScope` (HookB / `frames_rec`), `AuditScope` and the observed-native
exit. Each now reads `AnyUnwinding()` (= `uncaught_exceptions() != 0 || t_restart_unwinding != 0`); `FrameScope` keeps its
nesting-aware form (`t_restart_unwinding > f->soft_unwind`, the twin of `uncaught_exceptions() > f->uncaught`). No `catch`
sits on the converted chain (the body's one `catch (...)` wraps `RunNativeMainContinuation`, after the call). Code after
each converted call returns before running, as the throw skipped it.

**The chain is proved hop by hop.** Each converted call site arms the next hop's level (`RsArm(k)`) immediately before
its direct call; the callee takes and clears it as its first statement (`RsTake(k)`). A frame that is not on the chain
(a nested `apply_one`, a continuation's `apply_plan_actions`, a body called from anywhere else) takes 0 and its casts
throw as before. A leaked flag aborts at the next restart loop (never fired).

**A trap found on the way (fixed before measuring).** The first `ApplyPreTapImpl` change default-constructed the offer and
move-assigned the computed one into it. That costs a temporary, a move and a destructor on every engine pre-tap of every
caller (mostly the mana oracle's `PerformTaps`): +0.165e9 instructions on prof.json, outweighing the saving. Built in place
(both arms of the conditional are prvalues), c1 became -0.91e9. The same evidence says the offer object itself is on a hot
path (section 6).

## 2. Work removed: instruction counts (the precise measure)

`perf stat -e instructions:u`, one thread, so the count is deterministic to ~0.002% (two base runs).

**prof.json** (round 3's profile manifest):

| arm | instructions | vs base | digests |
|---|---|---|---|
| base | 609.732e9 | | |
| base2 (same binary) | 609.745e9 | +0.002% | same |
| c1 | 608.821e9 | -0.15% | same |
| c12 | 600.533e9 | -1.51% (c2 alone -1.36%) | same |

**Per deck** (`pd/*.json`: 15 decks x 24 games, seed 9880001, one thread, one perf stat per deck):

| deck | base (1e9) | base2 (1e9) | c1 (1e9) | c12 (1e9) | base2/base | c1/base | c12/base | digests |
|---|---|---|---|---|---|---|---|---|
| accomplished_alchemist | 99.75 | 99.75 | 99.81 | 99.65 | +0.01% | +0.07% | -0.10% | same |
| bruna | 52.35 | 52.35 | 52.34 | 52.01 | +0.00% | -0.01% | -0.65% | same |
| burn | 4.33 | 4.33 | 4.33 | 4.33 | +0.00% | -0.01% | +0.01% | same |
| elves | 13.76 | 13.76 | 13.76 | 13.49 | -0.00% | -0.04% | -1.99% | same |
| five_colour | 144.49 | 144.49 | 144.49 | 144.49 | -0.00% | -0.00% | -0.00% | same |
| hinata | 386.84 | 386.81 | 386.67 | 385.63 | -0.01% | -0.04% | -0.31% | same |
| jumbo_cactuar | 28.71 | 28.72 | 28.71 | 28.71 | +0.03% | -0.01% | +0.01% | same |
| maze_s_end | 156.36 | 156.37 | 156.19 | 156.19 | +0.00% | -0.11% | -0.11% | same |
| nivmizzetcombo | 1027.37 | 1027.34 | 1015.70 | 980.51 | -0.00% | -1.14% | -4.56% | same |
| sea_creatures | 105.85 | 105.78 | 105.61 | 105.68 | -0.07% | -0.22% | -0.16% | same |
| selesnya_lifegain | 28.43 | 28.43 | 28.44 | 28.44 | -0.00% | +0.03% | +0.04% | same |
| shades | 43.48 | 43.48 | 43.48 | 43.42 | +0.00% | +0.00% | -0.12% | same |
| stompy_surprise | 13.94 | 13.94 | 13.94 | 13.94 | -0.00% | +0.01% | +0.01% | same |
| unpredictable_cyclone | 288.27 | 288.24 | 288.23 | 287.60 | -0.01% | -0.02% | -0.24% | same |
| walls | 131.93 | 131.93 | 131.93 | 130.49 | -0.00% | -0.01% | -1.09% | same |
| **TOTAL** | **2525.87** | **2525.71** | **2513.63** | **2474.60** | **-0.01%** | **-0.48%** | **-2.03%** | |

Where the cut lands follows the restarts: Niv (the restart-heaviest deck) -4.56%, elves -1.99%, walls -1.09%, bruna
-0.65%; five_colour, burn, stompy, selesnya and jumbo never restart and do not move.

**Instructions overstate the time saved**: the unwinder is high-IPC table walking. `perf record` on the Niv deck (self
time, shares within each run): unwinder (libgcc named + unnamed, the personality routine, `__cxa_throw`) 0.60% -> 0.10%;
unnamed libstdc++ 0.51% -> 0.02%; libgcc_s + libstdc++ in total 1.84% -> 0.79%. So about one point of Niv's time is gone;
on decks that restart rarely the time saving is proportionally smaller.

## 3. Exactness

* **Held-out A/B** (`ab.json`: 15 decks x 400 games x 2 seed blocks, seeds 9980001 / 9990001, 12,000 games per arm, one
  pooled `mtg --batch` per arm at 32 threads under the bigrun lock): c1, c12 and base2 vs base, **30/30 jobs digest and
  units identical**. The control arm `off` (`MTG_LINE_PAYER=0`) matches on 2/30, as it should (the payer changes play).
* **Per-deck instruction runs** (section 2): 15/15 digests identical across base, base2, c1, c12.
* **Corpus** (13 decks x 40 games, seed 7310001, 2 threads in the lane): base, c12 and c12 with
  `MTG_LINE_PAYER_OFFER_VERIFY=1`: 13/13 identical.
* **Offer verify** (c1's claim, checked directly: every handed-in offer re-asked on the pre-tap's own board):
  prof.json 1,089,435 checks, **0 mismatches** (351,900 expand asks); corpus 4,742,081 checks, **0 mismatches**
  (1,546,197 expand asks).
* **NC** (`MTG_NC_SEARCH=1`, `ncab.json`: selesnya, elves, bruna, stompy, five_colour x 100): base vs c12 **5/5 digest and
  units identical** (CPU 35,498 s vs 34,924 s; noise-level).
* **Thread invariance** (c12, 1 vs 4 threads): `snowfull` (snow d5, 150 games: digest `e763bfee5230de9c`, units 7,365,144,
  the same as rounds 2 and 3) and `wide` (fivecolour / alchemist / extraturns / niv d5 x 40, digests identical to round
  3): every job digest and units identical, and all 310 per-game `[win]` lines identical after sorting.
* **Scenarios** (`MTG_BIN=mtg.c12`, `SCEN_JOBS=2`): 797 passed, 0 failed.
* **Unit tests**: `./build.sh release -- --target mtg-test` (427 steps, rc 0), then the full `mtg-test` on c12: **5,417 / 5,417 test cases, 3,893,629 / 3,893,629 assertions passed**, 0 failed.
* **Windows CI** on `b810c6ad9` (run 51828590132): success.

**Restart coverage of c2** (`[linepay-live] rs_ret=` / restarts): prof.json Niv search 21,674 / 26,445, Hinata 4,441 /
5,859. Corpus: search restarts 80,003 / 104,092 returned (77%); walk restarts 0 / 34,742 (walks still throw, by design);
real-apply restarts 15 / 21. Overall 57.6% of restarts no longer throw.

## 4. CPU (wall-clock) A/B, and why it cannot resolve this

Same held-out batch as section 3, CPU seconds summed over games:

| deck | base | c1 | c12 | base2 | off |
|---|---|---|---|---|---|
| accomplished_alchemist | 1870.4 | 1865.8 | 1906.0 | 1918.3 | 1487.4 |
| bruna | 882.2 | 947.6 | 944.2 | 1048.6 | 919.4 |
| burn | 77.7 | 76.8 | 77.0 | 77.7 | 72.7 |
| elves | 146.9 | 153.8 | 152.7 | 170.0 | 127.3 |
| five_colour | 2268.8 | 2297.5 | 2251.8 | 2618.6 | 2291.7 |
| hinata | 7254.5 | 7210.1 | 7258.1 | 7546.9 | 6605.4 |
| jumbo_cactuar | 347.4 | 356.1 | 355.5 | 394.4 | 355.2 |
| maze_s_end | 1809.3 | 1801.1 | 1873.5 | 1864.3 | 1580.4 |
| nivmizzetcombo | 2955.1 | 2951.2 | 3246.8 | 3059.1 | 1939.0 |
| sea_creatures | 991.6 | 1001.0 | 1102.6 | 1044.1 | 915.5 |
| selesnya_lifegain | 227.7 | 226.3 | 227.2 | 240.4 | 228.9 |
| shades | 557.9 | 557.9 | 586.6 | 623.5 | 535.5 |
| stompy_surprise | 230.9 | 234.1 | 234.4 | 242.4 | 233.2 |
| unpredictable_cyclone | 3208.6 | 3223.3 | 3248.5 | 3406.2 | 3092.8 |
| walls | 883.1 | 879.7 | 884.3 | 932.6 | 853.1 |
| **TOTAL** | **23712.3** | **23782.4 (+0.3%)** | **24349.4 (+2.7%)** | **25187.0 (+6.2%)** | **21237.6 (-10.4%)** |

The noise band is the story: **base2 is the same binary as base and reads +6.2%**. The box was shared (another agent's
work and the other container), and the arms ran one after another, so drift between arms is several percent while the
effects being measured are 0.2-2%. The c12 arm also shows a contention signature (CPU per wall ms 0.977 against 0.992
for base). Its Niv +9.9% is the opposite sign to Niv's -4.56% instruction count on identical games, so it is drift, not
the change. The payer's own cost, read against the four payer-on arms: c12/off +14.6%, base/off +11.7%, base2/off
+18.6%, mean of the two base arms +15.1%; round 3's ~15% stands and this A/B cannot narrow it.

**Interleaved check** (the decks where c12 read worse above: Niv, sea creatures, shades, maze, bruna; 400 games x 2 seed
blocks each, `inter.json`; arms run base, c12, base, c12, base, c12 back to back under the bigrun lock, so drift lands on
both arms alike). All 5 later arms vs base1: **10/10 jobs digest and units identical**.

| deck | base mean (s) | c12 mean (s) | c12 vs base | base arms' spread around their mean |
|---|---|---|---|---|
| bruna | 884.9 | 861.3 | -2.7% | -2.5% / +3.2% |
| maze_s_end | 1800.7 | 1773.2 | -1.5% | -3.2% / +4.3% |
| nivmizzetcombo | 2963.3 | 2914.0 | -1.7% | -1.1% / +1.1% |
| sea_creatures | 1021.6 | 1029.4 | +0.8% | -2.0% / +1.6% |
| shades | 557.8 | 566.9 | +1.6% | -1.5% / +0.9% |
| **TOTAL** | **7228.2** | **7144.8** | **-1.2%** | **-2.0% / +1.8%** |

So the A/B's c12 +2.7% (Niv +9.9%) was drift: interleaved, c12 is 1.2% faster in total and 2 of the 3 Niv c12 arms are
faster than the fastest Niv base arm, which matches what the instruction counts and the unwinder profile predict (Niv about
-1 to -2% time). The total is still inside the base arms' own +-2% spread, so the precise claim stays the instruction
count; the CPU data is consistent with it and rules out a slowdown.


## 5. Remaining headroom (candidates, not done)

Exact (would not change what the budget buys):

1. **Walk restarts still throw.** 34,742 of the corpus's 138,855 restarts (25%) come from `WalkLinePay` walks, which
   catch their own `Restart`. The walk frames are much smaller than `ApplyPlanDirectBody`, so each throw is cheaper, but
   the same status chain would cover them.
2. **Uncovered search paths.** 23% of search restarts still throw (Niv: 18%): casts reached through `apply_gy_in_seq`,
   continuations' own `apply_plan_actions`, nested `apply_one`, and the split-tail head call of `ApplyPlanDirectOnce`.
   Each is one more `RsArm`/`RsTake` hop plus an early return; the RAII audit above already covers every scope exit.
3. **A lite engine offer.** The c1 trap (a move-assign of `HumanPreTapOffer` cost 0.165e9 instructions) shows the offer
   object is on a hot path, mostly through the mana oracle's `PerformTaps`. The engine pre-tap reads only the faces and
   feed legality; `ManaTapOfferFor` also builds display strings (`note`, `why_not`, feed text). An engine-only variant
   that skips them would be exact.
4. **`ExpandPretaps` board copies.** Every pre-tap variant copies the whole board; a copy-on-write or undo-log for a single
   tap would be exact.

Not exact (re-price work, need an A/B; from round 3, unchanged): HookA's payer calls on boards the memo has not seen,
the demand walks, the per-frame snapshots, and the apply wrapper's entry copy.

The NC case (USER: "we still need to be careful about the non-clairvoyant case"): both cuts are identical under
`MTG_NC_SEARCH=1` (section 3), and neither touches anything NC-specific.
