# 1v1 duel cost ledger: where the CPU goes, why it grew, and what to prune (2026-12-30)

USER (2026-12-30): *"A big concern I have with 1v1 is how long everything is taking (though I knew it would be a lot
slower and it seems to me like we will need some pruning to address that."*

Scope: inference from the existing batch logs (`build/scratch/duel/{set8,set9,abd1}/batch.{out,err}`), the earlier
cost notes (`logs/duel/set8-review/SLOW.md`, `logs/duel/slow-merfolk-nck.md`, ctl-int11 `logs/duel/forecast-cost.md`,
`slow-cases.md`, the `s8fix-*` / `s9fix-*` records), the K and budget A/Bs already on disk, one 150 s `perf` sample,
and two short replays (section 3c). No build. The Cyclone-vs-EE root cause is s9slow-cyc's (finished 2026-12-30: `logs/duel/s9slow-cyc.md` on
`wip/s9slow-cyc`); it is cited, not re-derived (section 2f).

Tools (rerun on any new set in seconds): `logs/duel/cost-ledger-tools/` (`lib.py` parser, `ledger.py` tables,
`growth.py` set8-vs-set9 paired deals, `nck.py` vote classes, `fc.py` forecast payer x subject, `abd.py` A/B arms vs
control). Usage: `python3 ledger.py set9` from that directory (they read `build/scratch/duel/<set>/`).

## 0. Summary

* **set9 = 73.9 CPU-h for 95 games** (the 4 `__lzoff` and the `__s7seed` games left out). Median game 1,490 CPU-s,
  p90 7,703, p95 9,192, max 25,488 (S9__Cyclone__EE__01, 7 h of wall on one core).
* **Where it goes (set9, whole set):**

  | component | CPU-h | share | what it is |
  |---|---|---|---|
  | own search, NC-K vote stage 2 (estimate) | 28.5 | **39%** | every candidate re-searched on every world, the completeness rounds, the 4x re-scores |
  | counterfactual forecast games | 18.1 | **24%** | a lookahead line that removes or adds one of their permanents replays their forecast game; no budget sees it |
  | own search, stage 1 (estimate) | 15.5 | 21% | the 8 worlds' own searches |
  | main forecasts | 8.3 | 11% | 8 forecast games of the opponent per own turn |
  | responder windows | 3.4 | 5% | Vial / Force of Vigor / burn-response windows |
  | mulligans, setup | ~0 | 0% | (inside the first turn's CPU; not separable, small) |

* **Two costs no budget can see make up about half of the CPU.** The counterfactual games (24%) are charged to no
  decision budget (and when R1 charges them, at game units that cost ~340-490 us each against ~25 us for a search
  unit, s9slow-cyc), and the lookahead's block search (our notional blocks against the opponent's notional attack,
  up to 64 scored declarations per call) is charged as about one unit. For Merfolk that block search tracks **~80%
  of its own-search CPU** (regression, R^2 0.92 against 0.38 for units alone; 107 us per scored declaration, 17
  declarations per call). So "budget 90,000 units" buys anywhere from 16 to 290 us of CPU per unit depending on the
  deck and the board: the budget does not bound the CPU.
