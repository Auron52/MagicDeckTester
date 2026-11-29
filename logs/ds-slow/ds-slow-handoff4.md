# ds-slow handoff 4 (Dragonstorm CPU)

Worktree /workspaces/MagicDeckTester/.claude/worktrees/ds-slow, branch wip/ds-slow. Push ONLY wip/ds-slow; NEVER push
phase-1-2-deck-analyzer (the parent session lands it through the push queue).

## Done
- Rebased onto origin/phase-1-2-deck-analyzer 34ce87f79 (the four landed ds-slow commits dropped out). Full rebuild.
  NOTE the baseline moved with the rebase: repro 223.8G at 08596925e -> 239.3G on 34ce87f79 (61 origin commits).
- **0c4cd8ddf** MTG_UO_DFS_MEMO_NEAREST (default ON, exact): the parked patch, applied as-is plus comment fixes.
  repro 239.3G -> 231.4G (-3.3%), DS200 356.7G -> 348.3G (-2.3%), ZS200 686.5G -> 684.1G; digests identical on/off;
  MTG_UO_DFS_VERIFY=1 0 mismatches (ver.json + repro); full unit suite 4407/4407 PASS on this commit.
- **WIP commit (this handoff's commit)** MTG_UO_RITUAL_BOUND (default ON): `UoRitualBoundShort` at the top of
  `UnlockOrderSearchTree` (TurnSolver.cpp), plus raw-key audits `CardDefinition::uo_bound_member` / `uo_bound_board`
  (CardDatabase.h/.cpp), `TurnSolver::UoRitualBoundShortForTest`, and a unit test in test_dragonstorm_user_order.cpp.
  Mechanism: in the repro every one of the 55,954 enumeration-site any-mode trees FAILS (58% of instructions). The
  proof relaxes the walk to one colourless capital: each cast is a job needing COST (cost floor: EffectiveCost minus
  every member Medallion) and then adding GAIN (burst ceiling: ritual x (splice+1), Rite escalation ceiling, Apex 10).
  Start = floats + UntappedManaUpperBound. The exact greedy for "complete every project" (gain>=cost jobs by cost
  ascending, then the rest by gain descending) failing means no order pays. The full proof is in the code comment.
  - r1 (a GROSS total test, superseded) was exact but inert: repro 231.5G vs 231.4G off. The census that motivated
    it was wrong: it added the outer g_line_unpaid_cost, which the walk does not pay (LineUnpaidCostScope resets it).
  - r2 (schedule, committed): units 145/145 (filtered) PASS; ver.json VERIFY trees=43,081 proved_short=6,089
    violations=0, MTG_UO_DFS_VERIFY mismatches 0. NOT YET MEASURED for instructions.

## Running job (mine, launched before the stop request; let it finish)
- `build/scratch/ds-slow/w4/build_r2.sh`, PID in w4/r2all.pid (724853); it runs w4/chainR2.sh, which writes
  w4/r2_{rep_ver,ds200_ver,zs_ver,rep_on,rep_off,ds200_on,ds200_off,zs_on,zs_off,rep_on_x0}.{DONE,perf,out,err}
  and w4/chainR2.DONE at the end. Binary: build/scratch/ds-slow/ut/bin/mtg_r2. Off arm = MTG_UO_RITUAL_BOUND=0.
  Wait on it with `while kill -0 724853; do sleep 30; done` (run_in_background), never pgrep -f.

## Remaining, in order
1. When chainR2.DONE lands, read: `grep 'uo-ritual-bound\]' w4/r2_*_ver.err` (violations must be 0),
   `grep -c MISMATCH w4/r2_rep_ver.err` (0), instructions from w4/r2_*.perf, digest md5 on vs off (must match).
   Append them to logs/ds-slow/results.txt (the "cut 6" section).
2. Keep MTG_UO_RITUAL_BOUND only if it cuts and is exact. If it is dead (as r1 was), DELETE it (dead-lever rule):
   revert this WIP commit's code and keep the results/notes.
3. If kept: run the full unit suite (`cd build/scratch/ds-slow/ut && bash scripts/box_lane.sh --slots 2 --cap-gb 6 --
   bash scripts/unit_par.sh build/scratch/ds-slow/ut/bin/mtg-test 2`), amend the commit message with the numbers, push
   wip/ds-slow, start the Windows CI watch in the background (`gh run watch <id> --interval 60 --exit-status`).
4. Then re-profile (w4/profcg.sh <bin> <tag> MTG_DECISION_PRICED_X=0) only if the brief still asks for the next cut.
   Profile at 0c4cd8ddf (w4/cg_n1.txt): UnlockOrderSearch (the enumeration any-mode tree, all failing) 57.9%;
   TapForCostDirect 54% (inside it); UoDfsMemo::Find 10.1%; GameState== 9.3%; memmove 8.5%; ArrangeCastOrder 11.8%;
   UnlockPayableOrder (the apply site) 10.1% -> 5.5% after the nearest memo; MergeBreakpointLeftovers 6.2%.

## USER rulings in force (verbatim from the brief)
- NO GREEDY PICK INSIDE THE SEARCH WINDOW. Heuristics may only restrict or order options, in a DecisionProvider.
- "Do nothing more" is always an option at every search root.
- A sound collapse defaults ON; a lossy narrowing needs its A/B; everything must stay findable at unlimited budget.
- "cut CPU": suite headroom never justifies extra CPU.
- Cast order is USER-owned: never change ranks.
- Every default-ON play change gets GT; the parent does that at landing.
- Check every slower game at `--depth 8 --budget-ms 0`.

## Apparatus notes
- Binaries run from build/scratch/ds-slow/ut/bin/ (ut/{src,decks,...} symlink to this worktree, so cards.json resolves
  here). The primary checkout's src tree equals origin's (7ee9d345...), so build/Release binaries are also valid now.
- Scripts: build/scratch/ds-slow/{batch.sh,rep.json,ver.json,ds200.json,zs.json}, w4/{chainN.sh,chainR.sh,chainR2.sh,
  profcg.sh}. Build via flock claude_build.lock + box_lane --slots 2 (see the brief).
