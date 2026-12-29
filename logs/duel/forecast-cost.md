# 1v1 duel CPU: where set7 spends it, why the forecast dominates, and prunes (2026-12-29)

USER request (verbatim): *"I would also like to root-cause any very slow cases for 1v1 and look for heuristic prunes as
needed. The idea would be to start within the small 5-deck set and address any quality issues and any slow cases. Your
goal would be to determine the cause and ideally suggest prunes we could make. Some of the time I will suggest the
prune."*

Scope: inference, code reading and existing logs only (no builds, no engine runs: the CPU was busy with a review
batch). Code read at the int12 tree, `.claude/worktrees/ctl-int11` HEAD `46c9f370f`. set7 itself ran on `8717f760e`
(int11 + slow-cases P1 `MTG_DUEL_CTR_REPLAY_CHARGE` ON + the first NC-K bound). Builds on `logs/duel/slow-cases.md`
(int11 tree) and does not repeat it: NCK bound, P1, P2 and the game-7020 analysis are taken as known.

Data: `build/scratch/duel/set7/batch.err` (60 games, 116,762 CPU-s = 32.4 CPU-h), `trace/`, and the earlier forecast
trace repro `build/scratch/duel/slowcases/r1` (int10d, CEN__EE__Cyclone__00, rounds 1-3, `MTG_DUEL_FC_TRACE=1`). Tools
written for this note: `build/scratch/fcost/{rank,table,alts,perturn,fcturns,fcsplit}.py`.

## 0. Summary

1. **The forecast is half of all duel CPU, and EE and Cyclone are the only expensive forecast subjects.** Forecasts of
   the opponent (`dev`) = 58,297 s = **49.9%** of set7; own-turn search 49,005 s (42.0%); responder windows 9,185 s
   (7.9%). Forecasts OF Enchanted Evening = 35,894 s (30.7%), OF Unpredictable Cyclone = 20,434 s (17.5%), of the other
   three decks together < 2%. The ten most expensive games are all EE games (66.5% of the CPU); the top three are 35%.
2. **Cost = subject x payer.** Median CPU per forecast sample: EE forecast 39 s when Cyclone pays, 14 s Stompy, 6 s
   MBurn, 4.5 s Merfolk; Cyclone forecast 28.5 s when EE pays, 6-7 s for the others; MBurn / Merfolk / Stompy forecasts
   0.1-1.7 s. The SUBJECT sets the price of one forecast game (draw-heavy turns, big boards, no-win tails). The PAYER
   multiplies it: its lines remove or counter the subject's permanents, and every such line opens COUNTERFACTUAL games
   (a whole new 3-turn forecast game each). Reading the payer spread as counterfactual work: ~89% of Cyclone's EE
   forecasts, ~67% of Stompy's, ~79% of EE's Cyclone forecasts. In the r1 trace, counterfactual games were measured at
   87% of Cyclone's EE-forecast wall time, and 135 of 211 were removal/land counterfactuals (not counter replays).
3. **Nothing bounds the forecast per turn.** Each own turn plays K = 8 forecast games (serially), 3 forecast turns each,
   and every DECISION inside a forecast turn gets a fresh 18k-unit model budget. Breakpoint re-solves after mid-turn
   draws are included (Presence triggers, cantrips, cycling). In r1, **75% of EE forecast units are in turns that spent
   more than one decision budget, and 46% in turns over 3x**. Counterfactual games are lazy and memoised, but charged
   to no budget: only counter replays are, since P1. Forecast games have no unit ceiling (`abandon_units` = 0).