* **Top 5 cost drivers by mechanism** (non-overlapping shares of set9 CPU): (1) the NC-K vote's stage 2, **39%**;
  (2) counterfactual forecast games, **24%** (Cyclone paying for EE's alone 12.6%); (3) the 8 worlds' own searches,
  21%; (4) main forecasts, 11%; (5) responder windows, 5%. Cutting ACROSS (1) and (3): the lookahead block search,
  an unbudgeted per-node cost, roughly 20-30% of all CPU (~80% of Merfolk's own search).
* **Top 5 by place** (pairing / paying side): (1) **Cyclone vs EE, 28%** (6 games, median 10,932 s; Cyclone's
  counterfactuals of EE 12.6%, its own search 6.3%; root cause in s9slow-cyc.md, 2f); (2) **Merfolk's own search
  vs Stompy, 13.3%** (the opponent hold-back `MTG_DUEL_LA_OPP_HOLDBACK` made the worlds disagree, proven by replay
  in slow-merfolk-nck.md, and each lookahead node scores ~17 block declarations); (3) **EE vs Stompy, 16.5%** (EE's
  own search 7.4%, EE's counterfactuals of Stompy 3.3%); (4) **EE's own search in every pairing, 17%** (completeness
  rounds hold 90% of its stage-2 units); (5) **counterfactuals of Stompy paid by EE / Cyclone / Merfolk, 5.4%**, up
  from 0.3 h in set8 to 3.9 h, 88-95% of those rows (suspected `MTG_DUEL_FC_MANA_CF`, s8fix-vote; not isolated, 3c).
* **Growth set8 -> set9 is mostly the DEALS, not the engine.** On the 35 games that replay the SAME deal on both
  binaries (`R13__*` = `S8__*`), CPU went 12.9 h -> 15.6 h (**x1.21**). The headline per-pairing jumps (Merfolk-Stompy
  8x, EE-Stompy 2x, Cyclone-EE 2.6x) are mostly the new `S9__` deals being much harder: on Merfolk-Stompy the same
  binary costs 1,883 s/game on the old deals and 6,235 s/game on the new ones. The engine part of the growth is, in
  order: Merfolk's own search vs Stompy (+5,050 s on 4 games, `MTG_DUEL_LA_OPP_HOLDBACK`), EE's counterfactuals of
  Stompy (+2,200 s on 6 games, suspected `MTG_DUEL_FC_MANA_CF`, not isolated), EE's own search vs MBurn (+1,737 s on 4 games,
  unattributed), MBurn's own search and windows vs Stompy (+1,190 s).
* **The current build is dearer again: `MTG_DUEL_FC_ADD_CF` (int13f, ON) ~doubles R13__EE__Stompy__01's cost through
  round 2** (2,127 vs 1,111 CPU-s with it off; set9's int13c spent 952). It was integrated without the CPU check its
  own record asked for. Measure it on the gate panel (5b) before the next review set; R1 + the CPU price (P3/P3b)
  is the budget-faithful bound on it.
* **Prunes, ranked by expected set9 CPU saved** (section 4): bound the addition counterfactual (P0, ~-45% on the
  replayed game, current build only); price the lookahead block search (P1, b, up to ~20%); price the completeness
  round (P2, b, ~8%); charge counterfactual games, R1 (P3, b, measured -10% overall, -22% where play did not change),
  with s9slow-cyc's CPU price on top (P3b, b) and its zone fold (P3c, a, ~2-4% set-wide); the two twin folds (P4/P5,
  a, ~8-10% together, one already on); re-score ceiling (P6, b, ~5%); stage-2 budget fraction (P7, b, USER, ~6%).
  The structural knobs are bigger and are USER calls: **K = 4 instead of 8 (~-50% CPU; the old 1,124-pair A/B read
  +1.1 pp for K8, se 1.2)**, fewer forecasts than worlds (~-18%), turn budget 100 -> 50.
* **R2 (`MTG_FCAST_TURN_POOL`) saved nothing** in the abd1 A/B (12 paired games, 14.7 h -> 14.8 h, all byte-identical
  to control): drop it from the list. See 3d for a red flag on that A/B.
* **Target** (section 5): median <= 900 CPU-s and p95 <= 4,000 CPU-s per game across the small set, with per-pairing
  caps, and a **cost gate** for every fold: a fixed 6-repro panel cut with `MTG_DUEL_STOP_AFTER_ROUND`, flag on vs off
  on one binary, about 1.5 CPU-h, reported with the fold.

## 1. Data

| set | binary | games | CPU-h | median s | mean s | p95 s |
|---|---|---|---|---|---|---|
| set8 | int12 f8d8f09d1 | 66 (60 S8 + 4 F0 + 2 R12) | 32.9 | 1,202 | 1,794 | 5,878 |
| set9 | int13c cc9aa4b3f | 95 (35 R13 = set8 deals, 60 new S9 deals) | 73.9 | 1,490 | 2,733 | 9,192 |
| abd1 | int13d1 7712f5886 | 81 of 360 so far (6 arms x 60 new deals) | - | - | - | - |

Per-side CPU is split from the `[duel-turn]` lines: own search = `cpu_ms - dev_ms` on the side's own turns; main
forecast = the `[duel-dev] cpu_ms` of that turn; counterfactual = the rest of `dev_ms`; responder windows =
`opp_cpu_ms` on the other side's turns. These sum to the side's CPU exactly (the remainder is 0.0 h). The vote's
stage-2 share comes from `[nc-k] extra_units` over the side's own-search units (`[duel-cost] fresh`), converted to
CPU at the side's own per-unit rate; it assumes a stage-2 unit costs what a stage-1 unit costs.

## 2. The ledger (set9)

### 2a. Per pairing

| pairing | games | CPU-h | share | median s | mean s | max s |
|---|---|---|---|---|---|---|
| Cyclone-EE | 6 | 20.8 | 28.1% | 10,062 | 12,488 | 25,488 |
| Merfolk-Stompy | 10 | 12.5 | 16.9% | 4,851 | 4,494 | 8,061 |
| EE-Stompy | 12 | 12.2 | 16.5% | 3,067 | 3,670 | 12,190 |
| EE-Merfolk | 11 | 6.8 | 9.3% | 1,301 | 2,239 | 8,153 |
| Cyclone-Stompy | 9 | 5.8 | 7.9% | 2,084 | 2,323 | 6,410 |
| EE-MBurn | 10 | 4.2 | 5.6% | 1,042 | 1,499 | 3,717 |
| MBurn-Merfolk | 10 | 3.8 | 5.2% | 1,420 | 1,377 | 2,488 |
| MBurn-Stompy | 9 | 3.2 | 4.3% | 1,047 | 1,277 | 2,440 |
| Cyclone-MBurn | 11 | 2.5 | 3.4% | 770 | 818 | 1,297 |
| Cyclone-Merfolk | 7 | 2.1 | 2.8% | 811 | 1,071 | 2,130 |

### 2b. Per pairing and paying side (CPU-h; top rows = 80% of the set)

"fc main" and "cf" are the forecasts OF THE OPPONENT this side paid for.

| pairing | side | own search | fc main | cf | resp windows | total (share) | stage-2 share of own units |
|---|---|---|---|---|---|---|---|
| Cyclone-EE | Cyclone | 4.63 | 0.85 | **9.32** | 0.67 | 15.47 (20.9%) | 63% |
| Merfolk-Stompy | Merfolk | **9.80** | 0.06 | 0.43 | 0.24 | 10.52 (14.2%) | 75% |
| EE-Stompy | EE | 5.47 | 0.19 | 2.41 | 0.03 | 8.10 (11.0%) | 58% |
| Cyclone-EE | EE | 1.83 | 0.81 | 2.50 | 0.20 | 5.34 (7.2%) | 56% |
| EE-Stompy | Stompy | 2.09 | 1.00 | 0.83 | 0.22 | 4.13 (5.6%) | 69% |
| Cyclone-Stompy | Cyclone | 2.34 | 0.06 | 1.09 | 0.30 | 3.78 (5.1%) | 60% |
| EE-Merfolk | Merfolk | 1.59 | 0.96 | 0.26 | 0.69 | 3.50 (4.7%) | 73% |
| EE-Merfolk | EE | 3.17 | 0.04 | 0.02 | 0.11 | 3.34 (4.5%) | 52% |
| MBurn-Stompy | MBurn | 2.31 | 0.10 | 0.20 | 0.16 | 2.77 (3.7%) | 70% |
| EE-MBurn | EE | 2.29 | 0.06 | 0.08 | 0.00 | 2.43 (3.3%) | 57% |
| MBurn-Merfolk | Merfolk | 1.48 | 0.11 | 0.11 | 0.38 | 2.08 (2.8%) | 68% |
| Cyclone-Stompy | Stompy | 0.22 | **1.32** | 0.48 | 0.00 | 2.02 (2.7%) | 77% |

The other 8 rows (each < 2.7%) are the cheaper sides' own search (Stompy vs Merfolk 1.5 h, MBurn vs Merfolk 1.6 h,
Cyclone vs MBurn / Merfolk 1.3 h each) and MBurn / Merfolk paying 0.6-0.8 h each for main forecasts of Cyclone or EE.

### 2c. Forecast cost by payer -> subject

| payer -> subject | CPU-h | share | main | cf (share of row) | set8 (60 games) |
|---|---|---|---|---|---|
| Cyclone -> EE | 10.17 | 13.8% | 0.85 | 9.32 (92%) | 3.69 (81% cf) |
| EE -> Cyclone | 3.31 | 4.5% | 0.81 | 2.50 (76%) | 1.66 (49% cf) |
| EE -> Stompy | 2.61 | 3.5% | 0.19 | **2.41 (93%)** | 0.26 |
| Stompy -> EE | 1.83 | 2.5% | 1.00 | 0.83 (46%) | 0.82 |
| Stompy -> Cyclone | 1.80 | 2.4% | 1.32 | 0.48 (27%) | 0.50 |
| Merfolk -> EE | 1.22 | 1.7% | 0.96 | 0.26 (21%) | 0.84 |
| Cyclone -> Stompy | 1.14 | 1.5% | 0.06 | **1.09 (95%)** | 0.09 |
| MBurn -> EE | 0.89 | 1.2% | 0.76 | 0.12 (14%) | 0.95 |
| MBurn -> Cyclone | 0.82 | 1.1% | 0.82 | 0.00 | 0.70 |
| Merfolk -> Stompy | 0.49 | 0.7% | 0.06 | **0.43 (88%)** | < 0.1 |

Two subjects are expensive by themselves (EE, Cyclone: draw-driven re-solves in every forecast turn, forecast-cost
M1). Stompy became an expensive SUBJECT in set9 only through its counterfactuals (rows in bold).

264 of 964 half-turns had an own search under 2 s and still carried 2.5 h of forecasts (the lazy main forecast LF is
on in set9; most of this is counterfactual games read by a short search, plus the reads the lethal check makes).

### 2d. Own search by deck: the vote, and the per-unit price

| deck | own CPU-h | Munits | us/unit | stage-2 share of units | votes / decisions | stage-2 units in votes with a completeness round | ... with a 4x re-score |
|---|---|---|---|---|---|---|---|
| Merfolk | 12.9 | 160 | 290 | 73% | 93 / 228 | 84% | 35% |
| EE | 12.8 | 196 | 233 | 56% | 145 / 288 | 90% | 54% |
| Cyclone | 9.6 | 671 | 51 | 62% | 146 / 260 | 12% | 56% |
| MBurn | 4.9 | 158 | 111 | 69% | 99 / 199 | 53% | 44% |
| Stompy | 4.0 | 48 | 303 | 68% | 90 / 218 | 74% | 42% |

Stage-2 units by vote class, whole set: plain (no round, no re-score) 25%, round only 25%, re-score only 33%, both
17%. The top 5% of decisions hold 46% of all stage-2 units; the top 20 are 13 Cyclone-vs-EE turns (6-24 M units each,
mostly re-scores: one T9 decision re-scored 8 cells for 23.8 M units = 265 decision budgets), two Merfolk-vs-EE turns
and an MBurn T1 land choice (5.7 M).

**The per-unit price is the hidden half of own search.** Regression of each side's own-search CPU on (units, scored
lookahead block declarations), set9 sides:

