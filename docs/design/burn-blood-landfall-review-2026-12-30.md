# Burn: Searing Blood and Searing Blaze order

The shipped Burn order is user reviewed except for the Blood/Blaze amendment. The current source ranks Blood first only if its chosen opposing target survives Blood's two damage. `MTG_BURN_BLOOD_STRAIGHT` is a default-off arm for the user's later preference to try Blood first whenever it has an opposing target. This branch stages that arm on the current shared source; no default changes until the concrete lines and current-source measurements are reconciled.

## Why the two orders differ

| Target and landfall | Blood then Blaze | Blaze then Blood | Useful order |
|---|---|---|---|
| One opposing 3/3, landfall active | Blood deals 2, Blaze deals 3 and kills it. Blood's death trigger deals 3 to the opponent, in addition to Blaze's 3. | Blaze kills the only opposing target before Blood can mark it. | Blood first. |
| One opposing 2/2, no landfall | Blood kills it; Blaze has no opposing target. | Blaze deals 1, then Blood deals 2 and kills it; Blood's death trigger fires. | Blaze first. |
| One opposing 1/1, landfall active | Blood kills it and deals 3 to its controller; Blaze has no opposing target. | Blaze kills it and deals 3 to its controller; Blood has no opposing target. | Either single cast deals 3 to the opponent. |
| One opposing 3/3, no landfall | Both spells together kill it, whichever resolves first. | Both spells together kill it. | Usually tied. |

The USER's lower-damage-first landfall rule selects Blood first with landfall (2 before 3) and Blaze first without it (1 before 2). It handles both the 3/3 landfall and 2/2 no-landfall examples above; the earlier claim that landfall alone missed these two examples was incorrect. On a one-toughness target, the winning plan may select just one spell, so ranking the two spells does not force the inferior spell into the plan. Blood's death trigger damages **the targeted creature's controller**: killing our own creature does not burn the opponent. Multiple opposing targets can still change the line.

The goldfish opponent does create both sizes: `GoldFishRunner::PopulateOpponentSpawns` includes a single 2/2 pattern and a single 3/3 pattern, plus mixed boards. These are real simulator cases rather than hypothetical creatures.

## Existing evidence and next check

Two disjoint old-source paired sets totaling 2,000 standard and 1,000 2HG games tied every win turn between conditional and straight Blood first. An older 2HG 1/1 seed once lost a turn with straight Blood first; its newer-source replay tied. The existing evidence is in `docs/design/burn-order-followup-2026-12-30.md` on `wip/burn-blood-unconditional-20261229` and `build/scratch/burn-blood-straight-20261229/` in the primary checkout.

A current-source controlled scenario now demonstrates the cost those random pairs missed. `test/scenarios/burn_blood_blaze_no_landfall_2_2.json` starts in main 1 with four untapped Mountains, Blood and Blaze in hand, exactly one opposing 2/2, opponent life 4, and no land drop or draw before the decision. The shipped conditional casts **Blaze → Blood** and wins on turn 3. With `MTG_BURN_BLOOD_STRAIGHT=1`, the scenario finds no winning cast and leaves opponent life 4. With the same straight flag plus `MTG_UNPRUNED=1`, it again casts the legal winning line and wins turn 3. This isolates the straight order prune as the cause. The scenario fixture passes with the shipped default and fails with the straight arm.

On current source, the historical single-1/1 and single-3/3 2HG seeds still tie between the conditional and straight arms (turns 6 and 5 respectively). Their tie does not negate the controlled 2/2 case. The focused Burn order unit passes 154 assertions, including the arm's requirement for an opposing target. The straight arm stays default off after the controlled loss.

## Landfall trial, 2026-12-30

`MTG_BURN_BLOOD_LOWER_FIRST=1` applies the USER's proposed rule, still default off. It passed the controlled no-landfall 2/2 and landfall 3/3 fixtures: the logged casts were Blaze → Blood and Blood → Blaze respectively, with turn-three wins. It also passed a landfall 0/1 and no-landfall 0/1 fixture; in each, the search selected Blood alone and won. The 0/1 results illustrate that the preferred order constrains the order of **selected casts**; it does not require casting both cards. Straight Blood first failed the no-landfall 2/2 fixture, as above.

In a current-source paired run of 1,000 standard and 500 2HG games, the landfall and shipped conditional rules tied **every win turn**. Standard work units were exactly 1,873,526 in each arm, with 60,779 ms CPU for conditional and 60,466 ms for landfall. 2HG used 12,868,585 versus 12,869,369 work units and 650,751 versus 645,656 ms CPU, respectively. These CPU differences are small and do not establish a speed gain. The trial has a clear card-damage rationale and no measured regression, but it has no measured win-turn improvement over the current condition either. It remains a review candidate, not an adopted default. Artifacts: `/workspaces/MagicDeckTester/.claude/worktrees/burn-blood-review-20261230/build/scratch/burn-landfall-review-20261230/`.
