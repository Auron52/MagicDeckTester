#pragma once
// DUEL INSTANT-SPEED RESPONSE WINDOW (docs/design/duel-s1-plan.md section 6 item 7; manifest "respond", set on the
// RESPONDING side). The duel driver (src/duel/DuelRunner.cpp) installs these on the ACTIVE side's helper thread for its
// real turn only; each hook checks that it is handed the installed REAL state (never a search, rollout or bottoming
// copy). Null (one thread-local pointer compare) on every goldfish, control and mulligan thread. Kept apart from
// DuelHooks.h, which SpellEffects.h includes, so only its call sites see it.
#include <vector>

struct GameState;
struct CardDefinition;

namespace duelhook
{
// The attacker's real combat, after the declare-attackers triggers and before blocks (GameEngine): the defender may
// exile attackers with its Parallax Wave (searched jointly with its blocks). May rewrite atk_idx / declared_n; returns
// true iff the attacker's state changed (its committed line is then dropped).
using CombatRespFn = bool (*)(GameState& s, std::vector<int>& atk_idx, int exalted_bonus, int& declared_n);
inline thread_local CombatRespFn t_combat_response = nullptr;
// A cycling ability of the active side whose draw a replacer (Unpredictable Cyclone) would replace, just before the
// replacement applies (AIEngine's executor): the other side may respond (Force of Vigor on the replacer). Returns true
// iff the active state changed (the executor drops its committed line).
using CycleRespFn = bool (*)(GameState& s, const CardDefinition& cycled);
inline thread_local CycleRespFn t_cycle_response = nullptr;
// The active side's real END STEP, after its "at the beginning of the end step" triggers and before its cleanup
// (GameEngine::RunTurnFrom): the other side may cast Force of Vigor (duel-fov-audit.md section 7). Returns true iff the
// active state changed (the executor drops its committed line).
using EndStepRespFn = bool (*)(GameState& s);
inline thread_local EndStepRespFn t_end_step_response = nullptr;
}  // namespace duelhook
