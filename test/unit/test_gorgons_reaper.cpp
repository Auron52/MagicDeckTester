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
#include "ai/duel/EnchantedEveningDuel.h"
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

// ==== the duel crossing (2026-12-28 completion: no PARTIAL left for the scry) ======================================

namespace
{
// Our state (the Reaper's owner) with a Forest library to scry.
GameState ROwnerWithReaper()
{
    GameState o = RDuel();
    RPut(o, "Reaper of the Wilds", 7);
    o.players[0].library = RFresh().players[0].library;
    return o;
}
int RDeathScryMsgs(const std::vector<duel::Msg>& msgs, int& amount)
{
    int n = 0;
    for (const duel::Msg& m : msgs) { if (m.kind == duel::MsgKind::DeathScry) { ++n; amount = m.amount; } }
    return n;
}
}   // namespace

TEST_CASE("Gorgons Reaper duel crossing: the opponent's creature dying in its own state reaches our real Reaper")
{
    GameState o = ROwnerWithReaper();       // our state
    GameState r = RDuel();                  // the opponent's state, on its turn
    RPut(r, "Birds of Paradise", 20);       // its own creature
    const duel::Given g = duel::Project(r, duel::Snapshot(o));
    REQUIRE(RIdx(r, kProjBase + 7) >= 0);   // our Reaper, projected there
    {
        ScryCounter sc;
        Destroy(r, { 20 });                 // e.g. it attacked into our deathtouch Gorgon
        CHECK(sc.asked == 0);               // nothing scries a library the opponent's state does not own
    }
    CHECK(static_cast<int>(r.duel_reaper_scries) == 1);
    int amount = 0;
    const std::vector<duel::Msg> msgs = duel::Diff(r, g, duel::Channel::Full);
    CHECK(RDeathScryMsgs(msgs, amount) == 1);
    CHECK(amount == 1);
    {
        ScryCounter sc;
        CHECK(duel::Apply(o, msgs));
        CHECK(sc.asked == 0);               // queued, not resolved in the replay
    }
    CHECK(static_cast<int>(o.players[0].pending_death_scry) == 1);
    const std::size_t lib = o.players[0].library.size();
    {
        ScryCounter sc;
        ResolvePendingDeathScries(o);       // the top of our next upkeep
        CHECK(sc.asked == 1);
    }
    CHECK(static_cast<int>(o.players[0].pending_death_scry) == 0);
    CHECK(o.players[0].library.size() == lib);
    // A fresh projection starts the count again (Project resets it).
    (void)duel::Project(r, duel::Snapshot(o));
    CHECK(static_cast<int>(r.duel_reaper_scries) == 0);
}

TEST_CASE("Gorgons Reaper duel crossing: exactly once -- a projection ignores our projected creatures and replays")
{
    GameState o = ROwnerWithReaper();
    GameState r = RDuel();
    (void)duel::Project(r, duel::Snapshot(o));
    GameState o2 = o;
    ROurs(o2, r, "Birds of Paradise", 8);   // OUR Birds, projected in the opponent's state
    Destroy(r, { kProjBase + 8 });          // crosses to us as Dies; our real Reaper queues it there
    CHECK(static_cast<int>(r.duel_reaper_scries) == 0);
    RPut(r, "Birds of Paradise", 21);
    g_duel_quiet_dead = 21;                 // a death duel::Apply replays (seen in the state it happened in)
    Destroy(r, { 21 });
    g_duel_quiet_dead = 0;
    CHECK(static_cast<int>(r.duel_reaper_scries) == 0);
    // The co-dying projected Reaper still sees the opponent's creature die beside it (CR 603.10a).
    RPut(r, "Birds of Paradise", 22);
    Destroy(r, { kProjBase + 7, 22 });
    CHECK(static_cast<int>(r.duel_reaper_scries) == 1);
}

