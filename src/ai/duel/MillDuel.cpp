#include "MillDuel.h"
#include "../../core/GameState.h"
#include "../../core/EnvFlags.h"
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

// STAGE-2 M-P1 (MillDuel.h). A duel state only (the mulligan rollouts against the goldfish pool keep the goldfish rule);
// human play and the unpruned audit already get the generic list from MillProvider. Widen-only: every target the generic
// list holds stays searched under the duel's RULED fetch prune (DuelBase::DuelFetchTargets), which orders a basic first
// against a life-pressure deck (USER 2026-12-28: "not a hard prune as we need to fill in our colours").
std::vector<std::string> MillDuel::FetchCandidates(const GameState& s, int controller, const CardParams& fetch_pp) const
{
    static const bool wide = EnvOn("MTG_DUEL_MILL_FETCH_WIDE", true);   // DEFAULT ON (widen-only); =0 = the goldfish pick
    if (wide && OpponentIsDuelSide(s, controller)) { return GenericProvider::FetchCandidates(s, controller, fetch_pp); }
    return MillProvider::FetchCandidates(s, controller, fetch_pp);
}

// STAGE-2 M-P2 (MillDuel.h). Mill holds 21 lands (Oboro and the fetches count), curves at 1-3 and wants 5 for a hard
// Archive Trap and UU + UB up for Counterspell / Drown on the other side's turn: make the drop always below 2 lands,
// below 4 unless a punisher is live. Read only inside the default-OFF early-land prune (DuelBase::EarlyLandForced);
// MTG_DUEL_MILL_LAND_THRESHOLDS=0 = the generic {2, 3}.
duelland::Thresholds MillDuel::EarlyLandThresholds(const GameState& s) const
{
    static const bool own = EnvOn("MTG_DUEL_MILL_LAND_THRESHOLDS", true);
    if (!own) { return DuelBase<MillProvider>::EarlyLandThresholds(s); }
    return duelland::Thresholds{ 2, 4 };
}