| deck | us per unit | us per scored declaration | declarations per lookahead call | share of own CPU that tracks the block search |
|---|---|---|---|---|
| Merfolk | 53 | 107 | 16.9 | **79%** (R^2 0.92; units alone 0.38) |
| MBurn | 71 | 43 | 3.1 | 35% |
| Stompy | 211 | 49 | 8.7 | 32% |
| EE | 133 | 129 | 4.4 | 48% (collinear; treat as an upper bound) |
| Cyclone | 16 | 336 | 2.0 | 48% (collinear; not credible as a per-declaration price) |

The Merfolk figure is robust (it is what makes Merfolk's us/unit swing from 46 to 726 between games: S9__Stompy__
Merfolk__02 side B = 8.5 M units, 51 M scored declarations, 6,199 s). For the other decks the board-size effect is
collinear with other per-node costs, so read 30-50% as an upper bound. A 150 s `perf` sample of EE's first two turns
vs Stompy (small boards) put at least 9.6% of the samples inside `LookaheadOpponentCombat` (SearchBlocks 4.1%,
SearchWaveBlocks 2.2%, the hold-back's `HoldBackAttacker` 1.6%, `RulePlan` 1.6%; truncated DWARF stacks, so these are
lower bounds). Each scored declaration is a GameState copy, a combat resolution and a `DefenderLeaf`; none is charged
to the budget (DuelChannel.cpp ~4820-4865; `SearchBlocks` ~2666-2760). Since s8fix-block (`MTG_DUEL_BLOCK_STAGE`,
int13) a finite-budget call also enumerates up to 4,096 declarations (was 64/256) and estimates incoming damage for
each, to stage the 64 it scores.

