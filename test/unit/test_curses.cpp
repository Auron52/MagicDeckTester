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
//   (the USER's 2026-12-26 list; Scryfall 2026-12-26)
//   * Cruel Reality {5}{B}{B}: "Enchant player. At the beginning of enchanted player's upkeep, that player sacrifices a
//     creature or planeswalker of their choice. If the player can't, they lose 5 life."
//   * Curse of Fool's Wisdom {4}{B}{B}: "Enchant player. Whenever enchanted player draws a card, they lose 2 life and you
//     gain 2 life. Madness {3}{B}"
// Focused target: mtg-curses-test (curses_main.cpp + this file); also listed in mtg-test.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/BottomKeepTarget.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/OpponentDeck.h"
#include "runner/GoldFishRunner.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "mtg_test_seam.h"
#include "name_only.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <tuple>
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
// A per-thread heurarm override for one slot (cleared on scope exit) -- the landwipe tests' LwArm.
struct CuArm
{
    explicit CuArm(heurarm::Slot slot, int v) { heurarm::t_arm[static_cast<std::size_t>(slot)] = static_cast<std::int8_t>(v); }
    ~CuArm() { heurarm::Clear(); }
};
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
    CHECK_FALSE(s.deck_has_curse_pt);   // the 2026-12-26 list holds no Curse of Death's Hold
    CHECK(s.deck_has_madness);          // Curse of Fool's Wisdom's madness {3}{B}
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
    CHECK(CurseDamageMultiplier(s, 1) == 1);   // no Curse of Bloodletting on the opponent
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
    // THE USER'S FULL ORDER (2026-12-26), re-ranked for the USER's 2026-12-26 list and the USER's 2026-12-26 rulings:
    // Jokulhaups, Wildfire ("treat it the same as Jokulhaups"), [land drop: searched], Utopia Sprawl, [Brainspoil's
    // transmute: 4, an activation rank], then the rest, one rank each (every nonland card of the main zone, 13 names).
    const std::vector<std::pair<const char*, int>> want = {
        { "Jokulhaups", 1 }, { "Wildfire", 2 }, { "Utopia Sprawl", 3 },
        { "Curse of Bloodletting", 10 }, { "Curse of Thirst", 11 }, { "Cruel Reality", 12 },
        { "Curse of Fool's Wisdom", 13 }, { "Curse of Misfortunes", 14 }, { "Lightning Bolt", 20 },
        { "Brainspoil", 21 }, { "Toxic Deluge", 22 }, { "Kodama's Reach", 45 },
        { "Birds of Paradise", 55 } };
    for (const auto& w : want) { CHECK_MESSAGE(Prov().CastOrderRank(s, CD(w.first)) == w.second, w.first); }
    // Cards that left the list fall back (a Curse to 17, Diabolic Tutor to a Generic tier), ties broken by name.
    CHECK(Prov().CastOrderRank(s, CD("Curse of the Pierced Heart")) == 17);
    CHECK(Prov().CastOrderRank(s, CD("Curse of Death's Hold")) == 17);
    {   // Sprawl's rank no longer depends on a wipe in hand (it stays right after Jokulhaups always).
        GameState h = s; h.players[0].hand.push_back(CC("Wildfire", 300));
        CHECK(Prov().CastOrderRank(h, CD("Utopia Sprawl")) == 3);
    }
    CHECK(Prov().CastOrderTotalByName());
    CHECK(std::string(Prov().CastOrderTierName(1)).find("JOKULHAUPS") == 0);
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

// USER 2026-12-26: "we should make the order full with one item per line. I don't like unlisted orders because they act
// different based on hand order." Every NONLAND card of the shipped decklist has its OWN explicit rank: distinct, and
// one of CursesProvider's listed tiers (never a Generic / fallback rank, whose ties would fall back to hand order).
TEST_CASE("CursesProvider: every nonland card of the decklist has a distinct explicit cast-order rank")
{
    CD("Curse of Thirst");
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Curses/Curses.cod"));
    const GameState s = Base();
    std::map<int, std::string> by_rank;
    std::set<std::string> seen;
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition& d = CD(c.m_name.str().c_str());
        if (d.card.IsLand() || !seen.insert(c.m_name.str()).second) { continue; }
        const int r = Prov().CastOrderRank(s, d);
        CHECK_MESSAGE((r != 17 && r != 40), c.m_name.str());   // the outside-the-list fallbacks
        const char* tier = Prov().CastOrderTierName(r);
        CHECK_MESSAGE(tier != nullptr, c.m_name.str());
        const auto ins = by_rank.emplace(r, c.m_name.str());
        const std::string msg = c.m_name.str() + " shares rank " + std::to_string(r) + " with " + ins.first->second;
        CHECK_MESSAGE(ins.second, msg);
    }
    // The MAIN zone only (the .cod loader puts <zone name="side"> into deck.sideboard, never the library).
    CHECK(deck.mainboard.size() == 60);
    CHECK(by_rank.size() == seen.size());   // every distinct nonland card its own rank
    CHECK(seen.size() == 13);               // the 2026-12-26 main zone's nonland names
    CHECK(seen.count("Diabolic Tutor") == 0);   // moved to the sideboard (USER: "it will stay out for now")
    CHECK(deck.sideboard.size() == 1);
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
    const CuArm cast_on(heurarm::CURSES_BRAINSPOIL_CAST_PRUNE, 0);   // the cast is pruned by default (USER 2026-12-26)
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
    const CuArm cast_on(heurarm::CURSES_BRAINSPOIL_CAST_PRUNE, 0);   // the cast is pruned by default (USER 2026-12-26)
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
    const CuArm cast_on(heurarm::CURSES_BRAINSPOIL_CAST_PRUNE, 0);   // isolate the own-target prune from the cast prune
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
    // The legal-name set is under test: MTG_CURSES_TRANSMUTE_TARGET_PRUNE (USER 2026-12-27, default ON) would keep only
    // Thirst here (no Misfortunes in the library), so it is pinned off for this case.
    const CuArm all_targets(heurarm::CURSES_TRANSMUTE_TARGET_PRUNE, 0);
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

// ===================================== Curse of Misfortunes / Curse of Bloodletting (int-a2) ======================
//   * Curse of Misfortunes {4}{B}: "Enchant player. At the beginning of your upkeep, you may search your library for a
//     Curse card that doesn't have the same name as a Curse attached to enchanted player, put it onto the battlefield
//     attached to that player, then shuffle."
//   * Curse of Bloodletting {3}{R}{R}: "Enchant player. If a source would deal damage to enchanted player, it deals
//     double that damage to that player instead."
namespace
{
// Library: Thirst x2, Bloodletting, Pierced Heart, Death's Hold, Misfortunes (numbers 40..45), then Swamps (Base()).
GameState MisBoard(int n_mis, int who = 1)
{
    GameState s = Base();
    std::vector<Card> lib;
    int num = 40;
    for (const char* n : { "Curse of Thirst", "Curse of Thirst", "Curse of Bloodletting", "Curse of the Pierced Heart",
                           "Curse of Death's Hold", "Curse of Misfortunes" })
    { lib.push_back(CC(n, num++)); }
    for (int k = 0; k < 10; ++k) { lib.push_back(CC("Swamp", 60000 + k)); }
    s.players[0].library.assign(lib.begin(), lib.end());
    for (int k = 0; k < n_mis; ++k) { s.battlefield.push_back(Curse("Curse of Misfortunes", 10 + k, who)); }
    return s;
}
std::vector<std::string> CursesOn(const GameState& s, int who)
{
    std::vector<std::string> v;
    for (const Permanent& p : s.battlefield) { if (p.enchanted_player == who) { v.push_back(p.card.m_name.str()); } }
    std::sort(v.begin(), v.end());
    return v;
}
int Pin1(int code) { return code; }   // ordinal 0 only
int Pin2(int c0, int c1) { return c0 | (c1 << kUpkeepReanimatePinBits); }
} // namespace

TEST_CASE("Misfortunes: params; legal names exclude Curses already on THAT player (the source included)")
{
    CHECK(CD("Curse of Misfortunes").params.upkeep_curse_tutor);
    CHECK(CD("Curse of Misfortunes").params.enchant_player);
    CHECK_FALSE(CD("Curse of Misfortunes").params.is_aura);
    GameState s = MisBoard(1);
    auto names = CurseTutorLegalNames(s, 0, 1);
    CHECK(names.size() == 4);   // Thirst, Bloodletting, Pierced Heart, Death's Hold -- never Misfortunes
    CHECK(std::find(names.begin(), names.end(), "Curse of Misfortunes") == names.end());
    s.battlefield.push_back(Curse("Curse of Thirst", 20, 1));
    names = CurseTutorLegalNames(s, 0, 1);
    CHECK(std::find(names.begin(), names.end(), "Curse of Thirst") == names.end());
    GameState t = MisBoard(1);
    t.battlefield.push_back(Curse("Curse of Thirst", 21, 0));   // on US: does not count against the opponent
    names = CurseTutorLegalNames(t, 0, 1);
    CHECK(std::find(names.begin(), names.end(), "Curse of Thirst") != names.end());
    // The provider's front order (the USER's situational order, 2026-12-26): nothing sets up lethal, no Thirst in hand,
    // so the largest marginal next-upkeep loss leads -- Thirst (2: it counts the attached Misfortunes) over Pierced
    // Heart (1) -- then the tie order Thirst > Bloodletting > ... > Pierced Heart > the rest.
    const auto ord = CurseTutorOrdered(MisBoard(1), 0, 1);
    REQUIRE(ord.size() == 4);
    CHECK(ord[0] == "Curse of Thirst");
    CHECK(ord[1] == "Curse of Bloodletting");
    CHECK(ord[2] == "Curse of the Pierced Heart");
    CHECK(ord[3] == "Curse of Death's Hold");
    CHECK(Prov().CurseTutorFoldProven(s, ord));
    CHECK_FALSE(Prov().CurseTutorFoldProven(s, { "Curse of Thirst", "Some Other Curse" }));
    CHECK_FALSE(Gen().CurseTutorFoldProven(s, ord));
}

