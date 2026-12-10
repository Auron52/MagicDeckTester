#pragma once

// MANA COMPLETENESS ORACLE -- MTG_MANA_ORACLE (default OFF). docs/design/mana-completeness-oracle.md.
//
// USER 2026-10-26: "what I want to make sure is that the search never misses an option due to mana,
// even if we largely use heuristics." At every real main-phase decision the oracle realises each
// menu plan two ways -- the way the engine pays for it, and every minimal payment there is -- and
// checks the two inclusions that together say "the same list of plans":
//
//   I1  current  <= complete   every outcome the engine reaches is one the oracle reaches too
//                              (else ORACLE-GAP: the oracle is incomplete there, fix the ORACLE)
//   I2  complete <= current    every outcome the oracle reaches is covered by the engine's
//                              (else a MISS -- APPLY-DROP / DOMINATED -- fix the ENGINE)
//
// HOW THE COMPLETE SIDE PAYS. The plan is applied by the engine itself (TurnSolver::ApplyPlan), so
// land position, activations, continuations and every sub-decision pin run exactly as in search. Only
// the PAYMENTS are taken over: each outermost payment on the oracle's own state copy is served from a
// SCRIPT -- the taps to make (through the viewer's manual-tap routes, ApplyHumanPreTap, i.e. the
// engine's own mechanic for each source) and the floating units to set aside -- and then paid from the
// floating pool ONLY (t_float_only), so the payer cannot substitute a heuristic tap of its own. The
// first payment past the end of the script is the FRONTIER: its state and cost are captured and the
// payment fails, which ends that probe. The oracle then enumerates every minimal payment of the
// captured cost on the captured board and re-applies the plan once per payment, script extended.
//
// Nothing here is reachable when the flag is off: t_hook is null and t_float_only false on every
// thread, and both are only ever set by the oracle around its own applies on its own copies.

#include "../core/Card.h"
#include "../core/ManaPool.h"
#include "TurnSolver.h"

#include <atomic>
#include <cstdint>
#include <optional>
#include <map>
#include <string>
#include <vector>

struct GameState;

namespace manaoracle
{
    // Raised only while building the oracle's mana-gate observation. AuditDecision
    // converts it to a failing CAPPED-DECISION verdict; normal search never sees it.
    struct ObservedAxisCap {};
    // 0 = off; 1 = summary + the first few flags per class; 2 = every flag; 3 = + per-plan trace.
    int  Level();
    // Empty the payment-refine memo; once per game from TurnSolver::ClearPerGameCaches.
    void ClearRefineMemoPerGame();
    // The observer isolation scope (TurnSolver::ObserverIsolationScope): swap the refine memo with an empty per-thread
    // stash; restore=true swaps it back and drops what the observer stored.
    void RefineMemoObserverSwap(bool restore);
    inline bool On() { return Level() > 0; }
    // AuditDecision's deterministic priced cap, polled by breakpoint enumeration
    // before its deferred odometer charge is posted. A stopped derivation is
    // reported CAPPED-DECISION; these return false outside an oracle audit.
    bool DecisionBudgetActive();
    bool DecisionBudgetExceededWithOdo(long long pending_visits, bool force_wall_poll = false);
    // DIAGNOSTIC (MTG_ORACLE_DERIVE_CENSUS=1, default off): the outermost breakpoint derivations an oracle audit runs,
    // bucketed by (muted, past the hook's frontier, front-only), with their thread-CPU time. Slot < 0 = not counted.
    int  DeriveCensusSlot(bool front_only);
    void DeriveCensusAdd(int slot, long long ns);
    // MTG_ORACLE_BP_RETAIN test seams (defined in TurnSolver.cpp, beside the retained cache): the oracle's
    // retained-cache entry cap (0 = the default / env), the breakpoint derivations made so far on any thread, and the
    // retain check's counts (MTG_ORACLE_BP_RETAIN_CHECK; the override forces it on (1) / off (0) / env (-1)).
    // MTG_ORACLE_PARETO_FAST, for the tests: the fast form's cover verdict (and strictness) on two resource tables
    // equals the map walk's, and the screen passes every cover.
    bool      ParetoFastAgreesForTest(const std::map<std::string, int>& y, const std::map<std::string, int>& x);
    void      ObserverBpCapOverrideForTest(std::size_t cap);
    void      ObserverBpRetainCheckOverrideForTest(int v);
    long long BpDerivationsForTest();
    long long ObserverBpRetainMismatchesForTest();
    long long ObserverBpRetainCheckedForTest();
    // A ripple copy was cast from a library reveal during this oracle apply.
    // Record its physical id before a later tutor shuffles away the evidence
    // from the final library order (Shadowborn's Dark Ritual chains).
    void NoteTopFreeCast(const GameState& state, int card_number);