4. **Three kinds of counterfactual work are wasted outright (sound folds, section 5 S1-S3):**
   - The lookahead hook selects the counterfactual source (playing the game if needed) BEFORE it knows whether the
     notional turn is inside the forecast. Beyond forecast turn 3 the result is discarded. Most rollout turns are past
     turn 3, and that is where Ulamog / Emrakul / Terastodon removal happens.
   - The "least-burning alternative" scan forces EVERY missing alternative, even after it finds one with burn 0, which
     cannot be beaten (EE's forecasts always have burn 0).
   - The `[duel-dev]` log line forces every lazy alternative of sample 0 (every review batch runs with `log: true`).
5. **Own search: the K = 8 vote's stage 2 is still 52-71% of own-search units in set7** (with the NC-K bound), about
   25% of all CPU. One outlier, `S7__EE__MBurn__01`, is not a forecast case: EE's own search there costs 7,038 s at
   1,017 us/unit, against 89 us/unit in `S7__EE__MBurn__00` with the same search shape. It needs a perf sample
   (section 4 M6).
6. **Wall time: the forecast is serial, so the batch has a long tail.** The last ~9 of 12.3 h ran 1-3 games at
   5-15% utilisation, and every one of those games was forecast-dominated.

## 1. Data and method

* `[duel-cost]` per side (BatchRunner.cpp ~3406): `fresh=<n>/<units>/<cpu ms>` = the side's own real-turn searches (the
  NC-K vote included), `dev=<n>/<cpu ms>/<added>` = forecasts of the OTHER side that this side paid for, counterfactual
  games included (`BookLazyCpu`), `dalt` = lookahead turns that read a counterfactual. `[duel-gw] cpu_ms` = this side's
  responder windows. Side CPU (DuelRunner.cpp ~6665) = own thread + mull + dev + pitch + xc + gd + fov(gw) + sw, so
  `side - fresh - dev - gw` is the small remainder ("other").
* Stage-2 share of own search: `[nc-k] extra_units` summed per side over the side's fresh units, applied to the side's
  fresh CPU. This assumes a uniform per-unit cost within a side.
* Per-turn CPU is NOT logged (no CPU on `[duel-dev]` / `[duel-turn]`). The per-round view below uses forecast size and
  vote units. The review's heartbeat-clock turn times (Cyclone-EE.md) are wall time and include a 4.3 h box stall and
  host contention: wall minus stall exceeds CPU by ~10,000 s in S7__EE__Cyclone__01. **Read CPU, not wall.**

## 2. Cost tables

### 2a. Top 12 games by CPU, per side and component

