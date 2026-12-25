// Two mana-payment completeness holes found by the NivMizzetCombo claude-play sweep (2026-10-18) and
// reproduced by adversarial verifiers. Each made a LEGAL line unreachable at any budget:
//
//   1. MTG_PREPAY_FLOAT_POOL -- a floated sac-for-mana disabled the whole-turn prepay. Both apply worlds
//      crack a plan's SacForMana in their pre-pass, BEFORE BatchPrepayMainCasts, and the prepay declined
//      on any float (PP_FLOAT_NZ), so the casts fell to the per-cast greedy. s71009 T4: with Generator
//      Servant's {C}{C} floating, Niv-Mizzet, the Firemind took Spirebluff Canal's {R} and the Bluffs'
//      {R}{R}, and Curiosity's {U} had no source. The joint solve now starts from the float.
//   2. MTG_RAMP_FEED_ROUTE -- the scarcity greedy never routes through a ramp filter, and the backtracker
//      only runs when the greedy FAILS. s71005 T3: Island + Sulfur Falls + Ferrous Lake, {Izzet Signet,
//      Generator Servant}: the Signet was paid Island + Falls (a success), stranding the Lake, and the
//      Servant was dropped. The shared payer now re-pays such a cast with the last feeder routed through
//      the filter when only that leaves the rest of the line payable.
//
// Every case runs BOTH worlds -- the rollout (TurnSolver::ApplyPlan) and the executor (AIEngine::TakeTurn
// through the committed-plan seam) -- and pins the lever-OFF arm to the hole it closes (a heurarm override,
// so the test never depends on the environment). A guard case pins the route's look-ahead: a rock cast
// THIS payment that can feed the ramp filter itself means the plain greedy was right and nothing reroutes.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/AIEngine.h"
#include "ai/HeuristicArm.h"
#include "ai/LinePayProbe.h"   // linepay::LiveForce: the native payer's hole, pinned with the line payer off
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{

void EnsureCardsNp()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefNp(const std::string& name)
{
    EnsureCardsNp();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Permanent& PutNp(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card              = DefNp(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

void HandNp(GameState& s, const std::string& name, int number)
{
    Card c = DefNp(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

GameState FreshNp(int turn)
{
    EnsureCardsNp();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.game_seed           = 7100;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;     // the turn's land is already down (on the board below)
    for (int k = 0; k < 8; ++k)
    {
        Card c = DefNp("Lightning Bolt").card;   // inert filler: nothing drawn mid-test is castable here
        c.m_number = 200 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

const Permanent* FindNp(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool InHandNp(const GameState& s, int number)
{
    for (const Card& c : s.players[0].hand) { if (c.m_number == number) { return true; } }
    return false;
}

void ResolveStackNp(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState RunExecutorNp(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, ResolveStackNp);
    return exec;
}

int CastCountNp(const TurnSolver::Plan& p)
{
    int n = 0;
    for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { ++n; } }
    return n;
}

// The first enumerated plan that plays no land, cracks `sac_src` (0: cracks nothing) and casts exactly
// `casts`, in that VECTOR order when `ordered`. Points INTO `plans`.
const TurnSolver::Plan* FindPlanNp(const std::vector<TurnSolver::Plan>& plans, int sac_src,
                                   const std::vector<std::string>& casts, bool ordered)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (!p.land_to_play.empty()) { continue; }
        bool sac = false, other_sac = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::SacForMana) { continue; }
            (a.sac_source_id == sac_src ? sac : other_sac) = true;
        }
        if (other_sac || sac != (sac_src != 0)) { continue; }
        if (CastCountNp(p) != static_cast<int>(casts.size())) { continue; }
        std::vector<std::string> seen;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand) { seen.push_back(a.card_name.str()); } }
        bool match = true;
        if (ordered) { match = seen == casts; }
        else
        {
            for (const std::string& n : casts)
            {
                bool f = false;
                for (const std::string& x : seen) { if (x == n) { f = true; break; } }
                if (!f) { match = false; break; }
            }
        }
        if (match) { return &p; }
    }
    return nullptr;
}
const TurnSolver::Plan* FindPlanNp(std::vector<TurnSolver::Plan>&&, int, const std::vector<std::string>&, bool) = delete;

std::string WorldNp(const GameState* g, const GameState* roll)
{ return std::string(g == roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"); }

// Force one heurarm lever for the scope (the batch runner's per-job override), restoring the default.
struct ArmNp
{
    ArmNp(heurarm::Slot s, bool on) { heurarm::t_arm[static_cast<int>(s)] = on ? 1 : 0; }
    ~ArmNp() { heurarm::Clear(); }
};

// ---- hole 1: s71009 T4 ----------------------------------------------------------------------------------
// Spirebluff Canal (U/R), Island, Saprazzan Skerry (two counters, {U}{U}), Sol Ring, this turn's Cascade
// Bluffs, and an untapped Generator Servant; hand Niv-Mizzet, the Firemind ({2}{U}{U}{R}{R}) and Curiosity
// ({U}). Legal: the Servant's {C}{C} pay Niv's {2} (one tagged -> haste), Skerry {U}{U}, the Bluffs fed by
// the Island {R}{R}; Curiosity takes the Canal's {U}. Sol Ring stays up.
GameState Board71009()
{
    GameState s = FreshNp(4);
    PutNp(s, "Spirebluff Canal", 54);
    PutNp(s, "Island", 18);
    Permanent& sk = PutNp(s, "Saprazzan Skerry", 49);
    sk.counters.Add(Counter::Type::Depletion, 2);
    PutNp(s, "Sol Ring", 51);
    PutNp(s, "Cascade Bluffs", 5);
    PutNp(s, "Generator Servant", 12);
    HandNp(s, "Niv-Mizzet, the Firemind", 33);
    HandNp(s, "Curiosity", 8);
    return s;
}

}   // namespace

TEST_CASE("Niv payment hole 1: a floated Generator Servant no longer disables the joint prepay (s71009 T4), both worlds")
{
    const GameState s = Board71009();
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* p = FindPlanNp(plans, 12, { "Niv-Mizzet, the Firemind", "Curiosity" }, false);
    REQUIRE(p != nullptr);

    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *p, true);
    const GameState exec = RunExecutorNp(s, *p);
    for (const GameState* g : { static_cast<const GameState*>(&roll), &exec })
    {
        INFO("world: " << WorldNp(g, &roll));
        const Permanent* niv = FindNp(*g, 33);
        REQUIRE(niv != nullptr);                     // Niv resolved...
        CHECK(niv->temp_haste);                      // ...hasty: a tagged {C} paid its {2}
        const Permanent* cur = FindNp(*g, 8);
        REQUIRE(cur != nullptr);                     // ...and Curiosity resolved -- the line the decline dropped
        CHECK(cur->aura_attached_to == 33);
        CHECK_FALSE(InHandNp(*g, 8));
        CHECK(FindNp(*g, 12) == nullptr);            // the Servant was sacrificed for the {C}{C}
    }

    // Lever OFF: the PP_FLOAT_NZ decline, and the per-cast greedy strands Curiosity's {U} (the hole). The line-keep
    // rung's multi-source gate (MTG_LINE_KEEP_CRIT_MULTI) catches this strand on its own (block below), and so does
    // its filter-land test (MTG_LINE_KEEP_CRIT_FILTER: the Bluffs' colours need a feed), so both are pinned off here
    // too: this block shows the hole the prepay lever closes.
    {
        ArmNp off(heurarm::PREPAY_FLOAT_POOL, false);
        ArmNp multi_off(heurarm::LINE_KEEP_CRIT_MULTI, false);
        ArmNp filter_off(heurarm::LINE_KEEP_CRIT_FILTER, false);
        linepay::LiveForce lp_off(0);   // the line payer (default ON) closes it a fourth way: the native hole, pinned
        GameState r0 = s;
        TurnSolver::ApplyPlan(r0, *p, true);
        const GameState e0 = RunExecutorNp(s, *p);
        for (const GameState* g : { static_cast<const GameState*>(&r0), &e0 })
        {
            INFO("lever OFF, world: " << WorldNp(g, &r0));
            CHECK(FindNp(*g, 33) != nullptr);
            CHECK(FindNp(*g, 8) == nullptr);
            CHECK(InHandNp(*g, 8));
        }
    }
    // Prepay lever OFF, MTG_LINE_KEEP_CRIT_MULTI ON (its default): Niv's four non-{U} pips can take Saprazzan Skerry
    // + Cascade Bluffs (2 + 2 of the board's 6 {U}), leaving 2 for the 3 the line owes, so the gate passes; the exact
    // judge sees the greedy's strand and the hold-out keeps Curiosity's {U}. Both worlds cast both spells.
    {
        ArmNp off(heurarm::PREPAY_FLOAT_POOL, false);
        ArmNp multi_on(heurarm::LINE_KEEP_CRIT_MULTI, true);
        GameState r1 = s;
        TurnSolver::ApplyPlan(r1, *p, true);
        const GameState e1 = RunExecutorNp(s, *p);
        for (const GameState* g : { static_cast<const GameState*>(&r1), &e1 })
        {
            INFO("prepay OFF, multi ON, world: " << WorldNp(g, &r1));
            CHECK(FindNp(*g, 33) != nullptr);
            CHECK(FindNp(*g, 8) != nullptr);
            CHECK_FALSE(InHandNp(*g, 8));
        }
    }
    // Prepay lever OFF, MULTI OFF, MTG_LINE_KEEP_CRIT_FILTER ON: without the Bluffs (whose colours need a feed) the
    // unconditional {U} are Skerry's two, the Canal and the Island, and Niv's four non-{U} pips can take all four, so the
    // filter test passes the payment to the exact judge on its own, which keeps Curiosity's {U}. Both worlds cast both.
    {
        ArmNp off(heurarm::PREPAY_FLOAT_POOL, false);
        ArmNp multi_off(heurarm::LINE_KEEP_CRIT_MULTI, false);
        ArmNp filter_on(heurarm::LINE_KEEP_CRIT_FILTER, true);
        GameState r2 = s;
        TurnSolver::ApplyPlan(r2, *p, true);
        const GameState e2 = RunExecutorNp(s, *p);
        for (const GameState* g : { static_cast<const GameState*>(&r2), &e2 })
        {
            INFO("prepay OFF, multi OFF, filter ON, world: " << WorldNp(g, &r2));
            CHECK(FindNp(*g, 33) != nullptr);
            CHECK(FindNp(*g, 8) != nullptr);
            CHECK_FALSE(InHandNp(*g, 8));
        }
    }
}

TEST_CASE("Niv payment hole 1: the counted float keeps Generator Servant's haste tag as {C} in the pre-load")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/standdown-report.md).
    linepay::LiveForce rung_pin(0);
    // Prepay directly: the pre-load must leave the tagged {C} AS {C} (not laundered into the generic
    // `wild`), so TakeHasteFloatForCreatureSpell still finds a tagged unit when Niv is cast.
    GameState s = Board71009();
    ApplySacForMana(s, 0, 12, "C", 2);
    REQUIRE(HasteFloatUnits(s) == 2);
    std::vector<Action> acts;
    for (const char* nm : { "Niv-Mizzet, the Firemind", "Curiosity" })
    {
        Action a;
        a.kind      = Action::Kind::CastFromHand;
        a.card_name = nm;
        a.def       = &DefNp(nm);
        a.cost      = DefNp(nm).card.m_mana_cost;
        acts.push_back(a);
    }
    REQUIRE(TurnSolver::BatchPrepayMainCasts(s, acts));
    CHECK(s.floating_mana.Total() >= 7);             // {2}{U}{U}{R}{R} + {U}, nothing lost
    CHECK(s.floating_mana.blue >= 3);
    CHECK(s.floating_mana.red  >= 2);
    CHECK(HasteFloatUnits(s) >= 1);                  // the creature spell can still take one
    ManaCost niv = DefNp("Niv-Mizzet, the Firemind").card.m_mana_cost;
    CHECK(TakeHasteFloatForCreatureSpell(s, niv));
}

