# Analysis ledger: 8 Rack (strategy / provider / evaluation design: the INFERENCE stage)

2026-12-28. Branch `wip/ctl-8rack-plan` (worktree `.claude/worktrees/8rack-plan`, base `origin/wip/ctl-int10`
d49baa564). USER: *"do the inference-heavy part of analyzing 8 Rack, leaving the CPU work for later."* So this stage
ran no build and no game and changed no engine code. Everything here is a design read off the decklist, `cards.json`
and the int10 source, with `file:line` citations into int10. **No order, bucket or lever below is adopted.** The
USER-owned items are asked in `docs/design/control-decks-user-questions.md`, section "8 Rack" (8R-0 to 8R-6).

The per-card research runs in parallel on `wip/ctl-8rack-cards` (drafts `logs/control-decks/8 Rack/<card>.json`).
Its package names (R8-A hidden-hand discard, R8-B owner-choice discard body, R8-D player-keyed upkeep triggers, FC-HAND
forecast hand count, FC-DISCARD forecast discard counterfactual) are used below wherever they match, so the two
documents join. Section 6 maps each one to a stage.

Decklist (`decks/8 Rack/8 Rack.cod`; committed by the cards agent).
- **Main (60):** 4 Pack Rat, 4 The Rack, 4 Shrieking Affliction, 4 Liliana of the Veil, 4 Raven's Crime,
  4 Ensnaring Bridge, 4 Inquisition of Kozilek, 3 Dismember, 4 Thoughtseize, 2 Wrench Mind; lands 15 Swamp,
  4 Mutavault, 3 Urborg, Tomb of Yawgmoth, 1 Dakmor Salvage.
- **Side (15):** 4 Surgical Extraction, 4 Duress, 4 Leyline of the Void, 3 Darkblast.
- **Missing from `cards.json` at int10:** main Pack Rat, The Rack, Shrieking Affliction, Liliana of the Veil, Raven's
  Crime, Ensnaring Bridge, Dismember, Dakmor Salvage, Wrench Mind; side Duress, Leyline of the Void, Darkblast.
  (Surgical Extraction exists.)

**Status, not questions.**
- **Duel-only.** The USER's X-2 ruling (2026-12-26) puts the control decks out of goldfish (the EE `modes.json`
  precedent). So 8 Rack gets no goldfish suite rows. Its standing regression is the duel census tier (X-3, being
  built on `wip/duel-census-tier`).
- **Game 1 only.** `DeckLoader` loads the sideboard (`src/deck/DeckLoader.cpp:139`), but only wishes read it (Karn,
  AD-1). No sideboarding route exists, so the four sideboard cards never play. 8R-6 asks whether games 2/3 are wanted.

---

## 1. Deck plan

### 1.1 How it wins
- **The Rack / Shrieking Affliction.** At the opponent's upkeep, The Rack deals 3 minus their hand size and Affliction
  makes them lose 3 if they hold one card or fewer. Both stack: four permanents against an empty hand is 12 a turn.
  The whole deck exists to make the opponent's hand empty and keep it empty. Both are 1-drops, so on a hellbent turn
  they cost almost nothing.
- **Pack Rat** is the second plan. One Rat plus spare cards becomes an army: {2}{B}, discard a card: a token copy. Each
  Rat is X/X, where X is the number of Rats we control, and an animated Mutavault counts as a Rat (all creature types).
  It is also the deck's discard outlet for its own hand.
- **Mutavault** is a 2/2 that dodges sorcery-speed removal and sweepers, and it is a Rat for Pack Rat.
- **Liliana of the Veil.**
  - +1 (each player discards) is symmetric attrition, and it is free for a hellbent deck.
  - −2 (edict) kills a lone threat (Emrakul, a Craterhoof, a single lord).
  - −6 splits the opponent's permanents into two piles and is close to a win.

### 1.2 Disruption sequencing
- **Our choice:** Thoughtseize (any nonland card, 2 life) and Inquisition of Kozilek (mana value 3 or less) take the
  best card and reveal the hand.
- **The opponent's choice:** Raven's Crime (one card; retrace turns every spare land into another discard) and Wrench
  Mind (two cards, or one artifact card) take their worst card. Liliana's +1 is the same shape.
- **Why our-choice discard comes first in a turn.** Our pick takes their best card, and their own pick sheds their
  worst. The cards that leave are the same in either order. Revealing first adds information: whether Inquisition would
  whiff, and whether one more discard enables Affliction (0-1 cards). This is a different question from X-4 (random
  before chosen, Hymn-style random discard). 8 Rack has no random discard.
- **Early discard matters most.** It strips the opponent's T2-T3 play before it lands. Late in the game, the discard
  feeds the Rack clock instead: every card taken is 1 more damage per upkeep (up to 3) from each Rack.

### 1.3 Ensnaring Bridge with an empty own hand
- Creatures with power greater than the number of cards in OUR hand can't attack. That includes ours.
- With 0 cards in hand, only power-0 creatures attack, so Bridge is a hard lock against Stompy, Merfolk, Opalescence
  beaters, Emrakul and Curator.
- The deck therefore wants its OWN hand empty: Pack Rat activations, Raven's Crime retrace, and casting the 1-drops all
  shed it.
