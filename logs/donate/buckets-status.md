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

The complete traces show why the clairvoyant comparison needs care. P casts
two Brainstorms on T2, draws Illusions then Donate from unknown future library
positions, and wins T5. PB casts Brainstorm on T1, draws Illusions on T5, and
wins T6. In rc1's known-top blind ensemble the P line averaged about 7.83
turns while PB/PBO averaged about 7.0, so this single clairvoyant T5 edge is
not evidence that the bucket preference improves real decisions. Keep the
ordering consumer isolated and judge the adoption on paired blind games.

Do not adopt the bucket or put-back levers yet. The control prune was clean in
rc1 and is now DEFAULT ON: held-out ab2 improved average win turn from
5.520/5.400 to 5.400/5.320 at d3/d5 and cut units to 0.70x/0.68x.
Its only slower normal-budget game (ho gi24) recovered at 10x and was one
turn faster than base. The pre-adoption optimized binary passed 17/17 Donate
unit cases (1,252 assertions), all 4,778 unit cases (3,854,307 assertions),
and 722/722 scenarios. Rebuild and repeat the tests with the new default.

## Fetch and upkeep arms

The first paired batch (`build/scratch/claude-donate-buckets/fetch_pay_ab.*`)
used prune ON, keep buckets ON, bucket restriction OFF, seed 83010 x10,
d3 b10 and d5 b20. Fetch-first OFF/ON and Illusions-pay OFF/ON formed four
arms per depth (80 games). Every arm had the same win turns and digest at
each depth (average 5.50 at both); the maximum unit difference was 0.15%.
The initial manifest with keep buckets OFF was stopped before completion
because fetch-first would have had no consumer in it. A fresh seed 84008
x25 used the same eight arms to see whether these rules affect less common
states.

The fresh run completed 200/200 games. With prune ON, keep buckets ON and
restriction OFF, all four arms had the same win turn in every paired game:
average 5.32 at d3 b10 and d5 b20. Fetch-first alone changed the play digest
and used 0.951x/0.957x the baseline search units at d3/d5; it is now DEFAULT
ON (`=0` restores hand order). Illusions-pay alone left both digests identical
and used 0.994x/0.995x units; it remains DEFAULT ON by the USER's upkeep
ruling. The combined arm also preserved every win turn and used 0.943x/0.954x
units. Batch: `build/scratch/claude-donate-buckets/fetch_pay_fresh.{json,out,err}`.
