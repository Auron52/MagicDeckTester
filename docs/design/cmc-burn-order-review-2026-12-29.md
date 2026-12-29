# CMC Burn: complete cast-order proposal (2026-12-29)

Deck: `decks/CMC Burn/CMC Burn.cod`, 60 cards, nine distinct nonland
names. Provider: `CmcBurnProvider`. **Draft for USER review; no order is
implemented or validated.** The current `--cast-order-report` gives all
five creature names rank 10 and all four spells rank 20. Throes of Chaos
and Blast of Genius are order-opaque, so a rank alone would not deliver
their reviewed position; implementation must order those cast sets in
both the executor and search rollout.

## Proposed order

Keep the land drop first at depth 0, and searched as part of the plan at
positive depth. The list has no cheap draw engine. A castable Blast of
Genius can draw a better land before the drop; that exception is a
separate choice below.

| Position | Card | Reason for this slot |
|---:|---|---|
| 1 | Calibrated Blast | The three-mana direct burn and its five-mana flashback are the efficient win route; both cast faces use this slot. |
| 2 | Throes of Chaos | Four-mana cascade can find a Calibrated Blast. Retrace uses the same slot and spends a land from hand. |
| 3 | Kaboom! | Five-mana reveal burn. Its searched self-target option can lower Shadow of Mortality's cost, so it precedes Shadow. |
| 4 | Blast of Genius | Draw three, then discard a high-mana-value card for damage. It precedes every creature in the list so an expensive card remains available to discard. |
| 5 | Shadow of Mortality | Its generic cost shrinks as our life falls, including from a self-targeted Kaboom!; it is the first creature to deploy. |
| 6 | Draco | Domain can reduce its cast cost, and a Draco already in play reduces Earthquake Dragon's cost by its printed mana value. |
| 7 | Earthquake Dragon | Cast after Draco when both are in the chosen plan, to use the Dragon cost reduction. |
| 8 | Autochthon Wurm | Its convoke can use creatures already on the battlefield. It stays available as a 15-damage Blast discard until the burn spells resolve. |
| 9 | Emrakul, the Aeons Torn | Its cast grants an extra turn. In a plan that casts it with other spells, resolve the regular burn and discard opportunities first. |

Every nonland name has its own position. The high-mana-value cards still
matter while uncast: Calibrated Blast, Kaboom! and Blast of Genius use
their printed mana values. The search chooses which cards to cast; this
proposal orders casts within the chosen plan. It does not force a creature
into play merely because it is affordable.

**Main phases:** retain the current two-main setup for the initial A/B.
Calibrated Blast and Kaboom! currently have a `both` report label;
Throes of Chaos, Blast of Genius and the creatures have an `m2`
baseline label. Actual board-dependent pulls can change a label. This
proposal leaves that phase policy for separate measurement.

## Review decisions

1. Approve the nine-position order above, including Kaboom! before
   Shadow and Draco before Earthquake Dragon?
2. Keep the default land-first slot even when Blast of Genius is already
   payable, or let Blast draw three before choosing the land drop in that
   specific case? **Proposed default: land first** pending an isolated
   measurement of the conditional case.

After review, implement the full order behind a CMC Burn-only A/B switch,
including the opaque-cast delivery and both search/executor paths. Check
the report, run paired standard and 2HG seeds, and replay every later win
at higher search depth before adoption.
