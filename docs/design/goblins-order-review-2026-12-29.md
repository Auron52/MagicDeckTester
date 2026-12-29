# Goblins: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. The current main deck has eighteen distinct nonland names and
three land names. It has no deck-scoped complete order. This replaces
the tied 2026-10-14 agent draft with a distinct position for every name.
The USER's earlier instruction that Piledriver comes before a lord is
retained. The existing search of both main phases stays in place.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play Mountain, Three Tree City, or Cavern of Souls | Prefer the chosen land before casts it funds. Keep the choice of red source searched: Cavern's coloured mana pays only the chosen creature type, and Three Tree City's scaled red mode depends on the Goblin count. The search may decline the drop. |
| 1 | Cast Aether Vial | It needs future upkeep counters before it can put a creature, so prefer an early turn. Its tap-and-put action is separate from the cast order. |
| 2 | Cast Goblin Warchief | Reduces later Goblin spell costs and gives haste; put it before every same-turn Goblin it discounts. A Vial put of it has its own searched timing. |
| 3 | Cast Goblin Lackey | One-mana attacker that may put a Goblin permanent after combat damage. Its cheat target stays searched. |
| 4 | Cast Skirk Prospector | One-mana sacrifice mana source; a newly cast copy can fund a continuation after entry, while an already-held source may sacrifice Goblins before other casts. |
| 5 | Cast Mogg War Marshal | Two bodies on entry and another token when it dies. Its upkeep echo payment is a separate searched choice. |
| 6 | Cast Goblin Piledriver | Ahead of all lords as the USER directed. The attack trigger counts other attacking Goblins when attackers are declared. |
| 7 | Cast Stingscourger | Its opposing-creature bounce is usually inert against the passive goldfish opponent; its upkeep echo choice stays separate. |
| 8 | Cast Rundvelt Hordemaster | Lord and Goblin-death watcher. Put it before later sacrifices and a duplicate Muxus legend-rule death when possible. |
| 9 | Cast Goblin Chainwhirler | Immediate one damage to each opponent and opposing creature; can be an immediate lethal cast. |
| 10 | Cast Pashalik Mons | Goblin-death damage watcher before later sacrifices or a duplicate legend; its `{3}{R}` sacrifice-to-tokens ability is separate. |
| 11 | Cast Goblin Chieftain | Lord with haste for other Goblins, after Piledriver but before an attack it enables. |
| 12 | Cast Goblin King | Static lord after Piledriver. Its mountainwalk is inert against the passive opponent's empty blockers. |
| 13 | Cast Krenko, Mob Boss | Token engine. Its tap action follows the chosen creature casts when those bodies increase X, but can move earlier for an immediate benefit. Warchief or Chieftain may give it haste. |
| 14 | Cast Twinshot Sniper | Body with immediate two damage. Its `{1}{R}` channel for two damage is an alternative action from hand, not a second copy of the card in the order. |
| 15 | Cast Siege-Gang Commander | Enters with three tokens. Its `{1}{R}`, sacrifice-a-Goblin damage activation remains a separate choice. |
| 16 | Cast Muxus, Goblin Grandee | Resolve its reveal before Matron searches so the tutor sees the actual post-reveal board and library. Earlier bodies also improve Muxus's later attack. |
| 17 | Cast Lightning Bolt | Direct face damage after the board setup; move earlier for an immediate lethal or to use a red source before a sacrifice. |
| 18 | Cast Goblin Matron | Tutor last by preference so its chosen Goblin reflects this main's board and remaining mana. Move it earlier when the fetched card can be cast, Vial-put, or Lackey-put this turn. |

**Ability and phase windows.** Aether Vial gains a searched upkeep
counter and may put an equal-mana-value creature from hand. An already
controlled Skirk can sacrifice Goblins for mana; the existing pre-cast
float and post-entry continuation remain. Three Tree City's scaled
mana ability should see bodies already entered when the chosen line can
pay for them. Krenko and Siege-Gang activations, Twinshot channel,
Mogg/Stingscourger echo, and Lackey's combat-damage put are their own
actions. A Vial put is not a cast and does not consume the cast rank.
Keep both main phases searchable: casting a Goblin before combat may
increase Muxus's attack even when that new Goblin cannot attack.

**Review points.** The largest decision is Matron's late preference:
the older draft documented a depth-zero advantage for an early Matron
continuation, while a late Matron makes later tutor ranking reflect the
post-cast board. Please also check Vial ahead of Warchief, Hordemaster
before the other lords, and the order of the two damage bodies. After
review, implement the complete deck-only order behind a default-OFF
switch and measure paired standard and 2HG games with exact slower-game
replays, including Matron, Vial, Skirk, and Muxus lines.
