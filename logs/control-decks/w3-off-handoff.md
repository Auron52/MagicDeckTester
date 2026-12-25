# W3-OFF handoff (2026-12-25)

Branch wip/w3-off (worktree .claude/worktrees/w3-off), off d79a583d9, pushed. No builds were run.

Done:
- 5cbbb9d4f (1/4) Maze of Ith engine half: Permanent::maze_shield_eot (1-bit, sizeof 336 unchanged), MazeShielded /
  ResolveMazeOfIth (SpellEffects.h), Combat.cpp both attacker sites + blockers via ctrlblock::CombatDamageToItPrevented,
  Blocking projections, cleanup resets (GameEngine, TurnSolver, Blocking ProjectNextTurn, EotWindowEndOfTurnReset,
  Combat probe), BuildSimKey + dominance refusal, DuelWire MTG_PERM_FIELDS, param + cards.json + scryfall_reference,
  audit manifest (MAINPHASE_PARAMS), DECISIONS.md known gap (human active side).
- 17f3a428f (2/4) src/ai/duel/OffTurnResponses.inc (one include in OpponentResponses.cpp) + hooks in Windows()/Menu(),
  OpponentResponses.h, DuelRunner ActiveAfterBlockersPut / x_own_windows / NoteGap("active_combat_split").
- 5bb361763 (3/4) test/unit/test_w3_off.cpp + OffTurnLanded.h (MTG_W3OFF_HAVE_<branch> macros, all 0) + CMake.

Remaining (in order): integrator flips each macro as its branch lands and adds family tests (fail-without/pass-with)
per family; R3 stacking for Torque + Smash; viewer duel_priority for the active side (R9); the named GAPs in the
final report.

USER rulings in force (verbatim): "Prunes can definitely remove lines if the data shows them to be safe and I agree
with the ruling." (2026-12-22). EE attacks with the animated Parallax Wave every turn unless the opponent has a
hexproof creature or a punisher (2026-12-24). Q19 default (integration plan): "recorded as a known gap (S4 / G6)" --
this package BUILT it on the existing Q9 route as the parent's brief asked; surfaced to the USER.
