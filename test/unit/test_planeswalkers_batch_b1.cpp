// Unit tests for the Planeswalkers deck, batch B1 (2026-12-24):
//   * Ajani Vengeant: +1 loyalty-only; -2 3 damage + 3 life on the target-player axis; -7 destroy all lands target
//     player controls (and the FREE TURNS lock-trait audit).
//   * Chandra Nalaar: +1 1 damage to target player; -X (human-only X cost); -8 10 to the player and each creature
//     that player controls.
//   * Ral Zarek: +1 the mana layer's untap (tapped source by need, else the pre-tap fold); -2; -7 coin-flip extra turns.
//   * Interplanar Beacon's fed mode as a planeswalker cost transform (BeaconWalkerFixCost); Reflecting Pool reflects it.
//   * PlaneswalkersProvider's self-target prune.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& B1Def(const char* name)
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
Card B1Card(const char* name, int number)
{
    Card c = B1Def(name).card;
    c.m_number = number;
    return c;
}
int B1Put(GameState& s, const char* name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = B1Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int B1PutWalker(GameState& s, const char* name, int number, int loyalty)
{
    const int i = B1Put(s, name, number);
    s.battlefield[static_cast<std::size_t>(i)].loyalty = loyalty;
    s.battlefield[static_cast<std::size_t>(i)].counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    return i;
}
int B1PutBear(GameState& s, int number, int controller, int toughness = 2)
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
GameState B1Base()
{
    B1Def("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 2412;
    return s;
}
const Permanent* B1Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int B1AbilityIndex(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
int B1CountLands(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == controller && p.card.IsLand()) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("Planeswalkers batch B1: card data")
{
    const CardDefinition& ajani = B1Def("Ajani Vengeant");
    CHECK(ajani.card.m_mana_cost.ManaValue() == 4);
    CHECK(ajani.card.m_mana_cost.red == 1);
    CHECK(ajani.card.m_mana_cost.white == 1);
    CHECK(ajani.params.loyalty_start == 3);
    REQUIRE(ajani.params.loyalty_abilities.size() == 3);
    CHECK(ajani.params.loyalty_abilities[1].target_player);
    CHECK(ajani.params.loyalty_abilities[2].delta == -7);
    const CardDefinition& chandra = B1Def("Chandra Nalaar");
    CHECK(chandra.card.m_mana_cost.ManaValue() == 5);
    CHECK(chandra.card.m_mana_cost.red == 2);
    CHECK(chandra.params.loyalty_start == 6);
    REQUIRE(chandra.params.loyalty_abilities.size() == 3);
    CHECK(chandra.params.loyalty_abilities[2].amount == 10);
    const CardDefinition& ral = B1Def("Ral Zarek");
    CHECK(ral.card.m_mana_cost.blue == 1);
    CHECK(ral.card.m_mana_cost.red == 1);
    CHECK(ral.params.loyalty_start == 4);
    REQUIRE(ral.params.loyalty_abilities.size() == 3);
    CHECK(ral.params.loyalty_abilities[2].amount == 5);
    CHECK(B1Def("Interplanar Beacon").params.fed_two_colors_walker_only);
    CHECK(LoyaltyAbilityText(chandra.params.loyalty_abilities[1]).rfind("-X:", 0) == 0);
}

TEST_CASE("Ajani Vengeant +1: loyalty only")
{
    GameState s = B1Base();
    B1PutWalker(s, "Ajani Vengeant", 20, 3);
    B1Put(s, "Forest", 21, 0, /*tapped=*/true);
    ApplyLoyaltyAbility(s, 0, 20, 0);
    CHECK(B1Find(s, 20)->loyalty == 4);
    CHECK(B1Find(s, 21)->tapped);
    CHECK(s.players[0].life == 20);
    CHECK(s.players[1].life == 20);
}

TEST_CASE("Ajani Vengeant -2: 3 damage to the targeted player, gain 3 either way")
{
    const int ab = B1AbilityIndex(B1Def("Ajani Vengeant"), "damage_any_target_gain_life");
    REQUIRE(ab == 1);
    GameState s = B1Base();
    B1PutWalker(s, "Ajani Vengeant", 20, 3);
    ApplyLoyaltyAbility(s, 0, 20, ab, 0, std::string(), false, -1, /*player_target=*/1);
    CHECK(s.players[1].life == 17);
    CHECK(s.players[0].life == 23);
    CHECK(B1Find(s, 20)->loyalty == 1);

    GameState t = B1Base();
    B1PutWalker(t, "Ajani Vengeant", 20, 3);
    ApplyLoyaltyAbility(t, 0, 20, ab, 0, std::string(), false, -1, /*player_target=*/0);
    CHECK(t.players[1].life == 20);
    CHECK(t.players[0].life == 20);   // 3 damage, 3 life
}

TEST_CASE("Ajani Vengeant -7: destroy all lands the targeted player controls; the lock trait sees it")
{
    const int ab = B1AbilityIndex(B1Def("Ajani Vengeant"), "destroy_all_lands_target_player");
    REQUIRE(ab == 2);
    GameState s = B1Base();
    B1PutWalker(s, "Ajani Vengeant", 20, 8);
    B1Put(s, "Forest", 21, 0);
    B1Put(s, "Island", 22, 0);
    B1Put(s, "Forest", 1001, 1);
    B1Put(s, "Mountain", 1002, 1);
    ApplyLoyaltyAbility(s, 0, 20, ab, 0, std::string(), false, -1, /*player_target=*/1);
    CHECK(B1CountLands(s, 1) == 0);
    CHECK(B1CountLands(s, 0) == 2);
    CHECK(s.players[1].graveyard.size() == 2);
    CHECK(B1Find(s, 20)->loyalty == 1);

    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Planeswalkers/Planeswalkers.cod"));
    CHECK(GoldFishRunner::DeckMayLockOpponent(d));
}

TEST_CASE("Chandra Nalaar +1 and -8: the targeted player and that player's creatures")
{
    const CardDefinition& c = B1Def("Chandra Nalaar");
    GameState s = B1Base();
    B1PutWalker(s, "Chandra Nalaar", 20, 12);
    ApplyLoyaltyAbility(s, 0, 20, B1AbilityIndex(c, "damage_target_player"), 0, std::string(), false, -1, 1);
    CHECK(s.players[1].life == 19);
    CHECK(B1Find(s, 20)->loyalty == 13);

    GameState t = B1Base();
    B1PutWalker(t, "Chandra Nalaar", 20, 8);
    B1PutBear(t, 30, 0);
    B1PutBear(t, 1030, 1);
    B1PutBear(t, 1031, 1, /*toughness=*/12);
    ApplyLoyaltyAbility(t, 0, 20, B1AbilityIndex(c, "damage_target_player_and_creatures"), 0, std::string(), false,
                        -1, 1);
    CHECK(t.players[1].life == 10);
    CHECK(B1Find(t, 30) != nullptr);     // ours untouched
    CHECK(B1Find(t, 1030) == nullptr);   // 10 damage kills a 2/2
    REQUIRE(B1Find(t, 1031) != nullptr);
    CHECK(B1Find(t, 1031)->damage == 10);
    CHECK(B1Find(t, 20) == nullptr);     // -8 from 8: Chandra dies (CR 704.5i)
}

TEST_CASE("Chandra Nalaar -X: X is the loyalty cost; needs a creature")
{
    const CardDefinition& c = B1Def("Chandra Nalaar");
    const int ab = B1AbilityIndex(c, "damage_x_target_creature");
    REQUIRE(ab == 1);
    GameState s = B1Base();
    B1PutWalker(s, "Chandra Nalaar", 20, 6);
    ApplyLoyaltyAbility(s, 0, 20, ab, 0, std::string(), false, /*count=X*/ 2);
    CHECK(B1Find(s, 20)->loyalty == 6);   // no creature: not activatable
    B1PutBear(s, 1030, 1);
    ApplyLoyaltyAbility(s, 0, 20, ab, 0, std::string(), false, 2);
    CHECK(B1Find(s, 20)->loyalty == 4);
    CHECK(B1Find(s, 1030) == nullptr);
}

TEST_CASE("Ral Zarek +1: untaps the tapped mana source the hand needs; else the pre-tap fold")
{
    const int ab = B1AbilityIndex(B1Def("Ral Zarek"), "untap_own_mana_permanent");
    REQUIRE(ab == 0);
    GameState s = B1Base();
    B1PutWalker(s, "Ral Zarek", 20, 4);
    B1Put(s, "Mountain", 21, 0, true);
    B1Put(s, "Island", 22, 0, true);
    B1Put(s, "Mountain", 23, 0, false);
    s.players[0].hand.push_back(B1Card("Oko, Thief of Crowns", 50));   // {1}{G}{U}: blue is short
    ApplyLoyaltyAbility(s, 0, 20, ab);
    CHECK(B1Find(s, 20)->loyalty == 5);
    CHECK_FALSE(B1Find(s, 22)->tapped);
    CHECK(B1Find(s, 21)->tapped);

    GameState t = B1Base();
    B1PutWalker(t, "Ral Zarek", 20, 4);
    B1Put(t, "Island", 22, 0, false);
    ApplyLoyaltyAbility(t, 0, 20, ab);
    CHECK_FALSE(B1Find(t, 22)->tapped);
    CHECK(t.floating_mana.blue == 1);
}

TEST_CASE("Ral Zarek -2 and -7")
{
    const CardDefinition& r = B1Def("Ral Zarek");
    GameState s = B1Base();
    B1PutWalker(s, "Ral Zarek", 20, 4);
    ApplyLoyaltyAbility(s, 0, 20, B1AbilityIndex(r, "damage_any_target"), 0, std::string(), false, -1, 1);
    CHECK(s.players[1].life == 17);
    CHECK(s.players[0].life == 20);

    GameState t = B1Base();
    B1PutWalker(t, "Ral Zarek", 20, 8);
    ApplyLoyaltyAbility(t, 0, 20, B1AbilityIndex(r, "extra_turns_coin_flips"));
    CHECK(B1Find(t, 20)->loyalty == 1);
    CHECK(static_cast<int>(t.pending_extra_turns) <= 5);
    int flips = 0;
    for (const auto& e : t.coin_flip_events_by_card) { if (e.first == 20) { flips = e.second; } }
    CHECK(flips == 5);
    // Deterministic: the same seed gives the same heads count.
    GameState u = B1Base();
    B1PutWalker(u, "Ral Zarek", 20, 8);
    ApplyLoyaltyAbility(u, 0, 20, B1AbilityIndex(r, "extra_turns_coin_flips"));
    CHECK(u.pending_extra_turns == t.pending_extra_turns);
}

TEST_CASE("Interplanar Beacon fed mode: a planeswalker's pips become the feed + the Beacon's {C}")
{
    GameState s = B1Base();
    const CardDefinition& ral = B1Def("Ral Zarek");
    const CardDefinition& chandra = B1Def("Chandra Nalaar");
    const CardDefinition& ds = B1Def("Doubling Season");
    CHECK(EffectiveSpellCost(ral, s).blue == 1);   // no Beacon: printed
    B1Put(s, "Interplanar Beacon", 60);
    B1Put(s, "Island", 61);
    const ManaCost r = EffectiveSpellCost(ral, s);   // {2}{U}{R}: both pips fixed
    CHECK(r.blue == 0);
    CHECK(r.red == 0);
    CHECK(r.colorless == 1);
    CHECK(r.generic == 3);
    CHECK(r.ManaValue() == 4);
    const ManaCost c = EffectiveSpellCost(chandra, s);   // {3}{R}{R}: one R (distinct colours), one generic
    CHECK(c.red == 1);
    CHECK(c.colorless == 1);
    CHECK(c.generic == 3);
    CHECK(c.ManaValue() == 5);
    CHECK(EffectiveSpellCost(ds, s).green == 1);   // not a planeswalker spell
    CHECK(EffectiveSpellCost(ds, s).colorless == 0);
    // A tapped Beacon fixes nothing.
    GameState t = B1Base();
    B1Put(t, "Interplanar Beacon", 60, 0, /*tapped=*/true);
    CHECK(EffectiveSpellCost(ral, t).colorless == 0);
    CHECK(EffectiveSpellCost(ral, t).blue == 1);
    // Oath of Nissa first: no pip left to fix.
    B1Put(s, "Oath of Nissa", 62);
    CHECK(EffectiveSpellCost(ral, s).colorless == 0);
    CHECK(EffectiveSpellCost(ral, s).generic == 4);
}

TEST_CASE("Interplanar Beacon fixes ONE walker of a line: Ral Zarek and Gideon are both paid")
{
    // Seed 7310005 T7: eight sources for {2}{U}{R} and {2}{W}{W}. The whole-turn prepay priced both walkers with the one
    // Beacon and floated a single {W} for Gideon.
    static const PlaneswalkersProvider prov;
    GameState s = B1Base();
    s.m_provider = &prov;
    s.deck_has_mana_untapper = false;
    B1Put(s, "Mountain", 60);
    B1Put(s, "Vivid Crag", 61);
    B1Put(s, "Reflecting Pool", 62);
    B1Put(s, "Vivid Creek", 63);
    B1Put(s, "Birds of Paradise", 64);
    B1Put(s, "Swamp", 65);
    B1Put(s, "Interplanar Beacon", 66);
    B1Put(s, "Forest", 67);
    for (Permanent& p : s.battlefield)
    {
        p.entered_this_turn = false;
        if (p.card.m_number == 61 || p.card.m_number == 63) { p.charge_counters = 2; }
    }
    s.players[0].hand.push_back(B1Card("Ral Zarek", 20));
    s.players[0].hand.push_back(B1Card("Gideon, Ally of Zendikar", 21));
    int seen = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int walkers = 0;
        for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { ++walkers; } }
        if (walkers != 2) { continue; }
        ++seen;
        GameState g = s;
        TurnSolver::ApplyPlan(g, p, /*is_pre_combat=*/true);
        CHECK(g.players[0].hand.empty());
    }
    CHECK(seen > 0);
}

TEST_CASE("Reflecting Pool reflects every colour Interplanar Beacon's fed mode could make")
{
    GameState s = B1Base();
    B1Put(s, "Forest", 61);
    CHECK(ReflectedColors(s, 0, false).size() == 1);
    B1Put(s, "Interplanar Beacon", 60);
    const std::vector<Color>& cols = ReflectedColors(s, 0, false);
    CHECK(cols.size() == 6);   // WUBRG + C
}

TEST_CASE("PlaneswalkersProvider: the self target of a damage / land-destruction ability is pruned")
{
    GameState s = B1Base();
    const PlaneswalkersProvider prov;
    const CardDefinition& ajani = B1Def("Ajani Vengeant");
    const CardDefinition& chandra = B1Def("Chandra Nalaar");
    for (int li = 1; li <= 2; ++li)
    {
        CHECK(prov.OffersLoyaltyTargetPlayer(s, ajani, li, 1));
        CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, ajani, li, 0));
    }
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, chandra, 0, 0));
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, chandra, 2, 0));
    CHECK(prov.OffersLoyaltyTargetPlayer(s, chandra, 2, 1));
}
