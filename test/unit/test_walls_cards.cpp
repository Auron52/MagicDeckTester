// Walls (2026-12-01): toughness-as-combat-damage (Assault Formation / Arcades, the Strategist), defender attack
// permission (Arcades' static, Formation's {G} grant), Wall of Denial's shroud, Overgrown Battlement's
// defender-scaled mana and Tree of Redemption's life/toughness exchange. Engine-level checks on the shared helpers.
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/EffectHandler.h"
#include "core/SpellEffects.h"
#include <algorithm>
#include "mtg_test_seam.h"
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
    // is SURPLUS; surplus keep order = dorks, then lands -> Plains sheds first; then, Forest being the LAST land in
    // hand (USER 2026-12-02: "a spare land should be discarded before a spare birds unless we have no other lands in
    // hand"), Birds sheds before it. The generic rule would shed a 2-drop wall (max MV).
    GameState s = WBase();
    WPut(s, "Assault Formation", 9);
    WPut(s, "Forest", 1); WPut(s, "Plains", 2); WPut(s, "Temple Garden", 3); WPut(s, "Razorverge Thicket", 4);
    WHandOf(s, { "Forest", "Plains", "Birds of Paradise", "Wall of Omens", "Perimeter Captain", "Jaddi Offshoot",
                 "Wall of Blossoms", "Shield Sphere" });
    CHECK(WNames(s, WProvider().CleanupDiscardCandidates(s, nullptr))
          == std::vector<std::string>{ "Plains", "Birds of Paradise", "Forest" });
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

TEST_CASE("Walls discard: a Birds with no {G} source anywhere is not mana -- it sheds before the surplus lands")
{
    // Board: Plains, Hallowed Fountain (2 mana, W/U; no G). Hand: Plains, Birds, Omens, Blossoms, Captain, Denial,
    // Sphere, Arcades. No hand land makes {G}, so Birds ({G}) cannot be cast next turn: it adds nothing to the target.
    // Arcades (the enabler, none ours, no GSZ) is kept; reserve 4 -> spare 3 - 4 < 0: every threat uncastable.
    // Floor: Sphere + Omens + Blossoms (1000 each). Coverage: need G (always) and W/U (Omens, Arcades); G uncovered
    // and no hand land has it -> no coverage land. Target: 2 + Plains = 3 < 4, Plains kept; Birds is DEAD mana.
    // Keep: Arcades, Omens, Blossoms, Plains, then the threats (Denial 80 with an Arcades kept, Captain 40), then
    // Birds. Shed order: Birds first. (Before the fix Birds counted toward the target -- 2 + Plains + Birds = 4 --
    // and was kept above Denial and Captain, so Captain shed first.)
    GameState s = WBase();
    WPut(s, "Plains", 1); WPut(s, "Hallowed Fountain", 2);
    WHandOf(s, { "Plains", "Birds of Paradise", "Wall of Omens", "Wall of Blossoms", "Perimeter Captain",
                 "Wall of Denial", "Shield Sphere", "Arcades, the Strategist" });
    const std::vector<std::string> o = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
    CHECK(o.front() == "Birds of Paradise");
    CHECK(WPos(o, "Plains") > WPos(o, "Perimeter Captain"));   // the drop toward the target outranks the threats
    SUBCASE("a green land in hand makes Birds castable: it is mana again (kept toward the target)")
    {
        s.players[0].hand[0] = WHand("Forest", 500);   // G now covered by the drop; 2 + Forest = 3, + Birds = 4
        const std::vector<std::string> g = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
        CHECK(g.front() != "Birds of Paradise");
        CHECK(WPos(g, "Birds of Paradise") > WPos(g, "Perimeter Captain"));
    }
}

TEST_CASE("Walls discard: the LAST land in hand is kept ahead of a surplus Birds (USER 2026-12-02)")
{
    // USER: "A spare land should be discarded before a spare birds unless we have no other lands in hand (land drops
    // are usually better than acceleration creatures in that situation because we get the mana right away)".
    // Board: Forest, Plains, Temple Garden, Razorverge + Formation ours: 4 mana next turn = the target, G and W
    // covered (Denial's U is not demanded: no Arcades, so it cannot attack). Hand: Forest, Birds, Omens, Blossoms,
    // Captain, Jaddi, Sphere, Denial. Forest and Birds are both surplus; Forest is the only land -> kept ahead of
    // Birds. Threats (spare 5): Omens, Blossoms (floor with Sphere), Captain 40, Jaddi 30, Denial (U missing) last.
    // Shed: Birds, Forest, Denial, Jaddi, Captain, ...
    GameState s = WBase();
    WPut(s, "Assault Formation", 9);
    WPut(s, "Forest", 1); WPut(s, "Plains", 2); WPut(s, "Temple Garden", 3); WPut(s, "Razorverge Thicket", 4);
    WHandOf(s, { "Forest", "Birds of Paradise", "Wall of Omens", "Wall of Blossoms", "Perimeter Captain",
                 "Jaddi Offshoot", "Shield Sphere", "Wall of Denial" });
    const std::vector<std::string> o = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
    CHECK(std::vector<std::string>(o.begin(), o.begin() + 3)
          == std::vector<std::string>{ "Birds of Paradise", "Forest", "Wall of Denial" });
    SUBCASE("with a second land in hand, a spare land still sheds before Birds")
    {
        s.players[0].hand.back() = WHand("Plains", 600);   // Denial -> Plains: two surplus lands
        const std::vector<std::string> p = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
        CHECK(std::vector<std::string>(p.begin(), p.begin() + 3)
              == std::vector<std::string>{ "Plains", "Birds of Paradise", "Forest" });
    }
}

