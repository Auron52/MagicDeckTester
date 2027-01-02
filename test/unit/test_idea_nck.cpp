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

// ---- N4, the exclusion fold (MTG_NCK_EXCL_FOLD / _VERIFY, DEFAULT OFF) ----------------------------------------------

TEST_CASE("idea-nck N4: Excluded is membership only, and the scope resets and restores the fold's record")
{
    const TurnSolver::Plan base = IdeaNckPlan("Forest", 2, 7);
    const TurnSolver::Plan twin = IdeaNckPlan("Forest", 0, 7);
    const std::string kb = nck::RootKey(base);
    REQUIRE(!nck::t_filter.active);
    CHECK(!nck::t_filter.Excluded(base));   // no filter: nothing is excluded
    {
        nck::FilterScope f(true, { kb });   // an INCLUDE filter (a cell): the fold never arms, Excluded is false
        CHECK(!nck::t_filter.Excluded(base));
        CHECK(!nck::t_filter.Excluded(twin));
    }
    {
        nck::FilterScope f(false, { kb });   // an EXCLUDE filter (a completeness round)
        CHECK(nck::t_filter.Excluded(base));
        CHECK(!nck::t_filter.Excluded(twin));
        CHECK(nck::t_filter.admitted == 0);   // Excluded never counts: Admit's bookkeeping is untouched
        CHECK(nck::t_filter.Admit(twin));
        CHECK(!nck::t_filter.Admit(base));
        CHECK(nck::t_filter.admitted == 1);
        nck::t_filter.excl_recorded = 2;
        nck::t_filter.excl_folds = 1;
        nck::t_filter.NoteExclPair("X", "X dig");
        nck::t_filter.NoteExclPair("X", "X dig");   // deduplicated (every pass of the search re-finds it)
        nck::t_filter.NoteExclPair("X #sweep1", "X dig");
        CHECK(nck::t_filter.excl_pairs.size() == 2);
        {
            nck::FilterScope inner(false, { kb });   // a new scope starts from an empty record
            CHECK(nck::t_filter.excl_pairs.empty());
            CHECK(nck::t_filter.excl_recorded == 0);
            CHECK(nck::t_filter.excl_folds == 0);
        }
        CHECK(nck::t_filter.excl_pairs.size() == 2);   // ...and restores the outer one
        CHECK(nck::t_filter.excl_folds == 1);
    }
    CHECK(!nck::t_filter.active);
    CHECK(nck::t_filter.excl_pairs.empty());
}

TEST_CASE("idea-nck N4: the state set names the first excluded plan to reach a state")
{
    nck::ExclStateSet<int> st;
    CHECK(st.empty());
    CHECK(st.Find(5) == nullptr);
    st.Record(5, "A dig");
    st.Record(9, "B");
    st.Record(5, "C");   // the same state again: the first name stays
    CHECK(!st.empty());
    REQUIRE(st.Find(5) != nullptr);
    CHECK(*st.Find(5) == "A dig");
    REQUIRE(st.Find(9) != nullptr);
    CHECK(*st.Find(9) == "B");
    CHECK(st.Find(7) == nullptr);
}

TEST_CASE("idea-nck N4: the fold acts only with every premise, and verify never skips")
{
    using nck::ExclAct;
    // Every premise: fold (or verify = score as today and record).
    CHECK(nck::ExclFoldAct(true, false, true, true, true, true) == ExclAct::kFold);
    CHECK(nck::ExclFoldAct(true, true, true, true, true, true) == ExclAct::kVerify);
    // IDENTITY WHEN UNARMED: no exclude root / flag off -> nothing changes, whatever the rest says.
    CHECK(nck::ExclFoldAct(false, false, true, true, true, true) == ExclAct::kNone);
    CHECK(nck::ExclFoldAct(false, true, true, true, true, true) == ExclAct::kNone);
    // Each broken premise.
    CHECK(nck::ExclFoldAct(true, false, false, true, true, true) == ExclAct::kNone);   // not a dedup-skippable plan
    CHECK(nck::ExclFoldAct(true, false, true, false, true, true) == ExclAct::kNone);   // a pending node
    CHECK(nck::ExclFoldAct(true, false, true, true, false, true) == ExclAct::kNone);   // its apply spent a unit
    CHECK(nck::ExclFoldAct(true, false, true, true, true, false) == ExclAct::kNone);   // no excluded plan's state
}

TEST_CASE("idea-nck N4: the vote books the twin today's search would have returned")
{
    // The best winning excluded value, when no worse than the returned line.
    CHECK(nck::ExclFoldBookTarget({ 7, 5, kNw }, 6, kMax) == 1);
    CHECK(nck::ExclFoldBookTarget({ 7, 5 }, 5, kMax) == 1);      // a tie: today's search may have returned the twin
    CHECK(nck::ExclFoldBookTarget({ 7, 5 }, 4, kMax) == -1);     // the returned line is better: no twin was returned
    CHECK(nck::ExclFoldBookTarget({ 7, 5 }, kNw, kMax) == 1);    // the search returned a no-win
    CHECK(nck::ExclFoldBookTarget({ 7, 5 }, -1, kMax) == 1);     // ...or nothing
    CHECK(nck::ExclFoldBookTarget({ 6, 6 }, 9, kMax) == 0);      // the lowest index on a tie
    // No winning excluded value: a no-win twin is not what a winning or no-win search returns: nothing booked.
    CHECK(nck::ExclFoldBookTarget({ kNw, -1 }, kNw, kMax) == -1);
    CHECK(nck::ExclFoldBookTarget({}, kNw, kMax) == -1);
}

// ---- N3's check (MTG_NCK_COMPLETE_BOUND_CHECK, log only) --------------------------------------------------------------

TEST_CASE("idea-nck N3 check: what beats a world, and when a world search reads complete")
{
    CHECK(nck::BeatsWorld(5, 6, kMax));
    CHECK(!nck::BeatsWorld(6, 6, kMax));
    CHECK(!nck::BeatsWorld(7, 6, kMax));
    CHECK(nck::BeatsWorld(9, kNw, kMax));    // any win beats the world's no-win
    CHECK(nck::BeatsWorld(9, -1, kMax));
    CHECK(!nck::BeatsWorld(kNw, kNw, kMax)); // a no-win beats nothing
    CHECK(!nck::BeatsWorld(-1, kNw, kMax));  // absent
    nck::SearchRec r;
    CHECK(!r.CompleteReached());              // not captured
    r.known = true; r.want = 4; r.reached = 3; r.fit = 3; r.used = 50000; r.limit = 90000;
    CHECK(!r.CompleteAsked());                // stopped short of the asked depth
    CHECK(r.CompleteReached());               // ...but complete at the depth it reached (where the cells run)
    CHECK(r.Strict());
    r.trunc = 1;
    CHECK(r.CompleteReached());
    CHECK(!r.Strict());                       // a truncation event: not strictly complete
    r.trunc = 0; r.binds = 2;
    CHECK(!r.Strict());
    r.binds = 0; r.used = 90000;
    CHECK(!r.CompleteReached());              // budget spent
}
