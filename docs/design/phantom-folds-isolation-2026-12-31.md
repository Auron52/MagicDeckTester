# PHANTOM fold isolation

**Status (2026-12-31):** Work branch only. This candidate applies the three
guarded PHANTOM admission folds from `wip/phantom-plans-20261228` to shared
commit `c23459066`, without that branch's separate `AIEngine` searched-play
scope fix (`e1726f8ff`). The Release engine build passed. Full game gates are
still open; this candidate is not approved for landing.

The original guarded branch's full gate found seven searched slower games.
Six recovered at depth 8 with no budget. The remaining Cantrips smoke game
index 29 was unchanged when all three folds were disabled on the corrected
binary, which attributes its T5-to-T6 movement to the scope fix rather than
these folds. Its exact depth-8 replay remains in progress. The fold-only
candidate tests whether the payer improvement can be validated independently
while that separate correctness change receives its own verdict.

The source delta is limited to `HeuristicArm.h`, `TurnSolver.cpp`, and
`CardDatabase.{h,cpp}`. The PHANTOM and storage-lands tests and their CMake
registration are included. No `AIEngine` source or scope-fix test change was copied.
The three arm names and default-on states are unchanged. The ritual guard
remains conservative on mutable mana boards; the independent oracle and
unpruned menus remain outside the folds. Existing original-branch evidence
and artifacts are recorded in `logs/phantom-plans/report.md` on
`wip/phantom-plans-20261228`; all game measurements must be repeated on this
rebased source.

The first current-source isolation check replayed Cantrips smoke game index
29 at depth 5 and 20 ms, with the three folds off and on in one binary.
Both arms won on turn five with the same `e3ba6e790daac09d` play digest
and 111,034 work units. This removes the original branch's T5-to-T6
Cantrips change from the fold-only candidate in this controlled check.
Artifacts: `/workspaces/MagicDeckTester/build/scratch/phantom/isolated-can29-20261231.{json,out}`.

The focused PHANTOM and storage-land unit selection passed 11 cases and
361 assertions. The full unit run executed 5,966 cases: 5,963 passed,
three threw before assertions because this shared-base checkout lacks
`decks/Grozoth/Grozoth.cod` and `decks/Last Stand/Last Stand.cod`.
All 4,123,120 executed assertions passed. The three unrelated failing
cases are `Grozoth G3`, `land-type grant: the setup hard stops`, and
`Pirates routing: every deck in decks/ resolves exactly as before`.
Artifacts: `build/scratch/phantom/isolated-{focused,full}-unit-20261231.out`
in the primary checkout's scratch directory.

A held-out paired run covered 12 decks × 200 games on this branch, with
all three folds off versus on. The per-game report found nine net turns
earlier across 2,400 pairs: Cyclone three earlier, Worldfire six earlier,
and the other ten decks net tied. Five individual games slowed (Beasts
139; Worldfire 49, 57, 141, 166). Total work units were 0.9961 of the
off arm. Cantrips matched every win turn and its batch play digest was
identical across arms. These five slower games still require exact
replay and classification before adoption. The paired run overlapped a
one-core full unit test, so wall/CPU ratios are only directional.
Artifacts: `/workspaces/MagicDeckTester/build/scratch/phantom/isolated-ab-20261231-{report.txt,out,err}`.

The five-deck light oracle census (40 games each, seed 7310001) found
PHANTOM 6,309 off to 5,167 on, a reduction of 1,142 (18.1%). ENUM-GAP
stayed 45. ORACLE-GAP rose 42 to 49, all seven additional flags in
Beasts, where the fold arm reaches different board states; APPLY-DROP-ORDER
rose 10 to 17 in changed Cyclone lines. No new class appeared. The
per-arm oracle command returns 1 when it reports existing flags; both
completed all 200 games and the comparison script returned 0.
Artifacts: `/workspaces/MagicDeckTester/build/scratch/phantom/isolated-cmp-light.txt`
and `isolated-census-light-{off,on}.log`.

The five held-out slower games were paired at depth 8, budget 0 on this
binary. Beasts 139 and Worldfire 49, 57, and 141 recover their off-arm
turns. Worldfire 166 remains off turn three versus on turn four, as on the
earlier guarded branch. That branch's paired non-clairvoyant depth-8 replay
was turn five in both arms; a fresh pair on this isolated source is running
to determine whether the same clairvoyance exception applies here.
Artifacts: `/workspaces/MagicDeckTester/build/scratch/phantom/isolated-replay-20261231.{json,out,err}`.

Before landing: build the current source, run the focused and full gates,
compare all slower games to the pre-fold shared branch at depth 8 with no
budget, audit the oracle census, and rebase/revalidate if the shared head
advances. Keep the searched-play scope fix as a separate pending change.
