// s10fix-cyclone (set10 review, 2026-12-31; logs/duel/s10fix-cyclone.md).
//   item 1 (the end-of-turn crack over known-order samples) was REPLACED by s10fix-cyc2 item 1 (the USER's crack rule,
//           its known-top exception a heuristic: test_s10fix_cyc2.cpp); its evaluator and tests were deleted.
//   item 2: a vote candidate whose root plan dropped a declared cast is not played while a clean candidate exists
//           (AIEngine.cpp NC-K vote; nck::DroppingFilter; MTG_NCK_DROPPING_NOT_PLAYED, DEFAULT ON).
#include <doctest/doctest.h>

#include "ai/NcK.h"

#include <vector>

TEST_CASE("s10fix-cyclone item 2: a dropping vote candidate is not played while a clean one exists")
{
    CHECK(nck::DroppingFilter({ 1, 0, 0 }) == std::vector<std::size_t>{ 1, 2 });
    CHECK(nck::DroppingFilter({ 0, 1, 0, 1 }) == std::vector<std::size_t>{ 0, 2 });
    CHECK(nck::DroppingFilter({ 1, 1 }) == std::vector<std::size_t>{ 0, 1 });   // nothing clean: unchanged
    CHECK(nck::DroppingFilter({ 0 }) == std::vector<std::size_t>{ 0 });
    CHECK(nck::DroppingFilter({}).empty());
}