    // One way to pay one payment: the taps to make (in order), and the floating units to set aside
    // for the duration of the payment so the payer cannot spend them (restored afterwards). The
    // set-aside is what makes WHICH floating unit pays a choice: Generator Servant's haste-tagged {C}
    // held back from a noncreature spell, an off-colour unit kept for the next cast.
    struct PayOption
    {
        std::vector<TurnSolver::PreTap> taps;
        // Parallel to `taps`: 1 = tap through the oracle's RESTRICTED route (OracleCreatureTap) into
        // the creature-only floating pool, for a creature spell's payment. Empty = all manual-tap routes.
        std::vector<char>               creature_route;
        ManaPool stash;          // general-float units set aside (typed WUBRGC; never wild)
        int      stash_haste = 0;// ...of which haste-tagged {C} (a subset of stash.colorless)
        bool     fail = false;   // no payment exists: fail this one (the engine drops the cast) and go on
        // ENGINE STEP (the rollback census): this payment / tap-ahead is made by the ENGINE's own
        // heuristic, exactly as an unhooked apply makes it -- so a script of k engine steps and then the
        // oracle's options is "keep the engine's first k mana decisions, redo everything after".
        bool     engine = false;
        bool     batch_skip = false; // leave a possible joint prepay to the ordered cast payments
        int      batch_storage_keep = -1; // -1 = burst, >=0 adds this much to PlanExact's batch bill before settlement
        int      storage_keep_extra = 0; // audit-only ordinary payment: signed adjustment to the open line's bill
        std::string what;        // display only: the bill this option paid ("{1}{U}", "tap-ahead"); "tap-choice" =
                                 // a NON-MANA tap choice (OracleTapChoice): `taps` names the permanents to tap
                                 // (num only, no face), and the hook -- not a payer -- serves it
    };

    // The payment script for ONE oracle apply. Consulted by TapForCostShared for the OUTERMOST payment
    // made on `target` (the oracle's own copy); payments on any other state object -- a scratch probe,
    // a payability check -- run through the normal pipeline untouched.
    struct Hook
    {
        const GameState*       target = nullptr;
        std::vector<PayOption> script;
        std::size_t            next   = 0;       // payments served so far
        bool                   ended  = false;   // the frontier was reached (or a scripted tap failed)
        std::string            tap_error;        // non-empty: a scripted tap was refused (an oracle defect)
        // The frontier payment: the board it was asked on and what it asked for.
        bool                   frontier = false;
        GameState*             f_state  = nullptr;   // owned by the caller (copied into at the frontier)
        std::int32_t           f_dbl_combat_hold = 0; // attacker tapped only during a combat-step payment
        ManaCost               f_line_unpaid;        // the applying line's remaining bill at this frontier
        bool                   f_line_opens_unseen = false;
        bool                   f_line_has_acts = false;
        ManaCost               f_cost;
        bool                   f_for_creature = false;
        bool                   f_creature_ability = false;  // paying a creature's activated ability
        // The SPELL being paid for (PayingSpellCard() at the frontier; the cast site's scope), so the payment table
        // can apply a subtype restriction -- Giada, Font of Hope's {W} "only to cast an Angel spell".
        bool                   f_has_spell = false;
        Card                   f_spell;
        // The SOURCE of the activated ability being paid for (PayingAbilitySource() at the frontier), so the table can
        // apply Smokebraider's ability half ("...or activate abilities of Elementals": SubtypeAbilityManaOk).
        bool                   f_has_ability_src = false;
        Card                   f_ability_src;
        // The creature the paid-for cast sacrifices as an additional cost (g_pay_sac_victim; 0 = none), so the table
        // can tap a scaled dork that counts it AHEAD of the sacrifice (ManaOracle.cpp, ExtendScaledAhead).
        int                    f_sac_victim = 0;
        // An activated outlet's pending source and sacrifice victim (PaySacSpareScope). The
        // continuation can choose a different victim on the same visible board; the oracle's
        // frontier identity and payment table must retain this payment context.
        int                    f_sac_spare_source = 0;
        int                    f_sac_spare_victim = 0;
        // The source the payment must leave untapped because its ability's cost taps it (t_pay_self_tap_src, ManaPayment.h:
        // Haven of the Spirit Dragon's "{2}, {T}, sacrifice"); 0 = none. The payment table leaves it out, as the payer does.
        int                    f_self_tap_src = 0;
        // Every breakpoint CONTINUATION plan applied on `target` so far, in order, as one signature
        // (NoteContinuation; 0 = none). A continuation is re-solved on the board its breakpoint saw, so two
        // payment histories can reach the same visible board and bill while holding different pending
        // continuation actions -- Prevent Damage s30111507 T5: Pyrohemia paid with City of Brass left
        // Reflecting Pool for a continuation of {Pyrohemia x2 + Dina sac}, paid with the Pool it left City
        // for {Pyrohemia x2} alone. Frozen at the frontier (no update once `ended`); part of its identity.
        std::uint64_t          cont_sig = 0;
        int                    f_tapahead = 0;          // > 0: the frontier is a TAP-AHEAD (up to N sources)
        bool                   f_lands_only = true;     // ...of lands only (an ETB "untap N lands")
        // > 0: the frontier is a NON-MANA TAP CHOICE (OracleTapChoice): tap exactly this many of `f_tc_elig` (card
        // numbers, the provider's order) for Guild Summit's ETB (kind 0) or a "tap an untapped Gate" cost (kind 1).
        int                    f_tapchoice = 0;
        int                    f_tc_kind = 0;
        std::vector<int>       f_tc_elig;
        // Every newly tapped mana source the script tapped (Card::m_number), for the unscripted-tap check.
        std::vector<int>       tapped_by_script;
        std::size_t            f_tapped_n = 0;   // tapped_by_script's size when the frontier was taken
        // Every creature (Card::m_number) a SCALED dork the script tapped was counting at its tap (Priest of
        // Titania's Elves), so a yield raised by a card the plan took off the library's top is hidden information
        // (ManaOracle.cpp, BoostedByHiddenCard).
        std::vector<int>       scaled_counted;
        // A top-of-library free cast may become a mana source before a later
        // shuffle erases its provenance from the final library order.
        std::vector<int>       top_free_casts;
        // Past the script's end, keep making ENGINE steps instead of stopping at a frontier: the pure
        // replay of the engine's own line, whose first failing step the census measures from.
        bool                   all_engine = false;
        int                    first_fail = -1;      // the first engine-step PAYMENT that failed (step index)
        long long              engine_tapaheads = 0; // engine tap-aheads run inside engine steps (expected)
        // Parallel to the steps served (script entries consumed): the human-sequence step each was made
        // in (t_seq_step at the time; -1 outside a human sequence) -- where a viewer pre-tap must sit.
        std::vector<int>       pay_steps;
        // SAFE (RealPayScope, the REAL board): a scripted entry is used only while it fits -- its bill is the one
        // asked for and its taps and float-only payment succeed; at the first that does not, the board is put
        // back and this and every later payment is the engine's own (`abandoned`). Past the script's end, the
        // engine's too. Never a frontier, never a failed payment the engine would not have failed.
        bool                   safe      = false;
        bool                   abandoned = false;
        // The apply's own drop sinks (Realize's cast_drops / act_drops; null elsewhere) and, at the frontier, whether
        // either already held a drop: an action dropped BEFORE the frontier is dropped again by every extension of
        // this script (the prefix replays identically), so no outcome below it is Full -- Realize's hit-only cut.
        const std::vector<std::string>* drops_cast = nullptr;
        const std::vector<std::string>* drops_act  = nullptr;
        bool                   f_dropped = false;
        bool                   f_batch = false; // joint pre-cast float, before any cast resolves
        // Every outermost payment's bill, in order (ScriptedPay; null = not recorded). manaoracle::ReplayLine only.
        std::vector<ManaCost>* bills = nullptr;
        std::vector<std::size_t>* bill_at = nullptr;   // ...and the step index (Hook::next) each was asked at
        bool DroppedSoFar() const
        { return (drops_cast != nullptr && !drops_cast->empty()) || (drops_act != nullptr && !drops_act->empty()); }
    };

