# Review of constant-leaf folds at a turn boundary

## Proven case

Mana redesign report128 and logs/mana-proto-a/crossing766-772 retain an
original-engine actuald8/b0 miss: Maze1060884 winsT7 instead of the available
T6. CrossingLandUncoveredPending suppressed Manabond/Burgeoning choices at a
constant next-turn leaf, although their puts and the off-main win occur in
the current round. Restoring that existing axis recoversT6/8,875units versus
T7/205,199. Full4,854units and680controls pass; no global cache or horizon
disable. This proves that the future leaf alone cannot justify folding every
event in the crossing.

## Remaining evaluation

Read the actual source before changing another consumer:

- FaceUpUncoveredPending covers an opponent-end-step flip/put and currently
  checks EchoEdgeFoldHere.
- BoundaryFan::InitReanim checks the same fold before both the end-step Grace
  axis and the next-upkeep Emeria axis. Their event timing differs.
- Echo, upkeep tutor, Horn, dredge and other beginning-phase axes concern
  later events; the crossing-land counterexample does not establish that their
  folds are wrong.

These are review candidates, not demonstrated failures. Inspect card data
and shared effect resolution to find whether a choice can change a current-
round win. For each suspected miss, preserve the common starting state and
compare the omitted choice with retained play. Verify actuald8/b0 behavior
before using it to justify notable costs or additional strategic branches.
A tie, capped diagnostic or unmeasured interaction is not an exclusion proof.
If a current-round win is demonstrated, correct that consumer's timing/
coverage and its census, retaining future-leaf folding only where sound.

No broad default, provider prune, GT change, clean-ledger allowance or global
branch expansion is authorized by this review note. It is remaining mana-
redesign investigation before freezing source for the next long population.
