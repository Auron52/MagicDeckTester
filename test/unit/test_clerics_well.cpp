// Well of Lost Dreams (Clerics D, 2026-12-02): "Whenever you gain life, you may pay {X}, where X is less than or equal
// to the amount of life you gained. If you do, draw X cards." (lifegain_may_pay_draw)
//   1. cards.json;
//   2. the resolver: a pinned main-phase X draws and pays X; unpinned declines; the budget carries inside one
//      resolution group (Warden + Attendant + Champion); a budget above the pool pays what the pool pays, no carry;
//   3. the enumeration: base (decline) + one variant per X = 1..cap at the group's first event; the idle pass stays;
//   4. lockstep: the rollout (ApplyPlan) and the executor (AIEngine::TakeTurn) draw / pay / gain the same;
//   5. Prophet's +10 with 4 lands open: X = 1..4 on the trailing activation's group;
//   6. combat: the combat pin draws (count fold over the lifelink events), cards_drawn_in_combat opens the Clerics
//      restricted main 2 (and the lever closes it); the combat fan offers 1..mana on a lifelink board;
//   7. Cavern of Souls pays X only as {C}; Glowrider does not tax the trigger;
//   8. a projection (WellDrawSuppressScope) consumes no ordinal and draws nothing;
//   9. the playout spare policy pays the largest X and leaves the rest of the line payable;
//  10. human play: the x_value prompt (target 6), max = min(gain, affordable), only when {1} is payable.
#include <set>
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameLogger.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace
{
const char* const kWell = "Well of Lost Dreams";

const CardDefinition& WDef(const std::string& name)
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

const ClericsProvider& WClerics()
{
    static const ClericsProvider p;
    return p;
}

struct WArm
{
    heurarm::Slot slot;
    WArm(heurarm::Slot s, int v) : slot(s) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~WArm() { heurarm::t_arm[slot] = -1; }
};

int WPut(GameState& s, const std::string& name, int number, bool sick = false, bool tapped = false)
{
    Permanent p;
    p.card = WDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = 0;
    p.entered_this_turn = sick;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

void WHand(GameState& s, const std::string& name, int number)
{
    Card c = WDef(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

// A main-1 board: `plains` untapped Plains, a Well, a library of Plains (drawn cards are inert: the land drop is used).
GameState WBoard(int plains, bool well = true)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.game_seed           = 5151;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.m_provider          = &WClerics();
    int n = 100;
    for (int k = 0; k < plains; ++k) { WPut(s, "Plains", ++n); }
    if (well) { WPut(s, kWell, 60); }
    for (int k = 0; k < 20; ++k)
    {
        Card c = WDef("Plains").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

int Untapped(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && !p.tapped && p.card.m_name.str() == name) { ++n; } }
    return n;
}

void WResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState WExecutor(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, WResolveAll);
    return exec;
}

std::size_t WPinSlot(const TurnSolver::Plan& p, int& x)
{
    x = 0;
    for (std::size_t k = 0; k < p.mihail_pay_choice.bits.size(); ++k)
    { if (p.mihail_pay_choice.Amount(k) > 0) { x = p.mihail_pay_choice.Amount(k); return k; } }
    return static_cast<std::size_t>(-1);
}

bool OnlyCasts(const TurnSolver::Plan& p, const std::string& name)
{
    return p.actions.size() == 1 && p.actions[0].kind == Action::Kind::CastFromHand && p.actions[0].card_name.str() == name;
}

struct WXChooser
{
    XValueChooser fn;
    XValueChooser* saved;
    int calls = 0, target = -1, max_x = -1, dflt = -1, gained = -1;
    explicit WXChooser(int answer) : saved(g_play_x_value_chooser)
    {
        fn = [this, answer](const GameState&, int, const std::string&, int t, int mx, int d, int l)
        { ++calls; target = t; max_x = mx; dflt = d; gained = l; return answer; };
        g_play_x_value_chooser = &fn;
    }
    ~WXChooser() { g_play_x_value_chooser = saved; }
};
}   // namespace

TEST_CASE("Well of Lost Dreams: cards.json")
{
    const CardDefinition& d = WDef(kWell);
    CHECK(d.card.HasType(CardType::Artifact));
    CHECK_FALSE(d.card.IsCreature());
    CHECK(d.card.m_mana_cost.ManaValue() == 4);
    CHECK(d.params.lifegain_may_pay_draw);
}

TEST_CASE("Well of Lost Dreams: a pinned X draws and pays X; unpinned declines; one ordinal per event")
{
    for (int x : { 0, 1, 2, 3 })
    {
        GameState s = WBoard(4);
        if (x > 0) { s.scripted_mihail_pay_choice.Pin(1); s.scripted_mihail_pay_choice.bits[0] = static_cast<std::uint8_t>(x); }
        const std::size_t hand0 = s.players[0].hand.size();
        GainLife(s, 0, 3);
        CHECK(s.players[0].life == gamesetup::StartingLife() + 3);
        CHECK(s.players[0].hand.size() == hand0 + static_cast<std::size_t>(x));
        CHECK(Untapped(s, "Plains") == 4 - x);
        CHECK(s.scripted_mihail_trigger_ordinal == 1);
        CHECK(s.lifegain_draw_carry == 0);
    }
    // X is capped by the life gained (gain 2, pin 5 -> 2; the gain-capped 3 carries to the next event).
    GameState s = WBoard(6);
    s.scripted_mihail_pay_choice.Pin(1);
    s.scripted_mihail_pay_choice.bits[0] = 5;
    GainLife(s, 0, 2);
    CHECK(s.players[0].hand.size() == 2);
    CHECK(s.lifegain_draw_carry == 3);
    GainLife(s, 0, 1);   // the group's next event pays 1 out of the carry
    CHECK(s.players[0].hand.size() == 3);
    CHECK(s.lifegain_draw_carry == 2);
    // A budget the pool cannot pay pays what it can, and nothing carries.
    GameState t = WBoard(2);
    t.scripted_mihail_pay_choice.Pin(1);
    t.scripted_mihail_pay_choice.bits[0] = 4;
    GainLife(t, 0, 10);
    CHECK(t.players[0].hand.size() == 2);
    CHECK(Untapped(t, "Plains") == 0);
    CHECK(t.lifegain_draw_carry == 0);
    // No Well: nothing, no ordinal.
    GameState u = WBoard(2, /*well=*/false);
    u.scripted_mihail_pay_choice.Pin(1);
    u.scripted_mihail_pay_choice.bits[0] = 1;
    GainLife(u, 0, 3);
    CHECK(u.players[0].hand.empty());
    CHECK(u.scripted_mihail_trigger_ordinal == 0);
}

TEST_CASE("Well of Lost Dreams: Warden + Attendant + Champion -- one group of three events; the base declines; X = 1..3 pinned")
{
    GameState s = WBoard(4);
    WPut(s, "Soul Warden", 40);
    WPut(s, "Soul's Attendant", 41);
    WPut(s, "Auriok Champion", 42);
    WHand(s, "Mother of Runes", 30);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    bool base = false, idle = false;
    std::vector<int> xs;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.empty() && !p.mihail_pay_choice.IsPinned() && p.well_combat_pay < 0) { idle = true; }
        if (!OnlyCasts(p, "Mother of Runes")) { continue; }
        if (!p.mihail_pay_choice.IsPinned()) { base = true; continue; }
        int x = 0;
        const std::size_t k = WPinSlot(p, x);
        CHECK(k == 0);
        xs.push_back(x);
    }
    CHECK(base);
    // "Do nothing more" is still offered: the land drop is spent, so the enumeration holds no pass and every search
    // host appends IdlePassWithAxes (IdlePassMissing); element 0 is apply-empty.
    if (!idle)
    {
        const std::vector<TurnSolver::Plan> pass = TurnSolver::IdlePassWithAxes(s);
        REQUIRE_FALSE(pass.empty());
        idle = pass.front().actions.empty() && !pass.front().mihail_pay_choice.IsPinned() && pass.front().well_combat_pay < 0;
    }
    CHECK(idle);
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    CHECK(xs == std::vector<int>{ 1, 2, 3 });   // 3 Plains left after the {W}; three events of 1
    // Lockstep: every variant draws / pays / gains the same in the rollout and the executor.
    for (const TurnSolver::Plan& p : plans)
    {
        if (!OnlyCasts(p, "Mother of Runes")) { continue; }
        int x = 0;
        if (p.mihail_pay_choice.IsPinned()) { WPinSlot(p, x); }
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        const GameState exec = WExecutor(s, p);
        for (const GameState* g : { static_cast<const GameState*>(&roll), &exec })
        {
            INFO("world " << (g == &roll ? "rollout" : "executor") << " x=" << x);
            CHECK(g->players[0].life == gamesetup::StartingLife() + 3);
            CHECK(g->players[0].hand.size() == static_cast<std::size_t>(x));
            CHECK(Untapped(*g, "Plains") == 3 - x);
        }
    }
}

