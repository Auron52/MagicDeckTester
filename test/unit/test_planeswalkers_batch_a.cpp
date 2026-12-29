// Unit tests for the Planeswalkers deck, batch A (2026-12-24):
//   * Doubling Season x planeswalker entry loyalty (EntryLoyalty / PutEntryLoyalty): x2^N, loyalty COSTS undoubled.
//   * Oath of Nissa: the noncreature ETB dig (creature / land / planeswalker) and the any-colour walker payment
//     (WalkerAnyColorCost inside EffectiveSpellCost).
//   * Oath of Liliana: the ETB edict on the opponent and the end-step Zombie off the "a walker entered" bit.
//   * Interplanar Beacon: "whenever you cast a planeswalker spell, gain 1 life" (FireOnCastTriggers).
//   * PlaneswalkersProvider routing + its Oath of Nissa dig ranking; the target-player index mapping.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& PwDef(const char* name)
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
Card PwCard(const char* name, int number)
{
    Card c = PwDef(name).card;
    c.m_number = number;
    return c;
}
int PwPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = PwCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int PwPutBear(GameState& s, int number, int controller, int toughness = 2)
{
    Permanent p;
    p.card.m_name = "Test Bear";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = 2;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState PwBase()
{
    PwDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 2412;
    return s;
}
const PlaneswalkersProvider& g_planeswalkers_for_test()
{
    static const PlaneswalkersProvider prov;
    return prov;
}
int CountNamed(const GameState& s, const char* name, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == controller && p.card.m_name == name) { ++n; } }
    return n;
}
int CountSubtype(const GameState& s, const char* sub, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller) { continue; }
        for (const std::string& t : p.card.m_subtypes) { if (t == sub) { ++n; break; } }
    }
    return n;
}
}  // namespace

TEST_CASE("Planeswalkers batch A: card data")
{
    const CardDefinition& nissa = PwDef("Oath of Nissa");
    CHECK(nissa.card.m_mana_cost.green == 1);
    CHECK(nissa.card.m_mana_cost.ManaValue() == 1);
    CHECK(nissa.card.HasSupertype(Supertype::Legendary));
    CHECK(nissa.params.etb_dig_count == 3);
    CHECK(nissa.params.walker_spells_any_color_mana);
    const CardDefinition& lili = PwDef("Oath of Liliana");
    CHECK(lili.card.m_mana_cost.black == 1);
    CHECK(lili.card.m_mana_cost.generic == 2);
    CHECK(lili.params.etb_each_opponent_sacrifices_creature);
    CHECK(lili.params.endstep_walker_entered_zombie);
    const CardDefinition& beacon = PwDef("Interplanar Beacon");
    CHECK(beacon.card.IsLand());
    CHECK(beacon.params.cast_planeswalker_gain_life == 1);
}

TEST_CASE("Doubling Season: a planeswalker ENTERS with doubled loyalty (x2 per Season); the bit is set")
{
    GameState s = PwBase();
    const CardDefinition& gid = PwDef("Gideon, Ally of Zendikar");
    CHECK(EntryLoyalty(s, 0, gid) == 4);
    PwPut(s, "Doubling Season", 10);
    CHECK(EntryLoyalty(s, 0, gid) == 8);
    PwPut(s, "Doubling Season", 11);
    CHECK(EntryLoyalty(s, 0, gid) == 16);
    // The opponent's Season does not double OUR walker.
    CHECK(EntryLoyalty(s, 1, gid) == 4);

    Permanent w;
    w.card = PwCard("Gideon, Ally of Zendikar", 20);
    w.controller_index = w.owner_index = 0;
    CHECK_FALSE(static_cast<bool>(s.players[0].walker_entered_this_turn));
    PutEntryLoyalty(s, w, gid);
    CHECK(w.loyalty == 16);
    int mirror = -1;
    for (const Counter& c : w.counters) { if (c.type == Counter::Type::Loyalty) { mirror = c.count; } }
    CHECK(mirror == 16);
    CHECK(static_cast<bool>(s.players[0].walker_entered_this_turn));
    CHECK_FALSE(static_cast<bool>(s.players[1].walker_entered_this_turn));
}

TEST_CASE("Doubling Season: a +N loyalty COST is not doubled")
{
    GameState s = PwBase();
    PwPut(s, "Doubling Season", 10);
    const CardDefinition& gid = PwDef("Gideon, Ally of Zendikar");
    Permanent w;
    w.card = PwCard("Gideon, Ally of Zendikar", 20);
    w.controller_index = w.owner_index = 0;
    PutEntryLoyalty(s, w, gid);
    s.battlefield.push_back(w);
    REQUIRE(gid.params.loyalty_abilities[0].delta == 1);
    ApplyLoyaltyAbility(s, 0, 20, 0);
    int loyalty = -1;
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == 20) { loyalty = p.loyalty; } }
    CHECK(loyalty == 9);   // 8 (doubled entry) + 1 (the cost, undoubled)
}

TEST_CASE("CardMatchesTypeName: Planeswalker is a card TYPE")
{
    CHECK(CardMatchesTypeName(PwDef("Gideon, Ally of Zendikar").card, "Planeswalker"));
    CHECK_FALSE(CardMatchesTypeName(PwDef("Doubling Season").card, "Planeswalker"));
}