### 2e. Top half-turns (set9; 5% of the 964 half-turns = 39% of the CPU)

| CPU-s | game | round, side | own | fc main | cf | other side's windows |
|---|---|---|---|---|---|---|
| 8,958 | S9__Cyclone__EE__01 | r9 A Cyclone | 2,998 | 41 | 5,919 | 0 |
| 5,532 | S9__Stompy__EE__01 | r5 B EE | 3,212 | 16 | 2,303 | 0 |
| 4,420 | S9__Merfolk__Stompy__02 | r4 A Merfolk | 4,410 | 0 | 10 | 0 |
| 4,181 | S9__Stompy__Merfolk__02 | r3 B Merfolk | 3,824 | 5 | 34 | 319 |
| 3,841 | S9__EE__Cyclone__01 | r10 A EE | 133 | 26 | 3,682 | 0 |
| 3,634 | S9__EE__Stompy__00 | r5 A EE | 1,386 | 71 | 2,177 | 0 |
| 3,420 | S9__Stompy__Cyclone__01 | **r1** B Cyclone | 349 | 3 | **3,067** | 0 |
| 3,184 | S9__EE__Cyclone__00 | r4 B Cyclone | 716 | 112 | 2,356 | 0 |
| 2,802 | S9__Cyclone__EE__01 | r8 B EE | 160 | 201 | 1,541 | 901 |
| 2,786 | S9__Cyclone__EE__01 | r5 A Cyclone | 658 | 107 | 2,021 | 0 |

Note row 7: Cyclone's FIRST turn spent 3,067 s on counterfactual games of Stompy (Stompy's T1 mana creature is the
obvious candidate: `MTG_DUEL_FC_MANA_CF`; Sol Ring and other Stompy artifacts open ADDITION counterfactuals only
from int13f on).

### 2f. Cyclone vs EE (s9slow-cyc), and whether the same counterfactual pattern drives the other expensive pairings

s9slow-cyc (S9__Cyclone__EE__01, 25,488 s): Cyclone's counterfactual forecast games of EE are 55% of the game; of
Cyclone's forecast units, land/removal counterfactuals 65.7%, counter replays 26.3%, and 15.8% are exact duplicate
games (zone twins: the same land destroyed vs exiled). A forecast-game unit costs ~340-490 us against ~25 us for a
Cyclone search unit, so a budget charging forecast games at their units sees ~1/16 of their cost. Its fixes:
`MTG_DUEL_CF_ZONE_FOLD` (sound, ON, ~7.5% of that game), `MTG_FCAST_CPU_PRICE` (re-price x16, OFF), `MTG_DUEL_CF_TRACE`
(log); designs D1 (turn-start memo for counter replays, sound), D2 (functional-twin land fold, sound), D3/D4 (lossy,
USER).

The same pattern elsewhere, from the ledger (2b, 2c):

