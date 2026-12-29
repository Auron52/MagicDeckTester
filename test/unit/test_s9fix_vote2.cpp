// set9 duel review, vote2 group fixes (logs/duel/s9fix-vote2.md):
//   item 2 -- every appended idle pass is valued 0 beside other plans (the enumerated cast-nothing plan's value), not the
//             -1 "nothing castable" sentinel: s8fix-burn 1b did SolveWithLookahead's AppendSwlIdlePass only; FSLineWin's
//             pre-combat pass, FSLineTail's main-2 pass and NcRootPlans' passes now match it (the lone pass keeps Plan{});
//   item 6 -- the vote's exact-tie cost key ranks a candidate that is another exactly-tied candidate's plan plus one or more
//             INSTANT casts after it (nck::SpareInstantBits; S9__Stompy__MBurn__01 seq 47-50, the second Worldly Tutor).
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void V2Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card V2Card(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

// T5, the land drop spent, two untapped Mountains, Lightning Bolt in hand (a castable plan in either main).
GameState V2Board(bool main2, bool with_bolt)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = main2 ? Phase::PostCombatMain : Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 2; ++k)
    {
        Permanent p;
        p.card = V2Card("Mountain", 1 + k);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    if (with_bolt) { s.players[0].hand.push_back(V2Card("Lightning Bolt", 40)); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(V2Card("Mountain", 900 + k)); }
    return s;
}

const TurnSolver::Plan* V2Pass(const std::vector<TurnSolver::Plan>& plans)
{
    const auto it = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
                                 { return p.actions.empty() && p.land_to_play.empty() && p.dig_choice < 0; });
    return it == plans.end() ? nullptr : &*it;
}

Action V2Cast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    return a;
}
}   // namespace

TEST_CASE("s9fix vote2 item 2: the idle pass appended beside other plans is valued 0 in every host's list")
{
    V2Load();
    SUBCASE("main 2 with a castable Bolt: the do-nothing plan carries 0")
    {
        const std::vector<TurnSolver::Plan> plans = TurnSolver::NcRootPlansForTest(V2Board(true, true), false);
        REQUIRE(plans.size() >= 2);
        const TurnSolver::Plan* pass = V2Pass(plans);
        REQUIRE(pass != nullptr);
        CHECK(pass->value == 0);
    }
    SUBCASE("main 1, the drop spent, a castable Bolt: the appended pass carries 0")
    {
        const std::vector<TurnSolver::Plan> plans = TurnSolver::NcRootPlansForTest(V2Board(false, true), true);
        REQUIRE(plans.size() >= 2);
        const TurnSolver::Plan* pass = V2Pass(plans);
        REQUIRE(pass != nullptr);
        CHECK(pass->land_decided);
        CHECK(pass->value == 0);
    }
    SUBCASE("main 2 with nothing castable: the lone pass keeps Plan{} (-1)")
    {
        const std::vector<TurnSolver::Plan> plans = TurnSolver::NcRootPlansForTest(V2Board(true, false), false);
        const TurnSolver::Plan* pass = V2Pass(plans);
        REQUIRE(pass != nullptr);
        CHECK(pass->value == -1);
    }
}

TEST_CASE("s9fix vote2 item 6: a plan that adds only instant casts to an exactly-tied plan takes the spare-instant bit")
{
    V2Load();
    TurnSolver::Plan one;   // Elves + Natural Order + Worldly Tutor
    one.land_decided = true;
    one.actions = { V2Cast("Llanowar Elves"), V2Cast("Natural Order"), V2Cast("Worldly Tutor") };
    TurnSolver::Plan two = one;   // ... + a second Worldly Tutor
    two.actions.push_back(V2Cast("Worldly Tutor"));
    const std::vector<char> inst_two = { 0, 0, 1, 1 };
    const std::vector<char> inst_one = { 0, 0, 1 };
    const std::string k_one = nck::RootKey(one);
    const std::string k_two = nck::RootKey(two);
    REQUIRE(k_one != k_two);

    const std::vector<std::string> fewer_two = nck::SpareInstantReducedKeys(two, inst_two);
    CHECK(std::find(fewer_two.begin(), fewer_two.end(), k_one) != fewer_two.end());   // one Tutor removed
    CHECK(fewer_two.size() == 2);   // one Tutor removed (either: the same key) or both

    const std::vector<std::vector<std::string>> fewer = { nck::SpareInstantReducedKeys(one, inst_one), fewer_two };
    const std::vector<std::string> keys = { k_one, k_two };
    SUBCASE("exactly tied on every world: the two-Tutor plan takes the bit, the one-Tutor plan does not")
    {
        const std::vector<std::vector<int>> vals = { { 6, 6, 6, 6 }, { 6, 6, 6, 6 } };
        const std::vector<int> b = nck::SpareInstantBits(vals, keys, fewer);
        CHECK(b[0] == 0);
        CHECK(b[1] == 1);
    }
    SUBCASE("one world differs: no bit (the extra instant changed something the search measured)")
    {
        const std::vector<std::vector<int>> vals = { { 6, 6, 6, 6 }, { 6, 5, 6, 6 } };
        const std::vector<int> b = nck::SpareInstantBits(vals, keys, fewer);
        CHECK(b[0] == 0);
        CHECK(b[1] == 0);
    }
    SUBCASE("a SORCERY added is not spare: no reduced key without an instant")
    {
        const std::vector<char> none = { 0, 0, 0, 0 };
        CHECK(nck::SpareInstantReducedKeys(two, none).empty());
    }
}
