// Unit tests for the Curses onboarding (2026-12-24; docs/design/analysis-Curses.md, logs/curses/drafts/). Every number
// is a RULES number read off the Oracle text (Scryfall, 2026-12-24):
//   * Kodama's Reach {2}{G}: "Search your library for up to two basic land cards, reveal those cards, put one onto the
//     battlefield tapped and the other into your hand, then shuffle."
//   * Savage Lands: "This land enters tapped. {T}: Add {B}, {R}, or {G}."
//   * Curse of Thirst {4}{B}: "Enchant player. At the beginning of enchanted player's upkeep, this Aura deals damage to
//     that player equal to the number of Curses attached to them."
//   * Curse of the Pierced Heart {1}{R}: "Enchant player. At the beginning of enchanted player's upkeep, this Aura
//     deals 1 damage to that player or a planeswalker that player controls."
//   * Curse of Death's Hold {3}{B}{B}: "Enchant player. Creatures enchanted player controls get -1/-1."
//   * Brainspoil {3}{B}{B}: "Destroy target creature that isn't enchanted. It can't be regenerated. Transmute {1}{B}{B}."
// Focused target: mtg-curses-test (curses_main.cpp + this file); also listed in mtg-test.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "runner/GoldFishRunner.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& CD(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card CC(const char* name, int number) { Card c = CD(name).card; c.m_number = number; return c; }
void CL(Library& lib, std::initializer_list<Card> cards) { lib.assign(cards.begin(), cards.end()); }
const CursesProvider& Prov() { static const CursesProvider p; return p; }
const GenericProvider& Gen() { static const GenericProvider p; return p; }

// A board with players[0] active in main 1, Curse traits stamped as StampDeckTraits would for the Curses list.
GameState Base()
{
    GameState s;
    s.m_provider = &Prov();
    s.active_player_index = 0; s.turn_number = 4; s.phase = Phase::PreCombatMain;
    s.players[0].life = 20; s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop: keeps the plan space small
    s.deck_has_player_curses = true; s.deck_has_curse_pt = true;
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(CC("Swamp", 60000 + k)); }
    return s;
}
void CP(GameState& s, const char* name, int number, int who = 0)
{ Permanent p; p.card = CC(name, number); p.controller_index = p.owner_index = who; s.battlefield.push_back(p); }
Permanent Curse(const char* name, int num, int who)
{ Permanent p; p.card = CC(name, num); p.controller_index = p.owner_index = 0; p.enchanted_player = static_cast<int8_t>(who); return p; }
// A scheduled opponent spawn, built exactly as GameEngine's spawn site builds it (a definition-less token).
Permanent Spawn(int num, int pw, int tg, int ctrl = 1)
{
    Card t; t.m_name = std::to_string(pw) + "/" + std::to_string(tg) + " Creature"; t.RehashName();
    t.AddType(CardType::Creature); t.m_power = pw; t.m_toughness = tg; t.m_number = num;
    Permanent p; p.card = t; p.controller_index = p.owner_index = ctrl; return p;
}
bool Has(const GameState& s, int num)
{ for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return true; } } return false; }
int Idx(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i) { if (s.battlefield[i].card.m_number == num) { return i; } }
    return -1;
}
int CountIn(const std::vector<Card>& zone, const char* name)
{ int n = 0; for (const Card& c : zone) { if (c.m_name.str() == name) { ++n; } } return n; }
int LibCount(const GameState& s, const char* name)
{
    int n = 0;
    for (std::size_t i = 0; i < s.players[0].library.size(); ++i) { if (s.players[0].library[i].m_name.str() == name) { ++n; } }
    return n;
}
struct HeadsScope
{
    explicit HeadsScope(int h) { gamesetup::t_setup.opponent_heads = h; }
    ~HeadsScope() { gamesetup::t_setup.opponent_heads = -1; }
};
// The player targets the autonomous enumeration offers for `spell`'s hand cast.
std::set<int> CurseTargets(const GameState& s, const char* spell)
{
    std::set<int> t;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == spell) { t.insert(a.player_target); } }
    return t;
}
// Brainspoil's offered destroy targets (enchant_target = the victim's m_number).
std::vector<int> DestroyTargets(const GameState& s, const char* spell)
{
    std::vector<int> t;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == spell) { t.push_back(a.enchant_target); } }
    return t;
}
} // namespace