TEST_CASE("Misfortunes: a pinned code puts that Curse on the opponent, the lowest-numbered copy, and shuffles once")
{
    const GameState board = MisBoard(1);
    const auto ord = CurseTutorOrdered(board, 0, 1);
    for (int code : { 0, 1, 3 })
    {
        GameState s = board;
        const std::uint64_t sc = s.search_count;
        PerformUpkeepCurseTutor(s, SnapshotUpkeepCurseTutor(s), Pin1(code), 0);
        auto want = std::vector<std::string>{ "Curse of Misfortunes", ord[static_cast<std::size_t>(code)] };
        std::sort(want.begin(), want.end());
        CHECK(CursesOn(s, 1) == want);
        CHECK(s.search_count == sc + 1);
        CHECK(s.players[0].library.size() == board.players[0].library.size() - 1);
    }
    GameState t = board;   // Thirst: number 40 (the lowest of 40 / 41) is the one put
    PerformUpkeepCurseTutor(t, SnapshotUpkeepCurseTutor(t), Pin1(0), 0);
    CHECK(Has(t, 40)); CHECK_FALSE(Has(t, 41));
    GameState d = board;   // decline: no search, no shuffle
    PerformUpkeepCurseTutor(d, SnapshotUpkeepCurseTutor(d), Pin1(kUpkeepReanimateDecline), 0);
    CHECK(CursesOn(d, 1) == std::vector<std::string>{ "Curse of Misfortunes" });
    CHECK(d.search_count == board.search_count);
    GameState u = board;   // unpinned: the provider's front (the beyond-horizon playout)
    PerformUpkeepCurseTutor(u, SnapshotUpkeepCurseTutor(u), -1, 0);
    CHECK(Has(u, 40));     // Thirst (the situational order's front)
    GameState off = board; off.deck_has_player_curses = false;   // deck-gated
    CHECK(SnapshotUpkeepCurseTutor(off).triggers.empty());
}

TEST_CASE("Misfortunes: two triggers -- the second never repeats the first's name; the order fold walks combinations")
{
    GameState s = MisBoard(2);
    PerformUpkeepCurseTutor(s, SnapshotUpkeepCurseTutor(s), Pin2(0, 0), 0);
    CHECK(CursesOn(s, 1) == std::vector<std::string>{ "Curse of Bloodletting", "Curse of Misfortunes",
                                                      "Curse of Misfortunes", "Curse of Thirst" });
    GameState t = MisBoard(2);   // fold: after a decline nothing more is fetched
    PerformUpkeepCurseTutor(t, SnapshotUpkeepCurseTutor(t), Pin2(kUpkeepReanimateDecline, 0), 0);
    CHECK(CursesOn(t, 1).size() == 2);
    GameState u = MisBoard(2);   // fold: ordinal 1 offers only names AFTER ordinal 0's pick (rank 0 = Death's Hold)
    PerformUpkeepCurseTutor(u, SnapshotUpkeepCurseTutor(u), Pin2(2, 0), 0);
    CHECK(CursesOn(u, 1) == std::vector<std::string>{ "Curse of Death's Hold", "Curse of Misfortunes",
                                                      "Curse of Misfortunes", "Curse of the Pierced Heart" });
}

TEST_CASE("Misfortunes fold soundness: fetching {A,B} in either order reaches the same library and battlefield")
{
    const GameState board = MisBoard(0);
    GameState x = board, y = board;
    ResolveCurseTutorPut(x, 0, 1, "Curse of Bloodletting"); ResolveCurseTutorPut(x, 0, 1, "Curse of Thirst");
    ResolveCurseTutorPut(y, 0, 1, "Curse of Thirst");       ResolveCurseTutorPut(y, 0, 1, "Curse of Bloodletting");
    CHECK(CursesOn(x, 1) == CursesOn(y, 1));
    REQUIRE(x.players[0].library.size() == y.players[0].library.size());
    for (std::size_t i = 0; i < x.players[0].library.size(); ++i)
    { CHECK(x.players[0].library[i].m_number == y.players[0].library[i].m_number); }
    CHECK(x.search_count == y.search_count);
}

TEST_CASE("Misfortunes in the rollout: the upkeep pin is consumed at our next upkeep and the Curse is put")
{
    GameState s = MisBoard(1);
    s.scripted_upkeep_gy_reanimate = static_cast<std::int32_t>(Pin1(3));   // Death's Hold
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(s.scripted_upkeep_gy_reanimate == -1);
    CHECK(CursesOn(s, 1) == std::vector<std::string>{ "Curse of Death's Hold", "Curse of Misfortunes" });
}

// USER 2026-12-26: "I don't think declining is worth it for Curse of Misfortunes as long as we have a curse to add."
// CursesProvider::CurseTutorPrunesDecline (MTG_CURSES_PRUNE): with an addable Curse the decline digit is not searched.
TEST_CASE("Misfortunes boundary fan: every name plus failed search; only optional decline is provider-pruned")
{
    const GameState board = MisBoard(1);
    CHECK(Prov().CurseTutorPrunesDecline(board, 0, 1));
    CHECK_FALSE(Prov().CurseTutorPrunesDecline(board, 0, 0));   // onto us: the decline stays
    CHECK_FALSE(Gen().CurseTutorPrunesDecline(board, 0, 1));    // base: decline searched
    const auto pins = TurnSolver::UpkeepPickBoundaryPinsForTest(board);
    REQUIRE(pins.size() == 5);   // 4 names plus failed search, the decline pruned
    CHECK((pins.front() & kUpkeepReanimatePinMask) == 0);
    for (int p : pins) { CHECK((p & kUpkeepReanimatePinMask) != kUpkeepReanimateDecline); }
    GameState covered = board; covered.scripted_upkeep_gy_reanimate = 1;
    CHECK(TurnSolver::UpkeepPickBoundaryPinsForTest(covered) == std::vector<int>{ -1 });
}

TEST_CASE("Misfortunes: no legal Curse still searches fail/shuffle separately from decline")
{
    GameState none = Base();
    none.players[0].library.push_back(CC("Curse of Misfortunes", 40));
    none.battlefield.push_back(Curse("Curse of Misfortunes", 10, 1));
    const auto pins = TurnSolver::UpkeepPickBoundaryPinsForTest(none);
    CHECK(pins == std::vector<int>{ 0, kUpkeepReanimateDecline });
    for (int p : pins)
    {
        GameState g = none;
        PerformUpkeepCurseTutor(g, SnapshotUpkeepCurseTutor(g), p, 0);
        CHECK(CursesOn(g, 1) == CursesOn(none, 1));
        CHECK(g.players[0].library.size() == none.players[0].library.size());
        CHECK(g.search_count == none.search_count + (p == 0 ? 1 : 0));
    }
}

TEST_CASE("Misfortunes: failure never closes later puts and last-name put can precede failure")
{
    GameState before = MisBoard(2), after = before;
    const int names = static_cast<int>(CurseTutorOrdered(before, 0, 1).size());
    PerformUpkeepCurseTutor(before, SnapshotUpkeepCurseTutor(before), Pin2(names, 0), 0);
    CHECK(CursesOn(before, 1).size() == 3);
    CHECK(before.search_count == 2);
    // Last name has an empty folded suffix, whose rank0 is now a failed search, not a dropped trigger.
    PerformUpkeepCurseTutor(after, SnapshotUpkeepCurseTutor(after), Pin2(names - 1, 0), 0);
    CHECK(CursesOn(after, 1).size() == 3);
    CHECK(after.search_count == 2);
    bool found = false;
    for (int p : TurnSolver::UpkeepPickBoundaryPinsForTest(MisBoard(2)))
    { if (p == Pin2(names - 1, 0)) { found = true; } }
    CHECK(found);
}

// 2d review finding 3 (NO-GREEDY): the 4th simultaneous Misfortunes trigger is searched, not collapsed to the playout's
// answer. Two Misfortunes per 2HG head (ordinals 0,1 on head 1; 2,3 on head 2): ordinal 3's code is honoured (names
// after ordinal 2's pick under the order fold, or decline), and the boundary fan gives it a digit.
TEST_CASE("Misfortunes: a 4th simultaneous trigger is searched (int32 pin, 7 ordinals)")
{
    HeadsScope heads(2);
    auto board = [] {
        GameState s = MisBoard(2, 1); s.players[1].life = 30;
        s.battlefield.push_back(Curse("Curse of Misfortunes", 12, 2));
        s.battlefield.push_back(Curse("Curse of Misfortunes", 13, 2));
        return s;
    };
    auto run = [&](int pin) { GameState s = board(); PerformUpkeepCurseTutor(s, SnapshotUpkeepCurseTutor(s), pin, 0); return s; };
    const int sh3 = 3 * kUpkeepReanimatePinBits;
    const auto r0 = CursesOn(run(0), 2), r1 = CursesOn(run(1 << sh3), 2), rd = CursesOn(run(kUpkeepReanimateDecline << sh3), 2);
    CHECK(r0.size() == 4);
    CHECK(r1.size() == 4);
    CHECK(r0 != r1);                     // ordinal 3's rank is read (it was the front whatever the pin)
    CHECK(rd.size() == 3);               // ordinal 3 declines: no fetch
    CHECK(std::find(r1.begin(), r1.end(), "Curse of Death's Hold") != r1.end());
    // All four decline (0xFFFF) is a real pin, not the -1 unpinned sentinel.
    const GameState none = run(0xFFFF);
    CHECK(CursesOn(none, 1).size() == 2);
    CHECK(CursesOn(none, 2).size() == 2);
    CHECK(CursesOn(run(-1), 2).size() == 4);
    // The boundary fan explores ordinal 3: some crossing records each of rank 0, a later rank and the decline there.
    std::set<int> ord3;
    for (int p : TurnSolver::UpkeepPickBoundaryPinsForTest(board()))
    { if (p >= 0) { ord3.insert((p >> sh3) & kUpkeepReanimatePinMask); } }
    CHECK(ord3.count(0) == 1);
    CHECK(ord3.count(1) == 1);
    CHECK(ord3.count(kUpkeepReanimateDecline) == 0);   // the USER's decline prune (2026-12-26): a name is addable
    static_assert(sizeof(GameState::scripted_upkeep_gy_reanimate) == 4);
    static_assert(sizeof(TurnSolver::Plan::upkeep_gy_reanimate_choice) == 4);
}