TEST_CASE("Walls discard: GSZ's Arcades cost is set aside only when close and with room (USER 2026-12-02)")
{
    // USER: "The policy should not set aside mana for GSZ early when it is multiple turns out, but should later when
    // we have free space in hand." The first GSZ is the only route to Arcades (in the library; no enabler ours or
    // kept): its cost {4}{G} = 5.
    SUBCASE("close (4 mana next turn) and room: the target is 5, so the 2nd hand land outranks a beyond-floor threat")
    {
        // Board Forest, Forest, Plains (3); hand GSZ, Forest, Forest, Omens, Blossoms, Blossoms, Captain, Sphere.
        // M = 3 + drop = 4 -> 4 + 1 >= 5: close. Defenders: Sphere + Omens + 2 Blossoms + Captain = 5 >= 3: room.
        // Reserve 5: every threat uncastable, by value: Omens, Blossoms, Blossoms, Captain. Floor: Sphere, Omens,
        // Blossoms. Target 5: 3 + Forest + Forest. Keep: Omens, Blossoms, Forest, Forest, Blossoms, Captain.
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3);
        s.players[0].library.push_back(WHand("Arcades, the Strategist", 300));
        WHandOf(s, { "Green Sun's Zenith", "Forest", "Forest", "Wall of Omens", "Wall of Blossoms", "Wall of Blossoms",
                     "Perimeter Captain", "Shield Sphere" });
        const std::vector<std::string> o = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
        CHECK(std::vector<std::string>(o.begin(), o.begin() + 3)
              == std::vector<std::string>{ "Perimeter Captain", "Wall of Blossoms", "Forest" });
    }
    SUBCASE("close but NO room (one defender in reach): not set aside -- target 4, the 2nd land is surplus")
    {
        // Same board; hand GSZ, Forest, Forest, Birds, Birds, Omens, Plains, Plains. Defenders: Omens = 1 < 3.
        // Target 4: 3 + Forest; Forest, Plains, Plains and both Birds surplus (lands shed first).
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3);
        s.players[0].library.push_back(WHand("Arcades, the Strategist", 300));
        WHandOf(s, { "Green Sun's Zenith", "Forest", "Forest", "Birds of Paradise", "Birds of Paradise", "Wall of Omens",
                     "Plains", "Plains" });
        const std::vector<std::string> o = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
        CHECK(o.front() != "Birds of Paradise");
        CHECK(WPos(o, "Birds of Paradise") > 2);   // three spare lands shed before the Birds
    }
    SUBCASE("multiple turns out (3 mana next turn): not set aside -- threats judged on the real spare")
    {
        // Board Forest, Plains; hand GSZ, Forest, Tree, Omens, Blossoms, Captain, Sphere, Jaddi. M = 3 -> 3 + 1 < 5.
        // Spare 3: Omens, Blossoms castable 1000, Jaddi 41 (Tree in hand), Captain 40 castable, Tree (MV 4)
        // uncastable -> Tree sheds FIRST. Had 5 been reserved, every threat would be uncastable and Captain (40)
        // would shed first.
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Plains", 2);
        s.players[0].library.push_back(WHand("Arcades, the Strategist", 300));
        WHandOf(s, { "Green Sun's Zenith", "Forest", "Tree of Redemption", "Wall of Omens", "Wall of Blossoms",
                     "Perimeter Captain", "Shield Sphere", "Jaddi Offshoot" });
        CHECK(WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr)).front() == "Tree of Redemption");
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
    // is surplus. Shed: Formation, Arcades, then surplus lands (Forest 1 colour before Fountain 2) -- but Fountain,
    // the last land left, is kept ahead of the surplus Birds (USER 2026-12-02), so Birds sheds before it.
    GameState s = WBase();
    WPut(s, "Assault Formation", 9); WPut(s, "Arcades, the Strategist", 8);
    WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Forest", 3); WPut(s, "Birds of Paradise", 4);
    WHandOf(s, { "Assault Formation", "Arcades, the Strategist", "Hallowed Fountain", "Forest", "Wall of Omens",
                 "Wall of Blossoms", "Perimeter Captain", "Birds of Paradise" });
    const std::vector<std::string> o = WNames(s, WProvider().CleanupDiscardShedOrder(s, nullptr));
    CHECK(std::vector<std::string>(o.begin(), o.begin() + 5)
          == std::vector<std::string>{ "Assault Formation", "Arcades, the Strategist", "Forest", "Birds of Paradise",
                                       "Hallowed Fountain" });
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

// ---- Green Sun's Zenith's fetch (USER 2026-12-02; WallsProvider::PutTargetPolicy) ---------------------------------
namespace
{
// Which of the six GSZ targets the policy admits on board s (the library holds one of each).
std::vector<std::string> WGszAdmitted(GameState& s)
{
    const char* six[] = { "Birds of Paradise", "Jaddi Offshoot", "Wall of Blossoms", "Overgrown Battlement",
                          "Tree of Redemption", "Arcades, the Strategist" };
    int k = 700;
    for (const char* n : six) { s.players[0].library.push_back(WHand(n, k++)); }
    const DecisionProvider::PutPolicy pol = WProvider().PutTargetPolicy(s, 0);
    std::vector<std::string> out;
    for (const char* n : six) { if (!pol.narrow || WProvider().PutTargetOk(pol, WDef(n))) { out.push_back(n); } }
    return out;
}
// The rules arm ALONE (MTG_WALLS_GSZ_AMENDED pinned off; it defaults ON since 2026-12-03).
struct WAmendedOff
{
    WAmendedOff() { heurarm::t_arm[heurarm::WALLS_GSZ_AMENDED] = 0; }
    ~WAmendedOff() { heurarm::t_arm[heurarm::WALLS_GSZ_AMENDED] = -1; }
};
}  // namespace

