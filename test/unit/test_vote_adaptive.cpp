// THE ADAPTIVE VOTE (src/ai/NcK.h "THE ADAPTIVE VOTE"; logs/duel/vote-adaptive.md). Three DEFAULT OFF levers on the NC-K
// vote's structure; these tests pin their pure decision rules and their defaults.
//
//   * MTG_NCK_SUPERMAJ (USER item 13, 2026-12-31: "Okay, that seems to make sense."): K-1 of K worlds propose the same plan and
//     every other world found no win -> that plan, from its lowest world. A dissenter that FOUND a win blocks it; so does a
//     majority below K-1.
//   * MTG_NCK_COMPLETE_GATE (item 14): a completeness round runs only while no fully scored candidate wins every world.
//   * MTG_NCK_ADAPT_K (item 14: "Even if we want to do 16 futures some of the time we could only do that when we can't come to a
//     reliable consensus"): more worlds only while a rival is within the margin of the leader on worlds won AND wins a
//     different set of worlds; never fewer than K worlds; the forecasts prepared cover the ceiling only while the lever is on.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/NcK.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
constexpr int kMax = 15;       // max_turns of the duel
constexpr int NW = kMax + 1;   // a no-win cell
}   // namespace

TEST_CASE("vote-adaptive: the super-majority needs K-1 agreeing worlds and no win anywhere else")
{
    const std::string X = "land=Forest + 0:Llanowar Elves", Y = "land=Forest";
    // 7 of 8 propose X, world 0 found no line (the `lone` vote today): X, from world 1.
    {
        const std::vector<std::string> own = { "<none>", X, X, X, X, X, X, X };
        const std::vector<int> wt = { NW, 6, 7, 7, 6, 8, 7, 7 };
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 7) == 1);
    }
    // The dissenter returned a line, but past max_turns: still no win -> X, from world 0.
    {
        const std::vector<std::string> own = { X, X, X, Y, X, X, X, X };
        const std::vector<int> wt = { 6, 7, 7, NW, 6, 8, 7, 7 };
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 7) == 0);
    }
    // The dissenter FOUND a win with another plan: the vote decides (it may win that world and more).
    {
        const std::vector<std::string> own = { X, X, X, Y, X, X, X, X };
        const std::vector<int> wt = { 6, 7, 7, 5, 6, 8, 7, 7 };
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 7) == -1);
    }
    // Only 6 agree (two no-win worlds): below K-1, no shortcut.
    {
        const std::vector<std::string> own = { "<none>", X, X, "<none>", X, X, X, X };
        const std::vector<int> wt = { NW, 6, 7, NW, 6, 8, 7, 7 };
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 7) == -1);
    }
    // All 8 agree: the agreed plan from world 0 (the all-agree shortcut's answer).
    {
        const std::vector<std::string> own(8, X);
        const std::vector<int> wt(8, 7);
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 7) == 0);
    }
    // Every world found no win: no plan is proposed with a win, nothing to shortcut to.
    {
        const std::vector<std::string> own(8, "<none>");
        const std::vector<int> wt(8, NW);
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 7) == -1);
    }
    // The idle pass can be the agreed plan too ("do nothing more" is a plan like any other here).
    {
        const std::vector<std::string> own = { "<none>", "<pass>", "<pass>", "<pass>", "<pass>", "<pass>", "<pass>", "<pass>" };
        const std::vector<int> wt = { NW, 5, 5, 4, 4, 7, 6, 6 };
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 7) == 1);
    }
    // K = 12: 11 agree.
    {
        std::vector<std::string> own(12, X);
        std::vector<int> wt(12, 7);
        own[5] = "<none>"; wt[5] = NW;
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 11) == 0);
        own[6] = "<none>"; wt[6] = NW;
        CHECK(nck::SuperMajorityWorld(own, wt, kMax, 11) == -1);
    }
}

TEST_CASE("vote-adaptive: the completeness gate opens only while no kept candidate wins every world")
{
    std::vector<std::vector<int>> v = { { 6, 7, NW, 7 }, { 7, 7, 7, 8 }, { 5, 5, 5, 5 } };
    std::vector<char> keep = { 1, 1, 0 };   // candidate 2 wins everywhere but is not kept (bounded / unscored somewhere)
    CHECK(nck::BestWinsEveryWorld(v, keep, kMax));            // candidate 1 wins all four worlds: no round
    v[1][3] = NW;
    CHECK_FALSE(nck::BestWinsEveryWorld(v, keep, kMax));      // nobody kept wins all: a new plan could win more worlds
    keep[2] = 1;
    CHECK(nck::BestWinsEveryWorld(v, keep, kMax));
    // An absent cell (-1) is never a win.
    std::vector<std::vector<int>> a = { { 6, -1, 6, 6 } };
    CHECK_FALSE(nck::BestWinsEveryWorld(a, { 1 }, kMax));
}

