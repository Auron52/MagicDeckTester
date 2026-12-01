// Walls (2026-12-01): toughness-as-combat-damage (Assault Formation / Arcades, the Strategist), defender attack
// permission (Arcades' static, Formation's {G} grant), Wall of Denial's shroud, Overgrown Battlement's
// defender-scaled mana and Tree of Redemption's life/toughness exchange. Engine-level checks on the shared helpers.
#include <doctest/doctest.h>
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
const WallsProvider& WProvider()
{
    static const WallsProvider provider;
    return provider;
}
const CardDefinition& WDef(const char* name)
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
Permanent& WPut(GameState& s, const char* name, int number, bool sick = false)
{
    Permanent p;
    p.card = WDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
GameState WBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.m_provider          = &WProvider();
    return s;
}
const Permanent& WNum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return p; } }
    FAIL("permanent not found");
    return s.battlefield.front();
}
}  // namespace

TEST_CASE("Walls: shroud is printed and enforced")
{
    GameState s = WBase();
    WPut(s, "Wall of Denial", 1);
    WPut(s, "Wall of Omens", 2);
    CHECK(CreatureHasShroud(WNum(s, 1), s));
    CHECK_FALSE(CreatureHasShroud(WNum(s, 2), s));
    CHECK_FALSE(DefenderGrantLegalTarget(s, WNum(s, 1)));
    CHECK(DefenderGrantLegalTarget(s, WNum(s, 2)));
}

TEST_CASE("Walls: defender attack permission and toughness damage")
{
    GameState s = WBase();
    WPut(s, "Wall of Omens", 1);
    WPut(s, "Wall of Blossoms", 2, /*sick=*/true);
    WPut(s, "Birds of Paradise", 3);
    CHECK_FALSE(CanAttackFull(WNum(s, 1), s.battlefield, 0));
    CHECK(CombatDamageOf(WNum(s, 1), s) == 0);

    SUBCASE("Arcades: defenders attack for toughness; sickness still applies; non-defenders keep power")
    {
        WPut(s, "Arcades, the Strategist", 9);
        CHECK(CanAttackFull(WNum(s, 1), s.battlefield, 0));
        CHECK_FALSE(CanAttackFull(WNum(s, 2), s.battlefield, 0));
        CHECK(CombatDamageOf(WNum(s, 1), s) == 4);
        CHECK(CombatDamageOf(WNum(s, 3), s) == 0);   // Birds has no defender
        CHECK(DefenderGrantUsefulTargets(s, 0).empty());   // nothing left for Formation's grant to do
    }
    SUBCASE("Assault Formation: every creature deals toughness; the {G} grant lets one defender attack")
    {
        WPut(s, "Assault Formation", 9);
        CHECK(CombatDamageOf(WNum(s, 3), s) == 1);
        CHECK(CombatDamageOf(WNum(s, 1), s) == 4);
        CHECK_FALSE(CanAttackFull(WNum(s, 1), s.battlefield, 0));
        const std::vector<int> useful = DefenderGrantUsefulTargets(s, 0);
        REQUIRE(useful.size() == 1);   // the sick Blossoms is not useful
        CHECK(s.battlefield[static_cast<std::size_t>(useful[0])].card.m_number == 1);
        ApplyPermAbility(s, 0, 9, PermAbilityMode::GrantAttackDespiteDefender);
        CHECK(WNum(s, 1).temp_attack_despite_defender);
        CHECK(CanAttackFull(WNum(s, 1), s.battlefield, 0));
        CHECK(TurnSolver::ProjectedAttackDamageForTest(s) == 4 + 1);   // the Wall's toughness + Birds' toughness
    }
}

TEST_CASE("Walls: the grant orders targets by combat damage, then no own {T} ability")
{
    GameState s = WBase();
    WPut(s, "Assault Formation", 9);
    WPut(s, "Overgrown Battlement", 1);
    WPut(s, "Wall of Omens", 2);
    WPut(s, "Tree of Redemption", 3);
    WPut(s, "Wall of Denial", 4);
    const std::vector<int> useful = DefenderGrantUsefulTargets(s, 0);
    REQUIRE(useful.size() == 3);   // shrouded Wall of Denial excluded
    CHECK(s.battlefield[static_cast<std::size_t>(useful[0])].card.m_number == 3);   // Tree, 13
    CHECK(s.battlefield[static_cast<std::size_t>(useful[1])].card.m_number == 2);   // Omens 4, no {T} ability
    CHECK(s.battlefield[static_cast<std::size_t>(useful[2])].card.m_number == 1);   // Battlement 4, taps for mana
}