- **Anti-synergy:** under Bridge our Rats and Mutavault can't attack either. The Bridge game is won by the Rack clock
  (and Liliana's −6). The Rat game is played without Bridge, or with a full hand.

### 1.4 The support cards
- **Dakmor Salvage** (land, enters tapped, dredge 2). It is the ideal discard: shed to Pack Rat, Liliana's +1 or a
  retrace, then dredge it back instead of drawing. Each turn it turns a draw into repeatable fodder, at the cost of 2
  milled cards. Dredge exists in the engine: `CardParams::dredge` (`src/cards/CardDatabase.h:166`) and the searched
  dredge-vs-draw choice `DredgeSearchChoices` (`src/core/HandEntry.h:342-352`).
- **Dismember** ({1}{B/P}{B/P}, −5/−5). Answers creatures, at 1 mana plus 4 life. The Phyrexian pay-life twins are
  already searched (the PHYREXIAN post-pass, `CardDatabase.h:2420`).
- **Sideboard** (not played; see Status).
  - Leyline of the Void: free graveyard hate on the opening hand.
  - Surgical Extraction: exiles a named card from all zones (exists: `surgical_extraction`).
  - Duress: a third discard spell.
  - Darkblast: −1/−1 with dredge 3.

### 1.5 Mana
- **23 lands:** 15 Swamp, 3 Urborg, 4 Mutavault, 1 Dakmor.
- **Black sources:** 19 (Swamps, Urborg, Dakmor). Mutavault is colourless, and it taps for {B} only with Urborg out.
  Urborg's grant is already modelled (P15 `all_lands_gain_basic_land_type`, the `cards.json` note on Urborg).
- **Curve:** 20 one-drops (Thoughtseize, Inquisition, Raven's Crime, The Rack, Affliction), 6 two-drops (Pack Rat,
  Wrench Mind) and 11 three-drops (Liliana, Bridge, Dismember at full mana).
- **Colour needs:** BB for Liliana and Wrench Mind. Bridge and The Rack are generic, so Mutavault pays for them.
- **Against Price of Progress (Midrange Burn):** the four Mutavaults, three Urborgs and Dakmor are 8 nonbasic lands.
  The USER's basics rule (`duelprov::BasicsRuleLive`, `src/ai/duel/DuelProviders.cpp:649-653`, DEFAULT ON) already
  holds a nonbasic in hand while a basic with at least the same `LandNeedScore` is there. 8R-5 asks whether Mutavault
  (a threat, not just mana) is an exception.

---

## 2. Routing design

- **Provider and duel class.**
  - New provider: `EightRackProvider` (`Name()` "EightRack"), an empty `DeckProvider` derivation with a NOT-ASSESSED
    certificate, the same shape as `SwampsProvider` (`src/ai/DecisionProviders.h:5537`).
  - New duel class: `EightRackDuel` ("EightRackDuel") in `src/ai/duel/EightRackDuel.{h,cpp}`, registered in
    `DuelProviders.cpp` (the `typeid(SwampsProvider)` row at `:282` is the pattern), with the `.cpp` added to
    `CMakeLists.txt` (`:255` is Swamps').
  - The global `g_eight_rack` goes beside `g_swamps` (`DecisionProviders.cpp:28639`, list at `:28730`).
- **Signature** (in `ControlDeckProvider`, `DecisionProviders.cpp:31387`, after the Swamps line at `:31409`):
  `if (any({ "The Rack", "Shrieking Affliction" })) { return &g_eight_rack; }`
- **Why these two cards.**
  - Each is a 4-of that no other list under `decks/` holds, shipping or archived. Checked with grep over every
    `.cod`/`.txt` in the primary checkout, which includes batch 5 and the untracked `Delver Counterspell`.
  - Cutting either one keeps the routing.
- **Deliberately excluded,** per the routing note's policy (`DecisionProviders.cpp:31372-31379`): generic staples
  another archetype could add, namely the discard spells, Liliana, Pack Rat, Dismember, Ensnaring Bridge (the USER
  named a future "Bridge deck" on 12-20, and another prison list could run it), and every land.
- **Today's sharing:**
  - Mutavault is also in Kithkin and Slivers.
  - Urborg, Thoughtseize and Inquisition are also in Crucible.
  - Thoughtseize and Inquisition are also in Swamps, Esper Curse Control and Reduce Cost Sorceries.
  - Surgical Extraction is also in Mill and Reduce Cost Instants.
  - None of those cards is in a signature.
- **Why it must be name-keyed and checked first.** Without the signature, 8 Rack falls through to the param signatures
  in `DetectDecisionProvider`. One real misroute is waiting: if Pack Rat's discard cost were modelled by reusing
  `sac_outlet_discard_cost`, it would trip Vampires (`DecisionProviders.cpp:~31897`). `ControlDeckProvider` runs FIRST
  (`:32448`), so the name signature closes that route.
- **`test/unit/test_ctl_routing.cpp` changes:**
  1. `CtlLists()`: add the embedded "8 Rack" mainboard (the 14 main entries above, total 60; names through
     `CanonicalName`).
  2. `CtlDecks()`: add `{ "8 Rack", "EightRack", { "The Rack", "Shrieking Affliction" } }`. This automatically covers
     the provider + duel-class test, the one-card cut test and the `seen` uniqueness check.
  3. The capture checks: add `CHECK(dynamic_cast<const VampiresProvider*>(&gold) == nullptr)` and
     `CHECK(dynamic_cast<const SwampsProvider*>(&gold) == nullptr)`. These are 8 Rack's plausible captors: the
     Vampires discard-cost param, and Swamps' shared discard suite. `VampiresProvider` is declared at
     `DecisionProviders.h:1705`.
  4. "No other decklist reaches a control-deck provider" needs no edit. It walks `decks/`, and the `lists >= 70` floor
     still holds.
- **The every-deck table in `test/unit/test_pirates_provider.cpp`** (the walk at `:375-442`) only counts folders that
  are listed or hold a `.profile.json`. So it needs a `{"8 Rack", "EightRack"}` row only when a profile is first
  generated.

---

## 3. Provider drafts (USER-OWNED: asked as 8R-0 to 8R-4; nothing adopted)

**What every draft below is.** Each is a provider **ORDER** (and in one place a proposed restriction) over options that
the search keeps branching over. It is never a pick. That follows the no-greedy rule (heuristics only in providers, to
restrict or order), and "do nothing more" stays offered at every root. Each one lands default OFF behind a lever named
in the question. Until the USER approves, the deck plays the generic tiers.

### 3.1 Cast order (8R-0)

Full list, one item per position. The main-1 / main-2 column follows USER X-1 (2026-12-26): *"cast only stuff in the
first main when it actually impacts combat"*. Searched main 2 for every duel side, plus the "as late as possible"
main-1 prune, are on `wip/duel-m2-alap`, with A/B jobs 20/27 still queued. Until that lands, the column is advisory.

| # | item | main | rationale |
|---|---|---|---|
| 0 | land drop | 1 if a main-1 cast or a combat activation (Mutavault) needs the mana, else 2 | land choice is its own axis: Swamp, Urborg, Mutavault, Dakmor; basics rule vs Price of Progress |
| 1 | Thoughtseize | 1 if we have a creature that can attack this turn, else 2 | reveal first (1.2); the reveal informs the attack and can strip the instant that would answer it |
| 2 | Inquisition of Kozilek | as #1 | after Thoughtseize so the reveal can save it from a whiff |
| 3 | Wrench Mind | as #1 | opponent's choice: after our picks (the same cards leave either way) |
| 4 | Raven's Crime (from hand) | as #1 | as #3 |
| 5 | Liliana of the Veil (cast) | 1 only when #6 clears a blocker for this turn's attack, else 2 | cast early in the turn, activate late (#14) |
| 6 | Liliana −2 | as #5 | edict a lone threat |
| 7 | The Rack | 2 | no combat effect; it ticks from the opponent's next upkeep whatever the timing |
| 8 | Shrieking Affliction | 2 | after The Rack: The Rack already hits a 2-card hand |
| 9 | Pack Rat (cast) | 1 only when a Rat we control attacks this turn (+1/+1 to each Rat), else 2 | |
| 10 | Dismember | 1 when it removes a blocker for this turn's attack, else 2 | instant removal on the other side's turn is a W3 gap (5.x) |
| 11 | Ensnaring Bridge | 2 | after our attacks: it restricts our attackers too |
| 12 | Raven's Crime retrace (discard a land) | 2 | lands beyond the quota and Dakmor are the fuel |
| 13 | Pack Rat token ({2}{B}, discard) | 1 only when Rats attack, the +1/+1 matters, and the discard does not drop our hand below an attacker's power under our own Bridge; else 2 (later the opponent's end step) | |
| 14 | Liliana +1 | 2 | last, after every card we meant to spend: our half of the discard then costs nothing |

- **Exception E1 (life cost against a burn-majority list).** Inquisition (#2) goes before Thoughtseize (#1) when the
  opponent's decklist is mostly damage spells. The test reads card data, never a deck name: the `pressures_life` /
  burn-share read of `OpponentProfile` (`src/ai/duel/OpponentProfile.h:60-110`). That is the USER's *"Thoughtseize is
  pretty much only relatively poor against burn"*.
- **Not in the order:**
  - Mutavault's animation (a combat-step activation).
  - Dakmor's dredge-vs-draw (searched at the draw, `DredgeSearchChoices`).
  - The Rack's opponent choice (one legal choice in 1v1, so no axis).

### 3.2 Discard-target ORDER for our Thoughtseize / Inquisition (8R-1)

**How the pick is made.** The pick is SEARCHED. P20 already makes one cast variant per distinct eligible name
(`TurnSolver.cpp:63622-63660`, `oppdiscard::ExpandTargetedDiscardCast`). In the duel, that choice is made AFTER the
reveal (section 4, gap G1). The provider only ORDERS the names (`DecisionProvider::OrderHandDiscardPicks`). Inquisition
uses the same list, filtered to mana value 3 or less (front face, X = 0). Raven's Crime, Wrench Mind and Liliana's +1
are the OPPONENT's choice, so they have no list (see 3.4).

Each opponent gets a full list, one name per position, most wanted first. The opponent's lists are at int10
(`decks/<Deck>/<Deck>.cod`).

**Enchanted Evening.** Its lock: Opalescence + Parallax Wave, Enchanted Evening + Calming Verse (wipes every permanent
of ours), Force of Vigor (a free answer to The Rack, Bridge and Affliction).

| # | card | why |
|---|---|---|
| 1 | Force of Vigor | their only free answer to Rack / Bridge / Affliction |
| 2 | Enchanted Evening | with Calming Verse it destroys all our permanents, lands included |
| 3 | Opalescence | their beaters; with Evening, our lands become 0/0 |
| 4 | Calming Verse | kills Affliction; a full wipe with Evening |
| 5 | Oblivion Ring | answers Liliana / Bridge / a Rat |
| 6 | Parallax Wave | exiles our Rats / Mutavault; the lock piece |
| 7 | Idyllic Tutor | finds 2 / 3 / 6 |
| 8 | Sterling Grove | a tutor and shroud for their enchantments |
| 9 | Enchantress's Presence | the card engine that keeps their hand full against The Rack |
| 10 | Utopia Sprawl | |
| 11 | Wild Growth | |
| 12 | Exploration | |

**Stompy Surprise.**

| # | card | why |
|---|---|---|
| 1 | Natural Order | the cheapest route to a lethal or Bridge-breaking creature |
| 2 | Craterhoof Behemoth | |
| 3 | Terastodon | their answer to Bridge (the duel lets it target any player's noncreature permanents: `cards.json` note, `DuelBase::SearchesOpposingEtbTargets`) |
| 4 | Elvish Archdruid | ramp engine |
| 5 | Priest of Titania | |
| 6 | Worldly Tutor | |
| 7 | Call of the Wild | |
| 8 | Turntimber Symbiosis | nonland by front face: taking it also costs them a land drop |
| 9 | Ghalta, Stampede Tyrant | |
| 10 | Hornet Queen | |
| 11 | World War Hulk | |
| 12 | Worldspine Wurm | |
| 13 | Elderscale Wurm | |
| 14 | Apex Altisaur | |
| 15 | Vaultborn Tyrant | |
| 16 | Sol Ring | |
| 17 | Llanowar Elves | |
| 18 | Fyndhorn Elves | |
| 19 | Elvish Mystic | 12 redundant one-drop elves, so last |

**Merfolk.**

| # | card | why |
|---|---|---|
| 1 | Master of the Pearl Trident | lord + islandwalk |
| 2 | Lord of Atlantis | lord + islandwalk |
| 3 | Merfolk Mistbinder | lord |
| 4 | Aether Vial | see E2 |
| 5 | Sink into Stupor | their only answer to Bridge (bounce); its back face is a land |
| 6 | Spreading Seas | makes Urborg / Mutavault an Island: mana and islandwalk |
| 7 | Phantasmal Image | copies a lord |
| 8 | Vodalian Hexcatcher | lord + the tax counter on our noncreature spells |
| 9 | Kumena's Speaker | |
| 10 | Silvergill Adept | |
| 11 | Tide Shaper | |
| 12 | Cosi's Trickster | |

- **Exception E2:** while the opponent controls one land or fewer (their turns 1-2), Aether Vial moves to #1. A Vial on
  the battlefield empties their hand at instant speed, ahead of our discard, and late in the game it is a weak card.

**Unpredictable Cyclone.**

| # | card | why |
|---|---|---|
| 1 | Unpredictable Cyclone | the engine; mana value 5, so Thoughtseize only |
| 2 | Long-Term Plans | tutors the Cyclone |
| 3 | Curator of Mysteries | the 4/4 flying backup threat and a cycler |
| 4 | Street Wraith | the free cycler that fires the Cyclone |
| 5 | Remand | |
| 6 | Seething Song | |
| 7 | Toxic Deluge | |
| 8 | Brainsurge | |
| 9 | Brainstorm | |
| 10 | Ponder | |
| 11 | Ulamog, the Ceaseless Hunger | |
| 12 | Ulamog, the Infinite Gyre | |
| 13 | Emrakul, the Aeons Torn | |

- In hand, Emrakul and both Ulamogs are blanks: Cyclone casts them free from the LIBRARY. A discarded Emrakul or Infinite
  Gyre shuffles their graveyard back (`put_into_graveyard_shuffles_graveyard`).
- So they come last, BUT a blank in hand also blocks 1 damage per Rack. Under the Rack clock, taking a blank can beat
  taking a cantrip. That is exactly why the pick must stay searched.

**Midrange Burn.**

| # | card | why |
|---|---|---|
| 1 | Grim Lavamancer | repeating 2 damage, fuelled by the graveyard our discard fills |
| 2 | Chandra, Torch of Defiance | repeating 2 damage plus cards |
| 3 | Fireblast | 4 damage for free |
| 4 | Skewer the Critics | |
| 5 | Lightning Bolt | |
| 6 | Chain Lightning | |
| 7 | Rift Bolt | |
| 8 | Price of Progress | 2 per nonbasic of ours; see E3 |
| 9 | Searing Blaze | |
| 10 | Light Up the Stage | |
| 11 | Magma Jet | |
| 12 | Chandra's Incinerator | Bridge stops it |
| 13 | Monastery Swiftspear | Bridge stops it |

- **Exception E3:** while we control 2 or more nonbasic lands, Price of Progress moves to #3.

### 3.3 Our own discard: buckets (8R-2)

**Where the doctrine comes from.** It is the USER's bucket doctrine (2026-08-21; the `analyze-deck.md` section 5i
shape): quotas filled first, net of board; sub-buckets fungible upward; within an over-full bucket, shed by distance to
playable. The value system is the one the 12-26 duel keep proposal uses
(`docs/design/duel-keep-policy-proposal.md` sections 2-5): marginal-value curves per bucket and an opponent factor for
interaction.

**One shed, all these sites.**
- The cleanup discard (doctrine: return ONE index).
- The London bottom.
- The ORDER of our discard choices at three voluntary sites: Liliana's +1, Pack Rat's cost, and the retrace land.
  - At those three sites the candidates stay SEARCHED over distinct names, by default. A one-option collapse there
    would be a prune: it needs data and the USER.
  - The Liliana draft already routes our +1 discard through the searched `ActivationDiscardClasses`.

**The buckets.** Every quota counts the battlefield first.

| bucket | members | curve (marginal value by copy) | opponent scaling |
|---|---|---|---|
| MANA | lands | quota 5, fill order Swamp, Swamp, Urborg, Mutavault, Swamp..., Dakmor last (a tapped land counts 0.8): `1.0, 1.0, 0.85, 0.5, 0.3`; beyond the quota Mutavault 0.30 (a threat), Swamp 0.10, a 2nd Urborg 0.05 (legend rule), Dakmor 0.03 (it comes back by dredge, so it is the best fodder) | none |
| CLOCK | The Rack, then Shrieking Affliction (×0.9) | `1.0, 0.8, 0.6, 0.45, 0.3`. It STACKS: copies are not redundancy | × how fast the opponent empties its hand: EE 0.8 (Presence refills), Stompy 0.9, Merfolk 1.0 (Vial dumps), Cyclone 0.8 (blanks held, cantrips), Burn 1.1 |
| BRIDGE | Ensnaring Bridge | `b1, 0.2·b1` | b1: Stompy 1.0, Merfolk 1.0, Cyclone 0.9 (Emrakul, Curator), EE 0.85 (Opalescence; FoV answers it), Burn 0.45 (only creature damage) |
| DISRUPTION | Thoughtseize, Inquisition, Wrench Mind, Raven's Crime, best factor first | `1.0, 0.85, 0.7, 0.55, 0.4, 0.3` × the card's factor | factor (the 12-26 sketch's formula, `scripts/duel_control_factor_sketch.py`; EE's row computed here): Thoughtseize EE 1.00 / Stompy 0.75 / Merfolk 0.75 / Cyclone 0.85 / Burn 0.19; Inquisition 0.51 / 0.40 / 0.75 / 0.46 / 0.61; Wrench Mind (owner-chosen, two cards or one artifact) 0.70 / 0.55 / 0.45 / 0.70 / 0.75; Raven's Crime (owner-chosen, one card, retrace) 0.55 / 0.45 / 0.45 / 0.30 (they shed an Emrakul) / 0.60 |
| THREAT-RAT | Pack Rat | `1.0, 0.35` × m | m: EE 0.8 (Wave / O-Ring), Stompy 0.7 (big blockers), Merfolk 0.9, Cyclone 1.0, Burn 0.8 (Bolt kills it early) |
| WALKER | Liliana | `l1, 0.15` (legend rule) | l1: EE 0.9, Stompy 0.8, Merfolk 0.75, Cyclone 0.95, Burn 0.7 |
| REMOVAL | Dismember | `r1` (a 2nd copy is `0.5·r1`) | r1: Stompy 0.8, Merfolk 0.8, Burn 0.5 (life cost), Cyclone 0.4 (Curator only; Emrakul is protected), EE 0.2 (only Opalescence creatures) |

**State adjustments (part of the draft).**
- With the opponent's hand at 0, every DISRUPTION card is 0.05. Raven's Crime's retrace keeps working from the
  graveyard either way.
- Under our own Bridge, nothing changes in the ORDER. WHETHER to shed is the search's question, priced by the Bridge
  model in section 4.
- Retrace takes land cards only: Dakmor first, then a 2nd Urborg, then lands beyond the quota.

**Resolved shed order, full list one card per position.** The hand holds every card type: 2 Pack Rat, 2 The Rack,
1 Affliction, 2 Liliana, 1 Raven's Crime, 2 Bridge, 1 Inquisition, 1 Thoughtseize, 1 Wrench Mind, 1 Dismember,
3 Swamp, 1 Mutavault, 1 Urborg, 1 Dakmor. No board; the opponent holds 7. Most expendable first; the marginal value lost
is in brackets. (Computed with the curves above: an inline generator, no game.)

| # | EE | Stompy | Merfolk | Cyclone | Midrange Burn |
|---|---|---|---|---|---|
| 1 | Dakmor Salvage (0.03) | Dakmor Salvage (0.03) | Dakmor Salvage (0.03) | Dakmor Salvage (0.03) | Dakmor Salvage (0.03) |
| 2 | Liliana #2 (0.15) | Liliana #2 (0.15) | Liliana #2 (0.15) | Liliana #2 (0.15) | Bridge #2 (0.09) |
| 3 | Bridge #2 (0.17) | Bridge #2 (0.20) | Bridge #2 (0.20) | Raven's Crime (0.16) | Thoughtseize (0.10) |
| 4 | Dismember (0.20) | Inquisition (0.22) | Raven's Crime (0.25) | Bridge #2 (0.18) | Liliana #2 (0.15) |
| 5 | Pack Rat #2 (0.28) | Pack Rat #2 (0.25) | Urborg (0.30) | Urborg (0.30) | Pack Rat #2 (0.28) |
| 6 | Inquisition (0.28) | Urborg (0.30) | Pack Rat #2 (0.31) | Inquisition (0.32) | Urborg (0.30) |
| 7 | Urborg (0.30) | Raven's Crime (0.31) | Wrench Mind (0.31) | Pack Rat #2 (0.35) | Raven's Crime (0.42) |
| 8 | Raven's Crime (0.39) | Wrench Mind (0.47) | Swamp (0.50) | Dismember (0.40) | Bridge (0.45) |
| 9 | Affliction (0.43) | Affliction (0.49) | Affliction (0.54) | Affliction (0.43) | Swamp (0.50) |
| 10 | Swamp (0.50) | Swamp (0.50) | Inquisition (0.64) | Swamp (0.50) | Dismember (0.50) |
| 11 | Wrench Mind (0.59) | Pack Rat (0.70) | Liliana (0.75) | Wrench Mind (0.59) | Inquisition (0.52) |
| 12 | The Rack #2 (0.64) | The Rack #2 (0.72) | Thoughtseize (0.75) | The Rack #2 (0.64) | Affliction (0.59) |
| 13 | Pack Rat (0.80) | Thoughtseize (0.75) | The Rack #2 (0.80) | The Rack (0.80) | Liliana (0.70) |
| 14 | The Rack (0.80) | Liliana (0.80) | Dismember (0.80) | Swamp (0.85) | Wrench Mind (0.75) |
| 15 | Swamp (0.85) | Dismember (0.80) | Swamp (0.85) | Thoughtseize (0.85) | Pack Rat (0.80) |
| 16 | Bridge (0.85) | Swamp (0.85) | Pack Rat (0.90) | Bridge (0.90) | Swamp (0.85) |
| 17 | Liliana (0.90) | The Rack (0.90) | Swamp (1.00) | Liliana (0.95) | The Rack #2 (0.88) |
| 18 | Swamp (1.00) | Swamp (1.00) | Mutavault (1.00) | Swamp (1.00) | Swamp (1.00) |
| 19 | Mutavault (1.00) | Mutavault (1.00) | Bridge (1.00) | Mutavault (1.00) | Mutavault (1.00) |
| 20 | Thoughtseize (1.00) | Bridge (1.00) | The Rack (1.00) | Pack Rat (1.00) | The Rack (1.10) |

**Where it may surprise the USER (flagged for review):**
1. Against Midrange Burn, Thoughtseize sheds 3rd (factor 0.19, the USER's own *"poor against burn"*).
2. A 2nd Liliana always sheds right after Dakmor (legend rule).
3. The lands near the bottom: the MANA quota is 5 and the hand holds exactly 5 lands, so every land is in quota.
4. Raven's Crime sheds early everywhere: an owner-chosen single discard is the weakest disruption. Its retrace value
   comes later, from the graveyard, so a discarded Crime is NOT lost. A candidate amendment is "Raven's Crime sheds
   FIRST of all": it keeps working from the graveyard with retrace. Since the discard is retraceable, that is close to
   a sound fold. It is offered in 8R-2 as an amendment, not taken.

### 3.4 Opponent-choice discard (owner's model) and the opponent's own turn

- **Raven's Crime, Wrench Mind and Liliana's +1 make the OPPONENT choose.**
  - In our lookahead, over each hand sample, the opponent model chooses with the OPPONENT deck's own shed. EE has a
    bucket evaluator (`src/ai/duel/EeHandEval.cpp`); the others use their goldfish bucket policies through
    `ChooseNonCleanupDiscardIndex`.
  - In the real game, the owner chooses in its own process: `MsgKind::DiscardOwner` (`src/duel/DuelZoneWire.cpp:349-362`).
    That route is the provider's ranking, not a search: the named gap LDF-OWNER-DISCARD (`src/duel/DuelChannel.h:1098`).
  - The cards agent's R8-B adds the "target player discards N of its own choice" body, and Wrench Mind's "unless an
    artifact" alternative as a DiscardOwner variant.
- **Who searches what.** The opponent's choice is the opponent model's decision (the Syphon Mind doctrine,
  `src/core/OpponentDiscard.h:22-24`), so our side has nothing to search there. Searching it on the OWNER's side is a
  general LDF-OWNER-DISCARD improvement, not an 8 Rack item.

### 3.5 Mulligan (8R-3; USER doctrine 2026-12-26)

No hand-written mulligan rule. The bucket shed of 3.3 IS the hand evaluator, through the existing seam (`bucketkeep::Model`,
`src/ai/duel/BucketKeep.{h,cpp}`; the "Seam for other decks" in `duel-keep-policy-proposal.md` section 5).
- **`Kept(hand, k)`:** the 3.3 shed applied k times (the London bottom).
- **`Fill(cards, t)`:** the 3.3 bucket values of the lands, and of the spells castable by turn t (BB for Liliana and
  Wrench Mind; Mutavault pays generic costs, or {B} with Urborg).
- **`kHorizonTurn = 3`:** 8 Rack's curve top (Liliana, Bridge), against EE's 4. A named constant, USER-owned with the
  curves.
- **Discard's early value is priced by the horizon average,** not by a rule. A Thoughtseize castable on turn 1 counts
  on all three turns. The DISRUPTION curve also uses the opponent's EXPECTED hand on that turn (7, 6 + draws, ...),
  which is near-full in the opening, so it does not change the opening.
- **Keep criterion:** the stopgap as written. `value(kept) >= W[m+1]`, W from fresh 7s of this deck against this
  opponent and seat, with `r` derived (no free threshold).
- **The opponent term:** the factor table above (USER: *"removal ... weigh higher; counterspells and discard are good
  additions in most cases"*; *"an early targeted discard spell is almost never bad"*).

---

## 4. Evaluation needs (what the duel must price for 8 Rack to play well)

What int10 prices today, read from the code:
- **The no-win leaf is opponent life only.**
  - The function is `leafeval::Quantity` (`src/ai/TurnSolver.cpp:8803-8854`).
  - Our own life is added only under `NoWinLeafPricesOwnLife`, which defaults to false (`src/ai/DecisionProvider.h:2156`).
  - The board terms (TB_*) are off.
  - No duel provider overrides any of these.
- **Win%** (`MTG_DUEL_WINPROB`) is default OFF.
  - Mechanism: per-sample win 1; a no-win scores at most 0.05, scaled by death turn (`src/ai/NcK.h:213-233`). The mean
    over K is `NcK.h:239-265`.
  - Its A/B (bigq 201) is queued. The USER's ruling (*"optimizing for win% not win turn"*) is what it implements.
- **The opponent forecast** plays its next `develop_turns` = 3 turns (`src/duel/DuelRunner.h:104`) on a determinisation
  (`DuelRunner.cpp:4160`). It records, per turn:
  - burn to us;
  - attackers;
  - removal of our permanents (`DuelChannel.h:836-892`).
- **The projected attack in our lookahead:** every untapped creature with power > 0 attacks the PLAYER
  (`src/duel/DuelChannel.cpp:4117-4123`).

### The gaps, ranked by how much 8 Rack depends on them

**G1. The opponent's hand does not exist in our duel state, so all 14 discard spells and Liliana's +1 are dead.**
- **The finding:**
  - `PrepareDuelState` clears `players[1].hand` (`src/duel/DuelChannel.cpp:4309-4314`).
  - A targeted-discard cast with an empty target hand gets no variant (`TurnSolver.cpp:63622-63660`).
  - It is written down as "DUEL (W3, DEFERRED)" (`src/core/OpponentDiscard.h:31-36`).
- **The machinery exists, unwired:**
  - The zone view: hand count + known cards + a seeded sample of the unseen pool (`DuelZoneWire.cpp:131-186`).
  - The receiver fills `players[1].hand` to `hand_n` (`DuelChannel.cpp:915-939`).
  - `ResampleOpponentHidden` gives a fresh hand per K sample (`DuelZoneWire.cpp:168-186`).
  - `RealHandScope` swaps in the REAL hand at an executor resolution and resamples afterwards unless the hand was
    revealed (`DuelZoneWire.cpp:189-249`).
  - The P20 consumer lines are written out but NOT in `ZoneReadsOf` (`DuelZoneWire.cpp:72-104`).
- **Design (R8-A):**
  - (a) `ZoneReadsOf` adds `kZoneHand` for every opponent-hand reader: the P20 cards, The Rack, Affliction, Raven's
    Crime, Wrench Mind, and Liliana (`loyalty_abilities` effect `each_player_discards`).
  - (b) In a duel the reveal-and-pick cast is ONE root action. Its key carries NO pick, because the pick comes after
    information. Inside each K world the pick branches over that world's hand (a max inside the chance node: the K-sample
    rule of `duel-control-response-architecture.md` 3.7). At the real resolution, `RealHandScope(revealed = true)`
    shows the real hand and the pick is searched there, as an OwnerChoose-shaped decision (the `OwnInstantWindow.inc`
    "resolution choices" precedent), ordered by 3.2.
  - (c) Opponent-choice discard: `RecordOwnerDiscard` gets its executor callers (it has none today,
    `DuelZoneWire.cpp:260`), plus R8-B's DiscardOwner variants.
  - (d) The USER: *"Mulligans must be taken into account when modelling the opponent's hand; revealed cards must be
    tracked."* So the samples come from the keep-conditioned sampler (`MTG_DUEL_NC_KEEPCOND`, `src/duel/NcKeepCond.h`,
    default OFF, its A/B 4x-nckeep queued), and the reveal marks (`m_public_known`, `MTG_DUEL_NC_REVEALFIX` ON) keep
    every revealed card pinned.
- **Without G1 the deck plays a Rats-and-Rack deck that never casts most of its spells.**

**G2. The Rack clock: The Rack and Affliction in BOTH states, and the damage beyond the horizon.**
- **(a) Firing (R8-D).**
  - The trigger resolves in the VICTIM's process at its upkeep, on our permanent's projection. That needs
    `CrossSideCard` (`DuelChannel.cpp:415-439`), the Curse of Thirst / Cruel Reality "resolves in the victim's process"
    precedent (`EpuResolvesHere`).
  - In OUR lookahead, the opponent's notional upkeep (`TurnSolver.cpp:95102-95126`, the Mogis / curse hooks) reads
    `players[1].hand.size()`. With G1's `kZoneRecvHand` that count is EXACT: hand size is public, and the upkeep comes
    before their draw. Without G1 it reads 0 and over-credits 3 damage per Rack.
- **(b) Beyond the next upkeep (FC-HAND).** The forecast is the opponent's own engine playing its next 3 turns, so it
  KNOWS the opponent's hand size at each of its upkeeps.
  - Record `hand_n` per forecast turn.
  - Subtract Σ_Rack max(0, 3 − hand_t) and 3·[hand_t ≤ 1] per Affliction from the opponent's life on that forecast turn.
  - An opponent dead on forecast turn t is then a win line for us on turn t. The Rack clock enters the existing
    win-turn / win% currency, with no new hand-written leaf weight. That fits the USER's *"win% not win turn"*: under
    WINPROB that line is a win sample.
- **(c) FC-DISCARD.** A discard now must show in the forecast as both effects: the card they no longer cast, and the
  smaller hand at their upkeeps. The forecast's counterfactual replays (`DuelChannel.h:911-1066`) cover removed
  permanents only, so a hand card needs its own replay: the forecast sample minus the discarded card.

**G3. Ensnaring Bridge does not exist as an attack restriction anywhere.**
- **The finding:**
  - The only "can't attack" is the turn-scoped `cant_attack_mask` (`src/core/GameState.h:2786-2795`; `Combat.cpp:91`).
  - Our lookahead's projected attack ignores even that (`DuelChannel.cpp:4117-4123`).
  - The gap is recorded as owed in `src/ai/duel/StompyDuel.cpp:37-39` and `duel-threat-tiers-draft.md:507`.
- **Design:**
  - (a) An attack-legality static in `Combat.cpp` and `AIEngine.cpp:13605`: power > the Bridge controller's hand size
    means it can't attack. It applies to both sides' creatures in whichever state declares attacks.
  - (b) The opponent's state must know OUR hand COUNT. It is public, and the wire already carries `hand_n` per seat
    (`src/duel/DuelWire.cpp:574`). It needs either a public count field in `PublicView`, or `kZoneHand` sent the other
    way (Bridge in `ZoneReadsOf` keyed on the OTHER deck: the receiver gets `hand_n` placeholder or sample cards).
  - (c) The Bridge projection keeps its definition (`CrossSideCard`).
  - (d) The projected attack and the forecast game respect it. The forecast holds our hand fixed at its end-of-turn
    count: optimistic, since we draw, so disclose it.
  - (e) StompyDuel's `TutorKillContested` counts an active Bridge as contesting the "certain lethal" read, and the
    tutor's swing formula stops counting attackers Bridge forbids. This is the OWED note in the threat-tiers draft.
  - Once (a)-(d) exist, the price of holding a card under our Bridge falls out of the forecast. No hand-size leaf term
    is needed.

**G4. Liliana in the evaluation.**
- **The finding:**
  - Loyalty is in no main-search leaf. `MTG_DUEL_PW_LEAF` (USER-owned, OFF) feeds only the defender's block / Wave
    scorer (`DuelChannel.cpp:1993-1999`).
  - Our projected opponent attack never attacks our walker (`DuelChannel.cpp:4117-4195`), so our lookahead thinks
    Liliana is safe. The real opponent's engine can attack her (walker attacks are searched plan variants,
    `TurnSolver.cpp:118075-118114`).
- **Design:**
  - (a) The projected attack routes attackers to our walker under a stated opponent-model rule: attack the walker when
    the attack kills it and the player attack is not lethal. That is a modelling choice of the OPPONENT model and is
    disclosed.
  - (b) What Liliana is worth beyond the horizon (a +1 per turn) is not priced except through FC-HAND (her +1 lowers
    the hand counts at the forecast's upkeeps, if the forecast is told our walker activates). Propose: the forecast
    applies our walker's +1 at each of OUR intervening turns, the same "ours act passively" simplification that
    disclosure (d) of G3 uses.
  - (c) −2 is the defender's choice: `DefenderPick::EdictCreatures` (wire 6) exists (`DuelChannel.cpp:3683`,
    `DuelRunner.cpp:1938`); route Liliana's −2 to it.
  - (d) −6 piles: our split searched over an identity-folded partition set (identical permanents fold: for a board of
    5 Forest + 2 Island + 3 distinct creatures, about 72 splits); the opponent's pile choice goes through the defender
    pick. Self-target −2 / −6 is dominated (no dies-payoff in the list), so it is a sound fold, default ON. The cards
    agent's `OffersEdictSelfTarget` draft implements it.

**G5. Pack Rat and Mutavault on the other side's turn.**
- **The finding:**
  - The own-action window on the opponent's turn is an instant ALLOWLIST (`src/ai/duel/OwnInstantWindow.inc:1-60`).
  - No activated ability of ours is offered there: neither a Pack Rat token at their end step (it can attack on our
    turn, and keeps Dismember mana up) nor an animated Mutavault as a blocker.
  - Activated abilities at priority points are the G1-points gap (`duel-control-response-architecture.md:699`).
- **Design:**
  - Add two rows: an end-step "activate own ability whose effect lands in our state" row (Pack Rat's copy; the discard
    is OwnerChoose), and an after-attackers "animate a land to block" row.
  - Both are completeness items, priced by the existing window scorer.
- **Also:**
  - Our Rats' P/T in the OTHER state is baked at snapshot (audit R2-19). A Rat dying mid-turn must shrink the rest; the
    cards agent flags it to VERIFY.
  - Pack Rat's count must include an animated Mutavault (the cards agent's `PermCountsAsSubtype` fix).

