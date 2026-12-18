# Analysis ledger — Flicker

Per-deck ledger for the `analyze-deck` run on `decks/Flicker/Flicker.cod` (Bant ETB/blink value:
Soulherder, Panharmonicon, Teleportation Circle, Thassa, Venser, Reflector Mage, Acidic Slime,
Aether Channeler, Thragtusk, Walls). Started 2026-12-18.

## Working state

- Worktree `.claude/worktrees/flicker`, branch `flicker-analysis` (LOCAL), based on `28951079b`.
- The decklist was dropped by the USER untracked into the primary checkout (`decks/Flicker/`); a copy
  lives in the worktree. Not yet committed anywhere.
- CPU cap (USER 2026-12-18): **8 threads** for normal work, **12** for landing.

## Stage 1 — coverage (2026-12-18)

Missing (8): Venser, the Sojourner; Aether Channeler; Reflector Mage; Panharmonicon; Teleportation
Circle; Thassa, Deep-Dwelling; Soulherder; Hinterland Harbor. Every other main-deck card is `full`.

Sideboard: no wish, `reachable: false` — not scanned (correct).

Fetch-hold review (required): Windswept Heath, Misty Rainforest — both `hold_modelled: true`.
Open: does a battlefield hold help this deck (landfall: none in list; shuffle: Wall draws)?

Goldfish notes that shape this deck:
- CORRECTED 2026-12-18: the opponent is dealt a real list from the 50-deck pool and plays a land
  each turn (`play_opponent_lands`, USER 2026-11-17), so Acidic Slime's mandatory ETB has opponent
  land targets. The Acidic Slime oracle bracket in cards.json ("the goldfish opponent controls no
  artifact, enchantment or land") predates that model and is STALE — refresh it in Stage 2.
  Venser +2 / Panharmonicon / end-step blinks on Slime strip opponent lands (free-turn lock is
  MTG_FREE_TURNS-gated).
- Opponent creatures spawn in 8/10 game slots (never block/attack): Reflector Mage's bounce is a
  legal but goldfish-inert target.

## Stage 2 — per-card implementation

| card | tier | status | viewer bucket | notes |
|---|---|---|---|---|
| Hinterland Harbor | 1 | drafted | none | checkland Forest/Island |
| Reflector Mage | 2 | drafted | A (target) | provisional: identity-fold pick, cast-lock rider |
| Panharmonicon | 3 | drafted | none (doubled choices A) | EnterTriggerCount at FireOwnEtbTriggers; Slime pick-all-first |
| Teleportation Circle | 3 | drafted | A (flicker, needs optional:true decline) | shared end-step blink resolver + searched pin |
| Soulherder | 3 | drafted | A (flicker) | + exile watcher |
| Thassa, Deep-Dwelling | 3 | drafted | A (flicker) | provisional: {3}{U} tap ability inert |
| Venser, the Sojourner | 3 | drafted | A (target) | delayed end-step return; -1 no-op provisional; emblem |
| Aether Channeler | 3 | drafted | A (attack_mode etb + target) | per-instance searched modal ETB incl. non-cast entries |

Drafts: `logs/flicker/draft-*.md` (gitignored scratch).
Pre-existing bug found: `ApplyBlink` returns a blinked TOKEN as a non-token (must cease to exist) —
play change for blink decks that blink tokens.

## Provisional deferrals (need USER sign-off)

(none yet)

## Approved deferrals

(none)

## Stage 4/5 verdicts

(pending)