    extern thread_local Hook* t_hook;
    // A breakpoint continuation plan is being applied on `s`: fold it into the hook's cont_sig when `s` is the
    // oracle's copy and the frontier has not been reached. No-op on every other state (every normal apply).
    void NoteContinuation(const GameState& s, const TurnSolver::Plan& cp);
    // The human "**" sequence step being applied (TurnSolver's v2 walk: the index of the queued step,
    // the land included, that is being dispatched); -1 outside one. Written by the walk, read only by the
    // oracle's hook, so a payment can be placed where the viewer's pre-tap would have to sit.
    extern thread_local int   t_seq_step;

    // Is the next mana decision on the oracle's copy `s` an ENGINE step? (False when `s` is not the
    // oracle's copy -- every normal apply.) The engine-only machinery that stands down on the oracle's
    // copy -- the joint prepay, the land-Aura host hold, the heuristic tap-ahead -- runs for an engine
    // step, so the replay is the engine's line and not a variant of it.
    bool NextIsEngineStep(const GameState& s);
    // A tap-ahead site's step: true (and the step consumed) when it is an engine step, so the caller
    // runs the engine's own tap-ahead; false -> the caller serves ScriptedTapAhead as before.
    bool TakeEngineStep(const GameState& s, int count);
    // Owns the taps the engine makes inside an engine step (they are the engine's, not unscripted).
    // Inert unless `active`.
    struct EngineStepScope
    {
        Hook*            h = nullptr;
        GameState*       st = nullptr;
        std::vector<int> untapped;
        long long        ta0 = 0;
        EngineStepScope(GameState& s, bool active);
        ~EngineStepScope();
        EngineStepScope(const EngineStepScope&) = delete;
        EngineStepScope& operator=(const EngineStepScope&) = delete;
    };
    // ONE engine step made of SEVERAL payments: apply_one's land-Aura host hold pays once with the host
    // reserved and, on failure, once more without -- one decision, so one step. Takes the step when
    // `active`, stands the hook down until End(ok), and records a failed span as the step's failure.
    struct EngineStepSpan
    {
        Hook*                h = nullptr;
        std::size_t          step = 0;
        std::optional<EngineStepScope> es;
        EngineStepSpan(GameState& s, bool active);
        // `made` = false: the span turned out to decide nothing (a declined joint prepay) -- the step is
        // handed back, so the numbering counts only mana decisions.
        void End(bool ok, bool made = true);
        ~EngineStepSpan() { if (h != nullptr) { End(true); } }
        EngineStepSpan(const EngineStepSpan&) = delete;
        EngineStepSpan& operator=(const EngineStepSpan&) = delete;
    };
    // OBSERVE MODE for the enumerator's mana gates (ENUM-GAP): while true, every per-subset mana
    // rejection in EnumeratePlans lets the subset through and the odometer's mana bounds are off, so
    // the menu it builds is "every plan the NON-mana rules allow". Set only by the oracle, around its
    // own EnumerateMainPlans call on its own thread; false everywhere else.
    extern thread_local bool  t_gate_observe;
    // OBSERVE IS THE MENU'S, NEVER A ROUTE SEARCH'S. The enumerator runs whole sub-searches inside
    // itself to decide whether to offer a route macro -- the equip-route trial and its unbounded APPLY
    // replay (equiproute::Run), the EDF and Alchemist combo routes -- and each enumerates again at every
    // link. Under observe those menus admit every mana-rejected subset, so the route DFS walks plans the
    // engine never offers (most fail to pay and leave the board as it was), loses lockstep with the
    // trial that proved its kill, and the replay walks a 128-link tree uncharged and uncapped:
    // KittyEquipment seeds 30000026/30000033 ran 3+ h on one T3 decision (0.2 s with the oracle off).
    // Each route entry holds this scope, so a route's verdict is the engine's own. Enumerations that
    // BUILD the menu (continuations, sequential walks, subdecision axes) keep observing: their gates are
    // the menu's gates, and suspending them hid real ENUM-GAPs (Puresteel Paladin's free equips).
    struct GateObserveSuspend
    {
        bool saved;
        GateObserveSuspend() : saved(t_gate_observe) { if (saved) { t_gate_observe = false; } }
        ~GateObserveSuspend() { if (saved) { t_gate_observe = true; } }
        GateObserveSuspend(const GateObserveSuspend&) = delete;
        GateObserveSuspend& operator=(const GateObserveSuspend&) = delete;
    };
    // THE EQUIP ROUTE'S TAPE (KittyEquipment mana-clean, 2026-11-04). The equip-chain go-off
    // (equiproute::Run, DecisionProviders.cpp) is a macro whose realisation is a chain of plain menu plans,
    // each enumerated on the board the previous one left and applied with TurnSolver::ApplyPlan -- the
    // shared payer, link by link. While the oracle replays a ComboRoute plan (EngineApply) it arms a tape,
    // and the route's APPLY run records every link it realises: the board before it, the plan, the board
    // after it and what that apply dropped, plus whether it ran inside the route's DFS (whose breakpoint
    // continuations are empty by design). AuditPlan then audits each link as the plain plan it is.
    // Recording only: nullptr everywhere but the oracle's own replay, so play is byte-identical.
    struct RouteLink
    {
        GameState                before, after;
        TurnSolver::Plan         plan;
        std::vector<std::string> cast, act;   // the link apply's drops (the drop sinks, as EngineApply reads them)
        bool                     in_dfs = false;
    };
    struct RouteTape
    {
        std::vector<RouteLink> links;
        bool                   equip_route = false;   // the equip route ran its apply (the only route taped)
        int                    result = -1;           // its verdict: 1 = the realised board is lethal
    };
    extern thread_local RouteTape* t_route_tape;
    // One route link: ApplyPlan(s, plan, pre-combat), recorded on the armed tape (if any).
    void RouteLinkApply(GameState& s, const TurnSolver::Plan& plan, bool in_dfs);
    // The DFS backtracks: links recorded past `mark` belong to a branch that did not win.
    inline std::size_t RouteTapeMark() { return t_route_tape != nullptr ? t_route_tape->links.size() : 0; }
    inline void RouteTapeRewind(std::size_t mark)
    { if (t_route_tape != nullptr && t_route_tape->links.size() > mark) { t_route_tape->links.resize(mark); } }
    // The route's TRIAL (a sub-search on copies, run inside the apply) records nothing.
    struct RouteTapeSuspend
    {
        RouteTape* saved;
        RouteTapeSuspend() : saved(t_route_tape) { t_route_tape = nullptr; }
        ~RouteTapeSuspend() { t_route_tape = saved; }
        RouteTapeSuspend(const RouteTapeSuspend&) = delete;
        RouteTapeSuspend& operator=(const RouteTapeSuspend&) = delete;
    };

