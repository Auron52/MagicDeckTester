#pragma once

#include "../TurnSolver.h"

// Default-off coverage probe for the isolated one-payer study. This never supplies
// a payment to the live game. A root-line answer is only a model-coverage datum:
// breakpoint continuations are excluded and no certificate is installed.
namespace manasolve::study
{
void ObserveRoot(const GameState& state, const TurnSolver::Plan& selected, bool pre_combat,
                 const char* source, const char* job, int game_index);
}