**G6. The opponent prices its OWN life only at death.**
- **The finding:**
  - The opponent's no-win leaf is OUR life (`Quantity`).
  - Its own life enters only as a death within the horizon: death rank, or the WINPROB survival grade.
  - So the opponent dumps its hand into our Rack, and does not hold lands, until the Rack damage is lethal inside its
    horizon. Real players sandbag against The Rack. The cards agent's note that sandbagging "falls out of the shared
    resolver" holds only once own life is priced.
- **Why it matters:** it makes 8 Rack look BETTER than it is. In the reverse direction, our own Thoughtseize 2 life
  and Dismember 4 life are free in our leaf against Burn.
- **Design:** no new term. This is the USER-owned D-1 (`MTG_DUEL_LIFE_TIE`, recommended ON) and the WINPROB adoption,
  plus FC-HAND's clock (G2b) on the victim's side: the victim's forecast of OUR turns ends at its own next upkeep, so it
  sees the Rack damage it is walking into. It is listed here so the 8 Rack A/Bs read with that bias stated.

**G7. Opponent-choice discard is not searched by the owner (LDF-OWNER-DISCARD, 3.4).**
- Its effect: against EE / Cyclone the owner's static ranking may shed the wrong card. That makes our Raven's Crime /
  Wrench Mind / Liliana +1 look slightly better or worse than they are.
