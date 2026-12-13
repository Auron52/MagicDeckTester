# Triple Triad -- progress, agent #6 (2026-12-13, from ~18:40 UTC)

S = /workspaces/MagicDeckTester/build/scratch/claude-triple-fold (files in S/rb/).

## Attribution (bisect over the pre-rebase history, d0 rows S/rb/d0fail.json)

| Deck(s) | Commit (bisect idx) | Mechanism | Class | Action |
|---|---|---|---|---|
| walls, sea, donate, fivecolour (+ mill searched gi3) | afcf7b3df (10), code half | `FetchEntryCallbacksAllowCollapse` blocks the fetch collapse whenever any landfall watcher / draw-on-subtype watcher / defless permanent is present, so a non-Triple deck holds its fetch (breaks USER 2026-11-14 "no fetch hold unless a deck opts in"). Only hazard is a life lock (Emperion). | (a) leak | Re-gated: early `return true` when `!deck_has_static_life_locks`; the stamp now includes `controller_life_cant_change`. Fixup 2e08e85be. |
| (fivecolour/anti-lifegain/minotaur lists) | afcf7b3df (10), cards half | Marsh Flats + Verdant Catacombs basic_land -> custom battlefield fetch model (the other 7 fetches already are). Old-base test: moves 0 fivecolour games. | (b) general data | Split: C4 (S/rb/portCards.patch). |
| extraturns | fff1855a5 (51) | `CastMandatoryVictimsPresent` preflight before mana; before, a stale Walk buyback pin paid 6 mana, logged a cast and then refused the cost (phantom cast). CR 601.2h. | (b) general rules | Split: C1 (S/rb/port51.patch). d0: smoke faster 7 / slower 0 / newloss 2, wins 958->958; regression faster 1 / slower 1 / newloss 4, wins 960->957. Searched slower gi41 (s3003, b20) T5->T6 RECOVERS at d8 b0 (T5). |
| edf | fee2a9750 (54) (53 clean, 54 moves) | `AuraSpellCastLegal` now checks land Auras and unset hosts via LegalEnchantTargets: a 2nd Trace of Abundance pinned to a land the 1st Trace shrouded is refused (old: cast, then ResolveEnchantTarget moved it to another land). CR 303.4a/601.2c. | (b) general rules (the brief's Aura case; the handoff's "no moved deck holds an Aura" was wrong: EDF has 4 land Auras) | Split: C2 (S/rb/portAura.patch). d0 smoke faster 1 / slower 1 (gi692 7->8), regression faster 1. |
| merfolkturns | 1da37edbd (28) (27 clean) | New re-decision breakpoint `TopSpellNewlyPlayable` (spell twin of Courser's TopLandNewlyPlayable): casting Emperor Mihail II makes the top Merfolk castable -> re-decide. | (b) general search completeness | Split: C3 (S/rb/port28s.patch + port28.patch). d0 merfolk smoke faster 5 / slower 3, regression faster 2 / slower 3, wins unchanged. Slower d0 gi146: the re-entered depth-0 runner taps Tidal Warrior (pointless Island grant) so it cannot attack. |

| dragonstorm (1 game/row, same win turn) | 1da37edbd (28) | Splice counted a STAGED copy (Apex of Power exile) as a revealable hand copy; CR 702.47a splice reveals from the hand. | (b) general rules | Split: C5 (S/rb/portSplice.patch + portSpl2.patch). |

## Proof the split is complete (d0 rows)
- O vs T' (S/mtg-Tp1 = 62cb797df + fetch re-gate): only edf 11/14, extraturns 209/233, merfolkturns 74/55,
  dragonstorm 1/1 games move; donate, fivecolour, sea, walls back to 0.
- GEN5 (origin + C1..C5, S/mtg-GEN5) vs T': 0 games differ on all 15 rows.
- Searched slower games under T': mill gi3 T5, walls gi111 T4, fivecolour gi184 T4 = origin (recovered by the re-gate).
  extraturns gi41 (C1) T6 at b20, T5 at d8 b0.

## History rewrite (DONE 20:20 UTC, S/rb/rewrite.sh, plumbing only; backup ref backup/triple-pre-split-0dc5c7f1c-fixup)

origin 787557d36 <- C1 walk preflight <- C2 Aura legality <- C3 top-spell re-decision <- C4 fetch templates <- T'
(62cb797df tree + fixup 2e08e85be + the C1/C2 unit tests) <- G (80ca1cc93) <- docs commits. Dry run OK; the new tip
differs from HEAD only by the two appended unit tests.

## Binaries
- S/mtg-Tp1: 62cb797df + fixup (fetch re-gate). S/mtg-GEN3: origin + C1..C3. d0 rows: S/rb/d0Tp1, S/rb/d0GEN3 (origin
  cards), S/rb/d0GEN4 (C4 cards).