TEST_CASE("Well of Lost Dreams: the groups are OBSERVED -- two casts, two groups, every variant pays exactly its X")
{
    // The fan reads each base plan's Well ordinals off a probe apply (g_well_probe), so every group start is a real
    // event of the stream the executor and the rollout walk: no payment is left unaddressed by a mispredicted start.
    GameState s = WBoard(4);
    WPut(s, "Soul Warden", 40);
    WPut(s, "Soul's Attendant", 41);
    WHand(s, "Mother of Runes", 30);
    WHand(s, "Soul Warden", 31);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<std::size_t> two_cast_slots;
    int checked = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        if (!p.mihail_pay_choice.IsPinned() || p.well_combat_pay >= 0) { continue; }
        int x = 0;
        const std::size_t k = WPinSlot(p, x);
        REQUIRE(k != static_cast<std::size_t>(-1));
        std::size_t casts = 0;
        for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { ++casts; } }
        if (casts == 2) { two_cast_slots.insert(k); }
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        INFO("slot " << k << " x " << x << " casts " << casts);
        CHECK(roll.players[0].hand.size() + casts == 2 + static_cast<std::size_t>(x));   // drew exactly X
        ++checked;
    }
    CHECK(checked > 0);
    // Both casts' cascades (two events each: Warden + Attendant) are addressable: slots 0 and 2.
    CHECK(two_cast_slots == std::set<std::size_t>{ 0, 2 });
}

