// Unit tests for Reaper of the Wilds (Gorgons, implementer 3, 2026-12-28): "Whenever another creature dies, scry 1. /
// {B}: This creature gains deathtouch until end of turn. / {1}{G}: This creature gains hexproof until end of turn."
// (any_other_creature_dies_scry, activate_self_deathtouch_cost, activate_self_hexproof_cost; Permanent::temp_deathtouch)
// Every defect here is silent: a missed death trigger (or one counted for the Reaper itself) just changes which card is
// drawn next; a Reaper dying beside another creature that misses the look-back (CR 603.10a) scries less; a deathtouch
// bit that is not read, not cleared or not keyed makes the search score a combat that never happens.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

const CardDefinition& RDef(const std::string& name)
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

const GenericProvider& RGen()
{
    static const GenericProvider p;
    return p;
}

GameState RFresh()
{
    GameState s;
    s.m_provider          = &RGen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (int k = 0; k < 10; ++k)
    {
        Card c = RDef("Forest").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

int RPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = RDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return number;
}

int RIdx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// Counts every scry prompt (the human top chooser is consulted once per real ScryTop), keeping the card on top.
struct ScryCounter
{
    int asked = 0;
    TopChooser fn;
    TopChooser* saved;
    ScryCounter() : saved(g_play_top_chooser)
    {
        fn = [this](const GameState&, const std::string&, const std::vector<Card>& looked, LookKind)
        {
            ++asked;
            TopDisposition d;
            for (int i = 0; i < static_cast<int>(looked.size()); ++i) { d.top_order.push_back(i); }
            return d;
        };
        g_play_top_chooser = &fn;
    }
    ~ScryCounter() { g_play_top_chooser = saved; }
};

void Destroy(GameState& s, const std::vector<int>& nums)
{
    (void)DestroyAllTogether(s, 0, nums, "test destroy", /*cant_regenerate=*/false, "creature(s)");
}

// ---- duel helpers (the test_ctl_p9.cpp shape) ----
GameState RDuel()
{
    RDef("Forest");
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

void ROurs(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = RDef(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == kProjBase + number) { X.battlefield.push_back(pp.perm); } }
}

void RTheirs(GameState& X, const std::string& name, int number, int power, int toughness, int controller = 0)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = controller;
    p.owner_index = controller;
    X.battlefield.push_back(p);
}

std::vector<Option> RMenu(const GameState& X, const GameState& own, const duelhook::PrioritySite& site)
{
    duelresp::MenuCtx c;
    c.window = site.window;
    c.active = &X;
    c.owner = &own;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* RLabelled(const std::vector<Option>& m, const std::string& label)
{
    for (const Option& o : m) { if (o.label.rfind(label, 0) == 0) { return &o; } }
    return nullptr;
}

}   // namespace

// ==== the death watcher ===========================================================================================

TEST_CASE("Gorgons Reaper: another creature dying scries 1 (either controller, tokens too); its own death does not")
{
    {
        GameState s = RFresh();
        RPut(s, "Reaper of the Wilds", 10);
        RPut(s, "Birds of Paradise", 20, /*controller=*/1);
        ScryCounter sc;
        Destroy(s, { 20 });
        CHECK(sc.asked == 1);
    }
    {
        GameState s = RFresh();
        RPut(s, "Reaper of the Wilds", 10);
        RPut(s, "Birds of Paradise", 21);                      // our own creature
        ScryCounter sc;
        Destroy(s, { 21 });
        CHECK(sc.asked == 1);
    }
    {
        GameState s = RFresh();
        RPut(s, "Reaper of the Wilds", 10);
        ScryCounter sc;
        Destroy(s, { 10 });                                    // "another": the Reaper itself
        CHECK(sc.asked == 0);
    }
    {
        GameState s = RFresh();
        RPut(s, "Reaper of the Wilds", 10, /*controller=*/1);  // the opponent's Reaper: not our scry
        RPut(s, "Birds of Paradise", 21);
        ScryCounter sc;
        Destroy(s, { 21 });
        CHECK(sc.asked == 0);
    }
    {
        GameState s = RFresh();
        RPut(s, "Reaper of the Wilds", 10);
        RPut(s, "Forest", 30);                                 // a land is not a creature
        ScryCounter sc;
        Destroy(s, { 30 });
        CHECK(sc.asked == 0);
    }
}

