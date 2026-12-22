# Paid Cantrips Ring fixture qualification

The original fixture staged Guttersnipe beside two one-mana lands, with no paid
history. Its four failures under the new retention floor remain historical
results; they are not a demonstrated reachable goldfish loss. The user's
three-total-mana floor is unchanged. A Karoo can supply two mana, so land count
alone is not the floor.

The replacement conserves the exact native sixty-card list: opening seven and
fifty-three library cards, unique physical numbers. It plays Steam Vents tapped
on turn1, Island on turn2, and Sulfur Falls on turn3. Actual casts/payments:

| Turn | Action | Result |
|---|---|---|
| 3 | Fiery Inscription | First Ring temptation |
| 4 | Lightning Bolt | Five damage with Inscription |
| 5 | Guttersnipe | Threat paid from three mana |
| 6 | Second Fiery Inscription | Second temptation, Guttersnipe bearer |
| 7 | Naturally draw and play fourth land | Current land drop spent |

Earlier attacks are deliberately declined. The fixture crosses real end, untap,
upkeep and draw boundaries; it does not assign Ring levels, opponent life or
untapped lands. Turn7 starts at own20/opponent15, four usable mana, held lands
and Sleight of Hand above Lightning Bolt in the library. Ring loot supplies new
fuel without increasing hand size. Native execution and rollout each replan
a stale admitted tail and win with exactly two spells.

Fresh official focused build passed. The paid fixture passed1case/240assertions
under defaults and all-four-prunes OFF. Full focused86cases passed under all
three configurations:

| Configuration | Cases | Assertions |
|---|---:|---:|
| Four existing prunes OFF | 86 | 110053 |
| Defaults | 86 | 110053 |
| Four existing prunes ON | 86 | 110052 |

Two baseline complete-menu tests now explicitly restore all four controls OFF;
prune-specific tests opt in independently. Their earlier forced-ON failures are
preserved in the v2 receipt. An earlier new-fixture setup passed the wrong
main-phase argument; its failure is also preserved.

Qualified source `c5a0a92e00a863909d57033fd1cadb9545b3fde1`, test tree
`3a71d543019e4371c13369bb3ffb33f9fabefc05`, commit `43a1b4472`. Receipt:
`OUTR/verification-native-paid-ring-v3.json`. This is bounded focused validation,
not full-suite, PGO, aggregate quality or policy adoption.

The portable `cantrips-paid-ring-fixture-20261222.patch` applies after the four
qualified provider repairs, test tree `f5d1ec98de7887702784a54fdf47741e223e3b14`.
It excludes the unadopted lethal-response prototype's three tests. Rebuild and
requalify the final integrated tree.

A separate ordinary no-tail Ring test is being added for the first-main phase
experiment: attaching a tail itself admits second main, so the stale-tail test
alone cannot prove the new Ring admission gate.
