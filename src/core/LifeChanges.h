#pragma once
#include "GameState.h"
#include "cards/CardDatabase.h"
#include <cstdint>

// Arithmetic only. Event callers retain damage, replacement, watcher and SBA timing.
// In particular, a life lock does not prevent damage or suppress its other results.
namespace lifechange
{
struct LockSnapshot
{
    std::uint8_t mask = 0;
    bool Locked(int player) const { return (mask & (1u << player)) != 0; }
};

inline bool LockedNow(const GameState& state, int player)
{
    for (const Permanent& p : state.battlefield)
    {
        // Mana-ability sacrifices are logically paid before their deferred zone commit.
        // A merely reserved additional-cost victim has not set this marker and stays live.
        if (p.controller_index != player || p.def_absent || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.controller_life_cant_change) { return true; }
    }
    return false;
}

// One simultaneous event may outlive a permanent it destroys. Its player-life
// result uses this snapshot; a later event queries the resulting live board.
inline LockSnapshot Snapshot(const GameState& state)
{
    LockSnapshot out;
    for (const Permanent& p : state.battlefield)
    {
        if (p.def_absent || p.pay_sac_eaten || p.controller_index < 0
            || p.controller_index >= static_cast<int>(state.players.size())) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.controller_life_cant_change)
        { out.mask |= static_cast<std::uint8_t>(1u << p.controller_index); }
    }
    return out;
}

inline bool CanPay(const GameState& state, int player, int amount)
{
    return amount == 0 || (amount > 0 && state.players[player].life >= amount
        && !LockedNow(state, player));
}

// Callers preflight a complete legal cost order before committing any component,
// then recheck the live board at this payment step. Other components may have
// removed a lock source first; this primitive does not plan or roll back those costs.
inline bool PayNoEvents(GameState& state, int player, int amount)
{
    if (!CanPay(state, player, amount)) { return false; }
    state.players[player].life -= amount;
    return true;
}

// Return the actual signed life change. Damage callers must keep damage dealt
// separately; loss/gain watchers consume this delta at their existing event boundary.
inline int ChangeNoEvents(GameState& state, int player, int delta,
                          const LockSnapshot* simultaneous = nullptr)
{
    if (delta == 0 || (simultaneous != nullptr ? simultaneous->Locked(player) : LockedNow(state, player)))
    { return 0; }
    state.players[player].life += delta;
    return delta;
}

// Lock only; exchange callers also preflight gain restrictions and the other side.
inline bool CanSet(const GameState& state, int player, int total)
{ return total == state.players[player].life || !LockedNow(state, player); }

inline bool SetNoEvents(GameState& state, int player, int total)
{
    if (!CanSet(state, player, total)) { return false; }
    state.players[player].life = total;
    return true;
}
} // namespace lifechange
