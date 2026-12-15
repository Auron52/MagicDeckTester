# Fixed-candidate FIT replay verification (2026-12-15)

The fixed composite candidate's engine source remains tree
`949c0e3d77b59231a04f6c6305b34a6a76b31b12`. Commit `841e0598e`
changes only `test/unit/test_manasolve_resource.cpp`. The earlier test
expected a turn-6 FIT result from turn 5 to have one committed phase. The
fixed candidate instead returns a turn-6 result with two committed phases.

The revised case distinguishes a result within the searched horizon from an
unverified FIT forecast. For a searched result, it applies each returned
phase to the game state, simulates combat and the turn transition, then checks
that the opponent loses on the reported turn. This directly verifies the
candidate's two-phase turn-6 claim. The focused case passes **1/1 cases and
12/12 assertions**.

An incremental Release `mtg-test` build through one `box_lane` slot exited 0.
The resulting binary has SHA-256
`b2f1e0d313307f9c42987c8cab3fa6bc22a18b8474e2bf2bef2e19dc8e919b66`.
The complete fixed-candidate unit suite passes **4,867/4,867 cases and
3,858,795/3,858,795 assertions** with exit 0. The test commit, binary and
all compressed raw streams are pinned in `receipt.json`.

This fixes the candidate baseline's stale test expectation. It does not
change the candidate engine, prove the separate promotion-index variant's
full suite, or alter the adoption quality and depth-8 gates.
