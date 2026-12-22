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

## 2d. USER (2026-12-22): Cyclone's Deluge fetch, and black when life does not matter

USER, verbatim, on Cyclone's Deluge fetch lever (`MTG_DUEL_DELUGE_FETCH`): *"For Fetch I don't think that rule is quite
enough. Having a known Deluge in the top few cards should be enough. Arguably we could be even more aggressive when life
is unimportant and just get black when we aren't starved for other colours and can afford to do so."*

* The first part (a KNOWN Deluge in the top few cards admits the black target) is the Deluge lever's, on
  `wip/duel-deluge2`.
* The second part is NEED's, and follows the Q2 point about cards not yet in hand: the library's Toxic Deluges are demand
  weighted by P(seen within the horizon), and the deck's dig raises that weight (`NeedHooks::ColourNeedExtraDraws`,
  Cyclone 3). When DANGER says life is unimportant against this opponent (so even an untapped shock costs ~0) and no
  other colour is short (the plan already covers the rest), covering the Deluge's {B} is the plan's largest gain, and the
  black dual leads with no Deluge known. When another colour IS short, the plan covers the larger weighted demand first
  (Cyclone's {R}{R} at importance 4), so black does not displace it. Unit test: "life unimportant and no colour short".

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

## 7. As built (2026-12-22, branch `wip/duel-lifedanger`)

Everything below is behind two new levers, both **default OFF** (play byte-identical when unset), both per-job
overridable on either side (`"flags"` = side A, `"duel": {"b_flags"}` = side B):

| Lever | What it switches on |
|---|---|
| `MTG_DUEL_COLOUR_NEED` | NEED/DANGER at the duel fetch decision (ORDER/RESTRICT in the duel provider) |
| `MTG_DUEL_LIFE_LEAF` | the own-life DANGER term in the duel root ranking (section 4) |

### 7.1 Starting-life settings

* Goldfish: manifest job `"target_life": L` sets the goldfish target's CURRENT life at setup (players[1]).
* Duel: `"duel": {"a_start_life": L, "b_start_life": L}` sets each side's life at setup; each side's thread sees its own
  life as players[0] and the other's as players[1] (`SideConfig::self_life/other_life`, serialized for the split
  process). The values join both sides' shared-mulligan keys, so a life arm never shares a mulligan with a 20-life arm.
