// Gorgons: MONSTROSITY (Keepsake Gorgon, Hythonia the Cruel; PermAbilityMode::Monstrosity, SpellEffects.h "GORGONS:
// MONSTROSITY"). Covers: the params; the searched trigger target (one variant per legal class, never an opposing Gorgon /
// an own creature / a hexproof one; one no-target variant when none is legal); the resolution in BOTH worlds (lockstep);
// the monstrous designation (no second activation, a forced one is a no-op); stale pins; Hythonia's symmetric non-Gorgon
// wipe and its pre-float variants; the state keys; the duel's off-turn responder option and the active side's own
// after-blockers option. Every case fails without the change (no mode / params / designation / option).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

const CardDefinition& GgDef(const std::string& name)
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

Card GgCard(const std::string& name, int number)
{
    Card c = GgDef(name).card;
    c.m_number = number;
    return c;
}

int GgPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = GgCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState GgBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(GgCard("Swamp", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(GgCard("Swamp", 100900 + k)); }
    return s;
}

void GgSwamps(GameState& s, int n, int first = 10)
{
    for (int k = 0; k < n; ++k) { GgPut(s, "Swamp", first + k); }
}

const Permanent* GgFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int GgIdx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool GgIn(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}

std::vector<Action> GgActs(const GameState& s)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::Monstrosity)
        { out.push_back(a); }
    }
    return out;
}

std::set<int> GgTargets(const std::vector<Action>& acts)
{
    std::set<int> out;
    for (const Action& a : acts) { out.insert(a.sac_victim_id); }
    return out;
}

TurnSolver::Plan GgOnePlan(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions.push_back(a);
    return p;
}

struct GgWorlds
{
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };
    GameState  roll;
    GameState  exec;
    void Run(const GameState& s, const TurnSolver::Plan& plan)
    {
        roll = s;
        TurnSolver::ApplyPlan(roll, plan, true);
        MtgTestSeam::CommitPhasePlan(eng, plan, true);
        exec = s;
        eng.TakeTurn(exec, true, [this](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    }
    void Check(const std::function<void(const GameState&)>& f) const
    {
        for (const GameState* g : { &roll, &exec })
        {
            INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
            f(*g);
        }
    }
};

// ---- duel helpers (the test_w3_off.cpp shape) ----
GameState GgFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void GgOurs(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    GgPut(own, name, number, 0, tapped);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

std::vector<Option> GgMenuAt(const GameState& X, const GameState& own, Window w, const std::vector<int>& atk)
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

std::vector<const Option*> GgLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    std::vector<const Option*> out;
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { out.push_back(&o); } }
    return out;
}
}   // namespace

TEST_CASE("Gorgons params: Keepsake Gorgon and Hythonia carry the monstrosity route")
{
    const CardParams& k = GgDef("Keepsake Gorgon").params;
    REQUIRE(k.monstrosity_cost.has_value());
    CHECK(k.monstrosity_cost->ManaValue() == 7);
    CHECK(k.monstrosity_counters == 1);
    CHECK(k.monstrous_destroy_target_opp_non_subtype == "Gorgon");
    CHECK(k.monstrous_destroy_all_non_subtype.empty());
    const CardParams& h = GgDef("Hythonia the Cruel").params;
    REQUIRE(h.monstrosity_cost.has_value());
    CHECK(h.monstrosity_cost->ManaValue() == 8);
    CHECK(h.monstrosity_counters == 3);
    CHECK(h.monstrous_destroy_all_non_subtype == "Gorgon");
    CHECK_FALSE(PermAbilityTaps(PermAbilityMode::Monstrosity));   // no {T}
    CHECK(GgDef("Keepsake Gorgon").card.m_mana_cost.ManaValue() == 5);
    CHECK(GgDef("Hythonia the Cruel").card.m_mana_cost.ManaValue() == 6);
}