    // Pay from the floating pools only: the payer drains them as usual and then FAILS (atomically)
    // instead of tapping anything. Set by the oracle around scripted payments and payment probes.
    extern thread_local bool  t_float_only;

    // The oracle-only tap the viewer's manual tap deliberately lacks: a RESTRICTED source -- a
    // creature_mana_only one (Somberwald Sage) or a colored_creature_only land's coloured face (Cavern
    // of Souls, Unclaimed Territory) -- tapped through the engine's own TapSourceIntoFloat into the
    // creature-only floating pool, which only a creature spell can spend (the payer drains it first
    // for one). Returns "" on success, else why not.
    std::string OracleCreatureTap(GameState& state, const TurnSolver::PreTap& t);

    // apply_one's TAP-AHEAD site on the oracle's copy (an untap ritual / an ETB "untap N lands" about
    // to be cast): serve the next script entry -- the sources to tap into the float ahead of the untap
    // -- or, past the script's end, capture the frontier. Replaces the engine's heuristic tap-ahead.
    // False only for a SAFE hook (RealPayScope) whose entry did not fit: the board is put back, the hook
    // gives up its script, and the caller runs the engine's own tap-ahead -- as it does for every later step.
    bool ScriptedTapAhead(GameState& state, int count, bool lands_only);

