# Firebreathing: complete action order for review

**Status (2026-12-31):** USER approved the full order. A deck-only
`MTG_FIREBREATHING_FULL_ORDER` trial implements it with the flag default OFF
pending slower-game replay and regression validation. The current goldfish list has twelve
distinct nonland cards. The generic report puts every creature ahead of
all the mana artifacts and Braid. The deck searches one main phase;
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

**Approved review points:** the Lens → Braid → Bauble investment order,
Pyroclasm before new bodies, Akroma's mode-specific positions, Titan before
the hasty Star Mounts, and Bolt before Comet Storm. The trial ranks these
casts only; it adds no funding exception. Focused and paired validation
remain open.

The first Release build passed. A focused current-source test passed one
case and 35 assertions, including the full card sequence, the separate
Akroma face-down and hard-cast positions, and the flag-off behavior.
`--cast-order-report` lists the twelve hard-cast card ranks in the approved
sequence. That static report only calls `CastOrderRank` on each card
definition, so it prints Akroma at its hard-cast rank 110; the concrete
face-down action moves to rank 105 via `CastOrderActionRank`, as the focused
test checks.

### First paired check and oracle (2026-12-31)

At shipped depth 5 / budget 20, a same-binary 300-standard / 150-2HG
paired trial used the current deck and profile. Standard had 29 faster and
two slower games (net 32 win turns earlier); 2HG had 14 faster and three
slower (net 13 turns earlier). Search work was 3.8% and 3.0% lower,
respectively. CPU was 3.0% higher in standard and 9.2% lower in 2HG.
The five slower indices are standard 137 and 281, and 2HG 2, 121 and
126. An exact depth-8/unlimited replay of standard 137 already ties at
turn six. At depth 8 / budget 1,000, standard 281 ties at turn six with
identical play digests, 2HG 2 ties at turn five with identical digests,
and 2HG 121 ties at turn seven with identical digests. 2HG 126 is still
running at that bounded setting. The unlimited replays remain active;
they are the required adoption gate. A ten-game NC check completed no
game after twelve minutes on two busy workers and was stopped. A disjoint
1,000-standard / 500-2HG holdout is queued behind the unlimited run.
Artifacts: `/workspaces/MagicDeckTester/build/scratch/reviewed-firebreathing-20261231/`.

Shipped-setting traces for standard 281 and 2HG 2 show different selected
actions before the lost turn, not a reversed order of the same casts:
standard 281 plays Myriad Landscape and Braid early in the old arm but
Mountain and Pyroclasm in the reviewed arm; 2HG 2 activates Bauble on
turn two in the old arm but casts Bolt in the reviewed arm. These are
search-decision changes and still require exact or NC classification.

The first mana-oracle run crashed at an `invalid owned main preparation`
or `invalid continuation main preparation` exception in its scripted
alternative-payment replay. The same crash occurs with the reviewed order
OFF. A separate oracle-only guard now records those invalid scripts as
UNMODELED and preserves play identity. On the reproduced single game,
the old order has eight APPLY-DROP-ORDER misses: Lens after Skyship
Stalker or Temur Battle Rage drops Lens, while Lens first pays the same
selected actions. The matching 20-game run found 33 APPLY-DROP-ORDER
misses with the old order and zero misses or oracle gaps with the
approved order. The approved arm had oracle-on/off play identity.
The guard conservatively marks alternative payments that invalidate a
pinned preparation as UNMODELED (772 approved-arm plans), so this is not
a claim that every candidate plan has been independently resolved.
The exact slower-game and full regression gates remain open.
