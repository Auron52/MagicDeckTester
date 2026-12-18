# Coin Flip: waiting to generate its mulligan profile

Coin Flip's verification is complete for engine source
`6b63bd916d387fd7efb42ac3a848d19021efab8b`, the source running in the PRIMARY
viewer. The private, committed generation checkpoint is
`wip/coin-generation-ready-20261216-codex`. No mulligan table or value leaf has
been generated. Settings, buckets and timing scouts belong to the subsequent
mulligan-generation workflow.

The completed smoke/regression run has 2,247 physical games identical to
committed ground truth. The overnight run has 9,237 physical games identical
to the preserved previous engine, including all decision digests, with zero
slower games or detector flags. Its 1,200 production games average 4.3317 turns.
The 13 missing overnight ground-truth rows are now accepted through the
canonical harness, with the actual reviewed 6b binary and metadata preserved.
All existing ground-truth values are unchanged; all 978 per-game logs are
consistent. The frozen historical checkout and receipts remain untouched.

Fresh verification on the exact 6b checkpoint passes coverage, committed card
fields, all three regression tiers, viewer surface/wiring, Codex-play sweep,
suite registration and provider policy. The network cost fetch and broad
runtime sweeps were explicitly skipped by this static command. Existing 6b
runtime evidence supplies the latter: strict saved-reference replay, both
detectors in the canonical tiers, and the default viewer's eight complete
games/1,778 decisions/24 independent prefix checks. The provider check's one
small game used the exact official 6b PGO image. The viewer lists the baseline
profile and all ten saved Coin Flip references.

The user-retired eight-hour tie-break comparison is excluded. Historical
receipts saying `proceed_to: tiebreak` do not impose that prerequisite, and
their incomplete comparison is not relabeled as passing. No replacement
comparison is required for this waiting stage.

This verdict does not certify the private Orchard23 or Triple lifetime4030
engines. Assess any later source chosen for generation. PRIMARY remains on its
existing viewer code; these new ground-truth/readiness commits are published
on the private checkpoint, pending the eventual combined shared landing.

Exact hashes and evidence locations are in the sibling JSON. Independent
review: BUILD `scratch/coin-readiness-closeout-20261216/review.{md,json}`.
