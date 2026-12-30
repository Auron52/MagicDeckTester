// tiefix (logs/duel/tiefix.md): the spare-instant exact-tie order at the two single-search roots.
//   * FSLineWin's pass root (MTG_FS_SPARE_INSTANT_TIE): S9__Stompy__MBurn__01 r4 A -- every NC-K world proposed
//     `Worldly Tutor + Llanowar Elves + Worldly Tutor`, so no vote ran and the vote's spare-instant bit was never read;
//   * SolveWithLookahead's root ranking (MTG_SWL_SPARE_INSTANT_TIE): S9__EE__MBurn__01 r2 B main 2 -- `spells[Fireblast]`
//     beat `(no cast)` on plan.value alone, every measured key tied.
// Both read the shared helpers in NcK.h (InstantCastMask, SpareInstantKeysOf, SpareInstantOrder, SpareInstantPlanOrder),
// the same reduced keys the vote's SpareInstantBits compares.
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void TfLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Action TfCast(const std::string& name, const std::string& tutor = std::string())
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    if (!tutor.empty()) { a.tutor_target = InternedName(tutor); }
    return a;
}
}   // namespace

TEST_CASE("tiefix: InstantCastMask reads each hand cast's definition (Worldly Tutor and Fireblast are instants)")
{
    TfLoad();
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions = { TfCast("Llanowar Elves"), TfCast("Worldly Tutor"), TfCast("Natural Order"), TfCast("Fireblast") };
    const std::vector<char> m = nck::InstantCastMask(p);
    REQUIRE(m.size() == 4);
    CHECK(m[0] == 0);   // a creature
    CHECK(m[1] == 1);   // Worldly Tutor: instant
    CHECK(m[2] == 0);   // Natural Order: sorcery
    CHECK(m[3] == 1);   // Fireblast: instant
    TurnSolver::Plan none;
    none.land_decided = true;
    none.actions = { TfCast("Llanowar Elves"), TfCast("Natural Order") };
    CHECK(nck::SpareInstantKeysOf(none).empty());   // no instant: nothing is spare, no key is built
}

TEST_CASE("tiefix: the second Worldly Tutor is a spare instant at the single search (S9__Stompy__MBurn__01 r4 A)")
{
    TfLoad();
    TurnSolver::Plan two;   // the plan every world proposed
    two.land_decided = true;
    two.actions = { TfCast("Worldly Tutor", "Craterhoof Behemoth"), TfCast("Llanowar Elves"),
                    TfCast("Worldly Tutor", "Craterhoof Behemoth") };
    TurnSolver::Plan one;   // the same plays with one Tutor kept
    one.land_decided = true;
    one.actions = { TfCast("Worldly Tutor", "Craterhoof Behemoth"), TfCast("Llanowar Elves") };
    TurnSolver::Plan elves;   // a different play (no Tutor at all): also the two-Tutor plan minus instants
    elves.land_decided = true;
    elves.actions = { TfCast("Llanowar Elves") };

    // The incumbent's reduced keys (what FSLineWin stamps as best_spare) hold the one-Tutor plan's root key...
    const std::vector<std::string> spare = nck::SpareInstantKeysOf(two);
    CHECK(std::find(spare.begin(), spare.end(), nck::RootKey(one)) != spare.end());
    CHECK(std::find(spare.begin(), spare.end(), nck::RootKey(elves)) != spare.end());
    // ...and never the incumbent's own key (a plan is not owed a tie against itself).
    CHECK(std::find(spare.begin(), spare.end(), nck::RootKey(two)) == spare.end());
    // The pairwise order: the plan without the extra Tutor ranks first, from either side of the comparison.
    CHECK(nck::SpareInstantPlanOrder(one, two) < 0);
    CHECK(nck::SpareInstantPlanOrder(two, one) > 0);
    // The one-Tutor plan's own reduced keys do not hold the two-Tutor plan (an order, not a symmetric relation).
    const std::vector<std::string> spare_one = nck::SpareInstantKeysOf(one);
    CHECK(std::find(spare_one.begin(), spare_one.end(), nck::RootKey(two)) == spare_one.end());
}

