# CMC Burn: complete cast-order proposal (2026-12-29)

Deck: `decks/CMC Burn/CMC Burn.cod`, 60 cards, nine distinct nonland
names. Provider: `CmcBurnProvider`. **USER-approved 2026-12-29; implemented
behind default-ON `MTG_CMC_BURN_ORDER` in the isolated cast-order branch.
The 1,000-standard / 500-2HG paired check tied all win turns; the focused
opaque-plan unit passed 1 case / 24 assertions on the built source.** The pre-trial `--cast-order-report` gives all
five creature names rank 10 and all four spells rank 20. Throes of Chaos
and Blast of Genius are order-opaque, so a rank alone would not deliver
their reviewed position; implementation must order those cast sets in
both the executor and search rollout.

## Proposed order

Keep the land drop first at depth 0, and searched as part of the plan at
positive depth, including the choice not to play a land. The USER ruled
that this is fine for goldfishing. In a non-clairvoyant 1v1 setting,
cheap cantrips may justify a different land timing, but that does not
alter this goldfish order.

The land-drop choice covers Mountain, Island, Swamp, Ancient Tomb,
Krosan Verge, Stomping Ground, Sacred Foundry, Myriad Landscape,
Ziatora's Proving Ground, Savai Triome, Raugrin Triome, Zagoth Triome,
Blood Crypt, Boseiju, Who Endures, and Scalding Tarn. The placement
rule does not replace the existing land and fetch choices.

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

## Review resolution (USER, 2026-12-29)

The USER approved all nine nonland positions. Land-first is acceptable
for goldfishing so long as the search can decline the drop. No special
Blast of Genius exception is required for this list.

The complete order is default ON under a CMC Burn-only switch, including
the opaque-cast delivery hook shared by search and executor. The current
1,000 standard and 500 2HG pairs moved no win turn, so there was no
slower game to replay. The focused test checked all nine ranks and the
realized order of a reversed opaque cast set. The order has passed its
current-source validation gate.

## First current-source validation

The built `MTG_CMC_BURN_ORDER=1` report lists the nine approved names at
ranks 1–9 in precisely the table's order. A paired pilot on the frozen
`mtg.approved1` binary found no win-turn differences in 300 standard and
150 2HG games (`build/scratch/cast-order-rules/cmc-pilot/paired.*`). Work
units were identical in both arms. A separate full held-out comparison on
the same frozen binary (`build/scratch/cast-order-rules/cmc-full/paired.*`)
also found **zero faster and zero slower win turns** in 1,000 standard and
500 2HG pairs. Nine standard games and one 2HG game changed their play
digest; work units changed by only -3 and -27 respectively. The focused
opaque-plan unit test is in the pending test build. The USER-approved,
measured-neutral order is now enabled by default pending that final
current-source test.
