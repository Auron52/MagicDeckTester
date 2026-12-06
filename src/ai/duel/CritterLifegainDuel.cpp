#include "CritterLifegainDuel.h"
#include "../../core/GameState.h"

#include <algorithm>
// Critter Lifegain duel overrides (see CritterLifegainDuel.h). The out-of-line DuelName() anchors the class's vtable in
// this file.

const char* CritterLifegainDuel::DuelName() const { return "CritterLifegainDuel"; }

namespace
{
// A REAL duel state: the other side's permanents are duel projections (numbered from GameState::kDuelProjectionBase).
// The same class also plays this side's mulligan rollouts against the goldfish pool, where the goldfish rules hold.
bool RealDuel(const GameState& s)
{
    const int opp = 1 - s.active_player_index;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == opp && p.card.m_number >= GameState::kDuelProjectionBase) { return true; } }
    return false;
}
}  // namespace

// R2-64. The goldfish resolver grants lifelink to the highest-power useful attacker ("the K axis is the searched
// dimension, the target is ranked"), justified by goldfish clock speed: nothing blocks, so the biggest attacker
// gains the most. Against a real opponent's blockers the creature that survives and connects is the one worth
// granting, so the target is searched (TurnSolver emits one variant per identity class; the ranked pick stays the
// first). Real duel states only. A WIDENING only.
bool CritterLifegainDuel::SearchesLifelinkGrantTarget(const GameState& s) const { return RealDuel(s); }

// R2-37 / USER Q3. Unexpectedly Absent is this deck's only answer to a Parallax Wave, an Opalescence or an Enchanted
// Evening. In a real duel the opposing-target cast is offered (TurnSolver enumerates every opposing nonland permanent
// the spell can target, identity-folded); the self-target form stays the goldfish prune. Elsewhere: the base class.
bool CritterLifegainDuel::OffersTuckRemovalCast(const GameState& s, const CardDefinition& def, bool self_target) const
{
    if (!self_target && RealDuel(s)) { return true; }
    return DuelBase<CritterLifegainProvider>::OffersTuckRemovalCast(s, def, self_target);
}

// X is no longer dominated against a real library: X = 0 puts the permanent on top (its owner's next draw), X = 1 one
// draw later, X = the library size on the bottom (capped at what is payable: the deepest affordable). Appended to the
// engine's {0}; TurnSolver drops duplicates and anything above `max_affordable`.
void CritterLifegainDuel::TuckRemovalX(const GameState& s, int controller, const CardDefinition& /*def*/,
                                       int max_affordable, std::vector<int>& xs) const
{
    if (!RealDuel(s) || max_affordable < 0) { return; }
    const int owner = 1 - controller;
    const int lib = static_cast<int>(s.players[static_cast<std::size_t>(owner)].library.size());
    xs.push_back(1);
    xs.push_back(std::min(lib, max_affordable));
}