TEST_CASE("Walls GSZ fetch: early (2 mana, no enabler) -> Birds, Battlement, Arcades; not Tree / Blossoms / Jaddi")
{
    // M = 2 (< good mana 4): Birds and Battlement admitted; no enabler ours: Tree, Blossoms, Jaddi skipped; Arcades
    // not in hand: admitted. A = 2 + nothing: only X <= 1 is payable (Birds) -> a kept payable target exists.
    // (The rules arm alone: the amended arm, default ON, also admits Blossoms here -- its own test below.)
    WAmendedOff off;
    GameState s = WBase();
    WPut(s, "Forest", 1); WPut(s, "Plains", 2);
    CHECK(WGszAdmitted(s) == std::vector<std::string>{ "Birds of Paradise", "Overgrown Battlement",
                                                       "Arcades, the Strategist" });
}

TEST_CASE("Walls GSZ fetch: enabler out with 5 mana -> Tree and Arcades-less late targets")
{
    // Formation ours, 5 lands (M = A = 5): Birds (M >= 4) and Battlement (M >= 5) skipped; Tree admitted (enabler);
    // Blossoms skipped (Tree in library and A >= 5); Jaddi skipped (A >= 3); Arcades admitted (none ours, none in hand).
    GameState s = WBase();
    WPut(s, "Assault Formation", 9);
    WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3); WPut(s, "Temple Garden", 4); WPut(s, "Forest", 5);
    CHECK(WGszAdmitted(s) == std::vector<std::string>{ "Tree of Redemption", "Arcades, the Strategist" });
    SUBCASE("only 3 available (two lands tapped): Blossoms admitted (Tree unaffordable)")
    {
        s.battlefield[1].tapped = true; s.battlefield[2].tapped = true;
        CHECK(WGszAdmitted(s) == std::vector<std::string>{ "Wall of Blossoms", "Tree of Redemption",
                                                           "Arcades, the Strategist" });
    }
}

TEST_CASE("Walls GSZ fetch: the legend fold, Arcades castable from hand, the withdraw, and the Jaddi arm")
{
    SUBCASE("an Arcades ours: never fetch a second (MTG_WALLS_GSZ_LEGEND), even with the rules off")
    {
        GameState s = WBase();
        WPut(s, "Arcades, the Strategist", 9);
        WPut(s, "Forest", 1); WPut(s, "Plains", 2);
        heurarm::t_arm[heurarm::WALLS_GSZ_RULES] = 0;
        const std::vector<std::string> a = WGszAdmitted(s);
        heurarm::t_arm[heurarm::WALLS_GSZ_RULES] = -1;
        CHECK(WPos(a, "Arcades, the Strategist") < 0);
        CHECK(a.size() == 5);
    }
    SUBCASE("Arcades in hand, castable next turn ({W}{U}{G} on board, 4 mana): GSZ does not fetch another")
    {
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Hallowed Fountain", 2); WPut(s, "Temple Garden", 3); WPut(s, "Forest", 4);
        WHandOf(s, { "Arcades, the Strategist" });
        CHECK(WPos(WGszAdmitted(s), "Arcades, the Strategist") < 0);
    }
    SUBCASE("the rules leave nothing payable (2 mana, M >= 4 skips Birds, no enabler) -> they withdraw")
    {
        // M = 4 (two lands tapped, two untapped): Birds skipped (good mana), Battlement admitted but X = 2 needs 3;
        // Arcades needs 5. A = 2: only X <= 1 is payable (Birds, Jaddi), both skipped by the rules -> withdrawn.
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3); WPut(s, "Plains", 4);
        s.battlefield[2].tapped = true; s.battlefield[3].tapped = true;
        CHECK(WGszAdmitted(s).size() == 6);
    }
    SUBCASE("MTG_WALLS_GSZ_NO_JADDI (narrowed): Jaddi kept at two mana, where it is the only defender GSZ can buy")
    {
        // Formation ours, 2 lands: A = 2 < 3 -> the rules admit Jaddi, and so does the narrowed arm (J1).
        GameState t = WBase();
        WPut(t, "Assault Formation", 9);
        WPut(t, "Forest", 1); WPut(t, "Plains", 2);
        heurarm::t_arm[heurarm::WALLS_GSZ_NO_JADDI] = 1;
        const std::vector<std::string> a = WGszAdmitted(t);
        heurarm::t_arm[heurarm::WALLS_GSZ_NO_JADDI] = -1;
        CHECK(WPos(a, "Jaddi Offshoot") >= 0);
    }
}

