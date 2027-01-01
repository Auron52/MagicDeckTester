// s12fix-fc2 (logs/duel/s12fix-fc2.md): the forecast side's Parallax Wave in the searching side's lookahead (set11 fix
// queue item 11, mechanism (d) of logs/duel/s12fix-fc.md): (d1) fading at its upkeep, (d2) the refill sync, (d3) the
// defender model's loop reserve (a lever, default off). Each case builds the board by hand and reads it through the
// lookahead hook (LookaheadOpponentCombat) or the defender model, as test_s12fix_fc.cpp does.
#include <doctest/doctest.h>

#include "ai/DuelDefenderModel.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

// ai/DuelDefenderModel.cpp (S12FIX-FC2 d3; declared here to keep DuelDefenderModel.h untouched).
namespace dueldef { extern int (*g_loop_upkeeps)(const GameState& s); }

namespace
{
const CardDefinition& F2Def(const std::string& name)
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
Permanent& F2Put(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = F2Def(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
Permanent* F2Find(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
const Card* F2InExile(const GameState& s, int number)
{
    for (const Card& c : s.exile) { if (c.m_number == number) { return &c; } }
    return nullptr;
}
// Our lookahead state at turn 5 with the forecast side's board `start` projected in.
GameState F2Ours(const duel::PublicView& start)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    duel::PrepareDuelState(s);
    duel::Project(s, start);
    return s;
}
// One notional turn of the forecast side (no blocks: nothing of ours attacks back here).
bool F2Hook(GameState& s, const duel::Forecast* fc)
{
    duel::LookaheadCfg saved = duel::t_lookahead;
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::None;
    duel::t_lookahead.forecast = fc;
    const bool alive = duel::LookaheadOpponentCombat(s);
    duel::t_lookahead = saved;
    return alive;
}
constexpr int kWave = duel::kProjBase + 30;
}  // namespace

TEST_CASE("s12fix-fc2 d1: at its upkeep the forecast side's Wave loses a counter, or with none is sacrificed and our card returns")
{
    // S10r__Merfolk__EE__00 r4: in Merfolk's lookahead EE's Wave reached its notional turn at [fc=0] and stayed on its
    // board for ever, holding the attackers it had exiled. MTG_DUEL_LA_FADE_UPKEEP, default on.
    (void)F2Def("Parallax Wave");
    (void)F2Def("Silvergill Adept");
    for (const int counters : { 0, 2 })
    {
        CAPTURE(counters);
        GameState ys;
        ys.active_player_index = 0;
        F2Put(ys, "Parallax Wave", 30, 0).fade_counters = counters;
        GameState s = F2Ours(duel::Snapshot(ys));
        F2Put(s, "Silvergill Adept", 39, 0);
        // Its Wave exiled our Adept in an earlier combat of the line (the defender model's linked exile).
        REQUIRE(FadeExilePermanent(s, 1, kWave, "Parallax Wave (opp)", 39, /*linked=*/true));
        REQUIRE(F2Find(s, 39) == nullptr);
        CHECK(F2Hook(s, nullptr));
        if (counters == 0)
        {
            CHECK(F2Find(s, kWave) == nullptr);   // CR 702.32a: it cannot remove one, so it is sacrificed
            CHECK(F2Find(s, 39) != nullptr);      // CR 610.3c: the card exiled with it returns under our control
            CHECK(F2InExile(s, 39) == nullptr);
        }
        else
        {
            REQUIRE(F2Find(s, kWave) != nullptr);
            CHECK(F2Find(s, kWave)->fade_counters == counters - 1);
            CHECK(F2Find(s, 39) == nullptr);      // still linked in exile
        }
    }
}

TEST_CASE("s12fix-fc2 d1: a live Wave + Opalescence loop tops its Wave up before fading, and its linked card stays exiled")
{
    // The real Enchanted Evening's top-up (PerformWaveOpalSweep, no target) keeps a Wave beside an Opalescence from fading
    // away; a Wave linked only to the opponent's creature cards is released and re-exiles them for good.
    (void)F2Def("Parallax Wave");
    (void)F2Def("Opalescence");
    (void)F2Def("Silvergill Adept");
    GameState ys;
    ys.active_player_index = 0;
    F2Put(ys, "Parallax Wave", 30, 0).fade_counters = 2;
    F2Put(ys, "Opalescence", 26, 0);
    GameState s = F2Ours(duel::Snapshot(ys));
    F2Put(s, "Silvergill Adept", 39, 0);
    REQUIRE(FadeExilePermanent(s, 1, kWave, "Parallax Wave (opp)", 39, /*linked=*/true));
    F2Find(s, kWave)->fade_counters = 1;   // the loop needs 1 (no Grove): live at its upkeep
    REQUIRE(dueldef::DefenderAttackerExile(s).loop);
    (void)F2Hook(s, nullptr);
    REQUIRE(F2Find(s, kWave) != nullptr);
    CHECK(F2Find(s, kWave)->fade_counters == 4);   // topped up to 5, then fading took one
    const Card* c = F2InExile(s, 39);
    REQUIRE(c != nullptr);
    CHECK(c->m_staged_expiry == 0);               // exiled for good (no longer linked to the Wave)
    CHECK(F2Find(s, kWave)->linked_exile_number == 0);
}

TEST_CASE("s12fix-fc2 d2: a Wave the forecast's loop refilled takes the forecast's count; one it did not keeps ours")
{
    // S10r__Merfolk__EE__00 r4: the forecast's EE casts Opalescence and loops (its Wave back at five) while our state's
    // copy stayed at what our attacks left it. MTG_DUEL_LA_FADE_SYNC, default on. The test is the FORECAST's own refill
    // (a count at the card's fading count after the upkeep), never "higher than ours": our attacks spend counters the
    // forecast (passive other side) never spends.
    (void)F2Def("Parallax Wave");
    (void)F2Def("Opalescence");
    GameState ys;
    ys.active_player_index = 0;
    F2Put(ys, "Parallax Wave", 30, 0).fade_counters = 4;
    const duel::PublicView start = duel::Snapshot(ys);
    struct Arm { bool refill; int ours; int expect; };   // expect: -1 = sacrificed
    for (const Arm arm : { Arm{ true, 2, 5 }, Arm{ false, 2, 1 }, Arm{ true, 0, -1 } })
    {
        CAPTURE(arm.refill);
        CAPTURE(arm.ours);
        GameState yt = ys;
        if (arm.refill)
        {
            F2Put(yt, "Opalescence", 26, 0);
            F2Find(yt, 30)->fade_counters = 5;   // its loop: the Wave exiled itself and came back with five
        }
        else
        {
            F2Find(yt, 30)->fade_counters = 3;   // its upkeep took one; nothing refilled it (above ours, all the same)
        }
        duel::ForecastTurn t;
        t.end = duel::Snapshot(yt);
        duel::Forecast fc;
        fc.base_turn = 5;
        for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
        fc.turns.push_back(t);
        GameState s = F2Ours(start);
        F2Find(s, kWave)->fade_counters = arm.ours;   // our line's attacks drained it
        (void)F2Hook(s, &fc);
        if (arm.expect < 0)
        {
            CHECK(F2Find(s, kWave) == nullptr);   // d1 sacrificed it first: a Wave with none cannot loop
        }
        else
        {
            REQUIRE(F2Find(s, kWave) != nullptr);
            CHECK(F2Find(s, kWave)->fade_counters == arm.expect);
        }
    }
}

TEST_CASE("s12fix-fc2 d3: the defender-loop hook reads this sample's forecast, and the reserve lever keeps the loop's counters")
{
    (void)F2Def("Parallax Wave");
    (void)F2Def("Sterling Grove");
    (void)F2Def("Opalescence");
    (void)F2Def("Silvergill Adept");
    REQUIRE(dueldef::g_loop_upkeeps != nullptr);   // registered by the duel library
    // EE's board: a fresh Wave and a Sterling Grove; its forecast casts Opalescence in its SECOND notional turn.
    GameState ys;
    ys.active_player_index = 0;
    F2Put(ys, "Parallax Wave", 30, 0).fade_counters = 5;
    F2Put(ys, "Sterling Grove", 36, 0);
    const duel::PublicView start = duel::Snapshot(ys);
    duel::ForecastTurn t1, t2;
    t1.end = duel::Snapshot(ys);
    GameState y2 = ys;
    F2Put(y2, "Opalescence", 26, 0);
    t2.end = duel::Snapshot(y2);
    duel::Forecast fc;
    fc.base_turn = 5;
    for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.turns = { t1, t2 };

    const bool reserve_on = EnvOn("MTG_DUEL_DEF_WAVE_RESERVE");   // DEFAULT OFF (run the case with =1 for the lever arm)
    for (const int life : { 20, 2 })
    {
        CAPTURE(life);
        GameState s = F2Ours(start);
        s.players[1].life = life;
        for (int n = 39; n <= 41; ++n) { F2Put(s, "Silvergill Adept", n, 0); }
        duel::LookaheadCfg saved = duel::t_lookahead;
        duel::t_lookahead = duel::LookaheadCfg{};
        duel::t_lookahead.forecast = &fc;
        CHECK(dueldef::g_loop_upkeeps(s) == 2);   // our turn 5: its turns 1 and 2 each have an upkeep first
        s.turn_number = 6;
        CHECK(dueldef::g_loop_upkeeps(s) == 1);
        s.turn_number = 5;
        // Our three 2/1s attack into the Wave. The default spends a counter on each (5 -> 2). With the lever the Wave
        // keeps 2 upkeeps + 1 (itself) + 1 (the Grove) = 4 and exiles one -- unless that lets the defender die.
        std::vector<int> atk;
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        { if (s.battlefield[static_cast<std::size_t>(i)].controller_index == 0) { atk.push_back(i); } }
        REQUIRE(atk.size() == 3);
        int declared = 3;
        const int exiled = dueldef::ApplyDefenderAttackerExile(s, atk, declared);
        duel::t_lookahead = saved;
        const bool keep = reserve_on && life == 20;
        CHECK(exiled == (keep ? 1 : 3));
        REQUIRE(F2Find(s, kWave) != nullptr);
        CHECK(F2Find(s, kWave)->fade_counters == (keep ? 4 : 2));
    }
}
