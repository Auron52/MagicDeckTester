# Burn: Searing Blood and Searing Blaze order

The shipped Burn order is user reviewed except for the Blood/Blaze amendment. The current source ranks Blood first only if its chosen opposing target survives Blood's two damage. `MTG_BURN_BLOOD_STRAIGHT` is a default-off arm for the user's later preference to try Blood first whenever it has an opposing target. This branch stages that arm on the current shared source; no default changes until the concrete lines and current-source measurements are reconciled.

## Why the two orders differ

| Target and landfall | Blood then Blaze | Blaze then Blood | Useful order |
|---|---|---|---|
| One opposing 3/3, landfall active | Blood deals 2, Blaze deals 3 and kills it. Blood's death trigger deals 3 to the opponent, in addition to Blaze's 3. | Blaze kills the only opposing target before Blood can mark it. | Blood first. |
| One opposing 2/2, no landfall | Blood kills it; Blaze has no opposing target. | Blaze deals 1, then Blood deals 2 and kills it; Blood's death trigger fires. | Blaze first. |
| One opposing 1/1, landfall active | Blood kills it; Blaze has no opposing target. | Blaze kills it for 3 to the opponent; Blood may still target one of our creatures if useful. | Blaze first. |
| One opposing 3/3, no landfall | Both spells together kill it, whichever resolves first. | Both spells together kill it. | Usually tied. |

Thus a landfall-only condition is insufficient: Blood first matters against a 3/3 *with* landfall, while Blaze first matters against a 2/2 *without* landfall. The existing toughness-based condition captures these two cases. Multiple opposing targets and Blood's ability to target our own creature can change the line, so the actual chosen target and payment state must be checked in play traces.

The goldfish opponent does create both sizes: `GoldFishRunner::PopulateOpponentSpawns` includes a single 2/2 pattern and a single 3/3 pattern, plus mixed boards. These are real simulator cases rather than hypothetical creatures.

## Existing evidence and next check

Two disjoint old-source paired sets totaling 2,000 standard and 1,000 2HG games tied every win turn between conditional and straight Blood first. An older 2HG 1/1 seed once lost a turn with straight Blood first; its newer-source replay tied. The existing evidence is in `docs/design/burn-order-followup-2026-12-30.md` on `wip/burn-blood-unconditional-20261229` and `build/scratch/burn-blood-straight-20261229/` in the primary checkout.

A current-source controlled scenario now demonstrates the cost those random pairs missed. `test/scenarios/burn_blood_blaze_no_landfall_2_2.json` starts in main 1 with four untapped Mountains, Blood and Blaze in hand, exactly one opposing 2/2, opponent life 4, and no land drop or draw before the decision. The shipped conditional casts **Blaze → Blood** and wins on turn 3. With `MTG_BURN_BLOOD_STRAIGHT=1`, the scenario finds no winning cast and leaves opponent life 4. With the same straight flag plus `MTG_UNPRUNED=1`, it again casts the legal winning line and wins turn 3. This isolates the straight order prune as the cause. The scenario fixture passes with the shipped default and fails with the straight arm.

On current source, the historical single-1/1 and single-3/3 2HG seeds still tie between the conditional and straight arms (turns 6 and 5 respectively). Their tie does not negate the controlled 2/2 case. The focused Burn order unit passes 154 assertions, including the arm's requirement for an opposing target. The measured and rules-supported verdict is to retain the conditional order; the straight arm stays default off and should not be adopted. Scratch manifests and traces are under `/workspaces/MagicDeckTester/build/scratch/burn-blood-current-20261230/`.
