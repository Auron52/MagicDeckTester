// The shared plan-cache pool's per-worker floor (core/MemBudget.h, PoolFloorBytes / PoolExcess / PoolAdmits).
#include <doctest/doctest.h>
#include <vector>
#include "core/MemBudget.h"

using membudget::PoolAdmits;
using membudget::PoolExcess;
using membudget::PoolFloorBytes;
static constexpr long long MB = 1LL << 20;

TEST_CASE("plan pool floor: a quarter of an even share, at least 16 MB, at most half an even share")
{
    CHECK(PoolFloorBytes(1200 * MB, 12) == 25 * MB);
    CHECK(PoolFloorBytes(600 * MB, 12) == 16 * MB);    // the quarter (12.5 MB) is under the minimum
    CHECK(PoolFloorBytes(240 * MB, 12) == 10 * MB);    // half an even share caps the minimum
    CHECK(PoolFloorBytes(0, 12) == 0);                 // unbounded pool: no floor
}

TEST_CASE("plan pool floor: a full shared part never refuses a worker inside its floor")
{
    const long long budget = 600 * MB, workers = 12, floor = PoolFloorBytes(budget, workers);
    const long long full = budget - workers * floor;
    CHECK(PoolAdmits(0, 13 * MB, full, budget, floor, workers));
    CHECK(PoolAdmits(3 * MB, 13 * MB, full, budget, floor, workers));
    CHECK_FALSE(PoolAdmits(3 * MB, 14 * MB, full, budget, floor, workers));   // 1 MB past the floor, no shared room
    CHECK_FALSE(PoolAdmits(200 * MB, 1, full, budget, floor, workers));       // the hog gets nothing more
}

TEST_CASE("plan pool floor: the sum of all holdings never passes the budget")
{
    const long long budget = 600 * MB, workers = 12, floor = PoolFloorBytes(budget, workers);
    std::vector<long long> held(static_cast<std::size_t>(workers), 0);
    long long shared = 0, refused = 0;
    // Worker 0 asks first and most; the others follow.
    for (int round = 0; round < 400; ++round)
    {
        for (std::size_t w = 0; w < held.size(); ++w)
        {
            const long long add = (w == 0 ? 7 : 1) * MB;
            if (!PoolAdmits(held[w], add, shared, budget, floor, workers)) { ++refused; continue; }
            shared += PoolExcess(held[w] + add, floor) - PoolExcess(held[w], floor);
            held[w] += add;
        }
    }
    long long sum = 0;
    for (const long long h : held) { sum += h; CHECK(h >= floor); }
    CHECK(sum <= budget);
    CHECK(refused > 0);
}

TEST_CASE("plan pool floor: a floor of 0 is the plain first-come pool")
{
    CHECK(PoolAdmits(40 * MB, 10 * MB, 90 * MB, 100 * MB, 0, 12));
    CHECK_FALSE(PoolAdmits(0, 11 * MB, 90 * MB, 100 * MB, 0, 12));
}
