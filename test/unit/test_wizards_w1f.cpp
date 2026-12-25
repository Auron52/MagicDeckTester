// Control decks W1-1 sub-batch F (2026-12-24): the activated abilities earlier sub-batches deferred.
//   * Azami, Lady of Scrolls (tap_subtype_draw_subtype "Wizard"; PermAbilityMode::TapSubtypeDraw): "Tap an untapped
//     Wizard you control: Draw a card." No {T} symbol (CR 302.6): sick Wizards and Azami herself pay. WHICH body is a
//     searched plan variant per body class (StealTapSpec, n = 1); one activation per source per plan, further draws
//     through the site-10 re-solve.
//   * Triskaidekaphile (pay_draw_cost "{3}{U}"; PermAbilityMode::PayDraw): a {T}-less mana draw, one emission (no K
//     block).
//   * Karakas (tap_bounce_legendary_creature; PermAbilityMode::TapBounceLegend): "{T}: Return target legendary
//     creature to its owner's hand." The target is searched over BounceScope::LegendaryCreature, either side.
//   * The duel end-step draw-go option (OpponentResponses.cpp OwnActionOptions (f)): one aggregate option per N.
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/GreedyWindow.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
const char* const kAzami   = "Azami, Lady of Scrolls";
const char* const kTrisk   = "Triskaidekaphile";
const char* const kKarakas = "Karakas";
const char* const kVed     = "Vedalken AEthermage";      // blue Wizard, no activated ability
const char* const kLight   = "Lightstall Inquisitor";    // white Wizard
const char* const kPatron  = "Patron Wizard";
const char* const kLinvala = "Linvala, Shield of Sea Gate";   // legendary creature, no params
const char* const kAtsushi = "Atsushi, the Blazing Sky";      // legendary creature
const char* const kSpidey  = "Cosmic Spider-Man";             // legendary creature, no params

