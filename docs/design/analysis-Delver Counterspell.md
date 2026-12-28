# Analysis ledger: Delver Counterspell (1v1 mono-blue tempo-control)

Deck: `decks/Delver Counterspell/Delver Counterspell.cod` (USER, added 2026-12-27 to the primary checkout; committed on
`wip/ctl-delver` 57321c29e, branch cut from `wip/ctl-int10` d49baa564). Started 2026-12-28 at the USER's request, with
the focus on inference (research, rules reasoning, design, reading games): the CPU is busy with other runs.

List (60): 4 Delver of Secrets, 2 Baral, Chief of Compliance, 4 Torrential Gearhulk, 4 Counterspell, 4 Memory Lapse,
4 Dismiss, 2 Spell Pierce, 4 Cryptic Command, 2 Sublime Epiphany, 4 Fact or Fiction, 2 Sapphire Medallion,
20 Island, 4 Mystic Sanctuary.

**Sibling:** `decks/Counterspells` (ledger `docs/design/analysis-Counterspells.md`; questions CS-0..CS-6 in
`docs/design/control-decks-user-questions.md`). Shared: Counterspell, Memory Lapse, Dismiss, Cryptic Command, Sublime
Epiphany, Fact or Fiction, Torrential Gearhulk, Mystic Sanctuary, Sapphire Medallion, Island (all implemented before
this deck). New here: Delver of Secrets, Baral, Spell Pierce. Absent here: Force of Will, Snapcaster Mage, Archmage's
Charm, Miscalculation, Spell Snare.

