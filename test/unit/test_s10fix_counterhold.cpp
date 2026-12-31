// SET10 REVIEW, HELD COUNTERS IN THE FORECASTS (s10fix-counterhold, 2026-12-31; record logs/duel/s10fix-counterhold.md).
// USER: "Why do forecasts never cast it? That seems to be the first thing to address." (Cyclone's Remand, Merfolk's
// Hexcatcher held in hand while every forecast of the opponent's later spells played on as if they had none.)
//   1  opresp::PlayoutCounterWorthy -- the threat bar every playout counter policy below reads: lethal fixed burn at the
//      responder, a T1+ declared permanent of the owner's duel class, else printed MV >= 4.
//   2  MTG_DUEL_LEAF_HELD_COUNTER (DEFAULT OFF): the window leaf's responder casts a held, payable counter at a later
//      worthy spell of the active side (LeafCounterResponse; test entry DuelLeafHeldCounterForTest). Remand sends the
//      spell to its owner's hand; the responder's record pays the counter.
//   3  MTG_DUEL_CYC_REMAND_RANK (DEFAULT OFF): Cyclone's FIRST Remand keeps a duel rank (keep need kCycRemandDuel, bucket
//      tier kCycTierRemandDuel) against a list with >= 4 Remand-worthy copies; a second Remand keeps the goldfish rank.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/CycloneDuel.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace duel
{
bool DuelLeafHeldCounterForTest(GameState& xs, const GameState& y_st, const duelresp::Responder* y_menu,
                                const StackEntry& e, GameState* y_after);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& ChDef(const std::string& name)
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
Card ChCard(const std::string& name, int number)
{
    Card c = ChDef(name).card;
    c.m_number = number;
    return c;
}
void ChPut(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = ChCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
}
const Decklist& ChDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    ChDef("Island");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kCyc = "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod";
const char* const kEE  = "decks/Enchanted Evening/Enchanted Evening.cod";
// Cyclone's duel class against EE (its profile's threat_owner = EE's duel class); `prof` receives the profile.
const DecisionProvider& CycVsEE(duelprov::OpponentProfile* prof = nullptr)
{
    const Decklist& ee = ChDeck(kEE);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(ChDeck(kCyc)), ee, DetectDecisionProvider(ee), prof);
}
struct ChArm
{
    heurarm::Arm saved;
    ChArm(heurarm::Slot slot, int v) : saved(heurarm::t_arm) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); }
    ~ChArm() { heurarm::t_arm = saved; }
};
// The active side's (player 0) main 1; the responder is player 1 with `opp_islands` untapped Islands.
GameState ActiveTurn(int opp_islands, int opp_life)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = opp_life;
    for (int k = 0; k < 4; ++k) { ChPut(s, "Plains", 10 + k, 0); }
    // The responder's Islands are PROJECTIONS in the active side's state (kDuelProjectionBase + its own number), as the
    // duel channel builds them: opresp::Unusable reads a land whose projection is missing as unusable (int13j fix: the
    // test used the raw numbers, so both Islands read unusable and Remand was never payable).
    for (int k = 0; k < opp_islands; ++k) { ChPut(s, "Island", GameState::kDuelProjectionBase + 300 + k, 1); }
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(ChCard("Plains", 900 + k)); }
    for (int k = 0; k < 6; ++k) { s.players[1].library.push_back(ChCard("Island", 100900 + k)); }
    return s;
}
// The responder's own state (it is player 0 there): `islands` untapped Islands, `hand` in hand.
GameState OwnState(int islands, const std::vector<std::string>& hand)
{
    GameState s;
    s.active_player_index = 0;   // a side's OWN state keeps itself active (player 0) on the other side's turn, as the duel
                                 // channel's y_st does (int13j fix: 1 here made AvailableManaPool read no mana, so Remand was never payable)
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    for (int k = 0; k < islands; ++k) { ChPut(s, "Island", 300 + k, 0); }
    int num = 500;
    for (const std::string& n : hand) { s.players[0].hand.push_back(ChCard(n, num++)); }
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(ChCard("Island", 700 + k)); }
    for (int k = 0; k < 6; ++k) { s.players[1].library.push_back(ChCard("Plains", 800 + k)); }
    return s;
}
StackEntry SpellOf(const std::string& name, int number, int controller)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = ChCard(name, number);
    e.controller_index = controller;
    return e;
}
bool InHand(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].hand) { if (c.m_number == number) { return true; } }
    return false;
}
bool InGy(const GameState& s, int player, const std::string& name)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_name.str() == name) { return true; } }
    return false;
}
int HandIndex(const GameState& s, const std::string& name, int nth = 0)
{
    const auto& h = s.players[0].hand;
    for (std::size_t i = 0; i < h.size(); ++i)
    { if (h[i].m_name.str() == name && nth-- == 0) { return static_cast<int>(i); } }
    return -1;
}
}  // namespace

