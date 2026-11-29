# ds-slow handoff 2 (Dragonstorm CPU after 945228291)

Worktree /workspaces/MagicDeckTester/.claude/worktrees/ds-slow, branch wip/ds-slow. Push ONLY wip/ds-slow; NEVER push
phase-1-2-deck-analyzer (the parent session lands it through the push queue).

## Done
- cd9a5e0b1 (previous agent): MTG_UO_DFS_REDUCER -- reducer lines into the unlock-order tree.
- 06d80ad38 (this agent, pushed):
  - MTG_UO_DFS_MEMO (default ON, exact): transposition memo over the ANY-mode tree's nodes (enumeration site).
    Key = board (complete boardid::BoardsEqual) + g_line_unpaid_cost + placed mask, only nodes with no pending
    unlock; floor-0 nodes probed but never stored unless include_given. Nearest mode (apply site) not memoised.
  - MTG_UO_DFS_WIDE (default ON, exact): >7-cast lines walk the old single-move candidate list as a restricted trie
    (UnlockOrderDfs::cands, up to kMaxCasts=16); memo entries there also match the candidate suffix list; the fold
    site walks the ETB order whenever n>7.
  - MTG_UO_DFS_REDUCER extended to Patrician Geist lines (argument in the code comment; Spirits 100 games have 0
    unlock-order searches, so it is unexercised).
  - Test hook TurnSolver::UnlockOrderAnyTreeForTest (+ by_order reference); new unit case in
    test/unit/test_dragonstorm_user_order.cpp. MTG_UO_STATS: memo probes/hits per cast count; "apply-given" counter.
- Supply bound (task cut 2) NOT shipped: UntappedManaUpperBound / PaymentManaCovers is only a SINGLE-payment proof;
  a multi-step "no order can fund it" bound needs every source's yield to be non-increasing across walk steps (joins,
  devotion, scaled lands, storage, on-demand cracks...). Not provable without a full payer audit, so per the brief it
  is not shipped.

## Measurements (instructions:u, perf stat, MTG_PGO=0, --threads 2; all in logs/ds-slow/results.txt)
| run | off (MEMO=0 WIDE=0 = cd9a5e0b1) | on | pre-945228291 |
|---|---|---|---|
| repro s5410011 gi11 | 468.3G | 257.8G (memo only 292.0G, wide only 459.0G) | 83.7G |
| repro, MTG_DECISION_PRICED_X=0 | 436.1G | 174.8G (byte-identical, 27,703 units both) | - |
| Dragonstorm 200 (gi 0-199) | 583.4G | 365.6G (-37%) | 181.3G |
| Zombies+Shadowborn 200 | 678.9G | 678.0G | - |
All digests identical on vs off; units differ only in ds_o0 (88,971 -> 97,253) and the repro (30,614 -> 38,896):
the priced decision ceiling counts walk payments. No slower game exists (play identical), so no d8 b0 check needed.
VERIFY (MTG_UO_DFS_VERIFY=1): 0 mismatches -- ver.json 43,068 tree searches; repro 36,245; Spirits sp.json none.
Unit: `mtg-test -tc="*nlock-order*,*Dragonstorm*"` 77/77 pass with defaults and with MEMO/WIDE/REDUCER all =0.

## Where the repro's cost is now (perf --call-graph dwarf, instructions, repro at PRICED_X=0, mtg_m3)
- UnlockOrderSearchTree (enumeration site, SubsetPayableSequentialTail): 67.6% inclusive.
- UoDfsMemo::Find 21.1% inclusive -- GameState== 20.6%, Library== 12.7%, Card== 13.5%, ManaCost== 8.4%: the
  memo's complete board compare is dominated by comparing the LIBRARY card by card on every hit.
- ApplyPlanDirect 19.3%; OrderPaysSequentially 11.8%; DragonstormProvider::ArrangeCastOrder 10.4%;
  UnlockPayableOrder 8.9% (apply site; its given-order walk itself is cheap: 13,891 walks, ~0.6 Gcyc).

## Remaining, in order
1. Run the FULL mtg-test suite on 06d80ad38 (not yet run; only the 77-case subset). Lane, --slots 2:
   `UNIT_PAR_DIR=<scratch> bash scripts/unit_par.sh build/Release/mtg-test 2` (build mtg-test first; build/Release
   in this worktree already holds the m2 mtg-test, and m3 only added a stats counter).
2. Cheapen the memo's equality, keeping it COMPLETE: e.g. a Library mutation stamp/origin id (equal stamps from one
   root => equal contents, every mutator bumps it), or prove the walk never mutates library/hand and compare those
   once against the search root. Expect ~15-20% of the repro.
3. Then re-profile: ApplyPlanDirect / ArrangeCastOrder / OrderPaysSequentially are the next blocks.
4. Windows CI watch after the parent lands (no CI was started for wip/ds-slow by this agent).

## USER rulings in force (verbatim from the brief)
- NO GREEDY PICK INSIDE THE SEARCH WINDOW. Heuristics may only restrict or order options, in a DecisionProvider.
- "Do nothing more" is always an option at every search root.
- A sound collapse defaults ON; a lossy narrowing needs its A/B; everything must stay findable at unlimited budget.
- "cut CPU": suite headroom never justifies extra CPU.
- Cast order is USER-owned: never change ranks.
- Every default-ON play change gets GT; the parent does that at landing.
- Check every slower game at `--depth 8 --budget-ms 0`.

## Jobs
None running. Scratch: /workspaces/MagicDeckTester/build/scratch/ds-slow/w2/ (binaries ../bin/mtg_m1, mtg_m2,
mtg_m3, mtg-test-m2; chainB.sh = the full measurement chain; profcg.sh = the call-graph profile).
