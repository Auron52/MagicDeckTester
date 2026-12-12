# Buyback deck analysis

## Intake (2026-12-12)

Source: the user's new `decks/Buyback/Buyback.cod` in the root checkout, copied
unchanged into the persistent `buyback-analysis` worktree at shared-branch
commit `1261c7c08`. The root copy remains the user's source file.

The 60-card list has Simic Growth Chamber, Island, Breeding Pool,
Exploration, Capsize, Sprout Swarm, Spell Burst, Memory Crystal, Semblance
Anvil, Whispers of the Muse, Brainstorm, Forest, Birds of Paradise,
Windswept Heath, Polluted Delta, and Utopia Sprawl. There is no sideboard.

Stage 1 coverage (`logs/buyback-coverage-initial.json`) reports six missing
cards: Capsize, Sprout Swarm, Spell Burst, Memory Crystal, Semblance Anvil,
and Whispers of the Muse. All other cards are marked full, subject to review
of their bracket notes. Battlefield hold policy for both fetchlands must be
reviewed separately. Card research, implementation, viewer decisions,
analyzer/profile work, and Stage 5 verification are pending.

Normal work uses six threads. A shared-branch push-lease landing may use
twelve. The Donate analysis is landed and paused; its full cast-order review
and main-two-only tuning are deferred until this deck analysis is complete.
