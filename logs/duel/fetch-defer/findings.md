# DUEL-FETCH (wip/duel-fetch-defer) -- findings

USER rulings 2026-12-20 (verbatim):
1. "That isn't entirely correct. Sometimes you want the dual for future turns."
2. "But, if you already have the other colours you need in hand or board or additional fetchlands that can get them we can defer it as needed."
3. "As long as we don't need them all at once anyway."
4. "In decks with more than 2 colours you much more often need to get multiple shocks taking 6 or more damage."
5. "Five Colour would be a good example where you can only rarely afford to get a basic."
6. "We may need to fiddle with the existing heuristics for 1v1. It's important that we don't just take the goldfish heuristics at face value. The existing five colour heuristic does not consider life loss."
7. "Or rather, we should have both, goldfish should maintain the existing one and five colour should occasionally grab basics to minimize life loss."

## Which fetch path the duel decks use

On a duel side (`duelhook::t_land_life`) every modern fetch is played and HELD (FetchResolvesOnPlay false); the land
drop also offers crack-on-play variants (FetchCrackOnPlayOffered), whose targets are
`OnPlayFetchCandidates` -> `NarrowOnPlayFetch` -> (manifest default `t_fetch_mode` 3, "ruled") the duel provider's
`DuelFetchTargets` = `duelprov::RuledFetchPrune` (WP21). DuelLandTimingFold keeps a crack-on-play only where the land is
needed now; otherwise the fetch is cracked at the end of the opponent's turn (DuelRunner EndOfTurnFetchCracks,
`t_fetch_off_turn`: the most-colours land, entering TAPPED, so no shock life).

* Enchanted Evening: generic base order, full width -> RuledFetchPrune sees every target. With (a) needed now,
  (b) a needed colour only the dual gives, (c) a pressuring opponent (Merfolk, Burn) the whole fan is SEARCHED (width > 1);
  against a non-pressuring one (Stompy, Cyclone: pressures_life false) it is pruned to the most-colours land (the shock,
  paid). Deal 080's Temple Garden was a searched pick (C and E arms took Foothills -> Forest on the same deal).
* Stompy Surprise, Merfolk, Burn: no fetchlands.
* Unpredictable Cyclone: Scalding Tarn (legacy immediate route): its own doctrine (CycloneFetchTier,
  FetchSearchCandidates = the top pick, plus Xander's Lounge beside it when idle) narrows to <= 2 before the duel prune; a
  basic and a shock are never both left, so neither WP21 nor DUEL-FETCH changes it. (Side B only in the A/B.)
* Five Colour: MTG_FETCH_PICKS_BY_PROVIDER, width 1 (its FetchCandidates doctrine, FetchSearchCandidates top pick), so
  RuledFetchPrune only ever sees one target -> DUEL-FETCH needed its own hook (FiveColourDuel::FetchCandidates).
* Same top-1 shape, NOT reached (no duel override yet): Anti-Lifegain / Modern RW Burn, Morph (provider-ranked), Boars
  (MTG_BOARS_FETCH_PRUNE width 1), Sea Creatures (width 1), Cyclone, Landfall / Landfall Elementals (own order).
* Not reached anywhere: a HELD fetch cracked later in a main phase by an in-plan activation (LandSearchPicksMemo,
  provider order and width; WP21 does not reach it either).