// ---- never-Jaddi, NARROWED (MTG_WALLS_GSZ_NO_JADDI; analysis-Walls.md "Jaddi: the cheapest defender") -------------
namespace
{
std::vector<std::string> WGszAdmittedLib(GameState& s, const std::vector<const char*>& lib)
{
    int k = 700;
    for (const char* n : lib) { s.players[0].library.push_back(WHand(n, k++)); }
    const DecisionProvider::PutPolicy pol = WProvider().PutTargetPolicy(s, 0);
    std::vector<std::string> out;
    for (const char* n : lib) { if (!pol.narrow || WProvider().PutTargetOk(pol, WDef(n))) { out.push_back(n); } }
    return out;
}
struct WNoJaddiOn
{
    WNoJaddiOn() { heurarm::t_arm[heurarm::WALLS_GSZ_NO_JADDI] = 1; }
    ~WNoJaddiOn() { heurarm::t_arm[heurarm::WALLS_GSZ_NO_JADDI] = -1; }
};
struct WNoJaddiOff
{
    WNoJaddiOff() { heurarm::t_arm[heurarm::WALLS_GSZ_NO_JADDI] = 0; }
    ~WNoJaddiOff() { heurarm::t_arm[heurarm::WALLS_GSZ_NO_JADDI] = -1; }
};
// M = 5 (five lands), two tapped: A = 3. No enabler: the rules skip everything GSZ can pay for (Birds M >= 4,
// Battlement M >= 5, Tree / Blossoms / Jaddi no enabler; Arcades needs 5) -> they withdraw.
GameState WJaddiA3()
{
    GameState s = WBase();
    WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3); WPut(s, "Plains", 4); WPut(s, "Forest", 5);
    s.battlefield[3].tapped = true; s.battlefield[4].tapped = true;
    return s;
}
}  // namespace

TEST_CASE("Walls GSZ fetch, narrowed never-Jaddi: pruned only where a 0/4 defender is payable and the spare mana idles")
{
    SUBCASE("default ON (2026-12-03); arm off: the withdraw at A = 3 offers all six")
    {
        GameState d = WJaddiA3();
        CHECK(WPos(WGszAdmitted(d), "Jaddi Offshoot") < 0);
        WNoJaddiOff off;
        GameState s = WJaddiA3();
        CHECK(WGszAdmitted(s).size() == 6);
    }
    SUBCASE("A = 3, empty hand: Blossoms / Battlement (X = 2) dominate Jaddi -> pruned, the rest still withdrawn")
    {
        WNoJaddiOn on;
        GameState s = WJaddiA3();
        const std::vector<std::string> a = WGszAdmitted(s);
        CHECK(WPos(a, "Jaddi Offshoot") < 0);
        CHECK(a.size() == 5);
    }
    SUBCASE("A = 3 with Birds in hand: Birds + GSZ -> Jaddi spends all three (J2) -> kept")
    {
        WNoJaddiOn on;
        GameState s = WJaddiA3();
        WHandOf(s, { "Birds of Paradise" });
        CHECK(WPos(WGszAdmitted(s), "Jaddi Offshoot") >= 0);
    }
    SUBCASE("A = 2 (the s8370001 gi12 shape: the turn's last two mana): Jaddi kept (J1)")
    {
        WNoJaddiOn on;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3); WPut(s, "Plains", 4);
        s.battlefield[2].tapped = true; s.battlefield[3].tapped = true;
        CHECK(WGszAdmitted(s).size() == 6);
    }
    SUBCASE("A = 6 with Arcades in hand: Arcades (4) + GSZ -> Jaddi (2) is the whole turn (J2); at A = 7 it is not")
    {
        // Arcades castable from hand ({W}{U}{G} out): the rules skip every payable target and withdraw.
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Hallowed Fountain", 2); WPut(s, "Temple Garden", 3); WPut(s, "Forest", 4);
        WPut(s, "Plains", 5); WPut(s, "Forest", 6);
        WHandOf(s, { "Arcades, the Strategist" });
        GameState seven = s;
        WPut(seven, "Forest", 7);
        {
            WNoJaddiOff off;
            GameState o = seven;
            CHECK(WPos(WGszAdmitted(o), "Jaddi Offshoot") >= 0);   // arm off: withdrawn, Jaddi offered
        }
        WNoJaddiOn on;
        CHECK(WPos(WGszAdmitted(s), "Jaddi Offshoot") >= 0);
        CHECK(WPos(WGszAdmitted(seven), "Jaddi Offshoot") < 0);
    }
    SUBCASE("Battlement's mana is an attacker's (d5 s8302001 gi18): Arcades + Jaddi at 8 with a wall's 2 -> kept")
    {
        // Six lands ({W}{U}{G} out) + Overgrown Battlement beside a Wall of Omens (it taps for 2): A = 8, W = 2. Arcades
        // in hand is castable: the rules withdraw. Arcades (4) + GSZ -> Jaddi (2) leaves the Battlement to attack;
        // Arcades + Blossoms (7) would tap it. The same 8 from lands alone (W = 0): Blossoms fits beside Arcades.
        WNoJaddiOn on;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Hallowed Fountain", 2); WPut(s, "Temple Garden", 3); WPut(s, "Forest", 4);
        WPut(s, "Plains", 5); WPut(s, "Forest", 6);
        GameState lands = s;
        WPut(s, "Overgrown Battlement", 7); WPut(s, "Wall of Omens", 8);
        WHandOf(s, { "Arcades, the Strategist" });
        CHECK(WPos(WGszAdmitted(s), "Jaddi Offshoot") >= 0);
        WPut(lands, "Forest", 7); WPut(lands, "Forest", 8);
        WHandOf(lands, { "Arcades, the Strategist" });
        CHECK(WPos(WGszAdmitted(lands), "Jaddi Offshoot") < 0);
    }
    SUBCASE("a second GSZ in hand: GSZ X = 1 twice spends four (J2); the one being cast is not counted")
    {
        WNoJaddiOn on;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3); WPut(s, "Plains", 4); WPut(s, "Forest", 5);
        s.battlefield[4].tapped = true;   // M = 5, A = 4
        GameState one = s;
        WHandOf(s, { "Green Sun's Zenith", "Green Sun's Zenith" });
        CHECK(WPos(WGszAdmitted(s), "Jaddi Offshoot") >= 0);
        WHandOf(one, { "Green Sun's Zenith" });
        CHECK(WPos(WGszAdmitted(one), "Jaddi Offshoot") < 0);
    }
    SUBCASE("no Blossoms / Battlement left in the library: nothing dominates Jaddi -> kept (J3)")
    {
        WNoJaddiOn on;
        GameState s = WJaddiA3();
        const std::vector<std::string> a = WGszAdmittedLib(s, { "Birds of Paradise", "Jaddi Offshoot",
                                                                "Tree of Redemption", "Arcades, the Strategist" });
        CHECK(WPos(a, "Jaddi Offshoot") >= 0);
    }
}

