# Duel fetch and pain choices: colour NEED vs life DANGER (design, 2026-12-22)

Replaces `MTG_DUEL_FETCH_DEFER` (Q2) and gives Q3 (own life in the duel evaluation) its number. USER ruling, verbatim, in
`duel-open-questions-2026-12-22.md` ("Answered", Q2). The short form: the choice between a shock dual (or a pain tap)
and a basic is a trade between how much the extra colour helps THIS deck from now on, and how much the life costs
AGAINST THIS opponent.

## 1. The trade

At every life-for-colour choice (fetch target: shock dual vs basic; shock untapped vs tapped; pain land coloured vs
colourless tap; later: Thoughtseize-style life costs if needed):

    take the colour  iff  NEED(colours added | our deck, our state)  >  DANGER(life lost | opponent, our life)

Both sides are in one unit: **win probability**. NEED is the win probability the colour adds; DANGER is the win
probability the life costs. Ties keep the life.

## 2. NEED: deck-wide colour demand, not hand-only

`MTG_DUEL_FETCH_DEFER` only looked at the spells in HAND. The USER's counterexample: Cyclone without Unpredictable
Cyclone in hand still needs RR available for the turn it digs into one.

* **Demand set:** every card still to come that we will want to cast or activate: hand + library (+ graveyard where
  the deck recurs), plus activated abilities of permanents in play and in the deck (e.g. a mana sink, a Lavamancer).
  Each card is weighted by how likely and how soon we reach it: in hand = 1; in library = P(drawn or dug within the next
  H turns), counting the deck's draw and dig (Cyclone's cascade-like dig, cantrips, tutors) so a dig target weighs what
  the deck really finds it. H is the deck's typical game length remaining (default 4 turns).
* **Coverage:** for each demand card, can its full coloured cost (pips, e.g. RR, plus activation costs) be paid by the
  lands we would have: board + lands in hand + what our remaining fetches can still reach, one land drop per turn?
  Evaluated twice: WITH the colour the dual adds and WITHOUT it (basic instead).
* **NEED = sum over demand cards of weight x importance x [castable with] - [castable without].** Importance comes from
  the deck's own role for the card (the win condition and the key engine pieces high, a filler cantrip low). Start from
  the cast order and the keep table's card values; the USER owns any hand-set importances.
