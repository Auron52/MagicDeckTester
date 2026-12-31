# Treefolk: complete action-order draft

**Status (2026-12-31):** Proposed for user review. No implementation or
default change is authorized by this draft. It covers all twelve distinct
nonland names in the current 60-card goldfish deck, plus the land drop and
the meaningful activated and triggered actions.

The current `TreefolkProvider` has no deck-specific cast rank. Its report
puts Bosk Banneret in a reducer tier, ties the other creatures, and puts
Burgeoning after them. It searches Generous Ent's Forestcycling separately.
The deck plays one main phase.

| Preferred position | Action | Reason |
|---:|---|---|
| A | Forestcycle Generous Ent, **if that action is selected** | Get the Forest before spending the land drop or setting the library top with Harbinger. If the existing land cannot pay `{1}`, play a land first. Cycling and casting Ent are alternative uses of that card. |
| Land | Play a Forest | The only land name in the current main deck. Normally use the drop before spells; a selected, payable Ent cycle may precede it to find the Forest. The player may decline the drop. |
| 1 | Cast Scurry Oak | Its evolve and Squirrel triggers benefit from later creature entries. Prefer Oak before a selected Harbinger or Banneret when the whole selected line remains payable. |
| 2 | Cast Treefolk Harbinger | Search a Treefolk or Forest to the top; the target and decline choice remain searched. Keep a selected Ent cycle ahead of this tutor so cycling does not shuffle away the chosen top card. |
| 3 | Cast Bosk Banneret | Reduce the generic cost of later Treefolk casts. **Named funding exception:** put Banneret before Scurry Oak when its discount is required to pay the selected line. It does not reduce Harbinger's `{G}`. |
| 4 | Cast Heartwood Storyteller | A body and a Treefolk count for Dourbark. In this passive goldfish, casting the selected Burgeoning after Storyteller gives the opponent another land draw, which may supply a later opponent land play for Burgeoning. |
| 5 | Cast Burgeoning | Establish its opponent-land trigger before passing the turn. The triggered land put, including the choice to decline, remains separate on the opponent's turn. Its position relative to Storyteller is specific to passive goldfish; giving an active 1v1 opponent a card has a different cost. |
| 6 | Cast Leaf-Crowned Elder | Start its kinship free-play opportunity at the next upkeep; the top-card look, reveal, and play are separate choices at that upkeep. |
| 7 | Cast Dungrove Elder | Its size uses the current Forest count; land entry precedes it. |
| 8 | Cast Wickerbough Elder | A Treefolk body that enters with a -1/-1 counter. Paying `{G}` and removing that counter to destroy a legal artifact or enchantment is a separate activation before combat if selected. |
| 9 | Cast Timber Protector | Its static +1/+1 applies to the other Treefolk already deployed and to later entries. |
| 10 | Cast Dauntless Dourbark | Its entry size counts both Forests and Treefolk, so the preceding selected Treefolk make it larger and more likely to evolve Scurry Oak. |
| 11 | Cast Generous Ent | Its 5/7 body can evolve Oak and receives the later Guardian pump. Its Food creation resolves on entry; a Food sacrifice is a separate action. |
| 12 | Cast Great Oak Guardian | Last creature before combat so its one-turn +2/+2 and untap affect every selected creature already on the battlefield. The current goldfish implementation applies its entry effect to our side. |

The rank governs the sequence of **selected** casts. It does not require
casting all affordable cards. The specific Banneret funding and Ent
cycle/land exceptions above are the only proposed departures. If the
mana analyzer finds a better legal order of the same selected actions,
that is a counterexample to investigate and review, rather than an
implicit permission to add a general reorder rule.

Potentially sensitive slots for review are Scurry Oak before Banneret
(one more evolve event when the extra generic mana is affordable) and
Timber Protector before Dourbark (the latter's entry can be large enough
to evolve Oak). A later cast of Protector can sometimes cause a
different evolve sequence, so the order must be measured after review.
No current play or performance claim is made here.