// ===================================== Kodama's Reach / Savage Lands (Tier 1) =====================================

TEST_CASE("Savage Lands: enters tapped, taps for B/R/G, is no Forest and not basic")
{
    const CardDefinition& d = CD("Savage Lands");
    CHECK(d.params.enters_tapped);
    CHECK(d.params.produces.size() == 3);
    CHECK_FALSE(CardHasSubtype(d.card, "Forest"));
    CHECK_FALSE(d.card.HasSupertype(Supertype::Basic));
    GameState s = Base();
    EnterLand(s, d, 5);
    REQUIRE(s.battlefield.size() == 1);
    CHECK(s.battlefield[0].tapped);
    CHECK_FALSE(LandAuraHostOk(s, s.battlefield[0], CD("Utopia Sprawl").params));
}

TEST_CASE("Kodama's Reach: Cultivate's params; one basic onto the battlefield tapped, the other into hand")
{
    const CardParams& p = CD("Kodama's Reach").params;
    CHECK(p.land_search_on_resolve);
    CHECK(p.land_search_count == 2);
    CHECK(p.land_search_to_hand == 1);
    CHECK(p.land_search_basic_only);
    CHECK(p.land_search_tapped);
    CHECK(CD("Kodama's Reach").card.m_mana_cost.ManaValue() == 3);
    // The shared land-search path (Cultivate's): every ordered (battlefield, hand) split of the BASICS only.
    GameState s = Base();
    CL(s.players[0].library, {CC("Forest", 1), CC("Swamp", 2), CC("Savage Lands", 3)});
    const LandSearchSpec sp = LandSearchSpecOf(p);
    const auto picks = LandSearchPicks(s, 0, sp);
    CHECK(picks.size() == 2);   // (Forest, Swamp), (Swamp, Forest); Savage Lands is not basic
    for (const auto& pk : picks)
    { for (const std::string& nm : pk) { CHECK(nm != "Savage Lands"); } }
    CHECK(LandSearchBattlefieldCount(sp, 2) == 1);
    CHECK(LandSearchBattlefieldCount(sp, 1) == 1);
}

// ========================================= the "Enchant player" Curse model =========================================

TEST_CASE("Curses: params parsed; a Curse is NOT an Aura with a host (no is_aura)")
{
    for (const char* n : {"Curse of Thirst", "Curse of the Pierced Heart", "Curse of Death's Hold"})
    {
        const CardDefinition& d = CD(n);
        CHECK_MESSAGE(d.params.enchant_player, n);
        CHECK_MESSAGE(!d.params.is_aura, n);
        CHECK_MESSAGE(CardHasSubtype(d.card, "Curse"), n);
        CHECK_MESSAGE(d.card.HasType(CardType::Enchantment), n);
    }
    CHECK(CD("Curse of Thirst").params.enchanted_upkeep_damage_per_curse);
    CHECK(CD("Curse of Thirst").card.m_mana_cost.ManaValue() == 5);
    CHECK(CD("Curse of the Pierced Heart").params.enchanted_upkeep_damage == 1);
    CHECK(CD("Curse of the Pierced Heart").card.m_mana_cost.ManaValue() == 2);
    CHECK(CD("Curse of Death's Hold").params.enchanted_creatures_power == -1);
    CHECK(CD("Curse of Death's Hold").params.enchanted_creatures_toughness == -1);
    CHECK(CD("Curse of Death's Hold").card.m_mana_cost.ManaValue() == 5);
}