    // THE NON-MANA TAP CHOICE (g_oracle_tap_choice, SpellEffects.h; MTG_ORACLE_TAP_CHOICE, default ON, oracle-only):
    // Guild Summit's ETB taps / a "tap an untapped Gate" cost on the oracle's copy. `elig` = the eligible battlefield
    // indices in the provider's order, `n` = how many it taps. When the eligible permanents fall in two or more
    // resource classes and 0 < n < |elig| the choice is a SCRIPTED STEP like a payment: the next script entry
    // (what == kTapChoiceWhat) names the n to tap and `elig` is reordered to put them first (true); past the
    // script's end the frontier is captured (its options: every distinct class multiset of size n); an ENGINE step
    // keeps the provider's order. Anything else -- another state, no choice, the flag off -- leaves `elig` (false).
    inline constexpr const char* kTapChoiceWhat = "tap-choice";
    bool OracleTapChoice(GameState& state, std::vector<int>& elig, int n, int kind);

    // The oracle's joint pre-cast mana choice on a damage-triggered board. The
    // taps float for later casts; the caller flushes their damage triggers.
    void ScriptedBatchPrepay(GameState& state, const ManaCost& combined, bool for_creature);

    // TapForCostShared's oracle branch (ManaPayment.cpp). Returns the payment's result.
    bool ScriptedPay(GameState& state, const ManaCost& cost, bool for_creature, ManaPool* available,
                     bool honor_legacy_cco);

    // Every MINIMAL way to pay `cost` on `state`: tap sets in which no tap can be dropped, crossed
    // with every distinct set-aside of the floating pool. Identical sources fold (only the lowest-
    // numbered untapped copies are tapped), except a copy the plan being realised taps or sacrifices
    // itself, which is its own source. A tap set that makes more than the bill is listed once per
    // leftover, and a set holding a multi-unit source also with one more free tap (its surplus can
    // float into a later payment). Each option is VERIFIED by performing it on a scratch copy
    // and paying float-only, so a listed option always pays. `unmodeled` collects what the
    // enumeration could not drive (e.g. a restricted-mana source the manual-tap routes refuse).
    // `whole_float` (the refine's fast form): no set-aside enumeration -- the payment drains the floating pool as
    // the payer does, so each tap set is one option.
    // `spell` (optional): the spell being paid for, set as the paying-spell scope (SpellSubtypePayScope) for the
    // table and every verification -- a subtype-restricted source (Giada) is offered only to a spell of its subtype.
    // `ability_src` (optional, with creature_ability): the activated ability's source permanent's card, set as the
    // paying-ability source (CreatureAbilityPayScope(src)) -- a mana_only_subtype_abilities source (Smokebraider)
    // pays an ability only of a source with its subtype.
    // `sac_fodder`: the table also holds every legal body a live §2b sac-for-mana outlet (Skirk Prospector) can eat,
    // as the engine's payer can (BuildSources, OracleSacFodderOn) -- and, as the payer, only when the fodder-free table
    // is empty. The AUDIT's table only: the payer's own refine and
    // line keep, which call this in play, leave it false.
    // While one is alive, BuildSources offers no DIRECT-ACTION sacrifice source (Generator Servant: the SacAction route,
    // not on-demand) -- the ENUM-GAP pass's rule (NoSacActionScope, ManaOracle.cpp): such a source makes its mana only
    // through a plan's own SacForMana action, which the search branches on. The line-keep rung's repair table
    // (MTG_LKR_NO_SAC_ACTION, ManaPayment.cpp) holds one so a repair never sacrifices one the plan did not.
    struct NoSacActionRouteScope
    {
        NoSacActionRouteScope();
        ~NoSacActionRouteScope();
        NoSacActionRouteScope(const NoSacActionRouteScope&)            = delete;
        NoSacActionRouteScope& operator=(const NoSacActionRouteScope&) = delete;
    private:
        bool m_saved;
    };
    std::vector<PayOption> MinimalPayments(const GameState& state, const ManaCost& cost, bool for_creature,
                                           std::vector<std::string>* unmodeled, bool creature_ability = false,
                                           bool whole_float = false, const Card* spell = nullptr,
                                           const Card* ability_src = nullptr, int sac_victim = 0,
                                           std::size_t max_opts = static_cast<std::size_t>(-1),
                                           int line_surplus_taps = 0, bool sac_fodder = false);

