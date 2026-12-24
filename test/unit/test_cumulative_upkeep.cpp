// Varchild's War-Riders cumulative upkeep is a PROVIDER decision (DecisionProvider::
// PaysCumulativeUpkeep), not an engine rule. USER 2026-09-30: *"even Varchild's should be done with a
// provider heuristic in theory. At least this is a helpful way to design it for the future when we do
// 1v1."* Both arms run on the SAME board: the default provider must pay (the opponent gets one
// Survivor per age counter and the War-Riders stays), and a provider that declines must sacrifice it
// (CR 702.24a: the age counter goes on first, then pay-or-sacrifice). The pay arm is the control -- a
// decline test with no arm that pays could pass because nothing ran.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <algorithm>

namespace
{
void EnsureCardsLoadedCU()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

struct DeclineUpkeepProvider : public GenericProvider
{
    bool PaysCumulativeUpkeep(const GameState&, int) const override { return false; }
};

GameState VarchildBoard(const DecisionProvider* prov)
{
    GameState s;
    s.active_player_index = 0;
    s.m_provider = prov;
    const CardDefinition* d = CardDatabase::Instance().Lookup("Varchild's War-Riders");
    REQUIRE(d != nullptr);
    Permanent p;
    p.card             = d->card;
    p.card.m_number    = 100;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
    return s;
}

int CountControlledBy(const GameState& s, int who)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == who) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("Cumulative upkeep: the default provider pays, a declining provider sacrifices")
{
    EnsureCardsLoadedCU();

    // Control arm: pay. Two upkeeps -> 1 then 2 Survivors for the opponent, War-Riders stays.
    GameState pay = VarchildBoard(&DefaultProvider());
    PerformUpkeepCumulativeGifts(pay);
    CHECK(CountControlledBy(pay, 0) == 1);
    CHECK(CountControlledBy(pay, 1) == 1);
    PerformUpkeepCumulativeGifts(pay);
    CHECK(CountControlledBy(pay, 1) == 3);
    CHECK(pay.battlefield.front().age_counters == 2);

    // Decline arm: sacrificed to OUR graveyard, the opponent gets nothing.
    DeclineUpkeepProvider decline;
    GameState dec = VarchildBoard(&decline);
    PerformUpkeepCumulativeGifts(dec);
    CHECK(CountControlledBy(dec, 0) == 0);
    CHECK(CountControlledBy(dec, 1) == 0);
    REQUIRE(dec.players[0].graveyard.size() == 1);
    CHECK(dec.players[0].graveyard.front().m_name.str() == "Varchild's War-Riders");
}

TEST_CASE("Upkeep priority does not offer a trick aimed at a creature still in hand")
{
    EnsureCardsLoadedCU();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::Beginning;
    s.step = Step::Upkeep;
    s.m_provider = &DefaultProvider();

    auto put = [&](const std::string& name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    };
    put("Snow-Covered Mountain", 101);
    put("Snow-Covered Mountain", 102);
    const CardDefinition* rage = CardDatabase::Instance().Lookup("Temur Battle Rage");
    const CardDefinition* titan = CardDatabase::Instance().Lookup("Inferno Titan");
    REQUIRE(rage != nullptr);
    REQUIRE(titan != nullptr);
    Card r = rage->card;
    r.m_number = 103;
    Card t = titan->card;
    t.m_number = 104;
    s.players[0].hand.push_back(r);
    s.players[0].hand.push_back(t);

    const auto before = TurnSolver::CollectPrioritySpellActions(s);
    CHECK(std::none_of(before.begin(), before.end(), [](const Action& a)
    { return a.card_name == "Temur Battle Rage"; }));

    put("Inferno Titan", 105);
    const auto after = TurnSolver::CollectPrioritySpellActions(s);
    CHECK(std::any_of(after.begin(), after.end(), [](const Action& a)
    { return a.card_name == "Temur Battle Rage" && a.enchant_target == 105; }));
    CHECK(std::none_of(after.begin(), after.end(), [](const Action& a)
    { return a.card_name == "Temur Battle Rage" && !a.trick_hand_target.empty(); }));
}

TEST_CASE("Braid upkeep mana can pump a creature before the draw step")
{
    EnsureCardsLoadedCU();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::Beginning;
    s.step = Step::Upkeep;
    s.m_provider = &DefaultProvider();
    auto put = [&](const std::string& name, int number)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Permanent p;
        p.card = d->card;
        p.card.m_number = number;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    };
    put("Braid of Fire", 101);
    put("Inferno Titan", 102);
    put("Akroma, Angel of Fury", 103);
    const CardDefinition* faced = CardDatabase::Instance().Lookup("Akroma, Angel of Fury (Face-down)");
    REQUIRE(faced != nullptr);
    s.battlefield.back().card = faced->card;
    s.battlefield.back().card.m_number = 103;
    PerformUpkeepCumulativeRedMana(s);
    REQUIRE(s.floating_mana.red == 1);
    const auto offered = GameEngine::UpkeepFirebreathOptions(s);
    REQUIRE(std::find(offered.begin(), offered.end(), 102) != offered.end());
    CHECK(std::find(offered.begin(), offered.end(), 103) == offered.end());
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    CHECK_FALSE(game.ActivateUpkeepFirebreath(s, 103));
    REQUIRE(game.ActivateUpkeepFirebreath(s, 102));
    CHECK(s.battlefield[1].temp_power_bonus == 1);
    CHECK(s.floating_mana.red == 0);
    CrossManaBoundary(s, 0);
    CHECK(s.battlefield[1].temp_power_bonus == 1);
}

TEST_CASE("Moltensteel can pay life for a Firebreathing activation in upkeep")
{
    EnsureCardsLoadedCU();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::Beginning;
    s.step = Step::Upkeep;
    s.m_provider = &DefaultProvider();
    s.players[0].life = 20;
    const CardDefinition* d = CardDatabase::Instance().Lookup("Moltensteel Dragon");
    REQUIRE(d != nullptr);
    Permanent p;
    p.card = d->card;
    p.card.m_number = 201;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
    GameState mana = s;
    mana.floating_mana.red = 1;
    const auto offered = GameEngine::UpkeepFirebreathOptions(s);
    REQUIRE(std::find(offered.begin(), offered.end(), 201) != offered.end());
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine game(ai);
    REQUIRE(game.ActivateUpkeepFirebreath(mana, 201));   // mana pays the {R/P} before life does
    CHECK(mana.players[0].life == 20);
    CHECK(mana.floating_mana.red == 0);
    REQUIRE(game.ActivateUpkeepFirebreath(s, 201));
    CHECK(s.players[0].life == 18);
    CHECK(s.battlefield[0].temp_power_bonus == 1);
}