TEST_CASE("Curses: StampDeckTraits arms the Curse gates for the Curses list only")
{
    CD("Curse of Thirst");
    GameState s; GoldFishRunner::StampDeckTraits(s, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Curses/Curses.cod")));
    CHECK(s.deck_has_player_curses);
    CHECK(s.deck_has_curse_pt);
    GameState g; GoldFishRunner::StampDeckTraits(g, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Black Drain/Black Drain.cod")));
    CHECK_FALSE(g.deck_has_player_curses);
    CHECK_FALSE(g.deck_has_curse_pt);
}

TEST_CASE("Curse of Thirst counts every Curse on its player, Pierced Heart pings 1, at the OPPONENT's upkeep only")
{
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    s.battlefield.push_back(Curse("Curse of Thirst", 102, 1));
    s.battlefield.push_back(Curse("Curse of the Pierced Heart", 103, 1));
    s.battlefield.push_back(Curse("Curse of Death's Hold", 104, 0));      // on US: not counted for the opponent
    CHECK(CursesAttachedTo(s, 1) == 3);
    CHECK(CursesAttachedTo(s, 0) == 1);
    CHECK(CurseNamesAttachedTo(s, 1).size() == 3);
    PerformCurseUpkeepTriggers(s, /*opponent_upkeep=*/false);             // our upkeep: nothing damages the opponent
    CHECK(s.players[1].life == 20);
    PerformCurseUpkeepTriggers(s, /*opponent_upkeep=*/true);
    CHECK(s.players[1].life == 20 - (3 + 3 + 1));
    CHECK(s.players[0].life == 20);
}

TEST_CASE("A Curse of Thirst on US damages us at OUR upkeep (human / unpruned only)")
{
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 0));
    PerformCurseUpkeepTriggers(s, true);  CHECK(s.players[0].life == 20);
    PerformCurseUpkeepTriggers(s, false); CHECK(s.players[0].life == 19);
}

TEST_CASE("Curse upkeep triggers are deck-gated: no deck_has_player_curses, no damage")
{
    GameState s = Base();
    s.deck_has_player_curses = false;
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    PerformCurseUpkeepTriggers(s, true);
    CHECK(s.players[1].life == 20);
}

TEST_CASE("Opponent-upkeep Curse kill: the rollout credits OUR turn N (opponent_lost_in_own_turn)")
{
    GameState s = Base();
    s.players[1].life = 3;
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    s.battlefield.push_back(Curse("Curse of the Pierced Heart", 102, 1));
    const int turn = s.turn_number;
    TurnSolver::SimulateEndAndStartNextTurnForTest(s);
    CHECK(s.players[1].life <= 0);
    CHECK(OpponentHasLost(s));
    CHECK(s.turn_number == turn);
    CHECK(s.opponent_lost_in_own_turn);
}

TEST_CASE("Opponent-upkeep Curse damage that does not kill: the turn advances and the damage is dealt once")
{
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    s.battlefield.push_back(Curse("Curse of the Pierced Heart", 102, 1));
    const int turn = s.turn_number;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(s.players[1].life == 20 - 2 - 1);
    CHECK(s.turn_number == turn + 1);
}

TEST_CASE("2HG: Thirst on head 2 counts only head 2's Curses and hits the shared pool")
{
    HeadsScope heads(2);
    GameState s = Base(); s.players[1].life = 30;
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 2));
    s.battlefield.push_back(Curse("Curse of the Pierced Heart", 102, 1));
    s.battlefield.push_back(Curse("Curse of Death's Hold", 103, 1));
    PerformCurseUpkeepTriggers(s, true);
    CHECK(s.players[1].life == 30 - 1 /*Thirst: 1 Curse on head 2*/ - 1 /*Pierced*/);
}