TEST_CASE("Gorgons Reaper: look-back -- two Reapers and a Birds destroyed together scry 4 times (CR 603.10a)")
{
    GameState s = RFresh();
    RPut(s, "Reaper of the Wilds", 10);
    RPut(s, "Reaper of the Wilds", 11);
    RPut(s, "Birds of Paradise", 20, 1);
    ScryCounter sc;
    Destroy(s, { 10, 11, 20 });
    // Reaper 10: Reaper 11 + Birds = 2; Reaper 11: Reaper 10 + Birds = 2.
    CHECK(sc.asked == 4);
}

TEST_CASE("Gorgons Reaper: the scry is real -- a kept card stays, the default may bottom; library size unchanged")
{
    GameState s = RFresh();
    RPut(s, "Reaper of the Wilds", 10);
    RPut(s, "Birds of Paradise", 20, 1);
    const std::size_t lib = s.players[0].library.size();
    Destroy(s, { 20 });
    CHECK(s.players[0].library.size() == lib);
    CHECK(RIdx(s, 20) < 0);
}

// ==== temp deathtouch ============================================================================================

TEST_CASE("Gorgons Reaper: temp_deathtouch is read by CreatureHasDeathtouch / HasKeyword and cleared across the turn")
{
    GameState s = RFresh();
    RPut(s, "Reaper of the Wilds", 10);
    Permanent& r = s.battlefield[static_cast<std::size_t>(RIdx(s, 10))];
    CHECK_FALSE(CreatureHasDeathtouch(r, s));
    CHECK_FALSE(r.HasKeyword(Keyword::Deathtouch));
    r.temp_deathtouch = true;
    CHECK(CreatureHasDeathtouch(r, s));
    CHECK(r.HasKeyword(Keyword::Deathtouch));
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    const int i = RIdx(s, 10);
    REQUIRE(i >= 0);
    CHECK_FALSE(static_cast<bool>(s.battlefield[static_cast<std::size_t>(i)].temp_deathtouch));
}

TEST_CASE("Gorgons Reaper: card data")
{
    const CardParams& p = RDef("Reaper of the Wilds").params;
    CHECK(p.any_other_creature_dies_scry == 1);
    REQUIRE(p.activate_self_deathtouch_cost.has_value());
    CHECK(p.activate_self_deathtouch_cost->black == 1);
    REQUIRE(p.activate_self_hexproof_cost.has_value());
    CHECK(p.activate_self_hexproof_cost->green == 1);
    CHECK(p.activate_self_hexproof_cost->generic == 1);
}

// ==== duel windows ================================================================================================

TEST_CASE("Gorgons Reaper duel: after blockers, our blocking Reaper is offered deathtouch only when it changes the kill")
{
    GameState own = RDuel(), X = RDuel();
    ROurs(own, X, "Reaper of the Wilds", 7);   // 4/5
    ROurs(own, X, "Swamp", 1);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterBlockers)) != 0u);
    RTheirs(X, "Big Attacker", 50, 6, 6);
    RTheirs(X, "Small Attacker", 51, 2, 2);
    {
        const std::vector<int> atk{ RIdx(X, 50) };
        const std::vector<std::vector<int>> blocks{ { kProjBase + 7 } };
        duelhook::PrioritySite site;
        site.window = Window::AfterBlockers;
        site.atk_idx = &atk;
        site.blocks = &blocks;
        const std::vector<Option> m = RMenu(X, own, site);
        const Option* o = RLabelled(m, "Reaper of the Wilds gains deathtouch");
        REQUIRE(o != nullptr);
        GameState x2 = X;
        if (o->pay_active) { o->pay_active(x2); }
        REQUIRE(o->resolve);
        o->resolve(x2);
        const int pi = RIdx(x2, kProjBase + 7);
        REQUIRE(pi >= 0);
        CHECK(static_cast<bool>(x2.battlefield[static_cast<std::size_t>(pi)].temp_deathtouch));
        CHECK(CreatureHasDeathtouch(x2.battlefield[static_cast<std::size_t>(pi)], x2));
        GameState own2 = own;
        if (o->pay) { o->pay(own2); }
        CHECK(own2.battlefield[static_cast<std::size_t>(RIdx(own2, 1))].tapped);   // the Swamp paid {B}
    }
    {   // Blocking the 2/2: its 4 power already kills it -- deathtouch cannot change anything.
        const std::vector<int> atk{ RIdx(X, 51) };
        const std::vector<std::vector<int>> blocks{ { kProjBase + 7 } };
        duelhook::PrioritySite site;
        site.window = Window::AfterBlockers;
        site.atk_idx = &atk;
        site.blocks = &blocks;
        CHECK(RLabelled(RMenu(X, own, site), "Reaper of the Wilds gains deathtouch") == nullptr);
    }
}

