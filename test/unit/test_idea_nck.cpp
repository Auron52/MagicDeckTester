// idea-nck (docs/design/duel-idea-nck-stage2.md): the NC-K stage-2 reuse helpers.
//  * N1, the dig-twin cell fold (MTG_NCK_DIG_TWIN_FOLD, DEFAULT OFF): the root's dig census (RootFilter::dig_census,
//    Admit, NoteDigApply), its verdict (DigCensusClean), the vote's fold test (DigTwinFoldCell) and the pairing
//    (DigBaseOf). The census is log-only: arming it never changes what Admit returns or what `admitted` counts.
//  * N2, the round proposer's own value (MTG_NCK_ROUND_OWN, DEFAULT OFF): its completeness test is RescoreSameSearch,
//    already unit-tested; nothing new to test here beyond that the gate reads it.
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"

#include <string>
#include <vector>

namespace
{
constexpr int kMax = 15;
constexpr int kNw = kMax + 1;
TurnSolver::Plan IdeaNckPlan(const std::string& land, int dig_choice, int dig_group)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = land;
    p.dig_choice = dig_choice;
    p.dig_group = dig_group;
    return p;
}
}  // namespace

TEST_CASE("idea-nck N1: the keys pair a dig base with its no-dig twin")
{
    const TurnSolver::Plan base = IdeaNckPlan("Forest", 2, 7);
    const TurnSolver::Plan twin = IdeaNckPlan("Forest", 0, 7);
    const std::string kb = nck::RootKey(base);
    const std::string kt = nck::RootKey(twin);
    CHECK(nck::NoDigTwinKey(kb) == kt);
    CHECK(nck::NoDigTwinKey(kt).empty());
    const std::vector<std::string> cand = { kb, "<pass>", kt };
    CHECK(nck::DigBaseOf(cand, kt) == 0);
    CHECK(nck::DigBaseOf(cand, kb) == -1);        // a base has no base
    CHECK(nck::DigBaseOf(cand, "<pass>") == -1);  // "<pass> dig" is not a candidate here
    CHECK(nck::DigBaseOf(cand, "<none>") == -1);
    CHECK(nck::DigBaseOf(cand, "") == -1);
}

TEST_CASE("idea-nck N1: the census is log-only and reads a clean base cell")
{
    const TurnSolver::Plan base = IdeaNckPlan("Forest", 2, 7);
    const TurnSolver::Plan twin = IdeaNckPlan("Forest", 0, 7);
    const TurnSolver::Plan other = IdeaNckPlan("Island", -1, 0);
    const std::string kb = nck::RootKey(base);
    const std::string kt = nck::RootKey(twin);
    REQUIRE(!nck::t_filter.active);
    {
        nck::FilterScope f(true, { kb });
        f.ArmDigCensus(kt);
        // What Admit answers and counts is exactly the unarmed filter's.
        CHECK(nck::t_filter.Admit(base));
        CHECK(!nck::t_filter.Admit(twin));
        CHECK(!nck::t_filter.Admit(other));
        CHECK(nck::t_filter.admitted == 1);
        nck::t_filter.NoteDigApply(base, /*complete=*/true, /*dug=*/false);
        CHECK(nck::DigCensusClean(nck::t_filter.admitted, nck::t_filter.dig_bases, nck::t_filter.dig_twins,
                                  nck::t_filter.dig_bad));
        // A second pass of the same search (iterative deepening) sees the same root again: still clean.
        CHECK(nck::t_filter.Admit(base));
        CHECK(!nck::t_filter.Admit(twin));
        nck::t_filter.NoteDigApply(base, true, false);
        CHECK(nck::DigCensusClean(nck::t_filter.admitted, nck::t_filter.dig_bases, nck::t_filter.dig_twins,
                                  nck::t_filter.dig_bad));
        // A pass that stopped before the twin's slot (a budget cut) breaks the multiset: not clean.
        CHECK(nck::t_filter.Admit(base));
        nck::t_filter.NoteDigApply(base, true, false);
        CHECK(!nck::DigCensusClean(nck::t_filter.admitted, nck::t_filter.dig_bases, nck::t_filter.dig_twins,
                                   nck::t_filter.dig_bad));
    }
    // The scope restores the filter, census included.
    CHECK(!nck::t_filter.active);
    CHECK(!nck::t_filter.dig_census);
    {
        nck::FilterScope f(true, { kb });   // unarmed: Admit records nothing
        CHECK(nck::t_filter.Admit(base));
        CHECK(!nck::t_filter.Admit(twin));
        nck::t_filter.NoteDigApply(base, true, false);
        CHECK(nck::t_filter.dig_bases.empty());
        CHECK(nck::t_filter.dig_twins.empty());
        CHECK(nck::t_filter.dig_bad == 0);
    }
}