TEST_CASE("Gorgons Keepsake: one variant per legal opposing non-Gorgon class; never a Gorgon, our own, or hexproof")
{
    GameState s = GgBoard();
    GgPut(s, "Keepsake Gorgon", 5);
    GgSwamps(s, 7);
    GgPut(s, "Llanowar Elves", 6);                         // our own creature: not "an opponent controls"
    GgPut(s, "Llanowar Elves", 100030, 1);
    GgPut(s, "Llanowar Elves", 100031, 1);                 // the same identity class as 100030
    GgPut(s, "Birds of Paradise", 100032, 1);
    GgPut(s, "Keepsake Gorgon", 100033, 1);                // a Gorgon: not a legal target
    GgPut(s, "Slippery Bogle", 100034, 1);                 // hexproof against us
    const std::vector<Action> acts = GgActs(s);
    const std::set<int> t = GgTargets(acts);
    CHECK(t.size() == 2u);
    CHECK(t.count(100032) == 1);
    CHECK(t.count(100030) + t.count(100031) == 1);
    CHECK(t.count(6) == 0);
    CHECK(t.count(100033) == 0);
    CHECK(t.count(100034) == 0);
    CHECK(t.count(0) == 0);                                // a legal target exists: no counters-only variant
    for (const Action& a : acts) { CHECK(a.sac_source_id == 5); CHECK(a.cost.ManaValue() == 7); }
    // Summoning-sick and tapped: still offered (no {T}).
    GameState sick = s;
    sick.battlefield[static_cast<std::size_t>(GgIdx(sick, 5))].entered_this_turn = true;
    sick.battlefield[static_cast<std::size_t>(GgIdx(sick, 5))].tapped = true;
    CHECK(GgTargets(GgActs(sick)) == t);
    // Six mana (one Swamp and our Elves gone): not offered.
    GameState poor = s;
    poor.battlefield.erase(poor.battlefield.begin() + GgIdx(poor, 16));
    poor.battlefield.erase(poor.battlefield.begin() + GgIdx(poor, 6));
    CHECK(GgActs(poor).empty());
}

TEST_CASE("Gorgons Keepsake resolution: +1/+1 counter, monstrous, the pinned creature destroyed -- lockstep")
{
    GameState s = GgBoard();
    GgPut(s, "Keepsake Gorgon", 5);
    GgSwamps(s, 7);
    GgPut(s, "Llanowar Elves", 100030, 1);
    GgPut(s, "Birds of Paradise", 100032, 1);
    std::optional<Action> pick;
    for (const Action& a : GgActs(s)) { if (a.sac_victim_id == 100032) { pick = a; } }
    REQUIRE(pick.has_value());
    GgWorlds w;
    w.Run(s, GgOnePlan(*pick));
    w.Check([](const GameState& g) {
        const Permanent* k = GgFind(g, 5);
        REQUIRE(k != nullptr);
        CHECK(PlusCountersOn(*k) == 1);
        CHECK(static_cast<bool>(k->monstrous));   // GCC: doctest cannot bind a bit-field
        CHECK(GgFind(g, 100032) == nullptr);
        CHECK(GgIn(g.players[1].graveyard, 100032));
        CHECK(GgFind(g, 100030) != nullptr);
    });
}

TEST_CASE("Gorgons monstrous: a second activation is not offered and a forced one changes nothing")
{
    GameState s = GgBoard();
    GgPut(s, "Keepsake Gorgon", 5);
    GgSwamps(s, 7);
    GgPut(s, "Llanowar Elves", 100030, 1);
    Permanent& k = s.battlefield[static_cast<std::size_t>(GgIdx(s, 5))];
    k.counters.Add(Counter::Type::PlusOnePlusOne, 1);
    k.monstrous = true;
    CHECK(GgActs(s).empty());
    {
        const TapTargetPumpPinScope pin(100030, 0);
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 5, PermAbilityMode::Monstrosity));
    }
    GameState f = s;
    CHECK_FALSE(ResolveMonstrosity(f, 0, GgIdx(f, 5), GgDef("Keepsake Gorgon"), 100030, 0));
    CHECK(PlusCountersOn(*GgFind(f, 5)) == 1);
    CHECK(GgFind(f, 100030) != nullptr);
}

