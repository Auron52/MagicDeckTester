# Promotion-index variant FIT replay verification (2026-12-15)

Isolated variant commit `d94825c10` applies the same test-only correction
as the fixed candidate; its engine source remains tree
`e4b0dd5d8126f931e8b0e9195e11cf4d8c439504`. Both worktrees now have
test blob `99a1026364807f4624531a18ef2f29a6aa349fa4` for
`test/unit/test_manasolve_resource.cpp`.

An incremental Release `mtg-test` build through one `box_lane` slot exited 0.
The variant test binary has SHA-256
`d671310bd582940609c31544cacef89561221cb66fde98e919177861c7420aaf`.
The focused FIT replay case passes **1/1 cases and 12/12 assertions**. The
complete variant unit suite passes **4,867/4,867 cases and
3,858,795/3,858,795 assertions**, exit 0. The compressed raw streams and
hashes are pinned in `receipt.json`.

This resolves the variant's earlier unit failure as the fixed candidate's
stale one-phase test expectation. It is a unit gate only: the isolated
variant's AA 1523401 depth-8 replay and end-to-end performance remain open.
