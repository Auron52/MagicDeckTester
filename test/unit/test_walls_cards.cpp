// Walls (2026-12-01): toughness-as-combat-damage (Assault Formation / Arcades, the Strategist), defender attack
// permission (Arcades' static, Formation's {G} grant), Wall of Denial's shroud, Overgrown Battlement's
// defender-scaled mana and Tree of Redemption's life/toughness exchange. Engine-level checks on the shared helpers.
#include <doctest/doctest.h>
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include <algorithm>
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

// ---- claude-play sweep 2026-12-01 findings ---------------------------------------------------------------------
namespace
{
GameState WSweepBoard()
{
    GameState s = WBase();
    s.deck_has_toughness_damage = true;
    WPut(s, "Assault Formation", 9);
    WPut(s, "Wall of Blossoms", 1);
    WPut(s, "Wall of Omens", 2);
    WPut(s, "Overgrown Battlement", 3);   // taps for 3 (Blossoms, Omens, itself)
    WPut(s, "Birds of Paradise", 4);
    return s;
}
}  // namespace

TEST_CASE("Walls sweep g4/g15: a {G} grant is paid by Birds, not by a grantable or granted Overgrown Battlement")
{
    // s950004 gi4 T5: the third grant's {G} tapped Battlement (GGG, two floated) with Birds untapped -> 9 vs 12 life.
    ManaCost g;
    g.green = 1;
    SUBCASE("Battlement not yet granted (grantable: Formation on the battlefield)")
    {
        GameState s = WSweepBoard();
        REQUIRE(TapForCostDirect(s, g, /*for_creature=*/false));
        CHECK(WNum(s, 4).tapped);
        CHECK_FALSE(WNum(s, 3).tapped);
    }
    SUBCASE("Battlement already granted (s950015 gi15 T8)")
    {
        GameState s = WSweepBoard();
        for (Permanent& p : s.battlefield) { if (p.card.m_number == 3) { p.temp_attack_despite_defender = true; } }
        REQUIRE(TapForCostDirect(s, g, /*for_creature=*/false));
        CHECK(WNum(s, 4).tapped);
        CHECK_FALSE(WNum(s, 3).tapped);
    }
    SUBCASE("one big body still pays when the flat bodies cannot cover the bill: {G}{G}{G} taps Battlement only")
    {
        GameState s = WSweepBoard();
        ManaCost ggg;
        ggg.green = 3;
        REQUIRE(TapForCostDirect(s, ggg, /*for_creature=*/false));
        CHECK(WNum(s, 3).tapped);
        CHECK_FALSE(WNum(s, 4).tapped);
    }
    SUBCASE("no Formation: Battlement cannot attack, so it pays first (the old attack-turn order)")
    {
        GameState s = WSweepBoard();
        s.battlefield.erase(s.battlefield.begin());   // the Formation
        REQUIRE(TapForCostDirect(s, g, /*for_creature=*/false));
        CHECK(WNum(s, 3).tapped);
        CHECK_FALSE(WNum(s, 4).tapped);
    }
}

TEST_CASE("Walls sweep g1/g4: an attack-capable Birds stays home to fund Formation's pump, or when it deals 0")
{
    SUBCASE("g1 T4: two lands up, two granted walls -> Birds funds the {2}{G} +0/+1 (+2) instead of swinging for 1")
    {
        GameState s = WSweepBoard();
        WPut(s, "Forest", 20);
        WPut(s, "Razorverge Thicket", 21);
        for (Permanent& p : s.battlefield)
        { if (p.card.m_number == 1 || p.card.m_number == 3) { p.temp_attack_despite_defender = true; } }
        CHECK_FALSE(WProvider().AttackWith(s, WNum(s, 4)));
        CHECK(WProvider().AttackWith(s, WNum(s, 1)));
    }
    SUBCASE("three lands up: the pump is funded without Birds, so Birds attacks")
    {
        GameState s = WSweepBoard();
        WPut(s, "Forest", 20);
        WPut(s, "Forest", 21);
        WPut(s, "Forest", 22);
        for (Permanent& p : s.battlefield)
        { if (p.card.m_number == 1 || p.card.m_number == 3) { p.temp_attack_despite_defender = true; } }
        CHECK(WProvider().AttackWith(s, WNum(s, 4)));
    }
    SUBCASE("g4 T2: no Formation -- a 0/1 Birds would deal 0, so it stays home (and keeps its mana)")
    {
        GameState s = WBase();
        s.deck_has_toughness_damage = true;
        WPut(s, "Birds of Paradise", 4);
        WPut(s, "Wall of Blossoms", 1, /*sick=*/true);
        CHECK(CanAttackFull(WNum(s, 4), s.battlefield, 0));
        CHECK_FALSE(WProvider().AttackWith(s, WNum(s, 4)));
    }
}

TEST_CASE("Walls sweep g11: a second Assault Formation is worth nothing and is folded out of the plan list")
{
    GameState s = WBase();
    s.deck_has_toughness_damage = true;
    WPut(s, "Wall of Omens", 1);
    const CardDefinition& af = WDef("Assault Formation");
    int v1 = 0;
    REQUIRE(WProvider().ComboCardValue(s, af, 100, v1));
    CHECK(v1 > 0);
    WPut(s, "Assault Formation", 9);
    int v2 = -1;
    REQUIRE(WProvider().ComboCardValue(s, af, 100, v2));
    CHECK(v2 == 0);

    Card hc = af.card;
    hc.m_number = 8;
    s.players[0].hand.push_back(hc);
    CHECK(WProvider().PlanListFilterLive(s));
    Action cast;
    cast.kind = Action::Kind::CastFromHand;
    cast.def  = &af;
    cast.card_name = af.card.m_name;
    std::vector<Action> with{ cast }, without{};
    const std::string land;
    std::vector<DecisionProvider::PlanView> views{ { &with, &land }, { &without, &land } };
    std::vector<char> admit{ 1, 1 };
    WProvider().PlanListAdmit(s, views, admit);
    CHECK(admit[0] == 0);
    CHECK(admit[1] == 1);
}

TEST_CASE("Walls sweep g15: a generic pip takes the land that cannot make {G} (Plains before Forest)")
{
    // s950015 gi15 T8: Assault Formation's {1}{G} tapped two Forests and left the Plains; the fifth {G} grant then had
    // no green source but a granted Battlement.
    GameState s = WBase();
    s.deck_has_toughness_damage = true;
    WPut(s, "Forest", 1);
    WPut(s, "Forest", 2);
    WPut(s, "Plains", 3);
    ManaCost c;
    c.generic = 1;
    c.green   = 1;
    REQUIRE(TapForCostDirect(s, c, /*for_creature=*/false));
    CHECK(WNum(s, 3).tapped);
    CHECK(WNum(s, 1).tapped != WNum(s, 2).tapped);   // exactly one Forest spent
}

TEST_CASE("Walls MTG_WALLS_SWEEP_RULES=0: the g4 {G} grant falls back to the generic order (Battlement pays)")
{
    // The A/B lever's off arm reproduces the pre-da44b27c9 payment: the scaled dork ranks first on an attack turn.
    ManaCost g;
    g.green = 1;
    heurarm::t_arm[heurarm::WALLS_SWEEP_RULES] = 0;
    GameState s = WSweepBoard();
    const bool paid = TapForCostDirect(s, g, /*for_creature=*/false);
    heurarm::t_arm[heurarm::WALLS_SWEEP_RULES] = -1;
    REQUIRE(paid);
    CHECK(WNum(s, 3).tapped);
    CHECK_FALSE(WNum(s, 4).tapped);
}
