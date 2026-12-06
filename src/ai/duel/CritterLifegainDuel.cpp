#include "CritterLifegainDuel.h"
#include "../../core/GameState.h"
// Critter Lifegain duel overrides (see CritterLifegainDuel.h). The out-of-line DuelName() anchors the class's vtable in
// this file.

const char* CritterLifegainDuel::DuelName() const { return "CritterLifegainDuel"; }

// R2-64. The goldfish resolver grants lifelink to the highest-power useful attacker ("the K axis is the searched
// dimension, the target is ranked"), justified by goldfish clock speed: nothing blocks, so the biggest attacker
// gains the most. Against a real opponent's blockers the creature that survives and connects is the one worth
// granting, so the target is searched (TurnSolver emits one variant per identity class; the ranked pick stays the
// first). Real duel states only: the same class plays this side's mulligan rollouts against the goldfish pool, where
// the goldfish argument holds. A WIDENING only.
bool CritterLifegainDuel::SearchesLifelinkGrantTarget(const GameState& s) const
{
    const int opp = 1 - s.active_player_index;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == opp && p.card.m_number >= GameState::kDuelProjectionBase) { return true; } }
    return false;
}
