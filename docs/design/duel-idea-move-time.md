# Duel idea: a move-level time manager (timectl, 2027-01-02)

Idea agent `timectl`, branch `wip/idea-timectl` (base `wip/ctl-int13ke` 9e201dfc89). Inference only: no build, no game.
Code: `scripts/duel_move_cost.py` (pure log parsing). Data snapshots: `logs/duel/timectl/set11_ctl.md` (set 11, control
population), `set11_all.md` (every arm), `set10_S10.md` (set 10's 40 review deals). All three were made 2027-01-02 ~08:40Z
while set 11 was still running, so its numbers will still move a little.

## USER rulings this design works within (verbatim)

* Speed (2026-12-31): *"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree
  that we don't want it taking longer than a minute to make its plays."* / *"we should aim to help the search out with
  prunes rather than just cutting it short"* / *"I don't think cutting the forecast games or turns is a particularly good
  idea because it misses too much."*
* *"If we do set a budget it should be relatively permissive to ensure we only sacrifice on quality in cases that are really
  difficult. (and maybe flag those as potential cases to prune)"*
* *"The duel running needs to be fast enough for a Human to play against at minimum."* / *"It does need to maintain
  determinism."* (no clock reads in play decisions)
* 2027-01-02: *"I would rather not cut the counterfactuals in any significant manner."* / *"We can enable any reuse that is
  truly lossless and not redoing playouts we have already done is one of those."* / on FIT/calibration flags: *"If these
  give us the same decisions with less time then sure."*
* Adaptive futures (12-31, item 14): *"Even if we want to do 16 futures some of the time we could only do that when we
  can't come to a reliable consensus."* Idle vs play (12-31): *"... when we are not entirely sure but relatively confident,
  try additional futures to corroborate or refute what the futures are saying."* Super-majority shortcut (item 13):
  *"Okay, that seems to make sense."*
* K >= 8 worlds. "Do nothing more" is never prunable. No greedy pick in the search window. A budget may re-price work; it
  may not make a line unfindable at a large budget. Lossy prunes need data AND the USER's agreement.

## 0. Summary

**Per-move numbers (batch CPU of one game thread; set 11 control population = the S11 + S10r review deals + the AB `ctl`
arm, 846 AI turns on int13j):**

| move | n | p50 | p75 | p90 | p95 | max | > 10 s | > 60 s |
|---|---|---|---|---|---|---|---|---|
| AI turn (everything between the human passing and getting the turn back) | 846 | **191 s** | 490 | 1,243 | 2,370 | **24,110** | 82% | **69%** |
| main-phase decision (estimated split of the turn, section 1) | 1,396 | 68 s | 284 | 813 | 1,414 | 20,736 | 71% | 51% |
| response (the AI's CPU during the human's turn; windows, Force of Vigor, blocks) | 245 | 0.4 s | 61 | 186 | 359 | 1,528 | 43% | 26% |
| mulligan | 144 | 0.0 s | | | | 1 | 0% | 0% |

Set 10's 40 review deals (int13h) look the same: AI turn p50 174 s, p90 1,146, max 31,239, 69% over 60 s.

* **By deck (AI turn p50 / p95 / max CPU-s):** EE 345 / 5,678 / 24,110; Cyclone 339 / 1,329 / 4,891; Merfolk 124 / 1,464 /
  11,356; MBurn 102 / 782 / 1,665; Stompy 85 / 957 / 3,452. By pairing the worst is Cyclone-EE (p50 677 s, p95 8,694 s),
  then EE-Merfolk (413) and EE-Stompy (258); the cheapest is MBurn-Stompy (24).
* **What the slow moves are made of** (the 585 AI turns over 60 s, 146 CPU-h): **counterfactual forecast games 71%**,
  vote stage 2 14%, the K world searches 9%, main forecasts 6%. Dominant cause per move: counterfactuals 240, stage 2 180,
  worlds 84, main forecasts 81. 274 of them ran a completeness round, 186 re-scored cells.
* **Against the target, in CPU terms:** the USER's target is a human's WAIT, i.e. viewer wall. The viewer runs the K worlds
  on 8 parallel lanes (`MTG_DUEL_PAR_WORLDS`). At the measured parallel efficiency (2.2x on 8 lanes, duel-parworlds) 60 s of
  wall is ~130 CPU-s; at a realistic 60% efficiency it is ~290 CPU-s; the 10 s median is ~48 CPU-s and 5 s ~24 CPU-s. Today
  57% of AI turns exceed 130 CPU-s and 37% exceed 290; the median (191) is 4-8x over the median target and the max ~80x over
  the ceiling. Even with every counterfactual game free, own search + main forecasts alone exceed 290 CPU-s in 173 turns.
* **So a time manager alone cannot meet the target within the rulings.** A per-move ceiling at today's cost would bind on
  37-57% of turns and remove 73-86% of the CPU, which is the opposite of "relatively permissive". The design below is the
  STRUCTURE the ceiling needs (a deterministic per-move ledger with fixed phase allotments, counterfactuals charged at their
  real price but never refused, escalation funded from a reserve, a critical-path shape for the viewer's lanes), shipped
  first as a SHADOW (measure what it would cut, change nothing), then as a flagged permissive backstop, and tightened only
  as the identity and prune work lowers the cost underneath it.
* **New defect found (MBurn): a main-2 re-entry loop.** Four S11 half-turns (and the same deal's AB arms) run **54-63
  identical NC-K votes in one END_TURN step**, each playing `<pass>` (S11__Cyclone__MBurn__01 r4 B: 61 full votes with
  completeness rounds, 784 s; S11__Merfolk__MBurn__00 r5 B 56 votes, 313 s; S11__EE__MBurn__01 r3 B 59, 738 s;
  S11__MBurn__EE__01 r5 A 54, 148 s; AB__ctl__Cyclone__MBurn__00 r2 B 63, 1,665 s). One vote each would cost ~3-27 s.
  Idea I2.
* **Adaptive K costs what it should and no more:** the vADK arm escalated 80 of 558 decisions (22 to K=12, 58 to K=16),
  +16% game CPU over 24 paired deals; an escalated half-turn costs a median 1.94x its ctl twin.

**Top 3 ideas for the current 5 decks:** (I1) measure per move exactly in set 12 (`MTG_DUEL_DCOST=1`, log only) and run the
ledger as a shadow; (I2) fix the MBurn main-2 re-entry loop and add a lossless in-move decision memo; (I3) the per-move
ledger: fixed phase allotments in the priced currency, counterfactuals "charged, never refused", a deterministic 60 s
ceiling on a reference machine, binds flagged as prune candidates.

## 1. Measurement

### 1.1 What the logs carry, and the script

There is no per-decision timing in set 10/11: `MTG_DUEL_DCOST` (one `[duel-dcost]` line per real NC-K decision, exact own /
forecast CPU by kind) was off. The finest exact unit is the half-turn: `[duel-turn] cpu_ms` (the active side's CPU over its
half-turn), `dev_ms` (its forecasts: main + counterfactual), `opp_cpu_ms` (the responder's CPU in the same span: windows,
blocks), plus `[duel-dev] cpu_ms` (the main forecasts), `[nc-k]` / `[wp-k]` per decision (K, agreement, candidates, rounds,
re-scores, stage-2 `extra_units`) and `[duel-cost]` per side per game (`fresh` = own-search decisions / units / CPU).
`batch.out` gives each game's wall and CPU (the box's contention factor).

`scripts/duel_move_cost.py <run dir> [...]` builds one row per move:

* `turn` = the half-turn (exact). Components: `worlds` (stage 1) = own search (`cpu - dev`) minus stage 2; `stage2` = the
  decision's `extra_units` x the side's CPU per unit (`[duel-cost] fresh cpu / units`, the cost ledger's method); `fc_main`
  = `[duel-dev] cpu_ms`; `cf` = `dev - fc_main`.
* `decision` = one `[nc-k]` vote (with its `[wp-k]` win-prob vote). ESTIMATED: stage 1 split equally over the half-turn's
  decisions, stage 2 by each decision's extra units, the main forecasts to the first decision, the counterfactuals pro rata.
  Checked against the exact `[duel-dcost]` lines of duel-speed6 panels S / S0 (21 / 22 decisions): estimate / exact median
  1.00 (p90 1.01 / 1.11). Those panels are mostly one decision per half-turn, so the multi-decision split is still an
  estimate; set 12 with `MTG_DUEL_DCOST=1` makes it exact (the script reads those lines as type `dcost`).
* `response` = `opp_cpu_ms` of the other side's half-turn, with the searched windows (`[duel-resp] ... window <kind>: ...
  [options= leaves=]`) counted; `mulligan` = `[duel-cost] setup_cpu_ms`.
* Options: `--arm S11,S10r,ctl` (the AB arms replay the same deals, so pooling them repeats half-turns), `--by
  deck,pairing,arm`, `--caps 48,130,290` (the offline shadow ceiling, section 2), `--top N`, `--csv`. It handles batch
  restarts (`=== start`), killed-and-replayed jobs and extra turns.

### 1.2 Decision types

| type | where it is in the logs | size |
|---|---|---|
| main-phase plan | `[nc-k]` (pre=1 main 1, pre=0 main 2, re-solves after a mid-turn draw) inside the AI turn | 1,396 decisions in 846 turns: 623 turns with 1 decision, 184 with 2, 23 with 3, plus the MBurn loop turns (54-63) |
| response window | responder's `opp_cpu_ms`; `[duel-resp] window` lines | leaves per window p50 24 (3 options x 8 determinisations), CPU per leaf p50 1.6 s, p90 11.4 s; 26% of response half-turns over 60 s; Merfolk and Stompy (vs Cyclone) the worst (1,240 / 1,528 s) |
| block | the defender's real block search, `[duel-cost] blk=` | **17 ms in all of set 11**: negligible as a move. The expensive block search is the lookahead's notional combat INSIDE own search (priced by `MTG_DUEL_COMBAT_PRICED`) |
| mulligan | `[duel-cost] setup_cpu_ms` | max 1 s |
| execution-time choosers (scry / Ponder / draw-spell, n x K searches) | inside the AI turn's own CPU; not separable here (duel-speed5: up to ~200 s for a 2-option Ponder) | |

### 1.3 Agreement classes (set 11 control decisions)

| agree0 of K | decisions | median candidates | with a completeness round | stage-2 extra units (M) |
|---|---|---|---|---|
| all K agree | 509 (37%) | 1 | 0 | 0 |
| >= K-1 | 172 | 1 | 55 | 65 |
| >= 5 | 368 | 3 | 161 | 134 |
| < 5 | 341 (25%) | 6 | 174 | 425 (68%) |

37% of decisions are "obvious" (every world proposes the same plan) and already skip stage 2; their cost is the K world
searches and the forecasts they read. The expensive quarter is the split votes.

### 1.4 Every move over 60 s / 10 s, mapped to its cause

| cause (dominant component) | turns > 60 s | what it is | the lever that applies (class) |
|---|---|---|---|
| counterfactual forecast games | 240 (71% of the CPU of all slow turns) | EE's addition / land / removal counterfactuals of Cyclone, Stompy and Merfolk: the top 25 turns are all counterfactual-dominated (3,400-23,600 s), 22 of them EE's | resume / reuse (lossless: `MTG_DUEL_CTR_RESUME`, `DUEL_FC_ADD_RESUME`, zone fold), FIT fixes inside the forecast games (`MTG_DUEL_FC_R_CARRY`, `MTG_FIT_CAL_ZERO` / `_REUSE`: same decisions, less time), viewer CF prefetch (I6, wall only), the ledger's charge (I3, a depth re-price) |
| vote stage 2 | 180 | split votes (< 5 of 8 agree: 68% of extra units), completeness rounds (274 turns), re-scores (186) | `MTG_NCK_SUPERMAJ` (USER OK'd the idea; A/B owed), `MTG_NCK_COMPLETE_GATE` (vGATE arm: -3% game CPU), vote pool (I3 phase V) |
| the K world searches | 84 | Cyclone's own search (p50 212 s own per turn), Merfolk's lord boards | combat memo / `COMBAT_PRICED` (in int13j), per-world shares (I3 phase W) |
| main forecasts | 81 | forecasts OF Cyclone and EE (Stompy pays 29 s p50 per turn; `fc_main` up to 520 s in one turn, > 48 CPU-s in 214 turns) | never fewer or shorter (ruling): prefetch in parallel (viewer, exists), FIT overrun fixes inside them |
| MBurn main-2 re-entry loop | 4 (+2 AB twins) | 54-63 identical votes in one END_TURN | I2 (defect) |
| adaptive K (vADK arm only) | - | 80 of 558 decisions escalated; escalated half-turn 1.94x its twin | I5 (reserve) |
| FIT calibration / FIT d1 pass | inside `cf` and `fc_main` | s12fix-budget: 100% of the forecast overrun on FIT decks (Cyclone, Merfolk) is the exempt R calibration (38%) and the fallback d1 pass (62%) | R carry / CAL_ZERO / CAL_REUSE (verify mode, then ON per the USER's 01-02 ruling) |

Response moves over 60 s (63): every one is a searched window with 16-296 leaves; each leaf is a `FovForecast` game.

## 2. What the target means in CPU

A human waits the VIEWER's wall. The viewer (`main.cpp RunClaudeDuel`) runs the AI side with `MTG_DUEL_PAR_WORLDS =
min(hardware threads, K)` lanes and prefetches the main forecasts on parallel threads; the batch runs each game serially (one
game per worker, 20 workers), so a batch move's wall is its CPU times the box's contention (batch.out: wall / CPU p50 1.23,
p90 1.81). The batch numbers above are therefore CPU, and the viewer's wall is CPU / (parallel speedup).

| target | CPU-s per AI turn at 8 lanes, 27% efficiency (measured: 2.2x) | at 60% efficiency | turns over it today (set 11 ctl) |
|---|---|---|---|
| 5 s median | 11 | 24 | 77% over 24 |
| 10 s median | 22 | 48 | 72% over 48 |
| 60 s ceiling | 130 | 290 | 57% over 130 / 37% over 290 |

The parallel efficiency is low today because the critical path is the SLOWEST world's own search with its counterfactual
games read serially inside it (duel-parworlds: in EE T2 the add-counterfactuals were 646 of 860 s of the decision's CPU and
one world's chain was 277 of the 396 s of wall), plus the completeness rounds, which are serial by construction.

`scripts/duel_move_cost.py --caps` (offline shadow, set 11 ctl):

| cap (CPU-s) | turns over | CPU above the cap | turns where main forecasts alone exceed it | turns where own + main forecasts exceed it |
|---|---|---|---|---|
| 48 | 72% | 94% | 214 | 554 |
| 130 | 57% | 86% | 65 | 368 |
| 290 | 37% | 73% | 10 | 173 |

Per deck at 290: EE 53% of turns over (86% of its CPU above), Cyclone 55% (58%), Merfolk 33% (64%), MBurn 16% (31%).

## 3. The design: a per-move ledger (MTM)

### 3.1 What a "move" is and what the ceiling bounds

A move is one human WAIT: (a) the AI's turn, from the human passing priority into it until the AI hands the game back (all
its decisions, forecasts, counterfactuals, choosers and re-solves), and (b) each response window the AI searches during the
human's turn (with the blocks and Force of Vigor pitch windows of that span). The 60 s ceiling and the median target apply
per move. (Which unit the USER meant is a question, section 7 Q1; the AI turn is the stricter reading of "make its plays".)

### 3.2 The currency: priced work, never a clock

Determinism rules out a wall-clock ceiling in play. The ledger runs in `workctr::t_priced` (through
`duelspeed::PricedNow()`, which survives the per-world cache resets), the currency of the existing priced ceilings and vote
pool. With `MTG_DUEL_COMBAT_PRICED` at the refit prices (la 245k / staged 3.1k / decl 9.8k ns) it tracks own-search CPU at
own/pred 1.06 overall (R^2 0.94; Stompy 1.18, Merfolk 1.25 on lord boards until the memo refit). Forecast games are priced at
their units x `MTG_FCAST_CPU_PRICE` (x16, the measured price of a forecast unit). A move's priced total then predicts its CPU
to about +-25%, and the same priced caps give the same decisions in the batch and in the viewer.

The ceiling is set for a REFERENCE machine: priced caps cannot depend on the core count (that would make play depend on the
machine). Proposed reference: 8 lanes on this box's cores. On the 12-thread laptop the same move takes about the same wall
(8 lanes fit); on fewer cores it takes longer. (Section 7 Q2.)

### 3.3 Phases and allotments (fixed mode, set at each phase's start)

One ledger per move, armed on the side's thread at the start of its half-turn (DuelRunner.cpp, the FCOST O1 bracket around
the half-turn) and per response window (`GenericWindowY`). Each decision inside the move draws from it. Every phase's caps
are fixed at the phase's start from what the ledger holds then (the `MTG_NCK_VOTE_POOL_FIXED` rule), so the result is the
same whatever the thread timing, and the K lanes can run the phase in parallel.

| phase | what | allotment | may be cut? |
|---|---|---|---|
| F: main forecasts | the K forecast games of the opponent ("develop 3 turns") | RESERVED first: estimated from the last move's forecast cost of the same subject (deterministic), charged as played | **never** (ruling). Prefetched on parallel threads in the viewer (exists). Their cost falls only by identity work (FIT carry / cal zero / cal reuse, resume) |
| W: the K world searches (stage 1) | world 0 + worlds 1..K-1, each with the counterfactual games its lines read | K EQUAL shares w of the move's search budget (world 0 weighted like the others: `VOTE_POOL_W0` with W shares, today W = 1..6) | deepening stops at the share: the world keeps its deepest COMPLETED pass (the existing priced-ceiling cut path). Every world is searched; the idle pass is always at its root |
| CF inside W and V | each counterfactual game a line reads | **charged to the reading world's share at its real price, never refused** (FCOST R1 `MTG_FCAST_CF_CHARGE` + `MTG_FCAST_CPU_PRICE`, with the charge checked before the NEXT game starts, not only at pass ends) | never refused: a scored line always has all its counterfactuals. What the budget shortens is how many lines (how deep) the world explores. `MTG_FCAST_AFFORD` (refuse: the line reads as if the game did not exist) stays OFF |
| V: stage 2 | each candidate on each world | per-cell share c, fixed at stage 2's start | a cell past its share rolls back to its deepest completed pass (exists) |
| V+: optional vote work | completeness rounds, re-scores, death rank | admitted only while the ledger pays one round / cell (exists: `VotePool::Admissible`) | declined when it cannot pay; logged |
| E: escalation reserve | adaptive K (`MTG_NCK_ADAPT_K`): 4 more worlds per step while a rival is within the margin | a fixed slice of the move (proposed 25%) | the escalation always runs when the vote is not a reliable consensus (ruling); when the reserve is short, all K' worlds' shares shrink instead (I5). Never fewer than 8 worlds |
| X: executor choosers | scry / Ponder / draw-spell n x K searches (`BlindChooseOutcome`, `BlindChooseDrawSpell`) | `MTG_DUEL_OUTCOME_POOL` from what the move has left | shares cut, every option on every sample still valued (exists) |
| R: response window | options x determinisations leaves (`FovForecast`) | `MTG_DUEL_WINDOW_POOL` sized per move, leaves on lanes in the viewer | leaf shares cut (exists); the pass option is always a leaf |

Later decisions of the same turn (a re-solve after a mid-turn draw, main 2) take what the earlier ones left, with a floor
of one decision's stage 1 so a re-solve is never starved. An early exit returns its budget to the move.

### 3.4 Early exits allowed by the rulings

| exit | class | status |
|---|---|---|
| every world proposes the same plan: no stage 2 | exists (sound: the vote cannot pick another plan) | 37% of decisions |
| the sound bound (a candidate that cannot beat the leader stops scoring) | exists | |
| super-majority shortcut (K-1 agree, the dissenter found no win with every plan and the idle pass at its root) | USER OK'd the idea (item 13); `MTG_NCK_SUPERMAJ` default OFF until its A/B | set7-10: 28 of 3,696 decisions, same plan kept in 24, same worlds won in 4 |
| completeness rounds only while no scored candidate wins every world | `MTG_NCK_COMPLETE_GATE`, inert at unlimited budget | vGATE arm: -3% game CPU (24 paired deals) |
| a forced move (the root has exactly one legal option, the idle pass included) skips the vote | sound identity fold; NOT built (I8) | frequency unmeasured; the MBurn loop votes were `<pass>`-only in 3 of 4 cases |
| an identical decision already taken in this move | lossless memo (I2) | the MBurn loop |

Not allowed: fewer than 8 worlds; fewer or shorter forecasts; refusing counterfactual games; dropping the idle pass; ending
stage 1 early because the first worlds agree.

### 3.5 Where the 60 s ceiling binds, in order

1. Optional vote work (rounds, re-scores, death rank) is declined.
2. Stage-2 cells stop deepening at their share.
3. World searches stop deepening at their share (their counterfactual reads count against it).
4. The escalation's per-world share shrinks (the escalation itself stays).

Never: main forecasts, counterfactual games a scored line reads, K < 8, the idle pass. Each bind prints the existing
`[budget-bind]` line plus one `[move-bind] job= side= round= kind=turn|window cap_ms= spent_ms= phases=<which bound>` per
move, and the viewer marks the move (a small flag in the log pane) so the USER sees which plays were budget-limited. Those
are the prune candidates the USER asked to have flagged.

If the forecasts alone (phase F) exceed the ceiling, the ceiling is exceeded and the move is flagged `kind=forecast-over`:
the ruling wins over the ceiling. Today that is 10 turns at the 290 CPU-s reference, 0 at 600.

### 3.6 Wall in the viewer vs CPU in the batch (20 threads)

* Same priced caps in both routes, so the same decisions.
* Batch: one game per worker; the ledger bounds each move's CPU, which bounds the long tail that keeps a 20-worker batch
  running on 1-3 games for hours. Parallel lanes buy nothing in the batch (the workers are already full) and cost CPU
  (prefetched work a search never reads), so the batch keeps them off, as today.
* Viewer: one game, all cores. The critical path of a decision is F/L (prefetched forecasts) + max over worlds of its share
  + stage 2 per world + serial rounds + choosers. With EQUAL fixed world shares the slowest world can no longer be 3x the
  others, which is what holds today's efficiency at 27%. The caps are chosen so the reference critical path is <= 60 s:
  e.g. per move at 8 lanes, F 8 s of wall, W 20 s per world, V 15 s per world, rounds 10 s, choosers 5 s.
* Adaptive K = 16 on 8 lanes is two waves: the escalation slice is sized for that.
* Counterfactual prefetch (I6) moves a world's counterfactual games off its critical path in the viewer without changing
  any result (each game is a pure function of frozen inputs, charged on READ, so whether it was prefetched changes nothing).

## 4. Ideas, ranked by value for the current 5 decks

### I1. Exact per-move measurement in set 12, and the ledger as a shadow (log only)

* **Mechanism:** set `MTG_DUEL_DCOST=1` in the set-12 manifests (exists; log only: it reads the thread CPU clock for the log
  and counts) so every decision prints own / forecast CPU by kind, the vote's cells, rounds, re-scores and combat counts. Add
  `MTG_DUEL_MOVE_SHADOW=1` (new, log only): the ledger of section 3 is armed with its caps but never binds; each move prints
  `[move-shadow] ... would_bind=<phases> priced_ms= cap_ms=`. `duel_move_cost.py` then reports exact per-decision
  distributions and the bind rate at the proposed caps on the real review set, with no play change.
* **Effect:** none on play; it replaces every estimate in section 1 with exact numbers and sizes the caps from data (the
  USER asked for a permissive budget: choose the cap that binds on ~5% of moves, and see which moves those are).
* **Class:** log only. **Files:** the set-12 manifest generator (env), `src/duel/DuelSpeed.h` (shadow flag + ledger
  struct), `src/duel/DuelRunner.cpp` (arm per half-turn / window; print), `src/ai/AIEngine.cpp` TakeTurn (draw per decision).
* **Validation:** digest identity with the flag on vs off on two short repros (log-only contract).
* **Risks:** log volume (~1 line per decision; small).

### I2. The MBurn main-2 re-entry loop, and a lossless in-move decision memo

* **Mechanism (defect):** in 4 S11 half-turns (MBurn the active side, the END_TURN step) the engine runs 54-63 full NC-K
  votes in a row that all play `<pass>` (traces: `S11__Merfolk__MBurn__00_gi11080_duel.json` seq 72: 56 x "all 8 worlds
  proposed the same plan; PLAYED {<pass> dig}", 58 x `[search] B T5 main2 d5 ... chose <pass>`; `S11__Cyclone__MBurn__01_gi11091`
  seq 49: 61 x "vote over 8 worlds ... PLAYED candidate {<pass>}"; `S11__EE__MBurn__01_gi11031` 59 x; `S11__MBurn__EE__01` 54 x).
  Something re-enters main 2 after each pass. What the four turns share is not yet clear: two follow a Light Up the Stage
  exile (cards playable until the next turn), one a Grim Lavamancer activation, one only a land drop; the count (54-63)
  suggests a loop guard near 64. Root cause first (a fix agent with
  one replay, `stop_after_round` at the round). Also: a root whose only option is the idle pass needs no vote (I8).
* **Lossless memo:** within one move, a decision whose complete input (both sides' states, the side's RNG position, the
  installed forecasts' keys) equals one already decided returns the same plan. Each world starts from cleared per-game
  caches (`nck::InstallSample`), so a vote is a pure function of that input: the memo is lossless. Default ON once a unit
  test shows identity.
* **Effect:** those half-turns 148-1,665 s -> one vote each (~3-27 s). 0.7% of set 11's control CPU, but 5 moves over 60 s
  and 100% of their excess; MBurn is the cheapest deck otherwise (turn p50 102 s).
* **Class:** defect fix + lossless memo. **Files:** the executor's main-2 entry (GameEngine / `AIEngine::TakeTurn` callers),
  `src/duel/DuelRunner.cpp` (the END_TURN step); memo in `AIEngine::TakeTurn` keyed by `HalfTurnDigest`-style hashes.
* **Validation:** replay the 4 half-turns; expect one vote and the same END_TURN outcome; digest of the game unchanged
  except the repeated log lines; unit test of the memo (same input -> same plan, different input -> searched).
* **Risks:** the loop may be doing real work (e.g. a mana ability per pass); read the trace before deleting anything.

### I3. The per-move ledger (section 3) in the priced currency

* **Mechanism:** section 3. Builds on what exists: `VotePool` fixed mode (`MTG_NCK_VOTE_POOL(_FIXED)`, `_W0`, `_W0_SHARES`),
  `MTG_DUEL_OUTCOME_POOL`, `MTG_DUEL_WINDOW_POOL`, `MTG_FCAST_CF_CHARGE` + `MTG_FCAST_CPU_PRICE`, `MTG_DUEL_COMBAT_PRICED`.
  New: one move-level allowance above them (today every pool is per decision or per window, and nothing sums across the
  decisions of one turn or the forecasts), the escalation reserve (I5), the CF charge checked before each new game (so one
  world cannot run a chain of counterfactual games past its share), the `[move-bind]` line and the viewer flag.
  `MTG_DUEL_MOVE_LEDGER=1` (DEFAULT OFF), `MTG_DUEL_MOVE_CAP_S` (value, the reference wall in seconds; priced = s x lanes x
  efficiency, constants in the code).
* **Effect:** bounds every move's priced work by construction (except `forecast-over`). At the 290 CPU-s reference it
  would bind on 37% of set-11 turns today (section 2): too many to ship. It becomes permissive only after I2, I6 and the
  identity work (resume, FIT fixes, memo) have landed; the shadow (I1) says when.
* **Class:** budget re-price. Inert at an unlimited budget (no ledger is armed there; every phase's search keeps its
  completeness), deterministic (fixed phase caps, priced counts only), order-independent across lanes.
* **Files:** `src/duel/DuelSpeed.h` (ledger struct beside `VotePool`), `src/duel/DuelRunner.cpp` (arm per half-turn and per
  window; capture into lanes via `ParWorldsCapture`), `src/ai/AIEngine.cpp` (`TakeTurn`: the decision's draw; the vote's
  phase caps read the move ledger instead of `K x budget`), `src/duel/DuelLandForecast.cpp` (the CF charge check before a
  game starts), `src/main.cpp` RunClaudeDuel (viewer flag), `tools/play` (the flag in the log pane).
* **Validation:** (1) identity with the ledger armed at an unreachable cap vs off (digests equal); (2) the cost gate panel
  (cost-ledger section 5b) cut at its rounds, ledger on vs off, same binary, `MTG_PGO=0` both arms: CPU ratio per repro and
  the bind list; (3) a held-out A/B per pairing (both seats), win% not win turn; (4) every bound move of a LOST game
  re-searched at d8 b0 (the "budget may not make a line unfindable" check, and the prune-candidate list).
* **Risks:** the priced currency under-prices lord boards (Merfolk 1.25x) and heavily cut votes (~0.8 s unpriced per cut
  search); the ceiling is then a soft ceiling by that factor. Trip latency: one search overshot its cap 3.4x before it
  unwound (duel-speed5); the per-CF check helps, the pass-level poll does not.

### I4. Equal world shares for the viewer's critical path

* **Mechanism:** part of I3's phase W: world k's stage-1 search gets the same fixed share as every other world (today each
  world search gets a fresh copy of the decision budget AND its own 100-budget priced ceiling, and the slowest world's
  counterfactual chain is the decision's wall).
* **Effect:** in the viewer the decision's wall approaches (forecasts / 8) + one world share + stage 2 / 8 + rounds; from
  today's 27% parallel efficiency toward ~60%, i.e. about 2x on wall at the same CPU. No effect on batch CPU beyond I3's.
* **Class:** re-price (changes which pass each world commits to when its share binds). **Files / validation:** as I3; plus a
  viewer wall measurement on one EE-Stompy and one Cyclone-EE game (lanes 8), sequential vs lanes, digests equal.

### I5. An escalation reserve for adaptive K

* **Mechanism:** when the vote has no reliable consensus (`nck::HasContender`, `MTG_NCK_ADAPT_K`), the 4 (then 8) extra
  worlds and their forecasts draw from a reserve of the move (proposed 25%). When the reserve cannot pay the step at full
  depth, every world of the K' set is re-capped to the smaller share (K' worlds x share <= what is left) instead of
  skipping the escalation: the USER asked for more futures exactly where the decision is not obvious.
* **Effect:** vADK today: +16% game CPU, escalated half-turns 1.94x their twin. With the reserve the escalated move stays
  under the ceiling; the obvious moves (37% all-agree) never touch the reserve and return it.
* **Class:** re-price on top of a USER-directed feature (the escalation itself is `MTG_NCK_ADAPT_K`, default OFF until its
  A/B). **Files:** `src/ai/AIEngine.cpp` (the adaptive step), `src/ai/NcK.h` (`ForecastCount`), the ledger.
* **Validation:** the vADK A/B already in set 11 (ctl vs vADK, 36 jobs each) for win%; then ledger on/off on the escalated
  repros; d8 b0 on bound escalations.

### I6. Counterfactual prefetch in the viewer (identity, wall only)

* **Mechanism:** when a world's search enters a root candidate, start the counterfactual games its first addition /
  removal sets will read on a worker pool (the main-forecast prefetch, `ParWorldsPrefetch`, extended to counterfactual keys
  that are knowable from the root plan: the permanents the plan casts, the land it plays). Charged on READ, never on play,
  so a prefetched game changes nothing. Viewer only (in the batch it would spend CPU on games nobody reads).
* **Effect:** the counterfactual chain (71% of the slow turns' CPU, serial inside one world) leaves the critical path where
  the keys are predictable. Unmeasured: needs the `[duel-dcost] fc_add` games per root candidate (I1) to say what share of
  keys is knowable at the root.
* **Class:** identity (no play change). Incompatible with `MTG_FCAST_AFFORD` (pay on play), which stays OFF.
* **Files:** `src/duel/DuelParWorlds.h`, `src/duel/DuelLandForecast.cpp` (the set-keyed game store), DuelRunner.cpp.
* **Validation:** digest identity sequential vs prefetch on EE T2 of S10r__Cyclone__EE__00; wall per decision.
* **Risks:** memory (each game is a GameState copy plus a search); bound the pool.

### I7. The bind flag and prune-candidate list (log + viewer)

* **Mechanism:** `[move-bind]` (I3) plus a `scripts/duel_move_cost.py --binds` table: per bound move, the phases that bound,
  the deck, the decision, the candidates left unscored. The viewer shows a marker on a budget-limited play.
* **Effect:** turns the ceiling's cuts into the list of prunes to write, which is how the USER asked the budget to work
  ("flag those as potential cases to prune"). **Class:** log only.

### I8. Forced-move fold

* **Mechanism:** a decision root whose complete menu is exactly one option (the idle pass, when nothing else is legal)
  plays it without the K world searches and the vote. The idle pass stays offered (it is the option).
* **Effect:** unmeasured set-wide; in the MBurn loop 3 of 4 cases were `<pass>`-only votes. I1's `[duel-dcost]` plus the
  replay's root-option counts measure it. **Class:** sound identity fold (no other plan exists), default ON with a unit test.
* **Risks:** "one option" must be the engine's complete menu, not a provider-restricted one (a restricted menu of one is
  a provider prune, not a forced move).

## 5. Rollout order

1. I1 (set 12 with `MTG_DUEL_DCOST=1` and the shadow) and I2 (the MBurn loop) now.
2. The identity items already owed by other work: counterfactual resume (`MTG_DUEL_CTR_RESUME` once full identity is shown),
   FIT R carry / cal zero / cal reuse (verify modes in int13k-e), the combat memo, I6, I8.
3. Re-read the shadow: pick the cap that binds on ~5% of moves (USER: "relatively permissive").
4. I3 + I4 + I5 ON at that cap, through the A/B and the d8 b0 recovery check; the USER rules on the default.
5. Tighten toward the 60 s reference as prunes land; the bind list says where.

## 6. Reproduce the numbers

```
python3 scripts/duel_move_cost.py build/scratch/duel/set11 --arm S11,S10r,ctl --by deck,pairing --caps 24,48,130,290 --top 15
python3 scripts/duel_move_cost.py build/scratch/duel/set10 --arm S10 --by deck,pairing --caps 48,130,290
python3 scripts/duel_move_cost.py build/scratch/duel/set11 --by arm          # every AB arm (they replay the same deals)
python3 scripts/duel_move_cost.py build/scratch/duel-speed6/panelS            # a run with [duel-dcost]: exact decisions
```

## 7. Questions for the USER (defaults taken; nothing waits on them)

1. **Which unit do the 5 s median and the 60 s ceiling apply to?** (a) One human WAIT: the AI's whole turn from the human's
   pass until it hands the game back, and each response window separately; or (b) each AI decision point inside its turn
   (a main-1 plan, a re-solve after a draw, main 2). Today the AI turn is p50 191 CPU-s and the decision p50 68 CPU-s, with
   1.6 decisions per turn. **Default: (a)**, the stricter reading of "longer than a minute to make its plays"; the design
   budgets per wait and gives each decision a share.
2. **The reference machine for the ceiling.** Play must be deterministic, so the ceiling is in priced work, not seconds,
   and cannot depend on the core count. Proposed: 60 s on 8 lanes of this container's cores (about 290 CPU-s per AI turn at
   60% parallel efficiency). The same moves then take about as long on the 12-thread laptop and longer on fewer cores.
   **Default: 8 lanes here.**
3. **Is "charge, never refuse" consistent with "rather not cut the counterfactuals in any significant manner"?** Under it
   every counterfactual game a scored line reads is played; the budget only limits how many lines a world explores (its
   depth), because each game it reads is charged at its real cost. The alternative that refuses games
   (`MTG_FCAST_AFFORD`: a line reads as if the counterfactual did not exist) stays OFF. **Default: yes, charge; never
   refuse.**
4. **When the ceiling binds on a non-obvious decision,** keep the extra futures at a smaller per-world depth (default), or
   keep the depth and escalate less? The rulings ask for more futures there and set K >= 8 as a floor but say nothing
   about depth. **Default: keep the futures, shrink the depth.**
