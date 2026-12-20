#pragma once
// The rollout game cache's (E3, namespace rgc in TurnSolver.cpp) entry and STORE rule, split out so a unit test can
// pin the rule without the 140k-line TU (test/unit/test_rgc_widen.cpp).
//
// WIDEN ON STORE (DEFAULT ON since 2026-12-20; was the `_prgw` arm, measured 2026-11-25 and on Shades' E.8 screen).
// The cache used to keep the FIRST answer stored under a key for the whole game (`emplace`). A bounded pass
// (aspiration: "no win by W") stores a narrow no-win; a later, wider query for the same key misses (its cutoff is past
// the stored bound), re-runs, and its result was then DROPPED by emplace -- so the narrow entry shadowed every wider
// answer for the rest of the game. Shades s7715000 gi91: the sparse arm's T3 depth-1 pass re-ran 11,361 units and
// committed Liliana (win 6) where the live ladder's 2,653 units found Gauntlet (win 5). The leaf table
// (TranspositionTable::StoreNoWin) and the game line cache already let a wider refutation supersede; this aligns rgc.
// It is a cache-correctness fix (sound), not a lever: a win (cutoff-independent) or a no-win with a larger bound
// replaces the whole entry (its leaf grade and cost belong to that run); a stored win is never replaced; a narrower or
// equal no-win leaves the entry alone.
//
// MTG_RGC_WIDEN=0 restores the legacy first-store-stands rule (A/B only; the arm key `_xrgw` does the same per job,
// see rgc::WidenOn in TurnSolver.cpp).
#include "../core/EnvFlags.h"

#include <cstddef>

namespace rgc
{
    // cost: the work units the stored rollout spent from this key's state to its end (a start key: the whole rollout; a
    // turn-boundary key: its suffix). Data only -- no reader of the answer looks at it.
    struct E { int result; int bound; long long tb; long long life; bool win; long long cost; };

    // DEFAULT ON; MTG_RGC_WIDEN=0 restores the legacy rule (first store under a key stands for the game).
    inline bool WidenDefault() { static const bool v = EnvOn("MTG_RGC_WIDEN", true); return v; }

    enum class StoreResult { kInserted, kWidened, kKept, kFull };

    // Store `e` under `k`. With `widen`, an existing entry is replaced iff it is a no-win and `e` is a win or a no-win
    // with a larger bound (the replace is in place, so it is allowed even when the map is at `cap`); otherwise an
    // existing entry stands. A new key is refused once the map holds `cap` entries.
    template <class Map, class K>
    StoreResult Store(Map& m, const K& k, const E& e, std::size_t cap, bool widen)
    {
        if (widen)
        {
            const auto ex = m.find(k);
            if (ex != m.end())
            {
                if (!ex->second.win && (e.win || ex->second.bound < e.bound)) { ex->second = e; return StoreResult::kWidened; }
                return StoreResult::kKept;
            }
        }
        if (m.size() >= cap) { return StoreResult::kFull; }
        return m.emplace(k, e).second ? StoreResult::kInserted : StoreResult::kKept;
    }
}