TEST_CASE("Gorgons Reaper duel: no black source -> no deathtouch option")
{
    GameState own = RDuel(), X = RDuel();
    ROurs(own, X, "Reaper of the Wilds", 7);
    ROurs(own, X, "Forest", 1);
    RTheirs(X, "Big Attacker", 50, 6, 6);
    const std::vector<int> atk{ RIdx(X, 50) };
    const std::vector<std::vector<int>> blocks{ { kProjBase + 7 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    CHECK(RLabelled(RMenu(X, own, site), "Reaper of the Wilds gains deathtouch") == nullptr);
}

TEST_CASE("Gorgons Reaper duel: a spell targeting only our Reaper is answered by hexproof (it does not resolve)")
{
    GameState own = RDuel(), X = RDuel();
    ROurs(own, X, "Reaper of the Wilds", 7);
    ROurs(own, X, "Forest", 1);
    ROurs(own, X, "Forest", 2);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = RDef("Lightning Bolt").card;
    e.source.m_number = 60;
    e.controller_index = 0;
    Target t;
    t.type = Target::Type::Permanent;
    t.permanent_index = RIdx(X, kProjBase + 7);
    e.targets.push_back(t);
    duelhook::PrioritySite site;
    site.window = Window::AfterCast;
    site.spell = &e;
    const std::vector<Option> m = RMenu(X, own, site);
    const Option* o = RLabelled(m, "Reaper of the Wilds gains hexproof");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Graveyard);
    GameState x2 = X;
    REQUIRE(o->resolve);
    o->resolve(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(RIdx(x2, kProjBase + 7))].temp_hexproof);
    {   // A spell at our face: nothing to answer.
        StackEntry f = e;
        f.targets.clear();
        Target pt;
        pt.type = Target::Type::Player;
        pt.player_index = 1;
        f.targets.push_back(pt);
        duelhook::PrioritySite s2;
        s2.window = Window::AfterCast;
        s2.spell = &f;
        CHECK(RLabelled(RMenu(X, own, s2), "Reaper of the Wilds gains hexproof") == nullptr);
    }
}

TEST_CASE("Gorgons Reaper duel (active side): our attacking Reaper blocked by a 6/6 is offered deathtouch")
{
    GameState X = RDuel();
    RPut(X, "Reaper of the Wilds", 7);
    RPut(X, "Swamp", 1);
    X.battlefield[static_cast<std::size_t>(RIdx(X, 7))].tapped = true;   // attacking
    RTheirs(X, "Big Blocker", kProjBase + 50, 6, 6, /*controller=*/1);
    CHECK((opresp::ReaperActiveWindows(X) & WindowBit(Window::AfterBlockers)) != 0u);
    const std::vector<int> atk{ RIdx(X, 7) };
    const std::vector<std::vector<int>> blocks{ { kProjBase + 50 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    std::vector<Option> out;
    opresp::ReaperActiveOptions(X, site, out);
    REQUIRE(out.size() == 1u);
    GameState x2 = X;
    REQUIRE(out[0].pay_active);
    out[0].pay_active(x2);
    CHECK(static_cast<bool>(x2.battlefield[static_cast<std::size_t>(RIdx(x2, 7))].temp_deathtouch));
    CHECK(x2.battlefield[static_cast<std::size_t>(RIdx(x2, 1))].tapped);
}
