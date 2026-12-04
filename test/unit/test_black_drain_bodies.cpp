// Unit tests for Black Drain's bodies + Phyrexian Arena (2026-12-04):
//   * Phyrexian Arena -- "At the beginning of your upkeep, you draw a card and lose 1 life." One trigger PER
//     ARENA (CardParams::upkeep_draw / upkeep_life_loss), resolved by PerformUpkeepDrawLoseLife in BOTH the
//     executor's GameEngine::UpkeepStep and the rollout's SimulateEndAndStartNextTurn (lockstep).
//   * Divinity of Pride -- the Serra Ascendant life-threshold static at 25: an 8/8 at >= 25 life, a 4/4 below.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <string>

namespace
{
const CardDefinition& BdDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card BdCard(const char* name, int number)
{
    Card c = BdDef(name).card;
    c.m_number = number;
    return c;
}
int BdPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = BdCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState BdBase(int library_cards = 10)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < library_cards; ++k) { s.players[0].library.push_back(BdCard("Swamp", 900 + k)); }
    return s;
}
}   // namespace

TEST_CASE("Phyrexian Arena: loads with upkeep_draw 1 / upkeep_life_loss 1")
{
    const CardDefinition& a = BdDef("Phyrexian Arena");
    CHECK(a.params.upkeep_draw == 1);
    CHECK(a.params.upkeep_life_loss == 1);
    CHECK(a.card.m_mana_cost.ManaValue() == 3);
}

TEST_CASE("Phyrexian Arena: each copy draws a card and loses 1 life at our upkeep -- executor and rollout agree")
{
    GameState base = BdBase();
    BdPut(base, "Phyrexian Arena", 50);
    BdPut(base, "Phyrexian Arena", 51);
    BdPut(base, "Swamp", 52);

    // Executor: the upkeep step alone (UpkeepStep's top, ahead of the draw step).
    GameState exec = base;
    exec.phase = Phase::Beginning;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    MtgTestSeam::GeUpkeepStep(ge, exec);
    CHECK_FALSE(exec.player_lost_on_draw);
    CHECK(exec.players[0].hand.size() == 2u);           // two Arenas, two draws
    CHECK(exec.players[0].library.size() == 8u);
    CHECK(exec.players[0].life == 18);                  // one life per Arena
    CHECK(exec.players[0].cards_drawn_this_turn == 2);

    // Rollout: the whole crossing (our end, the opponent's notional turn, our untap, upkeep AND draw step).
    GameState roll = base;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    CHECK(roll.players[0].hand.size() == 3u);           // two Arena draws + the draw step's
    CHECK(roll.players[0].library.size() == 7u);
    CHECK(roll.players[0].life == 18);
}

TEST_CASE("Phyrexian Arena: an empty library at the upkeep draw loses the game, as the draw step does")
{
    GameState s = BdBase(0);
    BdPut(s, "Phyrexian Arena", 50);
    CHECK_FALSE(PerformUpkeepDrawLoseLife(s));
    CHECK(s.player_lost_on_draw);

    GameState roll = BdBase(0);
    BdPut(roll, "Phyrexian Arena", 50);
    CHECK_FALSE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
}

TEST_CASE("Phyrexian Arena: a deck without the param is untouched (no draw, no life change)")
{
    GameState s = BdBase();
    BdPut(s, "Swamp", 52);
    CHECK(PerformUpkeepDrawLoseLife(s));
    CHECK(s.players[0].hand.empty());
    CHECK(s.players[0].life == 20);
}

TEST_CASE("Divinity of Pride: an 8/8 at 25 or more life, a 4/4 below -- re-read continuously")
{
    GameState s = BdBase();
    const int i = BdPut(s, "Divinity of Pride", 60);
    CHECK(BdDef("Divinity of Pride").card.m_mana_cost.ManaValue() == 5);
    s.players[0].life = 25;
    CHECK(CombatPowerOf(s.battlefield[i], s) == 8);
    CHECK(CombatToughnessOf(s.battlefield[i], s) == 8);
    s.players[0].life = 24;
    CHECK(CombatPowerOf(s.battlefield[i], s) == 4);
    CHECK(CombatToughnessOf(s.battlefield[i], s) == 4);
    s.players[0].life = 40;
    CHECK(CombatPowerOf(s.battlefield[i], s) == 8);
    // The opponent's life total is not "you": a high opponent life does nothing.
    s.players[0].life = 10;
    s.players[1].life = 40;
    CHECK(CombatPowerOf(s.battlefield[i], s) == 4);
}

TEST_CASE("Divinity of Pride: the five {W/B} hybrid pips count 5 toward devotion to black")
{
    GameState s = BdBase();
    BdPut(s, "Divinity of Pride", 60);
    BdPut(s, "Phyrexian Obliterator", 61);
    CHECK(DevotionTo(s, 0, "B") == 9);
}

TEST_CASE("Vampire Nighthawk and Phyrexian Obliterator load as vanilla bodies with their printed stats")
{
    const CardDefinition& n = BdDef("Vampire Nighthawk");
    CHECK(n.card.m_power.value_or(-1) == 2);
    CHECK(n.card.m_toughness.value_or(-1) == 3);
    CHECK(n.card.HasKeyword(Keyword::Lifelink));
    const CardDefinition& o = BdDef("Phyrexian Obliterator");
    CHECK(o.card.m_power.value_or(-1) == 5);
    CHECK(o.card.m_toughness.value_or(-1) == 5);
    CHECK(o.card.m_mana_cost.ManaValue() == 4);
}