| pairing | counterfactual share of the pairing's CPU | who pays, for what | verdict |
|---|---|---|---|
| Cyclone-EE | 57% (11.8 of 20.8 h) | Cyclone for EE 9.3 h, EE for Cyclone 2.5 h | the pattern (s9slow-cyc) |
| EE-Stompy | 27% (3.2 of 12.2 h) | EE for Stompy 2.4 h (93% of EE's forecast cost), Stompy for EE 0.8 h | **yes, the same pattern**, but with Stompy's mana creatures and EE's Wave exiles as the removals (suspected `MTG_DUEL_FC_MANA_CF`); EE's own search (5.5 h) is still the larger half |
| Cyclone-Stompy | 27% (1.6 of 5.8 h) | Cyclone for Stompy 1.1 h (95% cf), Stompy for Cyclone 0.5 h | yes (Cyclone's T1 turn in S9__Stompy__Cyclone__01: 3,067 s of counterfactuals of Stompy) |
| EE-Merfolk | 4% (0.3 of 6.8 h) | small | **no**: EE's own search 3.2 h, Merfolk's own search 1.6 h, Merfolk's main forecasts of EE 1.0 h, Merfolk's windows 0.7 h |
| Merfolk-Stompy | 4% (0.5 of 12.5 h) | small | **no**: Merfolk's own search 9.8 h = the hold-back vote + the lookahead block search (2d) |

So the counterfactual fixes (zone fold, R1 + the CPU price, D1/D2) reach Cyclone-EE, EE-Stompy and Cyclone-Stompy
(~23% of set9 together through their cf), and do nothing for Merfolk-Stompy or EE-Merfolk, whose cost is the vote and
the per-node block search (P1, P2, P5). The zone fold should also bite on EE-Stompy if Stompy's forecast reads no
graveyard (a dork that chump-blocked vs one a Wave exiled is the same zone-twin shape); unmeasured.

## 3. Growth set8 -> set9 (int12 -> int13c)

### 3a. Same deals vs new deals

| pairing | set8 mean (S8 deals) | set9, same deals (R13) | set9, new deals (S9) |
|---|---|---|---|
| Cyclone-EE | 4,895 | - (none replayed) | 12,488 |
| Merfolk-Stompy | 505 | 1,883 (n=4) | 6,235 |
| EE-Stompy | 1,748 | 2,010 (n=6) | 5,330 |
| EE-Merfolk | 1,362 | 1,545 | 2,818 |
| Cyclone-Stompy | 1,137 | 1,642 | 2,664 |
| MBurn-Stompy | 880 | 1,215 | 1,308 |
| EE-MBurn | 2,899 | 2,295 | 968 |
| MBurn-Merfolk | 1,500 | 1,310 | 1,422 |
| Cyclone-Merfolk | 1,609 | 622 (n=1) | 1,146 |
| Cyclone-MBurn | 1,148 | 1,049 | 625 |

Paired totals (35 deals): own search 8.35 -> 10.38 h, main forecasts 2.45 -> 2.64, counterfactuals 1.01 -> 1.60,
windows 1.13 -> 1.00; **12.9 -> 15.6 h, x1.21**. 18 of 35 games kept the same winner and round.

### 3b. Where the paired growth is (CPU-s, summed over the paired games of the pairing)

| pairing | side | component | set8 -> set9 | attributed to |
|---|---|---|---|---|
| Merfolk-Stompy (4) | Merfolk | own search | 892 -> 5,942 | `MTG_DUEL_LA_OPP_HOLDBACK` (s8fix-leaf, 608c1af4a1, ON). **Proven**: replay with Merfolk's hold-back off, side B 118 s vs 2,508 s (slow-merfolk-nck.md r1) |
| Merfolk-Stompy (4) | Merfolk | windows | 0 -> 571 | Vial windows in a game that diverged |
| EE-Stompy (6) | EE | counterfactual | 667 -> 2,869 | suspected `MTG_DUEL_FC_MANA_CF` (s8fix-vote, ON); not isolated (3c) |
| EE-MBurn (4) | EE | own search | 4,073 -> 5,810 | unattributed (candidates: the life twin's inclusive searches `MTG_LIFE_TWIN_TIE`, `MTG_NCK_RESCORE_DEEPEN`, the burn2 window nodes) |
| MBurn-Stompy (3) | MBurn | own + windows | 2,093 -> 3,285 | burn2's new response windows / suspended-burn node (s8fix-burn2) |
| Cyclone-Stompy (3) | Stompy | fc main | 771 -> 1,282 | Cyclone forecast games got dearer (cycee/cyc fixes); small |
| MBurn-Merfolk (4) | MBurn | own search | 3,694 -> 1,981 | offset: set8's 13.1 M-unit T1 vote did not recur |

The flags folded between int12 and int13c that ADD work (from the fix records): `MTG_DUEL_LA_OPP_HOLDBACK`,
`MTG_DUEL_PROGRESS_TIE` (a RulePlan + clock per notional opponent turn, also in forecast games), `MTG_DUEL_FC_MANA_CF`,
`MTG_NCK_RESCORE_DEEPEN` + `_FIDELITY` (deciding cells searched past the world's depth at 4x), `MTG_DUEL_BLOCK_STAGE`
and `MTG_DUEL_WAVE_STAGE` (up to 4,096 declarations enumerated per call), `MTG_LIFE_TWIN_TIE`, `MTG_RESP_REDECIDE`,
`MTG_INC_ORDER_AXIS`, `MTG_NCK_PASS_HOLD_KEY` (more vote keys), `MTG_SAGA_CH1_SCOPE`. Folded after set9 (int13d-f), measured
here: `MTG_DUEL_FC_ADD_CF` (3c, ~2x on the replayed game); unmeasured: `MTG_DUEL_SUSPEND_KVOTE` (K x the suspend
node), the s9fix-life2 / vote2 tie rules, `MTG_EE_TUTOR_FADING_WAVE`. Folds that REMOVE work:
`MTG_FCAST_LAZY` (measured below), `MTG_DEDUP_CLEAN_REP`. None of the records measured its fold's CPU before
landing, which is what section 5's gate is for.

`MTG_FCAST_LAZY` (lazy main forecast, sound fold, ON in set9): the four `__lzoff` pairs are byte-identical to the lazy
games and cost 97 / 373 / 924 / 622 s lazy against 128 / 379 / 909 / 660 s eager: main forecasts -0% to -47%, about
-3% of these games' CPU. It is the right fold, but main forecasts are only 11% of the CPU now.

### 3c. Replay: what the current build (int13f) adds on a set9 deal

R13__EE__Stompy__01 on the int13f binary (`6509ff0033`), cut after round 4, one lane slot per arm
(`build/scratch/duel-cost/{mcf_on,addoff}`): all defaults vs `MTG_DUEL_FC_ADD_CF=0`. The second arm was first queued
as `MTG_DUEL_FC_MANA_CF=0`; it was switched before it started, because the int13f arm showed a larger, newer and
completely unmeasured cost (below), and the brief allows two replays. `MTG_DUEL_FC_MANA_CF` therefore stays a
suspect, not a measurement (it is first in the gate panel, 5b).

Both arms were stopped after round 2 (my own experiments; the result was already decisive and the lane was full).
CPU-s per half-turn (own search + forecasts; "fc" = all forecast CPU the side paid, main + counterfactual):

| half-turn | set9 (int13c) total / fc | int13f default total / fc | int13f `MTG_DUEL_FC_ADD_CF=0` total / fc |
|---|---|---|---|
| r1 A (EE) | 205 / 5 | 411 / **87** | 317 / 7 |
| r1 B (Stompy) | 256 / 212 | 407 / 347 | 322 / 283 |
| r2 A (EE) | 356 / 6 | 316 / **214** | 334 / 10 |
| r2 B (Stompy) | 135 / 130 | 994 / **988** | 139 / 133 |
| **rounds 1-2** | **952** | **2,127** | **1,111** |

* **`MTG_DUEL_FC_ADD_CF` (s9fix-cycgap item 1, the addition counterfactual, DEFAULT ON in int13f) nearly doubles this
  game's cost through round 2 (2,127 vs 1,111 CPU-s), and it is almost all of int13c -> int13f's growth here (952 ->
  2,127).** With it off, the forecast CPU falls back to set9's level on every half-turn. Mechanism (from the record):
  every lookahead line that puts one of OUR nontoken, nonland, printed-noncreature, non-Aura permanents onto the
  battlefield replays the opponent's forecast game with that permanent added, keyed by the permanent's projection
  hash (a Wave's fade count included), once per world. EE adds enchantments in nearly every line; Stompy's lines add
  its artifacts. Its own record flagged exactly this ("Measure CPU with `=0` against `=1` ... before integrating"),
  and it was integrated unmeasured.
* It is also a play change: EE's T1 differs between the arms (pick 1 vs 0, life 17 vs 19), and the games re-converge
  on life by round 2. So per-round numbers past r1 A are not strictly paired; the size of the difference is.
* `MTG_DUEL_FC_MANA_CF` was not isolated (see above). The circumstantial case stays: the Stompy-subject
  counterfactual rows grew from 0.3 h to 3.9 h between set8 and set9, while ADD_CF did not exist in set9.

### 3d. The abd1 A/B so far (int13d1, 81 of 360 games, all EE games of 4 pairings)

| arm | paired games | control CPU-h | arm CPU-h | ratio | byte-identical to control | own / fc main / cf |
|---|---|---|---|---|---|---|
| cfchg (`MTG_FCAST_CF_CHARGE`, R1) | 13 | 16.5 | 14.8 | **0.90** | 9 / 13 | own -21%, fc main +12%, cf +4% |
| tpool (`MTG_FCAST_TURN_POOL`, R2) | 12 | 14.7 | 14.8 | 1.00 | **13 / 13** | -4% / -5% / -2% (noise) |
| main2, burnh6, expo (valuations) | 14 each | 17.1 | 17.1-17.3 | 1.00-1.01 | **14 / 14** | - |

* **R1 saves where it does not change play.** 9 of 13 R1 games are byte-identical to control, and on the 11 with the
  same winner and round the CPU fell 10.6 -> 8.3 h (-22%), e.g. Cyclone__EE__00 3,321 -> 2,319 s with an identical
  digest. The saving is in OWN search (later waves stop once the charge reaches the budget), not in the
  counterfactual games themselves. Two outcomes changed (EE__Cyclone__02 A6 -> A7, Cyclone__EE__01 A5 -> B7).
* **R2 bought nothing** on these games.
* **Red flag for the A/B's owner:** four of five lever arms are byte-identical to control on every finished game. For
  `MTG_FCAST_TURN_POOL` that can be genuine (a 3x per-turn pool that never binds), but `MTG_NCK_MAIN2` (a K-sample
  main 2) changing nothing in 14 EE games, and the two leaf valuations changing nothing either, is the "byte-identical
  A/B on a new feature" pattern. Worth checking that the side-A job flags reach the threads that read them (NC-K
  worlds, forecast threads) before reading those arms as "no effect".

## 4. Prune proposals, ranked by expected set9 CPU saved

Classes: **(a)** sound fold / identity, default ON allowed; **(b)** re-price, inert at an unlimited budget (the
preferred shape; a play change at the shipped budget, so it goes through an A/B and GT accept, but needs no USER
sign-off to exist); **(c)** lossy heuristic or structural setting (data + USER agreement; never adopted by an agent).
Savings are rough shares of set9's 73.9 CPU-h and overlap (stage-2 savings stack only partly).

| # | proposal | class | est. saving | evidence / what is still needed |
|---|---|---|---|---|
| **P1** | **Price the lookahead block search.** Charge each scored lookahead declaration (and the staging enumeration, per 64 enumerated) to the decision budget in units (`TurnSolver::ChargeDecisionUnits`, which returns at once with no budget). The budget then bounds CPU on wide boards the way it does on narrow ones. | (b) | up to ~20% (Merfolk own search alone is 17% of set9 and ~80% of it is block scoring; EE/Stompy/MBurn 30-50% upper bounds) | the regression in 2d; needs a units-per-declaration calibration (one perf profile of a Merfolk-vs-Stompy turn, then pick the charge so a unit costs about what it costs on a narrow board, ~50 us), then a held-out A/B on the small set (it shortens wide-board searches at the shipped budget) and the d8 b0 recovery check on slower games |
| **P2** | **Price the completeness round per candidate** (`MTG_NCK_COMPLETENESS_PRICE`, implemented on wip/slow-merfolk, in int13e+, default OFF). A round starts only if the pool left pays for its exclusion searches and one candidate's cells. | (b) | ~8% (votes with a round hold 42% of stage-2 units; the r2 trace cut 71% of that vote) | 61 of 595 set9 votes played a round candidate: 16 identity twins, 34 within 2 summed win-turns, 11 one more world won (~2% of votes). Held-out A/B on the small set |
| **P0** | **Bound the addition counterfactual** (`MTG_DUEL_FC_ADD_CF`): first measure it on the panel; then either (a) a provable-irrelevance predicate (skip an addition whose permanent has no ability that touches the opponent's game AND that no card in the opponent's public list can target, count or copy), or (c) the record's own narrowing (read additions only when the forecast side holds an answer type), or rely on P3 + P3b to price it | (a) or (c) | ~-45% of R13__EE__Stompy__01 rounds 1-2; set-wide unmeasured (it fires for EE, Stompy, Cyclone and Merfolk lines that cast noncreature permanents) | replay 3c; the gate panel with `=0` vs `=1`; the (c) variant needs the held-out A/B on the Cyclone-EE pairings it was built for and the USER's ruling |
| **P3** | **R1: charge counterfactual games** (`MTG_FCAST_CF_CHARGE`, exists, OFF) | (b) | measured **-10%** on 13 EE games (-22% where play did not change) | abd1 arm (3d); finish the A/B (both seats, all pairings), d8 b0 on the 2 changed games |
| **P3b** | **CPU price of a charged forecast game** (`MTG_FCAST_CPU_PRICE`, s9slow-cyc item 2, OFF): R1 charges at game units, which are ~16x cheaper than their CPU; x16 makes the charge match | (b) | on top of R1: lets a finite budget bound the 24% counterfactual share instead of ~1/16 of it | A/B together with R1 on the cf pairings (Cyclone-EE, EE-Stompy, Cyclone-Stompy), both seats |
| **P3c** | **Zone fold of the counterfactual key** (`MTG_DUEL_CF_ZONE_FOLD`, s9slow-cyc item 1, ON in its branch) | (a) | ~7.5% of S9__Cyclone__EE__01; set-wide ~2-4% (Cyclone-EE cf 16% of set9 x ~16% duplicates, plus EE-Stompy if Stompy reads no graveyard) | digest check (s9slow-cyc did); gate panel (5b) |
| **P3d** | **D1 turn-start memo for counter replays; D2 functional-twin land fold** (s9slow-cyc designs) | (a) | D1 targets the 26.3% counter-replay share of Cyclone's EE forecasts (~3% of set9); D2 ~4.5% of those units | build + identity checks |
| **P4** | **Sweep-axis twin fold** (`MTG_SWEEP_AXIS_ENGINE_GATE`, ON since int13e) | (a) | ~5-7% (18% of set9's restricted scoring cells were `#sweep1` twins) | landed; measure it with the gate in section 5 |
| **P5** | **The exclusion round applies what it excludes** (slow-merfolk a2, designed, not built): the post-apply dedup then skips every twin of an excluded plan (no-dig, land slot, look-top, putback...). | (a) | ~3% (8% of cells were no-dig twins; other axes unmeasured) and better round candidates | build it; digest check on the R13 Merfolk deals (twins removed, picks unchanged except where a twin was played) |
| **P6** | **Re-score ceiling on the base budget (V-RS):** the deciding-cell re-score may overrun to 25 x the BASE decision budget instead of 25 x its 4x budget. | (b) | ~5% (re-score votes hold 50% of stage-2 units, 56% for Cyclone; the top decision re-scored 8 cells for 265 decision budgets) | one `MTG_NCK_TRACE` replay of S9__Cyclone__EE__01 T9 to split the 23.8 M units; then an A/B on Cyclone/EE/MBurn; it is the S7 Craterhoof re-score's budget, so that row must still recover |
| **P7** | **Stage-2 cells at a fraction of the decision budget** (P4 of slow-cases) | (b), USER owns the setting | ~6% at 1/2 (Cyclone's cells run to ~61k of the 90k budget; others are not budget-bound) | K16 b0 agreement + held-out A/B |
| **P8** | **Hold-back cache:** memoise the team hold-back (`HoldBackAttacker` / `TeamHeldAmong` fixpoint) on the mirrored board inside one decision | (a) speed-up, identity | unknown; >= 1.6% of EE's early-turn samples, more on wide boards | perf profile of a Merfolk-vs-Stompy turn first |
| **P9** | **Canonical counterfactual key** (identical permanents removed = one game, results renumbered; SLOW.md CK) | (a) | unknown | the `[duel-cf]` counter (forecast-cost V1) to count keys that collapse |
| **P10** | **Lazy staging of block declarations:** emit survivor declarations first instead of enumerating 4,096 and estimating each | (a) speed-up | small (EnumerateDeclarations + IncomingDamage ~1% in the EE sample; more on Merfolk boards) | same perf profile |
| - | R2 `MTG_FCAST_TURN_POOL` | (b) | **0** (abd1) | drop it |

**Structural knobs (all (c), the USER's calls; listed with the data that exists):**

| knob | now | what it costs | what it buys, from the logs |
|---|---|---|---|
| **K sampled worlds** | 8 | ~linear: K8 = 2.2x K4 CPU | 1,124 paired duels (EE vs 19 gauntlet decks, int ~12-13, `build/scratch/duel/nckK/current_report.txt`): K8 **+1.1 pp** EE wins vs K4, se 1.2 (not significant); K16 vs K8 on 419 pairs: -0.7 pp, CI [-4.5, +3.1], 2.09x CPU (kcensus). The USER chose K8; this is the largest single lever (~-50%) and the evidence for its value is weak. Needs a small-set rerun on the current engine before any change |
| **Forecasts per world (L1)** | 1 per world (8) | main forecasts 11% + counterfactuals 24%, both per forecast object | 4 forecasts read by 8 worlds would roughly halve both: up to ~-18%. No data; needs the all-pairings A/B + DPE |
| **Turn budget** a/b_turn_budget_ms | 100 | bud1/bud2 (older model, 1,500 duels per arm): in-duel CPU +69% at b100 vs b20 | b100 +1.3 pp vs b20 (sign test p ~0.07); b200 adds nothing over b100. b50 not measured on its own. Halving it would cut much of own search but the vote cells are budget-bound only for Cyclone |
| **Forecast length** | 3 turns | main + cf cost ~linear in length | no data; lossy (late threats unpriced) |
| **Completeness-round count cap** | uncapped (pool test) | 42% of stage-2 units in round votes | P2 is the budget-faithful version; a fixed cap is lossy at large budgets, not proposed |
| **Which forecast casts Remand may strike; fewer removal sets per lookahead** (s9slow-cyc D3 / D4) | all | counter replays 26% and removal sets 66% of Cyclone's EE forecast units | D4 needs `MTG_DUEL_CF_TRACE` data first; both lossy |
| **Super-majority shortcut** (play the 7-of-8 proposal when the dissenter found no win in budget) | off | would remove the hold-back votes | needs an A/B + d8 b0 check that skipped votes do not hold the best line |
| **Revert `MTG_DUEL_LA_OPP_HOLDBACK`** | ON | the Merfolk-Stompy growth | a model-correctness fix; not proposed. P1 + P8 are the right shape |

Not proposed: a unit ceiling on forecast games (generic truncation), dropping the idle pass or the land-only twins
from the vote ("do nothing more" is never prunable), pruning Force of Vigor targets further.

## 5. Target and cost gate

### 5a. Per-game CPU target (proposal)

| class | set9 median / p90 | proposed median / p95 |
|---|---|---|
| all small-set games | 1,490 / 7,703 | **<= 900 / <= 4,000** |
| Cyclone-EE | 10,932 / 25,488 | <= 3,000 / <= 8,000 |
| EE vs Stompy / Merfolk / MBurn | 1,042-3,067 / up to 8,596 | <= 1,200 / <= 4,000 |
| Merfolk-Stompy | 5,141 / 8,061 | <= 900 / <= 2,500 |
| the other five pairings | 770-2,084 | <= 700 / <= 2,000 |

Reasoning: set8 ran a median of 1,202 s; the K census at K8 measured ~1,015 s per EE game; set6 was 448 s. P1-P6
together plausibly remove 35-45% (more on Merfolk-Stompy and the EE pairings), which reaches these numbers without
touching K; the Cyclone-EE row also needs s9slow-cyc's fixes. These targets are set against int13c (set9); the
current int13f adds the addition counterfactual (3c), so P0 comes first or the starting point is higher still. A 25,000 s game is 7 h of single-core wall: the p95 cap is
what keeps a 20-worker batch from spending its last hours on 1-3 games.

### 5b. A cost gate for every fold

1. **Panel (fixed repros, cut early):** six set9 games, each cut with `MTG_DUEL_STOP_AFTER_ROUND` at the round
   that holds its cost (CPU to that point on int13c in brackets): R13__Stompy__Merfolk__00 round 2 (1,291 s; the
   hold-back vote, Merfolk's wide-board block search), R13__EE__Stompy__01 round 4 (2,875 s; counterfactuals of
   Stompy), S9__Stompy__Cyclone__01 round 1 (3,471 s; Cyclone's T1 counterfactuals of Stompy), R13__MBurn__Stompy__02
   round 1 (702 s; MBurn's T1 vote with 4 re-scores), R13__EE__MBurn__02 round 1 (663 s; EE's own search),
   S9__Cyclone__EE__00 round 2 (1,910 s; Cyclone's vote and its EE counterfactuals; coordinate with s9slow-cyc). About
   3 CPU-h per arm; on the 4 lane slots both arms finish in roughly the longest repro's wall (~1.5 h). A fold that
   touches only forecasts or only the vote runs the repros it can reach (2-3 of them, under an hour).
2. **How:** flag ON vs OFF on the SAME binary (every fold has a lever for its A/B arm already; `MTG_PGO=0` both arms).
   Report per repro: CPU ratio, units ratio, scored lookahead declarations ratio, and whether the digest moved.
3. **First runs owed:** `MTG_DUEL_FC_ADD_CF` (=0 vs =1), `MTG_DUEL_FC_MANA_CF` (=0 vs =1), `MTG_DUEL_LA_OPP_HOLDBACK`,
   `MTG_DUEL_SUSPEND_KVOTE`, `MTG_SWEEP_AXIS_ENGINE_GATE` and s9slow-cyc's `MTG_DUEL_CF_ZONE_FOLD`: every default-ON
   fold since set8 whose CPU was never measured.
4. **Rule:** a sound fold must show equal digests and CPU <= 1.0x. Any fold that raises the panel's total CPU by more
   than 10%, or any single repro by more than 25%, lands with its numbers in the fix record and in the parent's
   message to the USER (cost is then a stated trade, not a surprise in the next set). The ledger script reproduces
   section 2 for every review set, so the per-pairing medians can be checked against 5a each time.
5. **Why a panel and not the next review set:** set8 -> set9 shows the deals move cost by 2-3x on their own, which
   hides a fold's cost completely; only a same-deal, same-binary flag comparison measures it.

## 6. Open questions for the USER (defaults taken; nothing waits on them)

0. **`MTG_DUEL_FC_ADD_CF` stays ON** (a completeness fix) but costs ~2x on the replayed EE-Stompy game. Default: keep it
   on, measure it on the panel, and bring a bounded version (P0 (a) if a provable predicate exists, else P3 + P3b)
   with numbers. The narrowing in its own record is lossy and would be your call.

1. **K = 8.** It is the biggest cost lever (K4 halves the CPU) and the only paired data (old engine, EE vs gauntlet)
   reads +1.1 pp for K8 (se 1.2). Default: K stays 8; the parent can rerun a K4-vs-K8 small-set A/B on the current
   engine if you want the number for this engine.
2. **P2 / P3 / P6 / P7 adoption** after their A/Bs (P7's budget fraction is your setting). Default: run the A/Bs.
3. **L1 (fewer forecasts than worlds) and the turn budget** are your calls; no A/B is running for either.