TEST_CASE("Niv payment hole 2: Izzet Signet's {2} routes the last feeder through Ferrous Lake (s71005 T3), both worlds")
{
    // Island + Sulfur Falls + this turn's Ferrous Lake ("{1}, {T}: Add {U}{R}"), hand Izzet Signet then
    // Generator Servant. Legal: Island feeds the Lake ({U}{R} pays the Signet); Falls feeds the Signet
    // ({U}{R} pays the Servant's {1}{R}). The greedy paid the Signet Island + Falls and dropped the Servant.
    GameState s = FreshNp(3);
    PutNp(s, "Island", 18);
    PutNp(s, "Sulfur Falls", 56);
    PutNp(s, "Ferrous Lake", 11);
    HandNp(s, "Izzet Signet", 24);
    HandNp(s, "Generator Servant", 12);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* p = FindPlanNp(plans, 0, { "Izzet Signet", "Generator Servant" }, true);
    if (p == nullptr) { p = FindPlanNp(plans, 0, { "Izzet Signet", "Generator Servant" }, false); }
    REQUIRE(p != nullptr);

    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *p, true);
    const GameState exec = RunExecutorNp(s, *p);
    for (const GameState* g : { static_cast<const GameState*>(&roll), &exec })
    {
        INFO("world: " << WorldNp(g, &roll));
        REQUIRE(FindNp(*g, 24) != nullptr);          // the Signet resolved...
        REQUIRE(FindNp(*g, 12) != nullptr);          // ...and the Servant, which the strand dropped
        CHECK_FALSE(InHandNp(*g, 12));
        CHECK(FindNp(*g, 11)->tapped);               // the Lake was fed
        CHECK(FindNp(*g, 24)->tapped);               // and the Signet
        CHECK(FindNp(*g, 18)->tapped);
        CHECK(FindNp(*g, 56)->tapped);
    }

    // MTG_LINE_KEEP_ROCK alone (the feed route off) also keeps the Servant: the line casts a rock, so the line-keep rung
    // judges the rest with the Signet on the board and repairs the Signet's payment.
    {
        ArmNp off(heurarm::RAMP_FEED_ROUTE, false);
        ArmNp rock(heurarm::LINE_KEEP_ROCK, true);
        GameState r1 = s;
        TurnSolver::ApplyPlan(r1, *p, true);
        const GameState e1 = RunExecutorNp(s, *p);
        for (const GameState* g : { static_cast<const GameState*>(&r1), &e1 })
        {
            INFO("feed route OFF, rock keep ON, world: " << WorldNp(g, &r1));
            CHECK(FindNp(*g, 24) != nullptr);
            CHECK(FindNp(*g, 12) != nullptr);
            CHECK_FALSE(InHandNp(*g, 12));
            CHECK(FindNp(*g, 11)->tapped);
        }
    }
    // MTG_LINE_KEEP_SEQ_WALK alone (feed route and rock keep off) keeps the Servant too: the line-keep rung's summed tests
    // refuse, the walk resolves the Signet being paid (LineSeqRestMakesMana counts the paid cast) and pays the Servant.
    {
        ArmNp off(heurarm::RAMP_FEED_ROUTE, false);
        ArmNp rock(heurarm::LINE_KEEP_ROCK, false);
        ArmNp walk(heurarm::LINE_KEEP_SEQ_WALK, true);
        GameState rw = s;
        TurnSolver::ApplyPlan(rw, *p, true);
        const GameState ew = RunExecutorNp(s, *p);
        for (const GameState* g : { static_cast<const GameState*>(&rw), &ew })
        {
            INFO("walk only, world: " << WorldNp(g, &rw));
            CHECK(FindNp(*g, 24) != nullptr);
            CHECK(FindNp(*g, 12) != nullptr);
            CHECK_FALSE(InHandNp(*g, 12));
        }
    }
    // Both levers OFF: the feed-blind greedy strands the Lake and the Servant stays in hand (the hole). MTG_LINE_KEEP_SEQ_WALK
    // closes it a third way (the in-order walk resolves the Signet being paid and its {U}{R} pays the Servant), so it is
    // pinned off here too.
    {
        ArmNp off(heurarm::RAMP_FEED_ROUTE, false);
        ArmNp rock(heurarm::LINE_KEEP_ROCK, false);
        ArmNp walk(heurarm::LINE_KEEP_SEQ_WALK, false);
        linepay::LiveForce lp_off(0);   // the line payer (default ON) closes it a fourth way: the native hole, pinned
        GameState r0 = s;
        TurnSolver::ApplyPlan(r0, *p, true);
        const GameState e0 = RunExecutorNp(s, *p);
        for (const GameState* g : { static_cast<const GameState*>(&r0), &e0 })
        {
            INFO("lever OFF, world: " << WorldNp(g, &r0));
            CHECK(FindNp(*g, 24) != nullptr);
            CHECK(FindNp(*g, 12) == nullptr);
            CHECK(InHandNp(*g, 12));
            CHECK_FALSE(FindNp(*g, 11)->tapped);     // the stranded Lake
        }
    }
}