TEST_CASE("Gorgons Keepsake with no legal target: ONE counters-only variant; it resolves to counter + monstrous")
{
    GameState s = GgBoard();
    GgPut(s, "Keepsake Gorgon", 5);
    GgSwamps(s, 7);
    GgPut(s, "Keepsake Gorgon", 100033, 1);                // only an opposing Gorgon
    const std::vector<Action> acts = GgActs(s);
    REQUIRE(acts.size() == 1u);
    CHECK(acts[0].sac_victim_id == 0);
    GgWorlds w;
    w.Run(s, GgOnePlan(acts[0]));
    w.Check([](const GameState& g) {
        const Permanent* k = GgFind(g, 5);
        REQUIRE(k != nullptr);
        CHECK(PlusCountersOn(*k) == 1);
        CHECK(static_cast<bool>(k->monstrous));
        CHECK(GgFind(g, 100033) != nullptr);
    });
}

TEST_CASE("Gorgons stale pins: another legal target -> a clean no-op; none left -> counters only; source gone -> nothing")
{
    GameState s = GgBoard();
    GgPut(s, "Keepsake Gorgon", 5);
    GgPut(s, "Llanowar Elves", 100030, 1);
    GgPut(s, "Birds of Paradise", 100032, 1);
    GameState g = s;
    g.battlefield.erase(g.battlefield.begin() + GgIdx(g, 100032));
    {
        const TapTargetPumpPinScope pin(100032, 0);
        CHECK_FALSE(PermAbilitySourceLive(g, 0, 5, PermAbilityMode::Monstrosity));   // no substitution of the Elves
    }
    GameState n = g;
    n.battlefield.erase(n.battlefield.begin() + GgIdx(n, 100030));
    {
        const TapTargetPumpPinScope pin(100032, 0);
        REQUIRE(PermAbilitySourceLive(n, 0, 5, PermAbilityMode::Monstrosity));
        ApplyPermAbility(n, 0, 5, PermAbilityMode::Monstrosity);
    }
    CHECK(PlusCountersOn(*GgFind(n, 5)) == 1);
    CHECK(static_cast<bool>(GgFind(n, 5)->monstrous));
    GameState gone = s;
    CHECK_FALSE(ResolveMonstrosity(gone, 0, 99, GgDef("Keepsake Gorgon"), 100030, 0));
    CHECK(GgFind(gone, 100030) != nullptr);
}

