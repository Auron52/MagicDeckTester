# s9fix-suspend: the upkeep suspended-burn / rebound nodes vote over the duel's K samples (2026-12-29)

Branch `wip/s9fix-suspend` off `origin/wip/ctl-int13` (bcd172d3d0). Inference only: no build, no unit run, no game. Every
changed TU was `g++ -fsyntax-only` checked with ctl-int11's Release flags (below). The combined build runs the unit test
and the repro.

## The defect (s9fix-rules item 3, replay 4)

`TurnSolver::ChooseRealResolutionSuspendBurn` (the real upkeep's suspended-burn target node) and
`TurnSolver::ChooseRealResolutionRebound` (the rebound node) inherited the goldfish shape: each option is scored by ONE
`SimulateToEnd` win turn on ONE blind sample, and rank 0 is left only for a strictly earlier win. There is no win
probability and no tie-break. In S9__EE__MBurn__01 seq 42 the single sample's opponent model held back at low life, so
Rift Bolt at EE's face read "no win in 15" (r0=T16) and at Burn's own face T8 (r1=T8), and the Bolt hit Burn. The duel's
own decisions (the main-phase NC-K vote, the outcome / draw-spell choosers, the blocks) score over K joint samples on
win probability with tie-break keys (USER 2026-12-26: optimise win%, not win turn).

## The mechanism of the fix

On a duel side's real turn (`nck::t_k > 1`) both nodes score every option on the side's K joint samples:

* **Samples.** Sample 0 is the node's existing view (`blindsearch::View`, tags "SBRN" / "REBN"). Sample k (1..K-1) is
  built once, on pass 0, with `nck::InstallSample(k)` in force: the REAL state, its unseen library blinded under the
  node's key mixed with k (`Mix(Key(real, tag, true), 0x4B53414D50 + k)`, the main-phase vote's own formula), then the
  other side's hidden cards re-dealt for sample k (`nck::t_view_sample`, W3-LDF). `AIEngine.cpp`
  `ResolutionNodeSampleView`.
* **Scoring.** `TurnSolver.cpp` `ChooseResolutionNodeOverSamples`: for each deepening pass, for each sample (its forecast
  installed), for each option: apply it (the node's own body: `CastOffSuspend` with the rank pinned / `ApplyReboundOption`
  with that sample's own menu entry), finish the arrivals and the upkeep, `SimulateToEnd` with NO cross-rank cut (a later
  win still counts towards samples won), and read the published leaf (`leafeval::t_tb`). An arrival or upkeep that loses
  the game is a death now (survival 0).
* **Pick.** `nck::Pick` (the main vote's aggregate): samples won (win probability inside the horizon), then the summed
  win turn, then the later death on the samples not won (`nck::SurvivalTurn` of the DR / WINPROB leaf key), then sample
  0's graded leaf as a rank (`BlindChooseOutcome`'s last valued key), then the lower rank (rank 0 keeps an exact tie).
* **Machinery reused.** The shape is `AIEngine::BlindChooseOutcome` under `MTG_DUEL_OUTCOME_K` (options applied, each
  valued on the same K samples, `nck::Pick` with survival and a sample-0 tb cost rank); the sample views are the
  main-phase NC-K vote's (`nck::InstallSample`, the key-k blind copy, `nck::t_view_sample`); the per-option evaluation
  and the pass/budget discipline are the node's own (`SimulateToEnd`, `CrossingPassCeiling`, deepest completed pass).
* **Completeness / no greedy.** Every legal option stays an option and is scored on every sample (FixedBurnCandidates
  with `all_legal=true`, so the self target is still searched; the full ReboundMenu). No prune, no self-target rule
  (USER: self-target prunes are for the new control decks only). A sample whose option count differs from sample 0's is
  left out rather than mis-mapped (it cannot happen on a shared board; defensive).
* **Budget.** The K searches charge the node's ONE `DecisionBudget`, as before. Deepening runs pass by pass over all
  samples, so every sample is compared at the same depth; a pass the budget cut short is discarded (pass 0 always
  stands). At an unlimited budget every pass runs on every sample: K times the single-sample work, nothing unfindable.
  One TranspositionTable per sample (the forecasts differ per sample).

## The flag and its slot

