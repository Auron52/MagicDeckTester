// WIN PROBABILITY OBJECTIVE (src/ai/NcK.h "WIN PROBABILITY"; docs/design/duel-winprob.md). USER 2026-12-26: "Yes, what we
// are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."
//
//   * One sample's value: a win = 1; a no-win line ranks by survival (die later > die sooner; survive to the cap above
//     every death), scaled below 1/K so a sample won always outranks any survival difference at K = 8.
//   * The aggregate: the mean over the measured samples; win turn only breaks an equal mean; a key not measured on
//     sample 0 or on fewer than half the samples is no root decision.
//   * The set6 plateau shapes: every candidate "no win"; the line that survives longer (holds the blocker, keeps the
//     counter, exiles the attackers) beats the busier one that dies a turn sooner.
#include <doctest/doctest.h>

#include "ai/NcK.h"

#include <vector>

namespace
{
long long Death(int turn) { return nck::kWpDeathBase - turn; }
long long Survive(int own, int opp) { return nck::kWpSurviveTop - 1024LL * own + opp; }
}

TEST_CASE("winprob: one sample's value orders win > survive > die later > die sooner")
{
    const int now = 4, mt = 15;
    const double win = nck::WpValue(9, nck::kWpInvalid, now, mt);
    const double surv = nck::WpValue(mt + 1, Survive(5, 12), now, mt);
    const double late = nck::WpValue(mt + 1, Death(8), now, mt);
    const double soon = nck::WpValue(mt + 1, Death(5), now, mt);
    CHECK(win == doctest::Approx(1.0));
    CHECK(surv > late);
    CHECK(late > soon);
    CHECK(soon >= 0.0);
    CHECK(nck::WpValue(mt + 1, nck::kWpOwnDeath, now, mt) == doctest::Approx(0.0));
    CHECK(nck::WpValue(mt + 1, nck::kWpInvalid, now, mt) < 0.0);   // unmeasured
    // Below 1/8: one more sample won outranks any survival difference at K = 8.
    CHECK(surv < 1.0 / 8.0);
}

TEST_CASE("winprob: the aggregate is the mean; win turn breaks an equal mean only")
{
    const int mt = 15;
    auto W = [](int t) { return nck::WpVal{ 1.0, t }; };
    auto N = [&](double v) { return nck::WpVal{ v, mt + 1 }; };
    // c0 wins fast in 3 of 4 samples and dies early in the 4th; c1 wins a turn later in all 4: c1 (higher mean).
    std::vector<std::vector<nck::WpVal>> v = { { W(6), W(6), W(6), N(0.01) }, { W(7), W(7), W(7), W(7) } };
    CHECK(nck::WpPick(v, mt) == 1);
    // Equal mean: the earlier mean win turn.
    v = { { W(8), W(8), N(0.0), N(0.0) }, { W(7), W(7), N(0.0), N(0.0) } };
    CHECK(nck::WpPick(v, mt) == 1);
    // Exact tie: the lower index (sample 0's order).
    v = { { W(7), N(0.05) }, { W(7), N(0.05) } };
    CHECK(nck::WpPick(v, mt) == 0);
}

TEST_CASE("winprob: the no-win plateau ranks survival over a busier line")
{
    const int now = 4, mt = 15;
    auto D = [&](int t) { return nck::WpVal{ nck::WpValue(mt + 1, Death(t), now, mt), mt + 1 }; };
    // Curator (taps out, dies T5 in most samples) vs hold Remand (dies T6, or survives).
    std::vector<std::vector<nck::WpVal>> v = {
        { D(5), D(5), D(6), D(5) },
        { D(6), D(6), D(7), nck::WpVal{ nck::WpValue(mt + 1, Survive(3, 20), now, mt), mt + 1 } } };
    std::vector<double> means;
    CHECK(nck::WpPick(v, mt, &means) == 1);
    CHECK(means[1] > means[0]);
}

TEST_CASE("winprob: a key unmeasured on sample 0 or on most samples is no root decision")
{
    const int mt = 15;
    std::vector<std::vector<nck::WpVal>> v = {
        { nck::WpVal{ -1.0, 0 }, nck::WpVal{ 1.0, 5 }, nck::WpVal{ 1.0, 5 }, nck::WpVal{ 1.0, 5 } },   // not on sample 0
        { nck::WpVal{ 0.02, mt + 1 }, nck::WpVal{ -1.0, 0 }, nck::WpVal{ -1.0, 0 }, nck::WpVal{ -1.0, 0 } },   // 1 of 4
        { nck::WpVal{ 0.01, mt + 1 }, nck::WpVal{ 0.01, mt + 1 }, nck::WpVal{ -1.0, 0 }, nck::WpVal{ 0.01, mt + 1 } } };
    std::vector<double> means;
    CHECK(nck::WpPick(v, mt, &means) == 2);
    CHECK(means[0] < 0.0);
    CHECK(means[1] < 0.0);
}
