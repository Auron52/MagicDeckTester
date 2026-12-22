#include "../core/UpkeepPriority.h"
#include "../core/OutputHealth.h"
#include "ValueArm.h"
#include "HeuristicArm.h"
#include "../core/EnvFlags.h"
#include "AIEngine.h"
#include "ContPinScope.h"
#include "ObservedBreakpointFrame.h"
#include "BoardIdentity.h"
#include "DecisionProviders.h"
#include "EscStats.h"   // escstats::t_job / t_gi: fidelity diagnostics name their batch job + game
#include "Dominance.h"   // ModelFeatureMask (stamped onto GameState::m_model_feat_mask)
#include "ManaPayment.h"
#include "MainSetupPayment.h"
#include "ManaOracle.h"   // MTG_MANA_ORACLE: the real-decision audit hook
#include "PayRollback.h"   // MTG_PAY_ROLLBACK: the dig-gate rescue (lockstep with TurnSolver's twin)
#include "LandPlay.h"
#include "Combat.h"
#include "EngineFlags.h"
#include "BloodSunFailedGrim.h"
#include "TurnSolver.h"
#include "TranspositionTable.h"
#include "SearchBudget.h"
#include "TurnCensus.h"   // per-decision census: the `site` tag for the executor's RE-SOLVE roots
#include "Profiler.h"
#include "OneApplyCensus.h"   // MTG_ONE_APPLY_CENSUS: the one-applier census (diagnostic, default off)
#include "PostApplyOracle.h"  // MTG_POST_APPLY_ORACLE: the post-apply payment audit (diagnostic, default off)
#include "../cards/CardDatabase.h"
#include "../core/GameEngine.h"
#include "../core/EffectHandler.h"   // PushCastTriggers (real-stack cascade/demonstrate)
#include "../core/SpellEffects.h"
#include "../core/CastAnnouncement.h"
#include "../core/Companion.h"
#include "../core/RolloutTouch.h"
#include "../core/GameSetup.h"   // gamesetup::BlindSearchSalt (the known-respecting blind search)
#include "../core/MemBudget.h"  // MTG_BOTTOM_TRIAL_TRACE RSS diagnostics
#include <algorithm>
#include <cstdlib>
#include <cstring>   // MTG_ONE_APPLIER (std::strcmp)
#include <functional>
#include <iostream>
#include <limits>
#include <numeric>
#include <set>
#include <sstream>
#include <mutex>
#include <fstream>
#include <map>
#include <stdexcept>
#include <atomic>   // MTG_POST_APPLY_ORACLE counters
#include <chrono>   // MTG_DECISION_PROGRESS wall timing (diagnostic only)
#include <optional>
#include <iterator>   // MTG_ONE_APPLY_CENSUS (std::back_inserter)

// ---- LIVE PER-DECISION PROGRESS (MTG_DECISION_PROGRESS; DIAGNOSTIC, DEFAULT OFF) -------------
//
// Streams one stderr line per top-level decision as the game plays, so a game that will not
// finish for hours still says WHERE its cost is going while it runs.
//
// Why this exists rather than the counters that were already here. The two existing instruments
// both report at EXIT: Profiler's per-decision table (MTG_PROFILE) and MTG_ROLLOUT_STATS's site
// partition. On a game that runs 44 hours, "report at exit" means no signal at all -- and Snow's
// value-leaf phase A had three such games (44.3 h / 31.9 h / 28.9 h). The one existing LIVE
// per-decision print, MTG_DECISION_WORK_DEBUG's [dw] line, is gated on
// `budget != nullptr && !budget->Unlimited()`, so it is structurally silent on exactly the
// UNBOUNDED label path those monsters run under.
//
// Cost when off: one cached `static const bool` test per top-level decision (a handful per turn),
// nothing on any inner loop. Play is byte-identical -- this only reads counters and prints.
static const bool s_decision_progress = EnvOn("MTG_DECISION_PROGRESS");
std::string AlchemistComboRouteStatsBrief();   // DecisionProviders.cpp (MTG_AA_ROUTE_STATS; "" when off)

// ---- WHAT DOES LONDON BOTTOMING ACTUALLY COST? (MTG_ROLLOUT_STATS; counters only) -------------
//
// Lookahead bottoming evaluates every candidate removal with a full clairvoyant rollout, and the
// header above BottomCards calls it "~2x slower" -- but 2x of WHAT share of a game was never
// measured, and three obvious instruments all fail to answer it:
//   * the depth-0 baseline cannot, because bottoming is DERIVED FROM DEPTH (on iff depth>0), so a
//     d0 run measures the keep decision and nothing else. Reading a d0 number as "mulligans are
//     0.003% of cost" is exactly the mistake this counter exists to stop.
//   * there is deliberately no env flag to A/B (see LookaheadBottoming's header), so the usual
//     on/off diff is unavailable by design.
//   * Profiler (MTG_PROFILE) has no site here, and perf does not work in the dev container.
// So: accumulate wall time inside BottomCards, which is the SOLE entry point and runs only when
// mulligan_count > 0. Summed across threads, so compare it against total USER cpu, not wall.
// Off by default; when on it is one clock read per bottoming decision (a handful per GAME), never
// on an inner loop, and it only reads counters -- play is byte-identical either way.
static std::atomic<unsigned long long> g_bottom_calls{0};
static std::atomic<unsigned long long> g_bottom_cards{0};
static std::atomic<unsigned long long> g_bottom_ns{0};
static std::atomic<unsigned long long> g_bottom_rolls{0};   // clairvoyant bottoming rollouts actually played
static std::atomic<unsigned long long> g_bottom_dedup{0};   // ...and ones MTG_BOTTOM_NAME_DEDUPE reused instead

static bool BottomCostStatsOn()
{
    static const bool on = EnvOn("MTG_ROLLOUT_STATS");
    return on;
}

// RAII because BottomCards has nine returns; a scope guard cannot miss one the way a hand-placed
// stop at the bottom of the function would.
struct BottomCostScope
{
    std::chrono::steady_clock::time_point t0;
    int                                   cards;
    bool                                  on;
    explicit BottomCostScope(int n) : cards(n), on(BottomCostStatsOn())
    { if (on) { t0 = std::chrono::steady_clock::now(); } }
    ~BottomCostScope()
    {
        if (!on) { return; }
        const auto dt = std::chrono::steady_clock::now() - t0;
        g_bottom_ns.fetch_add(
            static_cast<unsigned long long>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(dt).count()),
            std::memory_order_relaxed);
        g_bottom_calls.fetch_add(1, std::memory_order_relaxed);
        g_bottom_cards.fetch_add(static_cast<unsigned long long>(cards > 0 ? cards : 0),
                                 std::memory_order_relaxed);
    }
};

// Reports at exit, like the other MTG_ROLLOUT_STATS blocks. Silent when bottoming never ran, so a
// depth-0 run prints nothing rather than printing a zero that could be misread as "free".
struct BottomCostReport
{
    ~BottomCostReport()
    {
        if (!BottomCostStatsOn()) { return; }
        const unsigned long long calls = g_bottom_calls.load();
        if (calls == 0) { return; }
        const double secs = static_cast<double>(g_bottom_ns.load()) / 1e9;
        std::fprintf(stderr,
                     "[bottom-cost] decisions=%llu cards=%llu cpu=%.3fs (%.3f ms/decision)"
                     "  -- compare against TOTAL USER cpu, this is summed over threads\n",
                     calls, g_bottom_cards.load(), secs,
                     calls ? 1000.0 * secs / static_cast<double>(calls) : 0.0);
        std::fprintf(stderr, "[bottom-cost] rollouts=%llu name-dedupe-reused=%llu\n",
                     g_bottom_rolls.load(), g_bottom_dedup.load());
    }
};
static BottomCostReport g_bottom_cost_report;

// Non-convergence detector gate, read once. When set (MTG_FLAG_NONCONV in the
// environment), TakeTurn checks each committed decision and prints a [nonconv]
// record whenever a later turn's verified win turn exceeds one proved earlier.
static const bool s_flag_nonconv = EnvOn("MTG_FLAG_NONCONV");

// HUMAN LINE ORDER (MTG_HUMAN_LINE_ORDER, default ON; =0 restores the cast-only pin below).
//
// The whole line, applied as-is. USER 2026-09-10, EldraziDisplacerFlicker: "the order is off for
// Emiel activations and Kitchen activations. This means that I cannot draw and then untap the
// kitchen without going to an extra breakpoint ... Ideally the order I provide would be followed
// as-is. It's up to me to make sure the order is correct."
//
// What was wrong: `--cast-order` pinned the HAND CASTS only. A plan's board activations ran in the
// trailing pass, in whatever order the ENUMERATOR emitted them -- which is battlefield-index order,
// i.e. the order those permanents happened to enter play, a fact about the past with no bearing on
// the turn. Measured on seed 1 gi0 turn 6: the menu offers `(Emiel blink, Clue Token crack)` and
// NEVER the reverse, so `cast=Clue Token;blink=Emiel...` and `blink=Emiel...;cast=Clue Token` both
// accept plan 164 and both run the blink first. "Crack the Clue to draw, THEN blink to untap the
// land" was therefore only reachable as TWO committed lines -- the extra decision point the user
// is describing.
//
// With the marker (below) present, `order` is the FULL declared sequence and the reorderable slot
// set widens from "non-sac hand casts" to "non-sac hand casts + every board activation"
// (TurnSolver::IsTrailingActivation). Vial deploys are slots in both forms (sequenced like casts,
// USER 2026-10-06). Sac casts, graveyard casts, SacForMana,
// DigDraw and the land keep their positions -- they run in separate canonical loops and the viewer
// has no way to sequence them against the rest.
//
// Names in `order` are matched greedily (duplicate copies match in listed order); any slot NOT
// named keeps its original relative position, appended after the pinned ones. Empty `order` (the
// common / no-reorder case) is a no-op, so existing references -- which pass no --cast-order --
// stay byte-identical.
static const bool s_human_line_order = EnvOn("MTG_HUMAN_LINE_ORDER", true);

// The first element of a `--cast-order` list, when the viewer is declaring the FULL action order
// (casts AND board activations) rather than the historical cast-only pin. No MTG card name is
// "*", so this cannot collide with a real entry, and every reference saved before 2026-09-10
// carries a cast-only list with no marker -> it takes the old branch verbatim. A marker rather
// than an inferred "did the list happen to cover every slot?" test, because inference is exactly
// how an old cast-only list would get silently promoted into a full-order one and shuffle a
// saved game's activations.
static const char* const kFullOrderMarker = "*";

// THE WHOLE-SEQUENCE marker (USER 2026-10-22: "The viewer should use exactly the order I give. Same for
// everything else in the viewer."). The "*" list sequences casts, Vial puts and board activations; every
// other kind the human can queue still ran in a canonical pass of its own (the land FIRST; sac-land
// casts, retrace, Land's Edge and Krenko AFTER the casts; a declared sac-for-mana / suspend / convoke /
// land-search crack BEFORE them), and the viewer sent no pin at all when the plan held an action the
// queue did not name. A "**" list is the viewer's whole queued segment, one `<verb>=<name>` per step,
// the land drop and each Land's Edge discard included, sent for every multi-step line;
// TurnSolver::ApplyHumanSequencePin matches it to the plan and ApplyPlanDirect walks it step by step.
// A NEW marker, not a reinterpretation of "*": every reference saved before 2026-10-22 carries "*",
// a bare cast list or nothing, and replays through exactly the branch it was recorded under.
static const char* const kSequenceMarker = "**";

static void ReorderPlanCasts(TurnSolver::Plan& plan, const std::vector<std::string>& order_in,
                             const GameState* state = nullptr, std::vector<std::string>* errors = nullptr)
{
    if (order_in.empty()) { return; }
    if (order_in.front() == kSequenceMarker && HumanPlayActive())
    {
        const std::vector<std::string> tokens(order_in.begin() + 1, order_in.end());
        if (s_human_line_order) { TurnSolver::ApplyHumanSequencePin(plan, tokens, state, errors); return; }
        // MTG_HUMAN_LINE_ORDER=0, the documented opt-out: the historical cast-only pin -- the queue's
        // hand casts and Vial puts by name, its taps -- i.e. what the viewer used to send for it.
        std::vector<std::string> legacy;
        for (const std::string& tok : tokens)
        {
            if (IsHumanPreTapToken(tok) || IsHumanUntapNeedToken(tok)) { legacy.push_back(tok); continue; }
            const std::size_t eq = tok.find('=');
            if (eq == std::string::npos) { continue; }
            const std::string verb = tok.substr(0, eq);
            if (verb == "cast" || verb == "vial") { legacy.push_back(tok.substr(eq + 1)); }
        }
        ReorderPlanCasts(plan, legacy);
        return;
    }
    const bool full_order = s_human_line_order && HumanPlayActive()
                         && order_in.front() == kFullOrderMarker;
    std::vector<std::string> order(order_in.begin() + (full_order ? 1 : 0), order_in.end());
    // MANUAL TAP/PAY (docs/design/viewer-manual-tap-pay.md): `tap=<name>#<num>:<COLOUR>` entries
    // ride THIS list rather than a side channel of their own, and that is the design decision, not
    // a shortcut. The full-order list is already (a) the human's declared SEQUENCE, which is what a
    // pre-tap needs a position in, (b) passed on the COMMIT path (`--validate-line` is not), and
    // (c) recorded verbatim per main-phase decision in the reference trace and reconstructed
    // verbatim by the reference checks -- so a pre-tapped line is reproducible from a saved game
    // for free, with no new artifact field to keep in step.
    //
    // They are LIFTED OUT here, so everything below still sees a pure list of card names and the
    // slot-matching walk is untouched. `position` is the number of declared entries that precede
    // the tap, which is exactly what ApplyPlanDirect counts down as it dispatches them.
    // No MTG card name contains '=', so a name can never be mistaken for a token.
    plan.human_pre_taps.clear();
    if (HumanPreTapEnabled() && HumanPlayActive())
    {
        std::vector<std::string> names;
        names.reserve(order.size());
        for (const std::string& tok : order)
        {
            if (!IsHumanPreTapToken(tok)) { names.push_back(tok); continue; }
            TurnSolver::PreTap pt;
            ParseHumanPreTapToken(tok, pt);     // malformed -> empty name -> rejected at apply
            pt.position = static_cast<int>(names.size());
            plan.human_pre_taps.push_back(std::move(pt));
        }
        order = std::move(names);
        // A hand-tapped sacrifice source replaces the plan's implicit crack of it (no-op without one;
        // see TurnSolver::AbsorbPreTappedSacrifices). SacForMana is never a reorder slot here, so the
        // walk below sees the same slots either way.
        TurnSolver::AbsorbPreTappedSacrifices(plan);
    }
    // QUEUED-CONTINUATION UNTAP DEMAND (docs/design/viewer-line-macros.md). Lifted out on the same
    // principle as the pre-taps above -- everything below keeps seeing a pure list of card names --
    // but it carries NO position: it describes the rest of the human's QUEUE (the segments still to
    // be committed), not a point inside this one, so it holds for the whole apply.
    plan.human_untap_need = 0;
    if (HumanUntapDemandEnabled() && HumanPlayActive())
    {
        std::vector<std::string> names;
        names.reserve(order.size());
        for (const std::string& tok : order)
        {
            if (!IsHumanUntapNeedToken(tok)) { names.push_back(tok); continue; }
            plan.human_untap_need |= ParseHumanUntapNeedToken(tok);
        }
        order = std::move(names);
    }
    // A TAPS-ONLY list (no names left after the lift) still delivers its taps -- they are already
    // recorded on the plan above -- and returns here WITHOUT setting searched_order, deliberately.
    // Setting it would flip an unordered plan onto the explicit-order apply route, i.e. swap the
    // canonical CastOrderRank sort for plan-vector order, which is a real reordering the human
    // never asked for. ApplyPlanDirect's `!plan.searched_order` branch flushes such taps up front,
    // which is exactly what "tap these, then play the line" means.
    if (order.empty()) { return; }
    // Positions in plan.actions that hold a reorderable action: the non-sac hand casts always, and
    // under the full-order marker the board activations too.
    std::vector<size_t> slots;
    bool any_activation = false;
    for (size_t i = 0; i < plan.actions.size(); ++i)
    {
        const auto& a = plan.actions[i];
        // An AETHER VIAL PUT is a slot in BOTH forms: it is sequenced like a cast of its card (USER
        // 2026-10-06: "the viewer should use my order"), and the viewer names it by its creature
        // (a queued Vial entry, and `cast_order_canonical` lists it at its realised position).
        if ((a.kind == Action::Kind::CastFromHand && !a.sacrifice_land)
            || a.kind == Action::Kind::ActivateVial)
        { slots.push_back(i); }
        else if (full_order && TurnSolver::IsTrailingActivation(a.kind))
        { slots.push_back(i); any_activation = true; }
    }
    // The interleaved apply is only needed when an ACTIVATION is in the sequence; a cast-only
    // full-order list reorders exactly as the historical pin did and takes the historical apply.
    plan.human_action_order = any_activation;
    if (slots.size() < 2) { plan.searched_order = true; return; }  // nothing to reorder, but honour order
    // Greedily pick, for each name in `order`, the first not-yet-used slot whose card matches.
    std::vector<size_t> remaining = slots;   // slot positions still to place
    std::vector<Action> seq;                 // reordered actions
    // A put the list does NOT name comes FIRST: that is a cast-only pin saved before puts were
    // sequenced (every reference before 2026-10-06), and every plan then deployed its puts ahead of
    // its casts -- so the replay keeps the order the human actually played.
    for (auto it = remaining.begin(); it != remaining.end();)
    {
        const Action& a = plan.actions[*it];
        if (a.kind == Action::Kind::ActivateVial
            && std::find(order.begin(), order.end(), a.card_name.str()) == order.end())
        { seq.push_back(a); it = remaining.erase(it); }
        else { ++it; }
    }
    for (const std::string& name : order)
    {
        for (auto it = remaining.begin(); it != remaining.end(); ++it)
        {
            if (plan.actions[*it].card_name == name)
            { seq.push_back(plan.actions[*it]); remaining.erase(it); break; }
        }
    }
    // Any reorderable action the human didn't name keeps its original relative order, after the
    // pinned ones. (An unnamed action is one the viewer could not express, never one it dropped:
    // a plan whose action multiset differs from the queued line is not pinned at all.)
    for (size_t pos : remaining) { seq.push_back(plan.actions[pos]); }
    // Write the reordered actions back into the same slot positions.
    for (size_t k = 0; k < slots.size(); ++k) { plan.actions[slots[k]] = seq[k]; }
    plan.searched_order = true;
}

// The human-play commit of `chosen` under the side-channel list `ord` (see AIEngine.h). The body that
// used to sit inline in TakeTurn, unchanged for every pin form a saved reference carries ("*", a bare
// cast list, taps only): the same pin, the same two trial applies, the same fallback test and the same
// message. A "**" whole-sequence list adds three things (review of 2026-10-22):
//   * the steps ApplyHumanSequencePin could not match / found ambiguous come back in `errors`;
//   * the fallback's message names the WHOLE queued order and the order actually played instead (both
//     read off the trial applies through g_line_order_capture) and what failed -- the land position and
//     every activation included, not just the casts;
//   * `trial_result` (the validation) applies the plan the commit would apply once more and returns the
//     casts it drops and the steps that did not happen.
HumanCommitPreview PrepareHumanCommit(const GameState& state, const TurnSolver::Plan& chosen,
                                      const std::vector<std::string>& ord, bool is_pre_combat_main,
                                      bool trial_result)
{
    HumanCommitPreview pv;
    pv.sequence = s_human_line_order && HumanPlayActive() && !ord.empty() && ord.front() == kSequenceMarker;
    TurnSolver::Plan pinned = chosen;
    ReorderPlanCasts(pinned, ord, &state, &pv.errors);
    // AN ORDER THAT CANNOT PAY FOR THE LINE IS NOT HONOURED AT THE COST OF THE LINE
    // (USER 2026-10-08, Bruna seed 13 T5: "if I cast Bruna and Glittering Wish in one
    // step it reverts my line"). The viewer pins the human's queued order; queued as
    // "Bruna, then Glittering Wish", Bruna's {3}{W}{W}{U} eats the second Azorius
    // Chancery's {W} and the Wish's {G}{W} is left unpayable -- the Wish was dropped and
    // the whole line rolled back. Cast Wish first and Chancery #1's surplus {U} floats
    // into Bruna, which then pays: the SAME casts are payable, just not in the clicked
    // order. So: when the pinned order would leave a cast unpaid and the plan's own
    // order pays every one, play the plan's order and say so in the history. Never in
    // the other direction (a pin that pays is always honoured), and never when the pin
    // carries the human's own manual taps (`tap=`), which are a payment the human chose.
    // Trial applies on copies, quiet, choosers nulled -- like the COMBO OFF trial.
    bool manual_taps = false;
    for (const std::string& t : ord) { if (t.rfind("tap=", 0) == 0) { manual_taps = true; break; } }
    // A trial apply on a copy: the casts it drops, and (when asked) the order it realised and the steps
    // that did not happen. The capture pointers are null for every legacy pin, so the historical trials
    // are untouched.
    // `reasons_out` (optional): why each drop happened, index-aligned with `drops_out` (Q37).
    auto trial = [&](const TurnSolver::Plan& pl, std::vector<std::string>* drops_out,
                     std::vector<std::string>* seen, std::vector<std::string>* fails,
                     std::vector<std::string>* reasons_out = nullptr) -> std::size_t
    {
        GameState g = state;
        TurnSolver::Plan t = pl;
        std::vector<std::string> drops, reasons;
        std::vector<std::string>* const prev_sink = g_play_dropped_cast_sink;
        {
            // Trial applies are previews. A draw spell here must not ask the
            // human for dredge choices; only the committed apply may do that.
            struct DredgeTrialGuard
            {
                DredgeChooser* saved = g_dredge_chooser;
                DredgeTrialGuard() { g_dredge_chooser = nullptr; }
                ~DredgeTrialGuard() { g_dredge_chooser = saved; }
            } dredge_trial_guard;
            ComboOffApplyPause co_quiet;
            RevealLogPause quiet;
            // The commit applies under TakeTurn's ConcreteDeferScope (the human-play float keeps its `wild` units
            // until the decision boundary), so the trial must too. A validation reached OUTSIDE TakeTurn (the
            // viewer's validate_line) otherwise concretised each payment's leftover mid-line: a joint pay's wild
            // generic was committed to the demand model's colour after the first step and a later step's pip
            // came up short (Morph INT-14 g0007). Nested inside TakeTurn this is a no-op count.
            ConcreteDeferScope concrete_defer(g, g.active_player_index);
            // The trial's OWN (casts, reasons) pair: the harness's logs never see a trial's drops.
            PlayDropSinkScope drop_scope(&drops, &reasons);
            struct CaptureScope
            {
                std::vector<std::string>* order = g_line_order_capture;
                std::vector<std::string>* failed = g_human_step_fail_sink;
                ~CaptureScope()
                { g_line_order_capture = order; g_human_step_fail_sink = failed; }
            } capture;
            g_line_order_capture = seen;
            g_human_step_fail_sink = fails;
            const int casts_before = g.spells_cast_this_turn;
            if (is_pre_combat_main) { TurnSolver::DeferHumanAuraSwapToCombat(g, t, nullptr); }
            try { TurnSolver::ApplyPlan(g, t, is_pre_combat_main); }
            catch (const HumanMainPriorityBoundary& pending)
            {
                // ApplyPlan's old scopes have unwound, while all play hooks are
                // still quiet. Announce the owned spell on this copy only.
                bool cast = true;
                if (pending.cast)
                {
                    AIEngine caster(MulliganProfile::DefaultProfile(),0);
                    cast = caster.CastMainSpell(g,*pending.cast,is_pre_combat_main);
                }
                if (!cast || g.spells_cast_this_turn <= casts_before)
                {
                    drops.push_back(pending.cast ? pending.cast->card_name.str() : "pending cast");
                    reasons.push_back("the spell could not be announced before priority");
                }
                else
                {
                    pv.priority_pending = true;
                    if (pending.requested_suffix)
                    {
                        const std::string reason = "priority is required before the remaining queued steps; commit the prefix first";
                        if (fails) { fails->push_back(reason); }
                        pv.errors.push_back(reason);
                        pv.unpayable = true;
                    }
                }
            }
        }
        g_play_dropped_cast_sink = prev_sink;
        reasons.resize(drops.size());
        if (drops_out != nullptr) { *drops_out = drops; }
        if (reasons_out != nullptr) { *reasons_out = reasons; }
        return drops.size();
    };
    bool fallback = false;
    std::vector<std::string> pinned_drops_v;
    // A "**" SEQUENCE IS NEVER REORDERED (USER 2026-10-22: "You should reject it in that case. The user
    // should make their line playable."). An order that cannot pay is an error naming each cast that
    // cannot be paid at its queued position -- the validation turns it into Illegal, and a commit that
    // reaches it anyway applies NOTHING of the segment (AIEngine::TakeTurn) rather than the engine's
    // order. Taps or not: the human's order is the line. The fallback below stays for every legacy pin
    // form (no "**"), so saved references replay as recorded.
    if (pv.sequence)
    {
        std::vector<std::string> drops_v, seen_ok, seen_pin, why_v, fails_v;
        trial(pinned, &drops_v, &seen_pin, &fails_v, &why_v);
        // HUMAN LINE JOINT PAY (Morph INT-14; USER 2026-11-13: "our mana handling should be smart enough to address
        // shortfalls in part of the plan"). The as-queued payment is piecewise -- the casts' prepay, then each
        // activation at its step -- so a step can come up short although one joint payment pays the whole line.
        // When this order drops a cast or fails a step, try the same order with the line paid jointly
        // (Plan::human_joint_pay -> TurnSolver::HumanLineJointPrepay) and keep it ONLY if its trial pays and
        // performs every step. The ORDER is never changed. A line the as-queued payment already pays is untouched,
        // so every saved reference replays as recorded.
        if (!drops_v.empty() || !fails_v.empty())
        {
            TurnSolver::Plan joint = pinned;
            joint.human_joint_pay = true;
            std::vector<std::string> jd, jseen, jf, jwhy;
            trial(joint, &jd, &jseen, &jf, &jwhy);
            if (jd.empty() && jf.empty())
            {
                pinned = std::move(joint);
                drops_v.clear(); why_v.clear(); seen_pin = std::move(jseen);
            }
        }
        if (!drops_v.empty())
        {
            // ...and only an order that DIFFERS from the queued one is offered: the engine's own apply pays
            // some steps on another route (a LEAD flip runs ahead of the whole-turn prepay, the "**" walk
            // pays it at its step), so "the order <your order> pays every spell: queue it that way" was
            // possible -- and told the USER to queue what was already queued (Morph seed 1 gi0 T4).
            const bool engine_pays = trial(chosen, nullptr, &seen_ok, nullptr) == 0 && seen_ok != seen_pin;
            std::string pays;
            for (const std::string& x : seen_ok) { pays += (pays.empty() ? "" : ", ") + x; }
            for (std::size_t k = 0; k < drops_v.size(); ++k)
            {
                const std::string& d = drops_v[k];
                std::string cost;
                for (const Card& c : state.ActivePlayer().hand)
                { if (c.m_name == d) { cost = ZoneCard(c).m_mana_cost.ToDisplayString(); break; } }
                // The board's own account of the shortfall when the drop site gave one (Q37: "Seething Song
                // costs {2}{R}; only 1 mana available" -- what is left at that position in the order).
                const std::string why = k < why_v.size() && !why_v[k].empty()
                    ? why_v[k] + " at that point"
                    : (cost.empty() ? std::string("its cost") : cost) + " is more than the steps queued before it leave available";
                pv.errors.push_back("cast " + d + ": it cannot be paid at its position in your order -- " + why
                                    + (engine_pays ? " (the order " + pays + " pays every spell: queue it that way)"
                                                   : std::string()));
            }
            pv.unpayable = true;
        }
    }
    else if (!ord.empty() && !manual_taps)
    {
        const std::size_t pinned_drops = trial(pinned, &pinned_drops_v, nullptr, nullptr);
        if (pinned_drops > 0 && trial(chosen, nullptr, nullptr, nullptr) == 0)
        { fallback = true; }
    }
    else if (state.triad_rules_observable && HumanPlayActive())
    {
        // Empty/legacy orders and manual-tap-only orders still need a quiet
        // prefix check before an actual native priority transfer can end a line.
        trial(pinned,nullptr,nullptr,nullptr);
    }
    if (fallback)
    {
        pv.fallback = true;
        {
            auto names_of = [](const TurnSolver::Plan& pl) {
                std::string out;
                for (const Action& a : pl.actions)
                {
                    if (a.kind != Action::Kind::CastFromHand) { continue; }
                    if (!out.empty()) { out += ", "; }
                    out += a.card_name.str();
                }
                return out;
            };
            auto canon_of = [&](const TurnSolver::Plan& pl) {
                std::string out;
                for (const std::string& n : TurnSolver::RealisedNonSacCastOrder(state, pl))
                { if (!out.empty()) { out += ", "; } out += n; }
                return out.empty() ? names_of(pl) : out;
            };
            pv.fallback_message = "your cast order (" + canon_of(pinned) + ") cannot pay for every spell in "
                                  "the line, so it was cast in the order " + canon_of(chosen) + ", which "
                                  "pays them all";
        }
        pv.plan = chosen;
    }
    else { pv.plan = std::move(pinned); }
    if (trial_result) { trial(pv.plan, &pv.dropped, nullptr, &pv.failed, &pv.dropped_reasons); }
    return pv;
}

// Route pre-combat (and second-main) decisions through the full-depth
// commit-the-line search instead of SolveWithLookahead, so "depth N" means fully
// searching N complete turns. This is now the DEFAULT engine (validated by the
// overnight A/B: better-or-equal on every case, 0 regressions). Set MTG_LEGACY_SEARCH
// to opt back into the old SolveWithLookahead baseline -- the held-out reference kept
// reproducible for future A/Bs. (The old MTG_FULL_DEPTH opt-in is gone; setting it is
// harmless as full depth is the default now.)
static const bool s_full_depth = !EnvOn("MTG_LEGACY_SEARCH");
// MTG_ONE_APPLIER_D0_BP (TRANSITION SUB-LEVER of MTG_ONE_APPLIER, DEFAULT OFF; =1 sends d0 breakpoint plans to the
// applier). One-applier step 3, report 6: a d0 runner plan that opens a breakpoint ("bp") goes to the applier with the
// d0 executor's inline breakpoint (TurnSolver::LiveD0InlineScope). PARKED OFF: it keeps the Breaching fixture at T6 but
// does not converge on d0 averages yet (78 d0 smoke configs vs GT: net +98 turns, 417 won->lost, against +15 / 175 with
// it off) -- the executor's second pass follows more classes (note_draw_engine: the site-6 Puresteel draw, kittyv3 d0
// gi 4) than the d0 branch mirrors. logs/one-applier/step3-report-6.md. Report 8: the extra drop the apply opens
// (LandDropNewlyOpen) now asks for the second pass, mazesend d0 +99 -> +8; the arm is net -263 turns vs GT but loses 239 games
// the executor won (cyclone 81, snow 21, worldfire 19, ...) against 34 with it off, so it stays OFF (report 8 lists the
// per-deck causes). Step 4 (DEFAULT ON under the lever since): a deferred occurrence the d0 executor leaves to its second
// pass (plain cantrip / trick / equip draw) is EMPTY in the live apply and asks for that pass (TurnSolver's
// g_live_d0_pass2_handoff), so a drawn land is played by the second pass's land block as the executor plays it. d0 screen
// (78 configs, 78,100 games vs GT): ON net -405 turns, won->lost 110, lost->won 365 (net +255 wins); OFF -248 / 35 / 238
// (+203). Cyclone and worldfire no longer move; snow (+28, w->l 20: the site-8 truncate shape) remains.
// logs/one-applier/step4-report.md. Deleted with MTG_ONE_APPLIER in step 4.
static bool D0BpOnApplier() { static const bool v = EnvOn("MTG_ONE_APPLIER_D0_BP", true); return v; }

// MTG_ONE_APPLIER's FIRST-ENTRY key (the phase the last TakeTurn entry played; one_applier_verdict's "entry2"). File
// scope so a trial game (RolloutWinTurnFrom) can start from a clean key and hand the outer game's key back: a trial's
// state is a copy at a reused stack address, so a trial that ended in the phase the next trial starts in would read the
// next trial's first entry as a second one (report 8). Deleted with MTG_ONE_APPLIER in step 4.
struct OneApplierPhaseKey { const GameState* s = nullptr; unsigned long long seed = 0; int seq = -1; bool pre = false; };
static thread_local OneApplierPhaseKey t_one_applier_last;

// MTG_EXEC_FAILED_CAST_NO_RESOLVE (DEFAULT OFF -- the re-solve after a no-op cast is DELIBERATE, see
// HISTORY below; =1 is a measurement arm only). The
// executor's UNCOMMITTED draw-engine branch -- no committed line, which is every d0-runner turn --
// armed the post-cast breakpoint re-solve (resolve_draw_breakpoint) whether or not the cast was PAID.
// The committed branch has checked cast_paid since step 31, and ApplyPlanDirect's apply_one returns
// on a failed payment before any arming, so an unpaid cast opening a breakpoint was an executor-only
// event: the turn was re-solved as though Apex of Power's exile had resolved when it had not
// (dragonstorm_smoke_d0_s1001 gi533 T5). Off the main-loop sites AND the nested continuation loop
// (whose "phantom spin" on a failed Apex is what kMaxDrawBreakpointCalls bounds). A failed cast still
// leaves note_draw_engine's d0 second pass in place, so the turn is re-solved -- after the plan's
// remaining casts rather than in the middle of them.
// HISTORY THE A/B MUST WEIGH: step 31 (dfc11ec41, 2026-10-01) measured exactly this gate on the
// uncommitted path at +1351 turns on dragonstorm d0 over the overnight tier (+4 searched), on an
// engine that still cast Apex sets in raw hand order. See docs/design/executor-ritual-payable-order.md.
static bool ExecFailedCastNoResolve()
{
    static const bool on = EnvOn("MTG_EXEC_FAILED_CAST_NO_RESOLVE");   // DEFAULT OFF (step 31: +1351 when on)
    return heurarm::Flag(heurarm::EXEC_FAILED_CAST_NO_RESOLVE, on);
}

// A re-derived breakpoint continuation's cast section owes its own line: the executor twin of ApplyPlanDirect's
// cont_line_armed binding (TurnSolver.cpp), for the continuation appliers that do not replay a committed record
// (resolve_draw_breakpoint, the pod chain, site 9). Bound right before the section's cast loop -- after its
// CastSectionUnlock opened and its position-0 reveal outlets ran, both of which the rollout pays outside the
// line -- to what the outer line still owes, less the casts the continuation takes over from `invoker` (the list
// whose hold is being carried), plus the continuation's casts (ContinuationLineOwed, the rollout's same helper).
static void ExecBindContinuationLine(const GameState& state, const std::vector<Action>* invoker,
                                     const std::vector<Action>& acts,
                                     std::optional<LineUnpaidCostScope>& luc,
                                     std::optional<LineOpensUnseenScope>& lou,
                                     std::optional<LineUnseenCarriedScope>& luk,
                                     std::optional<LineReducerCreditScope>& lrc,
                                     std::optional<LineSeqScope>& lsq)
{
    const ManaCost owed = ContinuationLineOwed(state, g_line_unpaid_cost, invoker, acts);
    bool carried = false;
    const bool unseen = ContinuationOpensUnseen(state, invoker, acts, carried);
    luc.emplace(owed);
    lou.emplace(unseen);
    luk.emplace(carried);
    BindContinuationLineSeeds(state, acts, lrc, lsq);   // MTG_CONT_LINE_KEEP / _SEQ (rollout twin: cont_line_armed)
}

// Commit-the-line fidelity oracle (MTG_FD_ORACLE): when a recomputed line's searched
// win exceeds an earlier line's, the committed line we just replayed did NOT realise
// its predicted win — a rollout/real-execution divergence. Flag the seed + turn so it
// can be traced. Only meaningful with s_full_depth.
static const bool s_fd_oracle = EnvOn("MTG_FD_ORACLE");
// MTG_FD_TRACE=1 (print-only, default off): narrate the commit-the-line executor -- the line each
// pre-combat main computes (win, searched depth, verified / refuted, phases kept), every phase that
// POPS a committed plan instead of searching, the fallback searches, and the --choices-then-auto
// hand-back's inherited line. Added for the Session 30 hand-off audit (claude_s11_gi10 T4 frame 1:
// no search ran after the hand-back at all).
static const bool s_fd_trace = EnvOn("MTG_FD_TRACE");
static std::string FdPlanText(const TurnSolver::Plan& p)
{
    std::string s = p.land_decided ? (p.land_to_play.empty() ? "land=(defer)" : "land=" + p.land_to_play)
                                   : "land=(heuristic)";
    for (const Action& a : p.actions)
    {
        s += " + " + a.card_name.str();
        if (a.chosen_x > 0) { s += "(x" + std::to_string(a.chosen_x) + ")"; }
    }
    // The RECORDED continuation rides the phase too (replayed by the post-loop catch-all), and a
    // committed line whose projection depends on it reads as a plain cast list without this:
    // knights s1115 d3's T3 "Plains + Acclaimed Contender" only wins T4 WITH its recorded Vial.
    if (p.legend_keep_turn != 0) { s += " lkeep" + std::to_string(static_cast<int>(p.legend_keep_turn)); }   // Boars LK
    if (p.upkeep_legend_keep_choice >= 0) { s += " ulkeep" + std::to_string(static_cast<int>(p.upkeep_legend_keep_choice)); }   // LK3
    if (!p.breakpoint_actions.empty())
    {
        s += " | bp[";
        for (const Action& a : p.breakpoint_actions)
        {
            s += "k" + std::to_string(static_cast<int>(a.kind));
            if (a.rec_bp_ord != 0) { s += "@" + std::to_string(a.rec_bp_ord); }   // its main-level segment
            s += ":" + a.card_name.str() + " ";
        }
        s += "]";
    }
    if (p.bp_choice >= 0) { s += " bp_choice=" + std::to_string(p.bp_choice) + "@" + std::to_string(p.bp_at); }
    if (p.bp_choice >= 0 && !p.bp_pre.empty())   // MTG_BP_DEV_SEQ: the sequence's earlier entries
    {
        s += " pre=[";
        for (std::size_t i = 0; i < p.bp_pre.size(); ++i) { s += (i ? "," : "") + std::to_string(p.bp_pre[i]); }
        s += "]";
    }
    return s;
}

// Breakpoint lockstep trace: BpTraceEnabled() in EngineFlags.h (shared with TurnSolver).

// Enumerate-all-earliest-wins rule-miner (MTG_DUMP_EWINS): at each REAL pre-combat main,
// emit one JSON line ({"ewins":...}) scoring every candidate top-level play by the earliest
// full-game win it leads to (TurnSolver::EnumerateEarliestWins). Feeds the analyzer's
// heuristic-grounding pattern analysis (scripts/analyze_earliest_wins.py). EXPENSIVE -- run
// single-threaded on a few games. MTG_DUMP_EWINS_TURN limits it to one decision turn (default
// 1 = opening only, to bound cost; 0 = every turn). Set MTG_SEARCH_ORDER=1 to also expand
// cast orderings. Inert (zero overhead) unless MTG_DUMP_EWINS is set.
static const bool s_dump_ewins = EnvOn("MTG_DUMP_EWINS");
static const int  s_dump_ewins_turn = []{
    const char* e = std::getenv("MTG_DUMP_EWINS_TURN"); return e ? std::atoi(e) : 1;
}();

// Learned-eval LABEL GENERATION (MTG_DUMP_EVAL_ROWS=<file>, MTG_EVAL_ROWS_K=<K>): at each REAL
// pre-combat main, run EnumerateEarliestWins K times under RESHUFFLED remaining libraries and emit
// one row per candidate plan for the offline eval-model trainer. This de-clairvoys the label: the
// search reads the real library order (clairvoyant), so averaging its earliest-win over K independent
// future draw orders marginalises the draw out -- the plan's EXPECTED win turn, which is what a
// non-clairvoyant policy should predict (the same "blind rollout" trick the mulligan trainer uses).
// Features are the NON-CLAIRVOYANT ExtractMidGameFeatures of the ORIGINAL state (reshuffle-invariant).
// Row: "<label> <feat0> ... <featN> <seed> <turn>". Losses count as max_turns+1 (the primary metric).
// EXPENSIVE (K x full search per decision) -- run on a bounded set of games. Inert unless set.
// See docs/design/learned-d0-policy.md.
static const char* s_eval_rows_path = std::getenv("MTG_DUMP_EVAL_ROWS");
// Leaf VALUE label dump (MTG_DUMP_VALUE_ROWS=<file>): one row per POSITION whose label is the
// de-clairvoyed DEEP-SEARCH win turn from here (avg over K reshuffles of EnumerateEarliestWins'
// report.earliest = the best achievable win turn). Features are the POSITION only (null plan). This
// is the training target for the value model that replaces the search's horizon rollout with the
// searched result. Shares the same K-reshuffle loop as the eval dump. See learned-d0-policy.md.
static const char* s_value_rows_path = std::getenv("MTG_DUMP_VALUE_ROWS");
// The rows header's first token names the FEATURIZER the rows were extracted under: every label dump
// writes kFeaturizerCurrent (whatever the live sidecar's model reads -- a GENERATOR fits the next model on
// the current read), and the trainers (scripts/attic/train_eval_model.py rows_featurizer) stamp it into
// the model they write, so a leaf goes live with the semantics it was trained on. The token is "label"
// for featurizer 1 (the historical header) and "label:featurizer=N" otherwise; every rows reader takes
// the feature names as tokens [1:-2] and discards this one, so no reader changes. A mixed file (two
// headers that differ) is refused by scripts/valueleaf.sh phase_split.
static std::string RowsHeaderLabel()
{
    return kFeaturizerCurrent == kFeaturizerPlaceholder
         ? std::string("# label")
         : "# label:featurizer=" + std::to_string(kFeaturizerCurrent);
}
// MTG_VALUE_LABEL_BNB: DEFAULT ON; =0 disables. The value row consumes ONLY report.earliest (the MIN
// over candidates), so carrying the running incumbent as the cross-candidate cutoff is lossless for
// that label while cutting the work -- the same bound FSLineTail already carries between siblings.
// Under the horizon ladder it also stops the ladder at the first winning pass.
//
// This flag shipped OFF for a day because it measured as producing EARLIER labels than the unpruned
// arm (6->4, 7->6.33) -- impossible for a sound search, so it was quarantined as evidence of a latent
// bug rather than adopted. It was evidence of exactly that, but the bug was in the UNPRUNED arm: the
// labeller called FSLineWin outside the ladder its first-win shortcut requires, so it returned *a*
// win rather than *the earliest*. B&B's tight cutoff narrowed the horizon and accidentally restored
// the premise, which is why the "pruned" arm looked better -- it was the less broken one.
//
// With MTG_LABEL_LADDER (default ON) the premise holds in both arms and B&B is measured LOSSLESS:
// identical labels on all 7 suite decks, 0.99x-1.72x faster (test/label_bnb_check.sh).
// See docs/design/label-horizon-ladder.md.
static const bool  s_value_label_bnb = EnvOn("MTG_VALUE_LABEL_BNB", true);
static const int   s_eval_rows_k    = []{ const char* e = std::getenv("MTG_EVAL_ROWS_K");
                                          int v = (e && *e) ? std::atoi(e) : 8; return v < 1 ? 1 : v; }();
// MTG_EVAL_ROWS_ROLLOUT: label candidates by a non-clairvoyant greedy d0 rollout instead of the
// clairvoyant earliest-win search (stops the oracle over-crediting durdle lines a real d0 can't
// realise). Affects the label from EnumerateEarliestWins -> use for EVAL-row dumps only, NOT value
// dumps (the value model wants the searched label). See learned-d0-policy.md (antilife d0).
static const bool  s_eval_rows_rollout = EnvOn("MTG_EVAL_ROWS_ROLLOUT");
// MTG_EVAL_ROLLOUT_DEPTH: per-turn lookahead of the rollout policy (default 0 = greedy d0 = imitate
// baseline; >0 distils a stronger policy, for weak-baseline decks like hinata). See learned-d0-policy.md.
static const int   s_eval_rollout_depth = []{ const char* e = std::getenv("MTG_EVAL_ROLLOUT_DEPTH");
                                              return (e && *e) ? std::atoi(e) : 0; }();
// MTG_EVAL_ROWS_HONEST: with MTG_EVAL_ROLLOUT_DEPTH>0, make the rollout continuation a full-strength
// NON-clairvoyant teacher -- its per-turn lookahead plans against a reshuffled unseen library and
// resolves against the true order (see g_honest_teacher). Without this, rollout_depth>0 is a
// clairvoyant deep search (reads the real future) and is WORSE than greedy. See learned-d0-policy.md.
static const bool  s_eval_rows_honest = EnvOn("MTG_EVAL_ROWS_HONEST");
// MTG_SEARCHED_DISCARD: make the REAL cleanup discard a lookahead search (roll out each candidate
// discard, keep the one that preserves the earliest clairvoyant win; heuristic breaks ties) instead
// of the highest-MV heuristic. DEFAULT OFF (heuristic) => byte-identical. Measured (smoke 1001):
// neutral on every deck except Treasure Hunt, which got slightly WORSE (d3 +0.007, d5 +0.013 avg) --
// a train/serve mismatch (rollouts assume heuristic discards later, the real game searches them) plus
// clairvoyance, at real compute cost -- so it ships OFF pending a reproduced combo-discard win (the
// Dragonstorm "don't pitch Apex/Dragonstorm" case is absent from seed 1001). See ChooseDiscard.
// The cleanup discard is SEARCHED by default (MTG_SEARCHED_DISCARD=0 restores the pure heuristic).
// It shipped off for a year because it measured worse; both reasons turned out to be defects in how
// candidates were EVALUATED, not in searching them -- a trial state rolled out from mid-cleanup
// (fixed: RolloutWinTurnFrom / ResumeAt::Cleanup) and a committed line left stale by the deviation
// (fixed: s_discard_reline). With both fixed it is monotone-better: held-out overnight 39 games
// faster / 0 slower. See docs/design/searched-cleanup-discard.md.
static const bool  s_searched_discard = EnvOn("MTG_SEARCHED_DISCARD", true);
// REFUTED-FOLLOW -- DELETED 2026-09-30 (USER HARD RULE: no greedy decision anywhere in the search
// window, and the code that decides that way is deleted, not levered -- see
// docs/design/no-greedy-in-search-window.md). It stopped searching once a no-win was "proven" and
// played TurnSolver::Solve() for the rest of the game; it had been default OFF since 2026-09-17.
// MTG_BP_RESOLVE_LAND (default ON, =0 hatch; adopted 2026-09-17) -- a RE-SOLVED breakpoint continuation's
// LAND DROP. The plan-carried branch plays `extra.land_to_play` (see the TryPlaySpecificLand call
// under bp_searched_here); the re-solve branch underneath never did, because it used to call the
// greedy TurnSolver::Solve(), which never sets land_decided at all. Since the greedy deletion that
// branch calls SolveWithLookahead, whose plans DO carry a drop -- and the executor threw it away
// while still casting the spells the re-solve funded WITH it. Measured signature (hinata
// regression d3 s3003 gi=111, T7): the continuation declares Soulfire Eruption at {6}{R}{R}{R},
// the pool comes up exactly one mana short with the Mountain still in hand and the drop unused,
// and TapForCost DROPS the cast whole. Same fix at the pod trailing-pass twin.
static bool BpResolveLandEnabled()
{
    static const bool on = EnvOn("MTG_BP_RESOLVE_LAND", true);
    return on;
}
// Drop the committed line when the searched discard deviates from the heuristic pick (the line was
// searched assuming the heuristic shed). MTG_DISCARD_RELINE=0 keeps replaying the stale line.
static const bool  s_discard_reline    = EnvOn("MTG_DISCARD_RELINE", true);
// MTG_DISCARD_NODE (docs/design/searched-discard-as-search-node.md): the probe is RETIRED -- the
// cleanup shed is decided IN-SEARCH (Plan::discard_choice, replayed by the lockstep pin above) or
// by the provider's top pick; the out-of-band trial games never run. DEFAULT ON (user, 2026-08-06:
// the probe is an oracle replacing search judgment -- neither of the two sanctioned roles; its
// measured value, hinata +0.005..0.010 / antilife +0.007..0.008 on train seeds, is accepted as
// the price of removing the class). =0 is the exact legacy hatch (probe + reline restored).
static const bool  s_discard_node      = EnvOn("MTG_DISCARD_NODE", true);

// Positions dropped because their label search was cut short (see EarliestWinReport::truncated).
// A bounded run that silently emits fewer rows reads as "covered everything" when it did not, so
// this is reported at exit whenever it is non-zero -- the repo's no-silent-caps rule.

namespace execgreedy
{
inline bool Enabled() { static const bool v = EnvOn("MTG_M2_YIELD_STATS"); return v; }
inline std::atomic<unsigned long long> g_exec[12] = {};
inline std::atomic<unsigned long long> g_rollout{0}, g_bp{0};
// CAUSE split of the executor breakpoint re-solve (its searched half is g_bp_searched): BASE (an
// occurrence the plan did NOT target -- no searched continuation at THIS breakpoint -- re-solved on an
// unverified line by design: the rollout scored the canon there, the executor's stronger solver decides)
// versus MISMATCH (THIS occurrence carried the plan's searched continuation and the executor could not
// replay it: bp_seen counting drifted, or bp_choice overran the re-enumerated list). MISMATCH is a
// realized-vs-scored DIVERGENCE and must read zero. (Until 2026-10-17 the split read "the plan carries a
// choice", so every untargeted occurrence of a plan targeting ANOTHER one read as a mismatch; the real
// ones were all downstream of such an occurrence re-solved BEFORE the target -- now mirrored.) A
// [bp-mismatch] line names each MISMATCH under MTG_M2_YIELD_STATS.
inline std::atomic<unsigned long long> g_bp_base{0}, g_bp_mismatch{0};
// Executor breakpoint continuations REDIRECTED to the searched re-solve (MTG_EXEC_BP_SEARCHED,
// 2026-09-05): these used to be the g_bp greedy fallbacks. g_bp now counts only fallbacks that
// actually ran GREEDY (rollout twins, or the lever's =0 hatch) -- the number the user's
// "no greedy decisions" bar reads, which must be zero in real play at defaults.
inline std::atomic<unsigned long long> g_bp_searched{0};
// ...and of those, the re-solves whose chosen plan carries a POST-APPLY pin -- or a PAYMENT pair (tap mode,
// fresh-spend) different from the committed plan's -- a state pin read in this
// turn's combat / cleanup / next upkeep, the dork attack/hold choice, or the end-of-main sweep / Land's
// Edge count / dig (CARRIED) -- and, checked at the end-of-main hand-over (RecordReSolveRealized), how
// many of those were NOT in force there (UNREALIZED: the executor would play a combat / end step the
// re-solve did not score). Until 2026-10-17 the executor adopted none of them, so UNREALIZED == CARRIED;
// it adopts them now (adopt_resolve_post_apply in TakeTurn) and UNREALIZED must read zero. DIG-UNRUN
// counts a carried dig pin (0/1) on a phase where the executor runs no reactive dig loop at all (a
// committed line's main, or main 2): the loop, not just its pin, is absent there -- a disclosed residual.
// Diagnostic; see docs/design/no-greedy-in-search-window.md.
inline std::atomic<unsigned long long> g_bp_searched_pin_carried{0};
inline std::atomic<unsigned long long> g_bp_searched_pin_unrealized{0};
inline std::atomic<unsigned long long> g_bp_searched_dig_unrun{0};
inline bool CarriesPostApplyPin(const TurnSolver::Plan& p)
{
    return p.lackey_choice >= 0 || p.fling_victim_choice != -1
        || p.tectonic_mode_choice >= 0 || p.tectonic_keep_choice >= 0 || p.bruna_gather_choice >= 0
        || p.combat_aura_swap_choice >= 0 || p.attack_attach_choice >= 0 || p.fb_hold_choice >= 0
        || p.attack_reanimate_choice >= 0 || p.attack_choose_mode_choice >= 0 || p.combat_dig_choice >= 0
        || p.attack_land_search_choice >= 0 || p.combat_crack_choice >= 0 || p.discard_choice >= 0
        || p.vial_charge_choice >= 0 || p.saga_target_choice >= 0 || p.upkeep_land_search_choice >= 0
        || p.grace_choice >= 0 || p.upkeep_gy_reanimate_choice >= 0 || p.demon_trigger_choice >= 0
        || p.upkeep_responses || p.main_preparation || p.upkeep_tutor_choice >= 0 || p.upkeep_horn_choice >= 0 || p.upkeep_legend_keep_choice >= 0 || p.miracle_choice >= 0 || p.suspend_tutor_choice >= 0 || p.echo_choice >= 0
        || p.doth_put_choice >= 0 || p.eot_face_up_choice >= 0 || p.crossing_land_choice >= 0
        || p.atk_dork_release >= 0 || p.combat_landfall_target_choice >= 0 || p.landfall_target_choice >= 0
        || p.cast_trigger_target_choice >= 0
        || p.combat_transform_choice >= 0
        || p.militia_pride_pay_choice >= 0 || p.well_combat_pay >= 0
        || p.mihail_pay_choice.IsPinned() || p.mihail_pay_choice.PaySpare() || !p.prophets_sac_choice.empty()
        || dmgrx::HasCombatPins(p.reflect_targets)
        || p.militia_pride_pay_choice >= 0 || p.attack_put_choice != -1 || p.legend_keep_turn != 0
        || p.sweep_choice >= 0 || p.le_fire_choice >= 0 || p.dig_choice == 0 || p.dig_choice == 1;
}
// A re-solve's payment pair (tap mode, fresh-spend) matters exactly when it differs from the committed
// plan's, which the executor had installed for the phase.
inline bool PaymentPairDiffers(const TurnSolver::Plan& x, const TurnSolver::Plan& committed)
{ return x.tapmode_choice != committed.tapmode_choice || x.freshmode_choice != committed.freshmode_choice; }
inline void RecordReSolvePins(const TurnSolver::Plan& p, const TurnSolver::Plan& committed)
{
    if (!Enabled()) { return; }
    if (CarriesPostApplyPin(p) || PaymentPairDiffers(p, committed))
    { g_bp_searched_pin_carried.fetch_add(1, std::memory_order_relaxed); }
}
// At the end-of-main hand-over: every pin the LAST searched re-solve carried, compared with what the
// realised combat / cleanup / next turn will read. `dig_runs` = the executor runs its reactive dig loop in
// this phase (main 1 off a committed line), which then reads the re-solve's dig_choice.
inline void RecordReSolveRealized(const GameState& s, const TurnSolver::Plan& p, const TurnSolver::Plan& committed,
                                  int discard_pin, int vial_pin, int dork_pin, int le_fire_pin, bool dig_runs)
{
    if (!Enabled() || !(CarriesPostApplyPin(p) || PaymentPairDiffers(p, committed))) { return; }
    bool ok = true;
    // The payment pair in force for the rest of the phase must be the re-solve's (PlanPaymentPinScope).
    if (g_scripted_tapmode != p.tapmode_choice || g_scripted_freshmode != p.freshmode_choice) { ok = false; }
    if (p.lackey_choice >= 0           && s.scripted_cheat_choice != p.lackey_choice)              { ok = false; }
    if (p.fling_victim_choice != -1    && s.scripted_fling_victim != p.fling_victim_choice)        { ok = false; }
    if (p.tectonic_mode_choice >= 0    && s.scripted_tectonic_mode != p.tectonic_mode_choice)      { ok = false; }
    if (p.tectonic_keep_choice >= 0    && s.scripted_tectonic_keep != p.tectonic_keep_choice)      { ok = false; }
    if (p.bruna_gather_choice >= 0     && s.scripted_bruna_gather != p.bruna_gather_choice)        { ok = false; }
    if (p.combat_aura_swap_choice >= 0 && s.scripted_combat_aura_swap != p.combat_aura_swap_choice) { ok = false; }
    if (p.attack_attach_choice >= 0    && s.scripted_attack_attach != p.attack_attach_choice)      { ok = false; }
    if (p.attack_reanimate_choice >= 0 && s.scripted_attack_reanimate != p.attack_reanimate_choice) { ok = false; }
    if (p.attack_choose_mode_choice >= 0 && s.scripted_attack_choose_mode != p.attack_choose_mode_choice) { ok = false; }
    if (p.combat_dig_choice >= 0       && s.scripted_combat_dig != p.combat_dig_choice)            { ok = false; }
    if (p.fb_hold_choice >= 0          && s.scripted_fb_hold != p.fb_hold_choice)                  { ok = false; }
    if (p.attack_land_search_choice >= 0 && s.scripted_attack_land_search != p.attack_land_search_choice) { ok = false; }
    if (p.combat_crack_choice >= 0     && s.scripted_combat_land_search_crack != p.combat_crack_choice) { ok = false; }
    if (p.combat_landfall_target_choice >= 0
        && s.scripted_combat_landfall_target != p.combat_landfall_target_choice)                   { ok = false; }
    if (p.combat_transform_choice >= 0
        && s.scripted_combat_transform != p.combat_transform_choice)                               { ok = false; }
    if (p.militia_pride_pay_choice >= 0
        && s.scripted_militia_pride_pay != p.militia_pride_pay_choice)                               { ok = false; }
    if (p.well_combat_pay >= 0 && s.scripted_well_combat_pay != p.well_combat_pay)                  { ok = false; }
    if (p.mihail_pay_choice.IsPinned()
        && s.scripted_mihail_pay_choice != p.mihail_pay_choice)                                         { ok = false; }
    if (!p.prophets_sac_choice.empty()
        && s.scripted_prophets_sac != p.prophets_sac_choice)                                       { ok = false; }
    if (dmgrx::HasCombatPins(p.reflect_targets)
        && s.scripted_combat_reflect != dmgrx::CombatPinsOf(p.reflect_targets))                    { ok = false; }
    if (p.attack_put_choice != -1 && s.scripted_attack_put != p.attack_put_choice)                 { ok = false; }
    if (p.legend_keep_turn != 0 && LegendKeepNow(s) != p.legend_keep_turn)                          { ok = false; }
    if (p.upkeep_legend_keep_choice >= 0 && LegendKeepUpkeepPin(s) != p.upkeep_legend_keep_choice)   { ok = false; }
    if (p.landfall_target_choice >= 0  && LandfallTargetPinFor(s) != p.landfall_target_choice)     { ok = false; }
    if (p.cast_trigger_target_choice >= 0 && CastTriggerTargetPinFor(s) != p.cast_trigger_target_choice) { ok = false; }
    if (p.saga_target_choice >= 0      && s.scripted_saga_target != p.saga_target_choice)          { ok = false; }
    if (p.grace_choice >= 0            && s.scripted_grace_choice != p.grace_choice)               { ok = false; }
    if (p.upkeep_gy_reanimate_choice >= 0
        && s.scripted_upkeep_gy_reanimate != p.upkeep_gy_reanimate_choice)                       { ok = false; }
    if (p.upkeep_responses && (s.scripted_upkeep_responses != p.upkeep_responses || s.upkeep_response_cursor != 0)) { ok = false; }
    if (p.upkeep_tutor_choice >= 0 && s.scripted_upkeep_tutor != p.upkeep_tutor_choice)            { ok = false; }
    if (p.upkeep_horn_choice >= 0 && s.scripted_upkeep_horn != p.upkeep_horn_choice)               { ok = false; }
    if (p.miracle_choice >= 0 && s.scripted_miracle_choice != p.miracle_choice)                    { ok = false; }
    if (p.suspend_tutor_choice >= 0 && s.scripted_suspend_tutor != p.suspend_tutor_choice)          { ok = false; }
    if (p.demon_trigger_choice >= 0 && s.scripted_demon_trigger != p.demon_trigger_choice)      { ok = false; }
    if (p.upkeep_land_search_choice >= 0 && s.scripted_upkeep_land_search != p.upkeep_land_search_choice) { ok = false; }
    if (p.echo_choice >= 0             && s.scripted_echo != p.echo_choice)                        { ok = false; }
    if (p.doth_put_choice >= 0         && s.scripted_doth_put != p.doth_put_choice)                { ok = false; }
    if (p.eot_face_up_choice >= 0      && s.scripted_eot_face_up != p.eot_face_up_choice)          { ok = false; }
    if (p.crossing_land_choice >= 0    && s.scripted_crossing_lands != p.crossing_land_choice)     { ok = false; }
    if (p.discard_choice >= 0          && discard_pin != p.discard_choice)                         { ok = false; }
    if (p.vial_charge_choice >= 0      && vial_pin != p.vial_charge_choice)                        { ok = false; }
    if (p.atk_dork_release >= 0        && dork_pin != p.atk_dork_release)                          { ok = false; }
    if (le_fire_pin != p.le_fire_choice) { ok = false; }   // installed unconditionally (-1 = the rule)
    if (!ok) { g_bp_searched_pin_unrealized.fetch_add(1, std::memory_order_relaxed); }
    if ((p.dig_choice == 0 || p.dig_choice == 1) && !dig_runs)
    { g_bp_searched_dig_unrun.fetch_add(1, std::memory_order_relaxed); }
}
inline void Record(int depth, bool in_rollout)
{
    if (!Enabled()) { return; }
    if (depth < 0) { g_bp.fetch_add(1, std::memory_order_relaxed); return; }   // executor BREAKPOINT fallback
    if (in_rollout) { g_rollout.fetch_add(1, std::memory_order_relaxed); return; }
    if (depth >= 0 && depth < 12) { g_exec[depth].fetch_add(1, std::memory_order_relaxed); }
}
inline void RecordBpCause(bool had_choice)
{
    if (!Enabled()) { return; }
    (had_choice ? g_bp_mismatch : g_bp_base).fetch_add(1, std::memory_order_relaxed);
}
struct Dumper
{
    ~Dumper()
    {
        if (!Enabled()) { return; }
        std::fprintf(stderr, "=== EXECUTOR GREEDY Solve(): in-rollout=%llu breakpoint-fallback=%llu"
                     " (base=%llu MISMATCH=%llu searched-resolve=%llu, of which post-apply pin"
                     " CARRIED=%llu UNREALIZED=%llu DIG-UNRUN=%llu)"
                     " | REAL main-phase decisions by depth:", g_rollout.load(), g_bp.load(),
                     g_bp_base.load(), g_bp_mismatch.load(), g_bp_searched.load(),
                     g_bp_searched_pin_carried.load(), g_bp_searched_pin_unrealized.load(),
                     g_bp_searched_dig_unrun.load());
        bool any = false;
        for (int i = 0; i < 12; ++i)
        {
            const unsigned long long c = g_exec[i].load();
            if (c) { std::fprintf(stderr, "  d%d=%llu", i, c); any = true; }
        }
        if (!any) { std::fprintf(stderr, "  NONE"); }
        std::fprintf(stderr, "  ===\n");
    }
};
inline Dumper g_dumper;
}

// ---- ONE-APPLIER CENSUS (MTG_ONE_APPLY_CENSUS; see OneApplyCensus.h) ----------------------------------------------
// Armed in TakeTurn once a real main phase's plan is chosen (before the executor moves anything); compared at the
// phase's exit (GameEngine::MainPhase, PhaseEndScope). One record per real main phase that chose a plan: a second
// TakeTurn entry of the same phase (the d0 draw pass, a committed same-phase continuation, a restart) does NOT
// re-arm -- the search's applier resolves those continuations inside its one apply -- it is counted (`entries`).
namespace onecensus
{
namespace
{
#include "OneApplyStateDiff.inc"   // StateFieldDiff: which GameState members differ (full_eq=0 records only)
using Fields = std::vector<std::pair<std::string, std::string>>;

std::string Join(std::vector<std::string> v)
{
    std::sort(v.begin(), v.end());
    std::string o;
    for (const std::string& x : v) { if (!o.empty()) { o += "|"; } o += x; }
    return o;
}
std::string CardKey(const Card& c) { return std::to_string(c.m_number) + ":" + c.m_name.str(); }
std::string PermKey(const Permanent& p)
{
    return "c" + std::to_string(p.controller_index) + ":" + (p.is_token ? std::string("T") : std::to_string(p.card.m_number))
         + ":" + p.card.m_name.str();
}
std::string PermDetail(const Permanent& p)
{
    std::string d;
    for (const Counter& c : p.counters) { d += "k" + std::to_string(static_cast<int>(c.type)) + "=" + std::to_string(c.count) + " "; }
    auto add = [&](const char* n, int v) { if (v != 0) { d += std::string(n) + "=" + std::to_string(v) + " "; } };
    add("chg", p.charge_counters); add("verse", p.verse_counters); add("lore", p.lore_counters);
    add("stor", p.storage_counters); add("loy", p.loyalty); add("ice", p.ice_counters); add("age", p.age_counters);
    add("spore", p.spore_counters); add("fade", p.fade_counters); add("quest", p.quest_counters);
    add("hone", p.hone_counters); add("dmg", p.damage); add("tp", p.temp_power_bonus); add("tt", p.temp_tough_bonus);
    return d;
}
std::string Pool(const ManaPool& m)
{
    char b[128];
    std::snprintf(b, sizeof b, "w%d u%d b%d r%d g%d c%d *%d", m.white, m.blue, m.black, m.red, m.green, m.colorless, m.wild);
    return b;
}
// Field order = report priority: the FIRST differing field is the one the record leads with.
Fields Fingerprint(const GameState& s)
{
    Fields f;
    const Player& ap = s.ActivePlayer();
    f.emplace_back("lost", std::to_string(OpponentHasLost(s) ? 1 : 0) + "/" + std::to_string(SelfHasLost(s) ? 1 : 0));
    {
        std::string life, pc;
        for (const Player& p : s.players)
        {
            life += std::to_string(p.life) + "/";
            pc += std::to_string(p.poison_counters) + ":" + std::to_string(p.energy_counters) + ":"
                + std::to_string(p.rad_counters) + "/";
        }
        f.emplace_back("life", life);
        f.emplace_back("player_counters", pc);
    }
    {   // hand UNION staged (TakeTurn's tail returns unplayed staged cards to staged_cards; the copy has no tail)
        std::vector<std::string> h;
        for (const Card& c : ap.hand) { h.push_back(CardKey(c)); }
        for (const StagedCard& c : ap.staged_cards) { h.push_back(CardKey(c.card)); }
        f.emplace_back("hand", Join(h));
    }
    {
        std::vector<std::string> bf, tapped, det, att;
        // equipped_to / aura_attached_to hold the HOST's card.m_number (0 = unattached), not a battlefield index.
        auto host = [&](int num) -> std::string
        {
            for (const Permanent& h : s.battlefield) { if (h.card.m_number == num) { return PermKey(h); } }
            return "#" + std::to_string(num);
        };
        for (const Permanent& p : s.battlefield)
        {
            const std::string k = PermKey(p);
            bf.push_back(k);
            if (p.tapped) { tapped.push_back(k); }
            const std::string d = PermDetail(p);
            if (!d.empty()) { det.push_back(k + "{" + d + "}"); }
            if (p.equipped_to != 0) { att.push_back(k + ">" + host(p.equipped_to)); }
            if (p.aura_attached_to != 0) { att.push_back(k + ">>" + host(p.aura_attached_to)); }
        }
        f.emplace_back("battlefield", Join(bf));
        {
            std::vector<std::string> g;
            for (std::size_t i = 0; i < s.players.size(); ++i)
            { for (const Card& c : s.players[i].graveyard) { g.push_back("p" + std::to_string(i) + ":" + CardKey(c)); } }
            f.emplace_back("graveyard", Join(g));
        }
        {
            std::vector<std::string> e;
            for (const Card& c : s.exile) { e.push_back(CardKey(c)); }
            f.emplace_back("exile", Join(e));
        }
        f.emplace_back("tapped", Join(tapped));
        f.emplace_back("counters", Join(det));
        f.emplace_back("attach", Join(att));
    }
    f.emplace_back("float", Pool(s.floating_mana) + " | cre " + Pool(s.floating_creature_mana)
                            + " | big " + Pool(s.floating_bigspell_mana));
    {
        std::string lib = "n=" + std::to_string(ap.library.size()) + " top=";
        for (std::size_t i = 0; i < ap.library.size() && i < 8; ++i) { lib += std::to_string(ap.library[i].m_number) + ","; }
        f.emplace_back("library", lib);
    }
    f.emplace_back("land_drops", std::to_string(ap.lands_played_this_turn) + "/" + std::to_string(ap.bonus_land_drops_this_turn));
    f.emplace_back("spells_cast", std::to_string(s.spells_cast_this_turn));
    f.emplace_back("cards_drawn", std::to_string(ap.cards_drawn_this_turn));
    f.emplace_back("stack", std::to_string(s.stack.size()));
    f.emplace_back("m2_tail", s.m2_tail ? "1" : "0");
    f.emplace_back("suspended", std::to_string(ap.suspended_cards.size()));
    f.emplace_back("phased_out", std::to_string(s.phased_out_permanents.size()));
    f.emplace_back("opp_hand", std::to_string(s.Opponent().hand.size()));
    return f;
}

// The '|'-separated items of `a` not matched by an item of `b` (multiset difference, sorted).
std::string MultisetMinus(const std::string& a, const std::string& b)
{
    auto split = [](const std::string& x)
    {
        std::vector<std::string> v;
        std::size_t i = 0;
        while (i <= x.size())
        {
            const std::size_t k = x.find('|', i);
            const std::size_t e = k == std::string::npos ? x.size() : k;
            if (e > i) { v.push_back(x.substr(i, e - i)); }
            if (k == std::string::npos) { break; }
            i = k + 1;
        }
        std::sort(v.begin(), v.end());
        return v;
    };
    const std::vector<std::string> va = split(a), vb = split(b);
    std::vector<std::string> out;
    std::set_difference(va.begin(), va.end(), vb.begin(), vb.end(), std::back_inserter(out));
    std::string o;
    for (const std::string& x : out) { if (!o.empty()) { o += "|"; } o += x; }
    return o;
}

std::string Esc(const std::string& in, std::size_t cap = 600)
{
    std::string o;
    for (char c : in.substr(0, cap))
    {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (static_cast<unsigned char>(c) < 0x20) { o += ' '; }
        else { o += c; }
    }
    if (in.size() > cap) { o += "..."; }
    return o;
}

struct Pending
{
    const GameState* real = nullptr;
    int  seq = 0, turn = 0;
    bool pre = false;
    GameState copy;
    bool threw = false;
    std::string threw_what;
    std::string src, plan_text;
    bool verified = false, pinned = false;
    int  depth = 0, bp_mask = 0, entries = 1, bpch = -1, rec = 0;
    long long solve_calls0 = 0, solve_ns0 = 0, bp_res0 = 0, bp_mm0 = 0;
    std::chrono::steady_clock::time_point t_exec0{};
    double apply_ms = 0.0;
    // Step 1's log comparison: the executor's event stream from the arm to the phase end (the real logger's tap)
    // and the stream the copy's apply emitted through g_apply_logger (+ g_reveal_logger, as on the real state).
    GameLogger* real_log = nullptr;
    std::vector<std::string> exec_ev, apply_ev;
    // MTG_ONE_APPLIER's gate verdict for this phase (NoteOneApplier): "" = not evaluated, "apply" = the lever
    // applies the plan through ApplyPlan, else the reason it stays on the executor path.
    std::string one;
    // MTG_POST_APPLY_ORACLE's per-entry result (postapply::AuditScope): "<payments>:<findings>", '+'-joined per entry.
    std::string pa;
    // Item 2 (record-carrying plans only): does the copy's apply, in the recording world (ApplyPlanLive), make the
    // records the committed line carries? "eq" = identical records, "keq" = the same kinds / cards / nesting (record
    // metadata differs), else "ne:<committed> | <replayed>".
    std::string recm;
    // Item 3: the copy's live re-solve hook calls (onecensus::t_lr_trace), '|'-joined.
    std::string lr;
};
thread_local std::optional<Pending> t_pending;

std::mutex g_out_mu;
std::FILE* Out()
{
    static std::FILE* f = []() -> std::FILE*
    {
        // Value-carrying path (not a switch): where the records go; unset -> stderr.
        const char* p = std::getenv("MTG_ONE_APPLY_CENSUS_OUT");
        if (p == nullptr || *p == '\0') { return stderr; }
        std::FILE* o = std::fopen(p, "a");
        if (o == nullptr) { return stderr; }
        std::setvbuf(o, nullptr, _IOFBF, 1 << 20);   // one write(2) per record: concurrent processes append whole lines
        return o;
    }();
    return f;
}

void Emit(const Pending& p, const GameState* real_end, const char* status)
{
    const double exec_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - p.t_exec0).count();
    const double exec_solve_ms = static_cast<double>(t_solve_ns - p.solve_ns0) / 1e6;
    std::string j = "{\"job\":\"" + Esc(escstats::t_job ? escstats::t_job : "-") + "\",\"gi\":" + std::to_string(escstats::t_gi)
        + ",\"seed\":" + std::to_string(p.copy.game_seed) + ",\"turn\":" + std::to_string(p.turn)
        + ",\"seq\":" + std::to_string(p.seq) + ",\"phase\":\"" + (p.pre ? "m1" : "m2") + "\",\"status\":\"" + status
        + "\",\"src\":\"" + p.src + "\",\"verified\":" + (p.verified ? "1" : "0") + ",\"depth\":" + std::to_string(p.depth)
        + ",\"bp_mask\":" + std::to_string(p.bp_mask) + ",\"pinned\":" + (p.pinned ? "1" : "0")
        + ",\"bpch\":" + std::to_string(p.bpch) + ",\"rec\":" + std::to_string(p.rec)
        + ",\"entries\":" + std::to_string(p.entries)
        + ",\"exec_solves\":" + std::to_string(t_solve_calls - p.solve_calls0)
        + ",\"exec_bp_resolves\":" + std::to_string(t_bp_resolves - p.bp_res0)
        + ",\"exec_bp_mismatch\":" + std::to_string(t_bp_mismatch - p.bp_mm0);
    char tb[160];
    std::snprintf(tb, sizeof tb, ",\"apply_ms\":%.3f,\"exec_ms\":%.3f,\"exec_solve_ms\":%.3f,\"exec_net_ms\":%.3f",
                  p.apply_ms, exec_ms, exec_solve_ms, exec_ms - exec_solve_ms);
    j += tb;
    j += ",\"apply_threw\":" + std::string(p.threw ? "1" : "0");
    if (!p.one.empty()) { j += ",\"one\":\"" + p.one + "\""; }
    if (!p.pa.empty()) { j += ",\"pa\":\"" + p.pa + "\""; }
    if (!p.recm.empty()) { j += ",\"recm\":\"" + Esc(p.recm, 900) + "\""; }
    if (!p.lr.empty()) { j += ",\"lr\":\"" + Esc(p.lr, 400) + "\""; }
    if (p.threw) { j += ",\"threw_what\":\"" + Esc(p.threw_what) + "\""; }
    bool with_plan = real_end == nullptr || p.threw;   // the plan text rides only the records worth reading
    if (real_end != nullptr)
    {
        const Fields a = Fingerprint(*real_end), b = Fingerprint(p.copy);
        std::string diffs;
        int nd = 0;
        for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
        {
            if (a[i].second == b[i].second) { continue; }
            ++nd;
            if (!diffs.empty()) { diffs += ","; }
            diffs += "{\"f\":\"" + a[i].first + "\",\"exec\":\"" + Esc(a[i].second) + "\",\"apply\":\"" + Esc(b[i].second)
                   + "\",\"exec_only\":\"" + Esc(MultisetMinus(a[i].second, b[i].second))
                   + "\",\"apply_only\":\"" + Esc(MultisetMinus(b[i].second, a[i].second)) + "\"}";
        }
        const bool both_won = OpponentHasLost(*real_end) && OpponentHasLost(p.copy);
        j += ",\"equal\":" + std::string(nd == 0 ? "1" : "0") + ",\"both_won\":" + (both_won ? "1" : "0")
           + ",\"full_eq\":" + (boardid::BoardsEqual(*real_end, p.copy) ? "1" : "0")
           + (nd == 0 && !boardid::BoardsEqual(*real_end, p.copy)
                  ? ",\"full_ne\":\"" + Esc(StateFieldDiff(*real_end, p.copy)) + "\"" : std::string())
           + ",\"ndiff\":" + std::to_string(nd) + ",\"diffs\":[" + diffs + "]";
        with_plan = with_plan || nd != 0;
    }
    if (p.real_log != nullptr && real_end != nullptr)
    {
        auto digest_only = [](const std::vector<std::string>& v)
        {
            std::vector<std::string> o;
            for (const std::string& e : v) { if (e.empty() || e[0] != '~') { o.push_back(e); } }
            return o;
        };
        const bool leq = p.exec_ev == p.apply_ev;
        const bool deq = leq || digest_only(p.exec_ev) == digest_only(p.apply_ev);
        j += ",\"log_eq\":" + std::string(leq ? "1" : "0") + ",\"dlog_eq\":" + (deq ? "1" : "0")
           + ",\"log_ne\":" + std::to_string(p.exec_ev.size()) + ",\"log_na\":" + std::to_string(p.apply_ev.size());
        if (!leq)
        {
            auto join = [](const std::vector<std::string>& v)
            {
                std::string o;
                for (const std::string& e : v) { if (!o.empty()) { o += " ;; "; } o += e; }
                return o;
            };
            j += ",\"log_exec\":\"" + Esc(join(p.exec_ev), 2400) + "\",\"log_apply\":\"" + Esc(join(p.apply_ev), 2400) + "\"";
        }
    }
    if (with_plan) { j += ",\"plan\":\"" + Esc(p.plan_text, 900) + "\""; }
    j += "}\n";
    std::lock_guard<std::mutex> lk(g_out_mu);
    std::fputs(j.c_str(), Out());
    std::fflush(Out());
}

}   // namespace

// QUIET and ISOLATED (the mana oracle's precedent, manaoracle::AuditDecision): no logger / sink / chooser, not the
// real game; every per-game cache, the decision epoch and the work counters are swapped back on exit. The
// thread-local sequence/epoch values an apply bumps and later code reads are restored by hand. Shared by the
// census's copy apply and MTG_ONE_APPLIER's continuation probe.
struct CopyApplyIsolation
{
    RevealLogPause quiet;
    TurnSolver::ObserverIsolationScope isolate;
    const uint32_t hes = g_hand_entry_seq;
    const unsigned long long bpe = g_bp_event_epoch, str = g_summit_tap_resolutions, stbe = g_summit_tap_last_bp_epoch;
    const int sta = g_summit_tap_last_avail, stn = g_summit_tap_last_n;
    const bool stp = g_summit_tap_last_pinned;
    CopyApplyIsolation() = default;
    CopyApplyIsolation(const CopyApplyIsolation&) = delete;
    CopyApplyIsolation& operator=(const CopyApplyIsolation&) = delete;
    ~CopyApplyIsolation()
    {
        g_hand_entry_seq = hes; g_bp_event_epoch = bpe; g_summit_tap_resolutions = str; g_summit_tap_last_bp_epoch = stbe;
        g_summit_tap_last_avail = sta; g_summit_tap_last_n = stn; g_summit_tap_last_pinned = stp;
    }
};

// The shape of a record tree: kind, card and nesting of every record (Action::breakpoint_casts), in order.
std::string RecTreeKey(const std::vector<Action>& v)
{
    std::string o;
    for (const Action& a : v)
    {
        if (!o.empty()) { o += ","; }
        o += std::to_string(static_cast<int>(a.kind)) + ":" + a.card_name.str() + "@" + std::to_string(a.rec_bp_ord);
        if (!a.breakpoint_casts.empty()) { o += "(" + RecTreeKey(a.breakpoint_casts) + ")"; }
    }
    return o;
}
namespace
{
// Arm the census for this real phase: copy the state as the plan was chosen and apply the plan to the copy
// through the search's applier, isolated from everything the real game reads afterwards.
void Arm(const GameState& state, const TurnSolver::Plan& plan, bool pre, const char* src, bool verified, int depth,
         GameLogger* real_log, const TurnSolver::LiveResolveFn* live_resolve, int tail_seen0)
{
    if (t_pending)
    {
        if (t_pending->real == &state && t_pending->pre == pre && t_pending->seq == state.TurnSeq())
        { ++t_pending->entries; return; }
        if (t_pending->real_log != nullptr) { t_pending->real_log->SetTap(nullptr); }
        Emit(*t_pending, nullptr, "orphan");   // the phase-end hook never saw it (should not happen)
        t_pending.reset();
    }
    Pending& p = t_pending.emplace();
    p.real = &state; p.seq = state.TurnSeq(); p.turn = state.turn_number; p.pre = pre;
    p.src = src; p.verified = verified; p.depth = depth;
    p.pinned = plan.bp_choice >= 0 || !plan.breakpoint_actions.empty();
    p.bpch = plan.bp_choice; p.rec = static_cast<int>(plan.breakpoint_actions.size());
    p.plan_text = FdPlanText(plan);
    // Read before the isolation's RevealLogPause clears g_real_resolution: the real board's MTG_REAL_PAY_SCRIPT install.
    const bool real_pay_on = g_real_resolution && RealPayScriptOn() && !plan.actions.empty();
    {
        CopyApplyIsolation isolated;   // see the struct
        p.bp_mask = TurnSolver::PlanOpensBreakpointForTest(state, plan);
        p.copy = state;
        // The capture logger: digest-only (it records nothing structurally), its tap collects the copy's events.
        // Bound as BOTH loggers, as the real state will have them in step 2: g_apply_logger for the applier's own
        // lines, g_reveal_logger for the shared leaves (reveals, put-back notes, draw-trigger draws).
        GameLogger cap(true);
        if (real_log != nullptr)
        {
            cap.StartPhase(state.turn_number, pre ? "MAIN_1" : "MAIN_2");
            cap.SetTap(&p.apply_ev);
        }
        GameLogger* const reveal_saved = g_reveal_logger;
        if (real_log != nullptr) { g_reveal_logger = &cap; }
        const auto t0 = std::chrono::steady_clock::now();
        try
        {
            // MTG_REAL_PAY_SCRIPT (default off): the real board pays a dominated plan with the oracle's script on
            // both paths (AIEngine::TakeTurn's install_real_pay), so the forecast does too.
            std::optional<manaoracle::RealPayScope> real_pay;
            if (real_pay_on)
            {
                std::vector<manaoracle::PayOption> script;
                if (manaoracle::PlanPaymentScript(state, plan, pre, script)) { real_pay.emplace(p.copy, std::move(script)); }
            }
            ApplyLogScope bind(real_log != nullptr ? &cap : nullptr);
            std::vector<Action> replayed;
            t_lr_trace.clear();
            TurnSolver::LiveResolveScope lrs(live_resolve);   // the lever's re-solve hook (copy mode: no engine pins)
            TurnSolver::ApplyPlanLive(p.copy, plan, pre, &replayed, false, tail_seen0);
            p.lr = t_lr_trace;
            if (!plan.breakpoint_actions.empty())
            {
                if (replayed == plan.breakpoint_actions) { p.recm = "eq"; }
                else
                {
                    const std::string a = RecTreeKey(plan.breakpoint_actions), b = RecTreeKey(replayed);
                    p.recm = a == b ? "keq" : "ne:" + a + " | " + b;
                    // REPORT 7: the lever's `apply-rec-play` (a miss on a game not yet won) applies with RECORD PLAYBACK,
                    // so the census copy does too; "pb:" + the playback apply's records.
                    if (a != b && !OpponentHasLost(p.copy))
                    {
                        p.copy = state;
                        if (real_log != nullptr) { p.apply_ev.clear(); }
                        t_lr_trace.clear();
                        std::vector<Action> pb;
                        TurnSolver::ApplyPlanLive(p.copy, plan, pre, &pb, true, tail_seen0);
                        p.lr = t_lr_trace;
                        p.recm = "pb:" + std::string(RecTreeKey(pb) == a ? "keq:" : "ne:") + p.recm;
                    }
                }
            }
        }
        catch (const std::exception& e) { p.threw = true; p.threw_what = e.what(); }
        catch (...) { p.threw = true; p.threw_what = "(non-std exception)"; }
        p.apply_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        g_reveal_logger = reveal_saved;
        cap.SetTap(nullptr);
    }
    p.solve_calls0 = t_solve_calls; p.solve_ns0 = t_solve_ns;
    p.bp_res0 = t_bp_resolves; p.bp_mm0 = t_bp_mismatch;
    p.t_exec0 = std::chrono::steady_clock::now();
    p.real_log = real_log;
    if (real_log != nullptr) { real_log->SetTap(&p.exec_ev); }
}
}   // namespace

void NoteOneApplier(const GameState& state, bool is_pre_combat, const char* verdict)
{
    if (!t_pending || t_pending->real != &state || t_pending->pre != is_pre_combat || t_pending->seq != state.TurnSeq())
    { return; }
    // One verdict per entry, '+'-joined: a phase the executor re-enters (the d0 second pass) can be applied by the
    // lever on a later entry ("cont+apply").
    if (!t_pending->one.empty()) { t_pending->one += "+"; }
    t_pending->one += verdict;
}

void NotePayAudit(const GameState& state, bool is_pre_combat, const std::string& text)
{
    if (!t_pending || t_pending->real != &state || t_pending->pre != is_pre_combat || t_pending->seq != state.TurnSeq())
    { return; }
    if (!t_pending->pa.empty()) { t_pending->pa += "+"; }
    t_pending->pa += text;
}

void PhaseEnd(const GameState& state, bool is_pre_combat, bool exceptional)
{
    if (!t_pending || t_pending->real != &state || t_pending->pre != is_pre_combat || t_pending->seq != state.TurnSeq())
    { return; }
    if (t_pending->real_log != nullptr) { t_pending->real_log->SetTap(nullptr); }
    Emit(*t_pending, exceptional ? nullptr : &state, exceptional ? "exception" : "done");
    t_pending.reset();
}

PhaseEndScope::~PhaseEndScope()
{
    if (On()) { PhaseEnd(state, pre, std::uncaught_exceptions() != 0); }
}
}   // namespace onecensus

// ---- MTG_POST_APPLY_ORACLE (PostApplyOracle.h): audit the real board's payments after the phase's apply ----------
namespace postapply
{
namespace
{
std::atomic<long long> g_turns{0}, g_pays{0}, g_unpay{0}, g_foreign{0}, g_dom{0}, g_endfloat{0}, g_unmod{0};
struct Report
{
    ~Report()
    {
        if (!On()) { return; }
        std::fprintf(stderr, "=== POST-APPLY ORACLE: turns=%lld payments=%lld unpayable=%lld foreign_tap=%lld "
                             "dominated=%lld end_float=%lld unmodeled=%lld ===\n",
                     g_turns.load(), g_pays.load(), g_unpay.load(), g_foreign.load(), g_dom.load(), g_endfloat.load(),
                     g_unmod.load());
    }
} g_report;
std::mutex g_mu;
std::FILE* Out()
{
    static std::FILE* f = []() -> std::FILE*
    {
        // Value-carrying path (not a switch): where the findings go; unset -> stderr.
        const char* p = std::getenv("MTG_POST_APPLY_ORACLE_OUT");
        if (p == nullptr || *p == '\0') { return stderr; }
        std::FILE* o = std::fopen(p, "a");
        if (o == nullptr) { return stderr; }
        std::setvbuf(o, nullptr, _IOFBF, 1 << 16);
        return o;
    }();
    return f;
}
int FloatAll(const GameState& s)
{
    return s.floating_mana.Total() + s.floating_creature_mana.Total() + s.floating_bigspell_mana.Total();
}
// The permanents `post` shows newly tapped (by card number; tokens by index), as "name#num(cN)".
std::string NewlyTapped(const GameState& pre, const GameState& post, bool* foreign)
{
    std::string o;
    for (std::size_t i = 0; i < post.battlefield.size(); ++i)
    {
        const Permanent& q = post.battlefield[i];
        if (!q.tapped) { continue; }
        bool was_untapped = false, found = false;
        for (std::size_t k = 0; k < pre.battlefield.size(); ++k)
        {
            const Permanent& r = pre.battlefield[k];
            const bool same = q.is_token ? (r.is_token && k == i && r.card.m_name == q.card.m_name)
                                         : (!r.is_token && r.card.m_number == q.card.m_number);
            if (same) { found = true; was_untapped = !r.tapped; break; }
        }
        if (!found || !was_untapped) { continue; }
        if (foreign != nullptr && q.controller_index != post.active_player_index) { *foreign = true; }
        if (!o.empty()) { o += ","; }
        o += q.card.m_name.str() + "#" + std::to_string(q.card.m_number);
    }
    return o;
}
std::string OptText(const manaoracle::PayOption& o)
{
    std::string t;
    for (const TurnSolver::PreTap& p : o.taps) { if (!t.empty()) { t += ","; } t += p.name + "#" + std::to_string(p.num); }
    return t;
}
// The paying context the recorded payment was made in, re-installed for the oracle's tables.
struct PayCtxScope
{
    const Card* spell_saved; const Card* src_saved; bool pca_saved; int sac_saved;
    explicit PayCtxScope(const PayRec& r)
        : spell_saved(PayingSpellCard()), src_saved(PayingAbilitySource()), pca_saved(PayingCreatureAbility()),
          sac_saved(g_pay_sac_victim)
    {
        PayingSpellCard() = r.has_spell ? &r.spell : nullptr;
        PayingAbilitySource() = r.has_src ? &r.src : nullptr;
        PayingCreatureAbility() = r.creature_ability;
        g_pay_sac_victim = r.sac_victim;
    }
    ~PayCtxScope()
    {
        PayingSpellCard() = spell_saved; PayingAbilitySource() = src_saved; PayingCreatureAbility() = pca_saved;
        g_pay_sac_victim = sac_saved;
    }
};
}   // namespace

// TakeTurn's scope: arms the recorder for the REAL board and audits what it recorded when TakeTurn returns.
struct AuditScope
{
    GameState& st;
    const bool pre;
    const bool active;
    const GameState* saved_t = nullptr;
    std::vector<PayRec>* saved_r = nullptr;
    std::vector<PayRec> recs;
    int float0 = 0;
    const char* path = "exec";
    bool rollout = false;   // a trial game's phase (MTG_POST_APPLY_ORACLE_ROLLOUT)
    AuditScope(GameState& s, bool is_pre, bool armed, bool in_trial = false)
        : st(s), pre(is_pre), active(armed), rollout(in_trial)
    {
        if (!active) { return; }
        saved_t = t_target; saved_r = t_recs;
        t_target = &st; t_recs = &recs;
        float0 = FloatAll(st);
    }
    AuditScope(const AuditScope&) = delete;
    AuditScope& operator=(const AuditScope&) = delete;
    ~AuditScope()
    {
        if (!active) { return; }
        t_target = saved_t; t_recs = saved_r;
        if (std::uncaught_exceptions() != 0) { return; }   // a restart / an aborted phase: nothing settled to audit
        Audit();
    }
    void Audit()
    {
        g_turns.fetch_add(1, std::memory_order_relaxed);
        std::vector<std::string> findings;
        int n = 0;
        {
            onecensus::CopyApplyIsolation isolated;   // every table the oracle fills is the observer's, dropped on exit
            for (const PayRec& r : recs)
            {
                if (!r.ok) { continue; }
                ++n;
                const std::string bill = r.cost.ToString();
                const std::string who = r.has_spell ? r.spell.m_name.str() : r.has_src ? r.src.m_name.str() : "-";
                bool foreign = false;
                const std::string newly = NewlyTapped(r.pre, r.post, &foreign);
                if (foreign)
                {
                    g_foreign.fetch_add(1, std::memory_order_relaxed);
                    findings.push_back("FOREIGN-TAP " + who + " " + bill + " taps[" + newly + "]");
                }
                PayCtxScope ctx(r);
                std::vector<std::string> unmod;
                std::vector<manaoracle::PayOption> opts;
                try
                {
                    opts = manaoracle::MinimalPayments(r.pre, r.cost, r.for_creature, &unmod, r.creature_ability,
                                                       false, r.has_spell ? &r.spell : nullptr,
                                                       r.has_src ? &r.src : nullptr, r.sac_victim, 1, 0, true);
                }
                catch (...) { unmod.push_back("(threw)"); }
                if (opts.empty())
                {
                    if (unmod.empty())
                    {
                        g_unpay.fetch_add(1, std::memory_order_relaxed);
                        findings.push_back("UNPAYABLE " + who + " " + bill + " taps[" + newly + "]");
                    }
                    else { g_unmod.fetch_add(1, std::memory_order_relaxed); }
                    continue;
                }
                manaoracle::PayOption better;
                bool dom = false;
                try { dom = PostApplyRefineCheck(r.pre, r.post, r.cost, r.for_creature, r.creature_ability, better); }
                catch (...) { dom = false; }
                if (dom)
                {
                    g_dom.fetch_add(1, std::memory_order_relaxed);
                    findings.push_back("DOMINATED " + who + " " + bill + " taps[" + newly + "] better[" + OptText(better)
                                       + "]");
                }
            }
        }
        g_pays.fetch_add(n, std::memory_order_relaxed);
        // END-FLOAT IS PER PHASE, not per TakeTurn entry (step 3, report 6). Mana empties at the STEP's end, and one main
        // can take several TakeTurn entries (the d0 runner's second pass, the M2 fixpoint's re-entry): an entry that
        // ends with mana floating which a later entry of the same main spends floated nothing. So the float is measured
        // from the phase's FIRST entry, over the phase's cumulative payments, and a later entry that brings an earlier
        // entry's END-FLOAT down writes a record too ("entry" > 1), so the LAST record of a phase carries the phase's
        // final float. Before this, the d0 executor's first entry reported the float its second pass then spent (jumbo
        // d0 seed 1002 T4: entry 1 +2 {G}, Tooth and Nail's fetched Arbor Elf cast by entry 2 for {G}), while the
        // applier, casting the Elf inside its one apply, reported the phase's true +1 -- read as 54 "new" findings.
        struct PhaseAcc { const GameState* s = nullptr; unsigned long long seed = 0; int seq = -1; bool pre = false;
                          int entry = 0; int float0 = 0; int pays = 0; bool floated = false; };
        static thread_local PhaseAcc t_ph;
        const PhaseAcc cur{&st, static_cast<unsigned long long>(st.game_seed), st.TurnSeq(), pre};
        if (t_ph.s != cur.s || t_ph.seed != cur.seed || t_ph.seq != cur.seq || t_ph.pre != cur.pre)
        { t_ph = cur; t_ph.float0 = float0; }
        ++t_ph.entry;
        t_ph.pays += n;
        const int float1 = FloatAll(st);
        bool floated = false;
        if (t_ph.pays > 0 && float1 > t_ph.float0)
        {
            g_endfloat.fetch_add(1, std::memory_order_relaxed);
            findings.push_back("END-FLOAT +" + std::to_string(float1 - t_ph.float0) + " "
                               + onecensus::Pool(st.floating_mana));
            floated = true;
        }
        const bool supersedes = t_ph.entry > 1 && t_ph.floated;   // this entry's record replaces an earlier END-FLOAT
        t_ph.floated = floated;
        const std::string summary = std::to_string(n) + ":" + std::to_string(findings.size()) + path;
        if (onecensus::On()) { onecensus::NotePayAudit(st, pre, summary); }
        if (findings.empty() && !supersedes) { return; }
        std::string j = "{\"job\":\"" + onecensus::Esc(escstats::t_job ? escstats::t_job : "-") + "\",\"gi\":"
                      + std::to_string(escstats::t_gi) + ",\"seed\":" + std::to_string(st.game_seed)
                      + ",\"turn\":" + std::to_string(st.turn_number) + ",\"seq\":" + std::to_string(st.TurnSeq())
                      + ",\"phase\":\"" + (pre ? "m1" : "m2") + "\",\"entry\":" + std::to_string(t_ph.entry)
                      + ",\"path\":\"" + path + "\"" + (rollout ? ",\"rollout\":1" : "") + ",\"pays\":"
                      + std::to_string(n) + ",\"findings\":[";
        for (std::size_t i = 0; i < findings.size(); ++i)
        { j += (i ? "," : "") + std::string("\"") + onecensus::Esc(findings[i], 400) + "\""; }
        j += "]}\n";
        std::lock_guard<std::mutex> lk(g_mu);
        std::fputs(j.c_str(), Out());
        std::fflush(Out());
    }
};
}   // namespace postapply

static std::atomic<long long> g_label_positions_truncated{0};
static std::atomic<long long> g_label_positions_total{0};
static std::atomic<long long> g_label_drop_budget{0};
static std::atomic<long long> g_label_drop_demoted{0};
// SPLIT BY CAUSE, because the two want opposite responses and this report used to name only one of
// them. It said "label search hit the budget ceiling (MTG_VALUE_LABEL_BUDGET_MS)" for every drop,
// so on Snow -- where 100% of the drops were the completeness watermark, not the ceiling -- it sent
// a session to measure a 10x budget arm that came back byte-identical (280 rows, the same 328
// drops). An error message that names a knob reads as evidence that the knob is the cause; when it
// is only ONE possible cause it has to say which one actually fired.
struct LabelTruncationReport
{
    ~LabelTruncationReport()
    {
        const long long t = g_label_positions_truncated.load();
        if (t <= 0) { return; }
        const long long n = g_label_positions_total.load();
        const long long b = g_label_drop_budget.load();
        const long long d = g_label_drop_demoted.load();
        std::fprintf(stderr,
            "[label] DROPPED %lld of %lld positions (%.1f%%): their true win turn is unknown, so no "
            "row was written. BY CAUSE: budget-ceiling=%lld (raise MTG_VALUE_LABEL_BUDGET_MS to keep "
            "these) completeness-demoted=%lld (a prune under the report demoted a no-win -- the "
            "budget is IRRELEVANT to these; find what truncated and scope it out of the label path, "
            "see MTG_BP_CONDEMN_LABEL_SCOPE).\n",
            t, n, n ? (100.0 * static_cast<double>(t) / static_cast<double>(n)) : 0.0, b, d);
    }
};
static LabelTruncationReport g_label_trunc_report;

static void EmitEvalRows(const GameState& state, int max_turns, bool second_main)
{
    g_label_positions_total.fetch_add(1, std::memory_order_relaxed);
    // Per-candidate accumulator, keyed by a canonical plan string (stable across reshuffles).
    struct Acc { long long sum = 0; int count = 0; std::vector<std::string> casts, sac; std::string land; };
    std::map<std::string, Acc> acc;
    long long earliest_sum = 0; int earliest_n = 0;   // for the position VALUE label (avg report.earliest)
    for (int k = 0; k < s_eval_rows_k; ++k)
    {
        GameState s = state;
        // Reshuffle the REMAINING library so the label averages over future draw orders (de-clairvoy).
        // Deterministic per (seed, turn, k); k==0 also reshuffles, so the mean is over K independent
        // futures. EnumerateEarliestWins itself sets g_shuffle_eval, so its internal shuffles decouple.
        const uint64_t rs = state.game_seed
                          + 0x9E3779B97F4A7C15ULL * (static_cast<uint64_t>(k) + 1)
                          + 1000003ULL * static_cast<uint64_t>(state.turn_number);
        ShuffleUnseenFuture(s, rs); // keep cards the player knows (placed or revealed) for honest labels
        // Honest-teacher per-turn reshuffle (g_honest_teacher) folds shuffle_salt_search; vary it per
        // k so the K outer samples draw independent decoupled futures (else all k share one future).
        // Guarded to honest mode: leaves the non-honest rollout/searched dump path byte-unchanged.
        if (s_eval_rows_honest) { s.shuffle_salt_search = rs; }
        // B&B only when the per-candidate numbers are genuinely unused: value rows read
        // report.earliest alone, eval rows read every candidate. With BOTH dumps on, the eval rows
        // win and we pay the unpruned price -- a bounded candidate silently mislabels its row.
        const bool earliest_only = s_value_label_bnb && s_value_rows_path && !s_eval_rows_path;
        const auto k_t0 = s_decision_progress ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        const long long k_w0 = gamework::t_used;
        const TurnSolver::EarliestWinReport rep =
            TurnSolver::EnumerateEarliestWins(s, max_turns, second_main, s_eval_rows_rollout,
                                              s_eval_rollout_depth, s_eval_rows_honest,
                                              earliest_only);
        if (s_decision_progress)
        {
            std::fprintf(stderr, "[dprog] t%d LABEL k=%d ms=%.0f work=%lld earliest=%d truncated=%d %s\n", state.turn_number, k,
                         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - k_t0).count(),
                         gamework::t_used - k_w0, rep.earliest, rep.truncated ? 1 : 0, AlchemistComboRouteStatsBrief().c_str());
            std::fflush(stderr);
        }
        // TRUNCATED => DISCARD, never salvage. A budget-cut search reports max_turns+1, which is
        // byte-identical to "this position is unwinnable" -- so keeping the number would teach the
        // model that a position we could not AFFORD to solve is a position we cannot WIN from, and
        // that lie is worst exactly on the hardest positions, which are the ones worth learning.
        // Dropping the whole position (all K samples) rather than the offending sample keeps the
        // average over an unbiased K: an expensive position tends to truncate on most of its
        // samples, so averaging the survivors would quietly re-introduce the same bias.
        if (rep.truncated)
        {
            g_label_positions_truncated.fetch_add(1, std::memory_order_relaxed);
            // Both can be true on one report; count both so the shares are readable rather than
            // attributing a mixed drop to whichever cause happens to be tested first.
            if (rep.budget_overrun)       { g_label_drop_budget.fetch_add(1, std::memory_order_relaxed); }
            if (rep.completeness_demoted) { g_label_drop_demoted.fetch_add(1, std::memory_order_relaxed); }
            return;
        }
        const int e = (rep.earliest > 0 && rep.earliest <= max_turns) ? rep.earliest : (max_turns + 1);
        earliest_sum += e; ++earliest_n;
        // Belt-and-braces against the one way B&B could corrupt training data: under B&B a losing
        // candidate's win_turn is an upper bound, so accumulating it would write a wrong eval label.
        // The gate above already excludes that combination; this makes it structurally impossible
        // rather than a property of a condition written two screens away.
        if (rep.bounded_candidates) { continue; }
        for (const TurnSolver::EarliestWinCandidate& c : rep.candidates)
        {
            std::string key = c.land + "|" + c.fetch + "|";
            for (const std::string& n : c.cast_order) { key += n; key += ","; }
            key += "#";
            for (const std::string& n : c.sac_casts)  { key += n; key += ","; }
            Acc& a = acc[key];
            const int wt = (c.win_turn > 0 && c.win_turn <= max_turns) ? c.win_turn : (max_turns + 1);
            a.sum += wt; ++a.count;
            if (a.count == 1) { a.casts = c.cast_order; a.sac = c.sac_casts; a.land = c.land; }
        }
    }

    static std::mutex s_mtx;
    std::lock_guard<std::mutex> lk(s_mtx);

    // Position VALUE row: features are the board only (null plan), label = de-clairvoyed best win turn.
    if (s_value_rows_path && earliest_n > 0)
    {
        static std::ofstream v_out(s_value_rows_path, std::ios::app);
        static bool v_header = false;
        if (v_out.good())
        {
            if (!v_header)
            {
                v_out << RowsHeaderLabel();
                for (int i = 0; i < static_cast<int>(MidGameFeature::Count); ++i)
                { v_out << ' ' << MidGameFeatureName(static_cast<MidGameFeature>(i)); }
                v_out << " seed turn\n";
                v_header = true;
            }
            const std::vector<int> feat = ExtractMidGameFeatures(state, MidGamePlanSummary{}, kFeaturizerCurrent);
            v_out << (static_cast<double>(earliest_sum) / earliest_n);
            for (int vv : feat) { v_out << ' ' << vv; }
            v_out << ' ' << state.game_seed << ' ' << state.turn_number << '\n';
            outhealth::Check(v_out, std::string("value rows ") + s_value_rows_path);
        }
        else
        {
            static bool v_reported = false;   // the stream died earlier (or never opened): say so once
            if (!v_reported) { v_reported = true; outhealth::Fail(std::string("value rows ") + s_value_rows_path); }
        }
    }

    if (!s_eval_rows_path || acc.empty()) { return; }

    // Per-candidate eval rows (features reshuffle-invariant -> from the ORIGINAL state).
    static std::ofstream s_out(s_eval_rows_path, std::ios::app);
    static bool          s_header = false;
    if (!s_out.good())
    {
        static bool s_reported = false;   // see OutputHealth.h: a dropped row must not exit 0
        if (!s_reported) { s_reported = true; outhealth::Fail(std::string("eval rows ") + s_eval_rows_path); }
        return;
    }
    if (!s_header)
    {
        s_out << RowsHeaderLabel();
        for (int i = 0; i < static_cast<int>(MidGameFeature::Count); ++i)
        { s_out << ' ' << MidGameFeatureName(static_cast<MidGameFeature>(i)); }
        s_out << " seed turn\n";
        s_header = true;
    }
    for (const auto& kv : acc)
    {
        const Acc& a = kv.second;
        std::vector<std::string> names = a.casts;
        names.insert(names.end(), a.sac.begin(), a.sac.end());
        MidGamePlanSummary sum  = SummarizePlanByNames(names, !a.land.empty());
        sum.baseline_eval       = TurnSolver::PlanBaselineEval(state, names);  // lockstep w/ the ranking seam
        const std::vector<int>   feat = ExtractMidGameFeatures(state, sum, kFeaturizerCurrent);
        s_out << (static_cast<double>(a.sum) / a.count);
        for (int v : feat) { s_out << ' ' << v; }
        s_out << ' ' << state.game_seed << ' ' << state.turn_number << '\n';
    }
    s_out.flush();
}

// Trajectory probe: when MTG_NONCONV_TRACE_SEED matches a game's seed, dump every
// real pre-combat decision (turn, committed_win, opp life/creatures, hand, plan).
static const char*     s_trace_seed_env = std::getenv("MTG_NONCONV_TRACE_SEED");
static const long long s_trace_seed     = s_trace_seed_env ? std::atoll(s_trace_seed_env) : -1;

static double ComputeHandScore(const std::vector<Card>& hand,
    const std::map<std::string, std::vector<double>>& card_scores)
{
    std::map<std::string, int> counts;
    for (const Card& c : hand) { ++counts[c.m_name]; }

    double score = 0.0;
    for (const auto& kv : counts)
    {
        auto it = card_scores.find(kv.first);
        if (it == card_scores.end()) { continue; }
        const std::vector<double>& marginals = it->second;
        int copies = std::min(kv.second, static_cast<int>(marginals.size()));
        // Clamp to zero: negative scores arise from selection-bias confounds
        // (e.g. Aether Vial looks slower because Vial hands have fewer creatures
        // on average), not from the card being a liability in the opening hand.
        // We only want to score hands DOWN for lacking good cards, not UP for
        // having support cards that test negatively in goldfishing.
        for (int k = 0; k < copies; ++k) { score += std::max(0.0, marginals[k]); }
    }
    return score;
}

AIEngine::AIEngine(MulliganProfile profile, int lookahead_depth, int budget_ms)
    : m_profile(std::move(profile)), m_lookahead_depth(lookahead_depth), m_budget_ms(budget_ms)
{
    // Run-level: searched play (depth > 0) enables cantrip-first ordering in BOTH the searched
    // plans and the rollout leaf policy. See TurnSolver::SetSearchedPlay.
    TurnSolver::SetSearchedPlay(lookahead_depth > 0);
}

void AIEngine::SetSearchSettings(int lookahead_depth, int budget_ms)
{
    m_lookahead_depth = lookahead_depth;
    m_budget_ms       = budget_ms;
    TurnSolver::SetSearchedPlay(lookahead_depth > 0);
}

bool AIEngine::HasObservedPhasePlan(const GameState& state, bool pre) const
{
    if (!m_pending_observed.Complete() || m_observed_awaiting_completion
        || m_pending_observed_next >= m_pending_observed.phases.size()) { return false; }
    const auto& next = m_pending_observed.phases[m_pending_observed_next];
    return next.entry && next.entry->TurnSeq() == state.TurnSeq()
        && next.phase.is_pre_combat == pre;
}

void AIEngine::OnMainPlanComplete(const GameState& state, bool pre)
{
    if (!m_observed_awaiting_completion) { return; }
    auto phase = std::move(*m_observed_awaiting_completion);
    m_observed_awaiting_completion.reset();
    auto owner = std::move(m_observed_completion_owner);
    m_observed_completion_owner.reset();
    // Compare the actual post-apply boundary, including the ordinary trailing
    // ResolveStack. No staged-card or other state field is normalized away.
    phase.entry = phase.exit;
    phase.resolution_context = phase.exit_resolution_context;
    const bool same = phase.exit && TurnSolver::ObservedPhaseMatches(phase, state, pre, phase.index);
    if (NonconvTraceSeedMatches(state.game_seed))
    { std::fprintf(stderr, "[observed-suffix] COMPLETE index=%zu exact=%d%s\n", phase.index,
        same ? 1 : 0, same ? "" : TurnSolver::DescribeObservedPhaseMismatch(phase, state).c_str()); }
    if (!same)
    { ++m_observed_native_rejections; ClearCommittedContinuation(); return; }
    ++m_observed_native_phases;
    if (owner && owner == m_pending_observed.terminal && phase.index == m_pending_observed_next)
    { ++m_pending_observed_next; }
}

void AIEngine::OnObservedMainPhaseComplete(const GameState& state)
{
    if (!m_pending_observed.Complete() || m_pending_observed_next != m_pending_observed.phases.size()
        || !OpponentHasLost(state)) { return; }
    m_observed_terminal_equal = boardid::BoardsEqual(*m_pending_observed.terminal, state);
    if (NonconvTraceSeedMatches(state.game_seed))
    { std::fprintf(stderr, "[observed-suffix] TERMINAL exact=%d phases=%zu verified=0\n",
        m_observed_terminal_equal ? 1 : 0, m_pending_observed_next); }
    if (!m_observed_terminal_equal)
    { ++m_observed_native_rejections; ClearCommittedContinuation(); }
}

void AIEngine::OnGameEnd(const GameState& state, int win_turn)
{
    if (!s_fd_oracle) { return; }
    // win_turn <= 0 means the game ended without a win (loss / timeout).
    const int realized = win_turn > 0 ? win_turn : m_max_turns + 1;
    if (m_fd_best_win <= m_max_turns && realized > m_fd_best_win)
    {
        // job= / gi= name the batch job and its game index (both "-" / -1 outside --batch): every
        // suite deck has an s4004 job, so a seed alone could not say which deck diverged
        // (docs/design/hinata-commit-the-line-fd-diverge.md). Consumers match the prefix only.
        std::cerr << "[fd-diverge] seed=" << state.game_seed
                  << " job=" << (escstats::t_job ? escstats::t_job : "-")
                  << " gi=" << escstats::t_gi
                  << " realized_win=" << realized
                  << " predicted_win=" << m_fd_best_win
                  << " proven_at_turn=" << m_fd_best_turn
                  // SIMULATED vs PREDICTED: leaf_est == predicted_win means the "verified" win was the
                  // value leaf's guess landing inside the horizon, which fd_verified cannot tell apart
                  // from a real simulated win. "none" => the leaf claimed no win, so the divergence is an
                  // ordinary-world replay failure; a blinded forecast still needs its ordinary control.
                  << " leaf_est="
                  << (m_fd_best_leafest == LLONG_MAX ? std::string("none")
                                                     : std::to_string(m_fd_best_leafest))
                  << " blind_salt=" << gamesetup::BlindSearchSalt()
                  << (m_fd_best_leafest == static_cast<long long>(m_fd_best_win)
                          ? "  [WIN WAS A LEAF ESTIMATE, NOT SIMULATED]" : "")
                  << "\n";
    }
}

// ============================================================
// Mulligan
// ============================================================

void AIEngine::HandleMulligan(GameState& state, int max_turns)
{
    Player& ap = state.ActivePlayer();

    // Stamp this engine's required combo pieces onto the state so the search rollout's
    // shared cleanup-discard selector protects the same pieces ChooseDiscard does. The
    // pointer is non-owning (m_profile outlives the game) and propagates through every
    // deep copy / rollout trial (each a copy of this live state). See GameState::m_required_pieces.
    state.m_required_pieces = &m_profile.required_pieces;
    state.m_discard_protect = m_profile.discard_protect;
    // ... and the deck's learned per-card marginals, same non-owning / deep-copy propagation, so a
    // provider heuristic can consult them at a decision the profile itself does not make. Read
    // GameState::m_card_scores' comment first: these are OPENING-HAND marginals, castability-
    // confounded, and are not a drop-in mid-game value.
    state.m_card_scores     = m_profile.card_scores.empty() ? nullptr : &m_profile.card_scores;

    // Attach the deck's learned mid-game play evaluator (nothing to do with the mulligan itself --
    // this is just the first per-game hook that has BOTH the live state and the profile). Non-owning
    // (m_profile outlives the game); propagates through every deep copy. Presence + MTG_EVAL_MODEL
    // gate its actual use in TurnSolver::Solve. See GameState::m_evaluator.
    state.m_evaluator = m_profile.eval_model.empty() ? nullptr : &m_profile.eval_model;
    // ... and the deck's learned leaf value model (replaces the search's horizon rollout when
    // MTG_VALUE_MODEL is set). Same non-owning / deep-copy propagation. See GameState::m_value_model.
    state.m_value_model = m_profile.value_model.empty() ? nullptr : &m_profile.value_model;
    // Fold both models' branchable-feature masks once, here, where they are attached (see
    // GameState::m_model_feat_mask -- deriving it on demand from the pointers is an ABA hazard).
    state.m_model_feat_mask = dominance::ModelFeatureMask(state.m_evaluator)
                            | dominance::ModelFeatureMask(state.m_value_model);

    DrawIntoHand(state, state.active_player_index, 7, HandEntryReason::Opening);

    // New game: reset the per-game non-convergence baseline.
    m_nonconv_best_win  = max_turns + 1;
    m_nonconv_best_turn = 0;

    // New game: drop any committed full-depth line from a previous game.
    ClearCommittedContinuation();
    m_discard_choice_pin = -1;
    m_vial_choice_pin    = -1;
    m_atk_release_pin    = -1;
    m_script_atk_pin.clear();
    m_fd_best_win  = max_turns + 1;
    m_fd_best_turn = 0;

    // New game: reset the game-persistent leaf cache (MTG_LEAF_CACHE) so a reused batch
    // worker's AIEngine does not accumulate/cross-hit across games. See m_leaf_cache.
    if (m_leaf_cache_enabled) { m_leaf_cache.Clear(); }

    // New game: same rule, same reason, for every thread_local cache and learned value the search
    // keeps (see TurnSolver::ClearPerGameCaches for the list). A game must be a pure function of its
    // own spec; anything a reused batch worker carries in from an earlier game breaks that. It is NOT
    // only the work meter at stake: the meter IS the search budget (SearchBudget::Consume feeds
    // gamework::Add), so a few carried units can flip the iterative-deepening start gate and change
    // the committed line (docs/design/batch-run-to-run-nondeterminism.md).
    TurnSolver::ClearPerGameCaches();

    m_last_bottomed_numbers.clear();
    int mulligan_count = 0;
    while (true)
    {
        // Forced-mulligan replay (see SetForcedMulligan): keep at EXACTLY the recorded depth,
        // ignoring the keep heuristic, so the reconstructed hand is engine-version-independent.
        // Otherwise the play path first consults the archetype keep-floor (DecisionProvider::KeepFloor,
        // e.g. the TH payoff-hand force-keep behind MTG_TH_KEEPFLOOR): a ForceKeep/ForceMulligan there
        // overrides the exhaustive table, Undecided (the default for every deck) falls through to the
        // stop_at floor + table unchanged, so this is byte-identical wherever no provider opts in.
        bool keep;
        if (m_forced_mull_active)
        {
            keep = (mulligan_count >= m_forced_mull_count);
        }
        else
        {
            const KeepGuard floor =
                ResolveProvider(state).KeepFloor(ap.hand, mulligan_count, state.on_the_play);
            keep = (floor == KeepGuard::ForceKeep)     ? true
                 : (floor == KeepGuard::ForceMulligan) ? false
                 : (static_cast<int>(ap.hand.size()) <= m_profile.stop_at
                    || KeepHand(ap.hand, mulligan_count, state.on_the_play));
        }

        // External controller (claude-play / human-play) may keep/mulligan differently. It sees the
        // engine's own decision (`keep`) as the AI hint and returns its own keep/mulligan. Never
        // consulted during forced replay. Inert (engine decision unchanged) when no chooser is set.
        if (m_external_mulligan_chooser && !m_forced_mull_active)
        {
            keep = m_external_mulligan_chooser(ap.hand, mulligan_count, state.on_the_play, keep);
        }

        if (m_logger)
        {
            std::vector<int>         nums;
            std::vector<std::string> names;
            for (const Card& c : ap.hand)
            {
                nums.push_back(c.m_number);
                names.push_back(c.m_name);
            }
            m_logger->LogMulliganAttempt(mulligan_count, nums, names, keep);
        }

        if (keep) { break; }

        for (Card& c : ap.hand) { ap.library.push_back(c); }
        ap.hand.clear();
        ap.library.Shuffle(SaltSeed(state.game_seed + static_cast<uint64_t>(mulligan_count),
                                    state.shuffle_salt_opening));
        ++mulligan_count;
        DrawIntoHand(state, state.active_player_index, 7, HandEntryReason::Opening);
    }

    m_last_mulligan_count = mulligan_count;

    // DOUBLE CONFOUND (MTG_CONFOUND_BOTTOM=2 only): reshuffle BEFORE the decision as well, so the
    // lookahead bottomer's evaluation rollouts run against an order independent of the one the
    // post-decision reshuffle below will deal.
    //
    // WHY IT EXISTS (docs/design/fivecolour-bottoming-cause.md 7i). The doc claimed mode 1 leaves the
    // lookahead residual sight. Mode 2 was built to test that and reported "no leak" -- the veto
    // measuring -0.417t at mode 1 and -0.492t at mode 2 against -1.017t unconfounded.
    //
    // THAT TEST WAS NOT DECISIVE, and 7k supersedes its conclusion. Mode 2 changes WHICH order the
    // lookahead evaluates but preserves the RELATIONSHIP between what it evaluates and what is
    // played -- in both modes it evaluates the immediate pre-image of the played order. A channel
    // that rides that relationship survives mode 2 untouched, which is exactly what a sharper probe
    // then found: at m=1, `lookahead` and a 1-sample blind bottomer are the SAME procedure at the
    // SAME sample count and differ only in which future they evaluate, yet they sit 0.091t apart
    // (logs/fc_cells) -- while the blind one is indistinguishable from the rollout-free heuristic.
    // Two blind estimators cannot differ by that much. Structural checks still hold (mode 0 vs 1
    // pick identically 589/589; mode 2 diverges 458/589), so the plumbing is right and the
    // inference was wrong.
    //
    // Unset/"0"/"1" leave this unreachable => byte-identical to every measurement taken so far.
    static const int confound_mode = EnvInt("MTG_CONFOUND_BOTTOM", 0);
    if (confound_mode == 2 && mulligan_count > 0)
    {
        ap.library.Shuffle(state.game_seed + 0xD1B54A32D192ED03ULL);   // distinct from the post seed
    }

    if (mulligan_count > 0)
    {
        BottomCards(state, mulligan_count, max_turns);
        // A lookahead bottomer runs trial games before the real game's first decision. Even when
        // the table and lookahead choose the same physical card, those trials can warm the
        // game-level search caches and change the later budget gate. Keep mulligan work in the
        // per-game counters while starting play with empty search caches on both paths.
        // DEFAULT ON; =0 restores the trial-cache carry for a regression A/B.
        static const bool post_clear = EnvOn("MTG_BOTTOM_POST_CLEAR", true);
        if (post_clear && !m_forced_mull_active)
        {
            TurnSolver::ClearPerGameCaches(false);
            if (m_leaf_cache_enabled) { m_leaf_cache.Clear(); }
        }
    }

    // Confounded-bottoming A/B (MTG_CONFOUND_BOTTOM): after the bottoming DECISION is made, reshuffle the
    // remaining library with a seed DECORRELATED from the per-mulligan order the clairvoyant lookahead
    // bottoming peeked at (line above uses game_seed + mulligan_count). The playout then draws a fresh
    // sequence that no longer matches what lookahead optimized the removal against, so the peek is
    // worthless -- isolating bottoming DECISION quality from the value of seeing the exact library. The
    // blind exhaustive table (chosen as the argmin over reshuffled continuations -- exactly this
    // distribution) is unaffected; a clairvoyant pick becomes miscalibrated. Reshuffling the whole
    // remaining library mirrors how the exhaustive V labels were built (fresh continuations). OFF (unset
    // or "0") => no reshuffle => byte-identical to the normal path. Only meaningful when mulligan>0.
    // The on/off read stays EnvOn so "1" and any other truthy value behave exactly as before; the mode
    // above is a separate EnvInt read because only the literal "2" selects the double confound.
    static const bool confound_bottom = EnvOn("MTG_CONFOUND_BOTTOM");
    if (confound_bottom && mulligan_count > 0)
    {
        ap.library.Shuffle(state.game_seed + 0x9E3779B97F4A7C15ULL);

        // MODE 3 -- ALSO RE-SALT THE MID-GAME SHUFFLES. The reshuffle above decorrelates the DRAW
        // ORDER, and nothing else. It does not touch shuffle_salt / shuffle_salt_search, which
        // default EQUAL (GameState.h) -- so every mid-game shuffle the real game will resolve
        // (fetchlands, tutors, Gamble) uses the SAME salt the lookahead's evaluation rollouts just
        // used, because those rollouts inherit the state's salts wholesale. The blind bottomer
        // decorrelates itself explicitly (`trial.shuffle_salt_search = rs`, below in BottomCards);
        // the clairvoyant one never has. That asymmetry is a channel from the pre-decision
        // evaluation into the post-decision game that survives a library reshuffle, and it is the
        // leading candidate for the 0.091t two-blind-estimators-cannot-differ gap in 7k.
        //
        // FiveColour is the deck most exposed to it: five fetchlands, so it re-shuffles mid-game
        // more than almost anything in the suite -- which would explain why it is the deck that
        // fails this gate while decks with fewer shuffle effects pass.
        //
        // Mode 3 = mode 1 + this. Kept a separate mode so mode 1 stays byte-identical and every
        // historical measurement remains reproducible; if mode 3 closes the gap it should become
        // the gate (user sign-off + a documented rebaseline), not silently replace mode 1.
        if (confound_mode >= 3)
        {
            const uint64_t resalt = SaltSeed(state.game_seed, 0xB07704B1E5ULL);
            state.shuffle_salt        = resalt;
            state.shuffle_salt_search = resalt;
        }
    }

    m_kept_opening_hand.clear();
    for (const Card& c : ap.hand)
    {
        m_kept_opening_hand.push_back(c.m_name);
    }
}

bool AIEngine::KeepHand(const std::vector<Card>& hand, int mulligan_count, bool on_the_play) const
{
    int effective_size = static_cast<int>(hand.size()) - mulligan_count;
    if (effective_size <= 1) { return true; }   // hard floor: a 1-card hand is always kept

    // Exhaustive bucketed keep policy: when present and the hand resolves to a tabled bucket
    // composition, it is the EXACT optimal keep decision for the objective and overrides everything
    // below. A composition not in the table (or an unbucketed card) leaves present=false and falls
    // through to the keep_model / static path, so decks without an exhaustive table are unaffected.
    if (m_profile.HasExhaustiveKeep())
    {
        std::vector<std::string> names;
        names.reserve(hand.size());
        for (const Card& c : hand) { names.push_back(c.m_name.str()); }
        bool present = false;
        bool keep = m_profile.exhaustive_keep->Decide(names, mulligan_count, on_the_play, present);
        if (present) { return keep; }
        WarnUnbucketedOnce(m_profile.exhaustive_keep->FirstUnbucketed(names));
    }

    // Analyzer-generated keep model: when present it OWNS the keep/mulligan decision at EVERY level
    // above the size-1 floor -- there is NO separate stop_at short-circuit, because the model was
    // trained at every hand size (7..2) and learned where to stop mulliganing itself. It REPLACES the
    // static-filter + linear-score path below. The durable human constraints (separately loaded, never
    // regenerated) act as a hard guard wrapping it; then the decision tree decides on the named feature
    // vector (which includes on-the-play and mulligan depth -- the axes the legacy path ignores). An
    // empty model falls through to the legacy path (with its stop_at floor), so every deck without a
    // generated model is byte-identical.
    if (!m_profile.keep_model.empty())
    {
        switch (ApplyKeepConstraints(hand, m_profile.keep_constraints))
        {
            case KeepGuard::ForceMulligan: return false;
            case KeepGuard::ForceKeep:     return true;
            case KeepGuard::Undecided:     break;
        }
        const std::vector<int> feats =
            ComputeKeepFeatures(hand, mulligan_count, on_the_play, m_profile.keep_model);
        return m_profile.keep_model.Keep(feats);
    }

    // Legacy static path retains the grid-tuned stop_at floor (keep-model decks bypass it above).
    if (effective_size <= m_profile.stop_at) { return true; }

    int land_count = 0;
    for (const Card& c : hand)
    {
        auto def = CardDatabase::Instance().LookupCached(c);
        bool is_land = def ? def->card.IsLand() : c.IsLand();
        if (is_land) { ++land_count; }
    }
    int non_land_count = static_cast<int>(hand.size()) - land_count;

    if (land_count < m_profile.min_lands) { return false; }
    if (land_count > m_profile.max_lands) { return false; }
    if (non_land_count == 0)              { return false; }

    if (!m_profile.required_pieces.empty())
    {
        bool found = false;
        for (const std::string& piece : m_profile.required_pieces)
        {
            for (const Card& c : hand)
            {
                if (c.m_name == piece) { found = true; break; }
            }
        }
        if (!found) { return false; }
    }

    if (!m_profile.min_color_sources.empty())
    {
        for (const std::pair<const Color, int>& req : m_profile.min_color_sources)
        {
            int sources = 0;
            for (const Card& c : hand)
            {
                auto def = CardDatabase::Instance().LookupCached(c);
                if (!def) { continue; }
                bool is_mana_source = (def->tmpl == CardTemplate::BasicLand)
                                   || (def->tmpl == CardTemplate::ManaDork)
                                   || (def->params.mana_rock);
                if (!is_mana_source) { continue; }
                for (Color produced : EffectiveProducesInHand(hand, *def))   // RP -> union of other hand lands
                {
                    if (produced == req.first) { ++sources; break; }
                }
            }
            if (sources < req.second) { return false; }
        }
    }

    if (m_profile.min_playable > 0)
    {
        // Build a pool from lands in hand (one mana of each color they produce).
        // Each non-land card is evaluated independently against the full pool —
        // we're asking "is this card castable at all," not "can we cast everything."
        // Build a simplified pool: single-color lands add their color;
        // multi-color lands add 1 wild (can be any one color).
        std::map<Color, int> pool;
        int total_land_mana = 0;
        int wild_mana = 0;
        for (const Card& c : hand)
        {
            auto def = CardDatabase::Instance().LookupCached(c);
            if (!def || !def->card.IsLand()) { continue; }
            ++total_land_mana;
            const std::vector<Color>& prod = EffectiveProducesInHand(hand, *def);  // RP-aware
            if (prod.size() == 1)
            {
                ++pool[prod[0]];
            }
            else if (!prod.empty())
            {
                ++wild_mana;
            }
        }

        int playable = 0;
        for (const Card& c : hand)
        {
            auto def = CardDatabase::Instance().LookupCached(c);
            if (!def || def->card.IsLand()) { continue; }
            const ManaCost& cost = def->card.m_mana_cost;
            if (total_land_mana < cost.ManaValue()) { continue; }
            // Check each colored pip; wild_mana can cover any shortfall.
            int deficit = std::max(0, cost.white     - pool[Color::White])
                        + std::max(0, cost.blue      - pool[Color::Blue])
                        + std::max(0, cost.black     - pool[Color::Black])
                        + std::max(0, cost.red       - pool[Color::Red])
                        + std::max(0, cost.green     - pool[Color::Green])
                        + std::max(0, cost.colorless - pool[Color::Colorless]);
            if (deficit > wild_mana) { continue; }
            ++playable;
        }
        if (playable < m_profile.min_playable) { return false; }
    }

    if (m_profile.curve_check != CurveCheck::None && mulligan_count < 2)
    {
        int count_mv1 = 0;  // spells with MV <= 1
        int count_mv2 = 0;  // spells with MV <= 2 (includes MV <= 1)
        for (const Card& c : hand)
        {
            auto def     = CardDatabase::Instance().LookupCached(c);
            bool is_land = def ? def->card.IsLand() : c.IsLand();
            if (is_land) { continue; }
            int mv = def ? def->card.m_mana_cost.ManaValue() : c.m_mana_cost.ManaValue();
            if (mv <= 1) { ++count_mv1; }
            if (mv <= 2) { ++count_mv2; }
        }

        switch (m_profile.curve_check)
        {
            case CurveCheck::TwoDrop:
                if (land_count < 2 || count_mv2 == 0) { return false; }
                break;
            case CurveCheck::OneDrop:
                if (count_mv1 == 0) { return false; }
                break;
            case CurveCheck::OneAndTwo:
                if (count_mv1 == 0 || count_mv2 < 2 || land_count < 2) { return false; }
                break;
            default:
                break;
        }
    }

    if (!m_profile.card_scores.empty())
    {
        double score = ComputeHandScore(hand, m_profile.card_scores);
        if (score < m_profile.hand_score_threshold) { return false; }
    }

    return true;
}

double AIEngine::CardScore(const std::string& name, int copy_index) const
{
    std::map<std::string, std::vector<double>>::const_iterator it =
        m_profile.card_scores.find(name);
    if (it == m_profile.card_scores.end() || it->second.empty())
    {
        return 0.0;
    }
    // Value the specific copy being bottomed: index 0 = first copy's marginal,
    // index 1 = second copy's (typically smaller — diminishing returns). A hand
    // holding a redundant 2nd copy of a lord thus scores that copy at [1], so it
    // bottoms before a unique card scored at [0]. Clamp the index to the recorded
    // vector (some cards only have a first-copy sample).
    int idx = std::min(std::max(0, copy_index),
                       static_cast<int>(it->second.size()) - 1);
    // Clamp negatives to zero: they are selection-bias artifacts (e.g. Aether
    // Vial tests slow because Vial hands hold fewer creatures), not a signal to
    // bottom the card preferentially. See ComputeHandScore for the same rationale.
    return std::max(0.0, it->second[idx]);
}

// Test seam for MTG_BOTTOM_PREF_ORDER (see BottomCards): -1 follow the env, 0 off, 1 on.
static std::atomic<int> g_bottom_pref_order_force{-1};
void AIEngine::TestForceBottomPrefOrder(int v) { g_bottom_pref_order_force.store(v); }
static bool BottomPrefOrderOn()
{
    static const bool env = EnvOn("MTG_BOTTOM_PREF_ORDER", true);
    const int f = g_bottom_pref_order_force.load(std::memory_order_relaxed);
    return f < 0 ? env : (f != 0);
}

bool AIEngine::BottomPreferenceOrder(const std::vector<Card>& hand, std::vector<int>& order) const
{
    order.clear();
    const int h = static_cast<int>(hand.size());
    if (h == 0 || h > kBottomPrefMaxHand) { return false; }
    std::vector<char> a(static_cast<std::size_t>(h), 1);
    std::vector<int>  rank(static_cast<std::size_t>(h), -1);
    for (int k = 0; k < h; ++k)
    {
        const int p = HeuristicBottomPick(hand, a);
        if (p < 0 || p >= h || !a[static_cast<std::size_t>(p)]) { order.clear(); return false; }
        rank[static_cast<std::size_t>(p)] = k;
        order.push_back(p);
        a[static_cast<std::size_t>(p)] = 0;
    }
    // The peel alone does not make it a priority choice: verify every allowed set the bottoming
    // greedy could ever hand it (2^h - 1 of them; 127 at the usual seven cards).
    for (std::uint32_t set = 1; set < (1u << h); ++set)
    {
        int want = -1;
        for (int j = 0; j < h; ++j)
        {
            a[static_cast<std::size_t>(j)] = static_cast<char>((set >> j) & 1u);
            if (a[static_cast<std::size_t>(j)] && (want < 0 || rank[static_cast<std::size_t>(j)] < rank[static_cast<std::size_t>(want)]))
            { want = j; }
        }
        if (HeuristicBottomPick(hand, a) != want) { order.clear(); return false; }
    }
    return true;
}

int AIEngine::HeuristicBottomPick(const std::vector<Card>& hand,
                                 const std::vector<char>& allowed) const
{
    // Recompute from the passed hand — the caller bottoms one card at a time, so
    // the composition changes between calls.
    std::map<Color, int> pool;
    int land_count = 0;
    for (const Card& c : hand)
    {
        auto def = CardDatabase::Instance().LookupCached(c);
        if (!def || !def->card.IsLand()) { continue; }
        ++land_count;
        for (Color produced : EffectiveProducesInHand(hand, *def)) { ++pool[produced]; }  // RP-aware
    }

    // Helper: single-spell deficit given a pool.
    auto one_deficit = [](const ManaCost& cost,
                          const std::map<Color, int>& p, int mana) -> int
    {
        auto get = [&](Color c) -> int
        {
            auto it = p.find(c);
            return it != p.end() ? it->second : 0;
        };
        int needed = 0;
        needed += std::max(0, cost.white     - get(Color::White));
        needed += std::max(0, cost.blue      - get(Color::Blue));
        needed += std::max(0, cost.black     - get(Color::Black));
        needed += std::max(0, cost.red       - get(Color::Red));
        needed += std::max(0, cost.green     - get(Color::Green));
        needed += std::max(0, cost.colorless - get(Color::Colorless));
        needed += std::max(0, cost.ManaValue() - (mana + needed));
        return needed;
    };

    // Number of copies of a named card currently in the passed hand. Bottoming a
    // candidate removes the n-th copy, whose marginal keep-value is the (n-1)-th
    // entry of card_scores (0-based) — so a redundant 2nd copy is valued by its
    // smaller second-copy marginal, not the headline first-copy one.
    auto copy_count = [&](const std::string& name) -> int
    {
        int n = 0;
        for (const Card& c : hand)
        {
            if (c.m_name == name) { ++n; }
        }
        return n;
    };

    int chosen = -1;

    if (land_count > m_profile.min_lands + 1)
    {
        // Excess land: bottom the one that is least needed by the spells in hand.
        //
        // Primary key:   total spell deficit after removing the land (lower = prefer).
        //   Avoids bottoming a land that would leave a spell uncastable.
        //
        // Secondary key: usefulness = max colour demand the land can satisfy (lower = prefer).
        //   Demand for colour C = total pips of C across all spells in hand.
        //   A Forest in an all-red hand has usefulness 0; a Mountain has usefulness = red demand.
        //   Among equally safe removals, this bottoms the land producing the least-needed colour.

        // Compute per-colour demand from spells in hand.
        std::map<Color, int> demand;
        for (const Card& hc : hand)
        {
            auto sdef = CardDatabase::Instance().LookupCached(hc);
            if (!sdef || sdef->card.IsLand()) { continue; }
            const ManaCost& cost = sdef->card.m_mana_cost;
            demand[Color::White]     += cost.white;
            demand[Color::Blue]      += cost.blue;
            demand[Color::Black]     += cost.black;
            demand[Color::Red]       += cost.red;
            demand[Color::Green]     += cost.green;
            demand[Color::Colorless] += cost.colorless;
        }

        int    best_total_deficit  = std::numeric_limits<int>::max();
        int    best_uncastable     = std::numeric_limits<int>::max();
        int    best_usefulness     = std::numeric_limits<int>::max();
        double best_land_score     = 0.0;

        for (int j = 0; j < static_cast<int>(hand.size()); ++j)
        {
            if (!allowed[j]) { continue; }
            auto def     = CardDatabase::Instance().LookupCached(hand[j]);
            bool is_land = def ? def->card.IsLand() : hand[j].IsLand();
            if (!is_land) { continue; }

            // Build pool without this land.
            std::map<Color, int> tmp_pool = pool;
            if (def)
            {
                for (Color c : EffectiveProducesInHand(hand, *def))   // RP-aware (mirror of pool build)
                {
                    auto it = tmp_pool.find(c);
                    if (it != tmp_pool.end()) { --it->second; }
                }
            }

            // Three-key score for the remaining hand:
            //   1. Uncastable count — number of spells with any deficit > 0
            //   2. Total deficit    — total additional lands needed across all spells
            //   3. Usefulness       — max colour demand the removed land could satisfy
            // Bottom the land that minimises (1), then (2), then (3).
            // Count-first because immediately playable spells matter more than minimising
            // total damage — having 2 castable spells + 1 brick is better than having
            // 3 spells each one draw away from castable.
            int total_deficit  = 0;
            int uncastable_cnt = 0;
            for (const Card& hc : hand)
            {
                auto sdef = CardDatabase::Instance().LookupCached(hc);
                if (!sdef || sdef->card.IsLand()) { continue; }
                int d = one_deficit(sdef->card.m_mana_cost, tmp_pool, land_count - 1);
                total_deficit += d;
                if (d > 0) { ++uncastable_cnt; }
            }

            int usefulness = 0;
            if (def)
            {
                for (Color c : EffectiveProducesInHand(hand, *def))   // RP-aware
                {
                    auto it = demand.find(c);
                    usefulness = std::max(usefulness,
                                          it != demand.end() ? it->second : 0);
                }
            }

            bool first_better, second_better;
            if (m_profile.bottom_order == BottomOrder::CountFirst)
            {
                first_better  = uncastable_cnt < best_uncastable;
                second_better = uncastable_cnt == best_uncastable
                             && total_deficit  <  best_total_deficit;
            }
            else
            {
                first_better  = total_deficit  <  best_total_deficit;
                second_better = total_deficit  == best_total_deficit
                             && uncastable_cnt <  best_uncastable;
            }
            double land_score = CardScore(hand[j].m_name,
                                          copy_count(hand[j].m_name) - 1);

            bool prefer = (chosen == -1)
                       || first_better
                       || second_better
                       || (uncastable_cnt == best_uncastable
                           && total_deficit == best_total_deficit
                           && usefulness   <  best_usefulness)
                       || (uncastable_cnt == best_uncastable
                           && total_deficit == best_total_deficit
                           && usefulness   == best_usefulness
                           && land_score   <  best_land_score);

            if (prefer)
            {
                best_total_deficit = total_deficit;
                best_uncastable    = uncastable_cnt;
                best_usefulness    = usefulness;
                best_land_score    = land_score;
                chosen             = j;
            }
        }
    }
    else
    {
        // Bottom the worst non-land spell using a two-key score:
        //   Primary:   lands deficit — how many more lands are needed to cast this card.
        //              Colour gaps are counted first (they require specific lands);
        //              any remaining generic shortfall is added on top.
        //              A 4-drop with 3 on-colour lands has deficit 1 (any land helps).
        //              An off-colour 1-drop with 1 wrong-colour land also has deficit 1
        //              (needs a specific colour), but is worth keeping because MV is lower.
        //   Secondary: analysis score ascending — among equally castable spells,
        //              bottom the lowest-scored card (keep the lords/payload). Inert
        //              when the profile carries no card_scores (all scores 0.0).
        //   Tertiary:  MV descending — among equal score, bottom the more expensive card.
        int    best_deficit = -1;
        double best_score   = 0.0;
        int    best_mv      = -1;

        for (int j = 0; j < static_cast<int>(hand.size()); ++j)
        {
            if (!allowed[j]) { continue; }
            auto def     = CardDatabase::Instance().LookupCached(hand[j]);
            bool is_land = def ? def->card.IsLand() : hand[j].IsLand();
            if (is_land) { continue; }

            int    deficit = def ? one_deficit(def->card.m_mana_cost, pool, land_count) : 0;
            double score   = CardScore(hand[j].m_name,
                                       copy_count(hand[j].m_name) - 1);
            int    mv      = def ? def->card.m_mana_cost.ManaValue()
                                 : hand[j].m_mana_cost.ManaValue();

            bool prefer = (chosen == -1)
                       || (deficit > best_deficit)
                       || (deficit == best_deficit && score < best_score)
                       || (deficit == best_deficit && score == best_score && mv > best_mv);

            if (prefer)
            {
                chosen       = j;
                best_deficit = deficit;
                best_score   = score;
                best_mv      = mv;
            }
        }
    }

    // Fallback: the branch found no eligible card of its preferred type (e.g. the
    // allowed set is all lands while we're in the spell branch). Under lookahead
    // these are all win-equal, so bottom the lowest-scored among them (keep the
    // payload); with no card_scores this reduces to the first allowed card.
    if (chosen == -1)
    {
        double best_score = 0.0;
        for (int j = 0; j < static_cast<int>(hand.size()); ++j)
        {
            if (!allowed[j]) { continue; }
            double score = CardScore(hand[j].m_name,
                                     copy_count(hand[j].m_name) - 1);
            if (chosen == -1 || score < best_score)
            {
                chosen     = j;
                best_score = score;
            }
        }
    }
    return chosen;
}

void AIEngine::ResolveEchoUpkeep(GameState& state)
{
    bool echo_processed = false;   // did an echo obligation actually come due THIS pass?
    // The SEARCHED echo pin (Plan::echo_choice, written by the previous turn's committed plan through
    // WritePostApplyStatePins): it inverts the provider's answer per obligation ordinal, exactly as the
    // rollout's echo block reads it (EchoUpkeepWantsPay), so the real upkeep plays what the line scored.
    // Consumed below only when an obligation came due IN THIS PASS: the TakeTurn backstop call runs after
    // this turn's own plan may already have written the pin for the NEXT upkeep. The real upkeep's
    // unconditional clear is GameEngine::UpkeepTail's, the rollout's twin.
    const int echo_pin = state.scripted_echo;
    int echo_ord = 0;
    for (std::size_t i = 0; i < state.battlefield.size(); )
    {
        Permanent& p = state.battlefield[i];
        if (p.controller_index != state.active_player_index || p.echo_resolved)
        { ++i; continue; }
        const CardDefinition* edef = CardDatabase::Instance().LookupCached(p.card);
        if (!edef || !HasUpkeepSacUnlessPay(edef->params)) { ++i; continue; }
        p.echo_resolved = true;   // obligation resolved this upkeep, whatever the outcome
        echo_processed  = true;
        // CUMULATIVE UPKEEP (Illusions of Grandeur, CR 702.24a): the age counter goes on FIRST, then the cost is
        // priced per age counter. Lockstep twin: the rollout's echo block.
        if (edef->params.cumulative_upkeep_cost.has_value()) { ++p.age_counters; }
        // Affordability decided up front so the human-play chooser is offered only a REAL choice
        // (paying is possible); if unaffordable the creature is simply sacrificed (no decision).
        // AvailableManaPool is a read-only snapshot (taps nothing), so computing it unconditionally
        // is behaviourally identical to the old non-self_token-only path.
        ManaPool avail = AvailableManaPool(state);
        const ManaCost upkeep_cost = UpkeepSacUnlessPayCost(state, *edef, p);
        const bool affordable = avail.CanPay(upkeep_cost);
        // Pay-vs-decline: the provider's judgement (PayEchoToKeep) inverted where the searched pin says so
        // -- ONE function shared with the rollout (EchoUpkeepWantsPay, the same ordinal) -> lockstep. The
        // ordinal advances for every obligation, affordable or not, as the rollout's does.
        // Census (MTG_ECHO_AXIS_STATS): a real upkeep of a searched game whose obligation no plan covered.
        if (!m_in_rollout && m_lookahead_depth > 0 && !HumanPlayActive())
        {
            g_echo_real_obligations.fetch_add(1, std::memory_order_relaxed);
            if (echo_ord >= EchoPinCount(echo_pin)) { g_echo_real_uncovered.fetch_add(1, std::memory_order_relaxed); }
        }
        const bool wants = EchoUpkeepWantsPay(state, p, echo_ord++, echo_pin);
        bool pay = affordable && wants;
        // Human play (--claude-play/viewer): let the player decide pay-vs-sacrifice when affordable.
        // Guarded to the REAL executor (never a clairvoyant rollout, which must play autonomously so
        // the kept hand reproduces the search) -> autonomous play + ground truth are byte-identical.
        if (m_external_echo_chooser && !m_in_rollout && affordable)
        { pay = m_external_echo_chooser(state, p, pay); }
        bool kept = false;
        if (pay)
        { kept = TapForExpiringUpkeepCost(state, upkeep_cost, &avail, /*honor_legacy_cco=*/false); }
        if (kept) { ++i; continue; }
        // Declined or unaffordable -> sacrifice; fire OnCreatureDies (Mogg's death token, etc.).
        const Card dead = p.card;
        const int  ctrl = p.controller_index;
        const int  owner = p.owner_index;   // its graveyard (CR 400.3)
        const bool tok  = p.is_token;
        const int  m1   = MinusCountersOn(p);
        const int  total_counters = DyingCountersTotal(p);
        const DelayedDeathHead death_damage = DeathTriggerDamageLki(p);
        CardOwnersGraveyard(state, dead, owner).push_back(RevealedCard(dead));
        state.battlefield.erase(state.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
        OnCreatureDies(state, ctrl, dead, tok, m1, nullptr, total_counters, owner, death_damage);
        // Do not advance i: the erased slot now holds the next permanent.
    }
    // END OF THE UPKEEP STEP (CR 500.4): the pool empties. Echo is resolved here rather than in
    // GameEngine::UpkeepStep (see the note above) purely so it can tap through AIEngine's mana
    // API -- but its TIMING is still the upkeep, so mana over-produced paying an echo cost must
    // NOT survive into this main phase. Lockstep partner: TurnSolver::SimulateEndAndStartNextTurn.
    // See UpkeepFloatClearEnabled (viewer issue #6, Goblins s19 gi18 T4 floated {R}x5).
    //
    // Gated on echo_processed, and that gate is LOAD-BEARING, not caution: TakeTurn can be
    // called a SECOND time with is_pre_combat_main still true (the staged-draw / depth-0 second
    // pass -- see the `return true` sites below), so an unconditional clear here fires again
    // MID-main-phase and wipes a ritual float the first pass built up. Measured: it cost
    // Dragonstorm d0 85 slower / 37 play-changed games (gi11 6->loss) while Goblins, the deck
    // this fixes, was untouched. The echo loop is idempotent via Permanent::echo_resolved, so
    // keying on "an obligation actually came due in THIS pass" inherits that once-per-turn
    // latch. Nothing else floats mana during upkeep, so this is exactly the echo leftover.
    if (echo_processed && UpkeepFloatClearEnabled()) { CrossManaBoundary(state, state.active_player_index); }
    if (echo_processed) { state.scripted_echo = -1; }   // the pin this upkeep consumed
}

// UPKEEP Call of the Wild (MTG_UPKEEP_CALL, default OFF) -- the executor half. Runs from
// GameEngine::UpkeepTail AFTER ResolveEchoUpkeep: echo is an obligation (pay or lose the body) and
// this is optional, so the obligation gets first claim on the mana. Lockstep partner: the block of
// the same name in TurnSolver::SimulateEndAndStartNextTurn, immediately before the draw.
//
// The whole window is UpkeepRevealTopCandidate's to open (core/SpellEffects.h) -- one definition of
// the intentionality gate, shared with the rollout. Here we only add the two things that are
// world-specific: the provider's judgement and this world's mana API.
//
// NOT YET DONE, and it is an ADOPTION BLOCKER rather than a nicety: human play gets no chooser here.
// Echo surfaces one (m_external_echo_chooser) so a human owns the pay-vs-decline; this window would
// fire autonomously mid-viewer-session and record an activation the player never chose, which is
// exactly the kind of un-surfaced decision the viewer protocol check exists to catch. Harmless while
// the lever is default-OFF; wire a chooser before flipping it on.
void AIEngine::ResolveUpkeepRevealTop(GameState& state)
{
    if (!UpkeepRevealTopEnabled()) { return; }
    const int controller = state.active_player_index;
    const CardDefinition* src = UpkeepRevealTopCandidate(state, controller);
    if (!src) { return; }
    const CardDefinition* top =
        CardDatabase::Instance().LookupCached(state.players[controller].library.front());
    if (!top) { return; }
    if (!ResolveProvider(state).ActivateRevealTopAtUpkeep(state, *top, *src)) { return; }
    // Affordability is checked by TapForCost itself (it returns false and taps nothing when it
    // cannot pay), so an unaffordable window simply declines -- same shape as an unaffordable echo.
    ManaPool avail = AvailableManaPool(state);
    if (!TapForCost(state, *src->params.activated_reveal_top_cost, avail, /*for_creature=*/false))
    { return; }
    ApplyRevealTopDeploy(state, controller);
    // END OF THE UPKEEP STEP (CR 500.4), same reasoning as echo's clear directly above: mana
    // over-produced by a lumpy source paying {2}{G}{G} must not survive into this main phase, or the
    // rollout scores a turn the executor cannot pay. Unconditional here (unlike echo's
    // echo_processed latch) because reaching this line means we DID just pay at upkeep.
    if (UpkeepFloatClearEnabled()) { CrossManaBoundary(state, state.active_player_index); }
}

void AIEngine::FlagNonConvergence(const GameState& state, const TurnSolver::Plan& plan,
                                  int committed_win, int committed_sub_depth)
{
    const int turn = state.turn_number;

    // A win is VERIFIED when it is within the committing pass's own branched horizon (real
    // simulation reached it) and within the game bound. The old extra conjunct
    // `committed_sub_depth == m_lookahead_depth - 1` limited this to full-depth passes, which
    // let every SHALLOWER ladder commit evade the detector -- under iterative deepening a d2
    // pass commits only after d1's complete refutation, so its in-horizon win carries the same
    // proof, and goblins gi=149's d2-pass win-3 that realized as 5 was exactly the class this
    // flag exists to announce (2026-08-15 dig). Diagnostic-only (MTG_FLAG_NONCONV, default off).
    const bool verified = committed_win <= m_max_turns
                       && committed_win - turn <= committed_sub_depth;
    if (!verified) { return; }

    // First verified win of the game, or an even earlier proof: adopt it.
    if (committed_win <= m_nonconv_best_win)
    {
        m_nonconv_best_win  = committed_win;
        m_nonconv_best_turn = turn;
        return;
    }

    // Later turn's verified win EXCEEDS one already proved earlier => non-convergence.
    std::ostringstream os;
    os << "[nonconv] seed=" << state.game_seed
       << " turn=" << turn
       << " verified_win_now=" << committed_win
       << " EXCEEDS earlier verified_win=" << m_nonconv_best_win
       << " proven_at_turn=" << m_nonconv_best_turn
       << " job=" << (escstats::t_job ? escstats::t_job : "-")
       << " gi=" << escstats::t_gi
       << " blind_salt=" << gamesetup::BlindSearchSalt();

    os << " | hand=";
    bool first = true;
    for (const Card& c : state.ActivePlayer().hand)
    {
        os << (first ? "" : ", ") << c.m_name;
        first = false;
    }

    os << " | plan=";
    if (plan.land_decided && !plan.land_to_play.empty()) { os << "[land " << plan.land_to_play << "] "; }
    if (plan.actions.empty()) { os << "(idle)"; }
    first = true;
    for (const Action& a : plan.actions)
    {
        const char* kind = a.kind == Action::Kind::ActivateVial      ? "vial:"
                         : a.kind == Action::Kind::CastFromGraveyard ? (a.gy_cast_source_id >= 0 ? "gycast:" : "retrace:")
                         : a.kind == Action::Kind::DiscardToLandsEdge ? "LE:"
                         : "";
        os << (first ? "" : ", ") << kind << a.card_name;
        first = false;
    }
    os << "\n";
    std::cerr << os.str();
}

// ---- THE KNOWN-RESPECTING BLIND SEARCH (gamesetup::BlindSearchSalt; default OFF => byte-identical) ----------
// The Cyclone hard-prune clairvoyance test (2026-10-28; USER: "any testing or inference about whether something is
// clairvoyant should take in to account known information about the top of the library, since this deck manipulates
// it a lot"). Every REAL decision searches a COPY of the game whose libraries have only the positions their owner
// does not know re-randomised (Library::BlindUnknownOrder keeps the known top positions and the placed bottom
// block), and whose mid-game shuffles are salted apart from the real ones, so the search can neither read an undrawn
// card nor a post-shuffle order. The plan is executed on the REAL game. Everything the plan decided against the
// sampled library that a real player decides only after a reveal is re-decided against the reveal: a breakpoint
// continuation is re-solved (blind) instead of replayed by index, a committed line is never kept past this phase,
// and the put-back pair / Ponder order are chosen at the real resolution (BlindDrawChooser below). A trial game
// (the London bottomer, the searched discard) is played on a blinded copy too: its outcome would otherwise read the
// real future. Several salts per game = a blind ENSEMBLE (manifest "blind_salt").
namespace blindsearch
{
inline bool On() { return gamesetup::BlindSearchSalt() >= 0; }
inline std::uint64_t Mix(std::uint64_t h, std::uint64_t v)
{
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    h *= 0x100000001b3ull;
    return h ^ (h >> 29);
}
// The sample key of one decision: the blind salt, the game, the turn, the phase, a site tag and the visible state
// that distinguishes two decisions of one turn (hand, library size, the shuffle ordinal). Deterministic.
inline std::uint64_t Key(const GameState& s, std::uint64_t tag, bool with_hand)
{
    std::uint64_t h = Mix(0xB11D5EEDull, static_cast<std::uint64_t>(gamesetup::BlindSearchSalt()));
    h = Mix(h, s.game_seed);
    h = Mix(h, static_cast<std::uint64_t>(s.TurnSeq()));
    h = Mix(h, tag);
    if (with_hand)
    {
        const Player& p = s.players[static_cast<std::size_t>(s.active_player_index)];
        h = Mix(h, static_cast<std::uint64_t>(p.library.size()));
        h = Mix(h, s.search_count);
        for (const Card& c : p.hand) { h = Mix(h, static_cast<std::uint64_t>(c.m_number)); }
        h = Mix(h, static_cast<std::uint64_t>(s.battlefield.size()));
    }
    return h;
}
// MTG_SEARCH_BLIND_NOOP=1 (DIAGNOSTIC, default off): run every piece of the blind machinery -- the re-solved
// breakpoints, the resolution chooser, no committed line past this phase, the trial-game copies -- with NOTHING
// blinded (the libraries and salts untouched). Its play quality is the machinery's own ceiling: it should match
// clairvoyant play, so a gap there is a defect in the machinery, not blindness.
inline bool NoopOn() { static const bool v = EnvOn("MTG_SEARCH_BLIND_NOOP"); return v; }
// Decomposition levers for the machinery (DIAGNOSTIC): MTG_SEARCH_BLIND_CHOOSER=0 keeps the plan's put-back / Ponder pin
// (no resolution chooser); MTG_SEARCH_BLIND_REPLAY=1 replays breakpoint continuations and keeps committed lines as the
// clairvoyant executor does. Both are wrong under real blinding; they exist to price each piece under NOOP.
inline bool ChooserOn() { static const bool v = EnvOn("MTG_SEARCH_BLIND_CHOOSER", true); return v; }
inline bool ReplayOn()  { static const bool v = EnvOn("MTG_SEARCH_BLIND_REPLAY"); return v; }
// The chooser's evaluator: MTG_SEARCH_BLIND_EVAL_LA=1 (diagnostic) = a SolveWithLookahead per candidate (win turn, then
// the graded leaf); default = the executor's own decision engine, FullSearchLineHybrid, per candidate (its line's win
// turn) -- measured the closer match to the search's own pin choice (ledger, "the blind machinery").
inline bool EvalLaOn() { static const bool v = EnvOn("MTG_SEARCH_BLIND_EVAL_LA"); return v; }
// The executor's replay / commit stand-downs: on only for a real blind run without the replay diagnostic.
inline bool NoReplay();
inline void BlindInPlace(GameState& s, std::uint64_t h)
{
    if (NoopOn()) { return; }
    NoteVisibleLibraryTop(s);   // a continuously revealed top (Courser) is known, though never placed
    for (std::size_t pi = 0; pi < s.players.size(); ++pi)
    { s.players[pi].library.BlindUnknownOrder(Mix(h, 0x51ull + pi)); }
    const std::uint64_t salt = Mix(h, 0x5A17ull) | (1ull << 62);   // never the real (small) salts
    s.shuffle_salt        = salt;
    s.shuffle_salt_search = salt;
    if (gamesetup::BlindFlipsOn()) { s.coin_flip_salt = Mix(h, 0xF11Bull) | 1ull; }   // flips too (never 0)
}
// The state a real decision's search reads: the real one (mode off) or a blinded copy held in `scratch`.
inline const GameState& View(const GameState& real, std::optional<GameState>& scratch, std::uint64_t tag)
{
    if (!On()) { return real; }
    scratch.emplace(real);
    BlindInPlace(*scratch, Key(real, tag, true));
    return *scratch;
}
// The executor's chooser object: forwards to the engine's evaluation for the phase being played.
struct DrawChooser final : BlindDrawSpellChooser
{
    AIEngine& eng;
    bool      is_pre;
    DrawChooser(AIEngine& e, bool pre) : eng(e), is_pre(pre) {}
    int Choose(const GameState& state, const StackEntry& entry, const CardDefinition& def) override
    { return eng.BlindChooseDrawSpell(state, entry, def, is_pre); }
};
struct ChooserScope
{
    BlindDrawSpellChooser* saved;
    explicit ChooserScope(BlindDrawSpellChooser* c) : saved(g_blind_draw_chooser) { g_blind_draw_chooser = c; }
    ~ChooserScope() { g_blind_draw_chooser = saved; }
    ChooserScope(const ChooserScope&) = delete;
    ChooserScope& operator=(const ChooserScope&) = delete;
};
// MTG_BLIND_TRACE=1 (diagnostic, print-only): every blind chooser decision (the candidate values).
inline bool TraceOn() { static const bool v = EnvOn("MTG_BLIND_TRACE"); return v; }
inline bool NoReplay() { return On() && !ReplayOn(); }
}   // namespace blindsearch

int AIEngine::BlindChooseDrawSpell(const GameState& state, const StackEntry& entry, const CardDefinition& def,
                                   bool is_pre_combat)
{
    if (m_lookahead_depth <= 0 || m_in_rollout) { return -1; }
    const bool pb = def.params.put_back_from_hand > 0;
    // Keep the provider's single-choice restriction when the blind chooser sees the real reveal.
    // Otherwise resolution can execute an option the searched plan deliberately removed.
    const DecisionProvider& provider = ResolveProvider(state);
    if (pb ? provider.PutBackSingleCandidate(state) : provider.ReorderSingleCandidate(state)) { return -1; }
    // ONE blind sample for every candidate (common random numbers: the keyed refill keeps the unknown cards'
    // relative order, so candidates differ by what they place, not by sample noise).
    const std::uint64_t key = blindsearch::Key(state, pb ? 0xB7ull : 0xB9ull, true);
    int count = -1;
    if (!pb)
    {
        // Ponder: the candidate list over the real look (what the player sees when he chooses).
        const Player& ap = state.ActivePlayer();
        const int look = std::min(def.params.cast_reorder, static_cast<int>(ap.library.size()));
        if (look <= 0) { return -1; }
        std::vector<Card> looked;
        for (int i = 0; i < look; ++i) { looked.push_back(ap.library.RawAt(static_cast<std::size_t>(i))); }
        const int saved_da = g_reorder_draw_after;
        g_reorder_draw_after = def.params.draw;
        count = static_cast<int>(TopDispositionCandidates(state, looked, LookKind::Reorder,
                                                          entry.ponder_keep.value_or(-1)).size());
        g_reorder_draw_after = saved_da;
        if (count <= 1) { return -1; }
    }
    // The value of candidate r: resolve the spell on a copy with r pinned (the real draw / look -- the player
    // sees it before he chooses), then a blind search from the state it leaves.
    // A candidate's value: (win turn, the search's graded no-win tie-break) -- the coarse win turn alone ties almost
    // every candidate on this deck (its greedy leaf rarely wins by the horizon), the comparison the search itself
    // refines with the graded leaf.
    long long cur_tb = 0;
    auto eval = [&](int r, int* width_out) -> int
    {
        GameState c = state;
        {
            RevealLogPause _rlp;
            ScriptedPutBack _spb(pb ? r : g_scripted_putback_choice);
            ScriptedReorder _sro(pb ? g_scripted_reorder_choice : r);
            g_putback_resolved_w = -1;
            EffectHandler::Resolve(c, entry, def);
            if (width_out != nullptr) { *width_out = g_putback_resolved_w; }
        }
        cur_tb = std::numeric_limits<long long>::min();
        if (OpponentHasLost(c)) { return c.turn_number; }
        blindsearch::BlindInPlace(c, key);
        SearchBudget b = DecisionBudget();
        int win = m_max_turns + 1, sub = 0;
        if (blindsearch::EvalLaOn() || !is_pre_combat)
        {
            (void)onecensus::Timed([&] { return TurnSolver::SolveWithLookahead(c, is_pre_combat, m_lookahead_depth, m_max_turns, &b, true,
                                                 m_search_post_combat, nullptr, &win, &sub); });
            cur_tb = TurnSolver::LastCommittedTieBreak();
            return win;
        }
        // The executor's own engine (TakeTurn's FullSearchLineHybrid call, value-play levers off: the deck plays no
        // value block), so a candidate is valued the way the real decision values a line.
        static const int s_vmd_env = []{ const char* e = std::getenv("MTG_VALUE_MIN_DEPTH");
                                         return (e && *e) ? std::atoi(e) : -1; }();
        const int vmd = (valuearm::t_arm.value_min_depth >= -1) ? valuearm::t_arm.value_min_depth : s_vmd_env;
        const int escalate_below = (vmd >= 0) ? vmd
                                 : (m_profile.value_trust_depth > 0) ? m_profile.value_trust_depth : m_lookahead_depth + 1;
        TurnSolver::SearchLeafDepthScope _sld(m_profile.search_leaf_depth, m_profile.search_leaf_first_turn_depth);
        int searched_depth = m_lookahead_depth;
        const TurnSolver::SearchLine line = TurnSolver::FullSearchLineHybrid(
            c, m_lookahead_depth, m_max_turns, m_search_post_combat, nullptr, &b, &searched_depth, escalate_below,
            m_budget_ms, m_profile.value_no_fallback, m_profile.value_fallback_take_at, -1, 2, 0, -1.0);
        cur_tb = 0;
        return line.win_turn > 0 ? line.win_turn : m_max_turns + 1;
    };
    int best_r = 0;
    int best_v = 0;
    long long best_tb = 0;
    std::string trace;
    if (pb)
    {
        int w = -1;
        best_v = eval(0, &w);
        best_tb = cur_tb;
        count = w;
        if (count <= 1) { return -1; }
    }
    else
    {
        best_v = eval(0, nullptr);
        best_tb = cur_tb;
    }
    if (blindsearch::TraceOn()) { trace = std::to_string(best_v); }
    for (int r = 1; r < count; ++r)
    {
        const int v = eval(r, nullptr);
        if (blindsearch::TraceOn()) { trace += "," + std::to_string(v); }
        if (v < best_v || (v == best_v && cur_tb < best_tb)) { best_v = v; best_r = r; best_tb = cur_tb; }
    }
    if (blindsearch::TraceOn())
    {
        std::fprintf(stderr, "[blind-choose] seed=%llu T%d %s count=%d pick=%d win=%d values=%s\n",
                     static_cast<unsigned long long>(state.game_seed), state.turn_number,
                     def.card.m_name.c_str(), count, best_r, best_v, trace.c_str());
    }
    return best_r;
}

// THE VIEWER'S SEARCH-BACKED RESOLUTION DEFAULT -- one (answer, blind sample) evaluation. See the declaration; the
// harness (main.cpp ClaudePlayHarness::SearchDefault*) runs each on a fresh thread with a fresh engine, so nothing
// here touches the real game's thread (its choosers, sinks, memos and searched-play flag are that thread's own).
int AIEngine::ValueHumanResolutionSample(const GameState& pre, const StackEntry& entry, const CardDefinition& def,
                                         int known_top, bool is_pre_combat, std::uint64_t sample_key,
                                         TopChooser* top, DigChooser* dig, long long* tie_out)
{
    if (tie_out != nullptr) { *tie_out = std::numeric_limits<long long>::max(); }
    GameState c = pre;
    // What the player has SEEN when he answers is known: the look / the draws (the top `known_top` positions of the
    // library the spell resolves from). Everything else he does not know is re-randomised, once per sample.
    {
        Library& lib = c.players[static_cast<std::size_t>(entry.controller_index)].library;
        const int known = std::min(known_top, static_cast<int>(lib.size()));
        for (int i = 0; i < known; ++i) { lib.NoteKnownAt(static_cast<std::size_t>(i)); }
    }
    blindsearch::BlindInPlace(c, sample_key);
    // The SHIPPED engine from here on: the resolution with the scripted answer, then the search.
    ExecutorMenuScope _shipped;
    {
        RevealLogPause _rlp;            // no log / sink / chooser of any real game on this thread
        ScriptedTopChoice _stc(-1);     // the answer comes from the scripted choosers, never a pin
        ScriptedReorder   _sro(-1);
        ScriptedPutBack   _spb(-1);
        g_play_top_chooser = top;
        g_play_dig_chooser = dig;
        EffectHandler::Resolve(c, entry, def);
        g_play_top_chooser = nullptr;
        g_play_dig_chooser = nullptr;
    }
    if (OpponentHasLost(c)) { return c.turn_number; }
    // The value is what the shipped executor REALISES from here on this sample: the rest of this main phase and every
    // later turn played by this engine (full search at its depth / budget each decision), to the horizon. A single
    // SolveWithLookahead's committed win turn is not enough: at the play depth it rarely reaches a win from an early
    // turn, so every answer tied at "no win" (measured on the Donate references, 2026-12-13).
    const int win = RolloutWinTurnFrom(std::move(c), m_max_turns,
                                       is_pre_combat ? GameEngine::ResumeAt::Main1 : GameEngine::ResumeAt::Main2);
    return win > 0 ? win : m_max_turns + 1;
}

int AIEngine::RolloutWinTurn(GameState trial, int max_turns, int* lands_out)
{
    return RolloutWinTurnFrom(std::move(trial), max_turns, GameEngine::ResumeAt::NewTurn, lands_out);
}

// `from` is where in the CURRENT turn the rollout resumes (see GameEngine::ResumeAt). Every
// between-turns caller passes NewTurn (= the old PlayOut behaviour); a caller that captured its
// trial state part-way through a turn MUST name its own step, or the rest of that turn is skipped
// and the label describes a state the real game cannot reach.
//
// TWO RULES FOR A MID-GAME TRIAL CALLER, both learned the hard way. `from` above is the first.
// The second: this function runs the trial on an EMPTY committed line (see the stash below), so a
// trial's label is always the win turn of a FRESHLY RE-SEARCHED continuation. If you act on that
// label by DEVIATING from what the heuristic -- and therefore what TurnSolver::ApplyPlanDirect,
// and therefore what the search that built m_committed_line -- assumed, the queued line is stale
// by construction: it plans around resources the deviation just spent, and replaying it is a
// train/serve split (label from a fresh search, realised game from a stale plan). Every such
// caller must ClearCommittedContinuation() on the deviating branch, including its
// pending observed suffix. Cleanup discard, Vial charge and Land's Edge each needed
// separate bug hunts; the last cost two full turns on TH s3304 gi301, unrecoverable
// at depth 8 / budget 60000. New deviation sites need the same invalidation.
// See docs/design/th-colourless-first-s3003-gi301.md §7.6.
int AIEngine::RolloutWinTurnFrom(GameState trial, int max_turns,
                                 GameEngine::ResumeAt from, int* lands_out)
{
    RevealLogPause _rlp;  // rollout: suppress scry/dig reveal logging (real play only)
    HumanPlaySuppress _hps;  // rollout: play autonomously even under --claude-play (bottoming/keep parity)
    // Census `probe` column (TurnCensus.h). This is a WHOLE TRIAL GAME played to label a decision,
    // not the game in progress -- and its decisions ARE census roots (the root predicate reads
    // TurnSolver's g_rollout_nest, which this path leaves at 0), so without the tag a bottoming
    // pass's 17 trial games read as 17 replays of ordinary main-phase volume on every turn.
    turncensus::ProbeTag _tcp;
    GameLogger* saved = m_logger;
    m_logger          = nullptr;
    m_in_rollout      = true;
    // Attach the deck's learned play models to the rollout state so a DIRECT rollout (keep/bottom
    // generator, MULL-EV, Land's Edge probe -- all of which call PlayOut without going through
    // RunGame::HandleMulligan) plays like the SHIPPED deck. HandleMulligan is the normal hook that
    // sets these (see there); the rollout bypasses it (the hand is pre-built), so without this the
    // value/eval model is null throughout the rollout and every full-depth leaf falls back to the
    // slow SimulateToEnd horizon rollout instead of the O(1) learned value leaf -- a ~train/serve
    // MISMATCH (the gen played a value-less policy the deck never serves) AND the dominant cost of
    // the exhaustive-keep generator (measured: the value leaf was 100% inert; MTG_VALUE_MODEL=0 was
    // byte-for-byte the same speed). Non-owning; m_profile outlives every deep copy the search makes.
    trial.m_value_model = m_profile.value_model.empty() ? nullptr : &m_profile.value_model;
    trial.m_evaluator   = m_profile.eval_model.empty()  ? nullptr : &m_profile.eval_model;
    trial.m_model_feat_mask = dominance::ModelFeatureMask(trial.m_evaluator)
                            | dominance::ModelFeatureMask(trial.m_value_model);
    ShuffleEvalGuard  _seg(true);   // decoupling instrument: rollout shuffles use shuffle_salt_search
    // BLIND SEARCH (blindsearch; off => untouched): a trial game played on the REAL library would read the real
    // future, so it is played on a blinded copy. One sample per (game, turn) -- not per trial hand -- so the
    // candidates of one decision (each bottom) share it (common random numbers).
    if (blindsearch::On()) { blindsearch::BlindInPlace(trial, blindsearch::Key(trial, 0x7121A1ull, /*with_hand=*/false)); }
    // The rollout PlayOut shares this AIEngine by reference, so isolate its committed
    // full-depth line: stash the real game's line, run the rollout on a fresh empty
    // line, then restore. Otherwise the rollout would consume/overwrite the line the
    // real game is mid-way through replaying.
    std::deque<TurnSolver::PhasePlan> saved_line = std::move(m_committed_line);
    TurnSolver::ObservedContinuation saved_observed = std::move(m_pending_observed);
    auto saved_native = std::move(m_observed_native_phase);
    const auto saved_observed_next = m_pending_observed_next;
    auto saved_awaiting = std::move(m_observed_awaiting_completion);
    auto saved_completion_owner = std::move(m_observed_completion_owner);
    const bool saved_terminal_equal = m_observed_terminal_equal;
    ClearCommittedContinuation();
    const int saved_discard_pin = m_discard_choice_pin;
    m_discard_choice_pin = -1;
    const int saved_vial_pin = m_vial_choice_pin;
    m_vial_choice_pin = -1;
    const int saved_atk_pin = m_atk_release_pin;
    m_atk_release_pin = -1;
    std::vector<int> saved_script_atk_pin = std::move(m_script_atk_pin);
    m_script_atk_pin.clear();
    // MTG_ONE_APPLIER's first-entry key: the trial starts clean and hands the outer game's key back (report 8).
    const OneApplierPhaseKey saved_one_applier_last = t_one_applier_last;
    t_one_applier_last = OneApplierPhaseKey{};
    GameEngine engine(*this);
    engine.SetStopAfterTurn(m_bottom_turn_cap);   // MTG_BOTTOM_TURN_CUT (0 = off); consumed here
    m_bottom_turn_cap = 0;
    int win_turn = engine.PlayOutFrom(trial, max_turns, from);
    if (lands_out)
    {
        int n = 0;
        for (const Permanent& p : trial.battlefield)
        { if (p.controller_index == 0 && p.card.IsLand()) { ++n; } }
        *lands_out = n;
    }
    m_committed_line = std::move(saved_line);
    m_pending_observed = std::move(saved_observed);
    m_observed_native_phase = std::move(saved_native);
    m_pending_observed_next = saved_observed_next;
    m_observed_awaiting_completion = std::move(saved_awaiting);
    m_observed_completion_owner = std::move(saved_completion_owner);
    m_observed_terminal_equal = saved_terminal_equal;
    m_discard_choice_pin = saved_discard_pin;
    m_vial_choice_pin    = saved_vial_pin;
    m_atk_release_pin    = saved_atk_pin;
    m_script_atk_pin     = std::move(saved_script_atk_pin);
    t_one_applier_last   = saved_one_applier_last;
    m_in_rollout = false;
    m_logger     = saved;
    return win_turn > 0 ? win_turn : max_turns + 1;
}

int AIEngine::RolloutKeepWinTurn(GameState trial, int mulligan_count, int max_turns,
                                 std::vector<char>* out_hit, int* lands_out)
{
    // The keep-model generator's oracle: evaluate the value of KEEPING this opening hand at
    // the given mulligan depth. Bottom `mulligan_count` cards exactly as HandleMulligan would
    // (lookahead bottoming, on at depth > 0), then play the game out clairvoyantly. The result
    // is the same win turn the deck would realise if it kept this hand -- so a label derived
    // from it (keep iff this beats the expected value of mulliganing) matches real play.
    //
    // ONE CALL IS ONE WHOLE GAME, so it gets the game-start cache clear HandleMulligan gives a real
    // game (TurnSolver::ClearPerGameCaches -- every thread_local plan memo, the bp-enum cache, the
    // combo-route memo, the payable-mana cache, the hybrid's learned R/G). Every caller is a
    // generator that hands this function many rollouts on one reused worker thread -- the exhaustive
    // keep generator (run_batch / run_one / MTG_KEEP_BENCH), equivalence discovery, the
    // keep-model trainer and the comp scorer (MTG_SCORE_*) -- and none of them goes through
    // HandleMulligan, so before this clear a rollout's caches held whatever the previous rollouts on
    // the same thread left there, and the work-stealing item order decided which rollouts shared a
    // thread. That is the cross-game channel docs/design/batch-run-to-run-nondeterminism.md forbids:
    // a label must be a pure function of its (hand, seed, settings), the same at 1 thread as at 32.
    // Measured 2026-10-17 (docs/design/edf-round3-2026-10-17.md). NEVER call this from inside a game
    // (it would wipe that game's caches mid-play); in-game trial games use RolloutWinTurn directly.
    // MTG_LEGACY_ROLLOUT_KEEP_CACHE_CARRY=1 restores the carry (A/B only).
    static const bool s_legacy_carry = EnvOn("MTG_LEGACY_ROLLOUT_KEEP_CACHE_CARRY");
    if (!s_legacy_carry) { TurnSolver::ClearPerGameCaches(); }
    SetMaxTurns(max_turns);
    if (mulligan_count > 0) { BottomCards(trial, mulligan_count, max_turns); }
    // Execution-trace: if a touch index + output vector are supplied, record which cards' effects run
    // during this rollout's playout (docs/design/execution-trace-carry.md). off => byte-identical.
    if (m_touch_index && out_hit)
    {
        rollout_touch::Sink sink; sink.index = m_touch_index; sink.hit = out_hit;
        rollout_touch::Sink* saved = rollout_touch::g_sink;
        rollout_touch::g_sink = &sink;
        int wt = RolloutWinTurn(std::move(trial), max_turns, lands_out);
        rollout_touch::g_sink = saved;
        return wt;
    }
    return RolloutWinTurn(std::move(trial), max_turns, lands_out);
}

void AIEngine::BottomCards(GameState& state, int count, int max_turns)
{
    BottomCostScope _bcs(count);   // MTG_ROLLOUT_STATS cost attribution; see BottomCostScope
    Player& ap = state.ActivePlayer();

    // Blind exhaustive-policy bottoming: when the deck carries an exhaustive keep/bottom table and it
    // covers this hand's bucket composition, bottom toward the table's optimal kept-subcomposition
    // (expected over library continuations -- no clairvoyance), overriding the lookahead/heuristic.
    // Falls through when the policy is absent, has no bottoming table, or doesn't cover the hand, so
    // decks without an exhaustive policy are byte-identical. Consistent with KeepHand's Decide consult.
    //
    // Driven by the PROFILE's bottoming_enabled flag, which generation ALWAYS bakes true
    // (analyzer/main.cpp) -- there is no off switch and no per-deck judgment to make. A table that
    // ships has bottoming on; every deck in the repo reads true. (This comment used to say "off for
    // low-R/noise-limited profiles, on for validated high-R ones". That was the ORIGINAL 2026-07
    // policy from docs/design/exhaustive-keep-policy.md and it has not been true since generation
    // started baking the flag on; it survived long enough to make an agent hedge a shipped adoption
    // as though enabling bottoming were a decision it had made. It is not.)
    //
    // MTG_EXHAUSTIVE_BOTTOM is a 3-state override that exists FOR THE A/B HARNESS ONLY: unset =>
    // follow the profile flag; "0" => force off; else => force on. test/keepmodel_exhaustive_ab.sh
    // uses it to isolate the two halves -- KM_MODE=keep pins it to 0 on BOTH arms so the keep effect
    // is measured with bottoming held identical, and KM_MODE=bottom toggles it as the axis under
    // test. Nothing outside that harness sets it. Keep is presence-gated and independent.
    static const int bottom_override = []
    { const char* e = std::getenv("MTG_EXHAUSTIVE_BOTTOM");
      if (!e || !*e) { return -1; } return std::string(e) == "0" ? 0 : 1; }();
    const bool exhaustive_bottom = (bottom_override >= 0) ? (bottom_override == 1)
                                        : (m_profile.exhaustive_keep && m_profile.exhaustive_keep->bottoming_enabled);
    // Defer to a forced-mulligan replay (must bottom the EXACT recorded cards) and to an external
    // bottom chooser (claude-play / human-play drives the pick) -- the exhaustive table is an
    // AUTONOMOUS bottomer, so it stands down whenever a replay or a human is in control, exactly as the
    // lookahead/heuristic path below guards itself with !m_forced_mull_active.
    if (exhaustive_bottom && m_profile.HasExhaustiveKeep()
        && !m_forced_mull_active && !m_external_bottom_chooser)
    {
        std::vector<std::string> names;
        names.reserve(ap.hand.size());
        for (const Card& c : ap.hand) { names.push_back(c.m_name.str()); }
        std::vector<int> target;
        if (m_profile.exhaustive_keep->DecideBottom(names, count, state.on_the_play, target))
        {
            // The table chooses how many cards to keep from each bucket. When a bucket contains
            // different card names, an explicit per-deck order wins (e.g. Mystical Tutor over
            // Personal Tutor). Otherwise bottom its least valuable physical member by marginal
            // card score, then a duplicate before a singleton when scores tie (the lone
            // Preordain can be useful alongside Ponder), then first-copy score. No scores or
            // order => original hand order.
            const auto& n2b = m_profile.exhaustive_keep->name_to_bucket;
            for (int i = 0; i < count && !ap.hand.empty(); ++i)
            {
                std::vector<int> comp(m_profile.exhaustive_keep->buckets.size(), 0);
                for (const Card& c : ap.hand)
                { auto it = n2b.find(c.m_name.str()); if (it != n2b.end()) { comp[it->second]++; } }
                int pick = -1;
                int pick_bucket = -1;
                for (int j = 0; j < static_cast<int>(ap.hand.size()); ++j)
                {
                    auto it = n2b.find(ap.hand[j].m_name.str());
                    if (it != n2b.end() && comp[it->second] > target[it->second])
                    { pick = j; pick_bucket = it->second; break; }
                }
                if (pick < 0) { break; }   // already at target (shouldn't happen for a tabled hand)
                bool distinct_names = false;
                for (int j = pick + 1; j < static_cast<int>(ap.hand.size()); ++j)
                {
                    auto it = n2b.find(ap.hand[j].m_name.str());
                    if (it == n2b.end() || it->second != pick_bucket) { continue; }
                    distinct_names |= ap.hand[j].m_name != ap.hand[pick].m_name;
                }
                // An explicit profile policy opts a deck into physical-member selection.
                // Existing merged tables retain their original first-card behavior.
                if (distinct_names && !m_profile.bucket_bottom_keep_order.empty())
                {
                    std::map<std::string, int> copies;
                    for (const Card& c : ap.hand) { ++copies[c.m_name.str()]; }
                    double best_marginal = CardScore(ap.hand[pick].m_name, copies[ap.hand[pick].m_name.str()] - 1);
                    double best_first = CardScore(ap.hand[pick].m_name, 0);
                    int best_copies = copies[ap.hand[pick].m_name.str()];
                    for (int j = pick + 1; j < static_cast<int>(ap.hand.size()); ++j)
                    {
                        auto it = n2b.find(ap.hand[j].m_name.str());
                        if (it == n2b.end() || it->second != pick_bucket) { continue; }
                        const double marginal = CardScore(ap.hand[j].m_name, copies[ap.hand[j].m_name.str()] - 1);
                        const double first = CardScore(ap.hand[j].m_name, 0);
                        const int n_copies = copies[ap.hand[j].m_name.str()];
                        int order_cmp = 0;
                        for (const auto& group : m_profile.bucket_bottom_keep_order)
                        {
                            auto a = std::find(group.begin(), group.end(), ap.hand[j].m_name.str());
                            auto b = std::find(group.begin(), group.end(), ap.hand[pick].m_name.str());
                            if (a != group.end() && b != group.end())
                            { order_cmp = a < b ? 1 : (a > b ? -1 : 0); break; }
                        }
                        if (order_cmp < 0 || (order_cmp == 0 &&
                            (marginal < best_marginal || (marginal == best_marginal &&
                            (n_copies > best_copies || (n_copies == best_copies && first < best_first))))))
                        { pick = j; best_marginal = marginal; best_first = first; best_copies = n_copies; }
                    }
                }
                if (!m_profile.bucket_bottom_keep_order.empty())
                { m_last_bottomed_numbers.push_back(ap.hand[pick].m_number); }
                if (m_logger) { m_logger->LogBottomed(ap.hand[pick].m_number, ap.hand[pick].m_name); }
                ap.library.push_back(ap.hand[pick]);
                ap.library.NoteBottomed();
                ap.hand.erase(ap.hand.begin() + pick);
            }
            return;
        }
        WarnUnbucketedOnce(m_profile.exhaustive_keep->FirstUnbucketed(names));
    }

    // BOTTOMING-EVAL SETTINGS OVERRIDE (MTG_BOTTOM_EVAL_DEPTH / MTG_BOTTOM_EVAL_BUDGET, ints,
    // unset = off => byte-identical). When set, the clairvoyant bottoming rollouts below run at
    // this lookahead depth / virtual-ms budget instead of inheriting the game's play settings.
    // WHY: with no exhaustive bottom table this block is the deck's dominant cost -- 90.4% of
    // FiveColour's runtime (callgrind, 2026-08-10) and ~92% of Fluctuator's (units A/B,
    // 2026-09-06: 9.1 -> 0.69 s/game at d3 b20 with rollouts off) -- because every candidate
    // pays a FULL game at play settings. The rollouts also EARN their keep (-0.08 turns on
    // Fluctuator vs the blind heuristic), so what this lever measures is how much of that
    // quality survives CHEAPER rollouts (the removal choice needs relative ranking of hands,
    // not exact win turns). Scoped strictly around the rollout loops, AFTER the gates: the
    // LookaheadBottoming() gates read the REAL play depth, so depth 0 here still means
    // "roll out, played greedily", not "rollouts off".
    static const int  s_beval_depth      = EnvInt("MTG_BOTTOM_EVAL_DEPTH", -1);
    static const int  s_beval_budget     = EnvInt("MTG_BOTTOM_EVAL_BUDGET", -1);
    static const int  s_beval_topk_env   = EnvInt("MTG_BOTTOM_EVAL_TOPK", 0);
    // Per-deck policy (profile `bottom_eval_*`, see MulliganProfile) with the env as an
    // EXPLICIT-set override (A/B hatch): an env var that is set -- even to the "off" value --
    // wins over the profile, so an arm can force the legacy behaviour on a deck that ships a
    // policy. Unset env + unset profile => -1/-1/0 => byte-identical legacy rollouts.
    static const bool s_beval_depth_set  = EnvSet("MTG_BOTTOM_EVAL_DEPTH");
    static const bool s_beval_budget_set = EnvSet("MTG_BOTTOM_EVAL_BUDGET");
    static const bool s_beval_topk_set   = EnvSet("MTG_BOTTOM_EVAL_TOPK");
    const int eff_beval_depth  = s_beval_depth_set  ? s_beval_depth    : m_profile.bottom_eval_depth;
    const int eff_beval_budget = s_beval_budget_set ? s_beval_budget   : m_profile.bottom_eval_budget_ms;
    const int eff_beval_topk   = s_beval_topk_set ? s_beval_topk_env : m_profile.bottom_eval_topk;
    static const int  s_beval_units_env  = EnvInt("MTG_BOTTOM_EVAL_UNITS", -1);
    const int eff_beval_units  = EnvSet("MTG_BOTTOM_EVAL_UNITS") ? s_beval_units_env : m_profile.bottom_eval_units;
    // TURN CUT (MTG_BOTTOM_TURN_CUT, SOUND, default ON; =0 plays every candidate out). A candidate whose
    // trial game has finished the incumbent best win turn without winning can neither beat nor tie it,
    // and what the pick reads is only WHICH candidates tie the minimum: `allowed` below, and in the
    // legal-subset table which masks equal the global best G (every step's best is G, since each pick
    // stays inside a G-mask). So the game is stopped there (GameEngine::SetStopAfterTurn -- a loop
    // check, the search inside the trial never sees it) and scores max_turns+1 like an unwon game:
    // still above G, so the pick is unchanged. Off where a score is read for more than that: the
    // two-stage refine ranks EVERY candidate (MTG_BOTTOM_EVAL_TOPK), and an external chooser may pick
    // outside the best, after which a later step's minimum is taken over non-best masks.
    // NivMizzetCombo: with no keep table the losing candidates' turns 5-8 were most of the bottoming
    // wall, itself 51-64% of the deck's tier cost (docs/design/analysis-NivMizzetCombo.md).
    static const bool s_turn_cut_env = EnvOn("MTG_BOTTOM_TURN_CUT", true);
    const bool turn_cut = heurarm::Flag(heurarm::BOTTOM_TURN_CUT, s_turn_cut_env)
                       && eff_beval_topk <= 0 && !m_external_bottom_chooser;
    struct BottomEvalScope
    {
        AIEngine& eng; int save_d; int save_b; long long save_u;
        BottomEvalScope(AIEngine& e, int d, int b, int u = -1)
            : eng(e), save_d(e.m_lookahead_depth), save_b(e.m_budget_ms), save_u(e.m_budget_units_override)
        {
            if (d >= 0) { e.m_lookahead_depth = d; }
            if (b >= 0) { e.m_budget_ms = b; }
            if (u > 0)  { e.m_budget_units_override = u; if (e.m_budget_ms <= 0) { e.m_budget_ms = 1; } }
        }
        ~BottomEvalScope() { eng.m_lookahead_depth = save_d; eng.m_budget_ms = save_b; eng.m_budget_units_override = save_u; }
    };

    // One transposition table shared across every candidate rollout of this whole
    // bottoming pass: each RolloutWinTurn plays a full lookahead game over the same
    // fixed library, so later turns/candidates reuse memoised exact win turns rather
    // than rebuilding a fresh table ~(count*hand_size) times. Scoped to this loop only
    // (m_shared_tt restored to its prior value on return), so the real game and any
    // enclosing rollout are unaffected and byte-identical. See m_shared_tt.
    TranspositionTable  shared_tt;
    TranspositionTable* saved_tt = m_shared_tt;
    m_shared_tt = LookaheadBottoming() ? &shared_tt : saved_tt;

    // LEGAL-SIZE SUBSET TABLE (MTG_BOTTOM_LEGAL, default ON, adopted 2026-08-26 (=0 disables) -- with the
    // overhaul flip's rebaseline). The shipped greedy scores each candidate removal on a hand
    // that is still (count - i - 1) cards TOO BIG, so a line that needs EVERY remaining card can
    // score win-N at step i yet be unrealisable by any legal keep -- st374's mull-3: "bottom Sol
    // Ring" tied at 4 off a 5-card-only line (the chip + Terastodon line needs all 3 Forests +
    // Llanowar + Natural Order), killing the only real 4-win keep (Sol Ring -> T2 Natural
    // Order). Fix: roll out every LEGAL removal SUBSET once (C(h,count) <= 35 trials, shared-TT
    // amortised, vs the greedy's h+(h-1)+... oversized trials), then run the SAME per-step
    // greedy where a candidate's score is the best win over subsets consistent with the bottoms
    // so far -- a candidate is allowed iff SOME legal completion achieves the best win. Later
    // steps reuse the table (no further rollouts) and the heuristic tiebreak among allowed
    // candidates is unchanged. Clairvoyant path only (the blind bottomer keeps its own model).
    static const bool s_legal_trials = EnvOn("MTG_BOTTOM_LEGAL", true);
    static const bool s_name_dedupe_env = EnvOn("MTG_BOTTOM_NAME_DEDUPE", true);   // default ON: PD 1,200 games byte-identical, -12..-16% CPU (2026-09-29)
    const bool s_name_dedupe = heurarm::Flag(heurarm::BOTTOM_NAME_DEDUPE, s_name_dedupe_env);
    // MTG_BOTTOM_PREF_ORDER (below) needs the refine test on its own; the stops ride turn_cut.
    static const bool s_trial_trace = EnvOn("MTG_BOTTOM_TRIAL_TRACE");   // diagnostic (GameEngine.h)
    const bool refine_active = eff_beval_topk > 0 && (eff_beval_depth >= 0 || eff_beval_budget >= 0);
    std::vector<int>  subset_win;    // win turn per removal mask over the initial hand (0 = not a legal mask)
    std::vector<int>  nums0;         // initial hand card numbers, in mask-bit order
    std::uint32_t     done_mask = 0; // bottoms committed so far, as initial-hand bits
    bool subset_table = false;
    {
        static const bool s_rollouts_on = EnvOn("MTG_BOTTOM_ROLLOUTS", true);
        static const bool s_blind       = EnvOn("MTG_NC_BLIND_BOTTOM");
        const int h0 = static_cast<int>(ap.hand.size());
        if (s_legal_trials && count > 1 && count < h0 && h0 <= 16
            && LookaheadBottoming() && !m_forced_mull_active && s_rollouts_on && !s_blind)
        {
            auto popcnt = [](std::uint32_t v) { int n = 0; while (v) { v &= v - 1; ++n; } return n; };
            subset_win.assign(std::size_t{1} << h0, 0);
            nums0.reserve(h0);
            for (const Card& c : ap.hand) { nums0.push_back(c.m_number); }
            auto roll_mask = [&](std::uint32_t m)
            {
                GameState trial = state;
                Player& tp = trial.ActivePlayer();
                // Bottom the masked cards in ascending hand order (the order the step greedy
                // would send them down), erasing descending so indices stay valid.
                for (int idx = 0; idx < h0; ++idx)
                { if (m & (1u << idx)) { tp.library.push_back(tp.hand[idx]); } }
                for (int idx = h0 - 1; idx >= 0; --idx)
                { if (m & (1u << idx)) { tp.hand.erase(tp.hand.begin() + idx); } }
                return RolloutWinTurn(std::move(trial), max_turns);
            };
            {
                BottomEvalScope _beval(*this, eff_beval_depth, eff_beval_budget, eff_beval_units);   // cheap-eval override, subset rollouts only
                // NAME DEDUPE (MTG_BOTTOM_NAME_DEDUPE): two masks that bottom the same multiset of
                // NAMES leave the same hand and the same library up to which physical copy sits where,
                // so the second is scored from the first instead of playing another full game. The
                // canonical mask takes the LOWEST-indexed copies of each name; moving a bit to a lower
                // index only lowers the mask, so the canonical one is always scored before its twins.
                std::vector<int> grp(static_cast<std::size_t>(h0));
                for (int a = 0; a < h0; ++a)
                {
                    grp[a] = a;
                    for (int b = 0; b < a; ++b)
                    { if (ap.hand[b].m_name.str() == ap.hand[a].m_name.str()) { grp[a] = b; break; } }
                }
                auto canon = [&](std::uint32_t m)
                {
                    std::uint32_t c = 0;
                    for (int g = 0; g < h0; ++g)
                    {
                        if (grp[g] != g) { continue; }
                        int k = 0;
                        for (int a = g; a < h0; ++a) { if (grp[a] == g && (m & (1u << a))) { ++k; } }
                        for (int a = g; a < h0 && k > 0; ++a) { if (grp[a] == g) { c |= 1u << a; --k; } }
                    }
                    return c;
                };
                const bool sub_stop_ok = turn_cut;   // MTG_BOTTOM_TURN_CUT (refine / external chooser excluded)
                // Trial ORDER and STRICT STOP (MTG_BOTTOM_PREF_ORDER, default ON; see the block
                // comment at the per-candidate loop below for the argument). Each legal mask gets the
                // key the step greedy below would give it if it were the only mask at the pass
                // minimum: the preference rank of the card each step would pick from it. Under
                // priority-choice HeuristicBottomPick (verified per hand state by
                // BottomPreferenceOrder) the greedy's final set is the KEY-MINIMUM mask among those
                // at the pass minimum G, so a mask run after a better-keyed mask that already reached
                // W can only matter by winning STRICTLY before W.
                std::vector<std::uint32_t> masks;
                for (std::uint32_t m = 0; m < (1u << h0); ++m) { if (popcnt(m) == count) { masks.push_back(m); } }
                bool sub_strict = sub_stop_ok && BottomPrefOrderOn();
                if (sub_strict)
                {
                    std::map<std::uint32_t, std::vector<int>> pref_memo;   // chosen-set -> rank per hand slot
                    std::vector<std::pair<std::vector<int>, std::uint32_t>> keyed;
                    keyed.reserve(masks.size());
                    for (std::uint32_t m : masks)
                    {
                        std::vector<int> key;
                        std::vector<int> slot(static_cast<std::size_t>(h0));   // hand slot -> initial index
                        for (int a = 0; a < h0; ++a) { slot[static_cast<std::size_t>(a)] = a; }
                        std::uint32_t chosen = 0;
                        for (int step = 0; step < count && sub_strict; ++step)
                        {
                            auto it = pref_memo.find(chosen);
                            if (it == pref_memo.end())
                            {
                                std::vector<Card> hk;
                                for (int a = 0; a < h0; ++a) { if (!((chosen >> a) & 1u)) { hk.push_back(ap.hand[static_cast<std::size_t>(a)]); } }
                                std::vector<int> ord, rank;
                                if (BottomPreferenceOrder(hk, ord))
                                {
                                    rank.assign(ord.size(), 0);
                                    for (std::size_t r = 0; r < ord.size(); ++r) { rank[static_cast<std::size_t>(ord[r])] = static_cast<int>(r); }
                                }
                                it = pref_memo.emplace(chosen, std::move(rank)).first;
                            }
                            const std::vector<int>& rank = it->second;
                            if (rank.empty()) { sub_strict = false; break; }
                            int best_r = -1, best_a = -1;
                            for (std::size_t p = 0; p < slot.size(); ++p)
                            {
                                const int a = slot[p];
                                if (((m >> a) & 1u) && (best_r < 0 || rank[p] < best_r)) { best_r = rank[p]; best_a = static_cast<int>(p); }
                            }
                            key.push_back(best_r);
                            chosen |= 1u << slot[static_cast<std::size_t>(best_a)];
                            slot.erase(slot.begin() + best_a);
                        }
                        keyed.emplace_back(std::move(key), m);
                    }
                    if (sub_strict)
                    {
                        std::sort(keyed.begin(), keyed.end());
                        for (std::size_t q = 0; q < keyed.size(); ++q) { masks[q] = keyed[q].second; }
                    }
                }
                int pass_best = std::numeric_limits<int>::max();
                for (std::uint32_t m : masks)
                {
                    std::uint32_t roll = m;   // the mask whose trial is played (its canonical twin, deduped)
                    if (s_name_dedupe)
                    {
                        const std::uint32_t c = canon(m);
                        if (subset_win[c] != 0)   // c == m: rolled early as a twin's canonical (key order)
                        {
                            subset_win[m] = subset_win[c];
                            if (BottomCostStatsOn()) { g_bottom_dedup.fetch_add(1, std::memory_order_relaxed); }
                            continue;
                        }
                        roll = c;   // == m in mask order (the canonical is lower, so already scored)
                    }
                    int stop = (sub_stop_ok && pass_best <= max_turns) ? pass_best : 0;
                    int win  = 0;
                    if (sub_strict && stop > 0)
                    {
                        stop = pass_best - 1;            // must win STRICTLY before the best to matter
                        if (stop < 1) { win = pass_best + 1; }   // nothing wins before turn 1
                    }
                    if (win == 0)
                    {
                        m_bottom_turn_cap = stop;
                        if (s_trial_trace) { t_bottom_trial_trace = static_cast<long long>(roll) + 1; }
                        win = roll_mask(roll);
                        m_bottom_turn_cap = 0;
                        // A trial capped at `stop` with no win reads max_turns + 1 (RolloutWinTurnFrom),
                        // already worse than the best: no stand-in can tie it.
                        if (BottomCostStatsOn()) { g_bottom_rolls.fetch_add(1, std::memory_order_relaxed); }
                    }
                    subset_win[roll] = win;
                    subset_win[m]    = win;
                    pass_best = std::min(pass_best, win);
                }
            }
            // TWO-STAGE REFINE (MTG_BOTTOM_EVAL_TOPK=K, default 0 = off). Only meaningful when
            // MTG_BOTTOM_EVAL_DEPTH/_BUDGET made stage 1 cheap: re-roll the K cheap-best legal
            // subsets at the deck's REAL play settings (the scope above has closed), overwriting
            // their table entries. Cheap scores rank; searched scores decide. A searched score is
            // systematically earlier than a cheap one, so the step greedy below is effectively
            // choosing among the refined subsets -- which is the intent: full-fidelity comparison
            // where it matters, greedy triage everywhere else. Deterministic: stable sort on
            // (win, ascending mask).
            if (eff_beval_topk > 0 && (eff_beval_depth >= 0 || eff_beval_budget >= 0))
            {
                std::vector<std::uint32_t> order;
                for (std::uint32_t m = 0; m < static_cast<std::uint32_t>(subset_win.size()); ++m)
                { if (subset_win[m] != 0) { order.push_back(m); } }
                std::stable_sort(order.begin(), order.end(),
                                 [&](std::uint32_t x, std::uint32_t y)
                                 { return subset_win[x] < subset_win[y]; });
                if (static_cast<int>(order.size()) > eff_beval_topk)
                { order.resize(static_cast<std::size_t>(eff_beval_topk)); }
                for (std::uint32_t m : order) { subset_win[m] = roll_mask(m); }
            }
            subset_table = true;
        }
    }

    // When forced, bottom EXACTLY the listed cards (its size, not `count`): a full list (size ==
    // count) is a faithful replay; an empty/short list is a deliberate probe that exposes the
    // pre-bottom depth-N hand (used to derive the bottomed set when patching old references).
    const int stop = m_forced_mull_active ? static_cast<int>(m_forced_bottom_numbers.size()) : count;
    for (int i = 0; i < stop && !ap.hand.empty(); ++i)
    {
        int hand_size = static_cast<int>(ap.hand.size());
        std::vector<char> allowed(hand_size, 1);

        // SIZING PROBE (MTG_BOTTOM_ROLLOUTS=0), default ON => byte-identical. Bottoming is 90.4% of
        // FiveColour's runtime at shipped play (callgrind, 2026-08-10) because this block runs a FULL
        // game rollout per candidate per bottom step and the deck has no exhaustive bottom table to
        // short-circuit it. Turning the rollouts off leaves `allowed` all-ones, so HeuristicBottomPick
        // below decides alone -- which is the K=0 end of the "pre-filter candidates before rolling
        // out" lever, and therefore an upper bound on what that lever can save and on what it costs
        // in play quality. A probe, not a proposal: measure both arms before designing anything.
        static const bool s_bottom_rollouts = EnvOn("MTG_BOTTOM_ROLLOUTS", true);
        if (LookaheadBottoming() && !m_forced_mull_active && s_bottom_rollouts)
        {
            // Clairvoyant greedy: roll out a full game for removing each candidate
            // card (it goes to the bottom of the library, so the draws the rollout
            // sees are the real future draws). The best removal is the one that
            // preserves the earliest win. Restrict the heuristic tiebreak below to
            // those win-optimal removals, so lookahead only ever overrides the
            // heuristic to secure a strictly earlier win.
            //
            // BLIND (non-clairvoyant) bottoming, MTG_NC_BLIND_BOTTOM (default off => byte-identical):
            // the lookahead bottomer above reads the REAL post-bottom draws (each rollout keeps the true
            // library order), so its removal choice is CLAIRVOYANT -- which contaminates the otherwise
            // non-clairvoyant NC play policy's pipeline (the decouple instrument on Hinata attributes the
            // whole coupled->decoupled drop to THIS stage, not to ReshuffleAvgChoosePlan). When on, each
            // candidate's trial library is RESHUFFLED to an unseen future (game_seed-derived salt, so it
            // is executor-order-INDEPENDENT) and averaged over K samples, matching the NC turn policy's
            // reshuffle-averaged evaluation. The removal is then judged on EXPECTED win turn over unknown
            // draws, not the one true draw sequence. See ReshuffleAvgChoosePlan / learned-d0-policy.md.
            static const bool s_blind_bottom = EnvOn("MTG_NC_BLIND_BOTTOM");
            static const int  s_blind_k      = []{ const char* e = std::getenv("MTG_NC_BLIND_BOTTOM_K");
                                                   return (e && *e) ? std::max(1, std::atoi(e)) : 4; }();
            // SEED DECORRELATION (MTG_NC_BLIND_BOTTOM_SALT, default 0 => byte-identical).
            // The blind reshuffle below uses game_seed + 0x9E3779B97F4A7C15*(k+1) + ..., so at
            // k=0,i=0,j=0 it is EXACTLY MTG_CONFOUND_BOTTOM's post-decision seed
            // (game_seed + 0x9E3779B97F4A7C15, HandleMulligan). Under the confound that makes the
            // FIRST candidate of each decision the only one evaluated against a future correlated
            // with the one the game will actually deal -- a per-decision asymmetry that favours
            // j=0, and at K=1 it fires on every decision. Harmless for the NC work this flag was
            // built for (which does not run the confound), fatal for using the blind bottomer as a
            // measuring instrument INSIDE a confounded A/B. Set a salt there to break it.
            static const unsigned long long s_blind_salt =
                []{ const char* e = std::getenv("MTG_NC_BLIND_BOTTOM_SALT");
                    return (e && *e) ? std::strtoull(e, nullptr, 10) : 0ULL; }();
            std::vector<int> win_turn(hand_size, 0);
            int best_win = std::numeric_limits<int>::max();
            {
            BottomEvalScope _beval_pc(*this, eff_beval_depth, eff_beval_budget, eff_beval_units);   // covers the per-candidate and blind-K rollouts
            // TRIAL ORDER + STRICT STOP (MTG_BOTTOM_PREF_ORDER, default ON, 2026-10-20). The pick is
            // HeuristicBottomPick over the candidates whose win turn equals the step minimum G. When
            // that function is a PRIORITY choice on this hand -- it returns the first allowed card of
            // one fixed order, which BottomPreferenceOrder verifies over all 2^h allowed sets rather
            // than assumes -- the pick is the most-preferred candidate at G. So run the candidates in
            // that order: once a candidate has reached W, every later one is LESS preferred and can
            // change the pick only by winning STRICTLY before W, so its trial stops after turn W - 1
            // (P3's stop was after W) and a stopped trial reads W + 1, not W. The values feed nothing
            // but `allowed` (no refine, no external chooser, no blind averaging -- all excluded): the
            // final allowed set loses only candidates less preferred than an allowed one, and the
            // most-preferred candidate at G is still in it, so the pick is unchanged. Every turn a
            // trial does play is played exactly as before (same state, same stop-free turns); the
            // one cross-trial channel is the shared bottoming TT's history, as for P3's stop.
            // Where the property fails, or for an oversized hand, the plain order and P3's stop run.
            std::vector<int> pc_order;
            const bool pc_strict = !subset_table && !s_blind_bottom && !refine_active
                                && !m_external_bottom_chooser && BottomPrefOrderOn()
                                && BottomPreferenceOrder(ap.hand, pc_order);
            if (!pc_strict)
            {
                pc_order.resize(static_cast<std::size_t>(hand_size));
                for (int j = 0; j < hand_size; ++j) { pc_order[static_cast<std::size_t>(j)] = j; }
            }
            std::vector<char> pc_rolled(static_cast<std::size_t>(hand_size), 0);
            for (int jj = 0; jj < hand_size; ++jj)
            {
                const int j = pc_order[static_cast<std::size_t>(jj)];
                if (subset_table)
                {
                    // Legal-subset score: the best win over legal removal sets that contain the
                    // bottoms committed so far plus this candidate.
                    std::uint32_t bit = 0;
                    for (std::size_t idx = 0; idx < nums0.size(); ++idx)
                    {
                        if (nums0[idx] == ap.hand[j].m_number && !((done_mask >> idx) & 1u))
                        { bit = 1u << idx; break; }
                    }
                    int best = max_turns + 1;
                    const std::uint32_t need = done_mask | bit;
                    for (std::uint32_t m = 0; m < subset_win.size(); ++m)
                    {
                        if (subset_win[m] != 0 && (m & need) == need && subset_win[m] < best)
                        { best = subset_win[m]; }
                    }
                    win_turn[j] = best;
                }
                else if (s_blind_bottom)
                {
                    // Average the removal's value over K reshuffled unseen futures (non-clairvoyant).
                    long long acc = 0;
                    for (int k = 0; k < s_blind_k; ++k)
                    {
                        GameState trial = state;
                        Player& trial_ap = trial.ActivePlayer();
                        Card bottomed = trial_ap.hand[j];
                        trial_ap.hand.erase(trial_ap.hand.begin() + j);
                        const uint64_t rs = state.game_seed
                                          + 0x9E3779B97F4A7C15ULL * (static_cast<uint64_t>(k) + 1)
                                          + 1000003ULL * static_cast<uint64_t>(i)      // per bottom step
                                          + 7919ULL   * static_cast<uint64_t>(j)       // per candidate
                                          + s_blind_salt;                              // see above
                        trial_ap.library.Shuffle(rs);                   // unseen future draw order
                        trial_ap.library.push_back(std::move(bottomed)); // the removed card truly bottoms
                        trial.shuffle_salt_search = rs;   // rollout mid-game shuffles fold this too
                        acc += RolloutWinTurn(std::move(trial), max_turns);
                    }
                    win_turn[j] = static_cast<int>((acc + s_blind_k / 2) / s_blind_k);  // rounded mean
                }
                else
                {
                    // MTG_BOTTOM_NAME_DEDUPE: the trial is always the LOWEST-indexed copy of this
                    // name's (in index order it was rolled first; in preference order it may not be).
                    int twin = j;
                    if (s_name_dedupe)
                    {
                        for (int b = 0; b < j; ++b)
                        { if (ap.hand[b].m_name.str() == ap.hand[j].m_name.str()) { twin = b; break; } }
                    }
                    if (pc_rolled[static_cast<std::size_t>(twin)])   // twin == j: rolled early as another copy's twin
                    {
                        win_turn[j] = win_turn[twin];
                        if (BottomCostStatsOn()) { g_bottom_dedup.fetch_add(1, std::memory_order_relaxed); }
                    }
                    else
                    {
                        // Early stop at the best win so far (MTG_BOTTOM_TURN_CUT above), strict under
                        // the preference order (see pc_strict).
                        int stop = (turn_cut && best_win <= max_turns) ? best_win : 0;   // MTG_BOTTOM_TURN_CUT
                        int win  = 0;
                        if (pc_strict && stop > 0)
                        {
                            stop = best_win - 1;
                            if (stop < 1) { win = best_win + 1; }   // nothing wins before turn 1
                        }
                        if (win == 0)
                        {
                            GameState trial = state;
                            Player& trial_ap = trial.ActivePlayer();
                            trial_ap.library.push_back(trial_ap.hand[twin]);
                            trial_ap.hand.erase(trial_ap.hand.begin() + twin);
                            m_bottom_turn_cap = stop;
                            if (s_trial_trace) { t_bottom_trial_trace = (1LL << 24) | (i << 8) | twin; }
                            win = RolloutWinTurn(std::move(trial), max_turns);
                            m_bottom_turn_cap = 0;
                            // A capped trial reads max_turns + 1 (RolloutWinTurnFrom): worse than the best.
                            if (BottomCostStatsOn()) { g_bottom_rolls.fetch_add(1, std::memory_order_relaxed); }
                        }
                        win_turn[twin] = win;
                        win_turn[j]    = win;
                        pc_rolled[static_cast<std::size_t>(twin)] = 1;
                    }
                }
                if (win_turn[j] < best_win) { best_win = win_turn[j]; }
            }
            }   // closes _beval_pc -- the refine below runs at REAL play settings
            // TWO-STAGE REFINE, per-candidate twin of the subset-table refine above
            // (MTG_BOTTOM_EVAL_TOPK=K, default 0 = off; stage-1-cheap gate identical). The
            // subset-table path re-rolled its own entries, so this fires only when the table
            // is absent (count==1 / oversized hands) and the trials above were clairvoyant
            // singles, not blind-K averages (the blind path is its own policy; leave it whole).
            if (!subset_table && !s_blind_bottom && eff_beval_topk > 0
                && (eff_beval_depth >= 0 || eff_beval_budget >= 0))
            {
                std::vector<int> order(static_cast<std::size_t>(hand_size));
                for (int j = 0; j < hand_size; ++j) { order[static_cast<std::size_t>(j)] = j; }
                std::stable_sort(order.begin(), order.end(),
                                 [&](int x, int y) { return win_turn[x] < win_turn[y]; });
                if (static_cast<int>(order.size()) > eff_beval_topk)
                { order.resize(static_cast<std::size_t>(eff_beval_topk)); }
                for (int j : order)
                {
                    GameState trial = state;
                    Player& trial_ap = trial.ActivePlayer();
                    trial_ap.library.push_back(trial_ap.hand[j]);
                    trial_ap.hand.erase(trial_ap.hand.begin() + j);
                    if (s_trial_trace)
                    {
                        t_bottom_trial_trace = (2LL << 24) | (i << 8) | j;
                        std::fprintf(stderr, "[btrial-start] seed=%llu refine=%d card=%s rss_mb=%lld\n",
                                     static_cast<unsigned long long>(state.game_seed), j,
                                     ap.hand[j].m_name.c_str(), membudget::CurrentRssBytes() / (1024 * 1024));
                    }
                    win_turn[j] = RolloutWinTurn(std::move(trial), max_turns);
                    if (s_trial_trace)
                    {
                        std::fprintf(stderr, "[btrial-done] seed=%llu refine=%d win=%d rss_mb=%lld\n",
                                     static_cast<unsigned long long>(state.game_seed), j, win_turn[j],
                                     membudget::CurrentRssBytes() / (1024 * 1024));
                    }
                }
                best_win = std::numeric_limits<int>::max();
                for (int j = 0; j < hand_size; ++j)
                { if (win_turn[j] < best_win) { best_win = win_turn[j]; } }
            }
            for (int j = 0; j < hand_size; ++j)
            {
                allowed[j] = (win_turn[j] == best_win) ? 1 : 0;
            }
            if (TurnSolver::GetTraceSolve())
            {
                std::cerr << "[bottom_trace depth=" << m_lookahead_depth
                          << " bottom#" << (i + 1) << "]\n";
                for (int j = 0; j < hand_size; ++j)
                {
                    std::cerr << "  bottom " << ap.hand[j].m_name
                              << " -> win=" << win_turn[j]
                              << (allowed[j] ? " *" : "") << "\n";
                }
            }
        }

        int pick = HeuristicBottomPick(ap.hand, allowed);
        if (pick < 0) { pick = 0; }

        // External controller (claude-play / human-play) picks which card to bottom; it sees the
        // engine's pick as the AI hint and the win-optimal removal flags. Never during forced replay.
        // Inert (engine pick unchanged) when no chooser is set -> autonomous bottoming byte-identical.
        if (m_external_bottom_chooser && !m_forced_mull_active)
        {
            int human = m_external_bottom_chooser(ap.hand, pick, allowed, i, stop);
            if (human >= 0 && human < hand_size) { pick = human; }
        }

        // Forced-mulligan replay: bottom exactly the recorded card (by m_number) at this step,
        // overriding the heuristic pick, so the reconstructed hand matches regardless of how the
        // bottoming heuristic has since changed. Falls back to the heuristic pick if the recorded
        // number isn't present (shouldn't happen for a faithful reference).
        if (m_forced_mull_active && i < static_cast<int>(m_forced_bottom_numbers.size()))
        {
            for (int j = 0; j < hand_size; ++j)
            {
                if (ap.hand[j].m_number == m_forced_bottom_numbers[i]) { pick = j; break; }
            }
        }

        if (subset_table)
        {
            // Record the pick in initial-hand bits so later steps score only completions of it.
            for (std::size_t idx = 0; idx < nums0.size(); ++idx)
            {
                if (nums0[idx] == ap.hand[pick].m_number && !((done_mask >> idx) & 1u))
                { done_mask |= 1u << idx; break; }
            }
        }
        m_last_bottomed_numbers.push_back(ap.hand[pick].m_number);
        if (m_logger)
        {
            m_logger->LogBottomed(ap.hand[pick].m_number, ap.hand[pick].m_name);
        }
        ap.library.push_back(ap.hand[pick]);
        ap.library.NoteBottomed();
        ap.hand.erase(ap.hand.begin() + pick);
    }

    m_shared_tt = saved_tt;
}

// ============================================================
// TakeTurn
// ============================================================


bool AIEngine::DecideVialCharge(const GameState& state, const Permanent& vial)
{
    // Hand-aware charge policy (shared with the rollout): hold while a creature of the
    // current MV is in hand to deploy, otherwise climb toward a bigger creature in hand
    // (up to Haytham's MV 4), else pre-charge toward the deck's dominant MV. See
    // WantVialCharge. This is the DEFAULT, the FALLBACK and the TIE-BREAK of the searched pass below.
    bool heuristic = ResolveProvider(state).WantVialCharge(state, vial);
    // An external controller (claude-play / human-play) may decide differently -- but NOT inside the
    // engine's clairvoyant rollouts (bottoming / keep eval), which must play autonomously so the kept
    // hand reproduces the real search's game. Without the m_in_rollout guard the external chooser
    // would fire (exit 70 / consume a --choices token) from within a bottoming rollout for a Vial deck.
    if (m_external_vial_chooser && !m_in_rollout) { return m_external_vial_chooser(state, vial, heuristic); }

    // LOCKSTEP (MTG_VIAL_AXIS): the executing plan's searched charge (Plan::vial_charge_choice via
    // m_vial_choice_pin) decides the FIRST vial of this upkeep -- the search already chose between
    // hold and charge under the same assumptions the committed line encodes, so re-deciding here
    // (probe or heuristic) would deviate from the scored line. Consume-and-clear on first vial,
    // byte-for-byte the rollout's semantics (TurnSolver::SimulateBeginningPhase). Never inside a
    // rollout: a shared-engine playout saves/restores the pin and charges heuristically, as before.
    //
    // This RETIRES the probe on the searched path -- the axis is the decision, so the out-of-band
    // trial games below must not also run and override it (the probe is an oracle replacing search
    // judgment; see docs/design/searched-discard-as-search-node.md for the same ruling on the
    // cleanup discard). With MTG_VIAL_AXIS off, nothing writes the pin and the probe path is
    // reached exactly as before -> byte-identical.
    if (!m_in_rollout && m_vial_choice_pin >= 0)
    {
        const bool pinned = (m_vial_choice_pin != 0);
        m_vial_choice_pin = -1;
        return pinned;
    }
    // The out-of-band two-arm rollout probe (MTG_SEARCHED_VIAL, default off since 2026-08-30) is
    // DELETED (USER HARD RULE 2026-09-30): an oracle replacing search judgment. The decision is the
    // provider's WantVialCharge, or the searched axis when MTG_VIAL_AXIS opts in (pin above).
    return heuristic;
}

// M2 FIXPOINT re-entry predicate (declaration comment in AIEngine.h). Reads the counter the
// last TakeTurn call left: any executed breakpoint means cards may have entered hand mid-plan,
// and the lever wants a fresh second-main solve on the realized post-draw state. Never in
// rollouts (their scoring twin is ApplySecondMainInSearch) and never under human play (the
// human owns the rest of the phase).
// MTG_TRACE=cswapwin (measurement only): see the call site in the main-phase entry. One line per
// qualifying Wings: the host, its combat power, the team's, the opponent's life, and whether +20 on
// the host alone (`lethal_host`) or with every would-be attacker (`lethal_team`) is lethal.
static void TraceCombatSwapWindow(const GameState& state)
{
    const int me = state.active_player_index;
    for (const Permanent& w : state.battlefield)
    {
        if (w.controller_index != me || w.def_absent || w.aura_attached_to == 0) { continue; }
        const CardDefinition* wd = CardDatabase::Instance().LookupCached(w.card);
        if (wd == nullptr || !wd->params.aura_swap_cost.has_value()) { continue; }
        const Permanent* hp = nullptr;
        for (const Permanent& p : state.battlefield) { if (p.card.m_number == w.aura_attached_to) { hp = &p; break; } }
        if (hp == nullptr || hp->controller_index != me || hp->tapped || hp->etb_tap_pending
            || !CanAttackFull(*hp, state.battlefield, me)) { continue; }
        int bonus = 0;
        for (const Card& c : state.players[me].hand)
        {
            if (c.m_is_staged) { continue; }
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(c);
            if (cd && cd->params.is_aura && cd->params.aura_etb_tap_host && AuraCouldEnchant(state, cd->params, *hp))
            { bonus = std::max(bonus, cd->params.aura_power_bonus); }
        }
        if (bonus <= 0) { continue; }
        GameState cs = state;
        int team = 0;
        for (Permanent& cp : cs.battlefield)
        {
            if (cp.controller_index == me && !cp.tapped && cp.card.IsCreature()
                && CanAttackFull(cp, state.battlefield, me))
            { team += CombatPowerOf(cp, state); cp.tapped = true; }
        }
        bool payable = false, payable_host_only = false;
        {
            RevealLogPause quiet;
            payable = TapForCostDirect(cs, *wd->params.aura_swap_cost, /*for_creature=*/false);
            // Only the HOST attacks; every other creature may stay home and pay (a 0-power Birds).
            GameState hs = state;
            for (Permanent& hq : hs.battlefield) { if (hq.card.m_number == hp->card.m_number) { hq.tapped = true; } }
            payable_host_only = TapForCostDirect(hs, *wd->params.aura_swap_cost, /*for_creature=*/false);
        }
        const int opp  = state.players[1 - me].life;
        const int hpow = CombatPowerOf(*hp, state);
        TRACE("cswapwin", "seed=%llu T%d host=%s pow=%d team=%d opp=%d payable=%d payable_host_only=%d "
              "lethal_host=%d lethal_team=%d",
              static_cast<unsigned long long>(state.game_seed), state.turn_number,
              hp->card.m_name.str().c_str(), hpow, team, opp, payable ? 1 : 0, payable_host_only ? 1 : 0,
              (payable && hpow + bonus >= opp) ? 1 : 0, (payable && team + bonus >= opp) ? 1 : 0);
    }
}

bool AIEngine::WantsSecondMainReentry(const GameState& state) const
{
    return M2FixModeFor(state) != 0 && !m_in_rollout && !HumanPlayActive() && m_m2_exec_drew;
}

// ---- staged-card bookkeeping (CR 406 "you may play it until ..." exile, modelled as hand cards) ----
// The executor keeps an unplayed staged card OUT of hand between decision passes, in
// Player::staged_cards, and merges it back -- flagged m_is_staged, its expiry travelling on the card so
// the rollout can expire it -- at the head of every pass that may cast it. ONE implementation, shared
// by TakeTurn and the m2 stranded-kill scan below, so the two cannot drift (lockstep #11).
// Merge: unexpired staged cards are APPENDED (after every regular hand card -- the layout the rollout
// reproduces with MergeStagedToHandEnd, lockstep #5). Expired ones are dropped here (end-of-next-turn
// expiry). EnterHand(StagedMerge) is bookkeeping, not new material (HandEntry.h).
void MergeStagedIntoHand(GameState& state)
{
    Player& ap = state.ActivePlayer();
    std::vector<StagedCard> snap = ap.staged_cards;
    ap.staged_cards.clear();
    for (StagedCard& sc : snap)
    {
        if (sc.expiry_turn < state.TurnSeq()) { continue; }  // end-of-next-turn expiry (CR 406)
        sc.card.m_is_staged     = true;
        sc.card.m_staged_expiry = sc.expiry_turn;  // travels with the card so the rollout can expire it
        EnterHand(state, state.active_player_index, sc.card, HandEntryReason::StagedMerge);
    }
}

// Return: every card still flagged m_is_staged goes back to staged_cards and LEAVES the hand. Cards
// that were cast were already removed; expired ones were dropped at the merge. The card must be
// REMOVED from hand, not merely flag-cleared and kept -- doing the latter leaves a permanent
// (non-staged, never-expiring) hand duplicate of a card also pushed to staged_cards. That was latent
// until a staging spell (Light Up the Stage) got a second TakeTurn pass with its staged cards still
// unplayed, which ran this restore on a non-empty merge and duplicated them.
void ReturnStagedFromHand(GameState& state)
{
    Player& ap = state.ActivePlayer();
    std::vector<Card> regular_hand;
    for (Card& c : ap.hand)
    {
        if (c.m_is_staged)
        {
            c.m_is_staged = false;
            StagedCard sc;
            sc.card        = c;
            sc.expiry_turn = c.m_staged_expiry;
            ap.staged_cards.push_back(sc);
        }
        else
        {
            regular_hand.push_back(c);
        }
    }
    ap.hand = std::move(regular_hand);
}

static int UnexpiredStagedCount(const GameState& state)
{
    int n = 0;
    for (const StagedCard& sc : state.ActivePlayer().staged_cards)
    { if (sc.expiry_turn >= state.TurnSeq()) { ++n; } }
    return n;
}

// MTG_TRACE=m2staged -- lockstep #11's census (diagnostic only; nothing here touches the game). One
// line per executor stranded-kill scan: how many unexpired staged cards the executor holds OUT of hand
// at that moment, and -- only when it holds any -- whether the kill-scan finds an outright kill on the
// hand WITHOUT them (the pre-#11 executor) and WITH them merged (the rollout twins' view). A line with
// kill_unstaged=0 kill_merged=1 is a kill the search could find and the old executor could not.
static void M2StagedKillAudit(const GameState& state, int held)
{
    static const bool s_on = ::trace::StreamEnabled("m2staged");
    if (!s_on) { return; }
    int ku = -1, km = -1;
    if (held > 0)
    {
        auto finds_kill = [](const GameState& s) -> int
        {
            for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/false))
            {
                if (p.actions.empty()) { continue; }
                RevealLogPause _rlp;
                GameState probe = s;
                try { TurnSolver::ApplyPlan(probe, p, /*is_pre_combat=*/false); }
                catch (const HumanMainPriorityBoundary&) { continue; }
                if (probe.ActivePlayer().life > 0 && OpponentHasLost(probe)) { return 1; }
            }
            return 0;
        };
        GameState unmerged = state;
        ReturnStagedFromHand(unmerged);          // idempotent if the caller has not merged
        GameState merged = unmerged;
        MergeStagedIntoHand(merged);
        ku = finds_kill(unmerged);
        km = finds_kill(merged);
    }
    ::trace::Emit("m2staged", "seed=%llu T%d held=%d kill_unstaged=%d kill_merged=%d",
                  static_cast<unsigned long long>(state.game_seed), state.turn_number, held, ku, km);
}

// M2 FIXPOINT executor half, KILL-ONLY (see EngineFlags.h M2FixpointEnabled and the
// GameEngine::MainPhase loop). Enumerate the realized post-draw m2 plan set, probe each on a
// copy, and execute ONLY a plan that wins outright. No solve, no depth dependence (d0 and d5
// behave identically), no flag threading through TakeTurn -- two earlier forms failed exactly
// there: an unconditional re-entry TakeTurn played non-lethal extra casts the scored line never
// priced (net-red on the per-game battery, and 8->loss on d0 where the lethal gate's branch was
// never reached). Probes run under RevealLogPause so no reveal/draw events leak into the game
// log; the real apply logs normally.
bool AIEngine::TrySecondMainStrandedKill(GameState& state)
{
    // LOCKSTEP #11. GameEngine::MainPhase calls this AFTER TakeTurn returned, i.e. after its tail moved
    // every unplayed staged card (a Soulfire / Expressive Iteration / Light Up the Stage exile) back out
    // to Player::staged_cards. Its rollout twins -- ApplySecondMainInSearch's kill-scan and FSLineTail's
    // fixpoint kill-scan -- run with those cards still in hand (re-laid to the end), so a stranded kill
    // that needs a staged burn spell was found by the search and not by the executor. The scan is a
    // fresh executor decision pass, so it merges exactly as TakeTurn's head does and returns the
    // unplayed ones on every exit path (including the mode-2 re-solve below, which sees them too, as
    // its rollout twin does). MTG_LEGACY_M2_KILL_UNSTAGED=1 restores the pre-fix scan (attribution
    // only: it re-opens the lockstep hole).
    static const bool s_legacy_unstaged = EnvOn("MTG_LEGACY_M2_KILL_UNSTAGED");
    const int held = UnexpiredStagedCount(state);
    M2StagedKillAudit(state, held);
    struct StagedScanScope
    {
        GameState& s; const bool on;
        StagedScanScope(GameState& s_, bool on_) : s(s_), on(on_) { if (on) { MergeStagedIntoHand(s); } }
        ~StagedScanScope() { if (on) { ReturnStagedFromHand(s); } }
    } _staged(state, held > 0 && !s_legacy_unstaged);
    std::vector<TurnSolver::Plan> cands =
        TurnSolver::EnumerateMainPlans(state, /*is_pre_combat=*/false);
    for (const TurnSolver::Plan& p : cands)
    {
        if (p.actions.empty()) { continue; }
        bool lethal = false;
        {
            RevealLogPause _rlp;
            GameState probe = state;
            bool complete = true;
            try { TurnSolver::ApplyPlan(probe, p, /*is_pre_combat=*/false); }
            catch (const HumanMainPriorityBoundary&) { complete = false; }
            lethal = complete && probe.ActivePlayer().life > 0 && OpponentHasLost(probe);
        }
        if (lethal)
        {
            TurnSolver::ApplyPlan(state, p, /*is_pre_combat=*/false);
            return true;
        }
    }
    // ---- MODE 2 (M2FixpointMode >= 2): gated full RE-SOLVE at deck settings. -----------------
    // No stranded kill; if a card DRAWN by the last execution (m_m2_drawn, the exit stamp's
    // multiset delta) is actionable -- appears in some enumerated post-draw plan -- run the
    // same searched re-solve the committed-fallback precedent uses (SolveWithLookahead at deck
    // depth/budget, shared TT) and play its line. NON-COMMITTED play ONLY: a live committed
    // line was scored WITH the search's mode-2 recursion, so its post-draw continuations are
    // already IN the line the executor replays -- a re-solve here is redundant and, worse,
    // deviates from the line without invalidating it (cards the line allocated to future turns
    // get cast now; the stale line then replays into nothing -- hinata g14 went 7->9 exactly
    // this way, bare attacks from T6 on). The kill-scan above stays unconditional: a verified
    // kill is sound off-line too. Re-stamps the draw signal across its own apply so the
    // MainPhase loop can iterate a chain (capped there).
    if (M2FixModeFor(state) >= 2 && !m_m2_drawn.empty() && m_committed_line.empty())
    {
        bool actionable = false;
        for (const TurnSolver::Plan& p : cands)
        {
            for (const InternedName& d : m_m2_drawn)
            {
                if (!p.land_to_play.empty() && d == p.land_to_play) { actionable = true; break; }
                for (const Action& a : p.actions)
                { if (a.card_name == d) { actionable = true; break; } }
                if (actionable) { break; }
            }
            if (actionable) { break; }
        }
        if (actionable)
        {
            SearchBudget resolve_budget = DecisionBudget();
            turncensus::SiteTag _tcs(turncensus::kSiteM2);   // census: mode-2 post-draw re-solve
            std::optional<GameState> _bsv;   // the blind search's view (blindsearch; off => `state`)
            TurnSolver::Plan p2 = onecensus::Timed([&] { return TurnSolver::SolveWithLookahead(
                blindsearch::View(state, _bsv, 0x4D32ull), /*is_pre_combat=*/false, m_lookahead_depth, m_max_turns,
                &resolve_budget, true, m_search_post_combat, m_shared_tt); });
            if (!p2.actions.empty() || !p2.land_to_play.empty())
            {
                const int drawn0 = state.ActivePlayer().cards_drawn_this_turn;
                std::vector<InternedName> hand0;
                hand0.reserve(state.ActivePlayer().hand.size());
                for (const Card& c : state.ActivePlayer().hand) { hand0.push_back(c.m_name); }
                TurnSolver::ApplyPlan(state, p2, /*is_pre_combat=*/false);
                m_m2_exec_drew = state.ActivePlayer().cards_drawn_this_turn > drawn0;
                m_m2_drawn.clear();
                if (m_m2_exec_drew)
                {
                    for (const Card& c : state.ActivePlayer().hand)
                    {
                        auto it = std::find(hand0.begin(), hand0.end(), c.m_name);
                        if (it != hand0.end()) { *it = hand0.back(); hand0.pop_back(); }
                        else                   { m_m2_drawn.push_back(c.m_name); }
                    }
                }
                return true;
            }
        }
        m_m2_exec_drew = false;   // nothing actionable (or the solve passed): end the chain
    }
    return false;
}

// BREAKPOINT CLASSIFICATION NAME of a cast action: the card whose RESOLUTION decides which draw /
// acquisition breakpoint class the cast opens -- every per-cast classifier below (is_draw_engine,
// put_in_hand_armed, acq_deferred, stage_draw_break, equip_bp_truncates, note_draw_engine, the
// breakpoint site) reads it. For a REMANDED cast (Action::remand_by) that card is the REMAND, not X:
// X never resolves, and the Remand's resolution is a plain cantrip draw -- exactly what the rollout's
// apply_one arms for it (its CANTRIP breakpoint, site def = the Remand). Classifying by X instead would
// open X's class in this world only (an Expressive Iteration's inline replay, a tutor's deferred
// acquisition) and shift every later breakpoint ordinal. card_name for every other action.
// REMAND-ON-REMAND (Action::remand_chain_by): X RESOLVES after the Remand's draw. When X is itself a plain
// cantrip (IsPlainCantripDef) its own resolution opens the cantrip breakpoint -- after both draws -- and the
// rollout opens no second one for the Remand, so the class / site is X's; otherwise the Remand's (the
// can't-be-countered shape). The post-pass admits no other draw class as a chain target.
static const std::string& BpNameOf(const Action& a)
{
    if (!a.remand_chain_by.empty())
    {
        const CardDefinition* d = a.def ? a.def : CardDatabase::Instance().LookupInterned(a.card_name);
        if (d != nullptr && TurnSolver::IsPlainCantripDef(*d)) { return a.card_name.str(); }
    }
    return a.remand_by.empty() ? a.card_name.str() : a.remand_by.str();
}

// Per-deck search shape (sidecar value_play.ladder / .leaf, see ValuePlay), scoped to ONE decision so a pooled
// batch's next deck on this thread starts clean. Used by TakeTurn's full-depth solve and by the executor's
// crossing node (AIEngine::DecideCrossingFetch), so both search under the same deck shape.
namespace {
struct DeckShapeScope
{
    int prev_l, prev_w, prev_c, prev_s, prev_a, prev_lr; double prev_x, prev_fa; int prev_fg; int prev_rf; int prev_sg; bool prev_sparse_asp; const std::vector<double>* prev_sr; const std::vector<double>* prev_er; std::string prev_k; bool prev_suppressed;
    DeckShapeScope(const MulliganProfile& p)
        : prev_l(valuearm::t_deck_ladder), prev_w(valuearm::t_deck_warm_none), prev_c(valuearm::t_deck_commit_model),
          prev_s(valuearm::t_deck_single), prev_a(valuearm::t_deck_alpha_relaxed), prev_lr(valuearm::t_deck_fit_lazy_r),
          prev_x(valuearm::t_deck_exhaust_mult), prev_fa(valuearm::t_deck_fit_alpha), prev_fg(valuearm::t_deck_fit_gate_ladder), prev_rf(valuearm::t_deck_rollout_from), prev_sg(valuearm::t_deck_sampled_gate), prev_sparse_asp(valuearm::t_deck_sparse_aspiration), prev_sr(valuearm::t_deck_esc_skip_r), prev_er(valuearm::t_deck_emul_r),
          prev_k(valuearm::t_deck_key), prev_suppressed(valuearm::t_deck_value_suppressed)
    {
        valuearm::t_deck_ladder    = (p.value_play.ladder != "emulated") ? 0
                                   : (p.value_play.commit == "model") ? 2 : 1;
        valuearm::t_deck_warm_none = (p.value_play.leaf == "none") ? 1 : 0;
        valuearm::t_deck_commit_model = (p.value_play.commit == "model") ? 1 : 0;
        // "single" = the FIT single pass (2); any other ladder leaves it unset (-1 => env default).
        valuearm::t_deck_single    = (p.value_play.ladder == "single") ? 2 : -1;
        valuearm::t_deck_alpha_relaxed = (p.value_play.alpha == "relaxed") ? 1
                                       : (p.value_play.alpha == "strict") ? 0 : -1;
        valuearm::t_deck_exhaust_mult = p.value_play.exhaust_mult;
        // FIT's affordability gate multiplier and R-calibration timing. Tier 1 (they act
        // wherever FIT acts), so they ride the shape scope rather than the vp_here params.
        valuearm::t_deck_fit_alpha  = p.value_play.fit_alpha;
        valuearm::t_deck_fit_lazy_r = p.value_play.fit_lazy_r;
        valuearm::t_deck_fit_gate_ladder = valuearm::FitGateCode(p.value_play.fit_gate);
        valuearm::t_deck_rollout_from = p.value_play.rollout_from;
        // value_play.ladder "sparse" = the SPARSE HEURISTIC LADDER (sampled gate 4, docs/design/sparse-heuristic-ladder.md);
        // an explicit sampled_gate (the P18 research modes 1-3, and mode 3 shipped on Boars / Morph / Spirits) still wins.
        valuearm::t_deck_sampled_gate = (p.value_play.sampled_gate == 0 && p.value_play.ladder == "sparse") ? 4
                                      : p.value_play.sampled_gate;
        valuearm::t_deck_sparse_aspiration = p.value_play.sparse_aspiration;
        valuearm::t_deck_key       = p.value_source;
        valuearm::t_deck_esc_skip_r = &p.escalation_skip_r;
        valuearm::t_deck_emul_r     = &p.value_play.emul_r;
        // A value leaf fitted to one-head play may lose both speed and quality in 2HG.
        // Keep the whole baseline shape, not just its final leaf, for that format.
        valuearm::t_deck_value_suppressed = p.value_play.one_head_only && gamesetup::OpponentHeads() > 1;
        if (valuearm::t_deck_value_suppressed)
        {
            valuearm::t_deck_ladder = 0;
            valuearm::t_deck_warm_none = 0;
            valuearm::t_deck_commit_model = 0;
            valuearm::t_deck_single = -1;
            valuearm::t_deck_alpha_relaxed = -1;
            valuearm::t_deck_exhaust_mult = 0.0;
            valuearm::t_deck_fit_alpha = 0.0;
            valuearm::t_deck_fit_lazy_r = -1;
            valuearm::t_deck_fit_gate_ladder = -1;
            valuearm::t_deck_rollout_from = 0;
            valuearm::t_deck_sampled_gate = 0;
            valuearm::t_deck_sparse_aspiration = true;
        }
    }
    ~DeckShapeScope() { valuearm::t_deck_ladder = prev_l; valuearm::t_deck_warm_none = prev_w; valuearm::t_deck_commit_model = prev_c;
                        valuearm::t_deck_single = prev_s; valuearm::t_deck_alpha_relaxed = prev_a; valuearm::t_deck_fit_lazy_r = prev_lr;
                        valuearm::t_deck_exhaust_mult = prev_x; valuearm::t_deck_fit_alpha = prev_fa; valuearm::t_deck_fit_gate_ladder = prev_fg; valuearm::t_deck_rollout_from = prev_rf; valuearm::t_deck_sampled_gate = prev_sg; valuearm::t_deck_sparse_aspiration = prev_sparse_asp; valuearm::t_deck_key = prev_k;
                        valuearm::t_deck_esc_skip_r = prev_sr; valuearm::t_deck_emul_r = prev_er; valuearm::t_deck_value_suppressed = prev_suppressed; }
};
}   // namespace

// THE EXECUTOR'S CROSSING NODE (TurnSolver::ChooseRealCrossingFetch has the full why). Called
// by GameEngine at the end of the real turn, after the second main and before the end step: a Profane Tutor fetch
// due at the next upkeep that the committed line left unpinned is SEARCHED here, at this engine's depth and per-
// decision budget and under the deck's search shape, instead of resolving the provider's front at the upkeep.
// Never in a rollout (beyond the horizon the front is the permitted playout), the d0 runner, or human / claude
// play (the person picks at the `tutor` prompt). A pick other than the front deviates from what the line that is
// still queued assumed, so it clears that line (RolloutWinTurnFrom's second rule).
void AIEngine::DecideCrossingFetch(GameState& state)
{
    if (m_in_rollout || m_lookahead_depth <= 0 || HumanPlayActive() || m_external_chooser) { return; }
    UnbudgetedPlayScope _unbudgeted_play(m_budget_ms <= 0);
    TurnSolver::SearchLeafDepthScope _sld(m_profile.search_leaf_depth, m_profile.search_leaf_first_turn_depth);
    DeckShapeScope _shape(m_profile);
    SearchBudget budget = DecisionBudget();
    std::optional<GameState> _bsv;
    GameState view = blindsearch::View(state, _bsv, 0x5354524Eull);
    const int pin = TurnSolver::ChooseRealCrossingFetch(view, m_lookahead_depth, m_max_turns, &budget,
                                                        m_search_post_combat);
    if (pin != -2)
    {
        state.scripted_suspend_tutor = static_cast<std::int16_t>(pin);
        if (!SuspendTutorPinIsFront(pin)) { ClearCommittedContinuation(); }
    }
    const auto reanim = TurnSolver::ChooseRealCrossingReanimate(view, m_lookahead_depth, m_max_turns, &budget,
                                                                m_search_post_combat);
    if (reanim.first != -2)
    {
        state.scripted_grace_choice = static_cast<std::int16_t>(reanim.first);
        if (reanim.first != 0) { ClearCommittedContinuation(); }
    }
    if (reanim.second != -2)
    {
        state.scripted_upkeep_gy_reanimate = static_cast<std::int16_t>(reanim.second);
        if (reanim.second != 0) { ClearCommittedContinuation(); }
    }
    const int land_pin = TurnSolver::ChooseRealCrossingLand(view, m_lookahead_depth, m_max_turns, &budget,
                                                            m_search_post_combat);
    if (land_pin != -2)
    {
        state.scripted_upkeep_land_search = land_pin;
        if (land_pin != 0) { ClearCommittedContinuation(); }
    }
    // Herald's Horn's residual take/leave (Boars I1), when the committed line's crossing recorded none. A leave
    // deviates from what the queued line assumed (its playout took), so it clears that line.
    const std::int64_t horn_pin = TurnSolver::ChooseRealCrossingHorn(view, m_lookahead_depth, m_max_turns, &budget,
                                                            m_search_post_combat);
    if (horn_pin != -2)
    {
        state.scripted_upkeep_horn = horn_pin;
        if (horn_pin != 0) { ClearCommittedContinuation(); }
    }
    // The NEXT upkeep's legend-rule keep (Boars LK3), when the committed line's crossing recorded none (no-op without
    // an upkeep entry route beside a legend of ours). A pick other than the provider's deviates from the queued line.
    const int ulk_pin = TurnSolver::ChooseRealCrossingUpkeepLegend(view, m_lookahead_depth, m_max_turns, &budget,
                                                                   m_search_post_combat);
    if (ulk_pin != -2)
    {
        SetLegendKeepUpkeepPin(state, ulk_pin);
        if (ulk_pin != kLegendKeepUpkeepFollow) { ClearCommittedContinuation(); }
    }
    // Morph's opponent-end-step flip, when the committed line's crossing recorded none (no-op without a face-down
    // permanent). A pick other than the front deviates from what the queued line assumed, so it clears that line.
    const int fu_pin = TurnSolver::ChooseRealCrossingFaceUp(view, m_lookahead_depth, m_max_turns, &budget,
                                                            m_search_post_combat);
    if (fu_pin != -2)
    {
        state.scripted_eot_face_up = static_cast<std::int16_t>(fu_pin);
        if (fu_pin != 0) { ClearCommittedContinuation(); }
    }
    // Manabond / Burgeoning (Maze's End I3), when the committed line's crossing recorded none (no-op without either).
    // A pick other than all-front deviates from what the queued line assumed, so it clears that line.
    const std::int64_t cl_pin = TurnSolver::ChooseRealCrossingLands(view, m_lookahead_depth, m_max_turns, &budget,
                                                                    m_search_post_combat);
    if (cl_pin != -2)
    {
        state.scripted_crossing_lands = cl_pin;
        if (cl_pin != 0) { ClearCommittedContinuation(); }
    }
}
// ...and its RESOLUTION node (TurnSolver::ChooseRealResolutionFetch has the why): an uncovered suspended-tutor search
// met by the REAL upkeep is searched there, from the search's view of the real state, under the same scopes and
// per-decision budget. Installed by GameEngine::UpkeepStep for the real state only (SpellEffects.h,
// t_real_stut_node); never in a rollout, the d0 runner, or human / claude play. Returns the rank (-1 = the front).
bool AIEngine::DecideUpkeepResponses(GameState& state)
{
    // Native whole-game trials retain their configured search window.
    if ((m_in_rollout && !state.triad_rules_observable) || m_lookahead_depth <= 0
        || HumanPlayActive() || m_external_chooser) { return false; }
    UnbudgetedPlayScope unbudgeted(m_budget_ms <= 0);
    TurnSolver::SearchLeafDepthScope leaf(m_profile.search_leaf_depth, m_profile.search_leaf_first_turn_depth);
    DeckShapeScope shape(m_profile);
    SearchBudget budget = DecisionBudget();
    std::optional<GameState> blind;
    const GameState& view = blindsearch::View(state, blind, 0x55504B5052494Full);
    const auto selected = TurnSolver::ChooseRealUpkeepResponses(view, m_lookahead_depth, m_max_turns,
                                                               &budget, m_search_post_combat);
    if (!selected) { return false; }
    if (selected->choices.empty()) { return false; }
    // A real node commits only its CURRENT choice. A reveal may expose a
    // different future from the blind forecast; the next uncovered node then
    // searches that actual state rather than executing a forecast-only action.
    const auto menu = CollectUpkeepResponses(state, selected->control);
    const auto found = std::find_if(menu.begin(), menu.end(), [&](const auto& candidate)
    {
        auto comparable = selected->choices.front(); comparable.menu_rank = candidate.menu_rank;
        return comparable == candidate;
    });
    if (found == menu.end()) { return false; }
    UpkeepResponseScript current{{*found}};
    current.control = selected->control;
    current.root_h1 = selected->root_h1; current.root_h2 = selected->root_h2;
    state.scripted_upkeep_responses = std::make_shared<const UpkeepResponseScript>(std::move(current));
    state.upkeep_response_cursor = 0;
    m_committed_line.clear();
    return true;
}
bool AIEngine::DecideCleanupResponses(GameState& state)
{
    if (m_lookahead_depth <= 0 || HumanPlayActive() || m_external_chooser) { return false; }
    UnbudgetedPlayScope unbudgeted(m_budget_ms <= 0);
    TurnSolver::SearchLeafDepthScope leaf(m_profile.search_leaf_depth, m_profile.search_leaf_first_turn_depth);
    DeckShapeScope shape(m_profile);
    SearchBudget budget = DecisionBudget();
    std::optional<GameState> blind;
    const GameState& view = blindsearch::View(state, blind, 0x434C45414E555050ull);
    const auto selected = TurnSolver::ChooseRealCleanupResponses(view, m_lookahead_depth, m_max_turns,
                                                                &budget, m_search_post_combat);
    if (!selected || selected->choices.empty()) { return false; }
    const auto menu = CollectUpkeepResponses(state, selected->control);
    const auto found = std::find_if(menu.begin(), menu.end(), [&](const auto& candidate)
    {
        auto comparable = selected->choices.front(); comparable.menu_rank = candidate.menu_rank;
        return comparable == candidate;
    });
    if (found == menu.end()) { return false; }
    // Replace the whole forecast crossing after a fresh actual choice. Keeping
    // an old cursor/suffix here would replay cleanup choices at the next upkeep.
    UpkeepResponseScript current{{*found}};
    current.control = selected->control;
    current.root_h1 = selected->root_h1; current.root_h2 = selected->root_h2;
    state.scripted_upkeep_responses = std::make_shared<const UpkeepResponseScript>(std::move(current));
    state.upkeep_response_cursor = 0;
    m_committed_line.clear();
    return true;
}
bool AIEngine::DecideDeclaredAttackResponse(GameState& state, CombatContinuationPosition position,
                                           UpkeepResponseChoice& choice)
{
    if (m_lookahead_depth <= 0 || HumanPlayActive() || m_external_chooser) { return false; }
    UnbudgetedPlayScope unbudgeted(m_budget_ms <= 0);
    TurnSolver::SearchLeafDepthScope leaf(m_profile.search_leaf_depth, m_profile.search_leaf_first_turn_depth);
    DeckShapeScope shape(m_profile);
    SearchBudget budget = DecisionBudget();
    std::optional<GameState> blind;
    const GameState& view = blindsearch::View(state, blind, 0x41545441434B5052ull);
    const auto selected = TurnSolver::ChooseDeclaredAttackResponses(view,position,{},m_lookahead_depth,
        m_max_turns,&budget,m_search_post_combat);
    if (!selected || selected->choices.empty()) { return false; }
    const auto menu = CollectUpkeepResponses(state, selected->control);
    const auto found = std::find_if(menu.begin(),menu.end(),[&](const auto& candidate)
    {
        auto comparable = selected->choices.front(); comparable.menu_rank = candidate.menu_rank;
        return comparable == candidate;
    });
    if (found == menu.end()) { return false; }
    choice = *found;
    m_committed_line.clear();
    // Combat owns a local prefix; future crossing/upkeep scripts are not consumed here.
    return true;
}

int AIEngine::DecideResolutionFetch(GameState& state, int controller, const CardParams& pp, const Card& card,
                                    const SuspendArrivalCtx& ctx)
{
    if (m_in_rollout || m_lookahead_depth <= 0 || HumanPlayActive() || m_external_chooser) { return -1; }
    UnbudgetedPlayScope _unbudgeted_play(m_budget_ms <= 0);
    TurnSolver::SearchLeafDepthScope _sld(m_profile.search_leaf_depth, m_profile.search_leaf_first_turn_depth);
    DeckShapeScope _shape(m_profile);
    SearchBudget budget = DecisionBudget();
    std::optional<GameState> _bsv;
    const GameState& view = blindsearch::View(state, _bsv, 0x5354524Full);
    const int rank = TurnSolver::ChooseRealResolutionFetch(view, controller, pp, card, ctx, m_lookahead_depth,
                                                           m_max_turns, &budget, m_search_post_combat);
    if (rank > 0) { ClearCommittedContinuation(); }
    return rank;
}
int AIEngine::RealStutNodeThunk(void* owner, GameState& state, int controller, const CardParams& pp, const Card& card,
                                const SuspendArrivalCtx& ctx)
{
    return static_cast<AIEngine*>(owner)->DecideResolutionFetch(state, controller, pp, card, ctx);
}
int AIEngine::DecideResolutionLand(GameState& state, int controller, const CardParams& pp, const Card& card,
                                   const SuspendArrivalCtx& ctx)
{
    if (m_in_rollout || m_lookahead_depth <= 0 || HumanPlayActive() || m_external_chooser) { return -1; }
    UnbudgetedPlayScope _unbudgeted_play(m_budget_ms <= 0);
    TurnSolver::SearchLeafDepthScope _sld(m_profile.search_leaf_depth, m_profile.search_leaf_first_turn_depth);
    DeckShapeScope _shape(m_profile);
    SearchBudget budget = DecisionBudget();
    std::optional<GameState> _bsv;
    const GameState& view = blindsearch::View(state, _bsv, 0x534C414Eull);
    const int rank = TurnSolver::ChooseRealResolutionLand(view, controller, pp, card, ctx, m_lookahead_depth,
                                                          m_max_turns, &budget, m_search_post_combat);
    if (rank > 0) { ClearCommittedContinuation(); }
    return rank;
}
int AIEngine::RealLandNodeThunk(void* owner, GameState& state, int controller, const CardParams& pp,
                                const Card& card, const SuspendArrivalCtx& ctx)
{
    return static_cast<AIEngine*>(owner)->DecideResolutionLand(state, controller, pp, card, ctx);
}

AttackDefenderDeclarations AIEngine::DecideAttackDefenders(GameState& state,
    const std::vector<int>& attackers, CombatContinuationPosition position)
{
    const auto fallback = DefaultAttackDefenderDeclaration(state,state.active_player_index,attackers);
    if (!fallback) { throw std::logic_error("invalid physical attacker declaration"); }
    if (!opponentdeck::HasSecondHead(state) || attackers.empty()) { return *fallback; }
    // No forecast declaration receipt rides the committed line: every actual
    // multi-choice declaration rebind invalidates that line, including head-1 fallback.
    m_committed_line.clear();
    if (g_play_attack_defender_chooser)
    {
        auto chosen = *fallback;
        const std::vector<int> heads{1,2};
        for (auto& declaration : chosen)
        {
            const int selected = (*g_play_attack_defender_chooser)(state,declaration.attacker_number,heads);
            if (selected < 0 || static_cast<std::size_t>(selected) >= heads.size())
            { throw std::runtime_error("invalid defending-head choice"); }
            declaration.defender_head = heads[static_cast<std::size_t>(selected)];
        }
        if (!AttackDefenderDeclarationsLegal(state,state.active_player_index,attackers,-1,chosen))
        { throw std::logic_error("physical attack declaration changed during choice"); }
        return chosen;
    }
    if (HumanPlayActive() || m_external_chooser)
    { throw std::logic_error("uncovered human defending-head declaration"); }
    // A keep/bottom trial marks the whole GameEngine playout as a rollout;
    // its ordinary searched turns still have the same positive decision depth.
    if (m_lookahead_depth <= 0) { return *fallback; }
    UnbudgetedPlayScope unbudgeted(m_budget_ms <= 0);
    TurnSolver::SearchLeafDepthScope leaf(m_profile.search_leaf_depth,m_profile.search_leaf_first_turn_depth);
    DeckShapeScope shape(m_profile);
    SearchBudget budget = DecisionBudget();
    std::optional<GameState> blind;
    const GameState& view = blindsearch::View(state,blind,0x44454648454144ull);
    auto chosen = TurnSolver::ChooseAttackDefenders(view,attackers,position,{},m_lookahead_depth,
        m_max_turns,&budget,m_search_post_combat);
    if (!AttackDefenderDeclarationsLegal(state,state.active_player_index,attackers,-1,chosen))
    { throw std::logic_error("searched combat declaration became stale"); }
    return chosen;
}

void AIEngine::DecideAttackLand(GameState& state, const std::vector<int>& attackers, bool additional,
    std::optional<CombatContinuationPosition> position, const DeclaredAttackTriggers* captured)
{
    if (m_in_rollout || m_lookahead_depth <= 0 || HumanPlayActive() || m_external_chooser
        || !state.deck_has_land_search) { return; }
    UnbudgetedPlayScope _unbudgeted_play(m_budget_ms <= 0);
    TurnSolver::SearchLeafDepthScope _sld(m_profile.search_leaf_depth, m_profile.search_leaf_first_turn_depth);
    DeckShapeScope _shape(m_profile);
    SearchBudget budget = DecisionBudget();
    std::optional<GameState> _bsv;
    const GameState& view = blindsearch::View(state, _bsv, 0x41544B4Cull);
    const int pin = TurnSolver::ChooseRealAttackLand(view, attackers, additional, m_lookahead_depth,
                                                     m_max_turns, &budget, m_search_post_combat,position,captured);
    if (pin < 0) { return; }
    if (pin != state.scripted_attack_land_search) { ClearCommittedContinuation(); }
    state.scripted_attack_land_search = pin;
}


// ---- MTG_LINE_PAY_AUDIT (Morph INT-14; measurement only, see GameLogger.h) --------------------------------
// The plan's WHOLE bill priced jointly on the plan-start board: every hand cast's stamped cost plus every
// activation's, the activations' {T} sources set aside first, paid as ONE cost by the shipped payer for a
// non-creature spell. CONSERVATIVE in the direction that matters: mana the line makes mid-line (a dork or rock
// cast, a ritual, a land played or fetched, an untapper, a Lotus) is NOT counted as supply and creature-only
// mana is refused, so a YES is a joint payment that really exists; a "no" may still be payable. -1 = a cost the
// sum cannot carry (X, twobrid, convoke, more than six hybrid pips).
// Maze's End F5: `set_aside` = permanents the line itself taps NOT for mana (Guild Summit's ETB count --
// LinePayAuditFrame::nonmana_tap_nums), set aside like a {T} source; and an activation whose cost also taps
// ANOTHER permanent (Heap Gate's "tap an untapped Gate", ActivationOtherTapSubtype) sets aside one eligible
// permanent too -- every choice tried, so a YES still names a joint payment that exists.
static int LineJointPayOracle(const GameState& s0, const std::vector<Action>& acts, int* steps_out,
                              bool price_repeats = true, const std::vector<int>* set_aside = nullptr)
{
    int steps = 0;
    if (steps_out) { *steps_out = 0; }
    ManaCost bill{};
    std::vector<int> tap_src;
    std::vector<std::pair<int, const std::string*>> other_tap;   // (source number, subtype) per activation
    auto add = [&](const ManaCost& c) -> bool
    {
        if (c.has_x || c.x_pips != 0 || c.twobrid_count != 0 || c.phyrexian_count != 0) { return false; }
        if (bill.hybrid_count + c.hybrid_count > 6) { return false; }
        for (int i = 0; i < c.hybrid_count; ++i) { bill.hybrid_pair[bill.hybrid_count++] = c.hybrid_pair[i]; }
        bill.generic += c.generic; bill.white += c.white; bill.blue += c.blue; bill.black += c.black;
        bill.red += c.red; bill.green += c.green; bill.colorless += c.colorless;
        bill.snow_pips = static_cast<std::uint8_t>(bill.snow_pips + c.snow_pips);
        return true;
    };
    for (const Action& a : acts)
    {
        switch (a.kind)
        {
            case Action::Kind::CastFromHand:
            {
                if (a.sacrifice_land) { break; }
                if (a.convoke_green > 0 || a.convoke_other > 0) { return -1; }
                ++steps;
                if (a.alt_cost || a.free_cast) { break; }
                if (!add(a.cost)) { return -1; }
                break;
            }
            case Action::Kind::ActivatePermAbility:
            case Action::Kind::UntapCreature:
            {
                if (a.kind == Action::Kind::UntapCreature || PermAbilityTaps(a.ability_mode))
                { tap_src.push_back(a.sac_source_id); }
                if (a.kind == Action::Kind::ActivatePermAbility && a.def != nullptr)
                {
                    const std::string& sub = ActivationOtherTapSubtype(*a.def, a.ability_mode);
                    if (!sub.empty()) { other_tap.emplace_back(a.sac_source_id, &sub); }
                }
                ++steps;
                if (!add(a.cost)) { return -1; }
                // price_repeats (default): a {T}-less sink asked for K activations (chosen_x) is paid K times at
                // apply (SpendRepeatActivations), so the line's bill carries all K. =false prices it once (the
                // pre-2026-11-13 oracle; printed as joint1= for comparison).
                if (price_repeats && a.kind == Action::Kind::ActivatePermAbility && !PermAbilityTaps(a.ability_mode))
                { for (int r = 1; r < a.chosen_x; ++r) { if (!add(a.cost)) { return -1; } } }
                break;
            }
            case Action::Kind::SacForMana: case Action::Kind::Suspend:
                break;
            default:
                if (a.cost.ManaValue() > 0) { ++steps; if (!add(a.cost)) { return -1; } }
                break;
        }
    }
    if (steps_out) { *steps_out = steps; }
    GameState c = s0;
    RevealLogPause quiet;
    for (const int id : tap_src)
    {
        for (Permanent& p : c.battlefield)
        { if (p.card.m_number == id && p.controller_index == c.active_player_index) { if (p.tapped) { return 0; } p.tapped = true; } }
    }
    if (set_aside != nullptr)
    {
        for (const int id : *set_aside)
        { for (Permanent& p : c.battlefield) { if (p.card.m_number == id && p.controller_index == c.active_player_index) { p.tapped = true; } } }
    }
    // Each activation's other-permanent tap: every eligible choice (a handful of Gates), depth-first.
    std::function<bool(const GameState&, std::size_t)> pays = [&](const GameState& b, std::size_t k) -> bool
    {
        if (k == other_tap.size())
        {
            if (bill.ManaValue() == 0) { return true; }
            GameState t = b;
            return TapForCostDirect(t, bill, /*for_creature=*/false);
        }
        const std::vector<int> elig = ActivationOtherTapEligible(b, b.active_player_index, *other_tap[k].second,
                                                                 other_tap[k].first);
        for (const int i : elig)
        {
            GameState t = b;
            t.battlefield[static_cast<std::size_t>(i)].tapped = true;
            if (pays(t, k + 1)) { return true; }
        }
        return false;
    };
    return pays(c, 0) ? 1 : 0;
}
int LineJointPayOracleForTest(const GameState& s0, const std::vector<Action>& acts, const std::vector<int>* set_aside)
{
    return LineJointPayOracle(s0, acts, nullptr, true, set_aside);
}
thread_local const std::vector<Action>* t_lpa_acts = nullptr;   // the audited plan (cast-drop classification)
// The board at the audited plan's FIRST recorded-continuation replay (replay_recorded's entry), for pricing the
// recorded steps jointly (LPA_REC vs LPA_REC_NO; Maze's End F5). Set only while a REAL audited frame is armed.
thread_local std::optional<GameState> t_lpa_rec_s0;
struct LinePayAuditGuard
{
    bool armed = false;
    LinePayAuditFrame frame;
    LinePayAuditFrame* prev = nullptr;
    const std::vector<Action>* prev_acts = nullptr;
    std::optional<GameState> prev_rec_s0;
    GameState s0;
    const std::vector<Action>* acts = nullptr;
    // The plan's RECORDED breakpoint continuation (Plan::breakpoint_actions), or null. See LPA_REC.
    const std::vector<Action>* recs = nullptr;
    int turn = 0;
    LinePayAuditGuard(const GameState& state, const std::vector<Action>& a, bool in_rollout,
                      const std::vector<Action>* recorded = nullptr)
    {
        if (!LinePayAuditOn() || (a.empty() && (recorded == nullptr || recorded->empty()))) { return; }
        if (in_rollout ? !LinePayAuditRolloutOn() : !g_real_resolution) { return; }
        armed = true; s0 = state; acts = &a; turn = state.turn_number; frame.rollout = in_rollout;
        recs = (recorded != nullptr && !recorded->empty()) ? recorded : nullptr;
        prev = g_line_pay_frame; g_line_pay_frame = &frame;
        prev_acts = t_lpa_acts; t_lpa_acts = &a;
        prev_rec_s0 = std::move(t_lpa_rec_s0); t_lpa_rec_s0.reset();
    }
    ~LinePayAuditGuard() noexcept(false)
    {
        if (!armed) { return; }
        g_line_pay_frame = prev; t_lpa_acts = prev_acts;
        std::optional<GameState> rec_s0 = std::move(t_lpa_rec_s0);
        t_lpa_rec_s0 = std::move(prev_rec_s0);
        // The diagnostic below replays payment/engine callbacks on its own copy.
        // Restore the outer audit context even when abandoning an interrupted apply.
        if (!ResolutionExitMayDrain()) { return; }
        const int w = frame.rollout ? 1 : 0;
        g_lpa[w][LPA_PLANS].fetch_add(1, std::memory_order_relaxed);
        // Only steps the TOP-LEVEL plan names (a breakpoint continuation's own drops are its own plan's).
        std::vector<std::string> mine;
        for (const std::string& st : frame.short_steps)
        {
            const std::size_t sp = st.find(' ');
            const std::string card = sp == std::string::npos ? st : st.substr(sp + 1);
            for (const Action& x : *acts) { if (x.card_name.str() == card) { mine.push_back(st); break; } }
        }
        int steps = 0;
        for (const Action& x : *acts)
        {
            if (x.kind == Action::Kind::CastFromHand ? !x.sacrifice_land : x.cost.ManaValue() > 0) { ++steps; }
        }
        if (steps >= 2) { g_lpa[w][LPA_PAYING].fetch_add(1, std::memory_order_relaxed); }
        // LPA_REC: short steps that belong to the RECORDED continuation and not to the top-level plan. The rollout
        // paid every one of them when it scored the line, so a shortfall here is a lockstep divergence by
        // construction; counted (and printed at level 2) before the top-level classification below.
        if (recs != nullptr)
        {
            std::vector<std::string> rec_short;
            for (const std::string& st : frame.short_steps)
            {
                const std::size_t sp = st.find(' ');
                const std::string card = sp == std::string::npos ? st : st.substr(sp + 1);
                bool top = false, rec = false;
                for (const Action& x : *acts) { if (x.card_name.str() == card) { top = true; break; } }
                for (const Action& x : *recs) { if (x.card_name.str() == card) { rec = true; break; } }
                if (rec && !top) { rec_short.push_back(st); }
            }
            if (!rec_short.empty())
            {
                // Maze's End F5: a recorded step the rollout ALSO could not pay is recorded all the same (the record
                // is the continuation's planned list, not its paid steps), so "the rollout paid it" is not true by
                // construction. Price the recorded list jointly on the board at its replay's entry: YES = a payment
                // existed (LPA_REC, the DEFECT), no = rules-correct (LPA_REC_NO). Same conservative oracle as the
                // top-level classes (mana the continuation makes mid-line is not supply).
                const int vr = rec_s0.has_value()
                    ? LineJointPayOracle(*rec_s0, *recs, nullptr, true, &frame.nonmana_tap_nums) : 1;
                g_lpa[w][vr == 0 ? LPA_REC_NO : LPA_REC].fetch_add(1, std::memory_order_relaxed);
                if (LinePayAuditLevel() >= 2)
                {
                    std::string line, rl;
                    for (const std::string& st : rec_short) { line += (line.empty() ? "" : "; ") + st; }
                    for (const Action& x : *recs) { rl += (rl.empty() ? "" : ", ") + x.card_name.str(); }
                    std::fprintf(stderr, "LINE_PAY_REC_SHORT %s job=%s gi=%d t%d joint=%s short=[%s] recorded=[%s]\n",
                                 frame.rollout ? "rollout" : "real", escstats::t_job ? escstats::t_job : "-",
                                 escstats::t_gi, turn, vr > 0 ? "YES" : vr == 0 ? "no" : "?", line.c_str(), rl.c_str());
                }
            }
        }
        if (LinePayAuditLevel() >= 3 && !frame.rollout)
        {
            std::fprintf(stderr, "LINE_PAY_PLAN job=%s gi=%d t%d steps=%d short=%zu\n",
                         escstats::t_job ? escstats::t_job : "-", escstats::t_gi, turn, steps, mine.size());
        }
        if (mine.empty()) { return; }
        const int v = LineJointPayOracle(s0, *acts, nullptr, true, &frame.nonmana_tap_nums);
        // SELFTAP: every short step is an activation whose source the line itself tapped other than for mana.
        bool selftap = true;
        for (const std::string& st : mine)
        {
            const std::size_t sp = st.find(' ');
            const std::string kind = sp == std::string::npos ? st : st.substr(0, sp);
            const std::string card = sp == std::string::npos ? st : st.substr(sp + 1);
            if (kind != "act-tapped"
                || std::find(frame.nonmana_tap_names.begin(), frame.nonmana_tap_names.end(), card)
                   == frame.nonmana_tap_names.end()) { selftap = false; break; }
        }
        g_lpa[w][LPA_SHORT_PLANS].fetch_add(1, std::memory_order_relaxed);
        g_lpa[w][LPA_SHORT_STEPS].fetch_add(static_cast<long>(mine.size()), std::memory_order_relaxed);
        // A continuation that applied anything changed the line mid-apply: its spend is a re-plan the oracle
        // (which prices the top-level plan) cannot judge, so the plan is classified CONT, not YES/NO.
        const int cls = frame.cont_spent ? LPA_CONT : selftap ? LPA_SELFTAP
                      : v > 0 ? LPA_YES : v == 0 ? LPA_NO : LPA_UNKNOWN;
        g_lpa[w][cls].fetch_add(1, std::memory_order_relaxed);
        if (LinePayAuditLevel() >= 2 && (!frame.rollout || v > 0))
        {
            std::string line, plan, cont;
            for (const std::string& st : mine) { line += (line.empty() ? "" : "; ") + st; }
            for (const Action& x : *acts)
            {
                plan += (plan.empty() ? "" : ", ") + x.card_name.str();
                if (x.kind != Action::Kind::CastFromHand) { plan += "(act)"; }
                if (x.chosen_x > 1) { plan += "x" + std::to_string(x.chosen_x); }
            }
            for (const std::string& c : frame.cont_acts) { cont += (cont.empty() ? "" : " | ") + c; }
            // joint1: the same oracle billing a K-repeat sink ONCE (the pre-2026-11-13 verdict; classification only).
            const int v1 = LineJointPayOracle(s0, *acts, nullptr, /*price_repeats=*/false, &frame.nonmana_tap_nums);
            std::fprintf(stderr, "LINE_PAY_SHORT %s job=%s gi=%d t%d class=%s joint=%s joint1=%s short=[%s] plan=[%s] cont=[%s]\n",
                         frame.rollout ? "rollout" : "real", escstats::t_job ? escstats::t_job : "-",
                         escstats::t_gi, turn,
                         cls == LPA_CONT ? "CONT" : cls == LPA_SELFTAP ? "SELFTAP" : cls == LPA_YES ? "DEFECT"
                         : cls == LPA_NO ? "unpayable" : "unknown",
                         v > 0 ? "YES" : v == 0 ? "no" : "?",
                         v1 > 0 ? "YES" : v1 == 0 ? "no" : "?", line.c_str(), plan.c_str(), cont.c_str());
        }
    }
};

namespace
{
struct MainPreparationRestart
{
    UpkeepResponseScriptRef script;
    bool menu_changed = false;
};
}
bool AIEngine::TakeTurn(GameState& state, bool is_pre_combat_main,
                        const std::function<void(GameState&)>& resolve_stack)
try
{
    auto observed_native = std::move(m_observed_native_phase);
    m_observed_native_phase.reset();
    bool observed_node_consumed = false;
    auto observed_native_owner = m_pending_observed.terminal;
    auto reject_observed_native = [&]()
    {
        ++m_observed_native_rejections;
        if (observed_native && NonconvTraceSeedMatches(state.game_seed))
        { std::fprintf(stderr, "[observed-native] abandon index=%zu consumed=%d owner=%d next=%zu\n",
            observed_native->index, observed_node_consumed ? 1 : 0,
            observed_native_owner == m_pending_observed.terminal ? 1 : 0, m_pending_observed_next); }
        observed_native.reset();
        ClearCommittedContinuation();
    };
    struct ObservedNativeExit
    {
        std::function<void()> complete;
        ~ObservedNativeExit() { complete(); }
    } observed_native_exit{[&]()
    {
        if (!observed_native) { return; }
        if (std::uncaught_exceptions() != 0
            || (!observed_native->breakpoint_events.empty() && !observed_node_consumed))
        { reject_observed_native(); return; }
        if (observed_native_owner && (observed_native_owner != m_pending_observed.terminal
            || observed_native->index != m_pending_observed_next))
        { reject_observed_native(); return; }
        m_observed_awaiting_completion = *observed_native;
        m_observed_completion_owner = observed_native_owner;
    }};
    // MANA COMPLETENESS ORACLE (MTG_MANA_ORACLE, default OFF; ManaOracle.h): audit this REAL decision
    // before anything moves -- on copies, under a RevealLogPause, so play itself is untouched.
    if (manaoracle::On() && g_real_resolution && !m_in_rollout && !HumanPlayActive())
    { manaoracle::AuditDecision(state, is_pre_combat_main); }
    // MTG_POST_APPLY_ORACLE (PostApplyOracle.h, diagnostic, default off): record every outermost payment this TakeTurn
    // makes on the REAL board, and audit them with the mana oracle's own tables when it returns -- AFTER the apply,
    // whichever applier made it (the executor below, or TurnSolver::ApplyPlan under MTG_ONE_APPLIER).
    // MTG_POST_APPLY_ORACLE_ROLLOUT (report 8): also a TRIAL game's phase (the one-applier moved trial games onto the
    // applier), tagged "rollout".
    const bool pa_trial = m_in_rollout || !g_real_resolution || m_shared_tt != nullptr;
    postapply::AuditScope _post_apply_audit(state, is_pre_combat_main,
                                            postapply::On() && !HumanPlayActive()
                                            && ((g_real_resolution && !m_in_rollout && m_shared_tt == nullptr
                                                 && !m_external_chooser)
                                                || (pa_trial && postapply::RolloutOn())),
                                            pa_trial);
    // Which main this pass plays (m_exec_post_combat; the main-2 stager stamp reads it). Scoped, so a
    // nested TakeTurn (a rollout's own executor) cannot leave the outer pass reading its phase.
    struct ExecPhaseScope
    {
        bool& f; const bool saved;
        ExecPhaseScope(bool& f_, bool v) : f(f_), saved(f_) { f = v; }
        ~ExecPhaseScope() { f = saved; }
    } _exec_phase(m_exec_post_combat, !is_pre_combat_main);
    // The Niv draw/damage loop: whatever this pass drew outside a flushed resolution (a land's ETB
    // draw) pings before the pass hands the state back. Rollout twin: ApplyPlanDirect's scope.
    DrawTriggerFlushScope _dtf_pass(state);
    auto restart_main_preparation = [&](const TurnSolver::Plan& selected)
    {
        if (!selected.main_preparation) { return; }
        const auto before = TurnSolver::MainPreparationStateKey(state, is_pre_combat_main);
        // These are the effectful phase-exit scopes of this function. Drain at
        // their normal boundary before a control transfer; the transported next
        // choice is committed only AFTER all old plan pins and holds unwind.
        if (state.deck_has_draw_ping) { ResolveDrawTriggers(state); }
        if (state.deck_has_turn_gods) { FlushKeranosTriggers(state); }
        const bool changed = before != TurnSolver::MainPreparationStateKey(state, is_pre_combat_main);
        throw MainPreparationRestart{selected.main_preparation, changed};
    };
    m_le_fire_pin = -1;   // a phase whose plan pins nothing fires the provider's count
    // A pre-combat pass re-decides the board combat will see: a scored-combat pin from an earlier pass is stale.
    if (is_pre_combat_main && !m_in_rollout) { m_script_atk_pin.clear(); }
    // UNBUDGETED-PLAY LATCH (EngineFlags.h). THE one frame that holds the real play budget, so it
    // is the only honest place to decide "is this decision unbudgeted". Everything the latch arms
    // (today: the leaf table's no-win half) is dead code whenever m_budget_ms > 0, which is what
    // makes budgeted play structurally -- not merely measurably -- untouched. Scoped, because
    // BottomEvalScope re-enters with a different budget.
    UnbudgetedPlayScope _unbudgeted_play(m_budget_ms <= 0);
    // MTG_FD_TRACE: how many times the executor ENTERS a decision for ONE phase. GameEngine's
    // MainPhase calls this at most twice per phase (the `may_draw_spells` second opportunity), so a
    // count above two names a re-entry source -- and every entry is handed its OWN
    // DecisionBudget(), which is why a turn's total can run 100x a "per-decision" budget while no
    // single root looks more than 25x over. The per-decision census carries the same fact as its
    // `site` column (TurnCensus.h); this print is the executor-side half, for naming the caller.
    if (s_fd_trace)
    {
        static thread_local int s_last_turn = -1, s_last_pre = -1, s_entry = 0;
        const int pre_i = is_pre_combat_main ? 1 : 0;
        if (state.turn_number != s_last_turn || pre_i != s_last_pre)
        { s_last_turn = state.turn_number; s_last_pre = pre_i; s_entry = 0; }
        std::fprintf(stderr, "[fd] T%d pre=%d ENTER #%d cast=%d hand=%d committed=%d\n",
                     state.turn_number, pre_i, s_entry++, state.spells_cast_this_turn,
                     static_cast<int>(state.ActivePlayer().hand.size()),
                     static_cast<int>(m_committed_line.size()));
    }
    {   // MTG_EXEC_TAP_TRACE: the REAL state at TakeTurn entry (diagnosis only, default off)
        static const bool s_tr = EnvOn("MTG_EXEC_TAP_TRACE");
        if (s_tr)
        {
            const ManaPool& f = state.floating_mana;
            std::string own;
            for (const Permanent& p : state.battlefield)
            { if (p.controller_index == state.active_player_index) { own += " " + p.card.m_name.str() + (p.tapped ? "(T)" : ""); } }
            std::fprintf(stderr, "[exec-tap] T%d entry pre=%d float{w%d u%d b%d r%d g%d c%d *%d} own:%s\n",
                         state.turn_number, is_pre_combat_main ? 1 : 0, f.white, f.blue, f.black,
                         f.red, f.green, f.colorless, f.wild, own.c_str());
        }
    }
    // NO GENERIC MANA IN A HUMAN-PLAY POOL, committed at the DECISION BOUNDARY (see
    // ConcreteDeferScope). One TakeTurn = "emit a decision, apply the plan the human picked", so
    // its exit is exactly the moment the pool becomes something a human looks at again. Holding
    // the commitment here is what stops it from pre-empting a later cast of the same line.
    // Inert outside human play (ConcretiseHumanFloat's own gate) and for a wild-free pool.
    ConcreteDeferScope _concrete_defer(state, state.active_player_index);
    // MTG_EDF_TURN_TRACE (diagnostic, no-op unless set): dump the blink loop as it stands on the
    // REAL board, before the search is entered. Taken here rather than inside the recognizer because
    // every call site it has is already under a RevealLogPause -- see EdfTurnTrace.
    if (is_pre_combat_main) { EdfTurnTrace(state, state.active_player_index); }
    // Resolve the stack after a cast when a resolver was supplied (real game path);
    // a no-op when batched (no resolver) or when the stack is empty (e.g. Vial).
    auto resolve_now = [&]()
    {
        const auto priority_boundary = [&]()
        {
            if (!NativeGraveyardPriorityPending(state) || SelfHasLost(state) || OpponentHasLost(state)) { return; }
            // Costs may already have queued the shuffle below other cast/death
            // triggers. Give priority before resolving even those upper objects.
            if (state.deck_has_draw_ping) { ResolveDrawTriggers(state); }
            if (state.deck_has_turn_gods) { FlushKeranosTriggers(state); }
            throw MainPreparationRestart{{},true};
        };
        if (state.triad_rules_observable)
        {
            GameEngine checkpoint(*this); checkpoint.SetLogger(m_logger);
            checkpoint.CheckPriorityStateBasedActions(state);
        }
        priority_boundary();
        if (resolve_stack && !state.stack.empty()) { resolve_stack(state); }
        priority_boundary();
    };
    bool cast_draw_engine = false;
    // SECTION WINDOW for the rest of the general rule (MTG_BP_HAND_ENTRY, default OFF -- see
    // BpHandEntryEnabled in EngineFlags.h). The EXECUTOR twin of ApplyPlanDirect's `hand_at_section`,
    // captured at the same point (before any of this pass's actions) and read at the same point
    // (after the trailing activations and the site-9 twin, before the Karoo play), so the two worlds
    // observe the same thing in the same order. At DEPTH 0 this is the only route -- there is no
    // committed continuation to replay -- and its effect is the second pass, exactly as
    // note_draw_engine's is. At full depth the rollout's arming is recorded into
    // plan.breakpoint_actions and replayed by the site-agnostic post-loop catch-all below, so no
    // bp index is consumed here and no numbering moves.
    // Both halves RESET at every breakpoint decision point (replay_recorded / resolve_draw_
    // breakpoint), the twin of bp_searched_plan's reset -- see hand_at_section in ApplyPlanDirect
    // for why "no class accounted for it" has to mean "since the last decision point".
    std::vector<int> exec_hand_at_section;
    uint32_t         exec_seq_at_section = g_hand_entry_seq;
    if (BpHandEntryEnabled()) { exec_hand_at_section = TurnSolver::HandCardNumbers(state); }
    // ...and the LIBRARY-TOP half (Courser of Kruphix) -- lockstep twin of ApplyPlanDirect's
    // top_at_section: the playable top as the pass opens, reset with the hand half.
    int exec_top_at_section = PlayableTopLandNumber(state);
    int exec_spell_top_at_section = PlayableTopSpellNumber(state);
    // ...and the EXTRA-DROP half (Exploration) -- twin of ApplyPlanDirect's drops_at_section.
    int exec_drops_at_section = TurnSolver::LandDropSnapshot(state);
    // ...and the GRAVEYARD-EQUIPMENT half (Forge Anew) -- twin of ApplyPlanDirect's gyeq_at_section.
    std::vector<int> exec_gyeq_at_section = TurnSolver::GraveyardEquipmentNumbers(state);
    auto exec_section_reset = [&]()
    {
        // A breakpoint is a decision point on the hand AS IT STANDS, so the Niv loop's pending draw
        // triggers resolve first -- the re-solve must see the cards the pings drew (twin of
        // bp_searched_plan's flush). No-op without the loop.
        if (state.deck_has_draw_ping) { ResolveDrawTriggers(state); }
        exec_top_at_section = PlayableTopLandNumber(state);
        exec_spell_top_at_section = PlayableTopSpellNumber(state);
        exec_drops_at_section = TurnSolver::LandDropSnapshot(state);
        exec_gyeq_at_section = TurnSolver::GraveyardEquipmentNumbers(state);
        if (!BpHandEntryEnabled()) { return; }
        exec_hand_at_section = TurnSolver::HandCardNumbers(state);
        exec_seq_at_section  = g_hand_entry_seq;
    };
    // MTG_EXEC_DROP_REPLAN (LEVER, default OFF, 2026-09-17): a REAL-play cast of this pass was
    // dropped as unpayable, so the rest of the committed line was priced on a board that did not
    // happen (hinata s1001 gi392 d5 T5: Crackle with Power declared at X=4 for 12 mana with 11
    // tappable -- dropped whole, where X=2 was lethal; the turn ended with seven red floating).
    // Discard the stale line and take the caller's ONE extra pass (GameEngine calls TakeTurn a
    // second time on `true`): a fresh full-depth solve on the realised board, which can cast the
    // same card at a payable X or hold it. Search only (depth > 0, not a rollout, no external
    // chooser). Same reline shape as MTG_DISCARD_RELINE (and the deleted MTG_LE_RELINE: Land's Edge is now a plan axis).
    static const bool s_drop_replan = EnvOn("MTG_EXEC_DROP_REPLAN");
    m_real_drop_this_pass = false;
    auto replan_after_drop = [&]() -> bool
    {
        if (!s_drop_replan || !m_real_drop_this_pass || m_in_rollout
            || m_lookahead_depth <= 0 || m_external_chooser) { return false; }
        m_real_drop_this_pass = false;
        ClearCommittedContinuation();
        return true;
    };
    // BREAKPOINT SITE 9 input (lockstep twin of ApplyPlanDirect's capture): the permanents this
    // phase's plan starts from. Empty when the class is off.
    const std::vector<uint64_t> pre_plan_keys = TurnSolver::SnapshotActivatableAbilities(state);
    // MTG_BP_NEW_ONLY input (lockstep twin of ApplyPlanDirect's pre_plan_acts): the activations the
    // phase's plan could have carried, captured at the same entry point. Empty when the lever is off.
    const std::vector<std::uint64_t> pre_plan_acts = TurnSolver::PrePlanAvailabilityKeys(state);
    // M2 FIXPOINT exit stamp (see WantsSecondMainReentry): did THIS call's execution DRAW cards?
    // The executor's plain-cantrip/EI draws resolve inline (no breakpoint-machinery hook fires
    // for a non-committed plan), so the honest signal is the per-turn draw counter the engine
    // already keeps for Fists-of-Flame -- delta over this call, stamped on every exit path.
    struct M2FixExitStamp
    {
        AIEngine&  eng; const GameState& st; int drawn0; bool pre;
        // Mode 2 (M2FixpointMode >= 2) additionally records WHICH names were drawn (hand
        // multiset delta), for the executor re-solve's new-information condemnation gate.
        std::vector<InternedName> hand0;
        ~M2FixExitStamp()
        {
            eng.m_m2_exec_drew = !pre && st.ActivePlayer().cards_drawn_this_turn > drawn0;
            if (!hand0.empty() || (eng.m_m2_exec_drew && M2FixModeFor(st) >= 2))
            {
                eng.m_m2_drawn.clear();
                if (eng.m_m2_exec_drew)
                {
                    for (const Card& c : st.ActivePlayer().hand)
                    {
                        auto it = std::find(hand0.begin(), hand0.end(), c.m_name);
                        if (it != hand0.end()) { *it = hand0.back(); hand0.pop_back(); }
                        else                   { eng.m_m2_drawn.push_back(c.m_name); }
                    }
                }
            }
        }
    } _m2fx{ *this, state, state.ActivePlayer().cards_drawn_this_turn, is_pre_combat_main };
    if (!is_pre_combat_main && !m_in_rollout && M2FixModeFor(state) >= 2)
    {
        _m2fx.hand0.reserve(state.ActivePlayer().hand.size());
        for (const Card& c : state.ActivePlayer().hand) { _m2fx.hand0.push_back(c.m_name); }
    }
    // Merge any unexpired staged cards into hand so the solver and casting logic
    // can treat them as playable (MergeStagedIntoHand; restored at the tail by ReturnStagedFromHand).
    MergeStagedIntoHand(state);
    Player& ap_ref = state.ActivePlayer();

    // Echo upkeep resolution -- IDEMPOTENT BACKSTOP. The real resolution now runs at true upkeep
    // timing (GameEngine::UpkeepTail -> ResolveEchoUpkeep, BEFORE the draw step): resolving it here
    // at the top of the pre-combat main -- AFTER the draw -- de-synced the executor from the rollout
    // (which resolves echo pre-draw in SimulateEndAndStartNextTurn) whenever a lapse's death trigger
    // consumes library cards. Goblins gi=149 (seed 3152, 2026-08-15): Mogg's declined echo dies into
    // a live Rundvelt Hordemaster, whose impulse exile eats the library top -- pre-draw it ate the
    // Warchief and the draw was a Mountain (the committed win-3 line's 3rd land + staged Muxus);
    // post-draw the Warchief was drawn and the Mountain exiled, leaving Muxus one mana short. This
    // call remains for resume paths that skip the upkeep (echo_resolved makes it a no-op after the
    // upkeep-timed pass ran).
    if (is_pre_combat_main)
    {
        ResolveEchoUpkeep(state);
        // The ORDER-CONDEMNATION stamp used to sit here (pre-solve); it moved to after the
        // plan is chosen -- pre-land, pre-cast -- because the split-turn affordability test
        // needs the chosen plan's cast costs. See the stamp call below fold_land's block and
        // TurnSolver::StampM1Hand.
    }

    // An unfinished prior application cannot be reused by an unexpected direct reentry.
    if (m_observed_awaiting_completion) { ClearCommittedContinuation(); }
    const bool observed_route = !m_in_rollout && m_shared_tt == nullptr && !m_external_chooser
        && m_lookahead_depth > 0 && !HumanPlayActive() && !blindsearch::On()
        && !NcSearchOn() && !g_honest_teacher && ResolveProvider(state).CoinRouteEnabled();
    if (!observed_native && m_pending_observed.Complete()
        && m_pending_observed_next < m_pending_observed.phases.size())
    {
        const bool supported = observed_route && m_committed_line.empty()
            && std::all_of(m_pending_observed.phases.begin(), m_pending_observed.phases.end(),
                [](const auto& phase)
                {
                    if (!phase.exit || !TurnSolver::ObservedCoinNativePhaseSupported(phase)) { return false; }
                    for (const GameState* boundary : {phase.entry.get(), phase.exit.get()})
                    {
                        for (const Player& player : boundary->players)
                        {
                            if (!player.staged_cards.empty()) { return false; }
                            for (const Card& card : player.hand) { if (card.m_is_staged) { return false; } }
                        }
                        for (const Permanent& permanent : boundary->battlefield)
                        {
                            if (permanent.card.m_name == "Land's Edge") { return false; }
                            for (const Counter& counter : permanent.counters)
                            { if (counter.type == Counter::Type::Depletion) { return false; } }
                        }
                    }
                    return true;
                })
            // This adapter owns main-phase applications only. A terminal after
            // combat needs a separate exact combat checkpoint before admission.
            && boardid::BoardsEqual(*m_pending_observed.terminal,
                                    *m_pending_observed.phases.back().exit);
        if (!supported) { ClearObservedContinuation(); }
        else
        {
            const auto& next = m_pending_observed.phases[m_pending_observed_next];
            const auto expected = std::pair{next.entry->TurnSeq(), next.phase.is_pre_combat ? 0 : 1};
            const auto actual = std::pair{state.TurnSeq(), is_pre_combat_main ? 0 : 1};
            if (actual > expected) { ClearObservedContinuation(); }
            else if (actual == expected)
            {
                if (TurnSolver::ObservedPhaseMatches(next, state, is_pre_combat_main, m_pending_observed_next))
                { observed_native = next; }
                else { reject_observed_native(); }
            }
        }
    }

    if (observed_native && (m_in_rollout || m_shared_tt != nullptr || m_external_chooser
        || HumanPlayActive() || blindsearch::On() || NcSearchOn() || g_honest_teacher
        || !TurnSolver::ObservedCoinNativePhaseSupported(*observed_native)
        || !TurnSolver::ObservedPhaseMatches(*observed_native, state, is_pre_combat_main,
                                             observed_native->index)))
    { reject_observed_native(); }

    // Seed-selected diagnostics retain the full exact entry comparison.
    if (!m_in_rollout && NonconvTraceSeedMatches(state.game_seed) && m_pending_observed.Complete())
    {
        for (const auto& phase : m_pending_observed.phases)
        {
            if (phase.entry->TurnSeq() != state.TurnSeq() || phase.phase.is_pre_combat != is_pre_combat_main)
            { continue; }
            const GameState& expected = *phase.entry;
            std::fprintf(stderr, "[observed-suffix] shadow index=%zu round=%d seq=%d pre=%d exact=%d "
                                 "players=%d battlefield=%d phased=%d phase=%d step=%d flips=%d\n",
                         phase.index, state.turn_number, state.TurnSeq(), is_pre_combat_main ? 1 : 0,
                         TurnSolver::ObservedPhaseMatches(phase, state, is_pre_combat_main, phase.index) ? 1 : 0,
                         expected.players == state.players, expected.battlefield == state.battlefield,
                         expected.phased_out_permanents == state.phased_out_permanents,
                         expected.phase == state.phase, expected.step == state.step,
                         expected.coin_flip_events_by_card == state.coin_flip_events_by_card);
            std::fprintf(stderr, "[observed-suffix] mismatch:%s\n",
                         TurnSolver::DescribeObservedPhaseMismatch(phase, state).c_str());
        }
    }

    // Enumerate-all-earliest-wins dump (offline rule-miner; inert unless MTG_DUMP_EWINS).
    // Emitted here -- after the staged merge, before any play -- so the candidate set matches
    // what the search sees. One compact JSON line per real pre-combat decision (or only the
    // MTG_DUMP_EWINS_TURN turn). See scripts/analyze_earliest_wins.py.
    if (s_dump_ewins && !m_in_rollout && is_pre_combat_main
        && (s_dump_ewins_turn <= 0 || state.turn_number == s_dump_ewins_turn))
    {
        TurnSolver::EarliestWinReport rep =
            TurnSolver::EnumerateEarliestWins(state, m_max_turns, m_search_post_combat);
        auto esc = [](const std::string& s) { return s; };   // names are already JSON-safe
        std::ostringstream js;
        js << "{\"ewins\":{\"seed\":" << state.game_seed
           << ",\"turn\":" << rep.turn << ",\"earliest\":" << rep.earliest
           << ",\"candidates\":[";
        for (size_t i = 0; i < rep.candidates.size(); ++i)
        {
            const TurnSolver::EarliestWinCandidate& c = rep.candidates[i];
            if (i) { js << ","; }
            js << "{\"win\":" << c.win_turn
               << ",\"land\":\"" << esc(c.land) << "\""
               << ",\"fetch\":\"" << esc(c.fetch) << "\""
               << ",\"searched\":" << (c.searched_order ? "true" : "false")
               << ",\"casts\":[";
            for (size_t k = 0; k < c.cast_order.size(); ++k)
            { js << (k ? "," : "") << "\"" << esc(c.cast_order[k]) << "\""; }
            js << "],\"sac\":[";
            for (size_t k = 0; k < c.sac_casts.size(); ++k)
            { js << (k ? "," : "") << "\"" << esc(c.sac_casts[k]) << "\""; }
            js << "]}";
        }
        js << "]}}\n";
        static std::mutex s_ewins_mtx;   // one whole line at a time (workers share cerr)
        std::lock_guard<std::mutex> lk(s_ewins_mtx);
        std::cerr << js.str();
    }

    // Learned-eval / leaf-value label generation (inert unless MTG_DUMP_EVAL_ROWS or MTG_DUMP_VALUE_ROWS
    // set): emit de-clairvoyed per-candidate (eval) and/or per-position (value) rows at this REAL decision.
    if ((s_eval_rows_path || s_value_rows_path) && !m_in_rollout && is_pre_combat_main)
    {
        // The label search runs OUTSIDE the play scope opened around FullSearchLineHybrid below,
        // so without this it labels under the ENGINE-DEFAULT leaf even when the deck's profile
        // pins `search_leaf_depth`. Melira 2026-09-08: the profile ships 0 (greedy leaf, ~12x on
        // play) and phase A of the value leaf did not speed up at ALL (25-game probe: 1128 s vs
        // 1127 s) until the label search took the same leaf -- then 490 s (2.3x, worst game
        // 284 s -> 127 s) with all 120 rows byte-identical (features, labels, the one dropped
        // position). The label is the ladder's earliest win, so the leaf only changes what a
        // shallow pass can already prove, not the label; -1 (every other deck) is a no-op scope.
        TurnSolver::SearchLeafDepthScope _sld_rows(m_profile.search_leaf_depth,
                                                   m_profile.search_leaf_first_turn_depth);
        // MTG_DECISION_PROGRESS: the LABEL half, reported separately from the PLAY half below.
        // Phase A runs both at every real pre-combat main, and they are charged to completely
        // different regimes -- play is budgeted (d5/b20 for Snow), the K=3 labels are an
        // UNBOUNDED search. Lumping them into one per-turn number cannot say which one owns a
        // 44-hour game, which is the first question to answer about one.
        const std::chrono::steady_clock::time_point lp_t0 =
            s_decision_progress ? std::chrono::steady_clock::now()
                                : std::chrono::steady_clock::time_point{};
        const long long lp_work0 = s_decision_progress ? gamework::t_used : 0;
        EmitEvalRows(state, m_max_turns, m_search_post_combat);
        if (s_decision_progress)
        {
            std::fprintf(stderr, "[dprog] t%d LABEL ms=%.0f work=%lld game_work=%lld %s\n",
                         state.turn_number,
                         std::chrono::duration<double, std::milli>(
                             std::chrono::steady_clock::now() - lp_t0).count(),
                         gamework::t_used - lp_work0, gamework::t_used, AlchemistComboRouteStatsBrief().c_str());
            std::fflush(stderr);
        }
    }

    // The post-combat (second) main phase does NOTHING unless post-combat search
    // is explicitly enabled (see SetSearchPostCombat). In a clairvoyant goldfish
    // combat creates no new resources, so everything castable was already cast in
    // the first main (casting is timing-neutral there) and the lookahead rollout
    // likewise plays no second main. An unsearched greedy second main would be an
    // off-model action the search never evaluated — worse, it could execute a cast
    // the rollout merely assumed, so model and reality would diverge. Decks whose
    // combat enables genuine second-main plays (Bear Umbra / Hidden Strings
    // untapping lands; spectacle costs unlocked by combat damage) turn it on.
    // Human play (claude-play) additionally plays the post-combat (second) main so the player can
    // cast a spell unlocked by combat -- a Spectacle cost (Light Up the Stage) becomes available
    // only after combat damage set opponent_lost_life_this_turn. The empty-second-main is skipped
    // below (only prompted when a cast is actually available), so this is not per-turn decision
    // spam. m_external_chooser is null for the autonomous search -> play_this_phase unchanged there.
    // The external chooser is a HUMAN decision point, so it must NOT fire inside the engine's own
    // clairvoyant rollouts (bottoming / keep evaluation): those must play autonomously so the kept
    // hand reproduces the real search's game. m_in_rollout gates it off there (the rollout then
    // follows the normal autonomous search path, exactly like a goldfish rollout).
    // MEASUREMENT (MTG_TRACE=cswapwin; off by default, no game effect): the REAL pre-combat main of a
    // board where Arcanum Wings sits on a creature that could attack, a host-tapping Aura
    // (Colossification) is in hand, and the {2}{U} swap stays payable in combat without an attacker's
    // mana -- the "automatic win" the USER describes (2026-10-06). Joined with the game's win turn by
    // the caller to measure whether the search finds that kill whenever it is on the table.
    if (is_pre_combat_main && !m_in_rollout && m_shared_tt == nullptr && TRACE_ON("cswapwin"))
    { TraceCombatSwapWindow(state); }
    const bool use_external = m_external_chooser != nullptr && !m_in_rollout;
    // UntapSecondMainLive: a deck whose only combat-generated resource is Jorn's untap plays main 2
    // on exactly the turns it fired -- the same predicate every simulated turn of the search reads.
    // ProviderSecondMainLive: the deck provider's RESTRICTED main 2 (Angels' vigilant Giada,
    // MTG_ANGELS_GIADA_M2), the same shape -- read off this post-combat state, like every search site.
    // THE POST-COMBAT TAIL's main 2 (TurnSolver::SplitPostCombatTail): open while a tail is pending
    // (ProviderSecondMainLive), and -- executor only -- for the rest of THIS post-combat main once a tail ran here, so
    // GameEngine's draw re-entry re-solves behind the tail's Kozilek on the post-draw state (the rollout resolves that
    // continuation inside the tail's apply). Keyed by engine and turn; the search never reads it.
    // Cleared by this engine's next MAIN 1: the stamp lives for one post-combat main only. Without the clear it
    // outlived its game -- a later game on the thread whose engine reused the address opened a main-2 solve at the
    // same TurnSeq with no tail pending (2026-12-05: extra units on a base game played after the same seed under the
    // deferral, the cross-job leak; and a Myriad crack after combat in a game with no Omnath, d3 seed 84015 gi 14).
    static thread_local const void* t_tail_m2_owner = nullptr;
    static thread_local int         t_tail_m2_turn  = -1;
    if (is_pre_combat_main && t_tail_m2_owner == this) { t_tail_m2_owner = nullptr; t_tail_m2_turn = -1; }
    const bool tail_m2_reentry = !is_pre_combat_main && t_tail_m2_owner == this && t_tail_m2_turn == state.TurnSeq();
    if (!is_pre_combat_main && state.m2_tail) { t_tail_m2_owner = this; t_tail_m2_turn = state.TurnSeq(); }
    // Searched play still plans from main 1: FullSearchLineHybrid owns the
    // complete turn, including combat and the post-combat phase. Only the d0
    // runner can pass before that planning host. Restore staged zones on both
    // pass paths just as the ordinary end of TakeTurn does.
    if (is_pre_combat_main && ProviderMain2Only(state) && m_lookahead_depth <= 0)
    {
        TurnSolver::StampM1Hand(state, nullptr, false);
        ReturnStagedFromHand(state);
        return false;
    }
    bool play_this_phase =
        observed_native.has_value() || is_pre_combat_main || m_search_post_combat || UntapSecondMainLive(state)
        || DigSecondMainLive(state) || ProviderSecondMainLive(state) || use_external || tail_m2_reentry
        || (!is_pre_combat_main && state.triad_rules_observable && state.m2_tail);

    // External-controller intercept (Claude-play / human-play prototype, opt-in via
    // SetExternalChooser; inert otherwise so the normal autonomous AI path is
    // unchanged). Offer the SAME candidate plans the solver would search and execute
    // the chosen one, bypassing the search. Self-contained: ApplyPlan is the rollout-
    // style direct application -- it applies the same life/board/draw effects and fires
    // the same on-cast triggers that decide win/loss, so win-turn outcomes are faithful
    // (log fidelity is lower than the stack-based real path, fine for a flag-generating
    // sweep). Combat and cleanup discard stay on the engine heuristics.
    if (use_external && play_this_phase)
    {
        // The Prevent Damage pain sweep runs ONCE, when this phase really ends (the explicit call
        // after the loop) -- never at the end of each applied plan (see PainSweepDeferScope).
        PainSweepDeferScope _pain_sweep_defer;
        // Segment loop for DRAW BREAKPOINTS (human play): execute one committed plan, and if it
        // DREW cards (a Treasure Hunt / dig / cantrip resolved -> library shrank), re-enumerate
        // from the post-draw state and ask the chooser again so the human plays the revealed
        // cards (a land, Land's Edge, another Treasure Hunt). A plan that draws nothing ends the
        // phase (one decision, as before). The guard bounds a pathological chain; a real game
        // terminates when the library empties or the human passes. In the autonomous (search) AI
        // path ApplyPlan resolves draws inline and never shrinks the library across a no-draw
        // plan, so non-human external choosers still see exactly one decision per phase.
        // "COMMIT LINE STOPS AT THE LINE, NOT AT THE PHASE" (viewer issue #3, user-directed
        // 2026-08-08). Committing a line applies it and then RE-ASKS, for as long as there is
        // anything left to do; only an explicit PASS (idx < 0) ends the main phase. That is what
        // makes resource-generating plays usable by the SAME phase that generated them, which the
        // old draw-only / new-sac-source breakpoints could not express:
        //   * tap Krenko for N Goblin tokens, THEN sacrifice those tokens to Skirk Prospector,
        //   * Vial in a Mogg War Marshal, THEN sac it + its token for the mana to cast Goblin King,
        //   * Crop Rotation a land into play, THEN cast off the mana it makes.
        // Each of those needs a board state that does not exist when the line is being assembled,
        // so no single atomic commit can contain it. The old rule ended the phase the moment a
        // committed plan neither drew a card nor put a new sac-to-draw source into play, which is
        // exactly why those lines were unreachable by hand.
        //
        // THE ONLY STOP CONDITIONS ARE THE HUMAN PASSING AND A DEAD OPPONENT (user, 2026-09-04:
        // "I don't ever want to continue to the next turn or phase", "Commit Line literally means
        // let me play more things"). "There is genuinely nothing to do" used to be one too, and it
        // is NOT a fact -- it is the enumerator's opinion, and a phase that ends on it takes the
        // board away at exactly the moment a human wants to look at it and say which card they
        // expected to be able to cast. Skipping to the next turn is what "Commit turn" is for.
        //
        // Human-play only (this whole branch is inside use_external && !m_in_rollout) -> GT-neutral;
        // the autonomous search never enters here. Saved references gain one PASS frame per main
        // phase, which viewer_protocol_check.py already absorbs (an unaligned main_phase frame is
        // answered -1, consuming no recorded pick) -> they replay as `repaired`, not drift.
        //
        // MTG_PLAY_SEGMENT_ALWAYS=0 restores the previous behaviour (re-prompt only after a DRAW or
        // a newly-played, affordable sac-to-draw source) for anyone who finds the extra pass click
        // worse than the reach. The two signals that rule used:
        //   inplay_sac(state) -- sac-to-draw sources IN PLAY and UNTAPPED (Horizon Canopy, Fiery Islet).
        //     A source appears here the segment you PLAY it untapped; a STANDING one is present at
        //     phase start (so it never counts as "new"), which is what stops per-turn re-prompt spam.
        //   offer_sac(plans)  -- sac-to-draw digs actually OFFERED among the enumerated plans
        //     (AppendHumanPlayDigPlans additionally gates on the {1}-style sac cost being affordable
        //     THIS phase). This is the affordability signal.
        // Shared reader (EngineFlags.h): the enumerator's saturated subset collapse reads the SAME
        // flag, because its soundness is "the dropped combined plan is reachable as two commits" --
        // which is exactly what this loop provides. Two per-TU copies would let one be turned off
        // while the other stayed armed.
        const bool s_segment_always = PlaySegmentAlwaysEnabled();
        auto inplay_sac = [](const GameState& gs) -> std::set<std::string>
        {
            std::set<std::string> s;
            for (const Permanent& perm : gs.battlefield)
            {
                if (perm.controller_index != gs.active_player_index || perm.tapped) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(perm.card);
                if (d && d->params.sacrifice_draw_cost.has_value()
                    && !LandTypeChangedToIsland(gs, perm))
                { s.insert(perm.card.m_name.str()); }
            }
            return s;
        };
        auto offer_sac = [](const std::vector<TurnSolver::Plan>& plans) -> std::set<std::string>
        {
            std::set<std::string> s;
            for (const TurnSolver::Plan& p : plans)
            { for (const Action& a : p.actions)
              { if (a.kind == Action::Kind::DigDraw && a.dig_sacrifice)
                { s.insert(a.card_name); } } }
            return s;
        };
        // MAELSTROM ARCHANGEL free cast -- a ONE-TIME triggered choice, asked before the plan menu.
        // The trigger is "you MAY cast a spell from your hand without paying its mana cost" on combat
        // damage; the approved model banks a charge (free_casts_available) and spends it in the
        // post-combat main, because against a passive opponent nothing happens in between. What it
        // must NOT do is behave like a standing menu option: offering a #FREE variant of every hand
        // card throughout the phase let the player cast anything at any moment, and when they simply
        // queued a card the paid and free variants shared a signature so the dedup kept the PAID one
        // and the charge silently evaporated. So ask once, here, exactly like the Goblin Lackey put:
        // which spell, or decline. The chosen cast is applied through the ordinary commit path
        // (ApplyPlan on the enumerated single-action free plan) so ETBs/triggers/logging are the real
        // ones, and the bank is zeroed either way -- the trigger resolves once. Afterwards
        // free_casts_available is 0, so no #FREE variants reach the plan menu at all.
        //
        // Human play only (this whole branch is use_external && !m_in_rollout, and the chooser is
        // nulled by RevealLogPause everywhere else), so the autonomous search keeps the plan-variant
        // path and every deck without a live bank is byte-identical.
        if (!is_pre_combat_main && state.free_casts_available > 0
            && !state.yusri_free_cast_this_turn && g_play_free_cast_chooser)
        {
            // One enumerated plan per castable hand card, each a single free CastFromHand.
            std::vector<TurnSolver::Plan> fc_plans = TurnSolver::EnumerateMainPlans(state, is_pre_combat_main);
            std::vector<int>  fc_idx;      // plan index per candidate
            std::vector<Card> fc_cards;    // the hand card each one casts
            for (size_t pi = 0; pi < fc_plans.size(); ++pi)
            {
                const TurnSolver::Plan& fp = fc_plans[pi];
                if (!fp.land_to_play.empty() || fp.actions.size() != 1) { continue; }
                const Action& fa = fp.actions[0];
                if (!fa.free_cast || fa.kind != Action::Kind::CastFromHand) { continue; }
                if (fa.hand_index < 0
                    || fa.hand_index >= static_cast<int>(state.ActivePlayer().hand.size())) { continue; }
                const Card& hc = state.ActivePlayer().hand[fa.hand_index];
                bool dup = false;   // one entry per CARD; sub-decisions stay the plan menu's job
                for (const Card& seen : fc_cards) { if (seen.m_number == hc.m_number) { dup = true; break; } }
                if (dup) { continue; }
                fc_idx.push_back(static_cast<int>(pi));
                fc_cards.push_back(hc);
            }
            if (!fc_cards.empty())
            {
                // Default = the highest mana value (the charge is worth most on what you could least
                // afford), mirroring the Lackey put's highest-MV heuristic.
                int heur = 0, best_mv = -1;
                for (size_t ci = 0; ci < fc_cards.size(); ++ci)
                {
                    const CardDefinition* cd = CardDatabase::Instance().LookupCached(fc_cards[ci]);
                    const int mv = cd ? cd->card.m_mana_cost.ManaValue() : 0;
                    if (mv > best_mv) { best_mv = mv; heur = static_cast<int>(ci); }
                }
                const int picked = (*g_play_free_cast_chooser)(state, state.active_player_index,
                                                               "Maelstrom Archangel",
                                                               fc_cards, heur,
                                                               /*walked=*/{});   // from-hand: no library walk
                if (picked >= 0 && picked < static_cast<int>(fc_idx.size()))
                { TurnSolver::ApplyPlan(state, fc_plans[fc_idx[picked]], is_pre_combat_main); }
            }
            state.free_casts_available = 0;   // the trigger resolved (cast or declined) -- once only
        }

        std::set<std::string> prev_inplay;  // untapped in-play sac sources before the last applied plan
        bool drew_last = false;             // did the last applied plan draw (library shrank)?
        // --choices-then-auto: the chooser returned kHandBackToSearch -- leave this block WITHOUT
        // returning and let the autonomous path below play the rest of the phase (and the game).
        bool handed_back = false;
        for (int seg = 0; seg < 64; ++seg)
        {
            // NO GENERIC MANA IN THE POOL THE HUMAN IS ABOUT TO LOOK AT (see ConcretiseHumanFloat).
            // THIS is the decision boundary -- one iteration of this loop is one frame: enumerate,
            // show the board, take a pick, apply it. Committing here rather than inside
            // `commit_leftover` is what keeps a multi-cast line's own intermediate payments free to
            // spend a `wild` as they see fit (see ConcreteDeferScope: the FiveColour s9_gi8 T4 line
            // is dropped a cast if they are not), while still guaranteeing that no frame the human
            // ever sees carries a unit without a colour. BEFORE the enumeration below, deliberately:
            // the plans this frame offers must be priced against the pool that will really pay them.
            ConcretiseHumanFloat(state, state.active_player_index, ConcreteSite::Frame);
            // #6 storage-land TAP-vs-CHARGE, POST-DRAW variant (Mercadian Bazaar, storage_charge_mode
            // "tap"): its "{T}: put a counter" is an active MAIN-PHASE tap, so the human decides hold-vs-
            // burst AFTER the draw, with full information. Consulted once per turn at the START of the pre-
            // combat main and BEFORE plan enumeration (so the offered plans respect the hold). Dwarven Hold
            // ("upkeep_if_tapped") is EXCLUDED here -- its commitment is pre-draw, surfaced in
            // GameEngine::UpkeepStep. A hold flags the land not-live for the turn -> never tapped for mana ->
            // stays untapped -> charges. Human-play only (chooser null autonomously / in rollout) ->
            // byte-identical for the search and every non-storage deck.
            if (seg == 0 && is_pre_combat_main)
            {
                for (Permanent& p : state.battlefield)
                {
                    if (p.controller_index != state.active_player_index) { continue; }
                    if (p.tapped || p.storage_counters <= 0) { continue; }
                    const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                    if (!d || !d->params.storage_land
                        || d->params.storage_charge_mode == "upkeep_if_tapped") { continue; }
                    // Provider owns the AUTONOMOUS answer (base: never hold == the historical
                    // hardcoded behaviour, so this is byte-identical); a human chooser, when one is
                    // attached, still overrides it. Previously the whole block was gated on the
                    // chooser being non-null, which meant the autonomous engine had no say at all.
                    bool hold = ResolveProvider(state).StorageLandHold(
                        state, state.active_player_index, *d, p.storage_counters);
                    if (g_play_storage_hold_chooser)
                    { hold = (*g_play_storage_hold_chooser)(state, p, p.storage_counters); }
                    if (hold) { p.storage_hold_this_turn = true; }
                }
            }
            std::vector<TurnSolver::Plan> plans =
                TurnSolver::EnumerateMainPlans(state, is_pre_combat_main);
            // ---- EXECUTOR-ONLY FALLBACK (MTG_VIEWER_EXECUTOR_FALLBACK, default ON) ------------
            // USER, 2026-10-02: *"We shouldn't be counting on the unpruned search to fit."*
            //
            // The viewer enumerates UNPRUNED so the human, not a heuristic, owns the decision --
            // and that is unbounded in the board's width. When it does not fit, the valve's only
            // remaining move is to drop the lowest-RANKED groups, which on an equipment board means
            // the shields: a rank-ordered prefix of a ~1e15-position space, chosen by a card
            // ranking that was never meant to decide what a human may click. That is how the menu
            // came to offer no equip at all.
            //
            // So when the valve has had to DROP an action, re-enumerate as the shipped executor
            // would instead. That menu is bounded BY DESIGN (the auto-equip collapse, the host
            // width caps and MTG_PLAN_SPACE_CAP all arm only outside human play), and it is a
            // coherent set of lines rather than an arbitrary slice of a huge one. Pooling alone
            // does NOT trigger it: pooling costs the player no action, so there is nothing to fix.
            //
            // DEFAULT OFF, AND THAT IS A REPORTED TRADE RATHER THAN A PREFERENCE. Measured on a
            // real claude-play walk of KittyEquipment v2 seed 1 (three truncated T4 frames):
            //     dropped=2   unpruned(truncated) 16742 plans  ->  executor 90
            //     dropped=7   unpruned(truncated) 51093 plans  ->  executor 112
            //     dropped=19  unpruned(truncated)  1602 plans  ->  executor 1
            // The first two are the win the user is describing: a coherent ~100-line menu instead of
            // an arbitrary ranked slice of 16-51k. The third is why this cannot just be switched on --
            // the executor's collapses force-include a single dominant line, so the human is handed a
            // menu of ONE on the widest board of the game, which is worse than the mutilated slice it
            // replaced. A floor ("use it only when it offers enough") or a UNION of the two lists would
            // fix that, and both need a decision about what the viewer promises, not a default.
            //
            // SECOND, SMALLER CAVEAT: a plan enumerated under executor semantics is then APPLIED under
            // human-play semantics. The actions are explicit so the apply is the same operation, and
            // the human-only plan fields simply stay unset (it behaves as an autonomous plan would) --
            // but that is an argument, not a measurement, and it is the class of leak GameLogger.h's
            // HumanPlaySuppress note was written about.
            //
            // DETERMINISM, which is load-bearing here. The viewer displays a menu in one process
            // and commits an INDEX into it from another (--choices), so the two must enumerate the
            // same list -- the bug CheckLine's `menu` parameter exists to fix ("it put the Trace of
            // Abundance on the Conservatory when I specifically put it on the Aether Hub"). This is
            // safe because the fallback is a pure function of the board: both processes run
            // enumeration #1, observe the same dropped_groups on the same state, and run #2 under
            // the same scope. Within this process CheckLine is handed `plans` itself, so the local
            // indices cannot drift either.
            bool exec_menu = false;
            if (viewerplancap::Last().dropped_groups > 0 && HumanPlayActive()
                && EnvOn("MTG_VIEWER_EXECUTOR_FALLBACK"))
            {
                // The second enumeration clears and re-latches the valve record (and, with human
                // play suppressed, the valve does not arm at all), so keep the FIRST frame's
                // numbers -- they are what the history line has to report.
                const viewerplancap::Trunc unpruned_rec = viewerplancap::Last();
                std::vector<TurnSolver::Plan> exec;
                {
                    ExecutorMenuScope scope;
                    exec = TurnSolver::EnumerateMainPlans(state, is_pre_combat_main);
                }
                viewerplancap::Last() = unpruned_rec;
                // An EMPTY executor menu is not an improvement -- keep the truncated-but-nonempty
                // one rather than hand the player a dead board (the "an empty menu is still a
                // frame" rule below synthesises a pass, which would silently end the turn).
                if (EnvOn("MTG_VIEWER_VALVE_DIAG"))
                {
                    std::fprintf(stderr,
                        "[valve] executor fallback: dropped=%d unpruned_menu=%zu exec_menu=%zu%s\n",
                        unpruned_rec.dropped_groups, plans.size(), exec.size(),
                        exec.empty() ? "  (EMPTY -- keeping the truncated menu)" : "");
                }
                if (!exec.empty()) { plans.swap(exec); exec_menu = true; viewerplancap::Last().executor_menu = true; }
            }
            // VIEWER PLAN-SPACE VALVE: if the bound had to trim this board's plan space, SAY SO in
            // the history. The decision JSON carries the numbers (`plans_truncated`), but the
            // player is looking at the board, and a menu that is quietly missing lines is exactly
            // the kind of silent narrowing this viewer exists to avoid. One line per frame that
            // fired, and only ever on a board so wide the alternative was a frozen click.
            // See EngineFlags.h viewerplancap for the measurement that set the bound.
            if (viewerplancap::Last().Fired())
            {
                // SAY WHICH NARROWING HAPPENED. Pooling interchangeable duplicates and dropping a
                // card's choices are different promises, and reporting both as "top-ranked" is how
                // the old line came to claim reachability it did not deliver. USER, 2026-10-02:
                // *"That's actually an incorrect message. I can't equip various equipment."*
                const viewerplancap::Trunc& t = viewerplancap::Last();
                const std::string sizes =
                    viewerplancap::PositionsText(t.full_positions) + " -> "
                    + viewerplancap::PositionsText(t.kept_positions) + " positions";
                if (exec_menu)
                {
                    // The player is NOT looking at the unpruned menu, and must be told so plainly:
                    // this is the engine's own set of lines, which is narrower on purpose.
                    EmitPlayEvent(state.turn_number, "plans_truncated",
                        "This board is too wide to enumerate every legal line (" + sizes
                        + "), so the menu below is the ENGINE'S OWN (pruned) line list rather than "
                          "a top-ranked slice of the full one — coherent, and it still offers each "
                          "kind of play. Drag a specific Equipment or creature to reach a line it "
                          "does not list. (MTG_VIEWER_EXECUTOR_FALLBACK=0 restores the ranked "
                          "slice; MTG_VIEWER_PLAN_CAP=0 enumerates in full.)");
                }
                else if (t.standalone_casts && t.dropped_groups > 0)
                {
                    EmitPlayEvent(state.turn_number, "plans_truncated",
                        "Some combinations or other action choices were omitted (" + sizes + ")"
                        + (t.dropped_names.empty() ? std::string() : "; affected cards: " + t.dropped_names)
                        + ". Individual hand casts remain available. "
                        + (t.pinned_groups > 0 ? "Your requested card groups were given priority. " : "")
                        + "For a line outside this menu, queue it and use \"play it anyway\".");
                }
                else if (t.dropped_groups > 0)
                {
                    EmitPlayEvent(state.turn_number, "plans_truncated",
                        "⚠ This board's plan space is too large to enumerate in full (" + sizes
                        + "); the menu shows the top-ranked lines and "
                        + std::to_string(t.dropped_groups)
                        + " group(s) of choices were DROPPED"
                        + (t.dropped_names.empty() ? std::string()
                                                   : " (" + t.dropped_names + ")")
                        + ", so those actions are not offered this turn. "
                        // The "play it anyway" override, when it is in force on this frame: the
                        // menu is still bounded (that is the point -- see PinScope), so the drop
                        // line above is still true, and the player needs to know which half of it
                        // their own request bought back.
                        + (t.pinned_groups > 0
                               ? std::to_string(t.pinned_groups)
                                     + " group(s) you asked for were PINNED into this menu by your "
                                       "\"play it anyway\" override. "
                               : std::string())
                        + "(MTG_VIEWER_PLAN_CAP=0 enumerates in full; "
                          "MTG_VIEWER_EXECUTOR_FALLBACK=1 shows the engine's own menu instead.)");
                }
                else
                {
                    EmitPlayEvent(state.turn_number, "plans_truncated",
                        "This board is wide (" + sizes + "), so "
                        + std::to_string(t.pooled_groups)
                        + " interchangeable duplicate(s) were pooled: identical Equipment is offered "
                          "once instead of once per copy. Every action is still offered; attach a "
                          "further copy on the next line.");
                }
            }
            // AN EMPTY MENU IS STILL A FRAME. "cast nothing is always enumerated" was not true:
            // EnumerateMainPlans returns an EMPTY vector when it believes there is nothing to do,
            // and breaking on that skipped the phase before the always-prompt rule below could see
            // it -- which is what actually ended the turn the moment a Living Wish resolved, and
            // what silently swallowed every post-combat main. Synthesize the pass-only menu instead
            // and let the human look at the board. Committing it is an empty plan, which the break
            // further down already reads as the pass it is, so this cannot loop.
            // A tap pinger's MANUAL pings (TurnSolver::AppendHumanManualPingPlans, appended last, with the
            // tagged pass entry ahead of them when the base menu was empty) are not part of the base menu
            // for these frame rules: a frame offering only them is the empty frame it always was, so it
            // takes no ordinal and every later main_ordinal -- what a recorded cast-order pin is keyed on --
            // is unchanged.
            const bool menu_was_empty = TurnSolver::HumanMenuBaseEmpty(plans);
            if (menu_was_empty)
            {
                if (!s_segment_always) { break; }   // legacy rule keeps its old exit
                if (plans.empty()) { plans.emplace_back(); }   // one entry: "cast nothing" == pass
            }
            std::set<std::string> cur_inplay = inplay_sac(state);
            std::set<std::string> cur_offer  = offer_sac(plans);
            // Is there any real play on offer (a cast, an activation, or a land drop)? "Cast nothing"
            // is always enumerated, so a menu with no action is a menu with nothing in it.
            bool any_play = false;
            for (const TurnSolver::Plan& p : plans)
            {
                if (TurnSolver::IsHumanManualPingPlan(p)) { continue; }   // not a base-menu play (above)
                if (!p.actions.empty() || !p.land_to_play.empty()) { any_play = true; break; }
            }

            if (s_segment_always)
            {
                // ALWAYS PROMPT. A phase ends when the HUMAN passes -- committing the empty line,
                // which the break below treats as the pass it is -- or when the opponent is dead.
                // Nothing else may end it, and in particular the engine's own opinion that there is
                // nothing left to do may not.
                //
                // USER, 2026-09-04, after Living Wish resolved and the turn jumped straight to the
                // next one: "I would like commit line to actually stop skipping to the next turn in
                // all situations", "If I click Commit Line, I mean it literally", "I don't ever want
                // to continue to the next turn or phase."
                //
                // The rule this replaces re-prompted only when the turn had DRAWN or the enumerator
                // still offered a real play (`any_play`). That reads the engine's own enumeration as
                // ground truth for whether the human has anything to do, which is precisely the
                // assumption a bug breaks: a card the enumerator wrongly believes is uncastable
                // produces an empty menu, the phase ends silently, and the human never sees the
                // board that would have shown them why. The user's reason for wanting the frame is
                // exactly that -- "I want to instead see what the state is and if I can't cast what I
                // want to there, then I can report exactly what happened." A frame with no plays in
                // it is not noise; on this viewer it is the bug report.
                //
                // Cost is one extra click per phase that had nothing to offer. MTG_PLAY_SEGMENT_
                // ALWAYS=0 still restores the old draw/sac-source rule for anyone who wants it.
                //
                // References only ever GAIN frames, never lose one, which is the direction that is
                // safe: viewer_protocol_check.py answers an unaligned main_phase frame -1, consuming
                // no recorded pick, so a saved game replays as `repaired` rather than drifting.
                // Human-play only (use_external && !m_in_rollout) -> GT-neutral.
                //
                // ...with ONE thing that is not free, and it is the reason g_play_frame_no_ordinal
                // exists: an added frame must not RENUMBER the frames after it. main_ordinal is the
                // key a cast-order pin is recorded under, so a reference whose pin sat at ordinal 4
                // replays it against whatever decision is 4th now. Measured, not guessed:
                // StompySurprise/claude_s1_gi0's recorded turn-4 win replayed as turn 5 with nothing
                // else changed, and the baseline binary reproduces it at turn 4 with the identical
                // stale-index repair. So an added frame consumes NO ordinal (below).
            }
            else
            {
                // Legacy: phase complete once a committed plan neither DREW nor put a NEW, AFFORDABLE
                // sac source into play. seg==0 is the initial prompt, shown.
                if (seg > 0 && !drew_last)
                {
                    bool new_activation = false;
                    for (const std::string& name : cur_inplay)
                    { if (!prev_inplay.count(name) && cur_offer.count(name)) { new_activation = true; break; } }
                    if (!new_activation) { break; }
                }
                // Post-combat (second) main: on the FIRST entry, only prompt when there is a real play
                // available -- with nothing to do the second main is a no-op, so skip it silently
                // rather than asking the human to "pass" every single turn.
                if (!is_pre_combat_main && seg == 0 && !any_play) { break; }
            }
            size_t lib_before = state.ActivePlayer().library.size();
            // A frame the OLD rule would have stopped on is one this change ADDED, and it takes no
            // ordinal (see g_play_frame_no_ordinal). Every such frame is pass-only by construction --
            // `menu_was_empty` synthesized it, and `!any_play` means every enumerated plan is empty --
            // so it can never be the one a cast order was pinned to. The flag rides to the harness
            // that writes the decision JSON so both counters skip in lockstep.
            const bool first_pre   = (seg == 0 && is_pre_combat_main);
            const bool added_frame = s_segment_always
                                  && (menu_was_empty || (!first_pre && !drew_last && !any_play));
            const int this_main_ordinal = added_frame ? -1 : m_ext_main_ordinal++;   // #10 key
            g_play_frame_no_ordinal = added_frame;
            // Payment-scope ordinal for the ORDINAL-KEYED --tap-pref form (GameLogger.h): the
            // chosen plan's payment taps run inside this loop iteration, so they see the ordinal
            // of the decision that chose them.
            g_play_cur_main_ordinal = this_main_ordinal;
            int idx = m_external_chooser(state, plans, is_pre_combat_main);
            g_play_frame_no_ordinal = false;
            if (idx == kHandBackToSearch) { handed_back = true; break; }      // the search plays on
            if (idx < 0 || idx >= static_cast<int>(plans.size())) { break; }  // pass / done
            // An EMPTY committed plan ("land=none; cast: (nothing)") means exactly what a pass
            // means, so it must END the phase like one. Applying it changes nothing, and under the
            // commit-the-line rule above the loop then re-enumerates and offers the identical menu
            // -- so choosing it repeated the SAME decision forever (turn frozen, only main_ordinal
            // advancing; reproduced at seed 8800 gi19 by the Dragons Stage-5d sweep, where an agent
            // that picks "do nothing" hangs the game instead of passing). The autonomous search
            // never reaches this branch (use_external && !m_in_rollout), so this is GT-neutral; the
            // plan stays in the menu with its index intact, so no saved reference is renumbered.
            if (plans[idx].actions.empty() && plans[idx].land_to_play.empty()) { break; }
            // #10: honour a human-pinned cast order for this main-phase decision (empty / unset =>
            // no-op => canonical). Copy the chosen plan so the enumerated menu stays untouched.
            TurnSolver::Plan chosen = plans[idx];
            if (this_main_ordinal >= 0 && (g_play_cast_order_chooser
                || (state.triad_rules_observable && HumanPlayActive())))
            {
                std::vector<std::string> ord = g_play_cast_order_chooser
                    ? (*g_play_cast_order_chooser)(this_main_ordinal) : std::vector<std::string>{};
                // The pin, the "your order cannot pay" fallback and what to tell the human: ONE body
                // (PrepareHumanCommit), shared with the line validation so the order the validation
                // previews is the order this commit applies.
                HumanCommitPreview pv = PrepareHumanCommit(state, chosen, ord, is_pre_combat_main, false);
                for (const std::string& e : pv.errors)
                { EmitPlayEvent(state.turn_number, "step_dropped", "\xE2\x9A\xA0 " + e + " -- that step was NOT applied"); }
                if (pv.fallback) { EmitPlayEvent(state.turn_number, "cast_order", pv.fallback_message); }
                chosen = std::move(pv.plan);
                // A "**" order that cannot pay is NEVER replaced by the engine's order (USER 2026-10-22:
                // "You should reject it in that case. The user should make their line playable."): the
                // validation rejects it first; a commit that reaches it anyway applies NOTHING of this
                // segment -- the errors above say why -- and the frame is offered again.
                if (pv.unpayable)
                {
                    EmitPlayEvent(state.turn_number, "cast_order", pv.priority_pending
                        ? "The queued line needs priority before its remaining steps; nothing of this segment was applied. Commit the prefix first."
                        : "\xE2\x9A\xA0 your order cannot pay for its spells, so NOTHING of this "
                          "segment was applied -- queue it in an order that pays");
                    chosen = TurnSolver::Plan{};
                }
            }
            // HUMAN-PLAY AURA-SWAP DEFERRAL -- REPLAY ONLY (HumanCombatSwapOn: set only by
            // --legacy-combat-swap-defer, for references stamped `combat_swap_timing`). From 2026-10-06
            // to 2026-10-22 a committed main-phase Arcanum Wings swap of a host-tapping Aura onto a
            // would-be attacker was moved to the combat window. USER 2026-10-22: "it shouldn't lose any
            // options for the user" -- live play now swaps at the queued position, and the combat swap
            // is the human's own pick in the combat window (ApplyCombatAuraSwap). Four Bruna references
            // were played under the deferral and replay only with it, so it stays for them.
            if (is_pre_combat_main)
            {
                std::string swap_label;
                if (TurnSolver::DeferHumanAuraSwapToCombat(state, chosen, &swap_label))
                {
                    EmitPlayEvent(state.turn_number, "aura_swap",
                                  swap_label + ": deferred to COMBAT -- swapped in automatically after "
                                  "attackers are declared, so the host still attacks and the Aura's ETB "
                                  "tap costs no damage");
                }
            }
            // THE REAL APPLY HALF of the COMBO OFF verify/apply pair. A plan carrying
            // combo_off_verified was proved a kill by a trial ApplyPlanDirect run inside a
            // ComboOffFinishScope; applying it WITHOUT that scope re-closes the finish gates, so the
            // blinks run, the finisher is never deployed, and the "wins this turn" the player pressed
            // does not happen (EDF seed 10 T4: nine blinks, opponent still on 20). The flag is set
            // only on the verified branch of the human-play COMBO OFF gate, so no other plan and no
            // autonomous run can enter this scope.
            // MTG_PLAY_STEP_TIMING (diagnostic, default off): the APPLY half of a viewer click.
            // Braced so the scope closes on the apply and not on the rest of the segment loop.
            {
            playtiming::Scope tm_apply(&playtiming::T().apply);
            if (chosen.combo_off_verified || chosen.combo_off_offered)
            {
                ComboOffFinishScope co_finish;
                // ...and the SECOND half of the same symmetry: the trial ran with the choosers
                // nulled, so the real apply must too, or a sub-decision inside the plan resolves one
                // way in the run that made the promise and another in the run that keeps it (EDF
                // seed 7). Nulling them here is what lets the gate offer a plan that CASTS things --
                // the widening the 2026-09-07 fix had to forgo because it removed the plan class
                // instead of the asymmetry. See ComboOffApplyPause; MTG_COMBO_OFF_SILENT=0 restores
                // the live-chooser apply (one-binary A/B).
                static const bool s_co_silent = EnvOn("MTG_COMBO_OFF_SILENT", true);
                // COMBO OFF NEVER CHANGES THE BOARD UNLESS IT WINS (MTG_COMBO_OFF_ROLLBACK=0 to
                // disable). USER, 2026-09-10, on a click that did not finish: *"Even worse, that
                // combo off failure didn't leave any mana up."* -- the failed attempt had spent the
                // float, tapped every land and drawn thirteen cards, leaving the player strictly
                // worse off than if they had never pressed it. A button offered on INVENTORY rather
                // than on proof will sometimes be wrong; what it must never do is cost anything.
                //
                // The apply is already re-runnable on a copy -- that is exactly what the gate's
                // trial does, and trial and apply are identical under ComboOffApplyPause -- so
                // committing only on a win is free. The three viewer-facing sinks are truncated to
                // their pre-attempt length too: after a rollback the draws did not happen, and a
                // history that lists them would be describing a board that no longer exists.
                //
                // ON CLAIRVOYANCE, because it is the one real objection: a discarded attempt that
                // drew cards has still SHOWN the player their library order. But today's failure
                // reveals exactly the same cards AND strands the board, so the rollback is no worse
                // on information and strictly better on state. Noted for the user rather than
                // decided quietly.
                static const bool s_co_rollback = EnvOn("MTG_COMBO_OFF_ROLLBACK", true);
                const bool try_rollback = s_co_rollback && !OpponentHasLost(state);
                GameState  co_before;
                size_t sv_ev = 0, sv_dr = 0, sv_rv = 0;
                if (try_rollback)
                {
                    co_before = state;
                    if (g_play_event_sink)  { sv_ev = g_play_event_sink->size(); }
                    if (g_play_draw_sink)   { sv_dr = g_play_draw_sink->size(); }
                    if (g_play_reveal_sink) { sv_rv = g_play_reveal_sink->size(); }
                }
                if (s_co_silent)
                {
                    ComboOffApplyPause co_quiet;
                    TurnSolver::ApplyPlan(state, chosen, is_pre_combat_main);
                }
                else { TurnSolver::ApplyPlan(state, chosen, is_pre_combat_main); }
                if (try_rollback && !AlchemistComboOffWon(state, state.active_player_index))
                {
                    state = std::move(co_before);
                    if (g_play_event_sink  && g_play_event_sink->size()  > sv_ev)
                    { g_play_event_sink->resize(sv_ev); }
                    if (g_play_draw_sink   && g_play_draw_sink->size()   > sv_dr)
                    { g_play_draw_sink->resize(sv_dr); }
                    if (g_play_reveal_sink && g_play_reveal_sink->size() > sv_rv)
                    { g_play_reveal_sink->resize(sv_rv); }
                }
                // FAIL LOUDLY, NEVER SILENTLY (USER 2026-09-10: a click that does not win must
                // "fail loudly/visibly, never phantom-win"). The rule table offers the button on
                // board INVENTORY, so a plan can be offered without a trial apply having proved the
                // kill -- and when that offer turns out to be wrong the player has to be told, in
                // the history, on the turn it happened. A verified plan reaching here is a harder
                // failure still (the verify and the apply disagreed), and says so.
                if (!AlchemistComboOffWon(state, state.active_player_index))
                {
                    const std::string restored = try_rollback
                        ? std::string(" Your board, mana and hand are UNCHANGED -- the attempt was "
                                      "rolled back, so nothing was spent.")
                        : std::string(" The loop ran; the kill did not land.");
                    EmitPlayEvent(state.turn_number, "combo_off_failed",
                        chosen.combo_off_verified
                            ? std::string("⚠ COMBO OFF did NOT win -- the verified line and the "
                                          "applied line disagree. Please report this frame.")
                                  + restored
                            : std::string("⚠ COMBO OFF did not finish the game (offered by rule ")
                                  + (chosen.combo_off_rule.empty() ? std::string("?")
                                                                   : chosen.combo_off_rule)
                                  + ")." + restored);
                }
            }
            else { TurnSolver::ApplyPlan(state, chosen, is_pre_combat_main); }
            }   // end MTG_PLAY_STEP_TIMING apply scope
            // The opponent is DEAD -- stop asking. Under the commit-the-line rule the loop would
            // otherwise re-enumerate and keep prompting inside an already-won turn (the Dragons
            // sweep saw three Scourge ETB pings take the opponent to -1 and then still be offered a
            // land drop and a bounce). The recorded win turn was always correct, so this is
            // human-play ergonomics, not a scoring fix -- and it is the same shape as the empty-plan
            // break above. Autonomous play never reaches this branch, so it is GT-neutral.
            // OpponentHasLost also covers the DECK-OUT (opponent_decked: a lethal Stroke of Genius,
            // AccomplishedAlchemist sweep seed 80016 -- the decked opponent was still handed a
            // 2,000-plan main-phase menu, ~12 s of enumeration, before the win was reported).
            // The open-coded `life <= 0` was dropped (Donate, 2026-12-09): with our Abyssal Persecutor out the
            // opponent sits at <= 0 and is ALIVE, and the main-2 Donate / Innocent Blood / Deluge that wins must
            // still be offered. OpponentHasLost is exactly `life <= 0 || ...` for every deck without the lock.
            if (OpponentHasLost(state)) { break; }
            // ...and WE are dead (Prevent Damage: a payment / a Manabarbs hit / a sweeper killed us
            // mid-main, or a failed draw on any board). The game is over; re-prompting would show the
            // player a frame of a lost game (sweep gi9: one extra main_phase frame at the parked
            // life before CLAUDE_RESULT). GameEngine ends the game on the way out of this phase.
            if (SelfHasLostUnderModel(state)) { break; }
            drew_last = state.ActivePlayer().library.size() < lib_before;
            prev_inplay = std::move(cur_inplay);
        }

        if (!handed_back)
        {
        // A deferred human Aura swap (above) is re-checked on the board the phase really ends with.
        if (is_pre_combat_main) { TurnSolver::SettleHumanDeferredSwap(state); }
        // Grove of the Burnwillows drip -- the same end-of-pre-combat-main sweep the autonomous
        // executor (below, ~3716) and the rollout (ApplyPlanDirect) both run. This external-chooser
        // path returns before reaching that call, so human play never swept leftover drip lands;
        // the gap was masked while payment over-tapped Groves as a side effect, and surfaced when
        // MTG_PREPAY_SHRINK removed the over-tap (Anti-Lifegain s5/gi4: the recorded T4 kill needed
        // the two Grove drips and slipped to T5).
        if (is_pre_combat_main) { TapDripLandsIfUseful(state, state.active_player_index); }
        // Prevent Damage pain sweep -- lockstep twin of ApplyPlanDirect's (armed only).
        if (is_pre_combat_main) { TapPainSourcesIfUseful(state, state.active_player_index); }

        // Restore unplayed staged cards (mirror the normal end-of-TakeTurn restore):
        // cards cast were removed from hand; the rest, still flagged m_is_staged, go
        // back to staged_cards so they expire correctly (CR 406).
        ReturnStagedFromHand(state);
        // ApplyPlan resolved draw-engine re-solves inline; no second pass -- unless a real cast
        // was dropped (MTG_EXEC_DROP_REPLAN).
        return replan_after_drop();
        }
        // HAND-BACK (--choices-then-auto): uninstall the chooser AFTER its call returned (it is
        // the lambda that just ran -- destroying it from inside would be UB) and fall through to
        // the ordinary autonomous path. Any staged cards / drip sweep are handled there exactly as
        // in a game that never had a chooser. Re-derive the phase gate without the human term.
        m_external_chooser = nullptr;
        play_this_phase = is_pre_combat_main || m_search_post_combat || UntapSecondMainLive(state)
                          || DigSecondMainLive(state) || ProviderSecondMainLive(state);
        // ...AND PLAY THE SHIPPED SEARCH FROM HERE (2026-09-15, Session 30). The harness set
        // MTG_UNPRUNED for the replay's menu; without this the search that takes over is the
        // viewer's unpruned one, and a hand-off reads better than the autonomous engine ever
        // would (see g_unpruned_suppressed). The ordinal-keyed --tap-pref channel is reset for
        // the same reason: the last human frame's ordinal must not key the search's payments.
        g_unpruned_suppressed   = true;
        g_play_cur_main_ordinal = -1;
        // ...AND WITHOUT THE HUMAN-PLAY LEVERS. HumanPlayActive() is the MTG_HUMAN_PLAY env the
        // harness set for the replay, and only RolloutWinTurnFrom suppressed it -- so the ROOT
        // search and the EXECUTOR that took over kept every human-only widening (the untapper-
        // hoisted cast order, the surplus-first generic order, the sink holds...). The tool's
        // contract is "the autonomous search, from the human's board"; this is what makes it so.
        // Same thread_local the rollout guard flips, left set for the rest of the game.
        g_human_play_suppressed = true;
        std::cerr << "[then-auto] search takes over: turn " << state.turn_number
                  << (is_pre_combat_main ? " pre-combat main" : " post-combat main") << "\n";
        if (s_fd_trace)
        {
            std::fprintf(stderr, "[fd] hand-back T%d pre=%d inherited committed_line=%zu\n",
                         state.turn_number, is_pre_combat_main ? 1 : 0, m_committed_line.size());
        }
    }

    TurnSolver::Plan plan;  // empty plan == do nothing this phase
    std::vector<int> pb_keep_exec;
    bool pb_keep_captured = false;
    bool fd_plan_committed = false;  // full-depth: plan came from the committed line
    // ...and that line reached a VERIFIED win (the search finished). A one-turn estimate commit is
    // committed but NOT verified: its breakpoints may re-solve on information the search never saw.
    bool fd_plan_verified = false;
                                     // (carries a recorded breakpoint script to replay)

    // Karoo play-at-end timing -- mirror of ApplyPlanDirect's karoo_deferred. A planned Karoo
    // bounce land (etb_bounce_land, enters tapped) is NOT played at the fold_land step; it is
    // deferred to AFTER the main cast loop so BounceKarooLand returns a spent (tapped) land
    // rather than an untapped one we still need. MTG_NO_KAROO_DEFER restores the old land-first.
    static const bool s_karoo_defer = !EnvOn("MTG_NO_KAROO_DEFER");
    bool        karoo_deferred = false;
    std::string karoo_land_name;
    std::string karoo_fetch;
    // Land Auras whose host is the deferred karoo (name, host number) -- lockstep twin of
    // ApplyPlanDirect's karoo_host_auras (Bruna sweep D): held by cast_by_name, cast after the karoo.
    std::vector<std::pair<std::string, int>> karoo_host_auras;
    // THE KAROO'S SEARCHED POSITION (Plan::land_slot <= -2, MTG_KAROO_POSITION) -- lockstep twin of
    // ApplyPlanDirect's deferred_karoo_slot / karoo_slot_seen: the deferred Karoo is played right BEFORE
    // the plan's r-th cast-section action that TurnSolver::KarooSlotCounts (exec_karoo_pre_hook), else
    // after the main cast loop. 0 = the after-the-casts default.
    int         exec_karoo_slot     = 0;
    bool        exec_karoo_every    = false;   // the plan's counting rule (TurnSolver::KarooSlotEvery)
    int         exec_karoo_seen     = 0;
    // SEARCHED LAND POSITION (Plan::land_slot != 0) -- lockstep twin of ApplyPlanDirect's
    // land_after_deferred: an ordinary land the committed plan scored as played AFTER a cast rides the
    // Karoo deferral (karoo_deferred reserves the drop) and keeps its face / rad mode / scry pin.
    bool        land_after_deferred = false;
    std::string deferred_land_face;
    int         deferred_rad_mode   = -1;
    // ...and WHERE: k >= 1 right after the plan's k-th landfall-watcher cast (exec_slot_hook in the
    // main cast loops below), -1 / an unreached k after the main cast loop. Twin of ApplyPlanDirect's
    // deferred_land_slot / deferred_watchers_seen.
    int         deferred_land_slot      = 0;
    int         deferred_watchers_seen  = 0;
    // ...and the plan's LAND-SEARCH ACTIVATIONS at their searched position (Plan::land_search_act_slot)
    // -- twin of ApplyPlanDirect's ls_act_seen / ls_act_done: 0 in the pre-cast pass, k >= 1 in
    // exec_slot_hook after the k-th watcher (after the land at the same k), else the trailing pass.
    int         exec_ls_act_seen        = 0;
    bool        exec_ls_act_done        = false;
    int         exec_ls_act_first_mask  = 0;   // Plan::land_search_act_slot <= -2: the pre-cast subset run
    // ...and the plan's REVEAL OUTLETS at a position (TurnSolver::RevealOutletSlot, Martyr of Sands) --
    // twin of ApplyPlanDirect's rv_plan / rv_seen: 0 in the pre-cast pass, k >= 1 in exec_slot_hook
    // after the k-th gain-watcher cast, an unreached k in the trailing pass. False for every other deck.
    bool        exec_rv_plan            = false;   // set from the CHOSEN plan at the pre-cast pass
    int         exec_rv_seen            = 0;
    // The deferred drop's SOURCE ZONE (Plan::land_from_top, Courser of Kruphix) -- lockstep twin of
    // ApplyPlanDirect's karoo_from_top: a deferred top land is played from the top or not at all.
    bool        karoo_from_top      = false;
    int         karoo_exile_number = 0;
    // The committed plan's landfall-target POLICY (Plan::landfall_target_choice), installed BEFORE
    // its land drop and held for the rest of the phase -- lockstep with ApplyPlanDirect's
    // ScriptedLandfallTarget. Empty (nothing installed) for a plan carrying no policy.
    std::optional<ScriptedLandfallTarget> landfall_target_exec;
    // ...and its CAST-TRIGGER target policy (Plan::cast_trigger_target_choice; Ulamog), the same shape,
    // installed before its first cast -- lockstep with ApplyPlanDirect's ScriptedCastTriggerTarget.
    std::optional<ScriptedCastTriggerTarget> cast_trigger_target_exec;

    // THE POST-COMBAT TAIL (TurnSolver::SplitPostCombatTail; KeepManaProvider's main-2 deferral) -- executor twin of
    // ApplyPlanDirect's split + SimulateCombat's tail apply. Main 1: the chosen plan executes WITHOUT its deferred
    // actions, which ride the state (GameState::m2_tail) through the pre-combat bank and combat. Main 2: that tail IS
    // the phase's plan (no new solve -- the main-1 search chose it with the plan), and its breakpoints resolve by the
    // plan's own pins, numbered across head and tail (M2DeferredTail::bp_seen0: the head's bp_seen_exec at the end of
    // main 1, the tail's starting bp_seen_exec) -- lockstep with the rollout's ApplyPlanDirect wrapper.
    bool exec_split = false;
    auto split_post_combat_tail = [&]()
    {
        if (!is_pre_combat_main) { return; }
        TurnSolver::Plan head, tail;
        if (TurnSolver::SplitPostCombatTail(state, plan, head, tail))
        {
            TurnSolver::AttachPostCombatTail(state, std::move(tail));
            plan = std::move(head);
            exec_split = true;
        }
    };
    TurnSolver::Plan m2_exec_tail;
    int exec_tail_seen0 = 0;
    // Native defender choices are rebound at the actual declaration node. Keep
    // the existing tail admission stamp above, then re-solve this M2 rather than
    // replaying pins forecast before that unpinned choice. Legacy tails are unchanged.
    const bool native_replan_tail = !is_pre_combat_main && state.triad_rules_observable && state.m2_tail;
    const bool exec_tail = !native_replan_tail && !is_pre_combat_main && state.m2_tail
                        && TurnSolver::TakePostCombatTail(state, m2_exec_tail, &exec_tail_seen0);
    if (!is_pre_combat_main) { state.m2_tail.reset(); }
    // ONE-APPLIER STEP 3, item 3 (deleted with MTG_ONE_APPLIER in step 4): resolve_draw_breakpoint's RE-SOLVE as the live
    // apply's hook (TurnSolver::LiveResolveFn): at an occurrence `plan` did not resolve, the same decision the executor
    // makes -- the committed-line mirror (ExecMirrorsUnreplayedBp: the applier's own canon / EMPTY), else at depth > 0
    // SolveWithLookahead with the executor's settings (DecisionBudget(), kSiteBpResolve, the blind view's 0x4250 salt at
    // nesting 0). `real`: the real state's apply also adopts the re-solve's engine-held pins (the executor's
    // adopt_resolve_post_apply); the census copy must not touch them.
    auto live_resolve_impl = [&](GameState& s, bool pre, int site, int seen_before, TurnSolver::Plan& out, bool real)
        -> bool
    {
        const std::string tag = std::to_string(site);
        auto note = [&](const char* k) { if (onecensus::On()) { onecensus::t_lr_trace += (onecensus::t_lr_trace.empty() ? "" : "|") + tag + ":" + k; } };
        // A COMMITTED line never re-solves in the executor: a cast-armed occurrence replays its recorded segment
        // (replay_segment -- nothing when the plan recorded nothing there), and the section / acquisition fallbacks are
        // gated on !fd_plan_committed. So the applier plays its own canon / EMPTY there, as the search scored it (the
        // step 3c/3d behaviour). Step 3e smoke: hooking committed lines re-solved in ~1,900 phases where the executor
        // re-solved in 6, and moved 41 searched games (kind 4) with 3 slower (buyback gi 1, donate2hg gi 12).
        if (fd_plan_committed) { note("c"); return false; }
        const TurnSolver::BpOccurrence occ = TurnSolver::ClassifyBpOccurrence(plan, seen_before);
        if (TurnSolver::ExecMirrorsUnreplayedBp(occ, fd_plan_committed, fd_plan_verified)) { note("m"); return false; }
        // DEPTH 0 (step 3, report 5): the d0 runner's own re-solve, as resolve_draw_breakpoint makes it at depth 0 --
        // the greedy Solve (GreedySite::D0Runner: d0 has no search window, so this is the permitted greedy). Not
        // ported: the burn-only HeldDropOpensDrawContinuation land before the re-solve (Solve plays its own drop).
        if (m_lookahead_depth <= 0)
        {
            // A cast-trigger draw in a d0 post-combat tail hands the new hand to the ordinary
            // second pass. That pass plays an open land before solving again (Kozilek in
            // KeepMana). An activated tutor instead resolves inline, so its fetched spell can
            // still be cast in this main phase (Eye of Ugin).
            const bool tail_cast_draw = exec_tail && std::any_of(plan.actions.begin(), plan.actions.end(),
                [](const Action& a)
                {
                    if (a.kind != Action::Kind::CastFromHand) { return false; }
                    const CardDefinition* d = CardDatabase::Instance().Lookup(a.card_name);
                    return d != nullptr && d->params.cast_trigger_draw > 0;
                });
            if (tail_cast_draw)
            {
                note("t");
                out = TurnSolver::Plan{};
                out.land_decided = true;
                return true;
            }
            note("0");
            // NOT PORTED (report 6): the executor's end-of-main held-drop replay before this re-solve. Playing the held land
            // here (TryPlayLandKeeping / TryPlayLand on the live state, mid-apply) fixed mazesend d0 gi 1 T7's order but left
            // new payment findings in unmoved games (mazesend d0 seed 1766 T6 END-FLOAT +6 {W}, seed 1015 T5 a DOMINATED
            // Guild Summit), so the held drop stays with the second pass the d0 branch asks for.
            out = TurnSolver::Solve(s, pre, TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, m_lookahead_depth));
            return true;
        }
        note("r");
        SearchBudget bp_budget = DecisionBudget();
        turncensus::SiteTag _tcs(turncensus::kSiteBpResolve);
        std::optional<GameState> _bsv;   // the blind search's view (blindsearch; off => `s`)
        out = TurnSolver::SolveWithLookahead(blindsearch::View(s, _bsv, 0x4250ull), pre, m_lookahead_depth, m_max_turns,
                                             &bp_budget, true, m_search_post_combat, m_shared_tt);
        if (real)
        {
            if (out.discard_choice >= 0)     { m_discard_choice_pin = out.discard_choice; }
            if (out.vial_charge_choice >= 0) { m_vial_choice_pin = out.vial_charge_choice; }
            if (out.atk_dork_release >= 0)   { m_atk_release_pin = out.atk_dork_release; }
        }
        return true;
    };
    const TurnSolver::LiveResolveFn live_resolve_real =
        [&](GameState& s, bool pre, int site, int seen, TurnSolver::Plan& out) { return live_resolve_impl(s, pre, site, seen, out, true); };
    const TurnSolver::LiveResolveFn live_resolve_copy =
        [&](GameState& s, bool pre, int site, int seen, TurnSolver::Plan& out) { return live_resolve_impl(s, pre, site, seen, out, false); };
    // MTG_ONE_APPLY_CENSUS (diagnostic, default off; OneApplyCensus.h): the REAL game's chosen plan, applied on a copy
    // through the search's applier, right after it is chosen and before the executor moves anything.
    auto census_arm = [&](const char* src, bool verified)
    {
        if (!onecensus::On() || m_in_rollout || !g_real_resolution || m_shared_tt != nullptr || m_external_chooser
            || HumanPlayActive()) { return; }
        onecensus::Arm(state, plan, is_pre_combat_main, src, verified, m_lookahead_depth, m_logger, &live_resolve_copy,
                       src != nullptr && std::strcmp(src, "tail") == 0 ? exec_tail_seen0 : 0);
    };
    // MTG_ONE_APPLIER (TRANSITION LEVER, DEFAULT OFF; =1 enables). One-applier step 2: the real game's chosen plan is
    // applied by the SEARCH's applier (TurnSolver::ApplyPlan, the same call the census makes on a copy) instead of
    // this function's twin code, for every plan that reaches no continuation point. It is a transition lever, NOT a
    // tuning option: step 4 deletes it together with the twin applier below, once breakpoint plans (step 3) also go
    // through ApplyPlan. Scope = exactly the phases the census measures (real game, autonomous, no shared TT): rollouts
    // and bottoming trials keep the executor until step 4. A plan stays on the executor path when it carries a
    // breakpoint choice or a recorded continuation, a Combo Off route (the bare apply re-runs the route search where
    // the executor replays it; step 3), opens a breakpoint by PlanOpensBreakpoint, or -- the probe, because that
    // pre-apply predicate misses dig / self-return / cycling continuations (Horizon Canopy, Sprout Swarm's buyback,
    // Fluctuator) -- its apply on an isolated copy reaches a breakpoint, a dig or a cycle-chain step
    // (TurnSolver::ApplyReachesContinuation). Every verdict is written to the census record ("one") whenever the
    // census is on, so a lever-OFF census names the phases the lever would take.
    // MTG_REAL_PAY_SCRIPT's install (ManaOracle.h PlanPaymentScript; real play only): when the search's own apply of
    // this plan drops an action the board can pay for, or pays it on a dominated set of taps, the real board pays with
    // the mana oracle's realisation of the same plan. A SAFE hook: each scripted payment is used only while it fits (its
    // bill is the one asked for, its taps and float-only payment succeed); the first that does not puts the board back
    // and the engine pays that one and every later one itself. Shared by the executor's apply and MTG_ONE_APPLIER's.
    auto install_real_pay = [&](std::optional<manaoracle::RealPayScope>& scope)
    {
        if (!g_real_resolution || !RealPayScriptOn() || plan.actions.empty()) { return; }
        std::vector<manaoracle::PayOption> script;
        std::vector<int> atk_pin;
        bool atk_pin_ok = false;
        const bool want_pin = is_pre_combat_main && !m_in_rollout && RealPayAttackPinOn();
        if (!manaoracle::PlanPaymentScript(state, plan, is_pre_combat_main, script, nullptr,
                                           want_pin ? &atk_pin : nullptr, want_pin ? &atk_pin_ok : nullptr))
        { return; }
        scope.emplace(state, std::move(script));
        // DIG TRACE (MTG_REAL_PAY_ATK_TRACE, default off): the scored combat a scripted main pinned.
        static const bool s_rpat = EnvOn("MTG_REAL_PAY_ATK_TRACE");
        if (s_rpat)
        {
            std::string ls;
            for (int n : atk_pin) { ls += std::to_string(n) + " "; }
            std::fprintf(stderr, "[rp-atk] T%d pre=%d want=%d ok=%d pin=[%s]\n", state.turn_number,
                         is_pre_combat_main ? 1 : 0, want_pin ? 1 : 0, atk_pin_ok ? 1 : 0, ls.c_str());
        }
        if (atk_pin_ok) { m_script_atk_pin = std::move(atk_pin); }
    };
    static const bool s_one_applier = EnvOn("MTG_ONE_APPLIER");
    auto one_applier_verdict = [&](const char* src) -> const char*
    {
        // REPORT 8: TRIAL GAMES (RolloutWinTurnFrom: the London bottoming trials, the searched cleanup discard's trials,
        // the keep generator, the viewer's resolution samples -- m_in_rollout / !g_real_resolution / the bottoming pass's
        // shared TT) are on the applier too: a trial plays the shipped engine, so its main phases are applied the way the
        // real game's are. Still on the executor ("scope"): human play and an external (claude-play) chooser in the real
        // game (a trial ignores the external chooser, TakeTurn's use_external, and suppresses human play).
        // The external chooser's phases never reach here (TakeTurn's segment loop applies them with TurnSolver::ApplyPlan,
        // the applier, and a hand-back nulls the chooser and suppresses human play), so what "scope" still covers is an
        // AUTONOMOUS phase under MTG_HUMAN_PLAY with no chooser: scenario fixtures that set the env and script nothing.
        // MTG_ONE_APPLIER_HUMAN (TRANSITION SUB-LEVER, DEFAULT ON under the lever, =0 keeps them on the executor; report 8)
        // sends those to the applier too, which applies with its human-play semantics (ApplyPlanDirect's s_human_play).
        // Scenario gate (796 fixtures, lever ON): all pass either way; 3 human-env fixtures change outcome (still passing).
        // Deleted with MTG_ONE_APPLIER in step 4.
        static const bool s_oa_human = EnvOn("MTG_ONE_APPLIER_HUMAN", true);
        if ((m_external_chooser && !m_in_rollout) || (HumanPlayActive() && !s_oa_human)) { return "scope"; }
        // FIRST ENTRY of the phase only. A later entry (the d0 runner's second pass, the M2 fixpoint's re-entry) follows
        // an executor-applied entry; the census compares the first entry's plan, so it cannot vouch for a later one,
        // and the second pass is step 3's to replace (a lever-applied first entry never asks for one).
        {
            OneApplierPhaseKey& t_last = t_one_applier_last;
            const OneApplierPhaseKey cur{&state, static_cast<unsigned long long>(state.game_seed), state.TurnSeq(),
                                         is_pre_combat_main};
            const bool later = t_last.s == cur.s && t_last.seed == cur.seed && t_last.seq == cur.seq && t_last.pre == cur.pre;
            t_last = cur;
            // MTG_ONE_APPLIER_D0_ENTRY2 (TRANSITION SUB-LEVER, DEFAULT ON under the lever since report 8, =0 keeps the second
            // pass on the executor): the d0 runner's SECOND PASS goes to the applier too: the pass is the d0 runner's own
            // re-entry (land block, greedy Solve), so the applier applies its plan as it applies the first entry's. d0 is
            // judged by its averages, not by the census's first-entry comparison. Parked in report 7 (cyclone: the live d0
            // apply chained cycle seeds through the site-4 re-solve); with the seed fixed (cycle_chain_step under
            // LiveD0DigScope) the d0 screen is net -248 / w->l 35 / l->w 238 vs GT (lever without it: -246 / 34 / 236).
            // logs/one-applier/step3-report-8.md. Deleted with MTG_ONE_APPLIER in step 4.
            static const bool s_d0_entry2 = EnvOn("MTG_ONE_APPLIER_D0_ENTRY2", true);
            const bool d0_entry = s_d0_entry2 && m_lookahead_depth <= 0 && src != nullptr && std::strcmp(src, "d0") == 0;
            if (later && !d0_entry) { return "entry2"; }
        }
        if (observed_native) { return "observed"; }
        // STEP 3, VERIFIED LINES RESOLVE BY INDEX INSIDE THE APPLY (the Hinata mode-2 precedent: ApplyPlan on the real
        // state with breakpoints armed). A COMMITTED searched line (src "commit", depth > 0) is the line the search
        // scored through this same applier: its breakpoint occurrences resolve inside ApplyPlanDirect by the plan's own
        // choices (bp_choice / BpChoiceAt -> PickBreakpointPlan, the reader the executor's resolve_draw_breakpoint uses),
        // and a Combo Off route re-derives the route the search proved. Such a plan goes to the applier ("apply-pinned",
        // "apply-bp", "apply-combo"). A committed line with RECORDED continuations (breakpoint_actions, which the
        // executor replays verbatim by replay_recorded) goes too ("apply-rec"): ApplyPlanLive applies it in the
        // recording world the records were made in, so the apply re-makes them (the census's "recm" checks it).
        // Still on the executor: a fresh / d0 / tail plan that opens a breakpoint (the executor re-solves at an
        // unchosen occurrence with its own settings), and the probe's dig / self-return / cycling continuations.
        // ITEM 3: a FRESH searched plan (src "fresh", depth > 0) goes to the applier too ("apply-fresh-*"): the live
        // re-solve hook (live_resolve_real) decides each occurrence the plan does not resolve as the executor does.
        // Still on the executor: the post-combat tail (its numbering continues the head's), a fresh plan with
        // recorded continuations. A searched plan whose apply reaches a dig / self-return / cycling step goes to the
        // applier too ("apply-cont", step 3g; logs/one-applier/step3-report-4.md). In step 3e it moved games without
        // a slower one, but it was held back because the census did not converge: the executor reaches no breakpoint
        // in those phases (exec_bp_resolves 0 in 3,116 of 3,139) while the applier resolves a site-10 occurrence. The
        // reason is on the EXECUTOR side. On a committed line its end-of-main hand-entry route (section_fallback) is
        // gated on !fd_plan_committed, and a cast-armed occurrence replays the recorded segment, which is empty for a
        // hand entry the search's world never had (a Horn of Greed / Howling Mine draw, a cascade or Breaching
        // Dragonstorm self-bounce on a different library). Its own COMMITTED-LINE MIRROR (resolve_draw_breakpoint:
        // BpUnbranchedCanon at every untargeted occurrence) is never reached there, so it plays nothing where the
        // applier plays that mirror's canon. On a fresh plan a buyback self-return (Sprout Swarm) is no "gained" card
        // for SectionHandGainedACard (the same card number was in hand when the section opened), so the executor does
        // not re-solve where the search's applier, and the live hook, do. Neither is a rules difference, so the
        // applier (the scored policy) takes these phases.
        const bool committed_searched = m_lookahead_depth > 0 && src != nullptr && std::strcmp(src, "commit") == 0;
        const bool fresh_searched = m_lookahead_depth > 0 && src != nullptr && std::strcmp(src, "fresh") == 0;
        // DEPTH 0 (step 3, report 5): the d0 runner's plan goes to the applier when its apply reaches a dig / self-return /
        // cycling continuation ("apply-d0-cont") or is a Combo Off route ("apply-d0-combo"); the live hook re-solves each
        // unresolved occurrence with the d0 runner's greedy Solve. Needed by step 4 (the executor twin's deletion); d0 is
        // judged by its averages, not per game. NOT YET a plan that opens a breakpoint (PlanOpensBreakpoint, "bp"): at a
        // cast-armed occurrence the executor TRUNCATES the plan and re-solves with the remaining casts in hand, where the
        // applier applies the plan's remaining casts first and resolves the continuation after. They differ where the
        // greedy plan's later cast carries a choice the re-solve would make differently: the fixture
        // breaching_protege_after_dragonstorm (USER-approved cast order, d0) -- the greedy plan holds Sakashima's
        // Protege's DECLINE variant (emitted ahead of the heuristic one); the executor re-solves after Breaching
        // Dragonstorm and copies it (T6), the applier casts the uncopied Protege (T7). logs/one-applier/step3-report-5.md.
        const bool d0_runner = m_lookahead_depth <= 0 && src != nullptr && std::strcmp(src, "d0") == 0;
        // REPORT 7: a SEARCHED post-combat tail (src "tail", depth > 0) goes to the applier like a fresh plan: its
        // unresolved occurrences re-solve through the live hook as the executor's do (fd_plan_committed is false for a
        // tail), and its numbering continues the head's (ApplyPlanLive's tail_seen0 = exec_tail_seen0).
        const bool tail_searched = m_lookahead_depth > 0 && src != nullptr && std::strcmp(src, "tail") == 0;
        if (!plan.breakpoint_actions.empty())
        {
            if (!committed_searched) { return "pinned"; }
            // THE MISS RULE (item 2): the recording-world apply re-makes the committed records in all but a handful of
            // smoke phases (census "recm"); where it does not (a record the apply never reaches -- hydras gi 3's
            // targeted occurrence 1 recorded Kalonian Hydra, the apply records nothing), the executor replays them.
            // Checked on an isolated copy, with the same live re-solve hook as the real apply.
            onecensus::CopyApplyIsolation isolated;
            try
            {
                GameState scratch = state;
                std::vector<Action> replayed;
                TurnSolver::LiveResolveScope lrs(&live_resolve_copy);
                const std::string lr_saved = onecensus::t_lr_trace;
                TurnSolver::ApplyPlanLive(scratch, plan, is_pre_combat_main, &replayed);
                onecensus::t_lr_trace = lr_saved;
                // A copy apply that WINS the game needs no record it did not re-make: the live apply plays nothing after
                // a win (ApplyPlanDirect's game-over EMPTY), while the search recorded the canon it played on past the
                // win, so those trailing records can never match -- and the realised game is the same win either way.
                // REPORT 7: a miss applies with RECORD PLAYBACK (ApplyPlanLive's `playback`: each main-level occurrence
                // takes its recorded segment, as the executor's replay_segment does) instead of staying on the executor.
                if (!OpponentHasLost(scratch)
                    && onecensus::RecTreeKey(replayed) != onecensus::RecTreeKey(plan.breakpoint_actions))
                { return "apply-rec-play"; }
            }
            catch (...) { return "threw"; }
            return "apply-rec";
        }
        if (plan.bp_choice >= 0)
        {
            return committed_searched ? "apply-pinned" : fresh_searched ? "apply-fresh-pinned"
                 : tail_searched ? "apply-tail-pinned" : "pinned";
        }
        for (const Action& a : plan.actions)
        {
            if (a.kind == Action::Kind::ComboRoute)
            {
                return committed_searched ? "apply-combo" : fresh_searched ? "apply-fresh-combo"
                     : tail_searched ? "apply-tail-combo" : d0_runner ? "apply-d0-combo" : "combo";
            }
        }
        onecensus::CopyApplyIsolation isolated;
        if (TurnSolver::PlanOpensBreakpointForTest(state, plan) != 0)
        {
            return committed_searched ? "apply-bp" : fresh_searched ? "apply-fresh-bp" : tail_searched ? "apply-tail-bp"
                 : d0_runner && D0BpOnApplier() ? "apply-d0-bp" : "bp";   // d0: see d0_runner
        }
        try
        {
            GameState scratch = state;
            if (TurnSolver::ApplyReachesContinuation(scratch, plan, is_pre_combat_main))
            {
                return committed_searched || fresh_searched ? "apply-cont" : tail_searched ? "apply-tail-cont"
                     : d0_runner ? "apply-d0-cont" : "cont";   // step 3g: see above
            }
        }
        catch (...) { return "threw"; }   // the probe's own failure: the executor applies it, as before
        return "apply";
    };
    // The cast-armed occurrences a d0 "apply-d0-bp" apply resolved inline (TurnSolver::LiveD0InlineScope).
    int d0_inline_fired = 0;
    int d0_dug = 0;   // digs the live d0 apply made under LiveD0DigScope
    // The d0 land block SKIPPED an open drop on purpose (HoldFuelWhileComboing / Main1LandDropFolded; report 7): the
    // d0 land decision is the land block's, so the applier's entry must not greedy-play one (Fluctuator d0: the chain's
    // cycling lands are pings, not drops).
    bool d0_land_skipped = false;
    // True when the lever applied the plan: the caller returns at once (no second pass; Land's Edge already fired at
    // the applier's end of main, so MainPhase's fire is pinned to 0).
    auto one_apply = [&](const char* src) -> bool
    {
        if (!s_one_applier && !onecensus::On()) { return false; }
        // A trial game with the lever OFF: the census's verdict was "scope" (report 7), with no probe; keep it so.
        if (!s_one_applier && (m_in_rollout || !g_real_resolution || m_shared_tt != nullptr))
        { onecensus::NoteOneApplier(state, is_pre_combat_main, "scope"); return false; }
        const char* v = one_applier_verdict(src);
        onecensus::NoteOneApplier(state, is_pre_combat_main, v);
        if (!s_one_applier) { return false; }
        // STEP 4a (the lever's last executor verdicts, before the twin's deletion): under the lever every phase the
        // verdict still left on the executor goes to the applier too ("apply-x"): a later searched entry ("entry2"), an
        // observed-native or MTG_NC_SEARCH plan ("pinned" / "combo" / "bp" / "cont" outside the commit / fresh / tail /
        // d0 classes), a d0 post-combat tail that opens a breakpoint or reaches a continuation, and a probe that threw.
        // The verdict's reason stays only to pick the apply's mode (rec playback, the d0 scopes). What stays on the
        // executor: "scope" (MTG_ONE_APPLIER_HUMAN=0, the unreachable external chooser) and the d0 runner's "bp" while
        // MTG_ONE_APPLIER_D0_BP is off. logs/one-applier/step4-report.md.
        if (std::strncmp(v, "apply", 5) != 0)
        {
            if (std::strcmp(v, "scope") == 0) { return false; }
            if (std::strcmp(v, "bp") == 0 && m_lookahead_depth <= 0 && src != nullptr && std::strcmp(src, "d0") == 0)
            { return false; }
            v = "apply-x";
        }
        _post_apply_audit.path = "apply";
        {
            // The executor's MTG_REAL_PAY_SCRIPT install (default off), so a scripted payment is the same on both
            // paths; an abandoned script hands combat back to the heuristic, as at the executor's end of main.
            std::optional<manaoracle::RealPayScope> real_pay;
            install_real_pay(real_pay);
            ApplyLogScope bind(m_logger);   // the applier's own log lines; g_reveal_logger stays bound as today
            TurnSolver::LiveResolveScope lrs(&live_resolve_real);   // the executor's breakpoint re-solve (item 3)
            // A d0 plan that opens a breakpoint applies with the d0 executor's INLINE breakpoint (report 6).
            std::optional<TurnSolver::LiveD0InlineScope> d0_inline;
            if (std::strcmp(v, "apply-d0-bp") == 0) { d0_inline.emplace(); }
            // The d0 runner's DIG SHAPE (report 7, TurnSolver::LiveD0DigScope): dig without a per-draw re-solve and ask for
            // the second pass, as the d0 executor's reactive dig does. d0 screen: fluctuator d0 +154 -> +61 (slower 154 -> 72),
            // all d0 net -123 -> -233, w->l unchanged (44).
            std::optional<TurnSolver::LiveD0DigScope> d0_dig;
            if (src != nullptr && std::strcmp(src, "d0") == 0) { d0_dig.emplace(); }
            // A d0 drop the land block HELD (LandDropAfterDrawEngine / LandDropAfterHandLandTutor / GreedyLandDropsHeld) is
            // a deliberate defer: without land_decided the applier's entry falls back to the greedy land play and spends the
            // drop the executor holds for the draw (th d0 gi 0 T3: Temple of Epiphany before Treasure Hunt, where the
            // executor plays the revealed Reliquary Tower after it). The held drop is then played as the executor plays it
            // (the live hook's replay / the second pass).
            if (src != nullptr && std::strcmp(src, "d0") == 0
                && (m_tutor_deferred_drop || m_draw_deferred_drop || d0_land_skipped) && !plan.land_decided)
            { plan.land_decided = true; plan.land_to_play.clear(); }
            // THE d0 RUNNER IS THE PLAYOUT POLICY (report 7): its plan is the permitted depth-0 greedy, so the applier runs
            // the provider's playout dig for it as it does for the horizon leaf (legacy_dig_ok): CyclesAreSearched decks
            // (Cyclone, Treefolk) say SelectDigSource / ShouldConsiderDig are "the horizon leaf, the d0 runner" policy,
            // and the executor's reactive dig (UseSurplusLandAbilities) runs it at d0.
            // d0 screen (report 7): cyclone d0 +41 -> +0 (w->l 101 -> 11), treefolk +5 -> +2.
            if (src != nullptr && std::strcmp(src, "d0") == 0) { plan.horizon_leaf = true; }
            TurnSolver::ApplyPlanLive(state, plan, is_pre_combat_main, nullptr, std::strcmp(v, "apply-rec-play") == 0,
                                      src != nullptr && std::strcmp(src, "tail") == 0 ? exec_tail_seen0 : 0);
            if (d0_inline) { d0_inline_fired = TurnSolver::LiveD0InlineFired(); }
            if (d0_dig) { d0_dug = TurnSolver::LiveD0Dug(); }
            if (!m_script_atk_pin.empty() && (!real_pay || real_pay->h.abandoned)) { m_script_atk_pin.clear(); }
        }
        m_le_fire_pin = 0;
        ReturnStagedFromHand(state);   // the end-of-TakeTurn restore (ApplyPlanDirect leaves staged cards in hand)
        return true;
    };
    if (exec_tail)
    {
        plan = std::move(m2_exec_tail);
        census_arm("tail", false);
        const std::vector<int> tail_hand_before = m_lookahead_depth <= 0
            ? TurnSolver::HandCardNumbers(state) : std::vector<int>{};
        if (one_apply("tail"))
        {
            // A d0 tail can draw during its apply. The executor asks for another pass in this
            // main phase so its land block can use the new hand (KeepMana's Kozilek draw).
            // Full-depth tails resolve their continuations inside the applier.
            return m_lookahead_depth <= 0 && !OpponentHasLost(state) && !SelfHasLost(state)
                && TurnSolver::HandGainedACard(tail_hand_before, state);
        }
        if (plan.cast_trigger_target_choice >= 0)
        { cast_trigger_target_exec.emplace(plan.cast_trigger_target_choice, state.TurnSeq(), state.cast_target_trigger_ordinal); }
    }

    if (play_this_phase && !exec_tail)
    {
        // The land drop is searched (folded into SolveWithLookahead) ONLY for the
        // depth>0 first main. Every other case keeps the pre-fold greedy land play:
        //   - depth 0 (fast greedy runner): the search needs a rollout, so depth 0
        //     uses the 4-pass heuristic plus the providers' defer hooks
        //     (LandDropAfterDrawEngine, LandDropAfterHandLandTutor);
        //   - the second main at any depth: a land may still be playable post-combat
        //     (e.g. one revealed by Light Up the Stage), played greedily as before.
        // Main2DropEnabled (MTG_MAIN2_DROP, EngineFlags.h): the depth>0 SECOND main is now
        // searched-land too -- EnumeratePlansWithLand folds the still-open drop post-combat,
        // so the executor follows the plan's land exactly like the first main (the greedy
        // suppression note below remains true for the flag-off world it describes).
        const bool fold_land = observed_native.has_value() || (m_lookahead_depth > 0
                                && (is_pre_combat_main || Main2DropEnabled() || ProviderMain2Only(state)
                                    || (state.deck_has_cant_lose_lock
                                        && ResolveProvider(state).Main1LandDropFolded(state))
                                    // Reconsider mode (MTG_M2_RECONSIDER): m2 land handling is
                                    // plan-driven -- the solver's M2DropLive opens the land
                                    // dimension per-state and the executor follows the plan's
                                    // land exactly; the depth>0 greedy m2 fallback stays
                                    // suppressed (gi=141 lockstep), same as flag-off today.
                                    || M2ReconsiderEnabled()));

        if (!fold_land)
        {
            if ((is_pre_combat_main || ProviderMain2Only(state)) && ap_ref.lands_played_this_turn == 0)
            {
                // The deck's "hold the drop for the draw" rule (DecisionProvider::
                // LandDropAfterDrawEngine): TreasureHuntProvider defers the drop to the second
                // TakeTurn pass when Treasure Hunt is castable without it and no Reliquary Tower /
                // Land's Edge is out, so a land TH reveals can be the drop. A deck rule, so it lives
                // in the deck's provider (moved out of this block 2026-10-14, USER); base false.
                // m_draw_deferred_drop arms the post-cast replay for a main that then casts no draw
                // engine (MTG_DRAW_HELD_DROP_REPLAY).
                bool defer_land = ResolveProvider(state).LandDropAfterDrawEngine(
                    state, state.active_player_index);
                m_draw_deferred_drop = defer_land;
                // "Sylvan Scrying before the land drop" (USER, Creature Giving review
                // 2026-08-19): the ONE cast allowed to precede the drop -- it fetches a land
                // to hand (another Forbidden Orchard), so deferring lets the fetched land BE
                // the drop, played right after this main's casts (NOT the second-main pass:
                // a uses_second_main=no deck never runs one, and the first CG arm measured
                // the drop simply LOST, d0 +0.32). Provider-gated (payable-from-board-mana
                // fallback lives in the hook); default false -> byte-identical elsewhere.
                if (!defer_land
                    && ResolveProvider(state).LandDropAfterHandLandTutor(
                           state, state.active_player_index))
                { defer_land = true; m_tutor_deferred_drop = true; }
                // HoldFuelWhileComboing, greedy LAND-DROP site (its third site, own lever per
                // the two-sites law). Once the chain is live, a drawn cycling land in hand is a
                // PING (the dig loop below cycles it and chains through what it draws); played
                // as the drop it is nothing (smoke d0 gi803: T6-T8 each played a cycler for a
                // 2-power attack while a 40-card library of pings sat unreached -> loss vs GT's
                // T7 win). A full SKIP, not a defer -- the second-main pass would just play it.
                // The provider's guards (no Stinger deployed yet / no enabler / library cannot
                // close) are exactly the user's exceptions, so the drop plays normally there.
                if (!defer_land
                    && !(state.deck_has_cant_lose_lock
                         && ResolveProvider(state).Main1LandDropFolded(state))
                    && !(GreedyHoldLandEnabled()
                         && ResolveProvider(state).HoldFuelWhileComboing(
                                state, state.active_player_index)))
                {
                    // Maze's End P5d (DecisionProvider::GreedyLandDropsHeld): a drop held open for the land the
                    // plan will return to hand (Maze's End's fetch, then its replay). The plan is solved AFTER this
                    // drop, so the held drop rides the tutor-deferred replay below: played after the casts if
                    // nothing (the replay's hand-entry continuation) used it. 0 for every other deck.
                    const int hold = HumanPlayActive() ? 0
                        : ResolveProvider(state).GreedyLandDropsHeld(state, state.active_player_index, nullptr);
                    if (hold > 0) { TryPlayLandKeeping(state, hold); m_tutor_deferred_drop = true; }
                    else          { TryPlayLand(state); }
                }
                else if (!defer_land) { d0_land_skipped = true; }
            }
            else
            {
                // Second main: play a land if a drop still remains.
                //
                // ONLY at depth 0. At depth>0 the SEARCH owns every land decision: the
                // pre-combat main folds the land into the search (incl. a deliberate
                // DEFER), and any land revealed mid-turn (Light Up the Stage / Treasure
                // Hunt) is replayed from the committed line's recorded breakpoint actions
                // (replay_recorded). The search's second main never plays a land
                // (FSLineTail enumerates via EnumeratePlans, no land fold), so an
                // autonomous greedy land here OVERRIDES the search's deliberate deferral
                // and diverges from the committed line: gi=141 (d5 s2002, seed 2143) the
                // executor played a deferred fetchland a turn early, fetching Overgrown
                // Tomb OUT of the library while the committed line kept it to draw -- the
                // in-window rollout/executor divergence that made the search "verify" an
                // uncastable Plague Drone line (predicted T5, realised T7). Suppressing it
                // keeps the executor in lockstep with the committed line. Opt-out restores
                // the old greedy behaviour for A/B (MTG_LEGACY_2ND_MAIN_LAND).
                static const bool s_legacy_2nd_main_land =
                    EnvOn("MTG_LEGACY_2ND_MAIN_LAND");
                // Same hold-fuel land-drop gate as the first main: while the chain is live the
                // land is next turn's ping, not a drop (the rule is unconditional -- "don't
                // play any fuel once you are going off").
                if ((m_lookahead_depth == 0 || s_legacy_2nd_main_land)
                    && !(GreedyHoldLandEnabled()
                         && ResolveProvider(state).HoldFuelWhileComboing(
                                state, state.active_player_index)))
                { TryPlayLand(state); }
            }
        }

        if (m_lookahead_depth > 0)
        {
            // Lookahead. When fold_land is set the land drop is FOLDED INTO the search:
            // SolveWithLookahead enumerates each (land choice x spell subset) plus a
            // defer option and searches them together, and the same fold runs in its
            // rollout, so the land decision is modelled identically in the real game
            // and the rollout. We then play the chosen land before executing spells.
            // m_shared_tt is non-null only during the bottoming loop (BottomCards), so
            // every TakeTurn of that loop's rollouts shares one table; nullptr in normal
            // play, where SolveWithLookahead keeps its own per-decision table as before.
            SearchBudget budget = DecisionBudget();
            // MTG_DECISION_PROGRESS: wall clock for THIS decision. Taken here, read beside
            // PROF_RECORD_DECISION below, so it brackets exactly the SolveWithLookahead call.
            const std::chrono::steady_clock::time_point dp_t0 =
                s_decision_progress ? std::chrono::steady_clock::now()
                                    : std::chrono::steady_clock::time_point{};
            const long long dp_work0 = s_decision_progress ? gamework::t_used : 0;
            int committed_win       = m_max_turns + 1;
            int committed_sub_depth = 0;
            // EXPERIMENTAL (MTG_HONEST_PLAY, default off): run the search's forward model
            // DRAW-DECOUPLED -- each rollout turn plans against a reshuffled unseen library and
            // resolves against the true order (see g_honest_teacher). A cheap 1-sample proxy for
            // the reshuffle-averaged NON-clairvoyant policy (the untested goal-#1 lever). Byte-
            // identical when unset. Kept as an instrument, not a shipped play mode.
            static const bool s_honest_play = EnvOn("MTG_HONEST_PLAY");
            HonestTeacherGuard _htp(s_honest_play);
            // EXPERIMENTAL (MTG_NC_SEARCH, default off): the non-clairvoyant CEILING policy --
            // reshuffle-averaged search (each real decision ranks plans by K-reshuffle-averaged
            // honest depth-D win turn; execute the best against the true library, re-decide next
            // turn, no committed line). MTG_NC_K / MTG_NC_DEPTH tune the averaging / lookahead
            // (depth 0 = greedy non-clairvoyant). Byte-identical when unset. See
            // TurnSolver::ReshuffleAvgChoosePlan and learned-d0-policy.md.
            const bool s_nc_search = NcSearchOn();
            static const int  s_nc_k     = []{ const char* e = std::getenv("MTG_NC_K");
                                               return (e && *e) ? std::atoi(e) : 8; }();
            static const int  s_nc_depth = []{ const char* e = std::getenv("MTG_NC_DEPTH");
                                               return (e && *e) ? std::atoi(e) : 2; }();
            if (observed_native)
            {
                plan = *observed_native->original_plan;
                if (!plan.land_decided) { plan.land_decided = true; plan.land_to_play.clear(); }
                // The test seam may install one legacy placeholder; production owns no such queue.
                if (!m_committed_line.empty()) { m_committed_line.pop_front(); }
                fd_plan_committed = false;
                fd_plan_verified = false;
                if (NonconvTraceSeedMatches(state.game_seed))
                { std::fprintf(stderr, "[observed-suffix] POP index=%zu round=%d seq=%d pre=%d verified=0 %s\n",
                    observed_native->index, state.turn_number, state.TurnSeq(), is_pre_combat_main ? 1 : 0,
                    FdPlanText(plan).c_str()); }
            }
            else if (s_nc_search)
            {
                // Both mains use the reshuffle-averaged non-clairvoyant search -- NO greedy play on
                // a searched turn (the executed second main is searched, not Solve'd).
                plan = onecensus::Timed([&] { return TurnSolver::ReshuffleAvgChoosePlan(state, s_nc_k, s_nc_depth,
                                                          m_max_turns, m_search_post_combat,
                                                          is_pre_combat_main); });
            }
            else if (s_full_depth)
            {
                // Full-depth commit-the-line path: searches up to m_lookahead_depth
                // complete turns (no reduced rollout / greedy second main) via iterative
                // deepening under `budget`'s start gate, and REPLAYS the committed line
                // phase by phase, so the realised win equals the searched win. The whole
                // line is computed once at a pre-combat main when exhausted; each phase
                // then pops its plan. No non-convergence accounting yet (committed_win
                // left unset).
                if (is_pre_combat_main && m_committed_line.empty())
                {
                    // m_shared_tt is non-null only during the bottoming loop, where
                    // the shared table lets sibling FullSearchLine calls reuse each
                    // other's tail rollouts; otherwise FullSearchLine owns a per-call
                    // table. Either way the greedy tail leaves are now memoized — the
                    // deep search no longer re-rolls identical leaf states. Lossless:
                    // SimulateToEnd is a pure function of its key.
                    // Hybrid value-leaf: run the cheap value-leaf, and escalate an UNVERIFIED line committed
                    // below the trust depth to the heuristic (see FullSearchLineHybrid). The escalate-below
                    // depth is, in priority order: the MTG_VALUE_MIN_DEPTH env override (experiments; 0 =>
                    // pure value-leaf, no escalation), else the deck's per-model value_trust_depth (knights/
                    // slivers = 5, where their leaf matches the heuristic -- verified-win-dominated), else
                    // m_lookahead_depth+1 (escalate at ANY committed depth up to the user depth: the raw leaf
                    // is weak everywhere below convergence, so default to fixing it whenever affordable).
                    // Inert unless a value model is attached (UseValueModel + <deck>.value.json).
                    // See TurnSolver / learned-d0-policy.md.
                    static const int s_vmd_env = []{ const char* e = std::getenv("MTG_VALUE_MIN_DEPTH");
                                                     return (e && *e) ? std::atoi(e) : -1; }();
                    // Per-job override (see ValueArm.h) so a pooled batch can carry both arms; -2 =
                    // unset => the env static, i.e. byte-identical off the batch path.
                    const int s_vmd_override = (valuearm::t_arm.value_min_depth >= -1)
                                             ? valuearm::t_arm.value_min_depth : s_vmd_env;
                    const int escalate_below =
                        (s_vmd_override >= 0)             ? s_vmd_override
                      : (m_profile.value_trust_depth > 0) ? m_profile.value_trust_depth
                                                          : m_lookahead_depth + 1;
                    int searched_depth = m_lookahead_depth;
                    // Leaf-cache source (MTG_LEAF_CACHE): the game-persistent rollout cache on the real
                    // top-level path (never in a rollout PlayOut or the bottoming loop). nullptr (flag off)
                    // => per-call local_table, byte-identical. See m_leaf_cache.
                    TranspositionTable* fd_tt =
                        (m_leaf_cache_enabled && !m_in_rollout && m_shared_tt == nullptr)
                            ? &m_leaf_cache : m_shared_tt;
                    // The value_play play-levers (budget renewal + beam) were tuned for the block's OWN search
                    // (its target_depth). They apply only when this search IS that one -- i.e. the resolved depth
                    // equals target_depth. In real play the block LOCKS the depth to target_depth so this always
                    // holds; only a harness case that pins a different depth (d3/d0 sanity, via
                    // --ignore-play-profile) runs the block's model at an off-policy depth, and there the levers
                    // must NOT fire (they'd over-prune a shallow search / change an off-production sanity result).
                    const bool vp_here = m_profile.value_play.drives()
                                      && m_lookahead_depth == m_profile.value_play.target_depth;
                    // The escalation BEAM: the deck's beam_width AT ITS PLAY DEPTH only (vp_here), so a deck at any
                    // play depth can carry one (play_setting_stage.py admits it) and no other depth runs it. Off-policy
                    // a driving block passes 0 (FullSearchLineHybrid's depth-3 static regime reads that); no block
                    // passes -1 => no beam. (The escalation's budget is no longer a block lever: a fresh 0.5 x
                    // budget_ms at every depth, USER 2026-10-21.)
                    const int vp_beam_width = vp_here ? m_profile.value_play.beam_width
                                            : m_profile.value_play.drives() ? 0 : -1;
                    // Per-decision reset for the fd-oracle's leaf-estimate diagnostic (no-op unless
                    // MTG_FD_ORACLE, which is the only thing that writes it).
                    if (s_fd_oracle) { TurnSolver::ResetLeafEstimate(); }
                    // Per-deck search-leaf fidelity (profile `search_leaf_depth`; -1 = engine
                    // default => byte-identical). Scoped to this decision; nested rollouts on this
                    // thread inherit it, which is the point -- the leaf IS the rollout.
                    TurnSolver::SearchLeafDepthScope _sld(m_profile.search_leaf_depth,
                                                          m_profile.search_leaf_first_turn_depth);
                    // Per-deck search shape (sidecar value_play.ladder / .leaf, see ValuePlay): scoped to
                    // this decision so a pooled batch's next deck on this thread starts clean.
                    DeckShapeScope _shape(m_profile);   // the deck's search shape for this decision (file scope, above TakeTurn)
                    const unsigned long long proof_trunc0 = TurnSolver::TruncEvents();
                    std::optional<GameState> _bsv;   // the blind search's view (blindsearch; off => `state`)
                    TurnSolver::SearchLine line = TurnSolver::FullSearchLineHybrid(
                        blindsearch::View(state, _bsv, is_pre_combat_main ? 0x46531ull : 0x46532ull),
                        m_lookahead_depth, m_max_turns, m_search_post_combat,
                        fd_tt, &budget, &searched_depth, escalate_below, m_budget_ms,
                        m_profile.value_no_fallback, m_profile.value_fallback_take_at,
                        // Per-deck escalation beam at the deck's play depth only (vp_beam_width). beam_leafdepth
                        // protects the top plies (the committed play).
                        vp_beam_width,
                        vp_here ? m_profile.value_play.beam_leafdepth : 2,
                        // Per-deck single-depth escalation cap; on-policy only (vp_here) -- the predicted-
                        // affordable single pass was tuned/measured at the deck's own depth. 0 => use env / off.
                        vp_here ? m_profile.value_play.escalation_cap : 0,
                        // Per-deck FROZEN cost-per-leaf R for the predicted walk (determinism). <=0 => 120 prior.
                        vp_here ? m_profile.value_play.escalation_r : -1.0,
                        /*allow_chain_tape=*/!m_in_rollout);

                    // Oracle: track the EARLIEST win the search actually FOUND this game --
                    // i.e. a win VERIFIED inside the searched horizon (win_turn within
                    // turn + searched_depth - 1), the SAME condition that decides to commit
                    // the whole line (verified_win, below). A beyond-horizon leaf ESTIMATE is
                    // NOT a win the search found: it is never committed (the line is truncated
                    // to this turn), so a realised game that comes in later than an optimistic
                    // estimate is not a commit-the-line divergence -- it is just the leaf
                    // estimator being optimistic, which the engine correctly declines to trust.
                    // Gating on the verified horizon makes the oracle flag ONLY genuine
                    // "committed a verified win, did not realise it" divergences (rollout vs
                    // real execution), never leaf-estimate optimism (a budget/search-depth
                    // matter, measured elsewhere). The realised win is compared at game end
                    // (OnGameEnd) -- NOT per recompute, because a pre-combat recompute happens
                    // before that turn's combat and so can't see a win that arrives via combat.
                    const bool fd_verified =
                        line.win_turn <= state.turn_number + searched_depth - 1;
                    if (s_fd_oracle && !m_in_rollout && fd_verified
                        && line.win_turn < m_fd_best_win)
                    {
                        m_fd_best_win  = line.win_turn;
                        m_fd_best_turn = state.turn_number;
                        // Was this "verified" win SIMULATED, or merely PREDICTED by the value leaf?
                        // fd_verified only asks whether the win turn falls inside the searched horizon.
                        // That was a sound proxy while the leaf was SimulateToEnd (a real rollout to game
                        // end); the learned value leaf returns a bare estimate, and one landing INSIDE
                        // the horizon is indistinguishable here -- SearchLine carries a win_turn and
                        // nothing else. Record whether the committed win turn is exactly the leaf's best
                        // guess, so a flagged divergence can say which of the two it was.
                        m_fd_best_leafest = TurnSolver::MinLeafEstimate();
                    }

                    // Commit-only-verified: keep the WHOLE line only when it reaches a
                    // win VERIFIED inside the SEARCHED horizon (win turn within turn +
                    // searched_depth - 1, found by real simulation, not the greedy tail).
                    // searched_depth is the depth FullSearchLine actually reached -- the
                    // budget start gate can commit a pass shallower than m_lookahead_depth,
                    // so using the nominal depth here would misjudge a shallow greedy-tail
                    // estimate as verified and lock in an unverified line (turning a
                    // baseline win into a loss). When the win is only an estimate beyond
                    // the searched horizon, commit just THIS turn and re-search next turn,
                    // like baseline's per-turn re-deciding. (We still RANK this turn's play
                    // with the search; we just don't commit future turns on an estimate.)
                    // EXPERIMENT (env-gated, default off => byte-identical): always
                    // re-search every turn -- commit only THIS turn's phases and recompute
                    // from the realised state next turn, even when a win is verified in
                    // horizon. This is per-turn re-deciding driven by the full-depth search
                    // (search-primary): it lets the line adapt to each draw, recovering the
                    // gi252-class lines commit-the-line locks a turn slower. Perf cost = a
                    // FullSearchLine every turn instead of once per committed line.
                    // PROVEN NO-WIN -> FINISH (see GameState::proven_no_win). The search is a PROOF only
                    // when it FULLY FINISHED with no line pruned (USER):
                    //  * an UNLIMITED decision budget -- several budget-gated prunes fire on Remaining()
                    //    before the budget is exhausted and bump no counter (the twin-reuse gate, the
                    //    group-wave tranche bound, the m2-fix continuation skip), so under a budget "no
                    //    truncation event" is NOT completeness. Extending this to budgeted play first needs
                    //    every such site to report itself: docs/design/proven-no-win-finish.md;
                    //  * NOT gated on the truncation counter / order-free memo end (USER 2026-10-03: "No
                    //    win found by search in d8 b0 means we should be done"). At an unlimited budget the
                    //    only events left are the search's own design prunes (condemnation, group-wave
                    //    drops) -- the same search whose WINS we commit, so its no-win is equally final;
                    //  * every turn through max_turns inside the searched horizon. A rung that deep never
                    //    reaches a leaf (FSLineWin refuses turn > max_turns first), so neither a rollout nor
                    //    a value estimate enters it -- and the hybrid never ESCALATES it (TurnSolver EXHAUSTIVE
                    //    COMMIT), so the lossy escalation beam cannot touch it either.
                    // Not under a human / claude chooser: those sessions play on.
                    {
                        if (budget.Unlimited() && !m_external_chooser
                            && line.win_turn > m_max_turns
                            && state.turn_number + searched_depth - 1 >= m_max_turns)
                        {
                            state.proven_no_win = true;
                            if (s_fd_trace)
                            { std::fprintf(stderr, "[fd] T%d PROVEN NO-WIN through T%d -- finishing "
                                           "(truncated=%d trunc_events=%llu)\n",
                                           state.turn_number, m_max_turns, line.truncated ? 1 : 0,
                                           TurnSolver::TruncEvents() - proof_trunc0); }
                        }
                        else if (s_fd_trace && line.win_turn > m_max_turns)
                        {
                            std::fprintf(stderr, "[fd] T%d no-win NOT proven: unlimited=%d chooser=%d "
                                         "truncated=%d trunc_events=%llu reach=T%d (searched_depth=%d)\n",
                                         state.turn_number, budget.Unlimited() ? 1 : 0,
                                         m_external_chooser ? 1 : 0,
                                         line.truncated ? 1 : 0, TurnSolver::TruncEvents() - proof_trunc0,
                                         state.turn_number + searched_depth - 1, searched_depth);
                        }
                    }
                    static const bool s_fd_always_research =
                        EnvOn("MTG_FD_ALWAYS_RESEARCH");
                    const bool p18_noreplay = TurnSolver::TakeNoReplay();   // P18i _pllr (screen only)
                    const bool verified_win =
                        !s_fd_always_research && !blindsearch::NoReplay() && !p18_noreplay
                        && line.win_turn <= state.turn_number + searched_depth - 1;
                    if (s_fd_trace)
                    {
                        std::fprintf(stderr, "[fd] T%d line win=%d searched_depth=%d verified=%d phases=%zu used=%lld\n",
                                     state.turn_number, line.win_turn, searched_depth, verified_win ? 1 : 0,
                                     line.phases.size(), budget.Used());
                        for (const TurnSolver::PhasePlan& pp : line.phases)
                        { std::fprintf(stderr, "[fd]   phase pre=%d %s\n", pp.is_pre_combat ? 1 : 0, FdPlanText(pp.plan).c_str()); }
                    }
                    if (!verified_win && !line.phases.empty())
                    {
                        // Keep the current turn only: its pre-combat phase plus any
                        // immediate second main (everything before the next pre-combat).
                        // BLIND SEARCH: only THIS phase (a later main was planned on a sampled library).
                        size_t keep = 1;
                        while (!blindsearch::NoReplay() && keep < line.phases.size()
                               && !line.phases[keep].is_pre_combat) { ++keep; }
                        line.phases.resize(keep);
                    }

                    if (!line.phases.empty()) { ClearObservedContinuation(); }
                    for (TurnSolver::PhasePlan pp : line.phases)
                    {
                        pp.verified = verified_win;
                        m_committed_line.push_back(pp);
                    }
                }

                if (!m_committed_line.empty()
                    && m_committed_line.front().is_pre_combat == is_pre_combat_main)
                {
                    plan = m_committed_line.front().plan;
                    if (observed_native)
                    {
                        // Preserve the original root scopes. Legacy breakpoint_actions
                        // can contain future casts that were absent when scoring paid root.
                        plan = *observed_native->original_plan;
                        if (!plan.land_decided)
                        {
                            // Passive capture admitted only a declined implicit drop.
                            // Keep that observed decision explicit without attaching
                            // future breakpoint casts to the root payer's action list.
                            plan.land_decided = true;
                            plan.land_to_play.clear();
                        }
                    }
                    fd_plan_verified = m_committed_line.front().verified;
                    m_committed_line.pop_front();
                    fd_plan_committed = !observed_native.has_value();
                    if (observed_native) { fd_plan_verified = false; }
                    if (s_fd_trace)
                    { std::fprintf(stderr, "[fd] T%d pre=%d POP committed %s (left %zu)\n", state.turn_number,
                                   is_pre_combat_main ? 1 : 0, FdPlanText(plan).c_str(), m_committed_line.size()); }
                }
                else
                {
                    // No committed play for this phase: the search verified no win in
                    // horizon (even the greedy tail found none), so there is no line to
                    // commit. Rank this turn with the SAME full lookahead baseline uses
                    // -- on a FRESH budget so it is exactly the baseline decision -- not
                    // the static depth-0 Solve, which under-develops multi-turn combo
                    // setups: on a Treasure Hunt game (gi=129) static Solve idled ~10
                    // turns and won at 15 where the lookahead develops and wins at 6.
                    // This makes full-depth a strict superset of baseline -- it plays the
                    // baseline turn whenever it has no verified win to commit -- so it can
                    // never be worse than baseline when no win is in sight. Re-searches
                    // next turn; once a win enters the horizon the verified line is
                    // committed as usual. This plan carries no recorded breakpoint, so a
                    // draw engine in it re-solves (below).
                    if (state.proven_no_win)
                    {
                        // Nothing to play for: the game ends after this turn (GameState::proven_no_win).
                        plan = TurnSolver::Plan{};
                        ClearObservedContinuation();
                    }
                    else
                    {
                    if (s_fd_trace)
                    { std::fprintf(stderr, "[fd] T%d pre=%d FALLBACK lookahead\n", state.turn_number, is_pre_combat_main ? 1 : 0); }
                    SearchBudget fallback_budget = DecisionBudget();
                    std::optional<GameState> _bsv;   // the blind search's view (blindsearch; off => `state`)
                    // Initial capture integration is confined to real Coin-route play.
                    // It has no consumer: endpoint/checkpoint parity is still required.
                    const bool observe_suffix = !m_in_rollout && m_shared_tt == nullptr
                        && !m_external_chooser && !HumanPlayActive() && !blindsearch::On()
                        && !NcSearchOn() && !g_honest_teacher && ResolveProvider(state).CoinRouteEnabled();
                    TurnSolver::ObservedContinuation observed;
                    plan = onecensus::Timed([&] { return TurnSolver::SolveWithLookahead(blindsearch::View(state, _bsv, is_pre_combat_main ? 0x4C41ull : 0x4C42ull),
                                                          is_pre_combat_main,
                                                          m_lookahead_depth, m_max_turns,
                                                          &fallback_budget, true,
                                                          m_search_post_combat, m_shared_tt,
                                                          &committed_win, &committed_sub_depth,
                                                          observe_suffix ? &observed : nullptr); });
                    // Even an empty/scalar-only result replaces this selection's payload.
                    ClearObservedContinuation();
                    m_pending_observed = std::move(observed);
                    if (NonconvTraceSeedMatches(state.game_seed))
                    {
                        std::fprintf(stderr, "[observed-suffix] selected round=%d seq=%d pre=%d complete=%d win=%d phases=%zu\n",
                                     state.turn_number, state.TurnSeq(), is_pre_combat_main ? 1 : 0,
                                     m_pending_observed.Complete() ? 1 : 0, m_pending_observed.win_turn,
                                     m_pending_observed.phases.size());
                        for (const auto& phase : m_pending_observed.phases)
                        {
                            std::fprintf(stderr, "[observed-suffix]   index=%zu round=%d seq=%d pre=%d verified=%d %s\n",
                                         phase.index, phase.entry->turn_number, phase.entry->TurnSeq(),
                                         phase.phase.is_pre_combat ? 1 : 0, phase.phase.verified ? 1 : 0,
                                         FdPlanText(phase.phase.plan).c_str());
                            std::fprintf(stderr, "[observed-suffix]   events=%zu limits=%u closed=%d\n",
                                         phase.breakpoint_events.size(), phase.breakpoint_closure_limits,
                                         phase.all_bp_events_closed ? 1 : 0);
                            for (const auto& event : phase.breakpoint_events)
                            {
                                auto indices = [](const std::vector<std::size_t>& path)
                                {
                                    std::string out;
                                    for (std::size_t i : path) { out += (out.empty() ? "" : "/") + std::to_string(i); }
                                    return out.empty() ? std::string("root") : out;
                                };
                                std::fprintf(stderr, "[observed-suffix]     origin=%d site=%d occurrence=%zu site_occ=%zu "
                                             "seen=%d ordinal=%d class=%d eligible=%d by_plan=%d path=%s sink=%d:%s "
                                             "range=%zu:%zu returned=%d closed=%d\n",
                                             static_cast<int>(event.origin), event.site, event.occurrence, event.site_occurrence,
                                             event.seen_before, event.main_ordinal, event.class_on ? 1 : 0,
                                             event.eligible ? 1 : 0, event.resolved_by_plan ? 1 : 0,
                                             indices(event.path).c_str(), event.has_record_sink ? 1 : 0,
                                             indices(event.record_path).c_str(), event.action_begin, event.action_end,
                                             event.decision_returned ? 1 : 0, event.closed ? 1 : 0);
                            }
                        }
                    }
                    }
                }
            }
            else
            {
                std::optional<GameState> _bsv;   // the blind search's view (blindsearch; off => `state`)
                plan = onecensus::Timed([&] { return TurnSolver::SolveWithLookahead(blindsearch::View(state, _bsv, is_pre_combat_main ? 0x4C47ull : 0x4C48ull),
                                                      is_pre_combat_main,
                                                      m_lookahead_depth, m_max_turns,
                                                      &budget, true, m_search_post_combat,
                                                      m_shared_tt,
                                                      &committed_win, &committed_sub_depth); });
            }
            {   // MTG_EXEC_TAP_TRACE: the REAL state right after the solve (diagnosis only)
                static const bool s_tr = EnvOn("MTG_EXEC_TAP_TRACE");
                if (s_tr)
                {
                    const ManaPool& f = state.floating_mana;
                    std::string own;
                    for (const Permanent& p : state.battlefield)
                    { if (p.controller_index == state.active_player_index) { own += " " + p.card.m_name.str() + (p.tapped ? "(T)" : ""); } }
                    std::fprintf(stderr, "[exec-tap] T%d after-solve pre=%d float{w%d u%d b%d r%d g%d c%d *%d} own:%s\n",
                                 state.turn_number, is_pre_combat_main ? 1 : 0, f.white, f.blue, f.black,
                                 f.red, f.green, f.colorless, f.wild, own.c_str());
                }
            }
            {   // MTG_HEAP_LEAK_TRACE (diagnostic only, Maze's End F5): a SEARCHED plan holding Heap Gate's Treasure
                // although MTG_MAZE_HEAP_STRICT takes every Treasure plan off the menu. Does the plain menu at this
                // state still hold one?
                static const bool s_hl = EnvOn("MTG_HEAP_LEAK_TRACE");
                if (s_hl && !m_in_rollout && g_real_resolution)
                {
                    auto has_t = [](const std::vector<Action>& v)
                    {
                        for (const Action& a : v)
                        { if (a.kind == Action::Kind::ActivatePermAbility
                              && a.ability_mode == Action::AbilityMode::TapTreasure) { return true; } }
                        return false;
                    };
                    if (has_t(plan.actions))
                    {
                        const std::vector<TurnSolver::Plan> menu = TurnSolver::EnumerateMainPlans(state, is_pre_combat_main);
                        int with_t = 0;
                        for (const TurnSolver::Plan& p : menu) { with_t += has_t(p.actions) ? 1 : 0; }
                        std::string txt;
                        for (const Action& a : plan.actions) { txt += " " + a.card_name.str(); }
                        std::fprintf(stderr, "[heap-leak] T%d pre=%d committed=%d menu=%zu menu_with_t=%d land=%s plan:%s\n",
                                     state.turn_number, is_pre_combat_main ? 1 : 0, fd_plan_committed ? 1 : 0,
                                     menu.size(), with_t, plan.land_to_play.c_str(), txt.c_str());
                    }
                }
            }
            PROF_ADD_NODES(budget.Used());
            PROF_RECORD_DECISION(state.turn_number, is_pre_combat_main, budget.Used());
            if (s_decision_progress)
            {
                // `work` is gamework's per-GAME accumulator, which runs even when the meter is
                // disarmed (limit 0) -- see GameWorkMeter.h -- so it is readable on the unbounded
                // label path where budget.Used() is the only other signal. Both are printed:
                // `units` is this decision's search charge, `work` its share of the game total.
                const double dp_ms = std::chrono::duration<double, std::milli>(
                                         std::chrono::steady_clock::now() - dp_t0).count();
                // WHICH REGIME this decision belongs to. Without it the stream cannot be read:
                // the mulligan/bottoming loop plays whole simulated games through this same
                // TakeTurn, so a run that has not yet reached turn 1 of the REAL game still
                // prints a long series of t1..t7 lines that look exactly like real play.
                // real = the actual game; roll = a rollout inside a search; bot = the
                // clairvoyant bottoming loop (m_shared_tt is non-null only there).
                const char* dp_tag = m_shared_tt  ? "bot "
                                   : m_in_rollout ? "roll"
                                                  : "real";
                std::fprintf(stderr,
                             "[dprog] %s t%d %s ms=%.0f units=%lld work=%lld game_work=%lld %s\n",
                             dp_tag, state.turn_number, is_pre_combat_main ? "pre " : "post",
                             dp_ms, static_cast<long long>(budget.Used()),
                             gamework::t_used - dp_work0, gamework::t_used, AlchemistComboRouteStatsBrief().c_str());
                std::fflush(stderr);
            }
            // Committed-depth telemetry (MTG_ROLLOUT_STATS): what iterative deepening actually
            // reached under this decision's budget. Inert unless the flag is set.
            TurnSolver::RecordCommittedDepth(committed_sub_depth);

            // Cleanup-discard lockstep: pin the executing plan's searched shed choice for this
            // turn's real cleanup (ChooseDiscard). Write-when->=0, exactly like ApplyPlanDirect's
            // scripted_discard_choice write on the rollout side, so a second main's plan without
            // the axis leaves a pre-combat pin standing -- the same last-writer-wins the scored
            // line saw. Inert while every provider's axis width is 1 (no plan carries the field).
            if (plan.discard_choice >= 0) { m_discard_choice_pin = plan.discard_choice; }
            // Vial-charge lockstep: same write-when->=0 rule, but consumed at NEXT turn's upkeep
            // (DecideVialCharge) rather than this turn's cleanup -- the pin rides across the boundary.
            if (plan.vial_charge_choice >= 0) { m_vial_choice_pin = plan.vial_charge_choice; }
            // Saga chapter-target lockstep. Unlike the vial pin this needs NO AIEngine member: the
            // consumer (AdvanceSagas -> FireSagaChapter) is genuinely SHARED code that reads
            // GameState in both worlds, called from GameEngine::DrawStep here and from
            // SimulateEndAndStartNextTurn in the rollout -- so writing the state field is the whole
            // executor half, and the realised chapter is the one the scored line simulated.
            // Write-when->=0, and it must survive to next turn's draw step (see the GameState note).
            if (plan.saga_target_choice >= 0) { state.scripted_saga_target = plan.saga_target_choice; }
            // Search for Tomorrow's searched off-suspend pick: the SAME shared-consumer shape as the
            // saga target (CastOffSuspend reads the GameState field in both worlds, at the next
            // upkeep), so the state write is the whole executor half. Write-when->=0.
            if (plan.upkeep_land_search_choice >= 0)
            { state.scripted_upkeep_land_search = plan.upkeep_land_search_choice; }
            // Searched dork attack/hold lockstep (MTG_DORK_ATK_SEARCH): the committed m1 plan's
            // combat-variant choice pins this turn's DeclareAttackers, so the realised combat is
            // the one the scored line simulated. Write-when->=0; m2 plans never carry the field.
            if (plan.atk_dork_release >= 0) { m_atk_release_pin = plan.atk_dork_release; }

            // (Divergence log MTG_DIVERGENCE_LOG -- DELETED 2026-09-30: it ran a greedy Solve() beside
            // every searched decision; USER HARD RULE, no greedy call inside the search window, and no
            // "diagnostic" exemption either. See docs/design/no-greedy-in-search-window.md.)

            // Non-convergence detection: only meaningful for real-game pre-combat
            // decisions (not the rollout's own searches, not second mains).
            if (s_flag_nonconv && !m_in_rollout && is_pre_combat_main)
            {
                FlagNonConvergence(state, plan, committed_win, committed_sub_depth);
            }

            // Trajectory probe for one game (MTG_NONCONV_TRACE_SEED).
            if (!m_in_rollout && is_pre_combat_main
                && static_cast<long long>(state.game_seed) == s_trace_seed)
            {
                int opp_creatures = 0;
                int my_creatures  = 0;
                for (const Permanent& p : state.battlefield)
                {
                    if (p.controller_index != state.active_player_index && p.card.IsCreature())
                    { ++opp_creatures; }
                    if (p.controller_index == state.active_player_index && p.card.IsCreature())
                    { ++my_creatures; }
                }
                std::ostringstream os;
                os << "[traj] seed=" << state.game_seed
                   << " turn=" << state.turn_number
                   << " committed_win=" << committed_win
                   << " sub_depth=" << committed_sub_depth
                   << " opp_life=" << state.Opponent().life
                   << " opp_creatures=" << opp_creatures
                   << " my_creatures=" << my_creatures
                   << " | hand=";
                bool tfirst = true;
                for (const Card& c : state.ActivePlayer().hand)
                { os << (tfirst ? "" : ", ") << c.m_name << (c.m_is_staged ? "*" : ""); tfirst = false; }
                os << " | staged=";
                for (const StagedCard& sc : state.ActivePlayer().staged_cards)
                { os << sc.card.m_name << "(exp" << sc.expiry_turn << ") "; }
                os << " | libtop=";
                {
                    const Player& tp = state.ActivePlayer();
                    for (int li = 0; li < 12 && li < static_cast<int>(tp.library.size()); ++li)
                    { os << tp.library[li].m_name << "#" << tp.library[li].m_number << "; "; }
                }
                os << " | plan=";
                if (plan.land_decided && !plan.land_to_play.empty())
                { os << "[land " << plan.land_to_play << "] "; }
                if (plan.actions.empty()) { os << "(idle)"; }
                tfirst = true;
                for (const Action& a : plan.actions)
                {
                    const char* k = a.kind == Action::Kind::ActivateVial      ? "vial:"
                                  : a.kind == Action::Kind::CastFromGraveyard ? (a.gy_cast_source_id >= 0 ? "gycast:" : "retrace:")
                                  : a.kind == Action::Kind::DiscardToLandsEdge ? "LE:"
                                  : "";
                    os << (tfirst ? "" : ", ") << k << a.card_name; tfirst = false;
                }
                os << "\n";
                std::cerr << os.str();
            }

            restart_main_preparation(plan);
            const char* const arm_src = observed_native ? "observed" : fd_plan_committed ? "commit"
                                      : s_nc_search ? "nc" : "fresh";
            census_arm(arm_src, fd_plan_verified);
            if (one_apply(arm_src)) { return false; }

            // ORDER-CONDEMNATION stamp (executor half of the lockstep pair -- see
            // GameState::m1_hand): the plan is chosen, nothing has executed -- the same
            // post-plan / pre-land / pre-cast point ApplyPlanDirect stamps, so the split-turn
            // affordability test sees the same pool and the same plan costs in both worlds.
            // MTG_ELVES_CHOSEN_CENSUS (diagnostic only; a no-op unless set and the deck is Elves).
            if (!m_in_rollout && g_real_resolution) { ElvesChosenCensus(state, &plan, is_pre_combat_main); }
            if (is_pre_combat_main)
            {
                static const bool s_condemn_trace = EnvOn("MTG_CONDEMN_TRACE");
                TurnSolver::StampM1Hand(state, &plan.actions,
                                        s_condemn_trace && !m_in_rollout);
            }
            if (is_pre_combat_main && ProviderMain2Only(state))
            {
                // Consume the idle main-1 phase above, keeping its searched
                // main-2 continuation and the ordinary hybrid/profile telemetry.
                ReturnStagedFromHand(state);
                return false;
            }
            split_post_combat_tail();   // after the stamp (the WHOLE m1 decision), before the land / casts

            // (The line's unpaid-cost hold -- LineUnpaidCostScope -- used to be bound HERE, inside
            // this search branch, and died at the branch's closing brace before a single cast paid:
            // every executor payment below ran with g_line_unpaid_cost == 0 while the rollout's
            // ApplyPlanDirect paid the same plan under the full hold. It is now bound once at
            // function scope, just before the prepay -- see the note there. 2026-09-15, EDF
            // claude_s6_gi5 T4 frame 4: the executor's Eldrazi Displacer cast spent the floating
            // {C} that its own blink loop needed, one line after the search had held it.)
            // (No HumanUntapNeedScope here, deliberately: this is the AUTONOMOUS executor branch,
            // and a human-pinned plan never reaches it -- the external-chooser path above applies
            // `chosen` through TurnSolver::ApplyPlan -> ApplyPlanDirect, which binds the demand at
            // the point it binds the hold. Binding a provably-zero mask on the autonomous path
            // would be dead code on the one path that must stay byte-identical.)

            // MTG_LANDDROP_STATS (diagnostic): does the COMMITTED plan carry a searched land drop?
            // TurnSolver's counter cannot answer this -- every land play it sees is search-internal
            // by construction, so splitting it on g_real_resolution reads 100% rollout on every
            // deck and means nothing. m_in_rollout is the executor's own committed/rollout flag and
            // is the discriminator that actually separates the two.
            //
            // A committed plan with land_decided=false, while a playable land sits in hand, is the
            // case where the greedy ranker (SimulateLandPlay: first multi-colour land in HAND
            // ORDER, blind to yield) decides the real drop. That is the number that scopes the
            // USER's "no greedy in the searched window" directive for the land drop.
            if (is_pre_combat_main && !m_in_rollout && EnvOn("MTG_LANDDROP_STATS"))
            {
                static std::atomic<unsigned long long> s_committed{0}, s_searched{0}, s_greedy{0};
                struct Dump
                {
                    ~Dump()
                    {
                        if (!EnvOn("MTG_LANDDROP_STATS")) { return; }
                        std::fprintf(stderr,
                            "=== COMMITTED m1 plans: %llu | land SEARCHED %llu | "
                            "no searched land WITH one playable in hand %llu ===\n",
                            s_committed.load(), s_searched.load(), s_greedy.load());
                    }
                };
                static Dump s_dump;
                s_committed.fetch_add(1, std::memory_order_relaxed);
                if (plan.land_decided && !plan.land_to_play.empty())
                { s_searched.fetch_add(1, std::memory_order_relaxed); }
                else
                {
                    const Player& lap = state.ActivePlayer();
                    bool playable = lap.lands_played_this_turn < lap.LandDropsAvailable()
                        && std::any_of(lap.hand.begin(), lap.hand.end(), [](const Card& c)
                           { return !c.m_impulse_no_land && ZoneCard(c).IsLand(); });   // placeholder masks are empty
                    if (playable) { s_greedy.fetch_add(1, std::memory_order_relaxed); }
                }
            }

            // The plan's landfall-target policy, before its land drop (see landfall_target_exec).
            if (plan.landfall_target_choice >= 0)
            { landfall_target_exec.emplace(plan.landfall_target_choice, state.TurnSeq()); }
            if (plan.cast_trigger_target_choice >= 0)
            { cast_trigger_target_exec.emplace(plan.cast_trigger_target_choice, state.TurnSeq(), state.cast_target_trigger_ordinal); }
            if (plan.land_search_before_land)
            {
                TurnSolver::ApplyLandSearchActs(state, plan.actions, m_logger);
                exec_ls_act_done = true;
            }
            // The turn's searched legend-rule keep (Plan::legend_keep_turn) BEFORE the land drop: the legend rule is an
            // SBA at the drop itself (LegendRuleSbaCheckpoint), and the drop's ETBs can put a duplicate (The Grey Havens'
            // scry -> Galadriel of Lothlorien's reveal put). The rollout writes it before its drop (ApplyPlanDirect's
            // WritePostApplyStatePins precedes PlayLandByName); without this the executor's drop read the provider's
            // keep (Galadriel seed 9101 gi1/gi2/gi6 T5, MTG_TRACE=legend pinned=0). WritePostApplyStatePins below
            // writes the same value again (idempotent).
            if (plan.legend_keep_turn != 0) { SetLegendKeepNow(state, plan.legend_keep_turn); }
            // Capture the plan's exact hand copies BEFORE its land drop shifts hand indices.
            pb_keep_exec = TurnSolver::PutBackKeepNumbers(state, plan);
            pb_keep_captured = true;
            if (fold_land && plan.land_decided && !plan.land_to_play.empty())
            {
                const CardDefinition* ld = CardDatabase::Instance().Lookup(plan.land_to_play);
                // BLOOD SUN: a Karoo under it is a plain untapped land -- played first, like the rollout's.
                if (s_karoo_defer && ld && EffectiveLandDef(state, *ld).params.etb_bounce_land)
                {
                    // Reserve the drop; play it after the main cast loop (see karoo_deferred) -- or right
                    // before its r-th counted cast (exec_karoo_slot, MTG_KAROO_POSITION).
                    karoo_deferred  = true;
                    karoo_land_name = plan.land_to_play;
                    karoo_fetch     = plan.fetch_target;
                    karoo_from_top  = plan.land_from_top;
                    karoo_exile_number = plan.land_exile_number;
                    exec_karoo_slot  = TurnSolver::KarooSlotOrdinal(plan.land_slot);
                    exec_karoo_every = TurnSolver::KarooSlotEvery(plan.land_slot);
                }
                else if (plan.land_slot != 0)
                {
                    // The searched land position: reserve the drop like a Karoo and play it after its
                    // watcher cast or after the main cast loop (lockstep with ApplyPlanDirect).
                    karoo_deferred      = true;
                    land_after_deferred = true;
                    karoo_land_name     = plan.land_to_play;
                    karoo_fetch         = plan.fetch_target;
                    deferred_land_face  = plan.land_face;
                    deferred_rad_mode   = plan.rad_mode;
                    karoo_from_top      = plan.land_from_top;
                    karoo_exile_number = plan.land_exile_number;
                    deferred_land_slot  = plan.land_slot;
                }
                else
                {
                    // Same pin the search applied when it scored this plan (Plan::scry_choice), so
                    // the realised land ETB disposes of the top card exactly as the line assumed.
                    ScriptedTopChoice _stc(plan.scry_choice);
                    ScriptedBounceChoice _sbc(plan.bounce_choice);   // a non-deferred Karoo's searched bounce
                    // THE LINE STATE THE ROLLOUT'S DROP SEES (Maze's End F3, V1 fd-diverge s121065 gi64 T6).
                    // ApplyPlanDirect binds the plan's line hold, its opens-unseen bit and its payment pins at its
                    // ENTRY, before its land drop (TurnSolver.cpp, `_luc` / `_lou` / `_pay`); this executor binds
                    // its function-scope twins only after the drop (below, `_luc` / `_pay_exec`). A land entry
                    // reads them: two Amulets of Vigor let a tapped-entering Gruul Guildgate tap for mana in
                    // response, and FloatLineOwedColour commits that mana to the colour the line still owes. The
                    // rollout floated {G} for Sylvan Scrying; the executor, with no hold bound, committed the
                    // first listed colour, so its whole-turn prepay fed Baldur's Gate's {2} with Maze's End's {C}
                    // and the recorded continuation's Maze's End activation (the T6 win) found its {T} spent.
                    // Binding the same three values over the drop makes the drop -- and every payment it makes
                    // (Gateway Plaza's {1}, a shock) -- the rollout's. Scoped to the drop only: the function-scope
                    // twins below take over for the casts exactly as before.
                    LineUnpaidCostScope  _luc_drop(LineCastCostTotal(plan.actions));
                    LineOpensUnseenScope _lou_drop(LineOpensUnseenCasts(state, plan.actions));
                    PlanPaymentPinScope  _pay_drop(plan);
                    TryPlaySpecificLand(state, plan.land_to_play, plan.fetch_target, plan.land_face,
                                        plan.rad_mode, plan.land_from_top, plan.land_exile_number);
                }
            }
        }
        else
        {
            // INSTRUMENT (MTG_M2_YIELD_STATS): does the EXECUTOR ever decide greedily at a
            // production depth? A greedy EVALUATION inside the search is the accepted design
            // (rollouts beyond the horizon / beyond what budget allows); a greedy DECISION here
            // would be a defect. Counted so the question is settled by measurement.
            execgreedy::Record(m_lookahead_depth, m_in_rollout);
            plan = onecensus::Timed([&] { return TurnSolver::Solve(state, is_pre_combat_main,
                                     TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, m_lookahead_depth)); });
            restart_main_preparation(plan);
            // GREEDY AURA-SWAP TIMING (MTG_SOLVE_COMBAT_SWAP, USER 2026-10-06): a pre-combat swap that
            // would tap a would-be attacker is dropped (DeferAuraSwapToCombat) and the d0 runner pins
            // the damage-max Arcanum Wings combat swap exactly as the rollout's horizon leaf does
            // (PinRolloutAuraSwap), so the combat window is where that Aura comes in. d0 only: this branch is the
            // executor's own greedy decision, never a searched plan.
            if (SolveCombatSwapOn())
            {
                TurnSolver::DeferAuraSwapToCombat(state, is_pre_combat_main, plan);
                TurnSolver::PinRolloutAuraSwap(state, is_pre_combat_main, plan);
            }
            census_arm("d0", false);
            // The lands in hand before the apply (MAZESEND d0, report 6; see below). d0 only, so the vector stays
            // empty for every searched phase.
            std::vector<int> d0_hand_lands;
            for (const Card& c : state.ActivePlayer().hand) { if (c.IsLand()) { d0_hand_lands.push_back(c.m_number); } }
            if (one_apply("d0"))
            {
                // THE d0 RUNNER'S HELD DROP (LandDropAfterHandLandTutor / LandDropAfterDrawEngine, set by the land
                // block above): the executor plays it after its casts, or leaves it to its breakpoint continuation,
                // and asks for the second TakeTurn pass to re-solve with the land's mana. The applier's apply never
                // sees the hold, so with the drop still open the second pass is requested here and plays it (its
                // land block, then its end-of-main replay). Not a second-pass replacement: the same pass the
                // executor asks for. One bool for every deck whose provider holds nothing.
                // Both flags are consumed here (the executor clears them at its end of main): the second pass's land
                // block sets them again if its provider still holds.
                const bool held = m_tutor_deferred_drop || m_draw_deferred_drop;
                m_tutor_deferred_drop = false;
                m_draw_deferred_drop  = false;
                // A LAND THAT ENTERED HAND DURING THE APPLY, with a drop still open (mazesend d0, report 6). The executor
                // arms the second pass at every hand-entry continuation (put_in_hand_armed / note_draw_engine set
                // cast_draw_engine), and that pass's land block plays the land: Maze's End's activation returns it to
                // hand and the second pass replays it into the drop the land block left open (mazesend d0 gi 1 T5). The
                // applier resolves the continuation inside its apply with the d0 runner's greedy Solve, which plays no
                // land (the d0 land is the land block's), so the replay was lost: 119 slower mazesend d0 games in r5b.
                // So a land new to hand asks for the same second pass. A land already in hand before the apply does not:
                // the land block saw it and chose (or a provider held it, which `held` covers).
                bool new_land = false;
                for (const Card& c : state.ActivePlayer().hand)
                {
                    if (c.IsLand() && std::find(d0_hand_lands.begin(), d0_hand_lands.end(), c.m_number) == d0_hand_lands.end())
                    { new_land = true; break; }
                }
                const Player& hp = state.ActivePlayer();
                if (OpponentHasLost(state) || SelfHasLost(state)) { return false; }
                // An inline d0 breakpoint (apply-d0-bp): the executor's arming cast set cast_draw_engine (note_draw_engine /
                // put_in_hand_armed), so it asks for the second pass.
                if (d0_inline_fired > 0 || d0_dug > 0) { return true; }
                // THE EXTRA DROP THE APPLY OPENED (report 8; Maze's End: Exploration cast in the plan). The executor's end of
                // main reads the section's extra-drop half (LandDropNewlyOpen against the snapshot taken as this pass opened)
                // and asks for the second pass, whose land block plays the open drop at d0 (its "second main" branch runs at
                // lands_played > 0). The applier's apply never asked: mazesend d0 gi 843 T2 left Maze's End in hand under
                // MTG_ONE_APPLIER_D0_BP (T6 -> T9).
                if (TurnSolver::LandDropNewlyOpen(exec_drops_at_section, state, false)) { return true; }
                return ((held && is_pre_combat_main) || new_land) && hp.lands_played_this_turn < hp.LandDropsAvailable();
            }
            split_post_combat_tail();
        }
    }
    // An unplanned main 2 still runs the applier's end-of-main effects, including EDF's go-off.
    // The executor skipped both its land block and its reactive dig in this phase. Suppress the
    // applier's corresponding defaults so it cannot spend a searched line's future fuel.
    if (s_one_applier && !play_this_phase && !exec_tail)
    {
        plan.dig_choice = 0;
        plan.land_decided = true;
        one_apply("empty");
        return false;
    }
    if (!pb_keep_captured) { pb_keep_exec = TurnSolver::PutBackKeepNumbers(state, plan); }

    // Deploy a creature from hand via Aether Vial (lords boost subsequent spell evals).
    auto deploy_via_vial = [&](const std::string& name, const std::string& etb_pin = std::string())
    {
        const CardDefinition* copt = CardDatabase::Instance().Lookup(name);
        if (!copt || !copt->card.IsCreature()) { return; }
        int mv = copt->card.m_mana_cost.ManaValue();
        Player& ap_v = state.ActivePlayer();
        // Never a STAGED copy (impulse-exiled / on an adventure) -- lockstep with TurnSolver's apply_vial.
        auto hand_it = std::find_if(ap_v.hand.begin(), ap_v.hand.end(),
            [&name](const Card& c) { return c.m_name == name && !c.m_is_staged; });
        if (hand_it == ap_v.hand.end()) { return; }
        int bf_sz = static_cast<int>(state.battlefield.size());
        for (int vi = 0; vi < bf_sz; ++vi)
        {
            Permanent& vp = state.battlefield[vi];
            if (vp.controller_index != state.active_player_index || vp.tapped) { continue; }
            const CardDefinition* vdef =
                CardDatabase::Instance().LookupCached(vp.card);
            if (!vdef || !vdef->params.upkeep_adds_charge) { continue; }
            if (vp.charge_counters != mv) { continue; }
            if (m_logger) { m_logger->LogCastSpell(hand_it->m_number, name, "Vial"); }
            Permanent perm;
            perm.card              = copt->card;
            perm.card.m_number     = hand_it->m_number;
            perm.controller_index  = state.active_player_index;
            perm.owner_index       = state.active_player_index;
            perm.entered_this_turn = true;
            // A Vial put still enters through Image's copy replacement.  Choose before
            // inserting the new permanent, just as a cast Image does; the play chooser
            // remains available here for a human to pick any battlefield creature.
            if (copt->params.enter_as_copy_of_entrant || copt->params.enter_as_copy_of_creature)
            {
                const int src_bi = ChooseCopyEntrantIndex(state, state.active_player_index, 0, *copt);
                if (src_bi >= 0)
                {
                    perm.card          = state.battlefield[src_bi].card;
                    perm.card.m_number = hand_it->m_number;
                    if (copt->params.enter_as_copy_of_creature)
                    { perm.card.m_subtypes.push_back("Illusion"); }
                    perm.copy_printed_name = copt->card.m_name;
                    EmitPlayEvent(state.turn_number, "copy",
                                  "\xF0\x9F\xAA\x9E " + copt->card.m_name.str()
                                  + " enters as a copy of " + perm.card.m_name.str());
                }
            }
            const CardDefinition* entered_def = CardDatabase::Instance().LookupCached(perm.card);
            if (entered_def && entered_def->params.enters_tapped) { perm.tapped = true; }
            state.battlefield.push_back(perm);
            ap_v.hand.erase(hand_it);
            state.battlefield[vi].tapped = true;  // index access — safe after push_back
            // UNIVERSAL ETB cascade (USER 2026-08-27, Minotaur seed 1: a Vial-put Fanatic of
            // Mogis dealt NO devotion damage, missing a T5 lethal). A Vial put IS an
            // enters-the-battlefield event -- every ETB trigger fires (CR 603.6a); only CAST
            // triggers don't. This path fired only the dig + legend rule, silently skipping the
            // whole ETB suite (devotion burn, ETB burn, tokens, tutors, debuffs) -- and the
            // per-deck audit missed it because it hand-checked CASTS. Same pair the attack-dig
            // put path calls; lockstep twin in TurnSolver's apply_vial.
            const int entrant_slot = static_cast<int>(state.battlefield.size()) - 1;
            {
                const int slot = entrant_slot;
                FireEtbWatchers(state, state.active_player_index, slot);
                // White Orchid Phantom's searched own-land pin rides the put (Action::tutor_target);
                // only that card reads it, so every other Vial put passes the empty default.
                FireOwnEtbTriggers(state, state.active_player_index, slot,
                                   copt->params.etb_destroy_nonbasic_land_optional ? etb_pin : std::string());
            }
            // ETB dig AFTER the enter cascade -- the order the hand-CAST path has always used
            // (EnterBattlefield fires the watchers, then the dig; ApplyPlanDirect's cast branch
            // likewise). It used to run first here, so a Vial-put Staunch Crewmate dug before
            // Metallic Mimic's "enters with an additional +1/+1 counter" was applied -- a CR 614
            // replacement, which modifies the entering event itself and so precedes every
            // "when this enters" trigger (CR 603.6a). The entrant is addressed by its SLOT, not
            // battlefield.back(): the cascade may push tokens after it (Corsair Captain's
            // Treasure), and `self` is what the dig's "control ANOTHER <subtype>" test excludes.
            // Guarded by name in case the cascade moved it: the trigger still resolves, with no
            // `self` on the battlefield to exclude (not reachable by any current card). Lockstep twin:
            // TurnSolver apply_vial.
            if (entered_def && entered_def->params.etb_dig_count > 0)
            {
                const Permanent* self_p =
                    (entrant_slot < static_cast<int>(state.battlefield.size())
                     && state.battlefield[entrant_slot].card.m_name == entered_def->card.m_name)
                        ? &state.battlefield[entrant_slot] : nullptr;
                PerformEtbDig(state, state.active_player_index, entered_def->params, self_p);
            }
            if (perm.card.HasSupertype(Supertype::Legendary))
            {
                EnforceLegendRule(state, state.active_player_index);
            }
            break;
        }
    };

    // Same pin the search applied when it scored this plan (Plan::etbdig_choice), so the realised
    // ETB dig takes the card the line assumed. Executor/rollout lockstep: without it the search
    // would score one Knight and the real game would put a different one into hand. Scoped to the
    // rest of the phase; the first dig consumes it. -1 (no variant chosen) is inert.
    ScriptedEtbDig _sed_exec(plan.etbdig_choice);
    // Same for the Saga chapter I pick, so the realised free cast is the one that was scored.
    ScriptedSagaCh1 _ssc1_exec(plan.saga_ch1_choice);
    ScriptedReorder _sr_exec(plan.ponder_choice);   // executor/rollout lockstep for the Ponder disposition
    ScriptedPutBack _sputback_exec(plan.putback_choice);   // executor/rollout lockstep for the Brainstorm put-back
    ScriptedLookTake _slooktake_exec(plan.looktake_choice);   // ...and for Dig Through Time's take (its own pin)
    PlanPutBackKeepScope _pb_keep_exec(pb_keep_exec, !pb_keep_exec.empty());
    // BLIND SEARCH (blindsearch; off => null => byte-identical): the real game's put-back / Ponder choice is made
    // at the resolution, after the reveal, by the blind chooser (never inside a trial game).
    blindsearch::DrawChooser _bdc_obj(*this, is_pre_combat_main);
    blindsearch::ChooserScope _bdc((blindsearch::On() && blindsearch::ChooserOn() && !m_in_rollout && m_lookahead_depth > 0) ? &_bdc_obj : nullptr);
    ScriptedEtbCounter _sec_exec(plan.etbcounter_choice);   // lockstep: optional ETB counter payment
    ScriptedTutor _stut_exec(plan.tutor_choice);    // executor/rollout lockstep for the searched tutor
                                                    // pick (index resolved at the true state); -1 inert
    ScriptedSacLand _ssac_exec(plan.sac_pins);      // executor/rollout lockstep for the searched
                                                    // sac-land picks (one entry per sac ordinal,
                                                    // resolved at the true state); empty inert
    IncineratorPinScope _incinerator_pins_exec(plan.incinerator_targets);
    dmgrx::PinScope _reflect_pins_exec(plan.reflect_targets);   // lockstep: searched damage-reflection targets
    ScriptedLookTop _slt_exec(plan.look_top_pins);   // executor/rollout lockstep for the searched Risen
    ScriptedDredge _sdredge_exec(plan.dredge_pins);
    ScriptedKeranosTargets _skeranos_exec(plan.keranos_targets);
    struct KeranosPassFlush
    {
        GameState& s;
        ~KeranosPassFlush() noexcept(false)
        { if (ResolutionExitMayDrain() && s.deck_has_turn_gods) { FlushKeranosTriggers(s); } }
    } _keranos_pass_flush{state};
                                                     // Reef land / trigger-order entries; empty inert
    ScriptedLandSearch _sls_exec(plan.land_search_pins);   // executor/rollout lockstep for the
    ScriptedProphetsChampion _spc_exec(plan.champion_pins);
                                                    // searched land-search picks (core/LandSearch.h:
                                                    // one entry per land-search ordinal); empty inert
    // ...and the put-Karoo bounce pin (Genesis Wave's put Karoo; ApplyPlanDirect's twin). Always
    // installed, -1 included.
    ScriptedPutBounce _spb_exec(PutBouncePinOf(plan.bounce_choice, plan.land_decided, plan.land_to_play));
    // The committed plan's WHOLE-APPLY PAYMENT PINS (tap mode, fresh-spend) -- ApplyPlanDirect's own
    // body (PlanPaymentPinScope): the committed lethal's payment may crack the same-turn mint, and a
    // TapReserve choice re-priced under default rules would make any sweep measure a chimera, so the
    // replay pays in the world the line was scored in. A searched breakpoint re-solve replaces the
    // pair for the rest of the phase (rs_pay, below).
    const TurnSolver::Plan& payment_plan = plan.main_setup_prefix ? plan.main_setup_prefix->head : plan;
    PlanPaymentPinScope _pay_exec(payment_plan);
    if (plan.tapmode_choice == 2) { ApplyWorldfireBrainstormBlueBank(state); }
    if (plan.tapmode_choice == 3) { ApplyWorldfirePonderBazaarBank(state); }
    WorldfirePonderDoubleBlueBankScope _ponder_double_blue(plan.tapmode_choice == 6);
    WorldfirePonderFetchedVentsBlueScope _ponder_fetched_vents(plan.tapmode_choice == 8);
    WorldfireBazaarSuspendBankScope _bazaar_suspend(WorldfireBazaarSuspendBlueBankPlan(state, plan));
    WorldfireDoubleSongIslandBankScope _double_song_island(WorldfireDoubleSongIslandBankPlan(state, plan));
    if (plan.tapmode_choice == 4 || plan.tapmode_choice == 7)
    { state.scripted_early_ondemand_crack = true; }
    if (plan.tapmode_choice == 5 || WorldfireTripleSuspendBlueBankPlan(state, plan))
    { ApplyWorldfireBloomRedBank(state); }
    // MTG_REAL_PAY_SCRIPT (ManaOracle.h PlanPaymentScript; real play only): when the search's own apply of this plan
    // drops an action the board can pay for, or pays it on a dominated set of taps, the executor pays with the mana
    // oracle's realisation of the same plan. A SAFE hook: each scripted payment is used only while it fits (its bill
    // is the one asked for, its taps and float-only payment succeed); the first that does not puts the board back
    // and the engine pays that one and every later one itself.
    std::optional<manaoracle::RealPayScope> _real_pay;
    install_real_pay(_real_pay);

    // The plan's post-apply STATE pins (the Lackey put, the declare-attackers pins, the Saga target, the
    // land-search picks) -- ApplyPlanDirect's own body (TurnSolver::WritePostApplyStatePins), so the real
    // combat and next turn read what the scored line read. Write-when-set; the Saga target and Search for
    // Tomorrow's pick were already written with the decision above (idempotent).
    TurnSolver::WritePostApplyStatePins(state, plan);
    // A BREAKPOINT RE-SOLVE'S post-apply pins (docs/design/no-greedy-in-search-window.md). The searched
    // re-solve below (resolve_draw_breakpoint and the pod twin) is a SolveWithLookahead at the breakpoint
    // state, and it scored every candidate through ApplyPlanDirect: the preamble wrote the candidate's
    // state pins write-when-set over what this state already held (the committed plan's), and its
    // end-of-main sweep, Land's Edge count and dig loop ran under the candidate's OWN values. The executor
    // applies the chosen continuation's casts under ContPins; this adopts the rest the same way, so the
    // realised combat, end step and next turn are the ones the re-solve ranked. The LAST re-solve wins
    // (each one scored on the state the previous one left). rs_last holds it for the end-of-main block.
    std::optional<TurnSolver::Plan> rs_last;
    // ...and its PAYMENT PINS: the re-solve's ApplyPlanDirect installed each candidate's own tap mode /
    // fresh-spend pair (unconditionally, 0 = the rule) for every payment of its apply -- its land, its
    // casts and the rest of the phase -- so from the re-solve on the executor pays under the CHOSEN
    // plan's pair, not the committed plan's. Declared after _pay_exec: LIFO restores the committed pair,
    // then the outer one, at phase end.
    std::optional<PlanPaymentPinScope> rs_pay;
    auto adopt_resolve_post_apply = [&](const TurnSolver::Plan& x)
    {
        restart_main_preparation(x);
        rs_pay.reset();
        rs_pay.emplace(x);
        TurnSolver::WritePostApplyStatePins(state, x);
        if (x.discard_choice >= 0)     { m_discard_choice_pin = x.discard_choice; }
        if (x.vial_charge_choice >= 0) { m_vial_choice_pin = x.vial_charge_choice; }
        if (x.atk_dork_release >= 0)   { m_atk_release_pin = x.atk_dork_release; }
        // ...and its MAIN-PHASE landfall-target policy, for the rest of this phase (its own land drop and
        // casts first): the re-solve's ApplyPlanDirect installed it before its land block, -1 installing
        // nothing (the committed plan's policy stays) -- the same rule here.
        if (x.landfall_target_choice >= 0)
        { landfall_target_exec.reset(); landfall_target_exec.emplace(x.landfall_target_choice, state.TurnSeq()); }
        if (x.cast_trigger_target_choice >= 0)
        { cast_trigger_target_exec.reset(); cast_trigger_target_exec.emplace(x.cast_trigger_target_choice, state.TurnSeq(), state.cast_target_trigger_ordinal); }
        rs_last = x;
    };

    // Cast a spell from hand by name.
    // PRE-DRAW hand for the next resolve_draw_breakpoint -- lockstep twin of ApplyPlanDirect's
    // deferred_hand_before. Written by cast_by_name (the only point that reliably precedes the
    // cantrip's own draw) and bound by the scope inside resolve_draw_breakpoint. Declared here
    // because cast_by_name captures it. Empty is the SAFE value: every card then reads as new, so
    // both consumers stand down. See docs/design/breakpoint-phase-classification.md.
    std::vector<int> rdb_hand;
    // The playable library top before the current cast (Courser of Kruphix) -- the twin of rdb_hand
    // for put_in_hand_armed's TopLandNewlyPlayable (rollout twin: apply_one's top_at_cast).
    int rdb_top = 0;
    int rdb_spell_top = 0;
    int rdb_spell_top_verdict = -1;
    // ...and its FROZEN verdict, when a positioned land-search activation (Plan::land_search_act_slot
    // >= 1) shuffled the library between the cast and put_in_hand_armed: -1 = none (read the live
    // top), 0 / 1 = the cast window's verdict as it stood BEFORE that shuffle. The rollout asks the
    // same question at the end of apply_one, which runs before its slot_hook, so the shuffle is never
    // the cast's; here the hook runs first, and without the freeze this cast would arm site 10 for a
    // top the rollout attributes to the section window (a site-numbering split). Reset with rdb_top.
    int rdb_top_verdict = -1;
    // The graveyard's Equipment before the current cast (Forge Anew) -- the twin of rdb_top for
    // put_in_hand_armed's EquipmentReturnedFromGraveyard (rollout twin: apply_one's gyeq_at_cast).
    // No freeze is needed: nothing a land-search activation does moves a graveyard Equipment.
    std::vector<int> rdb_gyeq;
    // Our hand + card permanents before the current cast (Genesis Wave) -- the twin of rdb_gyeq for
    // put_in_hand_armed's CastPutACardPermanent (rollout twin: apply_one's bfput_at_cast). Empty when
    // the lever is off. Its verdict is FROZEN at the top of exec_slot_hook (-1 = not frozen, read
    // live): a positioned land drop / land-search activation / Karoo the hook plays puts a CARD
    // permanent on the battlefield AFTER the cast, which the rollout's cast window (the end of
    // apply_one, before its slot_hook) never sees -- the rdb_top_verdict lesson.
    std::vector<int> rdb_bfput;
    int rdb_bf_verdict = -1;
    // ...and whether that cast carried the land-put credit (CastRiders::land_put) -- CastPutACardPermanent's
    // inert-land fold reads it, exactly as the rollout reads apply_one's cast_put_credit.
    bool rdb_bf_credited = false;
    // Name hashes of the committed plan's hand casts -- lockstep twin of ApplyPlanDirect's
    // plan_cast_names. A card the plan casts is never "declined", so the breakpoint filter keeps it.
    std::vector<std::uint64_t> rdb_plan_casts;
    // MTG_BP_NEW_ONLY: the snapshot the deferred re-solve binds is the hand at the FIRST arming
    // cast of the pass (rollout twin: deferred_snapshot in ApplyPlanDirect). rdb_hand itself keeps
    // its per-cast meaning -- put_in_hand_armed reads it as "the hand before THIS cast" -- so the
    // pin is a copy taken when a cast arms a site, and released when the re-solve binds it.
    const bool rdb_newonly = TurnSolver::NewOnlyBreakpointContinuationsActive(state);
    std::vector<int> rdb_hand_pass;
    bool rdb_hand_pinned = false;
    auto pin_rdb_hand = [&]()
    {
        if (rdb_newonly && !rdb_hand_pinned) { rdb_hand_pass = rdb_hand; rdb_hand_pinned = true; }
    };

    // Same-turn loyalty activation carried on a CAST action (Action::loyalty_ability >= 0 on a
    // CastFromHand of a planeswalker; rollout twin: apply_one's post-legend-rule call in
    // ApplyPlanDirect). Called after EVERY executor cast site's resolve_now(), so a committed
    // "cast Ajani + -2" line realises the token the search scored (the 5d sweep's gi=5 idle
    // walker; the missing executor half showed as [fd-diverge] on every such line). By name:
    // the cast went through the stack, so the surviving copy is looked up on the battlefield.
    // Game-log visibility (USER 2026-09-09): a loyalty activation was the one remaining
    // battlefield activation with no LogAbility line, so a walker's +1/-2 never appeared in a
    // saved reference or the viewer's action list (the Garth precedent below). Logged ONLY when
    // the activation fired -- ApplyLoyaltyAbility is a silent no-op for a stranded duplicate or an
    // unpayable cost -- by watching the walker's loyalty_activated_this_turn flip. The label is
    // the same LoyaltyAbilityText the plan summary uses, plus the loyalty the walker is left at.
    auto find_walker = [&](int number, const std::string& name) -> const Permanent*
    {
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != state.active_player_index) { continue; }
            if (number > 0 ? p.card.m_number == number
                           : (p.card.m_name.str() == name && p.loyalty > 0
                              && !p.loyalty_activated_this_turn))
            { return &p; }
        }
        return nullptr;
    };
    // Snapshot taken BEFORE the apply (number 0 = no eligible walker, so nothing to log). Not a
    // pointer: the apply can erase the walker (a cost that takes it to 0 loyalty), and then the
    // absence itself is the evidence that the activation fired.
    struct WalkerBefore { int number = 0; std::string name; bool was_active = true; };
    auto walker_before = [&](int number, const std::string& name) -> WalkerBefore
    {
        const Permanent* w = find_walker(number, name);
        if (!w) { return {}; }
        return { w->card.m_number, w->card.m_name.str(), w->loyalty_activated_this_turn };
    };
    auto log_loyalty_if_fired = [&](const WalkerBefore& b, int ability_index, int chosen_x = 0)
    {
        if (!m_logger || b.number == 0 || b.was_active) { return; }
        const Permanent* after = find_walker(b.number, "");
        if (after != nullptr && !after->loyalty_activated_this_turn) { return; }   // did not fire
        const CardDefinition* d = CardDatabase::Instance().Lookup(b.name);
        std::string text = "loyalty";
        if (d && ability_index >= 0
            && ability_index < static_cast<int>(d->params.loyalty_abilities.size()))
        {
            text = "loyalty " + LoyaltyAbilityText(d->params.loyalty_abilities[ability_index]);
            // Liliana of the Dark Realms' searched -3 mode / +1 pick (empty for every other ability).
            const auto& lab = d->params.loyalty_abilities[ability_index];
            if (lab.effect == "swamps_pump_or_shrink_target" || lab.effect == "search_swamp_to_hand")
            { text += LoyaltyChoiceSuffix(lab, chosen_x); }
        }
        text += after ? " (loyalty now " + std::to_string(after->loyalty) + ")"
                      : " (loyalty 0 -> graveyard)";
        m_logger->LogAbility(b.number, b.name, text);
    };
    // Did the last cast_by_name actually cast? ApplyPlanDirect's apply_one RETURNS on a failed
    // payment, before any breakpoint arming, so a cast the executor could not pay must not arm one
    // either: the committed line stamps its breakpoint records by the ordinal of breakpoints that
    // FIRED (rec_bp_ord), and counting an unpaid cast shifts every later segment. Measured:
    // hinata reg d5 s2002 gi25 -- the line's T5 main 2 tries Expressive Iteration unpaid (both
    // worlds fail it), the executor replayed the continuation recorded for the Gamble cast at that
    // failed cast instead, and the verified T5 kill played out as T6.
    // SCOPED TO THE COMMITTED-LINE REPLAY (fd_plan_committed), which is where the lockstep contract
    // lives. The re-solving fallback (no committed line, and the d0 runner) has no rollout twin, and it
    // LEANS on re-solving after a no-op cast to find another play: gating it too cost dragonstorm d0
    // +1351 turns over the overnight tier and dragonstorm searched +4.
    // 2026-10-10: that gate is now MTG_EXEC_FAILED_CAST_NO_RESOLVE (default OFF; an A/B arm only) --
    // re-measured alongside the order fixes that remove most failed Apex casts (see its reader).
    bool last_cast_paid = true;
    // A walker CAST's same-cast loyalty activation (Action::loyalty_ability, a cast rider -- see
    // TurnSolver.h CastRiders). Fires only if the cast HAPPENED (last_cast_paid): the rollout
    // activates inside apply_one's resolution of the cast, so a missed or unpaid walker cast activates
    // nothing there -- here it used to fall through to ApplyCastLoyaltyActivation's by-name search and
    // activate an OLDER same-name walker already on the battlefield. An alt-cost cast (cast_alt) does
    // not update last_cast_paid; no walker has one, and it keeps the old reading.
    auto walker_cast_activation = [&](const Action& a)
    {
        if (a.kind != Action::Kind::CastFromHand || a.loyalty_ability < 0) { return; }
        if (!a.alt_cost && !last_cast_paid) { return; }
        const WalkerBefore b = walker_before(0, a.card_name.str());
        ApplyCastLoyaltyActivation(state, state.active_player_index, -1, a.card_name.str(),
                                   a.loyalty_ability);
        log_loyalty_if_fired(b, a.loyalty_ability);
    };
    auto cast_by_name = [&](const std::string& name, const std::string& tutor_target = "",
                            int chosen_x = 0, int own_targets = 0, int ponder_keep = -1,
                            int crackle_targets = -1,   // -1 = legacy auto-max discount (see Action::crackle_targets)
                            int splice_count = 0,       // Desperate Ritual splice count k (0 = plain cast)
                            const std::string& chosen_float_color = "",  // Apex of Power: searched float colour
                            int enchant_target = 0,      // Aura: searched creature to enchant (0 = none)
                            bool free_cast = false,      // Archangel: spend a banked free cast
                            bool bestow = false,         // Gnarled Scarhide: cast the AURA mode
                            int replicate_count = -1,    // Replicate: the count the PLAN pinned
                                                         // (-1 = greedy-max sink, the autonomous default)
                            int convoke_green = 0,       // Chord of Calling: committed convoke taps
                            int convoke_other = 0,
                            int phyrexian_life = 0,      // Phyrexian ({G/P}): life paid for pips
                            bool evoke = false,          // Evoke (Reveillark): alternate-cost self-sac cast
                            bool adventure = false,      // Adventure (Brightcap Badger): cast the SPELL half
                            bool kicked = false)         // Kicker (Saproling Migration): PAY the kicker
    {
        // The cast's riders (TurnSolver.h CastRiders), TAKEN before any return below: a cast that is
        // held, missed or refused can never leave them armed for a later cast that arms none.
        const CastRiders riders = m_cast_riders.Take();
        // Bruna sweep D: a land Aura naming the DEFERRED karoo waits for it (see karoo_host_auras;
        // lockstep with ApplyPlanDirect's apply_one).
        if (karoo_deferred && enchant_target > 0)
        {
            const CardDefinition* kd = CardDatabase::Instance().Lookup(name);
            bool host_on_bf = false;
            for (const Permanent& hp : state.battlefield)
            { if (hp.card.m_number == enchant_target && !hp.is_token) { host_on_bf = true; break; } }
            if (kd && kd->params.is_land_aura && !host_on_bf)
            { karoo_host_auras.emplace_back(name, enchant_target); last_cast_paid = false; return; }
        }
        Player& ap = state.ActivePlayer();
        // PRE-CAST hand snapshot for the breakpoint drawn-card exemption (lockstep twin of
        // ApplyPlanDirect's apply_one capture). It MUST be taken here rather than where rdb_site is
        // armed: the arming sites run after `cast_by_name(...); resolve_now();`, so by then the
        // cantrip has already drawn and the new card would read as old -- the exact case the
        // exemption exists for. Gated on the levers that read it => ship pays nothing.
        if (TurnSolver::BreakpointHandSnapshotWanted(state))
        { rdb_hand = TurnSolver::HandCardNumbers(state); }
        rdb_top = PlayableTopLandNumber(state);   // the library-top twin (Courser)
        rdb_top_verdict = -1;
        rdb_spell_top = PlayableTopSpellNumber(state);
        rdb_spell_top_verdict = -1;
        rdb_gyeq = TurnSolver::GraveyardEquipmentNumbers(state);   // ...and Forge Anew's
        rdb_bf_verdict = -1;   // ...and the Wave's battlefield-put window
        rdb_bf_credited = riders.land_put.Total() > 0;   // the inert-land fold's credit (rollout twin: cast_put_credit)
        if (BpPutInHandEnabled() && !HumanPlayActive())
        { rdb_bfput = TurnSolver::PutWindowNumbers(state); } else { rdb_bfput.clear(); }
        // Prefer an expiring STAGED copy (Light Up the Stage etc.) over a persistent hand copy, so a
        // committed line that spends the staged copy this turn -- freeing the drawn copy for a later
        // turn -- replays exactly. Mirrors the land-play fix (TryPlaySpecificLand): the burn 6225
        // fd-diverge cast the drawn Skullcrack on T3 and lapsed the staged one, so the committed T4
        // second-Skullcrack line was never realised (predict T4, realise T6). Byte-identical when no
        // staged copy of `name` is in hand.
        // LURRUS: a graveyard cast under a cast permission (CastRiders::gy_cast_source_id) is the SAME
        // real cast, from the graveyard zone -- CastSpellFromHand reads the rider for the zone it
        // re-finds and erases in, re-checks GyCastPermissionLegal before paying and spends it once paid
        // (rollout twin: apply_one with from_graveyard). Every other cast reads the hand, unchanged.
        std::vector<Card>& zone = riders.exile_cast_source_number > 0 ? state.exile
            : riders.gy_cast_source_id >= 0 ? ap.graveyard : ap.hand;
        auto it = zone.end();
        for (auto c = zone.begin(); c != zone.end(); ++c)
        {
            if (c->m_name != name) { continue; }
            if (riders.cast_card_number > 0 && c->m_number != riders.cast_card_number) { continue; }
            if (it == zone.end()) { it = c; continue; }          // first match (fallback)
            // Prefer a staged (expiring) copy over a persistent hand copy, and among staged copies the
            // EARLIEST-EXPIRING one (kept in lockstep with ApplyPlanDirect's apply_one). Byte-identical
            // when no staged copy of `name` is in hand.
            if (c->m_is_staged && (!it->m_is_staged || c->m_staged_expiry < it->m_staged_expiry))
            {
                it = c;
            }
        }
        last_cast_paid = false;
        Card* cast_card = it == zone.end() ? nullptr : &*it;
        if (riders.cast_from_top)
        {
            cast_card = nullptr;
            if ((riders.free_mana_source_number > 0 || PlayableTopSpellNumber(state) != 0) && !ap.library.empty()
                && ap.library.front().m_name == name
                && (riders.cast_card_number == 0 || ap.library.front().m_number == riders.cast_card_number))
            { cast_card = &ap.library.front(); }
        }
        if (cast_card == nullptr) { return; }
        ManaPool available = AvailableManaPool(state);
        // MTG_EXEC_TAP_TRACE=1 (diagnosis only, default off): which permanents this EXECUTOR cast
        // tapped, and the float it left -- the executor-only twin of MTG_FLOAT_TRACE, which prints
        // nothing outside the viewer (its gate is the play hooks).
        static const bool s_exec_tap_trace = EnvOn("MTG_EXEC_TAP_TRACE");
        std::vector<bool> tapped_before;
        if (s_exec_tap_trace)
        {
            for (const Permanent& p : state.battlefield) { tapped_before.push_back(p.tapped); }
            const ManaPool& f0 = state.floating_mana;
            std::fprintf(stderr, "[exec-tap] T%d before %s: float{w%d u%d b%d r%d g%d c%d *%d} untapped:",
                         state.turn_number, cast_card->m_name.str().c_str(), f0.white, f0.blue, f0.black,
                         f0.red, f0.green, f0.colorless, f0.wild);
            for (const Permanent& p : state.battlefield)
            { if (!p.tapped) { std::fprintf(stderr, " %s", p.card.m_name.str().c_str()); } }
            std::fprintf(stderr, "\n");
        }
        const std::string cast_name = cast_card->m_name.str();
        const int         cast_num  = cast_card->m_number;
        const bool        cast_staged = cast_card->m_is_staged;   // MTG_USER_ORDER_TRACE only
        int buyback_rider_num = 0;
        if (tutor_target == "buyback:counter")
        {
            for (const Card& rider : ap.hand)
            {
                if (rider.m_name == riders.remand_by)
                { buyback_rider_num = rider.m_number; break; }
            }
        }
        const int spells_before_buyback = state.spells_cast_this_turn;
        CastSpellFromHand(state, *cast_card, available, 0, tutor_target, chosen_x, own_targets, ponder_keep,
                          crackle_targets, splice_count, chosen_float_color, enchant_target, free_cast,
                          bestow, replicate_count, convoke_green, convoke_other, phyrexian_life, evoke,
                          adventure, kicked, riders);
        // Paid <=> the card left the hand (an unpayable cast leaves it there). An unnumbered card
        // cannot be told apart from a copy, so it keeps the old always-armed reading. A REMANDED cast
        // is paid although the card is back in hand (m_last_cast_remanded, set by CastSpellFromHand).
        const CardDefinition* buyback_def = CardDatabase::Instance().Lookup(cast_name);
        const bool paid_mana_buyback = buyback_def != nullptr
            && IsManaBuyback(*buyback_def, tutor_target)
            && state.spells_cast_this_turn > spells_before_buyback;
        last_cast_paid = cast_num <= 0 || m_last_cast_remanded || paid_mana_buyback
            || (riders.cast_from_top
                ? (ap.library.empty() || ap.library.front().m_number != cast_num)
                : std::none_of(zone.begin(), zone.end(),
                               [&](const Card& c) { return c.m_number == cast_num; }));
        if (paid_mana_buyback && BpPutInHandEnabled())
        {
            TurnSolver::ForgetReturningCard(rdb_hand, cast_num);
        }
        if (buyback_rider_num > 0 && state.spells_cast_this_turn > spells_before_buyback
            && BpPutInHandEnabled())
        {
            TurnSolver::ForgetReturningCard(rdb_hand, buyback_rider_num);
        }
        // MTG_LINE_PAY_AUDIT: a cast of the audited plan that did not happen BECAUSE ITS OWN COST no longer pays
        // on this board (a probe on a copy) -- a payment shortfall, not a legality refusal.
        if (!last_cast_paid && g_line_pay_frame != nullptr && t_lpa_acts)
        {
            for (const Action& x : *t_lpa_acts)
            {
                if (x.kind != Action::Kind::CastFromHand || x.card_name.str() != cast_name) { continue; }
                bool short_now = false;
                {
                    GameState probe = state;
                    RevealLogPause quiet_probe;
                    const CardDefinition* xd = x.def ? x.def : CardDatabase::Instance().Lookup(x.card_name);
                    short_now = !TapForCostDirect(probe, x.cost, xd != nullptr && xd->card.IsCreature());
                }
                if (short_now) { NoteLinePayShort("cast-short", cast_name.c_str()); }
                break;
            }
        }
        // MTG_USER_ORDER_TRACE (diagnostic, default off): every REAL cast, in the order it happened.
        if (UserOrderTraceOn() && !m_in_rollout)
        {
            std::fprintf(stderr, "[uo-cast] gs=%llu t=%d m=%d d=%d card=%s num=%d staged=%d splice=%d paid=%d pool=%d\n",
                         static_cast<unsigned long long>(state.game_seed), state.turn_number,
                         is_pre_combat_main ? 1 : 2, m_lookahead_depth, cast_name.c_str(), cast_num,
                         cast_staged ? 1 : 0, splice_count, last_cast_paid ? 1 : 0, available.Total());
        }
        if (s_exec_tap_trace)
        {
            std::string line = "[exec-tap] T" + std::to_string(state.turn_number) + " " + cast_name + " tapped:";
            for (std::size_t i = 0; i < state.battlefield.size(); ++i)
            {
                const bool was = i < tapped_before.size() ? tapped_before[i] : false;
                if (state.battlefield[i].tapped && !was) { line += " " + state.battlefield[i].card.m_name.str(); }
            }
            const ManaPool& f = state.floating_mana;
            line += "  float{w" + std::to_string(f.white) + " u" + std::to_string(f.blue) + " b" + std::to_string(f.black)
                  + " r" + std::to_string(f.red) + " g" + std::to_string(f.green) + " c" + std::to_string(f.colorless)
                  + " *" + std::to_string(f.wild) + "}";
            std::fprintf(stderr, "%s\n", line.c_str());
        }
    };

    // Cast a spell from hand via its alternative cost (Invigorate / Skyshroud Cutter /
    // Reverent Silence): no mana, the opponent gains alt_lifegain (-> damage with Remedy).
    auto cast_alt = [&](const std::string& name, int alt_lifegain)
    {
        const CastRiders riders = m_cast_riders.Take();   // consume-once, before any return (CastRiders)
        Player& ap = state.ActivePlayer();
        // Same pre-cast snapshot cast_by_name takes -- without it a later put_in_hand_armed()
        // would compare against a STALE hand from an earlier cast and misread the diff.
        if (TurnSolver::BreakpointHandSnapshotWanted(state))
        { rdb_hand = TurnSolver::HandCardNumbers(state); }
        rdb_top = PlayableTopLandNumber(state);   // the library-top twin (Courser)
        rdb_top_verdict = -1;
        rdb_spell_top = PlayableTopSpellNumber(state);
        rdb_spell_top_verdict = -1;
        rdb_gyeq = TurnSolver::GraveyardEquipmentNumbers(state);   // ...and Forge Anew's
        rdb_bf_verdict = -1;   // ...and the Wave's battlefield-put window
        rdb_bf_credited = riders.land_put.Total() > 0;   // the inert-land fold's credit (rollout twin: cast_put_credit)
        if (BpPutInHandEnabled() && !HumanPlayActive())
        { rdb_bfput = TurnSolver::PutWindowNumbers(state); } else { rdb_bfput.clear(); }
        auto it = std::find_if(ap.hand.begin(), ap.hand.end(),
            [&name](const Card& c) { return c.m_name == name; });
        if (it == ap.hand.end()) { return; }
        // Cast-time guard (mirror of the rollout's): a risky alt payload (Reverent Silence)
        // committed by the search may realize on a board where its enabler diverged away
        // (commit-the-line non-convergence, gi=212). Re-check the gate on the realized board;
        // if no enabler survives the wipe and it isn't lethal, SKIP it rather than self-brick.
        const CardDefinition* adef = CardDatabase::Instance().LookupCached(*it);
        if (adef && adef->params.destroy_all_enchantments
            && !ResolveProvider(state).ShouldEmitRiskyAltPayload(state, state.active_player_index, *adef, /*at_cast_time=*/true))
        {
            return;
        }
        ManaPool available = AvailableManaPool(state);
        CastSpellFromHand(state, *it, available, alt_lifegain, "", 0, 0, -1, -1, 0, "", 0, false, false, -1,
                          0, 0, 0, false, false, false, riders);
    };

    // Cast a Retrace card from the graveyard, discarding `discard_lands` lands as the
    // additional cost. The card is removed from the graveyard onto the stack; on
    // resolution EffectHandler::MoveToGraveyard returns it (Retrace does not exile),
    // so it remains available to retrace again on a later turn.
    auto cast_from_graveyard = [&](const std::string& name, int discard_lands,
                                   const std::string& tutor_target)
    {
        Player& ap = state.ActivePlayer();
        // Same pre-cast snapshot cast_by_name takes -- without it a later put_in_hand_armed()
        // would compare against a STALE hand from an earlier cast and misread the diff.
        if (TurnSolver::BreakpointHandSnapshotWanted(state))
        { rdb_hand = TurnSolver::HandCardNumbers(state); }
        rdb_top = PlayableTopLandNumber(state);   // the library-top twin (Courser)
        rdb_top_verdict = -1;
        rdb_spell_top = PlayableTopSpellNumber(state);
        rdb_spell_top_verdict = -1;
        rdb_gyeq = TurnSolver::GraveyardEquipmentNumbers(state);   // ...and Forge Anew's
        rdb_bf_verdict = -1;   // ...and the Wave's battlefield-put window
        rdb_bf_credited = false;   // a graveyard cast carries no land-put credit (Action::rock_mana is hand casts only)
        if (BpPutInHandEnabled() && !HumanPlayActive())
        { rdb_bfput = TurnSolver::PutWindowNumbers(state); } else { rdb_bfput.clear(); }
        auto git = std::find_if(ap.graveyard.begin(), ap.graveyard.end(),
            [&name](const Card& c) { return c.m_name == name; });
        if (git == ap.graveyard.end()) { return; }
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        if (!def) { return; }
        if (!HasGraveyardTutorTarget(state, state.active_player_index, def->params, git->m_number))
        { return; }

        // Pay the mana cost first; abort cleanly (graveyard untouched) if unpayable.
        ManaPool available = AvailableManaPool(state);
        const bool flashback = def->params.flashback_cost.has_value();
        // THE shared graveyard-cast price (the rollout's apply_one and the enumeration read it too).
        ManaCost effective = GraveyardCastSpellCost(*def, state);
        if (AffordAuditOn()) { g_afford_real_attempts.fetch_add(1, std::memory_order_relaxed); }
        if (!available.CanPay(effective))
        { if (AffordAuditOn()) { g_afford_real_fails.fetch_add(1, std::memory_order_relaxed); } return; }
        // Subtype-restricted mana (Giada, Font of Hope): tell the payment layer WHICH spell is
        // being paid for, so a source that may only cast an Angel spell is never spent on a Human
        // Cleric. Inert unless some loaded card carries mana_only_subtype.
        SpellSubtypePayScope _ssps(&def->card);
        if (!TapForCost(state, effective, available, def->card.IsCreature()))
        { if (AffordAuditOn()) { g_afford_real_fails.fetch_add(1, std::memory_order_relaxed); } return; }

        // Additional cost: discard `discard_lands` land cards from hand to the graveyard.
        // WHICH land is provider-owned (RetraceDiscardCandidates), the SAME hook the rollout asks
        // in TurnSolver's retrace path. This site used to walk the hand and take the first land
        // itself, which was byte-identical only because the base rule is also first-in-hand-order:
        // the instant a provider ranked these, the rollout would have planned against one land and
        // the executor discarded another, and the projection would silently stop matching the game
        // it was projecting. Same lockstep requirement as Land's Edge's pitch order.
        // (claude-play executes retrace via TurnSolver::ApplyPlan, where the human chooser lives.)
        for (int discarded = 0; discarded < discard_lands; ++discarded)
        {
            std::vector<int> lands;
            for (int i = 0; i < static_cast<int>(ap.hand.size()); ++i)
            {
                const CardDefinition* hdef = CardDatabase::Instance().Lookup(ap.hand[i].m_name);
                if (hdef ? hdef->card.IsLand() : ap.hand[i].IsLand()) { lands.push_back(i); }
            }
            if (lands.empty()) { break; }
            const std::vector<int> ranked =
                ResolveProvider(state).RetraceDiscardCandidates(state, state.active_player_index, lands);
            const int pick = ranked.empty() ? lands.front() : ranked.front();
            // MTG_TRACE=retrace: how often this decision happens and how CONTENDED it is. `cands`
            // is the width the ranking has to justify; `diff` says the ranking actually moved the
            // pick off hand order. Without these a null A/B cannot be told apart from a rule that
            // never fires -- the trap this deck's Land's Edge pitch fell into (97.6% of pitches
            // burn the whole hand, so the order was unobservable).
            TRACE("retrace", "T%d cands=%zu diff=%d -> %s", state.turn_number, lands.size(),
                  pick != lands.front() ? 1 : 0, ap.hand[pick].m_name.str().c_str());
            if (m_logger) { m_logger->LogDiscard(ap.hand[pick].m_number, ap.hand[pick].m_name); }
            // THE SHARED DISCARD HOOK (Vampires A1). A land never has madness, so the queue stays
            // empty; routed for uniformity (every real discard goes through the hook).
            std::vector<MadnessPending> mq;
            DiscardCardFromHand(state, state.active_player_index, pick, &mq, name);
            ResolvePendingMadness(state, mq, MadnessWindowNow(state), MadnessPin{}, name);
        }

        // Remove the source from the graveyard (re-find: push_back above may reallocate).
        git = std::find_if(ap.graveyard.begin(), ap.graveyard.end(),
            [&name](const Card& c) { return c.m_name == name; });
        int number = (git != ap.graveyard.end()) ? git->m_number : 0;
        if (git != ap.graveyard.end()) { ap.graveyard.erase(git); }

        StackEntry entry;
        entry.type             = StackEntry::EntryType::Spell;
        entry.source           = def->card;
        entry.source.m_number  = number;
        entry.controller_index = state.active_player_index;
        entry.cast_with_flashback = flashback;
        if (def->params.rebound) { entry.cast_from_hand = false; }   // a graveyard cast never rebounds (CR 702.88a)
        // Flashback uses the same fixed target pin as a hand cast. Without it,
        // Calibrated Blast reveals and bottoms cards but deals no damage on resolution.
        if (FixedTargetedBurn(*def) && FixedBurnSearchEnabled(state))
        {
            FixedBurnPin pin;
            if (!PrepareFixedBurnPin(state, state.active_player_index, *def,
                                     tutor_target, pin)) { return; }
            entry.tutor_target = WithFixedBurnPin(tutor_target, pin);
        }
        // Increasing Ambition (tutor_count_from_graveyard): the flashback pair axis's searched package rides the
        // graveyard cast's tutor_target to PerformTutorCountFromGraveyard (lockstep with the rollout's
        // GyCastTutorTarget). Param-gated: every other graveyard cast is unchanged.
        if (def->params.tutor_count_from_graveyard > 0) { entry.tutor_target = tutor_target; }
        // Throes of Chaos targets nothing; future graveyard casts with other
        // target kinds need the corresponding CastSpellFromHand targeting path.

        if (m_logger) { m_logger->LogCastSpell(number, name, effective.ToString() + (flashback ? " (flashback)" : " (retrace)")); }
        // A graveyard cast IS a cast: the storm / mana-value counters and the main-2 stager stamp, exactly as
        // CastSpellFromHand books them. The rollout's apply_one always did (its graveyard casts share the
        // hand cast's per-cast block), so this site under-counted against it -- an executor/rollout drift
        // for every retrace / flashback cast, found by test_spirits_souls (Spirits integrator B, 2026-11-13).
        ++state.spells_cast_this_turn;
        state.mv_cast_this_turn += def->card.m_mana_cost.ManaValue();
        if (m_exec_post_combat) { NoteMain2StagerCast(state, *def); }
        state.stack.push_back(std::move(entry));
        int ascension_copies = 0;
        FireOnCastTriggers(state, *def, effective.ManaValue(), &ascension_copies);   // the retrace cost paid above
        FireProwess(state, *def);
        // A retrace cast is a cast: its cascade fires exactly as a hand cast's does (this is
        // Throes of Chaos's ONLY effect -- since cascade moved to cast-trigger entries, this
        // call is what keeps retrace-cast Throes cascading at all). Its ripple chain carries no plan
        // pin (no retrace card shares a list with a ripple source): stamped UNPINNED.
        StampRippleScript(state, *def, false, -1, -1, 0, 0, 0, 0);
        EffectHandler::PushCastTriggers(state, *def, state.active_player_index, number, ascension_copies);
    };

    // ONE dispatch for a CastFromGraveyard action. A LURRUS cast (gy_cast_source_id >= 0) is a REAL cast
    // through cast_by_name with the action's riders -- costs, on-cast triggers, the stack and every ETB,
    // exactly as a hand cast (rollout twin: apply_one with from_graveyard and the same riders). A
    // retrace cast keeps the bare retrace path above, unchanged.
    auto cast_gy_action = [&](const Action& a)
    {
        if (a.gy_cast_source_id >= 0)
        {
            m_cast_riders = CastRiders::Of(a);
            cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep,
                         a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target,
                         a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other,
                         a.phyrexian_life, a.evoke, a.adventure, a.kicked);
            return;
        }
        cast_from_graveyard(a.card_name, a.discard_lands, a.tutor_target.str());
    };

    // Note whether an action casts a draw-engine spell (DrawUntilNonland / cascade /
    // a staging draw like Light Up the Stage); the caller gives a second pass so the
    // AI can play the newly drawn/staged cards. stages_cards is included so a spell
    // like Light Up the Stage gets the same draw-breakpoint the rollout's
    // ApplyPlanDirect already models (cast the draw spell, then re-solve and cast the
    // freshly revealed cards with the remaining mana). See stage_draw_break below.
    auto creature_tutor_replan = [&](const CardDefinition& d)
    { return AcqResolveEnabled()
          && ResolveProvider(state).PostCreatureTutorBreakpoint(state, d); };
    auto note_draw_engine = [&](const std::string& name)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        if (d && (d->tmpl == CardTemplate::DrawUntilNonland || d->params.cascade_max_mv > 0
                  || d->params.shuffle_reveal_freecast || d->params.etb_exile_until_nonland
                  || d->params.stages_cards || d->params.impulse_exile > 0
                  // Zada/Mirrorwing trick with a draw payload -- or a Treasure payload (Gold
                  // Rush), whose tokens are same-turn mana: a magnet fan-out mass-draws (or
                  // mass-mints Treasures), so the depth-0 executor gets a second pass to cast the
                  // freshly drawn/funded cards -- mirroring the rollout's deferred (site-3)
                  // post-cast re-solve. At depth>0 the committed line's recorded breakpoint
                  // script covers it (TakeTurn returns false under full-depth regardless of this
                  // flag).
                  // MTG_MINT_CREDIT_EXACT: a Treasure-only payload takes no second pass -- the d0
                  // greedy prices the mint in-plan (MintPayloadOpensBreakpoint, lockstep with the
                  // rollout's arming site).
                  || (d->params.solo_target_trick
                      && (d->params.cast_draw > 0
                          || (d->params.creates_treasures > 0 && MintPayloadOpensBreakpoint())))
                  // MTG_ACQ_RESOLVE (mid-phase acquisition family): a tutor-to-hand fetch or a
                  // staged-exile dig acquires same-phase-castable material, so the depth-0
                  // executor gets the same second pass the rollout's deferred re-solve models.
                  // This clause was MISSING while is_draw_engine below had it -- depth-0 never
                  // re-solved after a tutor, so the fetched card (Sylvan Scrying -> Forbidden
                  // Orchard as the deferred drop) waited a turn (found in the Creature Giving
                  // review, 2026-08-19).
                  || creature_tutor_replan(*d)
                  || (AcqResolveEnabled()
                      && (d->params.damage_equals_top_mv || d->params.tutor_to_hand))
                  // MTG_TOP_RESOLVE: a tutor-to-top (Worldly Tutor) re-arms the top-of-library
                  // consumers, so the depth-0 executor gets the same second pass the rollout's
                  // deferred re-solve arms -- the USER's "cast Worldly Tutor -> now activations
                  // and Turntimber can be cast", always taken at d0 when affordable.
                  || (TopResolveActive(state) && d->params.tutor_to_top)
                  // MTG_ACQ_DIG: an ETB dig (Acclaimed Contender) puts a same-phase-castable
                  // card in hand at resolution, so the depth-0 executor gets the same second
                  // pass the rollout's deferred re-solve arms. Cast path only (see flag note).
                  || (AcqDigEnabled() && d->params.etb_dig_count > 0)
                  // BREAKPOINT SITE 6 -- an Equipment entering under a Puresteel Paladin draws,
                  // and until this clause existed the drawn card could not be cast in the phase
                  // that drew it (0 of 150 games ever did). Depth 0 gets the second pass here;
                  // depth > 0 replays the committed continuation through the post-loop catch-all
                  // (`fd_plan_committed && !bp_replayed` below), which is the same point in the
                  // turn the rollout's deferred re-solve runs at -- after the trailing Equip /
                  // Stoneforge / Balan passes. Deliberately NOT added to is_draw_engine: that hook
                  // fires INLINE at the cast, i.e. BEFORE those passes, and equip costs move with
                  // metalcraft, so the two worlds would price the continuation differently.
                  // State-keyed, unlike every other clause here, because the draw is the WATCHER's
                  // -- see TurnSolver::EquipmentDrawBreakpoint. Evaluated pre-resolution, which is
                  // right: the Paladin has to be out ALREADY for its trigger to see this enter.
                  || TurnSolver::EquipmentDrawBreakpoint(state, *d)))
        { cast_draw_engine = true; }
    };

    // THE GENERAL RULE, executor half (MTG_BP_PUT_IN_HAND; see EngineFlags.h and the TurnSolver
    // twin at the end of apply_one). Both lists above are PRE-resolution predicates on the card's
    // NAME, which is precisely why they need a clause per card family and keep missing one -- today
    // the whole etb_self_draw family (Ice-Fang Coatl, Arcum's Astrolabe). This asks the outcome
    // instead, so it must run AFTER resolve_now(): did the hand gain a card?
    //
    // `rdb_hand` is the pre-cast snapshot cast_by_name already takes, and the rollout's
    // `hand_at_cast` is the same observation on the same state -- which is what keeps the two worlds
    // counting the SAME breakpoints. A class one world counts and the other does not shifts every
    // later bp_at index and silently changes play.
    //
    // It serves BOTH consumers, so it must be called unconditionally rather than short-circuited
    // behind `s_full_depth`: the return value arms the full-depth breakpoint, and the side effect is
    // note_draw_engine's twin -- the depth-0 post-cast second pass.
    auto put_in_hand_armed = [&](const std::string& name) -> bool
    {
        if (!BpPutInHandEnabled())                        { return false; }
        // ONLY where no param-keyed class claims the cast -- the SAME gate the rollout's arming
        // uses, so the two worlds agree on the site NUMBER and not merely on the existence of a
        // breakpoint. Without it this hook armed the executor at full depth for solo_target_trick
        // casts the search had armed as site 5 (is_draw_engine does not list that class; the
        // committed-continuation catch-all covers it), and Mirrorwing d3 lost 0.1266 at every
        // budget.
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        if (d == nullptr || TurnSolver::ParamKeyedDrawClass(state, *d)) { return false; }
        // A new playable land on the library TOP is the same rule's other half (Courser of Kruphix;
        // rollout twin: the end of apply_one) -- the shared TopLandNewlyPlayable.
        const bool top_new = rdb_top_verdict >= 0 ? rdb_top_verdict == 1
                           : TurnSolver::TopLandNewlyPlayable(rdb_top, state, karoo_deferred);
        const bool spell_top_new = rdb_spell_top_verdict >= 0 ? rdb_spell_top_verdict == 1
                                : TopSpellNewlyPlayable(rdb_spell_top, state);
        // ...and a graveyard Equipment returned to the battlefield (Forge Anew; rollout twin: the
        // same OR at the end of apply_one) -- the shared EquipmentReturnedFromGraveyard.
        const bool gyeq_new = TurnSolver::EquipmentReturnedFromGraveyard(rdb_gyeq, state);
        const bool hand_new = TurnSolver::HandGainedACard(rdb_hand, state);
        // ...and a card permanent PUT onto the battlefield (Genesis Wave; rollout twin: the same OR at
        // the end of apply_one) -- the shared CastPutACardPermanent, frozen across exec_slot_hook.
        const bool put_new  = !rdb_bfput.empty()
                           && (rdb_bf_verdict >= 0 ? rdb_bf_verdict == 1
                                                   : TurnSolver::CastPutACardPermanent(rdb_bfput, state, name,
                                                                                       rdb_bf_credited));
        if (!hand_new && !top_new && !spell_top_new && !gyeq_new && !put_new) { return false; }
        // A PUT-ONLY arming binds the EMPTY hand snapshot, exactly as the rollout does (see its note):
        // the continuation exists for OLD hand cards, which a snapshot would read as declined.
        if (!hand_new && !top_new && !spell_top_new && !gyeq_new) { rdb_hand.clear(); }
        cast_draw_engine = true;
        return true;
    };

    // True for a draw spell that stages cards (e.g. Light Up the Stage). After casting
    // one we must STOP executing the rest of this pass's plan and defer it to the
    // second pass: the staged cards are revealed only after the spell resolves, and
    // they compete for the same mana as the plan's remaining spells. Continuing the
    // plan here would spend that mana (the rollout instead re-solves post-draw and
    // lets the planned spell fall away when the freshly revealed cards are better),
    // so the second pass re-solves from the post-draw state with the mana intact.
    auto stage_draw_break = [&](const std::string& name) -> bool
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        // Apex of Power stages 7 this-turn exiles that compete for the same mana as the plan's
        // remaining spells -> break here and re-solve post-exile, exactly like a stages_cards spell.
        return d && (d->params.stages_cards || d->params.impulse_exile > 0);
    };

    // A spell whose resolution reveals new cards to play (Light Up the Stage staging,
    // Treasure Hunt's DrawUntilNonland, cascade) -- the same set ApplyPlanDirect
    // re-solves after.
    auto is_draw_engine = [&](const std::string& name) -> bool
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        return d && (d->tmpl == CardTemplate::DrawUntilNonland || d->params.cascade_max_mv > 0
                     || d->params.shuffle_reveal_freecast || d->params.etb_exile_until_nonland
                     || d->params.stages_cards || d->params.expressive_iteration
                     || d->params.impulse_exile > 0
                     // Soulfire's staged exile / tutor fetch (MTG_ACQ_RESOLVE): the rollout arms a
                     // deferred re-solve after these, so the executor must classify them the same
                     // way or the committed continuation replays at the wrong breakpoint.
                     || creature_tutor_replan(*d)
                     || (AcqResolveEnabled()
                         && (d->params.damage_equals_top_mv || d->params.tutor_to_hand))
                     // MTG_TOP_RESOLVE: the tutor-to-top reset arms the rollout's deferred
                     // re-solve (TurnSolver twin), so full-depth replay must classify it the
                     // same way or the committed continuation replays at the wrong breakpoint.
                     || (TopResolveActive(state) && d->params.tutor_to_top)
                     // (MTG_BP_ETB_DIG, default ON: the full-depth dig breakpoint arrives through
                     // put_in_hand_armed -- site 10 -- not through this list; see EngineFlags.h.)
                     // MTG_ACQ_DIG is deliberately ABSENT here: the lever is depth-0-only
                     // (note_draw_engine above) -- the rollout never arms a dig breakpoint,
                     // so classifying one here would desync full-depth replay. See the
                     // rejected searched-depth arm at TurnSolver's PerformEtbDig site.
                     // SITE 6 is present only in the INLINE (partition) mode, and for exactly the
                     // reason the ACQ_DIG note gives: in that mode the rollout DOES arm at the cast,
                     // so the executor must classify it the same way or the committed continuation
                     // replays at the wrong breakpoint. In the deferred mode the rollout arms after
                     // every main cast instead, and the end-of-turn catch-all is the matching hook.
                     || (TurnSolver::EquipmentDrawBreakpointInline()
                         && TurnSolver::EquipmentDrawBreakpoint(state, *d)));
    };

    // The DEFERRED acquisition classes inside is_draw_engine: Soulfire's staged dig and the tutor
    // fetch (MTG_ACQ_RESOLVE), and the tutor-to-top reset (MTG_TOP_RESOLVE). ApplyPlanDirect does
    // NOT resolve these at the cast -- it arms deferred_cantrip_resolve, casts the rest of the
    // plan, and only then runs the continuation (the plain-cantrip shape). So at a main-plan cast
    // the executor must not replay or re-solve them inline either: a committed segment replays
    // through the end-of-main catch-all, and the no-commit fallback re-solves at the same point
    // (acq_pending below). Replaying inline cast the plan's remaining spells AFTER the
    // continuation, where its untaps / fetched mana made affordable casts the search had scored
    // as unaffordable -- the realised turn then spent the mana its committed kill needed (hinata
    // reg d5 s2002 gi25: Soulfire -> [Spasm untap, Gamble] inline, then Expressive Iteration +
    // Ornithopter ate the T5 Spasm+Crackle mana; committed T5, realised T6). An inline draw-engine
    // class on the same card keeps its inline replay (the search arms that one at the cast).
    //
    // SEARCHED DECISIONS ONLY (m_lookahead_depth > 0). The deferral exists to keep the executor in
    // lockstep with a SEARCH's recorded/scored line; the depth-0 runner has no line to match, and
    // there the inline re-solve at the cast is the better policy -- it adapts the rest of the plan
    // to what the acquisition fetched. Deferring at d0 (s_full_depth is true at every depth: it
    // only means "not MTG_LEGACY_SEARCH") made 20 hinata_d0 tier games a turn or more slower.
    auto acq_deferred = [&](const std::string& name) -> bool
    {
        if (m_lookahead_depth <= 0) { return false; }
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        if (d == nullptr) { return false; }
        const bool deferred = creature_tutor_replan(*d)
                           || (AcqResolveEnabled()
                               && (d->params.damage_equals_top_mv || d->params.tutor_to_hand))
                           || (TopResolveActive(state) && d->params.tutor_to_top);
        if (!deferred) { return false; }
        const bool inline_class = d->tmpl == CardTemplate::DrawUntilNonland
                               || d->params.cascade_max_mv > 0 || d->params.shuffle_reveal_freecast
                               || d->params.etb_exile_until_nonland || d->params.stages_cards
                               || d->params.expressive_iteration || d->params.impulse_exile > 0
                               || (TurnSolver::EquipmentDrawBreakpointInline()
                                   && TurnSolver::EquipmentDrawBreakpoint(state, *d));
        return !inline_class;
    };

    // SCRIPTED draw breakpoint for COMMIT-THE-LINE replay (MTG_FULL_DEPTH): cast the
    // EXACT cards the search recorded (plan.breakpoint_actions / Action::breakpoint_casts)
    // after a draw engine revealed them, instead of RE-SOLVING from the post-draw state.
    // The earlier re-solve diverged from the search on land-drop/mana state (it could
    // play a phantom extra land, or fail to afford a card the search had), so the realised
    // turn missed wins the search had verified within the horizon (e.g. Treasure Hunt +
    // Land's Edge: the search's breakpoint cast Land's Edge and discarded the drawn lands
    // for lethal, but the real re-solve left Land's Edge in hand). Replaying the verbatim
    // script keeps the real game in lockstep with the committed line. Recurses on each
    // recorded cast's own nested breakpoint_casts (a recorded draw engine that revealed
    // further cards). See project-full-depth-search (TH oracle class).
    // Forward-declared (assigned with the trailing pass below) so both continuation replays can
    // dispatch a continuation's BOARD ACTIVATIONS -- lockstep twins of ApplyPlanDirect's
    // apply_continuation_activations, which records them and applies them after the casts.
    std::function<void(const std::vector<Action>&)> exec_trailing_activations;
    // Continuation activations reached before the phase's own trailing pass are QUEUED and run in it
    // -- the lockstep twin of ApplyPlanDirect's pending_cont_acts (USER 2026-10-04: equips at the
    // END of main 1). After that pass they apply at once.
    std::vector<Action> pending_cont_acts;
    bool                main_trailing_done = false;
    auto exec_collected_orchard_prefix = [&](TurnSolver::Plan& cp, bool include_flat = true)
    {
        if (!cp.orchard_collection_prefix && (!include_flat || HumanPlayActive())) { return; }
        TurnSolver::AssignOrchardFloatColors(state, cp.actions);
        if (!cp.orchard_collection_prefix)
        {
            for (const Action& tap : cp.actions)
            { if (TurnSolver::IsOrchardPreCastTap(tap)) { exec_trailing_activations(std::vector<Action>{tap}); } }
            return;
        }
        for (const Action& tap : cp.orchard_collection_prefix->taps)
        { exec_trailing_activations(std::vector<Action>{tap}); }
        TurnSolver::RebindCollectedOrchardHand(state, cp);
    };
    auto exec_continuation_activations = [&](const std::vector<Action>& acts)
    {
        if (main_trailing_done) { exec_trailing_activations(acts); return; }
        for (const Action& a : acts)
        { if (TurnSolver::IsTrailingActivation(a.kind)) { pending_cont_acts.push_back(a); } }
    };
    auto exec_continuation_trailing = [&](const TurnSolver::Plan& cp, bool inline_now)
    {
        std::vector<Action> remaining;
        for (const Action& a : cp.actions)
        {
            const bool preapplied = cp.orchard_collection_prefix
                ? TurnSolver::IsCollectedOrchardPrefixAction(cp, a)
                : !HumanPlayActive() && TurnSolver::IsOrchardPreCastTap(a);
            if (!preapplied) { remaining.push_back(a); }
        }
        if (inline_now) { exec_trailing_activations(remaining); }
        else { exec_continuation_activations(remaining); }
    };
    // A live continuation's reveal outlets PINNED BEFORE ITS CASTS (position 0; LifegainHeliodCombo's Martyr
    // of Sands -- its site-9 continuation starts right after its own cast): run right before the cast loop,
    // after the land and precasts. Lockstep twin of ApplyPlanDirect's apply_continuation_plan pre-run; the
    // continuation's trailing dispatch then skips the spent outlet. A plan without one: a field test per action.
    auto exec_cont_reveal_precast = [&](const TurnSolver::Plan& cp)
    {
        if (cp.cont_canon) { return; }
        for (const Action& ra : cp.actions)
        {
            if (TurnSolver::RevealOutletSlot(ra) != 0 || TurnSolver::PositionedRevealOutletSpent(state, ra)) { continue; }
            if (TurnSolver::RevealOutletPrecastSkip(state, cp.actions, ra)) { continue; }   // MTG_MARTYR_SAC_FIRST
            exec_trailing_activations(std::vector<Action>{ ra });
        }
    };
    std::function<void(const std::vector<Action>&)> replay_recorded =
        [&](const std::vector<Action>& recs)
    {
        exec_section_reset();   // a breakpoint decision point (twin of bp_searched_plan's reset)
        // MTG_LINE_PAY_AUDIT (measurement only; Maze's End F5): the RECORDED continuation is a mid-line re-plan
        // exactly like resolve_draw_breakpoint's (which notes "carried:" / "resolve:"), so a top-level step it
        // left short is classified CONT, not priced against the top-level bill it changed.
        if (g_line_pay_frame != nullptr && !g_line_pay_frame->rollout)
        {
            if (!t_lpa_rec_s0.has_value()) { t_lpa_rec_s0 = state; }   // the recorded steps' pricing board
            std::string d = "recorded:";
            bool first = true;
            for (const Action& ca : recs)
            {
                d += (first ? "" : ",") + ca.card_name.str();
                if (ca.kind != Action::Kind::CastFromHand) { d += "(act)"; }
                first = false;
            }
            g_line_pay_frame->cont_acts.push_back(d);
            if (!recs.empty()) { g_line_pay_frame->cont_spent = true; }
        }
        if (EnvOn("MTG_FD_TRACE"))
        {
            std::fprintf(stderr, "[replay-bp] turn=%d recs=%d:", state.turn_number, (int)recs.size());
            for (const Action& a : recs) { std::fprintf(stderr, " %s", a.card_name.c_str()); }
            std::fprintf(stderr, "\n");
        }
        // The just-resolved staging spell put its revealed cards into staged_cards (the
        // real resolution path), but the cast helpers only see the hand. Merge unexpired
        // staged cards into hand first (mirroring the top-of-TakeTurn merge and
        // ApplyPlanDirect staging directly into hand) so cast_by_name can find them.
        Player& rp = state.ActivePlayer();
        std::vector<StagedCard> snap = rp.staged_cards;
        rp.staged_cards.clear();
        for (StagedCard& sc : snap)
        {
            if (sc.expiry_turn < state.TurnSeq()) { continue; }
            sc.card.m_is_staged     = true;
            sc.card.m_staged_expiry = sc.expiry_turn;
            EnterHand(state, state.active_player_index, sc.card, HandEntryReason::StagedMerge);
        }

        // CONTINUATION TRAITS (lockstep with ApplyPlanDirect's deferred-continuation apply): pay
        // the recorded continuation under PlanTraits computed from ITS actions, not the main
        // plan's still-open scopes (the mirrorwing gi43 divergent-payment class -- see
        // resolve_draw_breakpoint's twin install). Null scope (levers off) = unchanged.
        PlanTraits _rec_traits;
        if (PlanTraitsWanted()) { _rec_traits = TurnSolver::ComputePlanTraits(state, recs); }
        // LOCKSTEP #8: a record carries the scope the rollout PAID it under (Action::rec_mana_casts
        // / rec_pump_target, stamped under MTG_BP_REPLAY_COST). The rollout's scope was the whole
        // continuation it planned; the records at this nesting level can be a strict subset of
        // that (a nested breakpoint realised the planned tail one level down), so traits derived
        // from the records alone read FEWER mana casts and arm the one-shot hold the rollout never
        // had (Mirrorwing seed 3100 T4: committed kill, realised nothing). Recorded values win;
        // an unrecorded (0) field keeps the derived one.
        int rec_mc = 0, rec_pt = 0;
        for (const Action& a : recs)
        {
            // Exact step metadata belongs to that payment, not the surrounding section.
            if (a.rec_payment_traits) { continue; }
            rec_mc = std::max(rec_mc, a.rec_mana_casts);
            if (rec_pt == 0 && a.rec_pump_target != 0) { rec_pt = a.rec_pump_target; }
        }
        if (PlanTraitsWanted() && rec_mc > 0) { _rec_traits.mana_casts = rec_mc; }
        // MTG_ACT_HOLD_OUTER (third of three continuation installs -- the RECORD replay). Same
        // reasoning as the other two: the records are the continuation, and the main plan's unfired
        // trailing activations still own their {T} while these casts are paid.
        if (PlanTraitsWanted())
        { TurnSolver::CarryPendingActivations(_rec_traits, CurrentPlanTraits()); }
        PlanTraitsScope  _rec_scope(PlanTraitsWanted() ? &_rec_traits : nullptr);
        TapKeepLastScope _rec_keep(PumpTargetHoldEnabled()
                                       ? (rec_pt != 0 ? rec_pt : _rec_traits.pump_target_card) : 0);
        if (BpTraceEnabled())   // MTG_BP_TRACE: the replay's trait scope, for the rollout diff
        {
            std::fprintf(stderr, "[bp-traits] exec  T%d cont: wanted=%d mana_casts=%d pump_target=%d magnet=%d mult=%d attack=%d mid=%d acts=%d\n",
                         state.turn_number, PlanTraitsWanted() ? 1 : 0, _rec_traits.mana_casts,
                         _rec_traits.pump_target_card, _rec_traits.copy_magnet_live ? 1 : 0,
                         _rec_traits.bodies_are_multipliers ? 1 : 0, _rec_traits.attack_matters ? 1 : 0,
                         _rec_traits.mid_turn_casts ? 1 : 0, static_cast<int>(recs.size()));
        }

        // The continuation's during-cast pins (ContPins), recorded by ApplyPlanDirect's
        // ContPinFrame onto the first action of each continuation. Reset on EVERY tagged action: an
        // empty tag is how a later pin-less continuation stops an earlier one's pins leaking forward.
        std::optional<ContPinScope> rec_pins;
        int rec_scry = -1;
        int rec_bounce = -1;
        std::vector<Action> rec_acts;   // board activations, dispatched after the casts (below)
        // The records' CAST SECTION (CastSectionUnlock -- lockstep with the rollout's
        // apply_plan_actions, which applied this continuation): opened at the first cast-like record
        // (the land and precasts come first in both worlds), fired again after each non-sacrifice
        // hand cast or Vial put -- AFTER that cast's own nested replay, as the rollout fired it after
        // apply_one returned -- and closed before the trailing activations. A Greaves move recorded
        // with an Aura that targets the creature it leaves therefore lands BEFORE the Aura, not
        // after it (Bruna s5005 gi759). One section per recorded continuation: the end-of-main
        // catch-all can hand several main-level segments over at once (Action::rec_bp_ord), and the
        // rollout applied each in its own apply_plan_actions.
        std::vector<Action> rec_unlock_acts;   // the open section's records (outlives rec_unlock)
        std::optional<CastSectionUnlock> rec_unlock;
        int rec_unlock_ord = 0;
        // The SITE-9-AFTER-DEFERRED segment being replayed (Action::rec_s9d_seg; null = the continuation's own
        // records). A section covers ONE segment's records, as the rollout's apply_continuation_plan covered one
        // continuation's actions. Records with no segment stamp are all null, so this filter is the old one.
        std::shared_ptr<const PlanTraits> rec_seg;
        bool rec_seg_opened = false;
        auto rec_section = [&](int ord)
        {
            if (rec_unlock && rec_unlock_ord == ord) { return; }
            rec_unlock.reset();
            rec_unlock_acts.clear();
            for (const Action& r : recs)
            { if (r.rec_bp_ord == ord && r.rec_s9d_seg == rec_seg) { rec_unlock_acts.push_back(r); } }
            rec_unlock.emplace(state, rec_unlock_acts);
            rec_unlock_ord = ord;
            rec_seg_opened = true;
        };
        if (UserOrderTraceOn() && !m_in_rollout)   // MTG_USER_ORDER_TRACE (diagnostic)
        {
            std::vector<int> ro;
            for (int i = 0; i < static_cast<int>(recs.size()); ++i)
            { if (recs[i].kind == Action::Kind::CastFromHand && !recs[i].sacrifice_land) { ro.push_back(i); } }
            TraceUserCastOrder(state, recs, ro, "replay", is_pre_combat_main);
        }
        // The LINE HOLD each recorded cast was paid under (Action::rec_line_hold), installed at the cast and kept
        // through the rest of its cast section -- the twin of ApplyPlanDirect's continuation line (cont_line_armed),
        // which the rollout's apply_plan_actions bound for that whole section. The executor's own cast decrements it
        // exactly as the rollout's did. Closed where the section closes (a dig, the end of the records).
        std::optional<LineUnpaidCostScope>  rec_luc;
        std::optional<LineOpensUnseenScope> rec_lou;
        std::optional<LineReducerCreditScope> rec_lrc;   // MTG_CONT_LINE_KEEP: the seed the cast was paid under
        std::optional<LineSeqScope> rec_lsq;             // MTG_CONT_LINE_SEQ: ...and the sequence
        auto rec_line_close = [&]() { rec_lsq.reset(); rec_lrc.reset(); rec_lou.reset(); rec_luc.reset(); };
        // A segment's board activations, dispatched under the continuation traits the rollout applied that
        // segment under (Action::rec_s9d_seg) -- the continuation's own segment keeps the records' scope above.
        auto rec_flush_acts = [&]()
        {
            if (rec_acts.empty()) { return; }
            std::optional<PlanTraitsScope>  seg_traits;
            std::optional<TapKeepLastScope> seg_keep;
            if (rec_seg && PlanTraitsWanted())
            {
                seg_traits.emplace(rec_seg.get());
                seg_keep.emplace(PumpTargetHoldEnabled() ? rec_seg->pump_target_card : 0);
            }
            exec_continuation_activations(rec_acts);
            rec_acts.clear();
        };
        for (const Action& a : recs)
        {
            if (a.kind == Action::Kind::MainPreparation)
            {
                if (!a.rec_main_preparation)
                { throw std::logic_error("missing recorded main preparation"); }
                TurnSolver::Plan current; current.main_preparation = a.rec_main_preparation;
                restart_main_preparation(current); // unwind every old scope before committing a real choice
                throw std::logic_error("recorded main preparation did not restart");
            }
            // SEGMENT BOUNDARY (MTG_SITE9_AFTER_DEFERRED): the rollout finished the previous continuation -- its
            // cast section (opened up front even when it cast nothing), its line, then its board activations --
            // before it applied the site-9 continuation these records begin. Close it the same way here.
            if (a.rec_s9d_seg != rec_seg)
            {
                if (!rec_seg_opened && a.rec_s9d_seg) { rec_section(recs.front().rec_bp_ord); }
                rec_unlock.reset();
                rec_line_close();
                rec_flush_acts();
                rec_seg = a.rec_s9d_seg;
                rec_seg_opened = false;
            }
            // Inline continuations can inherit an outer scope with fewer casts and no
            // pending cycle. Re-deriving from their realized records invents a different
            // hold (s131117: Ponder strands a filter's last feeder). Restore the actual
            // payer scope, including explicit null/zero, through resolution and recursion.
            // Dig scopes are installed below AFTER earlier queued activations are flushed.
            std::optional<PlanTraitsScope> record_traits;
            std::optional<TapKeepLastScope> record_keep;
            if ((a.kind == Action::Kind::CastFromHand || a.kind == Action::Kind::CastFromGraveyard)
                && a.rec_payment_traits.has_value())
            {
                record_traits.emplace(a.rec_payment_traits->get());
                record_keep.emplace(a.rec_pump_target);
            }
            if (a.cont_pins)
            {
                rec_pins.reset();
                rec_pins.emplace(a.cont_pins.get(), state);
                rec_scry = a.cont_pins->scry;
                rec_bounce = a.cont_pins->bounce;
            }
            if (a.kind == Action::Kind::CastFromHand || a.kind == Action::Kind::CastFromGraveyard
                || a.kind == Action::Kind::ActivateVial)
            {
                if (rec_unlock && rec_unlock_ord != a.rec_bp_ord) { rec_line_close(); }   // a new section: its own line
                rec_section(a.rec_bp_ord);
            }
            if ((a.kind == Action::Kind::CastFromHand || a.kind == Action::Kind::CastFromGraveyard) && a.rec_line_hold)
            {
                rec_line_close();
                rec_luc.emplace(a.rec_line_hold->unpaid);
                rec_lou.emplace(a.rec_line_hold->opens_unseen);
                if (a.rec_line_hold->keep_set && ContLineKeepOn())
                {
                    rec_lrc.emplace(a.rec_line_hold->keep_credit, a.rec_line_hold->keep_nc_mv,
                                    a.rec_line_hold->keep_bound);
                }
                if (a.rec_line_hold->seq_set && ContLineSeqOn())
                { rec_lsq.emplace(a.rec_line_hold->seq, a.rec_line_hold->seq_next, a.rec_line_hold->seq_valid); }
            }
            if (a.kind == Action::Kind::PlayLand)
            { std::optional<ScriptedTopChoice> _rstc;   // the continuation land's own scry pin
              if (rec_scry >= 0) { _rstc.emplace(rec_scry); rec_scry = -1; }
              // ...and its searched Karoo bounce (Plan::bounce_choice), as ApplyPlanDirect's
              // bp_play_searched_land installs it. -1 = the front.
              ScriptedBounceChoice _rsbc(rec_bounce); rec_bounce = -1;
              // ...and the continuation's own cast bill for a float its ETB makes (stamped by bp_play_and_record_land
              // as rec_line_hold on a land-first continuation land; absent on every other recorded land).
              LandFloatDemandScope _rlfd(a.rec_line_hold ? &a.rec_line_hold->unpaid : nullptr);
              // Replay the land the SEARCH played, not just a land with the same name. Passing
              // only the name here replayed an MDFC as its FRONT face and a fetchland with no
              // target, so a recorded cast that depended on the searched face's colour stranded
              // (auras gi20: Boulderloft {W} searched, Branchloft {G} replayed, Hyena Umbra {W}
              // left in hand, committed T4 kill lost). Every other land-play site in this file
              // already passes the triple; this one did not.
              TryPlaySpecificLand(state, a.card_name, a.land_fetch_target.str(),
                                  a.land_face.str(), a.land_rad_mode, a.land_from_top, a.land_exile_number); }
            else if (a.kind == Action::Kind::ActivateVial)
            { deploy_via_vial(a.card_name, a.tutor_target.str()); resolve_now(); }
            else if (a.kind == Action::Kind::CastFromHand)
            { if (a.convoke_green > 0 || a.convoke_other > 0)
              { ApplyConvokeTapsForCard(state, state.active_player_index, ActionCastDef(a), a.convoke_green, a.convoke_other); }
              m_cast_riders = CastRiders::Of(a); if (a.alt_cost) { cast_alt(a.card_name, a.alt_lifegain); } else { cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); } resolve_now(); walker_cast_activation(a);
 }
            else if (a.kind == Action::Kind::CastFromGraveyard)
            { cast_gy_action(a); resolve_now(); }
            // `recs`, NOT `plan.actions`: SacFloatColorFor finds `self` in the list by POINTER
            // identity and charges demand from THAT list, so it must be the list being replayed --
            // the search's apply resolved the same sac against the continuation (sp.actions). Passing
            // the OUTER plan found no `self` and no continuation demand, so the colour fell back to
            // red: Dragonstorm s4004 gi107 T5 sacrificed Lotus Bloom for RRR where the search had
            // taken BBB for Karrthus, Karrthus went unpaid, and the committed T5 kill became T6.
            else if (a.kind == Action::Kind::SacForMana)
            { ApplySacForMana(state, state.active_player_index, a.sac_source_id,
                              TurnSolver::SacFloatColorFor(state, recs, a), a.ritual_float, a.sac_victim_id); }
            else if (a.kind == Action::Kind::Suspend)
            { ApplySuspend(state, state.active_player_index, a.card_name); }
            else if (a.kind == Action::Kind::DigDraw)
            {
                rec_line_close();   // the rollout's dig runs after the cast section (outside its line)
                // ORDER: the rollout cycles AFTER the board activations of everything recorded before
                // this dig (a continuation's activations follow its casts; the dig loop and the searched
                // cycle chain run after the trailing pass), so those activations must be dispatched NOW,
                // not after the whole list. Unflushed, a continuation's Myriad Landscape search (a
                // shuffle) ran after the recorded cycle in the executor and before it in the rollout --
                // the walk then found a different card (Cyclone s7322 gi22: proven T7, realised T9).
                if (!rec_acts.empty())
                {
                    rec_unlock.reset();   // the cast section ends before its trailing activations
                    exec_continuation_activations(rec_acts);
                    rec_acts.clear();
                }
                // The record carries the step's REALISED pins (a searched cycle seed: Curator's scry j in
                // devour_count, Cyclone's free cast in ponder_keep; -1 / -1 for every legacy dig), and a
                // replaced draw's free cast is resolved before the nested records replay.
                // A searched step retains its owner's exact payment context. A record list can
                // be a strict subset of that plan, so deriving from the list alone loses casts,
                // pending activation holds and even an explicit zero pump target. Scope only
                // this cycle; its nested continuation installs/replays its own context below.
                PlanTraitsScope cycle_scope(a.rec_payment_traits ? a.rec_payment_traits->get() : CurrentPlanTraits());
                TapKeepLastScope cycle_keep(a.rec_payment_traits ? a.rec_pump_target : g_tap_keep_last_card);
                PerformDigFull(state, a.card_name, a.dig_sacrifice, a.devour_count, a.ponder_keep, resolve_stack,
                               a.seed_pay_split);
            }
            // A GO-OFF ROUTE recorded as the continuation. This branch was MISSING, and a missing
            // branch here is silent: the search's own continuation apply (apply_continuation_plan ->
            // apply_plan_actions) dispatches ComboRoute provider-wise, so a line whose continuation
            // is the route scored as a win and realised NOTHING when the executor replayed it --
            // the frame valued on a line that was never played. ComboRoute is not an
            // IsTrailingActivation kind either, so it fell through every branch above. Same
            // provider dispatch and same all-or-nothing contract as the main-plan branch.
            else if (a.kind == Action::Kind::ComboRoute)
            {
                const int cr = ComboRouteApplyFor(state, state.active_player_index);
                if (m_logger)
                {
                    m_logger->LogAbility(0, "Combo Off", cr == 1 ? "combo route: win"
                                                       : cr == 2 ? "loop: banked and deployed"
                                                                 : "combo route: no-op");
                }
            }
            // A reveal outlet pinned BEFORE its continuation's casts (position 0): recorded ahead of them by
            // apply_continuation_plan, so it is dispatched here, where it stands.
            else if (a.rec_orchard_collection_prefix)
            { exec_trailing_activations(std::vector<Action>{a}); }
            else if (TurnSolver::RevealOutletSlot(a) == 0) { exec_trailing_activations(std::vector<Action>{ a }); }
            // A continuation's board activation: the rollout applied it AFTER the continuation's
            // casts, so it is dispatched as one trailing pass once the casts are replayed.
            else if (TurnSolver::IsTrailingActivation(a.kind)) { rec_acts.push_back(a); }
            // Nested breakpoint casts this recorded draw engine (or dug Treasure Hunt) revealed.
            if (!a.breakpoint_casts.empty()) { replay_recorded(a.breakpoint_casts); }
            if ((a.kind == Action::Kind::CastFromHand && !a.sacrifice_land)
                || a.kind == Action::Kind::ActivateVial)
            { rec_unlock->Fire(); }
        }
        // A cast-less continuation still opened its section (the rollout's up-front fire).
        if (!rec_unlock && !recs.empty()) { rec_section(recs.front().rec_bp_ord); }
        rec_unlock.reset();  // ...which ends before the trailing activations, as apply_plan_actions does
        rec_line_close();    // ...and so does its line
        rec_flush_acts();    // (the last segment's, under its own traits when it is a site-9 segment)
    };

    // Fallback draw breakpoint for the NON-committed full-depth plan (the develop-when-
    // stuck Solve plan, which carries no recorded script): re-solve from the post-draw
    // state and cast revealed cards, recursing on further draws. This is the rare
    // no-win-found path, so the re-solve's land/mana drift is harmless (no win to miss).
    // Depth bound: this fallback RE-SOLVES and re-casts after each draw engine, recursing on the
    // next draw engine it casts. A cost-reduced cantrip/dig chain (Hinata makes its spells cheap and
    // Reality Spasm refloats mana) can chain dozens deep in one turn -- enough to overflow the stack,
    // since each frame holds a full TurnSolver::Plan (a real game crashed at ~241 levels). No real
    // turn re-solves this many times after draws, and this is the no-win greedy-pilot fallback whose
    // drift is already documented as harmless, so capping the chain only stops a pathological loop --
    // it never abandons a win (the win paths use the bounded committed-line replay, not this).
    constexpr int  kMaxDrawBreakpointDepth = 40;
    // The depth cap alone does NOT bound this recursion against a NO-PROGRESS loop. Observed at
    // Dragonstorm d0: the greedy re-solve returns an UNREALIZABLE draw-engine line (cast Apex of Power off
    // ritual float the board can't actually pay for), the executor no-ops it, and the state is left
    // FROZEN (hand/mana/float identical every level). But the recursion at line ~1943 fires on
    // is_draw_engine(NAME) regardless of whether the cast happened, so it re-solves the same frozen state
    // -> same phantom plan -> recurses forever (re-entered from the outer cast loop -> millions of no-op
    // calls, a hang). A TOTAL per-main-phase invocation budget bounds it. This is the harmless no-win
    // greedy fallback (wins replay the committed line, not this path); a real draw chain is deep at most
    // (each real cast consumes its card), well under the budget, so the cap only stops the phantom spin.
    constexpr long kMaxDrawBreakpointCalls = 4096;
    long rdb_calls = 0;
    // SEARCHED breakpoint continuation (TurnSolver::Plan::bp_choice / bp_at): consumed at the
    // breakpoint whose INDEX equals bp_at, mirroring ApplyPlanDirect exactly. Counting here (rather
    // than a used-flag) is what keeps a nested searched continuation in lockstep -- the rollout
    // scored bp_at, so the executor must apply it at that same breakpoint, not the first one.
    int bp_seen_exec = exec_tail ? exec_tail_seen0 : 0;   // a post-combat tail continues its head's numbering
    // ...and a split main 1 hands its head's count to the tail on every exit (rollout twin: the ApplyPlanDirect wrapper).
    struct ExecHeadSeenOut
    {
        GameState& st; const int& seen; const bool& split;
        ~ExecHeadSeenOut() { if (split) { TurnSolver::SetPostCombatTailSeen0(st, seen); } }
    } _exec_head_seen{ state, bp_seen_exec, exec_split };
    // MTG_CANTRIP_ORDER site for the NEXT resolve_draw_breakpoint call (set right before each
    // call; the lambda binds it at entry). Lockstep twin of the rollout's deferred_cantrip_site
    // binding in ApplyPlanDirect -- both worlds must enumerate the continuation under the same
    // watermark or the searched bp_choice indexes a different list. Inert when the lever is off.
    const CardDefinition* rdb_site = nullptr;
    // ...and HOW that site is reached. Every arming point below is a CAST except site 8, whose
    // {T} tap-draw is ACTIVATED off the battlefield in the trailing pass -- after every cast of the
    // turn. Order-aware condemnation has to place the site in the cast order and the card alone
    // cannot say which route opened it, so the route is recorded here (see BpSlotIsAfterSite).
    bool rdb_site_activated = false;
    // Site 8 on a COMMITTED line: the found card, or empty when this call is not site 8 / the plan is
    // not committed. See the COMMITTED SITE-8 MIRROR in resolve_draw_breakpoint.
    std::string rdb_site8_committed_found;
    // A RE-DERIVED BREAKPOINT CONTINUATION'S POSITIONED LAND (its Plan::land_slot != 0) -- the executor
    // twin of ApplyPlanDirect's cont_land, for the continuation paths that apply a candidate here
    // rather than replay the committed record (resolve_draw_breakpoint, the pod chain, site 9; the
    // record path needs nothing -- replay_recorded walks the PlayLand where the rollout recorded it).
    // The land is NOT played first: exec_cont_land_defer holds it, exec_cont_land_hook plays it right
    // after the continuation's k-th landfall-watcher cast, exec_cont_land_finish after its casts. Same
    // land options each site used for a land-first play (front scry pin, rad -1). While one is held the
    // drop is RESERVED for it (exec_cont_lands_held): a nested continuation's land stands down, as the
    // rollout's bp_play_searched_land does. Inert for every continuation without a position.
    struct ExecContLand
    {
        bool        pending = false;
        int         slot = 0, seen = 0, scry = -1;
        std::string name, fetch, face;
        bool        top = false;
        int         exile = 0;
    };
    int exec_cont_lands_held = 0;
    auto exec_cont_land_defer = [&](ExecContLand& L, const TurnSolver::Plan& extra) -> bool
    {
        if (extra.land_slot == 0 || !extra.land_decided || extra.land_to_play.empty()) { return false; }
        L         = ExecContLand{};
        L.pending = true;
        L.slot    = extra.land_slot;
        L.scry    = extra.scry_choice;
        L.name    = extra.land_to_play;
        L.fetch   = extra.fetch_target;
        L.face    = extra.land_face;
        L.top     = extra.land_from_top;
        L.exile   = extra.land_exile_number;
        ++exec_cont_lands_held;
        return true;
    };
    auto exec_cont_land_finish = [&](ExecContLand& L)
    {
        if (!L.pending) { return; }
        const ExecContLand l = L;
        L = ExecContLand{};
        --exec_cont_lands_held;
        std::optional<ScriptedTopChoice> stc;
        if (l.scry >= 0) { stc.emplace(l.scry); }
        TryPlaySpecificLand(state, l.name, l.fetch, l.face, -1, l.top, l.exile);
    };
    auto exec_cont_land_hook = [&](ExecContLand& L, const Action& a)
    {
        if (!L.pending || L.slot <= 0 || !TurnSolver::LandSlotCounts(state, a, L.name)) { return; }   // ApplyPlanDirect twin
        if (++L.seen == L.slot) { exec_cont_land_finish(L); }
    };
    // BREAKPOINT LEFTOVERS (DecisionProvider::MergesBreakpointLeftovers, MergeBreakpointLeftovers):
    // the remaining casts of the list a breakpoint interrupted, handed to the NEXT resolve_draw_breakpoint
    // call (taken at its entry), and whether it took them -- then the caller stops its list. Lockstep
    // twin: ApplyPlanDirect's lo_pending / bp_truncate around its impulse-exile branch.
    std::vector<Action> rdb_leftovers;
    bool rdb_lo_taken = false;
    // Gather a list's remaining CASTS for the breakpoint the cast at `from` (a paid impulse-exile site
    // the provider merges for) is about to open. Returns false (nothing gathered) otherwise.
    auto gather_leftovers = [&](const std::vector<Action>& list, const std::vector<int>& rest,
                                const std::string& site_name) -> bool
    {
        rdb_leftovers.clear();
        const CardDefinition* sd = CardDatabase::Instance().Lookup(site_name);
        if (sd == nullptr || sd->params.impulse_exile <= 0
            || !ResolveProvider(state).MergesBreakpointLeftovers(*sd)) { return false; }
        for (int i : rest)
        {
            const Action& r = list[static_cast<std::size_t>(i)];
            if (r.kind == Action::Kind::CastFromHand && !r.sacrifice_land) { rdb_leftovers.push_back(r); }
        }
        return !rdb_leftovers.empty();
    };
    // The list whose line hold the executor is carrying (ExecBindContinuationLine's `invoker`): the plan's,
    // and a re-derived continuation's own while its cast loop runs (a nested breakpoint takes over from it).
    // Twin of ApplyPlanDirect's line_section_acts.
    const std::vector<Action>* exec_line_invoker = plan.main_setup_prefix ? &plan.main_setup_prefix->head.actions : &plan.actions;
    bool observed_deferred_dispatch = false;
    std::function<void(int)> resolve_draw_breakpoint = [&](int bp_depth)
    {
        // Consumed on entry: a nested breakpoint inside this continuation re-enters here and is NOT
        // the committed site-8 occurrence (see COMMITTED SITE-8 MIRROR below).
        const bool native_deferred = std::exchange(observed_deferred_dispatch, false);
        const std::string site8_committed_found = std::move(rdb_site8_committed_found);
        rdb_site8_committed_found.clear();
        if (bp_depth >= kMaxDrawBreakpointDepth || ++rdb_calls > kMaxDrawBreakpointCalls) { return; }
        // Taken on entry, before the continuation's casts (a nested cast-armed site resets the flag): this
        // breakpoint was raised by a TRAILING-PASS look (site 8), whose continuation activations apply inline.
        const bool rdb_acts_inline = rdb_site_activated && ExecSite8ContInlineOn();
        // BREAKPOINT LEFTOVERS: taken here, before any nested breakpoint can hand over its own.
        std::vector<Action> my_leftovers;
        my_leftovers.swap(rdb_leftovers);
        const CardDefinition* const my_lo_site = rdb_site;
        bool my_lo_taken = false;
        struct LoTakenOut { bool& out; const bool& v; ~LoTakenOut() { out = v; } } _lo_out{ rdb_lo_taken, my_lo_taken };
        ++m_bp_resolves;        // unit-seam counter only (see AIEngine.h)
        exec_section_reset();   // a breakpoint decision point (twin of bp_searched_plan's reset)
        // karoo_deferred: the executor reserves a Karoo drop for after the main cast loop exactly as
        // ApplyPlanDirect does, so it must tell the breakpoint enumeration the same thing -- a
        // RESERVED drop is not a declined one (MTG_BP_CONDEMN_LAND). Lockstep pair.
        // The pinned first-arming-cast hand under MTG_BP_NEW_ONLY (see pin_rdb_hand), else the
        // per-cast snapshot. A COPY, so a nested cast re-pinning during this continuation's
        // application cannot move the list this re-solve was derived under.
        const std::vector<int> bound_hand = (rdb_newonly && rdb_hand_pinned) ? rdb_hand_pass : rdb_hand;
        rdb_hand_pinned = false;
        TurnSolver::CantripOrderScope _cos(rdb_site, &bound_hand, &rdb_plan_casts,
                                           ResolveProvider(state).CondemnsConsideredAtBreakpoint(),
                                           karoo_deferred,
                                           TurnSolver::ManaSourceCount(state),
                                           rdb_site_activated, state.TurnSeq(),
                                           TurnSolver::NewOnlyBreakpointContinuationsActive(state),
                                           &pre_plan_acts);
        // Executor twin of the rollout's marker (MTG_CONDEMN_M1_BP) -- the lockstep pair. Without
        // it the executor would re-offer at a breakpoint what the rollout condemned there.
        TurnSolver::BpContinuationScope _cbs;
        // SITE 9 AFTER THE DEFERRED CONTINUATION, executor twin (MTG_SITE9_AFTER_DEFERRED; the rollout's is in
        // ApplyPlanDirect's deferred loop): the activation snapshot before this continuation, taken only where the
        // rollout takes it -- the first counted occurrence of a plan carrying a choice. A COMMITTED line never gets
        // here for that occurrence (its recorded segment, which holds the rollout's site-9 continuation, is replayed
        // by replay_segment), so this is the no-commit fallback's half.
        const bool s9d_on = bp_depth == 0 && !HumanPlayActive() && plan.bp_choice >= 0 && bp_seen_exec == 0
                         && !fd_plan_committed && Site9AfterDeferredOn();
        std::vector<uint64_t> s9d_keys;
        if (s9d_on) { s9d_keys = TurnSolver::SnapshotActivatableAbilities(state); }
        Player& rp = state.ActivePlayer();
        std::vector<StagedCard> snap = rp.staged_cards;
        rp.staged_cards.clear();
        for (StagedCard& sc : snap)
        {
            if (sc.expiry_turn < state.TurnSeq()) { continue; }
            sc.card.m_is_staged     = true;
            sc.card.m_staged_expiry = sc.expiry_turn;
            EnterHand(state, state.active_player_index, sc.card, HandEntryReason::StagedMerge);
        }
        // Honour the plan's SEARCHED breakpoint continuation. The search ranked this turn assuming
        // candidate k of the breakpoint's own plan list, so the executor must play candidate k --
        // re-solving greedily here would realise a turn the search never scored (a rollout/execution
        // divergence, exactly the class of bug the HoldDeferredDrop* mirrors below exist to prevent).
        // EnumerateBreakpointPlans is the SHARED list (fan-out suppressed) ApplyPlanDirect indexed.
        // Inert when bp_choice < 0, i.e. for every plan under MTG_BP_SEARCH=0.
        TurnSolver::Plan extra;
        bool bp_searched_here = false;
        // This continuation's own positioned land, if it carries one (see ExecContLand). The guard
        // releases the drop's reservation on any exit that never reached its slot or the finish.
        ExecContLand rdb_land;
        struct RdbLandGuard
        {
            ExecContLand& l; int& held;
            ~RdbLandGuard() { if (l.pending) { l.pending = false; --held; } }
        } _rdb_land_guard{ rdb_land, exec_cont_lands_held };
        const int bp_idx = (plan.bp_choice >= 0) ? bp_seen_exec++ : -1;
        int dbg_cands = -2, dbg_resolved = -9;   // MTG_M2_YIELD_STATS mismatch trace only
        // bp_all -> candidate k at EVERY breakpoint (Plan::bp_all). The search scored the turn
        // that way, so the executor must realise it that way or the committed line is not the
        // line that was ranked -- the same divergence class the comment above guards against.
        // The choice the plan carries for THIS occurrence: bp_choice at bp_at (every one under bp_all),
        // or a deviation sequence's earlier entry (MTG_BP_DEV_SEQ) -- the rollout's own reader.
        const int bp_ch = TurnSolver::BpChoiceAt(plan, bp_idx);
        const TurnSolver::PassiveBreakpointEvent* native_event = nullptr;
        std::optional<ObservedBreakpointFrameScope> native_frame;
        if (observed_native)
        {
            bool same = native_deferred && bp_depth == 0 && !observed_node_consumed
                && observed_native->breakpoint_events.size() == 1 && rdb_site != nullptr
                && rdb_site->card.m_name == "Imperial Recruiter";
            if (!same && NonconvTraceSeedMatches(state.game_seed))
            { std::fprintf(stderr, "[observed-native] dispatch reject deferred=%d depth=%d consumed=%d events=%zu source=%s\n",
                native_deferred ? 1 : 0, bp_depth, observed_node_consumed ? 1 : 0,
                observed_native->breakpoint_events.size(), rdb_site ? rdb_site->card.m_name.c_str() : "null"); }
            if (same)
            {
                const auto& event = observed_native->breakpoint_events.front();
                native_frame.emplace(*event.frame);
                const auto context = TurnSolver::ObservedNativeBreakpointContext(state);
                // The actual Recruiter acquisition is deferred site 3. The exact
                // conditional seen/eligibility remains distinct from occurrence 0.
                const bool eligible = plan.bp_choice >= 0 && (plan.bp_all || bp_ch >= 0);
                same = event.class_on == TurnSolver::PlainCantripBreakpointClassOn() && event.class_on
                    && event.seen_before == bp_idx && event.eligible == eligible
                    && boardid::BoardsEqual(*event.entry, state)
                    && context && *context == *event.native_context;
                if (!same && NonconvTraceSeedMatches(state.game_seed))
                {
                    std::size_t first = 0;
                    if (context)
                    {
                        while (first < context->size() && first < event.native_context->size()
                            && (*context)[first] == (*event.native_context)[first]) { ++first; }
                    }
                    std::fprintf(stderr, "[observed-native] node reject site=%d seen=%d/%d class=%d/%d "
                                         "eligible=%d/%d board=%d context=%d sizes=%zu/%zu first=%zu\n",
                                 event.site, event.seen_before, bp_idx, event.class_on ? 1 : 0,
                                 TurnSolver::PlainCantripBreakpointClassOn() ? 1 : 0,
                                 event.eligible ? 1 : 0, eligible ? 1 : 0,
                                 boardid::BoardsEqual(*event.entry, state) ? 1 : 0,
                                 context && *context == *event.native_context ? 1 : 0,
                                 event.native_context->size(), context ? context->size() : 0, first);
                }
                if (same)
                {
                    native_event = &event;
                    extra = *event.selected_plan;
                    // Reuse this observed decision, including explicit EMPTY. No
                    // enumeration, rank lookup, cached candidate or fresh solve.
                    bp_searched_here = true;
                }
            }
            if (!same) { native_frame.reset(); reject_observed_native(); }
        }
        if (!bp_searched_here && bp_idx >= 0 && bp_ch >= 0 && !blindsearch::NoReplay())
        {
            // Blood Sun step 6 lockstep: a continuation-wave variant (Plan::rv_cont_wave) scored its TARGETED
            // occurrence from the wave-k list, so the executor indexes that same list there.
            // The list is read through the memo entry's view (TurnSolver::PickBreakpointPlan): its size, the chain walk
            // and the one entry played -- never the whole list by value (Elves 2026-11-27: ~10 GB of lazy clones).
            // CHAIN SLOT lockstep (TurnSolver's kBpChainChoice): the search scored a turn in which
            // this breakpoint took the j-th CHAIN continuation, so the executor must resolve the
            // sentinel the same way. Resolving it as a rank would overrun into the greedy fallback
            // and realise a different turn than the one that was ranked (the fd-diverge class).
            const int bp_wave = (plan.rv_cont_wave > 0 && !plan.bp_all && bp_idx == plan.rv_cont_at)
                              ? static_cast<int>(plan.rv_cont_wave) : 0;
            TurnSolver::Plan bp_pick;
            int bp_idx_resolved = -1;
            const int n_cands = TurnSolver::PickBreakpointPlan(state, is_pre_combat_main, bp_wave, bp_ch, bp_idx_resolved,
                                                               TurnSolver::IsBpDemotedChoice(bp_ch) ? nullptr : &bp_pick);
            // EMPTY ARM lockstep (TurnSolver::kBpEmptyChoice). The search scored this turn with the
            // continuation deliberately EMPTY -- "done acting in this phase" -- so the executor must
            // realise nothing here. Without this the sentinel (1<<20) simply fails the
            // `< cands.size()` test below, bp_searched_here stays false, and the re-solve underneath
            // ACTS: the realised line is not the line that was ranked. Mirrors bp_searched_plan's
            // own special-case, which likewise runs BEFORE the cands walk, so neither world pays an
            // enumeration for it.
            // DEMOTED lockstep (TurnSolver::kBpDemotedChoice + j, MTG_BP_NEW_ONLY_DEMOTE): the search
            // scored entry j of this breakpoint's DEMOTED list -- the same memo entry's second list --
            // so the executor plays that entry. Past its end (never emitted) it is treated as EMPTY,
            // exactly as bp_searched_plan's overrun is.
            const std::vector<TurnSolver::Plan> demoted =
                TurnSolver::IsBpDemotedChoice(bp_ch)
                    ? TurnSolver::EnumerateBreakpointDemoted(state, is_pre_combat_main)
                    : std::vector<TurnSolver::Plan>{};
            const std::size_t dj = TurnSolver::IsBpDemotedChoice(bp_ch)
                ? static_cast<std::size_t>(bp_ch - TurnSolver::kBpDemotedChoice) : 0;
            dbg_cands = n_cands; dbg_resolved = bp_idx_resolved;
            if (bp_ch == TurnSolver::kBpEmptyChoice
                || (TurnSolver::IsBpDemotedChoice(bp_ch) && dj >= demoted.size()))
            {
                extra              = TurnSolver::Plan{};
                extra.land_decided = true;   // nothing downstream greedy-plays a drop we declined
                bp_searched_here   = true;
            }
            else if (TurnSolver::IsBpDemotedChoice(bp_ch)
                     || (bp_idx_resolved >= 0 && bp_idx_resolved < n_cands))
            {
                extra            = TurnSolver::IsBpDemotedChoice(bp_ch) ? demoted[dj] : bp_pick;
                restart_main_preparation(extra);
                bp_searched_here = true;
                // The continuation's land drop is part of the searched decision; play it first so
                // its mana funds the casts (mirrors bp_play_searched_land in ApplyPlanDirect).
                // karoo_deferred guard (audit §6.8, MTG_KAROO_BP_LOCKSTEP=0 to restore): the
                // rollout's bp_play_searched_land SUPPRESSES the continuation land while the drop
                // is reserved for the deferred Karoo; without the same guard here the executor
                // consumed the drop and never played the Karoo the rollout scored -- a plain
                // rollout/executor divergence (the class the HoldDeferredDrop mirrors prevent).
                static const bool s_karoo_lockstep = EnvOn("MTG_KAROO_BP_LOCKSTEP", true);
                if (extra.land_decided && !extra.land_to_play.empty()
                    && !(s_karoo_lockstep && karoo_deferred)
                    && exec_cont_lands_held == 0)
                {
                    // A POSITIONED continuation land (Plan::land_slot) waits for its slot (ExecContLand).
                    if (!exec_cont_land_defer(rdb_land, extra))
                    { std::optional<ScriptedTopChoice> _cstc;   // the continuation land's own scry pin (ContPins)
                      if (extra.scry_choice >= 0) { _cstc.emplace(extra.scry_choice); }
                      const ManaCost _lfd_c = LineCastCostTotal(extra.actions);   // twin of bp_play_searched_land (g_land_float_demand)
                      LandFloatDemandScope _lfd(&_lfd_c);
                      TryPlaySpecificLand(state, extra.land_to_play, extra.fetch_target, extra.land_face, -1, extra.land_from_top, extra.land_exile_number); }
                }
            }
        }
        // COMMITTED-LINE MIRROR (USER 2026-10-03: "We should not search again"). On a VERIFIED committed
        // line every breakpoint the plan does not target plays exactly what ApplyPlanDirect scored there:
        //  * site 8 (Scrying Sheets / Frost Augur trailing look) -- the apply's NARROW branch: nothing
        //    inside the search window (Site8NarrowIsWindowBase), else a found land;
        //  * every other class, INCLUDING a breakpoint NESTED inside a continuation (bp_depth > 0) --
        //    bp_searched_plan's canon default or EMPTY (TurnSolver::BpUnbranchedCanon, shared). Snow
        //    reaches the nested case: Arcum's Astrolabe cast inside a Sheets continuation draws, and
        //    re-solving there cast Skred where the scored line cast Coldsteel Heart -- one snow permanent
        //    short of the verified T5 kill (regression s2002 gi56, T5 -> T6).
        // Re-solving instead ran a deck-depth SolveWithLookahead -- a depth-nested recursion that held Snow
        // d8 b0 games for hours on a line already verified -- and realised a turn the search never scored.
        // A one-turn ESTIMATE commit (not verified) still re-solves below: the search never saw past the
        // find (mirroring those cost Snow +7 at d3/d5 b10 -- smoke gi82, T7 vs T8).
        // EXCEPT an occurrence BEFORE the plan's own targeted one (2026-10-17, LOCKSTEP): the search chose
        // the continuation at bp_at on the line that played the canon here, so re-solving here first
        // leaves that line before the plan's searched decision, and the target is then replayed by
        // index onto a state the rollout never had -- or, when the re-solve spent what the target's
        // continuations needed, onto an EMPTY list (the MISMATCH counter's every case on smoke and a
        // 40k-game probe, all Snow: a Frost Augur / Scrying Sheets look re-solved, then the targeted
        // Ice-Fang Coatl / Arcum's Astrolabe draw found no continuation). Up to the target the line is
        // the scored one, so it is mirrored; after it the estimate re-solve resumes.
        const TurnSolver::BpOccurrence rdb_occ = TurnSolver::ClassifyBpOccurrence(plan, bp_idx);
        if (!bp_searched_here && !blindsearch::NoReplay()
            && TurnSolver::ExecMirrorsUnreplayedBp(rdb_occ, fd_plan_committed, fd_plan_verified))
        {
            extra              = TurnSolver::Plan{};
            extra.land_decided = true;
            if (!site8_committed_found.empty())
            {
                const CardDefinition* f8 = CardDatabase::Instance().Lookup(site8_committed_found);
                if (f8 != nullptr && f8->card.IsLand() && !TurnSolver::Site8NarrowIsWindowBase())
                { extra.land_to_play = site8_committed_found; }
            }
            else if (!TurnSolver::BpUnbranchedCanon(state, is_pre_combat_main, plan, bp_idx,
                                                    /*class_on=*/true, extra))
            {
                extra              = TurnSolver::Plan{};
                extra.land_decided = true;
            }
            static const bool s_karoo_lockstep3 = EnvOn("MTG_KAROO_BP_LOCKSTEP", true);
            if (extra.land_decided && !extra.land_to_play.empty()
                && !(s_karoo_lockstep3 && karoo_deferred) && exec_cont_lands_held == 0
                && !exec_cont_land_defer(rdb_land, extra))   // a positioned land waits for its slot
            { std::optional<ScriptedTopChoice> _cstc;
              if (extra.scry_choice >= 0) { _cstc.emplace(extra.scry_choice); }
              const ManaCost _lfd_c = LineCastCostTotal(extra.actions);   // twin of bp_play_searched_land (g_land_float_demand)
              LandFloatDemandScope _lfd(&_lfd_c);
              TryPlaySpecificLand(state, extra.land_to_play, extra.fetch_target, extra.land_face, -1, extra.land_from_top, extra.land_exile_number); }
            bp_searched_here = true;
        }
        if (!bp_searched_here)
        {
            // A COMMITTED line's unsearched breakpoint continuation is a REAL DECISION, and it
            // was the last greedy one left in real play (USER 2026-09-05, closing the executor
            // half of the greedy deletion; census: 8 of 50 Melira games, base plans hitting a
            // breakpoint no variant targeted). Re-solve it with the full searched engine at deck
            // settings. The rollout twin keeps the greedy (playout scoring -- the user's
            // tolerated scope), which means realized-vs-scored can now diverge on these 8-in-50
            // continuations, in the conservative direction: the realized continuation is chosen
            // by a strictly stronger solver than the one that scored it.
            // There is no hatch back to a greedy fallback at depth > 0 (deleted 2026-09-17).
            // MISMATCH = THIS occurrence carried the plan's searched continuation and it could not be
            // replayed; an occurrence the plan did not target (BASE) has no continuation to replay.
            const bool rdb_targeted = rdb_occ == TurnSolver::BpOccurrence::Target;
            execgreedy::RecordBpCause(rdb_targeted); onecensus::NoteExecBpResolve(rdb_targeted);
            if (execgreedy::Enabled() && rdb_targeted)
            {
                std::fprintf(stderr, "[bp-mismatch] main %s seed=%llu T%d %s depth=%d bp_depth=%d idx=%d bp_at=%d "
                             "choice=%d all=%d cands=%d resolved=%d committed=%d verified=%d site=%s rollout=%d bot=%d\n",
                             ResolveProvider(state).Name(), static_cast<unsigned long long>(state.game_seed),
                             state.turn_number, is_pre_combat_main ? "pre" : "post", m_lookahead_depth, bp_depth,
                             bp_idx, plan.bp_at, plan.bp_choice, plan.bp_all ? 1 : 0, dbg_cands, dbg_resolved,
                             fd_plan_committed ? 1 : 0, fd_plan_verified ? 1 : 0,
                             rdb_site ? rdb_site->card.m_name.c_str() : "-", m_in_rollout ? 1 : 0,
                             m_shared_tt != nullptr ? 1 : 0);
            }
            // depth > 0 REQUIRED: at d0 there IS no search (the d0 runner is the greedy
            // configuration by design), and SolveWithLookahead(d0) is not byte-equal to
            // Solve() -- an unscoped first version moved a d0 GT cell (melira gi382).
            // NOT gated on m_in_rollout (USER HARD RULE 2026-09-30): an engine playing a scoring
            // game (London-bottoming playouts) still has a search window at m_lookahead_depth, and
            // a greedy re-solve inside it is the forbidden in-window greedy pick.
            if (m_lookahead_depth > 0)
            {
                if (execgreedy::Enabled())
                { execgreedy::g_bp_searched.fetch_add(1, std::memory_order_relaxed); }
                SearchBudget bp_budget = DecisionBudget();
                // Census: this root is a BREAKPOINT RE-SOLVE, not the executor's own decision, and
                // it carries a full fresh DecisionBudget() -- so the turn's cost is the sum over
                // these and the `root`/host column cannot tell them apart. See TurnCensus.h.
                turncensus::SiteTag _tcs(turncensus::kSiteBpResolve);
                std::optional<GameState> _bsv;   // the blind search's view (blindsearch; off => `state`)
                extra = onecensus::Timed([&] { return TurnSolver::SolveWithLookahead(blindsearch::View(state, _bsv, 0x4250ull + static_cast<std::uint64_t>(bp_depth)),
                                                       is_pre_combat_main,
                                                       m_lookahead_depth, m_max_turns,
                                                       &bp_budget, true,
                                                       m_search_post_combat, m_shared_tt); });
                execgreedy::RecordReSolvePins(extra, plan);
            }
            else
            {
                execgreedy::Record(-1, m_in_rollout);
                // A drop the provider HELD for this draw engine (LandDropAfterDrawEngine) whose rule is
                // "the land goes right AFTER the draw engine" (DecisionProvider::
                // HeldDropOpensDrawContinuation; burn's "after Light Up the Stage") is played HERE,
                // before the continuation is solved, so its mana funds the exiled cards -- the
                // staged copy of the greedy pick first (TryPlaySpecificLand), which keeps the hand
                // land. Depth 0 only (the searched continuation carries its own land). Every other
                // deck answers false -> byte-identical.
                if (m_draw_deferred_drop && is_pre_combat_main
                    && ResolveProvider(state).HeldDropOpensDrawContinuation())
                {
                    m_draw_deferred_drop = false;
                    const int pick = GreedyLandChoiceIndex(state);
                    if (pick >= 0)
                    {
                        const std::string land = state.ActivePlayer().hand[static_cast<std::size_t>(pick)].m_name;
                        TryPlaySpecificLand(state, land, std::string{}, std::string{});
                    }
                }
                extra = onecensus::Timed([&] { return TurnSolver::Solve(state, is_pre_combat_main,
                                     TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, m_lookahead_depth)); });
            }
            adopt_resolve_post_apply(extra);
            // The re-solve's own LAND DROP (MTG_BP_RESOLVE_LAND) -- same rule, same karoo guard as
            // the plan-carried branch above, and played BEFORE the continuation's casts so its mana
            // funds them. Without it the re-solve's projection counts a land the executor never
            // plays and the cast is dropped one mana short.
            if (BpResolveLandEnabled())
            {
                static const bool s_karoo_lockstep2 = EnvOn("MTG_KAROO_BP_LOCKSTEP", true);
                if (extra.land_decided && !extra.land_to_play.empty()
                    && !(s_karoo_lockstep2 && karoo_deferred)
                    && exec_cont_lands_held == 0)
                {
                    // A POSITIONED continuation land (Plan::land_slot) waits for its slot (ExecContLand).
                    if (!exec_cont_land_defer(rdb_land, extra))
                    { std::optional<ScriptedTopChoice> _cstc;   // the continuation land's own scry pin (ContPins)
                      if (extra.scry_choice >= 0) { _cstc.emplace(extra.scry_choice); }
                      const ManaCost _lfd_c = LineCastCostTotal(extra.actions);   // twin of bp_play_searched_land (g_land_float_demand)
                      LandFloatDemandScope _lfd(&_lfd_c);
                      TryPlaySpecificLand(state, extra.land_to_play, extra.fetch_target, extra.land_face, -1, extra.land_from_top, extra.land_exile_number); }
                }
            }
        }
        // The chosen continuation's during-cast pins (ContPins) for its casts below -- the twin of
        // ApplyPlanDirect's ContPinFrame. Whichever route set `extra` (rank, chain, EMPTY, or the
        // searched re-solve), its own searched sub-decisions are the ones it was scored with.
        // MTG_LINE_PAY_AUDIT (measurement only): name what this continuation applies, for the audited plan's
        // classification (see LinePayAuditFrame::cont_acts). Inert when the audit is off.
        if (g_line_pay_frame != nullptr && !g_line_pay_frame->rollout)
        {
            std::string d = bp_searched_here ? "carried:" : "resolve:";   // carried = plan rank / EMPTY / committed mirror
            bool first = true;
            for (const Action& ca : extra.actions)
            {
                d += (first ? "" : ",") + ca.card_name.str();
                if (ca.kind != Action::Kind::CastFromHand) { d += "(act)"; }
                if (ca.chosen_x > 1) { d += "x" + std::to_string(ca.chosen_x); }
                first = false;
            }
            g_line_pay_frame->cont_acts.push_back(d);
            if (!extra.actions.empty()) { g_line_pay_frame->cont_spent = true; }
        }
        // The continuation is applied once -- and again for each site-9 continuation that follows it (the
        // MTG_SITE9_AFTER_DEFERRED chain at the end of this loop body), exactly as the rollout applies both through
        // the same continuation appliers.
        std::vector<uint64_t> s9_keys;
        std::vector<uint64_t> s9_chain;
        const bool s9_reopen = Site9ReopenEnabled();
        const bool s9_cyc = s9_reopen && Site9CycleStopEnabled();
        // The deferred continuation's own traits (pass 0, after its carry): the rollout installs every site-9
        // continuation that follows it INSIDE that scope, so each one's pending activations carry from it -- not
        // from the main plan's scope this loop is back in once pass 0's scope has closed.
        std::optional<PlanTraits> s9d_outer_traits;
        for (int s9d_pass = 0; ; ++s9d_pass)
        {
        const ContPins rdb_pins = ContPinsOf(extra);
        std::optional<ContPinScope> rdb_scope;
        if (rdb_pins.Any()) { rdb_scope.emplace(&rdb_pins, state); }
        exec_collected_orchard_prefix(extra);
        // Lockstep trace (MTG_BP_TRACE): the EXECUTOR's breakpoint sequence, to be diffed against
        // ApplyPlanDirect's [bp-apply] lines for the same committed line. Diagnosis only.
        if (BpTraceEnabled())
        {
            std::fprintf(stderr, "[bp-exec]  turn=%d idx=%d bp_at=%d bp_choice=%d searched=%d\n",
                         state.turn_number, bp_idx, plan.bp_at, plan.bp_choice,
                         bp_searched_here ? 1 : 0);
        }
        // CONTINUATION TRAITS (lockstep with ApplyPlanDirect's deferred-continuation apply): the
        // continuation is its own mini-plan -- pay it under PlanTraits computed from ITS actions,
        // not the main plan's still-open scopes (which the rollout's continuation never saw; the
        // mirrorwing gi43 divergent-Draught-payment class). Null scope (levers off) = unchanged.
        PlanTraits _cont_traits;
        if (PlanTraitsWanted())
        {
            // The actions it APPLIES (LOCKSTEP #19, TurnSolver::ComputeContinuationTraits -- the rollout's
            // install calls the same function): a canon continuation's activations are not dispatched below.
            _cont_traits = TurnSolver::ComputeContinuationTraits(state, extra);
            // MTG_ACT_HOLD_OUTER (lockstep with ApplyPlanDirect's continuation install): the main
            // plan's unfired trailing activations are still owed their {T} while this continuation
            // pays its casts. Read before the scope replaces CurrentPlanTraits().
            TurnSolver::CarryPendingActivations(_cont_traits, s9d_pass > 0 && s9d_outer_traits
                                                                  ? &*s9d_outer_traits : CurrentPlanTraits());
            if (s9d_pass == 0 && s9d_on) { s9d_outer_traits = _cont_traits; }
        }
        PlanTraitsScope  _cont_scope(PlanTraitsWanted() ? &_cont_traits : nullptr);
        TapKeepLastScope _cont_keep(PumpTargetHoldEnabled() ? _cont_traits.pump_target_card : 0);
        // Lotus Bloom: apply any SacForMana (float the chosen colour) / Suspend this re-solve chose BEFORE
        // the casts, mirroring TakeTurn's top-of-turn pre-pass. Without this a mid-turn Lotus sac was
        // silently dropped in the fallback breakpoint re-solve, so the floated mana never materialised and
        // the staged Dragonstorm/rituals it was meant to pay for no-op'd. Empty (no SacForMana) -> unchanged.
        for (const Action& a : extra.actions)
        {
            if (a.kind == Action::Kind::SacForMana)
            { ApplySacForMana(state, state.active_player_index, a.sac_source_id,
                              TurnSolver::SacFloatColorFor(state, extra.actions, a), a.ritual_float, a.sac_victim_id); }
            else if (a.kind == Action::Kind::Suspend)
            { ApplySuspend(state, state.active_player_index, a.card_name); }
            else if (a.kind == Action::Kind::CastFromHand
                     && (a.convoke_green > 0 || a.convoke_other > 0))
            { ApplyConvokeTapsForCard(state, state.active_player_index, ActionCastDef(a), a.convoke_green, a.convoke_other); }
        }
        PlanSoulbondDeclineScope _sbd_cont(extra.soulbond_decline);   // Plan::soulbond_decline, continuation twin
        // The continuation's CAST SECTION (CastSectionUnlock) -- the rollout applied this continuation
        // through apply_plan_actions, which opens one before ordering its casts and fires it again after
        // each non-sacrifice cast / Vial put; it closes before the trailing activations (reset below).
        // Without it a Greaves move the continuation planned ahead of an Aura on the creature it
        // leaves happened only in the trailing pass, after the Aura had been cast into shroud
        // (Bruna s5005 gi759, the canon route of the same continuation replay_recorded carries).
        std::vector<Action> cont_unlock_fired;
        std::optional<CastSectionUnlock> cont_unlock;
        cont_unlock.emplace(state, extra.actions, &cont_unlock_fired, extra.cont_canon);
        // Continuation casts in the SAME canonical order the rollout's apply_plan_actions
        // realises (ordering-audit 2026-08-15, item 2: this loop ran in RAW plan order, so a
        // continuation holding more than one cast could execute a different sequence than the
        // one the search scored -- the classic lockstep failure, previously masked because
        // continuations were near-singletons). searched_order pins the vector order; otherwise
        // an OPAQUE set (cantrip/staging present) applies enablers first (CastOrderRank-stable,
        // rest in plan order) and a CLEAN set stable-sorts by CastOrderLess -- the exact branch
        // pair of the main cast loop below / TurnSolver's apply.
        // BREAKPOINT LEFTOVERS: the interrupted list's remaining casts join this continuation, ordered
        // together by the deck's order (or dropped when they would cost it a payment). Lockstep twin:
        // ApplyPlanDirect's impulse-exile branch, at the same point (after land + pre-casts).
        if (s9d_pass == 0 && !my_leftovers.empty() && my_lo_site != nullptr
            && ResolveProvider(state).MergesBreakpointLeftovers(*my_lo_site))
        { my_lo_taken = MergeBreakpointLeftovers(state, extra.actions, extra.searched_order, my_leftovers); }
        std::vector<int> cont_order;
        // SacLandCastsInOrder: the continuation's sac-land casts join its sequence at their rank, as
        // apply_plan_actions sequences them in the rollout (lockstep); the trailing sac loop skips them.
        const bool cont_sac_in_order = SacLandCastsInOrder(state);
        for (int i = 0; i < static_cast<int>(extra.actions.size()); ++i)
        {
            const Action& a = extra.actions[i];
            // Vial puts ride the cast sequence (sequenced like casts of their card, USER 2026-10-06;
            // lockstep with ApplyPlanDirect's apply_plan_actions).
            if ((a.kind == Action::Kind::CastFromHand && (!a.sacrifice_land || cont_sac_in_order))
                || a.kind == Action::Kind::ActivateVial) { cont_order.push_back(i); }
        }
        // Graveyard casts ride the sequence where the rollout's apply_plan_actions rank-sorts this
        // continuation: never an explicit (searched) order, and an opaque set only under
        // OpaqueCastOrderActive -- its opaque test (a non-sacrifice HAND cast), verbatim.
        if (!extra.searched_order)
        {
            bool gy_opaque = false;
            for (const Action& a : extra.actions)
            { if (a.kind == Action::Kind::CastFromHand && !a.sacrifice_land && OrderingOpaque(a.card_name)) { gy_opaque = true; break; } }
            if (!gy_opaque || OpaqueCastOrderActive(state)) { AppendSequencedGyCasts(state, extra.actions, cont_order); }
        }
        if (!extra.searched_order && cont_order.size() > 1)
        {
            bool cont_opaque = false;
            for (int i : cont_order)
            { if (OrderingOpaque(extra.actions[i].card_name)) { cont_opaque = true; break; } }
            if (cont_opaque)
            {
                std::vector<int> ena, rest;
                for (int i : cont_order)
                {
                    const Action& a = extra.actions[i];
                    const bool is_ena = a.kind == Action::Kind::CastFromHand && !a.alt_cost
                        && ResolveProvider(state).CastEnablerFirst(state, a.card_name);
                    (is_ena ? ena : rest).push_back(i);
                }
                // A positioned continuation land's tied-rank watchers first (lockstep with the
                // rollout's slot_order on the same section, before the rank sort).
                if (rdb_land.pending && rdb_land.slot > 0)
                { TurnSolver::LandSlotWatchersFirst(state, extra.actions, rest, rdb_land.name); }
                std::stable_sort(ena.begin(), ena.end(), [&](int x, int y)
                {
                    const CardDefinition* dx = CardDatabase::Instance().Lookup(extra.actions[x].card_name);
                    const CardDefinition* dy = CardDatabase::Instance().Lookup(extra.actions[y].card_name);
                    if (!dx || !dy) { return false; }
                    return ResolveProvider(state).CastOrderRank(state, *dx)
                         < ResolveProvider(state).CastOrderRank(state, *dy);
                });
                // Mirror of the main opaque loop / apply_plan_actions (lockstep): with the opaque
                // rank-sort active (global arm or a provider's adopted order, e.g. Mirrorwing's
                // MTG_MW_ORDERED), the non-enabler rest is rank-ordered + laddered too, so a
                // continuation realises the same sequence the rollout scored.
                if (OpaqueCastOrderActive(state))
                {
                    std::stable_sort(rest.begin(), rest.end(), [&](int x, int y)
                    { return CastOrderLess(state, extra.actions[x], extra.actions[y]); });
                    ApplyDeckCastArrangement(state, extra.actions, rest);   // lockstep: ApplyPlanDirect
                    ApplyCastOrderRangeLadder(state, extra.actions, rest);
                    ApplyEnablerWipeRecheck(state, extra.actions, rest);
                }
                ApplyPayableCastOrder(state, extra.actions, rest);   // MTG_ETB_TREASURE_SPEND / MTG_PAYABLE_ORDER
                cont_order = std::move(ena);
                cont_order.insert(cont_order.end(), rest.begin(), rest.end());
            }
            else
            {
                if (rdb_land.pending && rdb_land.slot > 0)
                { TurnSolver::LandSlotWatchersFirst(state, extra.actions, cont_order, rdb_land.name); }   // land position: ties
                std::stable_sort(cont_order.begin(), cont_order.end(), [&](int x, int y)
                { return CastOrderLess(state, extra.actions[x], extra.actions[y]); });
                ApplyDeckCastArrangement(state, extra.actions, cont_order);   // lockstep: ApplyPlanDirect
                ApplyPayableCastOrder(state, extra.actions, cont_order);   // MTG_ETB_TREASURE_SPEND / MTG_PAYABLE_ORDER
            }
        }
        if (UserOrderTraceOn() && !m_in_rollout)   // MTG_USER_ORDER_TRACE (diagnostic)
        {
            TraceUserCastOrder(state, extra.actions, cont_order,
                               extra.searched_order ? "cont-searched" : (bp_searched_here ? "cont-bp" : "cont"),
                               is_pre_combat_main);
        }
        exec_cont_reveal_precast(extra);   // position-0 reveal outlets (apply_continuation_plan's twin)
        // The continuation's own line for its cast section (ApplyPlanDirect's cont_line_armed twin).
        std::optional<LineUnpaidCostScope>  cont_luc;
        std::optional<LineOpensUnseenScope> cont_lou;
        std::optional<LineUnseenCarriedScope> cont_luk;
        std::optional<LineReducerCreditScope> cont_lrc;   // MTG_CONT_LINE_KEEP
        std::optional<LineSeqScope> cont_lsq;            // MTG_CONT_LINE_SEQ
        ExecBindContinuationLine(state, exec_line_invoker, extra.actions, cont_luc, cont_lou, cont_luk, cont_lrc, cont_lsq);
        const std::vector<Action>* const saved_line_invoker = exec_line_invoker;
        exec_line_invoker = &extra.actions;   // restored where the section's line closes, below
        for (std::size_t cpos = 0; cpos < cont_order.size(); ++cpos)
        {
            const int ci = cont_order[cpos];
            const Action& a = extra.actions[ci];
            if (a.kind == Action::Kind::ActivateVial)
            { deploy_via_vial(a.card_name, a.tutor_target.str()); resolve_now(); cont_unlock->Fire(&cont_unlock_fired);
              exec_cont_land_hook(rdb_land, a); continue; }
            if (a.kind == Action::Kind::CastFromGraveyard)   // at its rank (GyCastRidesCastSequence)
            { cast_gy_action(a); resolve_now(); cont_unlock->Fire(&cont_unlock_fired);
              exec_cont_land_hook(rdb_land, a); continue; }
            {
                m_cast_riders = CastRiders::Of(a); cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); resolve_now(); walker_cast_activation(a);
                const bool cont_cast_paid = last_cast_paid;   // before the nested re-solve overwrites it
                const bool put_armed_c = put_in_hand_armed(BpNameOf(a));
                // A failed Grim Tutor cast cannot add a card to hand. In Blood
                // Sun continuations, retrying it at the same breakpoint can
                // re-solve an unchanged state until the recursion cap.
                const bool bs_failed_grim = BloodSunNoFailedGrimBpOn() && !cont_cast_paid
                    && a.card_name == "Grim Tutor"
                    && std::string(ResolveProvider(state).Name()) == "BloodSun";
                // MTG_EXEC_FAILED_CAST_NO_RESOLVE: an UNPAID continuation cast opens no nested
                // breakpoint either (the rollout's continuation apply_one returns before arming).
                if ((is_draw_engine(BpNameOf(a)) || put_armed_c)
                    && (cont_cast_paid || (!ExecFailedCastNoResolve() && !bs_failed_grim)))
                {
                    rdb_site = CardDatabase::Instance().Lookup(BpNameOf(a));
                    pin_rdb_hand();
                    rdb_site_activated = false;   // a CAST-armed site
                    if (TurnSolver::BreakpointHandSnapshotWanted(state))
                    {
                        rdb_plan_casts.clear();
                        for (const Action& pa : extra.actions)
                        {
                            if (pa.kind != Action::Kind::CastFromHand) { continue; }
                            rdb_plan_casts.push_back(std::hash<std::string>{}(pa.card_name));
                        }
                    }
                    // BREAKPOINT LEFTOVERS: this continuation's remaining casts go to the nested one.
                    const bool lo_gathered = cont_cast_paid
                        && gather_leftovers(extra.actions,
                                            std::vector<int>(cont_order.begin() + static_cast<long>(cpos) + 1,
                                                             cont_order.end()),
                                            BpNameOf(a));
                    rdb_lo_taken = false;
                    resolve_draw_breakpoint(bp_depth + 1);
                    rdb_leftovers.clear();
                    if (lo_gathered && rdb_lo_taken) { break; }
                }
            }
            cont_unlock->Fire(&cont_unlock_fired);
            exec_cont_land_hook(rdb_land, a);   // a positioned continuation land after its watcher
        }
        for (const Action& a : extra.actions)
        {
            // Under SacLandCastsInOrder every sac-land cast was sequenced (and cast) above.
            if (a.kind == Action::Kind::CastFromHand && a.sacrifice_land && !cont_sac_in_order)
            { m_cast_riders = CastRiders::Of(a); cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); resolve_now(); walker_cast_activation(a);
              exec_cont_land_hook(rdb_land, a); }
        }
        for (std::size_t gi = 0; gi < extra.actions.size(); ++gi)
        {
            const Action& a = extra.actions[gi];
            if (OrderHoldsGyCast(extra.actions, cont_order, gi)) { continue; }   // cast at its rank above
            if (a.kind == Action::Kind::CastFromGraveyard)
            { cast_gy_action(a); resolve_now(); exec_cont_land_hook(rdb_land, a); }
        }
        // ...and a positioned land whose watcher never came: after the continuation's casts, as the
        // rollout's apply_continuation_plan plays it.
        exec_cont_land_finish(rdb_land);
        cont_unlock.reset();   // the cast section ends here, as the rollout's apply_plan_actions does
        cont_lsq.reset();      // MTG_CONT_LINE_SEQ
        cont_lrc.reset();      // MTG_CONT_LINE_KEEP: the rung's seed before the hold it follows
        cont_lou.reset();      // ...and with it the continuation's line
        cont_luc.reset();
        exec_line_invoker = saved_line_invoker;
        // An unbranched-canon continuation dispatches no activations below, so the Equips its cast
        // section fired would leave no log line; every other route logs them in the trailing pass.
        if (extra.cont_canon && m_logger)
        {
            for (const Action& f : cont_unlock_fired)
            {
                std::string host = "#" + std::to_string(f.sac_victim_id);
                for (const Permanent& p : state.battlefield)
                {
                    if (p.controller_index == state.active_player_index && p.card.m_number == f.sac_victim_id)
                    { host = p.card.m_name.str(); break; }
                }
                m_logger->LogAbility(f.sac_source_id, f.card_name.str(), "equip -> " + host);
            }
        }
        // ...then the continuation's BOARD ACTIVATIONS, after its casts -- lockstep twin of
        // ApplyPlanDirect's apply_continuation_activations (the Sheets look an Ice-Fang Coatl draw
        // offers: Snow s5005 gi147). The trailing pass is a no-op on a cast-only continuation.
        // A site-8 continuation's activations run AT ONCE, inside the trailing pass that raised it -- the
        // rollout's site-8 branch calls apply_trailing_activations(extra.actions) right there. Queueing them
        // (exec_continuation_activations while main_trailing_done is false) lost them: the queue is cleared
        // unrun when that same pass ends. MTG_EXEC_SITE8_CONT_INLINE (EngineFlags.h).
        if (!extra.cont_canon)   // Plan::cont_canon (lockstep)
        {
            exec_continuation_trailing(extra, rdb_acts_inline);
        }
        // SITE 9 AFTER THE DEFERRED CONTINUATION (MTG_SITE9_AFTER_DEFERRED), the rollout's chain test for test:
        // the first follow-up needs the snapshot taken at entry, a non-empty continuation as occurrence 0 and nothing
        // nested counted (bp_seen_exec == 1); each later one the re-open rules of the main site-9 twin. Opened only
        // when the plan's choice targets it (the rollout records an untargeted one latent and applies nothing).
        bool s9_go = false;
        if (s9d_pass == 0)
        {
            s9_go = s9d_on && bp_seen_exec == 1 && !extra.actions.empty() && !OpponentHasLost(state)
                 && TurnSolver::PostEntryActivationPending(state, s9d_keys);
            if (s9_go) { s9_keys = s9d_keys; if (s9_cyc) { TurnSolver::Site9ChainRepeats(s9_chain, state); } }
        }
        else
        {
            s9_go = s9_reopen && !extra.actions.empty() && !OpponentHasLost(state)
                 && !(s9_cyc && TurnSolver::Site9ChainRepeats(s9_chain, state))
                 && TurnSolver::PostEntryActivationPending(state, s9_keys);
        }
        if (!s9_go || s9d_pass >= kSite9ReopenCeiling
            || !(plan.bp_all || TurnSolver::BpChoiceAt(plan, bp_seen_exec) >= 0))
        { break; }
        s9_keys = TurnSolver::SnapshotActivatableAbilities(state);
        {
            const int s9_idx = bp_seen_exec++;
            const int s9_ch  = TurnSolver::BpChoiceAt(plan, s9_idx);
            TurnSolver::Site9Trace(s9d_pass == 0 ? "exd" : "exd+", state, plan, is_pre_combat_main);
            const bool s9_dem = TurnSolver::IsBpDemotedChoice(s9_ch);
            TurnSolver::Plan s9_pick;   // the one entry played, read through the memo entry's view (PickBreakpointPlan)
            int s9_ci = -1;
            const int s9_n = TurnSolver::PickBreakpointPlan(state, is_pre_combat_main, 0, s9_ch, s9_ci,
                                                            s9_dem ? nullptr : &s9_pick);
            const std::vector<TurnSolver::Plan> s9_demoted = s9_dem
                ? TurnSolver::EnumerateBreakpointDemoted(state, is_pre_combat_main) : std::vector<TurnSolver::Plan>{};
            const std::size_t s9_dj = s9_dem ? static_cast<std::size_t>(s9_ch - TurnSolver::kBpDemotedChoice) : 0;
            if (!(s9_dem ? (s9_dj < s9_demoted.size()) : (s9_ci >= 0 && s9_ci < s9_n)))
            { break; }
            extra = s9_dem ? s9_demoted[s9_dj] : s9_pick;
            restart_main_preparation(extra);
            // Its land (bp_play_searched_land's twin, as the main site-9 twin plays it).
            if (extra.land_decided && !extra.land_to_play.empty() && exec_cont_lands_held == 0
                && !exec_cont_land_defer(rdb_land, extra))
            { std::optional<ScriptedTopChoice> _cstc;
              if (extra.scry_choice >= 0) { _cstc.emplace(extra.scry_choice); }
              const ManaCost _lfd_c = LineCastCostTotal(extra.actions);
              LandFloatDemandScope _lfd(&_lfd_c);
              TryPlaySpecificLand(state, extra.land_to_play, extra.fetch_target, extra.land_face, -1, extra.land_from_top, extra.land_exile_number); }
        }
        }   // the continuation / site-9 chain loop
        if (native_event != nullptr)
        {
            const bool same = boardid::BoardsEqual(*native_event->exit, state);
            if (!same)
            {
                if (NonconvTraceSeedMatches(state.game_seed))
                { std::fprintf(stderr, "[observed-native] node exit mismatch site=%d\n", native_event->site); }
                reject_observed_native();
            }
            else
            {
                observed_node_consumed = true; ++m_observed_native_nodes;
                if (NonconvTraceSeedMatches(state.game_seed))
                { std::fprintf(stderr, "[observed-native] node complete exact=1 index=%zu\n", observed_native->index); }
            }
            // The observed continuation already owns its explicit land decision.
            // Scoring closes this node here; fallback flood-keep is a new decision.
            return;
        }
        // Flood-keep (fallback path): if the draw overfilled the hand and the land drop is
        // still open (deferred before Treasure Hunt), play it now -- TryPlayLand prioritizes a
        // drawn Reliquary Tower when flooding (see its pre-pass), keeping the whole draw as
        // Land's Edge ammo instead of discarding it at cleanup (gi=65). Only when flooding, so
        // non-flood draw turns keep their normal land timing. HOLD the drop when the hand is the
        // marginal Land's Edge ammo for a lethal this turn (HoldDeferredDropForLethal, mirrors
        // the search's
        // play_drawn_flood_keep_land) so the deferred drop isn't spent out of the ammo pool.
        // HoldDeferredDropForFurtherDig is mirrored here for the SAME reason as
        // HoldDeferredDropForLethal: the rollout applies it in
        // play_drawn_flood_keep_land, so an executor that developed the drop anyway would play a land
        // the proved line does not -- a rollout/execution divergence, not a heuristic disagreement.
        // The keep-land case (PostDrawKeepLandName) still goes through TryPlayLand's own Reliquary pre-pass.
        // Skipped entirely when the continuation was SEARCHED: the drop is then part of the scored
        // plan (played above, or deliberately deferred), and a static flood-keep play on top would
        // be exactly the un-searched land choice this whole mechanism removes.
        if (!bp_searched_here
            && is_pre_combat_main
            && static_cast<int>(state.ActivePlayer().hand.size()) > 7
            && !ResolveProvider(state).HoldDeferredDropForLethal(state, state.active_player_index))
        {
            const int          apx  = state.active_player_index;
            const std::string  keep = ResolveProvider(state).PostDrawKeepLandName(state, apx);
            if (!keep.empty() || !ResolveProvider(state).HoldDeferredDropForFurtherDig(state, apx))
            { TryPlayLand(state); }
        }
    };

    // The trailing-activation pass is DEFINED here, ahead of the main cast loop, because the loop's
    // inline breakpoints (resolve_draw_breakpoint / replay_recorded) dispatch a continuation's board
    // activations through it. It still RUNS where it always did: the call after the cast loop.
    // Costed sac outlets (Siege-Gang / Pashalik) + Twinshot channel: executor mirror of the rollout
    // trailing pass. Pay the mana from the pool left after casts (BuildAvailableMana + TapForCost,
    // the byte-identical mirror of TapForCostDirect), then realise the effect; a stranded outlet is
    // a no-op in both worlds -> lockstep.
    // Viewer/digest visibility for the equipment-deck ability applies below (2026-08-14):
    // Equip / Jitte mode / Stoneforge put / Balan attach-all were applied silently -- the game
    // log showed the equipment appear via CAST_SPELL and damage change, but never WHERE it went
    // or WHICH ability fired, so the play viewer could not render an equipment deck's turns and
    // the play digest was blind to equip destinations (two different hosts -> same digest).
    // Logged via LogAbility (folds into the digest -> a deliberate fingerprint improvement;
    // digest-moving for decks that equip, flagged for GT rebaseline).
    auto bf_name = [&](int num) -> std::string {
        // Own side first (card numbers are unique per deck; the opponent's spawns share
        // m_number 0), then the opponent's -- a Jitte -1/-1 target is an opponent creature.
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index == state.active_player_index
                && p.card.m_number == num) { return p.card.m_name.str(); }
        }
        for (const Permanent& p : state.battlefield)
        { if (p.card.m_number == num) { return p.card.m_name.str(); } }
        return "#" + std::to_string(num);
    };
    // A LAMBDA (recursive, hence std::function) rather than a bare loop, mirroring
    // ApplyPlanDirect's apply_trailing_activations: the pod-chain breakpoint twin (site 7,
    // inside the ActivatePod branch) applies its continuation's activations through this same
    // dispatcher -- the chain itself -- and a continuation Pod activation re-enters the site
    // (bounded: every activation taps a Pod). Called with plan.actions exactly where the loop
    // stood -- byte-identical for every plan that opens no pod site.
    exec_trailing_activations =
        [&](const std::vector<Action>& trailing_acts_in)
    {
    // EXECUTOR TWIN of ApplyPlanDirect's provider-declared activation order. This MUST mirror the
    // search side: the search scores a line with the activations in this order, and if the executor
    // ran them in a different one the played turn would not be the turn that was scored. No deck
    // opinion -> no copy, no sort, byte-identical.
    std::vector<Action>        _ord_buf;
    const std::vector<Action>* _acts = &trailing_acts_in;
    {
        const DecisionProvider& _p = ResolveProvider(state);
        bool _any = false;
        for (const Action& a : trailing_acts_in)
        {
            if (!TurnSolver::IsTrailingActivation(a.kind)) { continue; }
            const CardDefinition* d = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
            if (d != nullptr && _p.ActivationOrderRankForAction(state, *d, a) != 0) { _any = true; break; }
            if (TurnSolver::TrailingForcedLast(a)) { _any = true; break; }   // Kessig Wolf Run's max-X pump (rollout twin)
            if (TurnSolver::TrailingRetokenUntap(a)) { _any = true; break; }   // Lodge's retoken untap (rollout twin)
        }
        if (!_any) { _any = TurnSolver::TrailingHasCountBands(trailing_acts_in); }   // Vampires B count bands
        if (_any)
        {
            _ord_buf = trailing_acts_in;
            TurnSolver::OrderTrailingActivations(state, _ord_buf);
            _acts = &_ord_buf;
        }
        // MTG_SAC_FODDER_ACT_MAKER: a sac of fodder this line makes runs after its maker (see
        // TurnSolver::DeferSameLineSacs; lockstep twin of ApplyPlanDirect's trailing pass).
        if (TurnSolver::HasSameLineTrailingSac(*_acts))
        {
            if (_acts != &_ord_buf) { _ord_buf = trailing_acts_in; _acts = &_ord_buf; }
            TurnSolver::DeferSameLineSacs(_ord_buf);
        }
    }
    const std::vector<Action>& trailing_acts = *_acts;
    // EXECUTOR TWIN of the rollout's activation-tap reserve (MTG_ACT_TAP_RESERVE, default off -> empty
    // vector -> byte-identical). Installed here and not only in the cast section because the defect is
    // activation-vs-ACTIVATION -- see the flag's note in EngineFlags.h. Reserving in one world and not
    // the other would make the played turn differ from the scored one, which is the whole reason this
    // reserve has a single shared producer. Installed only when non-empty -- see the rollout twin for
    // why an empty scope is not a no-op.
    ActLinePassScope _act_line_pass;   // pending-only activation hold (ManaPayment.h); rollout twin too
    std::optional<PlanSourceReserveScope> _act_reserve;
    {
        std::vector<int> _act_hold = TurnSolver::ActivationTapReserveUnion(state, trailing_acts);
        if (!_act_hold.empty()) { _act_reserve.emplace(std::move(_act_hold)); }
    }
    // KILI'S STORIED WAIVER -- resolved ONCE per trailing pass, before any equip is paid, because
    // StoriedWaivedEquipId reads `equip_activated_this_turn` and the first equip below flips it.
    // Computed from the SAME list in the SAME position in both worlds, so the executor and the
    // rollout cannot disagree about which equip is free. 0 = no waiver applies.
    // Not const: an equip with no legal target is never activated, so when the one the waiver was
    // assigned to is refused the waiver moves on to the equips still to come (lockstep twin in
    // ApplyPlanDirect; see EquipTargetNotACreatureNow).
    int _storied_waived = TurnSolver::StoriedWaivedEquipId(state, trailing_acts);
    for (const Action& a : trailing_acts)
    {
        if (a.kind == Action::Kind::SacCreatureOutlet)
        {
            // Falkenrath Pit Fighter (Vampires A2) -- executor twin of the rollout's sequence:
            // liveness first, then the mana under the creature-source scope, then the shared apply.
            const CardDefinition* sod = a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name);
            if (sod != nullptr && IsDiscardSacOutlet(sod->params))
            {
                if (SacOutletLive(state, state.active_player_index, a.sac_source_id, a.sac_victim_id,
                                  a.victim_name.str(), a.discard_name.str()))
                {
                    CreatureAbilityPayScope sac_pay_scope;
                    ManaPool avail = AvailableManaPool(state);
                    ActLinePayScope _act_line_pay(OutletOwnCost(a));   // its pips are not hold demand (rollout twin)
                    if (TapForCost(state, OutletOwnCost(a), avail, /*for_creature=*/false))
                    {
                        _act_line_pay.Paid();
                        const MadnessHostScope _mh(&MadnessPayer(), MadnessPinOf(a));   // A1 (rollout twin)
                        const bool done = ApplyDiscardSacOutlet(state, state.active_player_index,
                                                                a.sac_source_id, a.sac_victim_id,
                                                                a.victim_name.str(), a.discard_name.str());
                        if (m_logger && done)
                        {
                            m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                                 "discard + sacrifice: draw (discarded "
                                                 + (a.discard_name.empty() ? std::string("chosen card")
                                                                           : a.discard_name.str()) + ")");
                        }
                    }
                }
                continue;
            }
            // A reveal outlet that already ran at its position (Martyr of Sands) is not paid for again
            // (rollout twin). The discard-cost outlets above never carry a position.
            if (a.chosen_x > 0 && TurnSolver::PositionedRevealOutletSpent(state, a)) { continue; }
            // Courtyard pay-scope fix (MTG_SAC_OUTLET_PAY_SCOPE; lockstep twin of the rollout's).
            std::optional<CreatureAbilityPayScope> sac_pay_scope;
            if (SacOutletPayScopeOn()
                && PermAbilitySourceIsCreature(state, state.active_player_index, a.sac_source_id))
            { sac_pay_scope.emplace(); }
            // §2b: never eat this activation's own source or baked victim (rollout twin).
            const PaySacSpareScope _spare(a.sac_source_id, a.sac_victim_id);
            ManaPool avail = AvailableManaPool(state);
            if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
            {
                if (a.sac_count > 1)
                { if (a.sac_victim_id != 0)
                  { ApplyPersistLoop(state, state.active_player_index, a.sac_source_id, a.sac_victim_id, a.sac_count); }
                  else
                  { ApplySacCreatureOutletBurst(state, state.active_player_index, a.sac_source_id, a.sac_count); } }
                else
                { ApplySacCreatureOutlet(state, state.active_player_index, a.sac_source_id, a.sac_victim_id,
                                         a.chosen_float_color.str()); }
            }
        }
        else if (a.kind == Action::Kind::GraveyardExileAbility)
        {
            // Deathrite abilities 2/3 (executor mirror of the rollout's trailing pass).
            ManaPool avail = AvailableManaPool(state);
            if (a.gy_exile_mode == 3)
            {
                const MadnessPayFn payer = [this](GameState& s, const ManaCost& c) {
                    ManaPool pool = AvailableManaPool(s); return TapForCost(s, c, pool, false);
                };
                if (!ApplyGraveyardDamageAbility(state, state.active_player_index, a.sac_source_id,
                                                 a.tutor_target, a.enchant_target, payer))
                { NoteGraveyardDamageDrop(state, a); }   // reporting only (rollout twin)
            }
            else if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
            { ApplyGraveyardExileAbility(state, state.active_player_index, a.sac_source_id, a.gy_exile_mode); }
        }
        else if (a.kind == Action::Kind::GraveyardReturnAbility)
        {
            // Haven of the Spirit Dragon (executor mirror of the rollout's trailing pass). The Haven
            // never pays its own {2} (MTG_RESTRICTED_MANA_RANK; lockstep with TurnSolver's site).
            // (SelfTapSrcScope / NoteGraveyardReturnDrop: reporting only, lockstep with TurnSolver's site.)
            ManaPool avail = AvailableManaPool(state);
            const std::uint64_t self_bit = RestrictedManaRankOn() ? SelfTapSourceHoldBit(state, a.sac_source_id) : 0ull;
            dmgev::PayHoldScope _self_hold(dmgev::t_pay_hold | self_bit);
            const SelfTapSrcScope _self_src(self_bit != 0 ? a.sac_source_id : 0);
            if (!TapForCost(state, a.cost, avail, /*for_creature=*/false)
                || !ApplyGraveyardReturnAbility(state, state.active_player_index, a.sac_source_id,
                                                a.tutor_target, a.sac_victim_id))
            { NoteGraveyardReturnDrop(state, a); }
        }
        else if (a.kind == Action::Kind::CompanionToHand)
        {
            if (!state.stack.empty() || !CompanionInSideboard(state, state.active_player_index,
                                                               a.sac_source_id)) { continue; }
            ManaCost fee; fee.generic = 3;
            ManaPool avail = AvailableManaPool(state);
            if (!TapForCost(state, fee, avail, /*for_creature=*/false)) { continue; }
            if (PutCompanionIntoHand(state, state.active_player_index, a.sac_source_id)
                && a.chosen_x == 1)
            { cast_by_name(a.card_name); resolve_now(); }
        }
        else if (a.kind == Action::Kind::GraveyardPlayAbility)
        {
            // Kaldring (executor mirror): probe stranded-ness FIRST, then pay the played card's
            // own cost, then commit -- lockstep twin of the rollout's trailing-pass site.
            const CardDefinition* td = CardDatabase::Instance().Lookup(a.tutor_target);
            // Giada: lockstep with the rollout's twin of this site -- the played card's subtypes
            // bind a subtype-restricted source exactly as a hand cast's would.
            SpellSubtypePayScope _ssps(td ? &td->card : nullptr);
            ManaPool avail = AvailableManaPool(state);
            if (ApplyGraveyardPlayAbility(state, state.active_player_index, a.sac_source_id,
                                          a.tutor_target.str(), /*commit=*/false)
                && TapForCost(state, a.cost, avail,
                              /*for_creature=*/td && td->card.IsCreature()))
            {
                ApplyGraveyardPlayAbility(state, state.active_player_index, a.sac_source_id,
                                          a.tutor_target.str(), /*commit=*/true);
                if (m_logger)
                {
                    m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                         "played " + a.tutor_target.str()
                                         + " from the graveyard (tapped)");
                }
            }
        }
        else if (a.kind == Action::Kind::ActivateRevealTop)
        {
            // Call of the Wild (executor mirror): pay K x cost, K sequential reveal-deploys.
            ManaPool avail = AvailableManaPool(state);
            if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
            {
                for (int k = 0; k < std::max(1, a.chosen_x); ++k)
                { if (!ApplyRevealTopDeploy(state, state.active_player_index)) { break; } }
            }
        }
        else if (a.kind == Action::Kind::ActivatePod)
        {
            // Birthing Pod (executor mirror): the SAME PerformPodActivate the rollout ran.
            // Phyrexian variant: life gate first (no mutation), deduct once the mana commits --
            // lockstep twin of the rollout's trailing-pass site.
            ManaPool avail = AvailableManaPool(state);
            if ((a.phyrexian_life == 0
                 || state.players[state.active_player_index].life > a.phyrexian_life)
                && TapForCost(state, a.cost, avail, /*for_creature=*/false))
            {
                state.players[state.active_player_index].life -= a.phyrexian_life;
                const bool done = PerformPodActivate(state, state.active_player_index,
                                                     ResolvePodSourceId(
                                                         state, state.active_player_index,
                                                         a.sac_source_id, a.card_name),
                                                     a.sac_victim_id, a.tutor_target.str());
                if (m_logger && done)
                {
                    m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                         "pod -> " + a.tutor_target.str()
                                             + (a.phyrexian_life > 0 ? " (paid 2 life)" : ""));
                }
                // BREAKPOINT SITE 7 executor twin (lockstep pair of ApplyPlanDirect's pod-chain
                // site; header note at TurnSolver::PodBreakpointClassOn). Same gates, same
                // counting: only an ENABLED class increments the shared index (mirrors
                // bp_searched_plan's class_on counting), and the searched continuation indexes
                // the SHARED EnumerateBreakpointPlans list -- re-solving greedily for a plan
                // that scored a searched continuation would realise a turn the search never
                // scored (fd-diverge). Human play never auto-continues: the human owns the rest
                // of the phase (Pod #2 with the fetch as victim is on the next decision poll).
                if (done && a.tutor_target != kPodNoFetch && !HumanPlayActive()
                    && TurnSolver::PodBreakpointClassOn()
                    && TurnSolver::PodChainAnotherActivatablePod(state))
                {
                    TurnSolver::Plan extra;
                    bool pod_bp_searched = false;
                    // The continuation's positioned land, if any (ExecContLand; guarded likewise).
                    ExecContLand pod_land;
                    struct PodLandGuard
                    {
                        ExecContLand& l; int& held;
                        ~PodLandGuard() { if (l.pending) { l.pending = false; --held; } }
                    } _pod_land_guard{ pod_land, exec_cont_lands_held };
                    const int pod_bp_idx = (plan.bp_choice >= 0) ? bp_seen_exec++ : -1;
                    // ELIGIBILITY AND THE CHAIN SENTINEL, in lockstep with bp_searched_plan and the
                    // main site (2026-10-15). This twin used to test `pod_bp_idx == plan.bp_at` and
                    // index cands with the raw bp_choice, so a bp_all (uniform) variant's pod
                    // occurrence at any OTHER index, and a CHAIN variant (kBpChainChoice + j) at its
                    // own index, fell through to the committed mirror's canon or the re-solve while
                    // the rollout had applied the variant's continuation: the committed line was not
                    // the line the search scored.
                    const int pod_ch = TurnSolver::BpChoiceAt(plan, pod_bp_idx);   // incl. MTG_BP_DEV_SEQ's bp_pre
                    if (pod_bp_idx >= 0 && pod_ch >= 0 && !blindsearch::NoReplay())
                    {
                        // Size, chain walk and the one entry played, through the memo entry's view (PickBreakpointPlan).
                        TurnSolver::Plan pod_pick;
                        int pod_ci = -1;
                        const int pod_n = TurnSolver::PickBreakpointPlan(
                            state, is_pre_combat_main, 0, pod_ch, pod_ci,
                            TurnSolver::IsBpDemotedChoice(pod_ch) ? nullptr : &pod_pick);
                        // EMPTY ARM lockstep -- the pod twin of the main site's special-case. Same
                        // reason, same shape: the sentinel is not an index and must not fall through
                        // to the re-solve, which would act where the search scored "done".
                        // DEMOTED lockstep -- the pod twin of the main site's (MTG_BP_NEW_ONLY_DEMOTE).
                        const bool pod_dem = TurnSolver::IsBpDemotedChoice(pod_ch);
                        const std::vector<TurnSolver::Plan> pod_demoted = pod_dem
                            ? TurnSolver::EnumerateBreakpointDemoted(state, is_pre_combat_main)
                            : std::vector<TurnSolver::Plan>{};
                        const std::size_t pod_dj = pod_dem
                            ? static_cast<std::size_t>(pod_ch - TurnSolver::kBpDemotedChoice) : 0;
                        if (pod_ch == TurnSolver::kBpEmptyChoice
                            || (pod_dem && pod_dj >= pod_demoted.size()))
                        {
                            extra              = TurnSolver::Plan{};
                            extra.land_decided = true;
                            pod_bp_searched    = true;
                        }
                        else if (pod_dem || (pod_ci >= 0 && pod_ci < pod_n))
                        {
                            extra           = pod_dem ? pod_demoted[pod_dj] : pod_pick;
                            restart_main_preparation(extra);
                            pod_bp_searched = true;
                            // The continuation's land is part of the searched decision
                            // (mirrors bp_play_searched_land; no Karoo reservation can be live
                            // this deep in the trailing pass -- it was consumed after the casts).
                            if (extra.land_decided && !extra.land_to_play.empty() && exec_cont_lands_held == 0
                                && !exec_cont_land_defer(pod_land, extra))   // a positioned land waits
                            { std::optional<ScriptedTopChoice> _cstc;   // the continuation land's own scry pin (ContPins)
                  if (extra.scry_choice >= 0) { _cstc.emplace(extra.scry_choice); }
                  const ManaCost _lfd_c = LineCastCostTotal(extra.actions);   // twin of bp_play_searched_land (g_land_float_demand)
                  LandFloatDemandScope _lfd(&_lfd_c);
                  TryPlaySpecificLand(state, extra.land_to_play, extra.fetch_target, extra.land_face, -1, extra.land_from_top, extra.land_exile_number); }
                        }
                    }
                    // COMMITTED POD MIRROR (USER 2026-10-03: "We should not search again") -- the pod
                    // twin of resolve_draw_breakpoint's COMMITTED SITE-8 MIRROR. ApplyPlanDirect scored
                    // an untargeted occurrence with bp_searched_plan's canon default or EMPTY
                    // (TurnSolver::BpUnbranchedCanon, shared); re-solving here instead ran a deck-depth
                    // SolveWithLookahead on a line already scored, and realised a different turn.
                    // ...and an occurrence BEFORE the plan's targeted one, on an unverified line too: the
                    // main site's PRE-TARGET rule (lockstep up to the plan's own searched decision).
                    const TurnSolver::BpOccurrence pod_occ = TurnSolver::ClassifyBpOccurrence(plan, pod_bp_idx);
                    if (!pod_bp_searched && !blindsearch::NoReplay()
                        && TurnSolver::ExecMirrorsUnreplayedBp(pod_occ, fd_plan_committed, fd_plan_verified))
                    {
                        if (!TurnSolver::BpUnbranchedCanon(state, is_pre_combat_main, plan, pod_bp_idx,
                                                           /*class_on=*/true, extra))
                        { extra = TurnSolver::Plan{}; extra.land_decided = true; }
                        pod_bp_searched = true;
                        if (extra.land_decided && !extra.land_to_play.empty() && exec_cont_lands_held == 0
                            && !exec_cont_land_defer(pod_land, extra))   // a positioned land waits
                        { std::optional<ScriptedTopChoice> _cstc;
                          if (extra.scry_choice >= 0) { _cstc.emplace(extra.scry_choice); }
                          const ManaCost _lfd_c = LineCastCostTotal(extra.actions);   // twin of bp_play_searched_land (g_land_float_demand)
                          LandFloatDemandScope _lfd(&_lfd_c);
                          TryPlaySpecificLand(state, extra.land_to_play, extra.fetch_target, extra.land_face, -1, extra.land_from_top, extra.land_exile_number); }
                    }
                    if (!pod_bp_searched)
                    {
                        // Same searched re-solve as the main breakpoint site above (the pod
                        // trailing-pass twin); see the comment there. No greedy hatch.
                        const bool pod_targeted = pod_occ == TurnSolver::BpOccurrence::Target;
                        execgreedy::RecordBpCause(pod_targeted); onecensus::NoteExecBpResolve(pod_targeted);
                        if (execgreedy::Enabled() && pod_targeted)
                        {
                            std::fprintf(stderr, "[bp-mismatch] pod %s seed=%llu T%d %s depth=%d idx=%d bp_at=%d "
                                         "choice=%d all=%d committed=%d verified=%d rollout=%d\n",
                                         ResolveProvider(state).Name(), static_cast<unsigned long long>(state.game_seed),
                                         state.turn_number, is_pre_combat_main ? "pre" : "post", m_lookahead_depth,
                                         pod_bp_idx, plan.bp_at, plan.bp_choice, plan.bp_all ? 1 : 0,
                                         fd_plan_committed ? 1 : 0, fd_plan_verified ? 1 : 0, m_in_rollout ? 1 : 0);
                        }
                        // depth > 0 REQUIRED -- see the main site's note (d0 is greedy by design);
                        // never gated on m_in_rollout (USER HARD RULE 2026-09-30).
                        if (m_lookahead_depth > 0)
                        {
                            if (execgreedy::Enabled())
                            { execgreedy::g_bp_searched.fetch_add(1, std::memory_order_relaxed); }
                            SearchBudget bp_budget = DecisionBudget();
                            turncensus::SiteTag _tcs(turncensus::kSitePodBp);   // census: pod twin
                            std::optional<GameState> _bsv;   // the blind search's view (blindsearch; off => `state`)
                            extra = onecensus::Timed([&] { return TurnSolver::SolveWithLookahead(blindsearch::View(state, _bsv, 0x504Full),
                                                                   is_pre_combat_main,
                                                                   m_lookahead_depth, m_max_turns,
                                                                   &bp_budget, true,
                                                                   m_search_post_combat, m_shared_tt); });
                            execgreedy::RecordReSolvePins(extra, plan);
                        }
                        else
                        {
                            execgreedy::Record(-1, m_in_rollout);
                            extra = onecensus::Timed([&] { return TurnSolver::Solve(state, is_pre_combat_main,
                                     TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, m_lookahead_depth)); });
                        }
                        adopt_resolve_post_apply(extra);
                        // The re-solve's LAND DROP -- twin of the main site (MTG_BP_RESOLVE_LAND).
                        if (BpResolveLandEnabled() && extra.land_decided
                            && !extra.land_to_play.empty() && exec_cont_lands_held == 0
                            && !exec_cont_land_defer(pod_land, extra))   // a positioned land waits
                        { std::optional<ScriptedTopChoice> _cstc;   // the continuation land's own scry pin (ContPins)
                  if (extra.scry_choice >= 0) { _cstc.emplace(extra.scry_choice); }
                  const ManaCost _lfd_c = LineCastCostTotal(extra.actions);   // twin of bp_play_searched_land (g_land_float_demand)
                  LandFloatDemandScope _lfd(&_lfd_c);
                  TryPlaySpecificLand(state, extra.land_to_play, extra.fetch_target, extra.land_face, -1, extra.land_from_top, extra.land_exile_number); }
                    }
                    // Precasts (SacForMana / Suspend / convoke taps) exactly as
                    // resolve_draw_breakpoint's pre-pass, then the casts in the executor's clean
                    // canonical order, then the continuation's ACTIVATIONS via this same trailing
                    // dispatcher -- the chain itself. Scope note: pod continuations belong to the
                    // one pod deck (Melira), which plays no Vial / opaque-order card -- extend
                    // this applier before a pod deck that does ever exists.
                    const ContPins ca_pins = ContPinsOf(extra);   // the continuation's during-cast pins (ContPins)
                    std::optional<ContPinScope> ca_scope;
                    if (ca_pins.Any()) { ca_scope.emplace(&ca_pins, state); }
                    exec_collected_orchard_prefix(extra);
                    for (const Action& ca : extra.actions)
                    {
                        if (ca.kind == Action::Kind::SacForMana)
                        { ApplySacForMana(state, state.active_player_index, ca.sac_source_id,
                                          TurnSolver::SacFloatColorFor(state, extra.actions, ca),
                                          ca.ritual_float, ca.sac_victim_id); }
                        else if (ca.kind == Action::Kind::Suspend)
                        { ApplySuspend(state, state.active_player_index, ca.card_name); }
                        else if (ca.kind == Action::Kind::CastFromHand
                                 && (ca.convoke_green > 0 || ca.convoke_other > 0))
                        { ApplyConvokeTapsForCard(state, state.active_player_index, ActionCastDef(ca), ca.convoke_green, ca.convoke_other); }
                    }
                    // The continuation's cast section (CastSectionUnlock; see resolve_draw_breakpoint).
                    std::optional<CastSectionUnlock> pod_unlock;
                    pod_unlock.emplace(state, extra.actions, nullptr, extra.cont_canon);
                    std::vector<int> pod_cont_order;
                    for (int ci = 0; ci < static_cast<int>(extra.actions.size()); ++ci)
                    {
                        const Action& ca = extra.actions[ci];
                        // Vial puts ride the cast sequence, exactly as resolve_draw_breakpoint and the
                        // rollout's apply_plan_actions sequence them (see the site-9 twin below).
                        if ((ca.kind == Action::Kind::CastFromHand && !ca.sacrifice_land)
                            || ca.kind == Action::Kind::ActivateVial)
                        { pod_cont_order.push_back(ci); }
                    }
                    // Graveyard casts ride the sequence where the rollout's apply_plan_actions rank-sorts
                    // this continuation (GyCastRidesCastSequence; resolve_draw_breakpoint's twin above).
                    if (!extra.searched_order)
                    {
                        bool gy_opaque = false;
                        for (const Action& ga : extra.actions)
                        { if (ga.kind == Action::Kind::CastFromHand && !ga.sacrifice_land && OrderingOpaque(ga.card_name)) { gy_opaque = true; break; } }
                        if (!gy_opaque || OpaqueCastOrderActive(state)) { AppendSequencedGyCasts(state, extra.actions, pod_cont_order); }
                    }
                    if (!extra.searched_order && pod_cont_order.size() > 1)
                    {
                        if (pod_land.pending && pod_land.slot > 0)
                        { TurnSolver::LandSlotWatchersFirst(state, extra.actions, pod_cont_order, pod_land.name); }   // land position: ties
                        std::stable_sort(pod_cont_order.begin(), pod_cont_order.end(),
                            [&](int x, int y)
                            { return CastOrderLess(state, extra.actions[x], extra.actions[y]); });
                        ApplyDeckCastArrangement(state, extra.actions, pod_cont_order);   // lockstep: apply_plan_actions
                        ApplyPayableCastOrder(state, extra.actions, pod_cont_order);   // MTG_ETB_TREASURE_SPEND / MTG_PAYABLE_ORDER (lockstep with ApplyPlanDirect)
                    }
                    exec_cont_reveal_precast(extra);   // position-0 reveal outlets (apply_continuation_plan's twin)
                    std::optional<LineUnpaidCostScope>  pod_luc;   // the continuation's own line (cont_line_armed twin)
                    std::optional<LineOpensUnseenScope> pod_lou;
                    std::optional<LineUnseenCarriedScope> pod_luk;
                    std::optional<LineReducerCreditScope> pod_lrc;   // MTG_CONT_LINE_KEEP
                    std::optional<LineSeqScope> pod_lsq;            // MTG_CONT_LINE_SEQ
                    ExecBindContinuationLine(state, exec_line_invoker, extra.actions, pod_luc, pod_lou, pod_luk, pod_lrc, pod_lsq);
                    for (int ci : pod_cont_order)
                    {
                        const Action& ca = extra.actions[ci];
                        if (ca.kind == Action::Kind::ActivateVial)
                        { deploy_via_vial(ca.card_name, ca.tutor_target.str()); resolve_now(); pod_unlock->Fire();
                          exec_cont_land_hook(pod_land, ca); continue; }
                        if (ca.kind == Action::Kind::CastFromGraveyard)   // at its rank (GyCastRidesCastSequence)
                        { cast_gy_action(ca); resolve_now(); pod_unlock->Fire(); exec_cont_land_hook(pod_land, ca); continue; }
                        m_cast_riders = CastRiders::Of(ca); cast_by_name(ca.card_name, ca.tutor_target, ca.chosen_x,
                                     ca.soulfire_own_targets, ca.ponder_keep, ca.crackle_targets,
                                     ca.splice_count, ca.chosen_float_color, ca.enchant_target,
                                     ca.free_cast, ca.bestow, ca.replicate_count, ca.convoke_green,
                                     ca.convoke_other, ca.phyrexian_life, ca.evoke, ca.adventure, ca.kicked);
                        resolve_now();
                        pod_unlock->Fire();
                        exec_cont_land_hook(pod_land, ca);   // a positioned continuation land after its watcher
                    }
                    for (const Action& ca : extra.actions)
                    {
                        if (ca.kind == Action::Kind::CastFromHand && ca.sacrifice_land)
                        {
                            m_cast_riders = CastRiders::Of(ca); cast_by_name(ca.card_name, ca.tutor_target, ca.chosen_x,
                                         ca.soulfire_own_targets, ca.ponder_keep, ca.crackle_targets,
                                         ca.splice_count, ca.chosen_float_color, ca.enchant_target,
                                         ca.free_cast, ca.bestow, ca.replicate_count, ca.convoke_green,
                                         ca.convoke_other, ca.phyrexian_life, ca.evoke, ca.adventure, ca.kicked);
                            resolve_now();
                            exec_cont_land_hook(pod_land, ca);
                        }
                    }
                    exec_cont_land_finish(pod_land);   // a positioned land whose watcher never came
                    pod_unlock.reset();   // the cast section ends before the trailing activations
                    pod_lsq.reset();      // MTG_CONT_LINE_SEQ
                    pod_lrc.reset();      // MTG_CONT_LINE_KEEP: the rung's seed before the hold it follows
                    pod_lou.reset();      // ...and with it the continuation's line
                    pod_luc.reset();
                    exec_continuation_trailing(extra, true);
                }
            }
        }
        else if (a.kind == Action::Kind::GraveyardExileGrow)
        {
            // Scavenging Ooze (executor mirror of the rollout's trailing pass).
            ManaPool avail = AvailableManaPool(state);
            if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
            {
                ApplyGraveyardExileGrow(state, state.active_player_index, a.sac_source_id,
                                        a.tutor_target.str());
            }
        }
        else if (a.kind == Action::Kind::TapMillToughness)
        {
            const bool applied = a.sac_source_id == -1
                ? ApplyPhenaxGodsMassMill(state, state.active_player_index) > 0
                : ApplyPhenaxTapMill(state, state.active_player_index, a.sac_source_id, a.player_target);
            if (applied && m_logger)
            { m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                   a.sac_source_id == -1 ? "mass mill opponent"
                                   : (a.player_target == state.active_player_index ? "mill self" : "mill opponent")); }
        }
        else if (a.kind == Action::Kind::PharikaExile)
        {
            ManaPool avail = AvailableManaPool(state);
            if (TapForCost(state, a.cost, avail, /*for_creature=*/false)
                && ApplyPharikaExile(state, state.active_player_index, a.sac_source_id,
                                      a.player_target, a.sac_victim_id) && m_logger)
            {
                m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                    a.def && a.def->params.gy_exile_creature_zombie_cost.has_value()
                        ? "exile creature; Zombie token" : "exile creature; Snake token");
            }
        }
        else if (a.kind == Action::Kind::BronzePut)
        {
            if (PutFromHandLegalIndex(state, state.active_player_index, a.sac_source_id,
                                      a.card_name.str()) >= 0)
            {
                ManaPool avail = AvailableManaPool(state);
                if (TapForCost(state, a.cost, avail, /*for_creature=*/false)
                    && ApplyPutFromHand(state, state.active_player_index, a.sac_source_id,
                                        a.card_name.str(), a.enchant_target) && m_logger)
                { m_logger->LogAbility(a.sac_source_id, "Purphoros, Bronze-Blooded", "put creature; sacrifice at end step"); }
            }
        }
        else if (a.kind == Action::Kind::BankManaTap)
        {
            if (ApplyKruphixBankTap(state, a.sac_source_id,
                                    TurnSolver::OrchardFloatColorFor(state, plan.actions, a).c_str()[0])
                && m_logger)
            { m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                a.card_name == "Forbidden Orchard" ? "tap for mana; create opponent Spirit" : "bank mana with Kruphix"); }
        }
        else if (a.kind == Action::Kind::Eternalize)
        {
            // Timeless Witness eternalize (executor mirror of the rollout's trailing pass).
            bool present = false;
            for (const Card& gc : state.players[state.active_player_index].graveyard)
            { if (gc.m_name == a.card_name) { present = true; break; } }
            ManaPool avail = AvailableManaPool(state);
            if (present && TapForCost(state, a.cost, avail, /*for_creature=*/false))
            {
                ApplyEternalize(state, state.active_player_index, a.card_name.str());
                if (m_logger) { m_logger->LogAbility(0, a.card_name.str(), "eternalize (4/4 black Zombie token)"); }
            }
        }
        else if (a.kind == Action::Kind::Unearth)
        {
            // Unearth (executor mirror of the rollout's trailing pass; one shared ApplyUnearth).
            if (UnearthGraveyardIndex(state, state.active_player_index, a.card_name.str(), a.sac_source_id) >= 0)
            {
                ManaPool avail = AvailableManaPool(state);
                if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
                {
                    ApplyUnearth(state, state.active_player_index, a.card_name.str(), a.sac_source_id);
                    if (m_logger)
                    {
                        const CardDefinition* ud = CardDatabase::Instance().Lookup(a.card_name.str());
                        m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                            ud && ud->params.gy_self_return_battlefield_cost.has_value()
                                ? "return from graveyard"
                                : "unearth from graveyard (haste; exiled at end step or if it would leave)");
                    }
                }
            }
        }
        else if (a.kind == Action::Kind::ComboRoute)
        {
            // THE MECHANICAL COMBO OFF ROUTE (lockstep with ApplyPlanDirect): all-or-nothing.
            //
            // TWO ROUTES SHARE THIS ACTION KIND and the provider picks which, because they are
            // mutually exclusive per deck (EDF's blink loop vs KittyEquipment's equip chain) and
            // sharing the kind is what lets every other reader of a verified go-off stay unchanged.
            // Dispatching on the provider rather than on a second kind also keeps the lockstep
            // law local: whichever route emitted the action is the route that applies it.
            const int r = ComboRouteApplyFor(state, state.active_player_index);
            if (m_logger)
            {
                m_logger->LogAbility(0, "Combo Off", r == 1 ? "combo route: win"
                                                    : r == 2 ? "loop: banked and deployed" : "combo route: no-op");
            }
        }
        else if (a.kind == Action::Kind::ActivateBlink)
        {
            // Eldrazi Displacer / Emiel (executor mirror): the SAME ApplyBlinkLoop the rollout
            // ran, so the realised line is the scored line. `available` is re-derived per payment
            // because the loop's untaps change the board between iterations.
            if (a.def != nullptr)
            {
                // THE STATE-TAKING TWIN OF THE PAYER (MTG_EDF_EXACT_EXECUTOR), built out of the
                // SAME payer the loop itself uses so the rehearsal and the real payment cannot
                // disagree. This is the committed line's real apply: if the search's trial verified
                // a kill with the in-loop guards live and this executor ran them on a flat pool,
                // the engine would report a win turn the replay does not reproduce. Every guard
                // that reads it additionally tests `ComboOffExactApplyActive()`, so with the lever
                // off this is one unused std::function per ActivateBlink action.
                const StateManaPayer probe =
                    [this](GameState& st, const ManaCost& c)
                    {
                        ManaPool avail = AvailableManaPool(st);
                        return TapForCost(st, c, avail, /*for_creature=*/false);
                    };
                const int done = ApplyBlinkLoop(
                    state, state.active_player_index,
                    ResolveBlinkPieceId(state, state.active_player_index,
                                        a.sac_source_id, a.card_name, /*outlet=*/true),
                    ResolveBlinkPieceId(state, state.active_player_index,
                                        a.sac_victim_id, a.victim_name, /*outlet=*/false),
                    a.def->params, std::max(1, a.chosen_x),
                    [&state, this](const ManaCost& c)
                    {
                        ManaPool avail = AvailableManaPool(state);
                        return TapForCost(state, c, avail, /*for_creature=*/false);
                    },
                    &probe);
                if (m_logger && done > 0)
                {
                    m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                         "blink x" + std::to_string(done));
                }
            }
        }
        else if (a.kind == Action::Kind::ActivatePermAbility)
        {
            // Vampires B (lockstep twin of the rollout's): the hand-source re-resolution and the steal's
            // searched target + tap spec scope.
            const int src_id = ResolveHandSourceActivation(state, a);
            const StealPinScope _steal_pin(a.enchant_target, a.steal_spec);
            // Shadowborn Apostle's searched readiness-count code + Demon (SacNamedTutorPut); {0, null} for
            // every other mode (never read). Lockstep twin in the other world.
            const bool sac_named = a.ability_mode == Action::AbilityMode::SacNamedTutorPut;
            const bool tap_tutor = a.ability_mode == Action::AbilityMode::TapTutorPut;
            // MTG_EYE_TUTOR_TRACE (diagnostic only, play-neutral: it reads, never writes): one line per EXECUTED
            // tutor-put activation of the real game (g_real_resolution) -- the job, seed, turn, the target the search
            // took, and the provider's menu recomputed on the live state (Keep Mana's Eye exception: menu of 2).
            if (tap_tutor && g_real_resolution && a.def != nullptr)
            {
                static const bool s_eye_trace = EnvOn("MTG_EYE_TUTOR_TRACE");
                if (s_eye_trace)
                {
                    std::vector<std::string> menu;
                    std::set<std::string> seen_n;
                    for (const Card& lc : state.players[state.active_player_index].library)
                    {
                        const CardDefinition* ld = CardDatabase::Instance().LookupCached(lc);
                        if (TapTutorPutLibraryCandidate(a.def->params, ld ? ld->card : lc)
                            && seen_n.insert(lc.m_name.str()).second)
                        { menu.push_back(lc.m_name.str()); }
                    }
                    const bool narrowed = ResolveProvider(state).TapTutorPutCandidates(state, *a.def, menu);
                    std::string ms;
                    for (const std::string& n : menu) { ms += (ms.empty() ? "" : "|") + n; }
                    std::fprintf(stderr, "[eyetrace] job=%s seed=%llu T=%d probe=%d pool=%d target=%s narrowed=%d"
                                         " menu_n=%zu menu=%s\n",
                                 heurarm::t_job_name ? heurarm::t_job_name : "-",
                                 static_cast<unsigned long long>(state.game_seed), state.turn_number,
                                 turncensus::t_probe, AvailableManaPool(state).Total(), a.tutor_target.str().c_str(),
                                 narrowed ? 1 : 0, menu.size(), ms.c_str());
                }
            }
            // Sterling Grove's searched tutor candidate (SacTutorTop) rides the same target slot. Twin in the other world.
            const bool sac_tutor_top = a.ability_mode == Action::AbilityMode::SacTutorTop;
            const SacNamedPinScope _sac_named_pin(sac_named ? a.sac_victim_id : 0,
                                                  (sac_named || tap_tutor || sac_tutor_top) ? &a.tutor_target.str() : nullptr);
            // Maze's End I2: the fetched land's searched as-enters choice (chosen_x = pin + 1). Twin in the other world.
            const LandEntryPinScope _le_pin(tap_tutor && a.chosen_x > 0 ? a.chosen_x - 1 : -1);
            // Den Protector's searched regrowth (a turn-face-up action's tutor_target); null for every other
            // mode, and for an unpinned flip (the provider's pick). Lockstep twin in the other world.
            const FaceUpRegrowPinScope _fu_pin(
                IsTurnFaceUpMode(a.ability_mode) && !a.tutor_target.empty() ? &a.tutor_target.str() : nullptr);
            // Kessig Wolf Run's searched target + X (TapTargetPump) -- lockstep twin of the rollout's.
            const bool tpump = a.ability_mode == Action::AbilityMode::TapTargetPump;
            const bool target_pump = a.ability_mode == Action::AbilityMode::TargetPump
                                  || a.ability_mode == Action::AbilityMode::CounterDestroyArtEnch   // Steelbane's target
                                  || a.ability_mode == Action::AbilityMode::FadeExileCreature;      // Parallax Wave's
            const bool untap_land = a.ability_mode == Action::AbilityMode::UntapLand;
            const TapTargetPumpPinScope _tpump_pin((tpump || target_pump || untap_land) ? a.sac_victim_id : 0,
                                                   tpump ? a.chosen_x : 0);
            if (tpump && g_play_target_chooser != nullptr) { g_tap_target_pump_pin.target = 0; }
            // Contested Cliffs' searched fight pair (TapFight: ours on sac_victim_id, theirs on enchant_target),
            // read by the liveness check and the resolver. {0, 0} for every other mode. Twin in the other world.
            const bool tfight = a.ability_mode == Action::AbilityMode::TapFight;
            const TapFightPinScope _tfight_pin(tfight ? a.sac_victim_id : 0, tfight ? a.enchant_target : 0);
            // Walking Ballista's searched ping TARGET (0 = the opponent's face); twin in the other world.
            const CounterPingTargetPinScope _cp_pin(
                a.ability_mode == Action::AbilityMode::CounterPing ? a.sac_victim_id : 0);
            if (a.def != nullptr && PermAbilitySourceLive(state, state.active_player_index,
                                                          src_id, a.ability_mode,
                                                          &a.discard_name.str())
                && (a.ability_mode != Action::AbilityMode::TavernFlip
                    || TavernFlipVictimLive(state, state.active_player_index, src_id, a.sac_victim_id)))
            {
                if (tpump && g_play_target_chooser != nullptr)
                { g_tap_target_pump_pin.target = ChooseTapTargetPumpTargetAtActivation(
                    state, state.active_player_index, *a.def, a.sac_victim_id); }
                // Human play picks both fight targets on the live board now (null chooser: pins stand).
                if (tfight) { ChooseTapFightTargetsAtActivation(state, state.active_player_index, *a.def); }
                // {T} half first -- see the rollout twin and SetPermTapped.
                const bool taps = PermAbilityTaps(a.ability_mode);   // SacDraw/Drain/ExileTop have no {T}
                std::optional<PlanSourceReserveScope> tavern_reserve;
                if (a.ability_mode == Action::AbilityMode::TavernFlip)
                {
                    std::vector<int> reserve = g_plan_reserved_sources;
                    reserve.push_back(a.sac_victim_id);
                    tavern_reserve.emplace(std::move(reserve));
                }
                // Lockstep twin of the rollout's creature-source pay scope (D12: Secluded Courtyard
                // may pay an ability of a creature source). Covers the K-1 repeat payments too.
                std::optional<CreatureAbilityPayScope> creature_ability_scope;
                if (PermAbilitySourceIsCreature(state, state.active_player_index, src_id))
                { creature_ability_scope.emplace(AbilitySourceCard(state, state.active_player_index, src_id)); }
                // Voldaren Estate's TRUE Blood cost at activation (lockstep twin of the rollout's).
                // ...and the Heliod + Ballista loop pays its TRUE cost now (PingLoopCostNow: the grant and/or
                // the {4} the board needs at this instant, never the plan-time estimate), lockstep in both
                // worlds -- so RunPingLoop never grants or tops up anything that was not paid.
                const ManaCost act_cost = (a.ability_mode == Action::AbilityMode::TapBlood)
                    ? TapBloodCostNow(state, state.active_player_index, *a.def)
                    : (a.ability_mode == Action::AbilityMode::PingLoop)
                    ? PingLoopCostNow(state, state.active_player_index, src_id).value_or(OutletOwnCost(a))
                    : OutletOwnCost(a);
                const ActivationDiscardPinScope _discard_pin(&a.discard_name.str());   // BloodDraw
                const MadnessHostScope _mh(&MadnessPayer(), MadnessPinOf(a));       // A1 (rollout twin)
                if (taps) { SetPermTapped(state, state.active_player_index, src_id, true); }
                // Heap Gate's other-Gate tap (rollout twin: ApplyPlanDirect). 0 for every other mode.
                const int other_tap = PayActivationOtherTap(state, state.active_player_index, src_id,
                                                            a.ability_mode, *a.def);
                ActLinePayScope _act_line_pay(act_cost);   // this activation's pips are NOT hold demand
                ManaPool avail = AvailableManaPool(state);
                // Kessig Wolf Run: {X}{R}{G} at the pinned X, or the max-X fold's largest payable X
                // (TapTargetPumpPay -- each attempt a fresh pool, the way every activation here pays).
                const bool paid = other_tap >= 0 && (tpump
                    ? TapTargetPumpPay(state, state.active_player_index, src_id, *a.def,
                                       [this, &state](const ManaCost& c)
                                       { ManaPool av = AvailableManaPool(state);
                                         return TapForCost(state, c, av, /*for_creature=*/false); })
                    : TapForCost(state, act_cost, avail, /*for_creature=*/false));
                if (!paid)
                {
                    if (taps) { SetPermTapped(state, state.active_player_index, src_id, false); }
                    UndoActivationOtherTap(state, state.active_player_index, other_tap);   // Heap Gate
                    // MTG_ACT_DROP_AUDIT "unpaid": the mana half failed and rolled back, so a pip the
                    // casts already spent is what lost this activation. Counter only -- see GameLogger.h.
                    if (ActDropAuditOn())
                    { NoteActDrop(3, a.card_name.str().c_str(), state.turn_number, a.cost.ManaValue()); }
                }
                else
                {
                    _act_line_pay.Paid();
                    // A joint payment's act hold (g_line_hold_has_acts; lockstep twin of ApplyPlanDirect's).
                    if (sac_named || g_line_hold_has_acts) { SubManaCost(g_line_unpaid_cost, act_cost); }
                    if (ActDropAuditOn()) { g_act_fired.fetch_add(1, std::memory_order_relaxed); }
                    // Site-8 detection input (lockstep twin of the rollout's): did the gated
                    // look-at-top (Scrying Sheets / Frost Augur) move a card into hand?
                    const bool snow_look = a.ability_mode == Action::AbilityMode::TapDraw
                        && !a.def->params.tap_draw_requires_top_supertype.empty();
                    const std::size_t hand_before = snow_look
                        ? state.players[state.active_player_index].hand.size() : 0;
                    // PRE-DRAW hand for site 8's condemnation snapshot -- the rollout's twin takes
                    // it at the same point. rdb_hand is otherwise written by cast_by_name, i.e. the
                    // hand before the turn's LAST CAST, which at a trailing activation is neither
                    // this moment nor this decision: the card the look finds would read as already
                    // in hand and be condemned as declined, the exact case the exemption exists for.
                    std::vector<int> snow_hand_before;
                    if (snow_look && TurnSolver::BreakpointHandSnapshotWanted(state))
                    { snow_hand_before = TurnSolver::HandCardNumbers(state); }
                    const ThresholdLootTargetScope _loot_target(a.draw_target);
                    if (a.ability_mode == Action::AbilityMode::FreneticStack)
                    { ResolveFreneticStack(state, state.active_player_index, src_id, a.chosen_x); }
                    else if (a.ability_mode == Action::AbilityMode::TavernFlip)
                    { ResolveTavernFlip(state, state.active_player_index, src_id, a.sac_victim_id); }
                    else { ApplyPermAbility(state, state.active_player_index, src_id, a.ability_mode); }
                    if (m_logger)
                    {
                        // Gated look (Scrying Sheets / Frost Augur): the find is a PUT-IN-HAND,
                        // not a draw (USER reveal!=draw convention, 2026-09-06) -- the generic
                        // TapDraw label would log "draw a card" and misrepresent it. Param-keyed,
                        // so every real tap-draw keeps its exact label (digest-stable elsewhere).
                        // Kessig Wolf Run: the X it paid and the creature it pumped (the pin, still live).
                        const std::string shown = snow_look ? std::string("look at top; put a snow card into hand")
                                                : tpump     ? TurnSolver::TapTargetPumpPaidLabel(state, *a.def)
                                                            : PermAbilityLabelFor(a.ability_mode, a.def);
                        // The digest folds the pre-relabel text (display-only relabels move no fingerprint).
                        const std::string folded = snow_look ? shown
                                                 : tpump     ? TurnSolver::TapTargetPumpPaidLabel(state, *a.def, /*for_digest=*/true)
                                                             : PermAbilityLabelForDigest(a.ability_mode, a.def);
                        m_logger->LogAbility(src_id, a.card_name.str(), shown, true,
                                             folded == shown ? nullptr : &folded);
                    }
                    // LOCKSTEP with the rollout's repeat loop (TurnSolver apply_one). A repeatable
                    // {T}-less sink's plan carries K activations with only the FIRST on the subset's
                    // books; the rest are paid here out of what the turn actually produced. If only
                    // one world ran this loop the search would predict a kill the real game never
                    // deals -- the [fd-diverge] shape.
                    if (!taps && a.chosen_x > 1 && a.ability_mode != Action::AbilityMode::FreneticStack)
                    {
                        // The spore outlet's cost is COUNTERS, so it takes the counter-bounded twin:
                        // SpendRepeatActivations prices in mana and would bail at `per <= 0`,
                        // firing zero extras with no error. Lockstep with TurnSolver's apply_one.
                        const int extra =
                            (a.ability_mode == Action::AbilityMode::SporeSaproling)
                            ? SpendSporeActivations(state, state.active_player_index,
                                                    src_id, *a.def, a.chosen_x - 1)
                            // Walking Ballista's counter-costed ping (rollout twin: apply_one).
                            : (a.ability_mode == Action::AbilityMode::CounterPing)
                            ? SpendCounterPingActivations(state, state.active_player_index,
                                                          src_id, a.chosen_x - 1)
                            : (a.ability_mode == Action::AbilityMode::FadeSaproling)
                            ? SpendFadeActivations(state, state.active_player_index,
                                                   src_id, *a.def, a.chosen_x - 1)
                            // MTG_REPEAT_EXTRAS_RESERVE: capped so the pass's later owed activations
                            // stay payable (rollout twin: apply_trailing_activations, same helper).
                            : SpendRepeatActivations(state, state.active_player_index,
                                                   src_id, a.ability_mode, *a.def,
                                                   TurnSolver::RepeatExtrasBesideOwed(
                                                       state, src_id, a, a.chosen_x - 1, trailing_acts));
                        if (m_logger)
                        {
                            for (int i = 0; i < extra; ++i)
                            { m_logger->LogAbility(src_id, a.card_name.str(),
                                                   PermAbilityLabelFor(a.ability_mode, a.def)); }
                        }
                    }
                    // Staff of Domination (self_untap_cost): the {T} mode's K-1 repeats, each paying
                    // "{1}: Untap this artifact" first. Lockstep twin of the rollout's branch.
                    else if (taps && a.chosen_x > 1 && a.def->params.self_untap_cost.has_value())
                    {
                        const int extra = SpendSelfUntapRepeats(state, state.active_player_index,
                                                                src_id, a.ability_mode,
                                                                *a.def, a.chosen_x - 1);
                        if (m_logger)
                        {
                            for (int i = 0; i < extra; ++i)
                            { m_logger->LogAbility(src_id, a.card_name.str(),
                                                   std::string("untap; ") + PermAbilityLabelFor(a.ability_mode, a.def)); }
                        }
                    }
                    // BREAKPOINT SITE 8 executor twin (rollout: TurnSolver's ActivatePermAbility
                    // trailing branch): the found snow card is castable/playable THIS turn. The
                    // class is unconditionally in BpSiteMask, so both worlds always count this
                    // occurrence -- indices stay aligned. resolve_draw_breakpoint honours the
                    // plan's searched continuation (bp_choice) or re-solves with the full
                    // searched engine (MTG_EXEC_BP_SEARCHED).
                    // PLAYABILITY GATE -- the lockstep twin of the rollout's (see the TurnSolver
                    // site-8 comment): re-solve only when the found card is playable now, or the
                    // two worlds' bp_seen counting diverges.
                    bool snow_look_worth = false;
                    if (snow_look
                        && state.players[state.active_player_index].hand.size() > hand_before)
                    {
                        const Player& lap = state.players[state.active_player_index];
                        const CardDefinition* fd =
                            CardDatabase::Instance().LookupCached(lap.hand.back());
                        // SHARED BODY with the rollout (was a copy-pasted twin kept aligned by
                        // comment discipline) -- see TurnSolver::SnowLookFoundPlayable. The two
                        // worlds must agree exactly or bp_seen counting diverges.
                        // MANA-PAYMENT ROLLBACK (MTG_PAY_ROLLBACK; the rollout twin does the same):
                        // the find has the mana but the dig's own payment spent its colour -- re-pay
                        // one earlier pip so the colour comes free, BEFORE the gate is asked (with
                        // MTG_SNOW_LOOK_COLOR off the gate calls a colour-short find "worth" and the
                        // re-solve then silently never casts it).
                        if (fd && PayRollbackOn() && TurnSolver::SnowLookFoundColorShort(state, *fd))
                        { payroll::TryRescue(state, EffectiveCost(*fd, state), fd->card.m_name.str().c_str()); }
                        if (fd) { snow_look_worth = TurnSolver::SnowLookFoundPlayable(state, *fd); }
                    }
                    if (snow_look_worth)
                    {
                        rdb_site           = a.def;
                        rdb_site_activated = true;    // TRAILING PASS -- after every cast this turn
                        if (TurnSolver::BreakpointHandSnapshotWanted(state))
                        {
                            rdb_hand = snow_hand_before;
                            // The committed plan's hand casts, so a card THIS PLAN cast is not read
                            // as declined -- the twin of the rollout's plan_cast_names, which its
                            // site-8 scope passes for the same reason.
                            rdb_plan_casts.clear();
                            for (const Action& pa : plan.actions)
                            {
                                if (pa.kind != Action::Kind::CastFromHand) { continue; }
                                rdb_plan_casts.push_back(std::hash<std::string>{}(pa.card_name));
                            }
                        }
                        if (fd_plan_committed)
                        { rdb_site8_committed_found = state.players[state.active_player_index].hand.back().m_name.str(); }
                        resolve_draw_breakpoint(0);
                    }
                }
            }
            // MTG_ACT_DROP_AUDIT: the source was NOT live. PermAbilityDeadReason splits the defect
            // (tapped for mana, so the {T} half of its own cost was spent by a cast) from the two
            // benign answers (it left the battlefield; it is summoning-sick). See GameLogger.h.
            else if (ActDropAuditOn() && a.def != nullptr)
            { NoteActDrop(PermAbilityDeadReason(state, state.active_player_index, src_id,
                                                a.ability_mode),
                          a.card_name.str().c_str(), state.turn_number, a.cost.ManaValue()); }
        }
        else if (a.kind == Action::Kind::ActivatePump)
        {
            // Burning-Fist discard-pump / Sethron team-pump-with-haste (executor mirror of the
            // rollout's trailing pass -- same shared ApplyActivatePump, so the two worlds agree).
            // The pay scope marks this as a creature-source ability payment (ActivatePump sources
            // are always creatures -- the params only exist on them), so Secluded Courtyard's
            // coloured mana is legal here (D12).
            // ...except a NON-creature source (Assault Formation's human-play mode 9; lockstep with the rollout).
            std::optional<CreatureAbilityPayScope> pump_pay_scope;
            if (!PumpSourceIsNonCreature(state, state.active_player_index, a.sac_source_id))
            { pump_pay_scope.emplace(AbilitySourceCard(state, state.active_player_index, a.sac_source_id)); }
            // Human-play main-phase team pump (mode 9): liveness first; a {T} source taps before the mana is paid
            // and untaps if the payment fails -- lockstep twin of the rollout's.
            bool pump_src_tapped = false;
            if (a.gy_exile_mode == kHumanTeamPumpMode)
            {
                if (!HumanTeamPumpLive(state, state.active_player_index, a.sac_source_id)) { continue; }
                pump_src_tapped = TapHumanTeamPumpSource(state, state.active_player_index, a.sac_source_id, true);
            }
            // Stromkirk Condemned (mode 4): liveness first -- lockstep twin of the rollout's.
            if (a.gy_exile_mode == 4
                && !DiscardTeamPumpLive(state, state.active_player_index, a.sac_source_id,
                                        a.discard_name.str())) { continue; }
            // Flinthoof Boar's self haste (mode 6): liveness first -- lockstep twin of the rollout's.
            if (a.gy_exile_mode == 6
                && !SelfHasteActivationLive(state, state.active_player_index, a.sac_source_id)) { continue; }
            // Migloz's vigilance + menace (mode 8, Beasts E): liveness first -- lockstep twin of the rollout's.
            if (a.gy_exile_mode == 8
                && !OilVigilanceActivationLive(state, state.active_player_index, a.sac_source_id)) { continue; }
            // Mode 5: the loop-funded team pump (AccomplishedAlchemist; lockstep with ApplyPlanDirect's trailing
            // pass): fund the real cost with the untap loop (FundTeamPumpByLoop, shared), then pay it with this
            // world's payer.
            ManaCost pump_cost = OutletOwnCost(a);
            bool     pump_ok   = true;
            int      pump_k    = a.chosen_x;
            // Discard rider (mode 1) / Migloz's oil (mode 7): lockstep twin of ApplyPlanDirect's trailing pass
            // (PumpPayableActivations).
            if (a.gy_exile_mode == 1 || a.gy_exile_mode == 7)
            {
                const int n = PumpPayableActivations(state, state.active_player_index, a);
                if (n <= 0) { continue; }
                if (n < std::max(1, a.chosen_x) && a.madness_mv == 0 && a.def != nullptr
                    && a.def->params.firebreathing_cost.has_value())
                { pump_cost = PumpCostForActivations(a, n); pump_k = n; }
            }
            if (a.gy_exile_mode == 5)
            {
                pump_ok = LoopFundedPumpCost(state, state.active_player_index, a.sac_source_id, a.chosen_x, pump_cost)
                       && FundTeamPumpByLoop(state, state.active_player_index, pump_cost, a.chosen_x);
            }
            ManaPool avail = AvailableManaPool(state);
            const bool pump_paid = pump_ok && TapForCost(state, pump_cost, avail, /*for_creature=*/false);
            if (!pump_paid && pump_src_tapped)
            { TapHumanTeamPumpSource(state, state.active_player_index, a.sac_source_id, false); }
            if (pump_paid)
            {
                const MadnessHostScope _mh(&MadnessPayer(), MadnessPinOf(a));   // A1 (rollout twin)
                const int n = ApplyActivatePump(state, state.active_player_index, a.sac_source_id,
                                                a.gy_exile_mode == 5 ? 2 : a.gy_exile_mode, pump_k, a.discard_name.str());
                // Label built from the PARAMS, not hardcoded. It used to read "team pump + haste"
                // for every mode != 1, which was already wrong for mode 3 (Resplendent Angel's self
                // pump + lifelink) and became wrong again for Valiant Knight's double-strike grant
                // (team_pump_power 0, no haste) -- flagged by the Stage-5d sweep as "the label omits
                // the actual effect", and a mislabelled event is what misdirects the NEXT diagnosis.
                if (m_logger && n > 0)
                {   // the ABILITY text is shared with the search's applier (one-applier step 1)
                    m_logger->LogAbility(a.sac_source_id, bf_name(a.sac_source_id), TurnSolver::ActivatePumpLogText(a, n));
                }
            }
        }
        else if (a.kind == Action::Kind::UntapCreature)
        {
            // Wirewood Lodge (executor mirror): precondition-check first, then pay + untap.
            const CardDefinition* ud = CardDatabase::Instance().Lookup(a.card_name);
            // THE RETOKEN VARIANT (sac_victim_id = a tap-token Elf; rollout twin in ApplyPlanDirect): precondition
            // first, the Lodge's own cost, the untap of THAT Elf, then its token through FireTapTokenActivation.
            if (a.sac_victim_id != 0)
            {
                if (ud != nullptr && ud->params.untap_creature_cost.has_value()
                    && CanApplyUntapCreatureRetoken(state, state.active_player_index, a.sac_source_id,
                                                    ud->params.untap_creature_subtype, a.sac_victim_id))
                {
                    const CardDefinition* vd = CardDatabase::Instance().Lookup(a.victim_name);
                    ManaPool avail = AvailableManaPool(state);
                    if (vd != nullptr && TapForCost(state, ud->params.untap_creature_cost.value(), avail,
                                                    /*for_creature=*/false))
                    {
                        ApplyUntapCreatureTarget(state, state.active_player_index, a.sac_source_id, a.sac_victim_id);
                        if (ActDropAuditOn()) { g_act_fired.fetch_add(1, std::memory_order_relaxed); }
                        if (m_logger) { m_logger->LogAbility(a.sac_source_id, bf_name(a.sac_source_id),
                                                             "untap " + a.victim_name.str()); }
                        ManaPool tok_avail;
                        if (FireTapTokenActivation(state, state.active_player_index, a.sac_victim_id, *vd,
                                                   vd->params.tap_token_cost.value(),
                                                   [&] { tok_avail = AvailableManaPool(state); },
                                                   [&](const ManaCost& c)
                                                   { return TapForCost(state, c, tok_avail, /*for_creature=*/false); })
                            && m_logger)
                        { m_logger->LogAbility(a.sac_victim_id, bf_name(a.sac_victim_id), "create token"); }
                    }
                    else if (ActDropAuditOn())
                    { NoteActDrop(3, a.card_name.str().c_str(), state.turn_number, a.cost.ManaValue()); }
                }
                else if (ActDropAuditOn() && ud != nullptr)
                { NoteActDrop(UntapCreatureDeadReason(state, state.active_player_index, a.sac_source_id),
                              a.card_name.str().c_str(), state.turn_number, a.cost.ManaValue()); }
            }
            else if (ud != nullptr
                && CanApplyUntapCreature(state, state.active_player_index, a.sac_source_id,
                                         ud->params.untap_creature_subtype))
            {
                ManaPool avail = AvailableManaPool(state);
                if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
                {
                    ApplyUntapCreature(state, state.active_player_index, a.sac_source_id,
                                       ud->params.untap_creature_subtype);
                    if (ActDropAuditOn()) { g_act_fired.fetch_add(1, std::memory_order_relaxed); }
                }
                // MTG_ACT_DROP_AUDIT "unpaid": the source was live and had a target, so the mana
                // half is what lost this untap. Nothing to roll back -- ApplyUntapCreature pays the
                // {T} and this branch never reached it.
                else if (ActDropAuditOn())
                { NoteActDrop(3, a.card_name.str().c_str(), state.turn_number, a.cost.ManaValue()); }
            }
            // MTG_ACT_DROP_AUDIT: the precondition failed. Split so "the casts tapped the Lodge"
            // (defect) is not pooled with "no tapped Elf to untap" (benign). See GameLogger.h.
            else if (ActDropAuditOn() && ud != nullptr)
            { NoteActDrop(UntapCreatureDeadReason(state, state.active_player_index, a.sac_source_id),
                          a.card_name.str().c_str(), state.turn_number, a.cost.ManaValue()); }
        }
        else if (a.kind == Action::Kind::ActivateUntap)
        {
            // Activated untappers (executor twin of ApplyPlanDirect's trailing branch): the SAME shared
            // resolver, so the K activations, their payments and their stop conditions are identical.
            // ApplyUntapAction: the closed-form loop (chunk C2b) for the kUntapLoopToNeed count.
            const int done = ApplyUntapAction(state, state.active_player_index, a.gy_exile_mode,
                                              a.sac_source_id, a.sac_victim_id, a.chosen_x);
            if (m_logger && done > 0)
            {
                m_logger->LogAbility(a.sac_source_id, bf_name(a.sac_source_id),
                                     "untap " + a.victim_name.str()
                                     + (done > 1 ? " x" + std::to_string(done) : std::string())
                                     + (a.chosen_x >= kUntapLoopToNeed ? " (loop)" : ""));
            }
            if (ActDropAuditOn())
            {
                if (done > 0) { g_act_fired.fetch_add(1, std::memory_order_relaxed); }
                else { NoteActDrop(3, a.card_name.str().c_str(), state.turn_number, a.cost.ManaValue()); }
            }
        }
        else if (a.kind == Action::Kind::AnimateLand)
        {
            // Mutavault (executor twin of ApplyPlanDirect's branch): precondition first so a
            // stranded activation never pays; addressed by card number.
            for (Permanent& p : state.battlefield)
            {
                if (p.controller_index != state.active_player_index) { continue; }
                if (p.card.m_number != a.sac_source_id) { continue; }
                if (p.tapped || p.is_animated) { break; }
                ManaPool avail = AvailableManaPool(state);
                const int num = p.card.m_number;
                if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
                {
                    for (Permanent& q : state.battlefield)
                    { if (q.card.m_number == num) { q.is_animated = true; break; } }
                    if (m_logger) { m_logger->LogAbility(num, bf_name(num), "animate"); }
                }
                break;
            }
        }
        else if (a.kind == Action::Kind::TapForTokenPay)
        {
            // Sliver Hive / Basri (executor twin): {T} the source BEFORE paying (it must not fund its
            // own activation), untap on an unpayable cost, then create the token; exert as the
            // search's branch does.
            const CardDefinition* td = CardDatabase::Instance().Lookup(a.card_name);
            // The rollout twin's body, shared (FireTapTokenActivation, SpellEffects.h): precondition, {T} before
            // paying, the AvailableManaPool snapshot taken right after the {T}, the payment as an activated ability
            // (CreatureAbilityPayScope for a creature source), Westvale Abbey's life, the token, Basri's exert.
            ManaPool avail;
            if (td != nullptr
                && FireTapTokenActivation(state, state.active_player_index, a.sac_source_id, *td, a.cost,
                                          [&] { avail = AvailableManaPool(state); },
                                          [&](const ManaCost& c)
                                          { return TapForCost(state, c, avail, /*for_creature=*/false); })
                && m_logger)
            { m_logger->LogAbility(a.sac_source_id, bf_name(a.sac_source_id), "create token"); }
        }
        else if (a.kind == Action::Kind::AttachAllEquipment)
        {
            // Balan attach-all (executor mirror -- same shared ApplyAttachAllEquipment).
            ManaPool avail = AvailableManaPool(state);
            if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
            {
                ApplyAttachAllEquipment(state, state.active_player_index, a.sac_source_id);
                if (m_logger)
                { m_logger->LogAbility(a.sac_source_id, bf_name(a.sac_source_id),
                                       "attach all equipment"); }
            }
        }
        else if (a.kind == Action::Kind::AttachAllFreeEquipment)
        {
            // Equip-all-free (executor mirror -- same shared ApplyAttachAllFreeEquipment). No
            // TapForCost: the cost is {0} by construction and the apply re-prices every piece.
            // The log names the REALISED count, not the enumerated one, so a bundle that declined
            // a piece (metalcraft lost mid-plan, a co-selected equip got there first) says so.
            const int n = ApplyAttachAllFreeEquipment(state, state.active_player_index,
                                                      a.sac_victim_id);
            if (m_logger && n > 0)
            { m_logger->LogAbility(a.sac_victim_id, bf_name(a.sac_victim_id),
                                   "equip all free (" + std::to_string(n) + ")"); }
        }
        else if (a.kind == Action::Kind::PutFromHandAbility)
        {
            // Stoneforge / Soulstoke put (executor mirror -- same shared ApplyPutFromHand), paid
            // under the creature-ability context naming the source (lockstep with apply_one).
            // LEGALITY FIRST (sweep flag B): with the card no longer in hand (a same-plan cast or Vial
            // put already used the copy) or the source unable to {T}, the ability does nothing -- so it
            // must not be paid. Lockstep twin: apply_one.
            if (PutFromHandLegalIndex(state, state.active_player_index, a.sac_source_id,
                                      a.card_name.str()) >= 0)
            {
                ManaPool avail = AvailableManaPool(state);
                std::optional<CreatureAbilityPayScope> put_scope;
                if (PermAbilitySourceIsCreature(state, state.active_player_index, a.sac_source_id))
                { put_scope.emplace(AbilitySourceCard(state, state.active_player_index, a.sac_source_id)); }
                const bool put_paid = TapForCost(state, a.cost, avail, /*for_creature=*/false);
                put_scope.reset();
                if (put_paid
                    && ApplyPutFromHand(state, state.active_player_index, a.sac_source_id, a.card_name.str(), a.enchant_target))
                {
                    if (m_logger)
                    { m_logger->LogAbility(a.sac_source_id, bf_name(a.sac_source_id),
                                           "put " + a.card_name.str() + " onto the battlefield"); }
                }
            }
        }
        else if (a.kind == Action::Kind::AuraSwap)
        {
            // Arcanum Wings' main-phase swap (executor mirror -- same shared ApplyAuraSwap).
            int hi = -1;
            const std::vector<Card>& hh = state.players[state.active_player_index].hand;
            if (a.hand_index == -2)   // the damage-max pick at resolution (lockstep with the rollout)
            { hi = AuraSwapPick(state, state.active_player_index, a.sac_source_id, /*host_attacking=*/false); }
            else
            for (int i = 0; i < static_cast<int>(hh.size()); ++i)
            { if (!hh[static_cast<std::size_t>(i)].m_is_staged && hh[static_cast<std::size_t>(i)].m_name == a.card_name) { hi = i; break; } }
            ManaPool avail = AvailableManaPool(state);
            // PROOF INSTRUMENT (MTG_TRACE=swapproof): the committed main-phase swap vs the damage-max
            // pick (they differ only under the MTG_AURA_SWAP_BRANCH control arm or in human play).
            if (hi >= 0 && TRACE_ON("swapproof"))
            {
                const int top = AuraSwapPick(state, state.active_player_index, a.sac_source_id, false);
                TRACE("swapproof", "seed=%llu T%d main took=%s top=%s",
                      static_cast<unsigned long long>(state.game_seed), state.turn_number,
                      hh[static_cast<std::size_t>(hi)].m_name.str().c_str(),
                      top >= 0 ? hh[static_cast<std::size_t>(top)].m_name.str().c_str() : "-");
            }
            if (a.chosen_x <= 1)
            {
                if (hi >= 0 && TapForCost(state, a.cost, avail, /*for_creature=*/false))
                {
                    const std::string in_name = a.card_name.str();
                    if (ApplyAuraSwap(state, state.active_player_index, a.sac_source_id, hi,
                                      /*respond_window=*/true) && m_logger)
                    { m_logger->LogAbility(a.sac_source_id, "Aura swap", "swap in " + in_name); }
                }
            }
            else
            {
                // SWAP CHAIN -- executor twin of ApplyPlanDirect's (Bruna sweep E): K swaps with the
                // Wings recast (cast_by_name, this world's cast path) onto the same host between them.
                const int me = state.active_player_index;
                const CardDefinition* wd = nullptr;
                int host = 0;
                for (const Permanent& wp : state.battlefield)
                {
                    if (wp.card.m_number != a.sac_source_id) { continue; }
                    wd = CardDatabase::Instance().LookupCached(wp.card); host = wp.aura_attached_to; break;
                }
                for (int link = 0; link < a.chosen_x && wd != nullptr && host > 0; ++link)
                {
                    if (link > 0)
                    {
                        bool in_hand = false;
                        for (const Card& hc : state.players[me].hand) { if (hc.m_number == a.sac_source_id) { in_hand = true; break; } }
                        if (!in_hand) { break; }
                        bool host_ok = false;   // lockstep: the recast targets the host (shroud stops it)
                        for (const Permanent& hp : state.battlefield)
                        { if (hp.card.m_number == host) { host_ok = CreatureTargetableByAuraSpell(hp, state, me, wd); break; } }
                        if (!host_ok) { break; }
                        cast_by_name(wd->card.m_name.str(), "", 0, 0, -1, -1, 0, "", host);
                        resolve_now();
                        bool attached = false;
                        for (const Permanent& wp : state.battlefield)
                        { if (wp.card.m_number == a.sac_source_id && wp.aura_attached_to == host) { attached = true; break; } }
                        if (!attached) { break; }
                    }
                    const int pick = AuraSwapPick(state, me, a.sac_source_id, /*host_attacking=*/false);
                    if (pick < 0) { break; }
                    ManaPool av = AvailableManaPool(state);
                    if (!TapForCost(state, *wd->params.aura_swap_cost, av, /*for_creature=*/false)) { break; }
                    const std::string in_name = state.players[me].hand[static_cast<std::size_t>(pick)].m_name.str();
                    if (ApplyAuraSwap(state, me, a.sac_source_id, pick, /*respond_window=*/true) && m_logger)
                    { m_logger->LogAbility(a.sac_source_id, "Aura swap", "swap in " + in_name); }
                }
            }
        }
        else if (a.kind == Action::Kind::JitteModeAbility)
        {
            // Jitte -1/-1 / lifegain (executor mirror -- the cost is the counter).
            // Log BEFORE apply: a -1/-1 that kills its target removes it from the battlefield,
            // and the ability string should still name it.
            if (m_logger)
            {
                const int reps = std::max(1, a.chosen_x);
                int host = 0;   // mode 3 pumps the EQUIPPED creature, which the action does not name
                for (const Permanent& jp : state.battlefield)
                { if (jp.card.m_number == a.sac_source_id) { host = jp.equipped_to; break; } }
                m_logger->LogAbility(a.sac_source_id, bf_name(a.sac_source_id),
                                     a.gy_exile_mode == 1
                                         ? "-1/-1 -> " + bf_name(a.sac_victim_id)
                                     : a.gy_exile_mode == 3
                                         ? "+2/+2 -> " + bf_name(host)
                                           + (reps > 1 ? " x" + std::to_string(reps) : "")
                                         : "gain 2 life");
            }
            // chosen_x = the repeat count (mode 3 only; 0 elsewhere -> one application, so modes 1
            // and 2 stay byte-identical). Lockstep twin of ApplyPlanDirect's JitteModeAbility branch.
            for (int k = 0; k < std::max(1, a.chosen_x); ++k)
            {
                ApplyJitteMode(state, state.active_player_index, a.sac_source_id,
                               a.gy_exile_mode, a.sac_victim_id);
            }
        }
        else if (a.kind == Action::Kind::Equip)
        {
            // Lightning Greaves (executor mirror). Skip one the mana-unlock hoist already fired
            // mid-casts -- it is attached to this exact host already, so re-firing would pay the
            // equip cost a second time (mirrors ApplyPlanDirect). Cost recomputed at payment
            // (metalcraft can flip mid-plan -- see EquipActionCostNow). A hoisted equip is still
            // LOGGED here (the hoist runs through the shared TurnSolver helper, which has no
            // logger) -- the viewer sees it at the action's plan position, same phase.
            // Reconfigure (Lizard Blades) is not an equip ability: it neither spends the turn's first
            // equip nor reads as "equip" in the log. Decided BEFORE the apply, from the predicate the
            // rollout reads (lockstep twin in TurnSolver's ApplyPlanDirect).
            // NO LEGAL TARGET -> NOT ACTIVATED (CR 702.6a, 602.2b): a host that is on the battlefield
            // but no longer a creature -- a Lizard Blades this same pass reconfigured onto something --
            // is never targeted, so nothing is paid, nothing is logged, the turn's first equip stays
            // unspent, and a waiver assigned to this equip moves on to the rest of the pass.
            // Unconditional (a rules fix, not the MTG_EQUIP_PAY_GUARD lever); lockstep twin in
            // ApplyPlanDirect.
            if (EquipTargetNotACreatureNow(state, state.active_player_index, a.sac_source_id, a.sac_victim_id))
            {
                if (_storied_waived != 0 && a.sac_source_id == _storied_waived)
                {
                    const std::size_t at = static_cast<std::size_t>(&a - trailing_acts.data());
                    _storied_waived = TurnSolver::StoriedWaivedEquipId(
                        state, std::vector<Action>(trailing_acts.begin() + static_cast<std::ptrdiff_t>(at) + 1,
                                                   trailing_acts.end()));
                }
                continue;
            }
            const bool reconf = IsReconfigureAttach(state, state.active_player_index, a.sac_source_id);
            const char* attach_verb = reconf ? "reconfigure -> " : "equip -> ";
            if (m_logger
                && EquipmentAttachedTo(state, state.active_player_index, a.sac_source_id, a.sac_victim_id))
            { m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                   attach_verb + bf_name(a.sac_victim_id)); }
            // STRANDED EQUIP (audit-only, see GameLogger.h): the host this equip was co-selected
            // against was dropped as unpayable earlier in this same plan, so TapForCost below is
            // about to pay for an attach ApplyEquip will refuse. Counted, NOT prevented -- the fix
            // moves the play digest and is a separate, measured decision.
            if (AffordAuditOn() && WasCastDroppedThisPlan(a.sac_victim_id))
            { NoteStrandedEquip(a.card_name.str(), bf_name(a.sac_victim_id)); }
            ManaPool avail = AvailableManaPool(state);
            // Do not pay for an attach ApplyEquip will refuse (MTG_EQUIP_PAY_GUARD; lockstep twin
            // in ApplyPlanDirect). Skipping the branch also removes the phantom log line, since the
            // log only fires on the path that actually attaches.
            const bool equip_payable =
                !EquipPayGuardEnabled()
                || CanAttachEquip(state, state.active_player_index, a.sac_source_id, a.sac_victim_id);
            if (equip_payable
                && !EquipmentAttachedTo(state, state.active_player_index, a.sac_source_id, a.sac_victim_id)
                && TapForCost(state,
                              StoriedWaivedCost(state, state.active_player_index,
                                                a.sac_source_id, a.cost, a.sac_victim_id,
                                                _storied_waived),
                              avail, /*for_creature=*/false))
            {
                // Under MTG_EQUIP_LOG_TRUTH, decide BEFORE the apply whether it will attach, so the
                // log describes what happened rather than what was paid for (see EngineFlags.h).
                const bool will_attach =
                    !EquipLogTruthEnabled()
                    || CanAttachEquip(state, state.active_player_index, a.sac_source_id, a.sac_victim_id);
                ApplyEquip(state, state.active_player_index, a.sac_source_id, a.sac_victim_id);
                // Lockstep twin of the rollout: the turn's first equip is spent, whichever it was --
                // unless this was a reconfigure attach, which is not an equip activation.
                if (!reconf) { state.players[state.active_player_index].equip_activated_this_turn = true; }
                if (m_logger && will_attach)
                { m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                       attach_verb + bf_name(a.sac_victim_id)); }
            }
        }
        else if (a.kind == Action::Kind::ActivateLoyalty)
        {
            // Planeswalker loyalty (executor mirror; no mana cost).
            const WalkerBefore b = walker_before(a.sac_source_id, "");
            const PaidExileCastFn chandra_cast = [this, &resolve_stack](GameState& live, int controller,
                                                                           const Card& card, const std::string& option, bool probe) {
                const Action ca = TurnSolver::ChandraNestedCastOption(option);
                if (ca.kind != Action::Kind::CastFromHand || ca.card_name != card.m_name) { return false; }
                auto cast_in = [&](GameState& target) {
                    auto& hand = target.players[controller].hand;
                    hand.insert(hand.begin(), card);
                    const int before = target.spells_cast_this_turn;
                    ManaPool pool = AvailableManaPool(target);
                    CastSpellFromHand(target, hand.front(), pool, ca.alt_lifegain, ca.tutor_target,
                        ca.chosen_x, ca.soulfire_own_targets, ca.ponder_keep, ca.crackle_targets,
                        ca.splice_count, ca.chosen_float_color, ca.enchant_target, false, ca.bestow,
                        ca.replicate_count, ca.convoke_green, ca.convoke_other, ca.phyrexian_life,
                        ca.evoke, ca.adventure, ca.kicked, CastRiders::Of(ca));
                    const bool cast = target.spells_cast_this_turn > before;
                    if (cast && resolve_stack) { resolve_stack(target); }
                    if (!cast)
                    { for (auto it = hand.begin(); it != hand.end(); ++it)
                      { if (it->m_number == card.m_number && it->m_name == card.m_name) { hand.erase(it); break; } } }
                    return cast;
                };
                // A probe pays on a copy; it never logs a phantom cast or resolves triggers.
                if (probe) { return ChandraPaidCastOptionPayable(live, controller, card, option); }
                return cast_in(live);
            };
            const PaidExileCastScope chandra_host(&chandra_cast);
            ApplyLoyaltyAbility(state, state.active_player_index, a.sac_source_id, a.loyalty_ability,
                                a.enchant_target, a.tutor_target, a.ponder_keep == 1, a.chosen_x - 1);
            log_loyalty_if_fired(b, a.loyalty_ability, a.chosen_x);
        }
        else if (a.kind == Action::Kind::GarthActivate)
        {
            // Garth One-Eye (executor mirror). Under MTG_GARTH_ORDERED it already applied
            // inside the ordered cast sequence at the copy's rank -- skip the trailing slot.
            if (!GarthOrderedEnabled())
            {
                ManaPool avail = AvailableManaPool(state);
                if (TapForCost(state, a.cost, avail, /*for_creature=*/a.tutor_target == "Shivan Dragon"))
                {
                    ApplyGarthActivate(state, state.active_player_index, a.sac_source_id, a.tutor_target, a.chosen_x,
                                       TurnSolver::GarthLotusCrackColor(state, trailing_acts, a), a.draw_target);
                    // Acquisition second pass (d0; depth>0 replays the plan's recorded breakpoint
                    // script): Braingeyser's draws / Regrowth's return are same-turn castable.
                    if (TurnSolver::IsGarthAcquisition(a))   // Braingeyser at US, or Regrowth
                    { cast_draw_engine = true; }
                    // Viewer visibility (USER 2026-08-19: "We should definitely have garth's
                    // ability in the viewer") -- this was the only battlefield activation with
                    // no LogAbility line, so Garth taps were invisible in every game log.
                    if (m_logger)
                    { m_logger->LogAbility(a.sac_source_id, bf_name(a.sac_source_id),
                                           "conjure + cast " + a.tutor_target.str()
                                           + (a.chosen_x > 0 ? " (X=" + std::to_string(a.chosen_x) + ")" : "")
                                       + (a.draw_target != 0 ? " targeting the opponent" : "")); }
                }
            }
        }
        else if (a.kind == Action::Kind::Channel)
        {
            // The rollout twin's owed-aware hold (TurnSolver::TrailingStepOwedHold, the SAME shared probe step):
            // the payment keeps back what the usual one would take from the pass's later owed activations.
            // Installed before AvailableManaPool is read, so the accounting pool sees the same hold.
            std::vector<int> owed_hold = TurnSolver::TrailingStepOwedHold(
                state, a, trailing_acts,
                [&a](GameState& s) { return TurnSolver::ApplyChannelStepDirect(s, a); });
            std::optional<PlanSourceReserveScope> owed_scope;
            if (!owed_hold.empty()) { owed_scope.emplace(TurnSolver::WithPlanReserve(owed_hold)); }
            ManaPool avail = AvailableManaPool(state);
            const CardDefinition* chd = CardDatabase::Instance().Lookup(a.card_name);
            // Talon Gates of Madara's put (rollout twin: TurnSolver's apply): nothing is paid unless the
            // card is still in hand.
            if (chd && chd->params.hand_put_self_cost.has_value())
            {
                if (HandHoldsName(state.players[state.active_player_index], a.card_name.str())
                    && TapForCost(state, a.cost, avail, /*for_creature=*/false))
                { ApplyHandPutSelf(state, state.active_player_index, a.hand_index, a.card_name.str()); }
            }
            else if (TapForCost(state, a.cost, avail, /*for_creature=*/false))
            {
                if (chd && chd->params.transmute_cost.has_value())
                { ApplyTransmute(state, state.active_player_index, a.hand_index, a.card_name, a.tutor_target.str()); }
                else
                { ApplyChannel(state, state.active_player_index, a.hand_index, a.card_name, a.direct_damage); }
            }
        }
    }
    };

    // Canonical execution order: Vial deployments first (lords live before spell casts),
    // then regular spells (their lands tap first), then sacrifice-land spells, then
    // graveyard (Retrace) casts last. Each cast is resolved before the next (when a
    // resolver was supplied) so same-phase interactions (prowess, lords, spectacle,
    // on-cast triggers) see the up-to-date board/life, matching the lookahead rollout.
    // Set once a staging draw spell is cast: defer the rest of the plan to the second
    // pass (which re-solves from the post-draw state with the remaining mana), so the
    // real game executes the same draw-breakpoint line the rollout searches.
    bool staged_break = false;
    bool bp_replayed  = false;  // commit-the-line: recorded breakpoint replayed (first segment)
    // Per-segment replay (Action::rec_bp_ord): the i-th main-level breakpoint replays the records
    // stamped i. When every record is stamped 0 -- the common case -- the first trigger replays
    // the whole list and the later ones replay nothing, exactly the historical behaviour.
    int  rec_seg_next = 0;
    auto replay_segment = [&]()
    {
        const int ord = rec_seg_next++;
        std::vector<Action> seg;
        for (const Action& r : plan.breakpoint_actions) { if (r.rec_bp_ord == ord) { seg.push_back(r); } }
        if (!seg.empty()) { replay_recorded(seg); }
        bp_replayed = true;
    };
    // The no-commit fallback's half of acq_deferred: remember the arming cast (the LAST one wins,
    // like ApplyPlanDirect's deferred_cantrip_site; the hand snapshot follows deferred_hand_before
    // -- tutor-to-top keeps it EMPTY) and re-solve once, after the main casts, beside the catch-all.
    bool                  acq_pending = false;
    const CardDefinition* acq_site    = nullptr;
    std::vector<int>      acq_hand;
    auto arm_acq_deferred = [&](const std::string& name)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        acq_pending = true;
        acq_site    = d;
        pin_rdb_hand();
        if (d != nullptr && TopResolveActive(state) && d->params.tutor_to_top
            && !(AcqResolveEnabled() && (d->params.damage_equals_top_mv || d->params.tutor_to_hand)))
        { acq_hand.clear(); }
        else { acq_hand = rdb_hand; }
    };
    // PARTITION truncation (MTG_EQUIP_DRAW_BP_INLINE) -- executor twin of ApplyPlanDirect's
    // bp_truncate. Once a site-6 continuation has run at the cast that drew, the rest of this
    // plan's casts belong to that continuation's section and the rollout did NOT apply them here;
    // executing them anyway would realise a turn the search never scored. Separate from
    // staged_break on purpose: that flag also suppresses the alt-payload auto-fire and the
    // end-of-turn catch-all replay, and borrowing it would silently change those too.
    bool bp_trunc_exec = false;
    // Does casting `nm` end our section? Same predicate the rollout arms on, so the two worlds
    // truncate at exactly the same cast. Evaluated post-resolution, where the Equipment and the
    // watcher are both on the battlefield.
    auto equip_bp_truncates = [&](const std::string& nm, int draw_target) -> bool
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
        if (d == nullptr) { return false; }
        // THE PARTITION SHAPE for plain cantrips (MTG_BP_PARTITION_CANTRIP) -- the executor half.
        // ApplyPlanDirect truncates its section the moment a plain cantrip's continuation has run;
        // if the executor kept casting the plan's tail here it would realise a turn the search
        // never scored, which is the divergence the deferred shape was originally chosen to avoid.
        // EXACT mirror of the rollout's `plain_cantrip`, and all three clauses are load-bearing.
        // The rollout reaches that branch only inside `def.tmpl == CardTemplate::DrawSpell`; an
        // earlier version of this predicate dropped that clause and so returned true for EVERY
        // cast, because equip_bp_truncates is consulted for every action in the executor's cast
        // loop rather than only for draws. The executor then truncated after the FIRST cast of any
        // kind: measured on hold gi=18, T1 cast Sol Ring and dropped Ornithopter, T2 cast Preordain
        // and dropped Hinata, turning a turn-3 win into a turn-6 one, with 46 of 60 games worse.
        // MTG_BP_NODE truncates the SAME cast, but only for a plan CARRYING a continuation
        // choice (bp_choice >= 0, incl. the empty sentinel) -- the exact mirror of the rollout's
        // shape-(2) condition. A committed plan WITHOUT a choice (a tranche/group-wave plan the
        // search scored full-tail-greedy) must execute its tail, and a non-committed greedy plan
        // (bp_choice < 0 always) is untouched.
        if ((TurnSolver::PartitionCantrip() || (TurnSolver::BpNodeSearch() && plan.bp_choice >= 0))
            && ((d->tmpl == CardTemplate::DrawSpell
                 && !d->params.expressive_iteration && !d->params.stages_cards)
                // A self-targeted draw X takes the rollout's plain-cantrip branch too (IsSelfDrawXCast;
                // the Action's searched target rides in, since the card alone cannot say).
                || IsSelfDrawXCast(*d, draw_target)))
        { return true; }
        // MTG_BP_NODE_D56: the node hosts the other two DEFERRED classes too, and each one's
        // partition needs its executor twin here for exactly the reason the cantrip clause above
        // spells out -- a committed plan carrying a continuation choice was SCORED with its tail
        // truncated at this cast, so executing that tail realises a turn the search never scored.
        // Both clauses mirror ApplyPlanDirect's arming conditions cast-for-cast; the PUT-armed
        // site-6 case is deliberately absent on BOTH sides (see the note at that arming point).
        if (TurnSolver::BpNodeSearch() && plan.bp_choice >= 0)
        {
            const int hosted = TurnSolver::BpNodeHostedSites();
            // Site 5 -- solo-target trick with a draw or Treasure payload (Gold Rush, Mirrorwing).
            if ((hosted & (1 << 5)) != 0 && d->params.solo_target_trick
                && (d->params.cast_draw > 0
                    || (d->params.creates_treasures > 0 && MintPayloadOpensBreakpoint())))
            { return true; }
            // Site 6 -- an Equipment cast under a live ETB-draw watcher. Only the DEFERRED shape
            // is new here; the inline one already truncates through the clause below.
            if ((hosted & (1 << 6)) != 0 && !TurnSolver::EquipmentDrawBreakpointInline()
                && TurnSolver::EquipmentDrawBreakpoint(state, *d))
            { return true; }
        }
        if (!TurnSolver::EquipmentDrawBreakpointInline()) { return false; }
        return TurnSolver::EquipmentDrawBreakpoint(state, *d);
    };

    // Order trace (MTG_ORDER_TRACE, inert by default): print the committed hand-cast
    // sequence per pre-combat main, tagged with searched_order, so a heuristic-vs-search
    // (MTG_SEARCH_ORDER) A/B can see WHICH reorder the search chose. The skill's
    // heuristic-accuracy process uses this to author a provider ordering heuristic that
    // reproduces the search's pick. Single-thread + --game-index N for a clean per-game read.
    static const bool s_order_trace = EnvOn("MTG_ORDER_TRACE");
    if (s_order_trace && is_pre_combat_main && !m_in_rollout)
    {
        // Print the ACTUAL executed order of non-sacrifice hand casts: rank-sorted for a
        // clean set, plan order for an opaque (draw/staging) set or a searched_order plan.
        std::vector<int> ns;
        bool opaque = false;
        for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
        {
            const Action& a = plan.actions[i];
            if (a.kind != Action::Kind::CastFromHand || a.sacrifice_land) { continue; }
            ns.push_back(i);
            if (OrderingOpaque(a.card_name)) { opaque = true; }
        }
        if (!opaque && !plan.searched_order)
        {
            std::stable_sort(ns.begin(), ns.end(), [&](int x, int y)
            { return CastOrderLess(state, plan.actions[x], plan.actions[y]); });
        }
        std::string seq;
        for (int i : ns)
        {
            if (!seq.empty()) { seq += ", "; }
            seq += plan.actions[i].card_name;
            if (plan.actions[i].alt_cost) { seq += "(alt)"; }
        }
        std::fprintf(stderr, "[ord] turn=%d searched=%d opaque=%d casts: %s\n",
                     state.turn_number, plan.searched_order ? 1 : 0, opaque ? 1 : 0,
                     seq.empty() ? "(none)" : seq.c_str());
    }

    // Audit-only: a fresh per-plan dropped-cast list, so the stranded-equip detector below cannot
    // see a drop from an earlier plan on this worker thread. No-op unless the audit is on.
    if (AffordAuditOn()) { ResetDroppedCastNumbers(); }

    // PROOF INSTRUMENT (MTG_TRACE=hostproof): the committed creature-Aura hosts vs the shared host
    // ranking's best (see TurnSolver::TraceAuraHostProof). Autonomous play only; read-only.
    if (TRACE_ON("hostproof") && !HumanPlayActive())
    { TurnSolver::TraceAuraHostProof(state, is_pre_combat_main, plan); }
    // AETHER VIAL PUTS are sequenced like CASTS of their card (USER 2026-10-06): each is a member of
    // the ordered cast sequence below -- vector position on the searched/human route, its card's
    // CastOrderRank otherwise. Lockstep twin: ApplyPlanDirect's apply_plan_actions.
    auto is_put = [](const Action& a) { return a.kind == Action::Kind::ActivateVial; };
    // THE DEFERRED (non-Karoo) LAND DROP at its searched position (Plan::land_slot) -- lockstep twin
    // of ApplyPlanDirect's play_deferred_land: same face / rad mode / source / scry + bounce pins the
    // search scored. exec_slot_hook plays it right after the plan's k-th landfall-watcher cast
    // (TurnSolver::PutsLandfallWatcher, the predicate both worlds count by), called once per main-loop
    // cast/put AFTER the cast resolved -- an action a breakpoint truncation broke out before is never
    // reached, exactly as the rollout's hook skips a truncated one. A position whose watcher never
    // comes plays after the main cast loop (below). Inert (one bool) for a plan without a position.
    auto exec_play_deferred_land = [&]()
    {
        karoo_deferred      = false;
        land_after_deferred = false;
        deferred_land_slot  = 0;
        {
            ScriptedTopChoice    _stc(plan.scry_choice);
            ScriptedBounceChoice _sbc(plan.bounce_choice);
            TryPlaySpecificLand(state, karoo_land_name, karoo_fetch, deferred_land_face, deferred_rad_mode,
                                karoo_from_top, karoo_exile_number);
        }
        // ...then the land Auras cast_by_name held for this land (the Karoo block's release, twin of
        // ApplyPlanDirect's play_deferred_land).
        std::vector<std::pair<std::string, int>> held;
        held.swap(karoo_host_auras);
        for (const std::pair<std::string, int>& ha : held)
        {
            cast_by_name(ha.first, "", 0, 0, -1, -1, 0, "", ha.second);
            resolve_now();
        }
    };
    // THE DEFERRED KAROO's play -- at its searched position (exec_karoo_pre_hook) or after the main cast
    // loop (below). One body, lockstep twin of ApplyPlanDirect's play_deferred_karoo: the plan's searched
    // bounce (Plan::bounce_choice; the human chooser still asks when installed), then the held land Auras.
    auto exec_play_deferred_karoo = [&]()
    {
        karoo_deferred  = false;
        exec_karoo_slot = 0;
        {
            // The SEARCHED bounce the plan was scored with (Plan::bounce_choice; lockstep with
            // ApplyPlanDirect's deferred Karoo play). -1 = the front; the human chooser, when
            // installed, still asks (human plans never carry a pin).
            ScriptedBounceChoice _sbc(plan.bounce_choice);
            TryPlaySpecificLand(state, karoo_land_name, karoo_fetch, "", -1, karoo_from_top, karoo_exile_number);
        }
        // ...then the land Auras that named it (Bruna sweep D), on the karoo.
        std::vector<std::pair<std::string, int>> held;
        held.swap(karoo_host_auras);
        for (const std::pair<std::string, int>& ha : held)
        {
            cast_by_name(ha.first, "", 0, 0, -1, -1, 0, "", ha.second);
            resolve_now();
        }
    };
    // THE KAROO-POSITION HOOK (Plan::land_slot <= -2, MTG_KAROO_POSITION) -- twin of ApplyPlanDirect's
    // karoo_pre_hook: called BEFORE each main-loop cast / put at every site exec_slot_hook is called
    // after, it plays the deferred Karoo right before the r-th action TurnSolver::KarooSlotCounts. A loop
    // a breakpoint truncation broke out of never reaches its later actions, exactly as the rollout skips
    // a truncated one. Inert (one int test) for a plan without a Karoo position.
    auto exec_karoo_pre_hook = [&](const Action& a)
    {
        if (exec_karoo_slot <= 0 || !karoo_deferred) { return; }
        if (!TurnSolver::KarooSlotCounts(state, a, exec_karoo_every)) { return; }
        if (++exec_karoo_seen == exec_karoo_slot) { exec_play_deferred_karoo(); }
    };
    // ...and the plan's land-search activations at a position (Plan::land_search_act_slot >= 1), on
    // the same hook AFTER the land at the same k -- twin of ApplyPlanDirect's slot_hook, through the
    // ONE shared body. The cast window's library-top verdict is frozen across them (rdb_top_verdict).
    auto exec_slot_hook = [&](const Action& a)
    {
        // Freeze the cast window's battlefield-put verdict BEFORE anything below can put a card permanent
        // (a positioned land, a land-search activation): the rollout asks at the end of apply_one, which
        // precedes its slot_hook. See rdb_bfput.
        if (rdb_bf_verdict < 0 && !rdb_bfput.empty())
        { rdb_bf_verdict = TurnSolver::CastPutACardPermanent(rdb_bfput, state, BpNameOf(a), rdb_bf_credited) ? 1 : 0; }
        // Morph INT-8 (C): the plan's named trail flips due right after THIS cast (lockstep twin of slot_hook's),
        // through the executor's own trailing-pass body.
        if (state.deck_has_morph)
        {
            std::vector<Action> fu_due;
            TurnSolver::FaceUpInlineTrailDue(state, plan.actions, fu_due);
            for (const Action& fa : fu_due)
            {
                const std::vector<int> before = TurnSolver::HandCardNumbers(state);
                exec_trailing_activations(std::vector<Action>{ fa });
                if (BpHandEntryEnabled()) { TurnSolver::SectionForgetRegrown(exec_hand_at_section, before, state); }
            }
        }
        // The plan's reveal outlets positioned right after THIS gain-watcher cast (twin of slot_hook's;
        // before the land hook in both worlds), through the executor's own trailing-pass body.
        if (exec_rv_plan && TurnSolver::RevealSlotCounts(a))
        {
            ++exec_rv_seen;
            for (const Action& ra : plan.actions)
            {
                if (TurnSolver::RevealOutletSlot(ra) != exec_rv_seen) { continue; }
                if (TurnSolver::PositionedRevealOutletSpent(state, ra)) { continue; }
                exec_trailing_activations(std::vector<Action>{ ra });
            }
        }
        const bool land_pending = land_after_deferred && deferred_land_slot > 0;
        const bool acts_pending = plan.land_search_act_slot > 0 && !exec_ls_act_done;
        if (!land_pending && !acts_pending) { return; }
        // A LAND position counts by LandSlotCounts (the Peaks haste-cast rule), an activation position by
        // watchers only -- ApplyPlanDirect's slot_hook twin.
        const bool watcher = TurnSolver::PutsLandfallWatcher(a);
        if (!watcher && !state.deck_has_land_etb_target) { return; }
        if (land_pending && (watcher || TurnSolver::LandSlotCounts(state, a, karoo_land_name))
            && ++deferred_watchers_seen == deferred_land_slot) { exec_play_deferred_land(); }
        if (acts_pending && watcher && ++exec_ls_act_seen == plan.land_search_act_slot)
        {
            const bool top_new_before = TurnSolver::TopLandNewlyPlayable(rdb_top, state, karoo_deferred);
            const bool spell_top_new_before = TopSpellNewlyPlayable(rdb_spell_top, state);
            TurnSolver::ApplyLandSearchActs(state, TurnSolver::LandSearchActsMasked(plan.actions, exec_ls_act_first_mask, false), m_logger);
            exec_ls_act_done = true;
            rdb_top_verdict  = top_new_before ? 1 : 0;
            rdb_spell_top_verdict = spell_top_new_before ? 1 : 0;
        }
    };
    // A position plan's tied-rank watcher casts go first (TurnSolver::LandSlotWatchersFirst), at the
    // same point (before the stable rank sort) as ApplyPlanDirect's slot_order -- for a land position
    // and an activation position alike.
    const bool exec_slot_order = (land_after_deferred && deferred_land_slot > 0)
                               || plan.land_search_act_slot > 0;
    // The positioned land the partition counts for (ApplyPlanDirect's slot_order_land twin).
    const std::string exec_slot_order_land = (land_after_deferred && deferred_land_slot > 0) ? karoo_land_name
                                                                                             : std::string();
    // Plan::soulbond_decline (lockstep twin of ApplyPlanDirect's scope): a plan the search scored
    // as "cast the Paladin, do not pair it" is realised that way here too.
    PlanSoulbondDeclineScope _sbd_plan(plan.soulbond_decline);
    // What this line still owes, seeded at the SAME point ApplyPlanDirect seeds it -- plan chosen,
    // nothing paid -- so the executor's payments and the rollout's read the identical hold. Each
    // cast decrements it as it pays (CastSpellFromHand). Zero for every plan with no hand cast.
    // FUNCTION SCOPE, deliberately: it must outlive the prepay and every cast below. Its first
    // home was inside the lookahead branch above, where the RAII scope closed before any payment
    // ran, so the executor paid every line with an empty hold (2026-09-15; see the note there).
    // Under the shipped flags no autonomous payment reads the hold -- its readers are human-play
    // gated or behind MTG_HOLD_C_FOR_LINE -- so this move is byte-identical by construction for
    // every default-flag game; it is what makes that lever's executor half exist at all.
    LineUnpaidCostScope _luc(LineCastCostTotal(payment_plan.actions));
    // ...and the line's same-turn reducer credit (MTG_LINE_REDUCER_KEEP), the twin of ApplyPlanDirect's scope.
    const int _lrc_credit = LineReducerCredit(state, payment_plan.actions);
    const int _lrc_bound = LineKeepBound(payment_plan.actions);   // MTG_LINE_KEEP_ALL / _ROCK / _CRIT
    LineReducerCreditScope _lrc(_lrc_credit, (_lrc_credit > 0 || _lrc_bound) ? LineNoncreatureMv(payment_plan.actions) : 0,
                                _lrc_bound);
    // ...and whether the line casts a breakpoint opener (g_line_opens_unseen), seeded at the same point
    // and from the same actions as ApplyPlanDirect's scope (lockstep).
    LineOpensUnseenScope _lou(LineOpensUnseenCasts(state, payment_plan.actions));
    // ...and the creature casts that can take Generator Servant's haste (MTG_SERVANT_HASTE_KEEP), same seed.
    LineHasteTakersScope _lht(LineHasteTakerCount(payment_plan.actions));
    // ...and the line's noncreature casts still to pay (MTG_LINE_NC_LEFT), same seed; counted down at the cast site.
    LineNoncreatureLeftScope _lnl(LineNoncreatureLeftCount(payment_plan.actions));
    // ...and the line's casts in order (MTG_LINE_SEQ_REST), ApplyPlanDirect's twin; stepped in CastSpellFromHand.
    LineSeqScope _lsq(payment_plan.actions);
    // ...and the plan's TRAIL flips for the cast-time largest-attacker pick (Morph INT-6; ApplyPlanDirect's twin).
    PlanTrailFlipsScope _ptf(TurnSolver::PlanTrailFlipsFor(state, payment_plan.actions));
    // ORDER (2026-11-13, Shadowborn s7007 gi183): these scopes are installed BEFORE the Lotus / suspend /
    // convoke pre-pass below, as ApplyPlanDirect installs them (its entry) before its own pre-pass. The
    // pre-pass PAYS (ApplySuspend's suspend cost, a Lake on-demand crack) and the payer reads this hold:
    // with the hold not yet bound, Profane Tutor's {1}{B} suspend tapped Lake of the Dead and the Swamp
    // instead of cracking Lake for BBBB, and the committed Demonic Tutor + Apostle could not be paid.
    // Lotus Bloom: apply SacForMana (float the chosen colour) and Suspend BEFORE the batch pre-pay /
    // casts, exactly as the rollout's ApplyPlanDirect does at this same logical point -> lockstep. Both
    // loops are empty for every deck without a Lotus (no SacForMana/Suspend action) -> byte-identical.
    // Lockstep with ApplyPlanDirect: restore the board used to collect the
    // tail before any of that tail's preparation can spend the selected float.
    const bool exec_orchard_pre = !(plan.human_action_order && plan.searched_order && HumanPlayActive());
    if (exec_orchard_pre && plan.orchard_collection_prefix)
    {
        const int required = TurnSolver::CollectedOrchardPreludeMask(plan);
        if (!exec_ls_act_done && required != 0)
        {
            TurnSolver::ApplyLandSearchActs(state,
                TurnSolver::LandSearchActsMasked(plan.actions, required & ~exec_ls_act_first_mask, true), m_logger);
            exec_ls_act_first_mask |= required;
        }
        exec_collected_orchard_prefix(plan, false);
    }
    for (const Action& a : plan.actions)
    {
        if (a.kind == Action::Kind::SacForMana)
        { ApplySacForMana(state, state.active_player_index, a.sac_source_id,
                          TurnSolver::SacFloatColorFor(state, plan.actions, a), a.ritual_float, a.sac_victim_id); }
        else if (a.kind == Action::Kind::Suspend)
        { ApplySuspend(state, state.active_player_index, a.card_name); }
        // Convoke (Chord of Calling): tap the chosen bodies BEFORE the batch pre-pay / casts, so
        // AvailableManaPool no longer counts anything convoke consumed; the action's cost was
        // reduced at enumeration by exactly their contribution. Same deterministic body order in
        // both worlds (ApplyConvokeTaps) -> lockstep.
        else if (a.kind == Action::Kind::CastFromHand
                 && (a.convoke_green > 0 || a.convoke_other > 0))
        { ApplyConvokeTapsForCard(state, state.active_player_index, ActionCastDef(a), a.convoke_green, a.convoke_other); }
    }
    // Plan::land_search_act_slot == 0 -- lockstep twin of ApplyPlanDirect's pre-cast pass: the plan's
    // land-search activations run now, through the ONE shared body, at the same point relative to the
    // line hold above (installed first in both worlds) and the plan-traits scope below (installed
    // after in both); the trailing pass skips them.
    // MTG_LINE_PAY_AUDIT (Morph INT-14): measurement only -- arms a frame over the rest of this apply.
    LinePayAuditGuard _line_pay_audit(state, plan.actions, m_in_rollout, &plan.breakpoint_actions);
    // MORPH -- the plan's LEAD turn-face-up actions, before every cast (lockstep twin of ApplyPlanDirect's).
    if (!(plan.human_sequence && plan.human_action_order && plan.searched_order && HumanPlayActive()))
    {
        TurnSolver::ApplyFaceUpLeadActs(state, plan.actions, m_logger);
        // Sterling Grove's LEAD activations (SacTutorTop, chosen_x == 1) -- twin of ApplyPlanDirect's.
        TurnSolver::ApplySacTutorTopLeadActs(state, plan.actions, m_logger);
    }
    if (plan.land_search_act_slot == 0 && !exec_ls_act_done)
    {
        TurnSolver::ApplyLandSearchActs(state, TurnSolver::LandSearchActsMasked(plan.actions, exec_ls_act_first_mask, false), m_logger);
        exec_ls_act_done = true;
    }
    // ...the PRE-CAST SUBSET (slot <= -2) -- lockstep twin of ApplyPlanDirect's: only the masked
    // activations run now, the rest keep the trailing pass.
    else if (const int fm = TurnSolver::LandSearchActFirstMask(plan.land_search_act_slot); fm != 0)
    {
        TurnSolver::ApplyLandSearchActs(state, TurnSolver::LandSearchActsMasked(plan.actions, fm & ~exec_ls_act_first_mask, true), m_logger);
        exec_ls_act_first_mask |= fm;
    }
    // The plan's reveal outlets at position 0 (Martyr of Sands) -- twin of ApplyPlanDirect's pre-cast
    // dispatch, at the same point (after the land-search pass, before the plan traits / batch prepay).
    exec_rv_plan = TurnSolver::PlanHasPositionedRevealOutlet(plan.actions);
    exec_rv_seen = 0;
    if (exec_rv_plan)
    {
        for (const Action& ra : plan.actions)
        {
            if (TurnSolver::RevealOutletSlot(ra) != 0) { continue; }
            if (TurnSolver::PositionedRevealOutletSpent(state, ra)) { continue; }
            if (TurnSolver::RevealOutletPrecastSkip(state, plan.actions, ra)) { continue; }   // MTG_MARTYR_SAC_FIRST
            exec_trailing_activations(std::vector<Action>{ ra });
        }
    }
    // PLAN TRAITS -- executor mirror of ApplyPlanDirect (lockstep, same builder): in scope over the
    // prepay and every cast payment below. Null scope (levers off) changes nothing.
    PlanTraits _plan_traits;
    if (PlanTraitsWanted()) { _plan_traits = TurnSolver::ComputePlanTraits(state, payment_plan.actions); }
    PlanTraitsScope _plan_traits_scope(PlanTraitsWanted() ? &_plan_traits : nullptr);
    TapKeepLastScope _keep_last(PumpTargetHoldEnabled() ? _plan_traits.pump_target_card : 0);
    // Lockstep twin of ApplyPlanDirect: the face-targeted Lavamancer activation
    // must resolve before the spectacle cast whose discount it enables.
    int spectacle_hoisted_source = -1;
    if (const int first = TurnSolver::SpectacleGraveyardDamageFirst(state, plan.actions); first >= 0)
    {
        const Action& a = plan.actions[static_cast<std::size_t>(first)];
        g_gy_damage_hoist_probe = true;    // a failed hoist retries in the trailing pass (rollout twin)
        exec_trailing_activations(std::vector<Action>{a});
        g_gy_damage_hoist_probe = false;
        for (const Permanent& q : state.battlefield)
        { if (q.card.m_number == a.sac_source_id && q.tapped)
          { spectacle_hoisted_source = a.sac_source_id; break; } }
    }
    // Whole-turn batch pre-payment -- mirror of ApplyPlanDirect (lockstep): tap for the combined
    // cost of the main hand casts and pre-load floating so the casts below drain the pool instead of
    // the stranding per-cast greedy. Same (state, plan.actions) inputs as the rollout at the same
    // logical point (after the land drop; Vial puts now ride the cast sequence) -> identical prepay. Declined -> greedy.
    // Doubler after exalted (MTG_DOUBLER_AFTER_EXALTED): can the plan's doublers be paid in combat? Same
    // point and inputs as ApplyPlanDirect's call (lockstep); a no-op without a doubler and exalted.
    TurnSolver::NoteDoublerDeferPayable(state, plan.actions, /*no_new_deferral=*/false, /*in_plan_order=*/false,
                                        /*explicit_order=*/plan.searched_order);   // checks the phase itself
    std::vector<Action> dbl_prepay_scratch;   // MTG_DOUBLER_COMBAT_PAY: armed doublers stay out of the prepay
    const bool loam_target_plan = std::any_of(plan.actions.begin(), plan.actions.end(), [](const Action& a)
    {
        const CardDefinition* d = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
        return a.kind == Action::Kind::CastFromHand && d && d->params.return_up_to_gy_lands > 0;
    });
    for (const Action& a : plan.actions)
    { if (TurnSolver::IsPreTrickPut(plan.actions, a)) { exec_trailing_activations({a}); } }
    // Owned prefixes already ran before tail preparation. Legacy plans retain
    // their previous pre-cast tap position.
    if (exec_orchard_pre && !plan.orchard_collection_prefix)
    {
        TurnSolver::AssignOrchardFloatColors(state, plan.actions);
        for (const Action& a : plan.actions)
        { if (TurnSolver::IsOrchardPreCastTap(a)) { exec_trailing_activations({a}); } }
    }
    if (!plan.main_setup_prefix && !loam_target_plan)
    {
        // MTG_OWED_ACTS_JOINT_PAY (Maze's End F5; lockstep twin of ApplyPlanDirect's): when the usual payment
        // would strand the trailing activations' mana and one joint solve pays the whole line, pay it jointly.
        // Never with a doubler armed for combat (its mana must not float in main).
        const std::vector<Action>& pre_acts = TurnSolver::DoublerPrepayActs(state, plan.actions, dbl_prepay_scratch);
        if (!(&pre_acts == &plan.actions && TurnSolver::OwedActsJointPrepay(state, plan.actions)))
        { TurnSolver::BatchPrepayMainCasts(state, pre_acts, /*mint_prefix=*/false, /*hand_demand=*/false,
                                          /*allow_partial=*/true); }
    }
    // Indices of sac-land casts hoisted ahead of the Spectacle spell (mirrors ApplyPlanDirect);
    // the trailing sac loop skips them so they are not double-cast. Empty unless a Spectacle
    // enabler is hoisted below.
    std::set<size_t> spec_hoisted_sac;
    // MANA-UNLOCK equip -- executor mirror of ApplyPlanDirect (lockstep, same two functions): a
    // haste-granting Equipment onto a still-locked mana dork is what pays for a later cast in this
    // plan, so it fires the moment both pieces are on the battlefield rather than in the trailing
    // equip pass below. Once up front (both pieces may already be out) and once after each cast.
    // The reserve scope is the other half -- it stops the enabler casts from spending the payoff's
    // scarce colour before the unlock lands. Both no-ops for every plan without that pairing.
    // See TurnSolver::ApplyManaUnlockEquips / ::ManaUnlockColorReserve; both halves live in
    // CastSectionUnlock (ManaPayment.h), which each continuation applier below builds as well.
    CastSectionUnlock _unlock(state, plan.actions);
    auto fire_unlock = [&]() { _unlock.Fire(); };
    // A graveyard cast sequenced at its card's rank (GyCastRidesCastSequence; Spirits integrator E2): cast
    // exactly as the trailing graveyard pass casts it, plus the cast-section unlock a hand cast fires.
    // `exec_gy_in_seq` makes that trailing pass skip it. Rollout twin: ApplyPlanDirect's apply_gy_in_seq.
    std::set<size_t> exec_gy_in_seq;
    auto exec_gy_in_seq_cast = [&](int oi)
    {
        const Action& a = plan.actions[static_cast<std::size_t>(oi)];
        exec_gy_in_seq.insert(static_cast<size_t>(oi));
        exec_karoo_pre_hook(a); cast_gy_action(a); note_draw_engine(BpNameOf(a)); resolve_now(); fire_unlock();
        exec_slot_hook(a);
    };
    // Cast-ordering search (C): a committed plan with searched_order set carries an
    // EXPLICIT interleaving the search scored (e.g. enabler/destroy-all-payload rebuild);
    // replay the non-sacrifice hand casts in plan.actions VECTOR ORDER so the executor
    // realises the same line ApplyPlanDirect's explicit-order path produced. Without this
    // the executor would re-bucket enabler-first and diverge from the committed ordering.
    std::vector<int> mihail_precast_sources;
    std::vector<Action> setup_tail_execution;
    std::unique_ptr<MainSetupPaymentScope> setup_tail_payment;
    if (plan.main_setup_prefix)
    { setup_tail_execution.assign(plan.actions.begin() + plan.main_setup_prefix->head.actions.size(), plan.actions.end()); }
    if (plan.searched_order)
    {
        if (UserOrderTraceOn() && !m_in_rollout)   // MTG_USER_ORDER_TRACE (diagnostic)
        {
            std::vector<int> so;
            for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
            {
                const Action& a = plan.actions[i];
                if (a.kind == Action::Kind::CastFromHand && !a.sacrifice_land) { so.push_back(i); }
            }
            TraceUserCastOrder(state, plan.actions, so, "searched", is_pre_combat_main);
        }
        for (const Action& a : plan.actions)
        {
            if (plan.main_setup_prefix && !setup_tail_payment
                && static_cast<std::size_t>(&a - plan.actions.data()) == plan.main_setup_prefix->head.actions.size())
            {
                const auto& setup = *plan.main_setup_prefix;
                if (TurnSolver::HandCardNumbers(state) != setup.post_head_hand_numbers)
                { throw std::logic_error("setup physical hand diverged"); }
                if (setup.tail.orchard_collection_prefix
                    && !TurnSolver::ApplyOrchardPreCastTaps(state, setup.tail.orchard_collection_prefix->taps))
                { throw std::logic_error("setup Orchard preparation failed"); }
                setup_tail_payment = std::make_unique<MainSetupPaymentScope>(state, setup.tail, setup_tail_execution);
                exec_line_invoker = &setup_tail_execution;
            }

            if (is_put(a)) { exec_karoo_pre_hook(a); deploy_via_vial(a.card_name, a.tutor_target.str()); resolve_now(); fire_unlock(); exec_slot_hook(a); continue; }
            if (a.kind == Action::Kind::ActivatePermAbility
                && a.ability_mode == Action::AbilityMode::TapTutorPut
                && a.tutor_target == "Emperor Mihail II"
                && std::any_of(&a + 1, static_cast<const Action*>(plan.actions.data()) + plan.actions.size(), [](const Action& later)
                   { return later.kind == Action::Kind::CastFromHand; }))
            {
                exec_trailing_activations(std::vector<Action>{a});
                mihail_precast_sources.push_back(a.sac_source_id);
                continue;
            }
            if (a.kind != Action::Kind::CastFromHand || a.sacrifice_land) { continue; }
            if (a.alt_cost) { exec_karoo_pre_hook(a); m_cast_riders = CastRiders::Of(a); cast_alt(a.card_name, a.alt_lifegain); resolve_now(); exec_slot_hook(a); continue; }
            exec_karoo_pre_hook(a);
            m_cast_riders = CastRiders::Of(a); cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); note_draw_engine(BpNameOf(a)); resolve_now(); walker_cast_activation(a); fire_unlock();
            exec_slot_hook(a);
            const bool cast_paid = last_cast_paid;   // before any nested cast overwrites it
            // put_in_hand_armed() runs FIRST and unconditionally: it also arms the depth-0
            // second pass, which `s_full_depth &&` would short-circuit away.
            const bool put_armed = put_in_hand_armed(BpNameOf(a));
            // MTG_EXEC_PUT_DEFERRED: a put-in-hand site defers as the rollout arms it (see the reader).
            const bool put_deferred = put_armed && ExecPutDeferredEnabled() && m_lookahead_depth > 0
                                   && !is_draw_engine(BpNameOf(a));
            if (s_full_depth && (acq_deferred(BpNameOf(a)) || put_deferred))
            { if (!fd_plan_committed && cast_paid) { arm_acq_deferred(BpNameOf(a)); } }
            else if (s_full_depth && (is_draw_engine(BpNameOf(a)) || put_armed))
            {
                // BREAKPOINT LEFTOVERS: this plan's remaining casts go to the continuation (taken by
                // resolve_draw_breakpoint; on a committed line the rollout already merged them into
                // the recorded segment), and the plan stops here. Lockstep twin: ApplyPlanDirect.
                const bool lo_gathered = cast_paid && gather_leftovers(plan.actions, [&]{ std::vector<int> r; const int me = static_cast<int>(&a - plan.actions.data()); for (int q = me + 1; q < static_cast<int>(plan.actions.size()); ++q) { r.push_back(q); } return r; }(), BpNameOf(a));
                rdb_lo_taken = false;
                if (fd_plan_committed)
                { if (cast_paid) { replay_segment(); } }
                // MTG_EXEC_FAILED_CAST_NO_RESOLVE: an UNPAID cast opened no breakpoint (see the reader).
                else if (cast_paid || !ExecFailedCastNoResolve())
                {
                    rdb_site = CardDatabase::Instance().Lookup(BpNameOf(a));
                    pin_rdb_hand();
                    rdb_site_activated = false;   // a CAST-armed site
                    if (TurnSolver::BreakpointHandSnapshotWanted(state))
                    {
                        rdb_plan_casts.clear();
                        for (const Action& pa : plan.actions)
                        {
                            if (pa.kind != Action::Kind::CastFromHand) { continue; }
                            rdb_plan_casts.push_back(std::hash<std::string>{}(pa.card_name));
                        }
                    }
                    resolve_draw_breakpoint(0);
                }
                rdb_leftovers.clear();
                if (lo_gathered && (fd_plan_committed || rdb_lo_taken)) { bp_trunc_exec = true; break; }
            }
            else if (stage_draw_break(BpNameOf(a))) { staged_break = true; break; }
            // PARTITION truncation: the continuation just decided the rest of this phase, so the
            // plan's remaining casts are not ours (see bp_trunc_exec). Mirrors ApplyPlanDirect.
            if ((cast_paid || (!fd_plan_committed && !ExecFailedCastNoResolve())) && equip_bp_truncates(BpNameOf(a), a.draw_target)) { bp_trunc_exec = true; break; }
        }
    }
    else
    {
    // Reorder by CastOrderRank, EXCEPT when the set has a re-solve breakpoint card
    // (draw/staging/cascade): its ordering is search-owned, so keep the canonical
    // enabler-first + plan order (with the breakpoint/staging handling). Mirrors
    // ApplyPlanDirect's gate (lockstep).
    bool opaque = false;
    for (const Action& a : plan.actions)
    {
        if (a.kind == Action::Kind::CastFromHand && !a.sacrifice_land
            && OrderingOpaque(a.card_name)) { opaque = true; break; }
    }
    if (opaque)
    {
    // Enabler-first: cast lifegain_to_loss spells (Tainted Remedy / Plague Drone) before any
    // other hand cast so a same-turn payload fires with the enabler active. Then the rest in
    // plan order, with the draw-engine breakpoint / staging handling.
    // Enablers apply in CastOrderRank order (stable; equal ranks keep plan order -- byte-
    // identical unless a provider ranks its enablers apart). Mirror of ApplyPlanDirect's
    // opaque path: Mirrorwing needs magnet(5) -> Twinflame(8) -> pump tricks.
    // MTG_MINT_CREDIT_EXACT: a minter the late slots cannot pay joins the hoist right after the
    // magnets (MintHoistAfterMagnets; rollout twin in ApplyPlanDirect -- lockstep).
    const bool mint_hoist = MintHoistAfterMagnets(state, plan.actions);
    auto is_hoisted_minter = [&](const Action& a)
    {
        if (!mint_hoist || a.kind != Action::Kind::CastFromHand || a.alt_cost || a.free_cast) { return false; }
        const CardDefinition* d = a.def ? a.def : CardDatabase::Instance().Lookup(a.card_name);
        return d != nullptr && d->params.creates_treasures > 0;
    };
    {
        std::vector<int> ena;
        for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
        {
            const Action& a = plan.actions[i];
            if ((a.kind == Action::Kind::CastFromHand && !a.sacrifice_land && !a.alt_cost
                 && ResolveProvider(state).CastEnablerFirst(state, a.card_name))
                || is_hoisted_minter(a))
            { ena.push_back(i); }
        }
        std::stable_sort(ena.begin(), ena.end(), [&](int x, int y)
        {
            if (mint_hoist)
            { return HoistSortKey(state, plan.actions[x], true) < HoistSortKey(state, plan.actions[y], true); }
            const CardDefinition* dx = CardDatabase::Instance().Lookup(plan.actions[x].card_name);
            const CardDefinition* dy = CardDatabase::Instance().Lookup(plan.actions[y].card_name);
            if (!dx || !dy) { return false; }
            return ResolveProvider(state).CastOrderRank(state, *dx)
                 < ResolveProvider(state).CastOrderRank(state, *dy);
        });
        // ...and the hoisted minter waits for every body the base pool still pays before it
        // (PlaceHoistedMinters; rollout twin in ApplyPlanDirect -- lockstep).
        if (mint_hoist) { PlaceHoistedMinters(state, plan.actions, ena); }
        // ...and the base pool's share of the line -- the hoist up to and including that minter --
        // is paid JOINTLY (BatchPrepayMintPrefix; rollout twin in ApplyPlanDirect -- lockstep).
        if (mint_hoist) { TurnSolver::BatchPrepayMintPrefix(state, plan.actions, ena); }
        for (int i : ena)
        {
            const Action& a = plan.actions[i];
            exec_karoo_pre_hook(a);
            m_cast_riders = CastRiders::Of(a); cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); note_draw_engine(BpNameOf(a)); resolve_now(); walker_cast_activation(a); fire_unlock();
            exec_slot_hook(a);
        }
    }
    // Spectacle hoist (mirror of ApplyPlanDirect): a sac-land damage source (Shard Volley) would
    // otherwise be cast in the trailing sac loop AFTER the non-sac Spectacle spell (Light Up),
    // leaving Spectacle un-triggered. When the set holds a not-yet-active Spectacle spell, cast
    // such sac-land damage enablers here so Light Up unlocks its reduced cost. Only the 2-card
    // {burn, Light Up} spectacle plans pair a sac-land burn with Light Up, so this touches no
    // other line. Inert unless a Spectacle spell is present -> non-burn byte-identical.
    // No hoist for a deck that sequences its sac-land casts at their rank (SacLandCastsInOrder): the
    // rank already puts the burn before the spectacle spell (ApplyPlanDirect twin -- lockstep).
    const bool sac_in_order = SacLandCastsInOrder(state);
    bool spec_needed = !sac_in_order && !state.opponent_lost_life_this_turn;
    if (spec_needed)
    {
        bool has_spec = false;
        for (const Action& a : plan.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.has_spectacle) { has_spec = true; break; } }
        spec_needed = has_spec;
    }
    for (size_t ai = 0; spec_needed && ai < plan.actions.size(); ++ai)
    {
        const Action& a = plan.actions[ai];
        if (a.kind == Action::Kind::CastFromHand && a.sacrifice_land && a.direct_damage > 0)
        {
            m_cast_riders = CastRiders::Of(a); cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); note_draw_engine(BpNameOf(a)); resolve_now(); walker_cast_activation(a); fire_unlock();
            spec_hoisted_sac.insert(ai);
        }
    }
    // ORDER within the opaque set (MTG_ORDER_OPAQUE, step 3 of cast-order-ideal-with-ranges.md):
    // the bail-out's premise is that a re-solve breakpoint makes the order situation-dependent, but
    // USER principle 1 answers the situation -- the draw goes FIRST, so the land drop and the rest
    // of the line are chosen with what it found. The breakpoint / staging handling in the body is
    // untouched; only the sequence changes, and the range ladder decides how far the promotion
    // survives payment. Off -> `ord` is plan order -> byte-identical. Mirrored in ApplyPlanDirect.
    std::vector<int> ord;
    for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
    {
        const Action& a = plan.actions[i];
        // MTG_GARTH_ORDERED: the activation IS the copy's cast, so it joins the ordered
        // sequence at the copy's rank (mirrors ApplyPlanDirect -- lockstep).
        if (GarthOrderedEnabled() && a.kind == Action::Kind::GarthActivate)
        { ord.push_back(i); continue; }
        if (is_put(a)) { ord.push_back(i); continue; }
        if (a.kind != Action::Kind::CastFromHand) { continue; }
        // A sac-land cast joins the sequence at its rank under SacLandCastsInOrder (ApplyPlanDirect twin).
        if (!a.alt_cost && ((a.sacrifice_land && !sac_in_order)
                            || (!a.sacrifice_land && ResolveProvider(state).CastEnablerFirst(state, a.card_name))))
        { continue; }
        if (is_hoisted_minter(a)) { continue; }   // already cast in the hoist (MTG_MINT_CREDIT_EXACT)
        ord.push_back(i);
    }
    // Graveyard casts ride the sequence only when this opaque set is rank-sorted (ApplyPlanDirect twin).
    if (OpaqueCastOrderActive(state)) { AppendSequencedGyCasts(state, plan.actions, ord); }
    if (exec_slot_order) { TurnSolver::LandSlotWatchersFirst(state, plan.actions, ord, exec_slot_order_land); }   // land position: ties
    if (OpaqueCastOrderActive(state))
    {
        std::stable_sort(ord.begin(), ord.end(), [&](int x, int y)
        { return CastOrderLess(state, plan.actions[x], plan.actions[y]); });
        ApplyDeckCastArrangement(state, plan.actions, ord);   // the deck's set-level order (lockstep: ApplyPlanDirect)
        ApplyCastOrderRangeLadder(state, plan.actions, ord);
        ApplyEnablerWipeRecheck(state, plan.actions, ord);
    }
    // ETB-Treasure maker first when the line needs its Treasure (MTG_ETB_TREASURE_SPEND; no-op
    // without a stamped maker; MTG_PAYABLE_ORDER generalises it). Mirrors ApplyPlanDirect's opaque branch (lockstep).
    ApplyPayableCastOrder(state, plan.actions, ord);
    if (UserOrderTraceOn() && !m_in_rollout)   // MTG_USER_ORDER_TRACE (diagnostic)
    { TraceUserCastOrder(state, plan.actions, ord, "opaque", is_pre_combat_main); }
    LineSeqRealisedOrder(plan.actions, ord);   // MTG_LINE_SEQ_ORDER (ApplyPlanDirect twin)
    for (int oi : ord)
    {
        const Action& a = plan.actions[oi];
        if (is_put(a)) { exec_karoo_pre_hook(a); deploy_via_vial(a.card_name, a.tutor_target.str()); resolve_now(); fire_unlock(); exec_slot_hook(a); continue; }
        if (a.kind == Action::Kind::CastFromGraveyard) { exec_gy_in_seq_cast(oi); continue; }
        if (a.kind == Action::Kind::GarthActivate)   // only present under MTG_GARTH_ORDERED
        {
            ManaPool avail = AvailableManaPool(state);
            if (TapForCost(state, a.cost, avail, /*for_creature=*/a.tutor_target == "Shivan Dragon"))
            {
                ApplyGarthActivate(state, state.active_player_index, a.sac_source_id, a.tutor_target, a.chosen_x,
                                   TurnSolver::GarthLotusCrackColor(state, plan.actions, a), a.draw_target);
                // Acquisition second pass (d0; depth>0 replays the plan's recorded breakpoint
                // script): Braingeyser's draws / Regrowth's return are same-turn castable.
                if (TurnSolver::IsGarthAcquisition(a))   // Braingeyser at US, or Regrowth
                { cast_draw_engine = true; }
                if (m_logger)
                { m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                       "conjure + cast " + a.tutor_target.str()
                                       + (a.chosen_x > 0 ? " (X=" + std::to_string(a.chosen_x) + ")" : "")
                                       + (a.draw_target != 0 ? " targeting the opponent" : "")); }
            }
        }
        else if (a.kind == Action::Kind::CastFromHand && a.alt_cost)
        {
            exec_karoo_pre_hook(a);
            m_cast_riders = CastRiders::Of(a); cast_alt(a.card_name, a.alt_lifegain); resolve_now();
            exec_slot_hook(a);
        }
        else if (a.kind == Action::Kind::CastFromHand
                 && ((a.sacrifice_land && sac_in_order)
                     || (!a.sacrifice_land && !ResolveProvider(state).CastEnablerFirst(state, a.card_name))))
        {
            // At its rank (SacLandCastsInOrder): the trailing sac loop below skips it.
            if (a.sacrifice_land) { spec_hoisted_sac.insert(static_cast<size_t>(oi)); }
            exec_karoo_pre_hook(a);
            m_cast_riders = CastRiders::Of(a); cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); note_draw_engine(BpNameOf(a)); resolve_now(); walker_cast_activation(a); fire_unlock();
            exec_slot_hook(a);
            const bool cast_paid = last_cast_paid;   // before any nested cast overwrites it
            // put_in_hand_armed() runs FIRST and unconditionally: it also arms the depth-0
            // second pass, which `s_full_depth &&` would short-circuit away.
            const bool put_armed = put_in_hand_armed(BpNameOf(a));
            // MTG_EXEC_PUT_DEFERRED: a put-in-hand site defers as the rollout arms it (see the reader).
            const bool put_deferred = put_armed && ExecPutDeferredEnabled() && m_lookahead_depth > 0
                                   && !is_draw_engine(BpNameOf(a));
            if (s_full_depth && (acq_deferred(BpNameOf(a)) || put_deferred))
            { if (!fd_plan_committed && cast_paid) { arm_acq_deferred(BpNameOf(a)); } }
            else if (s_full_depth && (is_draw_engine(BpNameOf(a)) || put_armed))
            {
                // BREAKPOINT LEFTOVERS: this plan's remaining casts go to the continuation (taken by
                // resolve_draw_breakpoint; on a committed line the rollout already merged them into
                // the recorded segment), and the plan stops here. Lockstep twin: ApplyPlanDirect.
                const bool lo_gathered = cast_paid && gather_leftovers(plan.actions, [&]{ std::vector<int> r; auto it = std::find(ord.begin(), ord.end(), oi); if (it != ord.end()) { r.assign(it + 1, ord.end()); } return r; }(), BpNameOf(a));
                rdb_lo_taken = false;
                if (fd_plan_committed)
                { if (cast_paid) { replay_segment(); } }
                // MTG_EXEC_FAILED_CAST_NO_RESOLVE: an UNPAID cast opened no breakpoint (see the reader).
                else if (cast_paid || !ExecFailedCastNoResolve())
                {
                    rdb_site = CardDatabase::Instance().Lookup(BpNameOf(a));
                    pin_rdb_hand();
                    rdb_site_activated = false;   // a CAST-armed site
                    if (TurnSolver::BreakpointHandSnapshotWanted(state))
                    {
                        rdb_plan_casts.clear();
                        for (const Action& pa : plan.actions)
                        {
                            if (pa.kind != Action::Kind::CastFromHand) { continue; }
                            rdb_plan_casts.push_back(std::hash<std::string>{}(pa.card_name));
                        }
                    }
                    resolve_draw_breakpoint(0);
                }
                rdb_leftovers.clear();
                if (lo_gathered && (fd_plan_committed || rdb_lo_taken)) { bp_trunc_exec = true; break; }
            }
            else if (stage_draw_break(BpNameOf(a))) { staged_break = true; break; }
            // PARTITION truncation: the continuation just decided the rest of this phase, so the
            // plan's remaining casts are not ours (see bp_trunc_exec). Mirrors ApplyPlanDirect.
            if ((cast_paid || (!fd_plan_committed && !ExecFailedCastNoResolve())) && equip_bp_truncates(BpNameOf(a), a.draw_target)) { bp_trunc_exec = true; break; }
        }
    }
    }
    else
    {
    // Clean set: stable-sort the non-sacrifice hand casts by DecisionProvider::CastOrderRank
    // (enabler-first, prowess creatures before noncreature spells, on-cast self-damage
    // sources last). Stable => plan order breaks ties. Mirrors ApplyPlanDirect's canonical
    // branch (the shared CastOrderLess in ManaPayment.cpp) so the executor realises the same line
    // the rollout scored. No draw engine here, so no breakpoint handling is needed.
    std::vector<int> order;
    // SacLandCastsInOrder: a sac-land cast joins the sequence at its rank (ApplyPlanDirect twin); the
    // trailing sac loop below skips each one cast here.
    const bool sac_in_order_clean = SacLandCastsInOrder(state);
    for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
    {
        const Action& a = plan.actions[i];
        if ((a.kind == Action::Kind::CastFromHand && (!a.sacrifice_land || sac_in_order_clean))
            || (GarthOrderedEnabled() && a.kind == Action::Kind::GarthActivate) || is_put(a)
            || GyCastRidesCastSequence(state, a))   // a graveyard cast at its rank (ApplyPlanDirect twin)
        { order.push_back(i); }
    }
    if (exec_slot_order) { TurnSolver::LandSlotWatchersFirst(state, plan.actions, order, exec_slot_order_land); }   // land position: ties
    std::stable_sort(order.begin(), order.end(), [&](int x, int y)
    { return CastOrderLess(state, plan.actions[x], plan.actions[y]); });
    ApplyDeckCastArrangement(state, plan.actions, order);   // the deck's set-level order (lockstep: ApplyPlanDirect)
    // RANGE ladder (MTG_ORDER_RANGE): re-place the ranged spells at their IDEAL end and walk them
    // back only as far as paying for the line requires. Inert with the lever off / no ranged spell
    // in the set. Mirrored in ApplyPlanDirect (lockstep).
    ApplyCastOrderRangeLadder(state, plan.actions, order);
    ApplyEnablerWipeRecheck(state, plan.actions, order);
    // ETB-Treasure maker first when the line needs its Treasure (MTG_ETB_TREASURE_SPEND; no-op
    // without a stamped maker; MTG_PAYABLE_ORDER generalises it). Mirrors ApplyPlanDirect's clean branch (lockstep).
    ApplyPayableCastOrder(state, plan.actions, order);
    if (UserOrderTraceOn() && !m_in_rollout)   // MTG_USER_ORDER_TRACE (diagnostic)
    { TraceUserCastOrder(state, plan.actions, order, "clean", is_pre_combat_main); }
    LineSeqRealisedOrder(plan.actions, order);   // MTG_LINE_SEQ_ORDER (ApplyPlanDirect twin)
    for (int oi : order)
    {
        const Action& a = plan.actions[oi];
        if (is_put(a)) { exec_karoo_pre_hook(a); deploy_via_vial(a.card_name, a.tutor_target.str()); resolve_now(); fire_unlock(); exec_slot_hook(a); continue; }
        if (a.kind == Action::Kind::CastFromGraveyard) { exec_gy_in_seq_cast(oi); continue; }
        if (a.kind == Action::Kind::GarthActivate)   // only present under MTG_GARTH_ORDERED
        {
            ManaPool avail = AvailableManaPool(state);
            if (TapForCost(state, a.cost, avail, /*for_creature=*/a.tutor_target == "Shivan Dragon"))
            {
                ApplyGarthActivate(state, state.active_player_index, a.sac_source_id, a.tutor_target, a.chosen_x,
                                   TurnSolver::GarthLotusCrackColor(state, plan.actions, a), a.draw_target);
                // Acquisition second pass (d0; depth>0 replays the plan's recorded breakpoint
                // script): Braingeyser's draws / Regrowth's return are same-turn castable.
                if (TurnSolver::IsGarthAcquisition(a))   // Braingeyser at US, or Regrowth
                { cast_draw_engine = true; }
                if (m_logger)
                { m_logger->LogAbility(a.sac_source_id, a.card_name.str(),
                                       "conjure + cast " + a.tutor_target.str()
                                       + (a.chosen_x > 0 ? " (X=" + std::to_string(a.chosen_x) + ")" : "")
                                       + (a.draw_target != 0 ? " targeting the opponent" : "")); }
            }
            continue;
        }
        if (a.alt_cost) { exec_karoo_pre_hook(a); m_cast_riders = CastRiders::Of(a); cast_alt(a.card_name, a.alt_lifegain); resolve_now(); exec_slot_hook(a); continue; }
        if (a.sacrifice_land) { spec_hoisted_sac.insert(static_cast<size_t>(oi)); }   // at its rank (SacLandCastsInOrder)
        exec_karoo_pre_hook(a);
        m_cast_riders = CastRiders::Of(a); cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); note_draw_engine(BpNameOf(a)); resolve_now(); walker_cast_activation(a); fire_unlock();
        exec_slot_hook(a);
        const bool cast_paid = last_cast_paid;   // before any nested cast overwrites it
        // SITE 6 (MTG_EQUIP_DRAW_BP_INLINE) is the first breakpoint class that can appear in a
        // CLEAN set: the branch comment above ("No draw engine here, so no breakpoint handling is
        // needed") held only because every other class carries an OrderingOpaque param and an
        // Equipment cast carries none -- the draw belongs to the watcher. Without this the rollout
        // would search a continuation the executor never plays. Inert in every other config.
        //
        // Gated on equip_bp_truncates (site 6 + inline mode) and NOT on is_draw_engine, which was
        // measured: is_draw_engine also covers the MTG_ACQ_RESOLVE tutor family, and tutor_to_hand
        // is NOT one of OrderingOpaque's params -- so a tutor set reaches this CLEAN branch, and
        // hooking the broad predicate here armed breakpoints those decks never had (smoke went
        // 26/36 with 2 searched slower and 26 play-changed). Site 6 is the only class that both
        // lands in a clean set and has a rollout twin arming at the cast.
        // MTG_EXEC_CLEAN_BP_DEFERRED (DEFAULT ON; =0 restores the inline replay byte-identically): the
        // site-6 INLINE class is the only one the rollout resolves at the cast, but equip_bp_truncates
        // also answers for the DEFERRED partition classes (a plain cantrip under MTG_BP_NODE, sites 5 /
        // 6-deferred), which the rollout resolves AFTER the main casts and the trailing passes -- the
        // deferred Karoo drop among them. They reach this clean set through a REMAND rider: BpNameOf is
        // the Remand (a plain cantrip) while the cast itself (Soulfire Eruption) carries no opaque
        // param. Replaying such a committed segment here ran the continuation BEFORE the Karoo, where
        // the rollout ran it after: Hinata s12111487 gi 486 (MTG_HINATA_GAMBLE_PAST_DORK=1, d5 b30) T5
        // Soulfire + Remand -> [Reality Spasm] untapped the Island the Boilerworks then bounced, and the
        // Boilerworks stayed tapped; the search (Karoo first, its bounce takes the spent Island, the
        // Spasm untaps the Boilerworks) had two more mana and the T5 kill. Truncate here as the
        // opaque loops do; the end-of-main catch-all replays the segment after the Karoo.
        // ONLY THE INLINE CLASS REPLAYS AT THE CAST (fd-diverge lockstep, AccomplishedAlchemist
        // chunk E1). equip_bp_truncates also answers true for the plain-cantrip partition (incl. a
        // self-targeted Stroke of Genius, IsSelfDrawXCast) and, under MTG_BP_NODE_D56, for the
        // deferred site-5/6 classes. ApplyPlanDirect DEFERS all of those: it truncates at the cast
        // but runs the continuation after the plan's trailing activations, after breakpoint site 9
        // and after the Karoo drop (the deferred_cantrip_resolve loop). Replaying the recorded
        // segment here instead realised the continuation BEFORE the trailing pass, and set
        // bp_replayed, which stood the site-9 twin down -- seed 70055 gi54 lost the Witch's untap
        // of the Alchemist (site 9) and the recorded loop went unfunded (T6 proven, T7 realised).
        // So, exactly as acq_deferred does for the acquisition classes: a committed segment
        // replays through the end-of-main catch-all, a no-commit fallback re-solves there
        // (acq_pending). Depth 0 has no scored line to match and keeps the inline re-solve.
        // The two fixes (upstream's MTG_EXEC_CLEAN_BP_DEFERRED for the committed REMAND case, and chunk
        // E1's for the self-targeted Stroke, incl. the no-commit fallback) are one rule: keyed on
        // BpNameOf (the Remand when a rider rides the cast) and gated on that flag (=0 -> the inline
        // replay for every class, as before both).
        const CardDefinition* clean_bpd = CardDatabase::Instance().Lookup(BpNameOf(a));
        const bool trunc_deferred = ExecCleanBpDeferredOn() && s_full_depth && m_lookahead_depth > 0
            && equip_bp_truncates(BpNameOf(a), a.draw_target)
            && !(clean_bpd != nullptr && TurnSolver::EquipmentDrawBreakpointInline()
                 && TurnSolver::EquipmentDrawBreakpoint(state, *clean_bpd));
        // An observed native acquisition proves this clean cast actually opened
        // the deferred node in ApplyPlanDirect. Soulfire also arms that node in
        // the rollout without an observed receipt: mirror it here so a clean
        // fallback can search its newly playable exiles after the trailing pass.
        // Keep the other unobserved acquisition families on their existing policy.
        const bool native_acq_deferred = observed_native
            && !observed_native->breakpoint_events.empty() && acq_deferred(BpNameOf(a));
        const bool clean_soulfire_deferred = s_full_depth && clean_bpd != nullptr
            && clean_bpd->params.damage_equals_top_mv && acq_deferred(BpNameOf(a));
        if (trunc_deferred || native_acq_deferred || clean_soulfire_deferred)
        { if (!fd_plan_committed && cast_paid) { arm_acq_deferred(BpNameOf(a)); } }
        else if (s_full_depth && equip_bp_truncates(BpNameOf(a), a.draw_target))
        {
            if (fd_plan_committed)
            { if (cast_paid) { replay_segment(); } }
            // MTG_EXEC_FAILED_CAST_NO_RESOLVE: an UNPAID cast opened no breakpoint (see the reader).
            else if (cast_paid || !ExecFailedCastNoResolve())
            {
                rdb_site = CardDatabase::Instance().Lookup(BpNameOf(a));
                pin_rdb_hand();
                rdb_site_activated = false;   // a CAST-armed site
                if (TurnSolver::BreakpointHandSnapshotWanted(state))
                {
                    rdb_plan_casts.clear();
                    for (const Action& pa : plan.actions)
                    {
                        if (pa.kind != Action::Kind::CastFromHand) { continue; }
                        rdb_plan_casts.push_back(std::hash<std::string>{}(pa.card_name));
                    }
                }
                resolve_draw_breakpoint(0);
            }
        }
        if ((cast_paid || (!fd_plan_committed && !ExecFailedCastNoResolve())) && equip_bp_truncates(BpNameOf(a), a.draw_target)) { bp_trunc_exec = true; break; }
    }
    }
    }
    for (size_t ai = 0; ai < plan.actions.size(); ++ai)
    {
        if (staged_break || bp_trunc_exec) { break; }
        if (spec_hoisted_sac.count(ai)) { continue; }   // already cast by the Spectacle hoist
        const Action& a = plan.actions[ai];
        if (a.kind == Action::Kind::CastFromHand && a.sacrifice_land)
        { exec_karoo_pre_hook(a); m_cast_riders = CastRiders::Of(a); cast_by_name(a.card_name, a.tutor_target, a.chosen_x, a.soulfire_own_targets, a.ponder_keep, a.crackle_targets, a.splice_count, a.chosen_float_color, a.enchant_target, a.free_cast, a.bestow, a.replicate_count, a.convoke_green, a.convoke_other, a.phyrexian_life, a.evoke, a.adventure, a.kicked); note_draw_engine(BpNameOf(a)); resolve_now(); walker_cast_activation(a); fire_unlock(); exec_slot_hook(a); }
    }
    for (size_t ai = 0; ai < plan.actions.size(); ++ai)
    {
        if (staged_break || bp_trunc_exec) { break; }
        if (exec_gy_in_seq.count(ai)) { continue; }   // already cast at its rank
        const Action& a = plan.actions[ai];
        if (a.kind == Action::Kind::CastFromGraveyard)
        { exec_karoo_pre_hook(a); cast_gy_action(a); note_draw_engine(BpNameOf(a)); resolve_now(); exec_slot_hook(a); }
    }

    // Deferred-for-tutor drop (LandDropAfterHandLandTutor, depth-0 only): the pre-combat land
    // block held the drop so a hand-land tutor (Sylvan Scrying) could resolve first; play it now
    // with the fetched land (Forbidden Orchard) in hand. In-main1, NOT the second-main pass -- a
    // uses_second_main=no deck never runs one, and losing the drop outright measured d0 +0.32 on
    // the first CG arm. Consume-and-clear so the flag never leaks across turns.
    // ALWAYS request the second pass after playing a held drop: this pass's plan was solved
    // WITHOUT the land's mana, so a re-solve must pick up what it could not afford (gi40: a T2
    // Enlightened Tutor silently dropped because the defer fired but Scrying was not in the
    // plan, so no tutor second pass ever ran -- the pass-1-plans-short residual).
    if (m_tutor_deferred_drop)
    {
        m_tutor_deferred_drop = false;
        if (m_lookahead_depth == 0
            && state.ActivePlayer().lands_played_this_turn
                   < state.ActivePlayer().LandDropsAvailable())
        {
            // Maze's End P5d: Maze's End's activation runs in the TRAILING pass, after this replay, so a plan that
            // fetches keeps one drop open for Maze's End's same-turn replay (DecisionProvider::GreedyLandDropsHeld,
            // the plan form); the hand-entry continuation plays Maze's End into it. 0 for every other deck.
            const int hold = HumanPlayActive() ? 0
                : ResolveProvider(state).GreedyLandDropsHeld(state, state.active_player_index, &plan.actions);
            if (hold > 0) { TryPlayLandKeeping(state, hold); }
            else          { TryPlayLand(state); }
            cast_draw_engine = true;
        }
    }

    // Held-for-the-draw drop (LandDropAfterDrawEngine, depth-0 only): the pre-combat land block held
    // the drop because a draw engine (Treasure Hunt) was castable, and the only route that played it
    // was the draw engine's second TakeTurn pass -- which only a CAST draw engine requests. A main that
    // then casts no draw engine (the greedy took Land's Edge alone) LOST the drop: cast-order probe A2,
    // T4 with four lands, Treasure Hunt + Land's Edge + Islands in hand, played no land and won T5,
    // where d3/d5/d8 play land, Land's Edge, Treasure Hunt and win T4. The Creature Giving tutor-defer
    // above is the same lost-drop class (losing its drop outright cost +0.32 at d0). So: play it now,
    // and request the second pass, which re-solves with its mana (here: the Treasure Hunt it can now
    // afford). A main that DID cast a draw engine keeps today's route (the breakpoint continuation /
    // the second pass decide the drop with the draw known). The provider keeps its own hold: a drop it
    // holds as the marginal Land's Edge ammo for a lethal this turn (HoldDeferredDropForLethal) stays
    // held. MTG_DRAW_HELD_DROP_REPLAY=0 -> the drop is lost, byte-identical to before.
    // MEASURED (treasure_hunt, held-out paired, one pooled batch): d0 100,000 games -0.00500 turns/game,
    // 1074 faster / 337 slower, t -8.83; d3 b10 and shipped byte-identical; every other deck identical.
    // 336/337 slower games recover at d5 b100; the last is the order-opaque hand-order gap (see
    // docs/design/treasure-hunt-land-rule-provider.md).
    if (m_draw_deferred_drop)
    {
        m_draw_deferred_drop = false;
        const Player& dp = state.ActivePlayer();
        if (DrawHeldDropReplayOn() && m_lookahead_depth == 0 && is_pre_combat_main && !cast_draw_engine
            && dp.lands_played_this_turn < dp.LandDropsAvailable()
            && !ResolveProvider(state).HoldDeferredDropForLethal(state, state.active_player_index)
            && TryPlayLand(state))
        {
            cast_draw_engine = true;
        }
    }

    // Auto-fire safe alt payloads (Invigorate / Skyshroud) deterministically once a Remedy is
    // live -> free face damage. Mirrors the rollout's FireSafeAltPayloads pass (so the realised
    // turn matches the searched line without any recording). Re-scan after each cast because it
    // mutates the hand. No-op for decks without alt-cost cards. SUPPRESSED under
    // MTG_UNPRUNE=altpayload exactly like the rollout's twin (ApplyPlanDirect): there the safe alt
    // is a searched cast, and auto-firing it here too was a lockstep hole (the realised game fired
    // what the scored line had left to the search).
    if (!staged_break && !DecisionUnpruned(UnprunedGate::AltPayload))
    {
        for (;;)
        {
            Player& rp2 = state.ActivePlayer();
            int target = -1; int amt = 0;
            for (int i = 0; i < static_cast<int>(rp2.hand.size()); ++i)
            {
                auto d = CardDatabase::Instance().LookupCached(rp2.hand[i]);
                if (d && ResolveProvider(state).CanAutoFireAltPayload(state, state.active_player_index, *d))
                { target = i; amt = d->params.alt_lifegain_cost; break; }
            }
            if (target < 0) { break; }
            std::string nm = rp2.hand[target].m_name;
            size_t before = rp2.hand.size();
            cast_alt(nm, amt); resolve_now();
            if (state.ActivePlayer().hand.size() >= before) { break; }   // didn't consume -> stop
        }
    }

    // Krenko, Mob Boss taps AFTER the main casts (executor mirror of ApplyPlanDirect's trailing
    // TapForTokens pass): X = Goblins you control counts this turn's developed board. Free ({T}).
    for (const Action& a : plan.actions)
    {
        if (a.kind == Action::Kind::TapForTokens)
        { ApplyTapForTokens(state, state.active_player_index, a.sac_source_id); }
    }

    // Plan::land_search_act_slot: its land-search activations already ran at their position (twin of
    // ApplyPlanDirect's trailing pass: a position never reached runs them here, as -1 does).
    const std::vector<Action> exec_trail = exec_ls_act_done
        ? TurnSolver::WithoutLandSearchActs(plan.actions)
        : exec_ls_act_first_mask != 0
            ? TurnSolver::LandSearchActsMasked(plan.actions, exec_ls_act_first_mask, false)
            : std::vector<Action>{};
    const std::vector<Action>& exec_own_acts = (exec_ls_act_done || exec_ls_act_first_mask != 0)
                                             ? exec_trail : plan.actions;
    std::vector<Action> spectacle_filtered;
    if (spectacle_hoisted_source >= 0)
    {
        spectacle_filtered = exec_own_acts;
        spectacle_filtered.erase(std::remove_if(spectacle_filtered.begin(), spectacle_filtered.end(),
            [&](const Action& a) { return a.kind == Action::Kind::GraveyardExileAbility
                && a.gy_exile_mode == 3 && a.sac_source_id == spectacle_hoisted_source; }),
            spectacle_filtered.end());
    }
    const std::vector<Action>& own_unfiltered = spectacle_hoisted_source >= 0 ? spectacle_filtered : exec_own_acts;
    std::vector<Action> mihail_filtered;
    if (!mihail_precast_sources.empty())
    {
        mihail_filtered = own_unfiltered;
        mihail_filtered.erase(std::remove_if(mihail_filtered.begin(), mihail_filtered.end(),
            [&](const Action& a)
            {
                return a.kind == Action::Kind::ActivatePermAbility
                    && a.ability_mode == Action::AbilityMode::TapTutorPut
                    && a.tutor_target == "Emperor Mihail II"
                    && std::find(mihail_precast_sources.begin(), mihail_precast_sources.end(), a.sac_source_id)
                        != mihail_precast_sources.end();
            }), mihail_filtered.end());
    }
    const std::vector<Action>& after_mihail = mihail_precast_sources.empty() ? own_unfiltered : mihail_filtered;
    std::vector<Action> pre_trick_filtered;
    const bool has_pre_trick_put = std::any_of(plan.actions.begin(), plan.actions.end(), [&](const Action& a)
    { return TurnSolver::IsPreTrickPut(plan.actions, a); });
    if (has_pre_trick_put)
    {
        pre_trick_filtered = after_mihail;
        pre_trick_filtered.erase(std::remove_if(pre_trick_filtered.begin(), pre_trick_filtered.end(),
            [&](const Action& a) { return TurnSolver::IsPreTrickPut(plan.actions, a); }), pre_trick_filtered.end());
    }
    const std::vector<Action>& own_trick = has_pre_trick_put ? pre_trick_filtered : after_mihail;
    // ...and the Forbidden Orchard taps the pre-cast pass already applied (rollout twin).
    std::vector<Action> orchard_filtered;
    const bool has_orchard_pre = exec_orchard_pre && std::any_of(own_trick.begin(), own_trick.end(),
        [](const Action& a) { return TurnSolver::IsOrchardPreCastTap(a); });
    if (has_orchard_pre)
    {
        orchard_filtered = own_trick;
        orchard_filtered.erase(std::remove_if(orchard_filtered.begin(), orchard_filtered.end(),
            [](const Action& a) { return TurnSolver::IsOrchardPreCastTap(a); }), orchard_filtered.end());
    }
    const std::vector<Action>& own_final = has_orchard_pre ? orchard_filtered : own_trick;
    // The section window forgets every card that has left the hand by now (TurnSolver::SectionForgetHandExits;
    // rollout twin before ApplyPlanDirect's trailing pass), so a cast card the trailing pass returns is new.
    if (BpHandEntryEnabled()) { TurnSolver::SectionForgetHandExits(exec_hand_at_section, state); }
    if (pending_cont_acts.empty()) { exec_trailing_activations(own_final); }
    else
    {
        std::vector<Action> all = own_final;
        all.insert(all.end(), pending_cont_acts.begin(), pending_cont_acts.end());
        exec_trailing_activations(all);
    }
    pending_cont_acts.clear();
    main_trailing_done = true;

    // BREAKPOINT SITE 9 executor twin -- POST-ENTRY ACTIVATION (lockstep pair of ApplyPlanDirect's
    // trailing-pass site; gate and header note at TurnSolver::PostEntryActivationPending). Same
    // gate at the same point (after the plan's own trailing activations, before the Karoo play and
    // the recorded-script replay), same counting (the class is unconditionally in BpSiteMask, its
    // hatch is inside the shared gate), and the searched continuation indexes the SHARED
    // EnumerateBreakpointPlans list -- re-solving greedily for a plan that scored a searched
    // continuation would realise a turn the search never scored (fd-diverge). Otherwise the
    // searched re-solve (MTG_EXEC_BP_SEARCHED, depth > 0) or the greedy Solve, exactly as the
    // site-7 twin. Precasts, then the casts in the executor's canonical order, then the
    // continuation's ACTIVATIONS through the trailing dispatcher -- which is the whole point of the
    // site. Human play never auto-continues: the main-phase re-prompt lists the new permanent's
    // abilities, so the human owns the rest of the phase.
    // SEARCHED-ONLY, like the rollout site (see its note): a plan that carries no variant for
    // this occurrence realises exactly the line that was scored -- no greedy and no searched
    // re-solve here, because the rollout ran neither. The occurrence is still COUNTED whenever
    // the plan carries a choice, or every later bp_at index would shift.
    // FIRST-OCCURRENCE ONLY (lockstep pair of the rollout's `bp_seen == 0`): an inline site
    // replayed from the committed script consumed no index here (bp_replayed) while the rollout
    // counted it; a non-committed inline re-solve did consume one (bp_seen_exec). Either way an
    // earlier occurrence means the indices no longer agree, so the site stands down exactly as the
    // rollout did -- see the rollout note (Dragonstorm gi117).
    if (!HumanPlayActive() && plan.bp_choice >= 0 && bp_seen_exec == 0 && !bp_replayed
        && TurnSolver::PostEntryActivationPending(state, pre_plan_keys))
    {
        // RE-OPEN (MTG_SITE9_REOPEN, chunk E1) -- lockstep twin of ApplyPlanDirect's re-open loop: the
        // activation snapshot right BEFORE each applied continuation; an ability that continuation made
        // activatable opens the next counted occurrence, applied only when the plan's choice targets it.
        const bool s9_reopen = Site9ReopenEnabled();
        std::vector<uint64_t> s9_keys;
        if (s9_reopen) { s9_keys = TurnSolver::SnapshotActivatableAbilities(state); }
        // MTG_SITE9_CYCLE_STOP, rollout twin: the states this chain has been at.
        const bool s9_cyc = s9_reopen && Site9CycleStopEnabled();
        std::vector<uint64_t> s9_chain;
        if (s9_cyc) { TurnSolver::Site9ChainRepeats(s9_chain, state); }
        for (int reopen = 0; ; ++reopen)
        {
            TurnSolver::Plan extra;
            bool pe_searched = false;
            // The continuation's positioned land, if any (ExecContLand; guard as in resolve_draw_breakpoint).
            ExecContLand pe_land;
            struct PeLandGuard
            {
                ExecContLand& l; int& held;
                ~PeLandGuard() { if (l.pending) { l.pending = false; --held; } }
            } _pe_land_guard{ pe_land, exec_cont_lands_held };
            const int pe_idx = bp_seen_exec++;
            const int pe_ch = TurnSolver::BpChoiceAt(plan, pe_idx);   // incl. MTG_BP_DEV_SEQ's bp_pre
            if (pe_idx >= 0 && pe_ch >= 0)
            {
                TurnSolver::Site9Trace("ex", state, plan, is_pre_combat_main);
                // Size, chain walk and the one entry played, through the memo entry's view (PickBreakpointPlan).
                // DEMOTED lockstep (MTG_BP_NEW_ONLY_DEMOTE) -- the site-9 twin of the main site's.
                const bool pe_dem = TurnSolver::IsBpDemotedChoice(pe_ch);
                TurnSolver::Plan pe_pick;
                int pe_ci = -1;
                const int pe_n = TurnSolver::PickBreakpointPlan(state, is_pre_combat_main, 0, pe_ch, pe_ci,
                                                                pe_dem ? nullptr : &pe_pick);
                const std::vector<TurnSolver::Plan> pe_demoted = pe_dem
                    ? TurnSolver::EnumerateBreakpointDemoted(state, is_pre_combat_main)
                    : std::vector<TurnSolver::Plan>{};
                const std::size_t pe_dj = pe_dem
                    ? static_cast<std::size_t>(pe_ch - TurnSolver::kBpDemotedChoice) : 0;
                // CHAIN SENTINEL lockstep (2026-10-15): the rollout's site 9 resolves kBpChainChoice + j
                // through BpChainCandIndex like every site; indexing with the raw value overran the list
                // and applied nothing where the scored line had applied the chain continuation. A chain
                // scan that finds no entry (-1) applies nothing, as the rollout's unresolved site 9 does.
                // (pe_ci is resolved by PickBreakpointPlan above, through BpChainCandIndex's walk.)
                if (pe_dem ? (pe_dj < pe_demoted.size())
                           : (pe_ci >= 0 && pe_ci < pe_n))
                {
                    extra       = pe_dem ? pe_demoted[pe_dj] : pe_pick;
                    restart_main_preparation(extra);
                    pe_searched = true;
                    if (extra.land_decided && !extra.land_to_play.empty() && exec_cont_lands_held == 0
                        && !exec_cont_land_defer(pe_land, extra))   // a positioned land waits for its slot
                    { std::optional<ScriptedTopChoice> _cstc;   // the continuation land's own scry pin (ContPins)
                      if (extra.scry_choice >= 0) { _cstc.emplace(extra.scry_choice); }
                      const ManaCost _lfd_c = LineCastCostTotal(extra.actions);   // twin of bp_play_searched_land (g_land_float_demand)
                      LandFloatDemandScope _lfd(&_lfd_c);
                      TryPlaySpecificLand(state, extra.land_to_play, extra.fetch_target, extra.land_face, -1, extra.land_from_top, extra.land_exile_number); }
                }
            }
            if (pe_searched)
            {
                // Precasts, then the casts in the executor's canonical order, then the continuation's
                // ACTIVATIONS through the trailing dispatcher (the site-7 applier shape).
                const ContPins ca_pins = ContPinsOf(extra);   // the continuation's during-cast pins (ContPins)
                std::optional<ContPinScope> ca_scope;
                if (ca_pins.Any()) { ca_scope.emplace(&ca_pins, state); }
                exec_collected_orchard_prefix(extra);
                for (const Action& ca : extra.actions)
                {
                    if (ca.kind == Action::Kind::SacForMana)
                    { ApplySacForMana(state, state.active_player_index, ca.sac_source_id,
                                      TurnSolver::SacFloatColorFor(state, extra.actions, ca),
                                      ca.ritual_float, ca.sac_victim_id); }
                    else if (ca.kind == Action::Kind::Suspend)
                    { ApplySuspend(state, state.active_player_index, ca.card_name); }
                    else if (ca.kind == Action::Kind::CastFromHand
                             && (ca.convoke_green > 0 || ca.convoke_other > 0))
                    { ApplyConvokeTapsForCard(state, state.active_player_index, ActionCastDef(ca), ca.convoke_green, ca.convoke_other); }
                }
                // The continuation's cast section (CastSectionUnlock; see resolve_draw_breakpoint).
                std::optional<CastSectionUnlock> pe_unlock;
                pe_unlock.emplace(state, extra.actions, nullptr, extra.cont_canon);
                std::vector<int> pe_cont_order;
                for (int ci = 0; ci < static_cast<int>(extra.actions.size()); ++ci)
                {
                    const Action& ca = extra.actions[ci];
                    // VIAL PUTS RIDE THE CAST SEQUENCE here too (lockstep with the rollout's site 9,
                    // whose apply_continuation_plan -> apply_plan_actions sequences an ActivateVial
                    // like a cast of its card, and with resolve_draw_breakpoint above). This list held
                    // casts only, so a site-9 continuation that Vials a creature in was realised
                    // WITHOUT the put: Goblins s4113005 gi3004 T4 (MTG_SAC_OUTLET_PAY on) -- Muxus puts
                    // Goblin Matron, Matron finds Goblin Chieftain, the scored continuation Vials the
                    // Chieftain in (haste for the team, a 19-damage swing); the executor dropped it,
                    // the main-2 solve Vialed it after combat, and the proven T4 kill realised T5.
                    if ((ca.kind == Action::Kind::CastFromHand && !ca.sacrifice_land)
                        || ca.kind == Action::Kind::ActivateVial)
                    { pe_cont_order.push_back(ci); }
                }
                // Graveyard casts ride the sequence where the rollout's apply_plan_actions rank-sorts
                // this continuation (GyCastRidesCastSequence; resolve_draw_breakpoint's twin above).
                if (!extra.searched_order)
                {
                    bool gy_opaque = false;
                    for (const Action& ga : extra.actions)
                    { if (ga.kind == Action::Kind::CastFromHand && !ga.sacrifice_land && OrderingOpaque(ga.card_name)) { gy_opaque = true; break; } }
                    if (!gy_opaque || OpaqueCastOrderActive(state)) { AppendSequencedGyCasts(state, extra.actions, pe_cont_order); }
                }
                if (!extra.searched_order && pe_cont_order.size() > 1)
                {
                    if (pe_land.pending && pe_land.slot > 0)
                    { TurnSolver::LandSlotWatchersFirst(state, extra.actions, pe_cont_order, pe_land.name); }   // land position: ties
                    std::stable_sort(pe_cont_order.begin(), pe_cont_order.end(),
                        [&](int x, int y)
                        { return CastOrderLess(state, extra.actions[x], extra.actions[y]); });
                    ApplyDeckCastArrangement(state, extra.actions, pe_cont_order);   // lockstep: apply_plan_actions
                    ApplyPayableCastOrder(state, extra.actions, pe_cont_order);   // MTG_ETB_TREASURE_SPEND / MTG_PAYABLE_ORDER (lockstep with ApplyPlanDirect)
                }
                auto pe_cast = [&](const Action& ca)
                {
                    // ADVENTURE / KICKER must ride through, as every other cast site here passes them.
                    // This call stopped at `evoke`, so the defaulted `adventure = false` re-cast a
                    // continuation's Fungus Frolic as the {3}{G} Brightcap Badger creature: it failed
                    // to pay, the two Saprolings never existed, and Fungus v2 seed 7021's proven T4
                    // kill realised T5 (docs/design/fungus-v2-fd-diverge-7021.md;
                    // test/scenarios/fungus_site9_adventure_continuation.json). The pod twin above had
                    // the same truncated call.
                    m_cast_riders = CastRiders::Of(ca); cast_by_name(ca.card_name, ca.tutor_target, ca.chosen_x,
                                 ca.soulfire_own_targets, ca.ponder_keep, ca.crackle_targets,
                                 ca.splice_count, ca.chosen_float_color, ca.enchant_target,
                                 ca.free_cast, ca.bestow, ca.replicate_count, ca.convoke_green,
                                 ca.convoke_other, ca.phyrexian_life, ca.evoke, ca.adventure, ca.kicked);
                    resolve_now();
                    walker_cast_activation(ca);
                };
                // PARTITION TRUNCATION inside the continuation (fd-diverge lockstep, chunk E1). The
                // rollout applies this continuation through apply_plan_actions, whose apply_one stops
                // every cast after a partitioning one (bp_truncate: a plain cantrip / self-targeted
                // Stroke of Genius at sink depth 0 arms the DEFERRED re-solve and ends the section);
                // the deferred continuation then runs after this site and arrives here through the
                // end-of-main catch-all (committed) or acq_pending (no-commit). Casting the rest of the
                // continuation anyway spent the float the scored deferred continuation needed (seed
                // 70121 gi120: Stroke X=1 then the second Staff ate the Alchemist's mana; the scored
                // loop -> Stroke X=51 had no mana, T5 proven, T6 realised). Trailing activations still
                // run, as the rollout's apply_trailing_activations(extra.actions) does.
                bool pe_trunc = false;
                auto pe_truncates = [&](const Action& ca) -> bool
                {
                    const bool paid = last_cast_paid;
                    if (!((paid || (!fd_plan_committed && !ExecFailedCastNoResolve()))
                          && equip_bp_truncates(ca.card_name, ca.draw_target)))
                    { return false; }
                    if (!fd_plan_committed && paid && m_lookahead_depth > 0) { arm_acq_deferred(ca.card_name); }
                    return true;
                };
                exec_cont_reveal_precast(extra);   // position-0 reveal outlets (apply_continuation_plan's twin)
                std::optional<LineUnpaidCostScope>  pe_luc;   // the continuation's own line (cont_line_armed twin)
                std::optional<LineOpensUnseenScope> pe_lou;
                std::optional<LineUnseenCarriedScope> pe_luk;
                std::optional<LineReducerCreditScope> pe_lrc;   // MTG_CONT_LINE_KEEP
                std::optional<LineSeqScope> pe_lsq;            // MTG_CONT_LINE_SEQ
                ExecBindContinuationLine(state, exec_line_invoker, extra.actions, pe_luc, pe_lou, pe_luk, pe_lrc, pe_lsq);
                for (int ci : pe_cont_order)
                {
                    if (extra.actions[ci].kind == Action::Kind::ActivateVial)
                    { deploy_via_vial(extra.actions[ci].card_name, extra.actions[ci].tutor_target.str()); resolve_now(); pe_unlock->Fire();
                      exec_cont_land_hook(pe_land, extra.actions[ci]); continue; }
                    if (extra.actions[ci].kind == Action::Kind::CastFromGraveyard)   // at its rank (GyCastRidesCastSequence)
                    { cast_gy_action(extra.actions[ci]); resolve_now(); pe_unlock->Fire();
                      exec_cont_land_hook(pe_land, extra.actions[ci]); continue; }
                    pe_cast(extra.actions[ci]);
                    pe_trunc = pe_truncates(extra.actions[ci]);
                    pe_unlock->Fire(); exec_cont_land_hook(pe_land, extra.actions[ci]);
                    if (pe_trunc) { break; }
                }
                for (const Action& ca : extra.actions)
                {
                    if (pe_trunc) { break; }
                    if (ca.kind == Action::Kind::CastFromHand && ca.sacrifice_land)
                    { pe_cast(ca); exec_cont_land_hook(pe_land, ca); pe_trunc = pe_truncates(ca); }
                }
                // ...and the continuation's LURRUS graveyard casts, after the hand and sac-land casts --
                // the rollout's apply_plan_actions order (its graveyard pass). Without this the scored
                // "sacrifice Martyr -> recast it from the graveyard -> sacrifice again" continuation was
                // realised with no recast (test/scenarios/martyr_lurrus_sac_recast_same_turn.json: a
                // proven T4 kill realised T5). Gated on the permission rider: a RETRACE cast in a site-9
                // continuation is still not realised here (a pre-existing gap, left byte-identical).
                for (std::size_t gi = 0; gi < extra.actions.size(); ++gi)
                {
                    if (pe_trunc) { break; }
                    const Action& ca = extra.actions[gi];
                    if (OrderHoldsGyCast(extra.actions, pe_cont_order, gi)) { continue; }   // cast at its rank above
                    if (ca.kind == Action::Kind::CastFromGraveyard && ca.gy_cast_source_id >= 0)
                    { cast_gy_action(ca); resolve_now(); exec_cont_land_hook(pe_land, ca); }
                }
                exec_cont_land_finish(pe_land);   // a positioned land whose watcher never came
                pe_unlock.reset();   // the cast section ends before the trailing activations
                pe_lsq.reset();      // MTG_CONT_LINE_SEQ
                pe_lrc.reset();      // MTG_CONT_LINE_KEEP: the rung's seed before the hold it follows
                pe_lou.reset();      // ...and with it the continuation's line
                pe_luc.reset();
                exec_continuation_trailing(extra, true);
            }
            if (!pe_searched || !s9_reopen || reopen >= kSite9ReopenCeiling || extra.actions.empty()
                || OpponentHasLost(state)
                || (s9_cyc && TurnSolver::Site9ChainRepeats(s9_chain, state))   // a state the chain was already at (rollout twin)
                || !(plan.bp_all || TurnSolver::BpChoiceAt(plan, bp_seen_exec) >= 0)   // targeted occurrences only (rollout twin; MTG_BP_DEV_SEQ's bp_pre too)
                || !TurnSolver::PostEntryActivationPending(state, s9_keys))
            { break; }
            s9_keys = TurnSolver::SnapshotActivatableAbilities(state);
        }
    }

    // THE REST OF THE GENERAL RULE, executor twin (MTG_BP_HAND_ENTRY, default OFF). Read the section
    // window captured at the top of this pass: did the hand gain a card that no arming class
    // accounted for? Same question, same point in the turn, as ApplyPlanDirect's twin -- after the
    // site-9 pass, before the Karoo play.
    //
    // ONLY the second-pass side effect, deliberately: `cast_draw_engine` is note_draw_engine's own
    // output, and at depth 0 -- the only depth where this is the live route -- the second pass IS
    // the re-solve. Full depth returns false from TakeTurn regardless, and its continuation arrives
    // through the committed script, so this must not (and does not) consume a breakpoint index.
    // Human play never auto-continues: the main-phase re-prompt is the human's own breakpoint.
    // THE NO-COMMIT FALLBACK of that route (NivMizzetCombo, 2026-10-17). At full depth the route's
    // continuation reaches the executor only through a COMMITTED line's recorded script; a plan from
    // the fallback lookahead (no committed line -- a fresh main 2, a stale line) carries none, and the
    // second pass is suppressed at depth > 0 (see the return below). So the rollout scored the plan
    // WITH the continuation the section breakpoint applies, and the executor realised it WITHOUT:
    // Niv-Mizzet, the Firemind tapped to draw a Lightning Bolt in a fallback main 2 never cast it
    // (test/scenarios/niv_firemind_tap_draw_cast_same_turn.json). Re-solve here instead, exactly as
    // the cast-armed classes' fallback (acq_pending, below) does: resolve_draw_breakpoint honours the
    // plan's searched continuation or re-solves with the searched engine. GENERAL (any activation or
    // trigger draw in a fallback main), not deck-gated -- measured as a play change.
    // THE EXTRA-DROP RE-ARM AFTER A CONTINUATION -- executor twin of the end of ApplyPlanDirect's deferred loop
    // (Maze's End F7). An end-of-main re-solve whose continuation PLAYED a land while another drop is still open
    // (Exploration) and another land is in hand leaves a new option, and the rollout re-arms site 10 for one more
    // pass there; the no-commit fallback re-solves the same way, as many passes as the rollout's loop allows.
    // exec_drops_at_section was reset at the re-solve's own entry (exec_section_reset), as the rollout's is at
    // its pass's breakpoint. Deck-constant gated inside LandDropNewlyOpen. (A committed line needs nothing here:
    // the rollout recorded each pass as its own segment and the catch-all below replays every ordinal.)
    auto exec_drop_rearm_loop = [&]()
    {
        // Under a Fastbond the cap does not bind (DropRearmUnbounded): the return below ends it once no land was
        // played or none is left, the rollout loop's twin.
        for (int pass = 0; pass < 4 || TurnSolver::DropRearmUnbounded(state); ++pass)
        {
            if (!BpHandEntryEnabled() || !BpDropRearmEnabled() || HumanPlayActive()
                || !TurnSolver::LandDropNewlyOpen(exec_drops_at_section, state, karoo_deferred)) { return; }
            rdb_site           = nullptr;              // armed by no cast: the section route
            rdb_hand           = exec_hand_at_section; // the hand as the pass opened
            rdb_site_activated = true;
            if (TurnSolver::BreakpointHandSnapshotWanted(state))
            {
                rdb_plan_casts.clear();
                for (const Action& pa : plan.actions)
                {
                    if (pa.kind != Action::Kind::CastFromHand) { continue; }
                    rdb_plan_casts.push_back(std::hash<std::string>{}(pa.card_name));
                }
            }
            resolve_draw_breakpoint(0);
        }
    };
    bool section_fallback = false;
    if (BpHandEntryEnabled() && !HumanPlayActive() && !cast_draw_engine
        && ((g_hand_entry_seq != exec_seq_at_section
             && TurnSolver::SectionHandGainedACard(exec_hand_at_section, state))
            // the library-top half, outside the sequence pre-filter (rollout twin: the same OR)
            || TurnSolver::TopLandNewlyPlayable(exec_top_at_section, state, karoo_deferred)
            || TopSpellNewlyPlayable(exec_spell_top_at_section, state)
            // ...and the graveyard-Equipment half (Forge Anew; rollout twin: the same OR)
            || TurnSolver::EquipmentReturnedFromGraveyard(exec_gyeq_at_section, state)
            // ...and the extra-drop half (Exploration; rollout twin: the same OR)
            || TurnSolver::LandDropNewlyOpen(exec_drops_at_section, state, karoo_deferred)))
    {
        cast_draw_engine = true;
        section_fallback = s_full_depth && m_lookahead_depth > 0
                        && !fd_plan_committed && !acq_pending && !staged_break;
    }
    if (section_fallback)
    {
        rdb_site           = nullptr;              // armed by no cast: the section route
        rdb_hand           = exec_hand_at_section; // the hand as the section opened (empty = all new)
        rdb_site_activated = true;                 // after the trailing pass, like site 8
        if (TurnSolver::BreakpointHandSnapshotWanted(state))
        {
            rdb_plan_casts.clear();
            for (const Action& pa : plan.actions)
            {
                if (pa.kind != Action::Kind::CastFromHand) { continue; }
                rdb_plan_casts.push_back(std::hash<std::string>{}(pa.card_name));
            }
        }
        resolve_draw_breakpoint(0);
        exec_drop_rearm_loop();
    }

    // Play the deferred Karoo bounce land now (mirror of ApplyPlanDirect): the main casts have
    // tapped the lands we needed, so BounceKarooLand returns a spent land at no tempo cost. Sits
    // after the cast loop (incl. any inline draw-engine breakpoint replay) and before the
    // catch-all breakpoint/dig replay below -- the same logical point as the rollout (which
    // plays it right after apply_plan_actions, before its deferred-cantrip re-solve). Taking the
    // drop here (lands_played==1) keeps a later breakpoint from playing a revealed land as it.
    // The searched land-after-ALL-casts drop (Plan::land_slot -1), or a position-k drop whose k-th
    // watcher cast never came -- lockstep with ApplyPlanDirect's deferred play: the casts above have
    // resolved, so a landfall permanent among them sees this land enter.
    if (karoo_deferred && land_after_deferred) { exec_play_deferred_land(); }
    // ...and the Karoo, if its searched position (exec_karoo_slot) did not already play it.
    if (karoo_deferred) { exec_play_deferred_karoo(); }

    // Commit-the-line: replay any recorded dig (Kind::DigDraw) the draw-engine breakpoint
    // above did not already replay. A flooded turn whose only action is digging for
    // Treasure Hunt casts no draw engine from plan.actions, so nothing triggered
    // replay_recorded -- replay the recorded script here so the realised turn performs the
    // exact cycles/sacrifices and dug-Treasure-Hunt line the search committed.
    // End-of-main catch-all: every recorded segment no main-level breakpoint trigger reached
    // (all of them when none fired -- the historical case -- else only the later ordinals).
    if (acq_pending && !staged_break && !fd_plan_committed)
    {
        acq_pending        = false;
        rdb_site           = acq_site;
        rdb_hand           = acq_hand;
        rdb_site_activated = false;   // a CAST-armed site
        if (TurnSolver::BreakpointHandSnapshotWanted(state))
        {
            rdb_plan_casts.clear();
            for (const Action& pa : plan.actions)
            {
                if (pa.kind != Action::Kind::CastFromHand) { continue; }
                rdb_plan_casts.push_back(std::hash<std::string>{}(pa.card_name));
            }
        }
        observed_deferred_dispatch = observed_native.has_value();
        resolve_draw_breakpoint(0);
        exec_drop_rearm_loop();
    }
    if (!staged_break && fd_plan_committed && !plan.breakpoint_actions.empty())
    {
        // Each ordinal is a separate applied continuation. Combining the remaining
        // records derives payer traits from later sections and delays earlier acts.
        // Reuse the normal trigger path, including empty ordinals between sections.
        int last_ord = rec_seg_next - 1;
        for (const Action& r : plan.breakpoint_actions)
        { last_ord = std::max(last_ord, r.rec_bp_ord); }
        while (rec_seg_next <= last_ord) { replay_segment(); }
        bp_replayed = true;
    }

    // Grove of the Burnwillows drip: once a Remedy is live, tap any still-untapped Grove for its
    // free 1-damage ping even with nothing to cast. Unconditional (NOT under fd_plan_committed) and
    // once per turn, matching ApplyPlanDirect's call so the realised game stays in lockstep with the
    // searched/committed line. After the cast loop so a spell that needed Grove's mana tapped it
    // first. Inert without a Remedy active + an untapped tap_opponent_lifegain land (every deck but
    // Anti-Lifegain).
    // The plan's searched sweep choice (Plan::sweep_choice) -- lockstep with ApplyPlanDirect's pin.
    // After a searched breakpoint re-solve these end-of-main values are the RE-SOLVE's (rs_last): its
    // candidates were scored with their own sweep / Land's Edge count, installed unconditionally (-1 =
    // the rule) by ApplyPlanDirect's scopes, so the committed plan's values no longer describe the line.
    const TurnSolver::Plan& eom = rs_last ? *rs_last : plan;
    // The scored-combat pin describes the COMMITTED plan's apply under the whole script. A breakpoint re-solve
    // replaced the plan, and an abandoned script handed the rest of the payments back to the engine: either way
    // the board reaching combat is no longer the scripted twin of the scored one, so the heuristic declares.
    if (!m_script_atk_pin.empty() && (rs_last || !_real_pay || _real_pay->h.abandoned))
    {
        static const bool s_rpat = EnvOn("MTG_REAL_PAY_ATK_TRACE");
        if (s_rpat) { std::fprintf(stderr, "[rp-atk] T%d pin dropped (resolve=%d abandoned=%d)\n", state.turn_number,
                                   rs_last ? 1 : 0, (_real_pay && _real_pay->h.abandoned) ? 1 : 0); }
        m_script_atk_pin.clear();
    }
    {
        ScriptedSweep _ssw_exec(eom.sweep_choice);
        m_le_fire_pin = eom.le_fire_choice;   // Land's Edge fires after TakeTurn returns
        if (is_pre_combat_main) { TapDripLandsIfUseful(state, state.active_player_index); }
        // Prevent Damage pain sweep -- lockstep twin of ApplyPlanDirect's (armed only).
        if (is_pre_combat_main) { TapPainSourcesIfUseful(state, state.active_player_index); }
    }
    // MTG_M2_YIELD_STATS: is every post-apply pin the last re-solve carried actually in force here, the
    // point the executor hands over to combat / cleanup / the next turn? (Diagnostic; no play effect.)
    if (rs_last) { execgreedy::RecordReSolveRealized(state, *rs_last, plan, m_discard_choice_pin, m_vial_choice_pin,
                                                     m_atk_release_pin, m_le_fire_pin,
                                                     is_pre_combat_main && !fd_plan_committed); }

    // SAME-MAIN GO-OFF: the realised-game half of ApplyPlanDirect's matching call (lockstep --
    // the search scored this plan WITH the go-off, so the executor must realise it too). Same
    // skip when the plan carried an explicit blink action; human play is excluded inside.
    {
        bool had_blink = false;
        for (const Action& pa : plan.actions)
        { if (pa.kind == Action::Kind::ActivateBlink) { had_blink = true; break; } }
        if (!had_blink) { EdfAutoGoOffAfterCasts(state, state.active_player_index); }
    }

    // Reactive dig only on the non-committed paths (depth 0, or the develop-when-stuck fallback
    // that carries no recorded script); committed turns already replayed their recorded digs
    // above, so running it again would dig a second, off-line time. MAIN 1 ONLY -- deliberately
    // NOT widened with ApplyPlanDirect's dig loop (D7, purge step 14): a searched main-2 dig is
    // recorded in its plan and REPLAYED, while a main 2 the committed line left empty reaches here
    // uncommitted and a heuristic dig would realise a cycle the search never modelled (fluctuator
    // d3 s1001 gi87: a T3 main-2 Canyon Slough cycle spent a Drannith Stinger ping the T4 kill
    // needed, T4 -> T5 at every budget).
    // ...and a searched CYCLE SEED (the plan's own cycle action, Unpredictable Cyclone phase 3) is realised
    // here in EITHER main: it is the line's choice, not a heuristic dig, so the main-1-only rule does not
    // apply to it (in main 2 the reactive loop itself still never runs: dig_choice 0 there).
    const Action* eom_seed = CycleSeedOf(eom.actions);
    if ((is_pre_combat_main || eom_seed != nullptr) && !fd_plan_committed)
    {
        // A drawn land played as the drop (depth 0, DigUsesDrawnLandDrop): re-solve with its mana.
        // The dig pin: the last searched re-solve's when there was one (its candidates ran their own dig
        // loop under their own dig_choice), else the plan's.
        if (UseSurplusLandAbilities(state, resolve_stack, is_pre_combat_main ? eom.dig_choice : 0, eom_seed))
        { cast_draw_engine = true; }
    }
    // (AnimateLandsShared / ActivateTapTokensShared deleted 2026-09-30: Mutavault and the token
    // taps are searched plan actions, realised in exec_trailing_activations below.)

    // Restore any unplayed staged cards back to staged_cards (see ReturnStagedFromHand).
    ReturnStagedFromHand(state);

    // Commit-the-line (full-depth) handles the draw breakpoint INLINE (replay_recorded
    // for a committed plan, resolve_draw_breakpoint for the fallback), so it must NOT
    // request the legacy second TakeTurn pass -- that pass would wrongly consume the
    // NEXT committed phase during this same turn (the desync that left TH's predicted
    // Treasure Hunt + Land's Edge win unrealised). Only the legacy path uses it.
    // Only the full-depth SEARCH (depth>0) handles the draw breakpoint inline; at
    // depth 0 there is no search, so we must still request the legacy second pass or
    // the draw engine never gets cast (TH d0 collapses). Gate the suppression on a
    // live search.
    if (replan_after_drop()) { return true; }   // MTG_EXEC_DROP_REPLAN: see the lambda
    return (s_full_depth && m_lookahead_depth > 0) ? false : cast_draw_engine;
}
catch (const HumanMainPriorityBoundary& pending)
{
    m_committed_line.clear();
    if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    if (pending.requested_suffix)
    {
        // A real subdecision can expose a priority boundary absent from the
        // quiet preview. Make that interrupted suffix visible; never replay it
        // after responses against a changed state.
        EmitPlayEvent(state.turn_number,"cast_order",
            "The remaining queued steps are paused for priority; queue them again from the resulting state.");
    }
    if (pending.cast && !CastMainSpell(state,*pending.cast,is_pre_combat_main))
    { throw std::logic_error("unavailable human main cast at priority boundary"); }
    if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    GameEngine game(*this); game.SetLogger(m_logger);
    game.CheckPriorityStateBasedActions(state);
    if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    if (!RunUpkeepResponses(state,game,false))
    { throw std::logic_error("uncovered human main priority decision"); }
    if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    return TakeTurn(state,is_pre_combat_main,resolve_stack);
}
catch (const MainPreparationRestart& restart)
{
    // Old pins/holds have unwound. Own the current choice, not a forecast suffix
    // after private reveals. Use the REAL AI/logger for this real cast/ability.
    m_committed_line.clear();
    if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    if (!restart.menu_changed)
    {
        if (!restart.script || restart.script->choices.empty())
        { throw std::logic_error("empty current main preparation"); }
        // Rebind the owned current payload after the old plan scopes unwind.
        // Its ordinal belongs to that forecast menu; all semantic fields must
        // still match a freshly offered actual choice.
        const auto menu = CollectUpkeepResponses(state, restart.script->control);
        const auto found = std::find_if(menu.begin(), menu.end(), [&](const auto& candidate)
        {
            auto comparable = restart.script->choices.front();
            comparable.menu_rank = candidate.menu_rank;
            return comparable == candidate;
        });
        if (found == menu.end())
        { throw std::logic_error("unavailable current main preparation choice"); }
        UpkeepResponseScript one{{*found}};
        one.control = restart.script->control;
        GameEngine game(*this); game.SetLogger(m_logger);
        if (ApplyUpkeepResponsePrefix(state, game, one) == UpkeepResponseResult::Invalid)
        { throw std::logic_error("invalid current main preparation choice"); }
        if (SelfHasLost(state) || OpponentHasLost(state)) { return false; }
    }
    return TakeTurn(state, is_pre_combat_main, resolve_stack);
}

// ---- Land drop ----

// Play a specific named land from hand. Mirrors TryPlayLand's per-card logic;
// used by the land search in TakeTurn to apply the chosen candidate.
bool AIEngine::TryPlaySpecificLand(GameState& state, const std::string& name,
                                   const std::string& fetch_target, const std::string& land_face,
                                   int rad_mode, bool from_top, int exile_number)
{
    Player& ap = state.ActivePlayer();
    if (exile_number < 0) { return false; }
    if (ap.lands_played_this_turn >= ap.LandDropsAvailable()) { return false; }
    // THE LIBRARY TOP (Courser of Kruphix; Plan::land_from_top) -- lockstep twin of the rollout's
    // PlayLandByName from_top branch: the top must be a playable land of exactly this name, and a
    // mismatch plays NOTHING (never a hand copy instead -- that silent swap is how the two worlds
    // would come to hold different lands, the auras-gi20 class). Same options as the hand drop below.
    if (exile_number > 0)
    {
        if (from_top) { return false; }
        const auto found = std::find_if(state.exile.begin(), state.exile.end(),
            [=](const Card& card) { return card.m_number == exile_number && card.m_name == name; });
        if (found == state.exile.end()) { return false; }
        const auto* definition = CardDatabase::Instance().LookupCached(*found);
        if (!PlayableAsLand(definition)) { return false; }
        LandPlayOptions o;
        o.fetch_target = fetch_target;
        o.land_face = land_face;
        o.rad_mode = rad_mode;
        o.label_look_source = true;
        o.record_touch = true;
        o.logger = m_logger;
        return PlayLandFromExile(state, exile_number, *definition, o);
    }

    if (from_top)
    {
        if (PlayableTopLandNumber(state) == 0 || ap.library.front().m_name != name) { return false; }
        const CardDefinition* tdef = CardDatabase::Instance().LookupCached(ap.library.front());
        if (tdef == nullptr) { return false; }
        LandPlayOptions o;
        o.fetch_target         = fetch_target;
        o.land_face            = land_face;
        o.label_look_source    = true;
        o.record_touch         = true;
        o.rad_mode             = rad_mode;
        o.logger               = m_logger;
        return PlayLandFromLibraryTop(state, *tdef, o);
    }
    // Prefer an exiled/STAGED copy of `name` (Light Up the Stage -- it expires; a permanent hand copy
    // keeps), mirroring the rollout's PlayLandByName so the committed line replays EXACTLY. Without
    // this the executor played the first hand match (a drawn copy) and let the staged copy lapse,
    // desyncing from the search's committed line -- the burn fd-diverge (the T4 double-Shard-Volley
    // needs the staged Mountain spent on T3 so the drawn Mountain is free for T4). Byte-identical when
    // no staged copy of `name` is in hand.
    auto pick = ap.hand.end();
    for (auto it = ap.hand.begin(); it != ap.hand.end(); ++it)
    {
        if (it->m_name != name) { continue; }
        if (it->m_impulse_no_land) { continue; }   // Apex-exiled land: castable only as a SPELL, never played
        auto d = CardDatabase::Instance().Lookup(it->m_name);
        if (!PlayableAsLand(d)) { continue; }      // land, or spell//land back face
        if (pick == ap.hand.end()) { pick = it; }
        if (it->m_is_staged) { pick = it; break; }
    }
    if (pick != ap.hand.end())
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(pick->m_name);
        LandPlayOptions o;
        o.fetch_target       = fetch_target;
        o.land_face          = land_face;
        o.label_look_source  = true;    // executor labels the reveal log with the land's name
        o.record_touch       = true;
        o.rad_mode           = rad_mode;   // the SEARCH's rad choice, so the drop realises the plan
        // Deliberately NOT setting honor_entry_chooser: that flag governs the older shock/reveal
        // entry chooser, which the executor's real drop has never consulted (a disclosed gap on that
        // axis), and switching it on here would silently change that behaviour too. The rad chooser
        // is gated on its own pointer instead, so human play gets the rad question without dragging
        // an unrelated axis along.
        o.logger             = m_logger;
        return PlayLandFromHand(state, static_cast<std::size_t>(pick - ap.hand.begin()), *def, o);
    }
    return false;
}

// Land-priority knobs (MTG_LEGACY_STATIC_TAPPED / MTG_LAND_CLOSING_WINDOW): shared readers in
// EngineFlags.h -- TurnSolver's greedy_land_name mirrors these passes and must read the same flags.

// Maze's End P5d: the greedy drop leaving `hold` open drops (DecisionProvider::GreedyLandDropsHeld), one land at a
// time. Lockstep twin of the playout's SimulateLandPlayHeld.
static thread_local bool t_try_land_one_flag = false;   // set: TryPlayLand plays ONE land (no Exploration loop)
bool AIEngine::TryPlayLandKeeping(GameState& state, int hold)
{
    if (hold <= 0) { return TryPlayLand(state); }
    bool any = false;
    for (int guard = 0; guard < 9; ++guard)
    {
        const Player& lp = state.ActivePlayer();
        if (lp.LandDropsAvailable() - lp.lands_played_this_turn <= hold) { break; }
        t_try_land_one_flag = true;
        const bool played = TryPlayLand(state);
        t_try_land_one_flag = false;
        if (!played) { break; }
        any = true;
        if (!state.deck_has_static_land_drops) { break; }
    }
    return any;
}

// EXPLORATION (Maze's End I3): the greedy drop takes EVERY open drop (lockstep twin of the rollout's
// SimulateLandPlay wrapper). Deck-gated: one bool test for every other deck.
static thread_local bool t_try_land_one = false;
bool AIEngine::TryPlayLand(GameState& state)
{
    if (state.deck_has_static_land_drops && !t_try_land_one && !t_try_land_one_flag)
    {
        t_try_land_one = true;
        const bool any = TryPlayLand(state);
        // Bounded by the drops themselves (Blood Sun step 4: was `guard < 8`, which capped a Fastbond turn at nine
        // lands): every pass plays one land card out of hand / off the top, so the loop also ends when they run
        // out. Identical for every deck with fewer than ten drops.
        for (int guard = 0; any && guard < state.ActivePlayer().LandDropsAvailable(); ++guard)
        {
            const Player& lp = state.ActivePlayer();
            if (lp.lands_played_this_turn >= lp.LandDropsAvailable() || !TryPlayLand(state)) { break; }
        }
        t_try_land_one = false;
        return any;
    }
    Player& ap = state.ActivePlayer();
    if (ap.lands_played_this_turn >= ap.LandDropsAvailable()) { return false; }
    // FASTBOND (Blood Sun step 4, USER D1: "the deck should not fastbond so much that it loses"): with own death live
    // a land whose land-play damage takes our life to 0 loses the game, so it is never played -- a sound dominance
    // (a loss is the worst outcome). False for every deck without own death or a land-play damage source.
    if (LandPlayWouldKill(state, state.active_player_index)) { return false; }

    auto play_land_iter = [&](std::vector<Card>::iterator it, const CardDefinition& def) -> bool
    {
        LandPlayOptions o;
        o.label_look_source = true;
        // Forbidden Orchard creates a Spirit only when tapped for mana, including a
        // deliberate searched tap for the token; playing the land itself does not.
        o.record_touch      = true;
        o.logger            = m_logger;
        return PlayLandFromHand(state, static_cast<std::size_t>(it - ap.hand.begin()), def, o);
    };

    // The RANKER lives in LandPlay.cpp (GreedyLandChoiceIndex) so the search's plan-ordering
    // tiebreak predicts exactly what this plays -- the two had silently drifted apart.
    // GreedyLandChoice is that ranker over BOTH sources (Courser of Kruphix: the library top is one
    // more candidate in the same passes); with no playable top it is GreedyLandChoiceIndex exactly.
    // The depth-0 runner is a PERMITTED greedy site (no search window), and without the top here a d0
    // game -- and every rollout that mirrors it -- would never use Courser at all.
    const GreedyLandPick gp = GreedyLandChoice(state);
    if (gp.exile_number > 0)
    {
        const auto found = std::find_if(state.exile.begin(), state.exile.end(),
            [&](const Card& card) { return card.m_number == gp.exile_number; });
        return found != state.exile.end()
            && TryPlaySpecificLand(state, found->m_name, "", "", -1, false, gp.exile_number);
    }
    if (gp.from_top)
    {
        const CardDefinition* tdef = CardDatabase::Instance().LookupCached(ap.library.front());
        if (!tdef) { return false; }
        LandPlayOptions o;
        o.label_look_source    = true;
        o.record_touch         = true;
        o.logger               = m_logger;
        return PlayLandFromLibraryTop(state, *tdef, o);
    }
    const int pick = gp.hand_index;
    if (pick < 0) { return false; }
    auto it = ap.hand.begin() + pick;
    const CardDefinition* def = CardDatabase::Instance().Lookup(it->m_name);
    if (!def) { return false; }
    return play_land_iter(it, *def);
}


// ---- Surplus land card-draw abilities (cycling, sacrifice-to-draw) ----

bool AIEngine::UseSurplusLandAbilities(GameState& state,
                                       const std::function<void(GameState&)>& resolve_stack,
                                       int dig_choice, const Action* cycle_seed)
{
    Player& ap = state.ActivePlayer();
    bool dug_a_land = false;   // the drawn-land drop below (DigUsesDrawnLandDrop)
    if (!state.stack.empty()) { return false; }   // let pending spells resolve first
    // THE PLAN'S SEARCHED CYCLE (a cycle seed, CollectActions) on this uncommitted path: the line the search
    // scored cycles that card first, with its pins. A provider that searches its cycles then stops here --
    // its next cycle was a decision the uncommitted path has no searched answer for, and the reactive gate
    // below is its PLAYOUT policy, not an in-window choice (the rollout's legacy_dig_ok) -- and asks for the
    // second pass, which re-solves the main with what the cycle brought.
    if (cycle_seed != nullptr)
    {
        const DigOutcome o = PerformDigFull(state, cycle_seed->card_name, false, cycle_seed->devour_count,
                                            cycle_seed->ponder_keep, resolve_stack, cycle_seed->seed_pay_split);
        // A failed searched pin means this plan performed NO cycle. It must not fall through
        // to SelectDigSource and cycle a different card (the rollout disables that loop too).
        if (ResolveProvider(state).CyclesAreSearched()) { return o != DigOutcome::Failed; }
        if (o == DigOutcome::DrewLand) { dug_a_land = true; }
    }
    // THE SEARCHED CHOICE, REALISED (MTG_DIG_SEARCHED_CHOICE, default ON). This path runs only when the
    // turn carries no recorded script (d0, or the develop-when-stuck fallback), and there the plan's
    // dig_choice is all that says which world the search scored: ApplyPlanDirect suppresses the loop at
    // 0, digs while affordable at 1, and runs the gate at 2. Before the lever
    // this function re-decided by heuristic whatever the plan said -- an opt-in deck whose search chose
    // "no dig" still dug here. =0 restores the heuristic-only reactive dig (the d0 plan is -1 either way).
    const bool honour = DigSearchedChoiceOn();
    if (honour && dig_choice == 0) { return false; }
    if (!ResolveProvider(state).HasAnyDigSource(state)) { return false; }
    const bool dig_while_affordable = honour && dig_choice == 1;

    // Reactive "dig when stuck" used on the depth-0 / develop-when-stuck paths (full-depth
    // committed turns replay the search's recorded digs instead). Dig THROUGH lands toward
    // the first nonland (Treasure Hunt), exactly like the search rollout's loop, so the
    // decision (which source, how far) matches; the difference is only that this path does
    // not re-solve to cast a dug Treasure Hunt the same turn (it is cast next turn). The
    // gate (ShouldConsiderDig) keeps digging with Land's Edge in hand/play -- we still need
    // Treasure Hunt to refill ammo -- and stops only when a draw engine is already in hand,
    // a retrace engine sits in the yard, or Land's Edge is already lethal from the hand.
    // DigChain: same two provider-owned stopping conditions as the rollout loop, kept in lockstep.
    const bool dig_chain_open = DecisionUnpruned(UnprunedGate::DigChain);
    const int  dig_cap        = dig_chain_open ? std::numeric_limits<int>::max()
                                               : ResolveProvider(state).MaxDigsPerTurn();
    const bool dig_continue   = dig_chain_open
                                    || ResolveProvider(state).DigContinueAfterResolve();
    int guard = 0;
    while (guard++ < dig_cap
           && (dig_while_affordable || ResolveProvider(state).ShouldConsiderDig(state))
           && !ap.library.empty())
    {
        ManaPool avail = AvailableManaPool(state);
        bool is_sac = false;
        std::string src = ResolveProvider(state).SelectDigSource(state, avail, is_sac);
        if (src.empty()) { break; }
        // PerformDig returns whether the drawn card was a land; on a nonland (action found)
        // we stop digging. A false-ish "could not perform" also returns false -> stop.
        //
        // Those two falses mean opposite things, and only continuing past the first makes that
        // distinction load-bearing: `cards_drawn_this_turn` moves iff a dig actually happened, so
        // "could not perform" still breaks unconditionally (else an unaffordable/absent source
        // would spin forever) while "drew a nonland" is the one the provider may continue past.
        // The tri-state (hazard R1): a REPLACED cycle (Unpredictable Cyclone) draws nothing, so the old
        // "cards_drawn_this_turn moved" test would read it as "no dig" and end the chain; and a free cast it
        // made is resolved inside (resolve_stack) before the chain goes on.
        const DigOutcome o   = PerformDigFull(state, src, is_sac, -1, kCycFcDefault, resolve_stack);
        if (o == DigOutcome::Failed) { break; }   // dig did not happen
        const bool drew_land = o == DigOutcome::DrewLand;
        if (drew_land) { dug_a_land = true; }
        // The rebuy deployment (Fluctuator: cycle Stinger -> Unearth). This reactive path runs
        // AFTER the turn's cast loop, so a reanimation the dig just made live would otherwise sit
        // uncast while the loop cycles the library away pingless -- at depth 0 that turned wins
        // into deck-out losses the moment ShouldConsiderDig learned to keep the chain alive for
        // this line (smoke 2026-09-05: three 5/6 -> loss games). Same provider gate as the
        // rollout's land-draw re-solve, so the two worlds deploy at the same moment.
        if (ResolveProvider(state).DigResolveEvenOnLand(state))
        {
            for (Card& c : ap.hand)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (!d || d->params.reanimate_creature_max_mv <= 0) { continue; }
                ManaPool avail = AvailableManaPool(state);
                if (!avail.CanPay(d->card.m_mana_cost)) { continue; }
                CastSpellFromHand(state, c, avail);
                // CastSpellFromHand only PUSHES the spell; without draining the stack the
                // reanimated Stinger arrives after this loop's remaining cycles -- every one
                // of them pingless (smoke d0 gi773/852: the whole library burned for zero).
                if (resolve_stack) { resolve_stack(state); }
                break;   // the hand iterator is invalid after a cast; one deploy per dig anyway
            }
        }
        if (!drew_land && !dig_continue)              { break; }   // legacy: action found -> stop
    }
    // THE DRAWN LAND AS THE DROP, the depth-0 runner's half of DigUsesDrawnLandDrop (USER 2026-10-14:
    // "We should be able to consider it whether this is in a go-off heuristic or actual search"). A
    // uses_second_main=no deck never runs a post-combat main, so a drop this chain did not spend is
    // LOST for the turn (MTG_LANDDRAW_CENSUS: every d0 turn that drew a land with the drop open ended
    // with the drop unused). The search's twin is ApplyPlanDirect's searched chain-end re-solve; the
    // d0 runner is greedy by design, so it plays the shared ranker's land -- the same greedy drop it
    // made at the start of this main -- and asks for the second pass, which re-solves the main with
    // that land's mana (a drawn Stinger it now pays for), the LandDropAfterDrawEngine replay's shape.
    // Depth 0 only: at depth > 0 the search owns every land decision. The hold-fuel land-drop rule
    // ("Don't play any fuel once you are going off") still holds it, exactly as at the main's start.
    // MTG_DIG_DRAWN_LAND_D0 -- DEFAULT OFF, MEASURED WORSE (round 2, 60,000 paired d0 games: +54 /
    // +39 net against the order alone): the greedy plays EVERY such land, and on this deck a land in
    // hand is also next turn's cycle ("often you don't even want to play the third land, because it
    // costs a cycling card"). The searched chain-end re-solve weighs exactly that trade; the d0 runner
    // cannot, so it keeps the 16dfb7e4 behaviour. =1 for the A/B.
    static const bool s_d0_drop = EnvOn("MTG_DIG_DRAWN_LAND_D0");   // DEFAULT OFF; =1 enables
    if (heurarm::Flag(heurarm::DIG_DRAWN_LAND_D0, s_d0_drop)
        && m_lookahead_depth == 0 && dug_a_land && state.stack.empty()
        && ResolveProvider(state).DigUsesDrawnLandDrop(state)
        && ap.lands_played_this_turn < ap.LandDropsAvailable()
        && !(GreedyHoldLandEnabled()
             && ResolveProvider(state).HoldFuelWhileComboing(state, state.active_player_index)))
    {
        return TryPlayLand(state);
    }
    return false;
}

bool AIEngine::PerformDig(GameState& state, const std::string& source, bool is_sacrifice)
{
    return PerformDigFull(state, source, is_sacrifice, -1, kCycFcDefault, {}) == DigOutcome::DrewLand;
}

AIEngine::DigOutcome AIEngine::PerformDigFull(GameState& state, const std::string& source, bool is_sacrifice,
                                              int scry_pin, int fc_pin,
                                              const std::function<void(GameState&)>& resolve_stack,
                                              std::int32_t pay_split)
{
    Player& ap = state.ActivePlayer();
    const CardDefinition* sd = CardDatabase::Instance().Lookup(source);
    if (!sd) { return DigOutcome::Failed; }
    std::optional<CycleSeedResolvedScope> _cycle_resolved;

    if (is_sacrifice)
    {
        if (!sd->params.sacrifice_draw_cost.has_value()) { return DigOutcome::Failed; }
        int idx = -1;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& p = state.battlefield[i];
            if (p.controller_index == state.active_player_index
                && !p.tapped && p.card.m_name == source
                && !LandTypeChangedToIsland(state, p)) { idx = i; break; }
        }
        if (idx < 0) { return DigOutcome::Failed; }
        ManaPool avail = AvailableManaPool(state);
        const int src_num = state.battlefield[idx].card.m_number;
        state.battlefield[idx].tapped = true;  // {T}; tap before paying so it isn't its own source
        bool dig_paid = false;
        {
            // MTG_DIG_FLOAT_HAND_DEMAND: the continuation's visible demand (lockstep: TurnSolver's dig loop).
            const DigContDemandScope _dcd(state);
            dig_paid = TapForCost(state, sd->params.sacrifice_draw_cost.value(), avail, false);
        }
        if (!dig_paid)
        {
            state.battlefield[idx].tapped = false;
            return DigOutcome::Failed;
        }
        // RE-FOUND after the payment: a payment that cracks a Treasure (or eats a body) ERASES a permanent,
        // so an index taken before it can point past the source -- Pirates s30049175 T4 sacrificed Daring
        // Buccaneer and left the tapped Fiery Islet in play (Treasure #34 sat ahead of the Islet).
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        { if (state.battlefield[i].card.m_number == src_num) { idx = i; break; } }
        if (m_logger) { m_logger->LogDiscard(state.battlefield[idx].card.m_number, source); }
        const PendingDeathDamage pending_death{state.battlefield[idx].controller_index,
                                                 DeathTriggerDamageLki(state.battlefield[idx])};
        if (!UnearthExileInstead(state, static_cast<std::size_t>(idx), "sacrificed to draw"))
        {
            state.players[state.battlefield[idx].owner_index].graveyard.push_back(RevealedCard(state.battlefield[idx].card));
            state.battlefield.erase(state.battlefield.begin() + idx);
            ResolvePendingDeathDamage(state, pending_death.controller, pending_death.head);
        }
    }
    else
    {
        if (!sd->params.cycling_cost.has_value()) { return DigOutcome::Failed; }
        // P1/P2 -- the real payment on the Fluctuator-reduced cost, plus the LIFE half (Street Wraith;
        // CyclingLifePayable / PayCyclingLife, SpellEffects.h). NO ManaPool::CanPay pre-probe: the payer
        // itself decides (it leaves the state unchanged on failure), exactly as the rollout's seeded chain,
        // its dig loop (P4) and human play (P3) do with TapForCostDirect. The pool books a filter land
        // (Cascade Bluffs) only as its own taps, so the probe refused a cycle the payer makes by feeding the
        // filter from floating mana -- Seething Song's RRRRR into "{U/R}, {T}: Add {U}{U}" for Curator of
        // Mysteries' {U} (fd-diverge s93143 gi143: the rollout cycled, the executor did not, a proven
        // turn-7 kill lost; test_cyclone_stage5.cpp).
        const ManaCost cyc_cost = EffectiveCyclingCostFor(state, *sd);
        if (!CyclingLifePayable(state, state.active_player_index, *sd)) { return DigOutcome::Failed; }
        ManaPool avail = AvailableManaPool(state);
        std::vector<Card>::iterator it = std::find_if(ap.hand.begin(), ap.hand.end(),
            [&source](const Card& c) { return c.m_name == source; });
        if (it == ap.hand.end()) { return DigOutcome::Failed; }
        {
            const CycleSeedPayScope _csp;   // lockstep with the rollout's cycle_chain_step (PlanTraits::cycle_seed_pips)
            // THE PAYMENT SPLIT (ledger Q61): the seed's searched split, lockstep with cycle_chain_step. 0 -> no hold.
            const SeedPaySplitScope _sps(state, state.active_player_index, pay_split);
            if (!_sps.Valid()) { return DigOutcome::Failed; }
            if (!TapForCost(state, cyc_cost, avail, false)) { return DigOutcome::Failed; }
        }
        // TapForCost may have moved the hand (a payment that mutates zones): re-find the copy.
        it = std::find_if(ap.hand.begin(), ap.hand.end(), [&source](const Card& c) { return c.m_name == source; });
        if (it == ap.hand.end()) { return DigOutcome::Failed; }
        _cycle_resolved.emplace(*sd);   // paid seed stays released through the draw/free cast
        PayCyclingLife(state, state.active_player_index, *sd);
        if (m_logger) { m_logger->LogDiscard(it->m_number, it->m_name); }
        {   // THE SHARED DISCARD HOOK (Vampires A1): cycling's "discard this" is a COST, so a madness
            // trigger would resolve before the draw (the pool's cycling cards are lands: uniformity).
            std::vector<MadnessPending> mq;
            const CycleDiscardScope _cds;   // the cycle fires Curator's trigger itself (below)
            DiscardCardFromHand(state, state.active_player_index, static_cast<int>(it - ap.hand.begin()),
                                &mq, source);
            ResolvePendingMadness(state, mq, MadnessWindowNow(state), MadnessPin{}, source);
        }
        // Curator of Mysteries' triggers resolve BEFORE the cycling draw, with the line's searched pin
        // (lockstep with the rollout's seeded chain / dig loop). 0 triggers for every deck without one.
        ResolveDiscardScryTriggers(state, state.active_player_index,
                                   DiscardScryTriggers(state, state.active_player_index), scry_pin);
        // D1 -- the executor's cycle site: Hollow One's counter + Drannith Stinger's trigger.
        OnCardCycled(state, state.active_player_index, sd->params.cycling_mill_opponent);
        if (ResolveTypecycling(state, state.active_player_index, *sd))
        { return DigOutcome::DrewLand; }
        // UNPREDICTABLE CYCLONE: the draw is REPLACED (lockstep with TurnSolver's cyclone_replaced_draw:
        // walk -> cast the hit -> bottom the rest in a random order -> the Remand). The human never reaches
        // this site (human play applies through TurnSolver), so there is no chooser here.
        if (const CardDefinition* rep = CycleDrawReplacer(state, state.active_player_index, *sd))
        {
            const int me = state.active_player_index;
            CycleWalk w;
            WalkExileUntilSharedType(state, me, CycleWalkTypeMask(sd->card), w);
            const CardDefinition* hd = w.have ? CardDatabase::Instance().LookupCached(w.hit) : nullptr;
            const bool castable = w.have && CycleHitCastable(state, me, hd);
            const CardDefinition* rm =
                castable ? CycleFreeCastRemand(state, me, *hd, AvailableManaPool(state)) : nullptr;
            const CardDefinition* rm_b = nullptr;   // Remand-on-Remand: A = rm_a on the hit, B = rm_b on A
            const CardDefinition* rm_a = castable && fc_pin == kCycFcTakeRemandChain
                ? CycleFreeCastRemandChain(state, me, AvailableManaPool(state), &rm_b) : nullptr;
            const int fc = castable ? ResolveCycleFreeCastChoice(state, me, *hd, true, fc_pin, rm, rm_a) : kCycFcDecline;
            EmitCycloneWalk(state, *rep, *sd, w, fc != kCycFcDecline);
            const Card hit = w.hit;   // the copy PushFreeCast puts on the stack (the Remand's target)
            bool cast = false;
            if (fc != kCycFcDecline) { cast = EffectHandler::PushFreeCast(state, hit, me); }
            if (cast)
            {
                if (m_logger) { m_logger->LogCastSpell(hit.m_number, hit.m_name, "free (" + rep->card.m_name.str() + ")"); }
            }
            else if (w.have) { w.rest.push_back(std::move(w.hit)); }
            BottomInRandomOrder(state, me, std::move(w.rest));
            // TAKE-AND-REMAND: with priority after the cycling ability has resolved, the Remand is cast on the
            // hit (its only target); the passive opponent passes, so it resolves now -- the hit to hand (unless
            // it can't be countered: then it stays on the stack and resolves after), and a card. Lockstep with
            // apply_one's free_remand rider (CastAndResolveRemand is the shared resolution).
            if (cast && fc == kCycFcTakeRemand && rm != nullptr)
            {
                ManaPool pool = AvailableManaPool(state);
                const ManaCost rc = EffectiveSpellCost(*rm, state, 1);
                if (TapForCost(state, rc, pool, /*for_creature=*/false))
                {
                    const bool countered = !hd->params.cant_be_countered;
                    if (countered)
                    {
                        for (auto sit = state.stack.end(); sit != state.stack.begin(); )
                        {
                            --sit;
                            if (sit->type == StackEntry::EntryType::Spell && !sit->is_copy
                                && sit->source.m_number == hit.m_number)
                            { state.stack.erase(sit); break; }
                        }
                    }
                    Card remand_card;
                    const std::size_t before_draw =
                        CastAndResolveRemand(state, me, *rm, m_exec_post_combat, countered, hit, &remand_card);
                    if (m_logger)
                    {
                        m_logger->LogCastSpell(remand_card.m_number, remand_card.m_name,
                                               rc.ToString() + " (target: " + hit.m_name.str()
                                               + (countered ? ", countered to hand)" : ", can't be countered)"));
                        const Player& cp = state.players[me];
                        for (std::size_t hi = before_draw; hi < cp.hand.size(); ++hi)
                        { m_logger->LogDraw(cp.hand[hi].m_number, cp.hand[hi].m_name); }
                    }
                }
            }
            // TAKE + REMAND-ON-REMAND: A is cast on the hit, B on A; B resolves (A to hand, B draws) and the
            // hit -- never countered -- resolves normally below. Both Remands are paid now. Lockstep with
            // apply_one's free_remand chain rider (CastAndResolveRemandChain is the shared resolution).
            if (cast && fc == kCycFcTakeRemandChain && rm_a != nullptr && rm_b != nullptr)
            {
                ManaPool pool = AvailableManaPool(state);
                ManaCost rc = EffectiveSpellCost(*rm_a, state, 1);
                AddManaCost(rc, EffectiveSpellCost(*rm_b, state, 1));
                if (TapForCost(state, rc, pool, /*for_creature=*/false))
                {
                    Card a_card, b_card;
                    const std::size_t before_draw =
                        CastAndResolveRemandChain(state, me, *rm_a, *rm_b, m_exec_post_combat, &a_card, &b_card);
                    if (m_logger)
                    {
                        m_logger->LogCastSpell(a_card.m_number, a_card.m_name,
                                               EffectiveSpellCost(*rm_a, state, 1).ToString() + " (target: "
                                               + hit.m_name.str() + ")");
                        m_logger->LogCastSpell(b_card.m_number, b_card.m_name,
                                               EffectiveSpellCost(*rm_b, state, 1).ToString() + " (target: "
                                               + a_card.m_name.str() + ", countered to hand)");
                        const Player& cp = state.players[me];
                        for (std::size_t hi = before_draw; hi < cp.hand.size(); ++hi)
                        { m_logger->LogDraw(cp.hand[hi].m_number, cp.hand[hi].m_name); }
                    }
                }
            }
            if (resolve_stack) { resolve_stack(state); }
            return DigOutcome::Replaced;
        }
    }

    // MTG_TRACE=dig -- the REALISED dig, in the real game (the rollout has its own inline loop).
    // This is the census instrument for the generic dig gate: a capability whose only symptom is
    // "an ability is never offered" cannot be verified by a digest diff, because zero-variants-
    // emitted and no-change-wanted look identical ([[digest-equality-can-mean-broken]]). Counting
    // lines here on both arms of MTG_GENERIC_DIG is the direct evidence.
    TRACE("dig", "T%d %s %s", state.turn_number, is_sacrifice ? "sac" : "cycle", source.c_str());
    const DrawAttemptResult draw = AttemptDrawIntoHand(state, state.active_player_index,
                                                       HandEntryReason::Draw);
    if (!draw.satisfied) { state.player_lost_on_draw = true; return DigOutcome::Failed; }
    ap.cards_drawn_this_turn += draw.drawn_count;
    bool drew_land = false;
    int drawn_num = 0;
    ForEachActualDraw(draw, [&](int number, const InternedName& name, bool is_land)
    {
        if (is_land) { drew_land = true; drawn_num = number; }
        if (m_logger) { m_logger->LogDraw(number, name); }
    });
    if (state.deck_has_draw_ping) { ResolveDrawTriggers(state); }   // the Niv loop (rollout twins: both dig loops)
    ResolvePendingMiracle(state, m_logger);
    LandDrawCensusAfterDig(state, drew_land, drawn_num);   // MTG_LANDDRAW_CENSUS (diagnostic only)
    return drew_land ? DigOutcome::DrewLand : DigOutcome::DrewNonland;
}

// ---- MTG_LANDDRAW_CENSUS (diagnostic only; see AIEngine::LandDrawCensusEndTurn) ------------------
// Per REAL turn (g_real_resolution): the lands the dig drew while the land drop was open, and whether
// at any dig of the turn one of them -- still in hand, drop still open -- would have paid for a held
// nonland that was not castable without it. Read-only: nothing here can reach play.
namespace ldcensus
{
    inline bool On()
    {
        static const bool on = EnvOn("MTG_LANDDRAW_CENSUS");
        return on;
    }
    struct Turn
    {
        unsigned long long seed = 0;
        int                turn = -1;
        std::vector<int>   lands;          // copy numbers drawn by a dig with the drop open
        bool               enabling = false;      // ...and one would have paid a held card (not going off)
        bool               enabling_off = false;  // ...the same, but while going off (the USER's no-fuel rule)
    };
    inline thread_local Turn t_turn;
    inline void CheckEnabling(const GameState& state)
    {
        if (t_turn.lands.empty() || (t_turn.enabling && t_turn.enabling_off)) { return; }
        const Player& ap = state.ActivePlayer();
        for (const Card& c : ap.hand)
        {
            if (std::find(t_turn.lands.begin(), t_turn.lands.end(), c.m_number) == t_turn.lands.end())
            { continue; }
            const std::string nm = c.m_name.str();
            if (!TurnSolver::DropOpenLandEnablesCast(state, &nm)) { continue; }
            const bool off = ResolveProvider(state).HoldFuelWhileComboing(state, state.active_player_index);
            (off ? t_turn.enabling_off : t_turn.enabling) = true;
            return;
        }
    }
}

void AIEngine::LandDrawCensusAfterDig(const GameState& state, bool drew_land, int drawn_num)
{
    if (!ldcensus::On() || !g_real_resolution) { return; }
    const Player& ap = state.ActivePlayer();
    ldcensus::Turn& t = ldcensus::t_turn;
    if (t.seed != state.game_seed || t.turn != state.turn_number)
    { t = ldcensus::Turn{}; t.seed = state.game_seed; t.turn = state.turn_number; }
    if (drew_land && ap.lands_played_this_turn < ap.LandDropsAvailable()) { t.lands.push_back(drawn_num); }
    ldcensus::CheckEnabling(state);
}

void AIEngine::LandDrawCensusBeginTurn()
{
    // A game that ended mid-turn (a main-phase win) never reaches the end step, so its turn's record
    // would otherwise survive into the next game this thread plays -- and in a paired batch that game
    // can be the SAME seed (another arm) reaching the same turn.
    if (ldcensus::On() && g_real_resolution) { ldcensus::t_turn = ldcensus::Turn{}; }
}

void AIEngine::LandDrawCensusEndTurn(const GameState& state)
{
    if (!ldcensus::On() || !g_real_resolution) { return; }
    ldcensus::Turn& t = ldcensus::t_turn;
    if (t.seed != state.game_seed || t.turn != state.turn_number || t.lands.empty()) { return; }
    ldcensus::CheckEnabling(state);   // the turn's last state, after combat (no mana is spent there)
    const Player& ap = state.ActivePlayer();
    const bool lost = ap.lands_played_this_turn < ap.LandDropsAvailable();
    bool held = false;
    for (const Card& c : ap.hand)
    {
        if (std::find(t.lands.begin(), t.lands.end(), c.m_number) != t.lands.end()) { held = true; break; }
    }
    const bool going_off = ResolveProvider(state).HoldFuelWhileComboing(state, state.active_player_index);
    std::fprintf(stderr, "[ldcensus] job=%s seed=%llu T=%d drawn=%zu lost=%d held_at_end=%d enabling=%d"
                         " enabling_goingoff=%d goingoff_at_end=%d\n",
                 heurarm::t_job_name ? heurarm::t_job_name : "-", t.seed, t.turn, t.lands.size(),
                 lost ? 1 : 0, held ? 1 : 0, t.enabling ? 1 : 0, t.enabling_off ? 1 : 0, going_off ? 1 : 0);
    t = ldcensus::Turn{};
}

// ---- Firebreathing (Scourge / Lathliss) ----
// Build the leftover-combat-mana pool (the shared AvailableManaPool, the same pool the rollout's
// SimulateCombat reads) and hand it to the shared ApplyFirebreathing so the executor pumps
// exactly as the rollout projected. The pool is only READ (real sources are not tapped -- goldfish
// combat is the last mana use for firebreathing decks), so both worlds see the same leftover mana.
void AIEngine::Firebreathe(GameState& state, std::vector<int>& attacker_indices)
{
    g_fb_activations_this_turn = 0;   // MTG_FB_TRACE diagnostic; reset every combat
    // MTG_FB_HOLD_SEARCHED: this combat's searched banked-hold rank, CONSUMED here whether or not a pump
    // happens -- the rollout's SimulateCombat consumes it at the same point (lockstep), so an inert pin
    // leaves both worlds' post-combat state equal to the unpinned plan's.
    const int fb_hold_pin = state.scripted_fb_hold;
    state.scripted_fb_hold = -1;
    if (attacker_indices.empty()) { return; }
    if (!ControlsFirebreathingSource(state, state.active_player_index)) { return; }
    TapDeclaredAttackersBeforePump(state, attacker_indices);
    ManaPool pool = AvailableManaPool(state);
    // Human play (#4): let the player cap the pump. Probe the greedy-max activation count on a COPY
    // (ApplyFirebreathing takes the pool by value, so the probe does not consume it), ask the chooser
    // for k in [0, max], then apply exactly k. The chooser is nulled in every search/rollout
    // (RevealLogPause) and installed only under --claude-play, so autonomous stays greedy = byte-identical.
    // MTG_FB_TAP (pay-as-you-go; see FbPayer in SpellEffects.h): each pump pays by tapping real
    // sources through the SAME shared payment casts use, so a live post-combat main sees an
    // honest pool (no double-spend) and restricted sources (Haven's dragon-spells-only mana)
    // are refused for pumps exactly as they are for non-dragon casts.
    const FbPayer payer = FirebreatheTapsEnabled()
        ? +[](GameState& s, const ManaCost& c) -> bool
          { FbPumpPayHold _fbh(s);   // MTG_FB_HOLD_BANKED (a no-op unless the scope below is on)
            ManaPool avail = AvailableManaPool(s); return TapForCostShared(s, c, false, &avail, false); }
        : nullptr;
    if (g_play_firebreathe_chooser)
    {
        GameState probe = state;
        // The probe runs on a COPY of the state, so any index repair ApplyFirebreathing does must
        // land on a copy of the indices too -- the real state's battlefield never shifted.
        std::vector<int> probe_idx = attacker_indices;
        int max_k = ApplyFirebreathing(probe, state.active_player_index, probe_idx, pool,
                                       std::numeric_limits<int>::max(), payer);
        if (max_k > 0)
        {
            int k = (*g_play_firebreathe_chooser)(state, state.active_player_index, attacker_indices, max_k);
            if (k < 0 || k > max_k) { k = max_k; }   // -1 / out-of-range -> greedy default (current behaviour)
            ApplyFirebreathing(state, state.active_player_index, attacker_indices, pool, k, payer);
            return;
        }
    }
    // Provider-owned activation count (FirebreatheActivations). Index 0 is the ranked pick; a
    // negative value means the greedy maximum, which is the default -> byte-identical. The rollout
    // (TurnSolver's SimulateCombat) reads the SAME hook, so executor and rollout pump alike.
    const std::vector<int> fb = ResolveProvider(state).FirebreatheActivations(state);
    const int fb_k = fb.empty() ? -1 : fb.front();
    // MTG_FB_HOLD_BANKED: a non-lethal pump keeps the depletion / storage lands (see Combat.h). The
    // human-chooser path above is left to the human. Lockstep twin in the rollout's SimulateCombat.
    FbBankedHoldScope _fb_banked(g_play_firebreathe_chooser == nullptr
                                 && FbHoldBankedThisCombat(state, attacker_indices, payer, fb_hold_pin));
    if (fb_k < 0) { g_fb_activations_this_turn = ApplyFirebreathing(state, state.active_player_index, attacker_indices, pool, std::numeric_limits<int>::max(), payer); }
    else          { g_fb_activations_this_turn = ApplyFirebreathing(state, state.active_player_index, attacker_indices, pool, fb_k, payer); }
}

// ---- Mana ----

bool AIEngine::CastUpkeepTutor(GameState& state, int hand_number, const std::string& target)
{
    Player& ap = state.ActivePlayer();
    auto it = std::find_if(ap.hand.begin(), ap.hand.end(), [&](const Card& c)
    { return c.m_number == hand_number; });
    if (it == ap.hand.end())
    {
        // Sterling Grove: the option names a battlefield SOURCE (GameEngine::UpkeepTutorOptions). Pay the
        // {1}, then the shared resolver sacrifices it and tutors to top. Both worlds reach this one body.
        const int me = state.active_player_index;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& p = state.battlefield[static_cast<std::size_t>(i)];
            if (p.card.m_number != hand_number || p.controller_index != me) { continue; }
            const CardDefinition* gd = CardDatabase::Instance().LookupCached(p.card);
            if (!gd || gd->activated_tutor == nullptr || !gd->params.sac_tutor_top_cost.has_value()) { return false; }
            const ManaCost cost = EffectiveActivationCost(state, me, p.card, *gd->params.sac_tutor_top_cost);
            ManaPool avail = AvailableManaPool(state);
            if (!TapForCost(state, cost, avail, /*for_creature=*/false)) { return false; }
            for (int j = 0; j < static_cast<int>(state.battlefield.size()); ++j)
            {
                if (state.battlefield[static_cast<std::size_t>(j)].card.m_number == hand_number)
                { return ResolveSacTutorTop(state, me, j, target); }
            }
            return false;
        }
        return false;
    }
    const CardDefinition* def = CardDatabase::Instance().LookupCached(*it);
    if (!def || !def->card.IsInstant() || !def->params.tutor_to_top) { return false; }
    ManaPool available = AvailableManaPool(state);
    CastSpellFromHand(state, *it, available, 0, target);
    return std::none_of(ap.hand.begin(), ap.hand.end(), [&](const Card& c)
    { return c.m_number == hand_number; });
}

bool AIEngine::CastPrioritySpell(GameState& state, const Action& action)
{
    if (action.kind != Action::Kind::CastFromHand || !ActionHasInstantTiming(action)) { return false; }
    struct ExecPhaseScope
    {
        bool& phase; const bool saved;
        explicit ExecPhaseScope(bool& value, bool next) : phase(value), saved(value) { phase = next; }
        ~ExecPhaseScope() { phase = saved; }
    } phase(m_exec_post_combat,state.phase == Phase::PostCombatMain);
    const bool cast = CastOwnedSpell(state,action);
    if (cast && state.triad_rules_observable)
    {
        GameEngine checkpoint(*this); checkpoint.SetLogger(m_logger);
        checkpoint.CheckPriorityStateBasedActions(state);
    }
    return cast;
}

bool AIEngine::CastMainSpell(GameState& state, const Action& action, bool is_pre_combat)
{
    if (state.phase != (is_pre_combat ? Phase::PreCombatMain : Phase::PostCombatMain)
        || !state.stack.empty() || GameEngine::UpkeepMiracleCard(state) != 0)
    { return false; }
    struct ExecPhaseScope
    {
        bool& phase; const bool saved;
        ExecPhaseScope(bool& value, bool next) : phase(value), saved(value) { phase = next; }
        ~ExecPhaseScope() { phase = saved; }
    } phase(m_exec_post_combat,!is_pre_combat);
    const bool cast = CastOwnedSpell(state,action);
    if (cast && state.triad_rules_observable)
    {
        GameEngine checkpoint(*this); checkpoint.SetLogger(m_logger);
        checkpoint.CheckPriorityStateBasedActions(state);
    }
    return cast;
}

bool AIEngine::CastOwnedSpell(GameState& state, const Action& action)
{
    if (action.kind != Action::Kind::CastFromHand) { return false; }
    Player& player = state.ActivePlayer();
    if (!action.cast_from_top && action.exile_cast_source_number <= 0
        && action.gy_cast_source_id < 0 && action.cast_card_number <= 0
        && (action.hand_index < 0 || action.hand_index >= static_cast<int>(player.hand.size()))) { return false; }
    Card* source = nullptr;
    if (action.cast_from_top)
    {
        if (!player.library.empty()) { source = &player.library.front(); }
    }
    else
    {
        auto& zone = action.exile_cast_source_number > 0 ? state.exile
            : action.gy_cast_source_id >= 0 ? player.graveyard : player.hand;
        for (Card& card : zone)
        {
            if (card.m_name != action.card_name) { continue; }
            if (action.cast_card_number > 0 && card.m_number != action.cast_card_number) { continue; }
            if (action.cast_card_number <= 0 && action.hand_index >= 0
                && &zone == &player.hand
                && &card != &player.hand[static_cast<std::size_t>(action.hand_index)]) { continue; }
            source = &card;
            break;
        }
    }
    if (!source || source->m_name != action.card_name
        || (action.cast_card_number > 0 && source->m_number != action.cast_card_number)) { return false; }
    CastRiders riders = CastRiders::Of(action);
    riders.cast_card_number = source->m_number;
    ManaPool available = AvailableManaPool(state);
    const int casts_before = state.spells_cast_this_turn;
    CastSpellFromHand(state, *source, available, action.alt_cost ? action.alt_lifegain : 0,
        action.tutor_target.str(), action.chosen_x, action.soulfire_own_targets,
        action.ponder_keep, action.crackle_targets, action.splice_count,
        action.chosen_float_color.str(), action.enchant_target, action.free_cast,
        action.bestow, action.replicate_count, action.convoke_green, action.convoke_other,
        action.phyrexian_life, action.evoke, action.adventure, action.kicked, riders);
    return state.spells_cast_this_turn > casts_before;
}

bool AIEngine::CastMiracleFromHand(GameState& state, int hand_number)
{
    Player& ap = state.ActivePlayer();
    auto it = std::find_if(ap.hand.begin(), ap.hand.end(), [&](const Card& c)
    { return c.m_number == hand_number; });
    if (it == ap.hand.end()) { return false; }
    const CardDefinition* def = CardDatabase::Instance().LookupCached(*it);
    if (!def || !def->params.miracle_cost.has_value()) { return false; }
    ManaPool available = AvailableManaPool(state);
    CastRiders riders;
    riders.miracle = true;
    CastSpellFromHand(state, *it, available, 0, "", 0, 0, -1, -1, 0, "", 0,
                      false, false, -1, 0, 0, 0, false, false, false, riders);
    return std::none_of(ap.hand.begin(), ap.hand.end(), [&](const Card& c)
    { return c.m_number == hand_number; });
}

// Public payment entry. Delegates to the UNIFIED TapForCostShared (ManaPayment.cpp) -- formerly a
// twin of TurnSolver's TapForCostDirect kept in lockstep by comment discipline. The executor
// threads its `available` accounting pool through and has no MTG_LEGACY_CCO_PAY hatch.
bool AIEngine::TapForCost(GameState& state, const ManaCost& cost_in, ManaPool& available,
                          bool for_creature)
{
    return TapForCostShared(state, cost_in, for_creature, &available, /*honor_legacy_cco=*/false);
}

// THE EXECUTOR'S MADNESS PAYER (Vampires A1): a madness cast pays as a CREATURE SPELL, with a FRESH
// accounting pool -- the trailing pass's activation idiom (each activation re-derives AvailableManaPool),
// so no carried `available` can drift. Lockstep twin of the rollout's RolloutMadnessPayer.
const MadnessPayFn& AIEngine::MadnessPayer()
{
    m_madness_payer = [this](GameState& s, const ManaCost& c)
    {
        ManaPool avail = AvailableManaPool(s);
        return TapForCost(s, c, avail, /*for_creature=*/true);
    };
    return m_madness_payer;
}

// ---- Spell selection ----

ManaCost AIEngine::EffectiveCost(const CardDefinition& def, const GameState& state, int copies) const
{
    // Delegates to the UNIFIED EffectiveSpellCost (ManaPayment.cpp) -- formerly a byte-identical
    // twin of TurnSolver's file-static EffectiveCost kept in lockstep by comment discipline.
    // (Goblin Warchief's reduces_spell_subtype reduction lives inside EffectiveSpellCost.)
    return EffectiveSpellCost(def, state, copies);
}

int AIEngine::FindOpponentCreature(const GameState& state) const
{
    const Player& opp = state.Opponent();
    for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != state.active_player_index && p.card.IsCreature())
        {
            return i;
        }
    }
    return -1;
}

void AIEngine::CastSpellFromHand(GameState& state, Card& hand_card_in, ManaPool& available,
                                 int alt_lifegain, std::string tutor_target,
                                 int chosen_x, int own_targets, int ponder_keep,
                                 int crackle_targets, int splice_count,
                                 const std::string& chosen_float_color, int enchant_target,
                                 bool free_cast, bool bestow, int replicate_count,
                                 int convoke_green, int convoke_other, int phyrexian_life,
                                 bool evoke, bool adventure, bool kicked, const CastRiders& riders)
{
    // `hand_card_p`, NOT a `Card&`: a §2b sac-for-mana payment (MTG_SAC_OUTLET_PAY) SACRIFICES creatures, and
    // their death triggers can push into THIS hand (Rundvelt Hordemaster's impulse stages the exiled card in
    // hand), reallocating it -- a reference held across TapForCost then dangles (LogCastSpell read freed
    // memory: Goblins s3815127 gi5126 d3 b10, std::length_error). Re-found by the copy's stable number right
    // after the payment, the twin of the rollout apply_one fix (sac-mana-outlet-as-deferred-source.md).
    Card* hand_card_p = &hand_card_in;
    Card physical_cast_card = hand_card_in;
    const bool from_exile = riders.exile_cast_source_number > 0;
    const bool mana_waived = riders.free_mana_source_number > 0 || from_exile;
    if (mana_waived && replicate_count < 0) { replicate_count = 0; }
    if (mana_waived && (free_cast || bestow || evoke || riders.emerge || riders.awaken
        || riders.face_down != 0 || riders.miracle || riders.gy_cast_source_id >= 0
        || alt_lifegain > 0)) { return; }
    if (!ExactFreeCastPermissionLegal(state, physical_cast_card, riders.cast_from_top,
                                     riders.free_mana_source_number, riders.exile_cast_source_number)) { return; }
    FreeHandOrTopCastClaim free_source_claim(state, riders.free_mana_source_number);
    const int hand_card_number = hand_card_in.m_number;
    // The cast's riders (TurnSolver.h CastRiders) arrive already TAKEN by the caller, so no return
    // below can strand one: Beseech's twobrid pips, Search for Tomorrow's land-put credit, Magnetic
    // Theft's Equipment target and Mycoloth's devour count, each stamped onto the entry below.
    const int      twobrid_colored = riders.twobrid_colored;
    const ManaPool land_put_credit = riders.land_put;
    const int      attach_equip_id = riders.attach_equip_id;
    const InternedName remand_name = riders.remand_by;   // the REMAND rider (Action::remand_by)
    const InternedName remand_chain_name = riders.remand_chain_by;   // ...and Remand-on-Remand's A
    // Ilharg's death "may" (Action::dies_tuck, Boars I5b item 3): pinned over the whole cast, so an EMERGE victim
    // sacrificed below reads it; the spell's own resolution reads the StackEntry copy (EffectHandler::Resolve).
    // Lockstep twin: apply_one's scope.
    DiesTuckPinScope _dies_tuck(state, riders.dies_tuck);
    // The CR 704.5j keep (Action::legend_keep, Boars I5b item 4): pinned over the whole cast for any inline legend
    // rule; the spell's own resolution reads the StackEntry copy (EffectHandler::Resolve). Twin: apply_one's scope.
    LegendKeepPinScope _legend_keep(riders.legend_keep, hand_card_in.m_name.str());
    m_last_cast_remanded = false;
    Player& ap = state.ActivePlayer();
    auto def = CardDatabase::Instance().LookupCached((*hand_card_p));
    if (!def) { return; }
    if (mana_waived && !WaivedCastAlternativePinLegal(*def, tutor_target)) { return; }
    if (!CastMandatoryVictimsPresent(state, state.active_player_index, *def, tutor_target)) { return; }
    // A spliced copy is revealed from the hand when the base spell is cast.
    // Earlier casts have already left it, so recheck this live hand before payment.
    if (splice_count > 0 && def->params.splice_onto_arcane
        && !SpliceHandHasReveals(state, *hand_card_p, splice_count)) { return; }
    // ADVENTURE (Brightcap Badger // Fungus Frolic, CR 715): swap in the adventure face's def for
    // the whole cast -- its cost is paid and its text resolves. The hand card is still `hand_card`
    // (removed below by number, never by def name), and entry.source keeps that number, so
    // MoveToGraveyard can stage the PARENT creature under the same per-copy ID. Exact executor twin
    // of the rollout's apply_one swap. Inert for every card without an adventure face.
    if (adventure && !def->params.adventure_face_name.empty())
    {
        const CardDefinition* adef =
            CardDatabase::Instance().Lookup(def->params.adventure_face_name);
        if (adef != nullptr) { def = adef; }
    }
    // BESTOW (Gnarled Scarhide): swap in the DB's synthesized "<name> (Bestowed)" AURA face for the
    // whole cast -- its cost is paid, its params resolve, and it is the permanent that enters. The
    // hand card itself is still `hand_card` (removed below by iterator/number, never by def name),
    // so this is the exact executor twin of the rollout's apply_one def swap (lockstep by
    // construction). Inert for every card without a bestow cost.
    if (bestow && def->params.bestow_cost.has_value())
    {
        const CardDefinition* bdef =
            CardDatabase::Instance().Lookup(def->card.m_name.str() + " (Bestowed)");
        if (bdef != nullptr) { def = bdef; }
    }
    // KICKER (Saproling Migration, CR 702.33): the same one-place def swap -- the DB's "(Kicked)"
    // face carries the summed cost (printed + kicker, CR 601.2b) and the kicked token count, so the
    // cost paid below and the text that resolves both read it. The hand card itself is still
    // `hand_card` (removed below by number, never by def name), so this is the exact executor twin
    // of the rollout's apply_one swap -- lockstep by construction. Inert for every card without a
    // kicker.
    // Multikicker / squad (Elves): the "(Kicked xK)" face, K = riders.kick_count (KickedFaceFor) --
    // the exact twin of the rollout's apply_one swap.
    if (const CardDefinition* kdef = KickedFaceFor(*def, kicked, riders.kick_count)) { def = kdef; }
    // MORPH (CR 702.37a): the FACE-DOWN cast -- swap in the synthesized "<name> (Face-down)" vanilla 2/2
    // for the whole cast; entry.source is then the face, so EffectHandler::EnterBattlefield enters the
    // face-down permanent under the hand card's number. Exact twin of the rollout's apply_one swap.
    if (riders.face_down != 0 && (def->params.morph_cost.has_value() || def->params.megamorph_cost.has_value()))
    {
        const CardDefinition* fdef =
            CardDatabase::Instance().Lookup(def->card.m_name.str() + " (Face-down)");
        if (fdef != nullptr) { def = fdef; }
    }
    if (riders.cast_from_top && riders.free_mana_source_number <= 0
        && !TopSpellPermissionAllows(state, def->card)) { return; }
    if (mana_waived && def->card.m_mana_cost.has_x && chosen_x != 0) { return; }
    if (!CanRevealAdditionalCost(state, state.active_player_index,
                                 hand_card_number, def->params.reveal_subtype_or_pay)) { return; }

    // Irencrag Feat "you can cast only one more spell this turn": mirror TurnSolver::apply_one's
    // execution-time budget in the REAL executor so a replayed line OR the post-Apex staged re-solve
    // cannot cast past the limit (an Apex-exiled Dragonstorm is still a spell cast this turn). Keeps the
    // executor in lockstep with the enforced rollout. Inert (budget == -1) for every deck without a
    // max_casts_after card. See GameState::casts_remaining_this_turn.
    if (state.casts_remaining_this_turn == 0) { castcap::Note(castcap::ExecRefuse); return; }   // budget spent: illegal
    // LURRUS OF THE DREAM-DEN: a graveyard cast under a cast PERMISSION -- the SHARED
    // GyCastPermissionLegal, checked before anything is paid (lockstep twin of apply_one's guard). The
    // card itself is the graveyard copy (`cast_zone`, re-found and erased there below); spent once paid.
    const int gy_cast_src = riders.gy_cast_source_id;
    if (gy_cast_src >= 0 && !GyCastPermissionLegal(state, state.active_player_index, gy_cast_src, *def)) { return; }
    std::vector<Card>& cast_zone = from_exile ? state.exile : gy_cast_src >= 0 ? ap.graveyard : ap.hand;
    if (def->params.surgical_extraction)
    {
        tutor_target = ResolveProvider(state).SurgicalCastTarget(state, tutor_target);
        if (tutor_target.size() < 3 || tutor_target[1] != ':'
            || !SurgicalTargetLegal(state, tutor_target[0] - '0', tutor_target.substr(2)))
        { return; }
    }
    if (def->params.return_up_to_gy_lands > 0
        && !GraveyardLandTargetsLegal(state, state.active_player_index, tutor_target,
                                     def->params.return_up_to_gy_lands)) { return; }

    // Magnetic Theft with no legal (Equipment, creature) pair cannot be cast (CR 601.2c) -- e.g. the only
    // creature left to a Path to Exile that resolved first. Not cast, nothing paid: the card stays in
    // hand with its {R}. The SHARED AttachSpellCastLegal; lockstep twin of apply_one's guard.
    if (def->params.attach_target_equipment && !AttachSpellCastLegal(state, state.active_player_index)) { return; }
    // ...and an Aura spell whose searched host is not a legal target now (CR 303.4a / 601.2c; the SHARED
    // AuraSpellCastLegal; lockstep twin of apply_one's guard).
    if (!AuraSpellCastLegal(state, state.active_player_index, *def, enchant_target)) { return; }
    // ...and Needle Drop with no target dealt damage this turn (the SHARED DamagedTargetCastLegal;
    // lockstep twin of apply_one's guard).
    if (!DamagedTargetCastLegal(state, state.active_player_index, *def)) { return; }
    if (riders.awaken && AwakenLandTargetIndex(state, state.active_player_index, enchant_target) < 0)
    { return; }
    // PITCH EVOKE (Fury): the evoke's cost is a hand card (riders.pitch_name). No such card left -> the
    // spell is not cast, nothing paid (lockstep twin of apply_one's guard, same shared predicate).
    const bool cast_pitch = evoke && !def->params.evoke_exile_color.empty();
    const InternedName pitch_name = riders.pitch_name;
    if (cast_pitch
        && (pitch_name.empty()
            || FindPitchHandIndex(ap, pitch_name.str(), def->params.evoke_exile_color,
                                  (*hand_card_p).m_number) < 0))
    { return; }

    // REMAND rider: live only for a plain paid hand cast with a copy of the Remand in hand and a cast
    // left in the Irencrag budget for it -- the EXACT conditions of the rollout's apply_one (lockstep);
    // a void rider casts X plainly.
    const CardDefinition* remand_def = nullptr;
    if (!remand_name.empty() && alt_lifegain <= 0 && !free_cast && state.casts_remaining_this_turn != 1)
    {
        const CardDefinition* rd = CardDatabase::Instance().Lookup(remand_name.str());
        if (rd != nullptr && CounterRiderCanTarget(state, state.active_player_index, *rd, *def))
        {
            for (const Card& hc : ap.hand)
            { if (hc.m_name == remand_name && hc.m_number != (*hand_card_p).m_number) { remand_def = rd; break; } }
        }
    }
    // REMAND-ON-REMAND (Action::remand_chain_by): live only with two Remand copies besides X and three casts
    // left (RemandChainLive, the rollout's own predicate); otherwise the WHOLE rider is void -- X is cast
    // plainly, exactly as apply_one. X is never countered (B counters A), so it resolves normally.
    const CardDefinition* remand_chain_def = nullptr;
    if (remand_def != nullptr && !remand_chain_name.empty())
    {
        remand_chain_def = RemandChainLive(state, state.active_player_index, remand_chain_name, remand_name,
                                           hand_card_number);
        if (remand_chain_def == nullptr) { remand_def = nullptr; }
    }
    const bool remand_countered = remand_def != nullptr && remand_chain_def == nullptr
                               && !def->params.cant_be_countered;

    StackEntry entry;
    entry.type             = StackEntry::EntryType::Spell;
    entry.source           = def->card;
    entry.source.PreservePhysicalIdentityFrom(physical_cast_card);
    entry.controller_index = state.active_player_index;
    entry.tutor_target     = tutor_target;        // searched fetch target (empty -> heuristic)
    // The land-put credit the cast's variant was enumerated with -- only on a LandSearchPutsUntapped
    // card (a mana rock / ETB-Treasure maker carries rock_mana too, and its resolution reads nothing
    // here). Lockstep with the rollout's apply_one (its cast rider land_put).
    if (land_put_credit.Total() > 0 && LandSearchPutsUntapped(*def)) { entry.land_put_credit = land_put_credit; }
    // {X} spell: carry the chosen X so the effect (ResolveDirectDamage) scales by it. CR 202.3:
    // X is 0 except on the stack, where it is the chosen value -- so it is NOT in the card's
    // mana value, only here on the stack entry.
    // Positive X only -- EXCEPT the Terastodon destroy-K sentinel (kEtbKxHeuristic = "project K
    // at resolution"), which must survive to FireOwnEtbTriggers or the executor would silently
    // resolve K as -1 (destroy nothing) while the rollout (which passes the int directly)
    // projected -- an executor/rollout divergence by construction. chosen_x defaults to 0 for
    // every other cast, so no other deck's entries move.
    // Felidar Guardian (etb_blink_permanent) ALSO carries a ZERO: on this card chosen_x is the
    // searched flicker target's m_number and 0 is the searched DECLINE. Dropping it left the entry
    // unset, EffectHandler read value_or(-1) = "PUT, ask the provider", and the executor flickered
    // the provider's pick while the rollout (which passes 0 straight through) declined -- the line
    // the search scored was not the line the game played. Param-gated: no other deck moves.
    // Kitesail Larcenist (etb_treasurify_each_player) likewise: chosen_x is the searched own-side
    // Treasure target's m_number, 0 = "none", and the human-only kEtbKxHeuristic = "choose on
    // resolution" -- all three must reach FireOwnEtbTriggers exactly as the rollout passes them.
    // Genesis Wave (reveal_x_put_permanents) is the third: X is the SEARCHED cast axis (reveal depth
    // AND mana-value cap), and X = 0 is a legal cast that must resolve as a clean no-op. Dropped
    // from the entry it would arrive at EffectHandler as value_or(-1) -> clamped to 0 by the helper,
    // so this is belt AND braces rather than the only guard -- but it is the same bug class the
    // comment above documents, so the param is listed rather than relying on the clamp.
    // Param-gated: no other deck's stack entries move.
    if (chosen_x > 0 || chosen_x == kEtbKxHeuristic || def->params.etb_blink_permanent
        || def->params.etb_treasurify_each_player
        || def->params.etb_each_player_sacrifice_creature
        || def->params.reveal_x_put_permanents)
    { entry.chosen_x = chosen_x; }
    // Soulfire Eruption: carry the searched own-creature target count so EffectHandler's dig
    // exiles the same N cards and kills the same own creatures as the rollout (lockstep).
    if (own_targets > 0) { entry.soulfire_own_targets = own_targets; }
    // Mycoloth DEVOUR: carry the searched sacrifice count to EnterBattlefield's pre-push window, so
    // the executor devours exactly what the scored line devoured (a consume-once rider, taken by the
    // caller). Unset for every other spell -> no other deck's entries move.
    if (riders.devour_count > 0) { entry.devour_count = riders.devour_count; }
    // "Target player gains N life": the searched player target (0 = us). Read at resolution by
    // ApplyCastLifegain (EffectHandler) -- the rollout twin passes apply_one's rider.
    if (riders.player_target != 0) { entry.player_target = riders.player_target; }
    // Unite the Coalition: the opponent's share of the draw picks (a count, 0 = all ours).
    if (def->params.modal_choose_n > 0 && riders.draw_target > 0) { entry.modal_opp_draw_picks = riders.draw_target; }
    // Browbeat's pre-ping sub-decision (Action::browbeat_flip); the rollout twin passes apply_one's rider.
    if (riders.browbeat_flip != 0) { entry.browbeat_flip = riders.browbeat_flip; }
    entry.dies_tuck = riders.dies_tuck;   // Ilharg's death "may" for this spell's resolution (legend-rule loser)
    entry.legend_keep = riders.legend_keep;   // the CR 704.5j keep for this spell's resolution (I5b item 4)
    if (riders.trick_redirect != 0) { entry.trick_redirect = riders.trick_redirect; }   // Spellskite
    entry.scry_pin = riders.scry_pin;   // Loran's Escape's searched scry (-1 = unpinned)
    // Magnetic Theft: the searched Equipment target, read at resolution by the shared
    // ResolveAttachTargetEquipment (the creature target is entry.enchant_target). Param-gated, so no
    // other deck's stack entries move.
    if (def->params.attach_target_equipment) { entry.attach_equip_id = attach_equip_id; }
    // Crackle with Power: carry the declared extra-target count so ResolveDirectDamage's derived
    // discount + faithful 5X damage match the rollout's (lockstep). Scale_x spells only.
    if (IsXCountTargetSpell(*def)) { entry.crackle_targets = crackle_targets; }   // + fixed up-to-N X burns
    // Scaled divided-damage spell (Magma Opus): carry the committed opponent-face damage on the same
    // field so ResolveDirectDamage deals exactly that to the opponent. Set only when a scaled variant
    // was chosen (crackle_targets >= 0); a normal Magma cast leaves it unset -> full damage (byte-
    // identical). Magma is not IsCrackleCountSpell, so the Crackle extra-target resolution never fires.
    else if (def->params.damage_divided && crackle_targets >= 0) { entry.crackle_targets = crackle_targets; }
    // Ponder cast_reorder: carry the searched keep-vs-shuffle call so ResolveDrawSpell's reorder
    // matches the rollout's (lockstep). -1 = not a reorder spell (legacy heuristic path).
    if (ponder_keep >= 0) { entry.ponder_keep = ponder_keep; }
    // Desperate Ritual SPLICE: carry the searched splice count k so EffectHandler floats
    // (k+1)*{R}{R}{R} on resolution, matching the (k+1)-scaled cost paid below and the rollout's
    // apply_one (lockstep). Only the BASE copy is removed from hand (below); the k spliced copies are
    // OTHER hand entries, never touched -> they stay in hand, reusable. STORM (future): the
    // spells_cast_this_turn increment fires ONCE per base cast here, NOT per (k+1); each later hard-cast
    // of a leftover copy is its own increment. Unset (== 0 splices) for every non-splice spell.
    if (splice_count > 0) { entry.splice_count = splice_count; }
    // Apex of Power: carry the searched float COLOUR + the CAST-FROM-HAND gate to resolution. The gate
    // is read off the ACTUAL hand card (hand_card.m_is_staged): a hand Apex has m_is_staged == false ->
    // cast_from_hand true (adds the 10-of-one-colour float); an Apex cast off another Apex's staged exile
    // has m_is_staged == true -> cast_from_hand false (float withheld). entry.source is a fresh copy from
    // the definition, so it does NOT carry m_is_staged -- the gate MUST read hand_card. Inert (colour
    // empty, cast_from_hand unused) for every non-impulse spell.
    entry.chosen_float_color = chosen_float_color;
    entry.cast_from_hand     = !riders.cast_from_top && !from_exile && !(*hand_card_p).m_is_staged;
    // Aura (Bogles): carry the searched creature to enchant so EffectHandler's aura-enter branch sets
    // aura_attached_to to the same creature the rollout's apply_one did (lockstep). 0 = not an aura /
    // heuristic fallback (ResolveEnchantTarget). Inert for every non-aura spell.
    entry.enchant_target     = enchant_target;
    entry.awaken             = riders.awaken;
    entry.bestow             = bestow;
    // Evoke (Reveillark): carried to resolution so EnterBattlefield self-sacrifices the entered
    // permanent through the shared cascade (the LTB fires as on any leave). Lockstep: apply_one.
    entry.evoke              = evoke;

    int opp_index = 1 - state.active_player_index;
    FixedBurnPin fixed_burn_pin;
    if (FixedTargetedBurn(*def) && FixedBurnSearchEnabled(state))
    {
        if (!PrepareFixedBurnPin(state, state.active_player_index, *def, tutor_target, fixed_burn_pin)) { return; }
        entry.tutor_target = WithFixedBurnPin(tutor_target, fixed_burn_pin);
    }
    // Fall of the Titans' pinned target set (XBurnTargetSets): carried to resolution on tutor_target, refused here
    // (before any payment) when a named target is not legal now -- lockstep with apply_one's identical check.
    else if (XBurnPinnable(*def) && DecodeFixedBurnPin(tutor_target, fixed_burn_pin))
    {
        if (!XBurnPinLegal(state, state.active_player_index, *def, fixed_burn_pin)) { return; }
        entry.tutor_target = WithFixedBurnPin(tutor_target, fixed_burn_pin);
        entry.crackle_targets = -1;
    }
    // Grim Lavamancer's any-target PARAM belongs to its activated ability, not
    // to casting the creature. A cast entry with a player target is spurious.
    else switch (def->params.tap_graveyard_exile_damage > 0
                 ? Targeting::None : def->params.targeting)
    {
        case Targeting::Any:
        case Targeting::Player:
        {
            Target t;
            t.type         = Target::Type::Player;
            t.player_index = opp_index;
            // "Target player draws X" (Stroke of Genius): WHICH player is the searched
            // Action::draw_target, carried here as a consume-once cast rider (0 = us, 1 = the
            // opponent). Read at resolution by ResolveDrawX -> PerformDrawX, the rollout's twin.
            // Param-gated: every other Player/Any spell keeps the opponent target.
            if (def->params.extra_turns_on_resolve > 0)
            {
                t.player_index = riders.player_target != 0 ? opp_index : state.active_player_index;
                if (g_play_target_chooser != nullptr)
                {
                    const std::vector<ChosenTarget> picked = (*g_play_target_chooser)(
                        state, *def, state.active_player_index, 1, 0,
                        { ChosenTarget{ 0, t.player_index, 0 } });
                    if (!picked.empty() && picked[0].kind == 0
                        && (picked[0].index == state.active_player_index || picked[0].index == opp_index))
                    { t.player_index = picked[0].index; }
                }
                entry.player_target = t.player_index == opp_index ? 1 : 0;
            }
            else if (def->params.spell_mill_target_player)
            {
                t.player_index = riders.player_target != 0 ? opp_index : state.active_player_index;
                entry.player_target = riders.player_target;
            }
            // Consuming Vapors (Black Drain): the searched target player; our victim rides entry.enchant_target.
            // Human play is asked at the shared apply_one resolution (the viewer executes plans through ApplyPlan).
            else if (def->params.cast_target_player_sacrifices_creature)
            {
                t.player_index = riders.player_target != 0 ? opp_index : state.active_player_index;
                entry.player_target = riders.player_target;
            }
            // Donate (Donate cluster): the searched target player; the permanent rides entry.enchant_target. Human play
            // is asked at the shared apply_one resolution.
            else if (def->params.donate_own_permanent)
            {
                t.player_index = riders.player_target != 0 ? opp_index : state.active_player_index;
                entry.player_target = riders.player_target;
            }
            else if (def->params.look_top_target_player_exile_reorder > 0)
            {
                // Dimir Machinations (Blood Sun step 5): the searched target player (Action::player_target), or the
                // human's board click over the two players (the extra-turn shape; the default is the plan's).
                t.player_index = riders.player_target != 0 ? opp_index : state.active_player_index;
                if (g_play_target_chooser != nullptr)
                {
                    const std::vector<ChosenTarget> picked = (*g_play_target_chooser)(
                        state, *def, state.active_player_index, 1, 0,
                        { ChosenTarget{ 0, t.player_index, 0 } });
                    if (!picked.empty() && picked[0].kind == 0
                        && (picked[0].index == state.active_player_index || picked[0].index == opp_index))
                    { t.player_index = picked[0].index; }
                }
                entry.player_target = t.player_index == opp_index ? 1 : 0;
            }
            else if (IsDiscardTargetPlayerSpell(def->params))
            {
                // Hymn to Tourach / Thoughtseize (Black Drain): the searched target player (Action::player_target), or
                // the human's board click over the two players (the Dimir Machinations shape; default = the plan's).
                t.player_index = riders.player_target != 0 ? opp_index : state.active_player_index;
                if (g_play_target_chooser != nullptr)
                {
                    const std::vector<ChosenTarget> picked = (*g_play_target_chooser)(
                        state, *def, state.active_player_index, 1, 0,
                        { ChosenTarget{ 0, t.player_index, 0 } });
                    if (!picked.empty() && picked[0].kind == 0
                        && (picked[0].index == state.active_player_index || picked[0].index == opp_index))
                    { t.player_index = picked[0].index; }
                }
                entry.player_target = t.player_index == opp_index ? 1 : 0;
            }
            else if (def->params.draw_target_player)
            { t.player_index = riders.draw_target != 0 ? opp_index : state.active_player_index; }
            entry.targets.push_back(t);
            break;
        }
        case Targeting::Creature:
        {
            if (IsTargetedDestroy(def->params))
            {
                int pidx = MillRemovalTargetIndex(state, state.active_player_index,
                                                  *def, enchant_target);
                if (pidx < 0) { return; }
                if (g_play_target_chooser)
                {
                    const auto picked = (*g_play_target_chooser)(
                        state, *def, state.active_player_index, 1, 0,
                        { ChosenTarget{ 1, pidx, 0 } });
                    if (!picked.empty() && picked[0].kind == 1
                        && picked[0].index >= 0
                        && picked[0].index < static_cast<int>(state.battlefield.size())
                        && MillRemovalTargetLegal(state, state.active_player_index, *def,
                                                   state.battlefield[picked[0].index]))
                    { pidx = picked[0].index; }
                }
                Target pt;
                pt.type = Target::Type::Permanent;
                pt.permanent_index = pidx;
                entry.targets.push_back(pt);
                break;
            }
            // Path to Exile (land_search_for_removal_controller): the target is the PLAN's -- the own
            // creature the searched self-target variant names (enchant_target), else the opponent
            // target (the first opponent creature). No legal target -> not cast (CR 601.2c), before
            // anything is paid; the rollout's apply_one makes the same test (RemovalControllerCastLegal)
            // before it pays, so a stale variant is skipped in both worlds. Never the prowess fallback
            // below: that reads `damage` as burn, and this card's damage:1 only selects the exile branch.
            if (RemovalSearchesForController(*def))
            {
                // (A human-play target-less cast takes the board click's default -- apply_one's twin.)
                const int pidx = enchant_target > 0
                    ? RemovalOwnTargetIndex(state, state.active_player_index, enchant_target)
                    : HumanPlayActive() ? RemovalHumanDefaultTarget(state, state.active_player_index)
                                        : RemovalOpponentTargetIndex(state, state.active_player_index);
                if (pidx < 0) { return; }
                Target pt;
                pt.type            = Target::Type::Permanent;
                pt.permanent_index = pidx;
                entry.targets.push_back(pt);
                break;
            }
            // Own-creature pump (Invigorate) targets the controller's best attacker; Swords (the
            // controller-lifegain removal) targets the opponent's LARGEST creature ONLY with an enabler
            // in play (else -1 -> not cast; see FindLifegainRemovalTarget); other creature-targeting
            // spells (burn) target an opponent creature. Lockstep with the enumeration gate + rollout.
            int idx = def->params.target_own_creature
                      ? FindBestOwnAttacker(state, state.active_player_index)
                      : def->params.controller_lifegain_equals_power
                        ? FindLifegainRemovalTarget(state, state.active_player_index)
                        // Searing Blood: prefer a creature we KILL so the "when it dies" 3-to-face
                        // rider fires (else it's an arbitrary 2-damage bruise). Lockstep with the
                        // rollout apply and the value-model reach estimate (all use FindBurnKillTarget).
                        : def->params.death_trigger_damage > 0
                          ? FindBurnKillTarget(state, state.active_player_index, def->params.damage)
                          // Skred: dynamic snow-count amount -- prefer a creature it kills.
                          // Lockstep with the rollout's damage_equals_snow_permanents branch.
                          : def->params.damage_equals_snow_permanents
                            ? FindBurnKillTarget(state, state.active_player_index,
                                                 CreatureBurnDamage(*def, state))
                            : FindOpponentCreature(state);
            // Prowess line: a creature-burn with no opponent creature self-casts onto a surviving own
            // creature (the enumeration only offered it when such a target + a prowess attacker exist).
            // Lockstep with ApplyPlanDirect / the enumeration gate. Not for Invigorate/Swords.
            if (idx < 0 && !def->params.target_own_creature && !def->params.controller_lifegain_equals_power)
            {
                idx = FindSurvivingOwnCreature(state, state.active_player_index, CreatureBurnDamage(*def, state));
            }
            if (idx < 0)
            {
                // Invigorate-type free alt-cast with no preferred (own-attacker) target: the pump is
                // moot but the alt-cost damage still resolves and can be lethal (CanAutoFireAltPayload
                // only fires this when a legal creature target exists AND it closes the game). Fall
                // through with NO creature target so the pump applies to nothing -- exactly mirroring
                // the rollout (ti<0 skips the pump; the alt-cost below still fires). A NON-alt
                // creature-targeted spell with no legal target stays uncastable (return).
                if (alt_lifegain <= 0) { return; }
                break;
            }
            Target t;
            t.type            = Target::Type::Permanent;
            t.permanent_index = idx;
            entry.targets.push_back(t);
            break;
        }
        case Targeting::NonlandPermanent:
        {
            if (def->params.bounce_opponent_nonland_permanent)
            {
                const int idx = enchant_target < 0 ? -1
                    : OpponentNonlandTargetIndex(state, state.active_player_index, enchant_target);
                const int spell_idx = def->params.bounce_target_spell
                    ? (enchant_target < 0 ? -1 - enchant_target : FirstTargetSpellIndex(state)) : -1;
                if (enchant_target < 0
                    && (spell_idx >= static_cast<int>(state.stack.size())
                        || state.stack[spell_idx].type != StackEntry::EntryType::Spell))
                { return; }
                if (idx < 0 && spell_idx < 0) { return; }
                Target t;
                t.type = idx >= 0 ? Target::Type::Permanent : Target::Type::Spell;
                t.permanent_index = idx;
                t.stack_index = spell_idx;
                if (g_play_target_chooser)
                {
                    const std::vector<ChosenTarget> picked = (*g_play_target_chooser)(
                        state, *def, state.active_player_index, 1, 0,
                        {{ idx >= 0 ? 1 : 2, idx >= 0 ? idx : spell_idx, 0 }});
                    if (!picked.empty())
                    {
                        if (picked[0].kind == 1 && picked[0].index >= 0
                            && picked[0].index < static_cast<int>(state.battlefield.size())
                            && state.battlefield[picked[0].index].controller_index != state.active_player_index
                            && !state.battlefield[picked[0].index].card.IsLand()
                            && SpellCanTargetPermanent(state, state.active_player_index,
                                                       state.battlefield[picked[0].index]))
                        { t.type = Target::Type::Permanent; t.permanent_index = picked[0].index; }
                        else if (picked[0].kind == 2 && picked[0].index >= 0
                                 && picked[0].index < static_cast<int>(state.stack.size())
                                 && state.stack[picked[0].index].type == StackEntry::EntryType::Spell)
                        { t.type = Target::Type::Spell; t.stack_index = picked[0].index; }
                    }
                }
                entry.targets.push_back(t);
                break;
            }
            // Unexpectedly Absent (tuck removal): autonomous target = the LARGEST opponent
            // creature (max board removed; opponent never has noncreature permanents in this
            // sim). No target -> uncastable (the enumeration gate matches; self-tuck lines are
            // human-play-only, per the user's lean-search direction 2026-08-13). Mirrors the
            // rollout's Removal tuck branch.
            int idx = -1, best_pw = -1;
            for (int bi = 0; bi < static_cast<int>(state.battlefield.size()); ++bi)
            {
                const Permanent& bp = state.battlefield[bi];
                if (bp.controller_index == state.active_player_index) { continue; }
                if (bp.card.IsLand()) { continue; }
                const int pw = bp.EffectivePower();
                if (pw > best_pw) { best_pw = pw; idx = bi; }
            }
            if (idx < 0) { return; }
            Target t;
            t.type            = Target::Type::Permanent;
            t.permanent_index = idx;
            entry.targets.push_back(t);
            break;
        }
        case Targeting::Multi:
        {
            int idx = FindOpponentCreature(state);
            // Prowess line (Searing Blaze): no opponent creature -> self-cast onto a surviving own
            // creature; the "target player" then becomes that creature's controller (yourself).
            if (idx < 0) { idx = FindSurvivingOwnCreature(state, state.active_player_index, CreatureBurnDamage(*def, state)); }
            if (idx < 0) { return; }
            Target player_t;
            player_t.type         = Target::Type::Player;
            player_t.player_index = state.battlefield[idx].controller_index;   // opp_index for the normal line
            entry.targets.push_back(player_t);
            Target perm_t;
            perm_t.type            = Target::Type::Permanent;
            perm_t.permanent_index = idx;
            entry.targets.push_back(perm_t);
            break;
        }
        case Targeting::Permanent:
        {
            int index = -1;
            for (int bi = 0; bi < static_cast<int>(state.battlefield.size()); ++bi)
            {
                const Permanent& p = state.battlefield[bi];
                if ((enchant_target == 0 || p.card.m_number == enchant_target)
                    && SpellCanTargetPermanent(state, state.active_player_index, p))
                { index = bi; break; }
            }
            if (index < 0) { return; }
            if (g_play_target_chooser)
            {
                const std::vector<ChosenTarget> picked = (*g_play_target_chooser)(
                    state, *def, state.active_player_index, 1, 0, {{1, index, 0}});
                if (!picked.empty() && picked[0].kind == 1 && picked[0].index >= 0
                    && picked[0].index < static_cast<int>(state.battlefield.size())
                    && SpellCanTargetPermanent(state, state.active_player_index,
                                               state.battlefield[picked[0].index]))
                { index = picked[0].index; }
            }
            Target t;
            t.type = Target::Type::Permanent;
            t.permanent_index = index;
            entry.targets.push_back(t);
            if (def->params.bounce_target_permanent)
            { entry.enchant_target = state.battlefield[index].card.m_number; }
            break;
        }
        case Targeting::None:
        default:
            break;
    }

    // Preserve Fiery Gambit's target identity across Krark copies and battlefield
    // index shifts. A copied spell may kill this creature before the original resolves.
    if (def->params.fiery_gambit && !entry.targets.empty())
    {
        const int idx = entry.targets.front().permanent_index;
        if (idx >= 0 && idx < static_cast<int>(state.battlefield.size()))
        { entry.enchant_target = state.battlefield[static_cast<std::size_t>(idx)].card.m_number; }
    }

    // Desperate Ritual SPLICE: pay (splice_count+1)*printed cost (single Medallion floor inside
    // EffectiveCost). Matches the enum's a.cost and the rollout's apply_one -> lockstep. copies=1 for
    // every non-spliced cast -> byte-identical.
    // A LURRUS permission cast (gy_cast_src >= 0) is a graveyard cast: THE shared GraveyardCastSpellCost,
    // as the rollout's apply_one prices it (Patrician Geist's "{1} less from your graveyard" lives there).
    // Identical to EffectiveCost for a card with no flashback_cost when no Geist is out.
    std::optional<CastAnnouncement> announcement;
    // Native foreign-card rules can queue a graveyard trigger during a paid
    // hand spell's costs too. Announce that parent before paying, just as a
    // native free/top cast does, so its cost triggers remain above the spell.
    if (riders.cast_from_top || mana_waived || (state.triad_rules_observable && gy_cast_src < 0))
    {
        const auto source_zone = riders.cast_from_top ? CastAnnouncement::Zone::LibraryTop
            : from_exile ? CastAnnouncement::Zone::Exile : CastAnnouncement::Zone::Hand;
        announcement.emplace(state, physical_cast_card, source_zone, entry);
        if (!announcement->Active()) { return; }
        hand_card_p = &physical_cast_card;
    }
    ManaCost effective = riders.miracle && def->params.miracle_cost.has_value()
        ? EffectiveSpellCostWithBase(*def, state, *def->params.miracle_cost)
        : gy_cast_src >= 0 ? GraveyardCastSpellCost(*def, state, splice_count + 1)
                           : IsManaBuyback(*def, tutor_target) ? BuybackSpellCost(*def, state)
                                                               : EffectiveCost(*def, state, splice_count + 1);
    // EVOKE (Reveillark): the alternate cost replaces the printed one wholesale (CR 702.75;
    // lockstep with the enumeration's a.cost and the rollout's apply_one).
    if (evoke && def->params.evoke_cost.has_value()) { effective = *def->params.evoke_cost; }
    // EMERGE (Decimator, CR 702.119; Boars I4): resolve the victim FIRST (human play asks the `sacrifice` board
    // click here, before the bill), then price the alternative cost off ITS mana value. Lockstep twin of the
    // rollout's apply_one; the victim may tap for this cast (scope below) and is sacrificed before the cast
    // triggers fire.
    const bool em_cast = riders.emerge && def->params.emerge_cost.has_value() && !free_cast;
    int em_victim = 0;
    if (em_cast)
    {
        // Human play (the board click is the only reader): offer only victims whose bill this board pays -- the
        // same payer this cast uses below, on a scratch copy, with the victim's own mana free (PaySacVictimScope).
        const std::function<bool(int)> em_payable = [&](int victim_num) -> bool
        {
            GameState probe = state;
            const RevealLogPause quiet;
            const ManaCost bill = EmergeCastCost(*def, probe, EmergeVictimMv(probe, victim_num));
            PaySacVictimScope _pv(victim_num);
            SpellSubtypePayScope _ss(&def->card);
            ManaPool av = AvailableManaPool(probe);
            return TapForCost(probe, bill, av, /*for_creature=*/true);
        };
        em_victim = EmergeResolveVictim(state, def->card.m_name.str(), own_targets,
                                        g_play_sacrifice_chooser ? &em_payable : nullptr);
        own_targets = em_victim;
        entry.soulfire_own_targets = em_victim;
        effective = EmergeCastCost(*def, state, EmergeVictimMv(state, em_victim));
    }
    if (riders.awaken && def->params.awaken_cost.has_value()) { effective = *def->params.awaken_cost; }
    // MORPH: the face-down cast pays a flat {3} (lockstep twin of the rollout's apply_one).
    if (riders.face_down != 0 && !def->params.face_down_real_name.empty())
    { effective = FaceDownCastCost(*def, riders.face_down); }
    entry.face_up_on_resolve = riders.face_down == 2 && !def->params.face_down_real_name.empty();
    // Soulfire Eruption: extra Hinata discount from the searched own-creature targets (mirrors the
    // enumeration cost and the rollout's apply_one -> lockstep).
    effective.generic = std::max(0, effective.generic
                          - SoulfireOwnTargetDiscount(*def, state, state.active_player_index, own_targets));
    if (def->params.damage_equals_top_mv)
    {
        entry.soulfire_targets = DeclareSoulfireTargets(
            state, state.active_player_index, own_targets, *def, free_cast);
        effective = SoulfireDeclaredSpellCost(*def, state, static_cast<int>(entry.soulfire_targets->size()));
    }
    // Twinflame Strive: each searched EXTRA target (own_targets, reused) costs +strive_cost.
    // Mirrors the enumeration's a.cost surcharge and the rollout's apply_one -> lockstep. Inert without strive_cost.
    if (def->params.strive_cost.has_value() && own_targets > 0)
    {
        const ManaCost& sc = *def->params.strive_cost;
        effective.generic += own_targets * sc.generic;
        effective.white   += own_targets * sc.white;
        effective.blue    += own_targets * sc.blue;
        effective.black   += own_targets * sc.black;
        effective.red     += own_targets * sc.red;
        effective.green   += own_targets * sc.green;
    }
    // {X} is paid as generic mana, once per {X} pip (Crackle {X}{X}{X} -> 3X). Gated on the card
    // actually HAVING {X}: chosen_x is also the searched MODE COUNT for a modal split (Unite the
    // Coalition, modal_choose_n) whose cost is fixed -- charging it as X made the executor's
    // effective cost {2+S}WUBRG while the search's apply (correctly) priced S free, so the
    // committed cast failed at payment and the whole main silently dropped (the FiveColour
    // fd-diverge class: realized_win 6-8 vs predicted 5). Byte-identical for every real {X}
    // spell (they all have has_x).
    if (chosen_x > 0 && def->card.m_mana_cost.has_x)
    {
        const int pips = CastXPips(*def, state);   // surge (live once a spell was cast this turn): one {X}
        effective.generic += chosen_x * pips;
        // Crackle: derive the discount from the declared count (lockstep with enumeration + rollout).
        // Gargos-style reductions on the TOTAL (CR 601.2f) + Hinata: the one shared X discount.
        effective.generic = std::max(0, effective.generic
                              - XCastGenericDiscount(*def, state, chosen_x,
                                    IsCrackleCountSpell(*def) ? crackle_targets : -1));
        // X is now resolved into the generic cost: drop the {X} symbol so ToString()
        // prints the actual mana paid (e.g. "{4}{R}{R}") and not a stray "{X}" on top.
        effective.has_x  = false;
        effective.x_pips = 0;
    }
    if (def->params.tooth_and_nail && chosen_x == 2) { effective.generic += 2; }
    if (mana_waived)
    {
        FreeCastAdditionalMana selected;
        selected.announced_number = hand_card_number;
        selected.splice_count = splice_count;
        selected.replicate_count = std::max(0, replicate_count);
        selected.strive_targets = std::max(0, own_targets);
        selected.entwine = chosen_x == 2;
        effective = EffectiveFreeCastSpellCost(*def, state, selected);
    }
    // Convoke (Chord of Calling): the committed taps reduce this cast's cost -- the SAME shared
    // reduction the enumeration emitted (5d dropped-cast bug: pricing the FULL cost here dropped
    // a mana-legal convoke cast after its bodies were already tapped).
    // Cast-time convoke (Markov Baron or Sprout Swarm) is NOT reduced here: its bodies tap at the payment below
    // and the cost comes down by the bodies actually tapped (ConvokeCastTaps; Vampires sweep item A).
    if (def->params.convoke && (convoke_green > 0 || convoke_other > 0) && !ConvokeTapsAtCast(def))
    { ApplyConvokeReduction(effective, convoke_green, convoke_other, ConvokePipColor(*def)); }
    // Phyrexian ({G/P} -- Birthing Pod's cast): the variant's life-paid pips come OFF the
    // recomputed cost, the SAME strip the enumeration and rollout applied (lockstep); the life
    // itself is deducted after TapForCost succeeds, below.
    // Spellskite's {U/P} on a redirected trick (CastRiders::trick_redirect): the SAME pip the
    // enumeration and the rollout's apply_one bill (AddSpellRedirectPip), before the life strip.
    if (riders.trick_redirect != 0) { AddSpellRedirectPip(effective); }
    if (phyrexian_life > 0) { effective.StripPhyrexianForLife(phyrexian_life / 2); }
    // DELVE (Treasure Cruise / Dig Through Time): `effective` is the max-delve price on the live graveyard; a pinned
    // smaller count pays the difference in mana. Count fixed before the payment, cards exiled by PayDelve once the
    // mana half is committed (lockstep with the rollout's apply_one).
    const int cast_delve_k = DelveExileCount(*def, state, riders.delve_exile);
    effective.generic += DelveAddBack(*def, state, riders.delve_exile);
    // Twobrid ({2/B} -- Beseech): the variant's coloured pips replace {2} each, the SAME conversion
    // the enumeration and the rollout's apply_one applied (lockstep).
    if (twobrid_colored > 0) { effective.PayTwobridWithColor(twobrid_colored); }
    // Scaled divided-damage spell (Magma Opus): recompute the committed-face cost from the archetype's
    // model on the CURRENT board, matching the enumeration/rollout (which price the same committed face
    // the same way) -> lockstep. Only a scaled Magma variant sets crackle_targets >= 0 on a
    // damage_divided spell; every other cast keeps the EffectiveCost above (byte-identical).
    if (!mana_waived && def->params.damage_divided && crackle_targets >= 0)
    {
        for (const ScaledCastVariant& v : ResolveProvider(state).ScaledCastVariants(state, *def))
        { if (v.face == crackle_targets) { effective = v.cost; break; } }
    }
    // REMAND rider: the Remand is paid in X's ONE bill (lockstep with apply_one and the enumeration's
    // combined Action::cost). X's own cost is kept for the log line.
    const ManaCost x_effective = effective;
    // MANA SPENT (FireOnCastTriggers' contract; rollout twin: apply_one's cast_mana_spent): X's own bill, before
    // the Remand rider joins it, less the creature-spell convoke taps below; a free / Fireblast / alternative-
    // lifegain cast spends none (set where those are decided, below).
    int cast_mana_spent = x_effective.ManaValue();
    ManaCost remand_cost;
    if (remand_def != nullptr)
    {
        AddRemandRiderCost(remand_cost, state, remand_name.str(),
                           CounterTargetManaValue(*def, chosen_x), tutor_target == "buyback:counter");
        AddManaCost(effective, remand_cost);
        if (remand_chain_def != nullptr) { AddRemandRiderCost(effective, state, remand_chain_name.str()); }
    }
    // Maelstrom Archangel: spend a banked free cast (mirror of the rollout's prep_free +
    // cascade_free arm). Consumed here so exactly this cast skips payment; a stranded marker
    // (bank empty) falls through to the normal paid attempt below, matching apply_one.
    bool spend_free = IsFireblastAlternative(*def, tutor_target)
                   || IsArchiveTrapAlternative(*def, state, tutor_target);
    if (!spend_free && free_cast && !riders.cast_from_top && riders.gy_cast_source_id < 0
        && !hand_card_p->m_is_staged && state.free_casts_available > 0)
    {
        spend_free = true;
        --state.free_casts_available;
    }
    if (IsFireblastAlternative(*def, tutor_target)
        && !PayFireblastAlternative(state, state.active_player_index, tutor_target)) { return; }
    bool haste_from_mana = false;   // Generator Servant's rider, set at the payment below
    if (alt_lifegain > 0 || spend_free) { cast_mana_spent = 0; }
    if (alt_lifegain > 0)
    {
        // Alternative cost: pay no mana; instead the payload's players gain alt_lifegain life
        // (-> damage with a Tainted Remedy / Plague Drone in play; "each other player" cards
        // hit both 2HG heads + gift the partner -- see ApplyAltLifegainPayload). Paid at cast.
        ApplyAltLifegainPayload(state, state.active_player_index, def, alt_lifegain);
    }
    else if (!spend_free)
    {
        if (BpTraceEnabled() && !m_in_rollout)
        { BpTraceCast("exec", state, def->card.m_name.str(), effective, def->card.IsCreature()); }
        // Audit-only: the untapped-board total BEFORE the attempt, to split a colour shortfall from a
        // real total-mana shortfall at the drop below. Not computed in a normal run.
        const int audit_have = AffordAuditOn()
                             ? AvailableManaPool(state).Total() + state.floating_mana.Total() : 0;
        if (AffordAuditOn()) { g_afford_real_attempts.fetch_add(1, std::memory_order_relaxed); }
        // MTG_SPASM_UNTAP_LITERAL phase 3: tap ahead into the float before paying an untap
        // ritual (lockstep twin of the rollout apply's call -- see RitualTapAheadIntoFloat).
        // `available` EXCLUDES floating, so the pre-computed snapshot would double-count the
        // just-tapped sources for the remainder of this one payment; re-derive it.
        // A failed untap-ritual payment rolls its tap-ahead back (TapAheadUndo; rollout twin: apply_one).
        TapAheadUndo _tau;
        if (def->params.untap_x_mana_sources && SpasmUntapLiteralOn())
        {
            bool valid_taps = true;
            _tau.Run(state, state.active_player_index, [&]
            { valid_taps = RitualTapAheadIntoFloat(state, chosen_x, &effective, riders.ritual_taps, &g_line_unpaid_cost); });
            if (!valid_taps) { return; }
            {   // MTG_EXEC_TAP_TRACE: the tap-ahead's float (diagnosis only, default off)
                static const bool s_tr = EnvOn("MTG_EXEC_TAP_TRACE");
                if (s_tr)
                {
                    const ManaPool& f = state.floating_mana;
                    std::fprintf(stderr, "[exec-tap] T%d tap-ahead for %s X=%d -> float{w%d u%d b%d r%d g%d c%d *%d}\n",
                                 state.turn_number, def->card.m_name.str().c_str(), chosen_x,
                                 f.white, f.blue, f.black, f.red, f.green, f.colorless, f.wild);
                }
            }
            available = AvailableManaPool(state);
        }
        // Same manoeuvre for an ETB-untap creature (Peregrine Drake / Cloud of Faeries): its
        // resolution untaps up to N lands, so tapping N ahead into the float makes the refund real
        // and lets the rest of the turn spend it. Lockstep twins in ApplyPlanDirect's cast branch
        // and SubsetPayableSequential -- all four worlds tap ahead or none do, or the executor
        // realises a different board than the plan priced ([fd-diverge]).
        if (def->params.etb_untap_lands > 0)
        {
            _tau.Run(state, state.active_player_index, [&] {
                EtbUntapTapAheadIntoFloat(state, state.active_player_index, def->params.etb_untap_lands,
                                          ColoredPipReserveMask(def->card.m_mana_cost),
                                          &def->card.m_mana_cost, &g_line_unpaid_cost);
            });
            available = AvailableManaPool(state);
        }
        // Sac-fodder-first (MTG_SAC_FODDER_PAYS): lockstep twin of the rollout's apply-cast
        // publish -- the additional-cost victim (own_targets) pays before any other source.
        // A sacrifice-a-LAND cast's predicted victim pays first too (SacLandPayVictim; the rollout
        // twin is apply_one's identical publish).
        PaySacVictimScope _psv(em_cast ? em_victim   // the emerge victim taps for this cast, then dies
            : HasSacCreatureAdditionalCost(def->params)
            ? SacCostPayVictimId(state, def->params, own_targets)
            : (def->params.sacrifice_land ? SacLandPayVictim(state, effective) : 0));
        // Phyrexian life gate (before the tap, which mutates): the payment must leave us alive.
        // Mirrors the rollout apply's gate exactly -- an unpayable life half drops the cast.
        if (phyrexian_life > 0
            && state.players[state.active_player_index].life <= phyrexian_life)
        {
            return;
        }
        // Toxic Deluge's "pay X life" additional cost: the same must-leave-us-alive gate (rollout twin in apply_one).
        if (!AllCreaturesMinusXLifePayable(state, state.active_player_index, *def, chosen_x)) { return; }
        // "Sacrifice a creature" with NO creature left (the generic route): the spell cannot be cast
        // (CR 601.2h) -- drop it before any mana moves. Twin of the rollout apply's identical gate.
        if ((SacCreatureCostFoldsByReadiness(def->params)
             && !SacReadinessVictimAvailable(state, state.active_player_index))
            || (em_cast && em_victim <= 0))   // emerge with no creature to sacrifice (never the hard cast)
        {
            return;
        }
        // RESERVE THE AURA'S OWN HOST across its payment -- the executor twin of the rollout
        // apply's reservation (see apply_one) and of both payability walks. Which land pays for a
        // land Aura and which land carries it are the same scarce resource: spending the declared
        // host on the Aura's own cost strands the follow-up cast the Aura was played to enable
        // (USER, EDF seed 2 T2 -- Wild Growth on Conservatory, then Eladamri's Call off the host's
        // {W}+bonus {G}). Retried UNRESERVED on failure, so this can only ever ADD realised casts.
        // An awaken spell likewise prefers to pay from other lands, preserving its target's
        // haste attack when possible. Retry without the hold if that land is needed to pay.
        // `available` is re-derived around the reservation exactly like the tap-ahead blocks above
        // (a failed TapForCost restores the board atomically).
        int reserved_host = -1;
        if (((def->params.is_land_aura && def->params.land_aura_extra_mana > 0
              && AuraHostHoldKeepsLine(state, def->card, enchant_target, effective, def->card.IsCreature()))
              || riders.awaken)
            && enchant_target > 0)
        {
            for (Permanent& lp : state.battlefield)
            {
                if (lp.controller_index != state.active_player_index || lp.tapped) { continue; }
                if (!lp.card.IsLand() || lp.card.m_number != enchant_target) { continue; }
                lp.tapped = true; reserved_host = enchant_target; break;
            }
            if (reserved_host > 0) { available = AvailableManaPool(state); }
        }
        // CAST-TIME CONVOKE (lockstep twin of apply_one): tap the arm's bodies on the
        // board as it stands now and reduce by what was tapped; untapped again if the payment fails.
        ConvokeCastTaps _cv;
        const int cv_before = effective.ManaValue();
        _cv.Tap(state, state.active_player_index, *def, convoke_green, convoke_other, effective);
        cast_mana_spent = std::max(0, cast_mana_spent - (cv_before - effective.ManaValue()));   // a tapped body is not mana
        SpellSubtypePayScope _ssps(&def->card);   // see the Giada note at the other cast site
        // GENERATOR SERVANT: a creature SPELL spends one haste-tagged {C} on its own bill first --
        // the executor twin of apply_one's take (TakeHasteFloatForCreatureSpell). `effective` stays
        // the full bill for the line-hold accounting below. A bestowed cast is an Aura spell.
        // FORBIDDEN ORCHARD BEFORE A CREATURE-COUNT COST (rollout twin: apply_one): an Orchard this payment would
        // tap is tapped BEFORE the cast instead, so its Spirit lowers Blasphemous Act's cost (CR 601.2f). A fold,
        // see OrchardPreTapForCreatureCost. Printed-cost route only.
        if (!riders.miracle && gy_cast_src < 0 && !evoke && !em_cast && !riders.awaken && riders.face_down == 0)
        {
            const int orchard_cut = OrchardPreTapForCreatureCost(state, *def, effective, def->card.IsCreature());
            if (orchard_cut > 0)
            {
                cast_mana_spent = std::max(0, cast_mana_spent - orchard_cut);
                available = AvailableManaPool(state);
            }
        }
        ManaCost pay_bill = effective;
        NoteLineHasteTakerCast(*def, bestow, effective);   // MTG_SERVANT_HASTE_KEEP (rollout twin: apply_one)
        NoteLineNoncreatureCast(*def);   // MTG_LINE_NC_LEFT (rollout twin: apply_one)
        NoteLineSeqCast(*def);           // MTG_LINE_SEQ_REST (rollout twin: apply_one)
        haste_from_mana = def->card.IsCreature() && !bestow && TakeHasteFloatForCreatureSpell(state, pay_bill);
        bool paid_ok = false;
        {
            ScarceHeldOnlyScope _sho(reserved_host > 0);   // the scarce hold outranks the host's (ManaPayment.h)
            PayReservedHostScope _prh(reserved_host);   // the rest walk releases it (MTG_LINE_SEQ_LAND_AURA)
            // A power doubler pays through the shared combat-payment hook (MTG_DOUBLER_COMBAT_PAY; rollout twin:
            // apply_one). It swaps the float, so `available` is re-derived around it.
            if (DoublerCastPay(state, *def, hand_card_number,
                               [&] { available = AvailableManaPool(state);
                                     return TapForCost(state, pay_bill, available, def->card.IsCreature()); },
                               paid_ok))
            {
                available = AvailableManaPool(state);
                static const bool s_dbl_trace = EnvOn("MTG_DBL_CP_TRACE");   // diagnostic only
                if (s_dbl_trace)
                {
                    const GameState::DblCombatPay* cp = DblCpLive(state);
                    std::fprintf(stderr, "[dbl-cp] exec T%d pay %s #%d paid=%d combat=%d rollout=%d\n", state.turn_number,
                                 def->card.m_name.c_str(), hand_card_number, paid_ok ? 1 : 0,
                                 cp != nullptr ? cp->last_combat : -1, m_in_rollout ? 1 : 0);
                }
            }
            else { paid_ok = TapForCost(state, pay_bill, available, def->card.IsCreature()); }
        }
        if (reserved_host > 0)
        {
            SetPermTapped(state, state.active_player_index, reserved_host, false);
            available = AvailableManaPool(state);
            if (!paid_ok) { paid_ok = TapForCost(state, pay_bill, available, def->card.IsCreature()); }
        }
        if (!paid_ok && haste_from_mana) { UndoHasteFloatTake(state); haste_from_mana = false; }
        if (!paid_ok)
        {
            if (_tau.Restore()) { available = AvailableManaPool(state); }   // the board the caller sees again
            if (BpTraceEnabled() && !m_in_rollout) { std::fprintf(stderr, "[bp-pay]    -> FAILED\n"); }
            if (!m_in_rollout) { m_real_drop_this_pass = true; }   // MTG_EXEC_DROP_REPLAN input
            // SERVER-TRUTH RESOLUTION: a declared cast that cannot be paid is dropped (left in hand).
            // Mirrors ApplyPlanDirect::apply_one's drop in the rollout. Audit-only bookkeeping; see the
            // stranded-accelerant detector in GameLogger.h for why the ACCELERANT drops are the ones
            // that matter (a plain drop is benign optimism; a dropped ritual/rock strands the payoff).
            if (AffordAuditOn())
            {
                g_afford_real_fails.fetch_add(1, std::memory_order_relaxed);
                const bool colour_short = audit_have >= effective.ManaValue();
                NoteDroppedCast(def->card.m_name.str(),
                                IsManaRitual(*def)
                                    || (def->params.mana_rock && !def->card.IsCreature()),
                                colour_short);
                // ...and its NUMBER, so a later Equip in this same plan can tell that the host it
                // was co-selected against never arrived (see the stranded-equip note in
                // GameLogger.h). Audit-only, like every other line in this block.
                NoteDroppedCastNumber((*hand_card_p).m_number);
                if (AffordAuditLevel() >= 2)
                {
                    const ManaPool rem = AvailableManaPool(state);
                    std::string untapped, tapped;
                    for (const Permanent& sp : state.battlefield)
                    {
                        if (sp.controller_index != state.active_player_index) { continue; }
                        const CardDefinition* sd = CardDatabase::Instance().LookupCached(sp.card);
                        if (!sd) { continue; }
                        const bool src = (sd->tmpl == CardTemplate::BasicLand)
                                      || (sd->tmpl == CardTemplate::ManaDork) || sd->params.mana_rock;
                        if (!src) { continue; }
                        (sp.tapped ? tapped : untapped) += sp.card.m_name.str() + ",";
                    }
                    std::fprintf(stderr,
                                 "[afford-drop] t%d %-24s cost=%-12s %s  pool[W%d U%d B%d R%d G%d C%d wild%d]"
                                 "  UNTAPPED{%s}  TAPPED{%s}\n",
                                 state.turn_number, def->card.m_name.str().c_str(),
                                 effective.ToString().c_str(),
                                 colour_short ? "COLOUR-short" : "total-short ",
                                 rem.white, rem.blue, rem.black, rem.red, rem.green,
                                 rem.colorless, rem.wild, untapped.c_str(), tapped.c_str());
                }
            }
            return;
        }
        _tau.Commit();  // the tap-ahead stands: the ritual is cast
        _cv.Commit();   // the convoke bodies stay tapped (and the event names them)
        // ...and the life half of a phyrexian payment, now that the mana half is committed
        // (CR 601.2h; lockstep twin of the rollout apply's deduction).
        if (phyrexian_life > 0)
        { state.players[state.active_player_index].life -= phyrexian_life; }
        // ...and Toxic Deluge's X life (an additional cost; rollout twin in apply_one).
        PayAllCreaturesMinusXLife(state, state.active_player_index, *def, chosen_x);
        // ...and delve's exiled cards (part of the same payment; rollout twin in apply_one).
        PayDelve(state, state.active_player_index, *def, cast_delve_k);
        // Paid, so the line no longer owes it -- the executor half of ApplyPlanDirect's identical
        // decrement, keeping the mid-line replicate gate below in lockstep with the rollout's.
        SubManaCost(g_line_unpaid_cost, effective);
        // A PINNED replicate count is part of THIS cast's bill (Action::cost = effective + k x
        // printed) while the payment above spends only the effective half -- so the k x printed must
        // come off the hold here or the sink gate below can never clear it. Lockstep twin of
        // ApplyPlanDirect's identical decrement; inert when nothing pinned a count.
        if (!mana_waived && replicate_count > 0)
        {
            ManaCost rep_share;
            for (int c = 0; c < replicate_count; ++c)
            { AddManaCost(rep_share, def->card.m_mana_cost); }
            SubManaCost(g_line_unpaid_cost, rep_share);
        }
    }
    if (!announcement)
    {
        hand_card_p = nullptr;
        for (Card& card : cast_zone)
        { if (card.m_number == hand_card_number) { hand_card_p = &card; break; } }
        if (hand_card_p == nullptr) { return; }
    }

    if (m_logger)
    {
        // chosen_x is the resolved X for {X} spells; pass -1 when the spell has no {X}
        // so the viewer only annotates "X=N" where it is meaningful.
        //
        // X=0 IS a meaningful value and is logged as 0, not elided. The old test also required
        // `chosen_x > 0`, which made "cast at X=0" indistinguishable in a game log from "this
        // card has no X" -- and X=0 is a real, common line (Luxurious Libation for {G}: no pump,
        // one Citizen per copy). That elision cost real diagnosis time: establishing that the
        // Libation was cast at X=0 in 172 of 172 casts needed an MTG_UNPRUNED run to prove the
        // field flowed at all, because absence was ambiguous. GameLogger's digest deliberately
        // keeps folding the OLD expression, so this changes what the log SAYS, never what the
        // engine DID -- every existing fingerprint is preserved byte for byte.
        // Toxic Deluge's X is LIFE (no {X} in its cost) but it is the whole difference between its casts, so it is
        // logged too -- only when X > 0, so the X = 0 cast (Unpredictable Cyclone's Remand-only Deluge) logs exactly
        // as before. The digest folds X > 0 here, i.e. two Deluge casts at different X are different play.
        int logged_x = (def->card.m_mana_cost.has_x
                        || (def->params.pay_x_life_all_creatures_minus_x && chosen_x > 0)) ? chosen_x : -1;
        // Resolve the spell's targets to stable descriptors (card identity + controller),
        // so the viewer can show e.g. Crackle -> opponent, removal -> a specific creature.
        std::vector<GameLogger::TargetDesc> tgts;
        for (const Target& t : entry.targets)
        {
            GameLogger::TargetDesc d;
            if (t.type == Target::Type::Player)
            {
                d.kind = "player";
                d.who  = (t.player_index == state.active_player_index) ? "you" : "opponent";
            }
            else if (t.type == Target::Type::Permanent
                     && t.permanent_index >= 0
                     && t.permanent_index < static_cast<int>(state.battlefield.size()))
            {
                const Permanent& tp = state.battlefield[t.permanent_index];
                d.kind      = "permanent";
                d.who       = (tp.controller_index == state.active_player_index) ? "you" : "opponent";
                d.card_num  = tp.card.m_number;
                d.card_name = tp.card.m_name;
            }
            else { continue; }
            tgts.push_back(std::move(d));
        }
        if (entry.soulfire_targets)
        {
            tgts.clear();
            for (int target : *entry.soulfire_targets)
            {
                GameLogger::TargetDesc d;
                if (target < 0)
                {
                    d.kind = "player";
                    d.who = target == TARGET_SELF_FACE ? "you" : "opponent";
                }
                else
                {
                    const auto found = std::find_if(state.battlefield.begin(), state.battlefield.end(),
                        [&](const Permanent& p) { return p.card.m_number == target; });
                    if (found == state.battlefield.end()) { continue; }
                    d.kind = "permanent";
                    d.who = found->controller_index == state.active_player_index ? "you" : "opponent";
                    d.card_num = found->card.m_number;
                    d.card_name = found->card.m_name;
                }
                tgts.push_back(std::move(d));
            }
        }
        m_logger->LogCastSpell((*hand_card_p).m_number, (*hand_card_p).m_name,
                               alt_lifegain > 0 ? ("(alt: opp +" + std::to_string(alt_lifegain) + ")")
                                                : x_effective.ToString(),
                               logged_x, tgts);
    }

    if (def->params.sacrifice_land)
    {
        // DELEGATED to the shared PerformSacrificeLandCost (SpellEffects.h) -- which since the
        // 2026-08-26 mana overhaul consumes the searched sac pin (Plan::sac_pins) itself, applies
        // the provider ranking (tapped-first; MTG_SAC_SPAWN_LAND_LAST puts a token-spawn land last)
        // and clamps a duplicate ordinal exactly as the open-coded copy here did. So this is the
        // SAME decision, not a competing one -- it just stops being a second implementation of it.
        //
        // That matters for the reason the overhaul's own note gives ("two open-coded copies of one
        // sacrifice rule is exactly the lockstep hole cg30 exposed"): a private copy is a private
        // DECISION. This site never consulted `g_play_sacrifice_chooser`, so a human at the viewer
        // could not pick the land, and it skipped FireSacrificeWatchers. Both are inert for
        // autonomous play -- the chooser is null there, and no deck pairs Slaughter-Priest with a
        // sac-land card -- which is why folding the sites is byte-identical rather than a play
        // change (verified against the post-overhaul ground truth, not assumed).
        //
        // The one shape that differs is unreachable: with lands present but an EMPTY ranking the
        // old copy sacrificed lands.front() while the helper sacrifices nothing. Every provider
        // returns a permutation of its input, so an empty ranking cannot arise from a non-empty one.
        //
        // Position is load-bearing and unchanged: an additional cost is paid at CAST time, before
        // resolution (CR 601.2h), so a Crop Rotation's fetched land is never a legal victim.
        PerformSacrificeLandCost(state, (*hand_card_p).m_name.str());
    }
    if (IsWalkBuyback(*def, tutor_target)
        && !PayWalkBuyback(state, state.active_player_index, tutor_target)) { return; }

    // Natural Order: "sacrifice a green creature" additional cost, paid at cast (CR 601.2h) --
    // the searched victim rides own_targets (the soulfire int, reused as a card m_number here);
    // its dies-triggers (Worldspine tokens + shuffle-back, Vaultborn copy) resolve before the
    // spell does. Lockstep with the rollout's apply_one branch.
    // The generic route (sac_additional_creature: Diabolic Intent, Culling the Weak) pays at this
    // same site; its rollout twin is apply_one's generic site right after the hand erase.
    if (HasSacCreatureAdditionalCost(def->params))
    {
        PerformSacrificeCreatureCost(state, (*hand_card_p).m_name.str(),
                                     def->params.sac_additional_creature_color, own_targets,
                                     SacCreatureCostFoldsByReadiness(def->params));
    }
    // EMERGE: the resolved victim (asked already in human play -> chooser muted) dies HERE, with the mana and
    // before FireOnCastTriggers -- a Herald of Ilharg / Raggadragga victim never sees this cast. Twin: apply_one.
    if (em_cast && em_victim > 0)
    {
        SacChooserMute _mute;
        PerformSacrificeCreatureCost(state, (*hand_card_p).m_name.str(), std::string{}, em_victim,
                                     /*readiness_route=*/true);
    }

    // REMAND: keep the physical card -- a countered X goes back to its owner's hand under its own number.
    Card remand_x_card;
    if (remand_def != nullptr) { remand_x_card = (*hand_card_p); }
    const int pitch_cast_number = (*hand_card_p).m_number;   // `hand_card` dies with the erase below
    // Lurrus: the cast is paid, so its permission is spent (apply_one spends at the same point).
    if (gy_cast_src >= 0) { ConsumeGyCastPermission(state, state.active_player_index, gy_cast_src); }
    if (!announcement)
    {
        cast_zone.erase(std::find_if(cast_zone.begin(), cast_zone.end(),
            [hand_card_number](const Card& card) { return card.m_number == hand_card_number; }));
    }
    // ...and the PITCH half of the evoke cost (validated before payment above): exile the pinned red
    // card -- any copy of that name other than the cast card (lockstep twin of apply_one).
    if (cast_pitch)
    {
        PerformEvokePitchCost(state, state.active_player_index, pitch_name.str(),
                              def->params.evoke_exile_color, pitch_cast_number,
                              def->card.m_name.str());
    }

    // Replicate: if the card (or a lord on the battlefield) grants replicate to this
    // creature type, pay the mana cost additional times before resolving to create token
    // copies. These copies enter the battlefield when the spell resolves (simplified here
    // as immediate ETB after the first copy enters via EffectHandler).
    // Note: replicate copies are queued now but actually enter after stack resolution;
    // for the goldfishing sim we pre-emptively record them so they count toward combat.
    std::vector<Card> replicate_tokens;
    if (def->card.IsCreature()
        && CanReplicate(*def, state.battlefield, state.active_player_index))
    {
        // Replicate cost = printed mana cost (CR 702.56a), not the effective cast cost.
        ManaCost rep_cost = def->card.m_mana_cost;
        ManaPool remaining = AvailableManaPool(state);
        // MTG_REPLICATE_TRACE: DIAGNOSTIC (no play change). Replicate is spent GREEDILY, and unlike
        // firebreathing -- whose pool is a by-value copy, which is what made greedy-max provably
        // dominant there -- this TAPS REAL SOURCES. So every extra copy competes with the rest of
        // the turn. Greedy-max is only dominant if nothing else wanted that mana. This counts hand
        // cards that WERE payable before the loop and are NOT after it: trades the search never
        // got offered. Zero => the firebreathing argument transfers and there is nothing to search.
        static const bool s_rep_trace = EnvOn("MTG_REPLICATE_TRACE");
        const ManaPool rep_pool_before = remaining;
        // The trace's own question, answered: 34 of 50 events squeezed a hand card (slivers, 200
        // games), so greedy-max was NOT dominant. Each copy must now clear its cost PLUS what the
        // committed line still owes -- the lockstep twin of ApplyPlanDirect's replicate gate.
        const ManaCost rep_gate = SinkCostWithLineHold(rep_cost);
        // PINNED BY THE PLAN (replicate_count >= 0): the count was chosen at queue time and its mana
        // is already in this cast's bill, so make exactly k -- never the greedy max. Lockstep twin of
        // ApplyPlanDirect's apply_one gate, so a plan the rollout scored with k copies executes with
        // k copies. -1 (autonomous play, every deck without a replicate variant) keeps the greedy.
        const int rep_cap = replicate_count;
        while ((rep_cap < 0 || static_cast<int>(replicate_tokens.size()) < rep_cap)
               && (mana_waived || remaining.CanPay(rep_gate)))
        {
            if (!mana_waived && !TapForCost(state, rep_cost, available, true)) { break; }
            remaining = AvailableManaPool(state);
            replicate_tokens.push_back(def->card);
        }
        // Path attribution (diagnostic only): two replicate implementations exist -- this one and
        // ApplyPlanDirect's apply_one -- and which one a given mode actually runs is not obvious from
        // the call graph. Print unconditionally when replicate is AVAILABLE (not only when copies
        // were made) so "no line" means "this path did not run", never "this path made zero copies".
        if (s_rep_trace)
        {
            std::cerr << "[rep-trace] path=aiengine turn=" << state.turn_number << " "
                      << def->card.m_name.str() << " pinned=" << rep_cap
                      << " copies=" << replicate_tokens.size() << "\n";
        }
        if (s_rep_trace && !replicate_tokens.empty())
        {
            int squeezed = 0;
            for (const Card& h : state.ActivePlayer().hand)
            {
                const CardDefinition* hd = CardDatabase::Instance().LookupCached(h);
                if (!hd) { continue; }
                const ManaCost& hc = hd->card.m_mana_cost;
                if (rep_pool_before.CanPay(hc) && !remaining.CanPay(hc)) { ++squeezed; }
            }
            std::cerr << "[rep-trace] turn=" << state.turn_number << " " << def->card.m_name.str()
                      << " copies=" << replicate_tokens.size()
                      << " squeezed_hand_cards=" << squeezed << "\n";
        }
        if (m_logger && !replicate_tokens.empty())
        {
            m_logger->LogAbility(def->card.m_number, def->card.m_name,
                                 "replicate \xc3\x97" + std::to_string(replicate_tokens.size()));
        }
    }

    // STORM counter (Dragonstorm): the spell is now cast (about to go on the stack). Count it ONCE
    // per CastSpellFromHand invocation -- a spliced Desperate Ritual is ONE base cast (the k spliced
    // copies stay in hand, not cast). Mirrors TurnSolver::apply_one's increment (lockstep) so the
    // executor's storm count matches the searched line. Read only by Dragonstorm's EffectHandler
    // resolution + folded into no state key -> byte-identical for every non-storm deck.
    ++state.spells_cast_this_turn;
    state.mv_cast_this_turn += def->card.m_mana_cost.ManaValue();   // CFT damage accumulator (lockstep pair)
    // The main-2 stager stamp (GameState::m2_stage_turn; a no-op unless a stages_cards cast in the
    // post-combat main of a deck whose provider restricts main 2). Lockstep twin: TurnSolver's
    // apply_one, at the same per-cast site.
    if (m_exec_post_combat) { NoteMain2StagerCast(state, *def); }

    // Maintain the "one more spell" budget in lockstep with TurnSolver::apply_one (same per-cast site):
    // a non-restrictor spends one (when a budget is active); the restrictor (Irencrag) installs its own
    // (decrement FIRST -- its cast is governed by any prior budget checked above -- then min). Inert
    // (budget stays -1) for every deck without a max_casts_after card.
    if (state.casts_remaining_this_turn > 0) { --state.casts_remaining_this_turn; }
    // (A REMANDED restrictor never resolves, so it installs nothing -- lockstep with apply_one.)
    if (def->params.max_casts_after >= 0 && !remand_countered)
    {
        state.casts_remaining_this_turn =
            (state.casts_remaining_this_turn < 0)
                ? def->params.max_casts_after
                : std::min(state.casts_remaining_this_turn, def->params.max_casts_after);
    }

    entry.haste_from_mana = haste_from_mana;   // Generator Servant: EnterBattlefield grants temp_haste
    const int cast_number = entry.source.m_number;   // the ripple entries' "own spell" number (PushCastTriggers)
    if (announcement)
    {
        if (!announcement->SetEntry(entry) || !announcement->Commit()) { return; }
    }
    else { state.stack.push_back(std::move(entry)); }
    free_source_claim.Commit();

    // Paying life to zero is legal, but the SBA ends the game before any CAST
    // trigger or spell can resolve. The paid cast remains committed on the stack.
    if (SelfHasLostUnderModel(state)) { return; }
    // On-cast triggers fire when the spell is cast (CR 603.3), before it resolves.
    int ascension_copies = 0;
    FireOnCastTriggers(state, *def, cast_mana_spent, &ascension_copies);
    FireProwess(state, *def);
    // Real-stack cast triggers (cascade instances, demonstrate): pushed ABOVE the spell entry
    // so they -- and the free casts they make -- resolve BEFORE the spell itself (CR 601.2i /
    // 702.85a). This is what makes cascade fire on CREATURE casts. No-op for every card
    // without a cast-trigger param -> byte-identical elsewhere.
    // RIPPLE: this hard cast starts its own chain, so its searched pins (Action::ripple_*, via the riders)
    // become the chain script BEFORE the triggers go on the stack (lockstep twin: apply_one's stamp).
    // deck_has_ripple false -> a no-op.
    StampRippleScript(state, *def, riders.ripple_pinned, riders.ripple_reveals, riders.ripple_take_cap,
                      riders.ripple_mask, riders.ripple_decline, riders.ripple_free_tutor,
                      riders.ripple_free_victim);
    EffectHandler::PushCastTriggers(state, *def, state.active_player_index, cast_number,
                                    ascension_copies, riders.ascension_copy_count);
    FlushNoncombatTriggersAtPriorityBoundary(state);
    if (SelfHasLostUnderModel(state)) { return; }

    // Push replicate token copies onto the stack so they enter the battlefield when
    // the stack resolves (EffectHandler will call EnterBattlefield for each).
    for (const Card& tok : replicate_tokens)
    {
        StackEntry tok_entry;
        tok_entry.type             = StackEntry::EntryType::Spell;
        tok_entry.source           = tok;
        tok_entry.controller_index = state.active_player_index;
        state.stack.push_back(std::move(tok_entry));
    }

    // ---- REMAND (Action::remand_by) -- executor twin of apply_one's REMAND block ----------------------
    // X is on the stack with its cast triggers fired. With priority, we cast the Remand targeting it;
    // the passive opponent passes, so the Remand -- top of the stack -- resolves NOW: X leaves the stack
    // for its owner's hand (unless it can't be countered: then it stays and resolve_now() resolves it
    // after), and the Remand draws. The shared CastAndResolveRemand is the rollout's own call. (The
    // remand-eligible X never pushes a cast trigger or a replicate copy above itself -- CollectActions
    // excludes cascade / demonstrate / replicate -- so the Remand is the only thing between X and the top.)
    if (remand_def != nullptr && remand_chain_def != nullptr)
    {
        // REMAND-ON-REMAND: A on X, B on A; B resolves (A to hand, B draws), X stays on the stack and
        // resolve_now() resolves it -- the can't-be-countered shape. Shared body: CastAndResolveRemandChain.
        Card a_card, b_card;
        const std::size_t before_draw =
            CastAndResolveRemandChain(state, state.active_player_index, *remand_chain_def, *remand_def,
                                      m_exec_post_combat, &a_card, &b_card);
        m_last_cast_remanded = true;
        if (m_logger)
        {
            m_logger->LogCastSpell(a_card.m_number, a_card.m_name,
                                   EffectiveCost(*remand_chain_def, state).ToString() + " (target: "
                                   + def->card.m_name.str() + ")");
            m_logger->LogCastSpell(b_card.m_number, b_card.m_name,
                                   remand_cost.ToString() + " (target: " + a_card.m_name.str()
                                   + ", countered to hand)");
            const Player& cp = state.players[state.active_player_index];
            for (std::size_t hi = before_draw; hi < cp.hand.size(); ++hi)
            { m_logger->LogDraw(cp.hand[hi].m_number, cp.hand[hi].m_name); }
        }
    }
    else if (remand_def != nullptr)
    {
        if (remand_countered)
        {
            const int x_number = remand_x_card.m_number;
            for (auto sit = state.stack.end(); sit != state.stack.begin(); )
            {
                --sit;
                if (sit->type == StackEntry::EntryType::Spell && !sit->is_copy
                    && sit->source.m_number == x_number)
                { state.stack.erase(sit); break; }
            }
        }
        Card remand_card;
        const std::size_t before_draw =
            CastAndResolveRemand(state, state.active_player_index, *remand_def, m_exec_post_combat,
                                 remand_countered, remand_x_card, &remand_card,
                                 CounterTargetManaValue(*def, chosen_x), tutor_target == "buyback:counter");
        m_last_cast_remanded = true;
        if (m_logger)
        {
            // The Remand's own cast line (its target named in the cost text -- a TargetDesc has no
            // "spell" kind), then its draw: GameEngine::ResolveStack never sees this resolution.
            m_logger->LogCastSpell(remand_card.m_number, remand_card.m_name,
                                   remand_cost.ToString() + " (target: " + def->card.m_name.str()
                                   + (remand_countered
                                        ? (remand_def->params.counters_target_spell_to_graveyard
                                            ? ", countered to graveyard)" : ", countered to hand)")
                                        : ", can't be countered)"));
            const Player& cp = state.players[state.active_player_index];
            for (std::size_t hi = before_draw; hi < cp.hand.size(); ++hi)
            { m_logger->LogDraw(cp.hand[hi].m_number, cp.hand[hi].m_name); }
        }
    }
}

// ============================================================
// Combat / Discard
// ============================================================

std::vector<Permanent*> AIEngine::DeclareAttackers(GameState& state)
{
    // Selection is shared with the rollout (DeclareAttackerIndices, Combat.cpp); this wrapper only
    // maps the indices back to the pointer list GameEngine's signature expects.
    // Searched dork attack/hold lockstep (MTG_DORK_ATK_SEARCH, m_atk_release_pin): consume the
    // committed line's combat-variant choice for exactly this declaration. pin==1 forces the
    // collapsed-main mana hold open (the scored line attacked the held dorks); pin==0/none is
    // the natural heuristic. Never inside a rollout (its combats decide naturally).
    int pin = -1;
    if (!m_in_rollout && m_atk_release_pin >= 0) { pin = m_atk_release_pin; m_atk_release_pin = -1; }
    // pin 1 = forced RELEASE (the scored line swung the held dorks); pin 2 = forced HOLD (the
    // scored line kept an attacking dork's mana for the deferred main); pin 0/none = the natural
    // heuristic, which is what the default branch simulated.
    // pin 3 = forced release of the damage dorks an ARCHETYPE hold kept home
    // (MTG_DORK_ATK_PROVIDER_HOLD; AttackWith override 3).
    if (pin == 1) { g_dork_atk_override = 1; }
    else if (pin == 2) { g_dork_atk_override = 0; }
    else if (pin == 3) { g_dork_atk_override = 3; }
    else if (pin == 4) { g_dork_atk_override = 4; }   // Soulstoke held for the opponent's end-step window
    // Step 9e: human play's "attack with X?" for the creatures the deck's provider names (MayDeclineAttack). A
    // "keep it home" answer lands as a hold code on the state, read by AttackWith and the --force-attackers pin.
    // Inert unless the dig chooser is set (human play) and the provider names a would-attack creature.
    if (!m_in_rollout) { AskHumanAttackHolds(state); }
    std::vector<Permanent*> attackers;
    for (int idx : DeclareAttackerIndices(state))
    { attackers.push_back(&state.battlefield[idx]); }
    if (pin == 1 || pin == 2 || pin == 3 || pin == 4) { g_dork_atk_override = -1; }
    // MTG_REAL_PAY_ATTACK_PIN: a scripted pre-combat main declares the SCORED combat (the release pin above is
    // already folded into it -- PlanPaymentScript read the declaration under the plan's own variant). Every body
    // the scored board listed takes its verdict from there; one it did not list (made since) keeps the heuristic's.
    // A listed attacker that cannot attack here means the boards parted: the heuristic's set stands.
    {
        static const bool s_rpat = EnvOn("MTG_REAL_PAY_ATK_TRACE");
        if (s_rpat && !m_in_rollout)
        {
            std::string nat;
            for (const Permanent* p : attackers) { nat += std::to_string(p->card.m_number) + " "; }
            std::fprintf(stderr, "[rp-atk] T%d declare pinned=%zu natural=[%s]\n", state.turn_number,
                         m_script_atk_pin.size(), nat.c_str());
        }
    }
    if (!m_in_rollout && !m_script_atk_pin.empty())
    {
        std::vector<int> pinned;
        pinned.swap(m_script_atk_pin);
        const int active = state.active_player_index;
        std::vector<Permanent*> out;
        bool parted = false;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()) && !parted; ++i)
        {
            Permanent& q = state.battlefield[static_cast<std::size_t>(i)];
            if (q.controller_index != active || q.card.m_number == 0) { continue; }
            const int num = q.card.m_number;
            const bool listed_atk = std::find(pinned.begin(), pinned.end(),  num) != pinned.end();
            const bool listed_not = std::find(pinned.begin(), pinned.end(), -num) != pinned.end();
            const bool natural    = std::find(attackers.begin(), attackers.end(), &q) != attackers.end();
            if (listed_atk && dmgrx::AttackHeld(state, num)) { continue; }   // a hold (searched or human) stands
            if (listed_atk)
            {
                if (!CanAttackFull(q, state.battlefield, active)) { parted = true; break; }
                out.push_back(&q);
            }
            else if (!listed_not && natural) { out.push_back(&q); }
        }
        if (!parted)
        {
            // The heuristic's own declaration may hold an unnumbered body: keep it (no pin could name it).
            for (Permanent* p : attackers) { if (p->card.m_number == 0) { out.push_back(p); } }
            std::vector<Permanent*> ordered;
            for (Permanent& q : state.battlefield)
            { if (std::find(out.begin(), out.end(), &q) != out.end()) { ordered.push_back(&q); } }
            if (ordered != attackers) { manaoracle::g_real_pay_atk_pin_changed.fetch_add(1, std::memory_order_relaxed); }
            attackers.swap(ordered);
        }
    }
    return attackers;
}

Card* AIEngine::ChooseDiscard(GameState& state)
{
    Player& ap = state.ActivePlayer();
    if (ap.hand.empty())
    {
        throw std::runtime_error("ChooseDiscard called with empty hand");
    }
    // MTG_SHED_STATS; off by default. `m_in_rollout`, NOT a hard-coded false: this function is the
    // real cleanup's chooser, but GameEngine::PlayOut reaches the very same CleanupStep, so every
    // ROLLOUT playout (RolloutWinTurn, the bottoming/mulligan rollouts) lands here too. Counting
    // those as `real` inflated the number the analyzer's _ShedCensus reads to decide whether a deck
    // sheds in play at all -- dragons measured real=86 per 200 games while the g_real_resolution
    // trace, which every rollout scope clears, saw 7. Diagnostic-only; no play path reads these.
    ShedStats::Count(state, /*is_rollout=*/m_in_rollout);

    // Heuristic victim (land-outlet ammo, required-piece protection, highest-MV, staged-last): the
    // SHARED SelectCleanupDiscardIndex, so the search rollout's cleanup (TurnSolver) sheds the same
    // card and the greedy/d0 path is byte-identical. It is also the FALLBACK + the tie-break for the
    // searched pass below. required_pieces comes from this engine's profile (the rollout reads the
    // identical set via GameState::m_required_pieces, stamped in HandleMulligan).
    const std::vector<int> cand =
        ResolveProvider(state).CleanupDiscardCandidates(state, &m_profile.required_pieces);
    const int heur = cand.empty() ? -1 : cand.front();
    if (heur < 0) { return &ap.hand[0]; }
    const int hand_size = static_cast<int>(ap.hand.size());

    // LOCKSTEP (stage 1, docs/design/searched-discard-as-search-node.md): the executing plan's
    // searched shed (Plan::discard_choice via m_discard_choice_pin) decides the FIRST shed of the
    // real cleanup -- the search already chose among the provider's candidates under the same
    // assumptions the committed line encodes, so re-deciding here (probe or heuristic) would
    // deviate from the scored line. Consume-and-clear on first shed, clamped -- byte-for-byte the
    // rollout's semantics (TurnSolver::SimulateEndAndStartNextTurn). Never inside a rollout: a
    // shared-engine playout saves/restores the pin and sheds heuristically, as it always has.
    if (!m_in_rollout && m_discard_choice_pin >= 0)
    {
        const std::size_t pick = std::min(static_cast<std::size_t>(m_discard_choice_pin),
                                          cand.size() - 1);
        m_discard_choice_pin = -1;
        return &ap.hand[cand[pick]];
    }

    // SEARCHED cleanup discard (mirrors the lookahead bottomer, BottomCards): roll out a full
    // clairvoyant game for discarding each candidate (the card truly goes to the GRAVEYARD, unlike
    // bottoming which puts it on the library bottom) and keep only the discards that preserve the
    // EARLIEST win; the heuristic then breaks ties among them. This stops the myopic highest-MV rule
    // from pitching the deck's only combo payoff (e.g. Dragonstorm/Apex of Power) -- a discard that
    // strands the win rolls out to a later/no win and is excluded, while a redundant/stray card
    // (a spare Dragon, excess mana, a second payoff) preserves it.
    //   * Only with lookahead (m_lookahead_depth > 0); at d0 this is inert => byte-identical greedy.
    //   * NEVER inside a rollout (m_in_rollout): RolloutWinTurn -> GameEngine::PlayOut reaches this
    //     same cleanup, so a nested searched pass would blow up exponentially. Rollout cleanups use
    //     the heuristic (as before), so rollout labels are unchanged and this only refines the REAL
    //     top-level discard decision.
    // THE RETURNED LIST IS THE TRIAL SET (user design 2026-08-06: the heuristic decides the
    // candidates and returns a list of some size; ALL of those options are searched, no more).
    // A single-entry return (TreasureHunt's keep-set rule -- commissioned for exactly its
    // 15-25-card cleanups and, until now, never consulted here) decides the shed outright with
    // zero trial games: comparing one option to nothing is a no-op, so the rollout is skipped.
    // The base ranking returns the full hand, so generic decks keep the historical fan.
    if (!s_discard_node && s_searched_discard && LookaheadBottoming() && !m_in_rollout
        && hand_size > 1 && cand.size() > 1)
    {
        // Un-trialed entries keep INT_MAX so they can never read as win-optimal below. (best_win
        // is always <= max_turns + 1 once any trial ran, and the heuristic pick always runs.)
        std::vector<int> win_turn(hand_size, std::numeric_limits<int>::max());
        int best_win = std::numeric_limits<int>::max();
        for (int j : cand)
        {
            if (j < 0 || j >= hand_size) { continue; }
            if (win_turn[j] != std::numeric_limits<int>::max()) { continue; }   // duplicate entry
            GameState trial = state;
            {
                // THE SHARED DISCARD HOOK (Vampires A1). A madness card shed in the trial resolves at
                // once by the cleanup rule (a throwaway projection: no human is asked, nothing logs).
                std::vector<MadnessPending> mq;
                DiscardCardFromHand(trial, trial.active_player_index, j, &mq, "cleanup");
                if (!mq.empty())
                {
                    RevealLogPause _pause;
                    const MadnessHostScope _mh(&MadnessPayer(), MadnessPin{});
                    ResolvePendingMadness(trial, mq, MadnessWindow::Cleanup, MadnessPin{}, "cleanup");
                }
            }
            // Resume IN the cleanup step: the remaining sheds of this same cleanup run first (on the
            // heuristic, since m_in_rollout gates this searched pass off inside a rollout), so the
            // searched candidate is only the FIRST shed and the label is a state the real game can
            // actually reach. A plain PlayOut here would jump straight to the next turn holding the
            // whole untrimmed hand -- on Treasure Hunt that is ~20 points of phantom Land's Edge
            // ammunition, which scored every candidate a phantom turn-3 kill and cost a real T4 win
            // (gi61: T4 -> T8). See docs/design/searched-cleanup-discard.md.
            win_turn[j] = RolloutWinTurnFrom(std::move(trial), m_max_turns,
                                             GameEngine::ResumeAt::Cleanup);
            if (win_turn[j] < best_win) { best_win = win_turn[j]; }
        }
        static const bool s_discard_trace = EnvOn("MTG_DISCARD_TRACE");
        if (TurnSolver::GetTraceSolve() || s_discard_trace)
        {
            // Machine-parsed by the analyzer's discard-analysis stage (scripts/analyze_deck.py):
            // per-candidate mv / hand-copy count / land / protected let the parser evaluate
            // candidate RULES (spare-copy band, name orders) against the searched labels without
            // re-deriving card data. Keep the fields in sync with the parser.
            std::cerr << "[discard_trace turn=" << state.turn_number
                      << " depth=" << m_lookahead_depth << " seed=" << state.game_seed
                      << " handsize=" << hand_size << " heur=" << ap.hand[heur].m_name << "]\n";
            for (int j = 0; j < hand_size; ++j)
            {
                if (win_turn[j] == std::numeric_limits<int>::max()) { continue; }   // not offered by the heuristic
                int copies = 0;
                for (int k = 0; k < hand_size; ++k)
                { if (!ap.hand[k].m_is_staged && ap.hand[k].m_name == ap.hand[j].m_name) { ++copies; } }
                std::cerr << "  discard " << ap.hand[j].m_name
                          << " mv=" << CleanupDiscardManaValue(ap.hand[j])
                          << " copies=" << copies
                          << " land=" << (CleanupDiscardIsLand(ap.hand[j]) ? 1 : 0)
                          << " prot=" << (CleanupDiscardProtected(state, ap.hand[j],
                                                                  &m_profile.required_pieces) ? 1 : 0)
                          << " -> win=" << win_turn[j]
                          << (win_turn[j] == best_win ? " *" : "") << "\n";
            }
        }
        // Tie-break among the win-optimal discards: prefer the heuristic pick if it is win-optimal,
        // else the first win-optimal card (stable, index order).
        if (win_turn[heur] == best_win) { return &ap.hand[heur]; }
        for (int j = 0; j < hand_size; ++j)
        {
            if (win_turn[j] == best_win)
            {
                // DEVIATION from the heuristic. Every plan in the committed line was searched under
                // SimulateEndAndStartNextTurn, whose cleanup sheds the HEURISTIC card -- so the line
                // waiting to be replayed assumes a hand this discard is about to falsify, and the
                // rollout that justified this pick assumed no such line (RolloutWinTurnFrom starts
                // the trial on an empty one). Replaying it anyway is a train/serve split: the label
                // came from a fresh search, the realised game from a stale plan. Drop the line so
                // next turn re-searches the state we actually created.
                if (s_discard_reline) { ClearCommittedContinuation(); }
                return &ap.hand[j];
            }
        }
    }
    return &ap.hand[heur];
}

// ============================================================
// Land's Edge activation
// ============================================================

void AIEngine::ActivateLandsEdge(GameState& state, bool is_pre_combat)
{
    // Human play (tools/play): Land's Edge is the human's to fire -- they choose the
    // DiscardToLandsEdge amount as a plan action, executed in the segment loop via
    // ApplyPlanDirect. Suppress the autonomous end-of-main auto-fire here (mirrors the
    // matching !s_human_play guard in TurnSolver::ApplyPlanDirect) so the engine never
    // burns the lands the human just drew -- which would silently win the turn for them.
    // MTG_HUMAN_PLAY is set only by --claude-play, so every search/goldfish run is unchanged.
    // HumanPlayActive() is false inside the engine's clairvoyant rollouts, so bottoming/keep
    // rollouts DO auto-fire Land's Edge (matching the autonomous game they must reproduce).
    const bool s_human_play = HumanPlayActive();
    if (s_human_play) { return; }

    // Find the highest discard_land_damage rate among Land's Edge permanents we control.
    int rate = 0;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != state.active_player_index) { continue; }
        auto def = CardDatabase::Instance().LookupCached(p.card);
        if (def && def->params.discard_land_damage > 0)
            rate = std::max(rate, def->params.discard_land_damage);
    }
    if (rate == 0) { return; }

    Player& ap = state.ActivePlayer();

    int lands_in_hand = 0;
    for (const Card& c : ap.hand)
    {
        auto def = CardDatabase::Instance().LookupCached(c);
        if ((def ? def->card.IsLand() : c.IsLand())) { ++lands_in_hand; }
    }
    if (lands_in_hand == 0) { return; }

    // The provider's count, or the count the executed plan's search pinned (Plan::le_fire_choice,
    // lockstep with ApplyPlanDirect's end-of-main fire). The executor-only heuristic-vs-fire-all
    // rollout trial that lived here is DELETED (USER HARD RULE 2026-09-30, no out-of-band pick
    // inside the search window): the count is a searched plan axis, so the committed line was
    // scored WITH it and there is no stale line to clear (the old MTG_LE_RELINE fix).
    int fire_count = ResolveProvider(state).LandsEdgeFireCount(state, rate);
    if (m_le_fire_pin >= 0) { fire_count = m_le_fire_pin; }
    m_le_fire_pin = -1;
    (void)is_pre_combat;
    DoActivateLandsEdge(state, fire_count, rate);
}

void AIEngine::DoActivateLandsEdge(GameState& state, int count, int rate, bool log)
{
    if (count <= 0) { return; }
    Player& ap  = state.ActivePlayer();
    Player& opp = state.Opponent();

    // WHICH lands to burn: the provider ranking (LandsEdgePitchOrder), most expendable first.
    const std::vector<int> pitch = LandsEdgePitchOrder(state, &m_profile.required_pieces, count);
    std::vector<char> burn(ap.hand.size(), 0);
    for (int i : pitch) { burn[static_cast<std::size_t>(i)] = 1; }
    // The burnt lands in HAND ORDER (the order they reach the graveyard), each discarded through THE
    // SHARED DISCARD HOOK (Vampires A1; a land never has madness -- uniformity), its index shifted down
    // by the discards before it. Same graveyard order, same kept-hand order as the old hand rebuild.
    std::vector<int> burn_idx;
    for (int i = 0; i < static_cast<int>(burn.size()) && static_cast<int>(burn_idx.size()) < count; ++i)
    { if (burn[static_cast<std::size_t>(i)] != 0) { burn_idx.push_back(i); } }
    std::vector<MadnessPending> mq;
    std::vector<int> life_losses;
    int fired = 0;
    for (const int bi : burn_idx)
    {
        DiscardCardFromHand(state, state.active_player_index, bi - fired, &mq, "Land's Edge");
        const int lost = -lifechange::ChangeNoEvents(state, 1 - state.active_player_index, -rate);
        life_losses.push_back(lost);
        if (lost > 0) { state.opponent_lost_life_this_turn = true; }
        state.MarkPlayerDealtDamage(1 - state.active_player_index, rate);
        // `log` is false for the trial copies in ActivateLandsEdge (those are throwaway
        // win-turn projections, not the realised game) -- logging them leaked phantom
        // ATTACK entries into the real game log. Only the final fire below logs.
        if (log && m_logger) { m_logger->LogAttack(rate, opp.life); }
        ++fired;
    }
    // Exquisite Blood: one loss event per activation, AFTER the walk (it holds hand indices, and a gain's
    // watchers can draw). Lockstep twin: TurnSolver's end-of-main Land's Edge fire.
    for (int lost : life_losses) { FireOppLifeLossWatchers(state, 1 - state.active_player_index, lost); }
    ResolvePendingMadness(state, mq, MadnessWindowNow(state), MadnessPin{}, "Land's Edge");
}
