# Search-informed demand (step 3): handoff (2026-12-26)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/search-demand`, branch `wip/search-informed-demand-20261226`
(pushed; NOT landed; never push `phase-1-2-deck-analyzer`, never use push_queue.py).
Design: `docs/design/search-informed-demand-2026-12-26.md`. Report: `logs/partial-line/search-demand-report.md`.

## Done (commits)
* `86aabb5b5` prototype p2: NC collection in `ReshuffleAvgChoosePlan`, bind around `apply_plan("nc")`, viewer
  `rest=search` token -> `searchrest::ComputeForSegment`, items c/l/y/a/k, `MTG_SEARCH_DEMAND_RETIRE` arm, census trace.
* `38e6b259a` p3: viewer segment worlds budgeted (UnbudgetedPlayScope(false) + DecisionBudgetScope); doc census.
* (this commit) report + handoff.
* Binaries (build volume): `build/scratch/search-demand/mtg.head` (5066130b0), `mtg.p1`, `mtg.p2` (86aabb5b5), `mtg.p3` (38e6b259a).
* Identity: non-NC 12 decks x 40 games head vs p2 identical (`ident.head.dig` / `ident.p2.dig`); NC flag-off p1 identical.

## Running (my own experiments; free to kill)
* `ab1` NC A/B batch (PID 1438071, under the big-run lock via chain1.sh PID 1426652): 4,020/4,032 games done; last 12 =
  Green Stompy gi15, Treefolk gi6/gi31 in all 4 arms (long NC tail). Outputs `build/scratch/search-demand/ab1.{out,err,rc,dig,DONE}`.
  When done: `python3 logs/line-payer/arms_compare.py build/scratch/search-demand/ab1` (ignore the `identnc` arm rows);
  compare `identnc__*` digests in ab1.out with `identnc.head.dig` (rename identnc->base) for NC flag-off identity on p2.
* `chain2.sh` (PID 1453151, NOT under the lock: started beside the ab1 tail, 20 workers): `ps_full3` (PS arm, p3) then
  `pr_full3` (human stated rest, p3, flag off: cost baseline + PR identity vs `build/scratch/stated-rest/full4`). ps_full3 is
  stalled at 2,400/5,071 on Blood Sun / Coin Flip / Kitty Equipment (7+ min per task). Kill if it does not move
  (measure_rest parent PID 1453153, its pool workers, then the `mtg.p3 decks/...` children by PID).

## Remaining, in order
1. Finish (a)/(b) numbers when ab1.DONE exists; update the report table (currently 997 paired games: d/r/rd 0 faster, 0 slower).
2. Diagnose the slow PS viewer replays (perf: time in ApplyHumanMenuProof / ApplyPlanDirect payment / LinePayDemandWalk;
   suspect the search-stated items make every menu-proof apply run the stated walk + backtracker). Repro: one Blood Sun task
   via `build/scratch/search-demand/mr_trace.py` with `--only references/Blood_Sun/<ref>` (TRACE_DIR captures engine stderr).
3. Then a full PS run and `compare_rest.py`; and the PS vs PR wall time for the viewer cost.
4. Optional: tutor finds as known items (Maze's End needs the fetched Gruul Guildgate); a unit test for canonical-world order
   independence (needs the mtg-test target).

## Measurements so far
See the report: census (3/425 NC decisions bind items; 0 Treasure/untap/ritual), A/B (0/0 in all arms; arm r moves 4 decks'
digests, no win turn), viewer (0/5 strands fixed by the search-stated rest), CPU (d: noise; r/rd: -3%).

## USER rulings (verbatim, from the brief)
* "The mana system NEVER adds branches." "Yes, and even in the case where the search does inform the mana system the mana system itself is not adding the branches. The search is seeing what it might need and letting the mana system know."
* "Yeah, that case is messy. I don't want searches to generally be a part of the mana engine but, in regular 1v1 or non-clairvoyant play, we could search ahead in multiple possible futures and decide some of the mana decisions based on what they find. So essentially it would not be that the mana system searches, but that the search informs the mana system. In the viewer, its possible we could live with paying the search cost since we don't need it otherwise."
* "True, that's a good point. We could try just doing it without the hold idea first and see if it is sufficient."
* "I don't think this is the same as what I imagined with the "search informs the mana system". In this case there should be a clear winner and a clear loser within the turn. So we don't really need multi-turn search to show us which is better. If the lines change as a result then search would already tell us that and choose the line best suited. The problem you are outlining here is just optimization within the mana system for the current turn and shouldn't really be causing additional branching as a result. Essentially what I'm getting at is that best way to pay turn with plan X is not something that should add branches."
* Non-clairvoyance: "I guess if we roll back and then take the future possibilities into account and choose based on the combination that could work. Otherwise, I'm not so sure." "Though we do have a set of problems that don't require knowing extra information. In that case the rollback would be safe." "But realistically we cannot really look forward and then decide after if we can roll back. We need to make the tricky payment decision before we reveal the new cards." "Even if we are looking at possible futures ahead to do so." "Importantly we cannot look at our actual future first."
* "Essentially partial line payments are all about the viewer or non-clairvoyant turn segments where the system doesn't know what will be played next."
* "I think for 3a we could just use the manual tap ... 1. We should also allow drawing a card when you know what it is ... Essentially anything that gets a known card should be something we can handle in this way. Naturally if you played in 1v1 and the line was interrupted you would get to adjust it."
* "My more than native just means that I was recognizing the lack of convergence under native previously. ... So essentially I want any compromises on performance to be well-used to significantly speed up convergence."
* "Remember that we still need to be careful about the non-clairvoyant case, but otherwise I tend to agree with this route. We can try to see if there is additional headroom to optimize, but I do expect to pay some cost for this no matter what we do and 15% is not totally out of the realm of expectation."
* Adoption bar (USER 11-24): adopt if many decks gain at play settings; slower games are mitigation items; clairvoyant losses (recover under MTG_NC_SEARCH=1) ignored; d0 barely counts.
