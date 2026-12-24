// Unit tests for the Planeswalkers deck, batch B2 (2026-12-24):
//   * Nissa, Voice of Zendikar: +1 0/1 Plant (Doubling Season doubles it); -2 a +1/+1 counter on each own creature
//     (doubler-aware); -7 gain X life and draw X, X = our lands.
//   * Elspeth, Sun's Champion: +1 three 1/1 Soldiers; -3 destroy all creatures with power >= 4 (human-only: not
//     enumerated autonomously); -7 the +2/+2 emblem (Gideon's emblem_team_pump machinery).
//   * Sorin, Grim Nemesis: +1 reveal top to hand, each opponent loses its mana value; -X (human-only) X damage + X
//     life; -9 N lifelink Vampire Knights, N = the highest life total.
//   * Vraska the Unseen: +1 loyalty only; -3 destroy target nonland permanent (human-only); -7 three Assassins whose
//     combat damage to a player wins (won_by_effect) in the shared combat core, and the attack projection sees it.
#include <doctest/doctest.h>

#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& B2Def(const char* name)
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
Card B2Card(const char* name, int number)
{
    Card c = B2Def(name).card;
    c.m_number = number;
    return c;
}
int B2Put(GameState& s, const char* name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = B2Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int B2PutWalker(GameState& s, const char* name, int number, int loyalty)
{
    const int i = B2Put(s, name, number);
    s.battlefield[static_cast<std::size_t>(i)].loyalty = loyalty;
    s.battlefield[static_cast<std::size_t>(i)].counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    return i;
}
int B2PutCreature(GameState& s, int number, int controller, int power, int toughness)
{
    Permanent p;
    p.card.m_name = "Test Body " + std::to_string(power) + "/" + std::to_string(toughness);
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState B2Base()
{
    B2Def("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 2412;
    return s;
}
const Permanent* B2Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int B2Ability(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
int B2CountTokens(const GameState& s, const char* subtype, int controller = 0)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller || !p.is_token) { continue; }
        for (const std::string& st : p.card.m_subtypes) { if (st == subtype) { ++n; break; } }
    }
    return n;
}
bool B2Enumerates(const GameState& s, int walker_number, int ability)
{
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker_number && a.loyalty_ability == ability)
        { return true; }
    }
    return false;
}
}  // namespace

TEST_CASE("Planeswalkers batch B2: card data")
{
    const CardDefinition& nissa = B2Def("Nissa, Voice of Zendikar");
    CHECK(nissa.card.m_mana_cost.ManaValue() == 3);
    CHECK(nissa.card.m_mana_cost.green == 2);
    CHECK(nissa.params.loyalty_start == 3);
    REQUIRE(nissa.params.loyalty_abilities.size() == 3);
    CHECK(nissa.params.loyalty_abilities[2].delta == -7);
    const CardDefinition& elspeth = B2Def("Elspeth, Sun's Champion");
    CHECK(elspeth.card.m_mana_cost.ManaValue() == 6);
    CHECK(elspeth.card.m_mana_cost.white == 2);
    CHECK(elspeth.params.loyalty_start == 4);
    REQUIRE(elspeth.params.loyalty_abilities.size() == 3);
    CHECK(elspeth.params.loyalty_abilities[2].effect == "emblem_team_pump");
    CHECK(elspeth.params.loyalty_abilities[2].amount == 2);
    CHECK(LoyaltyAbilityText(elspeth.params.loyalty_abilities[2]).find("flying") != std::string::npos);
    const CardDefinition& sorin = B2Def("Sorin, Grim Nemesis");
    CHECK(sorin.card.m_mana_cost.ManaValue() == 6);
    CHECK(sorin.card.m_mana_cost.white == 1);
    CHECK(sorin.card.m_mana_cost.black == 1);
    CHECK(sorin.params.loyalty_start == 6);
    REQUIRE(sorin.params.loyalty_abilities.size() == 3);
    CHECK(LoyaltyAbilityText(sorin.params.loyalty_abilities[1]).rfind("-X:", 0) == 0);
    CHECK(sorin.params.loyalty_abilities[2].delta == -9);
    const CardDefinition& vraska = B2Def("Vraska the Unseen");
    CHECK(vraska.card.m_mana_cost.ManaValue() == 5);
    CHECK(vraska.card.m_mana_cost.black == 1);
    CHECK(vraska.card.m_mana_cost.green == 1);
    CHECK(vraska.params.loyalty_start == 5);
    REQUIRE(vraska.params.loyalty_abilities.size() == 3);
    // Vraska +1 shares Ajani Vengeant's loyalty_only effect but prints her own text.
    CHECK(LoyaltyAbilityText(vraska.params.loyalty_abilities[0]).find("Vraska") != std::string::npos);
    CHECK(LoyaltyAbilityText(B2Def("Ajani Vengeant").params.loyalty_abilities[0]).find("untap") != std::string::npos);
    const CardDefinition& assassin = B2Def("1/1 Assassin Token");
    CHECK(assassin.params.combat_damage_player_loses_game);
}

