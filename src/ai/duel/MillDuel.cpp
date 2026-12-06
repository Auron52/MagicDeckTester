#include "MillDuel.h"
#include "../../core/GameState.h"
// Mill duel overrides (see MillDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* MillDuel::DuelName() const { return "MillDuel"; }

// duel-provider.md B.2 item 3 (sound, default ON in the duel, no flag). The goldfish prune's premise -- "this goldfish
// opponent casts no spells and presents no creatures" -- is false against a real opponent, so nothing is pruned: the
// search sees Counterspell, Drown in the Loch and Fatal Push wherever the engine finds them legal. A WIDENING only.
bool MillDuel::NeverCast(const CardDefinition&) const { return false; }

// R2-53. {B/P} may be paid with {B} or 2 life (CR 107.4f); against a real attacker life is a resource, so the
// life-only pin (the goldfish's "life is bookkeeping") is lifted and the engine offers both payments. A WIDENING only.
bool MillDuel::LifeOnlyPhyrexianCast(const GameState&, const CardDefinition&) const { return false; }

namespace
{
// A REAL duel state: the other side's objects are duel projections (numbered from GameState::kDuelProjectionBase).
// The same duel class also plays this side's mulligan rollouts against the goldfish pool, whose graveyard cards are
// goldfish numbers -- there the goldfish list is the right one, so it is kept.
bool OpponentIsDuelSide(const GameState& s, int me)
{
    const int opp = 1 - me;
    for (const Card& c : s.players[opp].graveyard)
    { if (c.m_number >= GameState::kDuelProjectionBase) { return true; } }
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == opp && p.card.m_number >= GameState::kDuelProjectionBase) { return true; } }
    return false;
}
}   // namespace

// R2-52 (round-2 Q1 default (a): matchup knowledge from the opponent's decklist). The ranking's copy counts and its
// Tasha mana-value estimate come from the REAL opponent's printed list in a duel. The ranking itself (tiers, Tasha
// candidate, MV tie-break) is the goldfish provider's, unchanged.
int MillDuel::SurgicalPrintedCount(const GameState& state, const std::string& name, int& order) const
{
    if (!OpponentIsDuelSide(state, state.active_player_index))
    { return MillProvider::SurgicalPrintedCount(state, name, order); }
    const auto& list = Opp().decklist;
    order = 999;
    for (int j = 0; j < static_cast<int>(list.size()); ++j)
    {
        if (list[static_cast<std::size_t>(j)].first != name) { continue; }
        order = j;
        return list[static_cast<std::size_t>(j)].second;
    }
    return 0;
}
