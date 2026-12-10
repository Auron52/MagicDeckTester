#pragma once
#include "GameState.h"
#include "LifeChanges.h"
#include "cards/CardDatabase.h"
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

// Narrow preparation/commit primitive for the player-gain results of one delayed
// damage event. This does not resolve triggers or select a replacement order.
namespace delayedgain
{
struct Result
{
    int gain = 0;
    int loss = 0;
    bool operator==(const Result&) const = default;
};
struct Prepared
{
    int player = 0;
    lifechange::LockSnapshot life;
    std::vector<Result> choices;
};
// These events are returned to the caller, not fired during immediate damage
// results. The caller must first finish the simultaneous event and its life SBA.
// This record is not a snapshot of every eligible triggered ability's source.
struct Deferred
{
    int player = 0;
    int gain = 0;
    int loss = 0;
};

inline Prepared Prepare(const GameState& s, int player, int amount,
                        const lifechange::LockSnapshot* simultaneous_life = nullptr)
{
    if (player < 0 || player > 1) { throw std::logic_error("invalid delayed-gain player"); }
    Prepared prepared;
    prepared.player = player;
    prepared.life = simultaneous_life != nullptr ? *simultaneous_life : lifechange::Snapshot(s);
    bool blocked = amount <= 0 || prepared.life.Locked(player)
        || s.players_cant_gain_life_this_turn || ((s.cant_gain_life_rest_of_game_mask >> player) & 1u) != 0;
    bool remedy = false;
    // Numeric replacements with equal kind/value are indistinguishable here:
    // they only transform this amount, consume themselves once and change no
    // other game state. Count every instance, using an uncapped owned sequence.
    std::map<std::pair<int, int>, std::size_t> grouped;
    for (const Permanent& p : s.battlefield)
    {
        if (p.def_absent || p.pay_sac_eaten) { continue; }
        const auto* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        const CardParams& q = d->params;
        blocked |= q.static_players_cant_gain_life;
        if (p.controller_index == player)
        {
            if (q.lifegain_plus > 0) { ++grouped[{0, q.lifegain_plus}]; }
            if (q.lifegain_multiplier > 1) { ++grouped[{1, q.lifegain_multiplier}]; }
        }
        else if (p.controller_index == 1 - player) { remedy |= q.lifegain_to_loss; }
    }
    // CR 614.17 / Emperion: an impossible gain is not replaced into a loss.
    if (blocked) { prepared.choices.push_back({}); return prepared; }

    struct Effect { int kind; int value; };
    std::vector<Effect> effects;
    std::vector<std::size_t> initial;
    for (const auto& [kind_value, count] : grouped)
    { effects.push_back({kind_value.first, kind_value.second}); initial.push_back(count); }
    using Position = std::pair<int, std::vector<std::size_t>>;
    std::vector<Position> pending{{amount, initial}};
    std::set<Position> visited;
    std::set<std::pair<int, int>> results;
    while (!pending.empty())
    {
        Position position = std::move(pending.back()); pending.pop_back();
        if (!visited.insert(position).second) { continue; }
        const int current = position.first;
        const auto& remaining = position.second;
        // A Remedy may be applied before any remaining gain replacements. Once
        // it changes gain into loss, the remaining gain replacements no longer
        // apply. Multiple Remedies therefore have the same numeric result.
        if (remedy) { results.emplace(0, current); }
        bool any = false;
        for (std::size_t i = 0; i < effects.size(); ++i)
        {
            if (remaining[i] == 0) { continue; }
            any = true;
            const Effect& effect = effects[i];
            const long long next = effect.kind == 0 ? static_cast<long long>(current) + effect.value
                : static_cast<long long>(current) * effect.value;
            // Life/amounts are ints throughout this engine. Report an arithmetic
            // representation failure; do not silently cap or discard legal orders.
            if (next > std::numeric_limits<int>::max())
            { throw std::overflow_error("delayed-gain result exceeds engine life representation"); }
            Position child{static_cast<int>(next), remaining};
            --child.second[i]; pending.push_back(std::move(child));
        }
        if (!any && !remedy) { results.emplace(current, 0); }
    }
    for (const auto& [gain, loss] : results) { prepared.choices.push_back({gain, loss}); }
    return prepared;
}

// No default argument: the caller supplies a searched/viewer result index, or0
// only when Prepare proved that every applicable order gives the same result.
// No callback may intervene between the event's preparation and this commit.
inline Deferred Commit(GameState& s, const Prepared& prepared, std::size_t chosen_result)
{
    if (prepared.player < 0 || prepared.player > 1 || chosen_result >= prepared.choices.size())
    { throw std::logic_error("unbound or stale delayed-gain replacement result"); }
    const Result result = prepared.choices[chosen_result];
    if (result.gain < 0 || result.loss < 0 || (result.gain != 0 && result.loss != 0))
    { throw std::logic_error("invalid delayed-gain result"); }
    const int delta = result.gain - result.loss;
    const long long final_life = static_cast<long long>(s.players[prepared.player].life) + delta;
    const long long gained = static_cast<long long>(s.players[prepared.player].life_gained_this_turn) + result.gain;
    if (final_life > std::numeric_limits<int>::max() || final_life < std::numeric_limits<int>::min()
        || gained > std::numeric_limits<int>::max())
    { throw std::overflow_error("delayed-gain commit exceeds engine life representation"); }
    const int actual = lifechange::ChangeNoEvents(s, prepared.player, delta, &prepared.life);
    Deferred deferred{prepared.player, actual > 0 ? actual : 0, actual < 0 ? -actual : 0};
    s.players[prepared.player].life_gained_this_turn += deferred.gain;
    if (deferred.loss > 0 && prepared.player != s.active_player_index)
    { s.opponent_lost_life_this_turn = true; }
    return deferred;
}
} // namespace delayedgain
