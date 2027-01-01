#pragma once
// duel-prunes (logs/duel/duel-prunes.md): process-wide counters of the duel's sound folds, for measurement only. Nothing
// in play reads them. Printed once at process exit as one `[duel-prune-stats]` stderr line when MTG_DUEL_PRUNE_STATS=1
// (DIAGNOSTIC, default off; log only).
#include <atomic>
#include <cstdio>
#include "core/EnvFlags.h"

namespace duelprune
{
struct Counters
{
    std::atomic<long long> block_one{ 0 };     // item 3: block searches answered without scoring (one declaration)
    std::atomic<long long> wave_twin{ 0 };     // item 2: Wave exile subsets folded as permuted duplicates
    std::atomic<long long> add_trunc{ 0 };     // item 1: addition set games played for fewer rounds (rounds saved)
    std::atomic<long long> add_resume{ 0 };    // s12fix-cf: addition set games resumed from their parent's snapshot
    std::atomic<long long> add_resume_rounds{ 0 };   // ... and the rounds those resumes did not replay
    ~Counters()
    {
        if (!EnvOn("MTG_DUEL_PRUNE_STATS")) { return; }
        std::fprintf(stderr, "[duel-prune-stats] block_one=%lld wave_twin=%lld add_trunc_rounds=%lld add_resume=%lld "
                     "add_resume_rounds=%lld\n", block_one.load(), wave_twin.load(), add_trunc.load(), add_resume.load(),
                     add_resume_rounds.load());
    }
};
inline Counters& Stats()
{
    static Counters c;
    return c;
}
}  // namespace duelprune