// ---- the HUMAN-PLAY main-phase team pump (ActivatePump mode 9; USER 2026-12-02) ---------------------------------
// "I didn't see the option to use assault formations second ability in the viewer" ... (on keeping Birds home to pay
// for it) "Okay, then use it before? nothing in here can only be used in combat to my knowledge." The ENUMERATION is
// HumanPlayActive()-only, which a unit test cannot switch on (process static): it is pinned end to end by
// test/scenarios/walls_human_formation_pump_*.json (MTG_HUMAN_PLAY). Here: the shared apply in BOTH worlds, its
// liveness / {T} / pay-scope helpers, and CheckLine's teampump= verb on a hand-built menu.
namespace
{
void WResolveStack(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
Action WTeamPump(const GameState& s, int source)
{
    const Permanent& src = WNum(s, source);
    const CardDefinition& d = WDef(src.card.m_name.str().c_str());
    Action a;
    a.kind           = Action::Kind::ActivatePump;
    a.card_name      = src.card.m_name;
    a.def            = &d;
    a.hand_index     = -1;
    a.sac_source_id  = source;
    a.chosen_x       = 1;
    a.gy_exile_mode  = kHumanTeamPumpMode;
    a.cost           = d.params.team_pump_cost.value();
    a.eval           = 1;
    a.is_noncreature = true;
    return a;
}
// Rollout (TurnSolver::ApplyPlan) and executor (AIEngine::TakeTurn on the committed plan) from the same board.
std::pair<GameState, GameState> WBothWorlds(const GameState& s, const TurnSolver::Plan& p)
{
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, p, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, p, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, WResolveStack);
    return { ro, ex };
}
GameState WPumpBoard()
{
    GameState s = WBase();
    s.deck_has_toughness_damage = true;
    WPut(s, "Assault Formation", 9);
    WPut(s, "Wall of Omens", 1);
    WPut(s, "Wall of Blossoms", 2);
    WPut(s, "Birds of Paradise", 4);
    WPut(s, "Forest", 10);
    WPut(s, "Forest", 11);
    for (Permanent& p : s.battlefield)
    { if (p.card.m_number == 1 || p.card.m_number == 2) { p.temp_attack_despite_defender = true; } }
    return s;
}
}  // namespace

TEST_CASE("Walls viewer: Formation's main-phase pump paid with a hand-tapped Birds -- +0/+1 to every creature, both worlds")
{
    GameState s = WPumpBoard();
    // The human's `tap=Birds of Paradise#4:G` (ApplyHumanPreTap): Birds tapped, {G} floating.
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 4) { p.tapped = true; } }
    s.floating_mana.green = 1;
    TurnSolver::Plan p;
    p.actions.push_back(WTeamPump(s, 9));
    const auto [ro, ex] = WBothWorlds(s, p);
    for (const GameState* g : { &ro, &ex })
    {
        CHECK(g->floating_mana.Total() == 0);               // the hand-tapped {G} paid first ...
        CHECK(WNum(*g, 10).tapped);                          // ... and the two Forests the {2}
        CHECK(WNum(*g, 11).tapped);
        for (int n : { 1, 2, 4 }) { CHECK(WNum(*g, n).temp_tough_bonus == 1); }   // every creature we control
        CHECK(WNum(*g, 1).temp_power_bonus == 0);
        CHECK(CombatDamageOf(WNum(*g, 1), *g) == 5);         // Wall of Omens 0/4: Formation's toughness damage
        CHECK(CombatDamageOf(WNum(*g, 2), *g) == 5);         // reads the main-phase +1 into combat
    }
}

TEST_CASE("Walls viewer: an unaffordable main-phase pump is a clean no-op in both worlds (payment is atomic)")
{
    GameState s = WPumpBoard();
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 4 || p.card.m_number == 11) { p.tapped = true; } }
    TurnSolver::Plan p;
    p.actions.push_back(WTeamPump(s, 9));
    const auto [ro, ex] = WBothWorlds(s, p);
    for (const GameState* g : { &ro, &ex })
    {
        CHECK_FALSE(WNum(*g, 10).tapped);
        CHECK(WNum(*g, 1).temp_tough_bonus == 0);
    }
}