TEST_CASE("Nissa, Voice of Zendikar +1: a 0/1 Plant, summoning-sick, doubled by Doubling Season")
{
    const int ab = B2Ability(B2Def("Nissa, Voice of Zendikar"), "plant_token_01");
    REQUIRE(ab == 0);
    GameState s = B2Base();
    B2PutWalker(s, "Nissa, Voice of Zendikar", 20, 3);
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(B2Find(s, 20)->loyalty == 4);
    REQUIRE(B2CountTokens(s, "Plant") == 1);
    for (const Permanent& p : s.battlefield)
    {
        if (!p.is_token) { continue; }
        CHECK(p.card.m_power == 0);
        CHECK(p.card.m_toughness == 1);
        CHECK(p.card.HasColor(Color::Green));
        CHECK(p.entered_this_turn);
    }
    GameState t = B2Base();
    B2Put(t, "Doubling Season", 30);
    B2PutWalker(t, "Nissa, Voice of Zendikar", 20, 3);
    ApplyLoyaltyAbility(t, 0, 20, ab);
    CHECK(B2CountTokens(t, "Plant") == 2);
    CHECK(B2Find(t, 20)->loyalty == 4);   // the +1 cost is not doubled
}

TEST_CASE("Nissa, Voice of Zendikar -2: a +1/+1 counter on each creature we control (doubler-aware)")
{
    const int ab = B2Ability(B2Def("Nissa, Voice of Zendikar"), "counter_each_own_creature");
    REQUIRE(ab == 1);
    GameState s = B2Base();
    B2PutWalker(s, "Nissa, Voice of Zendikar", 20, 3);
    B2PutCreature(s, 30, 0, 1, 1);
    B2PutCreature(s, 31, 0, 2, 2);
    B2PutCreature(s, 1030, 1, 2, 2);
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(B2Find(s, 20)->loyalty == 1);
    CHECK(B2Find(s, 30)->EffectivePower() == 2);
    CHECK(B2Find(s, 31)->EffectivePower() == 3);
    CHECK(B2Find(s, 1030)->EffectivePower() == 2);   // the opponent's creature: untouched

    GameState t = B2Base();
    B2Put(t, "Doubling Season", 40);
    B2PutWalker(t, "Nissa, Voice of Zendikar", 20, 3);
    B2PutCreature(t, 30, 0, 1, 1);
    ApplyLoyaltyAbility(t, 0, 20, ab);
    CHECK(B2Find(t, 30)->EffectivePower() == 3);   // two counters
}

TEST_CASE("Nissa, Voice of Zendikar -7: gain X life and draw X, X = lands we control")
{
    const int ab = B2Ability(B2Def("Nissa, Voice of Zendikar"), "gain_draw_per_land");
    REQUIRE(ab == 2);
    GameState s = B2Base();
    B2PutWalker(s, "Nissa, Voice of Zendikar", 20, 7);
    B2Put(s, "Forest", 21);
    B2Put(s, "Forest", 22, 0, true);
    B2Put(s, "Island", 23);
    B2Put(s, "Forest", 1001, 1);   // the opponent's land does not count
    Library& lib = s.players[0].library;
    lib = Library();
    for (int i = 0; i < 6; ++i) { lib.push_back(B2Card("Forest", 60 + i)); }
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(s.players[0].life == 23);
    CHECK(s.players[0].hand.size() == 3);
    CHECK(s.players[0].library.size() == 3);
    CHECK(B2Find(s, 20) == nullptr);   // -7 from 7: Nissa dies
}

