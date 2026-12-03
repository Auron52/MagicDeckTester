# ctrl-doubleblock handoff (2026-12-03, ~19:45 UTC)

Worktree `.claude/worktrees/ctrl-doubleblock`, branch `wip/ctrl-doubleblock` (off origin/feature/control-mode
3ecd4fb5d). Subagents never push phase-1-2-deck-analyzer or feature/control-mode; `wip/ctrl-doubleblock` may be pushed.

## USER question and rulings (verbatim)
* USER: "Are you taking multi-blocks into account?" (parent answered "partly").
* Parent's DEFAULT (USER may amend; a measurement candidate, not adopted): RulePlan step between trades (2) and walls
  (3): per still-unblocked attacker that no single remaining blocker kills, sets of remaining untapped legal blockers
  that together kill it, resolved with the real ordering (first/double strike, deathtouch, indestructible, marked
  damage, AssignAttackerDamage's split, trample excess to the player); block when value of the defender's creatures
  that die <= attacker's value; least value lost, then smallest total value; attackers in descending value order.
  Threatened() also true when such a qualifying set exists. Gated on ctrl_block != 0; goldfish byte-identical.
* USER ruling (verbatim, 2026-12-03): "Because sometimes multi-blocking to kill something is the best move.
  Particularly if you have smaller creatures than the opponent." Parent amendment: generalise to k blockers (smallest
  k that kills first; then least value lost, then smallest total value; same even-or-better gate), cap the search
  (k <= 4 or a node limit) and state it; Threatened() uses the same k-blocker test; unit tests for three 1/1s vs 3/3 and
  a loss-gate refusal.
* USER follow-up (verbatim): "For a deck like enchanted evening this is unlikely to matter much, except potentially in
  terms of the spirits we get given and such. But this is important for other decks." So: a GENERAL capability,
  validated mainly by unit tests; no EE arm rerun. Census: arm (a) cells of Hinata (Forbidden Orchard spirits),
  Creature Giving, Stuffy Doll + a small random control sample; how often a multi-block fires and the E movement.

## Done (commits on wip/ctrl-doubleblock)
* `04a88b100` (PUSHED): gang blocks. `ctrlblock::ResolveBlock` (combat-core ordering), `BestGang` (k = 2..4,
  identical-facts classes folded, kGangNodeLimit 1024 resolved sets per attacker per call, power upper-bound prune),
  RulePlan step 2b, Threatened() gang half, HoldBackAttacker pre-pump shortcut asks the gang half UNGATED (killability
  is monotone in a pump, the value gate is not), ProjectCombat resolves multi-blocks with ResolveBlock, `[ctrl-inject]`
  block line gains `multi`. 11 unit cases (incl. 2,000 random gangs cross-checked against ResolveCombatDamage).
  Build + units: ctrl_block 50/50 cases, full suite 4,424/4,424 PASS.
* `90b03b00b` (NOT pushed yet; push it): Threatened() gang half only where no single legal blocker would take the
  attacker in steps 1-2 (the literal test held Stuffy's 1/1 Nomads en-Kor because two 1/1s "threatened" it, while
  the rule single-trades). +1 unit case. Doc addendum "Gang blocks" at the end of design 5.6.1 (both commits).
  Builds/tests are running in chain2 (below).

## Running (all mine, small lane)
* `build/scratch/ctrl-doubleblock/chain2.sh` (log `chain2.log`): waits for the running Release build (`build.sh`,
  full ~400-step rebuild on 2 slots: the engine fingerprint rebuilds everything; ~3 h; marker `build.DONE`), then
  ctrl_block unit tests (`unit_ctrl2.log`) + full suite (`unit_all2.log`), copies the binary to `census/mtg.new`,
  runs the census halves A and B (`census/manifest_new_{A,B}.json`, 2 lane slots each, `census/run_new_{A,B}/`, DONE
  per half), merges into `census/run_new/` (FINISHED), runs `census/analyze.py` -> `census/census.txt`,
  `census/census.json`, `census/analyze.log`. Markers: `build/scratch/ctrl-doubleblock/chain2.DONE` or
  `chain2.STOPPED` (reason inside). Expected: build ~22:30 UTC, census ~3-4 h after, so ~02:00 UTC.
  Wait with a run_in_background `until [ -f .../chain2.DONE ] || [ -f .../chain2.STOPPED ]; do sleep 60; done`.

## Census design
* Cells: `control_replay.py make` into an EMPTY scratch mapping dir with the v4 freeze (`census/map_v4`), arm (a)
  flags (`--ctrl-block rule --ctrl-attack hold --cap none`, bodies schedule v4, `--no-without`), 60 EE games
  (`census/subset.json`, random.Random(20261203)), `--gauntlet-seeds 10`, decks hinata, creature_giving, stuffy +
  controls stompy, burn, antilife (random.Random(20261203)). 5,591 cells. Plus goldfish identity jobs (ctrl_block 0):
  the 65 baseline40-v4 jobs at 3 games + 40 arm-(a) cells with ctrl_block/ctrl_attack removed at 2 games (275 games).
* v4 run DONE (`census/run_v4`, frozen v4 PGO binary, 13:34-18:04 UTC, all 5,866 games).
* The gang binary (Release, no PGO) costs ~2x the PGO+LTO v4 binary per game (controlled test, identical units and
  digests; perf: blocking code < 1% of the profile, so the change itself is not the cost). So the new run replays
  Hinata on only the first 20 of the 60 EE games (`census/subset20.json`, 692 cells); every other deck on all 60.
* analyze.py: goldfish identity (digests), per-deck cells / moved / gang combats / holds / first-divergence kind / dK
  (kill round, unwon = 16) with se, then E via ingest (v4 normal; new `--allow-stale` into `census/map_new`) +
  assemble per group (hinata with subset20; the rest with subset) and control_score.score_game, H 12, chain and
  prefix forms, dE_d per deck paired by EE game with se.

## Measurements so far
* LITERAL threat variant (commit 04a88b100, binary `census/literal/mtg.literal`), partial (stopped): Hinata 541 cells,
  0 moved, 0 gang combats in 5,448 real-game combats; Stuffy 220 cells, 129 moved (first divergence: 81 hold-back,
  2 block, 46 no ctrl line), 1 gang combat, holds 293 (v4) -> 399, dK -0.695 (se 0.147) (the gauntlet killed faster).
  Goldfish identity on the GF/GI jobs it finished: identical.
* No numbers yet for the fixed binary.

## Remaining, in order
1. Wait for chain2. On STOPPED: fix and re-run the failed stage. A build/unit failure means 90b03b00b is wrong; the
   new unit case "no threat where the rule would trade one-on-one" is the likely one to check.
2. Push wip/ctrl-doubleblock (90b03b00b + anything after).
3. Read `census/census.txt`. Write `logs/control-mode/ctrl-doubleblock.md` in the worktree (findings + census;
   `git add -f`, logs/ is ignored) and add the census numbers to the "Gang blocks" addendum in
   docs/design/control-scoring-mode.md (end of 5.6.1). Commit, push the wip branch.
4. Report to the parent: commits; the rule as built; unit results; census (gang combats per combat, hold-back changes,
   dK per deck, dE_d with se, the full-gauntlet E scaling); goldfish identity; the literal-test finding and fix; open
   USER question: a gang that loses some of its blockers (lost <= attacker value) still threatens, while a single
   trade does not. Should a gang threaten only when it loses nothing?
