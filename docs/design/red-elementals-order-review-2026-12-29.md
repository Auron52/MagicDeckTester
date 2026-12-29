# Red Elementals: complete current-list cast-order proposal

**Status:** unreviewed draft; unimplemented and unvalidated. The current
60-card goldfish list has twelve distinct nonland names. The dedicated
`RedElementalsProvider` already restores generic creature-before-trick
ordering for order-opaque casts, and already handles Nova Chaser's hardcast
main-2 restriction. This proposal replaces only the unresolved total
cast order. Its existing Soulstoke-put-before-Legion line must remain
searchable (`docs/design/analysis-Red Elementals.md`, Stage 4a and the
user reference shortfall).

| Position | Action | Reason |
|---:|---|---|
| Land | Play a land | Default before casts when it funds them. Preserve the searched Fiery Islet draw and Legion Stronghold land-face choice; drawing before the drop can have value when current mana already pays the line. |
| 1 | Cast Metallic Mimic | Elemental choice makes each later Elemental enter with a counter. This dependency puts it ahead of cheaper bodies when both casts are affordable. |
| 2 | Cast Incandescent Soulstoke | Lord pump and a tap-to-put ability can improve later attackers. A same-line put from it must resolve before Legion Leadership. |
| 3 | Cast Flamekin Bladewhirl | Cheapest persistent attacker, provided its reveal/pay-three entry cost is legal. |
| 4 | Cast Spark Elemental | One-mana haste attacker. |
| 5 | Cast Thunderkin Awakener | Two-mana haste attacker; its attack reanimation is searched and can bring back a spent Elemental. |
| 6 | Cast Hellspark Elemental | Two-mana haste attacker. Its unearth activation uses the same attack window and is placed before Legion when chosen. |
| 7 | Cast Ball Lightning | Three-mana haste attacker; Soulstoke may put it instead of casting it. |
| 8 | Cast Blistering Firecat | Four-mana haste attacker. Its morph cast and face-up action remain distinct searched modes. |
| 9 | Cast Sunspine Lynx | Four-mana attacker plus an entry damage trigger; after the cheaper attackers on an otherwise payable tie. |
| 10 | Cast Legion Leadership | Double a creature's power after the relevant cast or Soulstoke put and before combat. The target remains searched; a trick on a creature that cannot attack is still pruned only under the existing rule. |
| 11 | Cast Lightning Bolt | Three direct damage after attack investment, usually held until the line knows whether combat was enough. The search must still offer a precombat Bolt if it is part of a payable winning line. |
| 12 | Hardcast Nova Chaser | Default main 2 per the existing USER direction, so it does not champion a creature needed to attack this turn. A Soulstoke put of Nova is a different main-1 action: put after Soulstoke, champion target searched, then Legion may target the hasty Nova. |

Positions 3–9 are a distinct cheap-first tie-break after the two
on-entry/lord enablers. The exact ordering of the equally priced
Thunderkin and Hellspark, and of the four-mana Firecat and Lynx, is a
proposal for USER review rather than a claim of unconditional dominance.
Legion is a modal spell/land; choosing its land face is a land decision,
not its cast position. Soulstoke's put, Hellspark's unearth, Firecat's
turn-face-up, Thunderkin's attack reanimation and Nova's champion target
are separately searched actions. The complete order must bind cast
sequencing without suppressing those axes.

Before USER review, implement the whole table behind a default-OFF
Red Elementals flag. Pin Mimic-before-entrant, Soulstoke-put-before-
Legion, Legion-before-combat, and hardcast Nova in main 2. Measure
paired standard and 2HG with only the order flag varied, replay every
slower game at depth 8/unlimited budget, and run the oracle census and
the ten existing user references. Keep the flag off if the complete
proposal loses at the shipped setting.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Mountain**, **Fiery Islet**. The land drop and each land activation remain separate actions under the existing deck rules.