TEST_CASE("Well of Lost Dreams: Prophet's +10 with four lands open -- X = 1..4 on the activation's group")
{
    GameState s = WBoard(4);
    WPut(s, "Ancestor's Prophet", 50);
    for (int k = 0; k < 4; ++k) { WPut(s, "Soul Warden", 40 + k); }
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::vector<int> xs;
    const TurnSolver::Plan* paid2 = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1 || p.actions[0].kind != Action::Kind::ActivatePermAbility
            || p.actions[0].ability_mode != Action::AbilityMode::TapSubtypeLifegain) { continue; }
        if (!p.mihail_pay_choice.IsPinned()) { continue; }
        int x = 0;
        CHECK(WPinSlot(p, x) == 0);
        xs.push_back(x);
        if (x == 2) { paid2 = &p; }
    }
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    CHECK(xs == std::vector<int>{ 1, 2, 3, 4 });
    REQUIRE(paid2 != nullptr);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, *paid2) & (1 << 10)) != 0);   // the site-10 route
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *paid2, true);
    CHECK(roll.players[0].life == gamesetup::StartingLife() + 10);
    CHECK(roll.players[0].hand.size() == 2);
    CHECK(Untapped(roll, "Plains") == 2);
}

TEST_CASE("Well of Lost Dreams: combat -- the combat pin draws (count fold), opens the Clerics main 2; the lever closes it")
{
    GameState s = WBoard(4);
    s.scripted_well_combat_pay = 3;
    {
        LifegainCombatScope _c;
        GainLife(s, 0, 1);   // Speaker's lifelink
        GainLife(s, 0, 9);   // Ormendahl's
    }
    CHECK(s.players[0].hand.size() == 3);
    CHECK(s.cards_drawn_in_combat == 3);
    CHECK(s.well_combat_paid == 3);
    CHECK(s.scripted_mihail_trigger_ordinal == 0);   // the main stream is untouched in combat
    s.phase = Phase::PostCombatMain;
    CHECK(WClerics().RestrictedSecondMainLive(s));
    Action cast;
    cast.kind = Action::Kind::CastFromHand;
    cast.card_name = InternedName("Soul Warden");
    CHECK(WClerics().RestrictedSecondMainAdmits(s, cast));
    {
        WArm off(heurarm::CLERICS_WELL_M2, 0);
        CHECK_FALSE(WClerics().RestrictedSecondMainLive(s));
        CHECK_FALSE(WClerics().RestrictedSecondMainAdmits(s, cast));
    }
    // Unpinned in combat: decline.
    GameState t = WBoard(4);
    {
        LifegainCombatScope _c;
        GainLife(t, 0, 4);
    }
    CHECK(t.players[0].hand.empty());
    CHECK(t.cards_drawn_in_combat == 0);
}