    // PAY REFINE (MTG_PAY_REFINE; TapForCostShared, ManaPayment.cpp). `pre` / `post`: the board before and after
    // ONE outermost payment of `cost` the engine just made. Returns true and `out` = the payment to make instead
    // when one DOMINATES it: it taps a subset of the sources the engine's payment tapped (any faces -- the
    // minimal payments of the bill on a board where only those are untapped), costs no more life, energy or
    // haste-tagged {C}, and the sources it gives back can still make every unit the engine's payment left
    // floating (`post` is reachable from it by mana abilities alone) -- and is strictly better somewhere. Among
    // several, the one giving back the most sources, then the most life, then energy. Never a source the
    // engine's payment left untapped, so never a guess about the rest of the turn. Works on copies only.
    bool RefinePayment(const GameState& pre, const GameState& post, const ManaCost& cost, bool for_creature,
                       bool creature_ability, PayOption& out);
    // An option's taps, through the routes MinimalPayments verified them with (ApplyHumanPreTap /
    // OracleCreatureTap). False = a tap was refused (the state may be part-tapped: the caller restores).
    bool PerformPayTaps(GameState& state, const PayOption& o);

    // THE EXECUTOR'S PAYMENT SCRIPT (MTG_REAL_PAY_SCRIPT; AIEngine::TakeTurn, real play only). For the plan the
    // executor is about to apply on `state`: when the engine's own apply of it (the search's, TurnSolver::ApplyPlan)
    // pays every action but is DOMINATED at the line level, the oracle's realisation of the same plan that
    // dominates it -- made of the engine's own taps, CoreKey and line equal, replayed and compared on the real
    // board -- as a payment script. False: keep the engine's payments -- for a DROP too (the search scored the
    // plan by that apply, the drop included; paying the dropped cast plays a line nobody evaluated), a line that
    // draws, reveals or casts a card the plan did not name (its continuation is searched on cards no payment could
    // have known), a combo route, an armed damage board. `what` (optional): why. Bounded by MTG_REAL_PAY_NODES
    // applies (default 600).
    // `attack_pin` (optional, MTG_REAL_PAY_ATTACK_PIN): when a script is returned for a PRE-COMBAT main, the card
    // numbers of our creatures on the engine's apply board, +n = DECLARED as an attacker there, -n = not -- the
    // combat the search scored this line with. The script leaves a superset of sources untapped, and an attack heuristic that reads untapped mana
    // (FiveColourProvider::ShouldAttackWith's hold) can re-decide the combat on that board; the executor replays
    // this set instead (AIEngine::DeclareAttackers). Left empty with `*attack_pin_ok` false when not computable.
    bool PlanPaymentScript(const GameState& state, const TurnSolver::Plan& plan, bool pre,
                           std::vector<PayOption>& script, std::string* what = nullptr,
                           std::vector<int>* attack_pin = nullptr, bool* attack_pin_ok = nullptr);
    // Serve `script` on the REAL board `s` for the scope's life, as a SAFE hook (Hook::safe): the executor's
    // outermost payments on `s` take its entries in order while they fit, the engine's own payment otherwise.
    // Real declarations the scored-combat pin changed (MTG_REAL_PAY_ATTACK_PIN; printed with MTG_PAY_REFINE_STATS).
    extern std::atomic<long long> g_real_pay_atk_pin_changed;
    struct RealPayScope
    {
        Hook  h;
        Hook* saved = nullptr;
        RealPayScope(GameState& s, std::vector<PayOption> script);
        ~RealPayScope();
        RealPayScope(const RealPayScope&)            = delete;
        RealPayScope& operator=(const RealPayScope&) = delete;
    };

    // AIEngine::TakeTurn's entry hook: audit this real decision (no-op unless On()).
    void AuditDecision(const GameState& state, bool is_pre_combat);

    // THE MANA-SOLVER SPIKE'S ORACLE SHADOW (H2; docs/design/unified-mana-payment-solver.md §9.1). While
    // MTG_MANA_SHADOW names a solver, AuditDecision collects, for every audited plan, what the oracle concluded about
    // it and hands it to manasolve::shadow::OraclePlan. Recording only: the oracle's own verdicts and play are as
    // without it. `t_shadow_info` is null on every thread unless AuditDecision is mid-plan with the shadow on.
    struct ShadowPlanInfo
    {
        std::vector<std::string> classes;   // every class the oracle emitted for this plan, in order
        // Menu plans: did Realize find a CLEAN realisation (every action, no failed payment, alive) in the plan's own
        // order? 1 = yes (`script` is the first one), 0 = no, -1 = never reached (a combo route, a cut audit).
        int  clean_anchor = -1;
        bool partial      = false;          // the complete side is partial (CAPPED, UNMODELED, an unscripted tap)
        std::vector<PayOption> script;
        // Gate-rejected plans: EnumGapPlan's class ("" = nothing to report: no payable new option found).
        std::string gap_cls;
    };
    extern thread_local ShadowPlanInfo* t_shadow_info;

