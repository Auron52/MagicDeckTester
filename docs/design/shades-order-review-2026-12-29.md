# Shades: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. The current main deck has fourteen distinct nonland names
and two land names. `ShadesProvider` already applies the USER's land,
tutor, max-X Exsanguinate, extort-excess, Liliana, discard, and wipe
rules. This proposal preserves them while giving every selected cast a
distinct preferred position.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play Swamp or Myriad Landscape | Prefer the live mana/land drop before casts; the existing no-idle-land rule remains. Myriad's `{2},{T},sac` search for two tapped Swamps is a separate action that can move earlier for future mana. |
| 1 | Cast Sol Ring | One-mana rock to fund Bauble, tutors, Liliana, and larger threats. |
| 2 | Cast Wayfarer's Bauble | One-mana ramp setup. Its `{2},{T},sac` basic-land search can be activated the turn it entered, but the fetched Swamp enters tapped. |
| 3 | Cast Dark Ritual | Net black mana before a chosen payoff. Keep the provider's unused-ritual restrictions; do not spend it merely because it ranks early. |
| 4 | Cast Phyrexian Arena | Begin future upkeep draws early when the life cost and tempo are acceptable. Each draw reopens the plan. |
| 5 | Cast Crypt Ghast | First affordable Swamp doubler and extort watcher; put it before later spells whose casts may pay excess extort. |
| 6 | Cast Gauntlet of Power | Choose black under the USER's colour rule; double basic Swamp taps and buff black creatures. Prefer after the cheaper Ghast when both are payable. |
| 7 | Cast Nirkana Revenant | Swamp doubler and combat mana sink. Its `{B}` pumps are handled by the existing leftover-combat-mana policy. |
| 8 | Cast Liliana of the Dark Realms | Her +1 Swamp find, lethal-only -3, and legal -6 emblem are separate loyalty actions. A +1 can supply a later land drop; the no-idle turn-end fold stays. |
| 9 | Cast Thoughtseize | Opponent-hand discard is normally inert in goldfish; the USER's self-discard exception may put Increasing Ambition into the graveyard for flashback. With Ghast, a chosen cast may add an excess-mana extort trigger. |
| 10 | Cast Hymn to Tourach | Similar discard/extort role. Its self-target option remains only when a flashback card is held. |
| 11 | Cast Diabolic Tutor | Search the USER's current conditional target menu; a chosen target may be cast in the continuation if mana remains. |
| 12 | Cast Increasing Ambition | Search one card from hand or two on the `{7}{B}` flashback route. The graveyard flashback is a separate cast mode at this position; target choice and continuation stay searched. |
| 13 | Cast Exsanguinate | Spend the remaining payable mana on the USER's maximum X after chosen mana producers and useful extort casts. In 2HG each opposing head loses X. Move earlier for immediate lethal when waiting would lose the turn. |
| 14 | Cast In Garruk's Wake | Opponent-only wipe, offered under the existing no-target/extort rule. Usually a trailing goldfish action. |

**Activated and delayed actions.** Myriad and Bauble land searches,
Liliana's loyalty modes, Arena's upkeep draw, Nirkana's combat pump,
and each Crypt Ghast extort payment remain separate decisions. The
USER's tutor target rule can prefer Exsanguinate, Nirkana or Ghast
according to lethal and mana, and never forces a target merely because
the tutor has a rank. Thoughtseize/Hymn self-discard and Wake remain
under their current state restrictions. A selected line may cast a
payable tutor before a doubler when the fetched doubler is needed this
turn; the search must keep that funding/acquisition route.

**Review points.** Check Ghast→Gauntlet→Nirkana, Arena relative to the
doublers, and the tutor/discard tail before Exsanguinate. After review,
stage a deck-only default-OFF order and validate paired standard and
2HG games with exact slower-game replays, including tutor→payoff,
Liliana emblem, and max-X/extort lines.