TEST_CASE("Niv payment hole 2: a rock that can feed the ramp filter itself keeps the plain greedy (no reroute)")
{
    // Island + Ferrous Lake, hand Sol Ring then Malcolm, the Eyes ({U}{R}). The greedy's Island-for-Sol-Ring
    // is RIGHT: Sol Ring's {C} feeds the Lake for exactly {U}{R}. Routing the Island through the Lake
    // instead would float one of {U}/{R} beside {C}{C} and lose Malcolm -- the look-ahead must see the rock.
    GameState s = FreshNp(3);
    PutNp(s, "Island", 18);
    PutNp(s, "Ferrous Lake", 11);
    HandNp(s, "Sol Ring", 51);
    HandNp(s, "Malcolm, the Eyes", 70);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* p = FindPlanNp(plans, 0, { "Sol Ring", "Malcolm, the Eyes" }, true);
    if (p == nullptr) { p = FindPlanNp(plans, 0, { "Sol Ring", "Malcolm, the Eyes" }, false); }
    REQUIRE(p != nullptr);

    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *p, true);
    const GameState exec = RunExecutorNp(s, *p);
    for (const GameState* g : { static_cast<const GameState*>(&roll), &exec })
    {
        INFO("world: " << WorldNp(g, &roll));
        REQUIRE(FindNp(*g, 51) != nullptr);
        CHECK(FindNp(*g, 70) != nullptr);            // Malcolm resolved off Sol Ring -> Lake
        CHECK_FALSE(InHandNp(*g, 70));
    }
}

