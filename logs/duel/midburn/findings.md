# Midrange Burn duel: findings (stage 1 -> 2), 2026-12-22

Branch `wip/duel-midburn` (base `origin/wip/duel-int` 33d43e73f). Audit: `logs/duel/midburn/audit.md`.
STATUS: code written and committed (a229c69b1, uncompiled at commit time); build + units + the 16-game check are queued
in the lane (`build/scratch/duel/midburn/gate1.sh` -> `chain1.sh`). Numbers below are owed by that run.

## Implemented (completeness / rules; no USER decision)

| # | What | Where | Goldfish |
|---|---|---|---|
| 1 | Searing Blaze target pin keyed in both plan signatures (cherry-pick of 5c05854bf) | TurnSolver.cpp PlanSignatureFast / plan_signature_legacy | unchanged by construction |
| 2 | Projected planeswalker carries its real loyalty (was 0: one damage killed the real walker) | DuelChannel.cpp Snapshot | n/a (duel only) |
| 3 | MsgKind::Loyalty: loyalty lost in the other state crosses; 0 = 704.5i death in the owner's state; Given.loyalty (+ optional wire key) | DuelChannel.h/.cpp Diff/Apply, DuelWire.cpp, duel-protocol-v1.md | n/a |
| 4 | Attacking a planeswalker (CR 506.3, 508.1b): SEARCHED fan over every assignment of the real declaration's attackers to {player, each opposing walker}; identity fold for interchangeable attackers; appended after all base plans, fewest diverted first (budget-staged, complete at unlimited budget); only when an opposing walker is on the battlefield; human play keeps the player | TurnSolver.cpp AppendSubdecisionAxes ("ATTACKING A PLANESWALKER"); codes in DamageReflection.h (`AttackPwWalkerCode` / `AttackPwAttackerCode`, after the hold codes) | inert (no opposing walker in goldfish) |
| 5 | Combat core routes an attacker-at-walker's player-bound damage (unblocked or trample excess) to the walker's loyalty; lifelink still gains; a gone walker takes nothing (506.4); hit walkers at 0 die when the combat ends (before the damage-step priority) | Combat.cpp RouteAttackerToWalker / KillHitWalkers / WalkerHitScope | inert without a pin |
| 6 | Fireblast's "sacrifice two Mountains" reads the land's current type (Spreading Seas / Tide Shaper) | SpellEffects.h FireblastMountains; OpponentResponses.cpp SacLandOrder | rules fix; identical unless a Mountain is islandized |
| 7 | Off-turn Magma Jet scries (the response's pay skipped `cast_scry`) | OpponentResponses.cpp BurnOptions | n/a |
| 8 | Off-turn Price of Progress at the opponent's end step (each player, resolved in their state, our half crosses back as Life; a counter skips it) | OpponentResponses.cpp NonbasicBurnOptions, Windows | n/a |
| 9 | Grim Lavamancer offered after a cast that threatens it (Sink, Wave, a sweeper) | OpponentResponses.cpp PingOptions, Windows | n/a |

Unit tests: `test/unit/test_duel_midburn.cpp` (registered in CMakeLists.txt): projected loyalty; Loyalty Diff/Apply;
704.5i via Loyalty; pinned attacker damages loyalty not the player; lethal combat at the walker -> Dies -> owner's walker
dies; no pin = unchanged combat; code-space layout; the fan offers attacking an opposing walker; no walker -> no variant;
Fireblast vs Spreading Seas; Given wire round trip; DUEL_PW_LEAF leaf term.

## Levers (default OFF; USER decides)

| Lever | What | Recommendation |
|---|---|---|
| `MTG_DUEL_PW_LEAF` | the defender's block / Wave leaf counts a planeswalker as mana value + loyalty, so blocks can defend Chandra (or any walker) from the attackers sent at it | ON: without it the block search is indifferent to losing a walker (it is a tie-break term below the race clock). Measure with the A/B below. |
| `MTG_MIDBURN_DUEL_GENERIC_DISCARD` | in duels Midrange Burn's cleanup discard uses the generic searched ranking instead of the goldfish bucket ("put the opponent at <= 3 within two turns", burn = face only, one pick) | ON for duels until a duel bucket exists; the bucket's premise (no blockers, no removal need, life irrelevant) is false vs Stompy / Merfolk / EE bodies. Your policy, so your call. |

## USER questions (each blocks only its own default)

1. `MTG_DUEL_PW_LEAF` default (above). Numbers: owed (A/B arm "P" vs control on the Midrange Burn pairings once the
   16-game check is clean).
2. `MTG_MIDBURN_DUEL_GENERIC_DISCARD` default (above). Numbers: owed (same A/B, arm "D").
3. Heuristic proposals up front (stage-3 list): H8 (burn-target threat order vs creature decks) applies to Midrange
   Burn as an ORDER; a "removal need" term for the burn scry against creature decks; the off-turn kill-only target prune
   (Lavamancer / Bolt only at a creature they kill now) drops split kills -- a lever to reopen it.

## Still open for stage 2 (completeness; no USER decision; in priority order)

1. **Rift Bolt's suspend cast always targets the face** (`CastOffSuspend` -> `PrepareFixedBurnPin(..., "", ...)`,
   `SpellEffects.h:32764` -> `legal.front()`): needs a searched own-upkeep choice (no such root exists; proposal: an
   upkeep pin chosen by the previous turn's plan is NOT rules-correct -- the target is chosen at the cast; the right shape
   is a small searched choice at the real upkeep, front-only beyond the horizon).
2. **Burn's own turn does not foresee attacks on Chandra**: the race lookahead's notional enemy combat
   (`LookaheadOpponentCombat`, DuelChannel.cpp ~2588) always attacks the player; the attacker's forecast values killing
   her only through the develop/develop_alt counterfactual.
3. Chandra's -7 emblem target is face-only (`SpellCastEmblemTarget`, DecisionProvider.h:2566; "passive opponent").
4. Stack `DirectDamage` at a walker has no 704.5i check (`EffectHandler.cpp:1005-1011`); inert in this set.
5. Off-turn: one action per window (G5, structural); Searing Blaze / Light Up the Stage staged cards not offered;
   prowess and Incinerator triggers not fired by responder casts; no active-side instants after blocks (G6).
6. Chain Lightning's {R}{R} copy offer to the opponent (only Cyclone can pay).
7. Human play: the viewer has no attack-a-planeswalker prompt (the fan is off in human play; the human's attackers
   all hit the player). Needed for stage 4 (playing against Midrange Burn).
8. Other duel walkers (Five Colour Bolas -2 cross-side control change abort, Ajani's 0, Serra's -6 gate, Oko's +1 own
   targets) -- not this set.

## Stage 2 -> 3 (after the above)
Census of all MBurn pairings both seats at N deals (the int census includes MBurn), the A/B for the two levers,
an agent-play sweep for Midrange Burn duels, cost per game, and curated review games.
