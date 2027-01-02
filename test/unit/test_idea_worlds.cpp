// idea-worlds (docs/design/duel-idea-worlds.md): the hidden-information model's two DEFAULT OFF levers.
//
//   * B, the ADAPTIVE FUTURES' PAIRED CLOSENESS TEST (MTG_NCK_ADAPT_PAIRED, src/ai/NcK.h nck::HasContenderPaired /
//     RivalPosterior / NoReliableConsensus) and its COST BOUND (MTG_NCK_ADAPT_COST_PCT, nck::AdaptStepAffordable). USER
//     (2026-12-31, item 14): "Even if we want to do 16 futures some of the time we could only do that when we can't come to
//     a reliable consensus."
//   * A, the UNSPENT-MANA evidence factor of the keep-conditioned sampler (MTG_DUEL_NC_UNSPENT, src/duel/NcKeepCond.h
//     nckeep::UnspentFactorFor / UnspentImplausible; duel-nc.md 7.6 "if they had this they would have played it").
// These pin the pure rules and the defaults (both levers OFF: the vote and the sampler are unchanged).
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/NcK.h"
#include "duel/NcKeepCond.h"

#include <cmath>
#include <vector>

namespace
{
constexpr int kMax = 15;       // max_turns of the duel
constexpr int NW = kMax + 1;   // a no-win cell
}   // namespace

TEST_CASE("idea-worlds B: RivalPosterior is the Beta-binomial tail P(Binom(b+c+1, 1/2) <= c)")
{
    CHECK(nck::RivalPosterior(0, 0) == doctest::Approx(0.5));
    CHECK(nck::RivalPosterior(1, 0) == doctest::Approx(0.25));
    CHECK(nck::RivalPosterior(2, 0) == doctest::Approx(0.125));
    CHECK(nck::RivalPosterior(2, 1) == doctest::Approx(5.0 / 16.0));
    CHECK(nck::RivalPosterior(3, 1) == doctest::Approx(6.0 / 32.0));
    CHECK(nck::RivalPosterior(4, 2) == doctest::Approx(29.0 / 128.0));
    CHECK(nck::RivalPosterior(6, 4) == doctest::Approx(562.0 / 2048.0));
    CHECK(nck::RivalPosterior(1, 1) == doctest::Approx(0.5));
    CHECK(nck::RivalPosterior(8, 0) == doctest::Approx(1.0 / 512.0));
    // Symmetry: P(rival >= leader | b, c) + P(leader >= rival | c, b) = 1 (odd n, no mass at exactly 1/2).
    for (int b = 0; b <= 8; ++b)
    {
        for (int c = 0; c <= 8; ++c)
        {
            CHECK(nck::RivalPosterior(b, c) + nck::RivalPosterior(c, b) == doctest::Approx(1.0));
        }
    }
    // Monotone: more leader-only worlds lower it, more rival-only worlds raise it.
    CHECK(nck::RivalPosterior(3, 2) < nck::RivalPosterior(2, 2));
    CHECK(nck::RivalPosterior(3, 3) > nck::RivalPosterior(3, 2));
    // Large n saturates smoothly (normal approximation), still in [0, 1] and symmetric at b == c.
    CHECK(nck::RivalPosterior(40, 40) == doctest::Approx(0.5).epsilon(0.02));
    CHECK(nck::RivalPosterior(60, 10) < 1e-6);
}