    // THE VIEWER'S "CAN THE SEARCH FIND THIS LINE" CHECK (USER 2026-10-27: "a user using the viewer
    // should be able to tell: 'Can the search actually find this line' while using it"). For one plan:
    // does the engine's own apply of it -- the payments the search scores -- realise every action, or does
    // another menu entry with the same actions; if neither, can the board pay for it at all and with
    // which taps, and how far back the engine's own mana decisions have to be re-made to get there (the
    // rollback census). MANA ONLY: whether the search's own enumeration offers the line is not asked.
    // Runs whether or not MTG_MANA_ORACLE is on, quietly (RevealLogPause), on copies of `state`.
    struct LinePayment
    {
        std::string              what;      // the bill ("{1}{U}"; "tap-ahead"); "" = the engine's own payment
        bool                     engine = false;  // kept as the engine makes it (a census prefix step)
        bool                     fail = false;    // no payment exists for this one
        std::vector<std::string> taps;      // viewer pre-tap tokens: tap=<name>#<num>:<face>[+<aura>]
        std::string              text;      // the same taps for a person ("Conservatory for G, ...")
        std::string              keep_floating;   // floating units set aside for a later payment
        int                      step = -1; // the human-sequence step it was made in (-1 = not one)
    };
    struct LineAudit
    {
        bool        audited = false;      // false: not checked (`partial` says why)
        bool        engine_full = false;  // the search's apply of THIS plan realises every action
        int         sibling = -1;         // ...else a menu entry (index) with the same actions that does
        std::string dropped;              // what the search's apply drops ("cast X, act Y")
        // Only when neither of the above: the oracle's own answer.
        bool        payable = false;      // some payment realises every action...
        std::string other_order;          // ...in this plan's order (empty), or only in this one ("A > B > C")
        std::vector<LinePayment> pays;    // ...paying payment by payment like this
        // The census (this plan's order only; empty when only another order pays).
        std::string rollback;             // census bucket ("depth0", "depth1", ..., "capped", ...)
        int         keep = -1;            // keep the engine's first `keep` mana decisions, re-make the rest
        int         failed = -1;          // decision #failed+1 is the engine payment that failed
        bool        later = false;        // a lost cast is not one the plan declared (a continuation's)
        bool        pay_rollback = false; // MTG_PAY_ROLLBACK (forced on) recovers it
        std::string partial;              // non-empty: no verdict (capped / a choice the oracle does not drive)
    };
    // `menu` (optional): the frame's menu, for the same-actions sibling check; `plan` may be one of its
    // entries. `node_cap` bounds each payment search (applies) so a validation stays interactive.
    // `deep` = false: the engine and sibling checks only (`partial` says the oracle was not asked).
    LineAudit AuditLine(const GameState& state, bool pre, const TurnSolver::Plan& plan,
                        const std::vector<TurnSolver::Plan>* menu = nullptr, int node_cap = 400, bool deep = true);

    // THE COMPLETENESS SELF-CHECK for one plan the engine realises in full (AuditPlan's I1, whose miss is an
    // ORACLE-GAP): does the oracle's own payment search reach an outcome on the engine's line that covers the
    // engine's end board? For the unit tests that pin the shapes the search once missed. Quiet; copies only.
    // `scripted_only`: count only an outcome resting on no mana choice the oracle does not drive (an UNMODELED
    // realisation is no verdict) -- the census's own reading of I1.
    bool CoversEngineOutcome(const GameState& state, bool pre, const TurnSolver::Plan& plan, bool scripted_only = false);

    // THE PER-PLAN AUDIT (AuditDecision's AuditPlan) of one plan against `menu` (its same-actions siblings are the
    // full entries of `menu` with the same actions; `plan` itself need not be in it): every class it would emit, in
    // order (empty = no flag). For the unit tests that pin a drop's cover rules. Quiet (nothing is counted or
    // printed); copies only.
    std::vector<std::string> PlanVerdict(const GameState& state, bool pre, const TurnSolver::Plan& plan,
                                         const std::vector<TurnSolver::Plan>& menu);

    // THE FRONTIER PAYMENT-TABLE MEMO (MTG_ORACLE_PAY_TABLE_MEMO), for the unit tests: every plan of `menu` audited
    // as AuditDecision audits its menu (AuditPlan, each against its same-actions siblings), under ONE decision's table
    // memo (`table_memo`) or none; the classes each plan emits, in menu order. `hits` (optional): the memo hits made.
    // Quiet (nothing is counted or printed); copies only.
    std::vector<std::vector<std::string>> MenuVerdicts(const GameState& state, bool pre,
                                                       const std::vector<TurnSolver::Plan>& menu, bool table_memo,
                                                       long long* hits = nullptr);

    // THE GOAL FOLD's running count (MTG_ORACLE_GOAL_FOLD, AuditPlan): frontiers not expanded so far in this process,
    // and plans whose folded realisation did not cover the engine's board (realised again in full). For the tests.
    long long GoalFoldedFrontiers();
    long long GoalFoldRedos();

