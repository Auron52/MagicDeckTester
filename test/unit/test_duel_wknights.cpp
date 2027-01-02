// White Knights duel stage 1 -> 2 (docs/design/duel-stage2-wknights.md):
//   WK1  White Knights' own threat tiers (WhiteKnightsDuel::ThreatTier / ThreatAnswerFirst), read off projections;
//   WK3  Unexpectedly Absent's own-turn cast in a real duel (OffersTuckRemovalCast / TuckRemovalX, the Critter R2-37 shape);
//   WK-C3 Swords to Plowshares / Unexpectedly Absent on the other side's turn (OffTurnResponses.inc, MTG_DUEL_OFFTURN_EXILE_
//        REMOVAL, default OFF: each test pins the lever through its seam, so the default never decides a test).
#include <doctest/doctest.h>

#include "ai/duel/DuelBase.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "ai/duel/WhiteKnightsDuel.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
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

void WkLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card WkReal(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int WkFind(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A permanent of `controller`; `proj` = a projection in the other side's state ("<name> (opp)", no definition).
int WkPut(GameState& s, const std::string& name, int number, int controller, bool proj = false, bool tapped = false)
{
    Permanent p;
    p.card = WkReal(name, number);
    if (proj)
    {
        p.card.m_name = name + " (opp)";
        p.card.RehashName();
        p.def_absent = true;
    }
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState WkFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 4;
    duel::PrepareDuelState(s);
    return s;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void WkOurs(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    WkPut(own, name, number, 0, false, tapped);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

std::vector<Option> WkMenuAt(const GameState& X, const GameState& own, Window w, const std::vector<int>& atk)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.atk_idx = &atk;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* WkLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}

struct WkForce
{
    int* slot;
    int saved;
    WkForce(int& s, int v) : slot(&s), saved(s) { s = v; }
    ~WkForce() { *slot = saved; }
};
}  // namespace

TEST_CASE("WK1: White Knights' threat tiers rank the multipliers over the bodies, read off projections")
{
    WkLoad();
    WkForce on(wkduel::t_force_threat, 1);
    constexpr int T = DecisionProvider::kThreatTierStep;
    const WhiteKnightsDuel wk{ duelprov::OpponentProfile{} };
    GameState s = WkFresh();   // the remover's state: our permanents are player 1 projections
    const int exemplar = WkPut(s, "Knight Exemplar", kProjBase + 1, 1, true);
    const int hero = WkPut(s, "Hero of Bladehold", kProjBase + 2, 1, true);
    const int marshal = WkPut(s, "Benalish Marshal", kProjBase + 3, 1, true);
    const int accorder = WkPut(s, "Accorder Paladin", kProjBase + 4, 1, true);
    const int venerable = WkPut(s, "Venerable Knight", kProjBase + 5, 1, true);
    const int plains = WkPut(s, "Plains", kProjBase + 6, 1, true);
    const int farm = WkPut(s, "Remote Farm", kProjBase + 7, 1, true);
    const ThreatCtx ctx{};
    const int t_ex = wk.ThreatTier(s, exemplar, ctx);
    const int t_hero = wk.ThreatTier(s, hero, ctx);
    const int t_mar = wk.ThreatTier(s, marshal, ctx);
    const int t_acc = wk.ThreatTier(s, accorder, ctx);
    const int t_ven = wk.ThreatTier(s, venerable, ctx);
    CHECK(t_ex / T == 3);          // protects the other Knights: T1, above everything
    CHECK(t_ex > t_hero);
    CHECK(t_hero > t_mar);
    CHECK(t_hero / T == 3);
    CHECK(t_mar / T == 3);
    CHECK(t_acc / T == 2);
    CHECK(t_acc > t_ven);          // battle cry lifts Accorder above a 2/1
    CHECK(wk.ThreatTier(s, plains, ctx) == 1 * T);
    CHECK(wk.ThreatTier(s, farm, ctx) > wk.ThreatTier(s, plains, ctx));
    CHECK(wk.ThreatAnswerFirst(s, exemplar));
    CHECK(wk.ThreatAnswerFirst(s, hero));
    CHECK_FALSE(wk.ThreatAnswerFirst(s, accorder));
    CHECK_FALSE(wk.ThreatAnswerFirst(s, plains));

    // A lone Knight Exemplar protects nobody: it drops out of T1 and out of the answer-first class.
    GameState lone = WkFresh();
    const int ex2 = WkPut(lone, "Knight Exemplar", kProjBase + 1, 1, true);
    CHECK(wk.ThreatTier(lone, ex2, ctx) / T == 2);
    CHECK_FALSE(wk.ThreatAnswerFirst(lone, ex2));

    // The lever off: no declaration at all (the generic RemovalValue decides).
    WkForce off(wkduel::t_force_threat, 0);
    CHECK(wk.ThreatTier(s, exemplar, ctx) == 0);
    CHECK_FALSE(wk.ThreatAnswerFirst(s, exemplar));
}

TEST_CASE("WK3: Unexpectedly Absent's own-turn cast is offered in a real duel only; X widens to {1, library}")
{
    WkLoad();
    WkForce on(wkduel::t_force_ua, 1);
    const WhiteKnightsDuel wk{ duelprov::OpponentProfile{} };
    const CardDefinition* ua = CardDatabase::Instance().Lookup("Unexpectedly Absent");
    REQUIRE(ua != nullptr);
    GameState gold = WkFresh();
    gold.active_player_index = 0;
    WkPut(gold, "Llanowar Elves", 7, 1);   // an ordinary (goldfish-numbered) opposing creature
    CHECK_FALSE(wkduel::RealDuel(gold));
    CHECK_FALSE(wk.OffersTuckRemovalCast(gold, *ua, /*self_target=*/false));   // the goldfish prune stands

    GameState duel = WkFresh();
    duel.active_player_index = 0;
    WkPut(duel, "Parallax Wave", kProjBase + 9, 1, true);
    for (int i = 0; i < 30; ++i) { duel.players[1].library.push_back(WkReal("Forest", 100 + i)); }
    CHECK(wkduel::RealDuel(duel));
    CHECK(wk.OffersTuckRemovalCast(duel, *ua, /*self_target=*/false));
    CHECK_FALSE(wk.OffersTuckRemovalCast(duel, *ua, /*self_target=*/true));   // self-tuck: still the prune
    std::vector<int> xs{ 0 };
    wk.TuckRemovalX(duel, 0, *ua, 3, xs);
    CHECK(xs == std::vector<int>{ 0, 1, 3 });   // capped at what is payable

    WkForce off(wkduel::t_force_ua, 0);
    CHECK_FALSE(wk.OffersTuckRemovalCast(duel, *ua, /*self_target=*/false));
    std::vector<int> xs2{ 0 };
    wk.TuckRemovalX(duel, 0, *ua, 3, xs2);
    CHECK(xs2 == std::vector<int>{ 0 });
}

TEST_CASE("WK-C3: Swords to Plowshares on the other side's turn -- offered with the lever, resolves through the shared resolver")
{
    WkLoad();
    GameState X = WkFresh();     // the active side's (the opponent's) state: we are player 1 here
    GameState own = WkFresh();   // our own state (player 0)
    WkPut(X, "Llanowar Elves", 7, 0, false, /*tapped=*/true);   // X's attacker
    WkOurs(own, X, "Plains", 50);
    own.players[0].hand.push_back(WkReal("Swords to Plowshares", 60));
    const std::vector<int> atk{ WkFind(X, 7) };
    {
        WkForce off(opresp::offturn::t_force_offturn_exile, 0);
        CHECK(WkLabelled(WkMenuAt(X, own, Window::AfterAttackers, atk), "Swords to Plowshares") == nullptr);
    }
    WkForce on(opresp::offturn::t_force_offturn_exile, 1);
    CHECK((opresp::OffTurnWindows(own) & WindowBit(Window::AfterAttackers)) != 0);
    const std::vector<Option> m = WkMenuAt(X, own, Window::AfterAttackers, atk);
    const Option* o = WkLabelled(m, "Swords to Plowshares -> ");
    REQUIRE(o != nullptr);
    CHECK(o->spell_def != nullptr);   // a spell: X's counters may answer it
    GameState x2 = X;
    if (o->pay_active) { o->pay_active(x2); }
    if (o->resolve) { o->resolve(x2); }
    CHECK(WkFind(x2, 7) < 0);                        // exiled
    CHECK(x2.players[0].life == 21);                 // its controller gains its power (1)
    CHECK(x2.battlefield[static_cast<std::size_t>(WkFind(x2, kProjBase + 50))].tapped);   // our Plains paid
    GameState o2 = own;
    if (o->pay) { o->pay(o2); }
    CHECK(o2.players[0].hand.empty());
    CHECK(o2.battlefield[static_cast<std::size_t>(WkFind(o2, 50))].tapped);
    // With nothing to target, no option.
    GameState xe = WkFresh();
    GameState owne = WkFresh();
    WkOurs(owne, xe, "Plains", 50);
    owne.players[0].hand.push_back(WkReal("Swords to Plowshares", 60));
    CHECK(WkLabelled(WkMenuAt(xe, owne, Window::EndStep, {}), "Swords to Plowshares") == nullptr);
}

TEST_CASE("WK-C3: Unexpectedly Absent (X = 0) on the other side's turn tucks a nonland permanent on top of its owner's library")
{
    WkLoad();
    WkForce on(opresp::offturn::t_force_offturn_exile, 1);
    GameState X = WkFresh();
    GameState own = WkFresh();
    WkPut(X, "Opalescence", 8, 0);
    WkPut(X, "Forest", 9, 0);
    WkOurs(own, X, "Plains", 50);
    WkOurs(own, X, "Plains", 51);
    own.players[0].hand.push_back(WkReal("Unexpectedly Absent", 61));
    const std::vector<Option> m = WkMenuAt(X, own, Window::EndStep, {});
    const Option* o = WkLabelled(m, "Unexpectedly Absent -> Opalescence");
    REQUIRE(o != nullptr);
    CHECK(WkLabelled(m, "Unexpectedly Absent -> Forest") == nullptr);   // a land is not a legal target
    GameState x2 = X;
    if (o->pay_active) { o->pay_active(x2); }
    if (o->resolve) { o->resolve(x2); }
    CHECK(WkFind(x2, 8) < 0);
    REQUIRE_FALSE(x2.players[0].library.empty());
    CHECK(x2.players[0].library.front().m_number == 8);   // on top (X = 0): its owner's next draw
}
