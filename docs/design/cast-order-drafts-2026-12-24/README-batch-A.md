# Cast-order drafts, batch A (2026-12-24): Counterspells, Crucible, Atemsis, Boros Control

These are agent drafts for the USER to review. Cast order is USER-owned: nothing here is adopted. Each draft
proposes:
* a full order with one item per position, abilities included (USER rulings 2026-12-20);
* a main-1 / main-2 column for goldfish and for the duel.

They all use the mechanism of the EE duel precedent (`wip/duel-castorder`): one per-deck table in an own provider
(rank = 10 x position, `CastOrderTotalByName`, ability and mode rows through `CastOrderActionRank`, ranges through
`CastOrderFallbackRanks`), inherited by `<Deck>Duel : DuelBase<...>`.

The one point common to all four decks is that **a cast order is not the hold decision.** It orders only what the
search has already chosen to cast on our own turn. Holding counters and instants for the opponent's turn is WP-C6
(H0-H6) together with the end-step own-instant window. Until those land, the duel lookahead treats held mana as
worthless.

**The single most important point per deck:**
* **Counterspells:** almost every card belongs on the opponent's turn. The own-turn order is short: land (so that
  Mystic Sanctuary's top-set reaches the draws), the draws Medallion cannot discount, Medallion, FoF / Cryptic,
  Snapcaster, Gearhulk, Sublime. Everything is main 2 in a duel.
* **Crucible:** Strip Mine / Wasteland activations and fetch cracks come before the drop that replays them through
  Crucible (the lock). Discard comes first for information. Toxic Deluge comes before any of our own creatures.
  Routing risk: the deck may fall to AntiLifegainProvider.
* **Atemsis:** on a turn Atemsis can attack, non-essential casts go to main 2 to keep the hand's six distinct mana
  values at damage. This needs a conditional `MainPhaseOverride`. Also: Teferi goes early in a duel so the rest of the
  turn cannot be countered, and Memory is always last.
* **Boros Control:** the order runs Chant, then indestructible effects, then sweepers, then our permanents and token
  makers, then instants. The Scepter activation is split (already out vs cast this turn). Routing risk via Arid Mesa
  (`anti`).
