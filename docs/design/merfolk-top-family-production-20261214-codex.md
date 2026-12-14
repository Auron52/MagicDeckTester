# Merfolk top-cast grouping repair

Owner: Codex root. Objective: preserve legal paid top-of-library casting while
repairing an unrelated change in ordinary hand-plan enumeration order. This is
development work on `wip/triple-triad-codex`; no shared landing or adoption yet.

The matched diagnostic in `merfolk-top-family-20261214-codex.md` isolated the
special `PlanGroupKey` return for top casts. Removing that return restored the
seed1044/gi43 physical replay to GEN5, including all22 recorded entries, turn,
digest and9837 work units. The separate paid-top breakpoint removal used for
that diagnostic is not part of this production repair.

The subsequent500-game diagnostic completed normally at13:54 UTC, using the
original five-job `subTp1ctl/manifest.json` and immutable diagnostic engine
`244fc6f1c57f6eb4fc1ee36700780d6620b2195b2b110aac13c96c27984e3699`.
All500 win turns matched GEN5. Five digests still differ: play/s1001/gi65 and
play/s3003/gi3,4,79,93. Of the28 differences in the earlier NO_TOP diagnostic,
24 are restored; four remain and gi93 is newly different. Current cards were
used for this500-game extension, so this is attribution evidence rather than
an exact old-global-card-database comparison or a production quality verdict.
Complete indexed receipts and frozen input hashes are under
`build/scratch/claude-triple-fold/rb/merfolk-top-family-500-20261214/`.

The production candidate deletes only the `-9000000` top-cast family return.
It retains `PlanOpensBreakpoint` paid-top support and all current native folds.
Before this deletion, current `HEAD:src` and baseline `1a56668a0:src` are both
`9c49b69414a3cd7e574095bb1d7d57bd75fd0632`. Baseline engine is immutable
`build/scratch/claude-triple-fold/rb/mtg-nativefold-v5`, SHA256
`4f958fb0002e00b47ce8120e4e10b390bf86a48f76211e261f4561c368c8801e`.

Next: official default Release build (mtg and mtg-analyze), explicit mtg-test
build, immutable binary copies, current focused Triad tests and full unit
tests, then a500-game paired production comparison against that source-matched
baseline. Use the two-slot small lane while the separately owned H/S three-worker
run occupies BIG. Release here is a bounded development check, not a long-run
timing or admission measurement. Account for every index and digest, investigate
slower games, and retain remaining broad correctness/cost gates.

Production attempt directory:
`build/scratch/claude-triple-fold/rb/merfolk-top-family-production-20261214/`.
Root goal remains active. Root timer4019788/observer378 and the shared same-type
continuity backup remain armed. A completion waiter will watch the exact
launcher PID; no closed-host wake guarantee is available.

Actual launch14:06:20 UTC: launcher123618, runner123631, completion
waiter123826/session76146/cell401 (exact pidfd READY verified). Command:
`bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- python3 /workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/merfolk-top-family-production-20261214/run.py`.
Frozen source commit519e1707872678e58fbc4f372023782050875b34,
`HEAD:src`5c000e888092809cdd72deaafe8e355305f6d5d5. Current stage official
default Release; subsequent explicit unit build and both pooled500-game arms
are in the same watched driver. Windows CI49304894418 watched in cell405.

Official current-source default Release and explicit mtg-test builds PASS.
Focused Triad41cases/1171assertions PASS; full5195cases/3879838assertions
PASS at14:13:38 UTC. Both tests used the newly built immutable unit executable.
Production500-pair baseline stage follows; this unit result does not establish
paired gameplay quality. Immutable binaries:
- mtg: `8a28bd5fb42ddae48ae22a49400de2baac3fd714be0038b8f65a807adfd24bd2`.
- mtg-analyze: `7225864efa99d5b1b601ca048e904728d97c5661ce85d10c0291d20dcd983597`.
- mtg-test: `ace97a73cab6267feb959ba65d2e9ee80c31c9f29c1ee085df0dd3f743c0a61d`.
