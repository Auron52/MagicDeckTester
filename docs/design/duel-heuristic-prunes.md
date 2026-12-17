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

* **Q1. Target threat tiers per deck:** who drafts them? *Default:* the agent drafts each deck's tier list from its
  card data and list, and the USER reviews, as for cast orders.
* **Q2. Order or prune:** where should the threat ranking prune rather than order? *Default:* order only, with prunes
  proposed per deck with an A/B.
* **Q3. Close-call margin:** how close must a searched decision be before a provider heuristic may decide it?
  *Default:* exact ties only, until the flip review shows the sizes involved.

## Next step

Review the set5 flip replays, find each pair's first divergent decision, and classify it as a target choice, a timing
choice (hold or cast), a block, or a mulligan or bottom. That says which heuristic family would buy the most
consistency, and gives concrete states to test a threat ranking against.