const CardDefinition& FDef(const std::string& name)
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
const GenericProvider& FGen()
{
    static const GenericProvider p;
    return p;
}
GameState FBoard(bool main2 = false, int library = 10)
{
    GameState s;
    s.m_provider          = &FGen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = main2 ? Phase::PostCombatMain : Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;   // the drop is spent: a drawn land opens nothing
    for (int k = 0; k < library; ++k)
    {
        Card c = FDef("Island").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
int FPut(GameState& s, const std::string& name, int number, bool sick = false, int controller = 0)
{
    Permanent p;
    p.card              = FDef(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return number;
}
const Permanent* FFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
bool FInHand(const GameState& s, int num, int who = 0)
{
    for (const Card& c : s.players[who].hand) { if (c.m_number == num) { return true; } }
    return false;
}
int TappedCount(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.tapped && p.card.m_name.str() == name) { ++n; } }
    return n;
}
bool IsMode(const Action& a, Action::AbilityMode m)
{ return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == m; }
std::vector<Action> ModeActs(const std::vector<Action>& acts, Action::AbilityMode m)
{
    std::vector<Action> out;
    for (const Action& a : acts) { if (IsMode(a, m)) { out.push_back(a); } }
    return out;
}
std::vector<Action> PlanModeActs(const std::vector<TurnSolver::Plan>& plans, Action::AbilityMode m)
{
    std::vector<Action> out;
    for (const TurnSolver::Plan& p : plans)
    { for (const Action& a : p.actions) { if (IsMode(a, m)) { out.push_back(a); } } }
    return out;
}
// "Do nothing more" at a searched root: NcRootPlans is one of the hosts that append the idle pass wherever the base list
// lacks it (IdlePassOwed); an apply-empty plan carries no action.
bool IdleKeptAtRoot(const GameState& s, bool is_pre_combat)
{
    for (const TurnSolver::Plan& p : TurnSolver::NcRootPlansForTest(s, is_pre_combat))
    { if (p.actions.empty() && p.land_to_play.empty()) { return true; } }
    return false;
}
TurnSolver::Plan FOnePlan(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions.push_back(a);
    return p;
}
void FResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

// ---- duel helpers (the test_duel_wpc2.cpp shape) ----
GameState DFresh(int library)
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    for (int k = 0; k < library; ++k)
    {
        Card c = FDef("Island").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
void DOurs(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    Permanent p;
    p.card = FDef(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.tapped = tapped;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != duel::kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}
std::vector<duelresp::Option> DMenuAt(const GameState& X, const GameState& own, duelhook::Window w)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    c.site = &site;
    std::vector<duelresp::Option> out;
    opresp::Menu(c, out);
    return out;
}
const duelresp::Option* DLabelled(const std::vector<duelresp::Option>& m, const std::string& prefix)
{
    for (const duelresp::Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}
int DCount(const std::vector<duelresp::Option>& m, const std::string& prefix)
{
    int n = 0;
    for (const duelresp::Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("W1-1 F: card data -- Azami, Triskaidekaphile, Karakas carry the new params; Patron Wizard stays bare")
{
    const CardDefinition& a = FDef(kAzami);
    CHECK(a.params.tap_subtype_draw_subtype == "Wizard");
    CHECK_FALSE(a.params.pay_draw_cost.has_value());
    CHECK(a.card.HasSupertype(Supertype::Legendary));
    const CardDefinition& t = FDef(kTrisk);
    REQUIRE(t.params.pay_draw_cost.has_value());
    CHECK(t.params.pay_draw_cost->ManaValue() == 4);
    CHECK(t.params.pay_draw_cost->blue == 1);
    CHECK(t.params.tap_subtype_draw_subtype.empty());
    const CardDefinition& k = FDef(kKarakas);
    CHECK(k.params.tap_bounce_legendary_creature);
    CHECK(k.card.IsLand());
    const CardDefinition& p = FDef(kPatron);
    CHECK(p.params.tap_subtype_draw_subtype.empty());
    CHECK_FALSE(p.params.pay_draw_cost.has_value());
    CHECK_FALSE(p.params.tap_bounce_legendary_creature);
}

TEST_CASE("W1-1 F: Azami -- one plan variant per body class (sick Wizards FREE and folded, attackers by identity)")
{
    // Main 1: Azami (#1, can attack: an ATTACK body), two SICK AEthermages (#11/#12: FREE, one blue class), a Lightstall
    // Inquisitor (#13, can attack: ATTACK). Three classes.
    GameState s = FBoard(false);
    FPut(s, kAzami, 1);
    FPut(s, kVed, 11, /*sick=*/true);
    FPut(s, kVed, 12, /*sick=*/true);
    FPut(s, kLight, 13);
    CHECK(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TapSubtypeDraw));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    std::set<int> specs;
    for (const Action& a : PlanModeActs(plans, Action::AbilityMode::TapSubtypeDraw))
    {
        CHECK(a.steal_spec != 0);
        CHECK(a.sac_source_id == 1);
        CHECK(a.cost.ManaValue() == 0);
        specs.insert(a.steal_spec);
    }
    CHECK(specs.size() == 3);
    // At most one Azami activation per plan (its activation family).
    for (const TurnSolver::Plan& p : plans)
    {
        int n = 0;
        for (const Action& a : p.actions) { if (IsMode(a, Action::AbilityMode::TapSubtypeDraw)) { ++n; } }
        CHECK(n <= 1);
    }
    // "Do nothing more" stays an option (CLAUDE.md hard rule). With the land drop spent, EnumerateMainPlans (the base
    // enumeration) holds no apply-empty plan; every searched root appends the pass (IdlePassMissing) -- read a root's list.
    CHECK(IdleKeptAtRoot(s, /*is_pre_combat=*/true));

    // Main 2: every body is FREE. Azami + the AEthermages are blue (one class), the Inquisitor white: two classes.
    GameState m2 = FBoard(true);
    FPut(m2, kAzami, 1);
    FPut(m2, kVed, 11);
    FPut(m2, kVed, 12);
    FPut(m2, kLight, 13);
    std::set<int> specs2;
    for (const Action& a : PlanModeActs(TurnSolver::EnumerateMainPlans(m2, false), Action::AbilityMode::TapSubtypeDraw))
    { specs2.insert(a.steal_spec); }
    CHECK(specs2.size() == 2);
}

TEST_CASE("W1-1 F: Azami resolution -- a SICK Wizard pays; Azami herself pays; exactly one tapped, one card drawn")
{
    // The FREE class (the sick AEthermages): its lowest-numbered member taps.
    GameState s = FBoard(false);
    FPut(s, kAzami, 1);
    FPut(s, kVed, 11, true);
    FPut(s, kVed, 12, true);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    bool sick_paid = false, azami_paid = false;
    for (const Action& a : PlanModeActs(plans, Action::AbilityMode::TapSubtypeDraw))
    {
        GameState r = s;
        const std::size_t hand0 = r.players[0].hand.size();
        const std::size_t lib0  = r.players[0].library.size();
        {
            const StealPinScope pin(0, a.steal_spec);
            REQUIRE(PermAbilitySourceLive(r, 0, 1, PermAbilityMode::TapSubtypeDraw));
            ApplyPermAbility(r, 0, 1, PermAbilityMode::TapSubtypeDraw);
        }
        CHECK(r.players[0].hand.size() == hand0 + 1);
        CHECK(r.players[0].library.size() == lib0 - 1);
        int tapped = 0;
        for (const Permanent& p : r.battlefield) { if (p.tapped) { ++tapped; } }
        CHECK(tapped == 1);
        if (FFind(r, 11)->tapped) { sick_paid = true; CHECK_FALSE(FFind(r, 12)->tapped); }
        if (FFind(r, 1)->tapped) { azami_paid = true; }
    }
    CHECK(sick_paid);
    CHECK(azami_paid);

    // Azami alone (summoning-sick herself): she taps to pay for her own draw (CR 302.6 -- no {T} symbol).
    GameState solo = FBoard(false);
    FPut(solo, kAzami, 1, /*sick=*/true);
    const std::vector<Action> v = PlanModeActs(TurnSolver::EnumerateMainPlans(solo, true),
                                               Action::AbilityMode::TapSubtypeDraw);
    REQUIRE_FALSE(v.empty());
    TurnSolver::ApplyPlan(solo, FOnePlan(v.front()), /*is_pre_combat=*/true);
    CHECK(FFind(solo, 1)->tapped);
    CHECK(solo.players[0].hand.size() == 1);

    // Nothing untapped of the subtype: not live, not offered.
    GameState none = FBoard(false);
    FPut(none, kAzami, 1);
    none.battlefield.back().tapped = true;
    CHECK_FALSE(PermAbilitySourceLive(none, 0, 1, PermAbilityMode::TapSubtypeDraw));
    CHECK(PlanModeActs(TurnSolver::EnumerateMainPlans(none, true), Action::AbilityMode::TapSubtypeDraw).empty());
}

TEST_CASE("W1-1 F: Azami -- a stale pinned class is a clean no-op; an empty library loses on the draw")
{
    GameState s = FBoard(false);
    FPut(s, kAzami, 1);
    FPut(s, kVed, 11, true);
    int free_spec = 0;
    for (const Action& a : PlanModeActs(TurnSolver::EnumerateMainPlans(s, true), Action::AbilityMode::TapSubtypeDraw))
    {
        GameState r = s;
        {
            const StealPinScope pin(0, a.steal_spec);
            ApplyPermAbility(r, 0, 1, PermAbilityMode::TapSubtypeDraw);
        }
        if (FFind(r, 11)->tapped) { free_spec = a.steal_spec; }
    }
    REQUIRE(free_spec != 0);
    GameState stale = s;
    for (Permanent& p : stale.battlefield) { if (p.card.m_number == 11) { p.tapped = true; } }
    {
        const StealPinScope pin(0, free_spec);
        CHECK_FALSE(PermAbilitySourceLive(stale, 0, 1, PermAbilityMode::TapSubtypeDraw));
        ApplyPermAbility(stale, 0, 1, PermAbilityMode::TapSubtypeDraw);
    }
    CHECK(stale.players[0].hand.empty());
    CHECK_FALSE(FFind(stale, 1)->tapped);

    GameState dry = FBoard(false, /*library=*/0);
    FPut(dry, kAzami, 1);
    const std::vector<Action> v = PlanModeActs(TurnSolver::EnumerateMainPlans(dry, true),
                                               Action::AbilityMode::TapSubtypeDraw);
    if (!v.empty())
    {
        const StealPinScope pin(0, v.front().steal_spec);
        ApplyPermAbility(dry, 0, 1, PermAbilityMode::TapSubtypeDraw);
        CHECK(dry.player_lost_on_draw);
    }
}

TEST_CASE("W1-1 F: Triskaidekaphile -- {3}{U}: draw is ONE emission (no K block) and pays four mana")
{
    GameState s = FBoard(false);
    FPut(s, kTrisk, 1);
    for (int k = 0; k < 8; ++k) { FPut(s, "Island", 100 + k); }
    const std::vector<Action> pd = ModeActs(TurnSolver::CollectActionsForTest(s, true), Action::AbilityMode::PayDraw);
    REQUIRE(pd.size() == 1);
    CHECK(pd.front().sac_source_id == 1);
    CHECK(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::PayDraw));
    GameState r = s;
    TurnSolver::ApplyPlan(r, FOnePlan(pd.front()), /*is_pre_combat=*/true);
    CHECK(r.players[0].hand.size() == 1);
    CHECK(TappedCount(r, "Island") == 4);
    CHECK_FALSE(FFind(r, 1)->tapped);   // no {T}: the creature itself stays untapped
    // The search offers it as a plan step, with the idle plan kept.
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK_FALSE(PlanModeActs(plans, Action::AbilityMode::PayDraw).empty());
    CHECK(IdleKeptAtRoot(s, /*is_pre_combat=*/true));   // the root's appended pass (see the Azami case)
}

TEST_CASE("W1-1 F: Karakas -- targets ONLY legendary creatures, either side; one variant per target")
{
    GameState s = FBoard(false);
    FPut(s, kKarakas, 5);
    FPut(s, kLinvala, 20);              // our legend
    FPut(s, kVed, 21);                  // our non-legendary creature
    FPut(s, kAtsushi, 30, false, 1);    // their legends
    FPut(s, kSpidey, 31, false, 1);
    FPut(s, kVed, 32, false, 1);        // their non-legendary creature
    const std::vector<Action> kb = ModeActs(TurnSolver::CollectActionsForTest(s, true),
                                            Action::AbilityMode::TapBounceLegend);
    std::set<int> tgts;
    for (const Action& a : kb) { tgts.insert(a.sac_victim_id); CHECK(a.sac_source_id == 5); }
    CHECK(tgts == std::set<int>{ 20, 30, 31 });
    {
        const TapTargetPumpPinScope pin(32, 0);   // a non-legendary creature is never a legal target
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 5, PermAbilityMode::TapBounceLegend));
    }
    {
        const TapTargetPumpPinScope pin(21, 0);
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 5, PermAbilityMode::TapBounceLegend));
    }
    // No legendary creature anywhere: nothing offered. Karakas tapped: nothing offered.
    GameState n = FBoard(false);
    FPut(n, kKarakas, 5);
    FPut(n, kVed, 21);
    CHECK(ModeActs(TurnSolver::CollectActionsForTest(n, true), Action::AbilityMode::TapBounceLegend).empty());
    GameState t = s;
    for (Permanent& p : t.battlefield) { if (p.card.m_number == 5) { p.tapped = true; } }
    CHECK(ModeActs(TurnSolver::CollectActionsForTest(t, true), Action::AbilityMode::TapBounceLegend).empty());
}

