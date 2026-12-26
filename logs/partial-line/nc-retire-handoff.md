# NC rung retirement: handoff (2026-12-26)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/nc-retire`, branch `wip/nc-retire-rungs-20261226` (pushed, off
`5066130b0`; do NOT land; never push phase-1-2-deck-analyzer; never use push_queue.py). Report (interim):
`logs/partial-line/nc-retire-report.md`. Builds: `MTG_PGO=0 ./build.sh` (wait ~200 s after edits, 9p lag).

## Done
* `52df21a2f` temporary slot `MTG_NC_RETIRE_RUNGS` (LinePayProbe.cpp `RungsRetired`, HeuristicArm.h) + `logs/partial-line/nc_retire_manifest.py`.
* (d) non-NC identity 12/12; (b) strict reference replay off 480/672/1, on 474/678/1, 0 failures (details in the report).
* Binary: `build/scratch/nc-retire/mtg.ret` (md5 b77f1c3d...), head: `build/scratch/search-demand/mtg.head`.

## Running
* `build/scratch/nc-retire/chain.sh` (bash) -> the NC A/B `mtg.ret --batch ab.json` (156 jobs, 30,432 games incl. identnc),
  outputs `ab.{out,err,dig}`, `chain.DONE` when finished, log `chain.log`. Several hours (estimate 6-8 h). Runs into the
  12:30-20:00 UTC window: the parent should arm a run_in_background waiter on `chain.DONE` and a 2-hourly session-only
  status timer. Find the PID with `ps -eo pid,args | grep "[m]tg.ret --batch"`.
* Search-demand A/B tail (`build/scratch/search-demand/ab1`, PID 1438071 under flock 1426652): 4,024/4,032; last games are
  Green Stompy gi15 / Treefolk gi6,gi31. When `ab1.DONE` exists, update the (a)/(b) table in
  `.claude/worktrees/search-demand/logs/partial-line/search-demand-report.md` (currently 998 paired: d/r/rd 0/0) and push that branch.
  Its NC flag-off identity on p2 is DONE: 4/4 identical (add that line to the report's identity table).

## Remaining, in order
1. When chain.DONE: arms_compare (above); per-deck faster/slower/net into the report; CPU from the cpu% column; identnc
   digests (rename identnc->base) vs `search-demand/identnc.head.dig` (NC flag-off identity).
2. Every slower game: repro at `--depth 8 --budget-ms 0` with `MTG_NC_SEARCH=1`, both arms (box_lane 2 slots); and
   clairvoyance (does it recover without NC?). Seeds: seed = 9900001 + gi, game_index = gi.
3. If clean: delete the slot (HeuristicArm.h enum + name) and make `RungsRetired()` = `LiveOn()` (the guard term goes; the
   viewer is retired too -- the replay showed no reason to keep its rungs). Check other readers of the rung/guard comments
   (LinePayProbe.h `RungsRetired` doc). Rebuild; re-run non-NC identity (must stay identical) and the strict replay; then
   `test/scenarios` + `./build.sh release -- --target mtg-test` and the full unit run. NC play changes, so smoke/regression GT
   (which run budgeted non-NC) should not move -- confirm with identity rather than tiers.
4. Final report + commit + push the branch.

## USER rulings (verbatim, from the step-3 brief)
* "The mana system NEVER adds branches." "Yes, and even in the case where the search does inform the mana system the mana system itself is not adding the branches. The search is seeing what it might need and letting the mana system know."
* "Remember that we still need to be careful about the non-clairvoyant case, but otherwise I tend to agree with this route. We can try to see if there is additional headroom to optimize, but I do expect to pay some cost for this no matter what we do and 15% is not totally out of the realm of expectation."
* "Essentially partial line payments are all about the viewer or non-clairvoyant turn segments where the system doesn't know what will be played next."
* "But realistically we cannot really look forward and then decide after if we can roll back. We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our actual future first."
* Adoption bar (USER 11-24): adopt if many decks gain at play settings; slower games are mitigation items; clairvoyant losses (recover under MTG_NC_SEARCH=1) ignored; d0 barely counts.
* (All step-3 rulings verbatim: `.claude/worktrees/search-demand/logs/partial-line/search-demand-handoff.md`.)

## Coordinator calls (2026-12-26)
Search-informed demand NOT landed (wip branch, measured result, for 1v1). ShuffleUnseen leaks nothing; not pursued.
Single-plan NC decisions: not pursued. Retirement: held-out NC A/B on every suite deck ~200 games, strict replay
on/off (no reference may stop replaying), CPU, default identity; if clean, make it default by deleting the flag
(unless the viewer needs the rungs for a stated reason), then scenarios + full mtg-test. Report `nc-retire-report.md`.
