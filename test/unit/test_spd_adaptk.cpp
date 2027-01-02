// spd-adaptk (docs/design/duel-spd-adaptk.md): SCALING FUTURES -- the NC-K vote's early stop below the side's K.
//
// USER (2027-01-02): "So if we test some number of futures (4? 6?) and they generally agree maybe we don't need to do more
// futures. But if they disagree then we scale it up to ensure that we aren't led astray by an outlier."
//
// These pin the pure rules in src/ai/NcK.h (nck::EarlyStart / EarlyAgree / EarlyDistinct / EarlyVoteReliable /
// EarlyNextK) and the defaults (MTG_NCK_EARLY and MTG_NCK_EARLY_VOTE OFF, the idle guard ON, K0 = 4): with the levers off
// the vote is byte-identical (the adaptive loop's step is EarlyNextK(K, 0, cap, step) == min(cap, K + step)).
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

TEST_CASE("spd-adaptk: the levers' defaults (early stop and prefix vote OFF, idle guard ON, K0 = 4)")
{
    heurarm::t_arm = heurarm::Unset();
    CHECK_FALSE(nck::EarlyOn());
    CHECK_FALSE(nck::EarlyVoteOn());
    CHECK(nck::EarlyIdleGuardOn());
    CHECK(nck::EarlyK0() == 4);
    // The per-job slots exist and name the env vars (one pooled batch carries every arm).
    CHECK(std::string(heurarm::Name(heurarm::NCK_EARLY)) == "MTG_NCK_EARLY");
    CHECK(std::string(heurarm::Name(heurarm::NCK_EARLY_VOTE)) == "MTG_NCK_EARLY_VOTE");
    CHECK(std::string(heurarm::Name(heurarm::NCK_EARLY_K6)) == "MTG_NCK_EARLY_K6");
    heurarm::t_arm[static_cast<std::size_t>(heurarm::NCK_EARLY)] = 1;
    CHECK(nck::EarlyOn());
    heurarm::t_arm[static_cast<std::size_t>(heurarm::NCK_EARLY_K6)] = 1;   // the K0 = 6 arm of a pooled A/B
    CHECK(nck::EarlyK0() == 6);
    heurarm::t_arm = heurarm::Unset();
    CHECK(nck::EarlyK0() == 4);
}

TEST_CASE("spd-adaptk: EarlyStart clamps K0 to [2, K] and never starts below 2 worlds")
{
    CHECK(nck::EarlyStart(8, 4) == 4);
    CHECK(nck::EarlyStart(8, 6) == 6);
    CHECK(nck::EarlyStart(8, 8) == 8);     // K0 = K: no early stop
    CHECK(nck::EarlyStart(8, 12) == 8);    // never above K (the floor)
    CHECK(nck::EarlyStart(8, 1) == 2);
    CHECK(nck::EarlyStart(8, 0) == 2);
    CHECK(nck::EarlyStart(2, 4) == 2);     // K <= 2: nothing to save
    CHECK(nck::EarlyStart(1, 4) == 1);
    CHECK(nck::EarlyStart(12, 4) == 4);
}

