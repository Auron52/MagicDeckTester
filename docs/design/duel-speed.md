# Duel speed: a budget-faithful duel decision (checkpoint, 2026-12-31)

USER (2026-12-31, verbatim): *"One thing that we absolutely need to deal with is those super slow games. The duel running
needs to be fast enough for a Human to play against at minimum. That means it cannot take several hours to play 1 game."*
and *"So this means we are lacking necessary prunes."*
USER (2026-12-30): K stays >= 8 (*"hence the 8 world minimum"*); cost comes from a mix of heuristic prunes, *"and likely an
occasional prune that cuts some options, but also reigns in weird behaviour. We don't want to rely on that too much"*.

Branch `wip/duel-speed` (base `wip/ctl-int13i` 240fc0995b). Scratch: `build/scratch/duel-speed/`.

## Status

* Built and unit-tested (doctest `duel-speed*`, 3 cases): the levers below, all DEFAULT OFF, env-only (no heurarm slot
  yet: a pooled per-job A/B needs slots added at integration; they were left out so the change touches no widely included
  header and rebuilds 5 TUs instead of ~700).
* Panel running (see "Panel"): `panelA` = ctl arms, `panelB` = bundle arms, both with `MTG_DUEL_DCOST=1`.

## The levers (src/duel/DuelSpeed.h)

| lever | class | what |
|---|---|---|
| `MTG_FCAST_AFFORD` | (b) re-price | every lazy counterfactual game a lookahead line reads inside the horizon (set games: land / mana / hand / addition; ForecastAlt removal games) is played only if the decision's remaining budget covers its estimate (the forecast's own game units, x `MTG_FCAST_CPU_PRICE` when on), and the decision that PLAYS it pays its units (pay on play; a played game reads free). Refused: additions dropped, else no set game, else the alternative skipped. Supersedes R1's once-per-decision charge while on. Generalises `MTG_DUEL_FC_ADD_CF_AFFORD`. |
| `MTG_FCAST_CPU_PRICE` | (b) | exists (s9slow-cyc): x16 on the forecast-game price |
| `MTG_DUEL_BLOCK_PRICE` (+`_UNITS`, default 4) | (b) | P1: each scored block declaration in `SearchBlocks` charges 4 units (107 us / the 25 us reference unit), +1 per 64 staged, via `TurnSolver::ChargeDecisionUnits` |
| `MTG_NCK_COMPLETENESS_PRICE` | (b) | P2: exists |
| `MTG_NCK_RESCORE_BASE_CEIL` | (b) | P6: the deciding-cell re-score's overrun ceiling is 25 x the BASE decision budget, not 25 x its 4x budget (`duelspeed::OverrunBaseScope`) |
| `MTG_DUEL_DCOST=1` | log only | one `[duel-dcost]` line per real NC-K main-phase decision: budget, units, own-thread CPU, forecast-game CPU by kind (main / alt / set / add / ctr, booked to the reading thread), block calls / declarations / ms, vote extra / rounds / cells / re-scores, afford refusals and paid units. `build/scratch/duel-speed/dcost.py` tabulates it. |

Every one is inert at an unlimited budget: `TurnSolver::DecisionBudget()` is null there, the admission admits, the charges
return 0, and the re-score never runs.

## The human-play path