TEST_CASE("idea-worlds B: the paired test reads only the discordant worlds")
{
    const std::vector<char> keep = { 1, 1 };
    // 8 worlds: leader wins 7, rival wins 6 of the SAME worlds (b = 1, c = 0): P = 0.25 >= 0.20 -> contender.
    {
        const std::vector<std::vector<int>> v = { { 6, 7, 7, 8, 6, 7, 7, NW }, { 6, 7, 7, 8, 6, 7, NW, NW } };
        CHECK(nck::HasContenderPaired(v, keep, kMax, 0.20));
        CHECK(nck::HasContender(v, keep, kMax, 1));   // the built margin test agrees at K = 8
    }
    // A rival winning the very same worlds differs only in win turns: never a contender.
    {
        const std::vector<std::vector<int>> v = { { 6, 7, 7, 8, 6, 7, 7, NW }, { 7, 8, 8, 9, 7, 8, 8, NW } };
        CHECK_FALSE(nck::HasContenderPaired(v, keep, kMax, 0.20));
        CHECK_FALSE(nck::HasContender(v, keep, kMax, 1));
    }
    // 2-0 (leader wins two worlds the rival loses, nothing the other way): P = 0.125 < 0.20 -> consensus.
    {
        const std::vector<std::vector<int>> v = { { 6, 7, 7, 8, 6, 7, 7, 7 }, { 6, 7, 7, 8, 6, 7, NW, NW } };
        CHECK_FALSE(nck::HasContenderPaired(v, keep, kMax, 0.20));
        CHECK_FALSE(nck::HasContender(v, keep, kMax, 1));
    }
    // Equal wins on different worlds (b = 1, c = 1): P = 0.5 -> contender under both.
    {
        const std::vector<std::vector<int>> v = { { 6, NW, 7, 8, 6, 7, 7, 7 }, { NW, 6, 7, 8, 6, 7, 7, 7 } };
        CHECK(nck::HasContenderPaired(v, keep, kMax, 0.20));
    }
    // AFTER AN ESCALATION (K = 16): a lead of 2 built from 6-4 discordant worlds is still unreliable (P = 0.27) under the
    // paired test; the fixed margin-1 test already stops there.
    {
        std::vector<int> L(16, 7), R(16, 7);
        for (int k = 0; k < 6; ++k) { R[static_cast<std::size_t>(k)] = NW; }        // leader-only wins: worlds 0-5
        for (int k = 6; k < 10; ++k) { L[static_cast<std::size_t>(k)] = NW; }       // rival-only wins: worlds 6-9
        const std::vector<std::vector<int>> v = { L, R };
        CHECK(nck::HasContenderPaired(v, keep, kMax, 0.20));
        CHECK_FALSE(nck::HasContender(v, keep, kMax, 1));
    }
    // A candidate not kept (absent on some world) is never a contender.
    {
        const std::vector<std::vector<int>> v = { { 6, 7, 7, 8, 6, 7, 7, NW }, { 6, 7, 7, 8, 6, 7, NW, NW } };
        CHECK_FALSE(nck::HasContenderPaired(v, { 1, 0 }, kMax, 0.20));
    }
}

TEST_CASE("idea-worlds B: defaults keep the built escalation unchanged")
{
    // MTG_NCK_ADAPT_PAIRED is OFF: NoReliableConsensus is exactly the margin test (MTG_NCK_ADAPT_MARGIN, default 1).
    CHECK_FALSE(nck::AdaptPairedOn());
    CHECK(nck::AdaptAlphaPct() == 20);
    const std::vector<char> keep = { 1, 1 };
    std::vector<int> L(16, 7), R(16, 7);
    for (int k = 0; k < 6; ++k) { R[static_cast<std::size_t>(k)] = NW; }
    for (int k = 6; k < 10; ++k) { L[static_cast<std::size_t>(k)] = NW; }
    const std::vector<std::vector<int>> v = { L, R };
    CHECK(nck::NoReliableConsensus(v, keep, kMax) == nck::HasContender(v, keep, kMax, nck::AdaptMargin()));
    // MTG_NCK_ADAPT_COST_PCT defaults to 0 = no bound: every step is affordable.
    CHECK(nck::AdaptCostPct() == 0);
    CHECK(nck::AdaptStepAffordable(90000, 8, 5000000, 9000000, 12, 4, nck::AdaptCostPct()));
}

TEST_CASE("idea-worlds B: the cost bound is a re-price -- units only, inert at an unlimited budget")
{
    const long long limit = 90000;    // one decision budget, in units
    const int k0 = 8;
    const long long base_extra = 1280000;   // stage-2 units on the 8 worlds
    // base = 8 * 90,000 + 1,280,000 = 2,000,000; one world = 250,000; a step of 4 = 1,000,000.
    // 100 %: 8 -> 12 admitted (0 + 1.0M <= 2.0M), then 12 -> 16 admitted when the first step cost what it projected.
    CHECK(nck::AdaptStepAffordable(limit, k0, base_extra, base_extra, 8, 4, 100));
    CHECK(nck::AdaptStepAffordable(limit, k0, base_extra, base_extra + 640000, 12, 4, 100));    // spent 4*90k + 640k = 1.0M
    // ...but not when the first step ran over (new candidates scored everywhere): spent 1.4M + 1.0M > 2.0M.
    CHECK_FALSE(nck::AdaptStepAffordable(limit, k0, base_extra, base_extra + 1040000, 12, 4, 100));
    // 50 %: 8 -> 12 only.
    CHECK(nck::AdaptStepAffordable(limit, k0, base_extra, base_extra, 8, 4, 50));
    CHECK_FALSE(nck::AdaptStepAffordable(limit, k0, base_extra, base_extra + 640000, 12, 4, 50));
    // A step smaller than 4 (the ceiling clips it) is priced by its own size.
    CHECK(nck::AdaptStepAffordable(limit, k0, base_extra, base_extra + 640000, 12, 2, 80));   // 1.0M + 0.5M <= 1.6M
    // Unlimited budget (limit < 0): always admitted, at any percentage.
    CHECK(nck::AdaptStepAffordable(-1, k0, base_extra, 99999999, 12, 4, 1));
}

