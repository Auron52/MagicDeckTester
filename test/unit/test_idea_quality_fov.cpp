// IDEA-QUALITY (2027-01-02; docs/design/duel-idea-quality-classes.md part 2; set11 FIX-QUEUE #18 option (c)):
// MTG_DUEL_FOV_VIAL0_MAJORITY (DEFAULT OFF). The Force of Vigor window sums each key over its K determinisations, so
// one world that reaches a better leaf tier outweighs seven that are worse (S11__Merfolk__EE__01 r3 end step). With the
// gate, a PITCHED Force whose targets hold a 0-counter Aether Vial is eligible only when it is at least as good as pass in
// a strict majority of the K determinisations. These tests pin the predicate, the Vial test and the window's pick.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"

#include <functional>
#include <string>
#include <vector>

namespace
{
void IqCardsLoaded()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState IqFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Permanent& IqPut(GameState& s, const std::string& name, int number, int charge = 0)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = 0;   // the active side (player 0 of its own state), as in the Force windows
    p.owner_index = 0;
    p.entered_this_turn = false;
    p.charge_counters = charge;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

bool IqOnBf(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}

duel::FovScore IqScore(int tier, int clock, long long board = 0)
{
    duel::FovScore f;
    f.outcome = 1;
    f.leaf.tier = tier;
    f.leaf.clock = clock;
    f.leaf.board = board;
    return f;
}

// The window's stand-in forecast: destroying the Vial (13) is better than pass in determinisations [0, wins) (tier 1 -> 2)
// and worse in the rest (clock 5 -> 4); anything else changes nothing.
duel::FovScorer IqVialScorer(int wins)
{
    return [wins](GameState& probe, int, bool, int det) -> duel::FovScore
    {
        if (IqOnBf(probe, 13)) { return IqScore(1, 5); }
        return det < wins ? IqScore(2, 5) : IqScore(1, 4);
    };
}

std::function<bool(const std::vector<int>&)> IqNeeds(const GameState& s)
{
    return [&s](const std::vector<int>& t) { return duel::FovTargetsHoldZeroCounterVial(s, t); };
}

const auto kIqNone = [](GameState&, std::size_t, int) { return static_cast<int>(GameEngine::ResumeAt::Cleanup); };
}  // namespace

TEST_CASE("idea-quality FoV majority: at least as good as pass in a strict majority of the K determinisations")
{
    const std::vector<duel::FovScore> pass(8, IqScore(1, 5));
    std::vector<duel::FovScore> one_up(8, IqScore(1, 4));
    one_up[0] = IqScore(2, 5);                                     // the S11__Merfolk__EE__01 shape: 1 world up, 7 worse
    CHECK(duel::FovDetsAtLeastPass(one_up, pass, true) == 1);
    CHECK_FALSE(duel::FovMajorityAllows(one_up, pass, true));
    CHECK_FALSE(duel::FovMajorityAllows(one_up, pass, false));
    // Ties count as "at least as good": 1 up and 7 equal is allowed.
    std::vector<duel::FovScore> one_up_rest_equal(8, IqScore(1, 5));
    one_up_rest_equal[0] = IqScore(2, 5);
    CHECK(duel::FovDetsAtLeastPass(one_up_rest_equal, pass, true) == 8);
    CHECK(duel::FovMajorityAllows(one_up_rest_equal, pass, true));
    // Strict majority: 4 of 8 is not most worlds, 5 of 8 is.
    std::vector<duel::FovScore> four(8, IqScore(1, 4)), five(8, IqScore(1, 4));
    for (int d = 0; d < 4; ++d) { four[static_cast<std::size_t>(d)] = IqScore(2, 5); }
    for (int d = 0; d < 5; ++d) { five[static_cast<std::size_t>(d)] = IqScore(2, 5); }
    CHECK_FALSE(duel::FovMajorityAllows(four, pass, true));
    CHECK(duel::FovMajorityAllows(five, pass, true));
    // The comparison follows the window's: under race ties a cast below pass only on the board key is a tie (allowed);
    // under the full order it is worse.
    const std::vector<duel::FovScore> pass_b(3, IqScore(1, 5, 10));
    const std::vector<duel::FovScore> low_b(3, IqScore(1, 5, 0));
    CHECK(duel::FovMajorityAllows(low_b, pass_b, /*race_ties=*/true));
    CHECK_FALSE(duel::FovMajorityAllows(low_b, pass_b, /*race_ties=*/false));
    // Degenerate inputs are never allowed.
    CHECK_FALSE(duel::FovMajorityAllows({}, {}, true));
    CHECK_FALSE(duel::FovMajorityAllows(low_b, pass, true));       // mismatched K
}

TEST_CASE("idea-quality FoV majority: the 0-counter Aether Vial test")
{
    IqCardsLoaded();
    GameState s = IqFresh();
    IqPut(s, "Aether Vial", 13, 0);
    IqPut(s, "Aether Vial", 14, 2);
    IqPut(s, "Forest", 15);
    CHECK(duel::FovTargetsHoldZeroCounterVial(s, { 13 }));
    CHECK(duel::FovTargetsHoldZeroCounterVial(s, { 15, 13 }));    // a pair holding it
    CHECK_FALSE(duel::FovTargetsHoldZeroCounterVial(s, { 14 }));  // a charged Vial
    CHECK_FALSE(duel::FovTargetsHoldZeroCounterVial(s, { 15 }));
    CHECK_FALSE(duel::FovTargetsHoldZeroCounterVial(s, {}));       // pass
}