TEST_CASE("Misfortunes: full unpruned fan keeps names, failure and decline")
{
    const CuArm full(heurarm::UNPRUNED, 1);
    const auto pins = TurnSolver::UpkeepPickBoundaryPinsForTest(MisBoard(1));
    CHECK(pins == std::vector<int>{ 0, 1, 2, 3, 4, kUpkeepReanimateDecline });
}

TEST_CASE("Misfortunes: pin capacity is checked, not truncated or silently pruned")
{
    CHECK(CurseTutorSearchOptionCount(0) == 1);
    CHECK(CurseTutorSearchOptionCount(14) == 15); // ranks0..13 names, rank14 failure, code15 decline
    CHECK_THROWS_AS(CurseTutorSearchOptionCount(15), std::logic_error);
    CHECK_THROWS_AS(CurseTutorSearchOptionCount(16), std::logic_error);
    const int packed = Pin2(14, kUpkeepReanimateDecline);
    CHECK((packed & kUpkeepReanimatePinMask) == 14);
    CHECK(((packed >> kUpkeepReanimatePinBits) & kUpkeepReanimatePinMask) == kUpkeepReanimateDecline);
    const int seventh = 14 << (6 * kUpkeepReanimatePinBits);
    CHECK(seventh >= 0);
    CHECK(((seventh >> (6 * kUpkeepReanimatePinBits)) & kUpkeepReanimatePinMask) == 14);
}

TEST_CASE("Misfortunes: failed search is distinct in the seventh shared upkeep ordinal")
{
    const GameState board = MisBoard(1);
    const int fail = static_cast<int>(CurseTutorOrdered(board, 0, 1).size());
    const int shift = 6 * kUpkeepReanimatePinBits;
    GameState f = board, d = board;
    // The low Emeria digit is already present; Misfortunes reads only its supplied ordinal base.
    PerformUpkeepCurseTutor(f, SnapshotUpkeepCurseTutor(f), 2 | (fail << shift), 6);
    PerformUpkeepCurseTutor(d, SnapshotUpkeepCurseTutor(d), 2 | (kUpkeepReanimateDecline << shift), 6);
    CHECK(CursesOn(f, 1) == CursesOn(board, 1));
    CHECK(CursesOn(d, 1) == CursesOn(board, 1));
    CHECK(f.search_count == board.search_count + 1);
    CHECK(d.search_count == board.search_count);
}

TEST_CASE("Misfortunes: human reply indices distinguish name, search failure, and optional decline")
{
    const GameState board = MisBoard(1);
    const auto names = CurseTutorOrdered(board, 0, 1);
    int reply = -1, calls = 0;
    std::vector<std::string> seen;
    TutorChooser ask = [&](const GameState&, int, const std::string& source,
                           const std::vector<std::string>& choices, int, const std::vector<int>&) -> int
    { ++calls; seen = choices; CHECK(source.find("Curse of Misfortunes") == 0); return reply; };
    struct Scope
    {
        TutorChooser* old;
        explicit Scope(TutorChooser* p) : old(g_play_tutor_chooser) { g_play_tutor_chooser = p; }
        ~Scope() { g_play_tutor_chooser = old; }
    } scope(&ask);
    for (int answer : { -1, 0, static_cast<int>(names.size()) })
    {
        reply = answer;
        GameState g = board;
        PerformUpkeepCurseTutor(g, SnapshotUpkeepCurseTutor(g), -1, 0);
        auto want = names; want.push_back(kCurseTutorFailToFind);
        CHECK(seen == want);
        CHECK(g.search_count == board.search_count + (answer < 0 ? 0 : 1));
        CHECK(CursesOn(g, 1).size() == (answer == 0 ? 2 : 1));
        CHECK(g.players[0].library.size() == board.players[0].library.size() - (answer == 0 ? 1 : 0));
    }
    GameState empty = Base(); empty.battlefield.push_back(Curse("Curse of Misfortunes", 10, 1));
    for (int answer : { -1, 0 })
    {
        reply = answer; GameState g = empty;
        PerformUpkeepCurseTutor(g, SnapshotUpkeepCurseTutor(g), -1, 0);
        CHECK(seen == std::vector<std::string>{ kCurseTutorFailToFind });
        CHECK(g.search_count == empty.search_count + (answer == 0 ? 1 : 0));
    }
    CHECK(calls == 5);
}

TEST_CASE("Misfortunes: sorted-put fold preserves complete outcomes including failed-search ordinals")
{
    struct Folded : CursesProvider
    { bool CurseTutorPrunesDecline(const GameState&, int, int) const override { return false; } } folded;
    struct Unfolded : Folded
    { bool CurseTutorFoldProven(const GameState&, const std::vector<std::string>&) const override { return false; } } unfolded;
    using Key = std::tuple<std::vector<std::string>, std::vector<int>, std::uint64_t>;
    auto outcomes = [](const DecisionProvider& provider)
    {
        GameState board = MisBoard(3); board.m_provider = &provider;
        std::set<Key> out;
        for (int pin : TurnSolver::UpkeepPickBoundaryPinsForTest(board))
        {
            GameState g = board; PerformUpkeepCurseTutor(g, SnapshotUpkeepCurseTutor(g), pin, 0);
            std::vector<int> library;
            for (std::size_t i = 0; i < g.players[0].library.size(); ++i) { library.push_back(g.players[0].library[i].m_number); }
            out.emplace(CursesOn(g, 1), library, g.search_count);
        }
        return out;
    };
    CHECK(outcomes(folded) == outcomes(unfolded));
}

TEST_CASE("Misfortunes 2HG: it fetches onto the head it enchants, testing that head's names only")
{
    HeadsScope heads(2);
    GameState s = MisBoard(0); s.players[1].life = 30;
    s.battlefield.push_back(Curse("Curse of Misfortunes", 10, 2));
    s.battlefield.push_back(Curse("Curse of Bloodletting", 11, 1));   // on head 1: still legal for head 2
    const auto ord2 = CurseTutorOrdered(s, 0, 2);
    const auto it = std::find(ord2.begin(), ord2.end(), "Curse of Bloodletting");
    REQUIRE(it != ord2.end());
    PerformUpkeepCurseTutor(s, SnapshotUpkeepCurseTutor(s), Pin1(static_cast<int>(it - ord2.begin())), 0);
    CHECK(CursesOn(s, 2) == std::vector<std::string>{ "Curse of Bloodletting", "Curse of Misfortunes" });
}

TEST_CASE("Bloodletting doubles Bolt at the shared choke; two copies quadruple; our own face is not doubled")
{
    CHECK(CD("Curse of Bloodletting").params.enchanted_player_damage_multiplier == 2);
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Bloodletting", 70, 1));
    CHECK(dmgscale::Multiplier(s, 1) == 2);
    CHECK(dmgscale::Multiplier(s, 0) == 1);
    REQUIRE(DealPermanentAbilityDamage(s, 0, CD("Lightning Bolt"), 3, 0, false));
    CHECK(s.players[1].life == 14);
    s.battlefield.push_back(Curse("Curse of Bloodletting", 71, 1));
    FixedBurnPin pin; pin.first = 0;
    REQUIRE(ResolveFixedBurnPin(s, 0, CD("Lightning Bolt"), pin, 3));
    CHECK(s.players[1].life == 2);
    CHECK(dmgscale::LethalThreshold(s, 1) == 1);
    REQUIRE(DealPermanentAbilityDamage(s, 0, CD("Lightning Bolt"), 3, kAbilitySelfTarget, false));
    CHECK(s.players[0].life == 17);
    GameState u = Base(); u.deck_has_player_curses = false;   // the deck gate: identity without a walk
    u.battlefield.push_back(Curse("Curse of Bloodletting", 70, 1));
    CHECK(dmgscale::Multiplier(u, 1) == 1);
    CHECK(dmgscale::LethalThreshold(u, 1) == 20);
}

TEST_CASE("Bloodletting doubles each Curse upkeep hit (Thirst counts Bloodletting too); the projection sees it")
{
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    s.battlefield.push_back(Curse("Curse of Bloodletting", 102, 1));
    CHECK(CurseDamageMultiplier(s, 1) == 2);
    PerformCurseUpkeepTriggers(s, /*opponent_upkeep=*/true);
    CHECK(s.players[1].life == 20 - 2 * 2);   // Thirst: 2 Curses, doubled
    int v = 0;
    REQUIRE(Prov().ArchetypeCardValue(s, CD("Curse of the Pierced Heart"), 100, v));
    CHECK(v == 2 * (1 + 1) * 100);           // Thirst +1 and the Pierced Heart's 1, both doubled
}