TEST_CASE("tiefix: Fireblast for two Mountains loses the exact tie to the idle main 2 (S9__EE__MBurn__01 r2 B)")
{
    TfLoad();
    TurnSolver::Plan blast;   // `spells[Fireblast]`, its sacrifice pins carried on the action
    blast.actions = { TfCast("Fireblast", "fireblast:29,30|@burn/0/-2/-1") };
    TurnSolver::Plan nocast;  // `(no cast)` / `<pass>`
    REQUIRE(nck::RootKey(nocast) == "<pass>");
    CHECK(nck::SpareInstantPlanOrder(nocast, blast) < 0);
    CHECK(nck::SpareInstantPlanOrder(blast, nocast) > 0);
}

TEST_CASE("tiefix: no order between plans that are not 'the same plan plus instants'")
{
    TfLoad();
    SUBCASE("an added SORCERY is not spare")
    {
        TurnSolver::Plan a;
        a.land_decided = true;
        a.actions = { TfCast("Llanowar Elves") };
        TurnSolver::Plan b = a;
        b.actions.push_back(TfCast("Natural Order"));
        CHECK(nck::SpareInstantPlanOrder(a, b) == 0);
        CHECK(nck::SpareInstantPlanOrder(b, a) == 0);
    }
    SUBCASE("a different instant is a different play, not a spare one")
    {
        TurnSolver::Plan a;
        a.actions = { TfCast("Fireblast", "fireblast:29,30|@burn/0/-2/-1") };
        TurnSolver::Plan b;
        b.actions = { TfCast("Worldly Tutor", "Craterhoof Behemoth") };
        CHECK(nck::SpareInstantPlanOrder(a, b) == 0);
    }
    SUBCASE("a different land decision: no order (the reduced key keeps the land)")
    {
        TurnSolver::Plan a;
        a.land_decided = true;
        a.land_to_play = InternedName("Mountain");
        TurnSolver::Plan b;
        b.land_decided = true;
        b.land_to_play = InternedName("Forest");
        b.actions = { TfCast("Fireblast", "fireblast:29,30|@burn/0/-2/-1") };
        CHECK(nck::SpareInstantPlanOrder(a, b) == 0);
    }
    SUBCASE("the key form: equal keys give no order")
    {
        const std::vector<std::string> none;
        CHECK(nck::SpareInstantOrder("k", none, "k", none) == 0);
        CHECK(nck::SpareInstantOrder("a", none, "b", { "a" }) < 0);
        CHECK(nck::SpareInstantOrder("b", { "a" }, "a", none) > 0);
    }
}

TEST_CASE("tiefix: both new levers are per-job heurarm slots (default ON, =0 off)")
{
    CHECK(heurarm::SlotOf("MTG_FS_SPARE_INSTANT_TIE") == heurarm::FS_SPARE_INSTANT_TIE);
    CHECK(heurarm::SlotOf("MTG_SWL_SPARE_INSTANT_TIE") == heurarm::SWL_SPARE_INSTANT_TIE);
    CHECK(heurarm::FS_SPARE_INSTANT_TIE + 1 == heurarm::SWL_SPARE_INSTANT_TIE);   // adjacent; later folds append after them
    CHECK(heurarm::SWL_SPARE_INSTANT_TIE < heurarm::COUNT);
    const heurarm::Arm saved = heurarm::t_arm;
    heurarm::t_arm[heurarm::FS_SPARE_INSTANT_TIE] = 0;
    heurarm::t_arm[heurarm::SWL_SPARE_INSTANT_TIE] = 0;
    CHECK_FALSE(nck::SpareInstantRootOn());
    CHECK_FALSE(nck::SpareInstantSwlOn());
    heurarm::t_arm[heurarm::FS_SPARE_INSTANT_TIE] = 1;
    heurarm::t_arm[heurarm::SWL_SPARE_INSTANT_TIE] = 1;
    CHECK(nck::SpareInstantRootOn());
    CHECK(nck::SpareInstantSwlOn());
    heurarm::t_arm = saved;
}
