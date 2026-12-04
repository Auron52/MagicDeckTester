# ctrl-keyword-audit handoff

Worktree `.claude/worktrees/ctrl-keyword-audit`, branch `wip/ctrl-keyword-audit` (off `origin/wip/ctrl-doubleblock`
ad3a3cdb3). Push ONLY this branch (never phase-1-2-deck-analyzer, never feature/control-mode). The audit itself, the
fixes, the assumptions and the owed list: `logs/control-mode/ctrl-keyword-audit.md`.

## Done

* e96d6708d: the audit table (204 cards: 18 C-fixed, 22 C-owed, 4 C-other, 132 A, 28 B), the code (Blocking.h/.cpp
  "COMBAT TEXT" block, Combat.cpp FinishBlockStep / SplitAttackerDamage, CardDatabase params + IsBlockingOnlyParamKey),
  16+2 cards.json edits (params + "[CONTROL-MODE BLOCKING (keyword audit 2026-12-04): ...]" notes), 6 unit cases at the
  end of `test/unit/test_ctrl_block.cpp` ("ctrl_block audit: ...").

## Running (detached; never touch build/scratch/control-mode/ee_replay_v4/)

* Build + units: `build/scratch/ctrl-keyword-audit/build.sh` -> markers `build/scratch/ctrl-keyword-audit/build.DONE`
  (rc=), `unit.DONE` ("ctrl rc=", "all rc="); logs build.log, unit_ctrl.log, unit_all.log there.
* Census chain: `build/scratch/ctrl-keyword-audit/census/chain.sh` (log census/chain.log). v4 halves start at once
  (frozen binary + frozen cards.json); the audit binary's halves start after build + units pass, copying
  `build/Release/mtg` -> census/mtg.new and the worktree cards.json -> census/cards.new.json. Runs:
  census/run_{v4,new}_{A,B}/ (DONE with rc=). Final markers census/chain.DONE or census/chain.STOPPED (reason).
  Manifest: census/manifest_{A,B}.json from census/prep.py (CENSUS_SEEDS=6 CENSUS_EE_GAMES=14): 869 arm (a) cell jobs
  (2304 games; decks auras, bruna, alchemist, elves, minotaur, gods, beasts, pd, kittyv3, colossus, knights,
  whiteknights, snow) + 53 goldfish identity jobs (GF__ = baseline40-v4 jobs at ctrl_block 0, 3 games; GI__ = arm (a)
  cells with ctrl_block / ctrl_attack removed, 2 games). cells/meta.json maps jobs to cells.

## Remaining, in order

1. If the build or a unit test fails: fix, commit, rerun `build.sh` (detached), then relaunch `census/chain.sh`
   (it re-runs the v4 halves too; to keep finished v4 halves, edit a copy that skips a run whose DONE has rc=0).
2. Goldfish identity: per GF__/GI__ job, the per-game digests in run_v4_* vs run_new_* `.wins` must be identical
   (`<gi> <win_turn> <digest>`). Any difference = a defect (a reader reached without ctrl_block, or a whitelist the new
   keys flipped): root-cause before anything else.
3. E deltas: adapt `build/scratch/ctrl-doubleblock/census/analyze.py` (sibling's; reads cells/meta.json, batch.err via
   scripts/control_gauntlet.py parse_stderr, `.wins`; control_score for E). Per deck: E(new) - E(v4) with the se over
   DISTINCT game pairs (cells share games: count each distinct (deck, EE game, gauntlet seed) pair once). Also count
   per-mechanism events if cheap (regenerates: play events "regenerates"; umbra: "Umbra armor" destroy lines).
4. Write the result into `logs/control-mode/ctrl-keyword-audit.md` (a "Census" section), commit, rebase onto
   origin/wip/ctrl-doubleblock if it moved (never merge), push `wip/ctrl-keyword-audit`.

## USER rulings in force (from the brief, verbatim where quoted)

* "The USER wants correct data." Every gap biases the control score of arms (a)/(b).
* Build/test only through `scripts/box_lane.sh --slots 2` (at most 2 slots). No `timeout`, no `cd X && ...`, no `rm` on
  variable paths, no `pkill -f`. Wait on markers / PIDs with run_in_background waiters.
* Goldfish (ctrl_block == 0) must stay byte-identical to the frozen v4 binary
  `build/frozen/control-mode/1097c7d98be3/mtg`, including with the changed cards.json.
* Census: "a small paired census of arm (a) cells ... v4 vs yours, 2 slots, a few hours at most; report E deltas per
  deck with the per-game-pair se (the sibling found cells share games: count each distinct game pair once)."
* Never block on a question; take a default, state it.

## Status at handoff (2026-12-04 ~01:40 UTC)

* The build had NOT finished: the lane was full (the ctrl-doubleblock agent's build held 2 slots), so the -j2 build was
  at 7/413 objects. Nothing has been compiled or tested yet: expect to fix compile errors first (likely spots: the new
  "COMBAT TEXT" block in Blocking.cpp, `HasType(p, { subtype })`, `d->params.subtypes_affected` / `lord_excludes_self`
  as CardParams members, the global `DestroyRemoveTogether` / `DestroyFireTogether` called from namespace ctrlblock).
  After a fix: commit, rerun `build/scratch/ctrl-keyword-audit/build.sh` detached (setsid nohup; it clears build.DONE /
  unit.DONE), and check that census/chain.sh is still waiting on unit.DONE (it is, unless it STOPPED on a failed build:
  then relaunch it).
* The v4 census halves were queued in the lane behind the builds (census/chain.log).
* Perf note for review: `SurvivesCombatDeath` (called by NeedToKill / FactOf for every blocker-attacker pair) scans the
  battlefield a few times with card lookups; fine for the census, worth a cheap per-RulePlan memo if the replay's
  combat cost moves.

* UPDATE: the build FINISHED clean (build.DONE rc=0, no compile errors). The unit tests then started (build.sh -> unit.DONE); census/chain.sh waits on unit.DONE. Step 1 of "Remaining" applies only if unit.DONE shows a non-zero rc.

## UPDATE 2026-12-04 16:45 UTC (successor)

* Steps 1-3 DONE: units passed; census finished; goldfish identity 119/119; per-deck dK / dE_d written to the
  "Census" section of `ctrl-keyword-audit.md` (scripts + census.txt/json in `logs/control-mode/kwaudit/census/`).
* The census compares v4 vs (gang blocks + rampage + audit). A third ATTRIBUTION arm (base binary
  `build/scratch/ctrl-gang-rootcause/mtg.fix` + v4 cards.json on the 239 moved cells) was launched detached at 16:07
  (`census/run_base.sh`, wrapper PID 863305, marker `census/run_base/DONE`); it was still queued in the lane at 16:45.
  Owed when it lands: `python3 census/attrib.py` and `python3 census/ebase.py` (in build/scratch/ctrl-keyword-audit/),
  then replace the "QUEUED" subsection of the Census section with their tables.
* 19:45 UTC: the attribution arm finished (first launch failed on a manifest bug: skip_games must be absolute game
  indices from game_index; fixed in prep_base.py, run_base_fail1/ kept). Results in the "Attribution arm" subsection.
  Nothing remains on this work item.
