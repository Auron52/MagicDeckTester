# PHANTOM fold isolation

**Status (2026-12-31):** Work branch only. This candidate applies the three
guarded PHANTOM admission folds from `wip/phantom-plans-20261228` to shared
commit `c23459066`, then rebases them onto shared `5e08e5418` after its
Grozoth/Last Stand deck landing. The shared advance changed no engine source
or sampled deck, so the pre-rebase paired measurements still describe the
same engine and sampled lists. This candidate omits the separate `AIEngine` searched-play
scope fix (`e1726f8ff`). The Release engine build passed. The full gate
finished with changed ground truth and searched slowdowns; this candidate
is not approved for landing.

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
361 assertions. The first full unit run passed 5,963 of 5,966 cases;
three threw before assertions because the earlier shared-base checkout lacked
`decks/Grozoth/Grozoth.cod` and `decks/Last Stand/Last Stand.cod`.
After rebasing onto the shared deck landing, the full unit run passed all
5,966 cases and all 4,123,257 assertions.
Artifacts: `build/scratch/phantom/isolated-{focused,full}-unit-20261231.out`
and `isolated-rebased-full-unit-20261231.out` in the primary checkout's scratch directory.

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
was turn five in both arms. A fresh pair on this isolated source reached
turn five in the on arm, but the off arm ran over two hours without a
result; it was stopped after the full gate found other candidate-caused
slowdowns. The original corrected Cantrips depth-eight replay was also
stopped after more than two days without a result. Neither unfinished
replay supplies an adoption verdict.
Artifacts: `/workspaces/MagicDeckTester/build/scratch/phantom/isolated-replay-20261231.{json,out,err}`.

The rebased candidate completed the full pooled smoke and regression gate
(918 jobs). All 915 scenarios, all 1,163 viewer references, and both required
suboptimal-reference beats passed. The game-result comparison failed: smoke
had 11 changed configurations and one searched game a turn slower;
regression had 101 changed configurations, 16 searched games slower and 37
faster, plus four new Last Stand keys. Against committed per-game ground truth,
searched regression turns were 34 earlier and 11 later at play depth, and 10
earlier and five later at depth three. This aggregate does not establish the
folds' effect because shared deck/order changes may already have moved ground
truth. A same-binary folds-off control of selected configurations separates
some of that drift from this candidate. No ground truth was accepted.
Artifacts: `/workspaces/MagicDeckTester/build/scratch/phantom/isolated-landing-20261231-both.log`
and `isolated-off-control-20261231.{json,out,err}`.

The five-configuration folds-off control finished 659 paired games on the
same binary and lists. Giants, Extra Turns, and Maze's End were identical
off versus on: their changed ground truth predates these folds. The Beasts
depth-three key matched committed ground truth exactly with the folds off;
the on arm changed 22 play digests and made game 27 a turn slower. Cyclone
depth three changed five play digests and made game 8 a turn slower; the off
arm matched the committed average, although three off-arm digests already
drifted. A focused four-arm split identified the source of each loss:
Cyclone game 8 was turn four with all folds off or just the companion bound,
and turn five with the ritual fold on; Beasts game 27 was turn four with all
folds off or just the ritual fold, and turn five with the companion pip
bound on. Adding the remaining folds in the combined arm did not change
either result. The candidate thus
causes at least two of the full gate's searched slowdowns, while other
failures are unrelated shared-base drift. The split's output is
`/workspaces/MagicDeckTester/build/scratch/phantom/isolated-lever-20261231.out`.

Next: keep this branch off the shared branch. Resolve the candidate-caused
searched losses and classify every remaining slower game before considering
the folds again. Revalidate after any source revision and audit the oracle
census. Keep the searched-play scope fix as a separate pending change.
