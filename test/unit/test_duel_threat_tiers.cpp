// Duel threat tiers (docs/design/duel-threat-tiers-draft.md): E1 (owner-declared tiers read by the remover through
// DuelBase), MER2 (islandwalk lift), MER3 (O-Ring / Wave answer-first prune), MER4 (Merfolk's islandize-target order).
// E1 and MER4 default ON since the USER's Q4 / Q5 (2026-12-22); MER2 / MER3 / LANDHATE_NEED default OFF. Each test
// pins its levers explicitly, so the defaults never decide a test. The Q4 amendments (E1A) and the land-hate NEED
// order: test_duel_threat_q4.cpp.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/DuelBase.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "ai/duel/MerfolkDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <deque>
#include <string>
#include <vector>

namespace
{
const CardDefinition& TtDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

// A permanent of `controller`; `proj` = as a projection in the other side's state ("<name> (opp)").
int TtPut(GameState& s, const std::string& name, int number, int controller, bool proj = false)
{
    Permanent p;
    p.card = TtDef(name).card;
    p.card.m_number = number;
    if (proj)
    {
        p.card.m_name = name + " (opp)";
        p.card.RehashName();
        p.def_absent = true;
    }
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState TtBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = gamesetup::StartingLife();
    s.players[1].life = gamesetup::StartingLife();
    return s;
}

const Decklist& TtDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    TtDef("Island");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kEE = "decks/Enchanted Evening/Enchanted Evening.cod";
const char* const kMer = "decks/Merfolk/Merfolk.cod";

// `self` deck's duel class against `opp` (its profile's threat_owner = the opponent's duel class).
const DecisionProvider& DuelOf(const char* self, const char* opp)
{
    const Decklist& a = TtDeck(self);
    const Decklist& b = TtDeck(opp);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(a), b, DetectDecisionProvider(b));
}

// Lever scope: sets one per-job slot, restores on exit.
struct Lever
{
    heurarm::Slot slot;
    std::int8_t saved;
    Lever(heurarm::Slot s, bool on) : slot(s), saved(heurarm::t_arm[s]) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~Lever() { heurarm::t_arm[slot] = saved; }
};

int Num(const GameState& s, int idx) { return s.battlefield[static_cast<std::size_t>(idx)].card.m_number; }
}  // namespace

TEST_CASE("E1: the threat owner is wired into each side's profile")
{
    const DecisionProvider& ee = DuelOf(kEE, kMer);
    const DecisionProvider& mer = DuelOf(kMer, kEE);
    REQUIRE(ee.DuelOpponent() != nullptr);
    REQUIRE(mer.DuelOpponent() != nullptr);
    REQUIRE(ee.DuelOpponent()->threat_owner != nullptr);
    CHECK(dynamic_cast<const MerfolkDuel*>(ee.DuelOpponent()->threat_owner) != nullptr);
    CHECK(dynamic_cast<const EnchantedEveningDuel*>(mer.DuelOpponent()->threat_owner) != nullptr);
}

TEST_CASE("E1 (pre-Q4 tiers, MTG_DUEL_THREAT_E1A=0): Enchanted Evening's own tiers, read off projections")
{
    constexpr int T = DecisionProvider::kThreatTierStep;
    Lever pre(heurarm::DUEL_THREAT_E1A, false);   // the A/B control arm: the tiers exactly as before the USER's Q4
    const EnchantedEveningDuel ee{ duelprov::OpponentProfile{} };
    GameState s = TtBoard();   // the remover's (Merfolk's) state: EE's permanents are player 1 projections
    const int grove = TtPut(s, "Sterling Grove", 900001, 1, true);
    const int opal = TtPut(s, "Opalescence", 900002, 1, true);
    const int oring = TtPut(s, "Oblivion Ring", 900003, 1, true);
    const int sprawl = TtPut(s, "Utopia Sprawl", 900004, 1, true);
    const int forest = TtPut(s, "Forest", 900005, 1);
    const int temple = TtPut(s, "Temple Garden", 900006, 1);
    CHECK(ee.ThreatTier(s, grove, ThreatCtx{}) == 4 * T);              // the lone Grove: T0 (USER Q-B)
    CHECK(ee.ThreatTier(s, opal, ThreatCtx{}) == 3 * T + 30);          // Opalescence, no partner yet
    CHECK(ee.ThreatTier(s, oring, ThreatCtx{}) == 50);                 // an empty O-Ring: below T3
    CHECK(ee.ThreatTier(s, sprawl, ThreatCtx{}) == 1 * T + 10);        // Opalescence (a lock piece) is out: the mana Aura is T3
    {
        GameState e = TtBoard();                          // early: 3 or fewer lands and no lock piece -> T2
        const int sp = TtPut(e, "Utopia Sprawl", 900104, 1, true);
        TtPut(e, "Forest", 900105, 1);
        CHECK(ee.ThreatTier(e, sp, ThreatCtx{}) == 2 * T + 10);
    }
    CHECK(ee.ThreatTier(s, forest, ThreatCtx{}) == 0);                 // a basic land: untagged
    CHECK(ee.ThreatTier(s, temple, ThreatCtx{}) == 1 * T);             // a nonbasic land: T3
    const int ench = TtPut(s, "Enchanted Evening", 900007, 1, true);
    CHECK(ee.ThreatTier(s, opal, ThreatCtx{}) == 3 * T + 50);          // paired
    CHECK(ee.ThreatTier(s, ench, ThreatCtx{}) == 3 * T + 45);
    CHECK(ee.ThreatTier(s, sprawl, ThreatCtx{}) == 1 * T + 10);        // a lock piece is out: T3
    TtPut(s, "Sterling Grove", 900008, 1, true);
    CHECK(ee.ThreatTier(s, grove, ThreatCtx{}) == 2 * T);              // two Groves: the tutor role
    const int wave = TtPut(s, "Parallax Wave", 900009, 1, true);
    s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 3;
    CHECK(ee.ThreatTier(s, wave, ThreatCtx{}) == 3 * T + 12);
}