TEST_CASE("Walls viewer: mode-9 liveness, the {T} half and the non-creature pay scope")
{
    GameState s = WPumpBoard();
    CHECK(HumanTeamPumpLive(s, 0, 9));                       // {2}{G}: +0/+1 -- toughness alone is a pump
    CHECK(PumpSourceIsNonCreature(s, 0, 9));                 // an enchantment: no Courtyard creature-only mana
    WPut(s, "Valiant Knight", 20);
    CHECK_FALSE(HumanTeamPumpLive(s, 0, 20));                // a keyword-only grant (+0/+0) is not mode 9
    CHECK_FALSE(PumpSourceIsNonCreature(s, 0, 20));          // a creature source keeps the D12 scope
    CHECK_FALSE(HumanTeamPumpLive(s, 1, 9));                 // not ours

    // Fortified Beachhead's "{5}, {T}: Soldiers you control get +1/+1": the source taps BEFORE the mana is paid
    // (it cannot pay for itself), a tapped one is not live, and a failed payment untaps it again.
    GameState b = WBase();
    WPut(b, "Fortified Beachhead", 30);
    WPut(b, "Thraben Inspector", 31);                        // a Soldier
    for (int i = 0; i < 4; ++i) { WPut(b, "Plains", 40 + i); }
    REQUIRE(HumanTeamPumpLive(b, 0, 30));
    TurnSolver::Plan bp;
    bp.actions.push_back(WTeamPump(b, 30));
    {
        const auto [ro, ex] = WBothWorlds(b, bp);            // four Plains: {5} unpayable without the Beachhead
        for (const GameState* g : { &ro, &ex })
        {
            CHECK_FALSE(WNum(*g, 30).tapped);
            CHECK(WNum(*g, 31).temp_tough_bonus == 0);
        }
    }
    WPut(b, "Plains", 44);
    {
        const auto [ro, ex] = WBothWorlds(b, bp);
        for (const GameState* g : { &ro, &ex })
        {
            CHECK(WNum(*g, 30).tapped);
            CHECK(WNum(*g, 31).temp_power_bonus == 1);
            CHECK(WNum(*g, 31).temp_tough_bonus == 1);
            CHECK_FALSE(HumanTeamPumpLive(*g, 0, 30));       // tapped: no second activation
        }
    }
}

TEST_CASE("Walls viewer: teampump= matches only the mode-9 pump; act= Formation stays the defender grant")
{
    GameState s = WPumpBoard();
    std::vector<TurnSolver::Plan> menu = TurnSolver::EnumerateMainPlans(s, true);   // autonomous: no mode 9
    for (const TurnSolver::Plan& q : menu)
    {
        for (const Action& a : q.actions) { CHECK_FALSE(a.gy_exile_mode == kHumanTeamPumpMode); }
    }
    TurnSolver::Plan p;
    p.actions.push_back(WTeamPump(s, 9));
    menu.push_back(p);
    const int pump_index = static_cast<int>(menu.size()) - 1;

    TurnSolver::LineSpec pump;
    pump.team_pumps.push_back("Assault Formation");
    const TurnSolver::LineCheck c = TurnSolver::CheckLineExact(s, true, pump, &menu);
    CHECK(c.verdict == TurnSolver::LineCheck::Verdict::Accept);
    CHECK(c.plan_index == pump_index);

    TurnSolver::LineSpec grant;   // `act=Assault Formation`
    grant.casts.push_back("Assault Formation");
    grant.board_acts.push_back("Assault Formation");
    const TurnSolver::LineCheck g = TurnSolver::CheckLineExact(s, true, grant, &menu);
    CHECK(g.plan_index != pump_index);
    for (const TurnSolver::LineVariant& v : g.variants) { CHECK(v.plan_index != pump_index); }
}