TEST_CASE("s10fix-counterhold 1: PlayoutCounterWorthy -- lethal burn, a T1+ declared permanent, else MV >= 4")
{
    heurarm::Clear();
    duelprov::OpponentProfile ee;
    const DecisionProvider& cyc = CycVsEE(&ee);
    REQUIRE(ee.threat_owner != nullptr);
    GameState s = ActiveTurn(2, 20);
    // Declared: Opalescence and Enchanted Evening are T1+ lock pieces of EE's duel class.
    CHECK(opresp::PlayoutCounterWorthy(s, SpellOf("Opalescence", 50, 0), ee.threat_owner, &cyc));
    CHECK(opresp::PlayoutCounterWorthy(s, SpellOf("Enchanted Evening", 51, 0), ee.threat_owner, &cyc));
    // A cheap enabler (Utopia Sprawl, MV 1): not worth the counter.
    CHECK_FALSE(opresp::PlayoutCounterWorthy(s, SpellOf("Utopia Sprawl", 52, 0), ee.threat_owner, &cyc));
    // Undeclared (no threat owner): the MV bar.
    CHECK(opresp::PlayoutCounterWorthy(s, SpellOf("Natural Order", 53, 0), nullptr, &cyc));          // MV 4
    CHECK_FALSE(opresp::PlayoutCounterWorthy(s, SpellOf("Light Up the Stage", 54, 0), nullptr, &cyc)); // MV 3
    // Lethal fixed burn at the responder: Lightning Bolt at 3 life is; at 20 it is not (MV 1). Fireblast (MV 6) always.
    GameState low = ActiveTurn(2, 3);
    CHECK(opresp::PlayoutCounterWorthy(low, SpellOf("Lightning Bolt", 55, 0), nullptr, &cyc));
    CHECK_FALSE(opresp::PlayoutCounterWorthy(s, SpellOf("Lightning Bolt", 56, 0), nullptr, &cyc));
    CHECK(opresp::PlayoutCounterWorthy(low, SpellOf("Fireblast", 57, 0), nullptr, &cyc));
    // The duel class reads it through the Responder interface (DuelBase::PlayoutCounters).
    const duelresp::Responder* resp = dynamic_cast<const duelresp::Responder*>(&cyc);
    REQUIRE(resp != nullptr);
    CHECK(resp->PlayoutCounters(s, SpellOf("Opalescence", 58, 0)));
    CHECK_FALSE(resp->PlayoutCounters(s, SpellOf("Utopia Sprawl", 59, 0)));
}

