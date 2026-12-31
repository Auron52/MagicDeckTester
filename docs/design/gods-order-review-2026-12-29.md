# Gods: complete action-order draft

**Status (2026-12-31):** Full order USER approved and implemented default ON
after the paired gate below; shared smoke and landing remain pending. The
current main deck has twenty-three distinct nonland
names and seven land names. The USER-approved goldfish policy prunes
autonomous God hardcasts through turn eight and normally assembles a
graveyard/Replenish line. Ranks 9–23 therefore describe the preferred
order if those casts are available in human/unpruned play or a later
policy, not an instruction to enable God hardcasts.

| Position | Action | Preferred condition |
|---:|---|---|
| Land | Play the chosen land | Prefer the colour and threshold line the search can pay. Keep Coliseum threshold, charge/depletion faces, and damage from City of Brass separate. |
| 1 | Cast Faithless Looting | Draw/discard before committing to a payoff; its graveyard flashback is a separate cast at this position. Optional replacement by dredge remains at each draw. |
| 2 | Cast Careful Study | Second draw/discard setup with the same live dredge/discard policy. |
| 3 | Cast Magus of the Bazaar | Setup a later tap/draw/discard activation; summoning sickness and the current upkeep experiment remain unchanged. |
| 4 | Cast Life from the Loam | Return chosen land cards from the graveyard when land development matters; dredge on a later draw remains separate. |
| 5 | Cast Stinkweed Imp | Body/defense line only if selected; usually a dredge card rather than a hardcast. |
| 6 | Cast Golgari Grave-Troll | Body line only if selected; usually the highest-mill dredge replacement. |
| 7 | Cast Mystic Retrieval | Return a useful instant/sorcery from the graveyard; its flashback route is a distinct cast at this slot. |
| 8 | Cast Replenish | Main payoff after selected loot/dredge actions put Gods in the graveyard. It returns the available enchantments as one entry batch. |
| 9 | Cast Kruphix, God of Horizons | If hardcast is allowed, bank otherwise unused mana at phase boundaries before other costly casts. |
| 10 | Cast Karametra, God of Harvests | Creature-cast land search before subsequent creature casts when a target exists. |
| 11 | Cast Purphoros, God of the Forge | Creature-entry damage watcher before selected creature entries. |
| 12 | Cast Phenax, God of Deception | Opponent-mill activation is separate and must compete with attacking; keep the USER's mass-mill autonomous rule. |
| 13 | Cast Xenagos, God of Revels | Beginning-of-combat power/haste choice uses the live board and remains separate. |
| 14 | Cast Iroas, God of Victory | Combat static before selected attacks. |
| 15 | Cast Nylea, God of the Hunt | Trample and pump before combat when relevant; pump activation is separate. |
| 16 | Cast Purphoros, Bronze-Blooded | Haste before combat; its hand-put activation and delayed sacrifice remain separate. |
| 17 | Cast Pharika, God of Affliction | Graveyard-exile/Serpent choice is searched separately under the current class rule. |
| 18 | Cast Athreos, God of Passage | Death watcher before selected sacrifice/death lines. |
| 19 | Cast Athreos, Shroud-Veiled | End-step coin choice and later return use their own timing. |
| 20 | Cast Keranos, God of Storms | First-actual-draw upkeep trigger begins on later turns. |
| 21 | Cast Mogis, God of Slaughter | Opponent-upkeep trigger begins on a later boundary. |
| 22 | Cast Klothys, God of Destiny | First-main graveyard choice is a later boundary action. |
| 23 | Cast Ephara, God of the Polis | Upkeep draw depends on creatures entering during the previous turn. |

The land row covers Reflecting Pool, Gemstone Mine, City of Brass,
Cephalid Coliseum, Tendo Ice Bridge, Vivid Creek, and Forest. The seven
sideboard God names are not in this current goldfish main deck.
Coliseum's threshold draw/discard, Magus activations, every individual
dredge replacement, loot discard, flashback, Phenax taps, Pharika
targets, Karametra land search, and Replenish batch entry are distinct
searched actions. The current Gods-only dredge/discard and hardcast
rules remain in force. A total rank must preserve payable-order rescue
and the already selected plan's discard choices.
The reviewed order asserts that no other legal sequence of the same
selected casts plays better; a contrary mana-analyzer result calls for
review of that specific line.

**Validation plan.** Validate with paired standard and 2HG
games plus graveyard/Replenish, Coliseum threshold, and Phenax lines.
Faithless Looting and Careful Study open draw breakpoints, making their
cast sets order-opaque by default. The approved ranks require the
provider's `OrderOpaqueCastsByRank` opt-in so both search and execution
honor them. An initial paired run without that opt-in left all completed
Gods digests and work counts identical; it does not validate the reviewed
order. The corrected arm must be built and measured separately.

**Runtime order witness (2026-12-31).** In paired standard game 50, both
arms win on turn five with Replenish. The old turn-four main casts Careful
Study then Faithless Looting; the reviewed arm casts Faithless Looting then
Careful Study, exactly the approved rank preference. Earlier actions and
the turn-five payoff match. This confirms that the opt-in affects live
play rather than only the static report.

**Paired adoption gate (2026-12-31).** The corrected arm completed 1,000
standard and 500 2HG paired games on disjoint indices. Every win turn
tied. The play digest changed in 22 standard and 11 2HG games, so the
order reaches decisions. Standard work units were 47,837,138 →
47,861,773 (+0.05%) and CPU 11,741,416 → 11,825,914 ms (+0.72%).
2HG work units were 29,420,602 → 29,457,628 (+0.13%) and CPU
7,438,204 → 7,311,600 ms (−1.70%). With no slower game to classify
and negligible work change, the approved order is enabled by default.
Artifacts are under
`/workspaces/MagicDeckTester/build/scratch/gods-opaque-order-20261230/`.
