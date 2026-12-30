# Treefolk: complete action order for user review

**Status:** Draft only. The current 60-card list uses generic cast order.
This table changes no play until the user reviews it and a measured trial
passes. Harbinger's tutor target, Ent's Forestcycling choice, and the
upkeep kinship decisions stay searched (`docs/design/analysis-Treefolk.md`).

| Position | Action | Timing and exception |
|---:|---|---|
| Cycle | Forestcycle Generous Ent when a Forest is needed | Prefer before a Harbinger tutor in the same turn, because cycling shuffles the library and could move Harbinger's chosen top card. Its tutor target remains searched. |
| Land | Play Forest | Usually before casts it funds. A land found by Ent's cycle may become this turn's drop. Burgeoning's opponent-turn land entry is a separate trigger, not this drop. |
| 1 | Cast Burgeoning | Before the next opponent land play when payable, so a held Forest can enter on that turn. The trigger's put-or-decline and land choice remain searched. |
| 2 | Cast Treefolk Harbinger | Tutor to top after any planned Ent cycle. The named target is a searched choice and the next draw consumes it. |
| 3 | Cast Bosk Banneret | Cost reduction before later Treefolk and Shaman casts. Move another cast ahead only when it is needed to pay for Banneret. |
| 4 | Cast Scurry Oak | Its evolve triggers on later larger creature entries; the Squirrel creation follows each counter event. |
| 5 | Cast Leaf-Crowned Elder | Put its future kinship reveal and free Treefolk cast online. Those upkeep choices are separate from this rank. |
| 6 | Cast Heartwood Storyteller | Establish its noncreature-spell draw trigger before any remaining noncreature cast. |
| 7 | Cast Dungrove Elder | Forest-scaled attacker. |
| 8 | Cast Dauntless Dourbark | Treefolk-scaled attacker. |
| 9 | Cast Wickerbough Elder | Enter with a counter; removing it to destroy an artifact or enchantment is a separate targeted activation at a useful window. |
| 10 | Cast Timber Protector | Lord bonus before combat and later entries. Its indestructible text is currently goldfish inert. |
| 11 | Hardcast Generous Ent | Its Forestcycling choice remains available instead of this cast; the Food entry is resolved when cast. |
| 12 | Cast Great Oak Guardian | Last cast when payable: its entry untaps and pumps the largest established team for combat. An earlier winning line remains searchable. |

The preferred ranks do not force an unpayable line. The search chooses the
cast set, and the payer may use a land or Banneret earlier when required.
Draw, tutor, cycle, kinship, and opponent-turn Burgeoning choices reopen the
appropriate decision window. The table covers every nonland name in the
current main deck and the available activated or triggered choices.

After user review, stage a deck-only default-off implementation. Validate
paired standard and 2HG play, classify slower games at depth 8 with no
budget limit, and run the scoped viewer and oracle checks before adoption.
