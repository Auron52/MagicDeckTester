# Swamps: cast-order draft (2026-12-24, agent draft awaiting the USER's review)

**Status: (D) generic tiers only. No provider exists.** The deck has no `SwampsProvider`, no profile and no
authored order. Today it would play the generic tiers: land drop, Sol Ring at 5, creatures at 10, everything else at
20. Ties go to hand order. Card facts come from `cards.json` (Sol Ring, Loxodon Warhammer, Toxic Deluge, Worldfire) and
from the research drafts in `logs/control-decks/Swamps/`.

**Mechanism.** A new `SwampsProvider` would implement `CastOrderRank` (one rank per card, keyed by params),
`CastOrderTotalByName` and `MainPhaseOverride`, behind `MTG_SWAMPS_CAST_ORDER`. The USER decides its default. The duel
side, `SwampsDuel : DuelBase<SwampsProvider>`, inherits the same order. No duel-only rank is proposed. Exception E1
needs `ArrangeCastOrder` plus an activation slot. Loyalty abilities, equip and grandeur are activations. They run after
every cast, in `ActivationOrderRankFor` order (the Colossus precedent).

## Proposed order (one card per position; copies of a card are consecutive)

| # | Card | Main | Why |
|---:|---|---|---|
| 0 | Land drop | m1 | First. Every Swamp reader counts at resolution or at the attack: Nightmare, Korlash, Lashwrithe's Germ, Consuming Corruption's X and Mutilate's N. See E1 for Witch's Cottage. |
| 1 | Sol Ring | m1 | {1} for {C}{C}. Its mana is available for the rest of the line. |
| 2 | Hymn to Tourach | m1 | **Random discard before chosen discard.** Two random cards come first. Thoughtseize or Inquisition then takes the best card that is left. This order removes at least as much value as the reverse: with a hand of 10/5/1/1, Hymn first removes an expected 15.3 points against 14.7. |
| 3 | Mind Twist | m1 | Also random. It goes after Hymn so that X is chosen against the hand that remains. X equal to the hand size empties it, and anything above that is wasted. |
| 4 | Inquisition of Kozilek | m1 | The restricted pick (mana value 3 or less) goes before the unrestricted one. If the best card qualifies, Inquisition takes it and Thoughtseize still takes the best card left. The reverse order can strand Inquisition with no good target. |
| 5 | Thoughtseize | m1 | The last discard spell. The whole hand is revealed by now, so the threats that follow are chosen with that information. |
| 6 | Toxic Deluge | m1 | Sweepers come before any creature of ours that is cast in the same main. Deluge's -X/-X applies only to creatures on the battlefield at resolution (CR 611.2c). |
| 7 | Mutilate | m1 | Same reason. N is counted after the land drop. Our own Korlash, Nightmare and Germ die to it, so they come after it. |
| 8 | Go for the Throat | m1 | Spot removal during our own turn kills a blocker before combat. It comes before the walkers, whose minus abilities can then take a second creature. |
| 9 | Consuming Corruption | m1 | X is our Swamp count, so it comes after the land drop and after E1's grandeur. It comes after Go for the Throat because it is also the deck's lifegain, and holding it costs the least. |
| 10 | Phyrexian Arena | m2 | Its trigger is at upkeep and it does nothing this turn. |
| 11 | Sorin the Mirthless | both | {2}{B}{B}. Its -2 Vampire is a blocker. It comes before Ob Nixilis because it is cheaper. |
| 12 | Ob Nixilis Reignited | both | {3}{B}{B}. Its -3 kills a creature and its +1 draws. |
| 13 | Korlash, Heir to Blackblade | both | Main 1 when grandeur (discarding a second Korlash) or a Lashwrithe equip pays off before combat. Otherwise main 2: it is summoning sick. |
| 14 | Lashwrithe | both | The Germ dies to our own sweepers, so Lashwrithe comes after them. It comes after Korlash so that the Phyrexian equip, paid with {B} or 2 life, can move it onto Korlash. |
| 15 | Loxodon Warhammer | both | Equip {3} gives +3/+0, trample and lifelink. It goes after Lashwrithe: Lashwrithe brings its own body and Warhammer does nothing unequipped. |
| 16 | Nightmare | both | {5}{B}. It is the most expensive creature and is rarely cast with anything else. |
| 17 | Worldfire | -- | {6}{R}{R}{R}. **The list has no red source**, so it is never castable. See Q1. |

**Activations, in order, after the casts:** Korlash grandeur, then Ob Nixilis +1 and Sorin +1 (draws), then the
walkers' minus abilities, then the Lashwrithe and Warhammer equips.

## Exceptions a scalar rank cannot express (ArrangeCastOrder / activation slot)

* **E1. Grandeur before a Witch's Cottage drop.** Korlash must already be on the battlefield. Grandeur puts two tapped
  Swamps onto the battlefield, which can let the Cottage enter untapped ("unless you control three or more other
  Swamps"). Its shuffle also happens before the Cottage puts a creature card on top of the library. Done in the other
  order, the shuffle throws that card away.
* **E2. A walker's draw before the land drop.** This applies when the walker is payable without the land and the drop
  is still unused: Ob Nixilis +1, or Sorin +1 (taking a land costs 0 life). This is principle 1 (draw first). The
  exception is a Witch's Cottage that will enter untapped with a creature card in our graveyard. Then the land goes
  first, so the +1 draws (Ob Nixilis) or reveals (Sorin) the creature the Cottage put on top.

## Goldfish vs duel

The same order serves both. In goldfish, positions 2-9 are rarely reached. The research drafts propose NeverCast or
sound no-op folds for Go for the Throat, Mutilate and Consuming Corruption (prunes that still need data; plan section 8).
Hymn and Mind Twist are not offered while the target's hand is empty. Toxic Deluge is `goldfish_inert`. In goldfish the
discard spells matter only for the free-turn lock (plan Q6).

In the duel, putting discard before threats matters. It strips Unpredictable Cyclone's Remand, a Merfolk counter or
Burn's held Bolt before our Korlash or Nightmare is cast, and the reveal informs which threat to cast. The removal
instants are mostly cast on the opponent's turn. The response windows and the hold-vs-deploy design
(`duel-hold-vs-deploy.md`) handle that, not this order. Their positions here govern only an own-turn cast, such as
killing a blocker before combat.

## Not yet implemented (positions provisional)

| Wave | Cards |
|---|---|
| W1-2 | Sorin, Ob Nixilis |
| W1-3 | Consuming Corruption, Go for the Throat, Mutilate |
| W1-4 | Nightmare, Lashwrithe, Phyrexian Arena |
| P20 | Hymn, Mind Twist, Thoughtseize, Inquisition |
| P9 + P10 | Korlash: regeneration and grandeur, so E1 waits on P10 |
| W0c | Witch's Cottage |
| E11 | Toxic Deluge: castable in the duel only after this fix |

## Questions for the USER

1. **Worldfire** ({6}{R}{R}{R}) is in a list whose only sources are Swamps, Witch's Cottage and Sol Ring, so it can
   never be cast. Is it a placeholder for another card, and if so which? *Default: keep it as listed, last in the
   order.*
2. **Discard order: random first, then the restricted pick, then the unrestricted pick** (Hymn, Mind Twist, Inquisition,
   Thoughtseize). The alternative is Thoughtseize first, for the reveal. *Default: as drafted.*
3. **Phyrexian Arena in main 2**, and Korlash, Lashwrithe and Nightmare in either main (searched). The alternative is
   everything in main 1. *Default: as drafted.*
