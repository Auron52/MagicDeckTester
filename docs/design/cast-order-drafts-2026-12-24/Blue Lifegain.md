# Blue Lifegain: cast-order draft (2026-12-24, agent draft awaiting the USER's review)

**Status: (D) generic tiers only. No provider exists.** Under the generic order, Trinket Mage ranks 10 and every other
nonland card ranks 20, all tied on hand order. That includes Aetherflux Reservoir, whose value depends on going first.
Card facts come from the research drafts in `logs/control-decks/Blue Lifegain/` and
`Artifact Destruction/copy-artifact.json`. Only the lands are in `cards.json` today.

**Mechanism.** A new `BlueLifegainProvider` would carry `CastOrderRank` (keyed by params), `CastOrderTotalByName` and
`MainPhaseOverride`, plus `ArrangeCastOrder` for Copy Artifact (C1), behind `MTG_BLUE_LIFEGAIN_CAST_ORDER`.
`BlueLifegainDuel` inherits it. The One Ring's {T}, Scroll Rack, Academy Ruins and the Reservoir's pay-50 are
activations and run after the casts. The upkeep trigger order (Ivory Tower, Venser's Journal, Land Tax, the Ring's
burden, Well) is P17's searched CR 603.3b order, not this list.

## Proposed order (one card per position; copies are consecutive)

| # | Card | Main | Why |
|---:|---|---|---|
| 0 | Land drop | m1 | First. A Karoo (Azorius Chancery, Dimir Aqueduct) comes after the other lands are tapped. **Not dropping a land is a searched line.** Staying behind the opponent on lands keeps Land Tax triggering, and a Karoo also helps. |
| 1 | Aetherflux Reservoir | m1 | **First cast.** "Whenever you cast a spell, you gain 1 life for each spell you've cast this turn." Every later cast gains, and the Nth spell gains N. A spell cast before it raises the count but gains nothing itself. |
| 2 | Copy Artifact | m1 | Copying the Reservoir doubles every later gain, so it comes right after. It must follow whatever it copies; see C1. |
| 3 | Alhammarret's Archive | m1 | Doubles every later gain and every draw except the first in each draw step, including Ring and Well draws. It goes after the Reservoir: in that order the Archive's own cast gains 2. In the reverse order the Reservoir's cast gains nothing. |
| 4 | Well of Lost Dreams | m1 | "Whenever you gain life, you may pay X: draw X." It must be on the battlefield before the gains it converts. Under the Archive, X can be up to twice as large. |
| 5 | Fabricate | m1 | It puts an artifact of our choice into hand. The pick is chosen, not random, so drawing first gains nothing here. It goes after the engines so the Reservoir gains off it, and before the artifacts it may find. |
| 6 | Trinket Mage | m2 | Its ETB fetches Ivory Tower (the only artifact with mana value 1 or less), so it comes before Ivory Tower. Its shuffle destroys a Scroll Rack stack, so the decline arm is searched. In the duel, main 2 keeps Foil and counter mana open through combat. |
| 7 | The One Ring | both | "If you cast it": protection from everything until our next turn, the same in either main. Its {T} draw can be used the same turn (an artifact). It goes after the engines so its cast gains life and Archive doubles its draws. |
| 8 | Venser's Journal | m2 | {5}. Its upkeep gain is one life per card in hand. No effect this turn. |
| 9 | Ivory Tower | m2 | {1}. Its upkeep gain is cards in hand minus 4. It goes after Trinket Mage, which finds it. |
| 10 | Scroll Rack | m2 | {2}. Its activation trades hand cards for the top cards (the Land Tax loop). |
| 11 | Land Tax | m2 | {W}. An upkeep trigger; no effect this turn. |
| 12 | Paradox Haze | m2 | {2}{U}. Its extra upkeep starts on our next turn. It targets us. Targeting the opponent is still searched. |
| 13 | Porphyry Nodes | m2 | {W}. Destroys the least-power creature at our upkeep; in the duel a control piece against Stompy and Merfolk. It must come **after Trinket Mage**: "When there are no creatures on the battlefield, sacrifice this enchantment", so on an empty board the Mage keeps it alive. |
| 14 | Foil | -- | A counter. During our turn it is cast only as an answer (AnswerOptions), so its position is nominal. Its discard cost (an Island card plus another card) would raise the Reservoir count with no mana. That only matters if the counter is ever worth casting on our own turn. |
| 15 | Ancestral Vision (side zone) | -- | It is in the `.cod`'s **side** zone, not the main 60. If it were main deck: suspending it for {U} is a special action, not a cast (CR 116.2f), and its free cast happens at upkeep. Its position would be nominal. |

**C1 (ArrangeCastOrder): Copy Artifact goes right after the artifact it copies, when that artifact is cast this main.**
A scalar rank cannot see this. When the Reservoir is already on the battlefield, slot 2 is correct as it stands.

## Goldfish vs duel

One order serves both. The goldfish win is reaching 51 life and using the Reservoir. Positions 1-5 maximise the gain on
the turns when engines and spells are cast together.

In the duel the deck is a draw-go control deck. Foil and the cheap permanents are held or deployed by the hold-vs-deploy
search, not by this order. Against Stompy, Merfolk and Burn, The One Ring's protection turn is the key play. Its
position (7) does not change that turn, because the protection lasts until our next turn whichever main it is cast in.
Porphyry Nodes and Ivory Tower matter more in the duel, but that changes which cards are chosen, not their order.

## Not yet implemented (positions provisional)

| Wave | Cards |
|---|---|
| W0a | Dimir Aqueduct, Fabricate, Trinket Mage |
| W0b | Ancestral Vision |
| W1-4 | Alhammarret's Archive, Aetherflux Reservoir, Copy Artifact |
| W1-5 | Foil, Academy Ruins |
| P17 | Ivory Tower, Venser's Journal, Land Tax, The One Ring, Well of Lost Dreams, Scroll Rack |
| P17 + P2 | Porphyry Nodes |
| P17 + P14 | Paradox Haze |

Every position except the land drop is provisional.

## Questions for the USER

1. **Ancestral Vision** sits in the `.cod`'s side zone, but the integration plan counts it as a deck card (W0b). Is it
   a sideboard card, or meant for the main 60 (and if so, replacing what)? *Default: sideboard; position 15 is
   nominal.*
2. **Fabricate after the engine artifacts** (Reservoir, Copy, Archive, Well) rather than first by the draw-first
   principle. Its pick is chosen, so going first gives no information, and going later gains life. *Default: as
   drafted.*
