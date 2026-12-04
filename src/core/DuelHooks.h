#pragma once
// DUEL hooks into the turn structure (docs/design/duel-s1-plan.md 6.1, the race-aware objective). The duel driver
// (src/duel/DuelRunner.cpp) installs a hook on a side's own helper thread; GameEngine's rollout opponent turn and
// TurnSolver's SimulateEndAndStartNextTurn call it at the passive opponent's notional combat. Null (one thread-local
// pointer compare) on every goldfish, control and mulligan thread, so nothing outside a duel side can reach it.
struct GameState;

namespace duelhook
{
// The opponent's notional combat inside a LOOKAHEAD (never the real game: the real opponent attacks in its own state
// and its combat crosses the channel). Returns false iff player 0 (the searching side) lost in it.
using OppCombatFn = bool (*)(GameState& s);
inline thread_local OppCombatFn t_opp_combat = nullptr;
}  // namespace duelhook
