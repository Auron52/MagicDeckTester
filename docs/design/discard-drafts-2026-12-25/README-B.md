# Discard-bucket drafts, batch B (2026-12-25): eight control decks

These are agent drafts for USER review. Discard buckets are USER-owned (the bucket doctrine, USER 2026-08-21; the
2026-11-26 Enchanted Evening rulings: *"the bucketing approach is what we should be using ... dividing cards into
buckets by function"*, and *"Tutors should fill in spaces ... that are empty rather than having their own
buckets"*). Nothing is adopted or built. Each file gives:
* keep buckets with quotas netted against the battlefield;
* a full shed order per world, one step per position;
* the reasoning, deck exceptions and the engine sites it applies to;
* open questions, each with a default.

Card text comes from `cards.json` where the card exists, and otherwise from `logs/control-decks/scryfall-oracle.json`
plus the per-card research drafts. Most of these cards are not implemented yet, so positions that depend on an
unbuilt package are provisional.

## What each deck sheds today, and the draft in one line

| deck | today | the draft |
|---|---|---|
| [Artifact Destruction](Artifact%20Destruction.md) | generic max-MV: **Karn first** | Goldfish: the dead removal first. Ancient Grudge leads in both worlds (flashback {G} survives the discard). Duel: removal quota 3 while `RemovalLive`, Muddle gated on `CounterLive`, a Karn-wished card never shed |
| [Red Land Destruction](Red%20Land%20Destruction.md) | generic: **Deus, then Chandra and Jaya first**, never a surplus Mountain | Goldfish: Pyroclasm, Ruination, Stone Rain, Pillage first (only Shrine fuel). Duel: 3 LD while the opponent has 4 or fewer lands (`LdWindow`), then 1. Ruination keyed to their nonbasics, Pyroclasm to `SweeperLive` |
| [Arcane](Arcane.md) | generic: Ire first, **Evermind held forever** (no mana cost, MV 0) | Two Glacial Rays kept last (a spliced card stays in hand). **ASCENSION FEED**: discard a duplicate whose name is not yet in the graveyard. **IRE FEED** tie-break. Goldfish sheds Rend Flesh and Wear Away first; in the duel they are removal |
| [Grandeur](Grandeur.md) | generic: Soul first (right only by luck), never a surplus land | **The Soul discard is a free Entomb** while a reanimation spell is available. Unburial Rites sheds while white is up (flashback {3}{W} beats {4}{B}). Goldfish legend duplicates are dead. Duel: every Oriss copy is a lock turn, so Oriss is kept last |
| [Wizards](Wizards.md) | generic: Archmage, Azami and Step Through first | Azami (or a wizardcycler standing in) last. With Azami ours every castable Wizard outranks a surplus land. Duel Patron Wizard kept second-last. **No cleanup at all once Triskaidekaphile is ours** |
| [Pinger](Pinger.md) | routed to `CreatureBurnProvider`, generic: **Niv first, then Master** | Niv + Curiosity (the loop) kept last. Goldfish sheds both Equipment first (deathtouch has no reader). Duel keeps one deathtouch Equipment, and the pinger order flips (Sharpshooter best, Fireslinger worst) |
| [Humility](Humility.md) | routed to `EnchantedEveningProvider` (no discard hook), generic | Two lock routes: Humility + Death's Hold (creature decks) or Living Plane + Death's Hold (their lands die), and the partners conflict. Goldfish: the Plane is the clock, so **no land is surplus** under it |
| [Reduce Cost Sorceries](Reduce%20Cost%20Sorceries.md) | **misrouted to `AntiLifegainProvider`, whose USER buckets are live here** | Approach last. **IMPRINT RESERVE**: one expendable sorcery per uncast Anvil. Increasing Ambition sheds once its flashback is in reach. No mana cap while Debt is held. Duel interaction gated per card |

## The shared implementation shape (every deck)

* A per-deck `CleanupDiscardCandidates` returns the FULL shed order, routed through
  `CleanupDiscardRankingWithOrder`, so staged-card and required-piece protection stay engine-enforced.
  `CleanupDiscardShedStable() = false`, because every draft's quotas move as cards leave.
* It ships behind `MTG_<DECK>_BUCKET_DISCARD`, DEFAULT OFF until the USER approves, then gets a held-out paired A/B.
  These decks are mostly duel-validated (plan Q1/Q2), so the A/B is a duel census A/B on the small set, both seats.
* **Goldfish and duel differ through virtual predicates on the goldfish provider**, which answer `false` in goldfish
  and are overridden by the `<Deck>Duel` class from the board and the `OpponentProfile`. This is the
  `GiantsProvider::SweeperLive` / `GiantsDuel` precedent (WP16, USER duel ruling 5). One order then serves both
  worlds, with no duplicated ladder. Predicates used: `RemovalLive`, `CounterLive`, `LdWindow`, `SweeperLive`,
  `OppNonbasics`, `CreatureRemovalLive`, `DisenchantLive`, `GrandeurLive`, `HarbingerLive`, `BounceLive`,
  `OppCounters`, `CreaturesLive`, `LifelinkLive`, `RemovalThreat`, `CreatureRoute`, `DisruptionLive`, `SweepLive`,
  `TimelyLive`.
* Within a bucket the order is either stated as a full list, one card per position, or left to a stated rule (the
  land rule: a land supplying no missing colour first, then `ManaSourceRank`). No step holds a tie. Where a USER
  would rather have the search choose inside a bucket, the executor's cleanup trials exactly the returned indices, so
  returning the bucket as the candidate set is the sanctioned form (one width per deck, never a global width).

## The engine discard sites, and which the drafts touch

| site | hook | touched by |
|---|---|---|
| Cleanup shed, executor | `AIEngine::ChooseDiscard` trials the returned indices | all eight |
| Cleanup shed, rollout | `CleanupDiscardShedSet` (index 0 / `CleanupDiscardShedOrder`) | all eight |
| Non-cleanup chosen discard (loots, effect discards, unpinned costs, an opponent's "each other player discards" on us) | `ChooseNonCleanupDiscardIndex` = the FRONT of `CleanupDiscardCandidates` | all eight, but only in a duel whose opponent forces a discard. **No small-set deck does** |
| Activation discard-cost axis | `ActivationDiscardCandidates` (searched; the ranking orders it) | Grandeur only, and its cost names the card, so there is no victim choice |
| Self-discard costs (cycling, wizardcycling, transmute, channel) | not a victim choice | AD, Arcane, Grandeur, Wizards, Humility, RCS |
| Hand-to-exile choices that may read the ranking for ORDER only | the Semblance Anvil imprint menu | RCS (optional) |
| Opponent-chosen or random discard (Thoughtseize, Hymn, Mind Twist; Intuition/Gifts piles) | not our ranking | |

## Engine notes found while drafting (findings, not questions)

* **E1. The shared ranking reads the ACTIVE player's hand, while the non-cleanup site passes a `controller`.**
  `CleanupDiscardRankingWithOrder` (`SpellEffects.h` ~749) and `AntiLifegainProvider::CleanupDiscardCandidates` both
  take `state.players[state.active_player_index].hand`. `ChooseNonCleanupDiscardIndex(state, controller, ...)` then
  applies those indices to `controller`'s hand. Every goldfish caller discards on its own turn, so the two agree
  there. A duel discard forced on the NON-active player (a mirror's Syphon Mind, Swamps' Hymn once a choice
  variant exists) would rank the wrong hand. If the indices are out of range it falls back to index 0. Whether the
  duel's per-side `GameState` (DuelRunner ~2859) sets `active_player_index` to the discarding side at that point is
  unverified. **Fix shape:** give `CleanupDiscardCandidates` the discarding player's index (or set it in the duel's
  owner-op state), and have every bucket implementation read that hand. This must land before any duel deck with
  hand disruption enters the census.
* **E2. Reduce Cost Sorceries is shedding by Anti-Lifegain's buckets today** (the misroute, live and default ON). The
  routing fix comes before any measurement of the deck.
* **E3. Humility and Pinger route to providers with no discard hook** (Enchanted Evening, Creature Burn), so they run
  on the generic rule. That rule discards each deck's finisher first (Splendor and the Curses for Humility; Niv-Mizzet
  and Master of Cruelties for Pinger).