TEST_CASE("Well of Lost Dreams: the combat fan offers X = 1..mana on a lifelink board, the idle pass included")
{
    GameState s = WBoard(3);
    WPut(s, "Speaker of the Heavens", 20);   // 1/1 vigilance lifelink
    std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::vector<TurnSolver::Plan> pass = TurnSolver::IdlePassWithAxes(s);   // the host's appended pass + axes
    plans.insert(plans.end(), pass.begin(), pass.end());
    std::vector<int> idle_x;
    bool idle_base = false;
    for (const TurnSolver::Plan& p : plans)
    {
        if (!p.actions.empty() || p.mihail_pay_choice.IsPinned()) { continue; }
        if (p.well_combat_pay < 0) { idle_base = true; } else { idle_x.push_back(p.well_combat_pay); }
    }
    std::sort(idle_x.begin(), idle_x.end());
    idle_x.erase(std::unique(idle_x.begin(), idle_x.end()), idle_x.end());
    CHECK(idle_base);
    CHECK(idle_x == std::vector<int>{ 1, 2, 3 });
}

TEST_CASE("Well of Lost Dreams: Cavern pays X only as {C}; Glowrider does not tax the trigger")
{
    GameState s = WBoard(0);
    WPut(s, "Cavern of Souls", 70);
    CHECK(WellMaxAffordableX(s, 5) == 1);
    WPut(s, "Glowrider", 71);
    s.scripted_mihail_pay_choice.Pin(1);
    s.scripted_mihail_pay_choice.bits[0] = 1;
    GainLife(s, 0, 2);
    CHECK(s.players[0].hand.size() == 1);   // {1}, untaxed: the Cavern's {C} paid it
    CHECK(Untapped(s, "Cavern of Souls") == 0);
}

TEST_CASE("Well of Lost Dreams: a projection (WellDrawSuppressScope) consumes no ordinal and draws nothing")
{
    GameState s = WBoard(3);
    s.scripted_mihail_pay_choice.Pin(1);
    s.scripted_mihail_pay_choice.bits[0] = 2;
    {
        WellDrawSuppressScope _p;
        GainLife(s, 0, 3);
    }
    CHECK(s.players[0].hand.empty());
    CHECK(s.scripted_mihail_trigger_ordinal == 0);
    GainLife(s, 0, 3);   // the real event still finds its slot
    CHECK(s.players[0].hand.size() == 2);
}

TEST_CASE("Well of Lost Dreams: the playout spare policy pays the largest X that keeps the rest of the line payable")
{
    GameState s = WBoard(4);
    s.scripted_mihail_pay_choice.SetPaySpare(/*pre_combat=*/false, ManaCost{});
    GainLife(s, 0, 3);
    CHECK(s.players[0].hand.size() == 3);   // nothing else to spend on: draw the most the gain allows
    GameState t = WBoard(4);
    t.scripted_mihail_pay_choice.SetPaySpare(false, ManaCost{});
    ManaCost owed;
    owed.generic = 2;
    g_line_unpaid_cost = owed;   // the line still owes {2}
    GainLife(t, 0, 3);
    g_line_unpaid_cost = ManaCost{};
    CHECK(t.players[0].hand.size() == 2);
    CHECK(Untapped(t, "Plains") == 2);
}

TEST_CASE("Well of Lost Dreams: human play -- the x_value prompt (target 6), max = min(gain, affordable), only when {1} is payable")
{
    {
        WXChooser ch(2);
        GameState s = WBoard(3);
        GainLife(s, 0, 5);
        CHECK(ch.calls == 1);
        CHECK(ch.target == 6);
        CHECK(ch.max_x == 3);
        CHECK(ch.gained == 5);
        CHECK(ch.dflt == 0);
        CHECK(s.players[0].hand.size() == 2);
    }
    {
        WXChooser ch(1);
        GameState s = WBoard(0);
        GainLife(s, 0, 5);
        CHECK(ch.calls == 0);   // nothing payable: not asked
        CHECK(s.players[0].hand.empty());
    }
}
