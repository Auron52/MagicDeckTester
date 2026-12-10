# Donate buckets continuation (Codex, 2026-12-10)

The rc1 recovery and blind batch is complete: 127/127 jobs under
`build/scratch/claude-donate-buckets/rc1/`. Its paired verdict is in
`buckets-handoff3.md`. The optimized engine builds on 42ecbdf1c; the
`mtg-test` build and scenario suite are in progress. The added
`test_donate_buckets.cpp` assertion checks that Persecutor sheds first in a
hand containing Persecutor, Illusions and Donate. This implements the USER's
2026-12-10 direction to shed Persecutor on an Illusions donation line.

## Blind diagnostic

`MTG_SEARCH_BLIND_NOOP=1` on ho gi18 (seed 7025, index 18, d3 b10) gives
T5, digest `ec83a11f90be2315`, 2,338,205 units for both salts 0 and 1.
The actual blind baseline gives T5 at salt 0 and no win within the horizon at
salt 1. The no-op test thus reproduces the clairvoyant game regardless of
salt. It does not show a mechanical discrepancy in the blind wrapper; the
blind's hidden-library choice itself is consequential. This does not yet
prove which clairvoyant line is illegitimate.

## Cheap bucket regression trace

On training gi0 (seed 2002, d5 b200), current-binary prune-only (`P`) wins
T5 and prune+keep-buckets (`PB`) T6. The first visible split is T1 main 1:
P plays Watery Grave, passes; PB plays Polluted Delta, casts Brainstorm, and
puts back Watery Grave and Persecutor. P plays Brainstorm T2 after developing
mana. PBO (bucket ordering without the Ponder/Preordain/cleanup restriction)
also lost a turn in rc1, so the Ponder keep restriction alone cannot explain
this case. Isolate the ordering consumer that changes the T1 choice before
amending the USER's bucket rule; the search can change its opening plan in
response to a later look/put-back order.

Do not adopt the bucket or put-back levers yet. The control prune was clean in
rc1 and is the next default-ON adoption after unit/scenario validation.