TEST_CASE("Gorgons Hythonia: 7/9 monstrous; every non-Gorgon creature dies (both sides); Gorgons and indestructible stay")
{
    GameState s = GgBoard();
    GgPut(s, "Hythonia the Cruel", 5);
    GgSwamps(s, 8);
    GgPut(s, "Birds of Paradise", 6);                      // ours, non-Gorgon: dies
    GgPut(s, "Keepsake Gorgon", 7);                        // ours, a Gorgon: stays
    GgPut(s, "Llanowar Elves", 100030, 1);                 // theirs: dies
    GgPut(s, "Ulamog, the Ceaseless Hunger", 100031, 1);   // indestructible: stays
    // Hythonia's own activations only: the Keepsake Gorgon on the board offers its targeted Monstrosity too (int11: the
    // first build of this test counted both Gorgons' menus).
    auto hyth = [](const std::vector<Action>& all)
    {
        std::vector<Action> out;
        for (const Action& a : all) { if (a.sac_source_id == 5) { out.push_back(a); } }
        return out;
    };
    const std::vector<Action> acts = hyth(GgActs(s));
    // An untapped doomed mana source of ours (the Birds): the float / no-float pair.
    REQUIRE(acts.size() == 2u);
    std::set<int> xs;
    for (const Action& a : acts) { xs.insert(a.chosen_x); CHECK(a.sac_victim_id == 0); }
    CHECK(xs == std::set<int>{ 1, 2 });
    const Action* nf = nullptr;
    for (const Action& a : acts) { if (a.chosen_x == 2) { nf = &a; } }
    REQUIRE(nf != nullptr);
    GgWorlds w;
    w.Run(s, GgOnePlan(*nf));
    w.Check([](const GameState& g) {
        const Permanent* h = GgFind(g, 5);
        REQUIRE(h != nullptr);
        CHECK(PlusCountersOn(*h) == 3);
        CHECK(static_cast<bool>(h->monstrous));
        CHECK(GgFind(g, 6) == nullptr);
        CHECK(GgIn(g.players[0].graveyard, 6));
        CHECK(GgFind(g, 7) != nullptr);
        CHECK(GgFind(g, 100030) == nullptr);
        CHECK(GgFind(g, 100031) != nullptr);
    });
    // No doomed source (the Birds tapped): one variant, chosen_x 0.
    GameState t = s;
    t.battlefield[static_cast<std::size_t>(GgIdx(t, 6))].tapped = true;
    const std::vector<Action> one = hyth(GgActs(t));
    REQUIRE(one.size() == 1u);
    CHECK(one[0].chosen_x == 0);
}

TEST_CASE("Gorgons keys: two states differing only in monstrous never merge")
{
    GameState a = GgBoard();
    GgPut(a, "Keepsake Gorgon", 5);
    a.battlefield[0].counters.Add(Counter::Type::PlusOnePlusOne, 1);
    GameState b = a;
    b.battlefield[0].monstrous = true;
    CHECK(TurnSolver::DedupKeyOf(a) != TurnSolver::DedupKeyOf(b));
    auto snap = [](GameState g) { g.step = Step::Untap; return dominance::Build(g, DefaultProvider()); };
    const dominance::DomSnap sa = snap(a), sb = snap(b);
    // A per-permanent field folds into the permanent's MATCH key (dominance::Build's mfold), not DomSnap::exact; the
    // two states must not merge in either direction (int11: the exact-key form never held for a permanent bit).
    if (sa.comparable && sb.comparable) { CHECK_FALSE(dominance::Covers(sa, sb)); CHECK_FALSE(dominance::Covers(sb, sa)); }
}

TEST_CASE("Gorgons duel: Keepsake's monstrosity is a responder option at X's end step; counters only on the projection")
{
    GgDef("Keepsake Gorgon");
    GameState X = GgFresh();
    GameState own = GgFresh();
    GgPut(X, "Llanowar Elves", 7, 0);
    GgPut(X, "Keepsake Gorgon", 8, 0);                     // X's own Gorgon: not a legal target
    GgOurs(own, X, "Keepsake Gorgon", 50);
    for (int k = 0; k < 7; ++k) { GgOurs(own, X, "Swamp", 60 + k); }
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterBlockers)) != 0);
    const std::vector<Option> m = GgMenuAt(X, own, Window::EndStep, {});
    const std::vector<const Option*> ks = GgLabelled(m, "Keepsake Gorgon (monstrosity) -> ");
    REQUIRE(ks.size() == 1u);
    const Option* o = ks[0];
    CHECK(o->spell_def == nullptr);   // an ability: not a spell
    GameState x2 = X;
    if (o->pay_active) { o->pay_active(x2); }
    REQUIRE(o->resolve);
    o->resolve(x2);
    CHECK(GgIdx(x2, 7) < 0);                               // the Elves died
    CHECK(GgIdx(x2, 8) >= 0);
    const int pi = GgIdx(x2, kProjBase + 50);
    REQUIRE(pi >= 0);
    CHECK(PlusCountersOn(x2.battlefield[static_cast<std::size_t>(pi)]) == 1);
    CHECK(static_cast<bool>(x2.battlefield[static_cast<std::size_t>(pi)].monstrous));
    GameState o2 = own;
    if (o->pay) { o->pay(o2); }
    int tapped = 0;
    for (const Permanent& p : o2.battlefield) { if (p.tapped) { ++tapped; } }
    CHECK(tapped == 7);                                    // {5}{B}{B} paid from our Swamps
    REQUIRE(o->resolve_own);
    o->resolve_own(o2);
    const Permanent* real = GgFind(o2, 50);
    REQUIRE(real != nullptr);
    CHECK(static_cast<bool>(real->monstrous));
    CHECK(PlusCountersOn(*real) == 0);                     // the counter crosses as the channel's COUNTERS message
    // Monstrous already: not offered again.
    GameState own_m = own;
    own_m.battlefield[static_cast<std::size_t>(GgIdx(own_m, 50))].monstrous = true;
    CHECK(GgLabelled(GgMenuAt(X, own_m, Window::EndStep, {}), "Keepsake Gorgon (monstrosity)").empty());
}

