// s10fix-nowin (logs/duel/s10fix-nowin.md): two ORDER keys for the duel's no-win and exact-tie choices.
//   * item 1, MTG_NCK_NOWIN_SURVIVAL (USER 2026-12-31: "Even if none find the win the longer you can survive the better
//     chance you have of turning things around."): (a) the no-win fallback's K-sample survival pick (nck::SvPick) --
//     samples won, samples alive after the opponent's forecast turn, mean survival turn, then sample 0's own order;
//     (b) the vote's DR key counts the no-win samples alive after the forecast turn before the summed death turn
//     (nck::Agg::alive, Pick's `now`).
//   * item 2c, MTG_NCK_FUTURE_DMG_TIE (USER 2026-12-31: "if there is anything considering the damage we should be
//     considering it for next turn"): an exact tie goes to the root plan that SUSPENDS more fixed burn
//     (nck::CommittedFutureDamage; Pick's `dmg`, and SolveWithLookahead's root before plan.value).
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void NwLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Action NwAct(Action::Kind kind, const std::string& name)
{
    Action a;
    a.kind = kind;
    a.card_name = InternedName(name);
    return a;
}
constexpr int kMax = 15;   // the duel's turn cap in these tests
constexpr int kNw = kMax + 1;
}   // namespace

TEST_CASE("s10fix-nowin 1b: the vote's DR key counts samples alive after the forecast turn before the summed death turn")
{
    // Two candidates, both no-win on both samples (an exact tie on samples won and summed win turn). Decided on turn 4.
    // A: dies on the forecast turn right after this one in sample 0 (survival 4), alive to the cap in sample 1 (16).
    // B: alive after the forecast turn in both samples, dies one turn later in each (survival 5).
    const std::vector<std::vector<int>> v = { { kNw, kNw }, { kNw, kNw } };
    const std::vector<std::vector<int>> surv = { { 4, kMax + 1 }, { 5, 5 } };
    // The summed death turn alone prefers A (4 + 16 = 20 > 10): one world lost now for a later death elsewhere.
    CHECK(nck::Pick(v, kMax, {}, {}, surv) == 0);
    // With `now` = 4: A is alive after the forecast turn in 1 sample, B in 2 -> B.
    CHECK(nck::Pick(v, kMax, {}, {}, surv, {}, {}, 4) == 1);
    // Equal alive counts fall back to the summed death turn.
    const std::vector<std::vector<int>> surv2 = { { 5, kMax + 1 }, { 5, 6 } };
    CHECK(nck::Pick(v, kMax, {}, {}, surv2, {}, {}, 4) == 0);
    // A difference in samples won still decides first.
    const std::vector<std::vector<int>> v3 = { { 6, kNw }, { kNw, kNw } };
    CHECK(nck::Pick(v3, kMax, {}, {}, surv, {}, {}, 4) == 0);
    // Own death (survival 0) is never alive.
    const std::vector<std::vector<int>> surv4 = { { 0, 5 }, { 4, 5 } };
    CHECK(nck::Pick(v, kMax, {}, {}, surv4, {}, {}, 4) == 1);   // alive 1 each (0 and 4 are not > 4); summed 5 vs 9 -> B
}

TEST_CASE("s10fix-nowin 1b: Agg::alive is counted only with `now`, over the no-win samples")
{
    const nck::Agg a = nck::Aggregate({ 6, kNw, kNw }, kMax, {}, { 0, 3, 7 }, 4);
    CHECK(a.wins == doctest::Approx(1.0));
    CHECK(a.alive == doctest::Approx(1.0));   // sample 1 dies on turn 3 (<= 4), sample 2 on 7 (> 4)
    CHECK(a.surv == doctest::Approx(10.0));
    const nck::Agg b = nck::Aggregate({ 6, kNw, kNw }, kMax, {}, { 0, 3, 7 });
    CHECK(b.alive == doctest::Approx(0.0));   // no `now`: the key is off
    const nck::Agg c = nck::Aggregate({ kNw, kNw }, kMax, {}, {}, 4);
    CHECK(c.alive == doctest::Approx(2.0));   // no survival data reads alive (max_turns + 1), as the summed key does
}

