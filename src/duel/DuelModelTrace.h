#pragma once
// spd-model (docs/design/duel-spd-model.md section 5): THE MODEL-DATA TRACE (MTG_DUEL_MODEL_TRACE=1, LOG ONLY, default
// off). The offline models of that doc (world-agreement predictor for the adaptive futures, stage-2 order, the
// "obvious decision" gate) were fitted on replay traces that lack two things: the COST of each world (its own search plus
// the forecast games it read, by kind) and a cheap machine-readable identity of each world's proposal. This trace prints,
// per real NC-K root decision of a duel side (sequential worlds; the viewer's parallel lanes are not traced):
//   [mdl-w]   job= T= pre= k= units= cpu_ms= fc_ms= fc_g= fc_u= win= depth= key=<16 hex>   one per world's own search
//   [mdl-dec] job= T= pre= K= voted= played=<16 hex> cells= s2_units= s2_cpu_ms=             one per decision
// `key` is the FNV-1a hash of the world's nck::RootKey ("<none>" = no win), `played` the played plan's key hash, so the
// agreement of worlds and the pick join without parsing the replay's prose. Counting and printing change no game (the
// trace reads the same per-thread accumulators as [duel-dcost]; nothing reads them back).
#include <cstdint>
#include <cstdio>
#include <string>

#include "../core/EnvFlags.h"
#include "DuelSpeed.h"

namespace duelmodel
{
inline bool TraceOn()
{
    static const bool on = EnvOn("MTG_DUEL_MODEL_TRACE");
    return on;
}

// FNV-1a 64 of a root key: stable across platforms and runs (no std::hash).
inline std::uint64_t KeyHash(const std::string& s)
{
    std::uint64_t h = 14695981039346656037ull;
    for (unsigned char c : s)
    {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

// A snapshot of the deciding thread's counters: work units, thread CPU, and the forecast games booked to it (all kinds).
struct Snap
{
    long long units = 0;
    long long cpu_us = 0;
    long long fc_us = 0;
    long long fc_games = 0;
    long long fc_units = 0;
};

inline Snap Take(long long units_now, long long cpu_us_now, const duelcost::Acc& acc)
{
    Snap s;
    s.units = units_now;
    s.cpu_us = cpu_us_now;
    for (int k = 0; k < duelcost::kKinds; ++k)
    {
        s.fc_us += acc.cpu_us[k].load(std::memory_order_relaxed);
        s.fc_games += acc.games[k].load(std::memory_order_relaxed);
        s.fc_units += acc.units[k].load(std::memory_order_relaxed);
    }
    return s;
}

inline Snap Delta(const Snap& a, const Snap& b)   // b - a
{
    Snap d;
    d.units = b.units - a.units;
    d.cpu_us = b.cpu_us - a.cpu_us;
    d.fc_us = b.fc_us - a.fc_us;
    d.fc_games = b.fc_games - a.fc_games;
    d.fc_units = b.fc_units - a.fc_units;
    return d;
}

inline std::string Hex16(std::uint64_t h)
{
    char buf[17];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(h));
    return std::string(buf);
}

// Pure formatters (unit-tested): the two line shapes above, without the trailing newline.
inline std::string WorldLine(const char* job, int turn, bool pre, int k, const Snap& d, int win_turn, int depth,
                             const std::string& key)
{
    char buf[512];
    std::snprintf(buf, sizeof buf,
                  "[mdl-w] job=%s T%d pre=%d k=%d units=%lld cpu_ms=%lld fc_ms=%lld fc_g=%lld fc_u=%lld win=%d depth=%d key=%s",
                  job != nullptr ? job : "-", turn, pre ? 1 : 0, k, d.units, d.cpu_us / 1000, d.fc_us / 1000, d.fc_games,
                  d.fc_units, win_turn, depth, Hex16(KeyHash(key)).c_str());
    return std::string(buf);
}

inline std::string DecisionLine(const char* job, int turn, bool pre, int K, bool voted, const std::string& played_key,
                                long long cells, const Snap& s2)
{
    char buf[512];
    std::snprintf(buf, sizeof buf,
                  "[mdl-dec] job=%s T%d pre=%d K=%d voted=%d played=%s cells=%lld s2_units=%lld s2_cpu_ms=%lld "
                  "s2_fc_ms=%lld s2_fc_g=%lld",
                  job != nullptr ? job : "-", turn, pre ? 1 : 0, K, voted ? 1 : 0, Hex16(KeyHash(played_key)).c_str(),
                  cells, s2.units, s2.cpu_us / 1000, s2.fc_us / 1000, s2.fc_games);
    return std::string(buf);
}

// The decision's start (set by AIEngine::TakeTurn when the trace is on, before world 0's search): world 0's cost is the
// span from here to the vote's entry.
inline thread_local Snap t_dec0;
inline thread_local bool t_dec0_set = false;
}   // namespace duelmodel