TEST_CASE("Curse of Death's Hold: -1/-1 to the enchanted player's creatures; SBA at the shared checkpoint")
{
    GameState s = Base();
    s.battlefield.push_back(Spawn(9001, 1, 1));
    s.battlefield.push_back(Spawn(9002, 2, 2));
    CP(s, "Birds of Paradise", 20);
    s.battlefield.push_back(Curse("Curse of Death's Hold", 101, 1));
    const auto bonus = ComputeLordBonus(s.battlefield[static_cast<std::size_t>(Idx(s, 9002))].card, s, 1);
    CHECK(bonus.first == -1);
    CHECK(bonus.second == -1);
    TypeStaticsSbaCheckpoint(s);
    CHECK_FALSE(Has(s, 9001));
    REQUIRE(Has(s, 9002));
    CHECK(LethalToughness(s.battlefield[static_cast<std::size_t>(Idx(s, 9002))], s) == 1);
    CHECK(Has(s, 20));                                  // our Birds untouched
    s.battlefield[static_cast<std::size_t>(Idx(s, 101))].enchanted_player = 0;
    TypeStaticsSbaCheckpoint(s);
    CHECK_FALSE(Has(s, 20));                            // Birds 0/1 -> -1/0 dies
    CHECK(Has(s, 9002));
    CHECK(CountIn(s.players[0].graveyard, "Birds of Paradise") == 1);
}

TEST_CASE("Curse of Death's Hold on 2HG head 2 shrinks nothing (head 2 controls no creatures)")
{
    HeadsScope heads(2);
    GameState s = Base();
    s.battlefield.push_back(Spawn(9001, 1, 1));
    s.battlefield.push_back(Curse("Curse of Death's Hold", 101, 2));
    TypeStaticsSbaCheckpoint(s);
    CHECK(Has(s, 9001));
}

TEST_CASE("Executor SBA kills a 1/1 under Death's Hold with no damage marked (fast path opened)")
{
    GameState s = Base();
    s.battlefield.push_back(Spawn(9001, 1, 1));
    s.battlefield.push_back(Spawn(9002, 3, 3));
    s.battlefield.push_back(Curse("Curse of Death's Hold", 101, 1));
    AIEngine ai(MulliganProfile::DefaultProfile(), 0);
    GameEngine ge(ai);
    MtgTestSeam::GeCheckSba(ge, s);
    CHECK_FALSE(Has(s, 9001));
    CHECK(Has(s, 9002));
}

TEST_CASE("A Curse is not an orphaned Aura and does not enchant a creature")
{
    GameState s = Base();
    s.battlefield.push_back(Spawn(9001, 2, 2));
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    CHECK(SweepOrphanedAuras(s) == 0);
    CHECK(s.battlefield.size() == 2);
    CHECK(s.battlefield[1].aura_attached_to == 0);
    CHECK_FALSE(PermanentIsEnchanted(s, s.battlefield[0]));
}

TEST_CASE("Jokulhaups leaves our Curses on the battlefield, still attached and still counted by Thirst")
{
    GameState s = Base();
    CP(s, "Forest", 200); CP(s, "Mountain", 201); CP(s, "Birds of Paradise", 202);
    s.battlefield.push_back(Spawn(9001, 2, 2));
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    s.battlefield.push_back(Curse("Curse of the Pierced Heart", 102, 1));
    ResolveDestroyAllArtifactsCreaturesLands(s, 0, CD("Jokulhaups"));
    REQUIRE(s.battlefield.size() == 2);
    CHECK(Has(s, 101)); CHECK(Has(s, 102));
    CHECK(s.battlefield[static_cast<std::size_t>(Idx(s, 101))].enchanted_player == 1);
    CHECK(CursesAttachedTo(s, 1) == 2);
    PerformCurseUpkeepTriggers(s, /*opponent_upkeep=*/true);
    CHECK(s.players[1].life == 20 - (2 + 1));   // Thirst still counts both Curses
}

