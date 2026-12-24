// Control decks W1-4 (2026-12-24): land-entry engine fixes and the land cards of the batch.
//   * E12: a counted landfall payload (Scute Swarm's six lands, Field of the Dead's seven names) reads the board AS THE
//     LAND ENTERED -- before a Karoo's own bounce shrinks it, and with a fetchland cracked on play still counted.
//   * Field of the Dead (landfall_if_distinct_land_names 7).
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/DecisionProviders.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& LDef(const std::string& name)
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
const GenericProvider& LGen()
{
    static const GenericProvider p;
    return p;
}
GameState LBoard()
{
    GameState s;
    s.m_provider          = &LGen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}
void LPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = LDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
}
int LCount(const GameState& s, const std::string& name, int controller = 0)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == controller && p.card.m_name.str() == name) { ++n; } }
    return n;
}
int LTokens(const GameState& s, const std::string& sub)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.is_token && CardHasSubtype(p.card, sub)) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("W1-4 E12: a Karoo entering as the sixth land makes Scute Swarm copy itself before the bounce")
{
    GameState s = LBoard();
    LPut(s, "Scute Swarm", 1);
    for (int i = 0; i < 5; ++i) { LPut(s, "Forest", 10 + i); }
    // Gruul Turf enters (6 lands), then returns a land: the landfall trigger is ordered first (a dominance).
    EnterLand(s, LDef("Gruul Turf"), 20, /*resolve_full_etb=*/true);
    CHECK(LCount(s, "Scute Swarm") == 2);    // fails before E12: the bounce left 5 lands and an Insect was made
    // The Swarm copy is itself an Insect token, so count only the plain 1/1 Insects (none: the copy replaced it).
    int plain_insects = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.is_token && CardHasSubtype(p.card, "Insect") && p.card.m_name.str() != "Scute Swarm") { ++plain_insects; } }
    CHECK(plain_insects == 0);
    CHECK(LTokens(s, "Insect") == 1);         // the copy token
}

TEST_CASE("W1-4 E12: the entry census is per land and disarmed after use")
{
    GameState s = LBoard();
    LPut(s, "Scute Swarm", 1);
    for (int i = 0; i < 4; ++i) { LPut(s, "Forest", 10 + i); }
    ArmLandfallEntryCensus(s, 0, 99);        // armed for a land that never fires
    EnterLand(s, LDef("Forest"), 20);        // 5 lands, a different number: the live board, an Insect
    CHECK(LTokens(s, "Insect") == 1);
    CHECK(g_landfall_entry_census.land_number == 0);
}

TEST_CASE("W1-4 E13: the drop re-arm cap is lifted while a drop is open, not only under Fastbond")
{
    GameState s = LBoard();
    s.deck_has_static_land_drops = true;
    s.players[0].bonus_land_drops_this_turn = 5;   // Azusa (+2) + three Explorations (+3): six drops
    s.players[0].lands_played_this_turn     = 5;
    CHECK(TurnSolver::DropRearmUnbounded(s));      // fails before E13: 6 drops is not > kUnlimitedDrops
    s.players[0].lands_played_this_turn = 6;
    CHECK_FALSE(TurnSolver::DropRearmUnbounded(s));   // every drop spent: the cap binds again (nothing to re-arm)
    s.players[0].bonus_land_drops_this_turn = kUnlimitedDrops;   // Fastbond: as before
    CHECK(TurnSolver::DropRearmUnbounded(s));
    s.deck_has_static_land_drops = false;
    CHECK_FALSE(TurnSolver::DropRearmUnbounded(s));
}

TEST_CASE("W1-4 Field of the Dead: a Zombie only with seven or more land NAMES, the entering land and the Field counted")
{
    GameState s = LBoard();
    LPut(s, "Field of the Dead", 1);
    const char* basics[] = { "Plains", "Island", "Swamp", "Mountain", "Forest" };
    for (int i = 0; i < 5; ++i) { LPut(s, basics[i], 10 + i); }
    EnterLand(s, LDef("Plains"), 20);                  // a duplicate name: 6 names among 7 lands
    CHECK(LTokens(s, "Zombie") == 0);
    EnterLand(s, LDef("Gruul Turf"), 21);              // the 7th name (no bounce on this route): one Zombie
    CHECK(LTokens(s, "Zombie") == 1);
    for (const Permanent& p : s.battlefield)
    { if (p.is_token) { CHECK(p.entered_this_turn); CHECK(p.card.m_power.value_or(0) == 2); } }
}

TEST_CASE("W1-4 Field of the Dead: entering as the seventh name, it triggers for itself; two Fields make two")
{
    GameState s = LBoard();
    const char* names[] = { "Plains", "Island", "Swamp", "Mountain", "Forest", "Gruul Turf" };
    for (int i = 0; i < 6; ++i) { LPut(s, names[i], 10 + i); }
    EnterLand(s, LDef("Field of the Dead"), 30);
    CHECK(LTokens(s, "Zombie") == 1);
    EnterLand(s, LDef("Field of the Dead"), 31);       // both Fields trigger for the second one
    CHECK(LTokens(s, "Zombie") == 3);
}

TEST_CASE("W1-4 Field of the Dead: the opponent's lands never count, and their land drops do not trigger ours")
{
    GameState s = LBoard();
    LPut(s, "Field of the Dead", 1);
    const char* names[] = { "Plains", "Island", "Swamp", "Mountain", "Forest", "Gruul Turf" };
    for (int i = 0; i < 6; ++i) { LPut(s, names[i], 10 + i, /*controller=*/1); }
    EnterLand(s, LDef("Plains"), 20);                   // ours: 2 names
    CHECK(LTokens(s, "Zombie") == 0);
}

TEST_CASE("W1-4 E12 + Field: a Karoo as the seventh name makes a Zombie before it bounces a land")
{
    GameState s = LBoard();
    LPut(s, "Field of the Dead", 1);
    const char* basics[] = { "Plains", "Island", "Swamp", "Mountain", "Forest" };
    for (int i = 0; i < 5; ++i) { LPut(s, basics[i], 10 + i); }
    EnterLand(s, LDef("Gruul Turf"), 20, /*resolve_full_etb=*/true);
    CHECK(LTokens(s, "Zombie") == 1);                  // the census is the board as the Turf entered (7 names)
}
