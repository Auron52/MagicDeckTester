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

Before landing: build the current source, run the focused and full gates,
compare all slower games to the pre-fold shared branch at depth 8 with no
budget, audit the oracle census, and rebase/revalidate if the shared head
advances. Keep the searched-play scope fix as a separate pending change.