TEST_CASE("s10fix-counterhold 2: the window leaf's responder Remands a worthy later spell, and only when it can pay")
{
    heurarm::Clear();
    const DecisionProvider& cyc = CycVsEE();
    const duelresp::Responder* resp = dynamic_cast<const duelresp::Responder*>(&cyc);
    REQUIRE(resp != nullptr);
    // Opalescence with Remand and two Islands up: Remanded -- back to EE's hand, Remand paid and in Cyclone's graveyard.
    {
        GameState xs = ActiveTurn(2, 20);
        const GameState own = OwnState(2, { "Remand" });
        GameState after;
        CHECK(duel::DuelLeafHeldCounterForTest(xs, own, resp, SpellOf("Opalescence", 50, 0), &after));
        CHECK(InHand(xs, 0, 50));
        CHECK(InGy(after, 0, "Remand"));
        CHECK(after.players[0].hand.size() == 1);   // Remand's draw
    }
    // Utopia Sprawl: below the bar -> passes (the spell resolves as before).
    {
        GameState xs = ActiveTurn(2, 20);
        const GameState own = OwnState(2, { "Remand" });
        CHECK_FALSE(duel::DuelLeafHeldCounterForTest(xs, own, resp, SpellOf("Utopia Sprawl", 52, 0), nullptr));
        CHECK_FALSE(InHand(xs, 0, 52));
    }
    // Remand held with one Island: not payable -> no counter.
    {
        GameState xs = ActiveTurn(1, 20);
        const GameState own = OwnState(1, { "Remand" });
        CHECK_FALSE(duel::DuelLeafHeldCounterForTest(xs, own, resp, SpellOf("Opalescence", 50, 0), nullptr));
    }
}

TEST_CASE("s10fix-counterhold 3: MTG_DUEL_CYC_REMAND_RANK -- the first Remand keeps the duel rank against EE's list")
{
    heurarm::Clear();
    duelprov::OpponentProfile ee;
    const DecisionProvider& p = CycVsEE(&ee);
    const CycloneDuel* cyc = dynamic_cast<const CycloneDuel*>(&p);
    REQUIRE(cyc != nullptr);
    INFO("EE Remand targets: " << CycloneDuel::RemandTargetsInList(ee));
    CHECK(CycloneDuel::RemandTargetsInList(ee) >= CycloneDuel::kRemandTargetCopies);
    duelprov::OpponentProfile cheap;
    cheap.decklist = { { "Lightning Bolt", 4 }, { "Utopia Sprawl", 4 }, { "Island", 12 } };
    CHECK(CycloneDuel::RemandTargetsInList(cheap) == 0);

    GameState s = OwnState(3, { "Remand", "Remand", "Ponder", "Island" });
    s.active_player_index = 0;
    s.m_provider = cyc;
    const int r1 = HandIndex(s, "Remand", 0), r2 = HandIndex(s, "Remand", 1);
    auto need = [&](int i)
    {
        CantripReadiness r;
        REQUIRE(ResolveProvider(s).CantripReadinessOf(s, 0, r));
        return r.keep_need[static_cast<std::size_t>(i)];
    };
    auto tier = [&](int i) { return CycloneBucketRankOf(s, 0, CycloneBucketOptsNow(s, 0)).tier[static_cast<std::size_t>(i)]; };
    {
        ChArm off(heurarm::DUEL_CYC_REMAND_RANK, 0);
        CHECK_FALSE(cyc->DuelRemandKeep(s, 0));
        CHECK(need(r1) == need(r2));
        CHECK(tier(r1) == kCycTierRemand);
    }
    {
        ChArm on(heurarm::DUEL_CYC_REMAND_RANK, 1);
        CHECK(cyc->DuelRemandKeep(s, 0));
        CHECK(need(r1) > need(r2));                         // the first copy is lifted, the second is not
        CHECK(need(r1) > need(HandIndex(s, "Ponder")));     // above Selection
        CHECK(tier(r1) == kCycTierRemandDuel);
        CHECK(tier(r2) == kCycTierRemand);
    }
    // The goldfish provider never lifts it.
    {
        ChArm on(heurarm::DUEL_CYC_REMAND_RANK, 1);
        const CycloneProvider* gold = dynamic_cast<const CycloneProvider*>(&DetectDecisionProvider(ChDeck(kCyc)));
        REQUIRE(gold != nullptr);
        CHECK_FALSE(gold->DuelRemandKeep(s, 0));
    }
}
