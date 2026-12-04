# ctrl-gang-rootcause handoff (2026-12-04 ~01:10 UTC)

Branch `wip/ctrl-doubleblock` (worktree `.claude/worktrees/ctrl-doubleblock`). Task: root-cause the gang-block census
movements (Stuffy Doll wrong direction, Creature Giving hold-backs 206 -> 704), measure the USER's "lossless gang"
question, fix any defect. Findings so far are written up in `logs/control-mode/ctrl-doubleblock.md`, section
"Root cause of the census movements (2026-12-04, ctrl-gang-rootcause)" -- read that first.

## Done (commit: see `git log` -- "ctrl-gang-rootcause: rampage fix, lossless-gang lever, root cause (WIP)")
* Root cause (findings file section above):
  * Stuffy dK -0.077 is NOT significant: cells are copies of a few gauntlet games (923 cells = 303 distinct game
    pairs); cluster-robust se 0.086. dK is dominated by gi 4 (-82, 28 cells, v4 unwon -> new round 13): a search
    butterfly at the gauntlet's own round-7 main 2 (v4 Loran's Escape + Chain Reaction, new Chain Reaction) on a board
    with no creature on either side -- the gauntlet's rollouts play the block rule / hold-back, so leaf values move.
    Traces: `build/scratch/ctrl-gang-rootcause/t1/{v4,new}/stuffy__04bcaf4bc2__c15_gi4.json`.
  * Stuffy E +0.060 is gauntlet game gi 1 round 4 (edecomp: gi 1 alone +0.053): three 1/1 Forbidden Orchard spirits
    are a qualifying gang on Screaming Nemesis (kills all three, lost 6 <= 6, reflect 3 <= stopped 3), so Nemesis is
    threatened and held (`[ctrl-hold] T4 ... threatened 1 ... HOLD`), and with it home the searched Guilty-Conscience
    hold keeps Nomads en-Kor (the Blasphemous Act combo piece) home instead of trading it into a spirit as v4 did.
    Cell f26a291ee8 gi 1: v4 never kills, new kills round 5 (Blasphemous Act through Guilty Conscience). Cell
    9302b2feaf gi 1: same decision, v4 9, new unwon. It is the lossy-gang asymmetry of the USER's open question.
  * Creature Giving: DEFECT. All extra holds are Varchild's War-Riders (107 -> 673) and all 37 gangs were on it; it
    has rampage 1 (CR 702.23) so no gang of 1/1 Survivors can kill it, but Keyword::Rampage was an inert tag. Fixed
    (uncommitted->committed now, NOT yet built/tested): `ctrlblock::RampageOf`, `ApplyRampage` in Combat.cpp after
    InitBlocks, ResolveFacts/ResolveBlock/BestGang with the pump, RulePlan incoming() for gang-blocked tramplers, test
    copy of incoming() in test_ctrl_block.cpp, 2 new unit cases at the end of test_ctrl_block.cpp, Card.h /
    CardDatabase.cpp comments.
  * Lever `MTG_CTRL_GANG_LOSSLESS` (EnvOn, default OFF) in IsThreatenedOn: a gang threatens only if the rule's gang
    (BestGang gated) has lost == 0. Threat test only; the rule still gang-blocks.
  * Noted, not fixed: Umbra armor / Regenerate / Fear are also "inert, opponent never blocks" premises ctrl_block
    breaks (decks listed in the findings); Threatened() over-counts shared blockers across attackers (consist.py:
    Stuffy new 35 of 73 threatened-but-attacking attackers were not blocked at all) -- a USER design question.

