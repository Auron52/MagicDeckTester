// P21 (batch 5): the own-upkeep instant window -- Braid of Fire's cumulative-upkeep {R} payload, the end-of-upkeep clear of
// that mana before the draw step (E34), the re-trigger in Paradox Haze's additional upkeep steps (E35), and the refactor
// of the upkeep tutor menu into upkeepwin::Options (byte-identical: Hold at 0, then UpkeepTutorOptions 1..).
// Every TEST_CASE name starts "P21 " (filter: -tc='P21*').
#include <doctest/doctest.h>
#include "mtg_test_seam.h"
#include "ai/AIEngine.h"
#include "ai/MulliganProfile.h"
#include "ai/TurnSolver.h"
#include "ai/UpkeepWindow.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include <string>
#include <vector>

namespace
{

void EnsureCardsP21()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP21(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP21(const std::string& name, int number)
{
    Card c = DefP21(name).card;
    c.m_number = number;
    return c;
}

Card PhP21(const std::string& name, int number)
{
    (void)DefP21(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

Permanent& PutP21(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = CardP21(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// Our turn 4, upkeep about to resolve: 20 life each, `hand` uncastable cards (Paradox Haze, no mana), ten Swamps.
GameState BaseP21(int hand)
{
    EnsureCardsP21();
    GameState s;
    s.active_player_index   = 0;
    s.turn_number           = 4;
    s.phase                 = Phase::PreCombatMain;
    s.players[0].life       = 20;
    s.players[1].life       = 20;
    s.deck_has_sac_tutor    = true;
    s.deck_has_player_auras = true;
    for (int k = 0; k < hand; ++k) { s.players[0].hand.push_back(CardP21("Paradox Haze", 500 + k)); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(PhP21("Swamp", 900 + k)); }
    return s;
}

const Permanent* FindP21(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

}   // namespace

TEST_CASE("P21 Braid of Fire: the parameter parses; War-Riders keeps its own payload")
{
    EnsureCardsP21();
    CHECK(DefP21("Braid of Fire").params.cumulative_upkeep_add_mana == "R");
    CHECK_FALSE(DefP21("Braid of Fire").params.cumulative_upkeep_opp_token);
    CHECK(DefP21("Varchild's War-Riders").params.cumulative_upkeep_add_mana.empty());
}

TEST_CASE("P21 Braid of Fire: each upkeep adds an age counter, then {R} per age counter")
{
    GameState s = BaseP21(0);
    PutP21(s, "Braid of Fire", 30);
    CHECK(PerformUpkeepCumulativeGifts(s) == 1);
    CHECK(FindP21(s, 30)->age_counters == 1);
    CHECK(s.floating_mana.red == 1);
    s.floating_mana = ManaPool{};
    CHECK(PerformUpkeepCumulativeGifts(s) == 2);
    CHECK(FindP21(s, 30)->age_counters == 2);
    CHECK(s.floating_mana.red == 2);
    // The opponent's Braid does nothing on our upkeep.
    GameState t = BaseP21(0);
    PutP21(t, "Braid of Fire", 31, /*controller=*/1);
    CHECK(PerformUpkeepCumulativeGifts(t) == 0);
    CHECK(t.floating_mana.Total() == 0);
    CHECK(FindP21(t, 31)->age_counters == 0);
}

TEST_CASE("P21 E34: Braid's {R} is gone before the draw step, in the rollout and the executor alike")
{
    // End of turn 3: a Braid with one age counter; nothing castable. Next upkeep: two age counters, {R}{R} floated
    // and (no instant to spend it on) emptied at the end of the upkeep step.
    GameState board = BaseP21(2);
    board.turn_number = 3;
    PutP21(board, "Braid of Fire", 30).age_counters = 1;
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(FindP21(ro, 30) != nullptr);
    CHECK(FindP21(ro, 30)->age_counters == 2);
    CHECK(ro.floating_mana.red == 0);
    GameState ex = board;
    ex.turn_number = 4;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    ge.PlayOutFrom(ex, ex.turn_number, GameEngine::ResumeAt::UpkeepTail);
    REQUIRE(FindP21(ex, 30) != nullptr);
    CHECK(FindP21(ex, 30)->age_counters == FindP21(ro, 30)->age_counters);
}

TEST_CASE("P21 E35: Paradox Haze's additional upkeep step re-triggers cumulative upkeep (k, then k+1)")
{
    GameState s = BaseP21(0);
    PutP21(s, "Braid of Fire", 30);
    PutP21(s, "Paradox Haze", 800).chosen_player = 0;
    REQUIRE(ExtraUpkeepStepsFor(s, 0) == 1);
    CHECK(PerformUpkeepCumulativeGifts(s) == 1);
    s.floating_mana = ManaPool{};   // the first step's end-of-step clear
    DothUpkeepCursor cur;
    PerformP17AdditionalUpkeepSteps(s, ExtraUpkeepStepsFor(s, 0), cur);
    CHECK(FindP21(s, 30)->age_counters == 2);   // fails without E35: the extra step never re-ran the loop
    // Nothing was cast in the extra step either, so its {R}{R} is emptied at that step's end.
    CHECK(s.floating_mana.red == 0);
}

TEST_CASE("P21 refactor: upkeepwin::Options is Hold, then UpkeepTutorOptions 1.. (byte-identical menu)")
{
    GameState s = BaseP21(0);
    s.players[0].hand.push_back(CardP21("Mystical Tutor", 600));
    for (int k = 0; k < 3; ++k) { PutP21(s, "Island", 700 + k); }
    const auto old_menu = GameEngine::UpkeepTutorOptions(s);
    const auto new_menu = upkeepwin::Options(s);
    REQUIRE(new_menu.size() == old_menu.size());
    REQUIRE(!new_menu.empty());
    CHECK(new_menu[0].kind == upkeepwin::Option::Kind::Hold);
    for (std::size_t i = 1; i < new_menu.size(); ++i)
    {
        CHECK(new_menu[i].kind == upkeepwin::Option::Kind::Tutor);
        CHECK(new_menu[i].number == old_menu[i].first);
        CHECK(new_menu[i].target == old_menu[i].second);
    }
}