TEST_CASE("Enchant-player axis: the engine offers every player; CursesProvider prunes ourselves; 2HG searches both heads")
{
    GameState s = Base();
    CP(s, "Mountain", 1); CP(s, "Mountain", 2);
    s.players[0].hand.push_back(CC("Curse of the Pierced Heart", 50));
    s.m_provider = &Gen();                                    // base hook: no pruning
    CHECK(CurseTargets(s, "Curse of the Pierced Heart") == std::set<int>{0, 1});
    s.m_provider = &Prov();                                   // the deck's provider: the self cast pruned
    CHECK(CurseTargets(s, "Curse of the Pierced Heart") == std::set<int>{1});
    {
        HeadsScope heads(2);
        CHECK(CurseTargets(s, "Curse of the Pierced Heart") == std::set<int>{1, 2});
        s.m_provider = &Gen();
        CHECK(CurseTargets(s, "Curse of the Pierced Heart") == std::set<int>{0, 1, 2});
    }
}

TEST_CASE("ResolveCurseEnchantedPlayerFor: autonomous keeps the searched head; human with no chooser takes the opponent")
{
    GameState s = Base();
    const CardDefinition& d = CD("Curse of Thirst");
    CHECK(ResolveCurseEnchantedPlayerFor(s, d, 0, 0, false) == 0);
    CHECK(ResolveCurseEnchantedPlayerFor(s, d, 0, 1, false) == 1);
    CHECK(ResolveCurseEnchantedPlayerFor(s, d, 0, 0, true) == 1);
    { HeadsScope heads(2); CHECK(ResolveCurseEnchantedPlayerFor(s, d, 0, 2, false) == 2); }
    CHECK(ResolveCurseEnchantedPlayerFor(s, d, 0, 2, false) == 1);   // no second head -> head 1
}

TEST_CASE("Casting a Curse attaches it in BOTH worlds: rollout apply_one and the executor's EffectHandler")
{
    GameState s = Base();
    s.m_provider = &Prov();
    for (int k = 0; k < 5; ++k) { CP(s, "Swamp", 1 + k); }
    s.players[0].hand.push_back(CC("Curse of Thirst", 50));
    // Rollout: the plan that casts it (head 1 -- the only target CursesProvider offers).
    GameState ro = s;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool casts_it = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Curse of Thirst") { casts_it = true; } }
        if (!casts_it) { continue; }
        TurnSolver::ApplyPlan(ro, p, true);
        found = true;
        break;
    }
    REQUIRE(found);
    REQUIRE(Idx(ro, 50) >= 0);
    CHECK(ro.battlefield[static_cast<std::size_t>(Idx(ro, 50))].enchanted_player == 1);
    CHECK(ro.battlefield[static_cast<std::size_t>(Idx(ro, 50))].aura_attached_to == 0);
    CHECK(CursesAttachedTo(ro, 1) == 1);
    // Executor: the stack entry, player_target 1, through EffectHandler::Resolve.
    GameState ex = s;
    StackEntry e; e.type = StackEntry::EntryType::Spell;
    e.source = ex.players[0].hand.back(); ex.players[0].hand.pop_back();
    e.controller_index = 0; e.player_target = 1;
    CHECK(EffectHandler::Resolve(ex, e, CD("Curse of Thirst")));
    REQUIRE(Idx(ex, 50) >= 0);
    CHECK(ex.battlefield[static_cast<std::size_t>(Idx(ex, 50))].enchanted_player == 1);
    // ...and with player_target 0 (the self cast, MTG_UNPRUNED / a base-hook provider): on us.
    GameState ex0 = s;
    StackEntry e0 = e; e0.source = ex0.players[0].hand.back(); ex0.players[0].hand.pop_back(); e0.player_target = 0;
    CHECK(EffectHandler::Resolve(ex0, e0, CD("Curse of Thirst")));
    CHECK(ex0.battlefield[static_cast<std::size_t>(Idx(ex0, 50))].enchanted_player == 0);
}