## Running (detached, PPID 1)
* `build/scratch/ctrl-gang-rootcause/chain.sh`, PID 622847 (pid file `chain.pid`), log `chain.log`. Stages: Release
  build via box_lane 2 slots (`build.log`, 406 steps, ~3 h from 01:05 UTC) -> ctrl_block units (`unit_ctrl.log`) ->
  full suite (`unit_all.log`) -> copies binary to `mtg.fix` -> two arms concurrently (2 lane slots each):
  `run_lossl` (MTG_CTRL_GANG_LOSSLESS=1; creature_giving + stuffy + stompy cells, `manifest_lossl.json`) and
  `run_fix` (default; creature_giving cells only). Expected ~2 h after the build (about 3.9 + 2.4 cpu-h on 4 cores).
* Markers: `chain.DONE` or `chain.STOPPED` (reason inside); per arm `run_<arm>/DONE` with rc.

## Remaining, in order
1. Wait on chain.DONE (a run_in_background waiter on `kill -0 622847` or the marker). On STOPPED: a build/unit failure
   means the rampage edit is wrong -- read the log, fix, rebuild (`env -C <worktree> ./build.sh release -- --target
   mtg mtg-test` via `scripts/box_lane.sh --slots 2`), re-run the failed stage.
2. `python3 build/scratch/ctrl-gang-rootcause/measure.py` -> `measure.txt` / `measure.json`: per deck and pair
   (cur vs v4, fix vs v4, fix vs cur, lossl vs v4, lossl vs cur, lossl vs fix): cells moved, holds, gangs, dK with
   naive and cluster-robust se, E_d chain/prefix deltas (it ingests/assembles the new arms itself; dry-run on the
   census arms reproduced census.txt exactly). Also `edecomp.py <deck> <resultsA> <resultsB>` for E by gauntlet seed
   and `holds.py <deck> v4=... new=...` per card.
3. Expected: fix vs cur moves only Creature Giving and should take it back toward v4 (War-Riders no longer held/ganged).
   Report lossless numbers vs v4 and vs the current branch; DO NOT adopt (USER decides).
4. Fill the numbers into the findings file (new subsection) and the design addendum "Gang blocks" at the end of 5.6.1
   in `docs/design/control-scoring-mode.md` (add: root cause summary, rampage fix, lossless measurement, the owed
   umbra/regenerate/fear premises, the shared-blocker over-count question). Commit to wip/ctrl-doubleblock and push
   that branch only (never phase-1-2-deck-analyzer or feature/control-mode).
5. Report to the parent: Stuffy mechanism (gi 1 round 4 Nemesis gang hold + gi 4 butterfly, cluster se), Creature
   Giving = rampage defect + fix, lossless numbers, commits, open USER questions (lossless gang; shared-blocker
   over-count; umbra/regenerate/fear owed).

## USER rulings (verbatim, as given in the brief)
* "Because sometimes multi-blocking to kill something is the best move. Particularly if you have smaller creatures
  than the opponent."
* "For a deck like enchanted evening this is unlikely to matter much, except potentially in terms of the spirits we
  get given and such. But this is important for other decks."
* Earlier hold-back rulings in 5.6.1: a blocker that kills nothing threatens nothing; a swarm decides as a group by
  counts (see the doc for the verbatim text, "Step 4 revised").
* Open USER question (verbatim from the brief): "a gang that loses some of its blockers still counts as a threat,
  while a single even trade does not. Should a gang only count as a threat when none of its blockers die?"

## Compute rules (from the brief)
Small lane only (`scripts/box_lane.sh --slots 2`), at most 2 slots per job and 2 jobs at once; the big ee_replay_v4
run owns BOX.lock -- never touch it. No timeout, no `cd X &&`, no rm on variable paths; waiters on pids/markers.

## UPDATE 2026-12-04 ~11:15 UTC: chain DONE, measured
Units ctrl_block 53/53, full 4,427/4,427; both arms rc=0; `measure.py` run -- numbers in the findings file section
"Measurement" and `logs/control-mode/gang-rootcause/measure.txt`. Remaining: step 4 (design-doc addendum in 5.6.1:
root cause summary, rampage fix, lossless numbers, owed umbra/regenerate/fear, shared-blocker over-count question),
then report.
