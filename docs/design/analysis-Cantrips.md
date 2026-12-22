# Cantrips analysis — 2026-12-22

Owner: Codex `/root`, active goal `01a29b50-a2ee-7de3-a124-459cf5650049`.
Continuity/backup/timers: `notrade-cantrips-codex-continuation-20261222.md`.
The prior no-trade task's census and held-out A/B are complete; default choice
has been submitted to USER. Its frozen-source regression and exact Hinata replay
are still active. No engine/runtime-data edits until these finish.

## Stage 1: coverage complete

Input: pre-existing USER deck `decks/Cantrips/Cantrips.cod`, preserved verbatim.
60 cards, 17 names; no sideboard, no fetchland hold review required.
Command: `python3 scripts/analyze_deck.py decks/Cantrips/Cantrips.cod --coverage-only`.
Output: `build/scratch/notrade-cantrips-20261222/cantrips-coverage.json`.
Missing seven: Portent, Opt, Manamorphose, Sleight of Hand, Fiery Inscription,
Talrand, Sky Summoner, Guttersnipe. Research fans out per card, read-only;
root integrates serially after previous task's frozen checks complete.

Existing bracket notes require card/decision audit: Brainstorm (ordered putback,
multiple casts and timing), Gitaxian Probe (life/mana and information-only clause),
Ponder (multiple dispositions/casts), Izzet Boilerworks (ETB return land choice),
Sulfur Falls (checkland). No blanket acceptance of old provisional deferrals.

## Remaining workflow

- Stage 2 per-card Scryfall/rules/viewer research; serial faithful implementation.
- Clause, mana-cost, parameter-read and viewer decision audits; meaningful units.
- Own Cantrips provider and routing/certificate review, even if initially empty.
- Baseline play/mulligan profile only; no exhaustive mulligan/value generation.
- Frozen PGO build; pooled cost gate against pinned Hinata; all three suite tiers.
- Stage 5 verification agents: mismatch oracles, multi-depth, heuristic mining,
  discard policy, complete play-viewer decision surface, Codex-play sweep.
- Iterate all findings to convergence; verify_deck gate; final Stage 6 disclosure.

No Cantrips simulator result, provider, profile or validation is complete yet.
