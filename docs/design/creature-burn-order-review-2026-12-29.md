# Creature Burn: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not enabled. The
current list has seventeen nonland names and Mountain and Teetering
Peaks. `CreatureBurnProvider` inherits the Red Elementals play surface
but has no deck-local complete cast order. The preferred sequence below
keeps the deck's existing searched Peaks placement, Browbeat second
main, and pinger decisions.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play Mountain | Prefer it before casts it funds. The search may decline the drop; mana from Mountains selected for Fireblast should be spent before their sacrifice when legal. |
| Land | Play Teetering Peaks | Prefer after the chosen haste attacker is present so its +2/+0 trigger can target that body. It enters tapped, so an earlier position does not supply mana this turn. The target and the earlier land-position alternative remain searched. |
| 1 | Cast Goblin Fireslinger | Establish a repeatable one-damage tap source. Its ping versus attack is a separate choice. |
| 2 | Cast Cinder Pyromancer | Put its red-spell untap watcher in play before later red casts. A newly cast copy cannot tap until it is ready; an older copy can ping, untap on a red cast, and ping again. |
| 3 | Cast Figure of Destiny | Early body whose paid level actions can use spare mana before combat. |
| Suspend | Suspend Rift Bolt for {R} | Prefer early when this turn does not need its damage. The later upkeep cast happens before that turn's main sequence; this is an alternative to slot 15, not a second name. |
| 4 | Cast Keldon Marauders | Its enter damage occurs now, and its vanishing exit adds later damage. |
| 5 | Cast Spark Elemental | Cheap haste attacker; a later Peaks may target it before combat. |
| 6 | Cast Hellspark Elemental | Haste attacker. Its unearth from the graveyard uses this body slot and may precede a Peaks drop. |
| 7 | Cast Ball Lightning | Haste attacker with a high immediate power; put a chosen Peaks after its entry when that creates the strongest attack. |
| 8 | Cast Vulshok Sorcerer | Haste pinger; choose attack or tap damage according to the current combat policy. |
| 9 | Cast Keldon Champion | Its enter damage and haste attack resolve before later direct burn. |
| 10 | Cast Lightning Bolt | Flexible cheap damage; target stays searched. |
| 11 | Cast Magma Jet | Damage and searched scry before later draw or top-deck use. |
| 12 | Cast Searing Blaze | Prefer after a land entry for landfall when a legal opposing creature target exists. |
| 13 | Cast Price of Progress | Price the damage to both players from nonbasic lands, including a Peaks already played, before choosing this spell. |
| 14 | Cast Flame Javelin | Spend its red-heavy mana before an alternate-cost Fireblast removes Mountains. |
| 15 | Hardcast Rift Bolt | Immediate {2}{R} damage when waiting for suspend misses a kill. Its {R} suspend action is placed below as an alternative mode. |
| 16 | Cast Browbeat | Prefer after visible combat and ordinary burn when the draw helps; move before damage when the opponent would take five and that wins faster. Its existing main-2 window remains. |
| 17 | Cast Fireblast | Last ordinary burn cast so the Mountains' mana can fund earlier spells before an alternate-cost sacrifice. Move before a draw or cleanup action that would discard it. |

**Activated and delayed actions.** Figure of Destiny's paid level
activations use remaining mana before combat when the larger body
improves the attack. Hellspark's unearth is a separate graveyard action
in its body slot. Ready Fireslinger, Cinder Pyromancer, and Vulshok
Sorcerer can tap for damage; Cinder's red-spell untap may make multiple
pings possible in one turn. Keep the searched Browbeat response-ping
variant, which can change the opponent's damage-or-draw choice. The
existing end-step and post-combat lethal pinger sweeps remain in place.
Teetering Peaks' target and land position remain searched, including
after an unearth. Combat and Browbeat may make a main-2 cast useful;
this proposal keeps the current phase policy.

**Review points.** Please check the relative creature positions,
Browbeat's conditional placement, and whether Fireblast should remain
after all other ordinary burn. The table orders selected actions and
does not require every payable card to be cast. After USER review,
implement a deck-only switch and validate paired standard/2HG outcomes
with exact slower-game replays and targeted Peaks/Browbeat/pinger lines.
