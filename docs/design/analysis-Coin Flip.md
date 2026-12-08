# Coin Flip analysis ledger

## Input and state

- Deck: `decks/Coin Flip/Coin Flip.cod` (60 cards, no sideboard).
- Stage 1 coverage (2026-12-08): 11 missing card definitions, no fetchland hold review.
- Existing `Gamble`, `Braingeyser`, `Forbidden Orchard`, `Sulfur Falls`, `Steam Vents`, and `Cascade Bluffs` carry bracket notes that still need per-deck review.
- Two other agents' low-CPU engine jobs were already running. At the start of this analysis they used about four cores total on a 32-core host with 18 GiB available memory; no observed contention. A Release build completed while they ran.
- User direction (2026-12-08): prioritize the Muddle/Recruiter search line for Tavern Scoundrel + Frenetic Efreet + Braingeyser; treat Frenetic + Chance Encounter as a rare backup. Thumb mainly supports Stitch in Time and Fiery Gambit. Key flip outcomes to each physical card's event sequence, independent of turn or other cards' flips.
- Per-card research subagents could not access shell/repository tools in this session. All card specifications below were independently fetched from Scryfall with `curl`; the prescribed external-play subagent sweep may be unavailable under this harness and must be recorded as **UN-RUN** if so.

## Card implementation

| Card | Oracle-verified facts | State |
| --- | --- | --- |
| Shivan Reef | `{T}: {C}` or `{U}/{R}` with 1 self damage on colored mode | Added using existing painland model; Release build and scoped Scryfall audits passed |
| Muddle the Mixture | `{U}{U}`; counter instant/sorcery; transmute `{1}{U}{U}` | Added using existing transmute and hard-counter rider with a new target-type gate; Release build and scoped Scryfall audits passed |
| Imperial Recruiter | `{2}{R}` 1/1 Human Advisor; ETB tutor creature with printed power <= 2 | Added using existing ETB tutor and a new numeric power filter; Release build and scoped Scryfall audits passed |
| Krark's Thumb | `{2}`; replace each flip by two and ignore one | Deterministic replacement implemented; retaining a loss deliberately is still unimplemented |
| Stitch in Time | `{1}{U}{R}`; win a flip for an extra turn | Conditional extra turn implemented in executor and rollout; verification pending |
| Krark, the Thumbless | `{1}{R}` 2/2 Goblin Wizard; instant/sorcery cast trigger flip, return or copy | Cast trigger, bounce, and copy implemented; copy target redirection and lockstep verification pending |
| Fiery Gambit | `{2}{R}`; flip until loss or stop; 3 creature damage, 6 opponent damage, draw 9 + untap lands at 1/2/3 wins | Shared flip/rider resolver and searched stop choice implemented; provider keeps payoff milestones; verification pending |
| Chance Encounter | `{2}{R}{R}`; luck counter per won flip; upkeep win at 10 | Counter and upkeep win implemented; verification pending |
| Tavern Scoundrel | `{1}{R}` 1/3 Human Rogue; two Treasures per won flip; `{1},{T},sacrifice another permanent`: flip | Watcher and searched/viewer sacrifice victim implemented; verification pending |
| Frenetic Efreet | `{1}{U}{R}` 2/1 Efreet flying; `{0}` flip, phase out on win or sacrifice on loss | Stacked action and phased-out zone implemented; provider narrows to payoff milestones, viewer offers counts 1–128; verification pending |
| Yusri, Fortune's Flame | `{1}{U}{R}` 2/3 Efreet flying; attack choose 1..5 flips, wins draw, losses deal 2 self damage, five wins allow free hand casts | Attack choice, per-flip effects, free-cast bank and second-main detection implemented; verification pending |

## Verification and convergence

All 19 named deck cards now have definitions; the Scryfall snapshot has been refreshed for all 19. Coverage's trigger-name recognizer was taught the new `coin_win_` and `krark_cast_` parameters. The Release build passed. Stage 3 coverage reports zero missing or partial cards. The deck-scoped cost audit compared all 12 costed cards to Scryfall and passed; the full snapshot field audit checked 1012 cards, with zero hard mismatches and zero unfetched. The viewer static audit has no unclassified params or unmodeled Oracle choice phrase; its runtime sweep is pending. The baseline profile is generating (1000 d5 card-score games at this writing). The first provider offered multiple Efreet stack sizes and was too slow (fewer than 50 completed games in over ten minutes); the Coin Flip provider now offers the first physical-card-tape prefix reaching either Braingeyser's live mana need or Chance's remaining luck threshold, while human and unpruned search retain all represented sizes. An already-queued activation past the first only adds nonnegative Treasure/luck in this deck, so the smaller prefixes cannot improve the current board. This policy still needs game-level A/B verification. Provider routing audit cannot include Coin Flip until its profile exists and currently reports unrelated preexisting heuristic-required red flags for Landfall and Selesnya Lifegain. Suite cost gate, all three regression tiers, mismatch and multi-depth checks, Codex-play sweep, play-viewer runtime surface, and Stage 6 disclosure remain **UN-RUN**. No win-rate or win-turn claims are valid yet.
