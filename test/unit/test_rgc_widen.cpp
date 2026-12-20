// The rollout game cache's widen-on-store rule (src/ai/RolloutGameCacheStore.h; default ON 2026-12-20, was the
// `_prgw` arm). Under the legacy rule (MTG_RGC_WIDEN=0) the first answer stored under a key stood for the game, so a
// bounded pass's narrow "no win by W" shadowed every later wider answer: the first case below FAILS with
// MTG_RGC_WIDEN=0 (run `MTG_RGC_WIDEN=0 build/Release/mtg-test -tc="rgc*"` to see the old behaviour).
#include <doctest/doctest.h>

#include "ai/RolloutGameCacheStore.h"

#include <unordered_map>

namespace
{
rgc::E NoWin(int bound, long long cost) { return rgc::E{ 9, bound, 100 + bound, 20, false, cost }; }
rgc::E Win(int turn, long long cost)    { return rgc::E{ turn, turn, 0, 0, true, cost }; }
}

TEST_CASE("rgc: a narrow no-win is WIDENED by a later wider no-win store")
{
    std::unordered_map<int, rgc::E> m;
    const bool widen = rgc::WidenDefault();
    // A bounded (aspiration) pass proves only "no win by T4" ...
    CHECK(rgc::Store(m, 7, NoWin(4, 300), 16, widen) == rgc::StoreResult::kInserted);
    // ... the later unbounded query for the same key misses (cutoff 8 > bound 4), re-runs, and proves "no win by T8".
    rgc::Store(m, 7, NoWin(8, 11361), 16, widen);
    REQUIRE(m.count(7) == 1);
    CHECK(m.at(7).bound == 8);            // legacy: 4 -- the wider answer was dropped and every later T5..T8 query missed
    CHECK(m.at(7).cost == 11361);         // the whole entry is the wider run's (its leaf grade and cost)
    CHECK(m.at(7).tb == 108);
}

TEST_CASE("rgc: a stored no-win is replaced by a win; a stored win is never replaced")
{
    std::unordered_map<int, rgc::E> m;
    const bool widen = rgc::WidenDefault();
    rgc::Store(m, 1, NoWin(5, 10), 16, widen);
    rgc::Store(m, 1, Win(6, 20), 16, widen);
    REQUIRE(m.count(1) == 1);
    if (widen) { CHECK(m.at(1).win); CHECK(m.at(1).result == 6); }
    // A win is cutoff-independent: no later answer, win or no-win, displaces it.
    rgc::Store(m, 2, Win(6, 20), 16, widen);
    CHECK(rgc::Store(m, 2, Win(5, 30), 16, widen) == rgc::StoreResult::kKept);
    CHECK(rgc::Store(m, 2, NoWin(8, 40), 16, widen) == rgc::StoreResult::kKept);
    CHECK(m.at(2).result == 6);
    CHECK(m.at(2).cost == 20);
}

TEST_CASE("rgc: a narrower or equal no-win leaves the wider entry alone")
{
    std::unordered_map<int, rgc::E> m;
    const bool widen = rgc::WidenDefault();
    rgc::Store(m, 3, NoWin(7, 50), 16, widen);
    CHECK(rgc::Store(m, 3, NoWin(4, 60), 16, widen) == rgc::StoreResult::kKept);
    CHECK(rgc::Store(m, 3, NoWin(7, 70), 16, widen) == rgc::StoreResult::kKept);
    CHECK(m.at(3).bound == 7);
    CHECK(m.at(3).cost == 50);
}

TEST_CASE("rgc: the cap refuses a NEW key but not an in-place widen")
{
    std::unordered_map<int, rgc::E> m;
    const bool widen = rgc::WidenDefault();
    CHECK(rgc::Store(m, 1, NoWin(3, 1), 2, widen) == rgc::StoreResult::kInserted);
    CHECK(rgc::Store(m, 2, NoWin(3, 1), 2, widen) == rgc::StoreResult::kInserted);
    CHECK(rgc::Store(m, 3, NoWin(3, 1), 2, widen) == rgc::StoreResult::kFull);
    CHECK(m.count(3) == 0);
    if (widen) { CHECK(rgc::Store(m, 1, NoWin(8, 2), 2, widen) == rgc::StoreResult::kWidened); CHECK(m.at(1).bound == 8); }
}
