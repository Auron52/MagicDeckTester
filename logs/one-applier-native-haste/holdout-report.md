# Native same-plan haste: matched holdout (2026-12-23, Claude)

Binary: `wip/one-applier-native-haste-20261223` Release (`MTG_PGO=0`), same binary both arms; arms differ only in
`MTG_SAME_PLAN_HASTE_SEQ` / `MTG_SAME_PLAN_HASTE_APPLY_ORDER` (=0 off, =1 on; process-wide statics, so two
sequential batches). Play settings: d5 (profile) b20. Manifests: `heldout-1000.json` (Elves + Fungus, 5 blocks x 100)
and `heldout-wwelves-1000.json` (Wellwisher Elves, 10 blocks x 100). Scratch: `build/scratch/one-applier-native-haste/`.

## Flags-off byte identity
Flags off reproduces the one-applier binary (`wip/one-applier-20261221` src, rebuilt) on all 1,000 Elves/Fungus
games: identical digests, work units and per-game wins/log hashes.

## Unit tests
- The two focused same-plan haste tests pass with the flags on; with them off the Crossroads -> Priest -> Clancaller
  test fails (63/64 assertions), so the feature is what makes it pass.
- The first full run had 2 failures out of 5,329, both in the Elves cast-order ladder ("a Priest moves first only when
  cheapest-first cannot pay", "Marwyn goes after the 1-drop she needs"), and both needed BOTH flags on.
  Cause: the ladder's engine judge (ElvesOrderShortfall) applies each candidate order on a copy with the order forced;
  the prototype's apply-side haste order domain (UnlockPayableOrder -> PlanHasteOrderDomain) reordered that forced
  order into one that pays, so the trial of the USER's ideal order read short=0 and the ladder took "ideal" instead of
  "marwyn-later" / the haste rung (`MTG_ELVES_ORDER_PROBE` trace). Fix: `src/ai/CastOrderPin.h` -- the trial pins its
  order and the haste apply domain yields while pinned. Outside a trial nothing changes. Flags-off byte identity holds.

## Holdout (after the fix)
| deck | games | faster | slower | mean win turn off -> on | work units |
|---|---:|---:|---:|---|---:|
| Elves | 500 | 11 | 0 | 4.2180 -> 4.1960 | +0.50% |
| Fungus | 500 | 0 | 0 | 4.5520 -> 4.5520 | +0.04% |
| Wellwisher Elves | 1,000 | 0 | 0 | 4.4760 -> 4.4760 (0 log diffs) | 0.00% |

Before the fix the Elves on arm was 9 faster / 0 slower; the fix added 2 faster games and no slower one.
No slower game, so no d8 b0 recovery is owed. CPU seconds are not reported as a result: two alternating repeats of the
same pair swung +-7% in both directions on a shared box; work units are the cost measure (+0.5% Elves).

## Not yet done
Rules review of the prototype; smoke/regression GT (only at landing, after the one-applier adoption decision).