TEST_CASE("Oath of Nissa: any mana pays a planeswalker spell's coloured pips; other spells unchanged")
{
    GameState s = PwBase();
    const CardDefinition& gid = PwDef("Gideon, Ally of Zendikar");
    const CardDefinition& ds  = PwDef("Doubling Season");
    ManaCost before = EffectiveSpellCost(gid, s);
    CHECK(before.white == 2);
    CHECK(before.generic == 2);
    PwPut(s, "Oath of Nissa", 30);
    ManaCost after = EffectiveSpellCost(gid, s);
    CHECK(after.white == 0);
    CHECK(after.generic == 4);
    CHECK(after.ManaValue() == 4);
    ManaCost ds_cost = EffectiveSpellCost(ds, s);
    CHECK(ds_cost.green == 1);   // not a planeswalker spell
    // The opponent's Oath does not help us.
    GameState t = PwBase();
    PwPut(t, "Oath of Nissa", 30, 1);
    CHECK(EffectiveSpellCost(gid, t).white == 2);
}

TEST_CASE("Oath of Nissa ETB: look at three, take a creature / land / planeswalker, rest to the bottom")
{
    GameState s = PwBase();
    s.m_provider = &g_planeswalkers_for_test();
    Library& lib = s.players[0].library;
    lib = Library();
    lib.push_back(PwCard("Doubling Season", 40));            // not a legal pick
    lib.push_back(PwCard("Forest", 41));                     // land
    lib.push_back(PwCard("Gideon, Ally of Zendikar", 42));   // planeswalker: ranked first
    lib.push_back(PwCard("Forest", 43));                     // not looked at
    const int oi = PwPut(s, "Oath of Nissa", 30);
    FireOwnEtbTriggers(s, 0, oi, std::string(), -1);
    bool gideon_in_hand = false;
    for (const Card& c : s.players[0].hand) { if (c.m_number == 42) { gideon_in_hand = true; } }
    CHECK(gideon_in_hand);
    REQUIRE(s.players[0].library.size() == 3);
    CHECK(s.players[0].library[0].m_number == 43);   // the unlooked card is now on top
}

TEST_CASE("PlaneswalkersProvider: dig ranking planeswalker > land (short) > creature, name-deduplicated")
{
    GameState s = PwBase();
    const DecisionProvider& prov = g_planeswalkers_for_test();
    std::vector<Card> ex = { PwCard("Birds of Paradise", 1), PwCard("Forest", 2), PwCard("Forest", 3),
                             PwCard("Gideon, Ally of Zendikar", 4) };
    const std::vector<int> ranked = prov.EtbDigCandidates(s, 0, ex, { 0, 1, 2, 3 });
    REQUIRE(ranked.size() == 3);
    CHECK(ranked[0] == 3);
    CHECK(ranked[1] == 1);
    CHECK(ranked[2] == 0);
    CHECK(prov.SearchesWalkerCastActivation());
    CHECK(prov.ImplementsRequiredHeuristic(RequiredHeuristic::EtbDigPick));
}

TEST_CASE("Oath of Liliana ETB: the opponent sacrifices a creature (lowest toughness)")
{
    GameState s = PwBase();
    PwPutBear(s, 50, 1, 3);
    PwPutBear(s, 51, 1, 1);
    const int oi = PwPut(s, "Oath of Liliana", 31);
    FireOwnEtbTriggers(s, 0, oi, std::string(), -1);
    bool big = false, small = false;
    for (const Permanent& p : s.battlefield)
    { if (p.card.m_number == 50) { big = true; } if (p.card.m_number == 51) { small = true; } }
    CHECK(big);
    CHECK_FALSE(small);
}

TEST_CASE("Oath of Liliana end step: a Zombie only if a walker entered under our control this turn")
{
    GameState s = PwBase();
    PwPut(s, "Oath of Liliana", 31);
    PerformEndStepWalkerZombies(s);
    CHECK(CountSubtype(s, "Zombie", 0) == 0);
    s.players[0].walker_entered_this_turn = true;
    PerformEndStepWalkerZombies(s);
    CHECK(CountSubtype(s, "Zombie", 0) == 1);
    // Doubling Season doubles the token.
    PwPut(s, "Doubling Season", 10);
    PerformEndStepWalkerZombies(s);
    CHECK(CountSubtype(s, "Zombie", 0) == 3);
    // The OPPONENT's walker bit does not arm our Oath.
    GameState t = PwBase();
    PwPut(t, "Oath of Liliana", 31);
    t.players[1].walker_entered_this_turn = true;
    PerformEndStepWalkerZombies(t);
    CHECK(CountSubtype(t, "Zombie", 0) == 0);
}

TEST_CASE("Interplanar Beacon: casting a planeswalker spell gains 1 life per Beacon; other spells do not")
{
    GameState s = PwBase();
    PwPut(s, "Interplanar Beacon", 60);
    PwPut(s, "Interplanar Beacon", 61);
    FireOnCastTriggers(s, PwDef("Doubling Season"), 5);
    CHECK(s.players[0].life == 20);
    FireOnCastTriggers(s, PwDef("Gideon, Ally of Zendikar"), 4);
    CHECK(s.players[0].life == 22);
    CHECK(CountNamed(s, "Interplanar Beacon", 0) == 2);
}

TEST_CASE("Routing: the Planeswalkers list routes to PlaneswalkersProvider")
{
    PwDef("Forest");
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Planeswalkers/Planeswalkers.cod"));
    CHECK(std::string(DetectDecisionProvider(d).Name()) == "Planeswalkers");
}

TEST_CASE("Target-player axis: player_target 0 = the controller, 1 = the opponent")
{
    CHECK(LoyaltyTargetPlayerIndex(0, 0) == 0);
    CHECK(LoyaltyTargetPlayerIndex(0, 1) == 1);
    CHECK(LoyaltyTargetPlayerIndex(1, 1) == 0);
}