* **E4. The generic max-MV rule misfires on every deck here.** It discards Karn, Deus, Soul, Azami and Niv first,
  holds Evermind forever (mana value 0), and never sheds a land, even when the deck has eight in hand. None of these
  decks would play coherently through a long duel on it.

## Cross-deck questions for the USER (each has a default; nothing waits on them)

1. **One order per deck, split by goldfish-false virtual predicates** that the duel class answers (the Giants WP16
   shape), rather than two separate ladders? Default: **yes**.
2. **The EE tutor-fill doctrine applied to Wizards (wizardcycling), Humility and RCS** (tutors stand in for an empty
   slot and have no bucket of their own)? Default: **yes**. It is the USER's own Enchanted Evening ruling.
3. **Discard-as-resource rules default ON when built**: Ancient Grudge first, the Soul Entomb, Unburial Rites,
   ASCENSION FEED, Increasing Ambition's flashback reach and the imprint reserve. Each still waits on this review and
   its A/B. Default: **ON with the deck's bucket flag**.
4. **Validation route**: a paired duel census A/B on the small set, both seats, plus goldfish GT only for decks that
   stay goldfish-enabled? Default: **yes**, following plan Q1/Q2.
5. **E1 fix before the first hand-disruption deck enters the duel census?** Default: **yes**.

The per-deck questions are in each file. The duel predicates need the opponent profile to expose a few counts
(creatures, nonbasics, instants and sorceries, artifacts and enchantments) where it does not already.