TEST_CASE("Elspeth, Sun's Champion +1 and -7")
{
    const CardDefinition& e = B2Def("Elspeth, Sun's Champion");
    GameState s = B2Base();
    B2PutWalker(s, "Elspeth, Sun's Champion", 20, 4);
    ApplyLoyaltyAbility(s, 0, 20, B2Ability(e, "soldier_tokens_11"));
    CHECK(B2Find(s, 20)->loyalty == 5);
    CHECK(B2CountTokens(s, "Soldier") == 3);

    GameState d = B2Base();
    B2Put(d, "Doubling Season", 30);
    B2PutWalker(d, "Elspeth, Sun's Champion", 20, 8);
    ApplyLoyaltyAbility(d, 0, 20, B2Ability(e, "soldier_tokens_11"));
    CHECK(B2CountTokens(d, "Soldier") == 6);

    GameState t = B2Base();
    B2PutWalker(t, "Elspeth, Sun's Champion", 20, 8);
    const int body = B2PutCreature(t, 31, 0, 1, 1);
    (void)body;
    ApplyLoyaltyAbility(t, 0, 20, B2Ability(e, "emblem_team_pump"));
    CHECK(t.players[0].emblem_team_pump == 2);
    CHECK(t.players[1].emblem_team_pump == 0);
    CHECK(CombatPowerOf(*B2Find(t, 31), t) == 3);
    CHECK(B2Find(t, 20)->loyalty == 1);
}

TEST_CASE("Elspeth, Sun's Champion -3: destroys every creature with power 4 or greater")
{
    const CardDefinition& e = B2Def("Elspeth, Sun's Champion");
    const int ab = B2Ability(e, "destroy_creatures_power_ge");
    REQUIRE(ab == 1);
    GameState s = B2Base();
    B2PutWalker(s, "Elspeth, Sun's Champion", 20, 4);
    B2PutCreature(s, 30, 0, 4, 4);
    B2PutCreature(s, 31, 0, 3, 3);
    B2PutCreature(s, 1030, 1, 6, 6);
    CHECK(B2Enumerates(s, 20, 0));
    CHECK(B2Enumerates(s, 20, ab));   // batch C2: an opponent creature with power >= 4 (the free-turn lens)
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(B2Find(s, 20)->loyalty == 1);
    CHECK(B2Find(s, 30) == nullptr);
    CHECK(B2Find(s, 31) != nullptr);
    CHECK(B2Find(s, 1030) == nullptr);
}

TEST_CASE("Sorin, Grim Nemesis +1: the top card to hand; each opponent loses its mana value")
{
    const int ab = B2Ability(B2Def("Sorin, Grim Nemesis"), "reveal_top_to_hand_opp_loses_mv");
    REQUIRE(ab == 0);
    GameState s = B2Base();
    B2PutWalker(s, "Sorin, Grim Nemesis", 20, 6);
    Library& lib = s.players[0].library;
    lib = Library();
    lib.push_back(B2Card("Ajani Vengeant", 60));   // MV 4: on top
    lib.push_back(B2Card("Forest", 61));
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(B2Find(s, 20)->loyalty == 7);
    REQUIRE(s.players[0].hand.size() == 1);
    CHECK(s.players[0].hand[0].m_number == 60);
    CHECK(s.players[1].life == 16);
    CHECK(s.players[0].life == 20);
    CHECK(s.players[0].cards_drawn_this_turn == 0);   // a put into hand, not a draw

    GameState t = B2Base();
    B2PutWalker(t, "Sorin, Grim Nemesis", 20, 6);
    t.players[0].library = Library();
    t.players[0].library.push_back(B2Card("Forest", 61));
    ApplyLoyaltyAbility(t, 0, 20, ab);
    CHECK(t.players[1].life == 20);   // a land: mana value 0
    CHECK(t.players[0].hand.size() == 1);

    GameState u = B2Base();
    B2PutWalker(u, "Sorin, Grim Nemesis", 20, 6);
    u.players[0].library = Library();
    ApplyLoyaltyAbility(u, 0, 20, ab);   // empty library: nothing, no deck-out
    CHECK(u.players[1].life == 20);
    CHECK(u.players[0].hand.empty());
    CHECK(B2Find(u, 20)->loyalty == 7);
}

TEST_CASE("Sorin, Grim Nemesis -X: X loyalty, X damage, X life")
{
    const int ab = B2Ability(B2Def("Sorin, Grim Nemesis"), "damage_x_creature_or_walker_gain_life");
    REQUIRE(ab == 1);
    GameState s = B2Base();
    B2PutWalker(s, "Sorin, Grim Nemesis", 20, 6);
    B2PutCreature(s, 1030, 1, 2, 3);
    CHECK(B2Enumerates(s, 20, 0));
    CHECK(B2Enumerates(s, 20, 2) == false);   // -9 from 6: unpayable
    CHECK(B2Enumerates(s, 20, ab));   // batch C2: at the opponent creature (the free-turn lens)
    ApplyLoyaltyAbility(s, 0, 20, ab, 0, std::string(), false, /*count=X*/ 3);
    CHECK(B2Find(s, 20)->loyalty == 3);
    CHECK(B2Find(s, 1030) == nullptr);   // 3 damage kills the 2/3 (the default target: an opponent creature)
    CHECK(s.players[0].life == 23);
}