TEST_CASE("E1 / MER2: Merfolk's own tiers; the islandwalk lift only behind its lever")
{
    constexpr int T = DecisionProvider::kThreatTierStep;
    const MerfolkDuel mer{ duelprov::OpponentProfile{} };
    GameState s = TtBoard();   // the remover's (EE's) state: Merfolk's permanents are player 1 projections
    const int lord = TtPut(s, "Lord of Atlantis", 900001, 1, true);
    const int mist = TtPut(s, "Merfolk Mistbinder", 900002, 1, true);
    const int adept = TtPut(s, "Silvergill Adept", 900003, 1, true);
    const int image = TtPut(s, "Master of the Pearl Trident", 900004, 1, true);
    s.battlefield[static_cast<std::size_t>(image)].copy_printed_name = InternedName("Phantasmal Image");
    const int vial = TtPut(s, "Aether Vial", 900005, 1, true);
    const int island = TtPut(s, "Island", 900006, 1);
    CHECK(mer.ThreatTier(s, lord, ThreatCtx{}) == 3 * T + 10);
    CHECK(mer.ThreatTier(s, mist, ThreatCtx{}) == 3 * T + 5);
    CHECK(mer.ThreatTier(s, image, ThreatCtx{}) == 3 * T + 9);         // an Image of a lord: one below the real one
    CHECK(mer.ThreatTier(s, adept, ThreatCtx{}) / T == 2);
    CHECK(mer.ThreatTier(s, vial, ThreatCtx{}) == 2 * T);
    CHECK(mer.ThreatTier(s, island, ThreatCtx{}) == 1 * T);
    // The remover (player 0) controls an Island: MER2 lifts the islandwalk lords to T0 -- only with its lever on.
    TtPut(s, "Island", 100, 0);
    {
        Lever off(heurarm::DUEL_MER2, false);
        CHECK(mer.ThreatTier(s, lord, ThreatCtx{}) == 3 * T + 10);
    }
    {
        Lever on(heurarm::DUEL_MER2, true);
        CHECK(mer.ThreatTier(s, lord, ThreatCtx{}) == 4 * T + 10);
        CHECK(mer.ThreatTier(s, mist, ThreatCtx{}) == 3 * T + 5);      // no islandwalk: unchanged
    }
    // The answer-first class (MER3): lords and Images of lords; a body is not in it.
    CHECK(mer.ThreatAnswerFirst(s, lord));
    CHECK(mer.ThreatAnswerFirst(s, image));
    CHECK_FALSE(mer.ThreatAnswerFirst(s, adept));
}

TEST_CASE("E1 / MER2: the Island-maker (Spreading Seas on the remover's land)")
{
    constexpr int T = DecisionProvider::kThreatTierStep;
    const MerfolkDuel mer{ duelprov::OpponentProfile{} };
    GameState s = TtBoard();
    const int land = TtPut(s, "Temple Garden", 100, 0);
    const int seas = TtPut(s, "Spreading Seas", 900001, 1, true);
    s.battlefield[static_cast<std::size_t>(seas)].aura_attached_to = Num(s, land);
    s.battlefield[static_cast<std::size_t>(seas)].islandize_target = Num(s, land);
    CHECK(mer.ThreatTier(s, seas, ThreatCtx{}) == 2 * T + 20);
    CHECK_FALSE(mer.ThreatAnswerFirst(s, seas));          // no lord out
    TtPut(s, "Master of the Pearl Trident", 900002, 1, true);
    CHECK(mer.ThreatAnswerFirst(s, seas));
    Lever on(heurarm::DUEL_MER2, true);
    CHECK(mer.ThreatTier(s, seas, ThreatCtx{}) == 4 * T + 20);
}