TEST_CASE("spd-adaptk: EarlyAgree needs every prefix world to find a win with ONE plan")
{
    const std::vector<std::string> same = { "A", "A", "A", "A", "B", "B", "B", "B" };
    const std::vector<int> wins = { 6, 7, 6, 8, 6, 7, 6, 8 };
    CHECK(nck::EarlyAgree(same, wins, kMax, 4));         // worlds 0..3 agree; 4..7 are never read
    CHECK_FALSE(nck::EarlyAgree(same, wins, kMax, 5));   // world 4 dissents
    CHECK_FALSE(nck::EarlyAgree(same, wins, kMax, 8));
    // A world that found no win does not abstain at K0 (with so few worlds it is evidence of disagreement).
    {
        const std::vector<std::string> own = { "A", "<none>", "A", "A" };
        const std::vector<int> wt = { 6, NW, 6, 6 };
        CHECK_FALSE(nck::EarlyAgree(own, wt, kMax, 4));
    }
    // A proposal whose own line wins past max_turns is not a win.
    {
        const std::vector<std::string> own = { "A", "A", "A", "A" };
        const std::vector<int> wt = { 6, 6, NW, 6 };
        CHECK_FALSE(nck::EarlyAgree(own, wt, kMax, 4));
    }
    // World 0 itself found no win: never an agreement (the K = 8 route handles the lone / no-win cases).
    {
        const std::vector<std::string> own = { "<none>", "<none>", "<none>", "<none>" };
        const std::vector<int> wt = { NW, NW, NW, NW };
        CHECK_FALSE(nck::EarlyAgree(own, wt, kMax, 4));
    }
    // Too few worlds recorded: false, never an out-of-range read.
    CHECK_FALSE(nck::EarlyAgree({ "A", "A" }, { 6, 6 }, kMax, 4));
    CHECK_FALSE(nck::EarlyAgree(same, wins, kMax, 0));
}

TEST_CASE("spd-adaptk: the PREFIX PROPERTY -- the early decision reads only worlds < K0")
{
    // Whatever worlds K0..K-1 hold (they are not searched when the early stop fires), the early verdict is the same:
    // world k depends on k alone, so the first K0 worlds of a K-world decision are the K0 worlds of the early one.
    const std::vector<std::string> head = { "A", "A", "A", "A" };
    const std::vector<int> head_wt = { 5, 6, 5, 7 };
    const std::vector<std::vector<std::string>> tails = { { "A", "A", "A", "A" }, { "B", "<none>", "C", "A" },
                                                          { "<none>", "<none>", "<none>", "<none>" } };
    for (const auto& tail : tails)
    {
        std::vector<std::string> own = head;
        own.insert(own.end(), tail.begin(), tail.end());
        std::vector<int> wt = head_wt;
        for (const std::string& t : tail) { wt.push_back(t == "<none>" ? NW : 6); }
        CHECK(nck::EarlyAgree(own, wt, kMax, 4) == nck::EarlyAgree(head, head_wt, kMax, 4));
        CHECK(nck::EarlyDistinct(own, 4) == nck::EarlyDistinct(head, 4));
    }
}

TEST_CASE("spd-adaptk: EarlyDistinct counts the prefix's distinct proposals, no-win worlds excluded")
{
    CHECK(nck::EarlyDistinct({ "A", "A", "A", "A" }, 4) == 1);
    CHECK(nck::EarlyDistinct({ "A", "B", "A", "<none>" }, 4) == 2);
    CHECK(nck::EarlyDistinct({ "<none>", "<none>", "<none>", "<none>" }, 4) == 0);
    CHECK(nck::EarlyDistinct({ "A", "<none>", "<none>", "<none>", "B" }, 4) == 1);   // world 4 is outside the prefix
    CHECK(nck::EarlyDistinct({ "A", "B" }, 4) == 2);                                 // fewer worlds than k0: safe
}

