# Duel replay viewer: handoff (second agent, 2026-12-10 ~01:00 UTC, parent session 9343bb0f)

Worktree `.claude/worktrees/duel-replay`, branch `wip/duel-replay` (pushed), REBASED onto origin/feature/control-mode
`fb4e7cf17` (cand11 landed; its src tree == 6b3f7afb3's, `b72f83dd`). Only the replay commits sit on top.

## USER messages (VERBATIM)

* 2026-12-09: "Another thing I think is necessary before I play games against the engine is a replay viewer that shows
  one card played at a time for 1v1. I would like to evaluate the play of each player before I play against them as we
  need that feedback first."
* 2026-12-09: "The speed should be configurable in case it runs too slowly of course."
* 2026-12-10: "I would like to view a representative sample (maybe 5 games each) of Enchanted Evening vs each matchup we
  can run to start."

Parent rulings: 105 = 21 decks x 5, Breaching out, uniform random from gauntlet_v2/full_manifest.json with a fixed
recorded RNG seed, no win/loss picking; binary = feature/control-mode + logging-only commits; traced set FIRST on the
small lane (`--slots 2 --threads 2`, BOX.lock is the cand11 A/B's until ~10:00 UTC), index while it runs; identity
arms after (lane or BOX.lock). Do NOT push feature/control-mode; never phase-1-2-deck-analyzer.

## Done (this agent)

* `34b6ad128` ForeignSig UB fix (optional<int> to %d; value_or(0)); instrumentation only.
* `6886a8a90` + `e1f82df96` roottrace: `src/ai/RootTrace.h`; outermost SolveWithLookahead on an armed thread records
  its committed pass's candidates (log only, no prune disabled); DuelRunner `DrainSearch` -> `[search]` why lines,
  BUDGETED roots only (unbudgeted outermost solves are playouts/forecasts: smoke had 782 of them vs 3 decisions).
  KNOWN GAP: EE (side A) showed NO budgeted root in the smoke duel -- its turn decision does not go through a budgeted
  SolveWithLookahead root; finding EE's real decision root is the follow-up.
* `05e44cd5d` viewer groups indented why lines; README + duel-references s.10 describe it.
* `ea2a87a38` / `3971aa5d5` `duel_replay.py sample` (rng seed 20261210) + index skips half-written files.
* `4968d805f` CI fix: viewer_reference_backup_check's scratch primary needs duel_replay.js (CI run 48423166904 failed
  section E with MODULE_NOT_FOUND).
* Smoke (pre-rebase binary, same src as now except the budgeted filter): B9__cyclone__e125_g02, 94 steps, checker 0
  errors, 7 notes (DRAW steps mid-resolution show 59 vs 60 cards: a snapshot taken while a card is in flight; benign).
  Server check passes.

## Running

* `build/scratch/duel/replays/chain_set1.sh` (pid in chain_set1.pid) -> `run_set1_R.sh` (lane, 2 slots, set1 traced,
  index every 60 s, marker `set1/R.DONE`) -> `run_set1_ident.sh` (N new-plain + O cand11-plain in the lane side by side,
  then `ident.py R.err N.err O.err > set1/ident.txt`, marker `set1/ident.DONE`).
* CI watch on wip/duel-replay run 48442604873 (log `replays/ci_48442604873.log`).

## Remaining

1. When R.DONE: `python3 test/duel_replay_check.py build/scratch/duel/replays/set1/trace`; report count + per-deck W/L
   (`python3 build/scratch/duel/replays/ident.py set1/R.err set1/R.err` prints the table).
2. When ident.DONE: read set1/ident.txt (expect differences=0); put the numbers into duel-references s.10, commit, push.
3. Report CI per-OS.