TEST_CASE("W1-1 F: Karakas resolution -- the pinned legend returns to its OWNER's hand, Karakas taps; stale = no-op")
{
    GameState s = FBoard(false);
    FPut(s, kKarakas, 5);
    FPut(s, kLinvala, 20);
    FPut(s, kAtsushi, 30, false, 1);
    Action opp;
    for (const Action& a : ModeActs(TurnSolver::CollectActionsForTest(s, true), Action::AbilityMode::TapBounceLegend))
    { if (a.sac_victim_id == 30) { opp = a; } }
    REQUIRE(opp.sac_victim_id == 30);
    GameState r = s;
    TurnSolver::ApplyPlan(r, FOnePlan(opp), /*is_pre_combat=*/true);
    CHECK(FFind(r, 30) == nullptr);
    CHECK(FInHand(r, 30, 1));
    CHECK(FFind(r, 5)->tapped);
    CHECK(FFind(r, 20) != nullptr);

    // Direct resolution of our own legend (the executor's apply under the pin).
    GameState e = s;
    {
        const TapTargetPumpPinScope pin(20, 0);
        REQUIRE(PermAbilitySourceLive(e, 0, 5, PermAbilityMode::TapBounceLegend));
        ApplyPermAbility(e, 0, 5, PermAbilityMode::TapBounceLegend);
    }
    CHECK(FInHand(e, 20, 0));
    CHECK(FFind(e, 20) == nullptr);
    CHECK(FFind(e, 30) != nullptr);

    // A target gone by resolution (CR 608.2b): nothing returns.
    GameState g = s;
    g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(),
                                       [](const Permanent& p) { return p.card.m_number == 30; }),
                        g.battlefield.end());
    CHECK_FALSE(ResolveTapBounceLegend(g, 0, kKarakas, 30));
    CHECK(FFind(g, 20) != nullptr);
}

