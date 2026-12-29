# Firebreathing: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. This covers all twelve distinct nonland names and both land
names in the current 60-card list. `FirebreathingProvider` currently has
no deck-scoped cast-order hook. The upkeep mana window, morph action,
land search, self-haste, and combat pump are separate decisions; the
main-phase ranks below must preserve those existing searched choices.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play Snow-Covered Mountain | Prefer before casts that need its mana. Keep the option to decline the drop and to cast a payable draw or ramp action first if that changes the available line. Matching Snow Mountains supply extra mana after Lens imprints one. |
| Land | Play Myriad Landscape | Prefer an early tapped entry when no Snow Mountain is needed for this turn's casts. A later Snow Mountain may be required to pay a red-heavy spell or preserve a Lens imprint choice; keep the land selection searched. |
| 1 | Cast Braid of Fire | Its cumulative-upkeep red mana grows over later turns and can fund an instant, morph turn-up, or pump in the upkeep window. It does not fund ordinary main-phase sorcery casts. |
| 2 | Cast Wayfarer's Bauble | One-mana setup before threats. Its `{2},{T},sac` land-search activation is a separate action; the fetched Snow Mountain enters tapped. Let the search activate it as soon as doing so improves later mana, including the turn Bauble entered. |
| 3 | Cast Extraplanar Lens | Imprint a searched land, usually Snow-Covered Mountain. Prefer it before a later cast that needs doubled mana, while preserving the choice to decline the imprint or defer Lens when exiling a land would strand the turn's threat. |
| 4 | Cast Akroma, Angel of Fury face down for `{3}` | Early body and later morph turn-up. This is an alternative cast of the same card, not a second copy in the order. |
| 5 | Cast Skyship Stalker | Four-mana body with a searched `{R}` self-haste activation and combat pump. Put it in play before Temur Battle Rage and leave haste mana when an immediate attack is chosen. |
| 6 | Cast Moltensteel Dragon | Its Phyrexian cast pips and later red/life pump are searched. It has no self-haste, so an earlier entry gives it an earlier attack. |
| 7 | Cast Inferno of the Star Mounts | Haste gives an immediate attack. The combat pump and exact-power-20 damage rider use leftover mana after the chosen casts. Move it before an earlier body when that produces a faster lethal attack. |
| 8 | Cast Inferno Titan | Its enter damage happens immediately and its attack damage on later turns. Keep the chosen damage division and later firebreathing separate from this cast rank. |
| 9 | Cast Akroma, Angel of Fury face up for `{5}{R}{R}{R}` | Alternative to the face-down cast. If Akroma is already face down, the `{3}{R}{R}{R}` turn-up action is a separate searched special action and can occur in the upkeep window using Braid mana. |
| 10 | Cast Temur Battle Rage | Prefer after the chosen attacker is present and before combat. Its searched target gains double strike; cast in upkeep with Braid mana when a ready creature and the next attack make that timing useful. |
| 11 | Cast Lightning Bolt | Flexible face damage after board development when mana allows; move earlier for an immediate lethal. |
| 12 | Cast Comet Storm | Search X and kicker targets from remaining mana, including Braid's expiring upkeep mana in its own priority window. An upkeep cast is not delayed to this main-phase slot. |
| 13 | Cast Pyroclasm | Symmetric two-damage sweep, ordinarily inert or harmful in a passive-opponent goldfish. If a relevant opposing creature requires it, prefer before deploying our vulnerable creatures; preserve the searched choice not to cast it. |

**Activated and delayed actions.** Activate a held Myriad Landscape's
`{2},{T},sac` land search when it improves the next turns; its searched
activation cannot use Landscape's own tap for the `{2}` payment. Bauble's
search and Lens's imprint target are also separate choices. A face-down
Akroma may turn face up in main phase, the opponent end step, or the
Braid-funded upkeep window. A Stalker may buy haste before combat. The
combat converter spends leftover mana on the selected firebreathing
attackers, including Moltensteel's life-paid activations. Keep the
existing human-controlled activation counts and target choices.

**Review points.** Check Bauble versus Lens when both are payable; the
threat ordering among Moltensteel, Star Mounts, Titan, and hardcast
Akroma; and whether Pyroclasm belongs at the end with its before-threat
exception. The table orders preferred actions, not mandatory casts.
After review, implement a deck-only default-OFF arm, pin the Braid
upkeep and Lens-to-Stalker same-turn lines, then measure paired standard
and 2HG outcomes with exact slower-game replays.