TEST_CASE("Gorgons Reaper duel crossing: a death the channel replays into our state is scried at our next upkeep")
{
    GameState o = ROwnerWithReaper();
    RPut(o, "Birds of Paradise", 21);
    const std::vector<duel::Msg> msgs{ duel::Msg{ duel::MsgKind::Dies, 21, 0, "Birds of Paradise" } };
    {
        ScryCounter sc;
        (void)duel::Apply(o, msgs);
        CHECK(sc.asked == 0);               // not decided inside the replay (no blind chooser there)
    }
    CHECK(RIdx(o, 21) < 0);
    CHECK(static_cast<int>(o.players[0].pending_death_scry) == 1);
    // The debt is future-determining state: keyed.
    GameState none = o;
    none.players[0].pending_death_scry = 0;
    CHECK(TurnSolver::DedupKeyOf(o) != TurnSolver::DedupKeyOf(none));
    // Both worlds resolve it at the upkeep: the rollout's turn start too (lockstep twin of GameEngine::UpkeepStep).
    GameState f = RFresh();
    RPut(f, "Reaper of the Wilds", 7);
    f.players[0].pending_death_scry = 1;
    {
        ScryCounter sc;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(f));
        CHECK(sc.asked == 1);
    }
    CHECK(static_cast<int>(f.players[0].pending_death_scry) == 0);
}

// ==== hexproof as our answer on our own turn (CR 608.2b) ===========================================================

TEST_CASE("Gorgons Reaper duel (active side): hexproof answers the responder's Bolt, which then does nothing")
{
    GameState X = RDuel();                  // our state, our turn: a real Reaper and {1}{G} open
    RPut(X, "Reaper of the Wilds", 7);
    RPut(X, "Forest", 2);
    RPut(X, "Forest", 3);
    GameState own = RDuel();                // the responder (a Burn deck) with a Bolt and a Mountain
    ROurs(own, X, "Mountain", 1);
    Card bolt = RDef("Lightning Bolt").card;
    bolt.m_number = 40;
    own.players[0].hand.push_back(bolt);
    duelhook::PrioritySite site;
    site.window = Window::EndStep;
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &X;
    mc.owner = &own;
    mc.site = &site;
    mc.human = true;                        // every legal target
    std::vector<Option> menu;
    opresp::Menu(mc, menu);
    const Option* y = RLabelled(menu, "Lightning Bolt -> Reaper of the Wilds");
    REQUIRE(y != nullptr);
    REQUIRE(y->targets_legal);
    const duelresp::ExStack empty;
    CHECK(y->targets_legal(X, nullptr, empty));
    duelresp::CounterCtx cc;
    cc.window = site.window;
    cc.active = &X;
    cc.answering = y;
    cc.site = &site;
    std::vector<Option> answers;
    opresp::Answers(cc, answers);
    const Option* h = RLabelled(answers, "Reaper of the Wilds gains hexproof");
    REQUIRE(h != nullptr);
    GameState x2 = X;
    REQUIRE(h->pay_active);
    h->pay_active(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(RIdx(x2, 2))].tapped);
    CHECK(x2.battlefield[static_cast<std::size_t>(RIdx(x2, 3))].tapped);
    REQUIRE(h->resolve);
    h->resolve(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(RIdx(x2, 7))].temp_hexproof);
    CHECK_FALSE(y->targets_legal(x2, nullptr, empty));   // the Bolt fizzles on resolution
    y->resolve(x2);                                       // (and its own resolution re-checks too)
    CHECK(x2.battlefield[static_cast<std::size_t>(RIdx(x2, 7))].damage == 0);
    {   // The Bolt at our face does not touch the Reaper: nothing to answer.
        const Option* f = RLabelled(menu, "Lightning Bolt -> face");
        REQUIRE(f != nullptr);
        duelresp::CounterCtx cf = cc;
        cf.answering = f;
        std::vector<Option> a2;
        opresp::Answers(cf, a2);
        CHECK(RLabelled(a2, "Reaper of the Wilds gains hexproof") == nullptr);
    }
    {   // No green source: not offered.
        GameState x3 = X;
        x3.battlefield.erase(x3.battlefield.begin() + RIdx(x3, 3));
        x3.battlefield.erase(x3.battlefield.begin() + RIdx(x3, 2));
        duelresp::CounterCtx c3 = cc;
        c3.active = &x3;
        std::vector<Option> a3;
        opresp::Answers(c3, a3);
        CHECK(RLabelled(a3, "Reaper of the Wilds gains hexproof") == nullptr);
    }
}

