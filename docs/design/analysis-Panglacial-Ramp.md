# Panglacial Ramp: analysis ledger

Deck: `decks/Panglacial Ramp/Panglacial Ramp.cod` (WBG ramp). Mirari's Wake and extra land drops into a lethal Debt to
the Deathless, with Panglacial Wurms cast from the library during a search. The Wurm itself is a separate change
(branch `panglacial-wurm`), rebased onto this one.

## Decisions

| Item | What was done |
|---|---|
| Mirari's Wake | `land_tap_bonus_same_as_land`: the added mana is the type THAT tap made, one per Wake, in every payer. A pool projection of a land that has not tapped yet stays "any of its types". The payability cache key counts it. Anthem through `lord_effect`. |
| Debt to the Deathless | Exsanguinate's drain with `x_drain_multiplier` 2. One helper, `XDrainPerHead`, is read by both worlds, the damage projection and the lethal fold. |
| Farewell, Merciless Eviction | One shared resolver, one cast variant per legal set of modes, both players affected. |
| Kodama's Reach, Indatha Triome | Cultivate's and the other Triomes' existing parameters. |
| Routing | `PanglacialRampProvider`, first in the chain, on Wake's and Debt's own parameters. |
| Burgeoning + shock land | Provider decision, not a general rule: during the opponent's turn the land enters tapped and no life is paid. It untaps before this deck can use it. A deck with instants or off-turn abilities would want it untapped, so every other deck keeps paying. Revisit if a Wurm cast on the opponent's turn is ever modelled. |
| Debt at X = 0 | Not offered to the search (it does nothing); every X from 1 up to the smallest lethal X is searched. |

## Waiting for the user (current default in brackets)

1. Cast order [Exploration, Burgeoning, Mirari's Wake, Cultivate, Kodama's Reach, Panglacial Wurm from hand, Debt to the
   Deathless]. `MTG_PANGLACIAL_ORDER=0` restores the generic order. A lethal Debt needs no slot of its own: the plan
   that casts only a lethal Debt is always on the menu.
2. Cleanup discard order [generic]. Proposal in `logs/panglacial/research-ramp.md` section 4.
3. Fetch and Krosan Verge targets [generic: missing colours first, then duals]. Proposal in the same section.
4. Fetch hold [off, the standing rule]. The Wurm branch proposes a narrow exception.

## Simplifications to disclose

- Farewell and Merciless Eviction are never cast by the AI. The simulated opponent has nothing worth exiling, and they
  would exile our own permanents. The simulator therefore undervalues them: a list screen that cuts them will look
  better than it is.
- No ability is activated on the opponent's turn (fetchlands, Krosan Verge).
- Cultivate and Kodama's Reach are not folded as twins, because "Arcane" is part of a card's identity. This costs search
  time only.
- Arbor Elf style untappers together with Wake would still project the extra mana as any colour. No list holds both.

## State

See the end of this file for what was built and tested.