// ---- the AMENDED GSZ target rules (MTG_WALLS_GSZ_AMENDED, default OFF; an A/B arm, 2026-12-02) ----------------------
TEST_CASE("Walls GSZ fetch, amended arm: Blossoms before an enabler; Tree with the enabler in hand or a 2nd GSZ")
{
    struct ArmOn
    {
        ArmOn() { heurarm::t_arm[heurarm::WALLS_GSZ_AMENDED] = 1; }
        ~ArmOn() { heurarm::t_arm[heurarm::WALLS_GSZ_AMENDED] = -1; }
    };
    SUBCASE("arm off (=0): the early board is the rules arm's exactly")
    {
        WAmendedOff off;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Plains", 2);
        CHECK(WGszAdmitted(s) == std::vector<std::string>{ "Birds of Paradise", "Overgrown Battlement",
                                                           "Arcades, the Strategist" });
    }
    SUBCASE("early, no enabler anywhere: Blossoms admitted, Tree still not (also the DEFAULT, ON since 2026-12-03)")
    {
        GameState d = WBase();
        WPut(d, "Forest", 1); WPut(d, "Plains", 2);
        CHECK(WGszAdmitted(d) == std::vector<std::string>{ "Birds of Paradise", "Wall of Blossoms",
                                                           "Overgrown Battlement", "Arcades, the Strategist" });
        ArmOn on;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Plains", 2);
        CHECK(WGszAdmitted(s) == std::vector<std::string>{ "Birds of Paradise", "Wall of Blossoms",
                                                           "Overgrown Battlement", "Arcades, the Strategist" });
    }
    SUBCASE("Assault Formation in HAND: Tree admitted")
    {
        ArmOn on;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Plains", 2);
        WHandOf(s, { "Assault Formation" });
        CHECK(WPos(WGszAdmitted(s), "Tree of Redemption") >= 0);
    }
    SUBCASE("a second GSZ in hand, Arcades in the library, 5 mana next turn: Tree admitted; 4 next turn: not")
    {
        ArmOn on;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3); WPut(s, "Temple Garden", 4);
        WHandOf(s, { "Green Sun's Zenith", "Green Sun's Zenith", "Forest" });
        CHECK(WPos(WGszAdmitted(s), "Tree of Redemption") >= 0);
        GameState t = WBase();
        WPut(t, "Forest", 1); WPut(t, "Forest", 2); WPut(t, "Plains", 3); WPut(t, "Temple Garden", 4);
        WHandOf(t, { "Green Sun's Zenith", "Green Sun's Zenith" });   // no land in hand: 4 mana next turn
        CHECK(WPos(WGszAdmitted(t), "Tree of Redemption") < 0);
        GameState u = WBase();
        WPut(u, "Forest", 1); WPut(u, "Forest", 2); WPut(u, "Plains", 3); WPut(u, "Temple Garden", 4);
        WHandOf(u, { "Green Sun's Zenith", "Forest" });               // the only GSZ is the one being cast
        CHECK(WPos(WGszAdmitted(u), "Tree of Redemption") < 0);
    }
    SUBCASE("the Birds COLOUR clause: at good mana Birds stays a target only while the hand is colour-stuck")
    {
        // Four Forests (M = 4, "good mana": the rules skip Birds). Wall of Denial ({1}{W}{U}) in hand needs W and U
        // that no source makes -> the amended arm keeps Birds; the rules arm alone does not.
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Forest", 3); WPut(s, "Forest", 4);
        WHandOf(s, { "Wall of Denial" });
        GameState r = s;
        {
            WAmendedOff off;
            CHECK(WPos(WGszAdmitted(r), "Birds of Paradise") < 0);          // arm off: the rules' M >= 4 skip
        }
        {
            ArmOn on;
            GameState a = s;
            CHECK(WPos(WGszAdmitted(a), "Birds of Paradise") >= 0);         // colour-stuck: Birds admitted
            GameState h = s;                                                 // a Hallowed Fountain in hand, drop
            WHandOf(h, { "Hallowed Fountain" });                             // open: W and U are reachable
            CHECK(WPos(WGszAdmitted(h), "Birds of Paradise") < 0);
            GameState d = h;                                                 // ...but not with the drop used
            d.players[0].lands_played_this_turn = 1;
            CHECK(WPos(WGszAdmitted(d), "Birds of Paradise") >= 0);
            GameState g = WBase();                                           // a mono-G hand at good mana: no
            WPut(g, "Forest", 1); WPut(g, "Forest", 2); WPut(g, "Forest", 3); WPut(g, "Forest", 4);
            WHandOf(g, { "Wall of Blossoms", "Overgrown Battlement" });      // colour need -> Birds still skipped
            CHECK(WPos(WGszAdmitted(g), "Birds of Paradise") < 0);
        }
    }
    SUBCASE("the amendments only ADD: a colour-stuck Birds does not suppress the withdraw (Jaddi at two mana stays)")
    {
        // The s8325001 gi14 shape: M = 4, A = 2, no enabler, Wall of Denial in hand with no blue source. The rules
        // withdraw (only Birds / Jaddi are payable and both are skipped); the first amended version kept Birds by the
        // colour clause, which suppressed the withdraw and dropped Jaddi.
        ArmOn on;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Plains", 3); WPut(s, "Plains", 4);
        s.battlefield[2].tapped = true; s.battlefield[3].tapped = true;
        WHandOf(s, { "Wall of Denial" });
        CHECK(WGszAdmitted(s).size() == 6);
    }
    SUBCASE("the amendments only ADD: an early Blossoms does not suppress the withdraw (GSZ -> Arcades stays)")
    {
        // The s8300001 gi21 shape: M = A = 5, no enabler, Arcades in hand and castable ({W}{U}{G} out): the rules skip
        // every payable target and withdraw, so GSZ -> Arcades is offered; the first amended version kept Blossoms,
        // which suppressed the withdraw and dropped GSZ -> Arcades.
        ArmOn on;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Hallowed Fountain", 2); WPut(s, "Temple Garden", 3); WPut(s, "Forest", 4);
        WPut(s, "Plains", 5);
        WHandOf(s, { "Arcades, the Strategist" });
        const std::vector<std::string> a = WGszAdmitted(s);
        CHECK(WPos(a, "Arcades, the Strategist") >= 0);
        CHECK(a.size() == 5);   // all but Jaddi: the narrowed never-Jaddi (default ON) prunes it at A = 5
    }
    SUBCASE("the amended set contains the rules arm's on every board here")
    {
        std::vector<GameState> boards;
        { GameState s = WBase(); WPut(s, "Forest", 1); WPut(s, "Plains", 2); boards.push_back(s); }
        { GameState s = WJaddiA3(); boards.push_back(s); }
        { GameState s = WJaddiA3(); WHandOf(s, { "Wall of Denial", "Arcades, the Strategist" }); boards.push_back(s); }
        { GameState s = WBase(); WPut(s, "Assault Formation", 9); WPut(s, "Forest", 1); WPut(s, "Plains", 2);
          WPut(s, "Forest", 3); boards.push_back(s); }
        { GameState s = WBase(); WPut(s, "Forest", 1); WPut(s, "Forest", 2); WPut(s, "Forest", 3); WPut(s, "Forest", 4);
          WHandOf(s, { "Wall of Denial", "Green Sun's Zenith", "Green Sun's Zenith", "Forest" }); boards.push_back(s); }
        for (const GameState& b : boards)
        {
            GameState r = b;
            const std::vector<std::string> rules = WGszAdmitted(r);
            ArmOn on;
            GameState a = b;
            const std::vector<std::string> amended = WGszAdmitted(a);
            for (const std::string& n : rules) { CHECK_MESSAGE(WPos(amended, n.c_str()) >= 0, n); }
        }
    }
    SUBCASE("MTG_WALLS_GSZ_RULES=0: the amended arm adds nothing (it amends the rules)")
    {
        ArmOn on;
        heurarm::t_arm[heurarm::WALLS_GSZ_RULES] = 0;
        GameState s = WBase();
        WPut(s, "Forest", 1); WPut(s, "Plains", 2);
        const std::vector<std::string> a = WGszAdmitted(s);
        heurarm::t_arm[heurarm::WALLS_GSZ_RULES] = -1;
        CHECK(a.size() == 6);
    }
}