* `MTG_DUEL_SUSPEND_KVOTE`, DEFAULT ON (`EnvOn(..., true)`); `=0` restores the single-sample node.
* heurarm slot `DUEL_SUSPEND_KVOTE` (`src/ai/HeuristicArm.h`, last slot), so a per-job A/B can turn it off on one side.
* One reader: `nck::ResolutionNodeK()` (`src/ai/NcK.h`): returns 1 unless `nck::t_k > 1` and the flag/arm is on, else
  `min(t_k, 16)`. `nck::t_k` is > 1 only on a non-clairvoyant duel side's own real turn (DuelRunner sets it around
  `RunDuelTurn`), so goldfish, control, forecast threads and windows keep the old node byte-identical.
* Trace: `MTG_SUSPEND_BURN_NODE_TRACE=1` prints the K line for both nodes:
  `[suspend-burn-node] T3 Rift Bolt width=2 rank=<r> d<sub> K=<S> r0=<per-sample> r1=<per-sample>` and
  `[rebound-node] ...`; a per-sample value is `T<turn>` for a win or `-s<survival turn>` for no win.

## Expected repro

S9__EE__MBurn__01 seq 42 (`build/scratch/s9fix-rules/m_burn.json`, gi 9831; the lane command in s9fix-rules' brief plus
`MTG_SUSPEND_BURN_NODE_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=3`). Before: `[suspend-burn-node] T3 Rift Bolt width=2 rank=1 d4
r0=T16 r1=T8`. After: the line carries `K=8` and per-sample values; the expected pick is rank 0 (EE's face), i.e. the T3
upkeep Rift Bolt deals 3 to EE (15 -> 12). This is an expectation, not a measurement: if the K samples agree with sample
0 (the opponent model holds back at low life on most samples) the vote can still take r1, and then the remaining defect
is the opponent model's hold-or-race choice, not the node.

## What else it changes in the duel

* Every Rift Bolt arrival on Midrange Burn's real turns (4 copies in `decks/Midrange Burn/Midrange Burn.cod`) with two or
  more legal targets: the target is now chosen by the K vote, at K times the node's search work.
* Rebound: no small-set deck holds a rebound card. Of the five small-set decklists (Enchanted Evening, Stompy Surprise,
  Merfolk, Unpredictable Cyclone, Midrange Burn) only Midrange Burn has a suspend card (Rift Bolt) and none has a rebound
  card (Consuming Vapors is the pool's only rebound card). So the rebound half is inert in the small set today.
* Goldfish / control / any K = 1 state: unchanged (the old node's code path is untouched).

## Risk

* Cost per arrival: K (8) samples x options x passes instead of 1 x options x passes, and no cross-rank cut, under the
  SAME single decision budget. At a finite budget that means fewer completed deepening passes (a shallower decision,
  same depth on every sample); at an unlimited budget it is K x the old work. Rift Bolt arrivals are a few per Burn game.
* Each sample install clears the per-game search caches filled under another sample (as every K site does).

## Unit test

`test/unit/test_s9fix_suspend.cpp` (registered next to test_s9fix_vote2.cpp):
1. `nck::ResolutionNodeK`: 1 at t_k 1; K at t_k 8; clamp 16; the heurarm slot off -> 1; the slot's name.
2. Suspended burn, K = 4, opponent at 3: the face rank; samples 1..3 built once each; sample 0 re-installed at the end;
   a sample with a different target list (the Adept gone) is left out; depth 0 -> -1; K = 1 builds no sample and equals
   the old call.
3. Suspended burn, sample 0 at opponent life 20 (no win for any target) and samples 1..3 at 3: the vote takes the face
   (samples won), whatever the face's rank.
4. Rebound (Consuming Vapors), K = 3: a rank inside the menu, samples built once, sample 0 restored; depth 0 -> -1.
No board where one sample prefers the self target and the vote the face was built: in a unit-test goldfish (no
opponent model) a self hit is never better, and building the duel opponent model's hold-back in a unit test was not
cheap. The S9 repro above is that case.

## Syntax checks

`nice -n 19 c++ ... -O3 -DNDEBUG -std=gnu++20 -fsyntax-only` with ctl-int11's Release command (the worktree's `src/` first
on the include path, ctl-int11's generated headers and deps; the test without ctl-int11's PCH), one TU at a time:
`src/ai/AIEngine.cpp` EXIT 0, `src/ai/TurnSolver.cpp` EXIT 0, `test/unit/test_s9fix_suspend.cpp` EXIT 0, no diagnostics.
The headers (`TurnSolver.h`, `NcK.h`, `HeuristicArm.h`) are covered through those TUs. Not built, not run.
