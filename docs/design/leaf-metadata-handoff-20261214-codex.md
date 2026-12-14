# Value-leaf staging metadata repair

Owner: Codex `/root`, 2026-12-14 18:15 UTC. Objective: preserve a deck's measured
mulligan generation contract when staging its first value leaf, and verify
regeneration preserves its existing settings and table. This focused repair is
implemented privately on `wip/leaf-contract-codex`; the parent objective in
`docs/design/triple-orchard-codex-handoff.md` remains active.

Phase B now carries missing `mull_gen_depth`, `mull_gen_budget_ms`, and
`expected_buckets` from the deck profile. It keeps existing sidecar values and
copies no play settings. No engine source, card, deck apparatus, or GT changed.

Validation: `python3 test/valueleaf_stage_selftest.py` failed on the original
script in three cases and passed all six cases after the patch. Cases exercise
the actual phase-B heredoc: first leaf, regeneration, missing profile, play-only
profile, null sidecar block, and featurizer mismatch rejection. `bash -n
scripts/valueleaf.sh` and `git diff --check` also passed. No engine, trainer,
compiler, or full value-leaf pipeline was launched.

The running CMC scout/generation checkout is a different worktree,
`coin-viewer-controls-codex`, and remains on scripts
`cc85d3c2546dd9365c53839b43aa6c0834a24f52`, test
`0d3eef11ffbac83c515f868f3af1ec8789eb1d2a`, source
`c9aec00fb0c0af967049a904d9ab6256edc08f6b`. Do not cherry-pick this change there
until its frozen CMC generation phases finish. Then carry this repair into the
forward artifact branch before canonical value-leaf work, rerun the focused
checks and pin new script/test hashes in new consumer wrappers. Script/test-only
changes do not require retraining source-c9 PGO. Full leaf verification remains
required; fixture success is not an adoption result.

Root's ownership timer4019788/start67159635 and standby Codex
`/root/continuity_backup` cover this work. Active observer750 and standby58 have
verified readiness/heartbeats, with 29-minute ownership and separate two-hour
checks. No closed-host/conversation continuation guarantee is available; root
retains the active turn. Sole engine is CMC scout driver185272/start71745863,
childSID185328/start71746171, completion710/session24687, receipt under
`build/scratch/codex-artifacts-20261214-r2/CMC_Burn/scout/`.

Files owned here: `scripts/valueleaf.sh`, `test/valueleaf_stage_selftest.py`, and
this handoff. All other agents' source, tests, references, GT, and viewer remain
untouched. The adjacent prepared-patch evidence lives on the broad branch at
`docs/design/first-leaf-generation-contract-20261214-codex.{md,json,patch}`.