TEST_CASE("idea-nck N1: every broken premise makes the base cell unclean")
{
    const TurnSolver::Plan base = IdeaNckPlan("Forest", 2, 7);
    const TurnSolver::Plan twin = IdeaNckPlan("Forest", 0, 7);
    const std::string kb = nck::RootKey(base);
    const std::string kt = nck::RootKey(twin);
    auto verdict = [&](bool complete, bool dug, bool offer_twin, bool applied) -> bool
    {
        nck::FilterScope f(true, { kb });
        f.ArmDigCensus(kt);
        (void)nck::t_filter.Admit(base);
        if (offer_twin) { (void)nck::t_filter.Admit(twin); }
        if (applied) { nck::t_filter.NoteDigApply(base, complete, dug); }
        return nck::DigCensusClean(nck::t_filter.admitted, nck::t_filter.dig_bases, nck::t_filter.dig_twins,
                                   nck::t_filter.dig_bad);
    };
    CHECK(verdict(true, false, true, true));
    CHECK(!verdict(true, true, true, true));     // the base dug: a different state
    CHECK(!verdict(false, false, true, true));   // a pending breakpoint: the apply did not run to the end
    CHECK(!verdict(true, false, false, true));   // the root offered no twin for this base
    CHECK(!verdict(true, false, true, false));   // an admitted base never reached the record site (folded / skipped)
    // Pure verdict edges.
    CHECK(!nck::DigCensusClean(0, {}, {}, 0));                 // nothing admitted: the plan is absent, not a twin
    CHECK(!nck::DigCensusClean(1, { 3 }, { 3 }, 1));           // a bad mark
    CHECK(nck::DigCensusClean(2, { 3, 4 }, { 4, 3 }, 0));      // a multiset, in any order
    CHECK(!nck::DigCensusClean(2, { 3, 3 }, { 3, 4 }, 0));     // different groups
}

TEST_CASE("idea-nck N1: the vote folds only where the twin gets no line it would keep")
{
    // A no-win base value: no line is taken on that world whatever the twin's line state.
    CHECK(nck::DigTwinFoldCell(true, true, kNw, kMax, 1 << 30, 3));
    // A winning base value: only when the twin already holds a line from a lower world.
    CHECK(nck::DigTwinFoldCell(true, true, 6, kMax, 1, 3));
    CHECK(!nck::DigTwinFoldCell(true, true, 6, kMax, 1 << 30, 3));
    CHECK(!nck::DigTwinFoldCell(true, true, 6, kMax, 4, 3));
    // Unknown, unclean or absent base cells never fold.
    CHECK(!nck::DigTwinFoldCell(false, true, kNw, kMax, 0, 3));
    CHECK(!nck::DigTwinFoldCell(true, false, kNw, kMax, 0, 3));
    CHECK(!nck::DigTwinFoldCell(true, true, -1, kMax, 0, 3));
}

TEST_CASE("idea-nck N2: the round proposer's completeness test")
{
    // RescoreSameSearch at the world's depth: every depth, the FIT pass at full depth, budget left.
    CHECK(nck::RescoreSameSearch(3, 3, 3, 40000, 90000));
    CHECK(!nck::RescoreSameSearch(3, 2, 2, 40000, 90000));   // stopped deepening
    CHECK(!nck::RescoreSameSearch(3, 3, 2, 40000, 90000));   // a shallower FIT pass
    CHECK(!nck::RescoreSameSearch(3, 3, 3, 90000, 90000));   // budget spent
    CHECK(!nck::RescoreSameSearch(3, 3, 0, 40000, 90000));   // no FIT record (the ladder): never complete
}