- Lower priority: general, not 8 Rack's.

**G8. The turn cap.**
- `max_turns` = 15 rounds (`src/duel/DuelRunner.h:205`), and a game left unresolved there is graded as not won.
- The Rack plan wins late, especially against EE's Presence card flow.
- **Measure** the cap-hit rate in the first 8 Rack census before reading any matchup number. If it is material, the cap
  for 8 Rack pairings is a USER question with numbers. (Not asked yet: still to be measured.)

**G9. Graveyard.**
- Nothing to add. The leaf does not value graveyards, and 8 Rack's graveyard use stays inside its own state: retrace
  fuel comes from the hand, and Dakmor's dredge is a draw replacement.
- The OPPONENT's graveyard is cleared in our state (`PrepareDuelState`). That matters only for the sideboard Surgical
  Extraction / Leyline, which do not play.

**Verify items (cheap, at implementation time):**
- Ulamog, the Ceaseless Hunger's cast trigger (`cast_trigger_exile_target_permanents` 2) and Infinite Gyre's destroy
  reach OUR permanents in the duel: our Bridge and our Rack.
- Merfolk's Vial (`duel-vial-instant-speed.md`), Cyclone's Brainstorm and EE's Force of Vigor are offered as responses
  to our sorcery-speed discard.
- Vodalian Hexcatcher's tax counter (`MTG_DUEL_HEX_TAX_ORDER`, D-2) reaches our noncreature spells.