TEST_CASE("W1-1 F: lockstep -- every Azami / Trisk / Karakas plan realises the same board in both worlds")
{
    for (bool main2 : { false, true })
    {
        GameState s = FBoard(main2, /*library=*/1);
        FPut(s, kAzami, 1);
        FPut(s, kVed, 11, true);
        FPut(s, kTrisk, 12);
        FPut(s, kKarakas, 5);
        for (int k = 0; k < 4; ++k) { FPut(s, "Island", 100 + k); }
        FPut(s, kAtsushi, 30, false, 1);
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/!main2);
        int checked = 0, interesting_n = 0;
        for (const TurnSolver::Plan& line0 : plans)
        {
            TurnSolver::Plan line = line0;
            if (line.bp_choice < 0) { line.bp_choice = TurnSolver::kBpEmptyChoice; line.bp_all = true; }
            bool interesting = false;
            for (const Action& a : line.actions)
            {
                if (IsMode(a, Action::AbilityMode::TapSubtypeDraw) || IsMode(a, Action::AbilityMode::PayDraw)
                    || IsMode(a, Action::AbilityMode::TapBounceLegend)) { interesting = true; }
            }
            if (!interesting) { continue; }
            ++interesting_n;
            GameState roll = s;
            {
                greedywindow::Frame frame(3);
                TurnSolver::ApplyPlan(roll, line, /*is_pre_combat=*/!main2);
            }
            AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
            eng.SetSearchPostCombat(true);
            MtgTestSeam::CommitPhasePlan(eng, line, !main2);
            GameState exec = s;
            eng.TakeTurn(exec, !main2, FResolveAll);
            INFO("main2=" << main2 << " plan " << checked);
            CHECK(roll.battlefield.size() == exec.battlefield.size());
            int roll_lands = 0, exec_lands = 0;   // WHICH land paid Trisk's {3}{U} is the payer's business
            for (const Permanent& p : roll.battlefield)
            {
                const Permanent* q = FFind(exec, p.card.m_number);
                REQUIRE(q != nullptr);
                CHECK(q->controller_index == p.controller_index);
                if (p.card.IsLand()) { roll_lands += p.tapped ? 1 : 0; exec_lands += q->tapped ? 1 : 0; continue; }
                CHECK(q->tapped == p.tapped);
            }
            CHECK(roll_lands == exec_lands);
            CHECK(roll.players[0].hand.size() == exec.players[0].hand.size());
            CHECK(roll.players[1].hand.size() == exec.players[1].hand.size());
            CHECK(roll.player_lost_on_draw == exec.player_lost_on_draw);
            ++checked;
            if (checked >= 40) { break; }
        }
        CHECK(interesting_n > 0);
    }
}

