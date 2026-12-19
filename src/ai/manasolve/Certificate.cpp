// THE CERTIFICATE CHECKER (H4). See Certificate.h and docs/design/unified-mana-payment-solver.md §9.1.
// Checker only: every replay is on a copy, isolated from the game's caches; no play reads a result.
#include "Certificate.h"

#include "../../core/GameLogger.h"   // g_play_dropped_cast_sink, g_act_drop_sink, RevealLogPause
#include "../../core/SpellEffects.h"  // kUntapLoopToNeed

#include <algorithm>
#include <chrono>

namespace manasolve
{

const char* CertResultName(CertCheck::Result r)
{
    switch (r)
    {
        case CertCheck::Pass:        return "pass";
        case CertCheck::NoPlan:      return "no-plan";
        case CertCheck::BadOrder:    return "bad-order";
        case CertCheck::TapRefused:  return "tap-refused";
        case CertCheck::PayFailed:   return "pay-failed";
        case CertCheck::ScriptShort: return "script-short";
        case CertCheck::ScriptLong:  return "script-long";
        case CertCheck::Dropped:     return "dropped";
        case CertCheck::Died:        return "died";
    }
    return "?";
}

namespace
{
bool IsAnchor(const LineQuery& q, const std::vector<int>& order)
{
    if (order.empty()) { return true; }
    if (order.size() != q.steps.size()) { return false; }
    for (std::size_t i = 0; i < order.size(); ++i) { if (order[i] != static_cast<int>(i)) { return false; } }
    return true;
}

bool IsPermutation(const LineQuery& q, const std::vector<int>& order)
{
    if (order.empty()) { return true; }
    if (order.size() != q.steps.size()) { return false; }
    std::vector<char> seen(q.steps.size(), 0);
    for (int i : order)
    {
        if (i < 0 || i >= static_cast<int>(q.steps.size()) || seen[static_cast<std::size_t>(i)] != 0) { return false; }
        seen[static_cast<std::size_t>(i)] = 1;
    }
    return true;
}

bool CostEmpty(const ManaCost& c) { return c.ManaValue() == 0 && !c.has_x; }

int DefaultPayments(const Step& st)
{
    switch (st.kind)
    {
        case StepKind::Cast:       return CostEmpty(st.pins.cost) ? 0 : 1;
        case StepKind::Activation:
            if (CostEmpty(st.pins.cost)) { return 0; }
            // The untap loop's count is decided at apply time: the certificate names its first activation only.
            if (st.action.kind == Action::Kind::ActivateUntap && st.action.chosen_x >= kUntapLoopToNeed) { return 1; }
            return std::max(1, st.pins.activations);
        default:                   return 0;
    }
}

// The step a dropped card name belongs to: the first step in `order` (or step order) that names it.
int StepOfDrop(const LineQuery& q, const std::vector<int>& order, const std::string& name)
{
    auto names = [&](int si) { return q.steps[static_cast<std::size_t>(si)].action.card_name.str() == name; };
    if (!order.empty()) { for (int si : order) { if (names(si)) { return si; } } return -1; }
    for (int si = 0; si < static_cast<int>(q.steps.size()); ++si) { if (names(si)) { return si; } }
    return -1;
}
}  // namespace

TurnSolver::Plan PlanInOrder(const LineQuery& q, const std::vector<int>& order, bool* approx)
{
    if (approx != nullptr) { *approx = false; }
    TurnSolver::Plan p = *q.plan;
    if (IsAnchor(q, order)) { return p; }
    std::vector<Action> acts;
    acts.reserve(p.actions.size());
    int land_pos = -1, nonland_after_land = 0;
    for (std::size_t k = 0; k < order.size(); ++k)
    {
        const Step& st = q.steps[static_cast<std::size_t>(order[k])];
        if (st.action_index < 0) { land_pos = static_cast<int>(k); continue; }
        if (land_pos >= 0) { ++nonland_after_land; }
        acts.push_back(q.plan->actions[static_cast<std::size_t>(st.action_index)]);
    }
    p.actions        = std::move(acts);
    p.searched_order = true;
    if (land_pos == 0)                      { p.land_slot = 0; }
    else if (land_pos > 0 && nonland_after_land == 0) { p.land_slot = -1; }
    else if (land_pos > 0 && approx != nullptr) { *approx = true; }
    return p;
}

std::vector<manaoracle::PayOption> ScriptFromSteps(const LineQuery& q, const Certificate& c, std::vector<int>* entry_step,
                                                   std::string* why)
{
    std::vector<manaoracle::PayOption> out;
    const std::size_t n = c.order.empty() ? q.steps.size() : c.order.size();
    for (std::size_t k = 0; k < n && k < c.per_step.size(); ++k)
    {
        const int si = c.order.empty() ? static_cast<int>(k) : c.order[k];
        const Step& st = q.steps[static_cast<std::size_t>(si)];
        const StepPayment& sp = c.per_step[k];
        const int pays = sp.payments >= 0 ? sp.payments : DefaultPayments(st);
        if (pays == 0)
        {
            if ((!sp.taps.empty() || sp.stash.Total() > 0) && why != nullptr && why->empty())
            { *why = "step " + std::to_string(si) + " makes no payment but its certificate taps"; }
            continue;
        }
        for (int j = 0; j < pays; ++j)
        {
            manaoracle::PayOption o;
            if (j == 0)
            {
                for (const Tap& t : sp.taps)
                {
                    o.taps.push_back(t.tap);
                    o.creature_route.push_back(t.creature_route ? 1 : 0);
                }
                o.stash       = sp.stash;
                o.stash_haste = sp.stash_haste;
            }
            o.what = "step " + std::to_string(si);
            out.push_back(std::move(o));
            if (entry_step != nullptr) { entry_step->push_back(si); }
        }
    }
    return out;
}

CertCheck CheckScript(const GameState& board, const TurnSolver::Plan& plan, bool pre_combat,
                      const std::vector<manaoracle::PayOption>& script, bool engine_payments, GameState* end_board,
                      bool record_continuations)
{
    const auto t0 = std::chrono::steady_clock::now();
    CertCheck r;
    r.engine_payments = engine_payments && script.empty();
    TurnSolver::ObserverIsolationScope isolate;   // the replay's applies leave the game's caches as they were
    RevealLogPause pause;
    GameState out = board;
    manaoracle::Hook h;
    h.target = &out;
    h.script = script;
    std::vector<std::string>* const saved_cast = g_play_dropped_cast_sink;
    std::vector<std::string>* const saved_act  = g_act_drop_sink;
    manaoracle::Hook* const saved_hook = manaoracle::t_hook;
    g_play_dropped_cast_sink = &r.cast_drops;
    g_act_drop_sink          = &r.act_drops;
    manaoracle::t_hook = r.engine_payments ? nullptr : &h;
    std::vector<Action> records;
    TurnSolver::ApplyPlan(out, plan, pre_combat, record_continuations ? &records : nullptr);
    manaoracle::t_hook       = saved_hook;
    g_play_dropped_cast_sink = saved_cast;
    g_act_drop_sink          = saved_act;
    r.entries = r.engine_payments ? 0 : h.next;
    if (!r.engine_payments && !h.tap_error.empty())
    {
        r.fail_entry = static_cast<int>(h.next) - 1;
        r.result     = h.tap_error.rfind("scripted payment did not pay", 0) == 0 ? CertCheck::PayFailed
                                                                                 : CertCheck::TapRefused;
        r.why        = h.tap_error;
    }
    else if (!r.engine_payments && h.frontier)
    {
        r.fail_entry = static_cast<int>(script.size());
        r.result     = CertCheck::ScriptShort;
        r.why        = h.f_tapahead > 0 ? "a tap-ahead past the script's end"
                                        : "a payment of " + h.f_cost.ToString() + " past the script's end";
    }
    else if (!r.cast_drops.empty() || !r.act_drops.empty())
    {
        r.result = CertCheck::Dropped;
        r.why    = "dropped:";
        for (const std::string& d : r.cast_drops) { r.why += " " + d; }
        for (const std::string& d : r.act_drops)  { r.why += " [act] " + d; }
    }
    else if (!r.engine_payments && h.next < script.size())
    {
        r.fail_entry = static_cast<int>(h.next);
        r.result     = CertCheck::ScriptLong;
        r.why        = std::to_string(script.size() - h.next) + " script entries never asked for";
    }
    else if (out.players[static_cast<std::size_t>(out.active_player_index)].life <= 0)
    {
        r.result = CertCheck::Died;
        r.why    = "the line leaves the active player at " +
                   std::to_string(out.players[static_cast<std::size_t>(out.active_player_index)].life) + " life";
    }
    else { r.result = CertCheck::Pass; }
    if (end_board != nullptr) { *end_board = std::move(out); }
    r.ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
    return r;
}

bool HasRecordedLandTail(const TurnSolver::Plan& plan)
{
    return plan.bp_choice == -1 && plan.bp_pre.empty() && !plan.bp_all && !plan.breakpoint_actions.empty()
        && std::all_of(plan.breakpoint_actions.begin(), plan.breakpoint_actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::PlayLand && a.breakpoint_casts.empty(); });
}

