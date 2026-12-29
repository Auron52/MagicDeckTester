# int12 integration record (wip/ctl-int12)

Integrator: int12 agent, 2026-12-28. Base: 4ed09bb76 (= origin/wip/duel-fetchfix, built as int12a, unit tests 6175/6175).
Worktree `.claude/worktrees/ctl-int11`, branch `wip/ctl-int12` (ctl-int11's history untouched). Every source branch
arrived UNBUILT (inference-only agents); this branch is where they are compiled and unit-tested, in one build.

## 1. Picks

Containment was checked with `git cherry` against the merge base first: nothing was already contained.

| order | source branch | source commit(s) | int12 commit(s) | notes |
|---|---|---|---|---|
| 1 | wip/s7fix-exec | 657b1b93a 6acfdb59c 2a7fdfb8e 4ea0529c7 ebab950ee | ee82fd54a e8d0f8857 53dce2808 2d25883c6 2fdede978 | clean |
| 2 | wip/s7fix-burn | 156e4557e | f0fbd4973 | clean (CMakeLists auto-merged) |
| 3 | wip/s7fix-tera | 5e7ba332d | 5c49e2476 | clean |
| 4 | wip/s7fix-cyc | 8658fbb39 | 28ff9e89d | clean |
| 5 | wip/s7fix-vote (final a31bd432e) | a31bd432e | 9b9a71375 | CONFLICT test_duel_nck.cpp (2.1) |
| 6 | wip/duel-deathrank | 878de135e e7bc7fbaa bdbe34546 fbc48a79c 145d87853 a11da8abc | 8f3aa7384 5853beefb 5a2076636 b07b54a7f e0adfb710 cddfd98d0 | CONFLICTS (2.2-2.5) |
| 7 | wip/duel-ahprune | 61dc2f1a3 4c88cb928 be60f8c6a 6057a8d23 c1d768da9 217686f08 13ccc5741 | 9a1cf9b7d 585823178 f1298aae1 18e4ba3ee ed3accee4 85ec0320b 70c129743 | CONFLICTS (2.6-2.8) |
| 7a | (int12, parent ruling) | -- | fe130c9ba | NC-K exact-tie order, first version (land first; superseded) |
| 7b | (int12, parent correction) | -- | e16d3273f | NC-K exact-tie order: DR first (sec. 3) |

## 2. Conflict resolutions

2.1 **test_duel_nck.cpp (vote)**: cyc's two new cases (K-sample resolution pick, wave measured ties) and vote's two
new cases (dropped / wasted-life tie, deciding-cell re-score) were appended at the same place. Kept all four.

2.2 **HeuristicArm.h + TurnSolver.cpp (878de135e, DR default ON)**: the combined tree had grown the slot list
(EE_WAVE_RESERVE_AHEAD .. DUEL_LAND_NEED) after DUEL_DEATH_RANK; kept that list and took deathrank's DEFAULT ON comment
on the DUEL_DEATH_RANK line. TurnSolver SimulateToEnd: kept the combined tree's `leafeval::WinProbOn(state) || (...)`
condition and changed only the env read to `EnvOn("MTG_DUEL_DEATH_RANK", true)`.

2.3 **bdbe34546 (DR death-turn tie-break + MTG_NCK_RESCORE_OWN)** against the combined tree's restructured NC-K score
loop (the sound bound `MTG_NCK_BOUND`, the hoisted `eval` / `take_line`, vote's `MTG_NCK_RESCORE_NW`):
- NcK.h: kept the combined tree's EnvFlags / OpponentDiscard includes (deathrank's side had none).
- AIEngine: counters `drtie`, `drm` added beside `n_bound`, `n_rescored`. The RESCORE_OWN lever is declared after the
  hoisted `eval`; in the bound structure it acts on the own-proposal loop (`for (c ...; c < n && !rescore_own; ...)`),
  so with the lever on each sample's own proposal is scored by `eval` like every rival. The summary line carries both
  sides' fields (`drtie= drm= ... bound= rescored=`), and the combined tree's replay vote record (fd_rec) is kept.
- TurnSolver: both static_asserts kept (win-probability keys and the death-turn mirror); the SWL root filter's
  "admitted nothing" early return placed before BackTierBehindIdlePass; `swl_root_died` set inside the combined tree's
  WINPROB plateau-sink branch of the next-turn death.
- HeuristicArm: NCK_RESCORE_OWN appended after DUEL_LAND_NEED in the enum and the name table.
- test_duel_nck.cpp: the vote/bound cases and deathrank's two cases appended together.

2.4 **fbc48a79c (MTG_NCK_COMMON_FIDELITY)** against the bound structure: the `fdepth` record is written in the
own-proposal loop and in `eval` (t_fit_depth reset before, read after the restricted search). The fidelity re-score
runs after the completeness rounds and BEFORE vote's deciding-cell re-score (depth first, then the deciding no-win
cells). It skips cells the sound bound never scored and bound-dropped candidates (`bounded[c] || !known[c][k]`: the
aggregate drops those anyway), and a re-score that yields the candidate's first line goes through `take_line`. Summary
line: `fid=` added.