* **Saturation (the USER's point):** once every card in the deck can be cast and activated with what we have and can
  still fetch, NEED is ~0 and an extra colour is only "nice to have". It then wins only when DANGER is ~0 too (life truly
  does not matter, e.g. against EE).
* **Aggressive on the need side (USER):** when coverage is missing for a card we are likely to reach soon, NEED is large
  by construction (it is that card's win contribution), so a dual is taken even at real life cost. Five Colour's "only
  rarely a basic" falls out of this rather than being a special case.
* **Conversion to win probability:** NEED is first in "weighted castable demand". It is converted by measuring, per
  deck, how much win probability one unit of uncastable demand costs (goldfish/duel games where a colour is withheld).
  Until that is measured, a per-deck constant the USER can set.

## 2b. USER addendum (2026-12-22): castability first, then the future mana plan

USER, verbatim: *"A good chunk of the time getting shocks is about castability and that is usually the top priority,
but we do need to move toward a goal of casting future spells and sometimes this means getting 1-3 shocks that we don't
need immediately."*

What this changes in NEED:
* **Priority order.** (1) Castability of what we want to cast now and next turn dominates; a shock that enables it is
  taken whatever DANGER says. No lethal-life exception here: USER (follow-up, verbatim) *"Well for point 1, if it is
  that dangerous then the lookahead will see that casting the spell itself is dangerous and not do so."* The search
  already prices a line whose life payment gets us killed. (2) Only then the longer plan.
* **Use the turns where the mana is not needed (USER, same message, verbatim):** *"Also, we should typically take
  advantage of cases where we don't need the mana this turn to get Triomes and tapped shocks."* When the land's mana is
  not used this turn, the free options come first: fetch a Triome (it has basic land types, enters tapped, gives three
  colours) or let a shock enter TAPPED (no life). These cost nothing but tempo we were not going to use, so they
  dominate both "untapped shock for 2 life" and "basic" whenever they cover at least as much of the plan. This is the
  cheap way to build the 1-3 future shocks/colours of the plan without paying life. (The search decides whether the
  mana is used this turn; NEED/DANGER only orders the options so these come first.)
* **NEED is a plan over the remaining land drops, not a one-fetch decision.** Evaluate the sequence of lands we will
  play/fetch over the next turns (fetches and basics left in the library are finite) and ask which assignment reaches
  the colour set the deck's future spells need, by the turn they are likely needed. That plan can call for 1-3 shocks
  that cover nothing immediate, and fetching them early is often right because later fetches may be gone, the basics
  may run out, or the land drop is needed for something else.
* **Deferring a shock that the plan will need anyway does not save the life**, it only moves the payment later. So
  DANGER applies to the shocks the plan does NOT need (the "nice to have" colours), plus the TIMING difference (life
  paid early against a fast opponent), not to every shock.

## 2c. NEED is a defined rule visible to the opponent (USER Q5, 2026-12-22)

USER, verbatim: *"Colour needs is another thing that should be a defined rule visible to the opponent."* NEED is
therefore built as a side-agnostic module: `NEED(side S, from the view of side V)`. When V = S it uses S's full
knowledge (hand, own library composition); when V is the opponent it uses only what V can see (S's board, revealed and
public cards, S's known decklist as the library prior, hand size). The opponent's land-hate (Spreading Seas, kicked Tide
Shaper, land destruction) ranks its targets by how much each land's loss reduces S's NEED coverage: a lone source of a
colour, or an extra colour a key spell needs. Owned by the NEED agent (`wip/duel-lifedanger`); the targeting that reads
it by the threat-order agent.

## 3. DANGER: a per-opponent life-danger table, measured

The USER: *"a number that we set for how dangerous taking damage is vs a particular deck that we generate from playing
goldfish and/or 1v1 games at different life totals. Essentially the question is how much it speeds them up or makes it
impractical to stabilize if you take damage."*

* **Table:** for each OPPONENT deck X (and each of our decks Y where available), `danger_X(L)` = the drop in our win
  probability per point of life at our life L. Stored beside the opponent's profile as a small curve over L in {20, 18,
  ..., 2} (interpolated; one curve per opponent, optionally refined per matchup).
* **Two measurements, cheapest first:**
  1. **Goldfish speed-up (cheap, any deck):** goldfish X against a target with starting life L for each L. The shift of
     X's kill-turn distribution with L says how much each point speeds X up. Burn: large. EE: ~0 until very low L
     (Opalescence beats are big). Needs a goldfish "opponent starting life" setting.
  2. **Duel stabilisation (the real number, small set first):** play the Y-vs-X duel with Y starting at life L (both
     seats, the census deals), and fit win probability against L. This includes "impractical to stabilise", which the
     goldfish cannot see (e.g. Y's blockers stop creature damage but not burn).
  The duel curve is the one used where it exists; the goldfish curve is the fallback for an opponent with no duel data.
* **Expected shape:** against EE ~0 except at the extreme (USER: "taking 9 damage from lands shouldn't be an issue");
  against Midrange Burn steep (USER: "vs burn taking just 3 might be a problem"); Merfolk and Stompy in between, rising
  as L falls.
* **Unknown opponent:** the opponent's deck is known in our duels (the model plays both lists). If it were not, use the
  average over the archetypes the visible cards fit.

## 4. Q3: the same number is the own-life term

The duel search today values 20 life and 3 life the same unless a line shows a death. The life-danger table is exactly
the missing term: the leaf value of a line is reduced by `integral of danger_X from L_end to 20`, i.e. the win
probability the lost life costs against this opponent. Against EE it is ~0, so EE matchups are unchanged; against Burn
it makes the search keep life. One table serves fetches, pain lands, shocks, and the leaf.

Its WEIGHT is a heuristic evaluation term, so its default is the USER's (adopt after a DPE measurement).

## 5. Order of work

1. DPE (measurement infrastructure; `logs/duel/dpe/`), because every lever here is measured with it.
2. The opponent-starting-life setting (goldfish target life; duel per-side starting life) and the danger-curve
   generator. Generation is one pooled big-box batch per curve set, queued on the big-box chain's DONE markers.
3. NEED: the deck-wide coverage computation (hand + library with draw/dig weights + activations + fetch reach), as a
   provider-side ORDER/RESTRICT at the fetch, shock and pain decisions (no engine heuristic; EE keeps searching its
   fetch targets, NEED only orders them for EE).
4. The life term in the duel leaf, default OFF until the USER adopts it.
5. DPE A/B of the whole (fetch + pain + leaf) against `MTG_DUEL_FETCH_DEFER` and the current default, small set, both
   seats. Numbers to the USER; adoption is the USER's.

## 6. Open points to settle while building (not USER questions yet)

* H (how far ahead demand counts) per deck: from the deck's measured remaining game length.
* Whether NEED's importances can come from existing artifacts (keep table, cast order) without hand-setting.
* Pain lands with a colourless option and the City of Brass family fit the same trade; Five Colour's fetch doctrine is
  re-expressed in it, and goldfish keeps the existing doctrine (USER: goldfish is unchanged).