TEST_CASE("W1-1 F: byte-identity guards -- goldfish FREE codes are the steal's; cards without the params emit nothing")
{
    GameState s = FBoard(true);
    FPut(s, kVed, 11);
    FPut(s, kTrisk, 12);
    FPut(s, kPatron, 13);
    // Goldfish: Azami's FREE class code IS Captivating Vampire's (colour + live {T}): the two blue Wizards fold.
    for (const Permanent& p : s.battlefield) { CHECK(TapDrawFreeCodeOf(s, p) == StealFreeCodeOf(s, p)); }
    CHECK(TapDrawFreeCodeOf(s, s.battlefield[0]) == TapDrawFreeCodeOf(s, s.battlefield[1]));
    // A duel side keys the full identity (a tapped body cannot block next turn): different bodies split.
    GameState d = s;
    d.duel_hex_search = true;
    CHECK(TapDrawFreeCodeOf(d, d.battlefield[0]) != TapDrawFreeCodeOf(d, d.battlefield[1]));
    // ResolveStealBodies' default (tapdraw = false) is the steal's resolver, unchanged.
    StealTapSpec spec;
    spec.n = 1;
    spec.slot[0] = -StealFreeCodeOf(s, s.battlefield[0]);
    CHECK(ResolveStealBodies(s, 0, "Wizard", spec) == ResolveStealBodies(s, 0, "Wizard", spec, false));
    // No Azami / no Karakas on the board: none of the three modes is live or offered (Patron Wizard has no param).
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 13, PermAbilityMode::TapSubtypeDraw));
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 13, PermAbilityMode::PayDraw));
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 13, PermAbilityMode::TapBounceLegend));
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 11, PermAbilityMode::TapSubtypeDraw));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, false);
    CHECK(ModeActs(acts, Action::AbilityMode::TapSubtypeDraw).empty());
    CHECK(ModeActs(acts, Action::AbilityMode::TapBounceLegend).empty());
    // Trisk's PayDraw is the only new mode here. CollectActions emits a single-emission mode whatever the pool (the
    // TeamBasePT / SelfBounce shape: affordability is the subset enumeration's test), so the guard is that ONLY Trisk
    // emits it -- and that with no mana no plan carries it.
    for (const Action& a : ModeActs(acts, Action::AbilityMode::PayDraw)) { CHECK(a.sac_source_id == 12); }
    CHECK(PlanModeActs(TurnSolver::EnumerateMainPlans(s, false), Action::AbilityMode::PayDraw).empty());
}