static bool SameRecordedLandTail(const std::vector<Action>& expected, const std::vector<Action>& actual)
{
    if (expected.size() != actual.size()) { return false; }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        Action a = expected[i], b = actual[i];
        if (a.kind != Action::Kind::PlayLand || b.kind != Action::Kind::PlayLand) { return false; }
        if (static_cast<bool>(a.cont_pins) != static_cast<bool>(b.cont_pins)) { return false; }
        if (a.cont_pins)
        {
            ContPins x = *a.cont_pins, y = *b.cont_pins;
            if (x.scry != y.scry || x.bounce != y.bounce) { return false; }
            x.scry = y.scry = -1;
            x.bounce = y.bounce = -1;
            if (x.Any() || y.Any()) { return false; } // other continuation pins stay outside this port
            a.cont_pins = b.cont_pins;
        }
        if (static_cast<bool>(a.rec_line_hold) != static_cast<bool>(b.rec_line_hold)) { return false; }
        if (a.rec_line_hold)
        {
            // Land replay reads only this demand, through LandFloatDemandScope.
            if (!(a.rec_line_hold->unpaid == b.rec_line_hold->unpaid)) { return false; }
            a.rec_line_hold = b.rec_line_hold;
        }
        // All remaining fields, including face/source/mode and segment identity, must match.
        if (!(a == b)) { return false; }
    }
    return true;
}