| # | job | rounds | CPU s (% set7) | side | deck | side CPU s | forecasts of opp (dev) | own: K-vote stage 2 | own: rest | responder windows (gw) | other |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | S7__EE__Cyclone__01 | 7 | 18,796 (16.1%) | A | EE | 6,216 | 3,658 (59%) | 674 (11%) | 1,814 (29%) | 0 (0%) | 71 |
| | | | | B | Cyclone | 12,580 | **9,831 (78%)** | 985 (8%) | 592 (5%) | 1,172 (9%) | 0 |
| 2 | S7__Cyclone__EE__01 | 8 | 13,264 (11.4%) | A | Cyclone | 6,612 | 3,928 (59%) | 989 (15%) | 647 (10%) | 1,018 (15%) | 30 |
| | | | | B | EE | 6,652 | **5,565 (84%)** | 566 (9%) | 471 (7%) | 0 (0%) | 50 |
| 3 | S7__EE__MBurn__01 | 6 | 8,934 (7.7%) | A | EE | 7,115 | 68 (1%) | **3,850 (54%)** | **3,188 (45%)** | 0 (0%) | 9 |
| | | | | B | MBurn | 1,819 | 1,050 (58%) | 278 (15%) | 134 (7%) | 357 (20%) | 0 |
| 4 | S7__Cyclone__EE__02 | 9 | 7,324 (6.3%) | A | Cyclone | 4,270 | 2,378 (56%) | 875 (20%) | 621 (15%) | 397 (9%) | 0 |
| | | | | B | EE | 3,054 | 1,971 (65%) | 152 (5%) | 288 (9%) | 585 (19%) | 58 |
| 5 | S7__EE__Stompy__01 | 8 | 5,848 (5.0%) | A | EE | 1,673 | 10 (1%) | 540 (32%) | 412 (25%) | 711 (42%) | 1 |
| | | | | B | Stompy | 4,175 | **4,052 (97%)** | 79 (2%) | 43 (1%) | 0 (0%) | 0 |
| 6 | S7__EE__Cyclone__02 | 7 | 5,393 (4.6%) | A | EE | 2,423 | 1,655 (68%) | 348 (14%) | 267 (11%) | 0 (0%) | 153 |
| | | | | B | Cyclone | 2,970 | 2,335 (79%) | 270 (9%) | 251 (8%) | 114 (4%) | 0 |
| 7 | S7__EE__Cyclone__00 | 14 | 5,043 (4.3%) | A | EE | 1,882 | 1,348 (72%) | 304 (16%) | 175 (9%) | 0 (0%) | 56 |
| | | | | B | Cyclone | 3,161 | 1,942 (61%) | 531 (17%) | 295 (9%) | 391 (12%) | 1 |
| 8 | S7__EE__Merfolk__01 | 8 | 4,942 (4.2%) | A | EE | 1,424 | 10 (1%) | 686 (48%) | 727 (51%) | 0 (0%) | 1 |
| | | | | B | Merfolk | 3,518 | 1,647 (47%) | 229 (7%) | 56 (2%) | **1,586 (45%)** | 0 |
| 9 | S7__Cyclone__EE__00 | 10 | 4,182 (3.6%) | A | Cyclone | 2,223 | 1,385 (62%) | 312 (14%) | 173 (8%) | 352 (16%) | 0 |
| | | | | B | EE | 1,959 | 1,471 (75%) | 260 (13%) | 185 (9%) | 0 (0%) | 43 |
| 10 | S7__Merfolk__EE__01 | 5 | 3,941 (3.4%) | A | Merfolk | 2,276 | 1,506 (66%) | 307 (13%) | 120 (5%) | 343 (15%) | 0 |
| | | | | B | EE | 1,665 | 3 (0%) | 793 (48%) | 870 (52%) | 0 (0%) | 0 |
| 11 | S7__Stompy__EE__01 | 6 | 2,700 (2.3%) | A | Stompy | 1,673 | 1,639 (98%) | 3 (0%) | 31 (2%) | 0 (0%) | 0 |
| | | | | B | EE | 1,027 | 5 (0%) | 554 (54%) | 442 (43%) | 26 (3%) | 1 |
| 12 | S7__MBurn__EE__01 | 6 | 2,076 (1.8%) | A | MBurn | 1,199 | 915 (76%) | 108 (9%) | 79 (7%) | 97 (8%) | 0 |
| | | | | B | EE | 877 | 41 (5%) | 350 (40%) | 483 (55%) | 0 (0%) | 3 |

Counter replays and removal/land counterfactuals are both inside `dev`. The log does not split them; r1 measured
87% counterfactual / 13% main for Cyclone's EE forecasts.

### 2b. Whole set7 by component and deck (116,762 CPU-s)

| component | CPU s | share |
|---|---|---|
| forecasts paid by Cyclone (of EE 21,799; others 910) | 22,708 | 19.4% |
| EE own search | 21,628 | 18.5% |
| forecasts paid by EE (of Cyclone 15,669) | 16,059 | 13.8% |
| Cyclone own search | 15,993 | 13.7% |
| forecasts paid by Stompy (of EE 7,360) | 9,189 | 7.9% |
| MBurn own | 6,077 | 5.2% |
| forecasts paid by Merfolk (of EE 3,776) | 5,738 | 4.9% |
| forecasts paid by MBurn (of EE 2,959) | 4,603 | 3.9% |
| responder windows (all decks) | 9,185 | 7.9% |
| Merfolk own / Stompy own | 3,972 / 1,335 | 3.4% / 1.1% |

Stage 2 of the K vote, as a share of own-search units: Merfolk 0.71, Stompy 0.63, MBurn 0.63, Cyclone 0.60, EE 0.52.
Own-search cost per unit: EE 201 us, Stompy 221, Merfolk 95, MBurn 75, Cyclone 45. Cyclone's own search is cheap
per unit but huge in units: 356 M over 60 game-sides.

### 2c. Median CPU-s per forecast sample (row = subject, column = payer), set7