// ---- The any-colour filter feed route: Fluctuator mana-clean gate, seed 30003033 gi3033 T3 ----------------------------
// Glittering Massif ({R}/{W}) + Capital City #11 + a freshly drawn Capital City #9; a breakpoint continuation's
// line {Unearth {B}, Enlightened Tutor {W}}, paid cast by cast (the continuation cycles, so the whole-turn prepay
// declines). The greedy declines Unearth's {B} off the any-colour filter, and the backtracker's first covering set
// fed Capital City #9 with Massif -- the line's only {W} -- so the Tutor was dropped (APPLY-DROP, 552 of the gate's
// 591). The shared payer now holds Massif out of Unearth's payment: #11's free {C} feeds #9.
TEST_CASE("Any-colour filter feed: Capital City feeds Capital City and keeps Massif's {W} for the line (Fluctuator s30003033 T3)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/standdown-report.md).
    linepay::LiveForce rung_pin(0);
    GameState s = FreshNp(3);
    PutNp(s, "Glittering Massif", 34);
    PutNp(s, "Capital City", 11);
    PutNp(s, "Capital City", 9);
    const ManaCost unearth = DefNp("Unearth").card.m_mana_cost;
    const ManaCost tutor   = DefNp("Enlightened Tutor").card.m_mana_cost;
    LineUnpaidCostScope _luc(AddManaCosts(unearth, tutor));
    {
        GameState g = s;
        REQUIRE(TapForCostShared(g, unearth, false, nullptr, true));
        CHECK_FALSE(FindNp(g, 34)->tapped);          // Massif kept for the Tutor
        CHECK(FindNp(g, 11)->tapped);
        CHECK(FindNp(g, 9)->tapped);
        CHECK(TapForCostShared(g, tutor, false, nullptr, true));   // ...and the rest of the line pays
    }
    // Before the route, the backtracker's first covering set fed the filter with Massif and the Tutor had no {W}.
}

TEST_CASE("Any-colour filter feed: a line the greedy's payment still pays keeps the greedy's payment")
{
    // Same board, but the line owes only a generic {1} after Unearth: #11's {C} pays it whichever source fed #9,
    // so nothing re-routes: the payment taps exactly what it taps when the line owes nothing after Unearth (the
    // route's own early exit, so the greedy's payment).
    GameState s = FreshNp(3);
    PutNp(s, "Glittering Massif", 34);
    PutNp(s, "Capital City", 11);
    PutNp(s, "Capital City", 9);
    const ManaCost unearth = DefNp("Unearth").card.m_mana_cost;
    ManaCost one;
    one.generic = 1;
    GameState on = s;
    {
        LineUnpaidCostScope _luc(AddManaCosts(unearth, one));
        REQUIRE(TapForCostShared(on, unearth, false, nullptr, true));
    }
    GameState off = s;
    {
        LineUnpaidCostScope _luc(unearth);
        REQUIRE(TapForCostShared(off, unearth, false, nullptr, true));
    }
    for (int n : { 34, 11, 9 }) { CHECK(FindNp(on, n)->tapped == FindNp(off, n)->tapped); }
    CHECK(TapForCostShared(on, one, false, nullptr, true));
}