// Both complete apply contexts must consume the SAFE script without abandoning it.
bool CheckSafeScript(const GameState& st, const TurnSolver::Plan& plan, bool pre_combat,
                     const std::vector<manaoracle::PayOption>& script, std::string* why,
                     bool record_continuations)
{
    TurnSolver::ObserverIsolationScope isolate;
    RevealLogPause quiet;
    GameState copy = st;
    std::vector<std::string> cast_drops, act_drops;
    std::vector<std::string>* const saved_cast = g_play_dropped_cast_sink;
    std::vector<std::string>* const saved_act = g_act_drop_sink;
    g_play_dropped_cast_sink = &cast_drops;
    g_act_drop_sink = &act_drops;
    bool abandoned = false;
    std::size_t served = 0;
    std::vector<Action> records;
    {
        manaoracle::RealPayScope pay(copy, script);
        TurnSolver::ApplyPlan(copy, plan, pre_combat, record_continuations ? &records : nullptr);
        abandoned = pay.h.abandoned;
        served = pay.h.next;
    }
    g_play_dropped_cast_sink = saved_cast;
    g_act_drop_sink = saved_act;
    const bool records_match = !record_continuations || !HasRecordedLandTail(plan)
        || SameRecordedLandTail(plan.breakpoint_actions, records);
    const bool ok = !abandoned && served == script.size() && cast_drops.empty() && act_drops.empty()
                 && copy.players[static_cast<std::size_t>(copy.active_player_index)].life > 0 && records_match;
    if (!ok && why != nullptr)
    {
        if (abandoned) { *why = "safe payment hook abandoned the certificate"; }
        else if (served != script.size()) { *why = "safe payment hook served " + std::to_string(served) + "/" + std::to_string(script.size()); }
        else if (!cast_drops.empty()) { *why = "safe payment dropped cast " + cast_drops.front(); }
        else if (!act_drops.empty()) { *why = "safe payment dropped activation " + act_drops.front(); }
        else if (!records_match) { *why = "safe payment derived a different recorded land tail"; }
        else { *why = "safe payment lost the game"; }
    }
    return ok;
}

