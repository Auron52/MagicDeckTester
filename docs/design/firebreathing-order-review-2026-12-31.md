# Firebreathing: complete action order for review

**Status:** Draft for user review. The current goldfish list has twelve
distinct nonland cards and no deck-specific cast order. The generic
report puts every creature ahead of all the mana artifacts and Braid.
This draft changes no source default. The deck searches one main phase;
"late" below means late in that main, with Braid's separate upkeep
response window still available.

## Preferred sequence for a selected main-phase line

| Order | Action | Reason |
|---:|---|---|
| Land | Play the selected Snow-Covered Mountain or Myriad Landscape | A Mountain can pay this turn; Landscape enters tapped. The land choice and whether to hold a drop stay searched. |
| 1 | Cast Extraplanar Lens | Its imprint can double later Snow-Covered Mountain taps in this line. The imprint target or decline remains a separate choice. |
| 2 | Cast Braid of Fire | Establish the growing upkeep mana engine; it supplies no mana in the current main. |
| 3 | Cast Wayfarer's Bauble | Its eventual basic land enters tapped. Its sacrifice activation is a separate action below. |
| 4 | Cast Pyroclasm, if selected | Resolve symmetric two-damage sweeps before deploying a face-down Akroma or other vulnerable creature. The passive goldfish usually gives no reason to select it. |
| 5 | Cast Akroma, Angel of Fury face down for {3}, if this mode was selected | Early 2/2 deployment; turning her face up is a separate action. The hard-cast mode belongs after the cheaper bodies below. |
| 6 | Cast Skyship Stalker | Cheapest ordinary body; a separately paid {R} can give it haste before combat. |
| 7 | Cast Moltensteel Dragon | Its cast may pay Phyrexian pips with mana or life. Its later pump is a separate combat action. |
| 8 | Cast Inferno Titan | Its entry deals three to the opponent; its later attack repeats that trigger. |
| 9 | Cast Inferno of the Star Mounts | Haste makes it a current-turn attacker; red mana left for combat can raise its power to twenty. |
| 10 | Cast Akroma, Angel of Fury normally for {5}{R}{R}{R}, if this mode was selected | The high-cost cast follows the cheaper bodies; its red pump and morph alternative remain distinct. |
| 11 | Cast Temur Battle Rage | A chosen creature must already be present; the target and whether the spell is used in the upkeep response are searched. |
| 12 | Cast Lightning Bolt | Efficient face damage before the final X-mana sink. |
| 13 | Cast Comet Storm | Spend the remaining useful mana on X; its multikicker count and distinct targets stay searched. |

Akroma occupies one card slot with a mode-specific position. The
candidate cast is either face down or normal; the order never asks to
cast the same physical card twice. Duplicate copies of another card
follow one another at its listed position. The sequence is an assertion
about the selected casts, not a requirement to cast a held card. The
mana analyzer may test other legal orders; a better fixed-cast line
would require a specific reviewed amendment.

## Other action windows to review

1. At upkeep, each Braid of Fire adds red mana after its age counter.
   The searched response can spend that expiring mana on Lightning
   Bolt, Comet Storm, Temur Battle Rage targeting an existing body,
   Akroma's face-up action, or an attacking creature's red pump. The
   spend and target choices remain searched; the main-phase sequence
   does not rank mutually exclusive upkeep spends.
2. Extraplanar Lens chooses an owned land to imprint or declines.
   The searched choice should usually prefer an already-tapped Snow
   Mountain when another Snow Mountain will use the bonus, but this
   draft does not fix a physical target.
3. A cast Bauble may be sacrificed for {2} and tapped; a ready Myriad
   Landscape may be sacrificed for {2} and tapped. Both fetch tapped
   Snow Mountains, so their activations normally follow the casts they
   can pay for. Their exact timing and basic counts stay searched.
4. Skyship Stalker's {R} haste activation follows its cast and precedes
   combat when selected. Akroma may turn face up during the upkeep
   response or before combat. Ordinary red firebreathing, Moltensteel's
   red-or-life pump, and Temur Battle Rage's double strike all affect
   the same combat damage calculation; the pump quantities remain
   searched or handled by the existing combat converter.

**Review points:** the Lens → Braid → Bauble investment order, Pyroclasm
before new bodies, Akroma's mode-specific positions, Titan before the
hasty Star Mounts, and Bolt before Comet Storm. After review, implement
as a deck-only default-off arm, verify the report and controlled lines,
then compare paired standard and 2HG games. Do not infer a general
funding exception from this draft.
