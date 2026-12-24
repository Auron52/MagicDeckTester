# Reduce Cost Sorceries: cast-order draft (2026-12-24, for USER review)

**Status: (D) no order of its own, agent draft below.**

**ROUTING HAZARD (an integration finding).** On my reading of the routing scan, Grim Tutor / Diabolic Revelation
(`tutor_to_hand`), Enlightened Tutor (`tutor_to_top`) and the fetchlands (`fetch_land_types`) set the `anti` signature.
That routes the deck to **`AntiLifegainProvider`**, whose tutor narrowing hunts lifegain-to-loss enablers this list does
not run (the Goblin-Matron misroute class). The deck needs a `ReduceCostSorceriesProvider` routed ahead of `anti`.

Card facts: `src/cards/data/cards.json` for the existing cards. The ten unimplemented cards come from
`logs/control-decks/Reduce Cost Sorceries/*.json` and `scryfall-oracle.json`. Semblance Anvil takes {2} off spells that
share a type with the card it exiled, generic mana only. In this list that is nearly always a sorcery.

## Mechanism

* **Order.** `ReduceCostSorceriesProvider::CastOrderRank`, distinct ranks keyed on params, plus `CastOrderTotalByName`.
  It sits behind `MTG_RCS_ORDER`, default OFF until the USER approves. The same order serves goldfish and the duel's
  own-turn search.
* **Graveyard casts.** Increasing Ambition's flashback rides the sequence at its own slot (`MTG_GY_CAST_IN_SEQUENCE`,
  default on).
* **Instant at their end step.** Enlightened Tutor at the opponent's end step is the duel option (b), outside the order.
* **No main 2.** `DeckUsesSecondMain` is false, so every cast is main 1. This deck is all sorceries, so it barely matters
  (README question).

## Proposed order (one card per position)

| # | Card | main | Why |
|---:|---|---|---|
| 1 | Land drop | m1 | A fetch (Marsh Flats, Verdant Catacombs, Windswept Heath) cracks on play. Its **shuffle** must come before any top-of-library placement and before Approach goes 7th from the top. |
| 2 | Thoughtseize | m1 | Information before commitments (duel: see the hand, take the answer). {B} gets no Anvil discount and nothing else interacts with it. Its 2 life comes before Timely. |
| 3 | Utopia Sprawl | m1 | Ramp. On an untapped Forest it pays for itself, so it goes ahead of the {3} Anvil. |
| 4 | Semblance Anvil | m1 | The reducer goes before every sorcery it discounts (principle 2). The imprint choice is searched (order question below). |
| 5 | Search for Tomorrow | m1 | Ramp: an untapped basic enters this turn, for {G} under Anvil. It shuffles, so it goes before any top placement. |
| 6 | Toxic Deluge | m1 | Sweeper (duel only; `goldfish_inert`, so never cast in goldfish). It goes before our own creature makers (Promise's Demon, Timely's Soldiers), and its X life comes before Timely. |
| 7 | Farewell | m1 | Sweeper, modes searched. It goes before our creature makers. If those are cast first, the mode set has to spare creatures, or it exiles them. |
| 8 | Syphon Mind | m1 | Draw first (principle 1): it re-solves before the tutors choose. Duel: the opponent discards. |
| 9 | Promise of Power | m1 | Draw five re-solves the turn. The Demon's X is the hand size once Promise leaves the hand, so an early cast makes it biggest. 5 life, before Timely. |
| 10 | Grim Tutor | m1 | Tutors come after the draws, so they fetch what is still missing. Grim shuffles. 3 life, before Timely. {B}{B} under Anvil. |
| 11 | Increasing Ambition | m1 | Same role ({2}{B} under Anvil). Flashback: two cards, e.g. Approach + Anvil or Debt. |
| 12 | Diabolic Revelation | m1 | X-package tutor; the shuffle comes after the cheaper tutors. |
| 13 | Enlightened Tutor | m1 | After every shuffle this turn, so its card stays on top for the next draw (finds Anvil). Duel: end step. |
| 14 | Mind Twist | m1 | After Thoughtseize has picked the best card. An X sink spends what is left; it is the smaller of the two sinks. |
| 15 | Timely Reinforcements | m1 | After every life payment, so "less life than an opponent" holds. **Before** Debt's gain and Approach's +7, which would turn that clause off. |
| 16 | Debt to the Deathless | m1 | The finisher X sink: X = the rest of the mana (Anvil takes {2} off the X-inclusive generic). Its gain comes after Timely. |
| 17 | Approach of the Second Sun | m1 | **Last, after every shuffle this turn.** Cast #1 goes 7th from the top, so a later fetch, Search for Tomorrow or tutor in the same turn would bury it. Cast #2 must come from hand, so the tutor that found it precedes it. |

## Goldfish vs duel

The order is the same for both:
* Goldfish: Thoughtseize, Mind Twist and Syphon Mind hit the passive opponent's dealt hand (integration Q6, free-turn
  fairness). Farewell and Deluge are dead (Deluge never cast).
* Duel: the sweepers and the discard are real, and Timely's token half can be live.

Avoiding shuffles on the turns after Approach #1 is a search-priced cost, not an order item.

## For the USER's review: the Anvil imprint order (ORDER only, every choice stays searched)

Toxic Deluge, Farewell (a copy beyond the first), Timely Reinforcements, Mind Twist, Syphon Mind, Thoughtseize, Search for
Tomorrow, Promise of Power, Diabolic Revelation, Debt to the Deathless, Grim Tutor, Increasing Ambition, Approach of the
Second Sun, Semblance Anvil. A second Anvil comes last: imprinting an artifact discounts only the remaining Anvils.
Utopia Sprawl and Enlightened Tutor share a type with no other card, so the draft's sound fold drops them.

## Provisional positions

Not implemented: Semblance Anvil, Debt to the Deathless, Increasing Ambition, Timely Reinforcements, Farewell, Approach of
the Second Sun, Mind Twist, Thoughtseize, Syphon Mind, Promise of Power. That is 10 of the 16 nonland cards; they need
P2, P4, P13 and P20 plus W1-3. Indatha Triome is data on `wip/ctl-w1`.

## Questions for the USER

1. **Draws (Syphon, Promise) before the tutors?** This gives up Enlightened-to-top-then-draw-it-this-turn (one copy).
   Default: **draws first**.
2. **Anvil imprint order above?** Default: **as listed**. In the duel Farewell and Deluge are live, so you may want them
   later in it.
3. **A searched main 2 for this deck in the duel** (README-batch-D). Default: no change.