TEST_CASE("idea-worlds A: the unspent-mana factor -- per-deck calibration, soft, never 0")
{
    // Calibrated from the set10 + set11 self-play traces (logs/duel/ideas/worlds/implausible.py): the share of REAL hands
    // holding a castable sorcery-speed card at a turn end with mana unspent, against a uniform hand.
    CHECK(nckeep::UnspentFactorFor("MidrangeBurnDuel") == doctest::Approx(0.05));   // measured 0.04, floored
    CHECK(nckeep::UnspentFactorFor("StompyDuel") == doctest::Approx(0.16));
    CHECK(nckeep::UnspentFactorFor("EnchantedEveningDuel") == doctest::Approx(0.27));
    CHECK(nckeep::UnspentFactorFor("CycloneDuel") == doctest::Approx(0.61));
    CHECK(nckeep::UnspentFactorFor("MerfolkDuel") == doctest::Approx(0.70));
    CHECK(nckeep::UnspentFactorFor(nullptr) == doctest::Approx(nckeep::kUnspentEpsDefault));
    CHECK(nckeep::UnspentFactorFor("SomeOtherDuel") == doctest::Approx(nckeep::kUnspentEpsDefault));
    for (const char* n : { "MidrangeBurnDuel", "StompyDuel", "MerfolkDuel", "X" })
    {
        const double f = nckeep::UnspentFactorFor(n);
        CHECK(f >= nckeep::kUnspentEpsFloor);
        CHECK(f <= 1.0);
    }
    // The lever is OFF by default.
    CHECK_FALSE(nckeep::UnspentFlag());
}

TEST_CASE("idea-worlds A: which held card contradicts the unspent mana")
{
    // UnspentImplausible(is_land, instant_speed, mana value, unspent): a nonland card castable at sorcery speed with
    // mana value <= the unspent mana. Lands, instants / flash, and cards the unspent mana could not pay are consistent.
    CHECK(nckeep::UnspentImplausible(false, false, 2, 2));
    CHECK(nckeep::UnspentImplausible(false, false, 0, 1));
    CHECK_FALSE(nckeep::UnspentImplausible(false, false, 3, 2));    // too expensive
    CHECK_FALSE(nckeep::UnspentImplausible(false, true, 1, 3));     // instant / flash: holding it is the point
    CHECK_FALSE(nckeep::UnspentImplausible(true, false, 0, 3));     // a land (LANDMISS's business, not this factor's)
    CHECK_FALSE(nckeep::UnspentImplausible(false, false, 1, 0));    // nothing unspent: no evidence
    // The packed evidence byte: 0 = none; else (1 + private draws at the event, saturating at 31) << 3 | min(unspent, 7).
    CHECK(nckeep::PackUnspent(0, 0) == 0);                          // nothing unspent: not recorded
    CHECK(nckeep::PackUnspent(4, 2) == static_cast<std::uint8_t>((5 << 3) | 2));
    CHECK(nckeep::PackUnspent(4, 9) == static_cast<std::uint8_t>((5 << 3) | 7));
    CHECK(nckeep::PackUnspent(40, 2) == 0);                         // past the 5-bit draw field: not recorded
    int d = -1, u = -1;
    nckeep::UnpackUnspent(static_cast<std::uint8_t>((5 << 3) | 2), d, u);
    CHECK(d == 4);
    CHECK(u == 2);
    nckeep::UnpackUnspent(0, d, u);
    CHECK(d == -1);
    CHECK(u == 0);
}