TEST_CASE("Bloodletting 2HG: only the enchanted head doubles; Bolt offers the better head; each-opponent sums per head")
{
    HeadsScope heads(2);
    GameState s = Base(); s.players[1].life = 30;
    s.battlefield.push_back(Curse("Curse of Bloodletting", 70, 2));
    CHECK(dmgscale::Multiplier(s, 1) == 1);
    CHECK(dmgscale::Multiplier(s, 2) == 2);
    CHECK(dmgscale::BestHead(s, 1) == 2);
    CHECK(dmgscale::EachHeadTotal(s, 1, 3) == 9);
    CHECK(dmgscale::LethalThreshold(s, 1) == 15);
    REQUIRE(DealPermanentAbilityDamage(s, 0, CD("Lightning Bolt"), 3, kXBurnHead2, false));
    CHECK(s.players[1].life == 24);
    // Autonomous ENUMERATION candidates (CursesProvider folds the heads): head 2's face pin, not head 1's; never our face.
    const auto c = FixedBurnCandidates(s, 0, CD("Lightning Bolt"), true);
    auto has = [&](int first) { for (const auto& p : c) { if (p.first == first && p.second == -2) { return true; } } return false; };
    CHECK(has(kXBurnHead2));
    CHECK_FALSE(has(0));
    CHECK_FALSE(has(-1));
    // The base provider keeps both heads (no fold without a proof).
    GameState g = s; g.m_provider = &Gen();
    const auto gc = FixedBurnCandidates(g, 0, CD("Lightning Bolt"), true);
    int faces = 0; for (const auto& p : gc) { if ((p.first == 0 || p.first == kXBurnHead2) && p.second == -2) { ++faces; } }
    CHECK(faces == 2);
    // Equal multipliers (none): head 1 kept, head 2 folded (identity).
    GameState e = Base(); e.players[1].life = 30;
    const auto ec = FixedBurnCandidates(e, 0, CD("Lightning Bolt"), true);
    int h2 = 0, h1 = 0; for (const auto& p : ec) { if (p.first == kXBurnHead2) { ++h2; } if (p.first == 0) { ++h1; } }
    CHECK(h1 == 1); CHECK(h2 == 0);
    // The CAST-TIME (legality) list is never folded: both heads stay legal.
    const auto lc = FixedBurnCandidates(s, 0, CD("Lightning Bolt"));
    int lf = 0; for (const auto& p : lc) { if ((p.first == 0 || p.first == kXBurnHead2) && p.second == -2) { ++lf; } }
    CHECK(lf == 2);
    CHECK(BurnChoiceForPin(s, 0, kXBurnHead2).index == 2);
    CHECK(BurnPinForChoice(s, 0, ChosenTarget{ 0, 2, 0 }) == kXBurnHead2);
}

// 2d review finding 1: on a tied 2HG board the plan "Bloodletting onto head 2, then Bolt head 2" must be enumerable, and
// the head-2 Bolt it pins must pass the cast-time check once the Curse has moved BestHead to head 2.
TEST_CASE("Bloodletting 2HG: a same-plan Bloodletting onto head 2 keeps the head-2 Bolt findable and castable")
{
    HeadsScope heads(2);
    GameState s = Base(); s.players[1].life = 30;
    for (int k = 0; k < 5; ++k) { CP(s, "Mountain", 100 + k); }
    s.players[0].hand.push_back(CC("Curse of Bloodletting", 200));
    s.players[0].hand.push_back(CC("Lightning Bolt", 201));
    REQUIRE(dmgscale::BestHead(s, 1) == 1);   // tie (no Curse yet)
    auto bolt_heads = [](const GameState& g) {
        std::set<int> h;
        for (const Action& a : TurnSolver::CollectActionsForTest(g, true))
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Lightning Bolt") { continue; }
            FixedBurnPin pin;
            if (DecodeFixedBurnPin(a.tutor_target.str(), pin) && pin.second == -2) { h.insert(pin.first); }
        }
        return h;
    };
    // A multiplier Curse in hand: the fold is off, both heads are enumerated.
    const auto both = bolt_heads(s);
    CHECK(both.count(0) == 1);
    CHECK(both.count(kXBurnHead2) == 1);
    CHECK_FALSE(Prov().FoldsBurnHeadsByDamageMultiplier(s));
    // The Curse resolves onto head 2; the head-2 Bolt pinned at enumeration is legal at cast time (and so is head 1's).
    GameState after = s;
    after.players[0].hand.erase(after.players[0].hand.begin());
    after.battlefield.push_back(Curse("Curse of Bloodletting", 200, 2));
    REQUIRE(dmgscale::BestHead(after, 1) == 2);
    FixedBurnPin sel;
    CHECK(PrepareFixedBurnPin(after, 0, CD("Lightning Bolt"), WithFixedBurnPin("", FixedBurnPin{kXBurnHead2, -2, -1}), sel));
    CHECK(sel.first == kXBurnHead2);
    CHECK(PrepareFixedBurnPin(after, 0, CD("Lightning Bolt"), WithFixedBurnPin("", FixedBurnPin{0, -2, -1}), sel));
    CHECK(sel.first == 0);
    // Nothing left that can move a multiplier: the enumeration folds to the better head (head 2).
    CHECK(Prov().FoldsBurnHeadsByDamageMultiplier(after));
    const auto folded = bolt_heads(after);
    CHECK(folded.count(kXBurnHead2) == 1);
    CHECK(folded.count(0) == 0);
    // A tutor in hand with a Bloodletting still in the library keeps the fold off (fetch, cast, then Bolt).
    GameState tut = Base(); tut.players[1].life = 30;
    tut.players[0].hand.push_back(CC("Diabolic Tutor", 210));
    tut.players[0].library.push_back(CC("Curse of Bloodletting", 211));
    CHECK_FALSE(Prov().FoldsBurnHeadsByDamageMultiplier(tut));
    GameState tr = Base(); tr.players[1].life = 30;
    tr.players[0].hand.push_back(CC("Brainspoil", 212));
    tr.players[0].library.push_back(CC("Curse of Bloodletting", 213));
    CHECK_FALSE(Prov().FoldsBurnHeadsByDamageMultiplier(tr));
    GameState tr0 = Base(); tr0.players[1].life = 30;   // nothing to fetch: the fold is back
    tr0.players[0].hand.push_back(CC("Brainspoil", 212));
    CHECK(Prov().FoldsBurnHeadsByDamageMultiplier(tr0));
}

TEST_CASE("Bloodletting: Curses search Bolt's target; the cast-order tier puts the Curse before Bolt")
{
    CHECK(Prov().SearchesFixedBurnTargets());
    CHECK(Prov().PrunesOwnFixedBurnTargets());
    CHECK_FALSE(Prov().PrunesPassiveBurnTargets());
    GameState s = Base();
    CHECK(Prov().CastOrderRank(s, CD("Curse of Bloodletting")) < Prov().CastOrderRank(s, CD("Lightning Bolt")));
    CHECK(Prov().CastOrderRank(s, CD("Curse of Misfortunes")) == 14);
    // SelectionLethalThreshold's soundness premise: Bloodletting precedes every spell of the list that damages a PLAYER.
    // Lightning Bolt is the only one; Wildfire (rank 2 since the USER's 2026-12-26 ruling, ahead of the Curses) damages
    // creatures only, so it adds no term to the player-damage projection.
    CHECK(Prov().CastOrderRank(s, CD("Curse of Bloodletting")) < Prov().CastOrderRank(s, CD("Lightning Bolt")));
    CHECK(CD("Wildfire").params.damage_all_creatures == 4);
    CHECK_FALSE(CD("Wildfire").params.damage_each_opponent);
}

// USER 2026-12-26: "I agree that we should make sure to count bolt as 6 if we can land a Bloodletting." The this-turn
// lethal projection credits a Bloodletting the SAME plan casts at an opposing head (TurnSolver SelectionLethalThreshold).
TEST_CASE("Bloodletting in the plan: the lethal projection counts a same-plan Bolt as 6")
{
    GameState s = Base();
    s.players[1].life = 6;
    for (int k = 0; k < 6; ++k) { CP(s, "Mountain", 100 + k); }
    s.players[0].hand.push_back(CC("Curse of Bloodletting", 200));
    s.players[0].hand.push_back(CC("Lightning Bolt", 201));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    int bl = -1, bl_self = -1, bolt = -1;
    for (int i = 0; i < static_cast<int>(acts.size()); ++i)
    {
        const Action& a = acts[static_cast<std::size_t>(i)];
        if (a.kind != Action::Kind::CastFromHand) { continue; }
        if (a.card_name.str() == "Curse of Bloodletting") { (a.player_target == 1 ? bl : bl_self) = i; }
        if (a.card_name.str() == "Lightning Bolt" && bolt < 0) { bolt = i; }
    }
    REQUIRE(bl >= 0);
    REQUIRE(bolt >= 0);
    CHECK(dmgscale::LethalThreshold(s, 1) == 6);                                    // the board alone: no doubling
    CHECK(TurnSolver::SelectionLethalThresholdForTest(s, acts, { bolt }) == 6);
    CHECK(TurnSolver::SelectionLethalThresholdForTest(s, acts, { bl, bolt }) == 3);   // Bolt's 3 now kills
    // A Bloodletting already on the opponent and a second one cast: x4.
    GameState t = s; t.players[1].life = 12;
    t.battlefield.push_back(Curse("Curse of Bloodletting", 70, 1));
    CHECK(dmgscale::LethalThreshold(t, 1) == 6);
    CHECK(TurnSolver::SelectionLethalThresholdForTest(t, acts, { bl, bolt }) == 3);
    // Deck gate: no player Curses -> the board threshold unchanged.
    GameState u = s; u.deck_has_player_curses = false;
    CHECK(TurnSolver::SelectionLethalThresholdForTest(u, acts, { bl, bolt }) == 6);
    // The plan-level projection: "Bloodletting, then Bolt" at 6 life is ranked a win this turn.
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        bool has_bl = false, has_bolt = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Curse of Bloodletting" && a.player_target == 1) { has_bl = true; }
            if (a.card_name.str() == "Lightning Bolt") { has_bolt = true; }
        }
        if (has_bl && has_bolt && p.wins_this_turn) { found = true; }
    }
    CHECK(found);
}