TEST_CASE("PutAuraAttachedToPlayer (the Misfortunes hook): put, attached, counted at once")
{
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    const int idx = PutAuraAttachedToPlayer(s, 0, CC("Curse of the Pierced Heart", 102), 1, "test");
    REQUIRE(idx >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(idx)].enchanted_player == 1);
    CHECK(s.battlefield[static_cast<std::size_t>(idx)].card.m_number == 102);
    CHECK(CursesAttachedTo(s, 1) == 2);
    CHECK(CurseDamageMultiplier(s, 1) == 1);   // Bloodletting's stub until that card lands
}

TEST_CASE("Keys: states differing only in a Curse's enchanted player do not share a simulation key")
{
    HeadsScope heads(2);
    GameState a = Base();
    a.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    GameState b = a;
    b.battlefield[0].enchanted_player = 2;
    GameState c = a;
    CHECK(TurnSolver::SimulationKeyForTest(a) == TurnSolver::SimulationKeyForTest(c));
    CHECK(TurnSolver::SimulationKeyForTest(a) != TurnSolver::SimulationKeyForTest(b));
}

TEST_CASE("CursesProvider: routing, Curse cast-order tier, greedy value")
{
    CD("Curse of Thirst");
    CHECK(std::string(DetectDecisionProvider(DeckLoader::LoadFromFile(
              ResolveHeuristicDefaultsPath("decks/Curses/Curses.cod"))).Name()) == "Curses");
    GameState s = Base();
    CHECK(Prov().CastOrderRank(s, CD("Curse of Thirst")) == 17);
    CHECK(Prov().CastOrderRank(s, CD("Curse of Thirst")) < Prov().CastOrderRank(s, CD("Lightning Bolt")));
    // ONE order with the land wipes (PROVISIONAL): Curses < Bolt / Tutor / Brainspoil / Deluge < Jokulhaups < Reach
    // < Wildfire < Birds; Utopia Sprawl joins the wipe tier (45) only while a land wipe is in hand.
    const int bolt = Prov().CastOrderRank(s, CD("Lightning Bolt"));
    for (const char* n : { "Diabolic Tutor", "Brainspoil", "Toxic Deluge" })
    { CHECK(Prov().CastOrderRank(s, CD(n)) < 40); }
    CHECK(bolt < Prov().CastOrderRank(s, CD("Jokulhaups")));
    CHECK(Prov().CastOrderRank(s, CD("Jokulhaups")) == 40);
    CHECK(Prov().CastOrderRank(s, CD("Kodama's Reach")) == 45);
    CHECK(Prov().CastOrderRank(s, CD("Wildfire")) == 50);
    CHECK(Prov().CastOrderRank(s, CD("Birds of Paradise")) == 55);
    CHECK(Prov().CastOrderRank(s, CD("Utopia Sprawl")) == Gen().CastOrderRank(s, CD("Utopia Sprawl")));
    CHECK(Prov().CastOrderRank(s, CD("Utopia Sprawl")) < 17);   // no wipe in hand: Generic's ramp tier, fixes first
    {
        GameState h = s; h.players[0].hand.push_back(CC("Wildfire", 300));
        CHECK(Prov().CastOrderRank(h, CD("Utopia Sprawl")) == 45);
    }
    CHECK(std::string(Prov().CastOrderTierName(40)).find("JOKULHAUPS") == 0);
    int v = 0;
    REQUIRE(Prov().ArchetypeCardValue(s, CD("Curse of Thirst"), 100, v));
    CHECK(v == 100);                                   // a lone Thirst deals 1 at the next upkeep
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    REQUIRE(Prov().ArchetypeCardValue(s, CD("Curse of the Pierced Heart"), 100, v));
    CHECK(v == 200);                                   // its 1 + the Thirst's count rises by 1
    s.battlefield.push_back(Spawn(9001, 1, 1));
    REQUIRE(Prov().ArchetypeCardValue(s, CD("Curse of Death's Hold"), 100, v));
    CHECK(v == 100 + 50);                              // Thirst +1, one spawn killed
}

