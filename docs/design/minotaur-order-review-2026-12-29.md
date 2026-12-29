# Minotaur: complete current main-deck order proposal

**Status:** unreviewed draft; no order arm is enabled or validated. This
refreshes the 2026-10-14 draft into distinct positions for the current
60-card main deck. Its sideboard is outside the goldfish order.

The deck has 12 distinct nonland main-deck cards. It uses one main phase;
the report's m1/m2 labels are inert. An existing Aether Vial put is
sequenced at the position of the creature it puts. That put is not a
cast and does not receive Ragemonger's discount.

| Position | Action | Reason |
|---:|---|---|
| Land | Play a land | No draw engine is in the main deck. Rakdos Carnarium keeps its existing after-casts exception so it can bounce a spent land. |
| 1 | Cast or Vial-put Ragemonger | A cast Ragemonger reduces later Minotaur spells by `{B}{R}`. |
| 2 | Cast or Vial-put Sethron, Hurloon General | Later nontoken Minotaur entries make 2/3 tokens; Ragemonger first can discount Sethron's cast. |
| 3 | Cast or Vial-put Gnarled Scarhide as a creature | Cheapest body after the enablers. Its creature mode creates a Sethron token. |
| 4 | Cast or Vial-put Slaughter-Priest of Mogis | Two-mana body; it may later gain power from a sacrifice. |
| 5 | Cast or Vial-put Burning-Fist Minotaur | Two-mana body; its discard pump is a later searched action. |
| 6 | Cast or Vial-put Deathbellow Raider | Two-mana body; its regenerate rider is inert in goldfish play. |
| 7 | Cast or Vial-put Rageblood Shaman | Lord before combat, adding power to the remaining team. |
| 8 | Cast or Vial-put Neheb, the Worthy | Its hand-size anthem is evaluated at combat; earlier cheap casts can empty the hand. |
| 9 | Cast or Vial-put Boros Reckoner | Its three red hybrid pips add three devotion for Fanatic. |
| 10 | Cast or Vial-put Kragma Warcaller | Haste and attack pump apply to the full team by combat; it adds a red pip before Fanatic. |
| 11 | Cast or Vial-put Fanatic of Mogis | Its ETB damage reads all earlier red devotion, including its own red pip. |
| 12 | Cast Gnarled Scarhide for bestow | The alternate Aura mode does not enter as a Minotaur or add red devotion; use it after the bodies when the search chooses that mode. |
| 13 | Cast Aether Vial | A newly cast Vial cannot put a creature until a future upkeep charge. |
| 14 | Activate Sethron's team pump/haste | After entry and before combat if chosen; fresh bodies need the haste before attackers are declared. |
| 15 | Activate Burning-Fist's discard pump | After casts so a needed card is not discarded early; before combat if chosen. |
| 16 | Activate Slaughter-Priest's sacrifice outlet | After Sethron's token creation; before combat if sacrificing a token for Priest's power is chosen. |

Positions 1, 2 and 11 follow the October draft's measured dependencies:
Ragemonger pays for Sethron, Sethron sees later Minotaurs, and Fanatic
sees earlier red pips. The distinct positions among the other bodies are
a cheap-first, then lord/payoff tie-break proposal. They are not claimed
to dominate every state. The search still chooses which casts and
activations belong in the line; the payable-order fallback may choose a
different sequence when the preferred one cannot pay.

Before USER review: implement the full list behind a default-OFF
Minotaur arm, test Ragemonger/Sethron/Fanatic and Vial-put positions,
measure paired standard and 2HG games at shipped settings, replay every
slower game at depth 8/unlimited budget, and check the oracle census.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Blood Crypt**, **Mountain**, **Rakdos Carnarium**, **Unclaimed Territory**, **Bloodstained Mire**, **Secluded Courtyard**, **Cavern of Souls**. The land drop and each land activation remain separate actions under the existing deck rules.
