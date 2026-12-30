#include <doctest/doctest.h>
#include "ai/TurnSolver.h"
TEST_CASE("Legend keep storage: direct families match eager order, capacities and prices")
{
    for (int variant = 0; variant < 64; ++variant)
    {
        CAPTURE(variant);
        CHECK(TurnSolver::LegendKeepStorageMatchesForTest(variant));
    }
}