TEST_CASE("s10fix-nowin 2c: Pick's committed-future-damage key orders exact ties only, after the cost key")
{
    const std::vector<std::vector<int>> v = { { 9, 9, kNw }, { 9, 9, kNw } };   // S10__MBurn__EE__00 seq 95's shape
    CHECK(nck::Pick(v, kMax) == 0);                                            // the candidate order
    CHECK(nck::Pick(v, kMax, {}, {}, {}, {}, { 0, 3 }) == 1);                  // the suspend's 3 committed damage
    CHECK(nck::Pick(v, kMax, {}, {}, {}, { 0, 2 }, { 0, 3 }) == 0);            // the cost key ranks first
    CHECK(nck::Pick(v, kMax, {}, { 1, 0 }, {}, {}, { 3, 0 }) == 1);            // ...and the land key
    const std::vector<std::vector<int>> w = { { 9, 9, kNw }, { 9, 10, kNw } };
    CHECK(nck::Pick(w, kMax, {}, {}, {}, {}, { 0, 3 }) == 0);                  // never over a measured difference
}

TEST_CASE("s10fix-nowin 1a: SvPick ranks the no-win plateau by survival over the samples, then sample 0's own order")
{
    // Decided on turn 4, three samples. A WpVal is {v, win, surv}; v < 0 = unmeasured on that sample.
    auto dead_now = nck::WpVal{ 0.01, kNw, 4 };   // dies on the forecast turn right after this one
    auto dead_later = nck::WpVal{ 0.02, kNw, 6 };
    auto alive = nck::WpVal{ nck::kWpNoWinScale, kNw, kMax + 1 };
    // S10__Merfolk__EE__01 seq 62's shape: cand 0 (Presence + Grove, sample 0's own answer by plan.value) dies right after
    // this turn in two samples; cand 1 (Opalescence: a blocker) survives the forecast turn everywhere.
    std::vector<std::vector<nck::WpVal>> vals = { { dead_later, dead_now, dead_now }, { dead_later, dead_later, dead_later } };
    CHECK(nck::SvPick(vals, 4, kMax, 0) == 1);
    // An exact tie on every survival key keeps sample 0's own answer (the K = 1 order: plan.value last), else index.
    std::vector<std::vector<nck::WpVal>> tied = { { dead_later, alive, alive }, { dead_later, alive, alive } };
    CHECK(nck::SvPick(tied, 4, kMax, 1) == 1);
    CHECK(nck::SvPick(tied, 4, kMax, -1) == 0);
    // A rollout win counts first (samples won), and as alive.
    std::vector<std::vector<nck::WpVal>> win = { { alive, alive, alive }, { nck::WpVal{ 1.0, 9, kMax + 1 }, dead_now, dead_now } };
    CHECK(nck::SvPick(win, 4, kMax, 0) == 1);
    // More samples alive beats a higher mean survival turn: cand 0 = one sample dead now + two alive to the cap (mean
    // 11.33); cand 1 = all three dead one turn after the forecast turn (5 each) but alive after it in all three.
    auto dead5 = nck::WpVal{ 0.015, kNw, 5 };
    std::vector<std::vector<nck::WpVal>> alive_first = { { dead_now, alive, alive }, { dead5, dead5, dead5 } };
    CHECK(nck::SvPick(alive_first, 4, kMax, 0) == 1);
    // A key not measured on sample 0, or on fewer than half the samples, is not a root decision.
    std::vector<std::vector<nck::WpVal>> sparse = { { dead_now, dead_now, dead_now }, { nck::WpVal{}, alive, alive },
                                                    { alive, nck::WpVal{}, nck::WpVal{} } };
    CHECK(nck::SvPick(sparse, 4, kMax, 0) == 0);
    std::vector<nck::SvAgg> ag;
    CHECK(nck::SvPick(vals, 4, kMax, 0, &ag) == 1);
    REQUIRE(ag.size() == 2);
    CHECK(ag[0].alive == doctest::Approx(1.0 / 3.0));
    CHECK(ag[1].alive == doctest::Approx(1.0));
}

