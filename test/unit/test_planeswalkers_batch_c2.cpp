// Unit tests for the Planeswalkers deck, batch C2 (2026-12-24):
//   * Narset, Parter of Veils: static inert; -2 look at the top four, take a noncreature nonland card (the shared
//     look-take dig: the searched pick pin, the rest to the bottom in the keyed random order).
//   * Teferi, Time Raveler: static inert; +1 loyalty only (printed text); -3 return up to one artifact / creature /
//     enchantment to its owner's hand, draw a card (none / own non-token / opponent targets searched).
//   * The free-turn lens applied to the earlier removal abilities: Chandra Nalaar -X, Sorin, Grim Nemesis -X, Vraska the
//     Unseen -3 (opponent targets enumerated, identity-folded) and Elspeth, Sun's Champion -3 (enumerated when an
//     opponent creature has power >= 4).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/ProviderHeuristicRequired.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& C2Def(const char* name)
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
Card C2Card(const char* name, int number)
{
    Card c = C2Def(name).card;
    c.m_number = number;
    return c;
}
int C2Put(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = C2Card(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int C2PutWalker(GameState& s, const char* name, int number, int loyalty)
{
    const int i = C2Put(s, name, number);
    s.battlefield[static_cast<std::size_t>(i)].loyalty = loyalty;
    s.battlefield[static_cast<std::size_t>(i)].counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    return i;
}
int C2PutBody(GameState& s, int number, int controller, int power, int toughness, bool token = false)
{
    Permanent p;
    p.card.m_name = "Test Body " + std::to_string(power) + "/" + std::to_string(toughness);
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    p.is_token = token;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState C2Base()
{
    C2Def("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 2412;
    return s;
}
const Permanent* C2Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int C2Ability(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
std::vector<Action> C2Activations(const GameState& s, int walker_number, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker_number && a.loyalty_ability == ability)
        { out.push_back(a); }
    }
    return out;
}
bool C2HandHas(const GameState& s, const char* name, int who = 0)
{
    for (const Card& c : s.players[static_cast<std::size_t>(who)].hand) { if (c.m_name == name) { return true; } }
    return false;
}
constexpr int kOpp = opponentdeck::kNumberBase;   // the opponent's card band
}  // namespace

TEST_CASE("Planeswalkers batch C2: card data")
{
    const CardDefinition& n = C2Def("Narset, Parter of Veils");
    CHECK(n.card.m_mana_cost.ManaValue() == 3);
    CHECK(n.card.m_mana_cost.blue == 2);
    CHECK(n.params.loyalty_start == 5);
    REQUIRE(n.params.loyalty_abilities.size() == 1);
    CHECK(n.params.loyalty_abilities[0].delta == -2);
    CHECK(n.params.loyalty_abilities[0].amount == 4);
    CHECK(LoyaltyEffectIsLookTakeDig(n.params.loyalty_abilities[0].effect));
    const CardDefinition& t = C2Def("Teferi, Time Raveler");
    CHECK(t.card.m_mana_cost.ManaValue() == 3);
    CHECK(t.params.loyalty_start == 4);
    REQUIRE(t.params.loyalty_abilities.size() == 2);
    CHECK(t.params.loyalty_abilities[0].effect == "loyalty_only");
    CHECK(LoyaltyAbilityText(t.params.loyalty_abilities[0]).find("sorcery spells as though they had flash")
          != std::string::npos);
    CHECK(t.params.loyalty_abilities[1].delta == -3);
    CHECK(LoyaltyAbilityText(t.params.loyalty_abilities[1]).rfind("-3: return up to one target", 0) == 0);
    // The NoncreatureNonland filter on printed cards.
    CHECK(CardMatchesTypeName(C2Def("Doubling Season").card, "NoncreatureNonland"));
    CHECK(CardMatchesTypeName(C2Def("Karn Liberated").card, "NoncreatureNonland"));
    CHECK_FALSE(CardMatchesTypeName(C2Def("Birds of Paradise").card, "NoncreatureNonland"));
    CHECK_FALSE(CardMatchesTypeName(C2Def("Forest").card, "NoncreatureNonland"));
    // The required-heuristic carrier reaches Narset's loyalty dig (RequiredHeuristic::EtbDigPick).
    CHECK(RequiredHeuristicSpecOf(RequiredHeuristic::EtbDigPick).carried_by(n.params));
    CHECK(LoyaltyEffectPutsInHand(n.params.loyalty_abilities[0].effect));
    CHECK(LoyaltyEffectPutsInHand(t.params.loyalty_abilities[1].effect));
}

TEST_CASE("Narset -2: takes a noncreature nonland card (the searched pick pin); the rest go to the bottom")
{
    const int ab = C2Ability(C2Def("Narset, Parter of Veils"), "dig_noncreature_nonland_bottom_random");
    REQUIRE(ab == 0);
    auto setup = [](GameState& s) {
        C2PutWalker(s, "Narset, Parter of Veils", 20, 5);
        Library& lib = s.players[0].library;
        lib.push_back(C2Card("Forest", 1));
        lib.push_back(C2Card("Birds of Paradise", 2));
        lib.push_back(C2Card("Doubling Season", 3));
        lib.push_back(C2Card("Oath of Nissa", 4));
        lib.push_back(C2Card("Island", 5));   // the fifth card: not looked at
    };
    GameState s = C2Base();
    setup(s);
    CHECK_FALSE(C2Activations(s, 20, ab).empty());
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(C2Find(s, 20)->loyalty == 3);
    REQUIRE(s.players[0].hand.size() == 1);
    CHECK(s.players[0].hand[0].m_name == "Doubling Season");   // the default pick: the first match (no deck provider)
    REQUIRE(s.players[0].library.size() == 4);
    CHECK(s.players[0].library[0].m_name == "Island");          // the unlooked card is now on top
    std::vector<std::string> bottom;
    for (std::size_t i = 1; i < 4; ++i) { bottom.push_back(s.players[0].library[i].m_name.str()); }
    std::sort(bottom.begin(), bottom.end());
    CHECK(bottom == std::vector<std::string>{ "Birds of Paradise", "Forest", "Oath of Nissa" });

    GameState t = C2Base();
    setup(t);
    {
        const ScriptedEtbDig pin(1);   // the searched axis' second legal pick
        ApplyLoyaltyAbility(t, 0, 20, ab);
    }
    REQUIRE(t.players[0].hand.size() == 1);
    CHECK(t.players[0].hand[0].m_name == "Oath of Nissa");

    // A whiff (no noncreature nonland card among the four) is legal: -2 loyalty, the four to the bottom.
    GameState u = C2Base();
    C2PutWalker(u, "Narset, Parter of Veils", 20, 5);
    for (int i = 0; i < 4; ++i) { u.players[0].library.push_back(C2Card(i % 2 ? "Forest" : "Birds of Paradise", 1 + i)); }
    u.players[0].library.push_back(C2Card("Karn Liberated", 9));
    CHECK_FALSE(C2Activations(u, 20, ab).empty());
    ApplyLoyaltyAbility(u, 0, 20, ab);
    CHECK(C2Find(u, 20)->loyalty == 3);
    CHECK(u.players[0].hand.empty());
    CHECK(u.players[0].library[0].m_name == "Karn Liberated");
}

TEST_CASE("Teferi +1 is loyalty only; -3 options: none, own non-token, opponent (own token folded)")
{
    const CardDefinition& tef = C2Def("Teferi, Time Raveler");
    const int plus = C2Ability(tef, "loyalty_only");
    const int bounce = C2Ability(tef, "bounce_up_to_one_art_cre_ench_draw");
    REQUIRE(plus == 0);
    REQUIRE(bounce == 1);
    GameState s = C2Base();
    C2PutWalker(s, "Teferi, Time Raveler", 20, 4);
    C2Put(s, "Oath of Nissa", 21);
    C2Put(s, "Doubling Season", 22);
    C2Put(s, "Doubling Season", 23);                 // identical to #22: one identity class
    C2PutBody(s, 1001, 0, 1, 1, /*token=*/true);     // an own token: dominated by "none"
    C2PutBody(s, GameState::kFirstOppSpawnNumber + 1, 1, 2, 2);
    C2Put(s, "Forest", 24);                          // a land: never a target
    s.players[0].library.push_back(C2Card("Island", 5));
    s.players[0].library.push_back(C2Card("Island", 6));
    const std::vector<Action> acts = C2Activations(s, 20, bounce);
    CHECK(acts.size() == 4);   // none + Oath + Doubling Season + the opponent's creature
    int none = 0, own = 0, opp = 0;
    for (const Action& a : acts)
    {
        if (a.chosen_x == 1 && a.enchant_target == 0) { ++none; continue; }
        CHECK(a.enchant_target != 1001);
        CHECK(a.enchant_target != 24);
        (a.enchant_target == GameState::kFirstOppSpawnNumber + 1 ? opp : own) += 1;
    }
    CHECK(none == 1);
    CHECK(own == 2);
    CHECK(opp == 1);

    GameState p = s;
    ApplyLoyaltyAbility(p, 0, 20, plus);
    CHECK(C2Find(p, 20)->loyalty == 5);
    CHECK(p.players[0].hand.empty());

    // A pinned own Oath of Nissa: to our hand, then the draw.
    GameState a = s;
    ApplyLoyaltyAbility(a, 0, 20, bounce, 21);
    CHECK(C2Find(a, 20)->loyalty == 1);
    CHECK(C2Find(a, 21) == nullptr);
    CHECK(C2HandHas(a, "Oath of Nissa"));
    CHECK(a.players[0].hand.size() == 2);
    CHECK(a.players[0].library.size() == 1);

    // "Up to one" with no target (chosen_x 1 -> count 0): the draw only.
    GameState b = s;
    ApplyLoyaltyAbility(b, 0, 20, bounce, 0, std::string(), false, /*count=*/0);
    CHECK(b.players[0].hand.size() == 1);
    CHECK(C2Find(b, 21) != nullptr);
    CHECK(C2Find(b, GameState::kFirstOppSpawnNumber + 1) != nullptr);

    // The opponent's spawn token ceases to exist.
    GameState c = s;
    ApplyLoyaltyAbility(c, 0, 20, bounce, GameState::kFirstOppSpawnNumber + 1);
    CHECK(C2Find(c, GameState::kFirstOppSpawnNumber + 1) == nullptr);
    CHECK(c.players[1].hand.empty());
    CHECK(c.players[0].hand.size() == 1);
}

TEST_CASE("Chandra Nalaar -X at opponent creatures: X in 1..lethal (over-lethal folded), own creatures not targeted")
{
    const int ab = C2Ability(C2Def("Chandra Nalaar"), "damage_x_target_creature");
    REQUIRE(ab == 1);
    GameState s = C2Base();
    C2PutWalker(s, "Chandra Nalaar", 20, 6);
    C2PutBody(s, 30, 0, 2, 2);                       // ours: never targeted autonomously
    C2PutBody(s, kOpp + 1, 1, 2, 2);
    C2PutBody(s, kOpp + 2, 1, 2, 2);                 // identical to kOpp+1: one class
    const int marked = C2PutBody(s, kOpp + 3, 1, 3, 3);
    s.battlefield[static_cast<std::size_t>(marked)].damage = 1;   // lethal 2 left
    const std::vector<Action> acts = C2Activations(s, 20, ab);
    CHECK(acts.size() == 4);   // (2/2 class) X = 1, 2 ; (damaged 3/3) X = 1, 2
    for (const Action& a : acts)
    {
        CHECK(a.enchant_target != 30);
        CHECK(a.chosen_x >= 2);   // X >= 1
        CHECK(a.chosen_x <= 3);   // X <= lethal
    }
    // The pinned target with the searched X.
    ApplyLoyaltyAbility(s, 0, 20, ab, kOpp + 3, std::string(), false, /*count=X*/ 2);
    CHECK(C2Find(s, 20)->loyalty == 4);
    CHECK(C2Find(s, kOpp + 3) == nullptr);
    CHECK(C2Find(s, kOpp + 1) != nullptr);
    CHECK(C2Find(s, 30) != nullptr);

    // Nothing of the opponent's: no autonomous -X (own creatures are human-play only).
    GameState t = C2Base();
    C2PutWalker(t, "Chandra Nalaar", 20, 6);
    C2PutBody(t, 30, 0, 2, 2);
    CHECK(C2Activations(t, 20, ab).empty());
}

TEST_CASE("Sorin, Grim Nemesis -X at opponent creatures: every X in 1..loyalty; the pinned target")
{
    const int ab = C2Ability(C2Def("Sorin, Grim Nemesis"), "damage_x_creature_or_walker_gain_life");
    GameState s = C2Base();
    C2PutWalker(s, "Sorin, Grim Nemesis", 20, 6);
    C2PutBody(s, 30, 0, 1, 1);
    C2PutBody(s, kOpp + 1, 1, 2, 2);
    C2PutBody(s, kOpp + 2, 1, 4, 4);
    const std::vector<Action> acts = C2Activations(s, 20, ab);
    CHECK(acts.size() == 12);   // two opponent classes x X in 1..6
    for (const Action& a : acts) { CHECK(a.enchant_target != 30); CHECK(a.enchant_target != 20); }
    ApplyLoyaltyAbility(s, 0, 20, ab, kOpp + 2, std::string(), false, /*count=X*/ 5);
    CHECK(C2Find(s, 20)->loyalty == 1);
    CHECK(C2Find(s, kOpp + 2) == nullptr);
    CHECK(C2Find(s, kOpp + 1) != nullptr);
    CHECK(s.players[0].life == 25);

    GameState t = C2Base();
    C2PutWalker(t, "Sorin, Grim Nemesis", 20, 6);
    CHECK(C2Activations(t, 20, ab).empty());   // only Sorin himself is a legal target: human play only
}

TEST_CASE("Vraska the Unseen -3 at opponent nonland permanents (identity-folded); the pinned target")
{
    const int ab = C2Ability(C2Def("Vraska the Unseen"), "destroy_target_nonland_permanent");
    GameState s = C2Base();
    C2PutWalker(s, "Vraska the Unseen", 20, 5);
    C2Put(s, "Doubling Season", 21);                 // ours: never targeted autonomously
    C2PutBody(s, kOpp + 1, 1, 1, 1);
    C2PutBody(s, kOpp + 2, 1, 1, 1);                 // one class with kOpp+1
    C2PutBody(s, kOpp + 3, 1, 2, 2);
    C2Put(s, "Forest", kOpp + 4, 1);                 // a land: never
    const std::vector<Action> acts = C2Activations(s, 20, ab);
    CHECK(acts.size() == 2);
    for (const Action& a : acts)
    { CHECK((a.enchant_target == kOpp + 1 || a.enchant_target == kOpp + 2 || a.enchant_target == kOpp + 3)); }
    ApplyLoyaltyAbility(s, 0, 20, ab, kOpp + 3);
    CHECK(C2Find(s, kOpp + 3) == nullptr);
    CHECK(C2Find(s, kOpp + 1) != nullptr);
    CHECK(C2Find(s, 21) != nullptr);
    CHECK(C2Find(s, 20)->loyalty == 2);
}

TEST_CASE("Elspeth, Sun's Champion -3: enumerated only when an opponent creature has power 4 or more")
{
    const int ab = C2Ability(C2Def("Elspeth, Sun's Champion"), "destroy_creatures_power_ge");
    GameState s = C2Base();
    C2PutWalker(s, "Elspeth, Sun's Champion", 20, 4);
    C2PutBody(s, 30, 0, 5, 5);                       // ours, power 5: no reason by itself
    C2PutBody(s, GameState::kFirstOppSpawnNumber + 1, 1, 3, 3);
    CHECK(C2Activations(s, 20, ab).empty());
    C2PutBody(s, GameState::kFirstOppSpawnNumber + 2, 1, 4, 4);   // the pattern-7 spawn
    CHECK(C2Activations(s, 20, ab).size() == 1);
}

TEST_CASE("Planeswalkers batch C2: free-turn trait audit unchanged")
{
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Planeswalkers/Planeswalkers.cod"));
    CHECK(GoldFishRunner::DeckMayLockOpponent(d));
    CHECK_FALSE(GoldFishRunner::DeckLockNeedsLandStrip(d));
}