// ---- Assault Formation's +0/+1 off a main-1 FLOAT (analysis-Walls.md, "Float-funded main-1 toughness pump") ---------
// End to end: test/scenarios/walls_float_funds_formation_pump.json (lethal only through the float pump).
namespace
{
GameState WFloatBoard(int float_green)
{
    GameState s = WBase();
    s.deck_has_toughness_damage = true;
    WPut(s, "Assault Formation", 9);
    WPut(s, "Wall of Omens", 1);
    WPut(s, "Shield Sphere", 2);
    WPut(s, "Forest", 10);
    s.floating_mana.green = float_green;
    return s;
}
std::vector<int> WFloatPumpCounts(const GameState& s, bool is_pre_combat)
{
    std::vector<int> ks;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, is_pre_combat))
    {
        if (a.kind == Action::Kind::ActivatePump && a.sac_source_id == 9 && a.gy_exile_mode == 2)
        { ks.push_back(a.chosen_x); }
    }
    std::sort(ks.begin(), ks.end());
    return ks;
}
}  // namespace

TEST_CASE("Walls float pump: the provider offers the counts the float funds, only with an attacker")
{
    GameState s = WFloatBoard(3);
    const Permanent& f = WNum(s, 9);
    CHECK(WProvider().MainPhaseTeamPumpCounts(s, f, 1) == std::vector<int>{ 1 });
    s.floating_mana.green = 4;   // 4 float + the Forest = 5: one pump affordable, ceil(4/3) = 2 capped at 1
    CHECK(WProvider().MainPhaseTeamPumpCounts(s, f, 1) == std::vector<int>{ 1 });
    CHECK(WProvider().MainPhaseTeamPumpCounts(s, f, 2) == std::vector<int>{ 1, 2 });
    s.floating_mana.green = 1;   // the float funds part of one pump: k = 1 only (k = 2 would be land mana alone)
    CHECK(WProvider().MainPhaseTeamPumpCounts(s, f, 3) == std::vector<int>{ 1 });
    s.floating_mana.green = 0;
    CHECK(WProvider().MainPhaseTeamPumpCounts(s, f, 3).empty());
    GameState t = WFloatBoard(3);
    for (Permanent& p : t.battlefield) { if (p.card.IsCreature()) { p.entered_this_turn = true; } }
    CHECK(WProvider().MainPhaseTeamPumpCounts(t, WNum(t, 9), 1).empty());   // nothing can attack this turn
}

TEST_CASE("Walls float pump: CollectActions emits it pre-combat with a float, and nowhere else")
{
    CHECK(WFloatPumpCounts(WFloatBoard(3), true) == std::vector<int>{ 1 });
    CHECK(WFloatPumpCounts(WFloatBoard(3), false).empty());   // after combat a +0/+1 changes nothing
    CHECK(WFloatPumpCounts(WFloatBoard(0), true).empty());    // no float: the combat converter owns it
    GameState s = WFloatBoard(3);
    s.deck_has_toughness_damage = false;                      // toughness is not damage: nothing reads it
    CHECK(WFloatPumpCounts(s, true).empty());
}

TEST_CASE("Walls float pump: a float beside the pump is a NEW site-9 key (the re-plan onto the float)")
{
    GameState start = WFloatBoard(0);
    const std::vector<uint64_t> pre = TurnSolver::SnapshotActivatableAbilities(start);
    GameState after = WFloatBoard(3);
    CHECK(TurnSolver::PostEntryActivationPending(after, pre));
    // Present at plan start with the same float -> nothing new.
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(after, TurnSolver::SnapshotActivatableAbilities(after)));
    // Spending the float (back to none) never arms.
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(start, TurnSolver::SnapshotActivatableAbilities(after)));
    // With the plain pump key ALREADY live at plan start (enough lands), the float alone still arms -- pre-combat
    // only: in the post-combat main there is no float key, so the same float arms nothing.
    auto rich = [](int fl, Phase ph)
    {
        GameState g = WFloatBoard(fl);
        WPut(g, "Forest", 11); WPut(g, "Forest", 12);
        g.phase = ph;
        return g;
    };
    CHECK(TurnSolver::PostEntryActivationPending(
        rich(3, Phase::PreCombatMain), TurnSolver::SnapshotActivatableAbilities(rich(0, Phase::PreCombatMain))));
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(
        rich(3, Phase::PostCombatMain), TurnSolver::SnapshotActivatableAbilities(rich(0, Phase::PostCombatMain))));
}
