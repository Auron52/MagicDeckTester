# payer-rank handoff 2 (2026-12-28, ~03:50 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/payer-rank`, branch `wip/payer-rank-20261227` (push only this
branch; subagents never push phase-1-2-deck-analyzer). Report: `logs/payer-rank/report.md` sections 7-8 (new).
Scratch: `/workspaces/MagicDeckTester/build/scratch/payer-rank/`.

## Done

* **1062d5c18** (pushed) -- Oracle reveal points, `MTG_ORACLE_DOM_REVEAL_POINT` (checker-only, DEFAULT ON). Cyclone
  root cause = oracle false positive (hindsight across a mid-line draw: a Bluffs feed made before Ponder/Brainstorm's
  draw and spent on the drawn card). `RevealTrack` (ManaOracle.h) records the board of each apply's first payment
  request after a draw / top-take; `EngineApply` records the engine's (`EngineReal::reveal_pts`); a strictly-dominating
  candidate is replayed (`ReplayScriptRevealPoints`) and must cover the engine (ReachesByTapping, same battlefield,
  library size, draw count) at every reveal point, else it only COVERS. Hooks: `TapForCostSharedCore` (before the
  oracle dispatch) and the two tap-ahead sites in TurnSolver.cpp, both a null-pointer test. Unit test added in
  `test/unit/test_mana_oracle.cpp` ("reveal points record the first payment board after a draw, not after a search").
  Fixes 1 and 2 untouched.
* Play identity (mtg.rb 1f2e7722a vs mtg.rp 1062d5c18; Jumbo, Cyclone, Green Stompy x 20, seed 8700001): digests and
  units IDENTICAL (`rp/id.{old,new}.out`).
* Cyclone census, rule ON (`logs/mana_oracle/pr-rp1-cyc/`): DOMINATED-LAND 931 -> 80 (10 decisions, all with
  `act:Myriad Landscape` after the first reveal); every other class identical to `pr-new-light`'s Cyclone rows.
* Task 2 classification (report section 8): no clean single-payment payer fix among melira_pod, beasts, stompy,
  wellwisher/elves, jumbo, alchemist, five_colour, coin_flip. Beasts' single `{3}` companion payment (Stomping Ground
  under Utopia Sprawls, greedy adds a Forest and floats `{R}`) is a real over-tap whose fix needs a "final payment of
  the line" signal (the line hold omits activations outside a joint prepay) -> written up as an open item, not built.
* No payer change in this round, so no play A/B was owed.

## Update 05:16 UTC

* Windows CI 52213970178 FAILED one assertion: the reveal-point unit test's last CHECK (a bare middle-card erase,
  unshuffled, reads as top-taken through TopTakenSet's wrap test -- by design). Fixed the TEST (the search now ends with
  a shuffle): **4a5ed4198**, pushed. New CI run **52230164584** -- check it (`gh run view 52230164584`).
* Cyclone rule-OFF arm finished: `pr-rp0-cyc` DOMINATED-LAND 931, all other classes equal to `pr-rp1-cyc` (80). In
  the report.
* `ut.sh` (first unit run) compiled the OLD test file and will fail that CHECK; ignore its result. `ut2chain.sh`
  (PID 2325778) waits for `ut.DONE`, then reruns incrementally via box_lane: outputs `ut2.build.log`, `ut2.run.log`,
  marker `ut2.DONE`. DONE: 77/77 passed (111,363 assertions), recorded in the report.

## Running at handoff (all mine)

1. `rp/lane.sh` via box_lane (lane PID 2277341): now in the Cyclone census rule-OFF arm (`pr-rp0-cyc`), marker
   `rp/DONE`, status `rp/status`. When done: compare `logs/mana_oracle/pr-rp0-cyc/flags.jsonl` vs `pr-rp1-cyc` per class
   (expect only DOMINATED-LAND to differ, ~931 -> 80), add the line to report section 7.
2. `ut.sh` via box_lane (PID 2282802; queued, waiting for memory): incremental `mtg-test` build at -j2, then
   `mtg-test -tc="*reveal point*,*oracle*,*refine*"`. Outputs `ut.build.log`, `ut.run.log`, marker `ut.DONE`. Record
   pass/fail in report (section 7 unit test line).
3. `cen/cen2.sh` (PID 2278553), queued under `flock .../line-payer/bigrun.lock` behind step2-walks' ab15 chain (A/B +
   six census runs; may be hours). Full light+heavy census, arms rp1 then rp0 on `mtg.rp`; status `cen/status2`
   (`DONE` line at the end), outputs `logs/mana_oracle/pr-rp{1,0}-{light,heavy}/`. When done: per-class and per-deck
   comparison like `cen/cmp.txt` (rp0 = before, rp1 = after); check NO new flag class, record the DOMINATED-LAND drop.
4. Windows CI for 1062d5c18: run 52213970178, watch log `ci.log` (rc line at end).

## Remaining, in order

1. Collect 1-4 above into report.md (sections 7/4), commit, push the wip branch.
2. Open items (parent/USER, not built): line-doomed victims; scaled producers across casts; Beasts' final-payment
   float (needs an explicit last-payment signal from both apply worlds, lockstep). Cyclone's residual 80 (Landscape
   `{2}` between reveals) unexamined.

## USER rulings carried (verbatim)

* "The mana system NEVER adds branches." "best way to pay turn with plan X is not something that should add branches."
  "the search informs the mana system."
* NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our
  actual future first." "Even if we are looking at possible futures ahead to do so."
* DOMINATED-LIFE / life ranking belongs to another agent (wip/payer-life-20261227) -- do not touch it.
* Context: hand off past ~250K; end 250-350K; never above 400K.
* Box: one big run at a time under `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock`; small jobs
  via `scripts/box_lane.sh --slots 2`; MTG_PGO=0; never pgo; no timeouts; kill by PID only; never touch references/;
  ./build.sh only; wait ~200 s after edits before building.
* Parent: fix 1 (MTG_PAY_REFINE_ATWILL) and fix 2 (MTG_ORACLE_DOM_REVEAL_FLOAT) ADOPTED, landed by the parent -- do not
  rework them. Line-level ranking stays out of scope (written-up open items only).