* Implemented as `gamesetup::t_setup.self_life/opponent_life` (current life only; `StartingLife()` and everything that
  reads the format's starting life are unchanged). Unset = -1 = byte-identical.

### 7.2 DANGER: the curve file and its defaults

* `<deck dir>/<stem>.lifedanger.json` beside the OPPONENT's profile:
  `{"version": 1, "opponent": ..., "source": "duel|goldfish|...", "life": [2, 4, ...], "per_point": [...]}` =
  win probability lost per point of life at life L (piecewise linear, flat beyond the knots). `Cost(from, to)` is the
  exact integral. A manifest may name a curve per side (`"duel": {"a_danger": path|"none", "b_danger": ...}`); a
  missing file falls back to the default.
* Defaults until a curve is measured (agent defaults, the USER's to set): an opponent that pressures life (the provider's
  existing "pressures life" bit) `{2: 0.060, 20: 0.010}`; a quiet one `{2: 0.040, 6: 0.010, 7: 0.0}`.
* Generator: `scripts/duel_life_danger.py manifest|fit|abmanifest`. One pooled batch: a goldfish slice (each small-set
  opponent but EE, whose goldfish is disabled, at target life 20, 18, ..., 2) and a duel slice (our side at 20, 14, 8,
  4, census shape, both seats). `fit` fits an isotonic win-probability curve per opponent from the duels, spreads each
  segment's drop by the goldfish speed-up density, extrapolates below 4 (capped at 3x), and falls back to the goldfish
  speed-up alone (`KAPPA = 0.1` win probability per turn of speed-up) for an opponent with no duel data. Output to
  `logs/duel/life-danger/curves/` until the parent decides to commit them to `decks/`.

### 7.3 NEED as built (`src/ai/duel/ColourNeed.{h,cpp}`)

`ColourNeedRank(state, controller, candidates, off_turn, danger, hooks, fetch_types, order_only)` scores every fetch
target:

* **Demand:** hand spells at weight 1; library nonland cards at P(drawn within H draws) (hypergeometric over the
  library COMPOSITION, never its order: a non-clairvoyant side reads nothing it could not know); coloured activations
  (cycling, reveal-top) at half weight; activations of our permanents. Each x the deck's importance hook
  (`NeedHooks::ColourNeedImportance`, default 1).
* **NOW / NEXT / PLAN coverage** (section 2b's priority order): NOW = the hand's demand payable this turn with the
  target (only if it enters untapped on our turn); NEXT = with one more land from hand; PLAN = the mean, over 4 sampled
  draw sequences (by class), of the best H-1-drop plan: future drops assigned to distinct library lands, fetches matched
  to what they can still reach (Kuhn matching on pips), maximising covered demand, then fewest shocks fetched.
* **DANGER:** `Cost(L, L - (life paid now + 2 x 0.5 x future shocks the plan fetches))` from the opponent's curve. A
  shock the plan needs anyway is charged in both arms, so it nets out (section 2b: deferring it saves nothing).
* **Tapped mode (USER 2b):** on our turn, a shock whose untapped mana casts nothing more of the hand this turn (its
  NOW equals the no-target baseline) is valued in its TAPPED mode: no life now, a free entry. The fetch still offers it
  both ways; `DuelLandTimingFold` keeps the payment only where the mana is used, and the life leaf prices that.
* **Value** = `0.05 x PLAN - DANGER`. Order: value (within 0.002), then more colours when the land is free (off our turn,
  or life-free against this opponent), else free entry (Triome, tapped shock, basic) first, then the original order.
* **What is kept** (RESTRICT, a provider prune; the search still branches over what is kept):
  * order-only decks (EE): every target, reordered (the USER: EE keeps searching its fetch targets);
  * off our turn (the end-step crack): the single top target (every option is free then, and the plan decides);
  * otherwise: every value leader, minus a tapped free target that an untapped free leader matches on plan and future
    shocks (it gives up this turn's mana for nothing); plus the NOW leaders and the NEXT leaders when they ADD
    castability over the no-target baseline (castability first: a shock that casts a hand spell this turn always stays
    searched), only the free ones of each when a free target leads.
* Wiring (DuelBase): `DuelFetchTargets` (the ruled prune is replaced when the lever is on; order-only decks run the ruled
  prune then NEED's order), `FetchSearchCandidates` and the battlefield-model fetch picks (`LandSearchFetchPickOrder`
  / `...PickWidth` / `FetchLandSearchPickWidth`). The land-search memo is declined while NEED is live (NEED reads the
  life total and hand, which the memo key does not hold). Memoized per thread on everything it reads.
* **Pain lands need no provider site.** The small set's pain lands (Waterlogged Grove, Fiery Islet) have no colourless
  option, and mana payment already pays the least damage; whether to tap one at all is the search's choice, priced by
  the life leaf (`MTG_DUEL_LIFE_LEAF`). A City of Brass-family land would fit the same leaf term.
* **Life leaf:** with `MTG_DUEL_LIFE_LEAF` the duel root ranking compares, after win turn and the strict fallbacks and
  before the leaf tie-breaks, `DANGER.Cost(life before, life after the candidate's turn)`; a difference above 0.01
  win probability decides. The tie-prune keeps a candidate that is cheaper by more than that. Goldfish is untouched.
* **Triomes (USER 2b check):** Cyclone runs Xander's Lounge (Scalding Tarn reaches it); Five Colour runs Jetmir's
  Garden and Zagoth Triome; EE, Stompy, Merfolk and Midrange Burn run none. Every Triome in `cards.json` has its basic
  land subtypes, so all are fetchable by type. **Gap found:** the current ruled prune keeps the MOST-colours target on
  our turn when the opponent does not pressure life, which is the tapped Triome even for a line that needs the mana now
  (Cyclone, Five Colour). NEED fixes it when on (NOW keeps the untapped leader beside it).

### 7.4 The side-agnostic view (USER Q5): `ColourNeedView`

For the threat-order / land-hate agent (Spreading Seas, kicked Tide Shaper, land destruction):

```cpp
#include "ai/duel/ColourNeed.h"
enum class LandHate { Remove, Islandize };
struct LandLoss { int perm; int number; double loss; };          // battlefield index, card number, demand stranded
struct NeedViewResult { double coverage, total; std::vector<LandLoss> lands; };
NeedViewResult duelprov::ColourNeedView(const GameState& state, int s, int viewer,
                                        const std::vector<std::pair<std::string, int>>* s_decklist,
                                        const NeedHooks* s_hooks, LandHate kind);
```

* `s` and `viewer` are controller indices in `state` (in a duel side's own state: self 0, the other side 1).
* `viewer == s`: S's hand and library composition. `viewer != s`: public information only -- S's battlefield and
  graveyard, the hand cards marked `Card::m_public_known`, S's hand SIZE, and `s_decklist`
  (`OpponentProfile::decklist`) as the prior over every unseen card, each weighted by P(in hand or drawn within H).
* `s_hooks` = S's importance rule (S's own duel provider, e.g. via `dynamic_cast<const duelprov::NeedHooks*>`); it is
  a defined rule, so the opponent may read it. nullptr = importance 1.
* `coverage` = weighted demand x the FRACTION of each demand's coloured pips S's current sources pay at once (a
  maximum matching; held fetches get their best reachable land), so the lone Mountain under a {3}{R}{R} spell counts.
  `lands[i].loss` = coverage minus coverage with that land removed (`Remove`) or turned into an Island (`Islandize`).
  The largest loss is the best colour-disruption target. Not modelled: Auras on the land (Utopia Sprawl, Wild Growth),
  which the caller adds; creature mana sources count as sources but are never scored as targets.
* Pure, no lever, no memo: it changes nothing unless a caller's own lever calls it.

### 7.5 Agent defaults (each the USER's to set)

| Constant | Value | Where |
|---|---|---|
| H, the NEED horizon | 4 turns | `kNeedHorizonTurns` |
| win probability per unit of covered demand | 0.05 | `kNeedWinPerUnit` |
| share of future fetched shocks paid untapped | 0.5 | `kFutureShockPaidShare` |
| activation weight | 0.5 | `kActivationImportance` |
| value tie epsilon | 0.002 | `kNeedEps` |
| plan draw samples | 4 | `kNeedDrawSamples` |
| Cyclone importance of Unpredictable Cyclone | 4.0 (others 1.0) | `CycloneDuel.h` |
| Cyclone extra cards seen over the horizon (dig) | 3 | `CycloneDuel.h` (`ColourNeedExtraDraws`) |
| default curves | see 7.2 | `LifeDanger.cpp` |
| life-leaf threshold | 0.01 win probability | `kLifeLeafThreshold` |
| goldfish-only fit, win probability per turn of speed-up | 0.1 | `KAPPA` in the generator |