TEST_CASE("Walls: Overgrown Battlement counts creatures with defender")
{
    GameState s = WBase();
    WPut(s, "Overgrown Battlement", 1);
    WPut(s, "Wall of Omens", 2, /*sick=*/true);
    WPut(s, "Birds of Paradise", 3);
    const CardDefinition& b = WDef("Overgrown Battlement");
    CHECK(IsScaledManaDork(b));
    CHECK(ScaledDorkCount(s, 0, b) == 2);
    CHECK(ScaledDorkCountsCard(WDef("Shield Sphere").card, b.params));
    CHECK_FALSE(ScaledDorkCountsCard(WDef("Birds of Paradise").card, b.params));
}

TEST_CASE("Walls: Tree of Redemption exchanges life and base toughness")
{
    GameState s = WBase();
    s.players[0].life = 20;
    WPut(s, "Tree of Redemption", 1);
    CHECK(ExchangeLifeToughnessUseful(s, WNum(s, 1), 0));
    ApplyPermAbility(s, 0, 1, PermAbilityMode::ExchangeLifeToughness);
    CHECK(s.players[0].life == 13);
    CHECK(WNum(s, 1).card.m_toughness.value_or(0) == 20);
    CHECK(DefHasMutableBasePT(WDef("Tree of Redemption")));
    // With +0/+1 on top, a swap at life == base still moves value (the pump lands on the base side).
    Permanent& t = s.battlefield.front();
    t.temp_tough_bonus = 1;
    s.players[0].life = 20;
    CHECK(ExchangeLifeToughnessUseful(s, WNum(s, 1), 0));
    t.temp_tough_bonus = 0;
    CHECK_FALSE(ExchangeLifeToughnessUseful(s, WNum(s, 1), 0));   // the pure identity: never offered
}

TEST_CASE("Walls: Assault Formation's +0/+1 pump is spent as toughness damage by the combat converter")
{
    GameState s = WBase();
    s.deck_has_toughness_damage = true;
    WPut(s, "Assault Formation", 9);
    WPut(s, "Wall of Omens", 1);
    WPut(s, "Shield Sphere", 2);
    s.battlefield[1].temp_attack_despite_defender = true;
    s.battlefield[2].temp_attack_despite_defender = true;
    std::vector<int> atk{ 1, 2 };
    ManaPool pool;
    pool.green = 3;
    const int n = ApplyFirebreathing(s, 0, atk, pool);
    CHECK(n == 1);
    CHECK(WNum(s, 1).temp_tough_bonus == 1);
    CHECK(CombatDamageOf(WNum(s, 1), s) == 5);
    CHECK(CombatDamageOf(WNum(s, 2), s) == 7);
}

TEST_CASE("Walls: the grant's K menu reaches every useful defender, and only the oldest Formation offers it")
{
    // Verify 2026-12-01: the generic ManaSinkActivationCounts capped K at 3, so a single Formation could never let a
    // fourth defender attack (Forest x4 + Battlement / Sphere / Omens / Jaddi vs 17 life dealt 14 at every budget).
    GameState s = WBase();
    WPut(s, "Assault Formation", 9);
    WPut(s, "Assault Formation", 8);
    for (int i = 0; i < 4; ++i) { WPut(s, "Wall of Omens", 1 + i); }
    const std::vector<int> ks = WProvider().ManaSinkActivationCounts(s, WNum(s, 9),
                                                                     PermAbilityMode::GrantAttackDespiteDefender, 6);
    REQUIRE(ks.size() == 6);
    CHECK(ks.front() == 1);
    CHECK(ks.back() == 6);
    CHECK(DefenderGrantUsefulTargets(s, 0).size() == 4);
    CHECK(DefenderGrantCanonicalSource(s, WNum(s, 9)));          // the first copy to enter
    CHECK_FALSE(DefenderGrantCanonicalSource(s, WNum(s, 8)));    // its twin: an identical grant, folded
}

TEST_CASE("Walls: a grant with no useful target is a clean no-op, not a paid one")
{
    // Verify 2026-12-01: a plan "Tree exchange + grant" paid the {G} after the exchange had tapped the Tree.
    GameState s = WBase();
    WPut(s, "Assault Formation", 9);
    Permanent& tree = WPut(s, "Tree of Redemption", 1);
    CHECK(PermAbilitySourceLive(s, 0, 9, PermAbilityMode::GrantAttackDespiteDefender, nullptr));
    tree.tapped = true;
    CHECK(DefenderGrantLegalTarget(s, WNum(s, 1)));   // still a legal target ...
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 9, PermAbilityMode::GrantAttackDespiteDefender, nullptr));   // ... not a useful one
}
