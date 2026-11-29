# ds-slow handoff 3 (Dragonstorm CPU after 945228291)

Worktree /workspaces/MagicDeckTester/.claude/worktrees/ds-slow, branch wip/ds-slow. Push ONLY wip/ds-slow; NEVER push
phase-1-2-deck-analyzer (the parent session lands it through the push queue).

## Done (this agent; commit hash in the git log on wip/ds-slow, "cpu(dragonstorm): library seal ...")
- MTG_LIB_SEAL (default ON, exact): `Library` carries an 8-byte content seal (Library.h, SEAL). Equal nonzero seals
  imply equal libraries, so `Library::operator==` answers `true` without the card walk. Every non-const member clears
  it (mutators AND non-const accessors), copies carry it, a move hands it over and clears the source, and `Seal()`
  mints a never-used value (process-wide atomic). The only caller, SeqWalkFixedOrder, seals its scratch board's three
  libraries right after PayScratch copy-assigned it, and only when the walk feeds the unlock-order memo, so no
  mutable reference into them survives (assignment invalidated them). sizeof(Library) 32 -> 40, Player 216 -> 224,
  GameState 1752 -> 1776 (Dominance.h tripwires updated, classified as "nothing to fold").
  - Every memo hit was sealed (MTG_UO_STATS `sealed=`): repro 1.80M / 1.80M at 7 casts.
  - Units: new "library seal" case in test/unit/test_board_identity.cpp (copy / move / every mutator / restore);
    test_known_library's stale sizeof(Library)==32 check updated to 40.
- Measurement apparatus fix: an exe under build/ (or build/scratch/...) resolves cards.json-by-exe-path and
  heuristic_defaults.env off the PRIMARY checkout (/proc/self/exe walk-up; build/ is a symlink into the primary's
  build volume). Units against the primary's newer cards.json THREW ("Unknown keyword: Surge"). All runs this round
  used build/scratch/ds-slow/ut/bin/<bin>, where build/scratch/ds-slow/ut/{src,decks,test,...} symlink to this worktree.
  (heuristic_defaults.env was identical in both trees, so earlier rounds' numbers are unaffected.)

## Measurements (instructions:u, perf stat, MTG_PGO=0, --threads 2; logs/ds-slow/results.txt)
| run | seal off (=0) | seal on | m2 (prev HEAD) | pre-945228291 |
|---|---|---|---|---|
| repro s5410011 gi11 | 258.3G | 223.8G (-13.4%) | 257.8G | 83.7G |
| repro, MTG_DECISION_PRICED_X=0 | - | 152.5G | 174.8G | - |
| Dragonstorm 200 | 366.2G | 330.6G (-9.7%) | 365.6G | 181.3G |
| Zombies+Shadowborn 200 | 678.6G | 678.0G | 678.0G | - |
Digests and units identical on vs off everywhere (play unchanged, no slower game, no d8 b0 check needed).
VERIFY (MTG_UO_DFS_VERIFY=1): ver.json 40,000+ tree searches 0 mismatches; repro 0 mismatches.
Profile (repro, PRICED_X=0): UoDfsMemo::Find 21.1% -> 8.5%; GameState== 20.6% -> 7.8%; Library== gone.

## Measured and NOT shipped
- MTG_DS_ARRANGE_PREFIX_FAIL (logs/ds-slow/ds-arrange-prefix-fail.patch): the OrderPaysSequentially prefix rule in
  DragonstormProvider::ArrangeCastOrder's Ruby funding / cheap-ritual permutation loops. Exact (VERIFY: 80,943 skipped
  walks over DS200, 0 payable) but dead: repro 223.8G -> 224.5G, DS200 330.6G -> 331.0G (the OPS asks it skips were
  already paymemo hits; the repro skipped 0 of 489,936). Deleted per the dead-lever rule.

## Parked, UNMEASURED (logs/ds-slow/uo-memo-nearest.patch; applies to this commit with `git apply`)
- MTG_UO_DFS_MEMO_NEAREST (default ON in the patch): the transposition memo in the apply site's nearest-mode tree,
  only while nothing has been found (before the first paying leaf nothing is bound-pruned, so stored subtrees are
  complete); an entry whose subtree finds is withdrawn (UoDfsMemo::Kill); no probe / insert after a find. Repro:
  tree-nearest 5,094 searches, 4,693 of them fail (full tree, no memo today). Includes a unit test (nearest order vs
  the order-by-order reference, memo on / off) and a `nearest` option on UnlockOrderAnyTreeForTest. NEVER BUILT
  COHERENTLY: the s3 build (build/scratch/ds-slow/w3/build_s3.log) raced the revert of these edits and failed to link
  mtg-test, so it has run nothing at all. The worktree's build/Release is in that mixed state: REBUILD before use.

## Remaining, in order
1. Apply uo-memo-nearest.patch, build, run `mtg-test -tc="*nlock-order*,*Dragonstorm*"`, then MTG_UO_DFS_VERIFY=1
   over ver.json + the repro (nearest ORDER mismatches must be 0), then instructions on/off (=0) on repro, DS200, ZS.
2. Re-profile (build/scratch/ds-slow/w3/profcg.sh <bin> <tag> MTG_DECISION_PRICED_X=0). At the seal binary the repro is:
   tree steps' payment TapForCostDirect 53% (inherent walk work), board copies (GameState operator= 8.5%, memmove
   9.4%, copy ctor 5.3%: tree snapshots + memo Insert + PayScratch), ArrangeCastOrder 12.4% (its OPS asks are paymemo
   hits; the cost is the walks behind the misses), MergeBreakpointLeftovers 11%, UnlockPayableOrder 10.1% (apply site).
   Ideas not tried: let a node's snapshot restore from its memo entry's board when it was just inserted (saves one copy
   per inserted node with >2 live children); cheaper remaining memo compare (hand vector<Card>==, Card strings).
3. Rebuild and run the FULL mtg-test suite on this commit before landing. Run so far: the s2 suite (= this commit plus
   the dead provider lever, minus the sizeof fix) = 4351/4352, the one failure being test_known_library's stale
   sizeof(Library)==32 check, which this commit changes to 40 (that edit itself has not been compiled and run).
4. Windows CI watch after the parent lands.

## USER rulings in force (verbatim from the brief)
- NO GREEDY PICK INSIDE THE SEARCH WINDOW. Heuristics may only restrict or order options, in a DecisionProvider.
- "Do nothing more" is always an option at every search root.
- A sound collapse defaults ON; a lossy narrowing needs its A/B; everything must stay findable at unlimited budget.
- "cut CPU": suite headroom never justifies extra CPU.
- Cast order is USER-owned: never change ranks.
- Every default-ON play change gets GT; the parent does that at landing.
- Check every slower game at `--depth 8 --budget-ms 0`.

## Jobs
None left running by this agent. Scratch: /workspaces/MagicDeckTester/build/scratch/ds-slow/w3/ (chainC.sh = seal
chain, chainD.sh = prefix chain, profcg.sh, cg_s1.txt = the seal profile); binaries build/scratch/ds-slow/ut/bin/
(mtg_s1 = committed engine, mtg_s2 = + dead prefix lever, mtg-test).
