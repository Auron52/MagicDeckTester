# Gorgons research drafts (2026-12-28, tag gorgons)

Deck: `decks/Gorgons/Gorgons.cod` (60 cards; B/G/u deathtouch Gorgons + ramp). Branch `wip/ctl-gorgons`.
Oracle text: Scryfall `/cards/collection`, 2026-12-28 (`build/scratch/gorgons/scryfall.json`).
Four Opus research agents wrote the drafts in parallel. Ledger: `docs/design/analysis-Gorgons.md`.
Index rows in the `logs/control-decks/draft-index.json` shape: `draft-index-gorgons.json`.

| Card | Tier | Draft | Implemented in |
|---|---|---|---|
| Keepsake Gorgon | 3 (monstrosity core) | `keepsake-gorgon.json` | aed21b27d |
| Hythonia the Cruel | 3 (shares monstrosity) | `hythonia-the-cruel.json` | aed21b27d |
| Xathrid Gorgon | 3 (petrification) | `xathrid-gorgon.json` | 7115f5f85, 9e1bc73b8 |
| Visara the Dreadful | 2 (tap family, no discard) | `visara-the-dreadful.json` | 44f21ee5e |
| Vraska the Unseen | 3 (walker deterrent, -3, Assassins) | `vraska-the-unseen.json` | 44f21ee5e |
| Gaze of Granite | 2 (MV <= X wipe) | `gaze-of-granite.json` | 44f21ee5e |
| Sisters of Stone Death | 3 (block requirement, linked exile) | `sisters-of-stone-death.json` | 24bec0fa0 |
| Damia, Sage of Stone | 2 (skip draw, refill) | `damia-sage-of-stone.json` | d2396e9be |
| Reaper of the Wilds | 3 (death scry, temp keywords) | `reaper-of-the-wilds.json` | 52fc54826, 9e1bc73b8 |
| Pharika's Mender | 2 (filtered optional regrowth) | `pharikas-mender.json` | d2396e9be |

## Shared cores

1. **Monstrosity** (Keepsake, Hythonia): instant-speed activation; the "becomes monstrous" trigger opens a duel
   priority point.
2. **Destroy-target spec** extended with `opponent_only` and `non_subtype` (Keepsake). The same route serves Vraska -3.
   Visara uses its own ability legality.
3. **Destroy-all core** (`DestroyAllTogether`), with tap-doomed-sources-first variants (Hythonia, Gaze).
4. **Temporary keywords** (Reaper's `temp_deathtouch`, plus the existing `temp_hexproof`) and the duel
   after-blockers windows (Reaper, Monstrosity, Visara, Xathrid, Sisters).
5. **Duel crossings:** `MsgKind::Petrify`, `MsgKind::DeathScry`, Steal sub-kind `kStealFromExile`.

Nothing is Tier 4. The provisional deferrals are listed in the ledger.
