# Slow 1v1 games in the small set: root causes and prune proposals (2026-12-28)

USER request (2026-12-28, verbatim): *"I would also like to root-cause any very slow cases for 1v1 and look for heuristic
prunes as needed. The idea would be to start within the small 5-deck set and address any quality issues and any slow
cases. Your goal would be to detemine the cause and ideally suggest prunes we could make. Some of the time I will suggest
the prune."*

Small set: Enchanted Evening (EE), Stompy Surprise (Stompy), Merfolk, Unpredictable Cyclone (Cyclone), Midrange Burn
(MBurn). Job shape everywhere: turn budget 100 ms (90k units), forecast/model budget 20 ms (18k units), K = 8, nc on,
develop/develop_alt/race/respond on, max_turns 15.

Branch: `wip/duel-slowfix` (off `origin/wip/ctl-int11` 8ec5b278d). Tools and raw data:
`build/scratch/duel/slowcases/` (tools/*.py, r1/ = the forecast-trace repro, perf1/ = its perf sample, perfbigq/ = a
perf sample of the running dr_ab1 batch).

## 0. Summary

1. **The ~4x of the dr_ab1 death-rank A/B is the already-fixed Cyclone defect plus sample mix, not contention and not
   the death-rank arm.** Its binary (wip/duel-deathrank 878de135e) does NOT contain f2e19ae78 ("RevealLogPause nulls
   the blind draw-spell chooser", integrator #7's root cause of the Cyclone slowdown); ctlint5 (set6) and int11 do.
   Same-pairing medians: every Cyclone pairing 4.4-8x set6, every non-Cyclone pairing 0.8-1.5x. 89 of the 166 finished
   games are Cyclone games. DR0 vs DR1 on the same deal: within ~5-10% (many byte-identical). Cyclone's own search is
   75% of that batch's CPU (fresh units up to 210 M per game against ~15 M on the fixed engine).
2. **On the current engine the slow games are all Cyclone paying for forecasts of Enchanted Evening.** The five slowest
   games of set6 + int10 are Cyclone-vs-EE (both seats); in each the Cyclone side's forecasts of EE are 62-75% of its
   CPU. EE forecasts paid by Cyclone are **24% of all set6 CPU from 4 of 40 games** (median 43 s per forecast; EE
   forecasts paid by Stompy/Merfolk/MBurn: 5-9 s; every other deck's forecasts: 0.1-2 s).
3. **Mechanism:** Cyclone holds Remand, so W3-HOLD's reaction walk strikes EE's forecast casts, and every distinct strike
   chain replays the WHOLE 3-turn EE forecast game (H5 counter counterfactuals, `CounterAltsFor`). In the repro's round
   1 the 8 main forecasts cost 119 s and 23 counter replays 238 s (**67% of the forecast CPU**), and **29-31% of every
   replay is turns identical to the main forecast** (replayed only to reach the strike). A replay costs ~50k units; the
   reaction crossing that triggers it is priced at 2 units (`MTG_DUEL_HOLD_REACT_UNITS`).
4. **Second cost centre: the K = 8 vote's cross-evaluation.** Stage 2 scores every candidate on every sample at a full
   decision budget; its units are **55-67% of all real-turn search units** (set6 0.64, census 0.67, int10 0.55).
5. **Implemented (sound, default ON, `MTG_NCK_BOUND`):** a bound that stops scoring a candidate once even its best case
   cannot win the vote. Simulated on the K-census trace: 8.1% of stage-2 units with the idle pass exempt (16.4% if the
   pass were bounded too; see the question in section 8). Commit on wip/duel-slowfix, unit-tested, syntax-checked, not
   built.
6. Ranked prune proposals in section 6. **P1 (IMPLEMENTED, `MTG_DUEL_CTR_REPLAY_CHARGE`, default ON):** a counter replay
   is charged to the reading decision's budget at its own game units (a re-price, inert at b0). **P2 (IMPLEMENTED,
   `MTG_DUEL_CTR_RESUME`, default OFF until its identity test and A/B):** a replay resumes from the forecast game's
   turn-start snapshot instead of replaying the identical prefix (~30% of the replays' work). P3 (which forecast casts a
   Remand may strike) is lossy and is the USER's call. (Numbering note: an earlier draft of this file had P1 and P2 in the
   other order; the report to the parent used this order, and the parent's go-ahead refers to it.)

## 1. Data used

| run | binary | games | what it gives |
|---|---|---|---|
| set6 `build/scratch/ctl-integrated/probe_ctlint5` | ctlint5 3a65981e3 (has f2e19ae78) | 40 (2 per pairing) | current-ish engine, traces |
| int10 sanity `build/scratch/int10/sanity` | int10d (primary build/Release/mtg) | 2 | newest finished engine |
| census `build/scratch/duel/stage3_stack` | stage-3 engine (older) | 600 parsed | breadth |
| dr_ab1 `build/scratch/bigq/dr_ab1` | wip/duel-deathrank 878de135e | 166 of 400, running | the 4x question |
| K census `build/scratch/duel/kcensus/tr` | d146a72c, `MTG_NCK_TRACE=1` | 40 EE games | per-candidate per-sample values |
| **r1 (this work)** `build/scratch/duel/slowcases/r1` | int10d | CEN__EE__Cyclone__00 gi 7020, `MTG_DUEL_STOP_AFTER_ROUND=3 MTG_DUEL_FC_TRACE=1` | per forecast game turns, units, wall |

The per-game component split comes from the `[duel-cost]` line (BatchRunner.cpp ~3406): `fresh=<turns>/<units>/<cpu ms>`
= the side's own real-turn searches, `dev=<n>/<cpu ms>/...` = the forecasts of the OTHER deck that this side paid for
(lazy counterfactuals included, `BookLazyCpu`). Tools: `tools/` beside this doc's data (`slowcases_cost.py`,
`slowcases_matrix.py`, `devsum.py`, `ranktable.py`, `fctrace.py`, `fcprefix.py`, `fcdup.py`, `nck_bound_sim*.py`,
`nck_topkeys.py`, `nck_nowin.py`).

The set7 60-game batch on int11 had not started when this was written (only `build/scratch/duel/set7/manifest.json`);
re-run `tools/ranktable.py <set7>/batch.err=set7` and `tools/devsum.py` on it when it lands.

## 2. The 4x question (dr_ab1 median 1816 CPU-s vs set6 448)

* **Binary:** `git merge-base --is-ancestor f2e19ae78 878de135e` is false; f2e19ae78 is in 3a65981e3 (set6) and in
  origin/wip/ctl-int11. f2e19ae78 is integrator #7's fix (logs/control-decks/integration-handoff-7.md, "ITEM 1"):
  `g_blind_draw_chooser` escaped RevealLogPause, so the W3-HOLD reaction walk resolving a TRIAL Brainstorm
  (hold::Walk::Apply -> opresp::CastOwnInstant -> EffectHandler::ResolveDrawSpell -> AIEngine::BlindChooseDrawSpell ->
  BlindValueFrom) ran a nested SolveWithLookahead per put-back candidate, recursively. Only Cyclone has those cards
  (Brainstorm, Brainsurge).
* **Per pairing (median CPU-s, dr_ab1 vs set6):** Cyclone__EE 14304 vs 2612 (5.5x), Cyclone__MBurn 3203 vs 385 (8.3x),
  Cyclone__Merfolk 2798 vs 642 (4.4x), Cyclone__Stompy 3181 vs 633 (5.0x), Stompy__Cyclone 3464 vs 674 (5.1x);
  Stompy__EE 773 vs 958, Stompy__Merfolk 720 vs 710, EE__Stompy 1133 vs 769, EE__Merfolk 835 vs 771 (0.8-1.5x).
  (Stompy__MBurn 454 vs 84 is the one non-Cyclone outlier, at n = 2 in set6.)
* **Mix:** the batch finished its Cyclone-heavy jobs first; 89 of 166 finished games involve Cyclone (set6: 8 of 40).
* **Arm:** paired DR0/DR1 on the same deal differ by ~0-10% CPU; 54 of 72 pairs have the same digest. Death-rank is
  not the cost.
* **Contention:** `cpu=` is thread CPU, not wall; the non-Cyclone pairings match set6 within noise, so oversubscription
  is not a 4x factor (it can inflate CPU time by hyper-thread sharing, which these ratios bound well under 1.5x).
* **Where dr_ab1's CPU goes:** Cyclone's own search 75.0% of the batch; Cyclone__EE__07 side A: 210 M fresh units
  (set6/int10 Cyclone sides: 9-15 M for a whole game). A 40 s perf sample of the running process (perfbigq/) shows
  worker threads inside `CastOwnInstant -> ResolveDrawSpell -> BlindChooseDrawSpell -> BlindValueFrom`, i.e. the fixed
  defect's chain is live in that binary.
* **The 22-h game (DR0__Cyclone__EE__03, gi 8023):** consistent with this defect (Cyclone vs EE, the binary without the
  fix), and the batch heartbeat's RSS / plan-cache use keep moving. NOT proven an infinite loop: the recursion is
  bounded (nested searches have budgets) but multiplicative. I did not stop it (not mine). Recommendation for the
  parent: the remaining Cyclone games of dr_ab1 measure a defect the int11 engine no longer has; whether to let it
  finish is the parent's/USER's call.

## 3. Ranked slow games (current-ish engine: set6 = ctlint5, int10 sanity)

| # | run | job (A first) | gi | rounds | winner | cpu s | heavy side | its cpu s | own search s | forecasts of opp s (n) |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | int10 | CEN__EE__Cyclone__00 | 7020 | 7 | A | 7005 | B = Cyclone (vs EE) | 5999 | 1649 | 4164 (56) |
| 2 | set6 | CEN__EE__Cyclone__01 | 7021 | 7 | A | 4668 | B = Cyclone (vs EE) | 4003 | 967 | 3036 (48) |
| 3 | set6 | CEN__Cyclone__EE__01 | 7021 | 4 | A | 3545 | A = Cyclone (vs EE) | 3049 | 695 | 2167 (40) |
| 4 | set6 | CEN__EE__Cyclone__00 | 7020 | 7 | A | 2741 | B = Cyclone (vs EE) | 2369 | 504 | 1788 (56) |
| 5 | set6 | CEN__Cyclone__EE__00 | 7020 | 7 | B | 1679 | A = Cyclone (vs EE) | 1203 | 319 | 848 (48) |
| 6 | set6 | CEN__Stompy__EE__01 | 7001 | 5 | A | 1435 | B = EE (vs Stompy) | 965 | 956 | 9 (32) |
| 7 | set6 | CEN__Stompy__Merfolk__01 | 7041 | 6 | B | 1319 | B = Merfolk (vs Stompy) | 751 | 736 | 4 (48) |
| 8 | set6 | CEN__EE__Stompy__01 | 7001 | 4 | B | 1158 | A = EE (vs Stompy) | 679 | 651 | 7 (32) |
| 9 | set6 | CEN__MBurn__Merfolk__00 | 7080 | 7 | B | 1043 | A = MBurn (vs Merfolk) | 648 | 556 | 7 (48) |
| 10 | set6 | CEN__Stompy__Cyclone__01 | 7051 | 5 | A | 1029 | B = Cyclone (vs Stompy) | 983 | 943 | 23 (32) |
| 11 | set6 | CEN__Cyclone__Stompy__01 | 7051 | 4 | B | 963 | A = Cyclone (vs Stompy) | 960 | 858 | 87 (32) |
| 12 | set6 | CEN__Cyclone__Merfolk__01 | 7071 | 4 | B | 902 | A = Cyclone (vs Merfolk) | 898 | 869 | 29 (32) |
| 13 | set6 | CEN__EE__Merfolk__01 | 7011 | 4 | B | 850 | B = Merfolk (vs EE) | 625 | 365 | 241 (32) |
| 14 | set6 | CEN__EE__MBurn__01 | 7031 | 4 | B | 841 | A = EE (vs MBurn) | 579 | 537 | 42 (32) |

Share of all set6 CPU (9.0 h, 40 games): forecasts of EE 33.1% (paid by Cyclone 24.3%, Stompy 4.1%, MBurn 2.5%,
Merfolk 2.3%); Cyclone's own search 24.4%; EE's own search 15.8%; Merfolk 7.1%; MBurn 6.6%; Stompy 3.6%; every other
forecast < 2% each. Median CPU-s per forecast (row = forecast deck, column = payer):

| forecast of | Cyclone pays | EE pays | MBurn pays | Merfolk pays | Stompy pays |
|---|---|---|---|---|---|
| Cyclone | - | 0.3 | 0.7 | 0.6 | 0.6 |
| **EE** | **43.0** | - | 7.6 | 5.3 | 8.7 |
| MBurn | 1.9 | 1.1 | - | 0.8 | 0.9 |
| Merfolk | 0.8 | 0.4 | 0.2 | - | 0.2 |
| Stompy | 0.7 | 0.2 | 0.1 | 0.2 | - |

On the older stage-3 census engine (600 games) EE forecasts paid by Cyclone were only 6.0% of CPU (4.3 s each, the same
as Stompy/Merfolk/MBurn paid); the jump to 43 s came with W3-HOLD (H5 counter counterfactuals), which only a forecaster
holding a counter that returns the spell (Cyclone's Remand) triggers. int10 (one game): EE forecast paid by Cyclone 74 s
each; EE now also pays 8.6 s per Cyclone forecast (the duel-forecast fix: Cyclone forecasts play 3 real turns; was 0.3 s).

## 4. Mechanisms

### M1. Cyclone's forecasts of Enchanted Evening (cases 1-5): counter replays of the whole forecast game

Evidence: repro r1 (int10d, CEN__EE__Cyclone__00 gi 7020, `MTG_DUEL_FC_TRACE=1`, `tools/fctrace.py`, `fcprefix.py`).

* **Round 1, Cyclone's turn: 31 EE forecast games for 8 samples** = 8 main forecasts (119 s) + 23 replays (238 s).
  Every replay diverges from its main forecast at forecast turn 1 (14) or 2 (9), the turn of a Remand strike; the board
  shows the struck spell missing (e.g. sample 0: `casts=[Wild Growth; Enchantress's Presence]`, board without the
  Presence). Per sample: 0 to 8 replays (sample 0: 8, sample 6: 7).
* **All three rounds (r1 finished 11:57 UTC).** Cyclone's EE forecasts: 31 / 67 / 105 games per round (8 main each),
  wall 357 / 1506 / 864 s; main forecasts 350 s, counterfactual games (counter replays + removal alternatives) **2379 s =
  87%**. Side totals for the 3 rounds: Cyclone fresh 1266 s, dev (forecasts of EE) 2675 s; EE fresh 519 s, dev (of
  Cyclone) 360 s. Over all 211 counterfactual games of both payers, turns identical to their base game are **24% of wall
  and of units** (`fcprefix.py`; first differing turn: 0 for 135 -- removal alternatives differ from turn 0 --, 1 for 51,
  2 for 24). Struck spells over the 3 rounds (`fcstruck.py`): Sterling Grove 27, Enchantress's Presence 20, Wild Growth
  13, Parallax Wave 12, Opalescence 9, Utopia Sprawl 8, Enchanted Evening 5, Idyllic Tutor 4, Exploration 2, Oblivion
  Ring 1 (plus Ponder 4, Brainsurge 3, Brainstorm 2 in EE's forecasts of Cyclone).
* **Why so many.** DuelHold.cpp ~379-395 (`Walk::Events`): when the reaction walk counters a forecast cast with a
  counter that RETURNS the spell (Remand), it reads `src.ctr->Turns(chain)` -- the forecast game replayed from its start
  with the strike chain applied (`CounterAltsFor`, DuelRunner.cpp ~4609: `PlayForecast(..., &chain)`), memoised per
  chain inside that one Forecast (DuelChannel.h ~987). The hold-now / deeper reaction fans enumerate strikes on each of
  EE's 2-3 casts per forecast turn, so the distinct chains grow with casts x turns (and a removal alternative has its
  own `ctr`, so chains multiply again).
* **Replayed prefix.** A replay re-plays every turn before the strike identically (common random numbers by design; the
  strike's own turn also replays up to the struck cast). Measured: identical-to-main turns are **29% of the replays'
  wall, 31% of their units** (68 of 238 s; 338k of 1.09 M units). Exact duplicate games (two chains producing the same
  game): 1 of 31 (4%).
* **Mispriced.** The reaction crossing that opens a replay costs `MTG_DUEL_HOLD_REACT_UNITS` = 2 units
  (TurnSolver.cpp ~132933, kReactPrice); the replay it triggers is a full EE forecast game, ~35-50k units / 6-12 s,
  booked as CPU only (BookLazyCpu) and never charged to the reading search's budget. The budget therefore cannot see or
  limit the dominant cost of these decisions.
* **The main forecast itself is also heavy:** an EE forecast turn searched at the 20 ms model budget (18k units) costs a
  median ~17k units but up to 139k (sample 4 turn 2: 31 s), at ~210 us/unit (r1: 1.64 M units, 357 s). Against Cyclone
  `x_creatures=[]` in every forecast turn and `kills=0`: nothing attacks EE, so EE's no-win rollouts run to turn 15
  (duel-perf-results.md section 1: "until a root plan has a win there is no cutoff"). perf (perf1/, 90 s at 49 Hz, dwarf
  stacks): SolveWithLookahead 47%, SimulateToEnd 30%, TurnSolver::Solve 14% inclusive; flat self time (CollectActions
  4.8%, operator new 2.4%, BuildSimKeyBase 2.1%, ApplyPlanDirect ~3.5%); LookaheadOpponentCombat 2%, hold::Walk < 1%.
  So it is per-node search cost, not one hotspot.

### M2. The K = 8 vote's cross-evaluation (all decks, biggest on Cyclone and EE)

AIEngine.cpp ~5243-5560 (`[nc-k]` block). Stage 1: K own searches. Stage 2: every proposed plan and `<pass>` is scored
on every sample by a root-restricted search at a FULL `DecisionBudget()` each; the completeness rounds only run while
stage 2 + rounds have spent < K budgets. `extra_units` (stage 2 + rounds) over fresh units: set6 0.64, census 0.67, int10
0.55. Costliest single decisions: 3-5.4 M extra units (EE T2 with 13 candidates, Cyclone T3 with 9, MBurn T1 with 7:
~300-500 s each at 100 us/unit). Most candidates are land/fetch/order variants of a few plays (`tools/nck_topkeys.py`),
scoring within noise of each other; the K census (docs/design/duel-kcensus.md) found the same-play disagreement rate
2.5-9%. No decision in any run was all-no-win (the vote never runs on a pure plateau).

### M3. Per-unit cost: EE and Stompy turn-steps are expensive

Fresh us/unit medians (set6): Stompy 114, EE 110, Cyclone 71, MBurn 68, Merfolk 63 (census outlier: EE__Stompy__03 side
A 626 us/unit, 2911 s for 3 turns). The unit is one simulated turn-step (SearchBudget.h: 900 units = 1 virtual ms,
calibrated on goldfish at ~1 us/unit); in duel a unit costs 60-260x that, so "100 ms" is 6-25 s of CPU per decision
before any overrun, and the K vote multiplies it by ~K x (1 + candidates). The units-based budget is the right shape for
determinism, but it means the duel's wall depends on (decision count) x (K x candidates) x (us per unit), none of which
the budget sees.

### M4. dr_ab1 (old binary): the fixed blind-draw-chooser recursion. See section 2.

### M5. The int10 forecast fix

`ForecastViewLibrary` (MTG_DUEL_FC_LIBRARY) made Cyclone's forecast real (was 1 empty turn), as intended. Its cost lands
on EE (8.6 s per Cyclone forecast, 479 s per game in the sanity game) -- correct work, not waste; listed so the set7
numbers are read with it in mind.

## 5. Patterns

* **One pairing, one payer:** Cyclone paying for EE forecasts is the whole top of the table, in both seats. The
  ingredients are (a) the forecaster holds a counter that returns the spell (Remand x4), (b) the forecast deck casts
  several cheap spells per turn (EE: Utopia Sprawl, Wild Growth, Presence, Grove, O-Ring...), (c) each forecast game is
  expensive because the forecaster's board never attacks EE (no-win tails to turn 15) and EE's turn-steps cost ~200 us.
  Remove any one and the cost collapses (Stompy/Merfolk/MBurn pay 5-9 s per EE forecast; Cyclone pays 0.4-2 s for
  everyone else).
* **The K vote is the multiplier on every real turn**, not a per-deck problem: 55-67% of own-search units everywhere.
* **Long stalemates multiply both:** every Cyclone__EE game in dr_ab1 and most of set6's run 7+ rounds; the per-round
  cost is roughly constant, so the slowest games are the long ones.
* **Not the cause:** the death-rank arm; the opponent-combat hook (2% of the forecast profile); block searches (`blk=`
  ~0 everywhere); duplicate replays (4%).

## 6. Prune / collapse proposals, ranked by expected impact

| # | proposal | kind | removes | quality risk | validation |
|---|---|---|---|---|---|
| P1 | **Charge a counter replay's game units to the reading decision's budget**, once per decision and chain (IMPLEMENTED, `MTG_DUEL_CTR_REPLAY_CHARGE`, default ON) | BUDGET PRICE (inert at b0: `DecisionBudget()` is null there) | the reaction fans stop opening new replays once the decision's budget is spent; today a 2-unit crossing opens a 35-50k-unit game | changes which strike lines are explored at a finite budget; nothing unfindable at b0 | held-out A/B on Cyclone vs EE (+ every pairing where a counter exists: today only Cyclone); d8 b0 recovery on the worse games |
| P2 | **Resume each counter replay from the recorded forecast game's turn-start snapshot** instead of replaying from turn 0 (IMPLEMENTED, `MTG_DUEL_CTR_RESUME`, default OFF) | IDENTITY given a per-turn cache scope in every forecast game (the scope itself is a small play change); see notes | ~30% of replay work; replays are ~2/3 of Cyclone's EE forecasts -> ~20% of that cost, ~5% of all set6 CPU | none from the resume (identity); the per-turn cache scope can move a budgeted forecast search a little | unit test (resumed == from-start, turns + units) and `MTG_DUEL_CTR_RESUME_VERIFY=1` on the Cyclone-vs-EE repro (every `[ctr-resume] verify` line `same=1`); then an A/B of the flag (the cache scope) on the Cyclone-vs-EE deals |
| P3 | **Provider restriction on which forecast casts a Remand may strike** in the reaction walk (e.g. not a spell whose mana value < Remand's 2, or only the spells the forecast flags as threats: Opalescence, Enchanted Evening, Parallax Wave, Sterling Grove ...) | LOSSY heuristic (USER) | the replay count itself; struck spells in r1's replays (`tools/fcstruck.py`): Enchantress's Presence 13, Sterling Grove 6, Wild Growth 5, Parallax Wave 3, O-Ring / Exploration / Utopia Sprawl / Opalescence / Idyllic Tutor 1 each -- a mana-value floor of 2 removes only ~7 of 32, a threat list more | Remanding a cheap spell is occasionally right (tempo + cantrip); must check the real game's Remand use | held-out A/B Cyclone vs EE; DPE/d8 b0 on games where the removed strikes were the chosen line |
| P4 | **Stage-2 restricted searches at a fraction of the decision budget** (e.g. budget/2 per candidate x sample) | BUDGET PRICE (inert at b0) | up to half of stage 2 = ~30% of own-search units on every deck | noisier per-sample scores; the vote is already noise-limited (2.5-9% same-play disagreement) | held-out A/B all pairings (DPE in 1v1); USER owns the setting |
| P5 | **NC-K sound bound** (IMPLEMENTED, `MTG_NCK_BOUND`, default ON) | SOUND | 8.1% of stage 2 (pass exempt) / 16.4% (pass bounded too) = ~5% / ~10% of own-search units | none at b0; not byte-identical under a budget (search order per sample cache) | build + `mtg-test`; the set6 40-game probe with `MTG_NCK_BOUND=0` vs 1: same winners expected, per-game units and the `bound=` field |
| P6 | **Forecast model budget / depth for a forecast deck** (e.g. EE's model at 10 ms, or develop_turns kept at 3 for a forecaster without creatures) | SETTINGS (USER) | linear in the model budget | the USER wants LONGER forecasts (horizon doc section 0: symmetric depth), so this cuts against prong 1; listed for completeness | horizon A/B shape (`build/scratch/duel/horizon`) |
| P7 | **Fold same-play land variants in the vote** (score one representative per (non-land actions) group, land by the provider's tie key) | LOSSY (the land choice can matter) | in the costliest decisions 40-70% of candidates are land/fetch variants | wrong land on the samples where it matters | K-census style per-decision replay of the full table, then a held-out A/B |

Notes on P1 (implemented): `ForecastCounterAlts` now stores each replay's game units (`gamework::Used()` of the replay
game) beside its turns and returns them on every read, memoised or not. `hold::ChargeCtrReplay` (DuelHold.cpp) charges
them to `TurnSolver::DecisionBudget()` through a new census site `react_replay` (`TurnSolver::ChargeReactReplayUnits`,
appended last in `unitsite`), ONCE PER DECISION AND CHAIN (a thread-local set scoped by `DecisionEpoch()`, the equip
route's shape), at both readers (the walk's switch in DuelHold.cpp and DuelChannel.cpp's later-turn read). First read
pays whether it played the replay or found it memoised, so a decision's charge never depends on which thread or decision
played it. `NoteChargingSubsearch()` keeps a cacheable computation that reached it out of the plan caches
(MTG_CACHE_HIT_CHARGE), as for the equip route. Inert at an unlimited budget. Effect to expect: a decision whose reaction
fans open replays reaches its budget early, so the fans' later waves (and deeper depth) stop sooner; the hold-now waves
still run past the soft budget (turn-complete admission) and stop at the hard ceilings. A play change: A/B it.

Notes on P2 (implemented): with `MTG_DUEL_CTR_RESUME=1` the game a chain replays (the main forecast, or a removal
alternative's) records an `FcSnap` {GameState, AIEngine copy, digest logger, unit meter} at the start of each forecast
turn k >= 1, and a replay whose first strike is in forecast turn k + 1 resumes there: turns before k are copied from the
recorded game and the meter starts where it stood. What a snapshot cannot hold is the scratch thread's per-game caches,
so the flag also clears them at the start of each forecast turn k >= 1 in EVERY forecast game; given that, the resume is
an identity. Checked by a unit test (`test_duel_forecast_threat.cpp`, "a counter replay resumed from the turn snapshot
equals the replay from the start": an EE forecast, one strike in a later turn, fingerprint of the turns and units both
equal, and the strike took effect) and by `MTG_DUEL_CTR_RESUME_VERIFY=1` (every resumed replay also played from the
start and compared; the from-start one is used; `[ctr-resume] verify ... same=1`). Default OFF because neither has run
yet (syntax-checked only) and the per-turn cache scope is a small play change of its own. Memory: 2 snapshots per
recorded game at develop_turns 3.

## 7. Implemented on wip/duel-slowfix

* `26d31849c`+ **duel NC-K: sound bound on the cross-evaluation (`MTG_NCK_BOUND`, default ON)** -- `src/ai/NcK.h`
  (`nck::BestCase`, `nck::CannotBeat`), `src/ai/AIEngine.cpp` (the `[nc-k]` score lambda), `test/unit/test_duel_nck.cpp`
  (cases + a 4000-table property test that the bounded walk never changes Pick, with random tie keys).
  * Order: the most-proposed candidate (the leader) is scored on every sample first; the others run sample-major as
    before, and a candidate is dropped once `nck::Better(lead, BestCase)` holds -- its best case being every unscored
    sample a win on the current turn. An exact tie is kept (the land/value tie keys still decide). A candidate already
    absent on a sample (dropped by the aggregate anyway) skips its remaining searches. `<pass>` is exempt: always scored
    on every sample (the "do nothing more" rule; see question Q1).
  * A candidate's line is still taken from its lowest sample with the plan (own or scored), exactly as before.
  * `=0` restores the old order exactly (same searches, same order). The `[nc-k]` summary gains `bound=<n>` before
    `job=` (no in-repo parser reads past `lone=`); the replay's vote note marks a bounded candidate.
  * Why not byte-identical with it ON: `InstallSample` clears the per-game caches per sample, and the leader's searches
    now run in their own pass, so later searches on a sample see a different cache history. At an unlimited budget the
    picked plan is the same.
  * Checked: `g++ -fsyntax-only` on AIEngine.cpp and test_duel_nck.cpp (int11 include paths). Not built, not run.

* **P1 -- duel counter replays charged at their own units (`MTG_DUEL_CTR_REPLAY_CHARGE`, default ON; the parent's
  go-ahead: a budget re-price inert at unlimited budget, a play change to A/B).** `src/duel/DuelChannel.h`
  (`ForecastCounterAlts::Made`, `Turns(chain, &units)`), `src/duel/DuelHold.{h,cpp}` (`hold::ChargeCtrReplay`, called at
  the walk's switch), `src/duel/DuelChannel.cpp` (the later-turn read), `src/duel/DuelRunner.cpp` (`CounterAltsFor`
  returns the replay's units), `src/ai/TurnSolver.{h,cpp}` (`ChargeReactReplayUnits`, census site `react_replay` /
  column `u_react_replay`, appended last). Unit test: "a counter replay reports its game units on every read".
  `=0` restores the old price exactly.
* **P2 -- resumed counter replays (`MTG_DUEL_CTR_RESUME`, default OFF; `MTG_DUEL_CTR_RESUME_VERIFY` diagnostic).**
  `src/duel/DuelRunner.cpp` (`FcSnap`, `FcSnapStore`, `PlayForecast`'s `record` / `resume` / `resume_at`, the per-turn
  cache scope, `CounterAltsFor`'s resume and verify, `MakeForecast` / the lazy removal alternative record their
  snapshots, test entry `DuelCtrResumeCheckForTest`). Unit test: "a counter replay resumed from the turn snapshot equals
  the replay from the start". **To adopt:** build, run that test, run the Cyclone-vs-EE repro
  (`build/scratch/duel/slowcases/run1.sh`) with `MTG_DUEL_CTR_RESUME=1 MTG_DUEL_CTR_RESUME_VERIFY=1` and require every
  `[ctr-resume] verify` line to read `same=1`; then flip the default ON and A/B it (the per-turn cache scope is the only
  play change) together with P1.
* All three syntax-checked with `g++ -fsyntax-only` (int11 include paths); none built or run.

## 8. Questions (default taken; nothing waits on them)

* **Q1 (do-nothing rule vs the bound).** The bound could also stop scoring `<pass>` once it provably cannot win the vote
  (pass would still be offered and scored until then; it would lose the vote either way). That doubles the bound's
  saving (8.1% -> 16.4% of stage 2). Default taken: pass exempt (always fully scored). Is cutting the pass's scoring
  short, when it provably cannot be picked, acceptable under "do nothing more is always an option"?
* **Q2 (P3).** Which forecast casts should Cyclone's Remand be allowed to strike in the reaction walk? Default: no
  change (all), pending the USER's view; data in section 4 M1 and the P3 row. (Relayed to the USER by the parent.)
* **Not a question yet: the K vote's cost against its quality.** Stage 2 is 55-67% of real-turn units. What would settle
  it: a paired A/B on the small set's 20 pairings (both seats, held-out deals), arms K = 8 as now vs K = 8 with stage 2
  at half the decision budget (P4) and vs K = 4, reading DPE / win% per deck and CPU per game, plus the per-decision
  agreement of each arm's pick with a K = 16 b0 reference on the K-census decisions (docs/design/duel-kcensus.md). It
  becomes a USER question (the setting is theirs) once those numbers exist.
* **Q3 (dr_ab1).** Its remaining Cyclone jobs (incl. the 22-h DR0__Cyclone__EE__03) measure a defect fixed in
  f2e19ae78. Not stopped (not mine); the parent decides whether to finish or re-run the Cyclone rows on int11.

## 9. Quality issues seen in the slow games (for the review agents)

* **int10 CEN__EE__Cyclone__00 (gi 7020) round 6, Cyclone (side B), duel step seq 76 (`PLAY_LAND`, MAIN_1, its turn 6;
  trace `build/scratch/int10/sanity/trace/CEN__EE__Cyclone__00_gi7020_duel.json`, step index 76).** Board: Island x3,
  Steam Vents, Cascade Bluffs, Mountain, all untapped -- no black source; hand Toxic Deluge, Scalding Tarn, Myriad
  Landscape x2; life 15. EE: Opalescence in play with Exploration (1/1), Sterling Grove (2/2), Parallax Wave (4/4) as
  creatures, life 19, 3 cards in hand. Cyclone cracked Scalding Tarn for **Xander's Lounge (enters tapped)** instead of an
  untapped black shock (Watery Grave / Blood Crypt, both still in its library), so Deluge (2B, X = 4 kills all three)
  could not be cast that turn. EE then attacked with all three for 7 (B 14 after the Tarn -> 7; it died the next round).
  **Why the search never saw the Deluge line:** the NC-K root menu held ONE fetch candidate, `land=Scalding
  Tarn>Xander's Lounge` (with `land=Myriad Landscape` and `<pass>`); no `Tarn>Watery Grave` / `Tarn>Blood Crypt` variant
  was offered, so "fetch a shock, cast Deluge X=4" was never branched on (every root option: 3 opts per pass). The vote
  picked cand 0 (per-world win nw T9 T10 nw T10 T9 T12 T11). So the fetch-target choice is made before the search (the
  provider's one-option fetch-target prune or the fetch mode), and it does not check whether a different target enables a
  spell in hand THIS turn. For the review agents: confirm where the target is picked (fetch_mode / the provider's fetch
  rule) and whether its premise should include "a target that makes a castable spell castable now". (Not proven to lose
  the game: EE's hand is hidden; but Deluge X = 4 removes the whole attacking board.)
* The set6 Cyclone forecasts of Stompy under-state its damage (1-5/turn vs 7-34 actual) -- already in
  duel-horizon-and-win-probability.md section 0b; the int10 forecast fix addresses the library half.
