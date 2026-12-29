// S9FIX-EECYC (set9 duel review, logs/duel/set9-review/Cyclone-EE.md; record logs/duel/s9fix-eecyc.md):
//   1. MTG_DUEL_LA_ATTACK_MILL (DEFAULT ON): in our lookahead the other side's notional attack fires its attackers'
//      "defending player exiles the top N cards of their library" trigger (Ulamog, the Ceaseless Hunger) against OUR
//      library. Before it the lookahead resolved the damage only, so a Parallax Wave exiling Ulamog in our main phase
//      tied "pass, let it attack" (S9__EE__Cyclone__02 seq 84-92, S9__Cyclone__EE__02 seq 125-131: EE was decked).
//   2. MTG_DUEL_REPLY_LEAVES (DEFAULT ON): Apply's reply carries what the owner's replayed triggers did to the SENDER's
//      permanents. S9__EE__Cyclone__01 seq 165-176: the Wave's "dies" message returned EE's Oblivion Ring, whose enters
//      trigger exiled Cyclone's Unpredictable Cyclone in EE's state only; nothing crossed and the next Project dropped it.
//   1b. EE's begin-combat Wave menu (M1) reads attack-trigger threats from the card params, so it now offers "exile
//      Ulamog before attackers" (the declare-attackers window comes after Ulamog's mill trigger).
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& S9eDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card S9eCard(const std::string& name, int number)
{
    Card c = S9eDef(name).card;
    c.m_number = number;
    return c;
}

Permanent& S9ePut(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = S9eCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState S9eFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

int S9eFind(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

void S9eLibrary(GameState& s, int n, int base)
{
    for (int i = 0; i < n; ++i) { s.players[0].library.push_back(S9eCard(i % 2 ? "Forest" : "Plains", base + i)); }
}
}   // namespace

TEST_CASE("s9fix-eecyc item 1: an opposing Ulamog's attack trigger exiles the top twenty of OUR library in the lookahead")
{
    S9eDef("Ulamog, the Ceaseless Hunger");
    // The helper: a projected attacker ("<name> (opp)", no definition of its own) mills by its printed card's count;
    // a creature without the trigger mills nothing; a short library is emptied.
    {
        GameState s = S9eFresh();
        S9eLibrary(s, 25, 100);
        const int top = s.players[0].library.RawAt(0).m_number;
        Card ulamog = S9eCard("Ulamog, the Ceaseless Hunger", duel::kProjBase + 7);
        ulamog.m_name = "Ulamog, the Ceaseless Hunger (opp)";
        ulamog.RehashName();
        ulamog.m_def = nullptr;   // a projection's name has no definition: the printed card's is found by name
        Card guide = S9eCard("Goblin Guide", duel::kProjBase + 8);
        guide.m_name = "Goblin Guide (opp)";
        guide.RehashName();
        guide.m_def = nullptr;
        CHECK(duel::LookaheadAttackMill(s, { guide }) == 0);
        CHECK(s.players[0].library.size() == 25);
        CHECK(duel::LookaheadAttackMill(s, { ulamog }) == 20);
        CHECK(s.players[0].library.size() == 5);
        REQUIRE(s.exile.size() == 20);
        CHECK(s.exile.front().m_number == top);   // from the TOP, as the real channel's ExileTop
        CHECK(duel::LookaheadAttackMill(s, { ulamog }) == 5);   // the memoised name, a short library
        CHECK(s.players[0].library.empty());
    }
    // Through the hook: the other side's untapped Ulamog attacks our empty board -- 10 damage AND twenty cards.
    {
        GameState a = S9eFresh(), b = S9eFresh();
        S9eLibrary(a, 30, 100);
        S9ePut(b, "Ulamog, the Ceaseless Hunger", 7);
        duel::Project(a, duel::Snapshot(b));
        REQUIRE(S9eFind(a, duel::kProjBase + 7) >= 0);
        duel::t_lookahead = duel::LookaheadCfg{};
        duel::t_lookahead.unlimited = true;
        duel::t_lookahead.blocks = duel::Blocks::None;
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.players[0].life == 10);
        CHECK(a.players[0].library.size() == 10);
        CHECK(a.exile.size() == 20);
        duel::t_lookahead = duel::LookaheadCfg{};
    }
    // ...and with Ulamog already exiled by our Parallax Wave (the main-phase line) nothing attacks and nothing is milled:
    // the two lines now differ in the lookahead, where they tied before.
    {
        GameState a = S9eFresh(), b = S9eFresh();
        S9eLibrary(a, 30, 100);
        S9ePut(b, "Ulamog, the Ceaseless Hunger", 7);
        S9ePut(a, "Parallax Wave", 33).fade_counters = 5;
        duel::Project(a, duel::Snapshot(b));
        REQUIRE(FadeExilePermanent(a, 0, 33, "Parallax Wave", duel::kProjBase + 7, /*linked=*/true));
        duel::t_lookahead = duel::LookaheadCfg{};
        duel::t_lookahead.unlimited = true;
        duel::t_lookahead.blocks = duel::Blocks::None;
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(a.players[0].life == 20);
        CHECK(a.players[0].library.size() == 30);
        duel::t_lookahead = duel::LookaheadCfg{};
    }
}