2.5 **HeuristicArm (NCK_COMMON_FIDELITY)** auto-merged after NCK_RESCORE_OWN; enum and name table re-checked in order.

2.6 **61dc2f1a3 (ATTACK_HOLD default ON)**: HeuristicArm slot list conflict; kept the combined list and took the
DEFAULT ON comment on DUEL_ATTACK_HOLD. The env read (`DuelDefenderModel.cpp`) merged clean as `EnvOn("MTG_DUEL_ATTACK_HOLD", true)`.

2.7 **4c88cb928 (AH prune levers)**: the four new slots (DUEL_AH_PRUNE_CHUMP, _SAFE, _THREAT_FIRST, _ROOT_ONLY) appended
after NCK_COMMON_FIDELITY in both lists; its stale DUEL_DEATH_RANK "DEFAULT OFF" line dropped (the ON line stays).

2.8 **c1d768da9 (AH trace real=1)**: DuelSplit.inc Half(): kept the combined tree's AlignOpponentHandToForecast call and
added `dueldef::t_ah_real = &X.st` before RunDuelTurn (reset after it merged clean).

## 3. The NC-K exact-tie order (fe130c9ba then e16d3273f, the parent's ruling for int12)

Final order of `nck::Pick`, after (1) samples won and (2) summed win turn:

1. **DR death turn** (`surv`, the later death in the samples not won; `MTG_DUEL_DEATH_RANK`). A death turn is a
   valuation difference, not an order among equals (deathrank's design, confirmed by the parent);
2. **land key** (`tie`, LandTieKey; `MTG_NCK_LAND_TIE`);
3. **dropped cast** (`cost` bit 2; `MTG_NCK_DROPPED_LOSES_TIE`);
4. **wasted life** (`cost` bit 1; `MTG_NCK_WASTED_LIFE_TIE`);
5. **candidate order** (sample 0's answer first).

Vote had folded land + drop + waste into one `tie` key (`CostTieKey(land, ...)`), and deathrank ranked the death turn
above every tie key. `Pick` now takes a separate `cost` vector. AIEngine puts the land key alone in `tie` and
`CostTieKey(0, dropped, wasted)` in `cost`. `MTG_NCK_VALUE_TIE` (default OFF) ranks the cost key, so it sits after all
four. fe130c9ba first put the land key above DR. On the parent's correction, e16d3273f moved DR first and restored
deathrank's test ("sits ABOVE the land-drop order"). The cost cases added to that test stay.

## 4. New flags and defaults (from each source doc)

| flag | default | source | kind |
|---|---|---|---|
| (exec) unpaid cast is a drop + drop re-solve (`ExecDropResolve.h`) | ON, no flag | s7fix-exec | executor completeness fix |
| (exec) Enchant Forest Aura SBA at type change (CR 704.5m) | ON, no flag | s7fix-exec | rules fix |
| (exec) fading / Wave upkeep log lines | ON, no flag | s7fix-exec | log only |
| (burn) combat-window lord / Phantasmal Image targets | ON, no flag | s7fix-burn | provider prune completeness fix |
| `MTG_DUEL_VIAL_AMBUSH` | OFF | s7fix-burn | lossy attack-policy model, USER's call after an A/B |
| (tera) TeraMenuPrune widened vs fast decks, menu slots min(3, margin) | ON, no new flag (under `MTG_DUEL_TERA_PRUNE`) | s7fix-tera | widens a USER-agreed prune |
| `MTG_DUEL_DEF_HAND_FOV` | ON | s7fix-tera | defender's sampled Force of Vigor (model fix); =0 control arm |
| `MTG_WAVE_MEASURED_TIE` | ON | s7fix-cyc | wave tie-order correctness fix |
| `MTG_DUEL_CHOOSER_K` | ON | s7fix-cyc | K-sample resolution chooser (win-probability rule) |
| `MTG_FS_DROPPED_LOSES_TIE` | ON | s7fix-vote | FSLineWin pass-root tie order |
| `MTG_NCK_DROPPED_LOSES_TIE` | ON | s7fix-vote | vote exact-tie order |
| `MTG_NCK_WASTED_LIFE_TIE` | ON | s7fix-vote | vote exact-tie order |
| `MTG_NCK_RESCORE_NW` (+ `_MULT` 4, `_CELLS` 2) | ON | s7fix-vote | deciding no-win cell re-score |
| `MTG_DUEL_DEATH_RANK` | **ON** (was OFF in the combined tree) | duel-deathrank 878de135e | USER D-7 2026-12-26 |
| `MTG_NCK_RESCORE_OWN` | OFF | duel-deathrank | proposal, USER's call |
| `MTG_NCK_COMMON_FIDELITY` | OFF | duel-deathrank | proposal, USER's call (~2.9x K-stage cost) |
| `MTG_DUEL_ATTACK_HOLD` | **ON** (was OFF in the combined tree) | duel-ahprune 61dc2f1a3 | USER D-6 2026-12-26 |
| `MTG_DUEL_AH_PRUNE_CHUMP` / `_SAFE` / `_ROOT_ONLY` | OFF | duel-ahprune | lossy prunes: A/B + USER |
| `MTG_DUEL_AH_THREAT_FIRST` | OFF | duel-ahprune | heuristic order: A/B + USER |
| `MTG_DUEL_AH_TRACE` | OFF | duel-ahprune | print only |

Defaults confirmed in the tree: `EnvOn("MTG_DUEL_DEATH_RANK", true)` (TurnSolver.cpp x2, AIEngine.cpp) and
`EnvOn("MTG_DUEL_ATTACK_HOLD", true)` (DuelDefenderModel.cpp); no OFF read of either remains.

## 5. Syntax check and build

- Syntax check (`g++ -fsyntax-only`, ctl-int11 Release flags; script `build/scratch/duel/int12_syntax.py`): all 17
  changed .cpp / test files passed at fe130c9ba, and AIEngine.cpp and test_duel_nck.cpp passed again at e16d3273f. The
  348-TU dependent sweep was stopped. The header diffs only add code or add parameters with defaults (GameLogger
  `log_targets` / `display_paid`, `SearchLine::root_*`, AIEngine members, the HeuristicArm slot appends), so the
  build is the full check for the dependents.

| tag | tip | result |
|---|---|---|
| int12b | fe130c9ba | ABORTED at 7/670 (jobs=4): tie order corrected, burst killed by PID, its ninja/cc1plus killed |
| int12c | e16d3273f | build OK; unit 6198/6199: `duel NC K: the sound bound drops only candidates that can never be picked` FAILED (2 of 4000 random tables) -- real defect: deathrank put Agg::surv into nck::Better and CannotBeat compared the leader against BestCase (surv 0), so exact (1)(2) ties were cut before the DR/land/cost keys. Fixed 637915d5e (BetterOnWinTurns) |
| int12d | 637915d5e (+ s7fix-ee d69294b60) | GREEN: build OK, unit 6202/6202. Binary build/scratch/land1228/bin/mtg.int12d; frozen in build/scratch/duel/int12_rep (28-game repro batch, prio 2026-12-29 01:50Z) |