TEST_CASE("CursesProvider: Toxic Deluge opted in, offered only while an opponent creature exists")
{
    GameState s = Base();
    CHECK(Prov().CastsModelledInertCard(CD("Toxic Deluge")));
    CHECK_FALSE(Prov().OffersCastNow(s, 0, CD("Toxic Deluge")));
    CP(s, "Birds of Paradise", 20);
    CHECK_FALSE(Prov().OffersCastNow(s, 0, CD("Toxic Deluge")));   // our own creature does not count
    s.battlefield.push_back(Spawn(9001, 2, 2));
    CHECK(Prov().OffersCastNow(s, 0, CD("Toxic Deluge")));
    CHECK(Prov().OffersCastNow(s, 0, CD("Lightning Bolt")));
}

// ================================================== Brainspoil ==================================================

TEST_CASE("Brainspoil: params -- targeted destroy, unenchanted filter, transmute {1}{B}{B}, MV 5")
{
    const CardDefinition& d = CD("Brainspoil");
    CHECK(IsTargetedDestroy(d.params));
    CHECK(d.params.destroy_target);
    CHECK(d.params.destroy_target_unenchanted);
    CHECK(d.params.allow_self_target);
    REQUIRE(d.params.transmute_cost.has_value());
    CHECK(d.params.transmute_cost->ManaValue() == 3);
    CHECK(d.params.transmute_cost->black == 2);
    CHECK(d.card.m_mana_cost.ManaValue() == 5);
    CHECK(TransmuteSearchParams(d.card).tutor_exact_mv == 5);
}

TEST_CASE("Brainspoil: an enchanted creature is not a legal target; an unenchanted one is (cast + resolution)")
{
    GameState s = Base();
    for (int k = 0; k < 5; ++k) { CP(s, "Swamp", 1 + k); }
    CP(s, "Flinthoof Boar", 30, 1);
    CP(s, "Flinthoof Boar", 31, 1);
    CP(s, "Rancor", 32, 1);
    s.battlefield[static_cast<std::size_t>(Idx(s, 32))].aura_attached_to = 30;      // 30 is enchanted
    s.players[0].hand.push_back(CC("Brainspoil", 50));
    const CardDefinition& def = CD("Brainspoil");
    CHECK_FALSE(MillRemovalTargetLegal(s, 0, def, s.battlefield[static_cast<std::size_t>(Idx(s, 30))]));
    CHECK(MillRemovalTargetLegal(s, 0, def, s.battlefield[static_cast<std::size_t>(Idx(s, 31))]));
    CHECK(DestroyTargets(s, "Brainspoil") == std::vector<int>{31});
    // Resolution re-check (CR 608.2b): an Aura attached after the cast -> the destroy does nothing.
    s.battlefield[static_cast<std::size_t>(Idx(s, 32))].aura_attached_to = 31;
    ResolveCreatureRemovalAt(s, Idx(s, 31), def, 0, -1);
    CHECK(Has(s, 31));
    CHECK_FALSE(PermanentIsEnchanted(s, s.battlefield[static_cast<std::size_t>(Idx(s, 30))]));
}

