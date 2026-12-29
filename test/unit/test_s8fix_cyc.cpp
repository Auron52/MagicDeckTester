// set8 review fixes, group `cyc` (logs/duel/s8fix-cyc.md). Item 1's executor test lives in test_cyclone_phase3.cpp
// (it needs that file's Cyclone fixtures); this file holds the pure helpers.
#include <doctest/doctest.h>

#include <unordered_set>

bool DedupCleanRepTakesForTest(std::unordered_set<int>& keys, int key, bool repeat_dropped);   // TurnSolver.cpp

TEST_CASE("s8fix-cyc item 3: the honest representative of a post-apply state")
{
    // Key 7's kept candidate dropped a declared cast (an unpayable Seething Song); key 9's did not.
    std::unordered_set<int> drop_rep{7};
    // A repeat of 9 is an ordinary duplicate: skipped.
    CHECK_FALSE(DedupCleanRepTakesForTest(drop_rep, 9, false));
    // A repeat of 7 that ALSO dropped a cast is no better a representative: skipped.
    CHECK_FALSE(DedupCleanRepTakesForTest(drop_rep, 7, true));
    CHECK(drop_rep.count(7) == 1);
    // A clean repeat of 7 is scored (so MTG_DROPPED_LOSES_TIE can hand it the exact tie) -- once per key.
    CHECK(DedupCleanRepTakesForTest(drop_rep, 7, false));
    CHECK(drop_rep.empty());
    CHECK_FALSE(DedupCleanRepTakesForTest(drop_rep, 7, false));
}