---

## 5. Matchups (the duel small set)

Each verdict is a prior from card reasoning, before any game. Capabilities are marked **[exists]**, **[gap Gn]**, or
**[card]** (built by the cards agent's packages).

### Enchanted Evening (EE wins by Opalescence beaters under a Parallax Wave lock; Evening + Calming Verse wipes us)
- **Plan:**
  - Turn-1/2 Thoughtseize on Force of Vigor / Evening / Opalescence.
  - Liliana +1 grinds their hand (but Presence refills it).
  - Bridge (with our hand at 0) stops every Opalescence beater whose power (= mana value) exceeds our hand size.
  - The Rack clock is slow here because of Presence. Pack Rat is exposed to Wave and O-Ring.
- **Key cards:** Thoughtseize, Liliana, Bridge, The Rack.
- **What beats us:**
  - Evening + Calming Verse (every permanent of ours, lands too).
  - Evening + Opalescence: our lands become 0/0 enchantment creatures and die (symmetric, but EE sets it up).
  - Force of Vigor on Bridge or The Rack.
  - Presence keeping their hand above 2.
- **Capabilities:**
  - [exists] EE's WP5 cross-side statics (Evening, Opalescence); Verse under Evening; FoV pitch responses.
  - [gap G1] discard. [gap G3] Bridge against Opalescence beaters.
  - [gap G4] Opalescence creatures attacking Liliana in our lookahead.
  - [gap G2] The Rack against a Presence-refilled hand.
- **Prior:** unfavourable to even.

### Stompy Surprise (elf ramp into Natural Order / Craterhoof / fatties; Hornet Queen)
- **Plan:**
  - Dismember on Archdruid / Priest early; discard on Natural Order / Craterhoof.
  - Bridge locks the board: Hornet Queen's 1-power flyers too, while our hand is empty.
  - Liliana −2 against a lone fatty (weak against elves and tokens).
  - The Rack shines: elves dump their hand fast.
- **Key cards:** Bridge, Dismember, Thoughtseize, The Rack.
- **What beats us:**
  - A turn-3/4 Craterhoof before Bridge.
  - Terastodon on Bridge [exists: duel Terastodon targets any player's noncreature permanents].
  - A big hand of ours under Bridge.
- **Capabilities:**
  - [gap G3] Bridge, including StompyDuel's tutor-lethal read (OWED).
  - [exists] the defender-pick edict for −2 (wire 6).
  - [card] Dismember, The Rack.
- **Prior:** favourable once Bridge lands; a race otherwise.

### Merfolk (lords + Vial; islandwalk via Spreading Seas / Tide Shaper; Sink into Stupor)
- **Plan:**
  - Bridge is a hard lock: no artifact answers. Sink into Stupor bounces it, and we recast it.
  - Dismember lords; discard lords on turns 1-2 (Vial first, E2).
  - The Rack: Vial and a cheap curve empty their hand fast.
- **Key cards:** Bridge, Dismember, Inquisition (everything they play is mana value 3 or less), The Rack.
- **What beats us:**
  - A turn-1 Vial into a lord curve: lethal by turn 4, before Bridge.
  - Spreading Seas on Urborg / Mutavault (colour and islandwalk).
  - The Hexcatcher tax on Bridge.
- **Capabilities:**
  - [gap G3] Bridge.
  - [exists] Spreading Seas over Urborg (P15 precedence: the setting effect wins); the Hexcatcher tax.
  - Verify Vial responses to our discard.
- **Prior:** favourable.

### Unpredictable Cyclone (Cyclone + cyclers into free Emrakul / Ulamog; cantrips, Remand, Toxic Deluge)
- **Plan:**
  - Thoughtseize on Cyclone or Long-Term Plans (Inquisition cannot take Cyclone at mana value 5: Inquisition factor 0.46).
  - Bridge blanks Emrakul's attack: annihilator triggers only on attack, but its cast trigger still grants the extra turn.
  - Liliana −2 edicts a lone Emrakul (it shuffles back).
  - Rats race their setup; Toxic Deluge answers them.
  - The Rack is weak: blanks in hand and cantrips.
- **Key cards:** Thoughtseize, Bridge, Liliana, Pack Rat.
- **What beats us:**
  - Ulamog, the Ceaseless Hunger exiling Bridge and The Rack on cast; Infinite Gyre destroying Bridge.
  - Curator beats while our hand holds 4 or more.
  - Remand on our 3-drops.
- **Capabilities:**
  - [gap G1] discard. [gap G3] Bridge against Emrakul.
  - Verify Ulamog's cast triggers reach our permanents.
  - [exists] Remand, Deluge, Emrakul's protection (Dismember cannot target it).
- **Prior:** even to favourable.

### Midrange Burn (burn face; Price of Progress; Chandra; Lavamancer fed by graveyards)
- **Plan:**
  - Basics first (USER rule).
  - Inquisition over Thoughtseize (E1). Dismember paid with mana, not life.
  - The Rack and Affliction punish a hand burn empties itself; Mutavault and Rats race.
  - Liliana +1 strips burn spells, but she dies to burn and attacks.
  - Bridge only stops Swiftspear / Incinerator.
- **Key cards:** The Rack, Affliction, Inquisition, Wrench Mind (two burn spells), Mutavault.
- **What beats us:**
  - The raw race. Our own life payments: Thoughtseize, Dismember's Phyrexian mana.
  - Price of Progress on our nonbasics.
  - Lavamancer fuelled by the graveyard our own discard fills.
- **Capabilities:**
  - [exists] basics rule (`BasicsRuleLive`); Phyrexian pay-life twins searched.
  - [gap G6] own life unpriced (D-1 / WINPROB, USER-owned).
  - [gap G2] Rack clock beyond the horizon.
- **Prior:** unfavourable to even.

---

## 6. Staged plan for the CPU work (later; ordered; coordinated with `wip/ctl-8rack-cards`)

Every build goes through `./build.sh` / the burst queue. Every big run is ONE pooled batch under the box lock. Validation
is duel-based, since 8 Rack is duel-only (X-2).

1. **S1: cards + routing (no duel semantics yet).**
   - The cards agent's data and C++ for the nine missing main cards:
     - R8-D, player-keyed upkeep triggers: The Rack, Affliction.
     - Pack Rat: the CDA count fix for an animated Mutavault, plus the repeatable discard-cost token copy.
     - Liliana's three loyalty effects.
     - R8-B, the owner-choice discard body: Raven's Crime, Wrench Mind.
     - Ensnaring Bridge's attack-legality static (G3a).
     - Dismember's data.
     - Dakmor's dredge data.
   - Sideboard data only (Duress, Leyline, Darkblast).
   - `EightRackProvider` / `EightRackDuel` + the `test_ctl_routing` rows (section 2).
   - Gate: units + the routing tests. Units for each card, as the drafts list them.
2. **S2: the hidden-hand route (G1 = R8-A).**
   - `ZoneReadsOf` lines; the pick-free duel root key with the per-world pick; the `RealHandScope` resolution pick;
     `RecordOwnerDiscard` callers.
   - `test_duel` units: the count crosses; Thoughtseize reveals, pins the hand and resamples; Raven's Crime asks the
     owner.
   - This also turns ON the dormant discard of Swamps, Crucible and RCS in the duel. Their duel classes move, so the
     cross-deck census reads them.
3. **S3: Bridge in the duel (G3b-e).**
   - The hand-count projection, the cross-side Bridge, the projected-attack and forecast restrictions (the
     `cant_attack_mask` honour included), and StompyDuel's contest.
   - Units: a Bridge with hand 0 stops a 1-power attacker in the opponent's state, our lookahead and the forecast.
4. **S4: the Rack clock (G2 = R8-D duel half + FC-HAND + FC-DISCARD).**
   - Units: The Rack fires in the victim's process with the real hand count; the forecast's hand trajectory yields a
     forecast death.
5. **S5: Liliana in the duel (G4)**, plus the G5 own-turn-window rows (Pack Rat at end step, a Mutavault block).
6. **S6: duel sanity (first games).**
   - 8 Rack against all five small-set decks, both seats, 4 deals each: 40 games in ONE pooled batch, census seeds. At
     roughly 650 CPU-s a game plus the K-sample hand cost, that is about 8 CPU-h, around 15-20 min wall on the full box.
   - Read the turn-cap hit rate (G8) and the heartbeat.
   - Every game gets an Opus review (USER X-3b: *"use inference to analyze any changes in behaviour"*). Defects go to
     fix agents; repeat until the review runs dry.
7. **S7: provider levers (USER-owned, default OFF until answered).**
   - `MTG_8RACK_CAST_ORDER` (8R-0); the 3.2 pick order (8R-1); `MTG_8RACK_BUCKET_DISCARD` (8R-2); the BucketKeep model
     (8R-3).
   - One paired held-out duel A/B per lever on the small set, sized to the effect. The bar is per deck and per pairing:
     no worse.
8. **S8: the duel Claude-play sweep** (`claude-play.md`, duel protocol; Opus drivers per the fan-out rule) over about
   15-20 games; flagged bugs feed back into S2-S5 fixes. Then the USER plays references in the viewer, from the PRIMARY
   checkout only.
9. **S9: census tier rows for 8 Rack** (X-3 tier, `wip/duel-census-tier`), accepted through its flow.

Dependencies: S2 → S4 (the clock needs the count); S3 is independent of S2 except for the hand-count field (shared,
built once in S2); S5 needs S2 (+1 discard) and the defender pick (exists). S6 needs S1-S4 at least. Without G1-G3 the
games measure a different deck.

---

## 7. Open USER questions (defaults taken; nothing waits on them)

Each is written out in full in `docs/design/control-decks-user-questions.md`, section "8 Rack".
- **8R-0:** the cast order (3.1). Default: generic tiers until approved.
- **8R-1:** the discard-target ORDER per opponent, with E2 / E3 (3.2). Default: the provider's generic order (the P20
  front).
- **8R-2:** our discard buckets and curves (3.3), and the "Raven's Crime sheds first" amendment. Default: not adopted
  (generic ranking); the amendment is not taken.
- **8R-3:** the mulligan through BucketKeep at `kHorizonTurn = 3` (3.5). Default: the existing duel keep path until
  approved.
- **8R-4:** offering self-targets for Raven's Crime / Wrench Mind / Thoughtseize / Inquisition in 8 Rack (Bridge and
  Dakmor can profit). Default: OFFER them (no prune).
- **8R-5:** Mutavault under the basics rule against Price of Progress. Default: no exception.
- **8R-6:** games 2/3 with sideboarding. Default: game 1 only.