TEST_CASE("spd-adaptk: EarlyVoteReliable -- a same-worlds rival is unresolved; otherwise the paired test")
{
    const double a = 0.20;
    // 4 worlds. Leader wins all 4, the rival 2 of them (b = 2, c = 0: P = 0.125 < 0.20): reliable.
    {
        const std::vector<std::vector<int>> v = { { 5, 6, 5, 6 }, { 5, NW, 5, NW } };
        CHECK(nck::EarlyVoteReliable(v, { 1, 1 }, kMax, a));
    }
    // b = 1, c = 0 (P = 0.25): not reliable -> escalate to the floor.
    {
        const std::vector<std::vector<int>> v = { { 5, 6, 5, 6 }, { 5, 6, 5, NW } };
        CHECK_FALSE(nck::EarlyVoteReliable(v, { 1, 1 }, kMax, a));
    }
    // The SAME won worlds (only win turns differ): unresolved at K0 (the K >= 8 test would ignore this rival).
    {
        const std::vector<std::vector<int>> v = { { 5, 5, 5, 5 }, { 6, 6, 6, 6 } };
        CHECK_FALSE(nck::EarlyVoteReliable(v, { 1, 1 }, kMax, a));
        CHECK_FALSE(nck::HasContenderPaired(v, { 1, 1 }, kMax, a));   // the difference from the escalation test
    }
    // Both win NO world on the prefix (the split-sample failure: pass vs a cantrip, 0/4 each): unresolved.
    {
        const std::vector<std::vector<int>> v = { { NW, NW, NW, NW }, { NW, NW, NW, NW } };
        CHECK_FALSE(nck::EarlyVoteReliable(v, { 1, 1 }, kMax, a));
    }
    // A rival that is not kept (absent somewhere, or bounded) is not read.
    {
        const std::vector<std::vector<int>> v = { { 5, 6, 5, 6 }, { 5, 6, 5, 6 } };
        CHECK(nck::EarlyVoteReliable(v, { 1, 0 }, kMax, a));
    }
    // No kept candidate: not reliable (nothing to stop on).
    {
        const std::vector<std::vector<int>> v = { { 5, 6, 5, 6 } };
        CHECK_FALSE(nck::EarlyVoteReliable(v, { 0 }, kMax, a));
    }
    // Three candidates: every rival must be resolved.
    {
        const std::vector<std::vector<int>> v = { { 5, 6, 5, 6 }, { 5, NW, 5, NW }, { 5, 6, NW, 6 } };
        CHECK_FALSE(nck::EarlyVoteReliable(v, { 1, 1, 1 }, kMax, a));   // the third is 1-0 behind: P = 0.25
        CHECK(nck::EarlyVoteReliable(v, { 1, 1, 0 }, kMax, a));
    }
    // Deterministic: the same cells give the same verdict.
    {
        const std::vector<std::vector<int>> v = { { 5, 6, 5, 6 }, { 5, NW, 5, NW } };
        const bool r1 = nck::EarlyVoteReliable(v, { 1, 1 }, kMax, a), r2 = nck::EarlyVoteReliable(v, { 1, 1 }, kMax, a);
        CHECK(r1 == r2);
    }
}

TEST_CASE("spd-adaptk: EarlyNextK -- below the floor jump to it at once; above it the adaptive step to the cap")
{
    // The ladder with the levers: 4 -> 8 (the floor) -> 12 -> 16 (cap 16, step 4).
    CHECK(nck::EarlyNextK(4, 8, 16, 4) == 8);
    CHECK(nck::EarlyNextK(6, 8, 16, 4) == 8);
    CHECK(nck::EarlyNextK(8, 8, 16, 4) == 12);
    CHECK(nck::EarlyNextK(12, 8, 16, 4) == 16);
    CHECK(nck::EarlyNextK(16, 8, 16, 4) == 16);   // at the cap: no further world
    CHECK(nck::EarlyNextK(8, 8, 12, 4) == 12);
    CHECK(nck::EarlyNextK(10, 8, 12, 4) == 12);   // a partial last step stops at the cap
    // Lever off (floor 0): identical to the adaptive loop's old step, min(cap, K + step), for every K < cap.
    for (int k = 1; k < 16; ++k)
    {
        for (int step = 1; step <= 8; ++step)
        {
            CHECK(nck::EarlyNextK(k, 0, 16, step) == std::min(16, k + step));
        }
    }
    // Never fewer worlds than it has (lossless reuse: nothing is dropped, only added).
    CHECK(nck::EarlyNextK(9, 8, 8, 4) == 9);
    CHECK(nck::EarlyNextK(5, 8, 6, 4) == 8);   // the floor beats a cap below it: a disagreement always restores K
}
