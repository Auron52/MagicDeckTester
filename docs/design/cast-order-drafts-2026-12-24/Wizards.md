# Wizards: cast-order draft (2026-12-24, for USER review)

**Status: (D) generic tiers only, agent draft below.** `WizardsProvider` (branch `wip/ctl-w1`,
`src/ai/DecisionProviders.h` ~5457) overrides only the legend-rule keep (USER ruling: keep the card over the Archmage
token, as a provider prune). It inherits the generic `CastOrderRank`. Under that order every creature ties at 10 and
Aether Vial sits at 20. So Archmage of Echoes, Stonybrook Banneret and Naban fall in hand order relative to the Wizards
they copy, discount or double. That tie is an order nobody chose.

Card facts are from `wip/ctl-w1`'s `src/cards/data/cards.json`. Banneret discounts generic mana only, so the {U} / {U}{U}
/ {U}{U}{U} costs (Seer, Sage, Thassa, Patron) get no discount.

## Mechanism

* **Order.** `WizardsProvider::CastOrderRank` gives each card a distinct rank, keyed on params (house style), plus
  `CastOrderTotalByName` so that two copies never tie with another card. It sits behind a new `MTG_WIZARDS_ORDER` lever,
  default OFF until the USER approves.
* **One range.** Archmage's range uses `CastOrderRankLatest` with a per-deck opt-in to the range ladder (the Hinata
  precedent). The global `MTG_ORDER_RANGE` is off.
* **Duel.** The duel's own-turn search runs the same provider on the side thread, so one order serves goldfish and duel.
  No duel-only variant is proposed. If one is ever wanted, it goes behind a duel hook (the EE `ee_cast` precedent,
  `DuelHooks.h` `t_ee_cast_draft`).
* **What the order does not cover.** Opponent-turn actions are not cast-ordered. These are the Vial put in a window,
  Vedalken AEthermage's flash (option (d)) and Azami / Triskaidekaphile draw-go (option (f)); all are menu options of
  `OpponentResponses.cpp OwnActionOptions`. Wizardcycling (Step Through {2}, AEthermage {3}) is an activation found by
  the searched cycle seed and the site-10 re-solve, not a ranked cast.
* **Main phase.** The deck has no post-combat main: `DeckUsesSecondMain` is false, and the duel copies that flag
  (`main.cpp` ~10720). So every cast is main 1, in goldfish and duel alike. The m2 column says what I would classify if
  a main 2 were enabled (README question).

## Proposed order (one card per position)

| # | Card | main (if m2 existed) | Why |
|---:|---|---|---|
| 1 | Land drop | m1 | 20 Islands + Cavern (name Wizard), so the land choice is nearly nil and no cantrip spell wants to precede it. |
| 2 | Aether Vial | m1 | Puts are activations, not casts. Nothing in the turn interacts with the cast, and it costs no Wizard discount. Earliest gives the most upkeep charges. |
| 3 | Archmage of Echoes **[range: 3 .. after #4]** | m1 | *"Whenever you cast a Faerie or Wizard permanent spell, copy it"*. Every later creature here is a Wizard. Placed first, it copies Banneret, so a token Banneret gives a second {1} off each later Wizard. It walks behind Banneret only when the set is otherwise unpayable: Banneret first makes Archmage {1} cheaper. When both orders pay, Archmage first casts the same cards and gains a token. |
| 4 | Stonybrook Banneret | m1 | A cost reducer goes before the Wizard spells it reduces (principle 2). A second Banneret is itself discounted by the first. |
| 5 | Naban, Dean of Iteration | m1 | Doubles ETB triggers of Wizards entering *after* it. It goes ahead of every ETB Wizard. An Archmage copy of Naban dies to the legend rule (keep the card), which is harmless. |
| 6 | Faerie Seer | m1 | Scry 2 first: the cheapest look bottoms junk before the deeper looks and the draws. |
| 7 | Sage of Epityr | m1 | Reorders the top 4 after the scry has cleared it. Every draw after this one is then known. |
| 8 | Serum Visionary | m1 | Draws, then scries 2, which sets up the next dig. |
| 9 | Sea Gate Oracle | m1 | Takes the better of a top 2 that the Visionary scry already shaped. |
| 10 | Aether Channeler | m1 | Last ETB creature, so its bounce mode can re-buy an ETB Wizard cast earlier this turn (Sea Gate, Visionary). Its draw mode draws the shaped top. Duel: bounce an opposing blocker (pre-combat). |
| 11 | Triskaidekaphile | m1 | No ETB. Its {3}{U} draw is an activation that sinks leftover mana after the casts. {U} with Banneret. |
| 12 | Azami, Lady of Scrolls | m1 | Taps any Wizard, summoning-sick ones included. Cast after the bodies so more of them can tap, and after the looks so her draws hit a shaped top. |
| 13 | Harbinger of the Seas | m1 | Devotion 2, ahead of Thassa. Duel: islandizes the opponents' nonbasic lands (Cyclone and Burn fetch/duals). Its position within our turn does not change that, because the opponent cannot act mid-turn. |
| 14 | Patron Wizard | m1 | {U}{U}{U}, no discount, devotion 3, ahead of Thassa. A 2/2 body until the duel tax counter lands (deferred). |
| 15 | Vedalken AEthermage | m1 | Flash. Its own-turn cast is the least valuable use, so it comes last of the creatures. Duel: the end-step flash / blocker option (d) stays offered. Usually wizardcycled. |
| 16 | Step Through | m1 | Needs two creature targets. After the creatures, our own ETB re-buys exist. Duel: bounce two opposing blockers or threats. Before Thassa, so a re-buy does not cut her devotion. |
| 17 | Thassa's Oracle | m1 | Last: *"X is your devotion to blue"*, so every permanent cast before her raises X, both for the look and for the alternate win (X >= library). |

Activations interleave through the search. Typecycling and Azami / Triskaidekaphile draws re-solve the rest of the turn.
A Vial put of Naban goes before a Vial put or cast of an ETB Wizard. That ordering is search-owned, and I note it so that
the Vial axis covers it.

## Goldfish vs duel

The order is the same for both. What differs in the duel is **holding**, and that is the hold-vs-deploy design (H0-H6),
not cast order:
* Vial up at the opponent's end step;
* AEthermage as a flash blocker;
* Azami / Trisk draws at their end step, with Wizards left untapped as blockers;
* later, Patron's counter.

The order only sequences what the search already chose to cast now. "Do nothing more" stays offered.

## Provisional positions

All 14 new cards are implemented on `wip/ctl-w1`, but none has been built or validated yet (the W1-1 build is running).
* **Harbinger** is partial: lands' entry-time abilities are not removed.
* **AEthermage** is partial: its Sliver ETB is inert.
* **Patron Wizard's duel counter is deferred.** Once it exists, Patron wants untapped Wizards on the opponent's turn,
  and #14 may need to move.

## Questions for the USER

1. **Archmage before Banneret, with a range** (Archmage first whenever the set pays, otherwise behind Banneret)?
   Default: **yes**. The alternative is plain Banneret first.
2. **Vedalken AEthermage:** do you ever hard-cast it in your own main phase, or only flash it or wizardcycle it? Default:
   own-turn cast offered at #15. No hold preference until the H-stages.
3. **A searched main 2 for this deck in the duel** (README-batch-D, cross-deck). Default: no change.
