# Self-discard name is not keyed in the plan signature (deferred)

Status: DEFERRED (found 2026-12-15 during the Shades analysis; not fixed, because the fix moves Donate's play).

## The defect

A self-targeted "you choose a nonland card" discard (Thoughtseize / Hymn to Tourach cast at OURSELVES, to bin a
flashback or madness card) is emitted by `CollectActions` as one variant per nonland hand NAME, with the name carried
in `Action::tutor_target` (TurnSolver.cpp, the self-discard block just above the CONSUMING VAPORS block).

`PlanSignatureFast` (TurnSolver.cpp) keys `tutor_target` for tutors, digs, X spells and several other cards (`#TN`,
`#DR`, `#FD`, `#LO`, `#HV`, `#SX`, `#T`, `#BB`, `#X..#T`), and keys the discard's target player (`#PT`), but it does
NOT key the self-discard name. The legacy signature (the `LOCKSTEP` builder) has the same gap.

So plan dedup merges every name variant of one cast set into the FIRST one in hand order, and every other name is
unreachable at ANY budget, including `--budget-ms 0`. That makes it a completeness defect, not a pricing question
(CLAUDE.md: "a budget may re-price work, it may not make a line unfindable").

## Who it affects

- **Donate** (its Thoughtseize offers every self-discard name): only the first nonland name can be binned.
- **Shades** worked around it in 243e15b8f: `ShadesProvider::OffersSelfDiscardName` restricts the names at EMISSION
  to the flashback card (Increasing Ambition), so there is nothing to merge. With `MTG_SHADES_DISCARD_PRUNE=0` Shades
  hits the defect (only the first name survives), so that arm is not a true "all names" arm.
- Any future deck whose provider offers more than one self-discard name.

## The fix (owed)

Key the self-discard name in both signature builders (lockstep), gated on the action being a self-targeted
discard-choice cast (`player_target` == us and the spell's discard-choice parameter). Then:

1. Unit test: two nonland names in hand, a self-Thoughtseize, assert both name variants survive dedup.
2. It is a PLAY change for Donate (and for Shades only with the prune off). Validate it as one: a held-out A/B on
   Donate (every slower searched game must recover at `--depth 8 --budget-ms 0`), then accept the moved smoke /
   regression GT through the normal flow.
3. Check whether `ActionFoldSig` / `BpCandFingerprint` / `PlanDomKey` need the same key (they key `discard_name`,
   which is a different field, used by discard-as-cost activations).