// ================================ Cruel Reality / Curse of Fool's Wisdom (the 2026-12-26 list) ================================

TEST_CASE("Cruel Reality / Fool's Wisdom: params parsed; plain-Enchantment player Curses; Fool's Wisdom has madness {3}{B}")
{
    for (const char* n : {"Cruel Reality", "Curse of Fool's Wisdom"})
    {
        const CardDefinition& d = CD(n);
        CHECK_MESSAGE(d.params.enchant_player, n);
        CHECK_MESSAGE(!d.params.is_aura, n);
        CHECK_MESSAGE(CardHasSubtype(d.card, "Curse"), n);
        CHECK_MESSAGE(d.card.HasType(CardType::Enchantment), n);
    }
    CHECK(CD("Cruel Reality").params.enchanted_upkeep_sac_creature_or_lose_life == 5);
    CHECK(CD("Cruel Reality").card.m_mana_cost.ManaValue() == 7);
    CHECK_FALSE(CD("Cruel Reality").params.madness_cost.has_value());
    CHECK(CD("Curse of Fool's Wisdom").params.enchanted_draw_life_drain == 2);
    CHECK(CD("Curse of Fool's Wisdom").card.m_mana_cost.ManaValue() == 6);
    REQUIRE(CD("Curse of Fool's Wisdom").params.madness_cost.has_value());
    CHECK(CD("Curse of Fool's Wisdom").params.madness_cost->ManaValue() == 4);
}

TEST_CASE("Cruel Reality at the opponent's upkeep: its OLDEST creature is sacrificed; with none it LOSES 5 (never doubled)")
{
    GameState s = Base();
    s.battlefield.push_back(Spawn(9001, 2, 2));
    s.battlefield.push_back(Spawn(9002, 1, 1));
    s.battlefield.push_back(Curse("Cruel Reality", 101, 1));
    s.battlefield.push_back(Curse("Curse of Bloodletting", 102, 1));
    PerformCurseUpkeepTriggers(s, /*opponent_upkeep=*/false);   // our upkeep: nothing happens to the opponent
    CHECK(Has(s, 9001));
    CHECK(Has(s, 9002));
    PerformCurseUpkeepTriggers(s, true);
    CHECK_FALSE(Has(s, 9001));                                   // the oldest goes first
    CHECK(Has(s, 9002));
    CHECK(s.players[1].life == 20);
    PerformCurseUpkeepTriggers(s, true);
    CHECK_FALSE(Has(s, 9002));
    CHECK(s.players[1].life == 20);
    s.opponent_lost_life_this_turn = false;
    PerformCurseUpkeepTriggers(s, true);
    CHECK(s.players[1].life == 15);                              // LIFE LOSS: Bloodletting doubles damage only
    CHECK(s.opponent_lost_life_this_turn);
    // It counts for Curse of Thirst.
    s.battlefield.push_back(Curse("Curse of Thirst", 103, 1));
    CHECK(CursesAttachedTo(s, 1) == 3);
    PerformCurseUpkeepTriggers(s, true);
    CHECK(s.players[1].life == 15 - 5 - 3 * 2);                  // Cruel Reality 5 + Thirst 3 doubled
}

TEST_CASE("Cruel Reality on US (human / unpruned only): we sacrifice a Birds, else lose 5; 2HG head 2 always loses 5")
{
    GameState s = Base();
    CP(s, "Birds of Paradise", 20);
    s.battlefield.push_back(Curse("Cruel Reality", 101, 0));
    PerformCurseUpkeepTriggers(s, true);
    CHECK(Has(s, 20));
    PerformCurseUpkeepTriggers(s, false);
    CHECK_FALSE(Has(s, 20));
    CHECK(CountIn(s.players[0].graveyard, "Birds of Paradise") == 1);
    CHECK(s.players[0].life == 20);
    PerformCurseUpkeepTriggers(s, false);
    CHECK(s.players[0].life == 15);
    HeadsScope heads(2);
    GameState h = Base();
    h.players[1].life = 30;
    h.battlefield.push_back(Spawn(9001, 2, 2));                  // head 1's spawn: not head 2's to sacrifice
    h.battlefield.push_back(Curse("Cruel Reality", 101, 2));
    PerformCurseUpkeepTriggers(h, true);
    CHECK(Has(h, 9001));
    CHECK(h.players[1].life == 25);
}

TEST_CASE("Cruel Reality kill at the opponent's upkeep: the rollout credits OUR turn N")
{
    GameState s = Base();
    s.players[1].life = 5;
    s.battlefield.push_back(Curse("Cruel Reality", 101, 1));
    const int turn = s.turn_number;
    TurnSolver::SimulateEndAndStartNextTurnForTest(s);
    CHECK(OpponentHasLost(s));
    CHECK(s.turn_number == turn);
    CHECK(s.opponent_lost_in_own_turn);
}

namespace
{
// A real-opponent game of the Curses list (GoldFishRunner::SetupGame deals the opponent a library and hand), board
// cleared, no spawns: only the opponent's draw step can move a life total.
GameState FwGame()
{
    CD("Curse of Thirst");
    GameState s = GoldFishRunner::SetupGame(DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Curses/Curses.cod")),
                                            11, 0);
    REQUIRE(s.opponent_library_dealt);
    REQUIRE(s.deck_has_player_curses);
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 3;
    s.players[0].life = 20;
    // The opponent holds nothing and draws only nonlands: no land drop (a fetch / shock would pay life).
    s.players[1].hand.clear();
    s.opponent2_hand.clear();
    while (!s.players[1].library.empty()) { s.players[1].library.erase(s.players[1].library.begin()); }
    for (int k = 0; k < 5; ++k) { s.players[1].library.push_back(CC("Lightning Bolt", opponentdeck::kNumberBase + 50 + k)); }
    while (!s.opponent2_library.empty()) { s.opponent2_library.erase(s.opponent2_library.begin()); }
    for (int k = 0; k < 5; ++k) { s.opponent2_library.push_back(CC("Lightning Bolt", opponentdeck::kNumberBase2 + 50 + k)); }
    return s;
}
}   // namespace

TEST_CASE("Curse of Fool's Wisdom: each card the opponent draws drains 2 -- both worlds' opponent turn")
{
    GameState s = FwGame();
    s.players[1].life = 20;
    s.battlefield.push_back(Curse("Curse of Fool's Wisdom", 101, 1));
    const std::size_t lib = s.players[1].library.size();
    {
        GameState r = s;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(r));
        CHECK(lib - r.players[1].library.size() == 1);
        CHECK(r.players[1].life == 18);
        CHECK(r.players[0].life == 22);
    }
    {
        GameState e = s;
        AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
        GameEngine engine(ai);
        REQUIRE(engine.AdvanceToFirstMainForTest(e));
        CHECK(lib - e.players[1].library.size() == 1);
        CHECK(e.players[1].life == 18);
        CHECK(e.players[0].life == 22);
    }
    {   // A kill in the opponent's draw step is OUR turn N's (rollout), as Thirst's at its upkeep.
        GameState k = s;
        k.players[1].life = 2;
        const int turn = k.turn_number;
        TurnSolver::SimulateEndAndStartNextTurnForTest(k);
        CHECK(OpponentHasLost(k));
        CHECK(k.turn_number == turn);
        CHECK(k.opponent_lost_in_own_turn);
    }
    {   // On US it is not modelled (net 0 per draw; disclosed): our draw moves nothing.
        GameState u = s;
        u.battlefield.clear();
        u.battlefield.push_back(Curse("Curse of Fool's Wisdom", 101, 0));
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(u));
        CHECK(u.players[0].life == 20);
        CHECK(u.players[1].life == 20);
    }
}

TEST_CASE("Curse of Fool's Wisdom 2HG: each Curse counts its own head's draws, off the shared team life")
{
    HeadsScope heads(2);
    GameState s = FwGame();
    REQUIRE(opponentdeck::HasSecondHead(s));
    s.players[1].life = 30;
    s.battlefield.push_back(Curse("Curse of Fool's Wisdom", 101, 2));
    GameState one = s;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(one));
    CHECK(one.players[1].life == 28);
    CHECK(one.players[0].life == 22);
    GameState two = s;
    two.battlefield.push_back(Curse("Curse of Fool's Wisdom", 102, 1));
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(two));
    CHECK(two.players[1].life == 26);
    CHECK(two.players[0].life == 24);
}

TEST_CASE("Curse of Fool's Wisdom madness: discarded (the cleanup), it is cast for {3}{B} and enchants the opponent")
{
    GameState s = Base();
    s.deck_has_madness = true;
    for (int k = 0; k < 4; ++k) { CP(s, "Swamp", 50 + k); }
    s.players[0].hand.push_back(CC("Curse of Fool's Wisdom", 10));
    std::vector<MadnessPending> mq;
    DiscardCardFromHand(s, 0, 0, &mq, "cleanup");
    REQUIRE(mq.size() == 1);
    const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{});
    CHECK(ResolvePendingMadness(s, mq, MadnessWindow::Cleanup, MadnessPin{}, "cleanup") == 1);
    const int i = Idx(s, 10);
    REQUIRE(i >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(i)].enchanted_player == 1);
    int tapped = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && p.tapped) { ++tapped; } }
    CHECK(tapped == 4);
    CHECK(CursesAttachedTo(s, 1) == 1);
}