TEST_CASE("s10fix-nowin 1a: the plateau table carries each record's survival turn with its best value")
{
    nck::WpTable t;
    TurnSolver::Plan p;
    CHECK(t.Add(0, 2, "k", p, 0.01, kNw, false, 4) == 0);
    CHECK(t.Add(0, 2, "k", p, 0.02, kNw, false, 6) == 0);   // a better record on the same sample replaces both
    CHECK(t.vals[0][0].surv == 6);
    CHECK(t.Add(1, 2, "other", p, 0.05, kNw, false, kMax + 1) == -1);   // a key sample 0 did not have
    CHECK(nck::SurvivalTurn(nck::kTbOppDeathBase - 5, kMax) == 5);
    CHECK(nck::SurvivalTurn(nck::kTbOwnDeath, kMax) == 0);
    CHECK(nck::SurvivalTurn(nck::kTbInvalid, kMax) == kMax + 1);
}

TEST_CASE("s10fix-nowin 2c: CommittedFutureDamage counts suspended face-capable fixed burn (Rift Bolt) only")
{
    NwLoad();
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = "Mountain";
    CHECK(nck::CommittedFutureDamage(p) == 0);
    p.actions = { NwAct(Action::Kind::Suspend, "Rift Bolt") };
    CHECK(nck::CommittedFutureDamage(p) == 3);
    p.actions.push_back(NwAct(Action::Kind::CastFromHand, "Rift Bolt"));   // a hard cast is damage now, not committed
    CHECK(nck::CommittedFutureDamage(p) == 3);
    p.actions.push_back(NwAct(Action::Kind::Suspend, "Rift Bolt"));
    CHECK(nck::CommittedFutureDamage(p) == 6);
    TurnSolver::Plan lone;
    lone.actions = { NwAct(Action::Kind::CastFromHand, "Lightning Bolt") };
    CHECK(nck::CommittedFutureDamage(lone) == 0);
}

TEST_CASE("s10fix-nowin: both levers are per-job heurarm slots (default ON, =0 off)")
{
    CHECK(heurarm::SlotOf("MTG_NCK_NOWIN_SURVIVAL") == heurarm::NCK_NOWIN_SURVIVAL);
    CHECK(heurarm::SlotOf("MTG_NCK_FUTURE_DMG_TIE") == heurarm::NCK_FUTURE_DMG_TIE);
    CHECK(heurarm::NCK_NOWIN_SURVIVAL < heurarm::COUNT);
    CHECK(heurarm::NCK_FUTURE_DMG_TIE < heurarm::COUNT);
    CHECK(std::string(heurarm::Name(heurarm::NCK_NOWIN_SURVIVAL)) == "MTG_NCK_NOWIN_SURVIVAL");
    CHECK(std::string(heurarm::Name(heurarm::NCK_FUTURE_DMG_TIE)) == "MTG_NCK_FUTURE_DMG_TIE");
    const heurarm::Arm saved = heurarm::t_arm;
    heurarm::t_arm[heurarm::NCK_NOWIN_SURVIVAL] = 0;
    heurarm::t_arm[heurarm::NCK_FUTURE_DMG_TIE] = 0;
    CHECK_FALSE(nck::NowinSurvivalOn());
    CHECK_FALSE(nck::FutureDamageTieOn());
    heurarm::t_arm[heurarm::NCK_NOWIN_SURVIVAL] = 1;
    heurarm::t_arm[heurarm::NCK_FUTURE_DMG_TIE] = 1;
    CHECK(nck::NowinSurvivalOn());
    CHECK(nck::FutureDamageTieOn());
    heurarm::t_arm = saved;
}
