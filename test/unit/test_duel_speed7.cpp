// duel-speed7 (logs/duel/duel-speed7.md): the K-sample choosers' sound stop and identity fold, the W0 weight, and the
// end-step Horizon-land prune.
//   1. MTG_DUEL_CHOOSER_STOP (DEFAULT ON, sound): nck::PickOverSamples skips the LAST candidate's remaining samples once its
//      worst case beats the fully scored leader on (1)(2), robustly (any one sample left out). The pick never changes.
//   2. MTG_DUEL_OUTCOME_DUP_FOLD (DEFAULT ON, sound): chooserfold::FirstEqualEarlier maps each option to its first equal
//      earlier option (its class representative), so the chooser copies a twin's row instead of re-searching it.
//   3. MTG_NCK_VOTE_POOL_W0_SHARES (value, default 1): a vote search scope opened with weight W is capped at W shares.
//   4. MTG_DUEL_WINDOW_SACDRAW_SURPLUS (DEFAULT OFF, lossy): opresp::SacDrawLandSurplus.
#include <doctest/doctest.h>

#include "ai/ChooserFold.h"
#include "ai/NcK.h"
#include "ai/SearchBudget.h"
#include "ai/duel/OpponentResponses.h"
#include "duel/DuelSpeed.h"

#include <cstdint>
#include <random>
#include <vector>

namespace
{
constexpr int kMax = 15;   // max_turns: 16 = no win
}

TEST_CASE("duel-speed7: the last candidate is decided only when its worst case wins robustly")
{
    const std::vector<int> lead = { 16, 16, 16, 16, 16, 16, 16, 16 };   // the leader won nothing
    // Three wins in three scored samples: even with no win on the five left, 3 > 0 and 2 > 0 with any one left out.
    std::vector<int> v = { 5, 6, 5, 16, 16, 16, 16, 16 };
    std::vector<char> known = { 1, 1, 1, 0, 0, 0, 0, 0 };
    CHECK(nck::LastCandidateDecided(v, known, lead, kMax));
    // One win so far: leaving that sample out ties (0 vs 0) -- the preference rests on one sample, so no stop.
    std::vector<char> known1 = { 1, 0, 0, 0, 0, 0, 0, 0 };
    CHECK_FALSE(nck::LastCandidateDecided(v, known1, lead, kMax));
    // Two wins: robust (1 > 0 with either left out).
    std::vector<char> known2 = { 1, 1, 0, 0, 0, 0, 0, 0 };
    CHECK(nck::LastCandidateDecided(v, known2, lead, kMax));
    // A leader that wins as often: never decided on the worst case.
    const std::vector<int> lead2 = { 5, 5, 16, 16, 16, 16, 16, 16 };
    CHECK_FALSE(nck::LastCandidateDecided(v, known2, lead2, kMax));
    // A bounded (-1) leader entry: no claim.
    std::vector<int> lead3 = lead;
    lead3[4] = -1;
    CHECK_FALSE(nck::LastCandidateDecided(v, known, lead3, kMax));
}

TEST_CASE("duel-speed7: the chooser stop never changes PickOverSamples' pick, and it saves searches")
{
    std::mt19937 rng(20261231u);
    std::uniform_int_distribution<int> win(3, 16);   // 16 = no win (max_turns 15)
    long long calls_off = 0, calls_on = 0;
    for (int trial = 0; trial < 4000; ++trial)
    {
        const int count = 2 + static_cast<int>(rng() % 3);
        const int K = 8;
        std::vector<std::vector<int>> truth(static_cast<std::size_t>(count), std::vector<int>(K));
        const int bias = static_cast<int>(rng() % 4);   // some trials make the last candidate dominant
        for (int r = 0; r < count; ++r)
        {
            for (int k = 0; k < K; ++k)
            {
                int x = win(rng);
                if (r + 1 == count && bias == 0) { x = std::min(x, 6); }
                truth[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)] = x;
            }
        }
        long long c_off = 0, c_on = 0;
        const int p_off = nck::PickOverSamples(count, K, 3, kMax, [&](int r, int k)
                                               { ++c_off; return truth[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]; },
                                               -1, nullptr, false);
        const int p_on = nck::PickOverSamples(count, K, 3, kMax, [&](int r, int k)
                                              { ++c_on; return truth[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]; },
                                              -1, nullptr, true);
        REQUIRE(p_on == p_off);
        CHECK(c_on <= c_off);
        calls_off += c_off;
        calls_on += c_on;
    }
    CHECK(calls_on < calls_off);   // the dominant-last trials stop early
}

TEST_CASE("duel-speed7: the stop leaves -1 for the skipped samples of the decided last candidate")
{
    const std::vector<std::vector<int>> truth = { { 16, 16, 16, 16, 16, 16, 16, 16 }, { 5, 5, 5, 5, 5, 5, 5, 5 } };
    std::vector<std::vector<int>> vals;
    int calls = 0;
    const int p = nck::PickOverSamples(2, 8, 3, kMax, [&](int r, int k)
                                       { ++calls; return truth[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]; },
                                       -1, &vals, true);
    CHECK(p == 1);
    CHECK(calls == 8 + 2);   // candidate 0 in full; candidate 1 stops after two robust wins
    CHECK(vals[1][1] == 5);
    CHECK(vals[1][2] == -1);
}

TEST_CASE("duel-speed7: the identity fold maps each option to its class's lowest index")
{
    // classes: {0, 2, 4}, {1, 3}, {5}
    const std::vector<int> cls = { 7, 9, 7, 9, 7, 11 };
    const std::vector<int> f = chooserfold::FirstEqualEarlier(6, [&](int i, int j) { return cls[static_cast<std::size_t>(i)] == cls[static_cast<std::size_t>(j)]; });
    CHECK(f == std::vector<int>{ -1, -1, 0, 1, 0, -1 });
    CHECK(chooserfold::Distinct(f) == 3);
    const std::vector<int> all = chooserfold::FirstEqualEarlier(3, [](int, int) { return true; });
    CHECK(all == std::vector<int>{ -1, 0, 0 });
    CHECK(chooserfold::Distinct(all) == 1);
    CHECK(chooserfold::FirstEqualEarlier(1, [](int, int) { return true; }) == std::vector<int>{ -1 });
}

TEST_CASE("duel-speed7: a weighted vote search is capped at W fixed shares")
{
    duelspeed::VotePool p = duelspeed::VotePool::Make(true, 90000, 8, 0, 25, 25000, /*fixed=*/true);
    REQUIRE(p.Armed());
    p.Phase(2 * 8 - 1 + 4);
    const long long share = p.Share(1);
    {
        duelspeed::VoteSearchScope one(p, 19);
        CHECK(one.cap == share);
    }
    {
        duelspeed::VoteSearchScope w0(p, 19, 4);
        CHECK(w0.cap == 4 * share);
    }
    CHECK(duelspeed::VotePoolW0Shares() >= 1);
}

TEST_CASE("duel-speed7: the Horizon land's end-step draw is surplus only with enough lands left")
{
    CHECK_FALSE(opresp::SacDrawLandSurplus(1, 2));   // speed6's Merfolk window: two lands, a hand of 2- and 3-drops
    CHECK_FALSE(opresp::SacDrawLandSurplus(2, 3));
    CHECK(opresp::SacDrawLandSurplus(3, 3));
    CHECK(opresp::SacDrawLandSurplus(2, 0));         // an empty (or all-land) hand still keeps two lands
    CHECK_FALSE(opresp::SacDrawLandSurplus(1, 0));
}