TEST_CASE("Sorin, Grim Nemesis -9: N lifelink Vampire Knights, N = the highest life total, doubled")
{
    const int ab = B2Ability(B2Def("Sorin, Grim Nemesis"), "vampire_knight_tokens_highest_life");
    REQUIRE(ab == 2);
    GameState s = B2Base();
    s.players[0].life = 23;
    B2PutWalker(s, "Sorin, Grim Nemesis", 20, 12);
    CHECK(B2Enumerates(s, 20, ab));
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(B2Find(s, 20)->loyalty == 3);
    CHECK(B2CountTokens(s, "Vampire") == 23);
    for (const Permanent& p : s.battlefield)
    {
        if (!p.is_token) { continue; }
        CHECK(p.card.HasKeyword(Keyword::Lifelink));
        CHECK(p.entered_this_turn);
    }

    GameState t = B2Base();
    t.players[1].life = 25;   // the OPPONENT's total is the highest: all players count
    B2Put(t, "Doubling Season", 30);
    B2PutWalker(t, "Sorin, Grim Nemesis", 20, 9);
    ApplyLoyaltyAbility(t, 0, 20, ab);
    CHECK(B2CountTokens(t, "Vampire") == 50);
    CHECK(B2Find(t, 20) == nullptr);   // -9 from 9
}

TEST_CASE("Vraska the Unseen +1 (loyalty only) and -3 (destroy target nonland permanent)")
{
    const CardDefinition& v = B2Def("Vraska the Unseen");
    GameState s = B2Base();
    B2PutWalker(s, "Vraska the Unseen", 20, 5);
    B2PutCreature(s, 1030, 1, 2, 2);
    CHECK(B2Enumerates(s, 20, 0));
    CHECK(B2Enumerates(s, 20, 1));   // -3 at the opponent's nonland permanent (batch C2, the free-turn lens)
    ApplyLoyaltyAbility(s, 0, 20, 0);
    CHECK(B2Find(s, 20)->loyalty == 6);
    CHECK(s.players[1].life == 20);

    GameState t = B2Base();
    B2PutWalker(t, "Vraska the Unseen", 20, 5);
    B2PutCreature(t, 1030, 1, 2, 2);
    ApplyLoyaltyAbility(t, 0, 20, B2Ability(v, "destroy_target_nonland_permanent"));
    CHECK(B2Find(t, 20)->loyalty == 2);
    CHECK(B2Find(t, 1030) == nullptr);   // the default target: the opponent's nonland permanent
}

TEST_CASE("Vraska the Unseen -7: three Assassins; one connecting wins in both damage-step shapes")
{
    const int ab = B2Ability(B2Def("Vraska the Unseen"), "assassin_tokens");
    REQUIRE(ab == 2);
    GameState s = B2Base();
    B2Put(s, "Doubling Season", 30);
    B2PutWalker(s, "Vraska the Unseen", 20, 10);
    CHECK(B2Enumerates(s, 20, ab));
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(B2Find(s, 20)->loyalty == 3);
    CHECK(B2CountTokens(s, "Assassin") == 6);
    int carriers = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (!p.is_token) { continue; }
        CHECK(p.entered_this_turn);   // summoning-sick: they attack next turn
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.combat_damage_player_loses_game) { ++carriers; }
    }
    CHECK(carriers == 6);
    CHECK(TurnSolver::ProjectedAttackDamageForTest(s) < s.players[1].life);   // sick: no attack this turn
    CHECK_FALSE(OpponentHasLost(s));

    // Next turn: the tokens can attack. The projection reads the connect as lethal, and the shared combat core wins.
    for (Permanent& p : s.battlefield) { p.entered_this_turn = false; }
    CHECK(TurnSolver::ProjectedAttackDamageForTest(s) >= s.players[1].life);
    std::vector<int> atk;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].is_token) { atk.push_back(i); atk.resize(1); break; } }
    REQUIRE(atk.size() == 1);
    ResolveCombatDamage(s, atk, 0, false);
    CHECK(s.players[1].life == 19);
    CHECK(s.won_by_effect);
    CHECK(OpponentHasLost(s));

    // A 0-power carrier does not connect: no loss.
    GameState t = B2Base();
    Permanent z;
    z.card = B2Card("1/1 Assassin Token", 900);
    z.card.m_power = 0;
    z.controller_index = z.owner_index = 0;
    z.is_token = true;
    t.battlefield.push_back(z);
    ResolveCombatDamage(t, { 0 }, 0, false);
    CHECK_FALSE(t.won_by_effect);
}