TEST_CASE("CursesProvider and the new Curses: self prune, greedy value, Misfortunes order and fold, W5 gate")
{
    GameState s = Base();
    for (const char* n : {"Cruel Reality", "Curse of Fool's Wisdom"})
    {
        CHECK_FALSE(Prov().OffersCurseTarget(s, CD(n), 0));
        CHECK(Prov().OffersCurseTarget(s, CD(n), 1));
    }
    int v = 0;
    REQUIRE(Prov().ArchetypeCardValue(s, CD("Cruel Reality"), 100, v));
    CHECK(v == 500);                                   // no opposing creature: 5 life a turn
    REQUIRE(Prov().ArchetypeCardValue(s, CD("Curse of Fool's Wisdom"), 100, v));
    CHECK(v == 200);                                   // one draw a turn: 2
    s.battlefield.push_back(Spawn(9001, 2, 2));
    REQUIRE(Prov().ArchetypeCardValue(s, CD("Cruel Reality"), 100, v));
    CHECK(v == 50);                                    // a creature sacrificed instead
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));
    REQUIRE(Prov().ArchetypeCardValue(s, CD("Curse of Fool's Wisdom"), 100, v));
    CHECK(v == 100 + 200);                             // Thirst +1, plus the drain
    // The situational order (USER 2026-12-26), Thirst attached, one opposing creature: Fool's Wisdom (Thirst +1, drain 2)
    // and Bloodletting (Thirst 2 doubled) both add 3, Cruel Reality only Thirst's +1 (the creature soaks it); the tie
    // goes to Bloodletting, then the tie order Cruel Reality > Fool's Wisdom.
    const std::vector<std::string> legal = { "Curse of Fool's Wisdom", "Cruel Reality", "Curse of Bloodletting" };
    CHECK(Prov().CurseTutorOrder(s, 0, 1, legal)
          == std::vector<std::string>{ "Curse of Bloodletting", "Cruel Reality", "Curse of Fool's Wisdom" });
    CHECK(Prov().CurseTutorFoldProven(s, legal));
    GameState g = Base();
    CHECK_FALSE(CursesWorkingOnOpponent(g, 0));
    for (const char* n : {"Cruel Reality", "Curse of Fool's Wisdom"})
    {
        GameState h = g;
        h.battlefield.push_back(Curse(n, 120, 1));
        CHECK_MESSAGE(CursesWorkingOnOpponent(h, 0), n);   // AGENT DEFAULT (surfaced): they open the land-wipe gate
        GameState u = g;
        u.battlefield.push_back(Curse(n, 120, 0));
        CHECK_FALSE(CursesWorkingOnOpponent(u, 0));
    }
}


// ====================================== USER rulings 2026-12-26 (order 2) ======================================
// "1. Let's treat it the same as Jokulhaups I suppose." (Wildfire) / "2. We should brainspoil transmute earlier.
// Honestly casting brainspoil should probably be pruned in goldfishing."

TEST_CASE("Curses order 2: Wildfire ranks right after Jokulhaups, ahead of Utopia Sprawl; Kodama's Reach after both wipes")
{
    const GameState s = Base();
    const int jok = Prov().CastOrderRank(s, CD("Jokulhaups"));
    const int wf  = Prov().CastOrderRank(s, CD("Wildfire"));
    CHECK(wf == jok + 1);
    CHECK(wf < Prov().CastOrderRank(s, CD("Utopia Sprawl")));
    CHECK(Prov().CastOrderRank(s, CD("Kodama's Reach")) > wf);
    CHECK(Prov().CastOrderRank(s, CD("Birds of Paradise")) > wf);
    CHECK(std::string(Prov().CastOrderTierName(wf)).find("WILDFIRE") == 0);
    // Wildfire is a land-position watcher exactly like Jokulhaups.
    Action w; w.kind = Action::Kind::CastFromHand; w.card_name = CD("Wildfire").card.m_name; w.def = &CD("Wildfire");
    Action j = w; j.card_name = CD("Jokulhaups").card.m_name; j.def = &CD("Jokulhaups");
    CHECK(TurnSolver::PutsLandfallWatcher(w));
    CHECK(TurnSolver::PutsLandfallWatcher(j));
}

TEST_CASE("Curses order 2: the land drop's position right after Wildfire is offered, as after Jokulhaups")
{
    GameState s = Base();
    s.players[0].lands_played_this_turn = 0;   // the drop is open
    s.deck_has_land_wipe = true;               // the deck stamp that opens the land-position axis
    for (int k = 0; k < 3; ++k) { CP(s, "Mountain", 1 + k); }
    for (int k = 0; k < 3; ++k) { CP(s, "Swamp", 4 + k); }
    CP(s, "Mountain", 7001, 1); CP(s, "Mountain", 7002, 1);      // the opponent: 2 lands (a full wipe)
    s.battlefield.push_back(Curse("Curse of Thirst", 101, 1));  // a Curse working (the W5 gate)
    s.players[1].life = 3;                                      // ...whose clock kills within 4 upkeeps
    s.players[0].hand.push_back(CC("Wildfire", 50));
    s.players[0].hand.push_back(CC("Mountain", 51));
    REQUIRE(Prov().OffersCastNow(s, 0, CD("Wildfire")));
    bool land_first = false, land_after = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool wf = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Wildfire") { wf = true; } }
        if (!wf || p.land_to_play != "Mountain") { continue; }
        if (p.land_slot == 0) { land_first = true; }
        if (p.land_slot == 1) { land_after = true; }   // right after the first (only) watcher: Wildfire
    }
    CHECK(land_first);
    CHECK(land_after);
}

namespace
{
// 8 Swamps; hand Brainspoil + Curse of Thirst; library holds MV-5 Curses for the transmute.
GameState TransmuteBoard()
{
    GameState s = Base();
    CL(s.players[0].library, {});
    int n = 200;
    for (const char* c : {"Curse of Bloodletting", "Curse of Misfortunes", "Lightning Bolt"})
    { s.players[0].library.push_back(CC(c, n++)); }
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(CC("Swamp", 60000 + k)); }
    for (int k = 0; k < 8; ++k) { CP(s, "Swamp", 1 + k); }
    s.players[0].hand.push_back(CC("Brainspoil", 50));
    s.players[0].hand.push_back(CC("Curse of Thirst", 51));
    return s;
}
bool PlanHas(const TurnSolver::Plan& p, Action::Kind k, const char* name)
{
    for (const Action& a : p.actions) { if (a.kind == k && a.card_name.str() == name) { return true; } }
    return false;
}
// The realised order of ApplyPlan on the first plan holding BOTH the transmute (finding `target`) and a Thirst cast.
std::vector<std::string> RealisedTransmuteOrder(const GameState& s, const char* target)
{
    std::vector<std::string> rec;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool tm = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::Channel && a.card_name.str() == "Brainspoil" && a.tutor_target.str() == target) { tm = true; } }
        if (!tm || !PlanHas(p, Action::Kind::CastFromHand, "Curse of Thirst")) { continue; }
        GameState a = s;
        std::vector<std::string>* saved = g_line_order_capture;
        g_line_order_capture = &rec;
        TurnSolver::ApplyPlan(a, p, true);
        g_line_order_capture = saved;
        CHECK(CountIn(a.players[0].graveyard, "Brainspoil") == 1);   // transmuted exactly once
        CHECK(CountIn(a.players[0].hand, target) >= 1);               // the found card is in hand
        bool thirst_on_opp = false;
        for (const Permanent& q : a.battlefield)
        { if (q.card.m_name.str() == "Curse of Thirst" && q.enchanted_player == 1) { thirst_on_opp = true; } }
        CHECK(thirst_on_opp);
        break;
    }
    return rec;
}
int PosOf(const std::vector<std::string>& v, const std::string& x)
{
    for (std::size_t i = 0; i < v.size(); ++i) { if (v[i] == x) { return static_cast<int>(i); } }
    return -1;
}
} // namespace

TEST_CASE("Curses order 2: Brainspoil's transmute is applied BEFORE the plan's Curse casts (and after them with =0)")
{
    const GameState s = TransmuteBoard();
    // The rank: the transmute action keys ahead of every Curse cast, behind Utopia Sprawl.
    Action tm; tm.kind = Action::Kind::Channel; tm.card_name = CD("Brainspoil").card.m_name; tm.def = &CD("Brainspoil");
    Action th; th.kind = Action::Kind::CastFromHand; th.card_name = CD("Curse of Thirst").card.m_name; th.def = &CD("Curse of Thirst");
    Action sp = th; sp.card_name = CD("Utopia Sprawl").card.m_name; sp.def = &CD("Utopia Sprawl");
    CHECK(CastOrderKeyOf(s, tm) < CastOrderKeyOf(s, th));
    CHECK(CastOrderKeyOf(s, sp) < CastOrderKeyOf(s, tm));
    CHECK(Prov().TransmuteInCastSequence(s));
    CHECK(TransmuteRidesCastSequence(s, tm));
    CHECK_FALSE(TransmuteRidesCastSequence(s, th));
    {
        // The ORDER is under test, not the target: MTG_CURSES_TRANSMUTE_TARGET_PRUNE (USER 2026-12-27, default ON) would
        // leave Misfortunes as the only target here, so it is pinned off to keep the Bloodletting variant.
        const CuArm all_targets(heurarm::CURSES_TRANSMUTE_TARGET_PRUNE, 0);
        const std::vector<std::string> rec = RealisedTransmuteOrder(s, "Curse of Bloodletting");
        const int t = PosOf(rec, "activate Brainspoil"), c = PosOf(rec, "cast Curse of Thirst");
        REQUIRE(t >= 0); REQUIRE(c >= 0);
        CHECK(t < c);
        CHECK(std::count(rec.begin(), rec.end(), std::string("activate Brainspoil")) == 1);
    }
    {   // MTG_CURSES_TRANSMUTE_IN_ORDER=0: the trailing pass, after every cast (the old order).
        const CuArm off(heurarm::CURSES_TRANSMUTE_IN_ORDER, 0);
        heurarm::t_arm[static_cast<std::size_t>(heurarm::CURSES_TRANSMUTE_TARGET_PRUNE)] = 0;   // as above
        CHECK_FALSE(TransmuteRidesCastSequence(s, tm));
        const std::vector<std::string> rec = RealisedTransmuteOrder(s, "Curse of Bloodletting");
        const int t = PosOf(rec, "activate Brainspoil"), c = PosOf(rec, "cast Curse of Thirst");
        REQUIRE(t >= 0); REQUIRE(c >= 0);
        CHECK(c < t);
    }
    // Other decks: the base provider never sequences a transmute.
    CHECK_FALSE(Gen().TransmuteInCastSequence(s));
}

