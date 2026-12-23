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
#include "PostApplyOracle.h"  // MTG_POST_APPLY_ORACLE: the post-apply payment audit (diagnostic, default off)
#include "manasolve/Study.h"  // default-off root-line coverage on isolated copies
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
#include <cstring>   // the one applier's src tags (std::strcmp)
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
#include <iterator>
#include <unordered_set>
#include <unordered_map>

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

// ---- ONE APPLIER helpers (TakeTurn's apply modes, the post-apply oracle) ----------------------------------------
namespace oneapply
{
std::string Pool(const ManaPool& m)
{
    char b[128];
    std::snprintf(b, sizeof b, "w%d u%d b%d r%d g%d c%d *%d", m.white, m.blue, m.black, m.red, m.green, m.colorless, m.wild);
    return b;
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

// QUIET and ISOLATED (the mana oracle's precedent, manaoracle::AuditDecision): no logger / sink / chooser, not the
// real game; every per-game cache, the decision epoch and the work counters are swapped back on exit. The
// thread-local sequence/epoch values an apply bumps and later code reads are restored by hand. Used by the
// one applier's record-playback check and d0 breakpoint test (TurnSolver::ApplyPlanLive), and by the post-apply oracle.
struct CopyApplyIsolation
{
    RevealLogPause quiet;
    TurnSolver::ObserverIsolationScope isolate;
    postapply::BeforePayObserveScope no_prepay{nullptr};
    postapply::BeforePaySelectScope no_select{nullptr};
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
}   // namespace oneapply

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
            oneapply::CopyApplyIsolation isolated;   // every table the oracle fills is the observer's, dropped on exit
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
                               + oneapply::Pool(st.floating_mana));
            floated = true;
        }
        const bool supersedes = t_ph.entry > 1 && t_ph.floated;   // this entry's record replaces an earlier END-FLOAT
        t_ph.floated = floated;
        const std::string summary = std::to_string(n) + ":" + std::to_string(findings.size()) + path;
        if (findings.empty() && !supersedes) { return; }
        std::string j = "{\"job\":\"" + oneapply::Esc(escstats::t_job ? escstats::t_job : "-") + "\",\"gi\":"
                      + std::to_string(escstats::t_gi) + ",\"seed\":" + std::to_string(st.game_seed)
                      + ",\"turn\":" + std::to_string(st.turn_number) + ",\"seq\":" + std::to_string(st.TurnSeq())
                      + ",\"phase\":\"" + (pre ? "m1" : "m2") + "\",\"entry\":" + std::to_string(t_ph.entry)
                      + ",\"path\":\"" + path + "\"" + (rollout ? ",\"rollout\":1" : "") + ",\"pays\":"
                      + std::to_string(n) + ",\"findings\":[";
        for (std::size_t i = 0; i < findings.size(); ++i)
        { j += (i ? "," : "") + std::string("\"") + oneapply::Esc(findings[i], 400) + "\""; }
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
            (void)TurnSolver::SolveWithLookahead(c, is_pre_combat, m_lookahead_depth, m_max_turns, &b, true,
                                                 m_search_post_combat, nullptr, &win, &sub);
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
            TurnSolver::Plan p2 = TurnSolver::SolveWithLookahead(
                blindsearch::View(state, _bsv, 0x4D32ull), /*is_pre_combat=*/false, m_lookahead_depth, m_max_turns,
                &resolve_budget, true, m_search_post_combat, m_shared_tt);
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
    // the one applier's (TurnSolver::ApplyPlanLive).
    // MTG_POST_APPLY_ORACLE_ROLLOUT (report 8): also a TRIAL game's phase (the one-applier moved trial games onto the
    // applier), tagged "rollout".
    const bool pa_trial = m_in_rollout || !g_real_resolution || m_shared_tt != nullptr;
    postapply::AuditScope _post_apply_audit(state, is_pre_combat_main,
                                            postapply::On() && !HumanPlayActive()
                                            && ((g_real_resolution && !m_in_rollout && m_shared_tt == nullptr
                                                 && !m_external_chooser)
                                                || (pa_trial && postapply::RolloutOn())),
                                            pa_trial);
    // DEFAULT OFF: the copied study chooser proposes one option at the shared
    // payer entry for both search and real apply. The SAFE payment hook serves
    // it only while it fits. Keep human manual taps and the independent study
    // controls outside this first live prototype.
    static const bool one_payer_prototype = EnvOn("MTG_MANA_L2_PAYER_PROTOTYPE");
    // DEFAULT OFF: isolate the real-payment contribution from changed search
    // scoring. This is a diagnostic, not the intended common payer path.
    static const bool one_payer_real_only = EnvOn("MTG_MANA_L2_PAYER_REAL_ONLY");
    static const bool one_payer_counts = EnvOn("MTG_MANA_L2_PAYER_COUNTS");
    // DEFAULT OFF: exact per-decision memo for the model chooser. A hit still
    // replays its option under the current paying context before serving it.
    static const bool one_payer_cache = EnvOn("MTG_MANA_L2_PAYER_CACHE");
    static const int one_payer_cache_max = std::clamp(EnvInt("MTG_MANA_L2_PAYER_CACHE_MAX", 8192), 1, 32768);
    struct OnePayerCounts
    {
        const GameState& state;
        bool enabled;
        int real_calls = 0, real_choices = 0, search_calls = 0, search_choices = 0;
        int cache_hits = 0, cache_misses = 0, cache_stores = 0, cache_invalid = 0;
        std::unordered_set<std::uint64_t> search_board_hashes;
        ~OnePayerCounts()
        {
            if (!enabled) { return; }
            std::fprintf(stderr,
                "[l2-payer-counts] job=%s gi=%d turn=%d real_calls=%d real_choices=%d search_calls=%d search_choices=%d search_board_hashes=%zu cache_hits=%d cache_misses=%d cache_stores=%d cache_invalid=%d\n",
                escstats::t_job != nullptr ? escstats::t_job : "-", escstats::t_gi,
                state.turn_number, real_calls, real_choices, search_calls, search_choices,
                search_board_hashes.size(), cache_hits, cache_misses, cache_stores, cache_invalid);
        }
    } one_payer_stats{state, one_payer_counts && one_payer_prototype};
    struct CachedPayment
    {
        postapply::PayRec request;
        manaoracle::PayOption option;
        bool valid = true;
    };
    std::unordered_map<std::uint64_t, std::vector<CachedPayment>> one_payer_memo;
    std::size_t one_payer_memo_size = 0;
    auto same_payer_request = [](const postapply::PayRec& a, const postapply::PayRec& b)
    {
        return boardid::BoardsEqual(a.pre, b.pre) && a.cost == b.cost
            && a.line_owed == b.line_owed && a.line_actions == b.line_actions
            && a.reserved_host == b.reserved_host && a.line_opens_unseen == b.line_opens_unseen
            && a.for_creature == b.for_creature && a.creature_ability == b.creature_ability
            && a.has_spell == b.has_spell && (!a.has_spell || a.spell == b.spell)
            && a.has_src == b.has_src && (!a.has_src || a.src == b.src)
            && a.sac_victim == b.sac_victim;
    };
    postapply::BeforePaySelectFn one_payer_choose;
    std::optional<postapply::BeforePaySelectScope> one_payer_scope;
    if (one_payer_prototype && !HumanPlayActive() && !EnvOn("MTG_MANA_L2_STUDY"))
    {
        one_payer_choose = [&](const GameState& paying_board, const postapply::PayRec& request)
            -> std::optional<manaoracle::PayOption>
        {
            const bool real_board = &paying_board == &state && g_real_resolution
                && !m_in_rollout && m_shared_tt == nullptr;
            int& calls = real_board ? one_payer_stats.real_calls : one_payer_stats.search_calls;
            int& choices = real_board ? one_payer_stats.real_choices : one_payer_stats.search_choices;
            ++calls;
            const std::uint64_t board_hash = one_payer_stats.enabled || one_payer_cache
                ? boardid::BoardHash(request.pre) : 0;
            if (one_payer_stats.enabled && !real_board)
            { one_payer_stats.search_board_hashes.insert(board_hash); }
            if (one_payer_real_only && !real_board) { return std::nullopt; }
            if (one_payer_cache)
            {
                if (auto found = one_payer_memo.find(board_hash); found != one_payer_memo.end())
                {
                    for (CachedPayment& saved : found->second)
                    {
                        if (!saved.valid || !same_payer_request(saved.request, request)) { continue; }
                        oneapply::CopyApplyIsolation isolated;
                        GameState copy = request.pre;
                        bool replayed = false;
                        try { replayed = manaoracle::ReplayPaymentOption(copy, saved.option,
                                                                         request.cost, request.for_creature); }
                        catch (...) { replayed = false; }
                        if (replayed)
                        {
                            ++one_payer_stats.cache_hits;
                            ++choices;
                            return saved.option;
                        }
                        saved.valid = false;
                        ++one_payer_stats.cache_invalid;
                        break;
                    }
                }
                ++one_payer_stats.cache_misses;
            }
            oneapply::CopyApplyIsolation isolated;
            try
            {
                auto choice = manasolve::study::ChoosePricedFlexBeforePayment(request);
                if (choice) { ++choices; }
                if (choice && one_payer_cache && one_payer_memo_size < static_cast<std::size_t>(one_payer_cache_max))
                {
                    one_payer_memo[board_hash].push_back(CachedPayment{request, *choice});
                    ++one_payer_memo_size;
                    ++one_payer_stats.cache_stores;
                }
                return choice;
            }
            catch (...) { return std::nullopt; }
        };
        one_payer_scope.emplace(&one_payer_choose);
    }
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
    // The EXTRA-DROP snapshot as this pass opens (Exploration; TurnSolver::LandDropSnapshot): the d0 runner's post-apply
    // asks for its second pass when the apply opened a drop (LandDropNewlyOpen, report 8).
    const int exec_drops_at_section = TurnSolver::LandDropSnapshot(state);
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
    bool fd_plan_committed = false;  // full-depth: plan came from the committed line
    // ...and that line reached a VERIFIED win (the search finished). A one-turn estimate commit is
    // committed but NOT verified: its breakpoints may re-solve on information the search never saw.
    bool fd_plan_verified = false;

    TurnSolver::Plan m2_exec_tail;
    int exec_tail_seen0 = 0;
    // Native defender choices are rebound at the actual declaration node. Keep
    // the existing tail admission stamp above, then re-solve this M2 rather than
    // replaying pins forecast before that unpinned choice. Legacy tails are unchanged.
    const bool native_replan_tail = !is_pre_combat_main && state.triad_rules_observable && state.m2_tail;
    const bool exec_tail = !native_replan_tail && !is_pre_combat_main && state.m2_tail
                        && TurnSolver::TakePostCombatTail(state, m2_exec_tail, &exec_tail_seen0);
    if (!is_pre_combat_main) { state.m2_tail.reset(); }
    // THE ONE APPLIER's breakpoint RE-SOLVE (formerly the executor's resolve_draw_breakpoint re-solve) as the live
    // apply's hook (TurnSolver::LiveResolveFn): at an occurrence `plan` did not resolve, the same decision the executor
    // makes -- a committed-line mirror, else at depth > 0
    // SolveWithLookahead with the executor's settings (DecisionBudget(), kSiteBpResolve, the blind view's 0x4250 salt at
    // nesting 0). `real`: the real state's apply also adopts the re-solve's engine-held pins (the executor's
    // adopt_resolve_post_apply); the census copy must not touch them.
    auto live_resolve_impl = [&](GameState& s, bool pre, int site, int seen_before, TurnSolver::Plan& out, bool real)
        -> bool
    {
        // A COMMITTED line never re-solves in the executor: a cast-armed occurrence replays its recorded segment
        // (replay_segment -- nothing when the plan recorded nothing there), and the section / acquisition fallbacks are
        // gated on !fd_plan_committed. ApplyPlanLive closes only a main-level canon that would cast the next committed
        // phase's first spell inside the current record segment; other continuations keep their scored choice.
        // Step 3e smoke: hooking committed lines re-solved in ~1,900 phases where the executor re-solved in 6,
        // and moved 41 searched games (kind 4)
        // with 3 slower (buyback gi 1, donate2hg gi 12).
        if (fd_plan_committed) { return false; }
        const TurnSolver::BpOccurrence occ = TurnSolver::ClassifyBpOccurrence(plan, seen_before);
        if (TurnSolver::ExecMirrorsUnreplayedBp(occ, fd_plan_committed, fd_plan_verified)) { return false; }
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
                out = TurnSolver::Plan{};
                out.land_decided = true;
                return true;
            }
            // NOT PORTED (report 6): the executor's end-of-main held-drop replay before this re-solve. Playing the held land
            // here (TryPlayLandKeeping / TryPlayLand on the live state, mid-apply) fixed mazesend d0 gi 1 T7's order but left
            // new payment findings in unmoved games (mazesend d0 seed 1766 T6 END-FLOAT +6 {W}, seed 1015 T5 a DOMINATED
            // Guild Summit), so the held drop stays with the second pass the d0 branch asks for.
            out = TurnSolver::Solve(s, pre, TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, m_lookahead_depth));
            return true;
        }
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
    std::optional<ObservedBreakpointFrameScope> observed_node_frame;
    const TurnSolver::LiveObservedChoiceFn observed_node_choice =
        [&](GameState& s, bool pre, int site, int seen, bool class_on, bool eligible,
            TurnSolver::Plan& out) -> bool
    {
        if (!observed_native) { return false; }
        bool same = pre == is_pre_combat_main && site == 3 && !observed_node_consumed
            && observed_native->breakpoint_events.size() == 1;
        if (same)
        {
            const auto& event = observed_native->breakpoint_events.front();
            observed_node_frame.emplace(*event.frame);
            const auto context = TurnSolver::ObservedNativeBreakpointContext(s);
            same = event.class_on == class_on && class_on && event.seen_before == seen
                && event.eligible == eligible && boardid::BoardsEqual(*event.entry, s)
                && context && *context == *event.native_context;
            if (same)
            {
                // The saved native decision owns this node, including an explicit EMPTY.
                // Reuse the plan the scoring apply actually selected.
                out = *event.selected_plan;
                return true;
            }
        }
        observed_node_frame.reset();
        reject_observed_native();
        return false;
    };
    const TurnSolver::LiveObservedCloseFn observed_node_close = [&](const GameState& s)
    {
        if (observed_native)
        {
            const auto& event = observed_native->breakpoint_events.front();
            if (boardid::BoardsEqual(*event.exit, s))
            {
                observed_node_consumed = true;
                ++m_observed_native_nodes;
            }
            else { reject_observed_native(); }
        }
        observed_node_frame.reset();
    };
    // MTG_REAL_PAY_SCRIPT's install (ManaOracle.h PlanPaymentScript; real play only): when the search's own apply of
    // this plan drops an action the board can pay for, or pays it on a dominated set of taps, the real board pays with
    // the mana oracle's realisation of the same plan. A SAFE hook: each scripted payment is used only while it fits (its
    // bill is the one asked for, its taps and float-only payment succeed); the first that does not puts the board back
    // and the engine pays that one and every later one itself.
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
    // THE ONE APPLIER (one-applier step 4, logs/one-applier/step4-report.md): every main phase's plan is applied to the
    // real state by the SEARCH's applier (TurnSolver::ApplyPlanLive -> ApplyPlanDirect), the one the search scored it
    // with; the executor's own twin applier, its replay of recorded continuations and the census that compared the two
    // are gone. What stays per phase is the apply's MODE:
    //   * a COMMITTED searched line with RECORDED continuations is applied in the recording world the records were made
    //     in, so the apply re-makes them; where a record is not re-made (checked on an isolated copy, with the same live
    //     re-solve hook; a copy apply that wins needs none), each main-level occurrence takes its recorded segment
    //     instead (record PLAYBACK, the executor's replay_segment shape; hydras d3 gi 3);
    //   * the d0 runner's plan that opens a breakpoint applies with the d0 runner's INLINE breakpoint
    //     (TurnSolver::LiveD0InlineScope: a cast-armed occurrence truncates and re-solves at once; a deferred one the d0
    //     runner leaves to its second pass is EMPTY and asks for that pass);
    //   * every d0 runner plan applies with the d0 runner's dig shape (TurnSolver::LiveD0DigScope) and the playout dig.
    // An occurrence the plan does not resolve re-solves through the live hook (live_resolve_real): the committed-line
    // mirror / EMPTY, else SolveWithLookahead at depth > 0, the d0 runner's Solve at depth 0.
    // The payment check stays INDEPENDENT: the mana oracle (MTG_MANA_ORACLE) and the post-apply audit
    // (MTG_POST_APPLY_ORACLE) watch this apply from outside it (USER 2026-12-21).
    auto next_committed_actions = [&]() -> const std::vector<Action>*
    { return fd_plan_committed && !m_committed_line.empty() ? &m_committed_line.front().plan.actions : nullptr; };
    auto apply_playback = [&](const char* src) -> bool
    {
        if (plan.breakpoint_actions.empty() || m_lookahead_depth <= 0 || std::strcmp(src, "commit") != 0) { return false; }
        oneapply::CopyApplyIsolation isolated;
        try
        {
            GameState scratch = state;
            std::vector<Action> replayed;
            bool closed_recorded_tail = false;
            TurnSolver::LiveResolveScope lrs(&live_resolve_copy);
            TurnSolver::ApplyPlanLive(scratch, plan, is_pre_combat_main, &replayed, false, 0,
                                      fd_plan_committed, &closed_recorded_tail, next_committed_actions());
            const bool tree_diff = oneapply::RecTreeKey(replayed) != oneapply::RecTreeKey(plan.breakpoint_actions);
            if (closed_recorded_tail && EnvOn("MTG_LIVE_PB_TRACE"))
            { std::fprintf(stderr, "[live-rec-probe] T%d tree_diff=%d\n", state.turn_number, tree_diff ? 1 : 0); }
            return !OpponentHasLost(scratch) && tree_diff;
        }
        catch (...) { return false; }
    };
    auto apply_d0_inline = [&](const char* src) -> bool
    {
        if (m_lookahead_depth > 0 || std::strcmp(src, "d0") != 0 || !plan.breakpoint_actions.empty() || plan.bp_choice >= 0)
        { return false; }
        for (const Action& a : plan.actions) { if (a.kind == Action::Kind::ComboRoute) { return false; } }
        oneapply::CopyApplyIsolation isolated;
        return TurnSolver::PlanOpensBreakpointForTest(state, plan) != 0;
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
    // Applies `plan` (see THE ONE APPLIER above); the caller returns at once (Land's Edge already fired at the applier's
    // end of main, so MainPhase's fire is pinned to 0).
    auto apply_plan = [&](const char* src)
    {
        const bool payer_study_real = EnvOn("MTG_MANA_L2_STUDY") && g_real_resolution && !m_in_rollout
            && m_shared_tt == nullptr && !HumanPlayActive() && !m_external_chooser;
        std::uint64_t payer_study_phase_id = 0;
        if (payer_study_real)
        {
            // Per-game ordinal keeps receipts joinable across batch thread schedules.
            static thread_local std::map<std::pair<std::string, int>,
                std::uint64_t> s_study_phase_ordinals;
            const auto key = std::make_pair(
                std::string(escstats::t_job != nullptr ? escstats::t_job : "-"), escstats::t_gi);
            payer_study_phase_id = ++s_study_phase_ordinals[key];
            oneapply::CopyApplyIsolation isolated;
            manasolve::study::ObserveRoot(state, plan, is_pre_combat_main, src, escstats::t_job, escstats::t_gi);
        }
        // The copy probe replays records if their tree differs. A closed
        // unrecorded tail alone does not imply replay: playback can suppress
        // still-pending root actions such as Maze's End's activated ability.
        const bool playback = apply_playback(src);
        const bool d0_inline_mode = apply_d0_inline(src);
        _post_apply_audit.path = "apply";
        {
            // The executor's MTG_REAL_PAY_SCRIPT install (default off), so a scripted payment is the same on both
            // paths; an abandoned script hands combat back to the heuristic, as at the executor's end of main.
            postapply::LineActionCaptureScope line_capture(payer_study_real);
            std::optional<manaoracle::RealPayScope> real_pay;
            install_real_pay(real_pay);
            ApplyLogScope bind(m_logger);   // the applier's own log lines; g_reveal_logger stays bound as today
            TurnSolver::LiveResolveScope lrs(&live_resolve_real);   // the executor's breakpoint re-solve (item 3)
            // Reuse the independent post-apply oracle's recorder when it is
            // armed. Otherwise the study temporarily records the same outermost
            // payments and restores the thread-local sink before returning.
            struct PayerStudyPayRecorder
            {
                const GameState* saved_target;
                std::vector<postapply::PayRec>* saved_recs;
                PayerStudyPayRecorder(GameState& target, std::vector<postapply::PayRec>& recs)
                    : saved_target(postapply::t_target), saved_recs(postapply::t_recs)
                { postapply::t_target = &target; postapply::t_recs = &recs; }
                ~PayerStudyPayRecorder()
                { postapply::t_target = saved_target; postapply::t_recs = saved_recs; }
            };
            std::vector<postapply::PayRec> payer_study_payments;
            std::optional<PayerStudyPayRecorder> payer_study_recorder;
            if (payer_study_real && !_post_apply_audit.active)
            { payer_study_recorder.emplace(state, payer_study_payments); }
            auto& payer_study_recs = _post_apply_audit.active ? _post_apply_audit.recs : payer_study_payments;
            std::size_t payer_study_segment = payer_study_recs.size();
            const std::size_t payer_study_phase_pay_start = payer_study_segment;
            std::optional<GameState> payer_study_entry;
            if (payer_study_real) { payer_study_entry.emplace(state); }
            struct PayerStudyBpState { GameState board; bool pre; int site; int seen; };
            std::vector<PayerStudyBpState> payer_study_real_bps;
            struct PayerStudyFirstBill { std::size_t payment; std::size_t breakpoint; int site; int seen; };
            std::vector<PayerStudyFirstBill> payer_study_first_bills;
            struct PayerStudyAlternative
            {
                std::string arm;
                std::size_t payment, breakpoint;
                int site, seen;
                manaoracle::PayOption option;
            };
            std::vector<PayerStudyAlternative> payer_study_alternatives;
            std::vector<std::optional<manaoracle::PayOption>> payer_study_prepay_choices;
            std::vector<long long> payer_study_prepay_us;
            std::size_t payer_study_prepay_calls = 0;
            postapply::BeforePayObserveFn payer_study_before_pay;
            std::optional<postapply::BeforePayObserveScope> payer_study_before_scope;
            // DEFAULT OFF: compare the same copied flex chooser at the actual
            // prepayment entry with the postpayment study's first-bill choice.
            static const bool payer_study_prepay_probe = EnvOn("MTG_MANA_L2_STUDY_PREPAY_PROBE");
            if (payer_study_real && payer_study_prepay_probe)
            {
                payer_study_before_pay = [&](const postapply::PayRec& request, std::size_t index)
                {
                    ++payer_study_prepay_calls;
                    const auto start = std::chrono::steady_clock::now();
                    oneapply::CopyApplyIsolation isolated;
                    if (payer_study_prepay_choices.size() <= index)
                    { payer_study_prepay_choices.resize(index + 1); }
                    if (payer_study_prepay_us.size() <= index)
                    { payer_study_prepay_us.resize(index + 1, -1); }
                    if (request.line_actions.empty() || request.cost.ManaValue() == 0) { return; }
                    try
                    { payer_study_prepay_choices[index] = manasolve::study::ChoosePricedFlexBeforePayment(request); }
                    catch (...) { payer_study_prepay_choices[index].reset(); }
                    payer_study_prepay_us[index] = std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() - start).count();
                };
                payer_study_before_scope.emplace(&payer_study_before_pay);
            }
            bool payer_study_oracle_selected = false;
            TurnSolver::LiveBreakpointObserveFn payer_study_observer;
            std::optional<TurnSolver::LiveBreakpointObserveScope> payer_study_scope;
            if (payer_study_real)
            {
                payer_study_observer = [&](const GameState& at_bp, bool pre, int site, int seen,
                                           bool class_on, bool eligible)
                {
                    payer_study_real_bps.push_back({at_bp, pre, site, seen});
                    for (std::size_t i = payer_study_segment; i < payer_study_recs.size(); ++i)
                    {
                        if (payer_study_recs[i].ok)
                        { payer_study_first_bills.push_back({i, payer_study_real_bps.size() - 1, site, seen}); break; }
                    }
                    manasolve::study::ObserveBreakpoint(at_bp, pre, site, seen, class_on, eligible,
                        plan.bp_choice, static_cast<int>(plan.breakpoint_actions.size()),
                        payer_study_recs, payer_study_segment,
                        src, escstats::t_job, escstats::t_gi);
                    payer_study_segment = payer_study_recs.size();
                };
                payer_study_scope.emplace(&payer_study_observer);
            }
            std::optional<TurnSolver::LiveObservedNodeScope> observed_scope;
            if (observed_native) { observed_scope.emplace(&observed_node_choice, &observed_node_close); }
            // A d0 plan that opens a breakpoint applies with the d0 executor's INLINE breakpoint (report 6).
            std::optional<TurnSolver::LiveD0InlineScope> d0_inline;
            if (d0_inline_mode) { d0_inline.emplace(); }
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
            TurnSolver::ApplyPlanLive(state, plan, is_pre_combat_main, nullptr, playback,
                                      src != nullptr && std::strcmp(src, "tail") == 0 ? exec_tail_seen0 : 0,
                                      fd_plan_committed, nullptr, next_committed_actions());
            if (payer_study_real)
            {
                // DEFAULT 2: retain the historical one-alternative oracle probe. A larger
                // study-only limit exposes more independently replayed payment leftovers.
                static const int frontier_max = std::clamp(
                    EnvInt("MTG_MANA_L2_STUDY_FRONTIER_MAX", 2), 2, 64);
                const bool frontier_mode = frontier_max > 2;
                for (const PayerStudyFirstBill& event : payer_study_first_bills)
                {
                    oneapply::CopyApplyIsolation event_isolated;
                    const postapply::PayRec& r = payer_study_recs[event.payment];
                    postapply::PayCtxScope ctx(r);
                    auto a0_option = manasolve::study::ObserveA0Bill(r, payer_study_phase_id,
                        static_cast<int>(event.breakpoint), event.site, event.seen,
                        src, escstats::t_job, escstats::t_gi);
                    if (a0_option)
                    {
                        payer_study_alternatives.push_back(PayerStudyAlternative{
                            "A0", event.payment, event.breakpoint, event.site, event.seen,
                            std::move(*a0_option)});
                    }
                    auto priced_option = manasolve::study::ObservePricedBill(r, payer_study_phase_id,
                        static_cast<int>(event.breakpoint), event.site, event.seen,
                        src, escstats::t_job, escstats::t_gi);
                    if (priced_option)
                    {
                        payer_study_alternatives.push_back(PayerStudyAlternative{
                            "PRICED_BILL", event.payment, event.breakpoint, event.site, event.seen,
                            std::move(*priced_option)});
                    }
                    auto line_option = manasolve::study::ObservePricedLine(r, payer_study_phase_id,
                        static_cast<int>(event.breakpoint), event.site, event.seen,
                        src, escstats::t_job, escstats::t_gi);
                    if (line_option)
                    {
                        payer_study_alternatives.push_back(PayerStudyAlternative{
                            "PRICED_LINE", event.payment, event.breakpoint, event.site, event.seen,
                            std::move(*line_option)});
                    }
                    auto sequence_option = manasolve::study::ObservePricedSequence(r, payer_study_phase_id,
                        static_cast<int>(event.breakpoint), event.site, event.seen,
                        src, escstats::t_job, escstats::t_gi);
                    if (sequence_option)
                    {
                        payer_study_alternatives.push_back(PayerStudyAlternative{
                            "PRICED_SEQUENCE", event.payment, event.breakpoint, event.site, event.seen,
                            std::move(*sequence_option)});
                    }
                    auto segment_option = manasolve::study::ObservePricedSegment(r, payer_study_phase_id,
                        static_cast<int>(event.breakpoint), event.site, event.seen,
                        src, escstats::t_job, escstats::t_gi);
                    if (segment_option)
                    {
                        payer_study_alternatives.push_back(PayerStudyAlternative{
                            "PRICED_SEGMENT", event.payment, event.breakpoint, event.site, event.seen,
                            std::move(*segment_option)});
                    }
                    auto known_option = manasolve::study::ObservePricedKnownWish(r, payer_study_phase_id,
                        static_cast<int>(event.breakpoint), event.site, event.seen,
                        src, escstats::t_job, escstats::t_gi);
                    if (known_option)
                    {
                        payer_study_alternatives.push_back(PayerStudyAlternative{
                            "PRICED_KNOWN", event.payment, event.breakpoint, event.site, event.seen,
                            std::move(*known_option)});
                    }
                    // DEFAULT OFF: copy-only source-variant capacity probe.
                    static const bool payer_study_flex = EnvOn("MTG_MANA_L2_STUDY_FLEX");
                    if (payer_study_flex)
                    {
                        auto flex_option = manasolve::study::ObservePricedFlex(r, payer_study_phase_id,
                            static_cast<int>(event.breakpoint), event.site, event.seen,
                            src, escstats::t_job, escstats::t_gi);
                        if (payer_study_prepay_probe)
                        {
                            const auto* before = event.payment < payer_study_prepay_choices.size()
                                ? &payer_study_prepay_choices[event.payment] : nullptr;
                            GameState before_board = r.pre, after_board = r.pre;
                            const bool before_ok = before != nullptr && before->has_value()
                                && manaoracle::ReplayPaymentOption(before_board, **before,
                                                                    r.cost, r.for_creature);
                            const bool after_ok = flex_option.has_value()
                                && manaoracle::ReplayPaymentOption(after_board, *flex_option,
                                                                    r.cost, r.for_creature);
                            manasolve::study::ObservePrepaymentPair(r, payer_study_phase_id,
                                static_cast<int>(event.breakpoint), event.site, event.seen,
                                before != nullptr && before->has_value(), flex_option.has_value(),
                                before_ok, after_ok, before_ok && after_ok && before_board == after_board,
                                src, escstats::t_job, escstats::t_gi);
                        }
                        if (flex_option)
                        {
                            payer_study_alternatives.push_back(PayerStudyAlternative{
                                "PRICED_FLEX", event.payment, event.breakpoint, event.site, event.seen,
                                std::move(*flex_option)});
                        }
                    }
                    std::vector<std::string> unmodeled;
                    int distinct = 0;
                    int replayed = 0;
                    int native_match = 0;
                    int orchard_lag_match = 0;
                    bool native_option_found = false;
                    std::optional<manaoracle::PayOption> other_option;
                    std::vector<manaoracle::PayOption> frontier_options;
                    bool frontier_overflow = false;
                    int tapped_orchards = 0;
                    for (const Permanent& before : r.pre.battlefield)
                    {
                        if (before.controller_index != r.pre.active_player_index || before.tapped
                            || before.card.m_name.str() != "Forbidden Orchard") { continue; }
                        for (const Permanent& after : r.post.battlefield)
                        {
                            if (after.card.m_number == before.card.m_number && after.tapped)
                            { ++tapped_orchards; break; }
                        }
                    }
                    try
                    {
                        const auto options = manaoracle::MinimalPayments(
                            r.pre, r.cost, r.for_creature, &unmodeled, r.creature_ability,
                            false, r.has_spell ? &r.spell : nullptr, r.has_src ? &r.src : nullptr,
                            r.sac_victim, frontier_mode ? static_cast<std::size_t>(frontier_max + 1) : 2,
                            0, true);
                        distinct = static_cast<int>(options.size());
                        frontier_overflow = frontier_mode && distinct > frontier_max;
                        auto offer_frontier = [&](const manaoracle::PayOption& option)
                        {
                            if (frontier_mode && frontier_options.size() < static_cast<std::size_t>(frontier_max))
                            { frontier_options.push_back(option); }
                        };
                        for (const manaoracle::PayOption& option : options)
                        {
                            GameState candidate = r.pre;
                            if (!manaoracle::ReplayPaymentOption(candidate, option, r.cost, r.for_creature))
                            { continue; }
                            ++replayed;
                            if (boardid::BoardsEqual(candidate, r.post))
                            { ++native_match; native_option_found = true; continue; }
                            if (tapped_orchards == 0)
                            { if (!other_option) { other_option = option; } offer_frontier(option); continue; }
                            // PayRec::post is copied before the outer payer's
                            // OrchardPaymentTriggerScope destructor. A manual
                            // oracle tap can create its Spirit immediately.
                            // Compare after the real payment's pending trigger
                            // would resolve, on a copy only.
                            GameState with_triggers = r.post;
                            bool matches_this_option = false;
                            for (int n = 1; n <= tapped_orchards; ++n)
                            {
                                CreateToken(with_triggers, 1 - with_triggers.active_player_index,
                                            1, 1, std::vector<std::string>{"Spirit"});
                                if (boardid::BoardsEqual(candidate, with_triggers))
                                { orchard_lag_match = n; native_option_found = true;
                                  matches_this_option = true; break; }
                            }
                            if (!matches_this_option)
                            {
                                if (!other_option) { other_option = option; }
                                offer_frontier(option);
                            }
                        }
                    }
                    catch (...) { unmodeled.push_back("oracle threw"); }
                    manasolve::study::ObserveOptions(r, event.site, event.seen, distinct,
                        replayed, native_match, orchard_lag_match, !unmodeled.empty(),
                        src, escstats::t_job, escstats::t_gi,
                        payer_study_phase_id, static_cast<int>(event.breakpoint),
                        frontier_max, static_cast<int>(frontier_options.size()),
                        frontier_overflow, native_option_found);
                    if (frontier_mode && event.breakpoint == 0)
                    {
                        static const bool frontier_trace = EnvOn("MTG_MANA_L2_STUDY_FRONTIER_TRACE");
                        for (std::size_t i = 0; i < frontier_options.size(); ++i)
                        {
                            if (frontier_trace)
                            {
                                manasolve::study::ObserveFrontierOption(r, payer_study_phase_id,
                                    static_cast<int>(event.breakpoint), static_cast<int>(i),
                                    frontier_options[i], escstats::t_job, escstats::t_gi);
                            }
                            payer_study_alternatives.push_back(PayerStudyAlternative{
                                "ORACLE_" + std::to_string(i), event.payment, event.breakpoint,
                                event.site, event.seen, std::move(frontier_options[i])});
                        }
                    }
                    else if (!frontier_mode && !payer_study_oracle_selected
                        && unmodeled.empty() && distinct == 2
                        && native_option_found && other_option)
                    {
                        payer_study_alternatives.push_back(PayerStudyAlternative{
                            "ORACLE", event.payment, event.breakpoint, event.site, event.seen, *other_option});
                        payer_study_oracle_selected = true;
                    }
                }
                // First establish that the one applier can reproduce each
                // observed breakpoint from this phase's entry with native
                // payments. Both committed and NC-selected plans may use the
                // copied replay; an alternative still needs exact pre-payment
                // and draw gates before it is compared.
                if (src != nullptr && (std::strcmp(src, "commit") == 0 || std::strcmp(src, "nc") == 0)
                    && !payer_study_real_bps.empty()
                    && !real_pay && !observed_native)
                {
                    std::vector<PayerStudyBpState> copied_bps;
                    TurnSolver::LiveBreakpointObserveFn copied_observer =
                        [&](const GameState& at_bp, bool pre, int site, int seen, bool, bool)
                        { copied_bps.push_back({at_bp, pre, site, seen}); };
                    bool replay_ok = true;
                    std::optional<GameState> copied_end;
                    const auto replay_start = std::chrono::steady_clock::now();
                    {
                        oneapply::CopyApplyIsolation replay_isolated;
                        try
                        {
                            GameState copy = *payer_study_entry;
                            TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                            TurnSolver::LiveBreakpointObserveScope copied_scope(&copied_observer);
                            TurnSolver::ApplyPlanLive(copy, plan, is_pre_combat_main, nullptr, playback,
                                                      0, fd_plan_committed, nullptr, next_committed_actions());
                            copied_end.emplace(std::move(copy));
                        }
                        catch (...) { replay_ok = false; }
                    }
                    const auto replay_us = std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() - replay_start).count();
                    int shape_match = 0, exact_match = 0;
                    const std::size_t paired = std::min(payer_study_real_bps.size(), copied_bps.size());
                    for (std::size_t i = 0; i < paired; ++i)
                    {
                        const auto& a = payer_study_real_bps[i];
                        const auto& b = copied_bps[i];
                        if (a.pre != b.pre || a.site != b.site || a.seen != b.seen) { continue; }
                        ++shape_match;
                        exact_match += boardid::BoardsEqual(a.board, b.board);
                    }
                    const bool end_equal = copied_end && boardid::BoardsEqual(*copied_end, state);
                    manasolve::study::ObservePrefixReplay(*payer_study_entry,
                        static_cast<int>(payer_study_real_bps.size()), static_cast<int>(copied_bps.size()),
                        shape_match, exact_match, replay_ok, end_equal, replay_us,
                        src, escstats::t_job, escstats::t_gi);
                    if (src != nullptr && std::strcmp(src, "commit") == 0 && replay_ok
                        && exact_match == static_cast<int>(payer_study_real_bps.size()))
                    {
                        TurnSolver::Plan stop = plan;
                        stop.breakpoint_actions.clear();
                        stop.bp_choice = TurnSolver::kBpEmptyChoice;
                        stop.bp_at = 0;
                        stop.bp_pre.clear();
                        stop.bp_all = false;
                        std::vector<PayerStudyBpState> stop_bps;
                        TurnSolver::LiveBreakpointObserveFn stop_observer =
                            [&](const GameState& at_bp, bool pre, int site, int seen, bool, bool)
                            { stop_bps.push_back({at_bp, pre, site, seen}); };
                        bool stop_ok = true;
                        const auto stop_start = std::chrono::steady_clock::now();
                        {
                            oneapply::CopyApplyIsolation stop_isolated;
                            try
                            {
                                GameState copy = *payer_study_entry;
                                TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                                TurnSolver::LiveBreakpointObserveScope copied_scope(&stop_observer);
                                TurnSolver::ApplyPlanLive(copy, stop, is_pre_combat_main, nullptr, playback,
                                                          0, fd_plan_committed, nullptr, next_committed_actions());
                            }
                            catch (...) { stop_ok = false; }
                        }
                        const bool stop_shape = !stop_bps.empty()
                            && stop_bps[0].pre == payer_study_real_bps[0].pre
                            && stop_bps[0].site == payer_study_real_bps[0].site
                            && stop_bps[0].seen == payer_study_real_bps[0].seen;
                        const bool stop_board = !stop_bps.empty() && boardid::BoardsEqual(
                            stop_bps[0].board, payer_study_real_bps[0].board);
                        const auto stop_us = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - stop_start).count();
                        manasolve::study::ObservePrefixStop(*payer_study_entry,
                            static_cast<int>(stop_bps.size()), payer_study_real_bps[0].site,
                            payer_study_real_bps[0].seen,
                            stop_bps.empty() ? -1 : stop_bps[0].site,
                            stop_bps.empty() ? -1 : stop_bps[0].seen,
                            payer_study_real_bps[0].pre,
                            !stop_bps.empty() && stop_bps[0].pre,
                            stop_shape, stop_board, stop_ok, stop_us,
                            escstats::t_job, escstats::t_gi);
                        if (stop_ok && stop_board)
                        {
                            const auto& library = payer_study_entry->ActivePlayer().library;
                            if (!library.empty())
                            {
                                const std::uint64_t phase_id = payer_study_phase_id;
                                const bool full_draws = EnvOn("MTG_MANA_L2_STUDY_FULL_DRAWS");
                                const auto less_card = [](const Card& a, const Card& b)
                                {
                                    if (a.m_name.str() != b.m_name.str())
                                    { return a.m_name.str() < b.m_name.str(); }
                                    return a.m_number < b.m_number;
                                };
                                const std::size_t low = static_cast<std::size_t>(
                                    std::min_element(library.begin(), library.end(), less_card) - library.begin());
                                const std::size_t high = static_cast<std::size_t>(
                                    std::max_element(library.begin(), library.end(), less_card) - library.begin());
                                std::vector<std::size_t> selected{low};
                                if (library[high].m_name != library[low].m_name)
                                { selected.push_back(high); }
                                // DEFAULT OFF: the broad study mode visits each distinct visible deck
                                // name once, with its count carried in the scenario receipt.
                                if (full_draws)
                                {
                                    selected.clear();
                                    std::map<std::string, std::size_t> representatives;
                                    for (std::size_t i = 0; i < library.size(); ++i)
                                    {
                                        const std::string name = library[i].m_name.str();
                                        const auto it = representatives.find(name);
                                        if (it == representatives.end()
                                            || library[i].m_number < library[it->second].m_number)
                                        { representatives[name] = i; }
                                    }
                                    for (const auto& entry : representatives) { selected.push_back(entry.second); }
                                }
                                for (const std::size_t at : selected)
                                {
                                    std::vector<PayerStudyBpState> scenario_bps;
                                    std::vector<postapply::PayRec> scenario_payments;
                                    TurnSolver::LiveBreakpointObserveFn scenario_observer =
                                        [&](const GameState& at_bp, bool pre, int site, int seen, bool, bool)
                                        { scenario_bps.push_back({at_bp, pre, site, seen}); };
                                    bool scenario_ok = true;
                                    const auto scenario_start = std::chrono::steady_clock::now();
                                    {
                                        oneapply::CopyApplyIsolation scenario_isolated;
                                        try
                                        {
                                            GameState copy = *payer_study_entry;
                                            auto& copied_library = copy.players[static_cast<std::size_t>(
                                                copy.active_player_index)].library;
                                            std::swap(copied_library[0], copied_library[at]);
                                            PayerStudyPayRecorder copy_recorder(copy, scenario_payments);
                                            TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                                            TurnSolver::LiveBreakpointObserveScope copied_scope(&scenario_observer);
                                            TurnSolver::ApplyPlanLive(copy, stop, is_pre_combat_main, nullptr, playback,
                                                                      0, fd_plan_committed, nullptr,
                                                                      next_committed_actions());
                                        }
                                        catch (...) { scenario_ok = false; }
                                    }
                                    const bool reached = !scenario_bps.empty();
                                    const auto& real_bp = payer_study_real_bps[0];
                                    const bool site_equal = reached && scenario_bps[0].site == real_bp.site;
                                    const bool pre_equal = reached && scenario_bps[0].pre == real_bp.pre;
                                    const bool hand_diff = reached && scenario_bps[0].board.ActivePlayer().hand
                                        != real_bp.board.ActivePlayer().hand;
                                    const bool library_diff = reached && scenario_bps[0].board.ActivePlayer().library
                                        != real_bp.board.ActivePlayer().library;
                                    const bool same_top = library[at].m_name == library[0].m_name;
                                    const int copies = static_cast<int>(std::count_if(
                                        library.begin(), library.end(), [&](const Card& card)
                                        { return card.m_name == library[at].m_name; }));
                                    const auto scenario_us = std::chrono::duration_cast<std::chrono::microseconds>(
                                        std::chrono::steady_clock::now() - scenario_start).count();
                                    manasolve::study::ObserveDrawScenario(*payer_study_entry, phase_id,
                                        library[at].m_name.str().c_str(), copies,
                                        static_cast<int>(library.size()), same_top,
                                        static_cast<int>(scenario_bps.size()), site_equal, pre_equal,
                                        hand_diff, library_diff, scenario_ok, scenario_us,
                                        escstats::t_job, escstats::t_gi);
                                    // A top swap can leave this hand unchanged yet alter a later draw.
                                    // The broad mode keeps that visible-library scenario for scoring.
                                    if (scenario_ok && site_equal && pre_equal
                                        && (full_draws || (hand_diff && !same_top)))
                                    {
                                        manasolve::study::ContinuationScore score;
                                        {
                                            oneapply::CopyApplyIsolation score_isolated;
                                            TurnSolver::LiveBreakpointObserveScope mute_observer(nullptr);
                                            TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                                            score = manasolve::study::ScoreContinuation(
                                                scenario_bps[0].board, scenario_bps[0].pre);
                                        }
                                        manasolve::study::ObserveScenarioContinuation(*payer_study_entry, phase_id,
                                            library[at].m_name.str().c_str(), copies,
                                            static_cast<int>(library.size()), score,
                                            escstats::t_job, escstats::t_gi);
                                        for (const PayerStudyAlternative& alt : payer_study_alternatives)
                                        {
                                            if (alt.breakpoint != 0 || alt.payment < payer_study_phase_pay_start)
                                            { continue; }
                                            const std::size_t rel_pay = alt.payment - payer_study_phase_pay_start;
                                            std::vector<manaoracle::PayOption> script(rel_pay + 1);
                                            for (std::size_t i = 0; i < rel_pay; ++i) { script[i].engine = true; }
                                            script.back() = alt.option;
                                            script.back().what = payer_study_recs[alt.payment].cost.ToString();
                                            std::vector<PayerStudyBpState> alt_bps;
                                            std::vector<postapply::PayRec> alt_payments;
                                            TurnSolver::LiveBreakpointObserveFn alt_observer =
                                                [&](const GameState& at_bp, bool pre, int site, int seen, bool, bool)
                                                { alt_bps.push_back({at_bp, pre, site, seen}); };
                                            bool alt_ok = true, served = false;
                                            {
                                                oneapply::CopyApplyIsolation alt_isolated;
                                                try
                                                {
                                                    GameState copy = *payer_study_entry;
                                                    auto& copied_library = copy.players[static_cast<std::size_t>(
                                                        copy.active_player_index)].library;
                                                    std::swap(copied_library[0], copied_library[at]);
                                                    PayerStudyPayRecorder copy_recorder(copy, alt_payments);
                                                    manaoracle::RealPayScope pay_script(copy, std::move(script), true);
                                                    TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                                                    TurnSolver::LiveBreakpointObserveScope copied_scope(&alt_observer);
                                                    TurnSolver::ApplyPlanLive(copy, stop, is_pre_combat_main,
                                                        nullptr, playback, 0, fd_plan_committed, nullptr,
                                                        next_committed_actions());
                                                    served = !pay_script.h.abandoned && pay_script.h.next > rel_pay;
                                                }
                                                catch (...) { alt_ok = false; }
                                            }
                                            const bool payment_equal = rel_pay < scenario_payments.size()
                                                && rel_pay < alt_payments.size()
                                                && scenario_payments[rel_pay].cost.ToString()
                                                    == alt_payments[rel_pay].cost.ToString()
                                                && boardid::BoardsEqual(scenario_payments[rel_pay].pre,
                                                                        alt_payments[rel_pay].pre);
                                            bool origin_visible = false;
                                            if (rel_pay < scenario_payments.size())
                                            {
                                                const GameState& real_pre = payer_study_recs[alt.payment].pre;
                                                const GameState& scenario_pre = scenario_payments[rel_pay].pre;
                                                const auto& real_library = real_pre.ActivePlayer().library;
                                                const auto& scenario_library = scenario_pre.ActivePlayer().library;
                                                if (std::is_permutation(real_library.begin(), real_library.end(),
                                                                        scenario_library.begin(), scenario_library.end()))
                                                {
                                                    GameState normalized = scenario_pre;
                                                    normalized.players[static_cast<std::size_t>(
                                                        normalized.active_player_index)].library = real_library;
                                                    origin_visible = boardid::BoardsEqual(normalized, real_pre);
                                                }
                                            }
                                            const bool target = !alt_bps.empty()
                                                && alt_bps[0].site == scenario_bps[0].site
                                                && alt_bps[0].pre == scenario_bps[0].pre;
                                            const bool hand_equal = target
                                                && alt_bps[0].board.ActivePlayer().hand
                                                    == scenario_bps[0].board.ActivePlayer().hand;
                                            const bool library_equal = target
                                                && alt_bps[0].board.ActivePlayer().library
                                                    == scenario_bps[0].board.ActivePlayer().library;
                                            const bool same_draw = hand_equal && library_equal;
                                            // A different hand can be the alternative payment's own
                                            // continuation effect. The identical remaining library
                                            // keeps this card-name scenario's hidden draw aligned.
                                            const bool strict = alt_ok && served && payment_equal && origin_visible
                                                && target && library_equal;
                                            const bool same_board = strict && boardid::BoardsEqual(
                                                scenario_bps[0].board, alt_bps[0].board);
                                            // Copy-only rule diagnosis for payer studies. A pure-color
                                            // capacity vector can tie while the provider's actual combo
                                            // gate differs; record both verdicts on the exact breakpoint.
                                            static const bool route_probe = EnvOn("MTG_MANA_L2_STUDY_ROUTE_PROBE");
                                            if (route_probe && strict && !same_board && alt.arm == "A0"
                                                && ResolveProvider(scenario_bps[0].board).UntapLoopRouteEnabled())
                                            {
                                                auto describe = [](const GameState& bp)
                                                {
                                                    const ManaPool p = AvailableManaPool(bp);
                                                    std::string rule;
                                                    const bool yes = ResolveProvider(bp).ComboOffPossible(
                                                        bp, bp.active_player_index, &rule);
                                                    return std::to_string(yes ? 1 : 0) + ":"
                                                        + (rule.empty() ? "-" : rule) + ":pool="
                                                        + std::to_string(p.white) + "," + std::to_string(p.blue)
                                                        + "," + std::to_string(p.black) + ","
                                                        + std::to_string(p.red) + "," + std::to_string(p.green)
                                                        + "," + std::to_string(p.colorless) + ","
                                                        + std::to_string(p.wild) + ":float="
                                                        + std::to_string(bp.floating_mana.white) + ","
                                                        + std::to_string(bp.floating_mana.blue) + ","
                                                        + std::to_string(bp.floating_mana.black) + ","
                                                        + std::to_string(bp.floating_mana.red) + ","
                                                        + std::to_string(bp.floating_mana.green) + ","
                                                        + std::to_string(bp.floating_mana.colorless) + ","
                                                        + std::to_string(bp.floating_mana.wild);
                                                };
                                                std::fprintf(stderr,
                                                    "[l2-route-rule] job=%s gi=%d turn=%d phase=%llu selected=%s native=%s alt=%s\n",
                                                    escstats::t_job != nullptr ? escstats::t_job : "-",
                                                    escstats::t_gi, payer_study_entry->turn_number,
                                                    static_cast<unsigned long long>(phase_id),
                                                    library[at].m_name.str().c_str(),
                                                    describe(scenario_bps[0].board).c_str(),
                                                    describe(alt_bps[0].board).c_str());
                                            }
                                            manasolve::study::ContinuationScore alt_score;
                                            if (strict && !same_board)
                                            {
                                                oneapply::CopyApplyIsolation score_isolated;
                                                TurnSolver::LiveBreakpointObserveScope mute_observer(nullptr);
                                                TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                                                alt_score = manasolve::study::ScoreContinuation(
                                                    alt_bps[0].board, alt_bps[0].pre);
                                            }
                                            manasolve::study::ObserveScenarioPair(*payer_study_entry, phase_id,
                                                library[at].m_name.str().c_str(), alt.arm.c_str(),
                                                alt_ok, served, payment_equal, origin_visible, target,
                                                hand_equal, library_equal, same_draw,
                                                strict, same_board, score, alt_score,
                                                escstats::t_job, escstats::t_gi);
                                        }
                                    }
                                }
                            }
                        }
                    }
                    if (replay_ok && end_equal
                        && exact_match == static_cast<int>(payer_study_real_bps.size())
                        && copied_bps.size() == payer_study_real_bps.size()
                        && !payer_study_alternatives.empty())
                    {
                        for (const PayerStudyAlternative& alt : payer_study_alternatives)
                        {
                            const std::size_t rel_pay = alt.payment - payer_study_phase_pay_start;
                            std::vector<manaoracle::PayOption> script(rel_pay + 1);
                            for (std::size_t i = 0; i < rel_pay; ++i) { script[i].engine = true; }
                            script.back() = alt.option;
                            script.back().what = payer_study_recs[alt.payment].cost.ToString();
                            std::vector<PayerStudyBpState> alt_bps;
                            std::vector<postapply::PayRec> alt_payments;
                            TurnSolver::LiveBreakpointObserveFn alt_observer =
                                [&](const GameState& at_bp, bool pre, int site, int seen, bool, bool)
                                { alt_bps.push_back({at_bp, pre, site, seen}); };
                            bool alt_ok = true, served = false;
                            std::optional<GameState> alt_end;
                            const auto alt_start = std::chrono::steady_clock::now();
                            {
                                oneapply::CopyApplyIsolation alt_isolated;
                                try
                                {
                                    GameState copy = *payer_study_entry;
                                    PayerStudyPayRecorder copy_recorder(copy, alt_payments);
                                    manaoracle::RealPayScope pay_script(copy, std::move(script), true);
                                    TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                                    TurnSolver::LiveBreakpointObserveScope copied_scope(&alt_observer);
                                    TurnSolver::ApplyPlanLive(copy, plan, is_pre_combat_main, nullptr, playback,
                                                              0, fd_plan_committed, nullptr, next_committed_actions());
                                    served = !pay_script.h.abandoned && pay_script.h.next > rel_pay;
                                    alt_end.emplace(std::move(copy));
                                }
                                catch (...) { alt_ok = false; }
                            }
                            const auto alt_us = std::chrono::duration_cast<std::chrono::microseconds>(
                                std::chrono::steady_clock::now() - alt_start).count();
                            bool pre_equal = rel_pay < alt_payments.size()
                                && boardid::BoardsEqual(alt_payments[rel_pay].pre, payer_study_recs[alt.payment].pre);
                            if (src != nullptr && std::strcmp(src, "nc") == 0 && !pre_equal)
                            {
                                manasolve::study::ObserveNcPaymentMismatch(payer_study_recs[alt.payment],
                                    rel_pay < alt_payments.size() ? &alt_payments[rel_pay] : nullptr,
                                    alt.site, alt.seen, escstats::t_job, escstats::t_gi);
                            }
                            bool target = alt.breakpoint < alt_bps.size();
                            if (target)
                            {
                                const auto& a = payer_study_real_bps[alt.breakpoint];
                                const auto& b = alt_bps[alt.breakpoint];
                                target = a.pre == b.pre && a.site == b.site && a.seen == b.seen;
                            }
                            bool same_draw = false, same_board = false;
                            if (target)
                            {
                                const GameState& a = payer_study_real_bps[alt.breakpoint].board;
                                const GameState& b = alt_bps[alt.breakpoint].board;
                                const int controller = a.active_player_index;
                                same_draw = a.players[controller].hand == b.players[controller].hand
                                    && a.players[controller].library == b.players[controller].library;
                                same_board = boardid::BoardsEqual(a, b);
                            }
                            const bool strict = alt_ok && served && pre_equal && target && same_draw && alt_end;
                            int end_same = -1, native_win = -1, alt_win = -1;
                            int native_tail = -1, alt_tail = -1, tail_same = -1;
                            if (strict)
                            {
                                end_same = boardid::BoardsEqual(state, *alt_end);
                                native_win = OpponentHasLost(state);
                                alt_win = OpponentHasLost(*alt_end);
                                native_tail = static_cast<int>(payer_study_recs.size() - alt.payment - 1);
                                alt_tail = static_cast<int>(alt_payments.size() - rel_pay - 1);
                                tail_same = native_tail == alt_tail;
                                for (int i = 0; tail_same && i < native_tail; ++i)
                                {
                                    const postapply::PayRec& a = payer_study_recs[alt.payment + 1 + i];
                                    const postapply::PayRec& b = alt_payments[rel_pay + 1 + i];
                                    tail_same = a.ok == b.ok && a.cost.ToString() == b.cost.ToString()
                                        && a.for_creature == b.for_creature
                                        && a.has_spell == b.has_spell && (!a.has_spell || a.spell == b.spell)
                                        && a.has_src == b.has_src && (!a.has_src || a.src == b.src);
                                }
                            }
                            manasolve::study::ObserveAlternative(*payer_study_entry, alt.arm.c_str(), alt.site, alt.seen,
                                static_cast<int>(rel_pay), alt_ok, served, pre_equal, target,
                                same_draw, same_board, end_same, native_win, alt_win,
                                native_tail, alt_tail, tail_same, alt_us,
                                src, escstats::t_job, escstats::t_gi);
                            if (strict && !same_board)
                            {
                                const auto& native_bp = payer_study_real_bps[alt.breakpoint];
                                const auto& alternative_bp = alt_bps[alt.breakpoint];
                                manasolve::study::ContinuationScore native_score, alternative_score;
                                {
                                    oneapply::CopyApplyIsolation score_isolated;
                                    TurnSolver::LiveBreakpointObserveScope mute_observer(nullptr);
                                    TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                                    native_score = manasolve::study::ScoreContinuation(native_bp.board, native_bp.pre);
                                }
                                {
                                    oneapply::CopyApplyIsolation score_isolated;
                                    TurnSolver::LiveBreakpointObserveScope mute_observer(nullptr);
                                    TurnSolver::LiveResolveScope copied_resolve(&live_resolve_copy);
                                    alternative_score = manasolve::study::ScoreContinuation(
                                        alternative_bp.board, alternative_bp.pre);
                                }
                                manasolve::study::ObserveContinuationPair(*payer_study_entry,
                                    alt.arm.c_str(), alt.site, alt.seen, native_score, alternative_score,
                                    escstats::t_job, escstats::t_gi);
                            }
                        }
                    }
                }
            }
            if (payer_study_real && payer_study_prepay_probe)
            {
                manasolve::study::ObservePrepaymentTiming(payer_study_prepay_us,
                    payer_study_prepay_calls, escstats::t_job, escstats::t_gi);
            }
            if (d0_inline) { d0_inline_fired = TurnSolver::LiveD0InlineFired(); }
            if (d0_dig) { d0_dug = TurnSolver::LiveD0Dug(); }
            if (!m_script_atk_pin.empty() && (!real_pay || real_pay->h.abandoned)) { m_script_atk_pin.clear(); }
        }
        m_le_fire_pin = 0;
        ReturnStagedFromHand(state);   // the end-of-TakeTurn restore (ApplyPlanDirect leaves staged cards in hand)
    };
    if (exec_tail)
    {
        plan = std::move(m2_exec_tail);
        const std::vector<int> tail_hand_before = m_lookahead_depth <= 0
            ? TurnSolver::HandCardNumbers(state) : std::vector<int>{};
        apply_plan("tail");
        // A d0 tail can draw during its apply. The second pass plays an open land
        // before solving again (KeepMana's Kozilek draw). Searched tails resolve
        // their continuations inside the applier.
        return m_lookahead_depth <= 0 && !OpponentHasLost(state) && !SelfHasLost(state)
            && TurnSolver::HandGainedACard(tail_hand_before, state);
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
                plan = TurnSolver::ReshuffleAvgChoosePlan(state, s_nc_k, s_nc_depth,
                                                          m_max_turns, m_search_post_combat,
                                                          is_pre_combat_main);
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
                    plan = TurnSolver::SolveWithLookahead(blindsearch::View(state, _bsv, is_pre_combat_main ? 0x4C41ull : 0x4C42ull),
                                                          is_pre_combat_main,
                                                          m_lookahead_depth, m_max_turns,
                                                          &fallback_budget, true,
                                                          m_search_post_combat, m_shared_tt,
                                                          &committed_win, &committed_sub_depth,
                                                          observe_suffix ? &observed : nullptr);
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
                plan = TurnSolver::SolveWithLookahead(blindsearch::View(state, _bsv, is_pre_combat_main ? 0x4C47ull : 0x4C48ull),
                                                      is_pre_combat_main,
                                                      m_lookahead_depth, m_max_turns,
                                                      &budget, true, m_search_post_combat,
                                                      m_shared_tt,
                                                      &committed_win, &committed_sub_depth);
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
            apply_plan(arm_src);
            return false;
        }
        else
        {
            // INSTRUMENT (MTG_M2_YIELD_STATS): does the EXECUTOR ever decide greedily at a
            // production depth? A greedy EVALUATION inside the search is the accepted design
            // (rollouts beyond the horizon / beyond what budget allows); a greedy DECISION here
            // would be a defect. Counted so the question is settled by measurement.
            execgreedy::Record(m_lookahead_depth, m_in_rollout);
            plan = TurnSolver::Solve(state, is_pre_combat_main,
                                     TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, m_lookahead_depth));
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
            // The lands in hand before the apply (MAZESEND d0, report 6; see below). d0 only, so the vector stays
            // empty for every searched phase.
            std::vector<int> d0_hand_lands;
            for (const Card& c : state.ActivePlayer().hand) { if (c.IsLand()) { d0_hand_lands.push_back(c.m_number); } }
            apply_plan("d0");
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
                // the d0 breakpoint apply (T6 -> T9).
                if (TurnSolver::LandDropNewlyOpen(exec_drops_at_section, state, false)) { return true; }
                return ((held && is_pre_combat_main) || new_land) && hp.lands_played_this_turn < hp.LandDropsAvailable();
            }
        }
    }
    // An unplanned main 2 still runs the applier's end-of-main effects, including EDF's go-off.
    // The executor skipped both its land block and its reactive dig in this phase.
    plan = TurnSolver::Plan{};
    plan.dig_choice = 0;
    plan.land_decided = true;
    apply_plan("empty");
    return false;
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
