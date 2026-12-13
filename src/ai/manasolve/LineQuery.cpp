// THE MANA-SOLVER SPIKE'S QUERY INTERFACE: registry, the DO NOTHING check, and LineQueryFromPlan.
// See LineQuery.h and docs/design/unified-mana-payment-solver.md §9.1 (H1). Reporting only: no play reads it.
#include "LineQuery.h"
#include "Certificate.h"
#include "Play.h"
#include "ResourceSolver.h"

#include "../DecisionProviders.h"   // ResolveProvider (CastEnablerFirst / CastOrderRank)
#include "../EngineFlags.h"         // GarthOrderedEnabled
#include "../ManaPayment.h"         // CastOrderLess, ApplyDeckCastArrangement, ... (the shared cast-order helpers)
#include "../../cards/CardDatabase.h"
#include "../../core/EnvFlags.h"
#include "../../core/SpellEffects.h" // EffectiveCyclingCostFor

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>

namespace manasolve
{

void RegisterBuiltinSolvers();   // SolverList.cpp

const char* KindName(Verdict::Kind k)
{
    switch (k)
    {
        case Verdict::Payable:   return "payable";
        case Verdict::Unpayable: return "unpayable";
        case Verdict::Unmodeled: return "unmodeled";
        case Verdict::Capped:    return "capped";
    }
    return "?";
}

// ---- registry ---------------------------------------------------------------------------------------

namespace
{
std::mutex& RegistryMutex() { static std::mutex m; return m; }
std::map<std::string, SolverFactory>& Registry() { static std::map<std::string, SolverFactory> r; return r; }

void EnsureBuiltins()
{
    static std::once_flag once;
    std::call_once(once, [] { RegisterBuiltinSolvers(); });
}

std::atomic<long long> g_do_nothing_violations{0};
}  // namespace

bool RegisterSolver(const std::string& name, SolverFactory factory)
{
    if (name.empty() || factory == nullptr) { return false; }
    std::lock_guard<std::mutex> lk(RegistryMutex());
    return Registry().emplace(name, factory).second;
}

std::vector<std::string> RegisteredSolverNames()
{
    EnsureBuiltins();
    std::lock_guard<std::mutex> lk(RegistryMutex());
    std::vector<std::string> out;
    for (const auto& kv : Registry()) { out.push_back(kv.first); }
    return out;
}

std::unique_ptr<IPaySolver> MakeSolver(const std::string& name)
{
    EnsureBuiltins();
    SolverFactory f = nullptr;
    {
        std::lock_guard<std::mutex> lk(RegistryMutex());
        auto it = Registry().find(name);
        if (it != Registry().end()) { f = it->second; }
    }
    return f != nullptr ? f() : nullptr;
}

const std::string& ShadowName()
{
    // VALUE-CARRYING flag (coding-conventions rule 3): the value is the solver's name, and "0" means off, so it is
    // read raw rather than through EnvOn (which would discard the name). DEFAULT OFF.
    static const std::string s = []
    {
        const char* e = EnvPath("MTG_MANA_SHADOW");
        return (e == nullptr || std::string(e) == "0") ? std::string() : std::string(e);
    }();
    return s;
}

bool ShadowOn() { return !ShadowName().empty(); }

IPaySolver* ShadowSolver()
{
    if (!ShadowOn()) { return nullptr; }
    thread_local std::unique_ptr<IPaySolver> t_solver;
    thread_local bool t_tried = false;
    if (!t_tried)
    {
        t_tried  = true;
        t_solver = MakeSolver(ShadowName());
        if (t_solver == nullptr)
        {
            static std::once_flag warned;
            std::call_once(warned, []
            {
                std::string names;
                for (const std::string& n : RegisteredSolverNames()) { names += (names.empty() ? "" : ", ") + n; }
                std::fprintf(stderr, "[mana-shadow] MTG_MANA_SHADOW=%s names no registered solver (known: %s); shadow off\n",
                             ShadowName().c_str(), names.c_str());
            });
        }
    }
    return t_solver.get();
}

Verdict SolveChecked(IPaySolver& s, const LineQuery& q)
{
    const auto t0 = std::chrono::steady_clock::now();
    Verdict v = s.Solve(q);
    v.stats.ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
    // DO NOTHING MORE (CLAUDE.md hard rule, §7): the idle pass is always payable, whatever the solver says.
    if (q.steps.empty() && v.kind != Verdict::Payable)
    {
        g_do_nothing_violations.fetch_add(1, std::memory_order_relaxed);
        v.kind      = Verdict::Payable;
        v.fail_step = -1;
        v.cert      = Certificate{};
    }
    return v;
}

long long DoNothingViolations() { return g_do_nothing_violations.load(std::memory_order_relaxed); }

// ---- the built-in "unmodeled" solver: the registry's smoke solver ---------------------------------------
// Payable for the empty line, Unmodeled for everything else. It lets the harness and its tests run end to end
// with no prototype linked, and is the floor every prototype's DO NOTHING test is compared with.
namespace
{
class UnmodeledSolver final : public IPaySolver
{
public:
    const char* Name() const override { return "unmodeled"; }
    Verdict Solve(const LineQuery& q) override
    {
        Verdict v;
        if (q.steps.empty()) { v.kind = Verdict::Payable; return v; }
        v.kind             = Verdict::Unmodeled;
        v.unmodeled_reason = "the unmodeled solver models nothing";
        return v;
    }
};
}  // namespace

std::unique_ptr<IPaySolver> MakeUnmodeledSolver() { return std::make_unique<UnmodeledSolver>(); }

// ---- LineQueryFromPlan ---------------------------------------------------------------------------------

namespace
{
const CardDefinition* DefOf(const Action& a)
{
    if (a.def != nullptr) { return a.def; }
    if (a.card_name.empty()) { return nullptr; }
    return CardDatabase::Instance().LookupInterned(a.card_name);
}

int ColourOfLetter(const std::string& s)
{
    if (s.size() != 1) { return -1; }
    switch (s[0])
    {
        case 'W': return static_cast<int>(Color::White);
        case 'U': return static_cast<int>(Color::Blue);
        case 'B': return static_cast<int>(Color::Black);
        case 'R': return static_cast<int>(Color::Red);
        case 'G': return static_cast<int>(Color::Green);
        case 'C': return static_cast<int>(Color::Colorless);
        default:  return -1;
    }
}

StepKind KindOf(const Action& a)
{
    using K = Action::Kind;
    switch (a.kind)
    {
        case K::CastFromHand:
        case K::CastFromGraveyard:
        case K::ActivateVial:      return StepKind::Cast;
        case K::PlayLand:          return StepKind::Land;
        case K::SacForMana:
        case K::BankManaTap:       return StepKind::ManaAction;
        case K::DigDraw:           return StepKind::Activation;
        case K::Suspend:
        case K::DiscardToLandsEdge:
        case K::ComboRoute:        return StepKind::Special;
        default:                   return StepKind::Activation;
    }
}

Step MakeStep(const GameState& state, const Action& a, int index)
{
    Step st;
    st.kind         = KindOf(a);
    st.action_index = index;
    st.action       = a;
    st.def          = DefOf(a);
    Pins& p         = st.pins;
    p.cost            = a.cost;
    if (a.kind == Action::Kind::DigDraw && !a.dig_sacrifice && st.def != nullptr
        && st.def->params.cycling_cost.has_value())
    { p.cost = EffectiveCyclingCostFor(state, *st.def); }
    p.aura_host       = a.enchant_target;
    p.kicked          = a.kicked;
    p.kick_count      = a.kick_count;
    p.phyrexian_life  = a.phyrexian_life;
    p.twobrid_colored = a.twobrid_colored;
    p.convoke_green   = a.convoke_green;
    p.convoke_other   = a.convoke_other;
    p.splice_count    = a.splice_count;
    p.replicate_count = a.replicate_count;
    p.source_id       = a.sac_source_id;
    p.victim_id       = a.sac_victim_id;
    p.sacrifice_land  = a.sacrifice_land;
    if (st.kind == StepKind::Land) { p.rad_mode = a.land_rad_mode; }
    if      (a.free_cast)      { p.alt = AltCost::FreeCast; }
    else if (a.evoke)          { p.alt = AltCost::Evoke; }
    else if (a.emerge)         { p.alt = AltCost::Emerge; }
    else if (a.bestow)         { p.alt = AltCost::Bestow; }
    else if (a.adventure)      { p.alt = AltCost::Adventure; }
    else if (a.awaken)         { p.alt = AltCost::Awaken; }
    else if (a.face_down != 0) { p.alt = AltCost::FaceDown; }
    else if (a.alt_cost)       { p.alt = AltCost::Generic; }
    if (!a.chosen_float_color.empty()) { p.chosen_colour = ColourOfLetter(a.chosen_float_color.str()); }
    // Action::chosen_x means different things per kind; split it into the pin it is.
    if (a.kind == Action::Kind::ActivateBlink || a.kind == Action::Kind::ActivateUntap)
    {
        p.activations = std::max(1, a.chosen_x);
    }
    else if (st.kind == StepKind::Cast && a.chosen_x != 0 && st.def != nullptr)
    {
        const CardParams& cp = st.def->params;
        if (st.def->card.m_mana_cost.has_x) { p.x = a.chosen_x; }
        else if (EtbColorChoiceIsNonSource(cp) && a.chosen_x >= 1)
        {
            p.etb_choice    = a.chosen_x;
            p.chosen_colour = a.chosen_x - 1;   // EtbChoiceCandidates: colour + 1
        }
        else { p.etb_choice = a.chosen_x; }     // a modal ETB (Trufflesnout) or another etb_kx pin
    }
    return st;
}

Step MakeLandStep(const TurnSolver::Plan& plan)
{
    Step st;
    st.kind              = StepKind::Land;
    st.action_index      = -1;
    st.action.kind       = Action::Kind::PlayLand;
    st.action.card_name  = plan.land_to_play;
    st.action.hand_index = -1;
    st.def               = CardDatabase::Instance().Lookup(plan.land_to_play);
    Pins& p              = st.pins;
    p.land_name          = plan.land_to_play;
    p.land_face          = plan.land_face;
    p.fetch_target       = plan.fetch_target;
    p.land_from_top      = plan.land_from_top;
    p.land_slot          = plan.land_slot;
    p.bounce_choice      = plan.bounce_choice;
    p.rad_mode           = plan.rad_mode;
    p.karoo              = st.def != nullptr && st.def->params.etb_bounce_land;
    return st;
}
}  // namespace

static LineQuery BuildLineQuery(const GameState& state, const TurnSolver::Plan& plan, bool pre_combat)
{
    LineQuery q;
    q.board            = &state;
    q.controller       = state.active_player_index;
    q.pre_combat       = pre_combat;
    q.phase            = pre_combat ? Phase::PreCombatMain : Phase::PostCombatMain;
    q.order            = OrderPolicy::NearestPayable;
    q.plan             = std::make_shared<const TurnSolver::Plan>(plan);
    q.has_continuation = plan.bp_choice != -1 || !plan.breakpoint_actions.empty();

    const std::vector<Action>& acts = q.plan->actions;   // the query's own copy: Step::action_index indexes it
    const int n = static_cast<int>(acts.size());
    std::vector<char> placed(static_cast<std::size_t>(n), 0);
    // A human sequence (viewer only) dispatches by its own walk; not reproduced, so every step is approximate.
    const bool human = plan.human_sequence || plan.human_action_order;
    auto push = [&](int i, bool approx)
    {
        if (i < 0 || i >= n || placed[static_cast<std::size_t>(i)] != 0) { return; }
        placed[static_cast<std::size_t>(i)] = 1;
        q.steps.push_back(MakeStep(state, acts[static_cast<std::size_t>(i)], i));
        q.steps.back().anchor_approx = approx || human;
    };

    // The land drop and where it goes.
    const bool has_land = plan.land_decided && !plan.land_to_play.empty();
    Step land;
    bool land_placed = !has_land;
    if (has_land) { land = MakeLandStep(plan); land.anchor_approx = human; }
    const int slot = plan.land_slot;
    const bool land_first = has_land && slot == 0 && !land.pins.karoo;
    const int watcher_k   = (has_land && slot >= 1) ? slot : 0;                                 // after the k-th counted cast
    const int karoo_r     = (has_land && land.pins.karoo) ? TurnSolver::KarooSlotOrdinal(plan.land_slot) : 0;  // before the r-th
    const bool karoo_every = TurnSolver::KarooSlotEvery(plan.land_slot);
    auto place_land = [&] { if (!land_placed) { q.steps.push_back(land); land_placed = true; } };

    // 1. land first; explicit PlayLand actions keep their plan order here too.
    if (land_first) { place_land(); }
    for (int i = 0; i < n; ++i) { if (acts[static_cast<std::size_t>(i)].kind == Action::Kind::PlayLand) { push(i, false); } }

    // 2. the apply's mana pre-pass: declared SacForMana and Suspend, in plan order.
    for (int i = 0; i < n; ++i)
    {
        const Action::Kind k = acts[static_cast<std::size_t>(i)].kind;
        if (k == Action::Kind::SacForMana || k == Action::Kind::Suspend) { push(i, false); }
    }

    // 3. the cast section.
    const bool sac_in_order = SacLandCastsInOrder(state);
    std::vector<int> ord;
    bool opaque = false;
    for (int i = 0; i < n; ++i)
    {
        const Action& a = acts[static_cast<std::size_t>(i)];
        if (a.kind == Action::Kind::CastFromHand && !a.sacrifice_land && OrderingOpaque(a.card_name.str())) { opaque = true; }
    }
    if (plan.searched_order)
    {
        // ApplyPlanDirect's searched-order walk: hand casts (not sac-land) and Vial puts in vector order.
        for (int i = 0; i < n; ++i)
        {
            const Action& a = acts[static_cast<std::size_t>(i)];
            if ((a.kind == Action::Kind::CastFromHand && !a.sacrifice_land) || a.kind == Action::Kind::ActivateVial)
            { ord.push_back(i); }
        }
    }
    else
    {
        for (int i = 0; i < n; ++i)
        {
            const Action& a = acts[static_cast<std::size_t>(i)];
            if ((a.kind == Action::Kind::CastFromHand && (!a.sacrifice_land || sac_in_order))
                || (GarthOrderedEnabled() && a.kind == Action::Kind::GarthActivate)
                || a.kind == Action::Kind::ActivateVial || GyCastRidesCastSequence(state, a))
            { ord.push_back(i); }
        }
        if (watcher_k > 0) { TurnSolver::LandSlotWatchersFirst(state, acts, ord, plan.land_to_play); }
        if (opaque)
        {
            // The opaque path casts the provider's enablers first (by CastOrderRank), then the rest. Its mint hoist
            // and breakpoint handling are not reproduced: flagged approximate.
            const DecisionProvider& prov = ResolveProvider(state);
            auto is_enabler = [&](int i)
            {
                const Action& a = acts[static_cast<std::size_t>(i)];
                return a.kind == Action::Kind::CastFromHand && !a.sacrifice_land && !a.alt_cost
                    && prov.CastEnablerFirst(state, a.card_name.str());
            };
            std::vector<int> ena, rest;
            for (int i : ord) { (is_enabler(i) ? ena : rest).push_back(i); }
            std::stable_sort(ena.begin(), ena.end(), [&](int x, int y)
            {
                const CardDefinition* dx = DefOf(acts[static_cast<std::size_t>(x)]);
                const CardDefinition* dy = DefOf(acts[static_cast<std::size_t>(y)]);
                if (dx == nullptr || dy == nullptr) { return false; }
                return prov.CastOrderRank(state, *dx) < prov.CastOrderRank(state, *dy);
            });
            if (OpaqueCastOrderActive(state))
            {
                std::stable_sort(rest.begin(), rest.end(), [&](int x, int y)
                { return CastOrderLess(state, acts[static_cast<std::size_t>(x)], acts[static_cast<std::size_t>(y)]); });
                ApplyDeckCastArrangement(state, acts, rest);
                ApplyCastOrderRangeLadder(state, acts, rest);
                ApplyEnablerWipeRecheck(state, acts, rest);
            }
            ord = ena;
            ord.insert(ord.end(), rest.begin(), rest.end());
        }
        else
        {
            std::stable_sort(ord.begin(), ord.end(), [&](int x, int y)
            { return CastOrderLess(state, acts[static_cast<std::size_t>(x)], acts[static_cast<std::size_t>(y)]); });
            ApplyDeckCastArrangement(state, acts, ord);
            ApplyCastOrderRangeLadder(state, acts, ord);
            ApplyEnablerWipeRecheck(state, acts, ord);
        }
    }
    int watchers_seen = 0, karoo_counted = 0;
    for (int i : ord)
    {
        const Action& a = acts[static_cast<std::size_t>(i)];
        if (karoo_r > 0 && !land_placed && TurnSolver::KarooSlotCounts(state, a, karoo_every)
            && ++karoo_counted == karoo_r)
        { place_land(); }
        push(i, opaque && !plan.searched_order);
        if (watcher_k > 0 && !land_placed && TurnSolver::LandSlotCounts(state, a, plan.land_to_play)
            && ++watchers_seen == watcher_k)
        { place_land(); }
    }

    // 4. sacrifice-land casts, graveyard casts, Land's Edge discards (each pass in plan order).
    for (int i = 0; i < n; ++i)
    { const Action& a = acts[static_cast<std::size_t>(i)]; if (a.kind == Action::Kind::CastFromHand && a.sacrifice_land) { push(i, false); } }
    for (int i = 0; i < n; ++i)
    { if (acts[static_cast<std::size_t>(i)].kind == Action::Kind::CastFromGraveyard) { push(i, false); } }
    for (int i = 0; i < n; ++i)
    { if (acts[static_cast<std::size_t>(i)].kind == Action::Kind::DiscardToLandsEdge) { push(i, false); } }

    // 5. the deferred land (after the casts, or a position never reached -- never lost).
    place_land();

    // 6. trailing activations, then everything else, in plan order.
    for (int i = 0; i < n; ++i)
    { if (TurnSolver::IsTrailingActivation(acts[static_cast<std::size_t>(i)].kind)) { push(i, false); } }
    for (int i = 0; i < n; ++i) { push(i, true); }
    return q;
}

bool RealiseAddedManaOrder(const GameState& state, TurnSolver::Plan& plan, bool pre_combat)
{
    if (!plan.mana_solver_added || plan.searched_order || !ManaIdealOrderEnabled()
        || !play::AugmentOn() || !play::PlanCertificateOn() || HumanPlayActive()
        || plan.human_sequence || plan.human_action_order
        || (pre_combat && ResolveProvider(state).MayDeferToPostCombat())) { return false; }
    // Continuation ranks and recorded actions refer to the prefix the base plan actually
    // executed. They must retain that same ideal main order on a complete apply; refusing
    // to normalize a child makes a resumed node score a different prefix than live play.
    // This changes only the main actions, leaving the continuation and its pins intact.
    // A static breakpoint marker also covers ordinary resource changes. It cannot reject a
    // complete plan here: the strict and SAFE certificate preflights verify the full apply.
    GameState landed;
    const GameState* board = &state;
    if (pre_combat && !plan.land_decided)
    {
        landed = TurnSolver::BoardWithPlanLandDrop(state, plan);
        board = &landed;
    }
    // A land-first searched drop is judged on the board the apply casts on. The executor realises
    // this order AFTER its land drop (AIEngine: land_to_play cleared, landed board); the search's
    // ApplyPlanDirect realises it BEFORE ApplyPlanDirectBody plays the land. Deciding on two boards
    // made the board-dependent ideal order (Aura hosts, life-gain rule, Weather ladder) differ, so
    // the search scored one cast order and the executor played another (fd1024: AA1505725 and
    // EDF1504558 trial-only fd-diverge). Mirror the executor's contract: query the landed board with
    // the land cleared, and write back only the actions and order -- the plan keeps its land and
    // land_slot 0, so the apply still plays the land first.
    TurnSolver::Plan landed_plan;
    const TurnSolver::Plan* qplan = &plan;
    if (pre_combat && plan.land_decided && !plan.land_to_play.empty() && plan.land_slot == 0)
    {
        landed = TurnSolver::BoardWithPlanLandDrop(state, plan);
        if (landed.ActivePlayer().lands_played_this_turn > state.ActivePlayer().lands_played_this_turn)
        {
            board = &landed;
            landed_plan = plan;
            landed_plan.land_to_play.clear();
            qplan = &landed_plan;
        }
    }
    const LineQuery q = BuildLineQuery(*board, *qplan, pre_combat);
    int conflicts = 0;
    const std::vector<int> order = ResourceIdealOrder(q, &conflicts);
    bool changed = false;
    for (std::size_t i = 0; i < order.size(); ++i)
    { if (order[i] != static_cast<int>(i)) { changed = true; break; } }
    if (!changed || conflicts != 0) { return false; }
    bool approx = false;
    TurnSolver::Plan realised = PlanInOrder(q, order, &approx);
    if (approx) { return false; }
    // Pin scopes in the executor may refer to the other vectors. Only these three fields are
    // changed by PlanInOrder; keep every other pin's storage and lifetime intact.
    plan.actions = std::move(realised.actions);
    plan.searched_order = realised.searched_order;
    if (qplan == &plan) { plan.land_slot = realised.land_slot; }
    return true;
}

Step SingleActionStep(const GameState& state, const Action& action)
{
    // BuildLineQuery on a one-action plan pushes exactly MakeStep(state, actions[0], 0) whichever section holds it;
    // only Step::anchor_approx (read by neither StepKey nor LineFacts) depends on the section.
    return MakeStep(state, action, 0);
}

LineQuery LineQueryFromPlan(const GameState& state, const TurnSolver::Plan& plan, bool pre_combat)
{
    if (plan.mana_solver_added && !plan.searched_order && ManaIdealOrderEnabled())
    {
        TurnSolver::Plan realised = plan;
        if (RealiseAddedManaOrder(state, realised, pre_combat)) { return BuildLineQuery(state, realised, pre_combat); }
    }
    return BuildLineQuery(state, plan, pre_combat);
}

std::vector<int> StepActionOrder(const LineQuery& q)
{
    std::vector<int> out;
    out.reserve(q.steps.size());
    for (const Step& s : q.steps) { out.push_back(s.action_index); }
    return out;
}

}  // namespace manasolve