**Mode: duel-only in practice** (the X-2 question for Counterspells applies identically: every counter is dead or
dominated in goldfish). No goldfish GT, value leaf or mulligan generation is proposed; validation is duel-based.
The deck is NOT in `test/regression_cases.sh` (the generators' suite gate is moot while no generator runs).

## Stage 1: coverage (2026-12-28)

At `wip/ctl-int10` three cards were missing: Delver of Secrets (transform DFC // Insectile Aberration), Baral, Chief of
Compliance, Spell Pierce. Everything else in the list was already implemented by the Counterspells work (I1 + the Tier 3
cards). Oracle text for the three new cards verified from Scryfall on 2026-12-28 (Insectile Aberration is "Creature --
Human Insect", 3/2 Flying, colour indicator blue).

## Stage 2: research drafts + implementation (2026-12-28, commit f28979901 on wip/ctl-delver)

Drafts (JSON, research-brief format, with an mtg-rules `review` field):
`logs/control-decks/Delver Counterspell/delver-of-secrets.json`, `.../baral-chief-of-compliance.json` (force-added).
Spell Pierce is data only (no draft file; reasoning below).

| Card | Tier | What it needed | Status |
|---|---|---|---|
| Delver of Secrets // Insectile Aberration | 2 | New params `upkeep_reveal_transform_types` ["Instant","Sorcery"] + `upkeep_reveal_transform_back_name`; one body `PerformUpkeepRevealTransform` (SpellEffects.h) called at the executor's upkeep (GameEngine::UpkeepTail), the rollout's (SimulateUpkeepAfterArrivals, lockstep) and each Paradox Haze extra upkeep. Reuses Herald's Horn's upkeep look (known-top marking), Bloodline Keeper's in-place face swap, and the duel NC public mark (the revealed card is marked `m_public_known` + known-top: the opponent knows our next draw -- USER ruling "revealed cards must be tracked"). Back faces become their front face in every other zone (RevealedCard). Viewer: the existing look-at-top yes/no prompt. | implemented, 10 unit cases |
| Baral, Chief of Compliance | 2 | Clause 1: a new GENERIC reducer clause (5) `reduces_spell_types` (card-type mask; Instant\|Sorcery, 1) in the one reducer walk (ManaPayment.cpp EffectiveSpellCost) and the predicate family (IsGenericSpellCostReducer / GenericSpellReductionCeiling), every explicit-clause planner site audited (same-turn credit, ManaPruneBound bail, enumerator gates, the viewer line checker). Duel responses already price via EffectiveSpellCostFor (WP-C1). Clause 2: `counters_spell_may_loot` -- at THE ONE duel site where a counter lands (DuelExchange::FinishResolve), a follow-up choice of the counter's controller: decline (the "may") or put Baral's trigger on the stack (answerable); on resolution draw 1 then a SEARCHED discard over distinct hand cards, ordered by the provider's cleanup ranking. Fires only when the counter lands on a SPELL (not a fizzle, not a paid tax, not an ability). | implemented, unit cases; goldfish loot DEFERRED (Q DC-8) |
| Spell Pierce | 1 | Data only: Miscalculation's tax counter (`counter_unless_pays` 2 -> CtrKind::Tax) + Unwind's noncreature filter (`counter_target_spell_types` ["Card","-Creature"]); `goldfish_inert` (Miscalculation precedent). As the active side's answer it is offered only when the responder cannot pay (the shared tax-answer prune, open R-2 / Counterspells Q1). | implemented, 3 unit cases |

Shared work the new cards ride (already in the tree): WP-C1 caster-aware cost, WP-C2 Memory Lapse as a duel counter,
WP-C3 resolve_own, the W3 exchange (counter wars), Mystic Sanctuary's searched top-set pin.

## Stage 2b: routing (2026-12-28)

Delver Counterspell holds Torrential Gearhulk + Sublime Epiphany, which are Counterspells' signature
(`ControlDeckProvider`), so before this change it would have ridden `CounterspellsProvider`, and
`test_ctl_routing`'s "no other decklist under decks/ reaches a control-deck provider" would fail.

**Decision: its own provider** (`DelverCounterspellProvider`, Name "DelverCounterspell", an empty DeckProvider
derivation like every other control deck; duel class `DelverCounterspellDuel`), signature `Delver of Secrets` OR
`Baral, Chief of Compliance` (no other list under decks/ holds either -- grep 2026-12-28), checked BEFORE Counterspells.
Why not route it to Counterspells deliberately: the always-own-a-provider rule (USER 2026-09-18), and a later
Counterspells cast order / bucket table (CS-0, USER-owned) would silently apply to a list with a different curve (a
1-drop threat package, Baral, no Force of Will / Snapcaster). Both providers are empty today, so nothing is lost; shared
logic can move to a common base when either gets an approved order. No other deck's routing changes: the new test
`any(...)` only matches lists holding Delver/Baral, and Counterspells' own terms are untouched.
Tests: `test_ctl_routing.cpp` (CtlLists + CtlDecks rows; the cut test drops each of Delver / Baral in turn),
`test_spell_pierce.cpp` (the real .cod routes to DelverCounterspell, Counterspells' .cod still to Counterspells).

## Stage 3: provider design drafts (USER-owned; NOT adopted -- every item below is a QUESTION, defaults in force)

Nothing in this section is built. Until the USER approves, the deck plays the generic surface (generic cast tiers,
generic cleanup shed, generic keep).

### DC-0. Cast order (full list, one item per position)

Own-turn casts only (counters and Fact or Fiction are mostly cast on the opponent's turn through the response menus;
their position here is the nominal order for the depth-0 runner / playout and the goldfish rider).

1. Land drop (Island; Mystic Sanctuary when it enters UNTAPPED with an instant in our graveyard, with its searched
   top-set -- and Island over Sanctuary against Midrange Burn, see DC-5)
2. Delver of Secrets
3. Baral, Chief of Compliance
4. Sapphire Medallion
5. Cryptic Command, tap-all-opposing-creatures + draw (only before an attack that it turns into lethal or a big swing)
6. Cryptic Command, bounce + draw (same condition: removes the one blocker)
7. Torrential Gearhulk (own turn only when no opposing turn is better: main 2; its searched recast)
8. Sublime Epiphany (own turn: bounce + token copy of Gearhulk / Aberration + draw; main 2)
9. Fact or Fiction (own turn only when nothing else uses the mana this turn cycle)
10. Dismiss (nominal; goldfish rider / own-turn answer)
11. Counterspell (nominal)
12. Memory Lapse (nominal)
13. Spell Pierce (nominal)

Reasoning: Delver first because every upkeep it is in play is a 40% flip roll (24 instants / 60); Baral before
Medallion because Baral discounts the same counters (both take 1 generic off Dismiss / Memory Lapse / FoF / Cryptic /
Sublime; neither touches Counterspell or Spell Pierce), adds a 1/3 blocker against Stompy's elves / Swiftspear, and
loots on every counter, while Medallion additionally discounts Gearhulk / Baral itself. On T2 with two lands the real
fork (Baral vs Medallion vs hold Memory Lapse / Spell Pierce) is the search's: the order only ranks.
- **Default:** generic tiers (creatures 10 -> Delver, Baral; artifacts; instants 20).
- **Recommendation:** approve as listed (and the Counterspells CS-0 list separately; the two decks keep separate
  orders).

### DC-1. Main 1 vs main 2 (X-1: "in 1v1, cast in main 1 only when it impacts combat")

| Card | Main | Why |
|---|---|---|
| Delver of Secrets | 2 | no haste, no combat effect this turn; casting after combat hides it from the opponent's combat read |
| Baral | 2 | same; it blocks next turn either way |
| Sapphire Medallion | 2 | no combat effect |
| Cryptic Command tap-all / bounce | 1 (beginning of combat) | it changes this turn's combat |
| Torrential Gearhulk | 2 (or flash on the opponent's end step) | 1 only when its recast is a combat-changing Cryptic |
| Sublime Epiphany | 2 | the token copy cannot attack this turn; 1 only when the bounce removes the lethal-blocking creature |
| Fact or Fiction | 2 (prefer the opponent's end step) | no combat effect |

Depends on X-1 (searched main 2 for control decks in the duel) like Counterspells' CS-3. **Default:** whatever the
deck-level `DeckUsesSecondMain` gives today (both mains are searched in the duel when it is true). **Recommendation:**
approve.

### DC-2. Discard buckets (duel), USER bucket doctrine

Quotas count hand + battlefield; only the overflow of a quota is sheddable; sub-buckets are fungible upward; inside an
over-full bucket shed by distance-to-playable. Applies to the cleanup discard AND Baral's loot discard (the loot's
searched discard is ordered by the provider's cleanup ranking).

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands | up to 4 |
| K2 | COUNTER CORE | counters, order below | 2 in hand |
| K3 | CLOCK | Delver/Aberration or Gearhulk (battlefield counts) | 1; in hand prefer Gearhulk once we control 5+ lands, else Delver |
| K4 | COUNTER CORE-2 | counters, order below | +1 (3 in hand) |
| K5 | MANA-2 | lands | up to 6 while a Gearhulk or Sublime is held, else 5 |
| K6 | DRAW | Fact or Fiction | 1 |
| K7 | BARAL | Baral, Chief of Compliance | 1 while none is ours on the battlefield (a 2nd is dead while one lives: legend rule) |
| K8 | COUNTER OVERFLOW | counters beyond K4 | no cap |
| K9 | SECOND THREAT | 2nd Gearhulk, Sublime Epiphany, 2nd Delver | no cap, in that order |
| K10 | MEDALLION | Sapphire Medallion | 1 while we control 3 or fewer lands and no Medallion |
| K11 | SURPLUS | lands beyond K5, Medallions beyond K10, a 2nd Baral while one is ours, a 2nd FoF | shed first |

**Counter order** (best first, one per position): 1 Counterspell, 2 Cryptic Command, 3 Memory Lapse, 4 Dismiss,
5 Spell Pierce. Opponent scaling (USER interaction-value model: counters are near-generic, better against DEPENDENT
decks): against Cyclone and Enchanted Evening keep the core at 3 (K2 = 3) -- their win needs one 4-5 mana card each;
against Merfolk and Midrange Burn lower Memory Lapse below Spell Pierce (a re-cast 1-2 mana spell costs them little)
and treat Delver as the K3 clock only while no islandwalk lord is on their board (DC-5).
Island vs Mystic Sanctuary inside the land buckets: keep the Sanctuary over an Island while we control 3+ other Islands
and an instant is in our graveyard (it enters untapped and rebuys it -- and flips a Delver next upkeep); otherwise the
Island (the Sanctuary enters tapped); against Midrange Burn always the Island (Price of Progress, USER ruling).
- **Default:** generic shed (GenericProvider max-MV shed -- which sheds Gearhulk and Sublime first, the reverse of what
  the deck wants).
- **Recommendation:** approve behind a `MTG_DELVER_BUCKET_DISCARD`-style flag default OFF until approved (the EE
  precedent), one index per call (the house precedent), then measure.

### DC-3. Delver flip support

- The deck has no cantrips and no library manipulation except Mystic Sanctuary (puts an instant from the graveyard on
  top: a KNOWN flip next upkeep, at the cost of redrawing a seen card) and Fact or Fiction (takes the top five; the new
  top is unknown again).
- Flip odds from an unknown top: P = instants-in-library / library (24/60 = 0.40 at the start; ~0.40 after a typical
  opening hand). Cumulative: 40% after 1 upkeep, 64% after 2, 78% after 3. Every instant drawn, countered or cast
  lowers it slightly; Sanctuary rebuys keep it up.
- The engine already searches Sanctuary's top-set (fan {each instant, decline} on the land-entry pin), so the flip value
  of topping an instant is found whenever the horizon reaches our next upkeep; the non-clairvoyant duel search samples
  our own unknown top but keeps a known top (the Sanctuary put) in place, so a known flip is priced exactly.
- **Proposal (provider ORDER only, no prune):** with an unflipped Delver on our battlefield, order Sanctuary's top-set
  candidates instant-first by the counter order above (Counterspell first) ahead of "decline".
- **Default:** no order (the search's own ranking). **Recommendation:** approve as an order hint; no measurement owed
  (order-only, nothing removed).

### DC-4. Baral counter-loot

- "May draw": searched (decline is candidate 0). Proposal: the provider orders "draw" first except when our library
  holds <= 2 cards (decking).
- The discard: searched over every distinct hand card, provider-ordered by DC-2's shed order (a binned instant feeds
  Gearhulk and Sanctuary, so the shed order deliberately keeps Counterspell / Cryptic over Medallion and surplus lands).
- **Default:** the implemented order (decline first; discard by the generic cleanup ranking).
- **Recommendation:** approve "draw first" + the DC-2 order once DC-2 is approved.

### DC-5. Counter targeting per small-set opponent (Spell Pierce / Memory Lapse / Dismiss)

Order hints for the response menus (ORDER only: every legal counter on every legal target stays offered and searched;
the menus already enumerate them). Card facts from `cards.json`.

| Opponent | Counter (in priority) | Let resolve | Spell Pierce | Memory Lapse | Dismiss |
|---|---|---|---|---|---|
| Enchanted Evening | Enchanted Evening ({3}{W/U}{W/U}) and Opalescence ({2}{W}{W}) -- together they make our Islands 0/0 enchantment creatures (a wipe of every land); Parallax Wave (exiles Delver / Gearhulk); Enchantress's Presence | Wild Growth / Utopia Sprawl, Sterling Grove, Calming Verse (hits nothing of ours), O-Ring if no target | excellent (every EE spell is noncreature) | good (re-draw costs them a turn) | the combo piece |
| Stompy Surprise | Natural Order (sorcery, Pierce-able), Craterhoof Behemoth / Terastodon (destroys up to 3 of our Islands) / Worldspine / Ghalta, Call of the Wild, World War Hulk, Worldly Tutor | 1-mana elves (Delver/Baral block them), Archdruid unless it enables Hoof that turn | Natural Order, Worldly Tutor, Call, Hulk | Natural Order (sets them back a turn and a card) | Hoof / big creature |
| Merfolk | Aether Vial on turn 1-2 (makes every later Merfolk an uncounterable ability), Lord of Atlantis and Master of the Pearl Trident (islandwalk: we control only Islands, so every other Merfolk becomes unblockable), Kumena's Speaker / Mistbinder late | Silvergill Adept / Tide Shaper when a lord is not live; Spreading Seas (our lands are Islands anyway) | Aether Vial, Sink into Stupor (their tempo answer to our Gearhulk) | lords (cheap, they recast it, but it buys the race a turn) | a lord |
| Unpredictable Cyclone | Unpredictable Cyclone ({3}{R}{R}) above all: Emrakul cast through it "can't be countered"; Long-Term Plans / Brainsurge when they set up a Cyclone turn; Remand wars | Ponder / Brainstorm (cantrips), Street Wraith cycling (an ability: Sublime's ability mode only) | Cyclone when they tap out | Cyclone (back on top = no new card; buys a turn) | Cyclone |
| Midrange Burn | Chandra, Torch of Defiance; Fireblast and Skewer / Bolt only when they would be lethal or near-lethal; Price of Progress (counts our nonbasic Sanctuaries: play Islands) | early Bolt at our face while life is high; Swiftspear (Baral blocks it) | burn spells when they are tapped down to < 2 | weak (a 1-mana spell recast) | Chandra / lethal Fireblast |

- **Default:** the menus' native order. **Recommendation:** approve as order hints only (no prune); measure later in a
  duel A/B.

### DC-6. Mulligans (USER doctrine 2026-12-26: no mulligan-only rules; the discard buckets decide)

- Bottom = the DC-2 shed order. Keep = DC-2 bucket fill vs the expected fill after a mulligan (STOPGAP), with the
  per-bucket diminishing-returns curves (lands gradual: the 2nd and 3rd land are near-mandatory, the 5th is worth
  little in a 7; counters: the 1st and 2nd high, the 4th low; Delver: the 1st high, duplicates low except as
  redundancy against Bolt / Searing Blaze; Baral: the 1st only).
- Opponent scaling: counters up against Cyclone and EE (dependent decks with 4-5 mana keys), neutral against Stompy,
  down against Merfolk (Vial) and Burn (redundant cheap spells); Delver up against Cyclone / EE (a fast clock matters
  against combo), down against Merfolk (islandwalk races past it) and Burn (dies to every burn spell).
- **Default:** the engine's generic keep (no Delver Counterspell keep table). **Recommendation:** adopt the DC-2
  buckets as the stopgap keep/bottom once DC-2 is approved (the EE keep-policy route), duel-only.

## Card-level questions (defaults taken)

- **DC-7 Delver's reveal is folded in the ENGINE, not searched.** A non-instant/sorcery top is never revealed (revealing
  only leaks information: a sound fold). An instant/sorcery top is always revealed. That second half is NOT strictly
  sound in the duel: the reveal marks the card public, so the opponent's NC search learns our next draw, and the 3/2
  flier becomes a flier-removal target; the independent read-review (2026-12-28) rates it a lossy shortcut living in
  the engine, which the prune rule (USER 2026-12-22) allows only with data + your agreement. **Choice:** (a) agree to the
  fold (the information loss is one known card; a 1/1 with no other text vs a 3/2 flier); (b) replace it with a
  searched upkeep digit (Herald's Horn's BoundaryFan route: reveal / keep hidden, both branched) -- a code change for
  the integration branch. **Default:** the fold, as built. **Recommendation:** (a); if you prefer the strict reading,
  (b) is small and reuses the Horn's machinery.
- **DC-8 Baral's goldfish loot is deferred.** In goldfish the only counter targets are our own spells (the self-target
  rider); the optional rummage after countering our own spell is never taken (declining is legal). Doing it needs a
  new searched pin on the rider in both apply worlds. **Default:** deferred (the deck is duel-only in practice).
  **Recommendation:** keep deferred unless the deck is made goldfish-enabled.
- **DC-9 (information).** (a) Baral's "may draw" is decided as the trigger goes on the stack, not at resolution
  (identical unless the trigger itself is answered; no small-set deck can). (b) Insectile Aberration's mana value on
  the battlefield reads 0 (should be 1, CR 712.8e); only an MV-exact battlefield reader cares (Ratchet Bomb, Linessa),
  none in the duel small set; bracket-noted. (c) Shared with Counterspells R-2 / Q1: the tax-answer prune also covers
  Spell Pierce (as our own turn's answer to an opposing response it is offered only when the responder cannot pay {2}).

## Stage 4: matchup reasoning (inference; engine gaps flagged)

General plan: a tempo-control deck, not a pure draw-go deck. Delver (and Baral) is the early clock; counters protect it
and stop the opponent's key spells; Gearhulk (flash 5/6, rebuys a counter or a Cryptic) and Sublime Epiphany close.
Optimise win% (USER: "We should be optimizing for win% not win turn.").

- **Enchanted Evening (favourable if we hold counters).** Their kill and their lock both need a 4-5 mana enchantment
  (Enchanted Evening + Opalescence wipes our lands; Parallax Wave exiles our creatures; Opalescence animates their
  enchantments). Every one is noncreature: Spell Pierce on curve is strong. Plan: Delver T1, hold Pierce / Counterspell
  from T3 on, counter Presence only when nothing better is coming, never tap out on our turn for Gearhulk when they
  have 4+ lands and cards (flash it at their end step instead). Force of Vigor kills Sapphire Medallion and
  Torrential Gearhulk (an artifact creature) at instant speed. Engine needs: hold-vs-deploy (WP-C6), opponent-end-step
  flash (WP-C4), the EE+Opalescence land wipe modelled in our forecast (the opponent forecast must see it).
- **Stompy Surprise (even).** Elves are blocked by Baral (1/3) and an unflipped Delver; the danger is Natural Order ->
  Craterhoof (8 mana, haste, +X/+X trample) or Terastodon (destroys up to three of our Islands, gives us 3/3s). Counter
  Natural Order / Worldly Tutor / Call of the Wild / World War Hulk / Hoof; ignore mana elves. Cryptic tap-all on their
  turn (in response to the Hoof trigger is too late: tap in their beginning of combat) is a strong fog. Engine needs:
  Cryptic's tap mode at the opponent's beginning of combat (EXISTS: a modal card with a non-counter mode in hand opens
  BeginCombat / AfterAttackers / AfterBlockers / DrawStep / EndStep, OpponentResponses ModalWindows), counter-on-ETB-trigger via Sublime's ability mode (Hoof's ETB is a
  triggered ability: Sublime can counter it -- partial in the engine, X-11).
- **Merfolk (unfavourable).** Lord of Atlantis and Master of the Pearl Trident give islandwalk; we control only Islands,
  so every other Merfolk is unblockable once a lord lives; Vodalian Hexcatcher (flash) taxes our noncreature spells {1}
  by sacrificing a Merfolk; Aether Vial turns creatures into uncounterable abilities. Plan: counter Vial on T1-2 (Spell
  Pierce / Counterspell), counter lords, race in the air with Aberration / Gearhulk, Cryptic bounce + draw on a lord.
  Engine needs: the islandwalk evasion in our block search (blocks are illegal, not just bad); Hexcatcher's tax as
  their answer to our counter (exists: battlefield tax counters).
- **Unpredictable Cyclone (favourable if Cyclone is countered).** Everything hinges on Unpredictable Cyclone
  ({3}{R}{R} enchantment); after it resolves, cycling Street Wraith / Curator casts Emrakul / Ulamog for free (Emrakul
  "can't be countered"; the cycling is an activated ability Sublime can counter). Remand fights back (4 copies). Plan:
  a fast Delver clock, hold two counters when they reach 5 mana (one for Remand), Memory Lapse on Cyclone is fine (they
  redraw it instead of a new card). Engine needs: counter wars deeper than one level (WP-C5 status in W3), Sublime
  countering a cycling activation (exists only at the Cyclone cycling site).
- **Midrange Burn (unfavourable to even).** Our life is the resource. Islands over Mystic Sanctuary (Price of Progress
  deals 2 per nonbasic: USER "against burn we should be using basics whenever possible. (as long as it doesn't mess up
  our mana)"). Baral blocks Swiftspear; Delver trades with nothing and dies to Bolt / Searing Blaze, but a flipped
  Aberration races. Counter Chandra, Fireblast / Skewer when lethal, burn when they are tapped low (Spell Pierce);
  Dismiss on a 1-mana Bolt is a poor trade except to stop lethal. Engine needs: the basics-vs-punisher provider rule
  (MTG_DUEL_BASICS_VS_PUNISHER, landed in int10 for some decks -- check it covers Mystic Sanctuary for this provider),
  burn-reach in our block search, life-total win% scoring.

## Stage 5: validation (DEFERRED to the parent's combined branch, USER 2026-12-28)

USER direction: "Ideally if we do some CPU work it would be on a combined branch. (at the end)". The queued build
`burst_delver1` was cancelled by the parent; no duel games were run. Nothing on `wip/ctl-delver` has been compiled.
- **Read-review instead of a build** (Opus reviewer, 2026-12-28): every API the diff calls was checked against its
  declaration; one compile error fixed (`test_delver_of_secrets.cpp`: `Card::ManaValue()` does not exist ->
  `card.m_mana_cost.ManaValue()`); test expectations traced by hand through the exchange flow. Confidence high for the
  engine files and `test_spell_pierce.cpp` / `test_delver_of_secrets.cpp`, medium-high for `test_baral.cpp` (its
  expectations depend on the exchange's step-by-step behaviour).
- **Owed on the combined branch:** (1) build + the three new unit files + `test_ctl_routing` / `test_duel_provider`
  (provider count) / `test_duel_wp22`; (2) smoke + regression: play moves are expected ONLY where a reducer walk or a
  back-face card exists -- the Baral clause (5) audit touched shared planner sites (inert unless a deck holds a
  `reduces_spell_types` card) and `RevealedCard` now re-faces Lord of Lineage off the battlefield (Vampires; probably
  inert in goldfish); any other GT move is a defect; (3) duel sanity: the prepared manifest
  `build/scratch/delver/sanity1/manifest.json` (10 games: Delver Counterspell vs EE / Stompy / Merfolk / Cyclone /
  Midrange Burn, both seats, d5 b20, nc K=8) and runner `build/scratch/delver/sanity1.sh <binary>`; (4) the game review:
  brief `build/scratch/delver/REVIEW-BRIEF.md`, tools `build/scratch/delver/tools/` (game.py / why.py pointed at
  sanity1/trace), one Opus reviewer per pairing, output `logs/duel/delver-review/<Pairing>.md`.
- **Read-review findings (rules/design):** DC-7 (the reveal fold is lossy in the duel's hidden-information model);
  `RevealedCard` re-facing also changes Lord of Lineage (rules-correct, outside this deck); Baral's loot is skipped when
  another follow-up is pending (none exists for a counter today) and is not reported for a counter landing on a Chain
  Lightning copy at the chain-copy window (only AfterCast reports object 0 as a spell); the duel forecast / hold model
  does not project the loot (a "may": declining is the legal default there).

## Open USER questions (defaults taken; nothing blocks)

DC-0 cast order; DC-1 main split; DC-2 discard buckets; DC-3 Sanctuary top-set order with Delver; DC-4 Baral loot
order; DC-5 counter targeting hints; DC-6 bucket-based keep; DC-7 reveal fold; DC-8 goldfish loot deferral; DC-9
information (loot decision timing, Aberration MV gap, tax-answer prune for Spell Pierce). Full text with defaults in
`docs/design/control-decks-user-questions.md`, section "Delver Counterspell".