TEST_CASE("vote-adaptive: a contender is a rival within the margin with a different set of won worlds")
{
    // Leader wins 3 of 4; rival wins 2, a different set: within margin 1 -> no reliable consensus.
    const std::vector<std::vector<int>> v = { { 6, 6, 6, NW }, { NW, 5, 5, NW }, { 8, 8, 8, NW } };
    const std::vector<char> all = { 1, 1, 1 };
    CHECK(nck::HasContender(v, all, kMax, 1));
    CHECK_FALSE(nck::HasContender(v, all, kMax, 0));   // margin 0: only rivals winning as many worlds count
    // A rival winning the very same worlds (only win turns differ) is not a contender: more worlds would not make it a
    // win-probability difference (candidate 2 above, and here).
    const std::vector<std::vector<int>> same = { { 6, 6, 6, NW }, { 8, 8, 8, NW } };
    CHECK_FALSE(nck::HasContender(same, { 1, 1 }, kMax, 1));
    // Same count, different set: a contender even at margin 0.
    const std::vector<std::vector<int>> swap = { { 6, 6, NW, 7 }, { 6, NW, 6, 7 } };
    CHECK(nck::HasContender(swap, { 1, 1 }, kMax, 0));
    // A rival two worlds behind is clearly behind at margin 1.
    const std::vector<std::vector<int>> far = { { 6, 6, 6, 6 }, { NW, NW, 5, 5 } };
    CHECK_FALSE(nck::HasContender(far, { 1, 1 }, kMax, 1));
    // An unkept rival is ignored; one kept candidate alone is a consensus.
    CHECK_FALSE(nck::HasContender(v, { 1, 0, 0 }, kMax, 1));
    CHECK_FALSE(nck::HasContender(v, { 0, 0, 0 }, kMax, 1));
}

TEST_CASE("vote-adaptive: never fewer than K worlds; the forecast count follows the lever; all three levers default OFF")
{
    // Defaults (no env, no job arm): every lever off, the forecast count is the side's K.
    const heurarm::Arm saved = heurarm::t_arm;
    const int saved_avail = nck::t_k_avail;
    heurarm::Clear();
    CHECK_FALSE(nck::SuperMajOn());
    CHECK_FALSE(nck::CompleteGateOn());
    CHECK_FALSE(nck::AdaptKOn());
    CHECK(nck::ForecastCount(8) == 8);
    CHECK(nck::ForecastCount(1) == 1);
    // The job arm turns the adaptive futures on: forecasts up to the ceiling (default 16), never below K.
    heurarm::t_arm[heurarm::NCK_ADAPT_K] = 1;
    CHECK(nck::AdaptKOn());
    CHECK(nck::ForecastCount(8) == nck::AdaptKMax());
    CHECK(nck::ForecastCount(8) >= 8);
    CHECK(nck::ForecastCount(1) == 1);   // a K = 1 side (goldfish, a model) never escalates
    // The cap: the ceiling, the forecasts made, 16; never below the base K.
    nck::t_k_avail = 12;
    CHECK(nck::AdaptCap(8) == std::min(12, nck::AdaptKMax()));
    nck::t_k_avail = 4;
    CHECK(nck::AdaptCap(8) == 8);
    nck::t_k_avail = 0;   // unset: the base K's own forecasts only
    CHECK(nck::AdaptCap(8) == 8);
    heurarm::t_arm[heurarm::NCK_SUPERMAJ] = 1;
    heurarm::t_arm[heurarm::NCK_COMPLETE_GATE] = 1;
    CHECK(nck::SuperMajOn());
    CHECK(nck::CompleteGateOn());
    heurarm::t_arm = saved;
    nck::t_k_avail = saved_avail;
    // The slots are named for manifest flags.
    CHECK(std::string(heurarm::Name(heurarm::NCK_SUPERMAJ)) == "MTG_NCK_SUPERMAJ");
    CHECK(std::string(heurarm::Name(heurarm::NCK_COMPLETE_GATE)) == "MTG_NCK_COMPLETE_GATE");
    CHECK(std::string(heurarm::Name(heurarm::NCK_ADAPT_K)) == "MTG_NCK_ADAPT_K");
}
