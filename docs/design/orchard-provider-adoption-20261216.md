# Orchard recovery: selected-plan mana allocation

Current development candidate: SRC40db42fa9982112b3a91913403643177e103833b,
TEST73cd9abcc3198e927f6ffef537f6c4ff690b1780. Native and focused checks pass;
ordinary smoke and regression remain running. PRIMARY has not adopted this source.

Tapping an Orchard first creates its Spirit before spell targets and Hinata's
reduction are collected. The selected plan's ordinary mana solver still assigns
its colour, including scarce colours needed after a reveal. Human taps retain
explicit colours.

The original Soulfire proposal collected a separate prepared plan stream. The
user questioned that extra work and clarified that existing plans should share
one traversal. The corrected implementation builds the union of already admitted
physical spell choices and visits their positions once. A position whose first
reveal is Soulfire uses its prepared collection metadata; an earlier Ponder, or a
position without Soulfire, uses the original metadata. Both contexts retain the
full known selected suffix for payment, so two known Magma Opus casts reserve two
blue pips. Ordinary target, X, face and cast-order choices remain spell choices.
There is no mana-colour axis or second prepared plan traversal.

The accepted small extra work is deterministic tap preparation, collecting the
changed target/cost metadata, and exact payment. The user approved that approach:
“Okay, that sounds reasonable. We shouldn't be adding any unnecessary work,
though I am aware that the new approach may add a little. (though not because
of additional branches)” No further approval question is pending.

| Setting | Candidate behavior |
| --- | --- |
| MTG_HINATA_SOULFIRE_ORCHARD_PREP=1 | Prepare the selected physical Orchards for an existing Soulfire choice; use the full selected bill and one position traversal. |
| MTG_STUFFY_ESCAPE_SCRY_LAST=1 | Order scry-only Escape plans later within their winning tier; retain every option. |
| MTG_CG_ORCHARD_HOLD_EVAL=1 | In greedy play, prefer a useful creature cast to an otherwise idle Orchard tap. |

Current40db evidence, 2026-12-16:

- Official Release build of mtg, mtg-analyze and mtg-regression-test returned0.
- Fresh native target:928 cases and3,404,070 assertions, all passed.
- Eight focused scenarios passed, including scarce blue, Irencrag, ordinary
  Hinata setup, Stuffy and Creature Giving timing.
- New native fixtures cover original versus prepared costs and targets, full
  known suffix payment, X values, exactly-once execution and unchanged game
  state apart from checked definition-cache initialization.
- A real focused failure was repaired: explicitly re-scoring the empty greedy
  selection had raised implicit idle from-1 to0, displacing a neutral Hinata
  cast. The corrected evaluator preserves ordinary greedy idle scoring while
  retaining searched idle and nonempty forced choices. The fixed position wins8.
- The standard `bash test/regression.sh --both` is running in one pooled queue,
  including its ordinary reference and scenario checks. Results are pending;
  no ground truth or adoption has been inferred from a running process.

Current receipts are under PRIMARY's
`build/scratch/claude-orchard/current-recovery-20261216/`:
`plan-owned-build-40db42fa9982/` and
`final-regression-ordinary-idle-repair/`.
Engine SHA256:1f52778efce6cbe660a97b757b5a0c97210c8aa8ceb0cdc62bf2703bcdaa1a29.

Earlier source23 evidence remains historical evidence for the underlying rules
and allocation repairs, not a40db result:923 native cases, eight scenarios,
40 strict unchanged references,6000 depth0 games and975 searched games with
all valid slower cases recovered at depth8/budget0. Six old Creature Giving wins
relied on an unavailable Defense trigger; those invalid lines were identified
individually. Details: orchard-finish-20261216-codex.md.

The adjacent original `.patch` is historical and must not be applied to restore
the superseded separate Soulfire stream. The current implementation is in the
candidate source commits and the continuation handoffs. No additional comparison
cohort, reference re-recording, mulligan table or value leaf belongs to this fix.