TEST_CASE("Curses order 2: casting Brainspoil is pruned (USER); =0 offers it; the transmute stays offered either way")
{
    GameState s = TransmuteBoard();
    s.battlefield.push_back(Spawn(9001, 6, 6));   // a legal opposing target
    auto offers = [&](Action::Kind k)
    {
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        { if (a.kind == k && a.card_name.str() == "Brainspoil") { return true; } }
        return false;
    };
    CHECK(CursesBrainspoilCastPruneOn());
    CHECK_FALSE(Prov().OffersCastNow(s, 0, CD("Brainspoil")));
    CHECK_FALSE(offers(Action::Kind::CastFromHand));
    CHECK(offers(Action::Kind::Channel));                       // the transmute
    CHECK(Prov().OffersCastNow(s, 0, CD("Lightning Bolt")));   // nothing else is touched
    {
        const CuArm off(heurarm::CURSES_BRAINSPOIL_CAST_PRUNE, 0);
        CHECK(Prov().OffersCastNow(s, 0, CD("Brainspoil")));
        CHECK(offers(Action::Kind::CastFromHand));
        CHECK(offers(Action::Kind::Channel));
    }
}

// 2026-12-28 claude-play sweep (seed 8450003): a 0-power Birds swung for nothing and its mana was gone for main 2.
TEST_CASE("Curses: a 0-power attacker stays home (MTG_CURSES_HOLD_ZERO_POWER); a creature with power still attacks")
{
    GameState s = Base();
    CP(s, "Birds of Paradise", 20);
    s.battlefield.push_back(Spawn(21, 2, 2, 0));   // a 2/2 we control (power > 0)
    const Permanent& birds = s.battlefield[static_cast<std::size_t>(Idx(s, 20))];
    const Permanent& body = s.battlefield[static_cast<std::size_t>(Idx(s, 21))];
    CHECK_FALSE(Prov().AttackWith(s, birds));
    CHECK(Prov().AttackWith(s, body));
    CHECK(Gen().AttackWith(s, birds));             // the generic default is unchanged
    {
        const CuArm off(heurarm::CURSES_HOLD_ZERO_POWER, 0);
        CHECK(Prov().AttackWith(s, birds));
        CHECK(Prov().AttackWith(s, body));
    }
}

TEST_CASE("Curses buckets: every main-list card has a distinct explicit keep rank")
{
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Curses/Curses.cod"));
    std::map<std::string, int> names;
    std::set<int> ranks;
    for (const Card& e : deck.mainboard)
    {
        const int rank = Prov().DiscardKeepRank(CD(e.m_name.str().c_str()));
        CHECK(rank > 0);
        CHECK(rank <= 22);
        names.emplace(e.m_name.str(), rank);
    }
    for (const auto& e : names) { CHECK(ranks.insert(e.second).second); }
    CHECK(names.size() == 22);
}

TEST_CASE("Curses buckets: preserve engine and early mana, shed surplus engines before clock and wipe")
{
    GameState s = Base();
    s.players[0].hand = {NameOnly("Curse of Misfortunes", 1), NameOnly("Curse of Misfortunes", 2), NameOnly("Forest", 3),
        NameOnly("Overgrown Tomb", 4), NameOnly("Stomping Ground", 5), NameOnly("Birds of Paradise", 6),
        NameOnly("Curse of Thirst", 7), NameOnly("Jokulhaups", 8)};
    CHECK(Prov().HasCleanupDiscardPolicy(s));
    CHECK(Prov().ShipsBucketBottoming(s));
    auto picks = Prov().CleanupDiscardCandidates(s, nullptr);
    REQUIRE(picks.size() == 1);
    CHECK(s.players[0].hand[picks.front()].m_number == 2);
    const auto full = Prov().CleanupDiscardShedOrder(s, nullptr);
    CHECK(full.size() == s.players[0].hand.size());
    CHECK_FALSE(Prov().CleanupDiscardShedStable());
    { const CuArm off(heurarm::CURSES_BUCKET_DISCARD, 0);
      CHECK_FALSE(Prov().HasCleanupDiscardPolicy(s)); CHECK_FALSE(Prov().ShipsBucketBottoming(s)); }
    { const CuArm off(heurarm::CURSES_BUCKET_BOTTOM, 0);
      CHECK(Prov().HasCleanupDiscardPolicy(s)); CHECK_FALSE(Prov().ShipsBucketBottoming(s)); }
}

TEST_CASE("Curses buckets: battlefield engine and mana satisfy quotas; no unseen-order dependence")
{
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Misfortunes", 10, 1));
    for (int k = 0; k < 6; ++k) { CP(s, k < 2 ? "Swamp" : k < 4 ? "Mountain" : "Forest", 20 + k); }
    s.players[0].hand = {NameOnly("Curse of Misfortunes", 1), NameOnly("Brainspoil", 2), NameOnly("Curse of Thirst", 3),
        NameOnly("Jokulhaups", 4), NameOnly("Lightning Bolt", 5), NameOnly("Forest", 6), NameOnly("Utopia Sprawl", 7), NameOnly("Birds of Paradise", 8)};
    const auto a = Prov().CleanupDiscardShedOrder(s, nullptr);
    REQUIRE_FALSE(a.empty());
    CHECK(s.players[0].hand[a.front()].m_name == "Forest");
    std::reverse(s.players[0].library.begin(), s.players[0].library.end());
    CHECK(Prov().CleanupDiscardShedOrder(s, nullptr) == a);
    std::reverse(s.players[0].hand.begin(), s.players[0].hand.end());
    const auto b = Prov().CleanupDiscardShedOrder(s, nullptr);
    REQUIRE(b.size() == a.size());
    for (std::size_t k = 0; k < a.size(); ++k)
    { CHECK(s.players[0].hand[b[k]].m_number == a[k] + 1); }
}

TEST_CASE("Curses bucket bottoms: sequential cleanup picks, final retained size, zero trial games")
{
    for (int count : {1, 2, 3})
    {
        GameState s = Base();
        s.players[0].hand = {NameOnly("Curse of Misfortunes", 1), NameOnly("Brainspoil", 2), NameOnly("Forest", 3),
            NameOnly("Overgrown Tomb", 4), NameOnly("Mountain", 5), NameOnly("Birds of Paradise", 6), NameOnly("Curse of Thirst", 7)};
        GameState sequential = s;
        std::vector<int> expected;
        {
            const ScopedBottomKeepTarget target(7 - count);
            for (int k = 0; k < count; ++k)
            {
                const GameState pre = AIEngine::BottomPreGameState(sequential);
                const auto pick = Prov().CleanupDiscardCandidates(pre, nullptr);
                REQUIRE_FALSE(pick.empty());
                expected.push_back(sequential.players[0].hand[pick.front()].m_number);
                sequential.players[0].hand.erase(sequential.players[0].hand.begin() + pick.front());
            }
        }
        MulliganProfile profile;
        AIEngine engine(profile, 1, 1);
        int trials = 0;
        engine.SetBottomTrialObserver([&](const GameState&) { ++trials; });
        engine.TestBottomCards(s, count, 8);
        CHECK(trials == 0);
        CHECK(engine.LastBottomedNumbers() == expected);
        CHECK(CountIn(s.players[0].hand, "Curse of Misfortunes") == 1);
        CHECK(std::count_if(s.players[0].hand.begin(), s.players[0].hand.end(),
                           [](const Card& c) { return CleanupDiscardIsLand(c); }) >= 2);
    }
}