TEST_CASE("W1-1 F: duel end-step draw-go -- one aggregate option per N (Azami taps, then Trisk), capped by library")
{
    GameState own = DFresh(10), X = DFresh(0);
    DOurs(own, X, kAzami, 1);
    DOurs(own, X, kVed, 2);
    DOurs(own, X, kTrisk, 3);
    for (int k = 0; k < 4; ++k) { DOurs(own, X, "Island", 10 + k); }
    CHECK((opresp::Windows(own) & duelhook::WindowBit(duelhook::Window::EndStep)) != 0u);
    const std::vector<duelresp::Option> m = DMenuAt(X, own, duelhook::Window::EndStep);
    // Three Wizards (Azami, the AEthermage, Trisk) + one {3}{U} activation from four Islands: N = 1..4.
    const std::string az = std::string(kAzami) + ": tap ";
    CHECK(DCount(m, az) == 4);
    CHECK(DLabelled(m, az + "1 Wizard -- draw 1") != nullptr);
    CHECK(DLabelled(m, az + "3 Wizards -- draw 3") != nullptr);
    const duelresp::Option* four = DLabelled(m, az + "3 Wizards + Triskaidekaphile x1 -- draw 4");
    REQUIRE(four != nullptr);
    CHECK(four->answerable);
    GameState g = own;
    four->pay(g);
    CHECK(g.players[0].hand.size() == 4);
    CHECK(TappedCount(g, kAzami) == 1);
    CHECK(TappedCount(g, kVed) == 1);
    CHECK(TappedCount(g, kTrisk) == 1);
    CHECK(TappedCount(g, "Island") == 4);
    // The library caps N (a draw from an empty library loses at once).
    GameState small = DFresh(2), X2 = DFresh(0);
    DOurs(small, X2, kAzami, 1);
    DOurs(small, X2, kVed, 2);
    DOurs(small, X2, kTrisk, 3);
    CHECK(DCount(DMenuAt(X2, small, duelhook::Window::EndStep), az) == 2);
    // Only at the end step.
    CHECK(DLabelled(DMenuAt(X, own, duelhook::Window::AfterBlockers), az) == nullptr);
}
