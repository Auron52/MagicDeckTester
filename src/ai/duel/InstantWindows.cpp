#include "InstantWindows.h"
// prunes-cyc item 4: the shared instant-window prune category (see the header).

#include "OpponentResponses.h"
#include "../../cards/CardDatabase.h"
#include "../../core/GameState.h"

#include <cstddef>

namespace instwin
{
bool InScope(const CardDefinition& d, Use u)
{
    if (u == Use::Cycle) { return d.params.cycling_cost.has_value(); }
    return opresp::EndStepDrawCard(d);
}

bool LandDropDig(const GameState& s, int me)
{
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    if (pl.lands_played_this_turn >= pl.LandDropsAvailable()) { return false; }
    for (const Card& c : pl.hand)
    {
        if (c.m_is_staged) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && d->card.IsLand()) { return false; }
    }
    return true;
}

bool AdmitOwnTurnUse(const GameState& s, int me, const CardDefinition& d, Use u, const Facts& f)
{
    if (!InScope(d, u)) { return true; }
    // Our turn. The callers are the own-turn plan hooks (OffersCastNow at CollectActions, SearchedCycleSources at the
    // cycle seeds), which run only at our main-phase decisions; the opponent-turn windows never ask them.
    if (s.active_player_index != me) { return true; }
    if (f.win_now) { return true; }                                // E1
    if (LandDropDig(s, me)) { return true; }                       // E2
    if (s.floating_mana.Total() > 0) { return true; }              // E3
    if (!f.end_step_offers) { return true; }                       // E4
    return false;
}

bool WalkHitEndStepCastable(const CardDefinition& d) { return opresp::WalkHitOffTurnCastable(d); }

double WalkHitChance(const GameState& s, int me, bool (*stop)(const CardDefinition&), bool (*want)(const CardDefinition&))
{
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    const std::size_t n = pl.library.size();
    std::size_t i = 0;
    for (; i < n && pl.library.KnownAt(i); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(pl.library.RawAt(i));
        if (d != nullptr && stop(*d)) { return want(*d) ? 1.0 : 0.0; }
    }
    int stops = 0, wants = 0;
    for (; i < n; ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(pl.library.RawAt(i));
        if (d == nullptr || !stop(*d)) { continue; }
        ++stops;
        if (want(*d)) { ++wants; }
    }
    return stops == 0 ? 0.0 : static_cast<double>(wants) / static_cast<double>(stops);
}
}  // namespace instwin