| forecast of \ payer | Cyclone | EE | MBurn | Merfolk | Stompy |
|---|---|---|---|---|---|
| Cyclone | - | **28.5** | 6.0 | 7.2 | 6.1 |
| EE | **39.4** | - | 6.4 | 4.5 | 13.6 |
| MBurn | 1.7 | 1.1 | - | 1.1 | 0.7 |
| Merfolk | 0.6 | 0.1 | 0.2 | - | 0.2 |
| Stompy | 1.1 | 0.2 | 0.2 | 0.2 | - |

set6 for comparison: EE paid by Cyclone 43, Stompy 8.7; Cyclone 0.3-0.7. The int10 `MTG_DUEL_FC_LIBRARY` fix made
Cyclone's forecast real, and that is correct work. P1 (counter replays charged) did not lower Cyclone's EE cost.

### 2d. Per round, top two games (forecast size, log-forced alternatives, vote stage-2 units)

`max_perms` = largest forecast board, lands included; `votes` = `cands/stage-2 units` per NC-K vote of the turn.

S7__EE__Cyclone__01 (B = Cyclone forecasting EE):

| round | B forecast of EE | B votes | A forecast of Cyclone | A votes |
|---|---|---|---|---|
| 1 | perms 5, alts 0 | c5/2.4M c2/0.8M | perms 3 | c1 |
| 2 | perms 9, alts 0 | c6/3.3M c5/4.5M | perms 4 | c1 |
| 3 | perms 17, alts 1 | c5/1.5M c2/0.8M | perms 8 | c4/0.7M |
| 4 | perms 22, alts 2 | c5/10.8M | perms 7 | c6/0.8M |
| 5 | perms 15 (2 turns), alts 4 | c4/9.8M | perms 9 | c12/0.7M |
| 6 | perms 22 (1 turn), alts 8 | c9/1.9M | perms 9 | 3 votes, c1 each |
| 7 | - | - | perms 14 | c1 |

S7__Cyclone__EE__01: Cyclone's EE forecast reaches 21 permanents in r6 and 16 in r7; its votes are c3-c5 at 3-6 M
stage-2 units per turn. EE's forecasts of Cyclone stay at 6-13 permanents, with votes c10/c11 at about 1.4 M in r6-r7.

The per-round CPU split is not logged; recommendation O1 in section 6 adds it.

## 3. What is forecast (code, int12 tree)

* **When:** once per real own turn of side X, before the turn, for the other side Y (DuelRunner.cpp ~6967-6986,
  `ScratchForecast`). The forecast is reused by every decision of that turn (main 1, main 2, breakpoint re-solves, the
  vote's stage 2), and by the scratch copies of X used in windows (installed through `ScratchModelScope`).
* **How many:** `nk = K` = 8 joint samples, one forecast per NC-K world (`fc` = sample 0, `fck` = 1..7). They are
  **played serially**: DuelSplit.inc ~1052-1063 loops `MakeForecast`, and each call blocks on its own `PooledThread`.
* **What one forecast is** (`MakeForecast` DuelRunner.cpp ~4933, `PlayForecast` ~4291): a scratch copy of Y, its
  hidden zones determinised for sample k, X's board projected in as it stands, X passive. Y plays `develop_turns` = 3
  turns with `RunDuelTurn` at Y's MODEL settings (depth 3, `budget_ms` 20 = 18,000 units **per decision**). Inside,
  Y's searches run the race hook (X's creatures attack at every notional turn), with no forecast of X (no recursion)
  and no NC-K vote (scratch threads stay single-sample).