// Match records by value, including the traits and holds their payments read.
// Continuation-pin and site-9 segment identities remain deliberately strict: a
// newly derived object at either boundary stays outside this certificate port.
static bool SameRecordedActions(const std::vector<Action>& expected, const std::vector<Action>& actual)
{
    if (expected.size() != actual.size()) { return false; }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        Action a = expected[i], b = actual[i];
        if (a.rec_payment_traits.has_value() != b.rec_payment_traits.has_value()) { return false; }
        if (a.rec_payment_traits)
        {
            const auto& x = *a.rec_payment_traits;
            const auto& y = *b.rec_payment_traits;
            if (static_cast<bool>(x) != static_cast<bool>(y) || (x && !(*x == *y))) { return false; }
            a.rec_payment_traits = b.rec_payment_traits;
        }
        if (static_cast<bool>(a.rec_line_hold) != static_cast<bool>(b.rec_line_hold)) { return false; }
        if (a.rec_line_hold)
        {
            LineHoldStamp x = *a.rec_line_hold, y = *b.rec_line_hold;
            if (static_cast<bool>(x.seq) != static_cast<bool>(y.seq)) { return false; }
            if (x.seq && !SameRecordedActions(*x.seq, *y.seq)) { return false; }
            x.seq = y.seq;
            if (!(x == y)) { return false; }
            a.rec_line_hold = b.rec_line_hold;
        }
        if (!SameRecordedActions(a.breakpoint_casts, b.breakpoint_casts)) { return false; }
        a.breakpoint_casts = b.breakpoint_casts;
        if (!(a == b)) { return false; }
    }
    return true;
}

bool CompletePrefixScript(const GameState& st, const TurnSolver::Plan& plan, bool pre_combat,
                          std::vector<manaoracle::PayOption>& script)
{
    if (script.empty() || plan.breakpoint_actions.empty()) { return false; }
    TurnSolver::ObserverIsolationScope isolate;
    RevealLogPause quiet;
    GameState copy = st;
    std::vector<std::string> cast_drops, act_drops;
    std::vector<std::string>* const saved_cast = g_play_dropped_cast_sink;
    std::vector<std::string>* const saved_act = g_act_drop_sink;
    g_play_dropped_cast_sink = &cast_drops;
    g_act_drop_sink = &act_drops;
    std::vector<Action> records;
    bool prefix_ok = false;
    std::size_t served = 0;
    {
        manaoracle::RealPayScope pay(copy, script);
        TurnSolver::ApplyPlan(copy, plan, pre_combat, &records);
        served = pay.h.next;
        prefix_ok = !pay.h.abandoned && pay.h.first_fail < 0 && served >= script.size();
    }
    g_play_dropped_cast_sink = saved_cast;
    g_act_drop_sink = saved_act;
    if (!prefix_ok || !cast_drops.empty() || !act_drops.empty()
        || copy.players[static_cast<std::size_t>(copy.active_player_index)].life <= 0
        || !SameRecordedActions(plan.breakpoint_actions, records)) { return false; }

    std::vector<manaoracle::PayOption> complete = script;
    complete.resize(served);
    for (std::size_t i = script.size(); i < complete.size(); ++i) { complete[i].engine = true; }
    // The observed suffix is only a candidate. Keep the existing complete-proof
    // contract: no frontier, no drops and exactly every entry in BOTH SAFE modes.
    if (!CheckScript(st, plan, pre_combat, complete).ok()
        || !CheckSafeScript(st, plan, pre_combat, complete)
        || !CheckSafeScript(st, plan, pre_combat, complete, nullptr, true)) { return false; }
    script = std::move(complete);
    return true;
}