TEST_CASE("E1: DuelBase orders the opposing targets by the owner's tier only with the lever on")
{
    const DecisionProvider& ee = DuelOf(kEE, kMer);
    GameState s = TtBoard();   // EE's state: player 0 = EE
    const int adept = TtPut(s, "Silvergill Adept", 900001, 1, true);   // MV 2 body
    const int trick = TtPut(s, "Kumena's Speaker", 900002, 1, true);   // MV 1 body
    const int lord = TtPut(s, "Lord of Atlantis", 900003, 1, true);    // MV 2 lord
    const int own = TtPut(s, "Opalescence", 50, 0);
    // A higher-MV body ahead of the lord under the generic RemovalValue: make the Adept MV-heavier.
    s.battlefield[static_cast<std::size_t>(adept)].card.m_mana_cost = TtDef("Parallax Wave").card.m_mana_cost;
    const std::vector<int> engine{ own, trick, adept, lord };
    {
        Lever off(heurarm::DUEL_THREAT_ORDER, false);
        std::vector<int> v = engine;
        ee.OpponentTargetOrder(s, 0, TtDef("Oblivion Ring"), v);
        CHECK(v.front() == adept);                         // today's order: mana value first
        std::vector<int> w = ee.EtbExileNonlandTargets(s, 0, engine);
        CHECK(w == engine);                                // the O-Ring hook: unchanged
        std::vector<int> t = engine;
        ee.ThreatOrderTargets(s, 0, t, /*temporary=*/false);
        CHECK(t == engine);                                // Sink's order: unchanged
    }
    {
        Lever on(heurarm::DUEL_THREAT_ORDER, true);
        std::vector<int> v = engine;
        ee.OpponentTargetOrder(s, 0, TtDef("Oblivion Ring"), v);
        CHECK(v.front() == lord);
        CHECK(v.back() == own);                            // own permanents after
        std::vector<int> w = ee.EtbExileNonlandTargets(s, 0, engine);
        REQUIRE(w.size() == engine.size());                // ORDER only
        CHECK(w.front() == lord);
        const std::vector<int> legal{ adept, trick, lord };
        CHECK(legal[static_cast<std::size_t>(ee.EtbExileNonlandTargetPick(s, 0, legal))] == lord);
    }
}

TEST_CASE("MER3: O-Ring and Wave opposing targets restricted to the answer-first class while one is out")
{
    const DecisionProvider& ee = DuelOf(kEE, kMer);
    Lever e1off(heurarm::DUEL_THREAT_ORDER, false);   // MER3 alone (E1 is default ON since the USER's Q4)
    GameState s = TtBoard();
    const int adept = TtPut(s, "Silvergill Adept", 900001, 1, true);
    const int lord = TtPut(s, "Merfolk Mistbinder", 900002, 1, true);
    const int vial = TtPut(s, "Aether Vial", 900003, 1, true);
    const int wave = TtPut(s, "Parallax Wave", 60, 0);
    const std::vector<int> engine{ adept, lord, vial, wave };
    const Permanent& src = s.battlefield[static_cast<std::size_t>(wave)];
    {
        Lever off(heurarm::DUEL_MER3, false);
        CHECK(ee.EtbExileNonlandTargets(s, 0, engine) == engine);
        CHECK(ee.FadeExileCreatureTargets(s, 0, src, engine) == engine);
    }
    Lever on(heurarm::DUEL_MER3, true);
    const std::vector<int> r = ee.EtbExileNonlandTargets(s, 0, engine);
    CHECK(r == std::vector<int>{ lord, wave });            // the lord, and our own target kept
    CHECK(ee.FadeExileCreatureTargets(s, 0, src, engine) == std::vector<int>{ lord, wave });
    const std::vector<int> legal{ adept, vial, lord };
    CHECK(legal[static_cast<std::size_t>(ee.EtbExileNonlandTargetPick(s, 0, legal))] == lord);
    // No lord on the battlefield: no restriction.
    s.battlefield.erase(s.battlefield.begin() + lord);
    const std::vector<int> e2{ 0, 1, 2 };   // adept, vial, wave
    CHECK(ee.EtbExileNonlandTargets(s, 0, e2) == e2);
}

