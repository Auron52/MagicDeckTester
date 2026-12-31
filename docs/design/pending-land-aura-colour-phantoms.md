# Unpayable plans offered while a land Aura is in hand (deferred, 2026-12-31)

**Symptom.** Curses, seed 7003 gi 2, turn 3: the only land is Overgrown Tomb (B/G) and the hand holds Lightning Bolt and
Utopia Sprawl. The searched plan list offers "cast: Lightning Bolt". Played, the cast is dropped for lack of {R}. The same
plan comes back every main while the Sprawl stays in hand.

**Cause.** `ComputeAvailableColors` credits an in-hand land Aura's colours to the presence table, and that table is read for
every subset, including one that casts no Aura. `Solve` already re-asks its gates without the credit
(`MTG_SOLVE_PENDING_AURA_EXACT`, default ON, `src/ai/TurnSolver.cpp`). `EnumeratePlans` has no equivalent.

**Effect.** Not a wrong result: the real payment refuses the cast and the plan behaves like "do nothing". It wastes search
(a duplicate of the idle plan per phantom) and shows a human an option that cannot be played. Any deck with a land Aura
whose colours exceed its lands is affected.

**Fix.** Apply the board-only gate in `EnumeratePlans` to a subset that casts no land Aura, sharing `Solve`'s helper. It
removes duplicates of the idle plan only, so it is a sound cut and can default ON. It changes budgeted play (the freed
budget goes deeper), so it needs the per-deck net check on the land-Aura decks and a GT accept.

**Repro.** `python3 scripts/play_invariants.py decks/Curses/Curses.cod --seeds 7003 --games 1` with game index 2
(`--claude-play --seed 7003 --game-index 2`): advisories "phantom plan re-offered at turn 3".