TEST_CASE("Gorgons duel: Hythonia's off-turn wipe kills X's creatures and our projected Birds, not our Gorgons")
{
    GgDef("Hythonia the Cruel");
    GameState X = GgFresh();
    GameState own = GgFresh();
    GgPut(X, "Llanowar Elves", 7, 0);
    GgOurs(own, X, "Hythonia the Cruel", 50);
    GgOurs(own, X, "Birds of Paradise", 51);
    GgOurs(own, X, "Keepsake Gorgon", 52);
    for (int k = 0; k < 8; ++k) { GgOurs(own, X, "Swamp", 60 + k); }
    const std::vector<Option> m = GgMenuAt(X, own, Window::EndStep, {});
    const std::vector<const Option*> hs = GgLabelled(m, "Hythonia the Cruel (monstrosity");
    REQUIRE(hs.size() == 1u);
    GameState x2 = X;
    if (hs[0]->pay_active) { hs[0]->pay_active(x2); }
    hs[0]->resolve(x2);
    CHECK(GgIdx(x2, 7) < 0);
    CHECK(GgIdx(x2, kProjBase + 51) < 0);
    CHECK(GgIdx(x2, kProjBase + 52) >= 0);
    const int pi = GgIdx(x2, kProjBase + 50);
    REQUIRE(pi >= 0);
    CHECK(PlusCountersOn(x2.battlefield[static_cast<std::size_t>(pi)]) == 3);
}

TEST_CASE("Gorgons duel: an attacking Keepsake may go monstrous at our own after-blockers priority")
{
    GgDef("Keepsake Gorgon");
    GameState X = GgFresh();
    GgPut(X, "Keepsake Gorgon", 40, 0, /*tapped=*/true);   // our attacker (no {T} in the cost)
    for (int k = 0; k < 7; ++k) { GgPut(X, "Swamp", 60 + k, 0); }
    GgPut(X, "Llanowar Elves", kProjBase + 7, 1);          // the responder's blocker (a projection)
    CHECK((opresp::OffTurnActiveWindows(X) & WindowBit(Window::AfterBlockers)) != 0);
    const std::vector<int> atk{ GgIdx(X, 40) };
    const std::vector<std::vector<int>> blocks{ std::vector<int>{ kProjBase + 7 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    std::vector<Option> opts;
    opresp::OffTurnActiveOptions(X, site, opts);
    std::vector<const Option*> ks = GgLabelled(opts, "Keepsake Gorgon (monstrosity) -> ");
    REQUIRE(ks.size() == 1u);
    ks[0]->pay_active(X);
    CHECK(GgIdx(X, kProjBase + 7) < 0);
    const Permanent* k = GgFind(X, 40);
    REQUIRE(k != nullptr);
    CHECK(PlusCountersOn(*k) == 1);
    CHECK(static_cast<bool>(k->monstrous));
}