TEST_CASE("Curses buckets: USER revision 3 counts held drops and real RR; Cruel Reality waits only with held mana")
{
    auto before = [&](const GameState& s, const char* shed, const char* keep)
    {
        const auto order = Prov().CleanupDiscardShedOrder(s, nullptr);
        int a = -1, b = -1;
        for (int k = 0; k < static_cast<int>(order.size()); ++k)
        { if (s.players[0].hand[order[k]].m_name == shed) { a = k; }
          if (s.players[0].hand[order[k]].m_name == keep) { b = k; } }
        REQUIRE(a >= 0); REQUIRE(b >= 0); return a < b;
    };
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Misfortunes", 10, 1));
    for (int k = 0; k < 5; ++k) { CP(s, k < 2 ? "Swamp" : "Forest", 20 + k); }
    s.players[0].hand = {NameOnly("Brainspoil", 1), NameOnly("Curse of Bloodletting", 2), NameOnly("Forest", 3)};
    CHECK(before(s, "Curse of Bloodletting", "Brainspoil")); // five mana with zero R cannot pay RR
    s.battlefield[4].card = CC("Mountain", 24);
    s.players[0].hand[2] = NameOnly("Mountain", 3);
    s.players[0].lands_played_this_turn = 0;
    CHECK(before(s, "Brainspoil", "Curse of Bloodletting")); // the held drop supplies the second R

    GameState c = Base();
    c.battlefield.push_back(Curse("Curse of Misfortunes", 10, 1));
    for (int k = 0; k < 5; ++k) { CP(c, k < 2 ? "Swamp" : "Forest", 20 + k); }
    c.players[0].lands_played_this_turn = 0;
    c.players[0].hand = {NameOnly("Brainspoil", 1), NameOnly("Cruel Reality", 2), NameOnly("Forest", 3)};
    CHECK(before(c, "Cruel Reality", "Brainspoil")); // six visible mana; no hoped-for seventh land
    c.players[0].hand.push_back(NameOnly("Swamp", 4));
    CHECK(before(c, "Brainspoil", "Cruel Reality")); // held drops now and next turn reach seven
    c.players[0].hand[3] = NameOnly("Savage Lands", 4);
    CHECK(before(c, "Brainspoil", "Cruel Reality")); // Savage now untaps; Forest is next turn's drop
    std::swap(c.players[0].hand[2], c.players[0].hand[3]);
    CHECK(before(c, "Brainspoil", "Cruel Reality")); // land hand order must not alter castability
    c.players[0].hand = {NameOnly("Brainspoil", 1), NameOnly("Cruel Reality", 2), NameOnly("Forest", 3), NameOnly("Birds of Paradise", 4)};
    CHECK(before(c, "Brainspoil", "Cruel Reality")); // a payable held dork is a next-turn source
    c.players[0].hand[3] = NameOnly("Utopia Sprawl", 4);
    CHECK(before(c, "Brainspoil", "Cruel Reality")); // likewise a payable Sprawl with a Forest host
    c.players[0].life = 3;
    c.players[0].hand = {NameOnly("Brainspoil", 1), NameOnly("Cruel Reality", 2), NameOnly("Overgrown Tomb", 3), NameOnly("Wooded Foothills", 4)};
    CHECK(before(c, "Brainspoil", "Cruel Reality")); // tapped shock now preserves life for next turn's fetch
    c.battlefield.push_back(Spawn(99, 2, 2));
    CHECK(before(c, "Cruel Reality", "Brainspoil")); // next-turn exception requires a creatureless opponent
    {
        const HeadsScope two_heads(2);
        CHECK(before(c, "Brainspoil", "Cruel Reality")); // head2 is creatureless despite head1's spawn
        c.battlefield.push_back(Curse("Curse of Thirst", 11, 1));
        CHECK(before(c, "Brainspoil", "Cruel Reality")); // head1's Thirst does not occupy head2
        c.battlefield.push_back(Spawn(opponentdeck::kNumberBase2 + 99, 2, 2));
        CHECK(before(c, "Cruel Reality", "Brainspoil")); // neither head is now creatureless
    }
}

TEST_CASE("Curses buckets: an attached other Curse fills the core slot before the Brainspoil follow-up")
{
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Misfortunes", 10, 1));
    s.battlefield.push_back(Curse("Curse of Thirst", 11, 1));
    CP(s, "Swamp", 20); CP(s, "Forest", 21);
    s.players[0].hand = {NameOnly("Mountain", 1), NameOnly("Forest", 2), NameOnly("Forest", 3), NameOnly("Brainspoil", 4),
        NameOnly("Curse of Bloodletting", 5), NameOnly("Jokulhaups", 6)};
    const auto order = Prov().CleanupDiscardShedOrder(s, nullptr);
    int brain = -1, wipe = -1;
    for (int k = 0; k < static_cast<int>(order.size()); ++k)
    { if (s.players[0].hand[order[k]].m_name == "Brainspoil") { brain = k; }
      if (s.players[0].hand[order[k]].m_name == "Jokulhaups") { wipe = k; } }
    REQUIRE(brain >= 0); REQUIRE(wipe >= 0);
    CHECK(brain < wipe); // core is already on board; the tutor is the later follow-up, below the first wipe
}

TEST_CASE("Curses buckets: lethal promotion pays Bloodletting and only the usable held burn")
{
    auto kept_before = [&](const GameState& s, const char* a, const char* b)
    {
        const auto order = Prov().CleanupDiscardShedOrder(s, nullptr);
        int x = -1, y = -1;
        for (int k = 0; k < static_cast<int>(order.size()); ++k)
        { if (s.players[0].hand[order[k]].m_name == a) { x = k; }
          if (s.players[0].hand[order[k]].m_name == b) { y = k; } }
        REQUIRE(x >= 0); REQUIRE(y >= 0); return x > y;
    };
    GameState s = Base();
    s.battlefield.push_back(Curse("Curse of Misfortunes", 10, 1));
    s.battlefield.push_back(Curse("Curse of Thirst", 11, 1));
    s.players[1].life = 12;
    CP(s, "Swamp", 20);
    s.players[0].hand = {NameOnly("Curse of Bloodletting", 1), NameOnly("Curse of Thirst", 2),
        NameOnly("Lightning Bolt", 3), NameOnly("Lightning Bolt", 4), NameOnly("Lightning Bolt", 5), NameOnly("Brainspoil", 6)};
    CHECK(kept_before(s, "Curse of Thirst", "Curse of Bloodletting")); // held burn alone is no castable package
    for (int k = 1; k < 6; ++k) { CP(s, k < 4 ? "Mountain" : "Forest", 20 + k); }
    CHECK(kept_before(s, "Curse of Bloodletting", "Curse of Thirst")); // Blood + ONE Bolt pays, and deals twelve
    {
        const HeadsScope two_heads(2);
        GameState h = Base();
        h.battlefield.push_back(Curse("Curse of Misfortunes", 10, 2));
        h.battlefield.push_back(Curse("Curse of Thirst", 11, 1));
        h.battlefield.push_back(Curse("Cruel Reality", 12, 2));
        h.battlefield.push_back(Spawn(opponentdeck::kNumberBase2 + 99, 2, 2));
        for (int k = 0; k < 5; ++k) { CP(h, k < 3 ? "Mountain" : "Forest", 20 + k); }
        h.players[1].life = 8;
        h.players[0].hand = {NameOnly("Curse of Bloodletting", 1), NameOnly("Curse of Thirst", 2), NameOnly("Brainspoil", 3)};
        CHECK(kept_before(h, "Curse of Thirst", "Curse of Bloodletting")); // head2 sacrifices its own body, not five life
    }
}

TEST_CASE("Curses buckets: only one Brainspoil fills the missing-engine proxy bucket")
{
    GameState s = Base();
    s.players[0].hand = {NameOnly("Brainspoil", 1), NameOnly("Brainspoil", 2), NameOnly("Forest", 3), NameOnly("Swamp", 4),
        NameOnly("Mountain", 5), NameOnly("Birds of Paradise", 6), NameOnly("Curse of Thirst", 7)};
    const auto pick = Prov().CleanupDiscardCandidates(s, nullptr);
    REQUIRE_FALSE(pick.empty());
    CHECK(s.players[0].hand[pick.front()].m_number == 2);
}

TEST_CASE("Curses buckets: payable Fool's Wisdom madness is a real cleanup shed, never a London bottom")
{
    GameState s = Base();
    s.step = Step::Cleanup;
    for (int k = 0; k < 4; ++k) { CP(s, "Swamp", 20 + k); }
    s.players[0].hand = {NameOnly("Curse of Fool's Wisdom", 1), NameOnly("Toxic Deluge", 2)};
    const auto real = Prov().CleanupDiscardCandidates(s, nullptr);
    REQUIRE_FALSE(real.empty());
    CHECK(s.players[0].hand[real.front()].m_name == "Curse of Fool's Wisdom");
    const ScopedBottomKeepTarget target(1);
    const auto bottom = Prov().CleanupDiscardCandidates(AIEngine::BottomPreGameState(s), nullptr);
    REQUIRE_FALSE(bottom.empty());
    CHECK(s.players[0].hand[bottom.front()].m_name == "Toxic Deluge");
}

TEST_CASE("Curses viewer: an Aura whose selected host disappeared reports the dropped cast")
{
    GameState s = Base();
    CP(s, "Forest", 10);
    s.players[0].hand = {CC("Utopia Sprawl", 20)};
    TurnSolver::Plan selected;
    bool found = false;
    for (const auto& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name == "Utopia Sprawl")
          { selected = p; found = true; break; } }
        if (found) { break; }
    }
    REQUIRE(found);
    // The preceding Jokulhaups has removed the host; floated G still pays the attempted Aura.
    s.battlefield.clear();
    s.floating_mana.green = 1;
    std::vector<std::string> drops, reasons;
    const PlayDropSinkScope sink(&drops, &reasons);
    TurnSolver::ApplyPlan(s, selected, true);
    CHECK(std::find(drops.begin(), drops.end(), "Utopia Sprawl") != drops.end());
    CHECK(CountIn(s.players[0].hand, "Utopia Sprawl") == 1);
}

TEST_CASE("Curses oracle arms: order and full unpruned switches can be isolated per pooled job")
{
    const CuArm baseline_full(heurarm::UNPRUNED, 0);
    const CuArm baseline_order(heurarm::SEARCH_ORDER, 0);
    CHECK_FALSE(DecisionUnpruned());
    { const CuArm on(heurarm::UNPRUNED, 1); CHECK(DecisionUnpruned()); }
    CHECK_FALSE(DecisionUnpruned());
    GameState s = Base();
    for (int k = 0; k < 6; ++k) { CP(s, "Mountain", 20 + k); }
    s.players[0].hand = {CC("Curse of Bloodletting", 1), CC("Lightning Bolt", 2)};
    auto has_order = [&]()
    {
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        return std::any_of(plans.begin(), plans.end(), [](const auto& p) { return p.searched_order; });
    };
    CHECK_FALSE(has_order());
    { const CuArm on(heurarm::SEARCH_ORDER, 1); CHECK(has_order()); }
    CHECK_FALSE(has_order());
}
