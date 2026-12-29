#pragma once
#include "../cards/CardDatabase.h"
#include "../core/EnvFlags.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"
#include <cstddef>
#include <vector>

namespace upkeeppay
{
// THE UPKEEP COST SPARES A LAND AURA'S HOST (s9fix-life2 item 5; MTG_UPKEEP_SPARE_AURA_HOST, DEFAULT ON, =0 the old
// payment). An upkeep activation's mana is spent in the upkeep step, so whatever a tap makes beyond the cost empties with
// the step. A land carrying Wild Growth / Utopia Sprawl taps for 2; paying a generic {1} with it throws the bonus away and
// leaves the plain land, while paying with a plain land whose colours the host also makes leaves the host -- the same
// mana and more, a superset for anything the turn can cast. Set9 R13__EE__Stompy__00 seq 60-65 and R13__Stompy__EE__00
// seq 75-79: Sterling Grove's {1} was paid with the Wild Growth Forest, Opalescence was then one mana short on Plains,
// Plains and a Forest, and Wooded Foothills was cracked for an untapped Temple Garden (3 life). Returns the permanents
// (indices) that must sit out the payment so it reaches a dominated source first: every other untapped mana source of
// ours, when (1) the cost is generic only, (2) a host with a live bonus is untapped, and (3) a plain, painless,
// non-depletion land whose colours the host makes is untapped. Empty = pay as before. A mana-payment ORDER (the standing
// payment exemption) whose only effect is a dominated tap; the payer still chooses among the spared sources.
inline std::vector<std::size_t> AuraHostSitOut(const GameState& state, const ManaCost& cost)
{
    std::vector<std::size_t> out;
    static const bool s_on = EnvOn("MTG_UPKEEP_SPARE_AURA_HOST", true);
    if (!s_on || !state.deck_has_land_aura) { return out; }
    if (cost.white + cost.blue + cost.black + cost.red + cost.green + cost.colorless != 0 || cost.has_x
        || cost.generic <= 0) { return out; }
    const int me = state.active_player_index;
    auto colours = [&state, me](const CardDefinition& d) -> int
    {
        int m = 0;
        for (Color c : EffectiveProduces(state, me, d, /*in_hand=*/false))
        { const int ci = static_cast<int>(c); if (ci >= 0 && ci < 6) { m |= 1 << ci; } }
        return m;
    };
    std::vector<int> host_cols;   // each untapped host's colours (its base tap)
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != me || p.tapped || !p.card.IsLand() || !CanTapNow(p, state.battlefield)) { continue; }
        if (LandAuraBonus(state, p) <= 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        host_cols.push_back(colours(*d));
    }
    if (host_cols.empty()) { return out; }
    std::vector<char> spare(state.battlefield.size(), 0);
    bool any_spare = false;
    for (std::size_t i = 0; i < state.battlefield.size(); ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != me || p.tapped || !p.card.IsLand() || !CanTapNow(p, state.battlefield)) { continue; }
        if (LandAuraBonus(state, p) > 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || d->params.tap_self_damage > 0 || d->params.enters_tapped_with_depletion > 0
            || d->params.storage_land || ManaProducedPerTap(*d) != 1) { continue; }
        const int c = colours(*d);
        // Dominated only by ONE host making every colour it makes (two hosts' union is not enough: a G/W dual spared
        // for a Forest host and a Plains host leaves one W where tapping a host would have left two).
        bool dominated = false;
        for (int h : host_cols) { if (c != 0 && (c & ~h) == 0) { dominated = true; break; } }
        if (!dominated) { continue; }
        spare[i] = 1;
        any_spare = true;
    }
    if (!any_spare) { return out; }
    for (std::size_t i = 0; i < state.battlefield.size(); ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != me || p.tapped || spare[i] != 0) { continue; }
        out.push_back(i);
    }
    return out;
}
}  // namespace upkeeppay