TEST_CASE("idea-quality FoV majority: the window keeps pass when the Vial cast wins one world of eight")
{
    IqCardsLoaded();
    GameState s = IqFresh();
    IqPut(s, "Aether Vial", 13, 0);
    IqPut(s, "Forest", 15);
    const std::vector<std::vector<int>> classes{ { 13 }, { 15 } };
    const int K = 8;
    // Off (no scope): the per-key sum picks the Vial (tier sum 9 > 8), as today.
    {
        const duel::FovSearchResult r = duel::SearchFovTargets(s, classes, 1, true, 7, kIqNone, IqVialScorer(1), true, K);
        REQUIRE(r.best != 0);
        CHECK(r.cands[static_cast<std::size_t>(r.best)] == std::vector<int>{ 13 });
        CHECK(r.majority_dropped == 0);
    }
    // On: 1 of 8 is not most worlds, so pass; the Vial keeps its score (nothing else changes).
    {
        const duel::ScopedFovMajorityGate g(s, true, IqNeeds(s));
        const duel::FovSearchResult r = duel::SearchFovTargets(s, classes, 1, true, 7, kIqNone, IqVialScorer(1), true, K);
        CHECK(r.best == 0);
        CHECK(r.majority_dropped == 1);
        CHECK(r.scored == 3);                                      // every candidate still scored
    }
    // On, 4 of 8: still pass. 5 of 8: the Vial.
    {
        const duel::ScopedFovMajorityGate g(s, true, IqNeeds(s));
        CHECK(duel::SearchFovTargets(s, classes, 1, true, 7, kIqNone, IqVialScorer(4), true, K).best == 0);
        const duel::FovSearchResult r = duel::SearchFovTargets(s, classes, 1, true, 7, kIqNone, IqVialScorer(5), true, K);
        REQUIRE(r.best != 0);
        CHECK(r.cands[static_cast<std::size_t>(r.best)] == std::vector<int>{ 13 });
    }
    // A scope for ANOTHER state (a nested window inside a forecast) is inert here.
    {
        GameState other = s;
        const duel::ScopedFovMajorityGate g(other, true, IqNeeds(other));
        CHECK(duel::SearchFovTargets(s, classes, 1, true, 7, kIqNone, IqVialScorer(1), true, K).best != 0);
    }
    // `on` false (a paid Force, or the flag off) installs nothing.
    {
        const duel::ScopedFovMajorityGate g(s, false, IqNeeds(s));
        CHECK(duel::FovMajorityGateActive() == nullptr);
        CHECK(duel::SearchFovTargets(s, classes, 1, true, 7, kIqNone, IqVialScorer(1), true, K).best != 0);
    }
    CHECK(duel::FovMajorityGateActive() == nullptr);               // every scope restored
    // K = 1: inert (the best cast is at least as good as pass in its one determinisation).
    {
        const duel::ScopedFovMajorityGate g(s, true, IqNeeds(s));
        CHECK(duel::SearchFovTargets(s, classes, 1, true, 7, kIqNone, IqVialScorer(1), true, 1).best != 0);
    }
}

TEST_CASE("idea-quality FoV majority: a charged Vial is not gated; a pair is compared with pass, not with its single")
{
    IqCardsLoaded();
    // A Vial with a counter: the gate does not apply; the sum decides as today.
    {
        GameState s = IqFresh();
        IqPut(s, "Aether Vial", 13, 1);
        const std::vector<std::vector<int>> classes{ { 13 } };
        const duel::ScopedFovMajorityGate g(s, true, IqNeeds(s));
        const duel::FovSearchResult r = duel::SearchFovTargets(s, classes, 1, true, 7, kIqNone, IqVialScorer(1), true, 8);
        CHECK(r.best != 0);
        CHECK(r.majority_dropped == 0);
    }
    // Two targets: destroying the engine (20) is better than pass in every world; adding the 0-counter Vial (13) makes the
    // pair better still in one world and a little worse than the engine alone in the rest (still better than pass). The
    // gate asks "is this Force at least as good as NOT casting it" (option (c)): the pair clears it 8/8, because the
    // engine pays for the Force and the pitch, so it stays eligible and is picked as today. The Vial alone (1 of 8) is
    // dropped.
    {
        GameState s = IqFresh();
        IqPut(s, "Aether Vial", 13, 0);
        IqPut(s, "Aether Vial", 20, 3);   // the "engine": a charged Vial
        const std::vector<std::vector<int>> classes{ { 13 }, { 20 } };
        auto sc = [](GameState& probe, int, bool, int det) -> duel::FovScore
        {
            const bool vial0 = !IqOnBf(probe, 13), engine = !IqOnBf(probe, 20);
            int tier = 1, clock = 5;
            if (engine) { clock = 7; }
            if (vial0) { if (det == 0) { tier = 2; } else { clock -= 1; } }
            return IqScore(tier, clock);
        };
        const duel::FovSearchResult off = duel::SearchFovTargets(s, classes, 2, true, 7, kIqNone, sc, true, 8);
        REQUIRE(off.best != 0);
        CHECK(off.cands[static_cast<std::size_t>(off.best)].size() == 2);
        const duel::ScopedFovMajorityGate g(s, true, IqNeeds(s));
        const duel::FovSearchResult on = duel::SearchFovTargets(s, classes, 2, true, 7, kIqNone, sc, true, 8);
        REQUIRE(on.best == off.best);
        CHECK(on.majority_dropped == 1);                           // the single Vial only
    }
}
