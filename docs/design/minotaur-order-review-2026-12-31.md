# Minotaur: complete action order for user review

**Status (2026-12-31):** Draft only. The current goldfish list has twelve
distinct nonland card names and still plays the generic cast tiers:
Ragemonger at rank 8, all ten other creatures tied at 10, and Aether
Vial at 20. This proposal gives every name a position and places
Gnarled Scarhide's bestow face separately. It has not been approved,
implemented, or validated.

| Position | Cast or action | Reason |
|---:|---|---|
| Land | Play the chosen land | Before casts by default. Rakdos Carnarium remains deferred until the chosen casts have used the land it will bounce. A fetch target and crack are separate land decisions. |
| 1 | Ragemonger | Its `{B}{R}` reduction helps later Minotaur spells. See the Sethron exception under review below. |
| 2 | Sethron, Hurloon General | Its own entry makes a token; every later nontoken Minotaur entry makes another. |
| 3 | Gnarled Scarhide, creature face | Cheapest body, and a later Sethron watcher receives its entry. |
| 4 | Burning-Fist Minotaur | First of the two-mana bodies, by fixed name. |
| 5 | Deathbellow Raider | Two-mana body, after Burning-Fist. |
| 6 | Slaughter-Priest of Mogis | Two-mana body; fetch cracks and its own sacrifice activation may pump it. |
| 7 | Rageblood Shaman | Lord before the remaining bodies. |
| 8 | Boros Reckoner | Three-mana body; damage redirection stays with combat. |
| 9 | Neheb, the Worthy | Three-mana body; its hand-size anthem is read at combat. |
| 10 | Kragma Warcaller | Haste and attack pump are live at combat even if it entered after the other bodies. |
| 11 | Fanatic of Mogis | Last Minotaur creature: its entry damage counts the red pips placed earlier this turn. |
| 12 | Gnarled Scarhide, bestowed Aura face | Aura +2/+1 after the chosen creature host enters. It adds no red devotion or Sethron trigger. |
| 13 | Aether Vial | A newly cast Vial cannot put a creature this turn. |
| After selected casts, before combat | Sethron's `{2}{B/R}` team pump and haste | A separately searched activation; use it before attackers when it is selected. |
| After selected casts, before combat | Slaughter-Priest's `{2}` sacrifice | A separately searched activation; the sacrifice pumps the Priest. |

An already-active Aether Vial's creature put follows that creature's
cast position. The Vial's upkeep counter choice stays at upkeep.
Kragma's attack pump, Neheb's anthem, Fanatic's entry damage, and
Ragemonger's reduction are automatic effects, not extra decisions.
The main-phase column is inert for this single-main deck.

The land row covers Blood Crypt, Mountain, Rakdos Carnarium, Unclaimed
Territory, Bloodstained Mire, Secluded Courtyard, and Cavern of Souls.
The current engine cracks a played Bloodstained Mire at the drop. A
newly cast Priest that already has haste could benefit from cracking
the Mire afterward; the old draft observed no such attack in its 320
sample games. This is an explicit known timing question, not a generic
permission to move land drops.

**Sethron/Ragemonger choice for review.** Ragemonger first is cheaper
and is the older draft's default. If the entire selected line remains
payable with Sethron first, Sethron → Ragemonger creates one extra 2/3
token. That is a concrete exception candidate; neither ordering should
be silently searched into the shipped preference. Please settle the
default and this exception before implementation.

The reviewed order will assert that no other legal sequence of the
same selected actions plays better. A contrary mana-analyzer line needs
its cause reviewed. After approval, stage a deck-only default-off
implementation, validate paired standard and 2HG games, and replay any
slower game at depth eight with no time budget. The 2026-10-14 draft
documents a Fanatic-before-Neheb turn-four loss and a Sethron watcher
case for focused checks.