    // THE LEFTOVER FOLD (MTG_ORACLE_LEFTOVER_FOLD, ManaOracle.cpp LeftoverFold), for the tests: force it off (0) / on (1)
    // on this thread, in every table (a bare MinimalPayments call too), -1 = the flag (the oracle's own tables only); the leftover probes folded so far in this process; and the fold's self-checks that
    // failed (a folded probe that would have paid elsewhere, a recorded result met again under another key, a payment
    // that did not end with its predicted pools).
    void      LeftoverFoldOverrideForTest(int v);
    long long LeftoverFoldedProbes();
    long long LeftoverFoldMismatches();

    // THE ENUM-GAP VERDICT for one plan a mana gate kept off `menu` (AuditDecision's per-plan check), for the unit
    // tests that pin its false-positive rules: the class it would report ("ENUM-GAP", "HIDDEN-INFO", a
    // "DOMINATED-*"), or "" for none. `observed` (optional): the rest of the observe-mode enumeration -- the plans
    // a realisation that skipped one of this plan's actions may stand for. `detail` (optional): the flag's text.
    // Quiet; copies only.
    std::string EnumGapVerdict(const GameState& state, bool pre, const TurnSolver::Plan& plan,
                               const std::vector<TurnSolver::Plan>& menu,
                               const std::vector<TurnSolver::Plan>* observed = nullptr, std::string* detail = nullptr);

    // ---- THE ENGINE-REPLAY LINE SEARCH'S BUILDING BLOCKS (mana-solver spike, prototype D) ----------------------
    // docs/design/unified-mana-payment-solver.md §5.5; the search itself is src/ai/manasolve/ReplaySolver.cpp.
    // Realize's ONE apply and its ONE frontier table, exposed a step at a time so a caller can search depth-first
    // for the first payment script that realises a plan, instead of Realize's breadth-first all-outcomes layers.
    // Same hook, same scopes, same option table (MinimalPayments / TapAheadOptions / TapChoiceOptions, the joint
    // prepay's skip), so whatever the oracle can pay this can pay. Copies only: the root is never mutated, and
    // nothing here is reachable unless a caller builds a ReplayLine (the prototype's solver, never play).
    struct ReplayFrontier;   // opaque: one captured frontier (board, bill, payment context)
    class ReplayLine
    {
    public:
        struct Result
        {
            bool        clean     = false;   // every action realised, the player alive, no failed payment (Outcome::Clean)
            bool        frontier  = false;   // the script ended at a payment past its end (engine_tail = false)
            bool        dead      = false;   // a frontier reached after an action was already dropped: nothing below it is clean
            bool        tap_error = false;   // a scripted tap was refused (an oracle defect; the branch is dead)
            std::size_t payments  = 0;       // outermost mana decisions served (script entries + engine steps)
            int         first_fail = -1;     // the first ENGINE step whose payment failed (-1 = none)
            std::vector<std::string> drops;  // the apply's cast + activation drops
            std::string why;                 // tap_error text
            std::vector<ManaCost> bills;     // every outermost payment's bill, in order (scripted, engine, frontier)
            std::vector<std::size_t> bill_at;// the mana-decision index each bill was asked at (a joint prepay or a
                                             // tap-ahead is a decision with no bill of its own)
            std::shared_ptr<ReplayFrontier> front;   // frontier only
        };
        ReplayLine(const GameState& root, const TurnSolver::Plan& plan, bool pre);
        ~ReplayLine();
        ReplayLine(const ReplayLine&)            = delete;
        ReplayLine& operator=(const ReplayLine&) = delete;
        // Apply the plan on a fresh copy of the root with `script` served by the oracle's hook. Past the script's end:
        // the engine's own payments (engine_tail), or the frontier (captured, the apply stops paying).
        Result Apply(const std::vector<PayOption>& script, bool engine_tail);
        // The frontier's option table, exactly as Realize builds it (each option's `what` filled), minus the
        // Worldfire storage-settlement variants (audit-only special cases). `unmodeled` collects the table's notes.
        std::vector<PayOption> Options(const ReplayFrontier& f, std::vector<std::string>* unmodeled);
        // THE DEAD-FRONTIER MEMO (sound under the oracle's own goldfish-monotonicity premise, the Pareto prune's): a
        // frontier whose whole subtree was searched without a clean outcome is recorded; a later frontier with the
        // same key (FrontKey: core board, bill, payment and line context) that it COVERS (every resource >=) is dead too.
        bool Dominated(const ReplayFrontier& f) const;
        void MarkDead(const ReplayFrontier& f);
        static std::size_t Index(const ReplayFrontier& f);         // the payment index the frontier is at
        static const char* FrontKind(const ReplayFrontier& f);     // "pay" / "tap-ahead" / "tap-choice" / "batch"
        static std::string FrontText(const ReplayFrontier& f);     // the bill, for traces
        static const GameState& Board(const ReplayFrontier& f);    // the frontier board (before this payment's taps)
        long long Applies() const;
    private:
        struct Impl;
        std::unique_ptr<Impl> m;
    };
}
