// Control decks W1-4 (2026-12-24): permanents, statics and upkeep triggers.
//   * E22: cumulative upkeep age counters go through the counter doubler (Doubling Season).
//   * The batch's permanent cards (Nightmare, Lashwrithe, Phyrexian Arena, Assemble the Legion, Squee, Shrine of
//     Burning Rage, Alhammarret's Archive, Aetherflux Reservoir, Tormod's Crypt, Ratchet Bomb, Atemsis, Thalia and The
//     Gitrog Monster, Murmuring Bosk).
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& PDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
const GenericProvider& PGen()
{
    static const GenericProvider p;
    return p;
}
GameState PBoard()
{
    GameState s;
    s.m_provider          = &PGen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (int k = 0; k < 10; ++k)
    {
        Card c = PDef("Island").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
Card PCard(const std::string& name, int number)
{
    Card c = PDef(name).card;
    c.m_number = number;
    return c;
}
Permanent& PPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = PCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Permanent* PFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int PTokens(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.is_token && p.controller_index == controller) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("W1-4 E22: Doubling Season doubles a cumulative upkeep's age counter")
{
    GameState s = PBoard();
    PPut(s, "Varchild's War-Riders", 10);
    PPut(s, "Doubling Season", 11);
    PerformUpkeepCumulativeGifts(s);
    REQUIRE(PFind(s, 10) != nullptr);                // paid (the provider's default vs the passive opponent)
    CHECK(PFind(s, 10)->age_counters == 2);          // fails before E22: a bare ++ put one
    CHECK(PTokens(s, 1) == 2);                       // "for each age counter": two Survivors
}

TEST_CASE("W1-4 Nightmare: power and toughness equal the Swamps you control, live, not counting itself")
{
    GameState s = PBoard();
    const CardDefinition& nm = PDef("Nightmare");
    PPut(s, "Nightmare", 10);
    CHECK(DynamicBasePower(nm, s, 0) == 0);          // no Swamps: a 0/0 (dies to the SBA)
    CHECK(DynamicBaseToughness(nm, s, 0) == 0);
    PPut(s, "Swamp", 1); PPut(s, "Swamp", 2); PPut(s, "Island", 3);
    PPut(s, "Swamp", 4, /*controller=*/1);           // an opponent's Swamp: not "you control"
    CHECK(DynamicBasePower(nm, s, 0) == 2);
    CHECK(DynamicBaseToughness(nm, s, 0) == 2);
    PPut(s, "Swamp", 5);                             // a land drop pumps it at once
    CHECK(DynamicBasePower(nm, s, 0) == 3);
    CHECK(PDef("Nightmare").card.HasKeyword(Keyword::Flying));
}
