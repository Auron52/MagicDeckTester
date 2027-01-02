# s12fix-fullresume handoff (2027-01-02)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/wip-s12fix-fullresume`, branch `wip/s12fix-fullresume`, base
`origin/wip/ctl-int13ke` (f524afc7ec). Full design and record: `logs/duel/s12fix-fullresume.md` (read it first; sections 2-7).
Never touch `.claude/worktrees/ctl-int13k` (a build runs there). Do not build the tree (inference-first brief).

## Done (commits on wip/s12fix-fullresume)

* `c1598cc9ce` code:
  - `TurnSolver::PerGameState` + `SavePerGameState` / `RestorePerGameState` (epoch rebase, monotone) / `PerGameStateBytes`
    (TurnSolver.h next to HybridLearnedState; TurnSolver.cpp just before `MutePinRestoreProbeForTest`).
  - `manaoracle::Save/RestoreRefineMemoPerGame` (ManaOracle.h/.cpp); `RouteMemosSave/RestorePerGame` (DecisionProviders.h/.cpp,
    after `RouteMemosObserverSwap`).
  - `MTG_DUEL_FC_FULL_RESUME` (DEFAULT ON, `FcFullResumeOn` in DuelChannel.h / DuelLandForecast.cpp).
  - DuelRunner.cpp: `fcfull` namespace (process-wide snapshot byte budget `MTG_DUEL_FC_FULL_RESUME_MB` default 1024,
    `[fc-full-resume]` exit line under MTG_DUEL_PRUNE_STATS / MTG_DUEL_CF_TRACE), `FcSnap::pgs`, `CtrResumeOn` default =
    `FcFullResumeOn()`, `t_full_resume_force`, `t_fc_digest_out` test hook; PlayForecast: `full` mode records `record_full` at the
    loop top and at `final_at` with no per-turn clear, restores the state on resume; old scope route unchanged when full is off.
  - The two older test entries (DuelCtrResumeCheckForTest, DuelAddResumeCheckForTest) pin full resume OFF.
  - New test entry `DuelFullResumeCheckForTest` + `test/unit/test_s12fix_fullresume.cpp` (registered in CMakeLists.txt).
* `d342e24efb` record `logs/duel/s12fix-fullresume.md`, repro manifest `logs/duel/s12fix-fullresume/cyc_ee00_r1.json`
  (= s12fix-cf r1), `cmp_scope.py` copy.
* Pushed to origin `wip/s12fix-fullresume` (see the push note at the end).

## Remaining, in order

**UPDATE: item 1 is DONE -- the syntax check finished rc=0, all 6 files OK, 0 errors (record section 6 filled). Start at item 3.**

1. **Syntax check result.** Lane job queued at handoff time: `box_lane.sh` PID **1601347** (wrapper bash PID 1601345), command
   `bash build/scratch/s12fix-fullresume/syntax_run.sh`. DONE marker `build/scratch/s12fix-fullresume/logs/syntax1.DONE`
   (`rc=N`), output `build/scratch/s12fix-fullresume/logs/syntax1.log` (one `OK`/`ERR` line per file), per-file compiler logs in
   `build/scratch/s12fix-fullresume/logs/syntax/`. Files: DuelLandForecast.cpp, ManaOracle.cpp, test_s12fix_fullresume.cpp,
   DuelRunner.cpp, DecisionProviders.cpp, TurnSolver.cpp (in that order; TurnSolver.cpp is huge and last). Script:
   `build/scratch/s12fix-fullresume/syntax.py` (int13kb's with NEW = this worktree; compile db
   `build/wt/ctl-int13k/compile_commands.json`). It was 4th in the lane queue (behind manaland syntax, manaland r32, kb-sb3).
   Wait with a PID/marker waiter (`while [ ! -f .../syntax1.DONE ]; do sleep 30; done`), fix any errors, re-run ONLY the failing
   files through the lane (1 slot, cap 8), then fill record section 6 with the result.
   Things most likely to fail, if anything: aggregate init `new FcSnap{ st, ai, lg, gamework::Used() }` with the non-copyable
   `fcfull::Hold` member (C++20 aggregate; should be fine), copyability of `comboroute::TrialAttempt` / `aaroute::Memo` /
   `EtChainStep`, visibility of `RouteMemosSavePerGame` in TurnSolver.cpp (DecisionProviders.h include), `BpLenMemo()` name scope.
2. Commit + push the fix and the section-6 update.
3. Report to the coordinator: the flag defaults (FULL ON, CTR_RESUME ON with it) are CONDITIONAL on the unit test
   `s12fix-fullresume: an addition game resumed from its parent's snapshot equals the DEFAULT forecast game` passing in the
   parent's build; the repro table (record section 5: arms A default `MTG_DUEL_CTR_RESUME=0`, B defaults, C verify) is the
   parent's confirmation step. If the test fails: flip `FcFullResumeOn` to `EnvOn("MTG_DUEL_FC_FULL_RESUME")` (OFF), which also
   restores CTR_RESUME OFF.
4. Optional follow-ups (record section 3/7): if the repro's `bytes_max` shows multi-MB snapshots, share unchanged maps between a
   game's two snapshots (copy-on-write); a FIT-deck (Merfolk/Cyclone) variant of the full-resume unit test.

## USER rulings given (verbatim)

* "I would rather not cut the counterfactuals in any significant manner."
* On MTG_DUEL_FC_R_CARRY / MTG_FIT_CAL_ZERO / MTG_FIT_CAL_REUSE (and, per the brief, caching/cost levers generally): "If these
  give us the same decisions with less time then sure."
* "We can enable any reuse that is truly lossless and not redoing playouts we have already done is one of those."
  Coordinator's application: if the unit test proves the resumed game identical to the DEFAULT forecast (fingerprint, units and
  digest, additions at rounds 2 and 3), ship the full-resume flag default ON and make MTG_DUEL_CTR_RESUME default ON when full
  resume is on; with full resume off, CTR_RESUME keeps its old per-turn-clear behaviour and stays OFF. The repro
  (S10r__Cyclone__EE__00 EE r1, identical decisions and outputs, fewer units) is the parent's confirmation step. State in the
  record exactly what identity was proven and what was not (record section 7 does).
* From the brief's other rulings (set10/set11 FIX-BRIEF, not specific to this item): early-land thresholds count MANA not lands;
  MTG_DUEL_CF_ALLOW stays OFF.

## Running jobs

* None (the lane syntax check finished: rc=0, all OK).

## Measurements

None executed (no binary contains this code; the int13kd binary lacks it, so no replay was useful). Memory is an estimate only
(record section 3: worst case ~350 MB per snapshot at every cache's cap, expected low MB at forecast budgets; process bound
1024 MB, refusals are result-neutral).