TEST_CASE("Gorgons Reaper duel: a Parallax Wave exile whose target became hexproof does nothing; no stale park")
{
    // Enchanted Evening's state (player 0): Parallax Wave (#2, five counters), a Plains. The active side: Kalonian Hydra.
    GameState ee = RDuel(), act = RDuel();
    {
        Permanent w;
        w.card = RDef("Parallax Wave").card;
        w.card.m_number = 2;
        w.controller_index = w.owner_index = 0;
        w.fade_counters = RDef("Parallax Wave").params.fading_counters;
        ee.battlefield.push_back(w);
    }
    RPut(ee, "Plains", 6);
    RPut(act, "Kalonian Hydra", 51);
    (void)duel::Project(act, duel::Snapshot(ee));
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    duelhook::PrioritySite site;
    site.window = Window::BeginCombat;
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &act;
    mc.owner = &ee;
    mc.site = &site;
    std::vector<Option> m;
    prov.DuelResponseMenu(mc, m);
    const Option* ex = nullptr;
    for (const Option& o : m) { if (o.label.find("exiles Kalonian Hydra") != std::string::npos) { ex = &o; } }
    REQUIRE(ex != nullptr);
    GameState a = act, o = ee;
    a.battlefield[static_cast<std::size_t>(RIdx(a, 51))].temp_hexproof = true;   // e.g. an answer gave it hexproof
    ex->resolve(a);
    ex->pay(o);                             // the owner-side cost (and its park, queued before the resolution)
    CHECK(RIdx(a, 51) >= 0);                // CR 608.2b: not exiled
    // The owner's next projection drops the parked copy whose real card is still on the battlefield.
    (void)duel::Project(o, duel::Snapshot(a));
    for (const Card& c : o.exile) { CHECK(c.m_number != kProjBase + 51); }
    CHECK(RIdx(o, kProjBase + 51) >= 0);
}

// ==== the active side's after-blockers menu ========================================================================

TEST_CASE("Gorgons Reaper duel (active side): two blocked Reapers each get their own deathtouch option")
{
    GameState X = RDuel();
    RPut(X, "Reaper of the Wilds", 7);
    RPut(X, "Reaper of the Wilds", 8);
    RPut(X, "Swamp", 1);
    RPut(X, "Swamp", 2);
    X.battlefield[static_cast<std::size_t>(RIdx(X, 7))].tapped = true;
    X.battlefield[static_cast<std::size_t>(RIdx(X, 8))].tapped = true;
    RTheirs(X, "Big Blocker", kProjBase + 50, 6, 6, /*controller=*/1);
    RTheirs(X, "Other Blocker", kProjBase + 51, 7, 7, /*controller=*/1);
    const std::vector<int> atk{ RIdx(X, 7), RIdx(X, 8) };
    const std::vector<std::vector<int>> blocks{ { kProjBase + 50 }, { kProjBase + 51 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    std::vector<Option> out;
    opresp::ReaperActiveOptions(X, site, out);
    CHECK(out.size() == 2u);
}

TEST_CASE("Gorgons Xathrid duel (active side): petrify a blocker at our own after-blockers priority")
{
    GameState X = RDuel();
    RPut(X, "Reaper of the Wilds", 7);
    RPut(X, "Xathrid Gorgon", 9);           // untapped: it did not attack
    RPut(X, "Swamp", 1);
    RPut(X, "Swamp", 2);
    RPut(X, "Swamp", 3);
    X.battlefield[static_cast<std::size_t>(RIdx(X, 7))].tapped = true;
    RTheirs(X, "Small Blocker", kProjBase + 50, 2, 2, /*controller=*/1);
    CHECK((opresp::ReaperActiveWindows(X) & WindowBit(Window::AfterBlockers)) != 0u);
    const std::vector<int> atk{ RIdx(X, 7) };
    const std::vector<std::vector<int>> blocks{ { kProjBase + 50 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    std::vector<Option> out;
    opresp::ReaperActiveOptions(X, site, out);
    const Option* pet = RLabelled(out, "Xathrid Gorgon (petrify) -> Small Blocker");
    REQUIRE(pet != nullptr);
    GameState x2 = X;
    REQUIRE(pet->pay_active);
    pet->pay_active(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(RIdx(x2, 9))].tapped);
    CHECK(static_cast<bool>(x2.battlefield[static_cast<std::size_t>(RIdx(x2, kProjBase + 50))].petrified));
    {   // A tapped Xathrid (it attacked) cannot pay {T}.
        GameState x3 = X;
        x3.battlefield[static_cast<std::size_t>(RIdx(x3, 9))].tapped = true;
        std::vector<Option> o3;
        opresp::ReaperActiveOptions(x3, site, o3);
        CHECK(RLabelled(o3, "Xathrid Gorgon (petrify)") == nullptr);
    }
}
