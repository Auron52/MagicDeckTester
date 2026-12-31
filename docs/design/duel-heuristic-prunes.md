# Duel heuristics: tie-breaks, close calls, prunes, and owner-declared threats

Status: DEFERRED DESIGN (2026-12-17). Nothing here is built. This records USER direction from the K8-vs-K16
review, mapped onto what already exists, so a later package can start from it.

## USER direction (verbatim, 2026-12-17)

* *"This may be the kind of case where we want the engine to be heuristics-backed for more consistency."*
* *"(heuristic-backed meaning heuristics breaking ties or potentially close calls and in some cases full prunes
  like we have been building for goldfishing)"*
* *"If we write goldfishing heuristic prunes, which I think is probably a good idea for the future, we will likely
  need to put the opponents into buckets at times. As a side note, for permanent targets controlled by the opponent
  we may want to make a prune defined for the opponent's deck. So, for example, The Unpredictable Cyclone would know
  that destroying Unpredictable Cyclone is important. (though perhaps under removing an Eldrazi if you can) So we
  would generalize some heuristics to help opponents play better."*

## Why: the K8-vs-K16 evidence

One-sided paired comparison, Enchanted Evening (A) at K8 or K16 against 21 opponents at K8, 420 matched deals
(`logs/duel/k16-extension/report.txt`). At 419/420 the result was K16 -0.72 points (95% CI -4.49 to +3.06), with
31 deals gained and 34 lost, for 2.09x A CPU. The flips are nearly symmetric, which is what re-rolling close decisions
looks like. The traced flip set (`build/scratch/duel/replays/set5_k16_flips`, viewer set "set5: K8 vs K16 result
flips") is the input for finding which decisions those are. Both arms of each deal can be compared to the first
divergent decision.

## What already exists (read from code, 2026-12-17)

* **Opponent buckets.** `duelprov::OpponentProfile` (`src/ai/duel/OpponentProfile.h`) is derived from the opponent's
  DECKLIST at duel setup (`DeriveOpponentProfile`, `src/ai/duel/DuelProviders.cpp`). It holds `has_sweepers`,
  `exile_removal`, `small_creatures`, `relies_on_art_ench` and `pressures_life`, with evidence counts and the printed
  decklist. It lives in the side's duel provider instance, so every search copy sees it.
* **Owner-declared key pieces.** `DecisionProvider::IsLockOrComboPiece` is overridden by 7 duel providers
  (AntiLifegain, BreachingDragonstorm, CreatureGiving, Cyclone, Dragons, EnchantedEvening, PreventDamage). Cyclone
  names exactly `Unpredictable Cyclone`. Today it only feeds the OPPONENT's `relies_on_art_ench` bit (a count). It does
  not order or prune targets.
* **Opposing target order.** `DuelBase::SearchesOpposingEtbTargets()` is true: which opposing permanent a targeted
  removal takes is a searched cast axis, tried in `OpponentTargetOrder` order (`TurnSolver.cpp` opposing-ETB-target
  post-pass). `DuelBase::OpponentTargetOrder` is a generic `OrderByRemovalValue`. The unpinned pick (put paths, beyond
  the horizon) takes the front of that same order.
* **Owner-side valuation.** `DefenderPermanentValue` lets the DEFENDER's leaf value its own permanents (EE values lock
  pieces under Opalescence). Only EE overrides it.

## Proposed shape (not built)

1. **Owner-declared threat ranking.** Generalise `IsLockOrComboPiece` into a ranked declaration by the deck that OWNS
   the permanents, for example `ThreatRank(def, state)` in tiers. For Cyclone: Eldrazi first (the payoff on the
   battlefield), then `Unpredictable Cyclone` (the engine), then the rest by the generic value. At duel setup, each
   side's provider gets a handle to the opponent's ranking, read the same way `DeriveOpponentProfile` reads the
   opponent's duel provider. The ranking describes the owner's deck, so one declaration helps every deck that faces it.