* **Budget bound: none per turn and none per forecast.** Every executor entry and every breakpoint re-solve takes a
  fresh `DecisionBudget()` (AIEngine.cpp ~8456 `bp_budget`; the code's own comment says "a turn's total can run 100x a
  per-decision budget"). `abandon_units` = 0, so forecast games have no ceiling. The forecast charges X's search
  nothing (duel-perf-results.md 2b: "forecasts charge no search unit").
* **Counterfactual families** (each one is a whole new forecast game; lazy, played on first read on a scratch thread,
  memoised per forecast object, CPU booked to the payer's `dev`):
  - `ForecastAlt` (DuelChannel.h ~954): one per noncreature nonland permanent of Y on the starting board (creatures
    too when Y's forecast burns; never Opalescence-animated enchantments when it does not). It is read when the line's
    state lacks that permanent.
  - `ForecastRemovalAlt` (DuelChannel.h ~1060, DuelLandForecast.cpp `RemovalCounterfactual`): when a starting LAND is
    gone, or (H3) the hand differs. **Keyed by the whole removed set**, destinations and library positions included,
    so each distinct set is a new game. Emrakul's annihilator, Ulamog, Terastodon and Sink into Stupor make new sets
    turn after turn.
  - `ForecastCounterAlts` (DuelChannel.h ~1006): one replay per strike chain (Remand / Sink into Stupor / Memory
    Lapse). Charged to the reading decision since P1. Removal alternatives carry their own chains.
* **Memoisation is at the right level:** stage-2 candidates and windows of world k share forecast k's memo. Nothing
  can be shared across samples (different determinisation) or rounds (different state). The waste is elsewhere:
  work forced and then discarded (section 4 M2), work no budget can see (M3), and serial execution (M4).

## 4. Mechanisms

### M1. The subject's price per forecast game: draw-driven re-solves and no-win tails (EE, Cyclone)

* r1 per forecast turn (`fcturns.py` / `fcsplit.py`; 800 forecast turns): **EE forecast turns: median 9.3k units, but
  75% of all EE forecast units are in turns over 18k (one decision budget) and 46% in turns over 54k.** Cyclone forecast
  turns: median 2.6k; 83% over 18k but only 9% over 54k. Turns reach 139k-320k units. Cost is 209 us/unit, so a
  forecast turn costs 2-65 s.
* A forecast turn holds several decisions: main 1, main 2, combat, and a breakpoint re-solve after every hidden draw.
  EE draws on every enchantment with Enchantress's Presence out (two Presences double it), and Exploration adds land
  plays. Cyclone draws through Brainstorm, Ponder, Brainsurge, cycling and cascade, and Emrakul gives it extra turns.
  Those are exactly the two expensive subjects. The other three decks draw little mid-turn and cost 0.1-1.7 s per
  forecast. In r1, EE turns that cast 3 permanents with a Presence out had a median of 35.9k units, against 25.8k
  without one and 8.1k for turns with no cast.
* Against Cyclone nothing attacks EE inside its forecast (`x_creatures=[]`, `kills=0`). EE's rollouts never die, so they
  run to turn 15; the budget caps each decision, but the per-node cost stays high. EE's forecast boards reach 22
  permanents.

### M2. The payer's multiplier: counterfactual games, part of them discarded

* Reading section 2c with Merfolk (4.5 s) and Stompy (6.1 s) as main-only baselines: ~89% of Cyclone's EE forecast
  CPU (~19.4k s), ~67% of Stompy's (~4.9k s), ~30% of MBurn's (~0.9k s) and ~79% of EE's Cyclone forecasts (~12.4k s)
  are counterfactual games. That is **~37k s, about a third of set7**. Rough: it treats a median spread as cause. r1
  (direct): 87% for Cyclone's EE forecasts, with 135 of 211 counterfactual games being removal/land (64%) and 76
  counter replays (36%).
* **Waste 1 -- selection beyond the forecast horizon.** `LookaheadOpponentCombatImpl` (DuelChannel.cpp 4033) calls
  `RemovalCounterfactual` (4054), forces every missing `ForecastAlt` (loop at 4066) and reads the counter replay (~4086)
  BEFORE it computes `k` (4096). `src` / `land` are read only under `if (k >= 1 && k <= src->size())`. For every
  notional turn past forecast turn 3, the chosen counterfactual is never read, yet it was played on first touch.
  Rollouts run to max_turns 15, so at round r a rollout crosses about 15 - r notional opponent turns and only 3 are
  inside the forecast. The removal that triggers these games is the expensive kind and happens late in a line:
  Ulamog, Emrakul's annihilator (a new removed SET every attack, so a new land-counterfactual game each time),
  Terastodon. So a large share of first touches are beyond the horizon. This is not measured; section 6 V1 measures it.
* **Waste 2 -- the least-burning scan.** With several starting permanents gone, the loop (4066-4073) plays
  `fa.Turns()` for EVERY missing one, to pick the strictly least-burning (board order on ties). Burn is
  `max(0, ...)`, so a 0 cannot be beaten. Every EE forecast has burn 0, so every alternative after the first missing
  one is played and never read.
* **Waste 3 -- the log forces sample 0's alternatives.** `[duel-dev]` (DuelRunner.cpp 7001, DuelSplit.inc 2962)
  sums `fa.Turns()` for every alternative of sample 0 ("the log forces a lazy one"). This defeats the lazy fix for
  sample 0 in every `log: true` batch. set7 forced 126 alternatives in Cyclone's 53 EE-forecast rounds and 54 in
  Stompy's 33. The upper bound, if no line would have read them, is 17-23% of EE-forecast CPU. Stompy's lines read
  almost none (`dalt` 2,114 in S7__Stompy__EE__01).

### M3. Nothing the budget can see

Counter replays are charged since P1. Removal and land counterfactual games (~35-50k units each in r1) are free to
the decision that opens them. So is the forecast itself, and its turns spend several decision budgets each (M1). The
decision's budget therefore bounds neither the dominant cost nor its growth with board size.

### M4. Serial forecasts make the tail

The K forecasts and every lazy counterfactual run one at a time, on the side's critical path. set7's heartbeat:
11/20 workers busy at 1.17 h, 3/20 at 2.17 h, then 1-3 games until 12.32 h. Every tail game is EE vs Cyclone / MBurn,
and 59-97% of their sides' CPU is forecast. This costs wall time, not CPU.

### M5. The vote's stage 2 (own search)

Stage 2 is still 52-71% of own-search units (2b), about 25% of all set7 CPU. This is unchanged from slow-cases M2.
The NC-K bound was on in set7, and its int12 fix (`637915d5e`, BetterOnWinTurns) is newer than set7.

### M6. Open lead: EE's own search in S7__EE__MBurn__01 (7,038 s, 6% of set7)

Same deal family and search shape as S7__EE__MBurn__00: 359 vs 337 NC-K searches, 1,386 vs 1,527 deepening passes.
But units are 6.9 M vs 3.4 M and CPU 7,038 s vs 303 s, so **1,017 vs 89 us/unit**. Not a box effect: Cyclone sides
running in the same hours cost a normal 27-36 us/unit. The board difference is TWO Enchantress's Presence from round 3
(__00 has one), with Grim Lavamancer opposite and life 12 -> 8. Hypothesis: per-node work inside the search that the
unit meter does not see, e.g. within-turn cast enumeration with double draw triggers. Settle it with a perf sample of
`--seed 10200032 --game-index 9731` (S7__EE__MBurn__01) with `MTG_DUEL_STOP_AFTER_ROUND=5` on 2 box-lane slots once
the CPU is free. This is not a forecast prune.

### M7. Responder windows (7.9%)

Merfolk 1,586 s in S7__EE__Merfolk__01, Cyclone 1,018-1,172 s (Remand exchanges). One `FovForecast` per scored leaf,
plays both sides forward, 14-20 s per leaf. Not analysed further here.

## 5. Prunes, ranked by expected saving

Estimated savings are in set7 CPU-s (of 116,762). Ranges reflect the unmeasured fractions; V1-V3 in section 6 settle
them. "Byte-identical" means duel digests unchanged.

| # | proposal | label | code | est. saving | validation |
|---|---|---|---|---|---|
| **S1** | Compute `k` first in the lookahead hook. When `k < 1` or `k > ` the forecast's requested length (new field `Forecast::horizon` = `turns` at `MakeForecast`; every source has at most that many turns), skip `RemovalCounterfactual`, the `ForecastAlt` scan and the counter-replay read. | **SOUND** (identity for results; a re-price only for P1's charge, see note) | DuelChannel.cpp 4033-4100; DuelRunner.cpp 4933 (`horizon`) | removal/land counterfactual pool ~24k s (64% of ~37k) x first-touch-beyond-horizon share (unmeasured; 20-60%) = **~5-14k s (4-12%)** | V1 counter; digests equal on the set7 EE/Cyclone deals (expected byte-identical); unit test that a line removing a permanent at notional turn 4 plays no alternative |
| **S2** | Stop the least-burning alternative scan at the first `src_burn == 0` (`if (src_burn == 0) break;` after the update at 4072). | **SOUND** (identity: burn >= 0 and the comparison is strict, so the first 0 is exactly what the full scan picks) | DuelChannel.cpp 4066-4073 | non-selected alternatives in multi-removal lines (Terastodon 3, Ulamog 2, Emrakul's annihilator, O-Ring + FoV): **~1-4k s** | digests equal; V1 counter for "alternatives played but never selected" |
| **S3** | `[duel-dev]`: print `alt#n:burn=b` only when `fa.Ready()`, else `alt#n:lazy`. | **SOUND** (log only; changes no game) | DuelRunner.cpp 6997-7003; DuelSplit.inc 2959-2964 | logged runs only: **~1.3k s (Stompy's, provably unread) to ~7.7k s upper bound**. Without it, S1/S2 cannot save anything on sample 0 in a review batch. | digests equal; review tools that parse `alt#` accept `:lazy` (`set7tools` do not depend on it) |
| **R1** | Extend P1: charge a removal-alternative game and a land/hand counterfactual game to the reading decision's budget at its own game units, once per decision and counterfactual (`DecisionEpoch` scope, as `hold::ChargeCtrReplay`). | **RE-PRICE** (inert at b0: no `DecisionBudget()` there) | DuelChannel.h `ForecastAlt::Lazy` / `ForecastRemovalAlt::Entry` keep the game's units (`PlayForecast` stats[2]); charge at DuelChannel.cpp 4054 / 4072; DuelHold.cpp 106 pattern | bounds the ~24k s pool at a finite budget: a 90k-unit decision pays for ~2 such games, then its later waves stop. **Plausibly most of the pool; it is a play change.** | held-out A/B on the decks that read counterfactuals (Cyclone/Stompy/Merfolk/MBurn vs EE, EE vs Cyclone, both seats); d8 b0 recovery on every slower game; accept smoke/regression GT |
| **R2** | Per-TURN pool for decisions inside a forecast game: the executor's entries and breakpoint re-solves in one forecast turn share a pool of c x the model budget (e.g. c = 3) instead of a fresh `DecisionBudget()` each. | **RE-PRICE** (inert at b0); bounds work within each turn, as the USER prefers ("a cut should bound work within each frame") | `PlayForecast` (DuelRunner.cpp ~4410, `play_turn`) sets a forecast-turn pool read by `DecisionBudget()` on the scratch thread; AIEngine.cpp 8456 / 9283 | r1: units above a per-turn cap are 29% of EE forecast units at 54k (37% at 36k); Cyclone 1% at 54k. On EE forecasts (~36k s): **~8-10k s at c = 3**, more on later-round boards | A/B of c on the EE pairings (forecast fidelity is the risk: a capped EE model under-develops); `MTG_FD_TRACE` on an r1 repro first, to confirm the big turns are re-solve counts and not one overrunning decision |
| P4 (slow-cases) | Stage-2 restricted searches at a fraction of the decision budget | RE-PRICE (inert at b0); USER owns the setting | AIEngine.cpp `[nc-k]` stage 2 (~5582) | stage 2 is ~25% of set7, so up to ~12% at 1/2 | as slow-cases section 8 (K = 16 b0 agreement + held-out A/B) |
| L1 | Fewer forecasts than worlds (e.g. 4 forecasts, world k reads forecast k mod 4) | **LOSSY** (a world's forecast no longer matches its own determinisation of Y's hidden zones); USER | DuelSplit.inc 1054 + `nck::InstallSample` | up to ~50% of main-forecast CPU (~10k s) | held-out A/B all 20 pairings (DPE in 1v1) + DPE/d8 b0 on slower games; USER agreement |
| L2 (slow-cases P3) | Restrict which forecast casts Remand may strike | LOSSY; USER (open Q2 there) | DuelHold.cpp reaction walk | part of the ~13k s counter-replay pool | as slow-cases |
| W1 | Run the K `MakeForecast` calls (and the first reads of independent counterfactuals) concurrently when batch workers are idle | WALL only (same work, same results: each game is a pure function on its own scratch thread with cleared caches) | DuelSplit.inc 1052-1063 | **no CPU saving**; the forecast phase of a tail game drops up to ~8x in wall time. set7: ~9 of 12.3 h were a 1-3 game tail. | digests equal with the parallel path on; the batch heartbeat for utilisation |

Notes:

* **S1 and P1.** A counter chain is created, and so first charged, by the reaction walk at a turn inside the forecast
  (`walk.Events` runs only when `ft != nullptr`). Reading it again beyond the horizon is a memo hit that P1 already
  charges only once per decision. So S1 should leave every digest unchanged; a mismatch would point to a chain carried
  across decisions in a cached state and is worth a look. For removal and land counterfactuals S1 is a pure identity:
  lazy games are pure functions, never charged, and only `dev_alt_used` / `dev_land_alt_used` (instrumentation)
  change.
* **Ordering.** S1-S3 are free: no USER question, default ON. They need only the identity check. Land them before
  R1/R2, so the A/Bs of R1/R2 measure the re-price, not the waste. The deploy-counterfactual design
  (`docs/design/duel-forecast-deploy-counterfactual.md`) adds another counterfactual family; S1 and R1 are the guards
  it will need.
* **Not proposed:** a unit ceiling on forecast games (generic truncation; the USER rejected that shape); cross-sample
  or cross-round memoisation of forecasts (the inputs are never identical); a "skip the re-solve when the drawn card is
  irrelevant" rule (not sound: the drawn card changes later turns' rollouts, so it would be lossy for little gain over
  R2).

## 6. Validation and instrumentation (all cheap; run when the CPU is free)

* **V1 (instrumentation, no play change):** counters per side on a new `[duel-cf]` line: counterfactual games played
  by family (alt / land / counter), how many were FIRST touched at `k > horizon`, how many alternatives were played but
  not selected, and each family's units and CPU. Run on the five set7 games with the most `dev` (EE/Cyclone both seats,
  S7__EE__Stompy__01) with `MTG_DUEL_STOP_AFTER_ROUND` as in slow-cases' `run1.sh`. This turns the S1/S2 ranges into
  numbers.
* **V2:** S1+S2+S3 on vs off on the same deals. Every duel digest must be equal; compare `dev` CPU.
* **V3:** `MTG_FD_TRACE=1` plus `MTG_DUEL_FC_TRACE=1` on CEN__EE__Cyclone__00 r1-r3. It tells whether EE's 54k+ forecast
  turns are many decision entries (re-solves; R2 is the right shape) or one decision overrunning (then look at the
  overrun ceilings instead).
* **O1 (instrumentation):** add `cpu_ms=` to `[duel-dev]` (this round's forecast CPU, counterfactuals read during the
  turn included, booked at turn end) and to `[duel-turn]` (own-search CPU of the turn). Per-turn attribution then no
  longer needs heartbeat wall time.

## 7. Questions for the USER (defaults taken; nothing waits on them)

None is blocking: S1-S3 are sound and default ON, R1/R2 are re-prices that go through a play-change A/B, and the
lossy items are only proposed. The one USER call to collect after the measurements is **L1 (fewer forecasts than NC-K
worlds)**, once its A/B exists. P4 and L2 remain open as in slow-cases.md.

## 8. Remaining (not done in this pass)

* V1-V3 and O1 need CPU. M6 (the EE__MBurn__01 per-unit outlier) needs a perf sample.
* The responder-window cost (M7) is not analysed.
* None of S1-S3 / R1 / R2 is implemented. They are small: S1/S2 are ~10 lines in DuelChannel.cpp plus a
  `Forecast::horizon` field, and S3 is 2 lines in two files.