TEST_CASE("MER4: Merfolk islandizes the Utopia Sprawl land first, then the W dual; order only, behind its lever")
{
    const DecisionProvider& mer = DuelOf(kMer, kEE);
    GameState s = TtBoard();   // Merfolk's state: player 0 = Merfolk; EE's lands are real lands (projected numbers)
    const int own = TtPut(s, "Island", 10, 0);
    const int basic = TtPut(s, "Forest", 900001, 1);
    const int temple = TtPut(s, "Temple Garden", 900002, 1);
    const int sprawled = TtPut(s, "Forest", 900003, 1);
    const int sprawl = TtPut(s, "Utopia Sprawl", 900004, 1, true);
    s.battlefield[static_cast<std::size_t>(sprawl)].aura_attached_to = Num(s, sprawled);
    const std::vector<int> engine{ Num(s, own), Num(s, basic), Num(s, temple), Num(s, sprawled) };
    {
        Lever off(heurarm::DUEL_MER4, false);
        std::vector<int> v = engine;
        mer.IslandizeHostOrder(s, 0, v);
        CHECK(v == engine);
    }
    Lever on(heurarm::DUEL_MER4, true);
    std::vector<int> v = engine;
    mer.IslandizeHostOrder(s, 0, v);
    CHECK(v == std::vector<int>{ Num(s, sprawled), Num(s, temple), Num(s, own), Num(s, basic) });
    // The kicked Tide Shaper's target list gets the same order.
    const std::vector<int> k = mer.KickedIslandizeTargets(s, 0);
    REQUIRE(!k.empty());
    CHECK(k.front() == Num(s, sprawled));
}

// s9fix-rules item 6 (S9__Stompy__Merfolk__01 seq 46; S9__Cyclone__Merfolk__00 seq 125): a second Spreading Seas went
// on the land the first one already made an Island (every host tied; battlefield order). An opposing land on which
// "is an Island" changes nothing -- islandized already, or a basic Island -- now comes after the opposing lands it would
// change. ORDER only: every host stays in the list; own lands keep their slot.
TEST_CASE("s9fix-rules item 6: an already-Island opposing land is ordered after the lands Spreading Seas would change")
{
    const DecisionProvider& mer = DuelOf(kMer, kEE);
    GameState s = TtBoard();   // Merfolk's state: player 0 = Merfolk
    s.deck_has_islandize = true;
    const int own = TtPut(s, "Island", 10, 0);
    const int seased = TtPut(s, "Forest", 900020, 1);
    const int real_island = TtPut(s, "Island", 900019, 1);
    const int forest = TtPut(s, "Forest", 900025, 1);
    const int seas1 = TtPut(s, "Spreading Seas", 46, 0);   // our first Seas, on Forest 900020
    s.battlefield[static_cast<std::size_t>(seas1)].aura_attached_to = Num(s, seased);
    s.battlefield[static_cast<std::size_t>(seas1)].islandize_target = Num(s, seased);
    const std::vector<int> engine{ Num(s, seased), Num(s, own), Num(s, real_island), Num(s, forest) };
    for (bool mer4 : { false, true })
    {
        Lever l(heurarm::DUEL_MER4, mer4);
        std::vector<int> v = engine;
        mer.IslandizeHostOrder(s, 0, v);
        // The opposing slots (0, 2, 3) now hold the Forest first, then the two no-op hosts in their incoming order.
        CHECK(v == std::vector<int>{ Num(s, forest), Num(s, own), Num(s, seased), Num(s, real_island) });
        std::vector<int> sorted = v, all = engine;
        std::sort(sorted.begin(), sorted.end());
        std::sort(all.begin(), all.end());
        CHECK(sorted == all);   // nothing dropped
    }
    // The generic duel provider (DuelBase) orders the same way.
    const DecisionProvider& ee = DuelOf(kEE, kMer);
    std::vector<int> v = engine;
    ee.IslandizeHostOrder(s, 0, v);
    CHECK(v.front() == Num(s, forest));
}

TEST_CASE("E1: Force of Vigor's sets follow the owner's tiers (ORDER only)")
{
    const DecisionProvider& ee = DuelOf(kEE, kMer);
    GameState s = TtBoard();
    const int vial = TtPut(s, "Aether Vial", 900001, 1, true);
    const int lord = TtPut(s, "Lord of Atlantis", 900002, 1, true);
    const std::vector<std::vector<int>> engine{ {}, { vial }, { lord }, { vial, lord } };
    const std::vector<std::vector<int>> after_base{ { vial }, { lord }, { vial, lord } };   // the empty-set fold
    {
        Lever off(heurarm::DUEL_THREAT_ORDER, false);
        std::vector<std::vector<int>> o = engine;
        ee.DestroyUpToArtEnchTargetOptions(s, 0, o);
        CHECK(o == after_base);
    }
    Lever on(heurarm::DUEL_THREAT_ORDER, true);
    std::vector<std::vector<int>> o = engine;
    ee.DestroyUpToArtEnchTargetOptions(s, 0, o);
    REQUIRE(o.size() == after_base.size());
    CHECK(o[0] == std::vector<int>{ vial, lord });   // the lord leads, the superset first
    CHECK(o[1] == std::vector<int>{ lord });
    CHECK(o[2] == std::vector<int>{ vial });
}