2. **Use it as ORDER first.** `DuelBase::OpponentTargetOrder` sorts by the opponent's threat tier, then by the generic
   removal value. The search still branches over every legal target, and a binding budget tries the key threat first.
   The unpinned resolution pick takes the front. This is the sanctioned shape (a provider ORDERS options).
   **Duplicates count for removal too (USER, verbatim: *"(duplicates are relevant for both discard and removal)"*).**
   The order uses the MARGINAL value of removing that permanent, as in 3b. Destroying one of two Unpredictable Cyclones
   on the battlefield leaves the engine running, and a key piece with another copy in hand or likely draws is worth
   less to remove than the last accessible copy.
   **But the discount depends on OUR coverage, not only their copies (USER, verbatim: *"But the tricky part with
   duplicates is that if we have the ability to deal with both Unpredictable Cyclone it is still really good. It
   depends on our ability to address the threats. If we can deal with only one against cyclone it isn't very good. In
   other words removing one of two from board or one of two from hand, but having no follow-up isn't great. Sometimes
   removing the one on board when we know they have one in hand is good enough to slow them down, though."*).** So
   the value of hitting a key piece is a function of (their accessible copies, our answers that can reach them):
   * **Our answers cover their copies** (for example two answers in hand or on board for two Cyclones): full value. Each
     removal is part of a plan that ends the engine.
   * **We are short** (one answer, two copies, nothing to follow): low value as a lock-break. The engine comes back.
   * **Tempo exception:** removing the one on the battlefield when they hold the other can still be worth it. It costs
     them a turn and mana to redeploy, and that delay may be enough in a race.
   Consequences for the design: a STATIC per-copy discount is wrong. Coverage (our answers vs their copies) can be
   counted cheaply from the state and the decklist, and is a fair ORDER key. Whether the tempo-only play is worth
   it depends on the race, which only the search can see. So this feature should ORDER targets and timing (spend the
   answer now or hold it for the second copy) and leave the decision to the search. A prune on it would need a ruling
   and an A/B, because the tempo case makes the "short" situation sometimes right. "Our answers" means cards that can
   actually reach that permanent type at the speed needed (Force of Vigor, Oblivion Ring, Parallax Wave counters,
   Reverent Silence, and so on), including likely draws and tutors, discounted for how soon they come.
   **And sometimes the threat must be answered now regardless (USER, verbatim: *"And other times the target is so
   important that we need to risk not drawing another answer to the second copy. It kind of depends on what other
   things we can deal with and how valuable they are."*).** So this is an ALLOCATION problem, not a per-target score.
   Our answers are a shared pool. Each answer can reach some of their threats. Each threat has an importance
   (the owner-declared tier) and an urgency (how soon it kills us or locks us out if left alone). Spending an answer
   on a threat is right when that threat outranks what the answer would otherwise be saved for. That can be true
   with no coverage of the second copy, when the first copy left alone loses the game sooner than the risk of not
   drawing another answer. So the useful heuristic signal is the threat ranking plus a rough urgency, used to order
   "answer X now" against "hold for Y". The trade-off itself (urgency against the odds of drawing another answer
   against what else the answer could hit) is what the search evaluates. This is one more reason the feature stays
   an ORDER with the decision searched, and any prune on it is a per-deck ruling.
   **The duplicate discount applies only to threats whose copies are REDUNDANT (USER, verbatim: *"Naturally other
   things we can answer are good targets no matter how many are out or in hand. Lords would be a good example."*).**
   So the owner's declaration marks each key card with how its copies combine:
   * **Redundant (one copy does the job):** an engine or lock piece whose second copy adds little (Unpredictable
     Cyclone), and every legend. Coverage and the allocation above apply.
   * **Additive (each copy adds its own value):** lords and anthems (each Merfolk lord pumps the team again), and most
     threats whose effect stacks. Removing any copy removes real value, however many more are out or in hand. No
     duplicate discount applies; the ranking is by importance and urgency alone.
   Tag examples: Merfolk lords and Spirits anthems ADDITIVE; Unpredictable Cyclone REDUNDANT. A card the owner does not
   tag gets the generic removal value, with no discount.
   **Some values are CONDITIONAL on the remover's board and the phase (USER, verbatim: *"There are a few cases where
   the value is conditional. Striking Sliver for example is really good if you (the opponent of slivers) have a big
   board or are on the attack because they can block easily. Galerider Sliver is a real problem if you have a board,
   but not enough flying or reach. Occasionally those could be the best targets especially when in the attack phase
   because you can suddenly mess up combat for your opponent."*).** So a tier is not always a constant. The owner
   may declare a key card with a CONDITION evaluated against the state, from the remover's side:
   * **Striking Sliver** (Slivers gain first strike): matters most when the Slivers are BLOCKING, because first-strike
     multi-blocks kill larger attackers before they deal damage. So it is high when the remover has a big board and
     is the one attacking. When the Slivers attack it helps only against blockers with low toughness. Against big
     blockers it does not matter (USER, verbatim: *"Striking Sliver is more important when the slivers are blocking
     because of multi-blocks allowing you to kill larger creatures. It helps somewhat when attacking, but that mostly
     depends on the toughness of the opponent's creatures. If they are big, it doesn't matter."*).
   * **Galerider Sliver** (Slivers gain flying): high when the remover has a board but not enough flying or reach
     to block a flying Sliver team; low when it has enough fliers or reach, or no board to race with.
   * **Phase matters.** Removing a keyword lord DURING combat (after attackers or blockers are declared) can flip
     the whole combat. First strike or flying vanishes from every Sliver at once, so blocks the opponent made, or
     attacks it committed to, become bad. That is a TIMING choice (hold the instant-speed answer for combat rather
     than cast it in main phase), which the duel response windows already search. The condition should raise these
     targets in the order inside those combat windows, not only in main-phase removal.
   **Usually the lords still come first (USER, verbatim: *"(usually lords are a better target, but this comes up
   occasionally)"*).** The default tier of a conditional keyword lord is BELOW the additive power lords. Its condition
   lifts it above them only when the condition holds strongly, most often inside a combat window. It is an occasional
   exception, not a standing reorder.
   Conditions are cheap state reads (board size, our fliers or reach against their evasive power, whose combat it
   is). They feed the ORDER only. The search still evaluates the combat itself, which is where the real value shows.
3. **Full prunes only where ruled.** Dropping lower-tier targets outright is lossy. The no-greedy rule allows a provider
   to RESTRICT options as a tested prune, so each one is a per-deck USER ruling with its own A/B. These are the
   goldfish-style prunes the USER refers to.
3b. **The same ranking serves discard and similar choices, counting duplicates (USER, verbatim: *"And naturally the
   key-card stuff is also helpful for discard and such, but must take duplicates into account."*).** Uses: choosing
   from an opponent's revealed hand (Duress-style), graveyard or library hate that names a card (Surgical Extraction;
   Mill's ranking already reads the real opponent's decklist), and our own discard and bottoming, where the owner
   ranks its own pieces. Value is MARGINAL, not per name. A key piece is worth less when the owner already has
   another copy where it counts: on the battlefield (a second Cyclone adds little, and a legend adds nothing),
   in hand, or as likely draws (copies left in library from the printed list, minus those seen). Removing the last
   accessible copy is worth most. The same applies to our own discard: keep one copy of a key piece before a
   duplicate. So the declaration should rank by name and tier. The consumer computes accessible copies from
   the state plus the opponent's printed list in `OpponentProfile::decklist`. Our own discard ranks remain
   USER-owned discard buckets: the ranking may inform a proposal, never replace a bucket silently.
4. **Buckets.** Where a heuristic needs the opponent's archetype, read `OpponentProfile` bits. Add a bit, or a
   provider-declared archetype tag, when a ruling needs one the decklist cannot derive.
5. **Close calls.** "Heuristics breaking ties or potentially close calls" needs a defined margin. An exact or
   noise-level tie broken by a provider order is ordering. A margin wider than the sampling noise overrides the search,
   which `no-greedy-in-search-window.md` restricts. The margin is a design decision for the USER, informed by how close
   the flip-set decisions actually were.

## Open questions for the USER (defaults in force until answered)

* **Q1. Target threat tiers per deck:** who drafts them? **USER answer 2026-12-19 (verbatim):** *"You drafting some
  makes sense to me. Note that we should consider existing goldfish heuristics and how they apply. Some of them are
  fine rules to work with. Others just need adjustments and still others are inapplicable."* So the agent drafts, and
  each draft starts from an audit of the deck's existing goldfish heuristics (provider orders and prunes): keep the
  ones that apply to a duel as-is, adjust the ones that need it, and drop the inapplicable ones, saying which is which.
* **Q2. Order or prune:** where should the threat ranking prune rather than order? **USER answer 2026-12-19
  (verbatim):** *"I think we'll order and prune options depending."* So both, chosen per case: a ranking orders by
  default, and where a case warrants it, it also prunes (each prune still a per-deck proposal with its A/B, per item 3).
  Q1 and Q3 were unclear to the USER as worded (*"I'm not sure what the other questions are actually asking here."*);
  they were re-asked in plainer terms on 2026-12-19 and answered the same day (below).
* **Q3. Close-call margin / may a heuristic overrule the search?** **USER answer 2026-12-19 (verbatim):** *"The
  heuristic should be able to overrule the search (i.e. fully prune options so the search does not consider them)
  however all of these require supporting data and (at some point) user approval. However, if you draft a heuristic
  and it seems to work really well in testing on a sizeable set of games there is likely going to be something to it.
  However, if this is expensive some of them can go through approvals first. (so you draft them or I suggest them and
  only then we go through the testing)"* So: a heuristic MAY fully prune (overrule the search), not just break ties.
  Every one needs supporting data and, eventually, USER approval. Cheap ones: draft, test on a sizeable set of games,
  then bring the result for approval. Expensive ones: get the draft (or the USER's suggestion) approved first, then
  test. The margin question is superseded: a prune is judged by its measured result, not by a closeness threshold.

## Next step

Review the set5 flip replays, find each pair's first divergent decision, and classify it as a target choice, a timing
choice (hold or cast), a block, or a mulligan or bottom. That says which heuristic family would buy the most
consistency, and gives concrete states to test a threat ranking against.

## USER suggestion 2026-12-19 (evening): a land-drop prune

Context: the NC-K land-drop "tie" root cause (`logs/duel/landtie/findings.md`): EE's skipped land drops are strict K=8
picks decided by 1-2 sampled futures whose lines know their own draws. Asked whether that means the samples are
clairvoyant, the USER added (verbatim): *"Does that mean they are working with full clairvoyance? Does that not cause
other issues. As a side note, though, skipping land drops is the kind of thing we can heuristically prune for many
decks as there is little to no benefit except perhaps against discard decks and when we already have a good set of
lands out. Naturally this does not apply to decks like Treasure Hunt except very early in the game."*

So a land-drop prune is a USER-suggested heuristic (Q3 route: draft, test on a sizeable set of games, bring the data).
Shape: a per-deck opt-in provider prune that removes the no-land plans while the deck holds a land and has not made
its drop, with the exceptions the USER named (an opponent with hand disruption; a land count already sufficient for
the deck; never for Treasure Hunt-style decks after the first turns). Conflict to resolve with the USER before
adoption: the hard rule that "do nothing more" is always offered at every root covers the pure idle pass, and two of
the three EE misplays were pure passes.

## USER direction 2026-12-30: a mix of prunes, 8 worlds minimum, opponent-aware land-drop prunes

The USER, verbatim: *"Yeah, I think we'll probably need to use a mix of heuristic prunes to cut performance and likely
an occasional prune that cuts some options, but also reigns in weird behaviour. We don't want to rely on that too much,
hence the 8 world minimum, but we may need to use it for some cases. Note that we'll need to be smarter with our prunes
based on what the opponent has in hand and in deck. For example, we might make a heuristic for a deck where we prune not
playing a land drop in a turn until you have 6 mana, I imagine land drop prunes will be common for a number of decks. We
have to have logic to handle opponents that have effects out that benefit from us playing lands, like burgeoning out,
against discard (like 8 Rack) where playing a land potentially opens other cards to being discarded or puts us in rack
range, against Land Tax, against archive trap if we are cracking a fetch land, even against counterspell you may
occasionally want to hold back a land so they play more warily. However, even these effects likely don't stop us from
playing a land until the value is starting to taper off."*

What this settles:
* **K = 8 is the floor.** Cost comes from folds, re-prices and heuristic prunes, never from fewer worlds.
* **Lossy prunes are a tool, used sparingly:** both for cost and to rein in odd behaviour (the land-tie derailments).
  Each still needs data plus the USER's agreement (CLAUDE.md, 2026-12-22 prune rule).
* **Prunes read the opponent:** its printed list (OpponentProfile), its visible board and what we know of its hand.

Proposed generalisation of the EE land-drop prune (not built):
* **A shared duel land-drop prune** in the duel provider layer. Each deck opts in and sets its own taper threshold
  `T(deck)`: the mana count where an extra land stops paying. EE uses 6. Treasure Hunt-style decks never opt in past
  their first turns.
* **Below the threshold, the prune holds whatever the opponent has.** USER: "even these effects likely don't stop us from
  playing a land until the value is starting to taper off". **Change owed to EE:** its exception (2) currently lifts
  the prune from turn 1 against any deck with hand disruption. Under this ruling, it should apply only near the
  threshold.
* **Opponent land-punishers lower the threshold** to `T_punish(deck, opp) < T(deck)`, so the search gets the hold
  choice earlier. They do not open it from turn 1. The punisher flags are new OpponentProfile fields, each keyed on
  either the printed list or the visible board as noted:
  * benefits from our land drops on board (Burgeoning; Landfall-for-opponent effects): visible.
  * hand-size punishers (The Rack, Shrieking Affliction; 8 Rack): printed list. Holding a land keeps us out of Rack range.
  * discard (Hymn, Duress-likes; the existing `hand_disruption`): printed list. Holding a land means more fodder and
    protects the spells.
  * Land Tax: visible (it triggers on us having more lands).
  * Archive Trap: printed list, applied only to fetch cracks (a fetch's search turns it on). This is a fetch-crack
    prune exception, not a land-drop one.
  * counterspell decks: printed list. Holding a land as a bluff is the weakest case, so it only lowers `T` slightly or
    not at all; the default is no adjustment.
* **"Do nothing more" stays at every root** (hard rule). The prune drops no-land cast plans only, the P1 shape. P2
  (dropping the pure idle pass) stays OFF.
* **Validation:** a held-out duel A/B on the decks that opt in, a DPE / large-budget check that the removed lines are not
  the best ones, and the USER's agreement for each deck's `T` and each punisher adjustment.
* **Priority:** after the small set lands. The punisher cases mostly concern the new control decks (8 Rack, Discard
  Land Destruction, Delver Counterspell). In the small set, the only near-cases are Midrange Burn's Price of Progress,
  which punishes our nonbasic land count (a WHICH-land question, already covered by the basics-first fetch ruling and
  the search) and Cyclone's Remand (the weak counterspell-bluff case).

### USER refinement 2026-12-30: shared prune CATEGORIES, enabled per deck

The USER, verbatim: *"This means we may want to have prune categories that we define and enable for certain decks, where
the prunes are defined in a complex, but generic manner to avoid making a mistake against our particular opponent. It
would be better to put this in shared code we can reuse rather than doing it per-deck because it defines what the
opponent might use."*

This follows the same principle as the owner-declared threat ranking: describe a thing once, in shared code, and every
matchup benefits. Proposed shape (not built):
* **A shared prune-category library** (duel provider layer, e.g. `src/ai/duel/PruneCategories.{h,cpp}`). Each category
  is one generic definition with two parts:
  * a **premise**: when the prune would apply, e.g. "active, no land drop yet, holds a land, mana below the deck's
    taper point";
  * a full set of **opponent exceptions**, which lift or relax the prune. The exceptions live in the shared definition,
    never in a deck's code, so no deck can forget one.
  First categories:
  * land drop;
  * fetch-crack timing (Archive Trap, the Stifle family);
  * the existing attack-hold and self-target prunes, migrated in.
* **An opponent capability model, derived from card data, not card names.** At duel setup, each card in the opponent's
  printed list, visible board and known hand is classified on generic axes:
  * benefits from our land drops (Burgeoning);
  * punishes our hand size (The Rack);
  * makes us discard;
  * rewards their land deficit (Land Tax);
  * free or cheap if we search our library (Archive Trap);
  * counters spells;
  * punishes nonbasics (Price of Progress).

  The classification reads the card model (triggers, conditions, effects in cards.json), so a newly implemented card is
  covered automatically. OpponentProfile's existing flags (`hand_disruption`, `interaction_cards`) are the start of this.
* **Fail safe on the unknown.** If an opponent card on an axis a category depends on cannot be classified, that category
  is switched off for the matchup and the log says why. A mistake against an unusual opponent then costs CPU, never a
  wrong prune.
* **Decks opt in with data, not code:** a per-deck block listing the categories it enables and their parameters, e.g.
  `land_drop: {taper: 6}`. The parameters are USER-owned, like cast orders. EE's current land-drop prune becomes the
  first instance, with its discard exception moved to the threshold rule above.
* **Testing:** each category gets a heurarm slot, so one pooled batch can A/B it per job. Each exception gets a unit
  fixture: an opponent board or list that must lift the prune, and one that must not. Adopting a category for a deck
  follows the 12-22 prune rule (data plus the USER's agreement).
* **Order of work:** after the small set lands. First build the capability model and migrate the EE land-drop prune,
  then the control decks' categories.

**USER follow-up, verbatim:** *"Unless we want to also have some of the logic connected to our opponent themselves."*
So the design has two layers, mirroring the owner-declared threat ranking:
* **Card-data layer (baseline):** the generic classification above, so every opponent is covered, including a deck nobody
  has described.
* **Owner layer:** a deck may declare, once, what it punishes and how strongly. 8 Rack, for example, would declare "hand
  size is my win condition" and the hand size that matters, which raw card data shows only partly. These declarations
  live with the opponent deck's duel provider, and every deck that faces it reads them, just as threat tiers are read
  through `DeriveOpponentProfile`.
* **Combining the two:** the default is a union, so an owner declaration can only ADD exceptions or make one stronger.
  Removing an exception that card data found ("this land trigger is irrelevant for my deck") is allowed, but only with a
  stated reason and a unit fixture, because that direction can produce a wrong prune.
* The prune categories themselves stay in shared code; the owner layer only feeds the opponent-capability input.

**USER follow-up 2, verbatim:** *"But, in this case, doing it based on certain cards may be even better."*
So the main opponent input is **per CARD**, not per deck:
* **Card tags (primary):** each punisher card carries an explicit tag in its cards.json `parameters`, for example
  Burgeoning `punishes: opp_land_drop`, The Rack `punishes: opp_small_hand`, Land Tax `punishes: opp_more_lands`, Archive
  Trap `punishes: opp_library_search`, Price of Progress `punishes: opp_nonbasics`. Every deck that runs the card
  inherits the tag, and so does every prune category that faces it.
  * Tags are set when a card is implemented or reviewed, under the same mtg-rules review as the rest of its data.
  * A tag may carry a strength or condition, e.g. The Rack's hand-size threshold.
* **Fail-safe audit:** a checker flags any card whose model (triggers on an opponent's land, conditions on hand size,
  library-search conditions, and so on) looks like a punisher but has no tag. Until it is tagged, a category that
  depends on that axis switches off for the matchup.
* **Deck declarations become rare:** only for what no single card shows, e.g. a deck whose overall plan is discard, or a
  combined count across several cards. They combine with the card tags as a union.

**USER on how far a punisher lowers the threshold, verbatim:** *"It's a tricky decision how much it reduces our threshold
because it does depend a bit on the future. We need to be a bit cautious with the minimum because sometimes these effects
are really punishing. That said, if not playing the land stops us from advancing our gameplan at all and the opponent can
advance theirs we probably are misplaying."*

This replaces the fixed "lower T by 1 per punisher" default. The punisher case becomes a **stall test**, not a number:
* **A punisher only OPENS the hold option.** The prune is lifted, so the search can consider not playing the land; it
  never forces a hold. Whether holding pays depends on the future, which is what the search and its sampled worlds
  weigh. The opening floor is set low (cautious), because a punisher can be very costly.
* **Stall test: the prune stays, and the land is played, when holding it would stall us.** That is, all of these hold:
  * without the land drop we have no meaningful play this turn;
  * without it we also have none next turn, counted from our known hand and current mana (likely draws are not counted);
  * the opponent can still advance: it has a clock on board, or mana and cards to develop.
  Generic definition of a "meaningful play": casting or activating any nonland card of ours that the deck's
  cast order does not rank as filler. It reads only our hand, our mana and the public board, so the test can sit in the
  shared category.
* **Example, Burgeoning:** with a castable two-drop in hand at two lands, holding the third land is open to the search.
  With nothing castable unless the land goes down, and an opponent attacking, the land goes down and the hold line is
  pruned.
* Each punisher tag may tighten the test, e.g. The Rack counts how far below its threshold a land drop would put our
  hand. Those per-tag details are part of the card tag and come with fixtures.

**USER on severity, verbatim:** *"Things like not cracking a fetch because the opponent is likely (or even worse we know
they are holding) muliple Archive Trap is a real decision. It partially depends on the effect we are facing as well.
Burgeoning is only so punishing because they can play the lands manually. The Archive Trap example is more of a "this
can cost you the game" type of effect."*

So each punisher tag carries a **severity**, and the shared category reads it:
* **Tempo / value** (Burgeoning: it only speeds up lands they could play by hand; Land Tax): the stall test above
  applies in full. If holding the land would stall us while the opponent advances, the land goes down and the hold line
  is pruned.
* **Game-losing** (Archive Trap against a fetch crack: 13 cards milled per copy, so several copies can deck us): the hold / don't-crack option is **never pruned**, whatever the stall test says. The search always
  weighs it, because a stalled turn can still beat losing the game.
* **The likelihood input** is graded by what we know:
  * **Known:** copies we have seen in their hand (a reveal, our own discard effect, a card returned to hand).
  * **Likely:** copies still unseen in their deck list, against their hand size.
  * **Unlikely:** all copies accounted for (graveyard, exile).

  The hold option opens whenever the punisher is known or likely. "Unlikely" closes it again for tempo punishers only;
  a game-losing punisher stays open.
* **Fetch specifics:** "don't crack" is already searchable (play the fetch, leave it uncracked, or crack it later). The
  fetch-crack category never prunes the uncracked line against a game-losing search punisher, and the deck's
  basics-first fetch target order is unchanged.
* **Severity is part of the card tag, reviewed with the card,** like the punisher axis. The checker treats an untagged
  severity as game-losing (fail safe: never prune).

**USER on The Rack, verbatim:** *"The Rack is actually not that terrible on its own. The bigger problem is that they can
continue emptying all of your cards so you can't hold anything. If you need to spend the cards to advance your gameplan
most of the time you probably have to. However, if your plan is working then holding them makes sense."*
* **The Rack is a tempo / value punisher, not game-losing** (corrects the line above). The real pressure is the 8 Rack
  deck's discard stream, which empties our hand whatever we do.
* **So hold-vs-spend against a discard + Rack deck follows the plan test:**
  * cards we need to spend to advance our plan get spent, so the prune keeps the land drop / cast;
  * when our plan is already working, the search is free to hold cards (lands included).
  This is the stall test seen from the other side, so the shared category needs no Rack-specific branch.
  * **Generic definition of "the plan is working":** we have a clock on the opponent, or our engine or lock is in play,
    or we are ahead on board. Only the public board is read.
  * The Rack's tag keeps its hand-size threshold, so the search's scoring sees the damage; the prune does not decide it.
* **USER, verbatim:** *"Compared to Archive Trap this is a very slow grindy kill. It doesn't trump dropping our key cards
  on the field."* So, against The Rack:
  * Casting a key card is never prunable in favour of holding it. Key means the deck's cast order ranks it above
    filler, or it is an owner-declared threat / engine piece.
  * The hold option applies only to lands and filler, and only while our plan is working.
  * The Rack gets the lowest severity: below Burgeoning-style tempo punishers, and far below Archive Trap.

**USER on Price of Progress, Archive Trap and EE's breakpoint, verbatim:** *"Price of Progress is probably closer and
should be a consideration against the decks that have it, but even then you cannot afford to stall out. If you are going
to be sitting on your hands otherwise taking the risk of them having Price of Progress is preferable and it is less
avoidable than Archive Trap since decks often have a lot of nonbasics. However, if you have fetch lands you can try to get
basics as much as possible. Even with the Archive Trap case you rarely have the luxury to hold the fetch lands and would
just look to prioritize playing other lands first before you hit important mana breakpoints. I would actually say 5 mana
is the key breakpoint for Enchanted Evening, but if your opponent won't be punishing you there is little reason not to go
a bit higher."*

What this changes, superseding the lines above where they conflict:
* **The stall test applies at EVERY severity, Archive Trap included.** Holding a land or fetch when we would otherwise sit
  on our hands is pruned. Severity changes the ORDER and the floor, never the stall rule.
* **The main response to a punisher is land ORDER, not holding.** The search still branches over every land; this only
  orders them.
  * **Archive Trap (search punisher):** play non-fetch lands first; crack fetches when a key mana breakpoint needs them.
    Uncracked-fetch lines stay searchable while they do not stall us.
  * **Price of Progress (nonbasic punisher):** fetch basics first (the existing basics-first fetch ruling) and prefer
    basics among land drops. Never stall to avoid a nonbasic. Severity: between Burgeoning and Archive Trap.
* **Each deck declares a key mana breakpoint B and a taper T >= B.** Proposed for EE: B = 5, T = 6.
  * Against a non-punishing opponent, the land-drop prune holds up to T: always play the land.
  * Against a punisher, the hold option opens at B, not from turn 1. Below B the land always goes down.
* **Owed EE change (after the small set lands):** EE's exception (2), which turns the prune off from turn 1 against any
  deck with discard, becomes "the hold option opens at 5". No small-set opponent has discard, so no small-set game
  changes.
* **USER on life as a reason to hold a land, verbatim:** *"Another reason not to play lands of course is life, but usually
  you can just let shocklands or equivalent enter tapped. Only the 1 fetch land damage is unavoidable if you want the
  mana."*
  * Life is not a reason to skip a land drop: a shock land can enter tapped.
  * **Correction (USER, verbatim):** *"It shouldn't be making that decision directly. It should be choosing a plan and
    letting it enter tapped if the plan doesn't require this mana."* That is already the duel land-timing model (USER
    2026-12-05, `DuelLandTimingFold` in TurnSolver.cpp). The search chooses the plan, and a shock enters untapped (2
    life paid) only when its tapped twin cannot make the same actions. Pay-or-tapped is never its own branch.
    **Known gap:** mana held up for the opponent's turn is not counted as "needed". A Cyclone line that plays Steam Vents
    and passes holding Remand or Brainstorm enters it tapped, so the counter cannot be cast. Fix owed: keep the untapped
    entry when the hand holds an instant-speed card that only the untapped land makes castable before our next untap.
  * The only unavoidable cost is the fetch's 1 life, which the search's scoring sees.
  * So life only affects land ORDER, not the prune: against a burn clock, lands that cost no life come before fetches,
    alongside the basics-first fetch target ruling.

### USER ruling 2026-12-30: counterspell opponents and holding a land
USER, verbatim: *"For counterspells I think it should when you have the option to play more than you need and would
empty your hand. Otherwise it is mostly better to have the extra land so you can try to slip something through in one
turn."*
* A counterspell in the opponent's deck (per-card punisher tag, axis "counter") opens the hold-land option ONLY when
  both hold: (1) we have more lands available than our plan needs (the land adds nothing the plan uses before our next
  turn, i.e. it is past the stall test), and (2) playing it would empty our hand (the land is our last card, so holding
  it keeps a card back, unknown to the opponent).
* Otherwise the land goes down: the extra mana lets us cast two spells in one turn and slip one past the counter.
* Severity: tempo, the lowest. It never holds a land below the deck's breakpoint B where the mana is needed.
* Applies to small-set Cyclone (Remand) as an opponent; implement with the shared prune library after the small set lands.
* USER addendum, verbatim: *"Maybe even 2 cards in extreme cases like 1-drop burn with 5 or 6 mana out already. In that
  case you aren't getting essentially any benefit from dropping them."* So condition (2) generalises to "playing the land
  would leave us with at most N cards in hand", N = 1 normally, N = 2 when the extra mana is essentially worthless: our
  hand and deck are cheap spells (e.g. 1-drop burn) and we already have 5-6 mana out, far above what any turn can spend.
  Implementation shape: N = 2 when lands in play >= (max castable spends per turn from the hand's and deck's mana curve)
  + margin; the deck declares its taper T (as for the land-drop prune) and the extra-card case opens above T.
* USER addendum, verbatim: *"You do want some extra mana just in case of mana leak, so we should generally lean toward
  dropping extra lands vs counterspells."* So the default against counterspells is to PLAY the extra land. The "more than
  we need" test must add the opponent's largest known tax counter (Mana Leak = 3, Force Spike = 1, per-card tag field
  `tax`) on top of what the plan spends: mana is only "extra" once we could cast our spell AND pay the tax. The hold
  option is the narrow exception above that line, and the N = 2 case needs the mana to be well past it.
* USER addendum, verbatim: *"Or to cast two threats as I mentioned. The reason the 1-drop burn case was extreme is because
  the cards in the deck cost 1 or are free. We can't use a lot of mana even to cast multiple spells. In EE on the other
  hand we probably want to keep dropping them and attempt to overload the counters with mutliple dangerous enchantments.
  Even better if we get down an Enchantresses' Presence early because we can keep drawing cards even through counters."*
  * So "what the plan can use" is the mana to cast SEVERAL threats in one turn (to overload counters), plus the tax
    margin; not just the next spell. The hold option exists only for decks whose cards are so cheap (1-drops, free
    spells) that even casting multiple spells cannot use the mana.
  * EE vs counterspells: never hold lands; keep dropping them to cast multiple dangerous enchantments per turn. EE's
    taper T does not open the counter hold at all (its cards are expensive enough to use the mana).
  * USER play note for EE vs counters: an early Enchantress's Presence keeps drawing through counters. This is input
    for EE's cast order against counter decks, which stays USER-owned; surface any order change before adopting it.
* USER play evidence, verbatim: *"I actually had a 2HG game like that exactly where EE and Coin Flip played against
  Atemsis and Esper Curse control. The Enchantress' Presence essentially won the game for the combo-focused team and
  another game was won by overloading the counters from both combo decks to land Enchanted Evening and use mutliple
  destruction cards to run the opponents out of counters."* Two mechanisms to model against counter decks: (1) a draw
  engine (Enchantress's Presence) that refills through counters; (2) sequencing several must-counter spells so the
  key one (Enchanted Evening) resolves once the counters are spent. Candidate review checks for EE vs Cyclone games.
* USER correction/detail on game 2, verbatim: *"In 2 Enchanted Evening actually dropped because the opponent had to stop
  Coin Flip from casting something. Then Calming Verse was countered but a critcal Force of Vigor to destroy Curses was
  able to land when Atemsis ran out of counters."* So the overload ran across both combo decks (a teammate's threat drew
  the counter that let Enchanted Evening resolve), then a chain of removal spells (Calming Verse countered) exhausted the
  counters so Force of Vigor resolved. In 1v1 the same idea is EE sequencing its own must-answer spells; in 2HG, threats
  from both teammates share the opponents' counter supply.
* USER summary, verbatim: *"So it shows all 3 ways to deal with counters. 1. Effects that avoid them like Enchantress'
  Presence's draw. 2. Overloading them in one turn. (in this case because you have a teammate) 3. Playing enough spells
  they need to deal with that they run out."* The three anti-counter strategies the duel play should be able to find
  (and agent reviews should check for): (1) counter-proof value (triggered draw from an engine already resolved);
  (2) one-turn overload (more must-answer spells than the opponent has counters/mana, which needs the extra lands);
  (3) attrition across turns (keep presenting must-answer spells until the counters run out). (2) is why lands are
  dropped rather than held; (3) is why the search must value making the opponent spend a counter.
* USER caveat, verbatim: *"The tricky part is that 3 is usually a tough one to manage. I should note that this was
  actually an older version of the Atemsis list. The current one is notably more difficult to run out of counters,
  especially after it starts the draw engine."* So attrition (3) is the least reliable route: do not tune play to expect
  it, especially once a counter deck's own draw engine is running. (1) and (2) are the primary routes, and a draw-engine
  counter deck raises the value of acting before its engine starts.
* USER, verbatim: *"i.e. You often cannot count on running them out of counters. Usually this happens only when they are
  unlucky or the deck isn't focused on counterspells."*
* USER, verbatim: *"Well Cyclone actually hardly runs any counters so it should try to force them there."* Cyclone's only
  counter is 4 Remand (a tempo counter: the spell returns to hand, Cyclone draws). So against Cyclone, attrition (3) IS
  a sound route: bait Remand with a lesser spell (or cast two spells in a turn) before the key one. The duel search
  samples Cyclone's hidden hand from its deck, so it should find this when it values Remand being spent; agent reviews
  of EE vs Cyclone check that EE does not lead with its most important spell into open Remand mana when a bait exists.
* USER refinement, verbatim: *"Maybe that is the play, but the opponent might forsee that. It isn't worth playing
  something near useless to try to draw a counter unless you can also cast your important spell. Also, we should note
  when the opponent is tapped out and take advantage. (if they don't have Force of Will or equivalent anyway)"*
  * A bait spell is worth casting only in the SAME turn as the important spell (bait + key in one turn, i.e. route 2).
    A near-useless spell cast alone to fish for a counter is a misplay: the opponent can just let it resolve.
  * Our duel opponent model must let the opponent decline to counter a bait (it does: the opponent searches its own
    responses), so the search should not overvalue lone baits.
  * Tapped-out windows: when the opponent cannot pay for its counters (no untapped mana for Remand), that is the turn to
    cast the important spell, unless it may hold a free counter (Force of Will or equivalent: per-card tag `free_counter`).
  * Review checks: EE casting a near-useless spell alone into open Remand mana; EE NOT casting its key spell into a
    tapped-out Cyclone.
  * USER nuance, verbatim: *"I suppose sometimes it is worth casting a bait spell alone if you are 100% not going to
    cast your main spell this turn and you think you can run them out of counters. But usually you want to bait them on
    the turn you try to play your more important spell."* So a lone bait is not a misplay when the key spell cannot be
    cast this turn anyway and attrition is realistic (few counters, e.g. Cyclone's 4 Remand). Reviews flag a lone bait
    only when the key spell was castable that turn, or the opponent is a counter-focused deck. Nothing here becomes a
    prune; it is the search's job, and these are review criteria.

### USER direction 2026-12-31: speed = human pace, deterministic; prune proposals for USER feedback

USER (verbatim): "We can have some budget, but I don't think we should do 20 ms for 1v1. That sounds like we will make it
really stupid since 1v1 play is very complex. The main thing is to avoid it being notably slower than a human. I do think
that realistically we need some good prunes. Feel free to suggest any prunes that seem like a good idea and mention any
areas of play for the 5 decks where the branching factor blows up and I can give some feedback." / "Also, I don't know
about CPU seconds. Is that fully deterministic?" / "It does need to maintain determinism."

Answers recorded: budgets and every speed lever count deterministic work (units; workctr::t_priced = fixed price per work
kind x count); CPU seconds are measurement only. "20 ms" is a unit-budget label (18,000 units per search), the setting
every duel set has used; the real work per decision was 100-400x that (uncharged forecasts, per-search fresh budgets).
Target: wall per AI decision on the human route comparable to a human, using all cores (parallel K worlds), not a
smaller budget.

Proposals sent to the USER for feedback (S = sound fold, default ON allowed; L = lossy, needs A/B + USER):
- EE as forecast subject: one opponent forecast game per distinct set of added noncreature permanents (~100/decision).
  Proposal: branch the opponent's forecast only on additions that touch the opponent's turn (Parallax Wave, Opalescence,
  Enchanted Evening + Calming Verse, O-Ring, Force-relevant); mana auras, Sterling Grove, Exploration, Presence fold into
  one game (L unless proven irrelevant per opponent list).
- EE cast order with Enchantress draws: every draw re-solves the turn per world. Proposal: draw engines first (Presence
  before other enchantments) as an ordering prune (USER owns cast order).
- Parallax Wave counters at every priority window. Proposal: use counters only in the opponent's combat, at the
  opponent's end step, on EE's own Wave attack, or in response to removal of Wave; exile only creatures that matter (L).
- Cyclone vs EE: Remand replays on each castable EE spell in forecasts (26%) and land/removal counterfactuals (66%).
  Proposal: Remand only the highest-threat cast per forecast turn (L, s9slow-cyc D3); functional-twin land fold (S, D2).
- Cyclone Brainstorm put-backs / Ponder orders / Street Wraith cycling at every window. Proposal: put-back buckets;
  cycle Wraith only with Cyclone in play or at the opponent's end step / main when digging (L, USER card knowledge).
- Merfolk combat on wide boards (79% of Merfolk's own CPU tracks block declarations). Proposals: interchangeable-creature
  fold for blocks/attacks (identical P/T, abilities, damage, sickness: e.g. Llanowar = Fyndhorn = Elvish Mystic) (S);
  skip block search when every attacker is unblockable (islandwalk vs Cyclone's Islands / Tide Shaper) (S); Aether Vial
  deploy windows: opponent's end step, opponent's attack (surprise blockers), own main for ETB value, in response to
  removal/counters; tick-up rule by curve (L).
- Stompy tutors (Natural Order, Worldly Tutor: ~9 targets each, each a full line). Proposal: situational shortlist of
  2-3 targets (Hoof when lethal, Hornet Queen vs flyers / defense, Terastodon vs EE auras/Opalescence, Altisaur vs
  small creatures) (L). Terastodon targets: opponent's best noncreature permanents first (L). Hoof-lethal alpha: attack
  with all when lethal is proven (S).
- Midrange Burn: burn targets face vs each creature; proposal: face plus a per-opponent must-kill list (Priest/
  Archdruid, Lord/Master, Curator...) (L). T1 land choice Mountain vs Fiery Islet (a 5.7M-unit T1 decision in set9):
  Mountain first unless Islet's draw is wanted (L, LTP family).
- Cross-deck: instant-speed windows (cantrips, burn, Vial, Wave, Wraith) limited to relevant stops (shared category);
  super-majority shortcut (7/8 worlds agree, dissenter found no win -> skip stage 2) (L); fewer forecast games than worlds
  (USER's structural call).

### USER rulings 2026-12-31 (later): speed target, prunes over budget, tie keys

1. Per-move wait (verbatim): "Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I
   also agree that we don't want it taking longer than a minute to make its plays."
2. Prunes, not budget cuts (verbatim): "I strongly suspect we'll need prunes rather than just budget limitations. I don't
   want to sacrifice too much quality to a budget so we should aim to help the search out with prunes rather than just
   cutting it short. I don't believe we can get a solution that is good enough in both quality and performance without
   these. If we do set a budget it should be relatively permissive to ensure we only sacrifice on quality in cases that
   are really difficult. (and maybe flag those as potential cases to prune) I don't think cutting the forecast games or
   turns is a particularly good idea because it misses too much."
   => Fewer forecast games / shorter forecast horizon are OUT. Every pool or cap logs when it binds (prune candidates).
3. Summed win-turn tie key (verbatim): "This might be okay, but I'm not particularly sure. It almost seems to suggest we
   need more futures for a properly level of accuracy? We may need to play with this or just get to the point where I am
   reviewing games and make a call then on whether the output is accurate enough. The tricky part about win turns is that
   it kind of makes sense for fast decks, but might not as much for the control deck. A line that stops the opponent in
   their tracks may be better there even if it slows you down."
   => No change now; revisit with the K 8/12/16 A/B and USER game review; control decks may need an opponent-slowdown key.
4. Own-life tie (verbatim): "Yes, I would expect so. Any life you can save without costing something else can potentially
   be the life that keeps you alive. On the other hand against a serious control deck it matters much less, though it is
   still better to save the life if nothing else changes for the worse. (but typically something like mana optionality
   would be lost)"
   => MTG_DUEL_LIFE_TIE default ON in the next combined build (exact-tie key after the graded leaf; life-pressure
   opponents). Extension to every opponent as a last exact-tie key behind mana optionality: design item.

### USER prune rulings 2026-12-31 (evening, verbatim; items numbered as in the 14-item list sent that day)

- 7 (Vial windows): "We should also do our own attack phase for surprise pumps if we have a lord or equivalent. But
  overall the choice should be generally fixed except for responding to what the opponent does. So, if the creature
  helps with ETB value we should do it then. If it helps with the attack or blocking we should do it in our or their
  attack phase. If it doesn't help until our next turn then wait until the end of the opponents turn. I would reuse the
  rules we already have for adding counters for the most part. Maybe a few tweaks if needed."
- 8 (Stompy tutors): "Altisaur is just generally good against creatures and should be considered there. It is not useful
  if they don't have significant creature value on their board. Terastodon should also be considered if it stops the
  opponent from going off. So for example, you might even consider it against Cyclone destroying their lands so they
  cannot land Cyclone at all."
- 9 (Terastodon targets): "Yes, that is probably the case. As I mentioned before we need a good ranking here of the
  opponents and our permanents so we should work on that."
- 10 (Burn targets): "That kind of makes sense, though some of your examples are dubious. Hitting a creature like Curator
  rather than face is usually a very bad idea. It's a different story if casting Searing Blaze, though. There we need a
  target and may take advantage of a poor target to get the face damage through."
- 11 (Burn T1 land): "For a turn 1 land I would always play mountain over a land like Fiery Islet unless I need the other
  colour. (we don't in burn)"
- 12 (instant windows): "Maybe on this, but it really depends. One of the cases where you don't want to hold back is when
  you think you can win now. Wraith should be cycled on our turn if we have a decent chance of hitting Emrakul with
  Cyclone so the opponent doesn't get to go again. etc."
- 13 (super-majority shortcut): "Okay, that seems to make sense."
- 14 (completeness rounds): "That could make sense, though I don't know what you mean by a completeness round. This might
  actually make more sense for multiple futures as well. Even if we want to do 16 futures some of the time we could only
  do that when we can't come to a reliable consensus."
  => adaptive futures: K=8 floor, escalate to 12/16 only when the vote has no reliable consensus.
Items 1-6 still open. Lossy prunes still need data (A/B + DPE) before adoption; build default OFF.

### USER prune rulings 2026-12-31 (late, verbatim; items 1-6 of the same list)

- 1 (EE forecast branching only on additions touching the opponent's turn): "I'm not entirely sure how this impacts
  things, so it is difficult to rule fully. The problem is that they might not impact this turn, but would in a future
  turn?" => not ruled; explanation owed (what the addition CF games cover, which additions the opponent's turns can read).
- 2 (EE draw engines first): "I would like to see a full cast order for the deck, but yes we should play the presence
  first if we can. It's kind of messy we end up re-solving so much. We might want to only consider cases that diverge
  because of the draw somehow. I'm not sure if that is worth it, but it feels like we are redoing a lot of the same work."
- 3 (Parallax Wave windows): "That makes sense for most creatures. The only case where you might wnat to remove earlier
  is say if the opponents creature provides some benefit to other creatures via ETB or cost reductions. We should
  probably have all cards classified with information on this to help with prune definitions. Otherwise this seems
  reasonable."
- 4 (Remand only the top threat in forecasts): "That makes sense, Even better if it costs a lot because they can replay
  cheap spells."
- 5 (Brainstorm put-back buckets): "We already should be using our discard bucketing, but modify it to work in 1v1. For
  example, we should value Toxic Deluge if it is good against the opponent or board and build that into our heuristic."
- 6 (never cycle the last Cyclone): "Yes, that sounds like a good prune, though I wonder if it is generically correct if
  we say need an extra cyclone to mitigate removal and already have cyclone out? It shouldn't be cycled for a card if we
  have none, though."

## USER ruling 2026-12-31 (night, verbatim): early land-drop skip
- "I think we probably want two answers for the no-land-drop. Both a way that would fix it with the search and a heuristic
  prune that forces it to play a land early."
- Context: set11 Cyclone-Stompy, Cyclone skipped its T1 land drop in 2/4 games (one-world win suppressed the vote; pass won
  the summed-win-turn tie). Built on wip/s11fix-vote: search fix + a separate early-land prune (default OFF until A/B).
- Follow-up (verbatim): "Essentially, we want the search to be better first and then to prune even the possibility that
  this could happen." -> the search fix must stand alone (verified with the prune OFF); the prune is a guard intended to
  ship once its check passes.
- Idle vs play (verbatim, 12-31 night): "Actually yeah, do nothing should usually lose out. The only cases where that is not the case is if we are holding things up to block the opponent, (i.e. counters) the cards played are genuinely useless or worse or we have consistent direction from futures that this is the right play. Potentially this is another use case for the idea of forecasting more futures when the decision is not obvious. If the 8 futures are telling us something that seems bad we need to either fully prune it when we are sure and, when we are not entirely sure but relatively confident, try additional futures to corroborate or refute what the futures are saying."
  -> built on wip/s11fix-vote: idle-loses rule (search side) + a 'suspicious pick' escalation trigger for adaptive futures (default OFF).
- Hold-in-hand hints (verbatim, 12-31 night): "There are genuine times where you want to keep cards in hand so ideally we'll fit some of those into our hints to the engine, but this design can handle cases that we haven't foreseen."
- Early-land prune design (verbatim, 12-31 night): "That sounds good. Once we have that design in, though, we will probably also want to start pruning not playing early lands, because that is never worth it for these decks. You should at least be able to land some important threats before you consider holding lands. We'll try to build the "enemy cards that interact with your land drops" in order to help with subsequent land drops. The way I envision it there should be three thresholds. Something like a number of lands you should always play up to, a number of lands you would ideally like to play but would search if they have something that can punish you and finally the point at which it is probably unnecessary to play so we can hold more freely. For really complex cases we might put in our own heuristic logic. For example, for land tax we could easily see whether our drop could bring it online based on the lands they have out. For burgeoning we could see whether the land drop actually potentially benefits them. (for example if they didn't use their land drop or add new cards it is very unlikely to) For Archive Trap we can check whether we are actually fetching and whether we have already done so. If we have previously it reduces the risk that they are holding any and especially multiple."
  -> Plan: three per-deck thresholds L_always / L_ideal / L_free in the providers + an opposing-card punisher hook
     ("does my land drop now feed/trigger it?", unknown -> search). Small-set part built on wip/s11fix-vote (default OFF
     until A/B). DEFERRED (control decks): specific punisher heuristics -- Land Tax (can our drop turn it on, given their
     land count), Burgeoning (does the drop plausibly benefit them: unused land drop / new cards), Archive Trap (are we
     actually fetching; have we already fetched this game -> lower risk they hold one, especially several).
