# edf1053 handoff: EldraziDisplacerFlicker 1519700 (A T6 vs original T5, also at d8/b0)

Brief (follow it; machine rules and USER rulings are there): S8/edf1053/brief.txt
(S8 = /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8). USER rulings, verbatim:
"the only cost of finding a better way to pay is CPU... My concern was additional branches that would impact quality." /
"As long as we can find examples of cases where the original solution could not recover those lines at depth 8 budget 0
(unlimited) we do need to apply a solution." / "Obviously we want to optimize, but not to give up useful lines."
Branch wip/mana-proto-a-edf-20261213 (.claude/worktrees/mana-proto-a-fd); push ONLY that branch. No running jobs.

## Mechanism (confirmed with instruments)
The original's T5 kill is the bp_all rank-1 variant of the main-loop plan [Shivan Gorge; Mariposa draw]: rank 1 at bp0
(hand Emiel, Brushland, Living Wish) = [Living Wish -> Cloud of Faeries]; rank 1 at bp1 (hand Emiel, Brushland, Cloud)
= [Cloud of Faeries], whose ETB untaps run the Displacer loop into Shivan Gorge. bp1's list: original [Combo Off(x999),
Cloud(200)]; A [Combo Off, Emiel+Cloud (mana_solver_added, 500), Cloud(200)], because the list order is the
enumeration's value order (MTG_BP_CANDS_ORDER default OFF). So A's rank-1 variant casts Emiel+Cloud and no kill; nothing
builds (rank 1 @0, rank 2 @1) at that node at any budget. The canon front (Combo Off) is the same in both arms and its
cont_canon strips the activation, so the canon does not kill in either arm.
Instruments (print-only, committed): MTG_BP_CANON_TRACE=<turn>, MTG_FSW_TRACE=1 MTG_FSW_TURN=<t> (new KILL line).
Fixture: test/scenarios/edf_mana_a_added_behind_bp_all_t5.json (sets the lever to 1; expects T5).

## Commits (all pushed)
7ae7970c9 lever in all plan sorts (now mode 2) + fixture + instruments
9d51af9a7 mode 1 = stable partition in BpDeriveContinuationList's post step (ContAddedBehindRuns)
aef287447 lever DEFAULT OFF (mode 1 loses A's own d8/b0 lines); not rebuilt after this default-only change

## Measurements (binaries in S8/edf1053: mtg-fix1 = mode 2, mtg-fix3 = mode 1; reference S8/mtg-i137-fd)
- 1519700: mode 2 and mode 1: old and trial both T5 c21916b90e097170 at play and at d8/b0, no fd-diverge.
- mode 2 identity (ident1: EDF/AA/Elves 1000 each, Gods/Snow/FiveColour 100, Bruna 30, MazesEnd/JC/Niv 10):
  wt changes vs i137 trial: EDF 1519700 6->5; LOST: AA 1519304 7->8, AA 1519547 4->5, EDF 1519243 5->6, EDF 1519309 3->4,
  MazesEnd 1519935 5->6 (each now plays the old arm's digest). Digest-only: Elves 97, EDF 86, AA 82. FDs only old-arm ones.
- mode 1 play (fix3-play): 1519700 fixed; AA 304/547 and MazesEnd 935 keep A's gains; EDF 1519243 / 1519309 lost.
- d8/b0: mode 1 trial 1519243 = 6, 1519309 = 4 (same as old); i137 trial 5 and 3. So mode 1 gives up lines A finds at
  unlimited budget. ident3 (mode 1 full sample) was stopped at 30 games (superseded).

## Remaining, in order
1. Decide the real fix: composite coverage at nested breakpoints must not depend on list order (the rank-k-everywhere
   family is a lossy subset for the original too). Candidates: dev-seq / nested-slot seeding for the bp_all variant's
   untargeted occurrences at searched depth; or a bp_all family indexed per entry identity. Measure branch cost.
2. Any change: fixture above + 1519700/1519243/1519309 at play and d8/b0 both arms + identity sample (ident.py, cmp.py).