TEST_CASE("s9fix-eecyc item 2: a returned Oblivion Ring's enters trigger on the sender's permanent crosses in the reply")
{
    S9eDef("Oblivion Ring");
    // Cyclone's real state: its Unpredictable Cyclone. EE's real state: its Parallax Wave holds its own Oblivion Ring
    // (the after-cast response to Toxic Deluge), and Cyclone's Unpredictable Cyclone is projected (the O-Ring's leave
    // returned it). Cyclone's Deluge killed the Wave: the "dies" message returns the O-Ring in EE's state, and its
    // mandatory enters trigger exiles the Unpredictable Cyclone (the only legal target).
    GameState cyc = S9eFresh(), ee = S9eFresh();
    S9ePut(cyc, "Unpredictable Cyclone", 56);
    S9ePut(ee, "Parallax Wave", 33).fade_counters = 3;
    S9ePut(ee, "Oblivion Ring", 40);
    duel::Project(ee, duel::Snapshot(cyc));
    REQUIRE(S9eFind(ee, duel::kProjBase + 56) >= 0);
    REQUIRE(FadeExilePermanent(ee, 0, 33, "Parallax Wave", 40, /*linked=*/true));
    REQUIRE(S9eFind(ee, 40) < 0);
    GameState ee_noreply = ee;
    std::vector<duel::Msg> reply;
    CHECK(duel::Apply(ee, { duel::Msg{ duel::MsgKind::Dies, 33, 0, "" } }, nullptr, &reply));
    CHECK(S9eFind(ee, 33) < 0);                            // the Wave died
    CHECK(S9eFind(ee, 40) >= 0);                           // the O-Ring came back, a new object
    CHECK(S9eFind(ee, duel::kProjBase + 56) < 0);          // ...and its enters trigger exiled the Cyclone here
    const duel::Msg* ex = nullptr;
    for (const duel::Msg& m : reply) { if (m.kind == duel::MsgKind::Exile && m.number == 56) { ex = &m; } }
    REQUIRE(ex != nullptr);                                // the exile crosses to its owner...
    CHECK(ex->link == 40);                                 // ...until our O-Ring leaves
    // The owner applies it: its real Unpredictable Cyclone is exiled, linked to the O-Ring's projection.
    CHECK(duel::Apply(cyc, reply));
    CHECK(S9eFind(cyc, 56) < 0);
    bool linked = false;
    for (const Card& c : cyc.exile)
    {
        if (c.m_number == 56 && CardIsExileUntilLeaves(c) && ExileUntilLeavesSource(c) == duel::kProjBase + 40) { linked = true; }
    }
    CHECK(linked);
    // With no reply wanted (a unit-test or lookahead replay) Apply still replays the same; nothing is sent.
    CHECK(duel::Apply(ee_noreply, { duel::Msg{ duel::MsgKind::Dies, 33, 0, "" } }));
    CHECK(S9eFind(ee_noreply, duel::kProjBase + 56) < 0);
}

TEST_CASE("s9fix-eecyc item 1b: EE's begin-combat Wave menu offers exiling Ulamog, the Ceaseless Hunger before attackers")
{
    S9eDef("Ulamog, the Ceaseless Hunger");
    // EE's real state (own): a Parallax Wave with counters. Cyclone's real state (act, the active side): its Ulamog
    // and a Goblin Guide (no attack trigger: not offered here), with EE's Wave projected in.
    GameState own = S9eFresh(), act = S9eFresh();
    S9ePut(own, "Parallax Wave", 33).fade_counters = 5;
    S9ePut(act, "Ulamog, the Ceaseless Hunger", 7);
    S9ePut(act, "Goblin Guide", 8);
    duel::Project(act, duel::Snapshot(own));
    RefreshTypeStatics(act);
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    CHECK((prov.DuelResponseWindows(own) & duelhook::WindowBit(duelhook::Window::BeginCombat)) != 0u);
    duelhook::PrioritySite site;
    site.window = duelhook::Window::BeginCombat;
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &act;
    mc.owner = &own;
    mc.site = &site;
    std::vector<duelresp::Option> out;
    prov.DuelResponseMenu(mc, out);
    std::string labels;
    for (const duelresp::Option& o : out) { labels += "[" + o.label + "] "; }
    INFO(labels);
    int ulamog = 0, guide = 0;
    for (const duelresp::Option& o : out)
    {
        if (o.label.find("exiles Ulamog, the Ceaseless Hunger before attackers") != std::string::npos) { ++ulamog; }
        if (o.label.find("Goblin Guide") != std::string::npos) { ++guide; }
    }
    CHECK(ulamog == 1);
    CHECK(guide == 0);
}
