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

// ---- the cleanup-discard bucket policy (analysis-Walls.md 5i, USER ruling 2026-12-02) ---------------------------
// Every expected order below is derived BY HAND in the case's comment from the rule text in DecisionProviders.cpp
// ("WallsProvider: the cleanup-discard BUCKET policy"), not read off the code.
namespace
{
Card WHand(const char* name, int number)
{
    (void)WDef(name);   // loads the database, checks the name
    Card c;             // a hand card is a NAME-ONLY placeholder in real play
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}
std::vector<std::string> WNames(const GameState& s, const std::vector<int>& idx)
{
    std::vector<std::string> out;
    for (int i : idx) { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}
int WPos(const std::vector<std::string>& v, const char* name)
{
    const auto it = std::find(v.begin(), v.end(), std::string(name));
    return it == v.end() ? -1 : static_cast<int>(it - v.begin());
}
void WHandOf(GameState& s, const std::vector<const char*>& names)
{
    int k = 100;
    for (const char* n : names) { s.players[0].hand.push_back(WHand(n, k++)); }
}
}  // namespace

TEST_CASE("Walls discard: the first GSZ and Shield Sphere are never candidates; an uncastable Tree goes first")
{
    // Board Forest, Plains, Temple Garden, Birds: 4 mana next turn, W and G. No land in hand, so M = 4; the kept
    // Formation (none ours) reserves 2 -> spare 2. Defenders: 0 on board + Sphere = 1.
    // Threats: Omens / Blossoms castable 1000; Jaddi castable, Tree in hand -> 41; Captain castable 40; Tree MV 4 >
    // spare -> uncastable. Floor: Omens, Blossoms (3 defenders). Keep: Formation, Omens, Blossoms, Jaddi, Captain,
    // Tree. Shed: Tree, Captain, Jaddi, Blossoms, Omens, Formation, then GSZ, Sphere.
    GameState s = WBase();
    WPut(s, "Forest", 1); WPut(s, "Plains", 2); WPut(s, "Temple Garden", 3); WPut(s, "Birds of Paradise", 4);
    WHandOf(s, { "Green Sun's Zenith", "Shield Sphere", "Assault Formation", "Wall of Omens", "Wall of Blossoms",
                 "Perimeter Captain", "Tree of Redemption", "Jaddi Offshoot" });
    const std::vector<std::string> cand = WNames(s, WProvider().CleanupDiscardCandidates(s, nullptr));
    CHECK(cand == std::vector<std::string>{ "Tree of Redemption", "Perimeter Captain", "Jaddi Offshoot" });
    const std::vector<std::string> order = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
    CHECK(order == std::vector<std::string>{ "Tree of Redemption", "Perimeter Captain", "Jaddi Offshoot",
                                             "Wall of Blossoms", "Wall of Omens", "Assault Formation",
                                             "Green Sun's Zenith", "Shield Sphere" });
    SUBCASE("a SECOND GSZ is an ordinary threat (a candidate when it ranks low); the first stays protected")
    {
        // Replace Jaddi with a second GSZ: X = spare - 1 = 1 < 2 -> uncastable, worth its X=2 target (Blossoms,
        // in the library) - 1 = 999. Uncastable order: GSZ#2 (999) > Tree (130) -> Tree sheds first, then GSZ#2.
        s.players[0].hand.back() = WHand("Green Sun's Zenith", 200);
        s.players[0].library.push_back(WHand("Wall of Blossoms", 300));
        const std::vector<int> c = WProvider().CleanupDiscardCandidates(s, nullptr);
        CHECK(std::find(c.begin(), c.end(), 0) == c.end());   // the first GSZ (hand index 0)
        CHECK(WNames(s, c) == std::vector<std::string>{ "Tree of Redemption", "Green Sun's Zenith", "Perimeter Captain" });
    }
    SUBCASE("only protected cards left: they become the candidates (GSZ before Sphere)")
    {
        GameState t = WBase();
        WHandOf(t, { "Shield Sphere", "Green Sun's Zenith", "Shield Sphere" });
        CHECK(WNames(t, WProvider().CleanupDiscardCandidates(t, nullptr))
              == std::vector<std::string>{ "Green Sun's Zenith", "Shield Sphere" });
    }
    SUBCASE("MTG_WALLS_BUCKET_DISCARD=0 is the generic max-MV ranking (every card a candidate)")
    {
        heurarm::t_arm[heurarm::WALLS_BUCKET_DISCARD] = 0;
        const std::vector<int> off = WProvider().CleanupDiscardCandidates(s, nullptr);
        const std::vector<int> gen = CleanupDiscardRanking(s, nullptr);
        heurarm::t_arm[heurarm::WALLS_BUCKET_DISCARD] = -1;
        CHECK(off == gen);
        CHECK(off.size() == s.players[0].hand.size());
    }
}

TEST_CASE("Walls discard: Tree of Redemption is kept only with 4 spare mana next turn")
{
    // Formation ours (no reserve). Hand: Tree, Captain, Omens, Blossoms, Jaddi, Sphere, GSZ, Omens (no land).
    // Floor: Sphere + Omens + Blossoms. 3 lands: spare 3 -> Tree uncastable, sheds FIRST.
    // 4 lands: spare 4 -> Tree castable (130) above Jaddi (41, a Tree in hand) and Captain (40) -> Captain first.
    GameState s = WBase();
    WPut(s, "Assault Formation", 9);
    WPut(s, "Forest", 1); WPut(s, "Plains", 2); WPut(s, "Temple Garden", 3);
    WHandOf(s, { "Tree of Redemption", "Perimeter Captain", "Wall of Omens", "Wall of Blossoms", "Jaddi Offshoot",
                 "Shield Sphere", "Green Sun's Zenith", "Wall of Omens" });
    CHECK(WNames(s, WProvider().CleanupDiscardCandidates(s, nullptr)).front() == "Tree of Redemption");
    WPut(s, "Forest", 4);
    const std::vector<std::string> c = WNames(s, WProvider().CleanupDiscardCandidates(s, nullptr));
    CHECK(c == std::vector<std::string>{ "Perimeter Captain", "Jaddi Offshoot", "Tree of Redemption" });
}

TEST_CASE("Walls discard: above the mana target, surplus lands then Birds shed before any threat")
{
    // Four lands + Formation ours: 4 mana next turn = the target, G and W covered. Every hand land and the Birds
    // is SURPLUS; surplus keep order = dorks, then lands -> shed Plains, Forest (index order reversed), then Birds.
    // The generic rule would shed a 2-drop wall (max MV).
    GameState s = WBase();
    WPut(s, "Assault Formation", 9);
    WPut(s, "Forest", 1); WPut(s, "Plains", 2); WPut(s, "Temple Garden", 3); WPut(s, "Razorverge Thicket", 4);
    WHandOf(s, { "Forest", "Plains", "Birds of Paradise", "Wall of Omens", "Perimeter Captain", "Jaddi Offshoot",
                 "Wall of Blossoms", "Shield Sphere" });
    CHECK(WNames(s, WProvider().CleanupDiscardCandidates(s, nullptr))
          == std::vector<std::string>{ "Plains", "Forest", "Birds of Paradise" });
    CHECK(WNames(s, CleanupDiscardRanking(s, nullptr)).front() == "Wall of Omens");   // the control arm differs
    SUBCASE("below the target the drop is kept: one land of three on board reaches 4 with the drop")
    {
        s.battlefield.pop_back();   // Razorverge: 3 mana next turn -> the first sorted land (Forest) is kept
        const std::vector<std::string> o = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
        CHECK(o[0] == "Plains");
        CHECK(o[1] == "Birds of Paradise");
        CHECK(WPos(o, "Forest") > WPos(o, "Jaddi Offshoot"));   // the drop outranks the threats beyond the floor
    }
}

TEST_CASE("Walls discard: the 3-defender floor is kept before mana to the target, the rest of the threats after")
{
    // Board: Forest only (1 mana, G). Hand: Plains, Temple Garden, Razorverge, Captain, Jaddi, Denial, Omens,
    // Blossoms. M = 1 + drop = 2, no enabler -> spare 2. Threats: Omens, Blossoms 1000; Captain 40; Jaddi 30
    // (castable); Denial MV 3 uncastable, value 1 (no Arcades). Floor 3: Omens, Blossoms, Captain.
    // Coverage: W uncovered -> Plains (first land adding W). Target: 1 + Plains = 2, + Temple = 3, + Razorverge = 4.
    // Keep: Omens, Blossoms, Captain, Plains, Temple, Razorverge, Jaddi, Denial.
    GameState s = WBase();
    WPut(s, "Forest", 1);
    WHandOf(s, { "Plains", "Temple Garden", "Razorverge Thicket", "Perimeter Captain", "Jaddi Offshoot",
                 "Wall of Denial", "Wall of Omens", "Wall of Blossoms" });
    const std::vector<std::string> o = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
    CHECK(o == std::vector<std::string>{ "Wall of Denial", "Jaddi Offshoot", "Razorverge Thicket", "Temple Garden",
                                         "Plains", "Perimeter Captain", "Wall of Blossoms", "Wall of Omens" });
    CHECK(WNames(s, WProvider().CleanupDiscardCandidates(s, nullptr))
          == std::vector<std::string>{ "Wall of Denial", "Jaddi Offshoot", "Razorverge Thicket" });
}

TEST_CASE("Walls discard: dead Formation and a duplicate Arcades shed first; GSZ makes Arcades need no W/U")
{
    // Formation and Arcades ours. Hand: Formation (dead), Arcades (legend duplicate), Hallowed Fountain, Forest,
    // Omens, Blossoms, Captain, Birds. Board: 3 Forests + Birds -> 4 mana, all colours (Birds): every hand mana card
    // is surplus. Shed: Formation, Arcades, then surplus lands (Forest 1 colour before Fountain 2), then Birds.
    GameState s = WBase();
    WPut(s, "Assault Formation", 9); WPut(s, "Arcades, the Strategist", 8);
    WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Forest", 3); WPut(s, "Birds of Paradise", 4);
    WHandOf(s, { "Assault Formation", "Arcades, the Strategist", "Hallowed Fountain", "Forest", "Wall of Omens",
                 "Wall of Blossoms", "Perimeter Captain", "Birds of Paradise" });
    const std::vector<std::string> o = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
    CHECK(std::vector<std::string>(o.begin(), o.begin() + 5)
          == std::vector<std::string>{ "Assault Formation", "Arcades, the Strategist", "Forest", "Hallowed Fountain",
                                       "Birds of Paradise" });
    SUBCASE("colour coverage: Arcades in hand needs W/U unless a GSZ is in hand")
    {
        // Board: 4 Forests (G only, 4 mana = the target). Hand: Arcades (the enabler, none ours), Hallowed Fountain,
        // green threats, Sphere. Without a GSZ the kept Arcades needs {W}{U}: Fountain is a COVERAGE land, kept
        // above the threats beyond the floor (Battlement 45 uncastable sheds first). With a GSZ in hand Arcades is
        // reachable on {G} alone (USER 2026-12-02), so the Fountain is surplus mana and sheds FIRST.
        GameState t = WBase();
        WPut(t, "Forest", 1); WPut(t, "Forest", 2); WPut(t, "Forest", 3); WPut(t, "Forest", 4);
        WHandOf(t, { "Arcades, the Strategist", "Hallowed Fountain", "Wall of Blossoms", "Jaddi Offshoot",
                     "Wall of Blossoms", "Overgrown Battlement", "Wall of Blossoms", "Shield Sphere" });
        const std::vector<std::string> no_gsz = WNames(t, WProvider().CleanupDiscardShedOrder(t, nullptr));
        CHECK(no_gsz.front() == "Overgrown Battlement");
        CHECK(WPos(no_gsz, "Hallowed Fountain") > WPos(no_gsz, "Overgrown Battlement"));   // coverage keeps it
        t.players[0].hand[6] = WHand("Green Sun's Zenith", 400);
        const std::vector<std::string> gsz = WNames(t, WProvider().CleanupDiscardShedOrder(t, nullptr));
        CHECK(gsz.front() == "Hallowed Fountain");   // GSZ reaches Arcades on {G}: the Fountain is surplus
    }
}