TEST_CASE("Brainspoil on an opponent spawn: offered and kills it in both worlds; a cursed player's creature is not enchanted")
{
    GameState s = Base();
    for (int k = 0; k < 5; ++k) { CP(s, "Swamp", 1 + k); }
    s.battlefield.push_back(Spawn(9001, 6, 6));
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));   // the opponent is cursed: its spawn is NOT enchanted
    s.players[0].hand.push_back(CC("Brainspoil", 50));
    CHECK(DestroyTargets(s, "Brainspoil") == std::vector<int>{9001});
    GameState ro = s;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool casts_it = false;
        for (const Action& x : p.actions)
        { if (x.kind == Action::Kind::CastFromHand && x.card_name.str() == "Brainspoil") { casts_it = true; } }
        if (!casts_it) { continue; }
        TurnSolver::ApplyPlan(ro, p, true);
        found = true;
        break;
    }
    REQUIRE(found);
    CHECK_FALSE(Has(ro, 9001));
    CHECK(CountIn(ro.players[0].graveyard, "Brainspoil") == 1);
    GameState ex = s;
    StackEntry e; e.type = StackEntry::EntryType::Spell;
    e.source = ex.players[0].hand.back(); ex.players[0].hand.pop_back(); e.controller_index = 0;
    Target t; t.type = Target::Type::Permanent; t.permanent_index = Idx(ex, 9001); e.targets.push_back(t);
    EffectHandler::Resolve(ex, e, CD("Brainspoil"));
    CHECK_FALSE(Has(ex, 9001));
}

TEST_CASE("Brainspoil: our own Birds is a legal target; the base provider offers it, CursesProvider does not")
{
    GameState s = Base();
    for (int k = 0; k < 5; ++k) { CP(s, "Swamp", 1 + k); }
    CP(s, "Birds of Paradise", 20);
    s.players[0].hand.push_back(CC("Brainspoil", 50));
    CHECK(MillRemovalTargetLegal(s, 0, CD("Brainspoil"), s.battlefield[static_cast<std::size_t>(Idx(s, 20))]));
    s.m_provider = &Gen();
    CHECK(DestroyTargets(s, "Brainspoil") == std::vector<int>{20});
    s.m_provider = &Prov();
    CHECK_FALSE(Prov().OffersDestroyOwnTarget(s, CD("Brainspoil"), s.battlefield[static_cast<std::size_t>(Idx(s, 20))]));
    CHECK(DestroyTargets(s, "Brainspoil").empty());
}

TEST_CASE("Brainspoil transmute: finds only mana-value-5 cards; discards itself; one Channel per legal name")
{
    GameState s = Base();
    CL(s.players[0].library, {});
    s.players[0].hand.push_back(CC("Brainspoil", 50));
    int n = 200;
    for (const char* c : {"Curse of Thirst", "Curse of Death's Hold", "Brainspoil", "Curse of the Pierced Heart",
                          "Kodama's Reach", "Lightning Bolt"})
    { s.players[0].library.push_back(CC(c, n++)); }
    const CardParams tp = TransmuteSearchParams(CD("Brainspoil").card);
    std::set<std::string> cands;
    for (const std::string& nm : Prov().TutorCandidates(s, 0, tp)) { cands.insert(nm); }
    CHECK(cands == std::set<std::string>{ "Curse of Thirst", "Curse of Death's Hold", "Brainspoil" });
    GameState a = s;
    ApplyTransmute(a, 0, 0, "Brainspoil", "Curse of Thirst");
    CHECK(CountIn(a.players[0].hand, "Curse of Thirst") == 1);
    CHECK(CountIn(a.players[0].hand, "Brainspoil") == 0);
    CHECK(CountIn(a.players[0].graveyard, "Brainspoil") == 1);
    CHECK(LibCount(a, "Curse of Thirst") == 0);
    // The enumerator: one Channel (transmute) per legal name, given {1}{B}{B} available.
    GameState e = s;
    for (int k = 0; k < 3; ++k) { CP(e, "Swamp", 1 + k); }
    std::set<std::string> found;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(e, /*is_pre_combat=*/true))
    {
        for (const Action& x : p.actions)
        { if (x.kind == Action::Kind::Channel && x.card_name.str() == "Brainspoil") { found.insert(x.tutor_target.str()); } }
    }
    CHECK(found == std::set<std::string>{ "Curse of Thirst", "Curse of Death's Hold", "Brainspoil" });
}
