# Coin Flip analysis ledger

## Input and state

- Deck: `decks/Coin Flip/Coin Flip.cod` (60 cards, no sideboard).
- Stage 1 coverage (2026-12-08): 11 missing card definitions, no fetchland hold review.
- Existing `Gamble`, `Braingeyser`, `Forbidden Orchard`, `Sulfur Falls`, `Steam Vents`, and `Cascade Bluffs` carry bracket notes that still need per-deck review.
- Two other agents' low-CPU engine jobs were already running. At the start of this analysis they used about four cores total on a 32-core host with 18 GiB available memory; no observed contention. A Release build completed while they ran.
- Per-card research subagents could not access shell/repository tools in this session. All card specifications below were independently fetched from Scryfall with `curl`; the prescribed external-play subagent sweep may be unavailable under this harness and must be recorded as **UN-RUN** if so.

## Card implementation

| Card | Oracle-verified facts | State |
| --- | --- | --- |
| Shivan Reef | `{T}: {C}` or `{U}/{R}` with 1 self damage on colored mode | Added using existing painland model; Release build and scoped Scryfall audits passed |
| Muddle the Mixture | `{U}{U}`; counter instant/sorcery; transmute `{1}{U}{U}` | Added using existing transmute and hard-counter rider with a new target-type gate; Release build and scoped Scryfall audits passed |
| Imperial Recruiter | `{2}{R}` 1/1 Human Advisor; ETB tutor creature with printed power <= 2 | Added using existing ETB tutor and a new numeric power filter; Release build and scoped Scryfall audits passed |
| Krark's Thumb | `{2}`; replace each flip by two and ignore one | Missing; shared coin primitive required. The player may retain a loss deliberately (for Krark's bounce), so the choice needs search and viewer wiring |
| Stitch in Time | `{1}{U}{R}`; win a flip for an extra turn | Missing; conditional extra turn |
| Krark, the Thumbless | `{1}{R}` 2/2 Goblin Wizard; instant/sorcery cast trigger flip, return or copy | Missing; stack/copy interaction |
| Fiery Gambit | `{2}{R}`; flip until loss or stop; 3 creature damage, 6 opponent damage, draw 9 + untap lands at 1/2/3 wins | Missing; stop choice, target, and triggers on each win |
| Chance Encounter | `{2}{R}{R}`; luck counter per won flip; upkeep win at 10 | Missing; counter and upkeep win |
| Tavern Scoundrel | `{1}{R}` 1/3 Human Rogue; two Treasures per won flip; `{1},{T},sacrifice another permanent`: flip | Missing; trigger and activated sacrifice choice |
| Frenetic Efreet | `{1}{U}{R}` 2/1 Efreet flying; `{0}` flip, phase out on win or sacrifice on loss | Missing; stacked activations and phasing. Any finite number of activations may be queued before the first resolves, producing later flips even if Efreet leaves play |
| Yusri, Fortune's Flame | `{1}{U}{R}` 2/3 Efreet flying; attack choose 1..5 flips, wins draw, losses deal 2 self damage, five wins allow free hand casts | Missing; attack choice and free-cast permission |

## Verification and convergence

An interim coverage scan after the Release build finds eight missing card definitions and no `partial` status. The new three cards passed scoped cost and field audits; the Scryfall reference snapshot was updated for them. Stage 3 final coverage, whole-deck audits, viewer decision audit, baseline profile, provider routing, suite cost gate, all three regression tiers, mismatch and multi-depth checks, Codex-play sweep, play-viewer surface, and Stage 6 disclosure remain **UN-RUN** until implementation is complete. No win-rate or win-turn claims are valid yet.