`tools/play/server.js` -> `mtg <human deck> --claude-play --duel-opponent <deck> --depth 0` (main.cpp RunClaudeDuel).
The AI side plays at its deck's `value_play` (none of the five small-set decks has one, so the built-in **d5 / 20 ms =
18,000 units per decision**), K = 8 (`MTG_DUEL_NC_K`), the duel manifest's defaults (race, respond, develop 3 turns,
develop_alt, NC), **no turn budget** (the batch's `a/b_turn_budget_ms: 100` is not applied). Single-threaded: the K world
searches and the vote run in sequence on the side's thread, and every forecast game runs on a scratch thread the reader
joins at once. So the human waits the AI decision's full CPU.

## First measurements (2026-12-31 ~02:00 UTC)

* set10 (int13h, per half-turn): Enchanted Evening pays the addition counterfactuals -- P__EE__Stompy__01 round 4 EE:
  7,946 s CPU of which 7,801 s forecast games (86 s with MTG_DUEL_FC_ADD_CF=0); P__Cyclone__EE__00 round 2 EE: 3,479 s,
  3,308 s forecasts. Merfolk's own search vs Stompy: 664 us per unit (block scoring); EE 250 us, Cyclone 81 us; the
  reference unit is 25 us.
* Trace of Cyclone vs EE round 1 (int13i): 106 addition games in EE's first turn, ~169k game units each.
* Bundle (AFFORD + CPU_PRICE + BLOCK_PRICE + COMPLETENESS_PRICE + RESCORE_BASE_CEIL) at the human route's settings
  (d5 b20, no turn budget), EE vs Stompy seed 01 to round 4: 619 s CPU for the 8 half-turns, worst decision 180 s
  (Stompy's: own search 135 s on 808k units, 8 EE main forecasts 46 s); main forecasts are half the CPU.
* The per-search admission does not bound a decision: each of the vote's ~100 searches gets a fresh budget and admits
  about one game (bundle EE T3 at turn budget 100: 99 addition games, 100 s) -> MTG_FCAST_POOL (one allowance per
  decision, K x budget).

## Next steps

Panel arms running (build/scratch/duel-speed/handoff.md): ctl (panelA), bundle (panelB), bundle + pool (panelC). Then:
identity check of the levers-off binary vs int13i; a perf profile of one Stompy-vs-EE decision (own search at ~167 us
per unit is not block scoring); EE main forecasts (~10 s per game, 8 per opponent decision) need either fewer / cheaper
forecasts (USER-owned settings) or the K worlds and their forecasts run in parallel for the human route (an identity
change, wall / K).

## duel-speed2 (2026-12-31, branch `wip/duel-speed2`)

USER rulings of 2026-12-31 that set the target (verbatim): *"We can have some budget, but I don't think we should do 20 ms
for 1v1. That sounds like we will make it really stupid since 1v1 play is very complex. The main thing is to avoid it being
notably slower than a human. I do think that realistically we need some good prunes."* and *"Also, I don't know about CPU
seconds. Is that fully deterministic?"* / *"It does need to maintain determinism."*

So the target is the WALL time of an AI decision on the human route, using every core (parallel K worlds:
`wip/duel-parworlds`), at the shipped duel settings (turn budget 100 ms). It is not a smaller budget. The rows labelled
"human (20 ms, no turn budget)" below are a data point only, not the shipped human route.

### Determinism audit (every lever in the bundle)

Every cut reads deterministic counts only; no lever reads a clock. CPU and wall reads (`[duel-dcost]`, `BookLazyCpu`,
`dev_ms`) are log only.

| lever | cuts on |
|---|---|
| `MTG_FCAST_AFFORD` | budget units left vs the forecast game's own units (`base_units`) x a constant |
| `MTG_FCAST_CPU_PRICE` | a constant multiplier (16) on game units; the name records how the constant was measured, it reads no CPU |
| `MTG_FCAST_POOL` | K x budget units, debited by game units x the constant |
| `MTG_DUEL_BLOCK_PRICE` | 4 units per scored declaration + 1 per 64 staged |
| `MTG_NCK_COMPLETENESS_PRICE` | units (`extra`, `cell_units / n_cells`) |
| `MTG_NCK_RESCORE_BASE_CEIL` | units (the overrun ceiling's base) |
| `MTG_NCK_VOTE_POOL` (+`_FIXED`) | `workctr::t_priced` = integer price x count, through `duelspeed::PricedNow()` |
| `MTG_DUEL_COMBAT_PRICED` | adds integer price x count to `workctr::t_priced` |

Caveat for the parallel route: `MTG_FCAST_AFFORD` reads a lazy game free once some line has played it ("pay on play"). With
the K worlds on different threads, whichever world reaches a shared game first pays for it, which depends on thread order.
The parallel route needs per-world played-sets, or the K worlds' games played up front, before AFFORD/POOL can run there.
`MTG_FCAST_POOL`'s `t_fc_pool` is thread_local per deciding thread, so each world thread needs its own fixed share, the
same issue as the vote pool below.

### Defect found: `workctr::t_priced` resets at every world switch

`DuelRunner.cpp` `InstallNcKSample` calls `TurnSolver::ClearPerGameCaches()` each time the vote switches world, and that calls
`workctr::BeginGame()`, which zeroes `t_priced` on the deciding thread mid-decision. The first panel D run printed
`priced_ms=0` and a negative `vote_priced_ms`. Fix (af17245d27): `duelspeed::PricedNow()` = `t_priced` + a per-thread carry
banked by `ClearPerGameCaches` right before the reset. Only the vote pool and `[duel-dcost]` read it, so no play moves. Each
search's own priced ceiling was not affected: no world switch happens inside a search.

### Conflict: the vote pool's fair share is sequential

`MTG_NCK_VOTE_POOL`'s default share is "what is left / searches left", so it reads the pool after each earlier search of the
same phase. That fixes a sequential order, so it cannot run on the parallel-worlds route.
`MTG_NCK_VOTE_POOL_FIXED=1` (af17245d27, DEFAULT OFF) is the parallel-compatible mode. It sets one cap per phase, at the
phase's start, from the pool left at that barrier and the phase's planned search count:
- stage 1: 2K-1
- stage 2: the unscored cells
- each completeness round: 2K, then its own cells
- fidelity, re-score and death rank: their cell counts

It also admits a phase's optional searches up front (`Admissible`). The barriers are real data dependencies, so the pool
left at each one is the order-independent sum of the completed phases' work. Under a parallel route `VotePool::spent` must be
summed at the barrier (or made atomic). On the sequential route both modes are deterministic.

### Root cause: the priced currency misses ~80-90% of duel CPU

Panel D2F (bundle + `MTG_FCAST_POOL` + `MTG_NCK_VOTE_POOL_FIXED`) logged the priced work beside the CPU:

| decision | vote CPU | vote priced |
|---|---|---|
| EE vs Stompy T1, batch | 90 s | 9 s |
| EE vs Stompy T1, 20 ms data point | 34 s | 4 s |
| Cyclone vs EE T1, batch | 387 s | 74 s |

The pool booked 9 s of its 72 s allowance in EE T1, so it never bound there.

A perf profile (`perf record --call-graph dwarf`, Release binary, int13i, control settings, D__Stompy__Merfolk__00 to
round 2; 2,049 s CPU, 92% on the deciding thread) shows where the CPU goes:

| function | inclusive CPU |
|---|---|
| `duel::LookaheadOpponentCombat`, the lookahead's notional opponent turn at each turn crossing | 61% |
| `duel::SearchBlocks` | 39% |
| `ctrlblock::IncomingDamage` | 31% |
| `ComputeLordBonus` (its clones together: ~42% inclusive, ~25% self) | 27% |
| `CombatPowerOf` | 18% |
| `LethalToughness` | 14% |
| `CreatureHasDoubleStrike` (self) | 5% |

Static P/T and keywords are recomputed for every creature, at every query, for every staged declaration. None of this is a
`workctr` kind.

Lever (DEFAULT OFF): `MTG_DUEL_COMBAT_PRICED` bills each lookahead opponent combat, staged declaration and scored declaration
into `workctr::t_priced` at `MTG_DUEL_COMBAT_PRICE_{LA,STAGED,DECL}_NS`. It is a re-price, inert at an unlimited budget. The
counts are always logged (`cw_la/cw_staged/cw_decl` in `[duel-dcost]`), and `build/scratch/duel-speed2/fit_cw.py` refits the
prices from them.

The bigger win is an identity-class speedup that no setting has to approve: memoize each creature's static P/T and keywords
once per board inside the block search (the board is const across the staged declarations). It is byte-identical, and the
profile puts 30-45% of the CPU of lord-heavy boards there.

### Combat prices refit (2026-12-31, panels E1 / E2 / R)

`MTG_DUEL_COMBAT_PRICED` adds deterministic count x price to `workctr::t_priced`. The prices were fitted by NNLS of the deciding
thread's CPU minus the goldfish priced work, on the `cw_*` counts in `[duel-dcost]`. Scripts: `build/scratch/duel-speed4/fit2.py`
(per-deck R^2 and own/pred ratios) and `joint.py`.

* E1+E2 alone: 61 decisions, la 418k / staged 3.2k / decl 0.8k ns. R^2 0.96, own/pred 1.04 (the old first guesses
  200k / 20k / 20k gave own/pred 1.49).
* That fit soaks up the box load. Panel R ran on a quieter box, and the E1+E2 prices over-predicted its CPU (own/pred
  0.80). A joint fit with a load factor for the E panels puts that factor at **1.40**. This matches the same-digest check:
  E1's EE__Stompy__01 game is digest-identical to panel C's, at 1.40x the CPU. With E's CPU divided by 1.40, the prices
  in the goldfish currency's terms are **la 245k / staged 3.1k / decl 9.8k ns**. These are now the code defaults; the
  lever is still DEFAULT OFF.

At those prices (81 decisions):

| deciding deck | n | own/pred (aggregate) | median | R^2 (log) |
|---|---|---|---|---|
| all | 81 | 1.06 | 1.06 | 0.94 |
| Cyclone | 10 | 1.00 | 0.99 | 0.96 |
| Enchanted Evening | 37 | 1.02 | 0.99 | 0.94 |
| Stompy | 27 | 1.18 | 1.14 | 0.93 |
| Merfolk | 5 | 1.25 | 1.18 | (n too small) |
| Midrange Burn | 2 | 1.49 | 1.51 | (n too small) |

Goldfish priced work alone explains 1/2.2 (EE) to 1/9 (Merfolk) of the CPU, so the combat term is what makes the
currency track. What remains:

* **Lord boards are under-priced** (Merfolk 1.25, Stompy 1.18). Each event costs more with more lords and anthems, and
  no count sees that. The static-stat memo (wip/duel-memo) removes most of that per-event cost. Refit after it lands.
* **Heavily cut votes.** The residual correlates with `vote_cut` (r = 0.43, ~0.8 s per cut search). The worst case is
  EE's T2 decision against Cyclone: 35 of 41 searches cut, own/pred 1.78. The unpriced CPU there is spent around the cut
  searches, not inside their priced work. Pricing cannot bound it. Not root-caused yet.

### Panel R: bundle + FCAST_POOL + VOTE_POOL_FIXED + COMBAT_PRICED at la 420k / staged 3.2k / decl 0.8k

R ran at the E-only fit, before the load correction. At quiet-box CPU those prices are ~1.4x the correct ones, so R binds
somewhat harder than the new defaults will. Batch settings (turn budget 100 ms, d5/d6, K=8), CPU s:

| repro | ctl | bundle | +FCAST_POOL | E1 (combat 200k) | **R** | R digest vs ctl |
|---|---|---|---|---|---|---|
| EE__Stompy__01 r4: game / worst dec / p50 | 13107 / 8622 / 950 | 726 / 167 / 109 | 453 / 108 / 68 | 632 / 143 / 116 | **450 / 96 / 69** | moved |
| Cyclone__EE__00 r2 | 6437 / 2904 / 730 | 1826 / 987 / 185 | 1451 / 738 / 234 | 1419 / 550 / 252 | **880 / 348 / 153** | moved |
| Stompy__Merfolk__00 r2 | 2156 / 1902 / 161 | 193 / 83 / 56 | 167 / 63 / 54 | 377 / 83 / 55 | **136 / 57 / 35** | moved |
| MBurn__Stompy__02 r1 | 870 / 850 / 12 | 163 / 156 / 7 | - | - | **34 / 26 / 26** | moved |
| EE__MBurn__02 r1 | 1082 / 1028 / 1028 | 111 / 80 / 80 | - | - | **133 / 85 / 85** | moved |

The arms ran under different box loads (E ~1.4x R; D2F ~1.75x C). Compare within a row with care.
"worst dec" = one `[duel-dcost]` decision's own + forecast CPU. Full table: `build/scratch/duel-speed4/four_arm_ER.txt`.

Human-route data point (20 ms, no turn budget), control: **Cyclone__EE__00 hctl took 17,610 s CPU over 2 rounds, worst
decision 12,541 s (3.5 h)**. The bundle cut that to 1,223 / 498 s, and E2 to 985 / 301 s.

Does the vote pool bind? Yes, per search: in fixed mode every phase's searches are capped. Examples: Cyclone T1 B 13/39 cut,
Cyclone T2 B 12/60, EE vs MBurn T1 10/41, Stompy vs Merfolk T1 10/23. No decision spent its whole pool (most 62 of 72 s
priced). **But the pool does not cover world 0.** The pool shares worlds 1..K-1 and stage 2. World 0's search is bounded only
by its own priced ceiling (`MTG_DECISION_PRICED_X` = 100 budgets = 225 s priced at a 90,000-unit budget), and it overshoots
that ceiling. In R's worst decision (Cyclone T1, 348 s), world 0 took ~279 s CPU (~427 s priced) and the whole vote 46 s.

### Where a decision's CPU goes at batch settings (panel R, 20 decisions, 1,634 s)

`build/scratch/duel-speed4/breakdown.py`. Own search and vote extra are split by units (extra / units), an approximation.

| share | CPU | % |
|---|---|---|
| (a) main forecasts: K=8 up-front games of the other side ("develop 3 turns"), unpriced (0 units), outside every pool | 625 s | 38% |
| (b) own search: the K world searches (world 0 dominates the worst cases) | 779 s | 48% |
| (c) vote extra: stage-2 cells, rounds, re-scores, death rank | 180 s | 11% |
| counterfactual forecasts (add / set / ctr), under FCAST_AFFORD/POOL | 50 s | 3% |
| (d) windows: the responder's exchange during the half-turn | 0 s in R | 0% |

Per decision: worst 415 s (Cyclone round 1 A: 392 s own, of which ~279 s is world 0), p90 210 s, p50 57 s.

Windows are lumpy, not small. In E1 the same Stompy vs Merfolk repro took another line and opened ONE end-step window for
Merfolk: menu of 1 + pass, 16 leaves, **182 s**. Each leaf is a forecast game (`FovForecast`: fov_turns plies of searched
play at the model budget), ~11 s per leaf. Panel A's human ctl Cyclone game had one of 121 s. Window CPU is outside the
decision pools. It is bounded only per leaf search, by the priced ceiling X.

### What is left for the USER to decide (data in; nothing changed)

1. **Main forecasts**: 38% of decision CPU, the biggest single share, and no lever touches them. Settings: K=8 per opponent
   decision, "develop 3 turns", their budget. One EE forecast of Cyclone costs ~12-24 s. The parallel route divides their
   wall by the cores; fewer or shorter forecasts cut CPU.
2. **World 0 under the pool** (a re-price; proposed, not built): give world 0 the same fixed share as worlds 1..K-1. The
   parallel route needs per-world fixed allotments anyway. Alternatively, a duel-specific `MTG_DECISION_PRICED_X` below 100.
   The goldfish A/B that set X=100 (USER 2026-11-03) says nothing about duel decisions.
3. **The vote pool size**: `MTG_NCK_VOTE_POOL_MULT`, default 4K = 32 budgets = 72 s priced per decision at batch settings.
4. **Window leaves**: 16 forecast-game leaves for a menu of one option. A per-window pool, or fewer leaves for a one-option
   menu, are prune / pricing candidates.
5. Adopting `COMBAT_PRICED` / `VOTE_POOL(_FIXED)` / `FCAST_POOL` / the bundle. Each moves play and needs a held-out
   quality A/B.

The bound this machinery gives per decision, single-threaded: about (X + 4K) budgets of own priced work (~300 s at batch
settings), plus main forecasts and windows. Being "not notably slower than a human" needs that brought to seconds of wall.
That means the parallel K worlds (/K wall), plus a smaller X or pool for the duel, plus cheaper main forecasts.

## duel-speed5/6 (2026-12-31, branch `wip/duel-speed2`, commits f53ca64f58 + cafb9982b6)

New levers, all DEFAULT OFF, all inert at an unlimited budget (never armed there), all deterministic (fixed-mode shares,
priced counter only, no clock read affects play):

- `MTG_NCK_VOTE_POOL_W0`: world 0's search draws from the vote's pool as one more search of the first phase (2K searches).
- `MTG_DUEL_WINDOW_POOL` (+ `_MULT`, default 32 window budgets): one priced pool per response window. Each leaf (forecast game)
  gets a fixed share. A leaf past its share still searches every decision, at a floor of one decision budget.
- `MTG_DUEL_OUTCOME_POOL` (+ `_MULT`, 0 = 4K): one fixed-mode pool per call of the K-sample resolution choosers
  (`BlindChooseOutcome` with MTG_DUEL_OUTCOME_K, `BlindChooseDrawSpell` with MTG_DUEL_CHOOSER_K), shared by their n x K
  `BlindValueFrom` searches. Every option is still valued on every sample.
- `MTG_DUEL_PRTRACE` (diagnostic): `[duel-pr]` per armed priced-ceiling root, `[duel-prv]` per vote search.
- `[budget-bind] side=.. turn=.. what=.. job=.. cap_ms=.. spent_ms=..` (log only; same shape as the budget-bind branch):
  printed whenever a search is cut at its share. what = `vote_search` | `vote_w0` | `outcome_k` | `drawspell_k` | `window_leaf`.

### Root cause, task 1: world 0 does NOT overshoot its ceiling; the decision is 1 + 7 + 16 roots

PRTRACE on panel R's worst decision (Cyclone__EE__00, side A, T1 pre=1, 460.7 s priced, 377 s own CPU; `diag_cyc`, R's env):

| part | roots | priced | CPU |
|---|---|---|---|
| world 0 (`FullSearchLineHybrid`, fs root) | 1 | 225.0 s = exactly its ceiling (100 x 90,000 units x 25 us) | 139 s |
| the vote (the proposal was the only candidate: `cands=1`) | 7, all cut at 4.8 s | 33.7 s | 48 s |
| **after the vote: 16 more fs decision roots, each with a FRESH 225 s ceiling** | 16 | ~200 s | ~207 s |

The 16 roots = a 2-option resolution choice x K = 8 samples. While the committed line executes, a scry / look / draw-spell
resolution calls the K-sample chooser (AIEngine.cpp `BlindChooseOutcome` / `BlindChooseDrawSpell`). It values each option on
each sample with `BlindValueFrom`, a full executor search under a fresh `DecisionBudget()`. Each such search runs at
`g_cs_solver_nest == 0`, so it is an outermost decision root (TurnSolver.cpp `fs_decision_root`) and arms its own full priced
ceiling. No pool covers it. Hypotheses (a) a nested root re-arming and (c) a t_priced reset inside world 0 are both refuted:
nested=0 and reset_banked=0 on every root of both diag jobs. The `[duel]` digests of both diag jobs equal panel R's.
Fix: `MTG_DUEL_OUTCOME_POOL` (above).

### Root cause, task 3: no switch cost; the excess CPU is inside the tripped pass

- World switches: the decision's vote_cpu minus the sum of its `[duel-prv]` search CPU is <= 0.2 s for every decision
  (e.g. 48.0 vs 47.8 s, 51.5 vs 51.4 s, 67.5 vs 67.4 s). So `InstallNcKSample`'s `ClearPerGameCaches` costs almost nothing.
  The world-switch hypothesis is refuted.
- Inside the searches: in the P17 ledger, the ABORTED last pass (the one the trip cut) has CPU / priced 1.04 (Cyclone) and
  1.43 (EE vs MBurn). Completed last passes run 0.62-0.68. So the work a cut search does right before and while it unwinds
  is priced at roughly half the rate of completed passes. Deck pricing adds to this: Cyclone's plain ladder passes (P) run
  1.3-1.4 everywhere. This is a calibration gap concentrated in tripped passes, not a blind spot at one site. Nothing was
  fixed for it (a charge change would move play everywhere the ceiling binds).
- Trip latency (new finding): 1 of 120 vote searches in `diag_cyc` (EE, T1, a single hybrid pass H1) spent 16.2 s priced
  against a 4.8 s cap before the trip unwound it. That is 11.4 of the job's 13.6 s total over-cap. EE vs MBurn's total
  over-cap was 3.9 s. The pass's `Overrun()` polls are coarser than its leaves there. Not chased further.

### Identity

- Levers off, `mtg.c0cb4f` vs the new binary, MBurn__Stompy__02 r1, only MTG_DUEL_DCOST=1: a=cf225676ca2db28e
  b=5308b6670fe5f801 on both. **Identical.**
- The diag binary (f53ca64f58) with panel R's env: Cyclone__EE__00 c179bb14a0e83e35 / ec79077c60b2630c and EE__MBurn__02
  70fc482b1f593aad / f6b3692a07688daf, both equal to panel R's.

### Panel S (5 panel R repros, batch settings, refit default prices, 1 thread per arm, both arms side by side)

S0 = panel R's bundle (FCAST_AFFORD, FCAST_CPU_PRICE, BLOCK_PRICE, COMPLETENESS_PRICE, RESCORE_BASE_CEIL, FCAST_POOL,
VOTE_POOL, VOTE_POOL_FIXED, COMBAT_PRICED) at the refit default prices. S = S0 + VOTE_POOL_W0 + WINDOW_POOL + OUTCOME_POOL.
CPU s, game / worst decision / p50 decision (decision = one `[duel-dcost]` line, own + forecasts).
`build/scratch/duel-speed6/table.py`:

| repro | R (old prices) | S0 | **S** | S digest vs S0 |
|---|---|---|---|---|
| Cyclone__EE__00 r2 | 881 / 348 / 128 | 835 / 326 / 132 | **778 / 232 / 159** | moved |
| EE__MBurn__02 r1 | 134 / 85 / 67 | 80 / 56 / 40 | **88 / 55 / 44** | same |
| EE__Stompy__01 r4 | 450 / 96 / 62 | 519 / 113 / 66 | **504 / 107 / 67** | same |
| MBurn__Stompy__02 r1 | 35 / 26 / 17 | 22 / 17 / 11 | **22 / 17 / 11** | same |
| Stompy__Merfolk__00 r2 | 137 / 57 / 33 | 196 / 44 / 27 | **174 / 44 / 28** | same |
| total game CPU | 1,637 | 1,652 | **1,566** | |

- The targeted decision: Cyclone side A round 1 went from **324 s** (S0: own 308 s, priced 420 s) to **96 s** (S: own 80 s).
  Play moved in Cyclone only. The other four repros kept their S0 digests.
- S's worst decision is now another one: Cyclone side B round 2, **232 s = own 49 s + main forecasts 183 s**. The main
  forecasts (K = 8 up-front forecast games of the other side) are outside every pool. They are now the biggest single cost,
  and the USER has ruled out cutting their number or length.
- Windows: Stompy__Merfolk round 2 went from 83.6 s (S0) to 61.5 s (S). The pool was 72 s priced, 69 s spent, 10 of 16
  leaves cut, and play was unchanged. Cyclone's window in S (on its moved line) took 60.9 s: 77.6 of 72 s priced spent, 14 of
  16 leaves cut. A cut leaf overshoots its 4.5 s share (up to 7.5 s) because of the one-budget-per-decision floor.

How often the pools bind at their default sizes (USER 2026-12-31: a budget should be "relatively permissive"):

| pool | binds in S |
|---|---|
| vote (4K = 32 budgets = 72 s priced) | 15 of 21 decisions cut at least one search; 122 of 794 searches cut |
| world 0 under the vote pool | 7 of 21 decisions (cap 4.5 s, one share of 2K) |
| outcome / draw-spell chooser (4K) | 11 searches cut, in Cyclone only (drawspell_k; outcome_k never bound) |
| window (32 window budgets) | 2 of 2 windows; 24 of 32 leaves cut |

At these sizes the pools are NOT a permissive backstop. They bind on most decisions. Under W0, world 0 gets the same 4.5 s
share as any world, against 225 s from its own ceiling. A permissive setting would be a much larger MULT, or W0 as a larger
first-phase share. Sizing is the USER's call. The `[budget-bind]` lines give the cut cases as prune candidates.

### What the data says for the speed target (USER 2026-12-31: median ~5 s, 10 s OK, never over a minute)

Single-threaded at batch settings, S's p50 decision is 11-159 s and its worst 232 s. The remaining big costs, in order:
(1) the main forecasts, up to 183 s per decision, unpriced and outside every pool: parallelise them (K independent games,
/8 wall) or prune inside them; (2) the K world searches: parallel worlds (fixed-mode shares already make this
order-independent); (3) windows at ~60 s: prunes on the leaf set (16 leaves for a one-option menu); (4) the chooser's n x K
searches: pooled now, and a prune candidate (2 options x 8 samples, for a scry).

## duel-speed7 (2026-12-31, branch `wip/duel-speed7`; full record `logs/duel/duel-speed7.md`)

Inference only (no panel). Built: two SOUND, DEFAULT ON changes to the K-sample choosers -- `MTG_DUEL_CHOOSER_STOP`
(PickOverSamples skips the last candidate's samples once it has won robustly; pick unchanged) and
`MTG_DUEL_OUTCOME_DUP_FOLD` (BlindChooseOutcome copies the row of an option whose post-apply state is identical) -- and
three DEFAULT OFF levers: `MTG_DUEL_CHOOSER_BUCKETS` (Ponder keep-vs-shuffle played on the deck's discard-bucket verdict,
`PonderHintVerdict`, without the 2 x K searches; lossy), `MTG_DUEL_WINDOW_SACDRAW_SURPLUS` (a Horizon land's end-step draw
offered only when the land is surplus; lossy; removes speed6's Merfolk one-option window), `MTG_NCK_VOTE_POOL_W0_SHARES`
(world 0's weight in the vote pool's first phase; re-price). `[budget-bind]` now also prints the vote pool's declined
rounds / re-score cells.

Findings: the chooser and window costs are NOT wasted branching -- the generators already name-fold, samples never
coincide, and a sound bound saves ~2-3% (10 of 24 traced chooser calls are total ties). They are real indecision, so the
lever is a prune. Permissive pool sizes derived from the speed5/6 traces by a right-censored log-normal fit (binding on ~5%
of searches): vote MULT 96 (12K; 84 on panel S, 224 on the worst decks), W0 W = 6 shares, outcome MULT 288, window MULT
256. Binding on only 5% of DECISIONS would need vote MULT ~670 -- beyond what the per-search priced ceiling allows -- so
the pools can only be a backstop; the speed has to come from prunes.
