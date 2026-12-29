# Treefolk: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. This covers all twelve distinct nonland names and Forest in
the current main deck. `TreefolkProvider` keeps the full searched
Harbinger target menu; the existing reference games chose targets from
across that menu, so this order must not narrow it.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play Forest | Prefer before a cast it funds. A later Forest increases Dungrove Elder and Dauntless Dourbark power and can be reserved for Burgeoning's opponent-land trigger when that line is better. The search may decline a drop. |
| 1 | Cast Burgeoning | Establish it before the opponent's next land entry so a Forest in hand can enter then. Its put action is a separate trigger. |
| 2 | Cast Treefolk Harbinger | Search a Treefolk or Forest to the top; the full target choice remains searched. A later Leaf-Crowned Elder kinship can use the prepared top card at upkeep. |
| 3 | Cast Bosk Banneret | Reduce the generic cost of later Treefolk and Shaman spells, including same-turn casts where the sequential payer can use the discount. |
| 4 | Cast Leaf-Crowned Elder | Establish its kinship upkeep before the next turn. The free play on a matching top card is a separate searched decision, not a main-phase cast rank. |
| 5 | Cast Scurry Oak | Put the evolve/token watcher down before larger creatures that may give it a counter and Squirrel. |
| 6 | Cast Dungrove Elder | Forest-scaled body. Its power is read at combat, so a later Forest still increases it. |
| 7 | Cast Dauntless Dourbark | Scales with Forests and Treefolk; its trample condition reads the board at combat. |
| 8 | Cast Heartwood Storyteller | Treefolk body with a noncreature-spell draw trigger for that spell's opponent. Prefer after our Burgeoning when both are cast this turn. |
| 9 | Cast Timber Protector | Lord and protection for other Treefolk/Forests before combat or a destructive effect. Its static buff works on bodies already present. |
| 10 | Cast Wickerbough Elder | Removal body. Its `{G}`, remove-a-counter artifact/enchantment destruction is separate and usually has no passive-goldfish target. |
| 11 | Hardcast Generous Ent | Large body and Food on entry. Its `{1}` Forestcycling is an alternative early hand action, not a second name in the order. |
| 12 | Cast Great Oak Guardian | Put its +2/+2 and untap trigger after the creatures it should affect, before combat when it enables a stronger attack. The target player remains searched. |

**Activated and delayed actions.** Generous Ent may Forestcycle early
when a land is needed; the resulting search and shuffle can change a
Harbinger-prepared top card. Harbinger's top placement and Leaf-Crowned
Elder's next-upkeep kinship should therefore be evaluated in the actual
draw/search order. Scurry Oak's evolve and token triggers happen on
later entries. Burgeoning's opponent-land put, Wickerbough Elder's
counter-removal activation, Generous Ent's Food activation, and Great
Oak Guardian's flash timing remain separate decisions. The table
orders selected plays and never forces a payable card to be cast.

**Review points.** Check Leaf-Crowned Elder relative to Scurry Oak and
the Forest-scaled attackers, and whether the Guardian should always be
the last creature cast in a chosen main-phase plan. After review,
implement a deck-only default-OFF arm and validate paired standard and
2HG games, including Harbinger→kinship, Ent cycling, and
Scurry Oak→Guardian lines.