bool OrdinaryApplyKeepsRecords(const GameState& st, const TurnSolver::Plan& plan, bool pre_combat)
{
    if (plan.breakpoint_actions.empty()) { return true; }
    TurnSolver::ObserverIsolationScope isolate;
    RevealLogPause quiet;
    GameState copy = st;
    std::vector<std::string> cast_drops, act_drops;
    std::vector<std::string>* const saved_cast = g_play_dropped_cast_sink;
    std::vector<std::string>* const saved_act = g_act_drop_sink;
    manaoracle::Hook* const saved_hook = manaoracle::t_hook;
    g_play_dropped_cast_sink = &cast_drops;
    g_act_drop_sink = &act_drops;
    manaoracle::t_hook = nullptr;   // the engine's own payments, as CheckScript's engine_payments probe
    std::vector<Action> records;
    TurnSolver::ApplyPlan(copy, plan, pre_combat, &records);
    manaoracle::t_hook = saved_hook;
    g_play_dropped_cast_sink = saved_cast;
    g_act_drop_sink = saved_act;
    return cast_drops.empty() && act_drops.empty()
        && copy.players[static_cast<std::size_t>(copy.active_player_index)].life > 0
        && SameRecordedActions(plan.breakpoint_actions, records);
}

bool CheckCompleteCertificate(const LineQuery& q, Certificate& c, std::string* why)
{
    const CertCheck strict = CheckCertificate(q, c);
    if (!strict.ok()) { if (why != nullptr) { *why = strict.why; } return false; }
    if (c.script.empty())
    {
        std::vector<int> entries;
        c.script = ScriptFromSteps(q, c, &entries);
        for (std::size_t i = 0; i < entries.size(); ++i)
        { c.script[i].what = q.steps[static_cast<std::size_t>(entries[i])].pins.cost.ToString(); }
    }
    const auto plan = PlanInOrder(q, c.order);
    return CheckSafeScript(*q.board, plan, q.pre_combat, c.script, why)
        && CheckSafeScript(*q.board, plan, q.pre_combat, c.script, why, true);
}

CertCheck CheckCertificate(const LineQuery& q, const Certificate& c, GameState* end_board)
{
    CertCheck r;
    if (q.plan == nullptr || q.board == nullptr) { r.result = CertCheck::NoPlan; r.why = "no plan to replay"; return r; }
    if (!IsPermutation(q, c.order)) { r.result = CertCheck::BadOrder; r.why = "the order is not a permutation of the steps"; return r; }
    bool approx = false;
    const TurnSolver::Plan plan = PlanInOrder(q, c.order, &approx);
    std::vector<int> entry_step;
    std::string shape_why;
    const bool derived = c.script.empty() && !c.per_step.empty();
    const std::vector<manaoracle::PayOption> script =
        derived ? ScriptFromSteps(q, c, &entry_step, &shape_why) : c.script;
    r = CheckScript(*q.board, plan, q.pre_combat, script, /*engine_payments=*/c.script.empty() && c.per_step.empty(),
                    end_board);
    r.derived      = derived;
    r.order_approx = approx;
    if (!shape_why.empty() && r.why.empty()) { r.why = shape_why; }
    if (r.fail_entry >= 0 && r.fail_entry < static_cast<int>(entry_step.size()))
    { r.fail_step = entry_step[static_cast<std::size_t>(r.fail_entry)]; }
    else if (r.result == CertCheck::Dropped)
    {
        const std::string& d = !r.cast_drops.empty() ? r.cast_drops.front() : r.act_drops.front();
        r.fail_step = StepOfDrop(q, c.order, d);
    }
    return r;
}

}  // namespace manasolve
