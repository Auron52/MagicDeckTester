// MANA COMPLETENESS ORACLE -- MTG_MANA_ORACLE. See ManaOracle.h for the mechanism and
// docs/design/mana-completeness-oracle.md for the invariant, the classes and what is not modelled yet.
#include "LinePayProbe.h"
#include "../core/UntapCover.h"   // kUntapCoverAtWill (RefineNoTrade)
#include "ManaOracle.h"
extern thread_local int g_tapdbg_oracle_apply;   // TEMP DIAG (claude1115)
#include "EngineFlags.h"
#include "EscStats.h"
#include "HeuristicArm.h"
#include "ManaPayment.h"
#include "DecisionProviders.h"   // EquipRouteLinkFrame (the route tape's link audit)
#include "Combat.h"
#include "BoardIdentity.h"   // BoardsEqual / BoardHash: the shared outcome boards (BoardPool)
#include "../cards/CardDatabase.h"
#include "../core/GraveyardOrder.h"
#include "../core/EnvFlags.h"
#include "../core/GameLogger.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"
#include "../core/MemBudget.h"
#include "../core/WorkCounters.h"   // workctr::t_priced: the per-decision work budget

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#if !defined(_WIN32)
#include <time.h>
#endif
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace manaoracle
{
thread_local Hook* t_hook         = nullptr;
thread_local bool  t_float_only   = false;
thread_local bool  t_gate_observe = false;
thread_local int   t_seq_step     = -1;
thread_local RouteTape* t_route_tape = nullptr;
thread_local RevealTrack* t_reveal_track = nullptr;

void NoteTopFreeCast(const GameState& state, int card_number)
{
    if (t_hook != nullptr && t_hook->target == &state)
    { t_hook->top_free_casts.push_back(card_number); }
}

static void AuditApply(GameState& s, const TurnSolver::Plan& plan, bool pre)
{
    const TurnSolver::AuditApplyScope ends_at_windows;
    // A script that stops at a FRONTIER inside the plan's owned preparation (a Bauble crack in response, Firebreathing)
    // makes the apply throw: past its frontier the hook pays nothing, so the preparation's next response menu no longer
    // matches. The frontier is good (its board was captured where the script stopped), so the caller reads it like
    // any other. A COMPLETE script whose payments change the menu still throws: it is no realisation of this plan.
    try { TurnSolver::ApplyPlan(s, plan, pre); }
    catch (const std::logic_error& e)
    {
        const bool prep = std::strcmp(e.what(), "invalid owned main preparation") == 0
            || std::strcmp(e.what(), "invalid continuation main preparation") == 0;
        if (!prep || t_hook == nullptr || t_hook->target != &s || !t_hook->frontier || !t_hook->tap_error.empty())
        { throw; }
    }
}

void RouteLinkApply(GameState& s, const TurnSolver::Plan& plan, bool in_dfs)
{
    RouteTape* const tape = t_route_tape;
    if (tape == nullptr) { TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true); return; }
    RouteLink l;
    l.before = s;
    l.plan   = plan;
    l.in_dfs = in_dfs;
    std::vector<std::string>* const saved_cast = g_play_dropped_cast_sink;
    std::vector<std::string>* const saved_act  = g_act_drop_sink;
    g_play_dropped_cast_sink = &l.cast;
    g_act_drop_sink          = &l.act;
    t_route_tape             = nullptr;   // the link's own nested applies are not links
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    t_route_tape             = tape;
    g_play_dropped_cast_sink = saved_cast;
    g_act_drop_sink          = saved_act;
    // The replay's own drop lists read exactly as they did untaped.
    if (saved_cast != nullptr) { saved_cast->insert(saved_cast->end(), l.cast.begin(), l.cast.end()); }
    if (saved_act != nullptr)  { saved_act->insert(saved_act->end(), l.act.begin(), l.act.end()); }
    l.after = s;
    tape->links.push_back(std::move(l));
}

int Level()
{
    static const int v = EnvOn("MTG_MANA_ORACLE") ? std::max(1, EnvInt("MTG_MANA_ORACLE", 1)) : 0;
    return v;
}

std::string OracleCreatureTap(GameState& state, const TurnSolver::PreTap& t)
{
    const int a = state.active_player_index;
    for (Permanent& p : state.battlefield)
    {
        if (p.controller_index != a || p.card.m_number != t.num) { continue; }
        if (p.tapped) { return "'" + t.name + "' is already tapped"; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { return "'" + t.name + "' has no definition"; }
        const CardParams& q = d->params;
        const bool big = BigSpellOnlySource(q) && OracleBigSpellOn();
        if (!q.creature_mana_only && !q.colored_creature_only && !big)
        { return "'" + t.name + "' is not a creature-only source"; }
        if (!CanTapNow(p, state.battlefield)) { return "'" + t.name + "' is summoning sick"; }
        if (t.color < 0 || t.color > 5) { return "no colour"; }
        const Color c = static_cast<Color>(t.color);
        const std::vector<Color>& prod = EffectiveProducesFor(state, a, *d, &p);
        if (std::find(prod.begin(), prod.end(), c) == prod.end()) { return "'" + t.name + "' cannot make that colour"; }
        // BIG-SPELL-ONLY (Troyan): only for a qualifying spell (the payer's predicate, real-payment site), and its whole
        // bundle goes into the big-spell reserve -- where the payer's commit_leftover books what such a tap leaves over,
        // and which the payment drains first (RestrictedFloatUsableNow), so no unit can launder into a small spell.
        if (big)
        {
            if (!BigSpellManaUsable(q, /*site=*/1)) { return "'" + t.name + "' makes mana only for big spells"; }
            if (state.floating_bigspell_mana.Total() > 0 && state.floating_bigspell_pp != &q)
            { return "the restricted reserve holds another restriction"; }
            const Card* spell = PayingSpellCard();
            ManaPool units;
            TapSourceIntoFloat(state, a, p, *d, c, units, /*available=*/nullptr,
                               /*for_creature=*/spell != nullptr && spell->IsCreature());
            AddBigSpellFloat(state, units, q);
            return std::string();
        }
        // Paying a CREATURE'S ACTIVATED ABILITY (Secluded Courtyard's clause, colored_creature_ability_ok):
        // that payment never reads the creature-only pool, so the unit goes where it is about to be spent.
        const bool ability = q.colored_creature_ability_ok && PayingCreatureAbility();
        // A SUBTYPE restriction (Giada, Font of Hope: "Spend this mana only to cast an Angel spell"). The creature-only
        // pool the unit lands in would spend it on ANY creature spell, so the tap itself is refused for a spell
        // outside the subtype -- the engine's own predicate on the paying spell's scope (permissive when unset,
        // exactly as the engine's payer is). Angels seed 1100020 gi19 T3: the oracle paid Bishop of Wings (a Human
        // Cleric) with Giada's {W} and reported a plan no legal payment realises as an ENUM-GAP.
        // A TYPED Cavern (colored_creature_chosen_type): the creature-only pool would spend the unit on ANY creature
        // spell, so the tap itself is refused for a spell outside the chosen type (the payer's predicate).
        if (!ability && !CcoChosenTypeOk(*d, &p))
        {
            return "'" + t.name + "' makes coloured mana only for "
                 + std::string(SubtypeRegistry::Instance().Name(p.chosen_subtype_id)) + " spells";
        }
        if (!ability && !q.mana_only_subtype.empty())
        {
            // ...and its ABILITY half (Smokebraider: "or activate abilities of Elementals"): an ability payment may
            // spend it only when the ability's SOURCE has the subtype (SubtypeAbilityManaOk, the payer's predicate).
            if (PayingCreatureAbility())
            {
                if (!q.mana_only_subtype_abilities || !SubtypeAbilityManaOk(q, 1))
                { return "'" + t.name + "' makes mana only for abilities of " + q.mana_only_subtype + "s"; }
            }
            else if (!SubtypeManaOk(q))
            { return "'" + t.name + "' makes mana only for " + q.mana_only_subtype + " spells"; }
            // A SUBTYPE source's units go where the payer books them: the restricted reserve that keeps THIS source's
            // restriction (floating_bigspell_mana + _pp, RestrictedFloatUsableNow), never the any-creature pool -- from
            // which a unit this payment leaves over would pay a Metallic Mimic (a Shapeshifter in hand) the engine
            // cannot. "Any COMBINATION of colors" (Smokebraider) books every unit WILD: the colours are the player's
            // to pick, and the float-only payment puts each where the bill is short (SpendRestrictedWildTowardCost).
            if (state.floating_bigspell_mana.Total() > 0 && state.floating_bigspell_pp != &q)
            { return "the restricted reserve holds another restriction"; }
            ManaPool units;
            TapSourceIntoFloat(state, a, p, *d, c, units, /*available=*/nullptr, /*for_creature=*/true);
            if (q.produces_any_combination) { const int n = units.Total(); units = ManaPool{}; units.wild = n; }
            AddBigSpellFloat(state, units, q);
            return std::string();
        }
        TapSourceIntoFloat(state, a, p, *d, c, ability ? state.floating_mana : state.floating_creature_mana,
                           /*available=*/nullptr, /*for_creature=*/!ability);
        return std::string();
    }
    return "no untapped '" + t.name + "' with that id";
}

bool NextIsEngineStep(const GameState& s)
{
    const Hook* h = t_hook;
    if (h == nullptr || h->target != &s || h->ended) { return false; }
    // A SAFE hook (RealPayScope) that has given up on its script, or run past it, hands every step back.
    if (h->safe && (h->abandoned || h->next >= h->script.size())) { return true; }
    return h->next < h->script.size() ? h->script[h->next].engine : h->all_engine;
}

bool TakeEngineStep(const GameState& s, int count)
{
    // A SAFE hook whose next entry is not a tap-ahead gives up on its script here (the engine taps ahead).
    Hook* const sh = t_hook;
    if (count > 0 && sh != nullptr && sh->target == &s && sh->safe && !sh->ended && !sh->abandoned
        && sh->next < sh->script.size() && !sh->script[sh->next].engine && sh->script[sh->next].what != "tap-ahead")
    { sh->abandoned = true; }
    if (count <= 0 || !NextIsEngineStep(s)) { return false; }
    ++t_hook->next;
    t_hook->pay_steps.push_back(t_seq_step);
    return true;
}

EngineStepScope::EngineStepScope(GameState& s, bool active)
{
    if (!active || t_hook == nullptr || t_hook->target != &s) { return; }
    h   = t_hook;
    st  = &s;
    ta0 = g_tap_ahead_calls;
    for (const Permanent& p : s.battlefield) { if (!p.tapped) { untapped.push_back(p.card.m_number); } }
}

EngineStepScope::~EngineStepScope()
{
    if (h == nullptr) { return; }
    h->engine_tapaheads += g_tap_ahead_calls - ta0;
    for (const Permanent& p : st->battlefield)
    {
        if (p.tapped && std::find(untapped.begin(), untapped.end(), p.card.m_number) != untapped.end())
        { h->tapped_by_script.push_back(p.card.m_number); }
    }
}

EngineStepSpan::EngineStepSpan(GameState& s, bool active)
{
    if (!active || !NextIsEngineStep(s)) { return; }
    h    = t_hook;
    step = h->next++;
    h->pay_steps.push_back(t_seq_step);
    es.emplace(s, true);
    t_hook = nullptr;
}

void EngineStepSpan::End(bool ok, bool made)
{
    if (h == nullptr) { return; }
    t_hook = h;
    es.reset();
    if (!made) { h->next = step; h->pay_steps.resize(step); }
    else if (!ok && h->first_fail < 0) { h->first_fail = static_cast<int>(step); }
    h = nullptr;
}

bool ScriptedTapAhead(GameState& state, int count, bool lands_only)
{
    Hook& h = *t_hook;
    // SAFE (RealPayScope, the real board): never a frontier and never `ended`. TakeEngineStep already handed an
    // abandoned or finished script, or a non-tap-ahead entry, to the engine; an entry whose taps do not all go
    // in puts the WHOLE board back (a tap can sacrifice) and gives up the script, and the caller taps ahead itself.
    if (h.safe)
    {
        if (count <= 0) { return true; }
        if (h.abandoned || h.next >= h.script.size()) { h.abandoned = true; return false; }
        const PayOption& opt = h.script[h.next++];
        h.pay_steps.push_back(t_seq_step);
        if (opt.engine || opt.fail || opt.what != "tap-ahead") { h.abandoned = true; return false; }
        const GameState before = state;
        if (PerformPayTaps(state, opt)) { return true; }
        state = before;
        h.abandoned = true;
        return false;
    }
    if (h.ended || count <= 0) { return true; }
    if (h.next >= h.script.size())
    {
        h.ended         = true;
        h.frontier      = true;
        if (h.f_state != nullptr) { *h.f_state = state; } h.f_tapped_n = h.tapped_by_script.size();
        h.f_dbl_combat_hold = g_dbl_combat_held_attacker;
        h.f_line_unpaid = g_line_unpaid_cost;
        h.f_line_opens_unseen = g_line_opens_unseen;
        h.f_line_has_acts = g_line_hold_has_acts;
        h.f_dropped     = h.DroppedSoFar();
        h.f_cost        = ManaCost{};
        h.f_tapahead    = count;
        h.f_lands_only  = lands_only;
        return true;
    }
    const PayOption& opt = h.script[h.next++];
    h.pay_steps.push_back(t_seq_step);
    if (opt.fail) { return true; }
    if (opt.what == kTapChoiceWhat)
    { h.ended = true; h.tap_error = "a tap-ahead met a tap-choice script entry"; return true; }
    const bool eats_pin = OracleOptionConsumesEarlyCrackPin(state, opt.taps);
    for (std::size_t i = 0; i < opt.taps.size(); ++i)
    {
        const TurnSolver::PreTap& t = opt.taps[i];
        const bool restricted = i < opt.creature_route.size() && opt.creature_route[i] != 0;
        const std::string why = restricted ? OracleCreatureTap(state, t) : ApplyEnginePreTap(state, t);
        if (!why.empty()) { h.ended = true; h.tap_error = why; return true; }
        h.tapped_by_script.push_back(t.num);
    }
    if (eats_pin) { state.scripted_early_ondemand_crack = false; }
    return true;
}

namespace
{
const char kLetters[] = "WUBRGC";

// Per-plan apply ceiling (each node of the payment search is one full ApplyPlan from the decision
// board). A plan that hits it is reported CAPPED, never silently treated as complete.
thread_local int t_node_cap = 0;   // > 0: AuditLine's own ceiling (a viewer validation stays interactive)
int NodeCap()
{
    static const int v = std::max(1, EnvInt("MTG_MANA_ORACLE_NODES", 2000));
    return t_node_cap > 0 ? t_node_cap : v;
}
// Level-3 trace filter: 0 = every turn, else only this turn number.
int TraceTurn()
{
    static const int v = EnvInt("MTG_MANA_ORACLE_TURN", 0);
    return v;
}
// Per decision: how many mana-gate-rejected plans the ENUM-GAP pass realises (0 = all). Each one that
// has no payable line costs a full payment search to prove it, so this bounds a degenerate menu.
int MaxGateChecks()
{
    static const int v = std::max(0, EnvInt("MTG_MANA_ORACLE_GATE_MAX", 400));
    return v;
}
// THE PER-DECISION WORK BUDGET (USER 2026-11-06: "Whatever the case we don't want to get indefinitely stuck on
// those"). NodeCap bounds one Realize, but nothing bounded a DECISION: a menu of hundreds of plans, each paying
// its 2000 + 20000 applies plus its sibling / order / rollback realisations, on a breakpoint deck where an apply
// that reaches a new breakpoint board re-derives a continuation list of tens of thousands of plans, took one
// decision hours (EDF seed 30000061 3.0 h, Alchemist 30000059 7.6 h; with the oracle off those games play in
// < 0.1 s, docs/design/mana-clean-followups-2026-11-04.md s9). An APPLY count cannot bound that: EDF gi61's T3
// made its first 60,000 applies in 34 s and its next 140,000 in 97 min. So the budget is the engine's PRICED
// WORK (workctr::t_priced: fitted ns per apply / enumeration / emitted plan / payment / key, integer constants x
// counts), deterministic -- a report is a function of the game alone, on every machine -- and within ~1.6x of
// wall at p95. Once a decision has spent it, every Realize stops as CAPPED, the escalation is skipped, and every
// verdict still to come in the decision -- the plan being audited and every plan and gate-rejected plan after it
// -- is reported as CAPPED-DECISION instead (Emit). That class FAILS the mana-clean gate exactly as CAPPED does:
// a plan nobody checked is a plan nobody has shown clean. MTG_MANA_ORACLE_DECISION_S = the budget in priced
// seconds (default 1300); 0 = unbounded. The Gods 2026-11-15 cap repros
// completed at 205/264/560 priced seconds; 300 truncated all three. Raised 600 -> 1300 (USER 2026-11-20, "we can
// do it if this is just the analyzer and won't take an incredible amount of time to run"): Goblins s30131075 T2
// m2 concludes all 446 plans in ~2.1x the 600 budget after the goal fold (docs/design/goblins-oracle-eat-fold-
// 2026-11-19.md section 5). The oracle never feeds play, so this moves only the gate's cost and verdicts.
long long DecisionCapNs()
{
    static const long long v = static_cast<long long>(std::max(0, EnvInt("MTG_MANA_ORACLE_DECISION_S", 1300))) * 1000000000LL;
    return v;
}
thread_local long long t_dec_applies = 0;    // applies made by the decision being audited (reported)
thread_local long long t_dec_start   = 0;    // workctr::t_priced when it began
thread_local long long t_dec_limit   = 0;    // > 0 inside AuditDecision: its budget, priced ns
thread_local bool t_dec_forced_cap   = false; // an in-derivation poll stopped before its deferred charge posted
thread_local bool t_dec_wall_cap     = false; // the oracle-only wall backstop caught unpriced repeated derivations
thread_local unsigned t_dec_wall_polls = 0;
// The backstop clock: this THREAD's CPU time where POSIX has it (Windows: steady wall clock). Not wall time: the
// gate runs 32 workers on a full box (plus the small-job lane), and a wall-clock backstop turned the SAME decision
// clean or CAPPED by box load (2026-11-20, Goblins s30131075 T2 m2: 1,087 s CPU, 1,304 s wall -> CAPPED at 1300).
static long long BackstopNowNs()
{
#if defined(_WIN32)
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
#else
    timespec ts{}; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<long long>(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
#endif
}
thread_local long long t_dec_wall_start = 0;
// Per-thread physical tallies (never reset; a decision reads deltas): the oracle-side work the priced meter does not
// see -- frontier records, Pareto comparisons at frontier admission, payment tables, outermost derivations.
thread_local long long t_ph_fronts = 0, t_ph_pareto = 0, t_ph_tables = 0, t_ph_derives = 0;
thread_local long long t_dec_ph_fronts0 = 0, t_dec_ph_pareto0 = 0;   // the tallies when the decision began
inline long long DecisionSpentNs() { return workctr::t_priced - t_dec_start; }
// THE DETERMINISTIC BACKSTOP (MTG_ORACLE_BACKSTOP_UNITS, DEFAULT ON; =0 restores the thread-CPU clock). The priced
// meter does not see the oracle's own work: each frontier record (a board copy, its keys and resource table) and each
// Pareto comparison at its admission -- Blood Sun seed 30000005 T5 m1 spent 75% of 349 s there at 44 priced s. The
// thread-CPU backstop bounded that, but a clock moves with box load: one g531 decision stopped at 6.6M applies in one
// run and 9.1M in another, so the gate's CAPPED-DECISION verdicts depended on the load. This backstop COUNTS that work
// instead, at fitted prices (BackstopFrontNs / BackstopPairNs, ns per frontier record / per comparison), on top of the
// priced work: the decision stops when priced + oracle-side reaches its budget, at the same point on any box under any
// load. Applies, payments, keys and derivations are already priced (workctr). What stays unpriced is play's own
// residency gap: a lookup the breakpoint cache's shadow serves free while the real entry was dropped at the shared plan
// pool re-derives muted (MTG_ORACLE_BP_RETAIN keeps play's byte admission; its entry cap holds the rest).
bool BackstopUnitsOn() { static const bool v = EnvOn("MTG_ORACLE_BACKSTOP_UNITS", true); return v; }
// Fitted on the grouped admission (mtg.pg, 2026-11-28, one thread, priced at 0): Blood Sun s30000005 T5 m1 took 49.4 CPU
// s for 26.2 priced s, 933,526 frontier records and 2.73 G screen visits -- 10 us and 5 ns cover the 23.2 s the priced
// meter missed. On the derivation- and payment-heavy decisions (s30000531 / s30000051 T4 m1, 300 priced s: 207 / 176
// CPU s) the priced meter already exceeds the CPU, so priced + oracle-side bounds all three. Env overrides: calibration.
long long BackstopFrontNs() { static const long long v = std::max(0, EnvInt("MTG_ORACLE_BACKSTOP_FRONT_NS", 10000)); return v; }
long long BackstopPairNs()  { static const long long v = std::max(0, EnvInt("MTG_ORACLE_BACKSTOP_PAIR_NS", 5)); return v; }
inline long long OracleSideNs()
{
    return (t_ph_fronts - t_dec_ph_fronts0) * BackstopFrontNs() + (t_ph_pareto - t_dec_ph_pareto0) * BackstopPairNs();
}
inline bool DecisionOut()
{
    if (t_dec_forced_cap) { return true; }
    if (t_dec_limit <= 0) { return false; }
    const long long spent = DecisionSpentNs();
    if (spent >= t_dec_limit) { return true; }
    if (BackstopUnitsOn() && spent + OracleSideNs() >= t_dec_limit) { t_dec_wall_cap = true; t_dec_forced_cap = true; return true; }
    return false;
}
std::string DecisionCapLabel()
{
    const std::string n = std::to_string(t_dec_limit / 1000000000LL);
    if (!t_dec_wall_cap) { return "decision work budget (MTG_MANA_ORACLE_DECISION_S=" + n + " priced s)"; }
    return BackstopUnitsOn() ? "oracle audit backstop (" + n + " s of priced + oracle-side work)"
                             : "oracle audit backstop (" + n + " thread-CPU s)";
}
std::atomic<long long> g_dec_capped{0}, g_dec_capped_plans{0};
// MTG_MANA_ORACLE_COST_TRACE=1 (diagnostic, default off): what each menu plan's audit (PLAN-COST) and each
// gate-rejected plan's check (GATE-COST) cost, in applies -- where a heavy decision's work goes.
bool CostTrace()
{
    static const bool v = EnvOn("MTG_MANA_ORACLE_COST_TRACE");
    return v;
}

// MTG_MANA_ORACLE_HEAVY=<n> (diagnostic, default 0 = off): print every decision that made >= n applies (applies,
// priced and wall ms, menu size) -- the sizing data for DecisionCapNs.
int HeavyDecision()
{
    static const int v = std::max(0, EnvInt("MTG_MANA_ORACLE_HEAVY", 0));
    return v;
}
// 0 = audit every plan on the menu.
int MaxPlans()
{
    static const int v = std::max(0, EnvInt("MTG_MANA_ORACLE_MAX_PLANS", 0));
    return v;
}

// ---- classes, counters, the exit summary ----------------------------------------------------------
enum Cls
{
    C_ORACLE_GAP, C_ENUM_GAP, C_APPLY_DROP, C_APPLY_DROP_ORDER, C_PHANTOM,
    C_DOM_CREATURE, C_DOM_ONESHOT, C_DOM_HASTE, C_DOM_LIFE, C_DOM_OTHER, C_DOM_LAND,
    C_CONT_DIFFERS, C_DROP_COVERED, C_UNMODELED, C_CAPPED, C_HIDDEN_INFO, C_CAPPED_DECISION, C_N
};
const char* const kClsName[C_N] = {
    "ORACLE-GAP", "ENUM-GAP", "APPLY-DROP", "APPLY-DROP-ORDER", "PHANTOM",
    "DOMINATED-CREATURE", "DOMINATED-ONESHOT", "DOMINATED-HASTE", "DOMINATED-LIFE", "DOMINATED-OTHER",
    "DOMINATED-LAND", "CONTINUATION-DIFFERS", "DROP-COVERED", "UNMODELED", "CAPPED", "HIDDEN-INFO", "CAPPED-DECISION"
};
// A MISS is a class the ENGINE owes a fix for (I2). DOMINATED-LAND is only a potential one -- whether
// the land mattered is the follow-up question (Stage 3) -- so it is counted, and printed at level 2.
bool IsMiss(Cls c)
{
    return c == C_ENUM_GAP || c == C_APPLY_DROP || c == C_APPLY_DROP_ORDER || c == C_DOM_CREATURE
        || c == C_DOM_ONESHOT || c == C_DOM_HASTE || c == C_DOM_LIFE || c == C_DOM_OTHER;
}
// HIDDEN-INFO: a gate-rejected plan whose only paying realisations spend mana from cards taken off the top of the
// library during the plan (Genesis Wave's reveal, a cantrip's draw) -- clairvoyant, so no gate could have known.
bool QuietClass(Cls c)
{ return c == C_DOM_LAND || c == C_PHANTOM || c == C_CONT_DIFFERS || c == C_DROP_COVERED || c == C_HIDDEN_INFO; }

std::atomic<long long> g_cls[C_N];
// The DOMINATED verdict's reveal rule (AuditPlan): strictly-better candidates set aside because the engine's line drew
// with mana floating and the candidate's kept sources cannot re-make the float.
std::atomic<long long> g_dom_reveal_float{0};
// ...and the reveal-point rule: candidates set aside because, at a board where the line had just drawn or revealed,
// their earlier payments left resources that do not cover the engine's.
std::atomic<long long> g_dom_reveal_point{0};
std::atomic<long long> g_decisions{0}, g_plans{0}, g_plans_skipped{0}, g_applies{0}, g_frontiers{0},
                       g_pruned{0}, g_options{0}, g_engine_drop{0}, g_ms{0},
                       g_gate_rejects{0}, g_gate_rejects_checked{0}, g_gate_rejects_skipped{0};
// Realize's HIT-ONLY cut: fail-option scripts a hit-only search did not build (each a whole subtree).
std::atomic<long long> g_hit_only_cut{0};
std::atomic<long long> g_order_fold{0};
std::atomic<long long> g_order_fold_class_walk{0};
std::atomic<long long> g_feed_color_tries{0}, g_feed_color_pays{0};   // named feed units tried / that paid
std::atomic<long long> g_fed_order_tries{0}, g_fed_order_pays{0};   // chained-feed reorders tried / that paid   // plans past the order bound searched by their fold classes   // order variants not realised: an earlier order is the same apply
std::atomic<long long> g_hit_only_drop_cut{0};   // hit-only frontiers below an already-dropped action
// The GOAL FOLD (MTG_ORACLE_GOAL_FOLD, see Realize): kept frontiers not expanded; plans whose folded realisation was
// set aside because it did not cover the engine's board (the plan was realised again in full).
std::atomic<long long> g_goal_folded{0}, g_goal_fold_plans{0}, g_goal_fold_redo{0}, g_goal_fold_checked{0};
// MTG_MANA_ORACLE_COST_TRACE: applies by AuditPlan stage (its own realisation incl. the capped retry; the siblings'
// payments; the other orders of a drop).
std::atomic<long long> g_cost_main{0}, g_cost_sibpay{0}, g_cost_orders{0};
// The ENUM-GAP pass's rejections of a paying realisation (EnumGapPlan): it skipped one of the plan's actions and the
// plan without it is on the menu or checked on its own (noop); it tapped a card taken off the top of the library
// (hidden); the menu reaches its board with every land Aura's host aside and at least its resources (host_blind).
// (cont_land): a land drop the plan did not make paid for it.
// (provider): ...and the cast it paid is one the deck's provider refuses once that land is played
// (ContLandCastProviderPruned).
std::atomic<long long> g_eg_noop{0}, g_eg_hidden{0}, g_eg_host_blind{0}, g_eg_cont_land{0}, g_eg_provider{0};
// The equip route's macros audited link by link (AuditRoute), and the links audited.
std::atomic<long long> g_route_macros{0}, g_route_links{0}, g_route_us{0};   // ...and the audit's wall (us)
// ROLLBACK CENSUS (USER 2026-10-27: "how many lines are fully inaccessible and which are accessible only
// with rollbacks to the previous line"). One bucket per LOST line -- a plan the oracle realises in full that
// the search cannot reach. DEPTH k = how many of the engine's mana decisions before the one that failed
// have to be re-made: 0 = the failing payment itself had a way (a payer miss), 1 = the payment before it
// (keep blue up instead of white), ... The rest name lines no payment rollback in this order reaches.
enum Rb
{
    RB_D0, RB_D1, RB_D2, RB_D3P, RB_INCONSISTENT, RB_CAPPED, RB_UNFAITHFUL, RB_NO_FAIL, RB_UNMODELED, RB_ORDER,
    RB_OFF_MENU, RB_N
};
const char* const kRbName[RB_N] = {
    "depth0", "depth1", "depth2", "depth3+", "inconsistent", "capped", "unfaithful", "no-failed-payment",
    "unmodeled", "reorder", "off-menu"
};
std::atomic<long long> g_rb[RB_N];
// ...whether the action it lost was declared IN THE PLAN before the payment that must be re-made (so a
// smarter first payment could have known).
std::atomic<long long> g_rb_need_plan{0}, g_rb_need_later{0};
std::mutex             g_print_mu;
std::atomic<long long> g_cap_retry{0}, g_cap_retry_ok{0};   // the CAPPED escalation (see its site)
std::atomic<long long> g_mem_capped{0}, g_hit_only_released{0}, g_front_released{0};   // the board budget (BoardAcct)
std::atomic<long long> g_board_pooled{0}, g_board_shared{0}, g_board_share_checks{0};   // shared outcome boards (BoardPool)
std::mutex             g_reason_mu;
std::map<std::string, long long> g_unmodeled_reasons;
std::atomic<long long> g_resume_checked{0};   // MTG_ORACLE_RESUME_CHECK: resumed retries checked equal

struct Reporter
{
    ~Reporter()
    {
        if (!On()) { return; }
        long long miss = 0;
        for (int c = 0; c < C_N; ++c) { if (IsMiss(static_cast<Cls>(c))) { miss += g_cls[c].load(); } }
        std::fprintf(stderr,
                     "=== MANA ORACLE: decisions=%lld plans=%lld skipped=%lld applies=%lld frontiers=%lld "
                     "pruned=%lld options=%lld engine_drops=%lld gate_rejects=%lld(checked %lld, skipped %lld) "
                     "MISS=%lld ORACLE-GAP=%lld UNMODELED=%lld CAPPED=%lld ms=%lld ===\n",
                     g_decisions.load(), g_plans.load(), g_plans_skipped.load(), g_applies.load(),
                     g_frontiers.load(), g_pruned.load(), g_options.load(), g_engine_drop.load(),
                     g_gate_rejects.load(), g_gate_rejects_checked.load(), g_gate_rejects_skipped.load(), miss,
                     g_cls[C_ORACLE_GAP].load(), g_cls[C_UNMODELED].load(), g_cls[C_CAPPED].load(),
                     g_ms.load());
        std::string by;
        for (int c = 0; c < C_N; ++c)
        {
            if (g_cls[c].load() == 0) { continue; }
            by += std::string(" ") + kClsName[c] + "=" + std::to_string(g_cls[c].load());
        }
        std::fprintf(stderr, "=== MANA ORACLE classes:%s ===\n", by.empty() ? " (none)" : by.c_str());
        std::fprintf(stderr, "=== MANA ORACLE enum-gap rejections: noop=%lld hidden=%lld host_blind=%lld cont_land=%lld "
                     "provider=%lld ===\n",
                     g_eg_noop.load(), g_eg_hidden.load(), g_eg_host_blind.load(), g_eg_cont_land.load(),
                     g_eg_provider.load());
        if (CostTrace())
        {
            std::fprintf(stderr, "=== MANA ORACLE audit applies by stage: own=%lld sibling-payments=%lld other-orders=%lld ===\n",
                         g_cost_main.load(), g_cost_sibpay.load(), g_cost_orders.load());
        }
        if (g_hit_only_cut.load() != 0)
        { std::fprintf(stderr, "=== MANA ORACLE hit-only cuts: %lld unpayable-payment subtrees not built ===\n", g_hit_only_cut.load()); }
        if (g_dom_reveal_float.load() > 0)
        { std::fprintf(stderr, "=== MANA ORACLE dominance reveal rule: %lld candidates set aside (a float made before a draw) ===\n", g_dom_reveal_float.load()); }
        if (g_dom_reveal_point.load() > 0)
        { std::fprintf(stderr, "=== MANA ORACLE dominance reveal points: %lld candidates set aside (a payment before a reveal that does not cover the engine's) ===\n", g_dom_reveal_point.load()); }
        if (g_order_fold.load() != 0)
        { std::fprintf(stderr, "=== MANA ORACLE order fold: %lld order variants are an earlier order's apply (trailing activations) ===\n", g_order_fold.load()); }
        if (g_fed_order_pays.load() != 0 || g_fed_order_tries.load() != 0)
        { std::fprintf(stderr, "=== MANA ORACLE chained feeds: %lld fed-tap reorders tried, %lld paid ===\n", g_fed_order_tries.load(), g_fed_order_pays.load()); }
        if (g_feed_color_pays.load() != 0 || g_feed_color_tries.load() != 0)
        { std::fprintf(stderr, "=== MANA ORACLE feed colours: %lld named feed units tried, %lld paid ===\n", g_feed_color_tries.load(), g_feed_color_pays.load()); }
        if (g_order_fold_class_walk.load() != 0)
        { std::fprintf(stderr, "=== MANA ORACLE order fold: %lld plans past the order bound searched by fold class ===\n", g_order_fold_class_walk.load()); }
        if (g_hit_only_drop_cut.load() != 0)
        { std::fprintf(stderr, "=== MANA ORACLE hit-only cuts: %lld frontiers below a dropped action not built ===\n", g_hit_only_drop_cut.load()); }
        if (g_goal_fold_plans.load() != 0)
        {
            std::fprintf(stderr, "=== MANA ORACLE goal fold: %lld plans, %lld frontiers not expanded, %lld plans realised "
                                 "again in full, %lld checked ===\n", g_goal_fold_plans.load(), g_goal_folded.load(),
                         g_goal_fold_redo.load(), g_goal_fold_checked.load());
        }
        if (g_route_macros.load() != 0)
        {
            std::fprintf(stderr, "=== MANA ORACLE combo routes: %lld equip-route macros audited, %lld links, %lld ms ===\n",
                         g_route_macros.load(), g_route_links.load(), g_route_us.load() / 1000);
        }
        if (g_dec_capped.load() > 0)
        {
            std::fprintf(stderr, "=== MANA ORACLE decision budget: %lld decisions spent it, %lld plans not audited ===\n",
                         g_dec_capped.load(), g_dec_capped_plans.load());
        }
        if (g_mem_capped.load() > 0 || g_hit_only_released.load() > 0 || g_front_released.load() > 0)
        {
            std::fprintf(stderr, "=== MANA ORACLE board memory: %lld searches capped by MTG_MANA_ORACLE_BOARD_MB, %lld pruned "
                         "frontier boards and %lld hit-only outcome boards given back early ===\n", g_mem_capped.load(),
                         g_front_released.load(), g_hit_only_released.load());
        }
        if (g_board_pooled.load() > 0)
        {
            std::fprintf(stderr, "=== MANA ORACLE shared boards: %lld outcome boards held for %lld outcomes (%lld shared); "
                         "%lld share checks ===\n", g_board_pooled.load(), g_board_pooled.load() + g_board_shared.load(),
                         g_board_shared.load(), g_board_share_checks.load());
        }
        if (g_cap_retry.load() > 0)
        {
            std::fprintf(stderr, "=== MANA ORACLE capped-plan escalation: %lld retried, %lld finished ===\n",
                         g_cap_retry.load(), g_cap_retry_ok.load());
        }
        if (g_resume_checked.load() > 0)
        { std::fprintf(stderr, "=== MANA ORACLE resume check: %lld resumed retries equal the fresh ones ===\n", g_resume_checked.load()); }
        for (const auto& kv : g_unmodeled_reasons)
        { std::fprintf(stderr, "=== MANA ORACLE unmodeled: %lld x %s ===\n", kv.second, kv.first.c_str()); }
        long long lost = 0;
        std::string rb;
        for (int k = 0; k < RB_N; ++k)
        { lost += g_rb[k].load(); rb += std::string(" ") + kRbName[k] + "=" + std::to_string(g_rb[k].load()); }
        std::fprintf(stderr, "=== MANA ORACLE rollback census: lost=%lld%s need_in_plan=%lld need_later=%lld ===\n",
                     lost, rb.c_str(), g_rb_need_plan.load(), g_rb_need_later.load());
    }
};
Reporter g_reporter;   // defined after everything it reads, so it is destroyed first

void NoteUnmodeled(const std::string& why)
{
    std::lock_guard<std::mutex> lk(g_reason_mu);
    ++g_unmodeled_reasons[why];
}

// Every flag is counted; the first 25 of each class print (all of them at level 2; the quiet classes
// only at level 2).
bool Count(Cls c)
{
    const long long n = g_cls[c].fetch_add(1, std::memory_order_relaxed) + 1;
    if (QuietClass(c)) { return Level() >= 2; }
    return Level() >= 2 || n <= 25;
}

// ---- text helpers -------------------------------------------------------------------------------
std::string PoolText(const ManaPool& f, int haste)
{
    std::string s;
    const int v[6] = { f.white, f.blue, f.black, f.red, f.green, f.colorless };
    for (int c = 0; c < 6; ++c)
    { for (int k = 0; k < v[c]; ++k) { s += "{"; s.push_back(kLetters[c]); s += "}"; } }
    if (f.wild > 0) { s += "{*x" + std::to_string(f.wild) + "}"; }
    if (haste > 0)  { s += "(haste " + std::to_string(haste) + ")"; }
    return s.empty() ? "-" : s;
}

std::string BoardText(const GameState& s)
{
    const int a = s.active_player_index;
    std::string bf, hand;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != a) { continue; }
        if (!bf.empty()) { bf += ", "; }
        bf += p.card.m_name.str() + "#" + std::to_string(p.card.m_number);
        if (p.tapped)            { bf += "(T)"; }
        if (p.entered_this_turn) { bf += "(new)"; }
        if (p.aura_attached_to > 0) { bf += "@" + std::to_string(p.aura_attached_to); }
    }
    for (const Card& c : s.players[a].hand) { if (!hand.empty()) { hand += ", "; } hand += c.m_name.str(); }
    std::string fl = "float=" + PoolText(s.floating_mana, s.floating_haste_c);
    if (s.floating_creature_mana.Total() > 0) { fl += " creature-float=" + PoolText(s.floating_creature_mana, 0); }
    return "board=[" + bf + "] hand=[" + hand + "] " + fl + " life=" + std::to_string(s.players[a].life);
}

// A switch, not a positional table: the table fell out of step with Action::Kind (four kinds inserted
// mid-enum), so every report's "attachall:" was really an Equip. -Wswitch now flags a missing kind.
const char* KindText(Action::Kind k)
{
    switch (k)
    {
        case Action::Kind::CastFromHand: return "cast";
        case Action::Kind::CastFromGraveyard: return "retrace";
        case Action::Kind::ActivateVial: return "vial";
        case Action::Kind::DiscardToLandsEdge: return "landsedge";
        case Action::Kind::PlayLand: return "playland";
        case Action::Kind::DigDraw: return "dig";
        case Action::Kind::Suspend: return "suspend";
        case Action::Kind::SacForMana: return "sac";
        case Action::Kind::TapForTokens: return "tapfortokens";
        case Action::Kind::TapMillToughness: return "tapmill";
        case Action::Kind::PharikaExile: return "pharika";
        case Action::Kind::BronzePut: return "bronzeput";
        case Action::Kind::BankManaTap: return "banktap";
        case Action::Kind::SacCreatureOutlet: return "sacoutlet";
        case Action::Kind::Channel: return "channel";
        case Action::Kind::GarthActivate: return "garth";
        case Action::Kind::ActivateLoyalty: return "loyalty";
        case Action::Kind::Equip: return "equip";
        case Action::Kind::GraveyardReturnAbility: return "gy-return";
        case Action::Kind::GraveyardPlayAbility: return "gy-play";
        case Action::Kind::GraveyardExileAbility: return "gy-exile";
        case Action::Kind::AttachAllEquipment: return "attachall";
        case Action::Kind::PutFromHandAbility: return "putfromhand";
        case Action::Kind::JitteModeAbility: return "jitte";
        case Action::Kind::ActivateRevealTop: return "revealtop";
        case Action::Kind::ActivatePump: return "pump";
        case Action::Kind::AnimateLand: return "animate";
        case Action::Kind::TapForTokenPay: return "tapfortokenpay";
        case Action::Kind::UntapCreature: return "untapcreature";
        case Action::Kind::ActivateBlink: return "blink";
        case Action::Kind::ActivatePermAbility: return "act";
        case Action::Kind::ActivatePod: return "pod";
        case Action::Kind::GraveyardExileGrow: return "gy-exilegrow";
        case Action::Kind::ComboRoute: return "comboroute";
        case Action::Kind::Eternalize: return "eternalize";
        case Action::Kind::AttachAllFreeEquipment: return "attachallfree";
        case Action::Kind::AuraSwap: return "auraswap";
        case Action::Kind::ActivateUntap: return "untap";
        case Action::Kind::Unearth: return "unearth";
        case Action::Kind::CompanionToHand: return "companion";
        case Action::Kind::MainPreparation: return "main-preparation";
    }
    return "kind?";
}

// The plan as EVERY action it holds (a one-line menu summary can elide some).
std::string PlanText(const TurnSolver::Plan& p)
{
    std::string s = !p.land_decided ? "land=(heuristic)"
                  : (p.land_to_play.empty() ? "no land" : "land=" + p.land_to_play);
    if (p.searched_order) { s += " [ordered]"; }
    for (const Action& a : p.actions)
    {
        s += " + ";
        s += KindText(a.kind);
        s += ":";
        s += a.card_name.str();
        if (a.chosen_x > 0) { s += "(x" + std::to_string(a.chosen_x) + ")"; }
        if (a.enchant_target > 0) { s += "@" + std::to_string(a.enchant_target); }
    }
    return s;
}

std::string TapsText(const PayOption& o)
{
    if (o.engine) { return "(the engine's own)"; }
    if (o.fail) { return "(no payment exists)"; }
    std::string s = o.what == kTapChoiceWhat ? std::string("tap or untap choice (not for mana)") : std::string();
    for (std::size_t i = 0; i < o.taps.size(); ++i)
    {
        const TurnSolver::PreTap& t = o.taps[i];
        if (!s.empty()) { s += " "; }
        s += t.name + "#" + std::to_string(t.num) + ":";
        if (!t.combo.empty()) { for (int c : t.combo) { s.push_back(kLetters[c]); } }
        else if (t.color >= 0 && t.color < 6) { s.push_back(kLetters[t.color]); }
        if (t.sac_crack) { s += "(crack)"; }
        if (t.sac_fodder) { s += "(eat)"; }
        if (t.feed_color >= 0 && t.feed_color < 6) { s += "(feed "; s.push_back(kLetters[t.feed_color]); s += ")"; }
        for (int ac : t.aura_colors) { s += "+"; s.push_back(kLetters[ac]); }
        if (i < o.creature_route.size() && o.creature_route[i])
        {
            // A SUBTYPE source names its subtype, and an any-combination one its wild yield (OracleCreatureTap).
            const CardDefinition* d = CardDatabase::Instance().Lookup(t.name);
            if (d != nullptr && d->params.creature_mana_only && !d->params.mana_only_subtype.empty())
            {
                if (d->params.produces_any_combination) { s.pop_back(); s += "*"; }
                s += "(" + d->params.mana_only_subtype + "-only)";
            }
            else { s += "(creature-only)"; }
        }
    }
    if (o.stash.Total() > 0) { s += (s.empty() ? "" : " ") + std::string("keep-floating ") + PoolText(o.stash, o.stash_haste); }
    if (o.batch_storage_keep >= 0) { s += " (storage keep +" + std::to_string(o.batch_storage_keep) + ")"; }
    if (o.storage_keep_extra != 0) { s += " (line keep " + std::to_string(o.storage_keep_extra) + ")"; }
    return s.empty() ? "(float only)" : s;
}

std::string ScriptText(const std::vector<PayOption>& script)
{
    std::string s;
    for (std::size_t i = 0; i < script.size(); ++i)
    { s += (i ? " ; " : "") + std::string("pay") + std::to_string(i + 1) + "[" + TapsText(script[i]) + "]"; }
    return s.empty() ? "(no payments)" : s;
}

std::string Ctx(const GameState& s, bool pre)
{
    char buf[256];
    std::snprintf(buf, sizeof buf, "seed=%llu job=%s gi=%d T%d m%d",
                  static_cast<unsigned long long>(s.game_seed),
                  escstats::t_job != nullptr ? escstats::t_job : "-", escstats::t_gi, s.turn_number,
                  pre ? 1 : 2);
    return buf;
}

// ---- outcome identity and resources ----------------------------------------------------------------
bool IsPaySacPermanent(const Permanent& p)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
    return d != nullptr && IsPaySacSource(*d);
}

// A permanent's interchangeability class: what makes two copies the same resource for every purpose
// the oracle compares (its tapped flag and temp haste are the resource, so they are NOT in it).
std::string ClassKey(const GameState& s, const Permanent& p, bool age = true)
{
    std::string k = p.card.m_name.str();
    if (p.declared_attack_member) { k += "|declared#" + std::to_string(p.card.m_number); }
    if (p.delayed_death_head != 0) { k += "|death:" + delayeddeath::Key(s, p.delayed_death_head); }
    k += "|"; k += p.card.IsLand() ? "L" : (p.card.IsCreature() ? "C" : "O");
    k += "|"; k += p.counters.KeyFragment();
    k += "|"; k += std::to_string(p.storage_counters) + "," + std::to_string(p.charge_counters);
    if (age) { k += "|"; k += p.entered_this_turn ? "new" : "old"; }
    k += "|"; k += p.is_token ? "tok" : "card";
    return k;
}

// The class of a permanent as a RESOURCE (an untapped source, a hasted body): ClassKey, except that a land which can
// never be a creature forgets whether it entered this turn. The marker only matters to summoning sickness (CR 302.6),
// so an untapped new Mountain is an untapped old Mountain -- but the resource tables read them as two keys, and a
// realisation leaving the other copy up compared as INCOMPARABLE with the menu's board instead of reaching it
// (Colossus Hammer eg1, `U:Mountain|L||0,0|old|card 1>0`; Slivers, the new against the old Sliver Hive). A manland
// (Mutavault, can_animate) keeps it: an animated Mutavault that entered this turn cannot attack.
// ...and a MANA ROCK the same way (a noncreature artifact source, `mana_rock`, that cannot animate): it has no summoning
// sickness to remember either. Dragons gate claude-queue-20261125a (238 ORACLE-GAPs): {Mind Stone + Dragon Tempest} on a
// board with a Mind Stone in play, and the plan's trailing Mind Stone dig. The dig taps the first untapped Mind Stone as
// its {T} before paying its {1}, so "the old stone paid, the new one digs" and "the new one paid, the old one digs" reach
// one frontier board; the {1} is unpayable, the dig rolls its tap back, and the two end boards differ only in which copy
// -- the new or the old -- is left up. The engine's was the other one, so it read as an outcome the oracle never reached.
bool AgeIsInert(const Permanent& p)
{
    if (p.card.IsCreature() || p.is_animated) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
    if (d == nullptr || d->params.can_animate) { return false; }
    return p.card.IsLand() || d->params.mana_rock;
}
std::string ResClassKey(const GameState& s, const Permanent& p)
{
    return AgeIsInert(p) ? ClassKey(s, p, /*age=*/false) : ClassKey(s, p);
}

// Everything but the resources: a COPY with the resources cleared, folded by the engine's own full
// mid-turn identity -- so a field the oracle never thought about still separates two outcomes
// (fail closed: an unthought-of difference makes outcomes INCOMPARABLE, never wrongly dominating).
// `canonical` (end boards) additionally forgets WHICH copy of identical permanents is where.
std::uint64_t CoreKey(const GameState& s, bool canonical = true)
{
    GameState n = s;
    const int a = n.active_player_index;
    n.battlefield.erase(std::remove_if(n.battlefield.begin(), n.battlefield.end(),
                                       [&](const Permanent& p)
                                       { return p.controller_index == a && IsPaySacPermanent(p); }),
                        n.battlefield.end());
    for (Permanent& p : n.battlefield)
    {
        if (p.controller_index != a) { continue; }
        p.tapped        = false;
        p.temp_haste    = false;
        p.mana_tap_mark = 0;
        p.mana_tap_life_loss = 0;
        p.pay_sac_eaten = false;
    }
    n.floating_mana.Clear();
    n.floating_creature_mana.Clear();
    n.floating_bigspell_mana.Clear();
    n.floating_haste_c = 0;
    n.players[a].life            = 0;
    n.players[a].energy_counters = 0;
    // Mid-plan (the frontier's Pareto prune) ids DO matter: a later action can name a permanent by
    // number (a sac source), so two states that differ only in which copy is where may not finish alike.
    if (!canonical) { return TurnSolver::MidTurnStateKeyOfPayment(n); }
    // AGE IS NOT IDENTITY for a land that can never be a creature (ResClassKey's rule, applied to the END board). The
    // frontier prune already folds "old copy tapped, new copy up" with "new copy tapped, old copy up" (the resources
    // forget a plain land's age, and mid-plan cores clear the tapped flags), so the end board must not tell them apart
    // either: Auras seed 30000073 T3 (Horizon Canopy #31 in play, #32 the land drop, Brushland): the engine pays Slippery
    // Bogle off #31 and the dig sacrifices #32, the oracle's surviving frontier pays off #32 and the dig sacrifices #31,
    // and the two end boards -- one tapped Canopy, Brushland tapped for {C}, 18 life -- differed only in whether the
    // surviving Canopy entered this turn (ORACLE-GAP x11,688 on 98,000 games, every one this shape). The marker matters
    // to summoning sickness only (CR 302.6); the landfall condition reads the player's history bit and land-drop count,
    // which stay in the key (LandEnteredUnderControlThisTurn).
    for (Permanent& p : n.battlefield)
    {
        if (p.controller_index == a && p.entered_this_turn && AgeIsInert(p)) { p.entered_this_turn = false; }
    }
    // IDENTITY, NOT IDS. The engine's key mixes each permanent's m_number and the zone ORDER (it
    // replays index-encoded plans), so two boards that differ only in which copy is where -- Shard
    // Volley sacrificing Mountain #21 or the identical #22, two creatures cast in the other order --
    // would read as two boards. Put the copy in a canonical order and renumber every permanent by its
    // place in it, remapping the pointers between permanents (Aura host, Equipment, pair, a token's
    // creator) so the wiring is kept.
    std::map<int, std::string> by_num;
    for (const Permanent& p : n.battlefield) { by_num[p.card.m_number] = p.card.m_name.str(); }
    auto desc = [&](const Permanent& p)
    {
        std::string d = std::to_string(p.controller_index) + "|" + ClassKey(n, p) + "|";
        for (int r : { p.aura_attached_to, p.equipped_to, p.paired_with, p.created_by_number })
        {
            const auto it = by_num.find(r);
            d += (it == by_num.end() ? std::string("-") : it->second) + ",";
        }
        std::vector<std::string> on_me;   // what is attached to / paired with this one
        for (const Permanent& q : n.battlefield)
        {
            if (q.aura_attached_to == p.card.m_number || q.equipped_to == p.card.m_number
                || q.paired_with == p.card.m_number)
            { on_me.push_back(q.card.m_name.str() + (q.delayed_death_head != 0 ? "|death:" + delayeddeath::Key(n, q.delayed_death_head) : "")); }
        }
        std::sort(on_me.begin(), on_me.end());
        for (const std::string& x : on_me) { d += x + ";"; }
        return d;
    };
    {
        std::vector<std::pair<std::string, std::size_t>> order;
        for (std::size_t i = 0; i < n.battlefield.size(); ++i) { order.emplace_back(desc(n.battlefield[i]), i); }
        std::stable_sort(order.begin(), order.end(),
                         [](const auto& x, const auto& y) { return x.first < y.first; });
        std::vector<Permanent> bf;
        bf.reserve(n.battlefield.size());
        std::map<int, int> renum;
        for (std::size_t j = 0; j < order.size(); ++j)
        {
            bf.push_back(n.battlefield[order[j].second]);
            renum[bf.back().card.m_number] = 1000000000 + static_cast<int>(j);
        }
        auto re = [&](int& r) { const auto it = renum.find(r); if (it != renum.end()) { r = it->second; } };
        for (Permanent& p : bf)
        {
            re(p.card.m_number);
            re(p.aura_attached_to);
            re(p.equipped_to);
            re(p.paired_with);
            re(p.created_by_number);
        }
        n.battlefield.swap(bf);
    }
    auto by_name = [](const Card& x, const Card& y) { return x.m_name.str() < y.m_name.str(); };
    for (Player& pl : n.players)
    {
        std::stable_sort(pl.hand.begin(), pl.hand.end(), by_name);
        // GRAVEYARD ORDER (Krovikan Horror; GyR_GraveyardOrder): the order from the lowest order reader up is a STATE
        // (gyorder::SuffixFold, folded by the key below), so only the prefix under it is canonicalised -- sorting the
        // whole zone would make the canonical end board order-blind and merge boards that differ in what sits directly
        // above a Horror. With the bit clear, or no reader in the graveyard, the whole zone is sorted as before.
        const int gy_i0 = (n.deck_gy_readers & GyR_GraveyardOrder) != 0 ? gyorder::LowestReaderIndex(pl.graveyard) : -1;
        std::stable_sort(pl.graveyard.begin(), gy_i0 >= 0 ? pl.graveyard.begin() + gy_i0 : pl.graveyard.end(), by_name);
    }
    std::stable_sort(n.exile.begin(), n.exile.end(), by_name);
    return TurnSolver::MidTurnStateKeyOfPayment(n);
}

// What is attached to `p` (Auras, Equipment), sorted -- the part of a permanent's resource value ClassKey
// cannot see from the permanent alone. An enchanted land is not its bare twin's equal: EDF seed 3003 T5, Aether
// Hub #3 carrying Wild Growth and the plan's new Fertile Ground taps for three, the bare Hub #4 for one, and the
// prune below read "Hub #3 untapped" as covered by "Hub #4 untapped" (one more Brushland and a life up) -- so it
// dropped the board the engine's line continues from and reported nine ORACLE-GAPs (BuildSources already keys
// such a copy apart for the payment table).
std::string AttachedKey(const GameState& s, const Permanent& p)
{
    std::vector<std::string> on;
    for (const Permanent& q : s.battlefield)
    {
        if (q.aura_attached_to == p.card.m_number || q.equipped_to == p.card.m_number)
        { on.push_back(q.card.m_name.str() + (q.delayed_death_head != 0 ? "|death:" + delayeddeath::Key(s, q.delayed_death_head) : "")); }
    }
    if (on.empty()) { return std::string(); }
    std::sort(on.begin(), on.end());
    std::string k = "|on:";
    for (const std::string& x : on) { k += x + ";"; }
    return k;
}

// The permanents the plan being realised taps or sacrifices itself (Realize's plan_srcs). Such a copy is
// not its twins' equal -- tapping it for mana strands that action -- so BuildSources keys it apart. EDF
// seed 3508 T4: Wild Growth, then Conservatory #13's {4},{T}: investigate. The fold tapped #13 (the lower
// of two Conservatories) for the Wild Growth, the activation lost its source, and the oracle missed the
// painless line the engine pays with #14 (an ORACLE-GAP, "life engine 20 oracle 19").
// The same holds where a payment's RESULT is folded (2026-11-03, Vampires): the frontier's Pareto prune
// (Resources, below) and the payment table's one-option-per-result dedupe (PayEnum::PayAndRecord). Both
// read keys that do not say WHICH copy of identical permanents is tapped (the class counts; the engine's
// mid-turn key folds a permanent by name), so "Voldaren Estate #58 taps for {C}" and "#57 taps for {C}"
// were one result. The table reaches the plan's own Blood source #57 first (keyed apart, it is its own
// class), so #57 stood for both; the Blood activation then found #57 tapped and dropped, and the line the
// engine plays -- #58 for the mana, #57 for the Blood -- was never reached: 7,208 ORACLE-GAPs in 100,000
// Vampires games ("Voldaren Estate#58 tapped by engine only"). A plan source's tapped flag is now part of
// both identities.
// Slivers pass 1 (~6,000 ORACLE-GAPs) is the same fold with Mutavault: {animate #32 + animate #33}, each paying its
// own animation (AnimateLand names the land by number, so it is a plan source); the prune kept "#33 pays for #32",
// after which #33's own animation had no source.
thread_local const std::set<int>* t_plan_srcs = nullptr;
// ...and the HOST of every land Aura the engine's own line put on a land the plan does not name: one drawn mid-turn and
// cast by a continuation. Cipher seed 7310010 gi9 T7: Last Thoughts drew Wild Growth, the engine paid it with Botanical
// Sanctum #6 and tapped the enchanted #5 for Hidden Strings' {1}{U}; the fold read "#6 pays" as "#5 pays" and only the
// host's tap was kept, so the engine's outcome was an ORACLE-GAP.
thread_local std::vector<int> t_line_aura_hosts;
struct LineAuraHostScope
{
    std::vector<int> saved;
    LineAuraHostScope(const GameState& root, const GameState& end) : saved(std::move(t_line_aura_hosts))
    {
        t_line_aura_hosts.clear();
        for (const Permanent& q : end.battlefield)
        {
            if (q.aura_attached_to <= 0 || q.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
            if (d == nullptr || !d->params.is_land_aura) { continue; }
            const bool old = std::any_of(root.battlefield.begin(), root.battlefield.end(), [&](const Permanent& r)
            { return r.card.m_number == q.card.m_number && r.aura_attached_to == q.aura_attached_to; });
            if (!old) { t_line_aura_hosts.push_back(q.aura_attached_to); }
        }
    }
    ~LineAuraHostScope() { t_line_aura_hosts = std::move(saved); }
    LineAuraHostScope(const LineAuraHostScope&) = delete;
    LineAuraHostScope& operator=(const LineAuraHostScope&) = delete;
};
// ...and, while a realisation runs, every TWINNED permanent a {T}-cost activation names by number
// (TurnSolver::IsTwinnedNumberedTapSource), judged on the board at hand -- a land drop can make the twin
// mid-plan. A breakpoint CONTINUATION, which the plan does not list, can name one: a positional bp_choice
// indexes a list derived on the board as it stands, so the same plan continues differently depending on
// WHICH of two Voldaren Estates the payments left untapped (Vampires seed 30000159 T5: the engine pays Aether
// Vial with Estate #57 and its continuation makes a Blood with #59; the board where #59 paid the Vial
// continued with no Blood, and the prune had dropped the #57 branch as the same resources -- ORACLE-GAP).
thread_local bool t_key_twin_taps = false;
// A deferred Karoo drop can choose which land to return after payments. Two
// identical lands tapped in different orders are therefore distinct resources.
// Keep this distinction only while a Karoo is available in hand.
thread_local bool t_key_karoo_lands = false;
bool KeyedApart(const GameState& s, const Permanent& p)
{
    if (t_plan_srcs != nullptr && t_plan_srcs->count(p.card.m_number) != 0) { return true; }
    if (t_key_karoo_lands && p.card.IsLand()) { return true; }
    if (!t_key_twin_taps || s.battlefield.empty()) { return false; }
    // Damage-event decks can distinguish WHEN otherwise identical lands pay: a second Vito can
    // turn a later Ancient Tomb's pain into the winning drain. The usual land-age fold merges an
    // old Tomb with this turn's land drop after the first payment, even though the later payment
    // then runs through a different source order. Keep those two copies apart mid-line.
    if (s.dmg_events_armed && p.card.IsLand())
    {
        for (const Permanent& q : s.battlefield)
        {
            if (q.card.m_number != p.card.m_number && q.controller_index == p.controller_index
                && q.card.m_name == p.card.m_name && q.entered_this_turn != p.entered_this_turn)
            { return true; }
        }
    }
    const std::ptrdiff_t i = &p - s.battlefield.data();
    return i >= 0 && static_cast<std::size_t>(i) < s.battlefield.size()
        && TurnSolver::IsTwinnedNumberedTapSource(s, static_cast<std::size_t>(i));
}

// The permanents a cast's PINNED sacrifice cost names by stable card number (tutor_target): Fireblast's alternative
// cost "fireblast:<n1>,<n2>" (TurnSolver's FireblastPinOf, paid by SpellEffects' PayFireblastAlternative) and Walk the
// Aeons' buyback "buyback:<n1>,<n2>,<n3>" (PayWalkBuyback). They are the plan's own sources exactly as a sac_victim_id
// is: the pinned copy, not its twin, is the one the cost eats. 1 Drop Burn / Creature Burn gate claude-queue-20261127a
// (~4,200 ORACLE-GAPs, 2,493+ of 200,000 games): {land=Mountain + Fireblast(pin #31,#32) + Lava Spike + Lavamancer}.
// The engine taps the two pinned Mountains for {R}{R} before they are sacrificed and keeps the new Mountain up; the
// frontier prune read "#33 (new) taps" and "#31 taps" as one resource (AgeIsInert folds a land's age), kept #33, and
// the engine's own outcome was never reached. Keyed apart (t_plan_srcs), the pinned copies' taps are their own.
void InsertCostPinSources(const Action& a, std::set<int>& out)
{
    if (a.kind != Action::Kind::CastFromHand) { return; }
    const std::string& t = a.tutor_target.str();
    std::size_t at = 0;
    if (t.compare(0, 10, "fireblast:") == 0)    { at = 10; }
    else if (t.compare(0, 8, "buyback:") == 0) { at = 8; }
    else { return; }
    const char* p = t.c_str() + at;
    for (;;)
    {
        char* end = nullptr;
        const long n = std::strtol(p, &end, 10);
        if (end == p) { return; }
        if (n > 0) { out.insert(static_cast<int>(n)); }
        if (*end != ',') { return; }
        p = end + 1;
    }
}

// The resources. `with_float`: mid-plan (a frontier) the floating pools are resources; at the END of
// the apply they are not -- the plan is the whole main phase, and the pool empties when it ends.
// A copy the plan being realised uses itself (t_plan_srcs) is its own resource, never its twins'.
using Res = std::map<std::string, int>;
// THE OPPONENT'S LIFE IS A RESOURCE OF THE CHECK (a goldfish: lower is better, it is the objective). A payment can
// move it: Prevent Damage's pain is a damage event Tamanoa turns into lifegain and Vito / Dina into opponent life
// LOSS, and a drip land gives life (reversed into loss by Tainted Remedy). Without it a painless payment read as
// covering the painful one that drained the opponent. Keyed only while a CHECK runs (AuditDecision, AuditLine):
// the shared engine payer's RefinePayment reads the same tables (ManaPayment.cpp PayRefineAfter) and must not
// move, so it holds this at 0 for its own extent (RefinePayment, below).
thread_local int t_opp_keyed = 0;
struct OppKeyScope
{
    int saved;
    explicit OppKeyScope(int v) : saved(t_opp_keyed) { t_opp_keyed = v; }
    ~OppKeyScope() { t_opp_keyed = saved; }
    OppKeyScope(const OppKeyScope&) = delete;
    OppKeyScope& operator=(const OppKeyScope&) = delete;
};
// Measured on Prevent Damage games 0-395 (2026-11-04): no flag, prune or apply count moved with the key on or
// off -- the pass-1 DOMINATED-LIFE lines are not drain-blind -- so this is a soundness guard, not a fix.
bool OppLifeKeyed() { return t_opp_keyed != 0; }
Res Resources(const GameState& s, bool with_float)
{
    Res r;
    const int a = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != a) { continue; }
        std::string k = ResClassKey(s, p) + AttachedKey(s, p);
        if (KeyedApart(s, p)) { k += "|plan#" + std::to_string(p.card.m_number); }
        if (!p.tapped)    { ++r["U:" + k]; }
        if (p.temp_haste) { ++r["H:" + k]; }
    }
    r["L:life"]   = s.players[a].life;
    if (OppLifeKeyed()) { r["O:opp"] = -s.players[1 - a].life; }
    r["E:energy"] = s.players[a].energy_counters;
    if (with_float)
    {
        const ManaPool* pools[3] = { &s.floating_mana, &s.floating_creature_mana, &s.floating_bigspell_mana };
        const char* tag[3] = { "F:", "FC:", "FB:" };
        for (int i = 0; i < 3; ++i)
        {
            const ManaPool& f = *pools[i];
            const int v[7] = { f.white, f.blue, f.black, f.red, f.green, f.colorless, f.wild };
            for (int c = 0; c < 7; ++c) { if (v[c] != 0) { r[std::string(tag[i]) + "WUBRGC*"[c]] = v[c]; } }
        }
        if (s.floating_haste_c != 0) { r["F:h"] = s.floating_haste_c; }
    }
    return r;
}

int Get(const Res& r, const std::string& k) { auto it = r.find(k); return it == r.end() ? 0 : it->second; }

// GENERAL FLOAT COVERS A RESTRICTED UNIT OF THE SAME KEY (Boars 5d sweep, seed 97013). A unit floating in the GENERAL
// pool (F:) can pay everything a creature-only (FC:) or big-spell-only (FB:) unit of the same colour can, and more,
// so a board holding the general unit is at least as good as one holding the restricted one. Without this the
// payment refine could never give back a general source whose re-tap makes general mana where the engine's payment
// had floated a restricted unit: Decimator's emerge {5}{G}{G}{G} off {Hierarch (the victim), four lands, Birds,
// Somberwald Sage for its last 2} floated one creature-only {W}; {Hierarch, four lands, Sage x3} pays it exactly and
// gives Birds back (whose re-tap makes a general {W}), but the per-key compare read FC:W 0 < 1 and refused it --
// Birds stayed tapped and missed the lethal swing. In place on two [pool][key] tables (pool 0 general, 1 creature-
// only, 2 big-spell-only; keys WUBRGC*): each restricted deficit is moved onto x's general surplus of that key.
// Inert unless a restricted reserve is nonzero, i.e. on every board without Sage / Troyan-type sources.
void CoverRestrictedFromGeneral(int (&u)[3][7], const int (&v)[3][7])
{
    for (int c = 0; c < 7; ++c)
    {
        for (int r = 1; r < 3; ++r)
        {
            const int need = v[r][c] - u[r][c];
            if (need <= 0) { continue; }
            const int spare = u[0][c] - v[0][c];
            const int t = std::min(need, std::max(0, spare));
            u[0][c] -= t; u[r][c] += t;
        }
    }
}
void CoverRestrictedFromGeneral(Res& a, const Res& b)
{
    static const char kKeys[] = "WUBRGC*";
    for (int c = 0; c < 7; ++c)
    {
        const std::string g = std::string("F:") + kKeys[c];
        for (const char* tag : { "FC:", "FB:" })
        {
            const std::string k = std::string(tag) + kKeys[c];
            const int need = Get(b, k) - Get(a, k);
            if (need <= 0) { continue; }
            const int t = std::min(need, std::max(0, Get(a, g) - Get(b, g)));
            if (t <= 0) { continue; }
            a[g] -= t;
            if (a[g] == 0) { a.erase(g); }
            a[k] += t;
        }
    }
}

// a >= b on every resource. `strict` is set when some resource is strictly larger.
bool Covers(const Res& a_in, const Res& b, bool* strict)
{
    Res a_adj;
    const Res* ap = &a_in;
    if (a_in.find("F:W") != a_in.end() || a_in.find("F:U") != a_in.end() || a_in.find("F:B") != a_in.end()
        || a_in.find("F:R") != a_in.end() || a_in.find("F:G") != a_in.end() || a_in.find("F:C") != a_in.end()
        || a_in.find("F:*") != a_in.end())
    {
        bool restricted = false;
        for (const auto& kv : b) { if (kv.first.rfind("FC:", 0) == 0 || kv.first.rfind("FB:", 0) == 0) { restricted = true; break; } }
        if (restricted) { a_adj = a_in; CoverRestrictedFromGeneral(a_adj, b); ap = &a_adj; }
    }
    const Res& a = *ap;
    bool st = false;
    for (const auto& kv : b) { if (Get(a, kv.first) < kv.second) { return false; } }
    for (const auto& kv : a)
    {
        const int y = Get(b, kv.first);
        if (kv.second < y) { return false; }
        if (kv.second > y) { st = true; }
    }
    if (strict != nullptr) { *strict = st; }
    return true;
}

// Covers(Resources(x, with_float), Resources(y, with_float), strict), read off the two boards
// without building x's table: when they hold the same permanents in the same places with the same class keys
// (ClassKey + AttachedKey) and x untaps at least every permanent y does, the "U:" counts cover class by class and
// are strictly larger exactly where x untaps one y tapped; "H:", life, energy and the pools compare as numbers. Any
// other pair of boards takes the tables. The refine compares a re-payment against the engine's own payment of one
// bill from one board, thousands of times a game (EDF seed 1130464 gi463: 3.1M candidates, the tables ~18% of the
// game's time -- AttachedKey walks the battlefield per permanent). MTG_ORACLE_COVERS_VERIFY=1 checks every fast
// answer against the tables.
// THE {C} FOLD of the payment refine (MTG_PAY_REFINE_C_FOLD, item 5d half 2). Set only for RefinePaymentImpl's extent, and
// only in a deck with no {C} pip (GameState::deck_spends_c_pip false): there a floating {C} can pay a generic pip and
// nothing else, and every other unit of the same pool can pay that generic too (the GenericCFirstScope fold the payer
// already makes on that same bit), so a {C} the engine's payment floated is covered by any surplus unit of the
// candidate's same pool. Angels mana-clean s30210844 T3: Serra the Benevolent's {2}{W}{W} off Plains + Remote Farm +
// Sol Ring floated {C}; Remote Farm + Sol Ring pays it exactly and gives the Plains back, whose re-tap makes a {W} --
// the per-key compare refused it, and Lightstall Inquisitor's {W} had to tap Giada. A haste-tagged {C} is compared
// on its own (floating_haste_c) and so never folds. The mana oracle's own verdicts never set it.
thread_local bool t_cover_c_fold = false;

bool CoversBoards(const GameState& x, const GameState& y, bool with_float, bool* strict)
{
    const int a = x.active_player_index;
    bool fast = a == y.active_player_index && x.battlefield.size() == y.battlefield.size();
    bool st = false;
    for (std::size_t i = 0; fast && i < x.battlefield.size(); ++i)
    {
        const Permanent& p = x.battlefield[i];
        const Permanent& q = y.battlefield[i];
        if (p.card.m_number != q.card.m_number || p.controller_index != q.controller_index
            || p.aura_attached_to != q.aura_attached_to || p.equipped_to != q.equipped_to
            || p.card.m_name_hash != q.card.m_name_hash) { fast = false; break; }
        if (p.controller_index != a) { continue; }
        if (p.temp_haste != q.temp_haste || p.storage_counters != q.storage_counters
            || p.charge_counters != q.charge_counters || p.entered_this_turn != q.entered_this_turn
            || p.is_token != q.is_token || p.card.IsLand() != q.card.IsLand() || p.card.IsCreature() != q.card.IsCreature()
            || (p.tapped && !q.tapped)
            || ((!p.counters.empty() || !q.counters.empty()) && p.counters.KeyFragment() != q.counters.KeyFragment()))
        { fast = false; break; }
        if (!p.tapped && q.tapped) { st = true; }
    }
    if (!fast) { return Covers(Resources(x, with_float), Resources(y, with_float), strict); }
    const Player& px = x.players[a];
    const Player& py = y.players[a];
    bool ok = px.life >= py.life && px.energy_counters >= py.energy_counters;
    st = st || px.life > py.life || px.energy_counters > py.energy_counters;
    if (OppLifeKeyed())
    {
        const int ox = x.players[1 - a].life, oy = y.players[1 - a].life;
        ok = ok && ox <= oy;
        st = st || ox < oy;
    }
    if (ok && with_float)
    {
        const ManaPool* xs[3] = { &x.floating_mana, &x.floating_creature_mana, &x.floating_bigspell_mana };
        const ManaPool* ys[3] = { &y.floating_mana, &y.floating_creature_mana, &y.floating_bigspell_mana };
        int uu[3][7], vv[3][7];
        for (int i = 0; i < 3; ++i)
        {
            const ManaPool& f = *xs[i];
            const ManaPool& g = *ys[i];
            const int u0[7] = { f.white, f.blue, f.black, f.red, f.green, f.colorless, f.wild };
            const int v0[7] = { g.white, g.blue, g.black, g.red, g.green, g.colorless, g.wild };
            for (int c = 0; c < 7; ++c) { uu[i][c] = u0[c]; vv[i][c] = v0[c]; }
        }
        CoverRestrictedFromGeneral(uu, vv);
        for (int i = 0; i < 3 && ok; ++i)
        {
            const int* u = uu[i];
            const int* v = vv[i];
            if (t_cover_c_fold && u[5] < v[5])
            {
                // Spend the other keys' surplus on the {C} deficit; what is left over is still a strict gain.
                int spare = 0;
                for (int c = 0; c < 7; ++c) { if (c != 5 && u[c] > v[c]) { spare += u[c] - v[c]; } }
                const int need = v[5] - u[5];
                if (spare < need) { ok = false; break; }
                for (int c = 0; c < 7; ++c) { if (c != 5 && u[c] < v[c]) { ok = false; break; } }
                if (!ok) { break; }
                if (spare > need) { st = true; }
                continue;
            }
            for (int c = 0; c < 7; ++c) { if (u[c] < v[c]) { ok = false; break; } if (u[c] > v[c]) { st = true; } }
        }
        if (x.floating_haste_c < y.floating_haste_c) { ok = false; }
        if (x.floating_haste_c > y.floating_haste_c) { st = true; }
    }
    static const bool s_verify = EnvOn("MTG_ORACLE_COVERS_VERIFY");
    if (s_verify && !t_cover_c_fold)
    {
        bool st2 = false;
        const bool ok2 = Covers(Resources(x, with_float), Resources(y, with_float), &st2);
        if (ok2 != ok || (ok && st2 != st))
        {
            std::lock_guard<std::mutex> lk(g_print_mu);
            std::fprintf(stderr, "[oracle-covers] MISMATCH fast %d/%d tables %d/%d\n", ok ? 1 : 0, st ? 1 : 0, ok2 ? 1 : 0, st2 ? 1 : 0);
        }
    }
    if (ok && strict != nullptr) { *strict = st; }
    return ok;
}

// Where `a` has MORE than `b`, as "key a>b" -- what a "fewer resources" verdict is about.
std::string MoreText(const Res& a, const Res& b)
{
    std::string s;
    for (const auto& kv : a)
    {
        const int y = Get(b, kv.first);
        if (kv.second > y) { s += (s.empty() ? "" : ", ") + kv.first + " " + std::to_string(kv.second) + ">" + std::to_string(y); }
    }
    return s;
}

// The names of the hand cards a line used (cast, put, pitched): in the root hand, gone at the end.
std::multiset<std::string> LeftHand(const GameState& root, const GameState& fin)
{
    std::multiset<int> now;
    for (const Card& c : fin.players[fin.active_player_index].hand) { now.insert(c.m_number); }
    std::multiset<std::string> out;
    for (const Card& c : root.players[root.active_player_index].hand)
    {
        auto it = now.find(c.m_number);
        if (it != now.end()) { now.erase(it); continue; }
        out.insert(c.m_name.str());
    }
    return out;
}

// Which LINE a realisation played: the hand cards it used, how many spells it cast, how deep it drew.
// Two realisations of one plan that differ here took different continuations after a draw.
std::string LineKey(const GameState& root, const GameState& fin)
{
    std::string k;
    for (const std::string& n : LeftHand(root, fin)) { k += n + ","; }
    k += "|" + std::to_string(fin.spells_cast_this_turn);
    k += "|" + std::to_string(fin.players[fin.active_player_index].library.size());
    // Where each NEW Aura went. A breakpoint's continuation is chosen by a solver inside the apply,
    // from the board the payments left, so two payments can send the same Wild Growth to two lands
    // (EDF seed 3129 T3: the engine's Living Wish payment floats a wild unit, the oracle's a concrete
    // colour, and the continuation hosts the Aura on the fetched Wastes or on the Coast). Those are two
    // continuations, not one line paid two ways. A plan's own Aura casts name their host, so every
    // realisation of the plan agrees on it.
    std::set<int> old;
    for (const Permanent& p : root.battlefield) { old.insert(p.card.m_number); }
    std::vector<std::string> hosts;
    for (const Permanent& p : fin.battlefield)
    {
        if (p.aura_attached_to == 0 || old.count(p.card.m_number) != 0) { continue; }
        for (const Permanent& h : fin.battlefield)
        {
            if (h.card.m_number != p.aura_attached_to) { continue; }
            hosts.push_back(p.card.m_name.str() + ">" + h.card.m_name.str() + (h.entered_this_turn ? "*" : ""));
            break;
        }
    }
    std::sort(hosts.begin(), hosts.end());
    for (const std::string& h : hosts) { k += "|" + h; }
    return k;
}

bool Includes(const std::multiset<std::string>& big, const std::multiset<std::string>& small)
{
    std::multiset<std::string> b = big;
    for (const std::string& s : small)
    {
        auto it = b.find(s);
        if (it == b.end()) { return false; }
        b.erase(it);
    }
    return true;
}

// ---- the mana table: minimal payments ----------------------------------------------------------
struct Face
{
    TurnSolver::PreTap pt;
    int  col[6]   = { 0, 0, 0, 0, 0, 0 };   // OPTIMISTIC colours it can supply (a fed face: its outputs)
    int  net      = 0;                       // measured net units (a fed face: outputs minus its feed)
    bool fed      = false;
    bool creature = false;                   // the restricted route (OracleCreatureTap)
    // The tap turns exactly its own source from untapped to tapped and nothing else (no sacrifice, no
    // other permanent tapped or untapped). RefinePayment's surplus bound counts released sources by it.
    bool regular  = false;
    int  wild     = 0;                       // measured: the `wild` units the tap adds (every pool)
    bool gains    = false;                   // measured: the tap raises its controller's life or energy
    // PayEnum's PRE-TAP MEMO (see PayEnum::memo_on): a regular, unfed, unrestricted face's EFFECT -- the tap's
    // post-board key with every floating pool put back as it was (TapFoldKey) -- and its exact per-field pool
    // delta (kPoolFields: general, creature-only, big-spell pools, then the haste {C}).
    static constexpr int kPoolFields = 34;
    bool          pre_ok = false;
    std::uint64_t effect = 0;
    int           pd[kPoolFields] = {};
};
struct SrcClass
{
    bool              land = false;
    std::string       name;
    std::vector<int>  nums;     // untapped copies, ascending m_number
    std::vector<Face> faces;
    int               max_net = 0;
};

int LetterIndex(char ch)
{
    const char* hit = std::strchr(kLetters, ch);
    return (hit == nullptr || ch == '\0') ? -1 : static_cast<int>(hit - kLetters);
}

int AllFloat(const GameState& s)
{ return s.floating_mana.Total() + s.floating_creature_mana.Total() + s.floating_bigspell_mana.Total(); }

// A warm per-thread scratch board (RampScratch / PayScratch's shape): the probes below copy-ASSIGN into a reused
// GameState, so its zone vectors keep their capacity instead of being allocated per probe -- the refine runs a
// table, verifies and replays per triggered payment, a few thousand board copies a game. A deque, so a nested
// probe never relocates a board an outer frame holds.
struct OracleScratch
{
    explicit OracleScratch(const GameState& src)
    {
        static thread_local std::deque<GameState> pool;
        static thread_local std::size_t           depth = 0;
        while (pool.size() <= depth) { pool.emplace_back(); }
        m_state = &pool[depth];
        m_depth = &depth;
        ++depth;
        *m_state = src;
    }
    ~OracleScratch() { --(*m_depth); }
    OracleScratch(const OracleScratch&)            = delete;
    OracleScratch& operator=(const OracleScratch&) = delete;
    GameState& Board() const { return *m_state; }
private:
    GameState*   m_state = nullptr;
    std::size_t* m_depth = nullptr;
};

// The post-tap memo's board key (PayEnum::memo_on): the full mid-turn state key plus, per permanent, the transient
// payment fields that key leaves out because no breakpoint ever holds them -- tapped (twins apart, by number), the
// Prevent Damage tap mark (Permanent::mana_tap_mark: which land's pain / Manabarbs events the payment's flush will
// deal), a pay-sacrifice and a temporary haste. Measured necessary: without the mark, Karplusan Forest {G} +
// Brushland {C} and Karplusan {C} + Brushland {G} shared a key and lost a result (seed 30017158 T6).
std::uint64_t TapFoldKey(const GameState& sc)
{
    std::uint64_t k = TurnSolver::MidTurnStateKeyOfPayment(sc);
    for (const Permanent& p : sc.battlefield)
    {
        if (!p.tapped && p.mana_tap_mark == 0 && p.mana_tap_life_loss == 0 && !p.pay_sac_eaten && !p.temp_haste) { continue; }
        k = (k ^ (0x7A9Dull + static_cast<std::uint64_t>(p.card.m_number)
                  + (static_cast<std::uint64_t>(p.mana_tap_mark) << 32)
                  + (static_cast<std::uint64_t>(p.tapped ? 1 : 0) << 48)
                  + (static_cast<std::uint64_t>(p.pay_sac_eaten ? 1 : 0) << 49)
                  + (static_cast<std::uint64_t>(p.temp_haste ? 1 : 0) << 50))) * 0x9E3779B97F4A7C15ULL;
        if (p.mana_tap_life_loss != 0)
        { k = (k ^ (0x11FEC055ull + static_cast<std::uint64_t>(p.mana_tap_life_loss))) * 0x9E3779B97F4A7C15ULL; }
    }
    return k;
}
// Set by MinimalPayments while it builds its table with the memo on: MeasureFace then keys each face's effect.
thread_local bool t_face_effect = false;

// Measure a face on a scratch copy: what the tap adds. A fed face is asked with a generous pre-fill so
// its feed can always be met; its net is then (outputs - feed).
bool MeasureFace(const GameState& state, Face& f)
{
    OracleScratch scr(state);
    GameState& sc = scr.Board();
    if (f.fed)
    {
        sc.floating_mana.white += 2; sc.floating_mana.blue  += 2; sc.floating_mana.black += 2;
        sc.floating_mana.red   += 2; sc.floating_mana.green += 2; sc.floating_mana.colorless += 3;
    }
    const int before = AllFloat(sc);
    // Every pool the tap could have filled (a restricted tap lands in the creature-only pool, or in the
    // general one when it pays a creature's ability), summed colour by colour.
    auto all_pools = [](const GameState& g)
    {
        ManaPool t = g.floating_mana;
        t.AddPool(g.floating_creature_mana);
        t.AddPool(g.floating_bigspell_mana);
        return t;
    };
    const ManaPool fb = all_pools(sc);
    const ManaPool gb = sc.floating_mana, cb = sc.floating_creature_mana, bb = sc.floating_bigspell_mana;
    const int hb = sc.floating_haste_c;
    const std::string why = f.creature ? OracleCreatureTap(sc, f.pt) : ApplyEnginePreTap(sc, f.pt);
    if (!why.empty()) { return false; }
    f.net = AllFloat(sc) - before;
    f.regular = sc.battlefield.size() == state.battlefield.size();
    for (std::size_t i = 0; i < sc.battlefield.size() && f.regular; ++i)
    {
        const Permanent& p0 = state.battlefield[i];
        const Permanent& p1 = sc.battlefield[i];
        if (p0.card.m_number != p1.card.m_number) { f.regular = false; }
        else if (p0.card.m_number == f.pt.num) { f.regular = !p0.tapped && p1.tapped; }
        else if (p0.tapped != p1.tapped) { f.regular = false; }
    }
    f.wild = std::max(0, all_pools(sc).wild - fb.wild);
    {
        const int ap = state.active_player_index;
        f.gains = sc.players[ap].life > state.players[ap].life
               || sc.players[ap].energy_counters > state.players[ap].energy_counters;
    }
    if (!f.fed)
    {
        const ManaPool fa = all_pools(sc);
        f.col[0] = fa.white - fb.white; f.col[1] = fa.blue - fb.blue; f.col[2] = fa.black - fb.black;
        f.col[3] = fa.red - fb.red;     f.col[4] = fa.green - fb.green; f.col[5] = fa.colorless - fb.colorless;
        for (int& c : f.col) { c = std::max(0, c); }
        // A wild unit can be any colour: optimistic.
        if (fa.wild > fb.wild) { for (int c = 0; c < 5; ++c) { f.col[c] += fa.wild - fb.wild; } }
    }
    else
    {
        if (!f.pt.combo.empty())
        {
            for (int c : f.pt.combo) { ++f.col[c]; }
            // The fed filter's named output is only part of its tap. A fixed-colour land Aura
            // (Wild Growth, Overgrowth) also adds mana when the enchanted filter is tapped.
            // Without those colours the optimistic cover test can discard a real payment before
            // PerformTaps checks it (Sea Creatures: newly cast Wild Growth on Flooded Grove).
            static const bool s_fixed_aura = EnvOn("MTG_ORACLE_FED_COMBO_FIXED_AURA", true);
            if (s_fixed_aura)
            {
                for (const Permanent& p : state.battlefield)
                {
                    if (p.card.m_number != f.pt.num || !p.card.IsLand()) { continue; }
                    ManaPool bonus;
                    LandAuraAddToPoolOfLand(bonus, state, p);
                    f.col[0] += bonus.white; f.col[1] += bonus.blue; f.col[2] += bonus.black;
                    f.col[3] += bonus.red;   f.col[4] += bonus.green; f.col[5] += bonus.colorless;
                    break;
                }
            }
        }
        else if (f.pt.color >= 0) { f.col[f.pt.color] += std::max(1, f.net + 1); }
        for (int ac : f.pt.aura_colors) { ++f.col[ac]; }
    }
    // After f.col (it reads the post-tap pools): the effect key is taken with the pools put back.
    if (t_face_effect && !f.fed && !f.creature && f.regular)
    {
        auto put = [](int* d, const ManaPool& a, const ManaPool& b)
        {
            const int v[11] = { a.white - b.white, a.blue - b.blue, a.black - b.black, a.red - b.red, a.green - b.green,
                                a.colorless - b.colorless, a.wild - b.wild, a.wild_c - b.wild_c,
                                a.wild_phantom - b.wild_phantom, a.wild_conv - b.wild_conv, a.snow_units - b.snow_units };
            std::copy(v, v + 11, d);
        };
        put(f.pd, sc.floating_mana, gb);
        put(f.pd + 11, sc.floating_creature_mana, cb);
        put(f.pd + 22, sc.floating_bigspell_mana, bb);
        f.pd[33] = sc.floating_haste_c - hb;
        sc.floating_mana = gb; sc.floating_creature_mana = cb; sc.floating_bigspell_mana = bb; sc.floating_haste_c = hb;
        f.effect = TapFoldKey(sc);
        f.pre_ok = true;
    }
    return true;
}

// THE USEFUL COLOURS (the USER's "table of possible useful mana combinations"): the colours any card the
// player owns can ever spend -- the bill's own, and every coloured pip (hybrid halves included) across
// hand, library, graveyard, battlefield, sideboard and the staged zones. A colour outside this set can
// only ever pay a generic pip, so every such face of one source is the SAME payment: the oracle keeps
// one representative of them and {C} itself (a painland's {C} is painless, Aether Hub's costs no {E}).
// (Converge -- Bring to Light, 2026-12-24 -- stays exact: its colour spend is a searched mask that becomes COLOURED
// PIPS of the bill (ApplyConvergeMask), so the useful set sees it. Sunburst, which would count colours paid into
// generic pips, is in no list.)
void AddCostColors(int& m, const ManaCost& c)
{
    if (c.white > 0) { m |= 1; }
    if (c.blue  > 0) { m |= 2; }
    if (c.black > 0) { m |= 4; }
    if (c.red   > 0) { m |= 8; }
    if (c.green > 0) { m |= 16; }
    for (int h = 0; h < c.hybrid_count; ++h)
    {
        const int a = c.hybrid_pair[h] >> 4, b = c.hybrid_pair[h] & 15;
        if (a >= 0 && a < 5) { m |= 1 << a; }
        if (b >= 0 && b < 5) { m |= 1 << b; }
    }
}
int UsefulColorMask(const GameState& s, const ManaCost& cost)
{
    int m = 0;
    AddCostColors(m, cost);
    // A card in a GAME's zones carries its name and number, not its cost (the cost lives on the
    // definition: EDF seed 3002 T3 read every hand card's cost as empty, so the table kept only the bill's
    // own colours and folded away the {U} a Fertile Ground bonus floats for a later Training Grounds -- an
    // ORACLE-GAP). Read the definition, falling back to the card's own field (a unit test's card has both).
    auto add = [&](const Card& c)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        AddCostColors(m, d != nullptr ? d->card.m_mana_cost : c.m_mana_cost);
    };
    const Player& pl = s.players[s.active_player_index];
    for (const Card& c : pl.hand)      { add(c); }
    for (const Card& c : pl.library)   { add(c); }
    for (const Card& c : pl.graveyard) { add(c); }
    for (const Card& c : pl.sideboard) { add(c); }
    for (const StagedCard& sc : pl.staged_cards) { add(sc.card); }
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == s.active_player_index && !p.def_absent) { add(p.card); } }
    return m;
}

// (t_plan_srcs -- the plan's own sources, which BuildSources keys apart -- is defined above Resources.)

// THE ENUM-GAP PASS PAYS AS THE ENGINE CAN. A direct-action SacAction source such as Generator Servant
// makes its mana only through a plan's own SacForMana action. The on-demand Lotus Bloom and Lake of the Dead
// are different: their payer can crack them during payment, and Lake's crack has an oracle face below.
// The viewer's pre-tap offers a direct-action source at payment time, so a realisation
// of a gate-rejected plan WITHOUT the action could crack it mid-payment and "pay" a line the engine cannot express:
// NivMizzetCombo eg1, 95 of 106 ENUM-GAPs (Tandem Lookout off Servant's {C}{C}; Curiosity cast onto the Servant the
// payment then cracked; a second Servant cast with the first's haste {C} and cracked the same turn). The executable
// form is the plan WITH the sac action, which the observe-mode enumeration holds and checks on its own -- or
// rejects structurally (SubsetHasHostSacrificedForMana) or cannot emit (a Servant cast this turn), each a dominated
// line. So the pass leaves the route out (AuditPlan keeps it: it is how the oracle finds a better crack timing).
thread_local bool t_no_sac_action = false;
struct NoSacActionScope
{
    bool saved;
    NoSacActionScope() : saved(t_no_sac_action) { t_no_sac_action = true; }
    ~NoSacActionScope() { t_no_sac_action = saved; }
    NoSacActionScope(const NoSacActionScope&)            = delete;
    NoSacActionScope& operator=(const NoSacActionScope&) = delete;
};

// THE APPLY AUDIT PAYS WITH THE PLAN'S OWN CRACKS ONLY (MTG_ORACLE_PLAN_SAC_ONLY, DEFAULT ON; =0 -> every direct-action
// SacAction source is offered to every engine plan, as before). AuditPlan keeps the SacAction route because a plan
// that DOES crack a Servant may crack it at a better moment than the engine did -- that is a real finding. A plan that
// cracks NO copy of the source cannot express the crack at all (the source makes mana only through the plan's own
// SacForMana action), so a realisation that cracks it mid-payment pays a line the engine has no way to play: the same
// reasoning as the ENUM-GAP pass above, scoped per source name instead of all-or-nothing. NivMizzetCombo census1227
// seeds 7310012 / 7310015 (4 APPLY-DROPs): the oracle paid with Generator Servant in plans that carry no crack, and
// without the Servant neither line pays. t_plan_sac_audit is set by AuditPlan (engine plans only; the viewer's line
// audit keeps its implicit crack, which CheckLine matches as a payment); Realize then publishes the plan's own crack
// names in t_plan_sac_names for its duration, so a sibling plan realised inside the audit is judged on ITS cracks.
thread_local bool t_plan_sac_audit = false;
thread_local const std::set<std::string>* t_plan_sac_names = nullptr;
bool OraclePlanSacOnlyOn()
{
    static const bool v = EnvOn("MTG_ORACLE_PLAN_SAC_ONLY", true);
    return v;
}

// THE SELF-TAP SOURCE (Hook::f_self_tap_src): a payment frontier for an ability whose cost also TAPS its source --
// Haven of the Spirit Dragon's "{2}, {T}, Sacrifice: return a Dragon" -- may not tap that source for the mana.
// The payer holds it (SelfTapSourceHoldBit); the table must too, or it lists "Haven:C + Mountain" for the {2},
// a payment after which the ability is a no-op. That outcome is no legal activation and it never covers the
// engine's (the Haven left up, the rebuy unpaid): Dragons gate claude-queue-20261125a, 3,433 of 3,747 ORACLE-GAPs.
// BuildSources reads it; set only around a frontier's own table (Realize).
thread_local int t_self_tap_src = 0;
struct SelfTapSrcTableScope
{
    int saved;
    explicit SelfTapSrcTableScope(int n) : saved(t_self_tap_src) { t_self_tap_src = n; }
    ~SelfTapSrcTableScope() { t_self_tap_src = saved; }
    SelfTapSrcTableScope(const SelfTapSrcTableScope&)            = delete;
    SelfTapSrcTableScope& operator=(const SelfTapSrcTableScope&) = delete;
};

// Do the first two Aura colour picks on `land` commute? They do when the first two Auras LandAuraAddToPoolOfLand
// credits a pick to (attached, live, adding one mana of any colour on this board) add the same amount.
bool AuraPicksSymmetric(const GameState& s, const Permanent& land)
{
    if (!land.card.IsLand() || !s.deck_has_land_aura) { return false; }
    int amt[2] = { 0, 0 };
    int n = 0;
    for (const Permanent& a : s.battlefield)
    {
        if (a.aura_attached_to != land.card.m_number || a.pay_sac_eaten) { continue; }
        const CardDefinition* ad = CardDatabase::Instance().LookupCached(a.card);
        if (ad == nullptr || !ad->params.is_land_aura || ad->params.land_aura_extra_mana <= 0) { continue; }
        if (!LandAuraProducesFor(*ad, a).empty()) { continue; }
        amt[n++] = ad->params.land_aura_extra_mana;
        if (n == 2) { break; }
    }
    return n == 2 && amt[0] == amt[1];
}

// §2b SAC-FOR-MANA FODDER IN THE TABLE (MTG_ORACLE_SAC_FODDER, DEFAULT ON; =0 the table holds no body). The engine's
// payer pays with BODIES as well as taps: with a live outlet (Skirk Prospector's "Sacrifice a Goblin: Add {R}",
// Utopia Mycon's any-colour one; LiveSacPayOutlet) each piece of legal fodder is a one-shot source of the outlet's
// yield, ranked behind every real source and spent only when the board cannot pay without it (the fodder-last block
// in TapForCostSharedImpl). The table had no such source, so every payment the engine made by eating Goblins had
// "(no payment exists)" in the oracle -- Goblins gate claude-regate-20261118, 833 ORACLE-GAPs, nearly all Siege-Gang
// Commander's "{1}{R}, Sacrifice a Goblin" paid by eating two more (docs/design/goblins-sac-mana-oracle-2026-11-18.md).
// WHICH body is eaten is a real choice (a token, an attacker, the outlet itself are different boards), so each body
// is its own class except where two are the same resource in every respect the oracle compares (FodderKey); the
// class's copies are interchangeable exactly as twin lands are. A body is fodder where the payer's fodder_ok says
// so: IsSacPayFodder, not the cast's sacrifice victim nor an activation's source or baked victim (g_pay_sac_spare),
// creature-only mana only for a creature spell, and NOT an untapped source the payer would TAP instead (it eats
// only a permanent `usable()` rejects -- a disclosed narrowing: eating a dork for the outlet's colour is never
// offered, by the payer or here). Only the CHECKS' table holds fodder (MinimalPayments' `sac_fodder`, set by
// Realize unless the executor's payment script runs it): the payer's own refine and line keep (MTG_PAY_REFINE,
// MTG_LINE_*_KEEP) read the same tables in play and must not move.
// Set by PlanPaymentScript (real play's payment script): Realize's table then holds no body.
thread_local bool t_no_fodder = false;
// MTG_ORACLE_FOLD_STATS=1 (DIAGNOSTIC, default off; prints only): per audited plan, how much of the plan's own
// realisation could a goal fold or a symmetry fold remove -- the sizing data for docs/design/goblins-oracle-eat-fold.
bool FoldStatsOn()
{
    static const bool v = EnvOn("MTG_ORACLE_FOLD_STATS");
    return v;
}
thread_local const GameState* t_fs_goal = nullptr;   // the engine's end board (FoldStatsOn, e_full plans only)
thread_local long long t_fs_kept = 0, t_fs_gy_out = 0, t_fs_sym_dup = 0, t_fs_layers = 0, t_fs_fronts = 0;
// THE ACTIVE PLAYER'S KEYED CARD COUNTS (the goal fold, AuditPlan): per card name, the active player's NONTOKEN
// cards in a zone CoreKey keys by name -- the permanents they control, their hand, library and sideboard -- plus
// their spells on the stack and the spell a frontier is paying for (in flight); key 0 holds the total. A pay-sac
// source's name is left out everywhere (CoreKey leaves those permanents out). Two boards on the same CoreKey have
// the same counts.
using KeyedMap = std::unordered_map<std::uint64_t, int>;
thread_local KeyedMap t_fs_goal_k;
thread_local long long t_fs_kfail = 0, t_fs_kfail_opts = 0, t_fs_mono = 0, t_fs_keyviol = 0, t_fs_bad_out = 0,
                       t_fs_bad_uns = 0, t_fs_bad_unm = 0, t_fs_untracked = 0, t_fs_tfail = 0, t_fs_tfail_opts = 0;
KeyedMap KeyedCards(const GameState& s, const Card* in_flight)
{
    KeyedMap k;
    auto add = [&](const Card& c)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && IsPaySacSource(*d)) { return; }
        ++k[c.m_name_hash];
    };
    const int a = s.active_player_index;
    for (const Permanent& p : s.battlefield) { if (!p.is_token && p.controller_index == a) { add(p.card); } }
    const Player& pl = s.players[static_cast<std::size_t>(a)];
    for (const Card& c : pl.hand) { add(c); }
    for (std::size_t i = 0; i < pl.library.size(); ++i) { add(pl.library.RawAt(i)); }
    for (const Card& c : pl.sideboard) { add(c); }
    for (const StackEntry& se : s.stack)
    { if (se.type == StackEntry::EntryType::Spell && se.controller_index == a) { add(se.source); } }
    if (in_flight != nullptr) { add(*in_flight); }
    int tot = 0;
    for (const auto& kv : k) { tot += kv.second; }
    k[0] = tot;   // the TOTAL (name-blind) under key 0
    return k;
}
bool FsFailsTot(const KeyedMap& k) { return k.at(0) < t_fs_goal_k.at(0); }
// Some name has fewer keyed copies on `k` than on `goal` (key 0, the total, included).
bool KeyedShort(const KeyedMap& k, const KeyedMap& goal)
{
    for (const auto& kv : goal)
    {
        const auto it = k.find(kv.first);
        if ((it == k.end() ? 0 : it->second) < kv.second) { return true; }
    }
    return false;
}
bool FsFails(const KeyedMap& k) { return KeyedShort(k, t_fs_goal_k); }
// THE GOAL FOLD's target (MTG_ORACLE_GOAL_FOLD): the engine's end board's keyed card counts, set by AuditPlan for the
// plan's own complete-side realisation only (see AuditPlan for when, and Realize for the fold).
thread_local const KeyedMap* t_goal_k = nullptr;
thread_local long long t_goal_folded = 0;   // frontiers the current realisation did not expand
bool OracleGoalFoldOn()
{
    static const bool v = EnvOn("MTG_ORACLE_GOAL_FOLD", true);   // DEFAULT ON; =0 -> every frontier expanded
    return v;
}
std::atomic<int> g_fs_rise_prints{0};
bool FsRises(const KeyedMap& child, const KeyedMap& parent, const GameState* where = nullptr)
{
    for (const auto& kv : child)
    {
        const auto it = parent.find(kv.first);
        const int pv = it == parent.end() ? 0 : it->second;
        if (kv.second <= pv) { continue; }
        if (where != nullptr && g_fs_rise_prints.fetch_add(1) < 40)
        {
            std::string nm = kv.first == 0 ? std::string("(total)") : std::string("?");
            for (const Permanent& p : where->battlefield) { if (p.card.m_name_hash == kv.first) { nm = p.card.m_name.str() + "@bf"; } }
            for (const Card& c : where->players[static_cast<std::size_t>(where->active_player_index)].hand)
            { if (c.m_name_hash == kv.first) { nm = c.m_name.str() + "@hand"; } }
            std::fprintf(stderr, "[mana-oracle] FOLD-RISE %s %d -> %d turn=%d stack=%zu\n", nm.c_str(), pv, kv.second,
                         where->turn_number, where->stack.size());
        }
        return true;
    }
    return false;
}
struct NoFodderScope
{
    bool saved;
    NoFodderScope() : saved(t_no_fodder) { t_no_fodder = true; }
    ~NoFodderScope() { t_no_fodder = saved; }
    NoFodderScope(const NoFodderScope&)            = delete;
    NoFodderScope& operator=(const NoFodderScope&) = delete;
};
bool OracleSacFodderOn()
{
    static const bool v = EnvOn("MTG_ORACLE_SAC_FODDER", true);   // DEFAULT ON; =0 -> no fodder in the oracle's table
    return v;
}
std::string FodderKey(const GameState& s, const Permanent& p)
{
    std::string k = "fodder|" + ClassKey(s, p) + AttachedKey(s, p);
    k += p.tapped ? "|T" : "|U";
    k += "|" + std::to_string(p.temp_power_bonus) + "," + std::to_string(p.temp_tough_bonus) + ","
       + std::to_string(p.damage) + "," + std::to_string(p.AttacksThisTurn());
    k += p.temp_haste ? "|h" : "|-";
    if (KeyedApart(s, p)) { k += "|plan#" + std::to_string(p.card.m_number); }
    return k;
}

// THE FRESH-HOLD (USER doctrine 2026-08-12), written for the oracle from the rule, not from the payer's code: a
// sacrifice-for-mana one-shot (a Treasure) that ENTERED THIS TURN is not a payment source this turn -- "a magnetless
// Gold Rush is never a this-turn mana play" -- except (a) while a copy magnet (copies_solo_targeted_spells: Zada,
// Mirrorwing Dragon) is live, (b) while a Frontline Heroism (frontline_copy_tokens) is live under the adopted
// MTG_HEROISM_FRESH_HOLD extension, (c) for a FREE enter-trigger / converted Treasure (Permanent::fresh_hold_exempt,
// the USER's 2026-09-26 ETB-Treasure ruling), (d) on a plan the search took as its FRESH-SPEND variant
// (Plan::freshmode_choice == 1), and (e) in human play, where it is not applied (a Treasure is spendable at once, CR
// 111.10a). MTG_PAYSAC_FRESH_HOLD=0 (the doctrine's own A/B lever) lifts it here too. LIVE ONLY inside the oracle's own
// realisations (Realize outside PlanPaymentScript, i.e. !t_no_fodder): the payer's refine (MTG_PAY_REFINE ->
// RefinePayment) and the real-pay script read these tables in play and must stay byte-identical. Without this the oracle paid
// lines with Treasures the rules of this engine never let pay (Mirrorwing's Gold Rush mints, Coin Flip's Tavern
// Scoundrel Treasures from a flip the plan has not yet won) and called them ENUM-GAPs. Oracle-only: play never reads it.
thread_local bool t_fresh_hold_live = false;   // an oracle check is realising a plan that is not a fresh-spend variant
static bool OracleFreshHeld(const GameState& state, const Permanent& p)
{
    static const bool hold = EnvOn("MTG_PAYSAC_FRESH_HOLD", true);
    static const bool heroism = EnvOn("MTG_HEROISM_FRESH_HOLD", true);
    if (!hold || !t_fresh_hold_live || !p.entered_this_turn || p.fresh_hold_exempt || HumanPlayActive()) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
    if (d == nullptr || !IsPaySacSource(*d)) { return false; }
    for (const Permanent& q : state.battlefield)
    {
        if (q.controller_index != p.controller_index) { continue; }
        const CardDefinition* qd = CardDatabase::Instance().LookupCached(q.card);
        if (qd == nullptr) { continue; }
        if (qd->params.copies_solo_targeted_spells) { return false; }
        if (heroism && qd->params.frontline_copy_tokens > 0) { return false; }
    }
    return true;
}

std::vector<SrcClass> BuildSources(const GameState& state, bool for_creature, std::vector<std::string>* unmodeled,
                                   int useful, bool sac_fodder = false, int sac_victim = 0)
{
    std::vector<SrcClass> out;
    std::map<std::string, std::size_t> by_key;
    const int a = state.active_player_index;
    // A Lake crack taps and sacrifices one Swamp while paying the bill. Two
    // otherwise identical Swamps are therefore not interchangeable payment
    // sources: the first may be the crack's victim while the second can still
    // tap. Keeping their numbers separate lets the table enumerate that
    // survivor (Shadowborn seed 30077370, Reaper's six-mana payment).
    std::set<int> crack_victims;
    if (state.deck_has_ondemand_sac)
    {
        for (const Permanent& source : state.battlefield)
        {
            if (source.controller_index != a || source.tapped) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(source.card);
            if (d == nullptr || !IsOnDemandSacDef(*d)
                || d->params.sac_for_mana_victim_land_subtype.empty()
                || !OnDemandSacCrackableNow(state, source, *d)) { continue; }
            for (const Permanent& victim : state.battlefield)
            {
                if (victim.controller_index == a && victim.card.IsLand()
                    && victim.card.m_number != source.card.m_number
                    && LandHasSubtypeNow(state, victim, d->params.sac_for_mana_victim_land_subtype))
                { crack_victims.insert(victim.card.m_number); }
            }
        }
    }
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != a || p.tapped) { continue; }
        if (t_self_tap_src != 0 && p.card.m_number == t_self_tap_src) { continue; }   // owes its {T} to the ability
        if (OracleFreshHeld(state, p)) { continue; }   // the fresh-hold: no payment source this turn
        HumanPreTapOffer o = HumanPreTapOfferFor(state, p);
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        // A creature-untap burst (Wirewood Lodge) can retap a scaled dork while
        // paying. The manual PreTap menu has only the Lodge's plain {C} face;
        // there is no script entry that names the untap target. Do not call a
        // bill impossible while that additional route can be used. The core
        // mechanic predicates narrow this to a tappable host, a 2+ target and
        // a possible feed pip; enumeration remains independent of the payer.
        if (unmodeled != nullptr && d != nullptr && d->params.untap_creature_cost.has_value()
            && CanTapNow(p, state.battlefield)
            && UntapBurstBestYield(state, a, *d, /*require_tapped=*/false) >= 2)
        {
            const std::optional<Color> feed = UntapBurstFeedColor(*d);
            if (feed.has_value() && UntapBurstFeedSeedAvailable(state, a, *d, *feed))
            { unmodeled->push_back("creature-untap burst on " + p.card.m_name.str()); }
        }
        // The human menu exposes these as targeted untap activations, so its manual-tap
        // offer has no face. In autonomous payment they are mana sources: the legacy
        // projection re-taps a Forest, and the Triad projection re-taps a legal host.
        // Enumerate their faces here from the card/board, then verify each one by
        // applying it on a scratch board like every other oracle source.
        if (d != nullptr && d->params.untap_target_land && CanTapNow(p, state.battlefield)
            && !NativeUntapPreparationRequired(state, *d))
        {
            bool host = state.triad_rules_observable;
            if (!host)
            {
                for (const Permanent& land : state.battlefield)
                {
                    if (land.controller_index == a && !land.def_absent && !land.pay_sac_eaten
                        && UntapLandTargetLegalFor(state, land, a, *d))
                    { host = true; break; }
                }
            }
            if (host)
            {
                for (Color c : EffectiveProducesFor(state, a, *d, &p))
                {
                    const char ch = kLetters[static_cast<int>(c)];
                    if (o.free_faces.find(ch) == std::string::npos) { o.free_faces.push_back(ch); }
                }
            }
        }
        if (o.route == HumanPreTapOffer::Route::SacAction && (d == nullptr || !IsOnDemandSacDef(*d))
            && (t_no_sac_action
                || (t_plan_sac_names != nullptr && t_plan_sac_names->count(p.card.m_name.str()) == 0)))
        { continue; }   // direct plan actions only (ENUM-GAP: none; the apply audit: the plan's own cracks)
        // RESTRICTED sources: offered to a creature spell through the oracle's own route -- a subtype-restricted one
        // (Giada) only to a spell of that subtype (the paying-spell scope: MinimalPayments sets it from the frontier).
        std::string restricted;   // the coloured faces the creature route adds ("" = none)
        const bool ability_ok = d != nullptr && d->params.colored_creature_ability_ok && PayingCreatureAbility();
        // A TYPED Cavern (colored_creature_chosen_type): its colours only for a creature spell of the chosen type --
        // the payer's own predicate (CcoChosenTypeOk off the paying-spell scope MinimalPayments sets).
        const bool subtype_ok = d == nullptr
            || ((d->params.mana_only_subtype.empty() || SubtypeManaOk(d->params)) && CcoChosenTypeOk(*d, &p));
        // ...and the ABILITY half of a subtype restriction (Smokebraider: "...or activate abilities of Elementals"):
        // an activated ability whose SOURCE has the subtype -- the payer's own predicate (RestrictedManaUsable's
        // !for_creature branch, SubtypeAbilityManaOk at the real-payment site), the source riding the frontier's
        // CreatureAbilityPayScope(src). An unnamed ability (an Aether Vial tick, a land's activation) may not.
        const bool sub_ability_ok = d != nullptr && !for_creature && d->params.creature_mana_only
                                 && d->params.mana_only_subtype_abilities && SubtypeAbilityManaOk(d->params, 1);
        // "Two mana in any COMBINATION of colors" under a subtype restriction: OracleCreatureTap books every unit
        // WILD into the subtype reserve (the payer's own form for this source's float, commit_leftover's
        // sub_any_combo), and the float-only payment spends each where the bill is short. One face is every colour
        // pair, exactly -- so the table holds one, not one per colour.
        const bool sub_wild = d != nullptr && d->params.creature_mana_only && !d->params.mana_only_subtype.empty()
                           && d->params.produces_any_combination;
        const bool can_tap = d != nullptr && CanTapNow(p, state.battlefield);
        // BIG-SPELL-ONLY mana (Troyan, Gutsy Explorer: "only to cast spells with mana value 5 or greater or spells with
        // {X}"): offered exactly where the payer's own predicate admits it -- the paying spell qualifies
        // (BigSpellManaUsable at the real-payment site; an ability, or an unset identity, never does). Its {G}{U} is one
        // BUNDLE, so one face is the whole tap; OracleCreatureTap books it into the big-spell reserve, the payer's home
        // for it, and the float-only payment spends that reserve first, as the payer does.
        const bool big = d != nullptr && BigSpellOnlySource(d->params);
        const bool big_ok = big && OracleBigSpellOn() && BigSpellManaUsable(d->params, /*site=*/1);
        if (can_tap
            && ((for_creature && subtype_ok && (d->params.creature_mana_only || d->params.colored_creature_only))
                || ability_ok || sub_ability_ok || big_ok))
        {
            for (Color c : EffectiveProducesFor(state, a, *d, &p))
            {
                if (d->params.colored_creature_only && c == Color::Colorless) { continue; }   // its plain {C} face
                const char l = kLetters[static_cast<int>(c)];
                if (restricted.find(l) == std::string::npos) { restricted.push_back(l); }
                if (sub_wild || big_ok) { break; }
            }
        }
        if (o.free_faces.empty() && o.fed_faces.empty() && restricted.empty())
        {
            // Restricted mana for a noncreature spell is simply not supply -- not a gap; nor is a subtype-restricted
            // source's for a creature spell outside its subtype; nor a summoning-sick creature source's, which
            // makes no mana at all (CR 302.6) -- that was 4.07M of LandfallElementals' notes, a Smokebraider cast
            // this turn.
            // A big-spell-only source is modelled (above): for a spell that does not qualify it is not supply.
            if (unmodeled != nullptr && for_creature && subtype_ok && o.why_not.find("may be spent only") != std::string::npos
                && !(big && OracleBigSpellOn())
                && !(d != nullptr && (d->params.creature_mana_only || d->params.colored_creature_only) && !can_tap))
            { unmodeled->push_back("restricted-mana source " + p.card.m_name.str()); }
            continue;
        }
        const std::size_t n_auras = HumanPreTapAuraFaces(state, p, o).size();
        // THE SAME TAP, SPELLED TWICE. The Auras' colours multiply the faces (Brushland under two Fertile Grounds:
        // 3 faces x 25 colour pairs, EDF seed 1130464), and when the two Auras are interchangeable a pair and its
        // swap are one tap: LandAuraAddToPoolOfLand credits the i-th pick to the i-th any-colour Aura, its
        // land_aura_extra_mana units, into one bonus pool, and nothing else reads the picks. So such a pair is
        // taken once, in order (the first of the two the enumeration reaches): a set holding the swap pays as the
        // set holding the pair, so it could only re-prove a result already recorded, and spend the probes that
        // bound the table.
        const bool sym_auras = n_auras >= 2 && OracleFaceFoldOn() && AuraPicksSymmetric(state, p);
        std::string key = p.card.m_name.str() + "|" + o.free_faces + "|" + restricted + "|";
        if (p.delayed_death_head != 0) { key += "|death:" + delayeddeath::Key(state, p.delayed_death_head); }
        // Whatever is attached (a land Aura's bonus -- Utopia Sprawl, Wild Growth) is part of the yield,
        // so a copy carrying one is a different source from its bare twins.
        for (const Permanent& q : state.battlefield)
        { if (q.aura_attached_to == p.card.m_number)
          { key += "+" + q.card.m_name.str();
            if (q.delayed_death_head != 0) { key += "|death:" + delayeddeath::Key(state, q.delayed_death_head); } } }
        for (const std::string& f : o.fed_faces) { key += f + ","; }
        key += "|" + p.counters.KeyFragment() + "|" + std::to_string(p.storage_counters) + ","
             + std::to_string(p.charge_counters) + "|" + std::to_string(n_auras)
             + (p.entered_this_turn ? "|new" : "|old");
        if (KeyedApart(state, p) || crack_victims.count(p.card.m_number) != 0)
        { key += "|plan#" + std::to_string(p.card.m_number); }
        auto it = by_key.find(key);
        if (it != by_key.end()) { out[it->second].nums.push_back(p.card.m_number); continue; }
        SrcClass sc;
        sc.land = p.card.IsLand();
        sc.name = p.card.m_name.str();
        sc.nums.push_back(p.card.m_number);
        struct Base { TurnSolver::PreTap pt; bool fed; bool creature; };
        std::vector<Base> bases;
        // Is this face worth its own branch? A colour no card can spend is generic-only, so the first
        // such face of each route stands for all of them (see UsefulColorMask).
        auto useful_letter = [&](int c) { return c == 5 || (c >= 0 && c < 5 && ((useful >> c) & 1)); };
        bool rep_free = false, rep_fed = false, rep_cre = false;
        for (char ch : o.free_faces)
        {
            TurnSolver::PreTap t; t.name = sc.name; t.num = p.card.m_number; t.color = LetterIndex(ch);
            if (t.color < 0) { continue; }
            if (!useful_letter(t.color)) { if (rep_free) { continue; } rep_free = true; }
            bases.push_back({ t, false, false });
        }
        for (const std::string& f : o.fed_faces)
        {
            // A one-letter fed face spelled like a free face is the FREE face to ApplyHumanPreTap.
            if (f.size() == 1 && o.free_faces.find(f[0]) != std::string::npos) { continue; }
            TurnSolver::PreTap t; t.name = sc.name; t.num = p.card.m_number;
            bool any_useful = false;
            if (f.size() == 1) { t.color = LetterIndex(f[0]); any_useful = useful_letter(t.color); }
            else
            {
                for (char ch : f)
                { const int c = LetterIndex(ch); t.combo.push_back(c); if (useful_letter(c)) { any_useful = true; } }
            }
            if (!any_useful) { if (rep_fed) { continue; } rep_fed = true; }
            bases.push_back({ t, true, false });
        }
        for (char ch : restricted)
        {
            TurnSolver::PreTap t; t.name = sc.name; t.num = p.card.m_number; t.color = LetterIndex(ch);
            if (!useful_letter(t.color)) { if (rep_cre) { continue; } rep_cre = true; }
            bases.push_back({ t, false, true });
        }
        if (n_auras > 2 && unmodeled != nullptr)
        { unmodeled->push_back("more than two any-colour land Auras on " + sc.name); }
        for (const Base& b : bases)
        {
            // Every any-colour Aura's colour is a choice too (never left `wild`: that is not real mana).
            // The restricted route takes no Aura colour (TapSourceIntoFloat credits it as the payer does).
            std::vector<std::vector<int>> picks(1);
            if (!b.creature)
            {
                // The Aura's colour: every useful colour plus one representative of the rest.
                std::vector<int> aura_cols;
                bool rep = false;
                for (int c = 0; c < 5; ++c)
                {
                    if (!((useful >> c) & 1)) { if (rep) { continue; } rep = true; }
                    aura_cols.push_back(c);
                }
                for (std::size_t ai = 0; ai < std::min<std::size_t>(n_auras, 2); ++ai)
                {
                    std::vector<std::vector<int>> next;
                    for (const std::vector<int>& pk : picks)
                        for (int c : aura_cols)
                        {
                            if (sym_auras && !pk.empty() && c < pk.back()) { continue; }
                            std::vector<int> q = pk; q.push_back(c); next.push_back(q);
                        }
                    picks.swap(next);
                }
            }
            for (const std::vector<int>& pk : picks)
            {
                Face f; f.pt = b.pt; f.pt.aura_colors = pk; f.fed = b.fed; f.creature = b.creature;
                if (MeasureFace(state, f)) { sc.max_net = std::max(sc.max_net, f.net); sc.faces.push_back(f); }
            }
        }
        // Lake's crack is a second face of the land, not the one-black manual tap above. The
        // engine's on-demand payer uses it during payment; oracle scripts otherwise miss that
        // reachable outcome and report ORACLE-GAP for the same legal Lake line.
        if (d != nullptr && IsOnDemandSacDef(*d) && !d->params.sac_for_mana_victim_land_subtype.empty()
            && OnDemandSacCrackableNow(state, p, *d) && !d->params.sac_for_mana_color.empty())
        {
            Face f;
            f.pt.name = sc.name;
            f.pt.num = p.card.m_number;
            f.pt.color = LetterIndex(d->params.sac_for_mana_color[0]);
            f.pt.sac_crack = true;
            if (f.pt.color >= 0 && MeasureFace(state, f))
            { sc.max_net = std::max(sc.max_net, f.net); sc.faces.push_back(f); }
        }
        if (sc.faces.empty()) { continue; }
        by_key[key] = out.size();
        out.push_back(sc);
    }
    // The fodder classes (see OracleSacFodderOn), after every real source: a payment's taps come first in Build.
    const SacPayOutlet so = sac_fodder && OracleSacFodderOn() ? LiveSacPayOutlet(state, a) : SacPayOutlet{};
    if (so.valid())
    {
        const std::vector<Color>& prod = SacPayOutletColors(so.def->params);
        std::map<std::string, std::size_t> fodder_at;
        std::vector<SrcClass> fod;
        std::vector<bool>     fod_outlet;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != a) { continue; }
            const int num = p.card.m_number;
            if ((sac_victim != 0 && num == sac_victim) || (num != 0 && (num == g_pay_sac_spare[0] || num == g_pay_sac_spare[1])))
            { continue; }
            const CardDefinition* real_def = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
            if (!IsSacPayFodder(p, real_def, so)) { continue; }
            if (real_def != nullptr && real_def->params.creature_mana_only && !for_creature) { continue; }
            if (!p.tapped)
            {
                const HumanPreTapOffer o = HumanPreTapOfferFor(state, p);
                if (!o.free_faces.empty() || !o.fed_faces.empty()) { continue; }   // the payer taps it instead
            }
            const std::string key = FodderKey(state, p);
            auto it = fodder_at.find(key);
            if (it != fodder_at.end()) { fod[it->second].nums.push_back(num); continue; }
            SrcClass sc;
            sc.name = p.card.m_name.str();
            sc.nums.push_back(num);
            bool rep = false;
            for (Color c : prod)
            {
                const int ci = static_cast<int>(c);
                if (!(ci == 5 || ((useful >> ci) & 1))) { if (rep) { continue; } rep = true; }
                Face f;
                f.pt.name = sc.name;
                f.pt.num = num;
                f.pt.color = ci;
                f.pt.sac_fodder = true;
                if (MeasureFace(state, f)) { sc.max_net = std::max(sc.max_net, f.net); sc.faces.push_back(f); }
            }
            if (sc.faces.empty()) { continue; }
            fodder_at[key] = fod.size();
            fod.push_back(sc);
            fod_outlet.push_back(real_def != nullptr && IsSacManaOutlet(real_def->params));
        }
        // An OUTLET eaten through itself ("Sacrifice a Goblin" names Skirk too) ends the outlet: its class goes last,
        // so Build eats every other body of a set first -- the payer's own order (SacExpendabilityRank: the outlet
        // itself dead last), and the only order in which such a set pays at all.
        for (int pass = 0; pass < 2; ++pass)
            for (std::size_t i = 0; i < fod.size(); ++i)
            { if (fod_outlet[i] == (pass == 1)) { out.push_back(fod[i]); } }
    }
    return out;
}

// OPTIMISTIC: could these units pay `cost`? Colour pips by colour, {C} pips by {C}, the rest by total.
// (Hybrid pips are counted under their first colour by ManaCost; read as generic here, which can only
// over-accept.) Every candidate is then paid for real, so optimism only costs a probe.
bool MaybeCovers(const int col[6], int total, const ManaCost& cost)
{
    int need[6] = { cost.white, cost.blue, cost.black, cost.red, cost.green, cost.colorless };
    for (int h = 0; h < cost.hybrid_count; ++h)
    {
        const int first = cost.hybrid_pair[h] >> 4;
        if (first >= 0 && first < 5 && need[first] > 0) { --need[first]; }
    }
    for (int c = 0; c < 6; ++c) { if (col[c] < need[c]) { return false; } }
    return total >= cost.ManaValue();
}

bool PerformTaps(GameState& sc, const PayOption& o)
{
    const bool eats_pin = OracleOptionConsumesEarlyCrackPin(sc, o.taps);   // the payer's own pin rule
    for (std::size_t i = 0; i < o.taps.size(); ++i)
    {
        const bool cr = i < o.creature_route.size() && o.creature_route[i] != 0;
        if (!(cr ? OracleCreatureTap(sc, o.taps[i]) : ApplyEnginePreTap(sc, o.taps[i])).empty()) { return false; }
    }
    if (eats_pin) { sc.scripted_early_ondemand_crack = false; }
    return true;
}

struct Pick { int cls; int face; };
// MTG_PAY_REFINE_TRACE: one [refine-trc] line per refine -- the engine's taps, the verifies by origin (the DFS,
// ExtendFed, ExtendSurplus), the parked/expanded surplus slots and the choice.
thread_local long t_trc_v[3] = {0, 0, 0};
// MTG_PAY_REFINE_TRACE: why the refine's choice turned candidates down (payopt, subset, not-better, life/energy,
// cover, rel-0 strict, reaches) -- printed as rej= on the [refine-trc] line.
thread_local long t_trc_rej[7] = {0, 0, 0, 0, 0, 0, 0};
thread_local int  t_trc_site = 0;

// The payment search for ONE set-aside: classes in battlefield order, each tapped 0..n times with a
// non-decreasing face sequence (copies are interchangeable). At an OPTIMISTIC cover the candidate is
// paid for REAL; if it pays it is recorded, once per leftover (Verify), and not extended with free taps
// (a superset only taps more of what could be tapped later) -- except by one tap when it holds a
// multi-unit source (ExtendSurplus) -- and it IS extended with FED conversions, because a converter
// (Cascade Bluffs, an Izzet Signet) needs a feeder that may be gone by the time it is wanted: the
// Island that feeds Bluffs now can pay Preordain AND float the {U} Curiosity needs. If the real
// payment fails, the optimistic arithmetic was wrong (a yield it over-counted) and the search goes on
// extending, so no minimal set hides behind an optimistic one.
// ---- THE LEFTOVER FOLD (MTG_ORACLE_LEFTOVER_FOLD, DEFAULT ON; =0 every leftover is paid on its own) ---------------
// WHERE THE TABLE'S WORK WENT. A tap set holding a multi-unit source is verified once per COLOUR assignment of its
// faces (Lotus Field / Lotus Vale: three of one colour; City of Brass: one of any), and each paying assignment is then
// paid again once per other LEFTOVER -- every way the units the bill does not need can be the ones left floating
// (Verify's leftover split). Two assignments of the same taps share most of those leftovers: Lotus Field {B} and
// Lotus Field {R} paying {10} beside the same other taps can both leave {B}{R} floating, and the board after the
// payment is then the same board. The seen set dropped the second only AFTER it had copied the board, re-made the
// taps, paid the bill and keyed the result. Blood Sun seed 30000531 T4 m1 (Fastbond, two Lotus Fields, two Cities of
// Brass, four Scorched Ruins, 413 plans): 23.0 M of the decision's 24.3 M verify payments were leftover splits and
// 98.4% of them a result already recorded; the decision spent its 1300 priced s with 406 plans unaudited, and 42% of
// the gate's Blood Sun games had such a decision (CAPPED-DECISION).
//
// THE FOLD. Within one table (MinimalPaymentsImpl: one board, one bill, one context), a leftover probe of tap set P
// leaving stash L (the set-aside plus the split's own units) pays the bill from P's post-tap pool less L and floats L
// again. Its result board is P's post-tap board with (i) the payment's changes and (ii) the pools it ends with. The
// fold keys a result by E -- the post-tap board's key with every floating pool emptied (TapFoldKey, so tapped twins
// and the tap marks stay apart) -- and the pools it ends with. The first leftover probe of a tap set takes E off its
// own scratch board; every real leftover probe records (E, its final pools) -> its result key. A later leftover probe
// whose (E, L) is recorded is not made: had it paid, it would have recorded that same result again (a no-op on the
// table), and had it failed, nothing at all. So the table returns the same options, in the same order, from the same
// representatives; and the probe still counts toward the table's probe ceiling (PayEnum::cap), so a table that was
// cut is cut at the same place.
//
// WHAT IT RESTS ON, AND HOW EACH PART IS CHECKED. (a) A float-only payment changes only the floating pools, so two
// payments that end with the same pools from the same E leave the same board: a real probe whose (E, pools) is
// already recorded under a different result key turns the fold off for the rest of the table (`conflicts`).
// (b) A successful leftover payment spends every unit offered to it, so it ends with exactly L: a real probe that
// ends otherwise turns the fold off for the table (`spills`). (c) Only plain pools take part: E is taken, and a result
// recorded, only when every restricted pool, the haste {C}, the prepay {C}, the wild / snow units and the generic-pip
// credit record (prepay_wild_true) are empty, so the predicted pools (L's six colours) are the whole pool state.
// MTG_ORACLE_LEFTOVER_FOLD_CHECK=1 (diagnostic) makes every folded probe anyway, without recording it, and prints
// [leftover-fold] MISMATCH for one that paid into a result other than the recorded one.
// Audit-only: the fold runs inside the oracle's Realize table (LeftoverFoldScope) and never in the payer's own use of
// MinimalPayments (the line-keep repair), so play and its priced work are untouched.
struct LeftoverFold
{
    std::unordered_map<std::uint64_t, std::uint64_t> reg;   // (E, final pools) -> result key
    bool dead = false;
};
thread_local bool t_lf_scope    = false;   // inside the oracle's Realize table
thread_local int  t_lf_override = -1;      // the tests: 0 / 1 forces the fold off / on, any table; -1 = the flag
std::atomic<long long> g_lf_folded{0}, g_lf_checked{0}, g_lf_bad{0}, g_lf_conflict{0}, g_lf_spill{0}, g_lf_tables{0};
bool LeftoverFoldActive()
{
    static const bool v = EnvOn("MTG_ORACLE_LEFTOVER_FOLD", true);
    return t_lf_override >= 0 ? t_lf_override != 0 : (t_lf_scope && v);
}
bool LeftoverFoldCheck()
{
    static const bool v = EnvOn("MTG_ORACLE_LEFTOVER_FOLD_CHECK");
    return v;
}
struct LeftoverFoldScope
{
    bool saved;
    LeftoverFoldScope() : saved(t_lf_scope) { t_lf_scope = true; }
    ~LeftoverFoldScope() { t_lf_scope = saved; }
    LeftoverFoldScope(const LeftoverFoldScope&) = delete;
    LeftoverFoldScope& operator=(const LeftoverFoldScope&) = delete;
};
// (c): the pool state is the general pool's six colours and nothing else.
bool LeftoverFoldPlain(const GameState& g)
{
    const ManaPool& f = g.floating_mana;
    if (f.wild != 0 || f.wild_c != 0 || f.wild_phantom != 0 || f.wild_conv != 0 || f.snow_units != 0) { return false; }
    if (!(g.floating_creature_mana == ManaPool{}) || !(g.floating_bigspell_mana == ManaPool{})) { return false; }
    if (g.floating_haste_c != 0 || g.floating_prepay_c != 0) { return false; }
    const GameState::PrepayWildTrue& w = g.prepay_wild_true;
    if (w.gtot != 0xFF) { return false; }
    for (std::uint8_t x : w.gen)   { if (x != 0) { return false; } }
    for (std::uint8_t x : w.cre)   { if (x != 0) { return false; } }
    for (std::uint8_t x : w.gfund) { if (x != 0) { return false; } }
    for (std::uint8_t x : w.cfund) { if (x != 0) { return false; } }
    for (std::uint8_t x : w.gheld) { if (x != 0) { return false; } }
    return true;
}
std::uint64_t LeftoverFoldKey(std::uint64_t e, const ManaPool& f)
{
    const int v[6] = { f.white, f.blue, f.black, f.red, f.green, f.colorless };
    std::uint64_t h = e ^ 0x1EF7F01Dull;
    for (int x : v) { h = (h ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) + 0x9Bull)) * 0x9E3779B97F4A7C15ULL; }
    return h;
}
// E: the post-tap board's key with the general pool emptied (the restricted ones are empty already, (c)).
std::uint64_t LeftoverFoldE(GameState& sc)
{
    const ManaPool keep = sc.floating_mana;
    sc.floating_mana = ManaPool{};
    const std::uint64_t e = TapFoldKey(sc);
    sc.floating_mana = keep;
    return e;
}

struct PayEnum
{
    const GameState&                state;
    const ManaCost&                 cost;
    bool                            for_creature;
    const std::vector<SrcClass>&    srcs;
    const std::vector<int>&         suffix_max;
    const PayOption&                stash;
    std::unordered_set<std::uint64_t>& seen;
    std::vector<PayOption>&         out;
    std::size_t                     probes = 0;
    std::size_t                     memo_hits = 0;
    std::size_t                     cap    = 4096;
    // THE DFS NODE CAP (2026-11-20). `cap` counts VERIFY probes only. A Dfs node that does not cover the bill, or a
    // layered node answered from vmemo, costs no probe, so the refine's release layers (F5R, each layer a full Dfs
    // restricted to one set size) could walk the source classes' face combinations with no bound at all: Galadriel
    // reference s10 gi9 went from 11 s to over 40 min in PayEnum::Dfs. The refine sets node_cap; past it the
    // enumeration is CAPPED exactly as at the probe cap (the refine keeps the best payment found so far, or none).
    // The mana oracle's own enumerations leave it unbounded.
    std::size_t                     dfs_nodes = 0;
    std::size_t                     node_cap  = static_cast<std::size_t>(-1);
    bool                            capped = false;
    bool                            whole_float = false;   // MinimalPayments' fast form: no leftover split either
    int                             line_surplus_taps = 0; // audit-only: taps saved for a later plan payment
    // LAZY STOP (USER 2026-11-06, lever (c) of docs/design/mana-oracle-memory-time.md): the caller can use at most
    // `want` options (Realize's apply room, plus one to learn whether the layer is cut), so the DFS stops once `out`
    // holds that many. It reuses `capped` to unwind, and `lazy` keeps the "payment enumeration capped" note off:
    // that note is not computed past the point the plan is already CAPPED.
    std::size_t                     want = static_cast<std::size_t>(-1);
    bool                            lazy = false;
    std::vector<Pick>               cur;
    // RefinePayment's LAZY SURPLUS: a paying set's one-more-tap supersets are parked here (the set, and where in
    // `out` they would have gone) instead of being verified at once -- see RefinePaymentImpl.
    struct Slot { std::vector<Pick> picks; std::size_t pos; std::vector<int> key = {}; std::size_t from = 0; };
    std::vector<Slot>*              defer = nullptr;
    // THE REFINE'S RELEASE BOUND (RefinePaymentImpl, every face regular): a candidate of `n` taps releases at most
    // rel_taps - n sources, so a set (and every set grown from it) that cannot reach the best release accepted so
    // far (*rel_best; -1 = none yet) is not verified. Its fed extensions (ExtendFed) are parked in `defer_fed` the
    // way `defer` parks the surplus ones, and every recorded result is reported to `on_record` (its index in `out`,
    // whether it is new, and -- for a repeat -- the option that made it again), so the refine ranks each one as it
    // appears and the bound tightens during the enumeration.
    std::vector<Slot>*              defer_fed = nullptr;
    const int*                      rel_best  = nullptr;
    int                             rel_taps  = 0;
    std::unordered_map<std::uint64_t, std::size_t>* rep = nullptr;
    std::function<void(std::size_t, bool, const PayOption*)> on_record;
    bool Hopeless(std::size_t more) const
    {
        return rel_best != nullptr && *rel_best >= 0 && rel_taps - static_cast<int>(cur.size() + more) < *rel_best;
    }
    // THE REFINE'S RELEASE LAYERS (RefinePaymentImpl, with the release bound). `size_limit` >= 0 runs the first
    // pass as one layer: only sets of exactly that many taps are verified (a smaller covering set's outcome comes
    // from `vmemo`, recorded in its own layer), so the layers walk the release from the most down and the first
    // layer that accepts a payment ends the search. Each record's place in the eager order is `ctx` + its count
    // (`ctx_k`): the set's DFS key (DfsKey), then 0 for its own results, 1 + the fed path for its fed extensions,
    // 2 + the tap for its surplus supersets -- the order the eager enumeration records them in.
    int                             size_limit = -1;
    bool                            halt = false;   // the layer's best is unbeatable: no later first-pass set
    std::map<std::vector<std::pair<int, int>>, bool>* vmemo = nullptr;
    std::vector<int>                ctx;
    int                             ctx_k    = 0;
    int                             ctx_kind = 0;   // 0 first pass, 1 fed extension, 2 surplus superset
    std::vector<std::pair<int, int>> PickKey() const
    {
        std::vector<std::pair<int, int>> k;
        k.reserve(cur.size());
        for (const Pick& p : cur) { k.emplace_back(p.cls, p.face); }
        return k;
    }
    // The DFS visits a set's classes in index order: per class "skip" before any copy, then m copies in increasing
    // m, each m's face multisets in lexicographic order -- so this key's lexicographic order is the visiting order.
    std::vector<int> DfsKey() const
    {
        std::vector<int> k;
        std::size_t i = 0;
        for (std::size_t c = 0; c < srcs.size(); ++c)
        {
            const std::size_t at = k.size();
            k.push_back(0);
            while (i < cur.size() && cur[i].cls == static_cast<int>(c)) { k.push_back(cur[i].face); ++k[at]; ++i; }
        }
        return k;
    }
    bool VerifyAs(int kind, std::vector<int> key)
    {
        ctx = std::move(key); ctx_k = 0; ctx_kind = kind;
        return Verify(cur);
    }
    // One layer of a parked fed slot: each one-more-converter tap from `sl.from` on, its own continuation parked
    // in `next` for the next layer (ExtendFed's recursion, one level per layer).
    void FedStep(const Slot& sl, std::vector<Slot>& next)
    {
        for (std::size_t c = sl.from; c < srcs.size() && !capped; ++c)
        {
            const SrcClass& sc = srcs[c];
            cur = sl.picks;
            if (UsedCopies(static_cast<int>(c)) >= static_cast<int>(sc.nums.size())) { continue; }
            for (std::size_t fi = 0; fi < sc.faces.size() && !capped; ++fi)
            {
                if (!sc.faces[fi].fed) { continue; }
                if (Hopeless(1)) { return; }
                cur = sl.picks;
                cur.push_back({ static_cast<int>(c), static_cast<int>(fi) });
                std::vector<int> path = sl.key;
                path.push_back(static_cast<int>(c)); path.push_back(static_cast<int>(fi));
                std::vector<int> rk = path; rk.push_back(-1);   // the extension's own results before its own extensions
                const int site = t_trc_site; t_trc_site = 1;
                const bool vok = VerifyAs(1, std::move(rk));
                t_trc_site = site;
                if (vok) { next.push_back({ cur, 0, std::move(path), c }); }
            }
        }
        cur = sl.picks;
    }
    void SurplusStep(const Slot& sl)
    {
        static const bool s_multi = EnvOn("MTG_ORACLE_SURPLUS_MULTI", true);
        const bool multi_ok = s_multi && !whole_float;
        for (std::size_t c = 0; c < srcs.size() && !capped; ++c)
        {
            const SrcClass& sc = srcs[c];
            cur = sl.picks;
            if (UsedCopies(static_cast<int>(c)) >= static_cast<int>(sc.nums.size())) { continue; }
            for (std::size_t fi = 0; fi < sc.faces.size() && !capped; ++fi)
            {
                if (sc.faces[fi].fed || sc.faces[fi].net < 1 || (sc.faces[fi].net != 1 && !multi_ok)) { continue; }
                if (Hopeless(1)) { return; }
                cur = sl.picks;
                cur.push_back({ static_cast<int>(c), static_cast<int>(fi) });
                std::vector<int> rk = sl.key;
                rk.push_back(static_cast<int>(c)); rk.push_back(static_cast<int>(fi));
                t_trc_site = 2; VerifyAs(2, std::move(rk)); t_trc_site = 0;
            }
        }
        cur = sl.picks;
    }
    // SCALED TAP-AHEAD BEFORE A SACRIFICE (see ScaledAheadClasses): classes of untapped scaled dorks whose count
    // includes the creature this payment's cast is about to sacrifice, each with the face that taps it.
    std::vector<Pick>               ahead;
    // THE POST-TAP MEMO (MTG_ORACLE_TAP_MEMO, DEFAULT ON; =0 every tap set is paid and split on its own). Prevent
    // Damage mana-clean gate 17000-21999, 2475 UNMODELED "payment enumeration capped": five colour-rich sources
    // (City of Brass x2, Reflecting Pool, Battlefield Forge, Ancient Tomb x2) paying Beseech the Queen's {6} made
    // 13,686 probes for 82 distinct results, 78% of them the leftover split of a multi-unit set. Two tap sets that
    // leave the SAME board after the taps (Forge:R + Pool:W vs Forge:W + Pool:R; every colour of a source whose
    // unit the bill then spends) are the same input to everything Verify does next -- the float-only payment, the
    // leftover split, and so the recorded results -- so the second one's outcome is the first one's, and its
    // results were already recorded (seen keys on the post-payment board). The key is the full mid-turn state key
    // of the post-tap board plus every tapped permanent's number (twins apart) and whether the set holds a
    // multi-unit tap (the leftover split reads that from the picks, not the board). A set with a fed face is
    // never memoised (its order permutations read the picks). Audit-only: MinimalPayments' table, never the refine.
    // TWO LEVELS. The post-tap key (TapFoldKey) needs a scratch board and the taps made on it; the PRE-tap key needs
    // neither: per class, the sequence of its picks' face EFFECTS in copy order (MeasureFace: the single tap's board
    // key with the pools put back), plus the summed exact pool delta and the multi-unit bit. Equal pre-keys claim
    // equal post-tap boards (taps of distinct regular sources commute and only add to the pools); the first set of a
    // pre-key is paid for real and records its post-tap key, and MTG_ORACLE_TAP_MEMO_VERIFY=1 re-pays every hit of
    // either level, printing [tap-memo-LOST] for a result a hit would have dropped and [tap-memo-PRE] for a pre-key
    // whose post-tap key differs. A pre-key hit costs no probe (no board is copied); they are bounded on their own
    // (64 x the probe ceiling) so a degenerate table still ends.
    bool                            memo_on = false;
    std::unordered_map<std::uint64_t, bool> tap_memo;
    std::unordered_map<std::uint64_t, std::pair<std::uint64_t, bool>> pre_memo;
    std::size_t                     pre_hits = 0;
    std::uint64_t                   memo_salt = 0;
    // PayAndRecord's side channel for the base payment of a memoised Verify.
    bool                            want_tap_key = false;
    bool                            tap_key_ok   = false;
    bool                            tap_hit      = false;
    bool                            tap_val      = false;
    std::uint64_t                   tap_key      = 0;
    std::string                     verify_from;
    std::unordered_map<std::uint64_t, std::string> memo_text;   // verify mode only
    // THE LEFTOVER FOLD (LeftoverFold, above): the table's record, and Verify's side channel into PayAndRecord.
    LeftoverFold*                   fold     = nullptr;
    bool                            lf_want_e = false;   // this probe takes E off its post-tap board
    bool                            lf_e_ok   = false;   // E of the tap set being split
    std::uint64_t                   lf_e      = 0;
    bool                            lf_pred_on = false;  // this real leftover probe's predicted key (check (b))
    std::uint64_t                   lf_pred   = 0;
    bool                            lf_dry    = false;   // the check mode's folded probe: pay and key, record nothing
    bool                            lf_dry_paid = false;
    std::uint64_t                   lf_dry_key  = 0;

    std::uint64_t PreKey(const std::vector<Pick>& picks, bool& ok) const
    {
        ok = true;
        std::uint64_t h = memo_salt;
        long long sum[Face::kPoolFields] = {};
        for (std::size_t c = 0; c < srcs.size(); ++c)
        {
            bool any = false;
            for (const Pick& pk : picks)
            {
                if (pk.cls != static_cast<int>(c)) { continue; }
                const Face& f = srcs[c].faces[static_cast<std::size_t>(pk.face)];
                if (!f.pre_ok) { ok = false; return 0; }
                if (!any) { h = (h ^ (0xC1A5ull + c)) * 0x9E3779B97F4A7C15ULL; any = true; }
                h = (h ^ f.effect) * 0x9E3779B97F4A7C15ULL;
                for (int i = 0; i < Face::kPoolFields; ++i) { sum[i] += f.pd[i]; }
            }
        }
        for (int i = 0; i < Face::kPoolFields; ++i)
        { h = (h ^ (static_cast<std::uint64_t>(sum[i]) + 0x51ull * static_cast<std::uint64_t>(i))) * 0x9E3779B97F4A7C15ULL; }
        return h;
    }

    PayOption Build(const std::vector<Pick>& picks) const
    {
        PayOption o = stash;
        // Free taps first, then the restricted route, then fed taps (a feed is paid from what is
        // already floating); within a class the lowest-numbered copies tap first.
        std::map<int, int> used;
        std::vector<TurnSolver::PreTap> fed, cre;
        for (const Pick& pk : picks)
        {
            const SrcClass& sc = srcs[static_cast<std::size_t>(pk.cls)];
            const Face& fcx = sc.faces[static_cast<std::size_t>(pk.face)];
            TurnSolver::PreTap t = fcx.pt;
            t.num = sc.nums[static_cast<std::size_t>(used[pk.cls]++)];
            (fcx.fed ? fed : (fcx.creature ? cre : o.taps)).push_back(t);
        }
        o.creature_route.assign(o.taps.size(), 0);
        for (const TurnSolver::PreTap& t : cre) { o.taps.push_back(t); o.creature_route.push_back(1); }
        for (const TurnSolver::PreTap& t : fed) { o.taps.push_back(t); o.creature_route.push_back(0); }
        return o;
    }

    // Pay for real on a scratch copy; record a NEW result; then the same taps once per OTHER leftover.
    // WHICH UNITS FLOAT ON IS A CHOICE TOO (EDF seed 3353 T8): the float-only payer spends a generic pip
    // in a fixed colour order, so a tap set that makes more than the bill always left the same unit --
    // never the {U} a Trace of Abundance's bonus could have floated for the Training Grounds cast two
    // payments later, which the engine's line did (its bonus floats as wild). A set-aside may hold
    // units the taps just made (ScriptedPay subtracts it after the taps), so every leftover of the
    // same size is its own option. Plain units only: a haste-tagged {C} or a wild unit in the pool
    // keeps the payer's own leftover.
    bool Verify(const std::vector<Pick>& picks)
    {
        ++t_trc_v[t_trc_site];
        static const bool s_mv = EnvOn("MTG_ORACLE_TAP_MEMO_VERIFY");   // diagnostic: re-pay every memo hit
        bool memo_this = false, pre_ok = false, pre_known = false;
        std::uint64_t pre = 0, pre_expect = 0;
        if (memo_on)
        {
            memo_this = true;
            for (const Pick& pk : picks)
            {
                if (srcs[static_cast<std::size_t>(pk.cls)].faces[static_cast<std::size_t>(pk.face)].fed) { memo_this = false; break; }
            }
            memo_salt = HasMultiUnit(picks) ? 0x6D756C7469ull : 0x73696E676Cull;
            if (memo_this) { pre = PreKey(picks, pre_ok); }
            if (pre_ok)
            {
                const auto it = pre_memo.find(pre);
                if (it != pre_memo.end())
                {
                    if (!s_mv)
                    {
                        if (++pre_hits > 64 * cap) { capped = true; return false; }
                        return it->second.second;
                    }
                    pre_known = true; pre_expect = it->second.first;
                }
            }
        }
        if (++probes > cap) { capped = true; return false; }
        PayOption o = Build(picks);
        ManaPool offered, left;
        want_tap_key = memo_this; tap_key_ok = false; tap_hit = false;
        const bool base_paid = PayAndRecord(o, &offered, &left);
        want_tap_key = false;
        const bool rec_memo = tap_key_ok;
        const std::uint64_t mk = tap_key;
        if (pre_known && rec_memo && mk != pre_expect)
        {
            std::lock_guard<std::mutex> lk(g_print_mu);
            std::fprintf(stderr, "[tap-memo-PRE] %s: the pre-key's post-tap key differs\n", TapsText(o).c_str());
        }
        auto remember = [&](bool v)
        {
            if (!rec_memo) { return; }
            tap_memo.emplace(mk, v);
            if (pre_ok) { pre_memo.emplace(pre, std::make_pair(mk, v)); }
        };
        if (tap_hit) { ++memo_hits; remember(tap_val); return tap_val; }
        if (!base_paid)
        {
            // CHAINED FEEDS (item 6, Treasure Hunt seed 30060179 T4: Land's Edge {1}{R}{R} off Reliquary Tower ->
            // Ferrous Lake ({1},{T}: {U}{R}) -> Cascade Bluffs ({U/R},{T}: {R}{R}), Temple of Epiphany left untapped).
            // Build taps the fed faces in battlefield order, and a feed is paid from what is already floating, so a
            // converter whose feed only an EARLIER-tapped converter's output can pay (Bluffs fed by the Lake's {U})
            // was never verified in the order that works. Try every other order of the fed taps; each is paid for
            // real, so only a payment that exists is recorded (the option keeps the order that paid, which is the
            // order the scripted apply taps in). Adds options, never removes one. MTG_ORACLE_FED_ORDER=0 -> off.
            static const bool s_fed_order = EnvOn("MTG_ORACLE_FED_ORDER", true);
            std::size_t nf = 0;
            for (const Pick& pk : picks)
            {
                const SrcClass& sc = srcs[static_cast<std::size_t>(pk.cls)];
                if (sc.faces[static_cast<std::size_t>(pk.face)].fed) { ++nf; }
            }
            if (nf == 0) { remember(false); return false; }
            const std::size_t at = o.taps.size() - nf;   // Build puts the fed taps last
            const PayOption base = o;
            std::vector<std::size_t> perm(nf);
            for (std::size_t i = 0; i < nf; ++i) { perm[i] = i; }
            bool paid = false;
            while (s_fed_order && nf >= 2 && !paid && std::next_permutation(perm.begin(), perm.end()))
            {
                if (++probes > cap) { capped = true; return false; }
                o = base;
                for (std::size_t i = 0; i < nf; ++i) { o.taps[at + i] = base.taps[at + perm[i]]; }
                g_fed_order_tries.fetch_add(1, std::memory_order_relaxed);
                paid = PayAndRecord(o, &offered, &left);
            }
            if (paid) { g_fed_order_pays.fetch_add(1, std::memory_order_relaxed); }
            // WHICH UNIT FEEDS A GENERIC CONVERTER IS A CHOICE TOO (Breaching Dragonstorm s30233957 T6, 7
            // ORACLE-GAPs). A fed tap pays its {1} out of the floating pool in the float payer's fixed generic
            // order, so Mountain + Mountain + Svyelunite Temple + Ferrous Lake beside a floating {R}{R} fed the Lake
            // with the Temple's {U} and left {U}{R}{R}{R}{R}{R} for Sakashima's Protege's {4}{U}{U}: the payment the
            // engine made (a Mountain's {R} feeds the Lake) was never verified, and every option the table kept
            // tapped Remote Farm instead. So, once the payer's own feed (in every order) has failed, each fed
            // generic converter names its feed unit (PreTap::feed_color), over the colours the float and the picked
            // faces can hold, every order again. Each is paid for real, so only a payment that exists is recorded,
            // and the option keeps the feed it paid with (the scripted apply pays the same one). Adds options, never
            // removes one; reached only on a failed verify with a fed tap. MTG_ORACLE_FEED_COLOR=0 -> off.
            const bool s_feed_color = EnvOn("MTG_ORACLE_FEED_COLOR", true);   // per call (a failed fed verify only): a test pins it
            if (!paid && s_feed_color)
            {
                bool avail[6] = { false, false, false, false, false, false };
                {
                    const ManaPool& fp = state.floating_mana;
                    const int have[6] = { fp.white, fp.blue, fp.black, fp.red, fp.green, fp.colorless };
                    for (int c = 0; c < 6; ++c) { avail[c] = have[c] > 0; }
                }
                for (const Pick& pk : picks)
                {
                    const Face& fx = srcs[static_cast<std::size_t>(pk.cls)].faces[static_cast<std::size_t>(pk.face)];
                    for (int c = 0; c < 6; ++c) { if (fx.col[c] > 0) { avail[c] = true; } }
                }
                std::vector<int> cands;
                for (int c = 0; c < 6; ++c) { if (avail[c]) { cands.push_back(c); } }
                // Per fed tap: may it name a feed (a generic {1} converter; a hybrid filter's feed has its own rule)?
                std::vector<char> nameable(nf, 0);
                bool any = false;
                for (std::size_t i = 0; i < nf; ++i)
                {
                    const CardDefinition* d = CardDatabase::Instance().Lookup(base.taps[at + i].name);
                    nameable[i] = (d != nullptr && !d->params.is_filter) ? 1 : 0;
                    any = any || nameable[i] != 0;
                }
                if (any && cands.size() >= 2)   // one colour on offer: the payer's own feed already took it
                {
                    for (std::size_t i = 0; i < nf; ++i) { perm[i] = i; }
                    const std::size_t k = cands.size() + 1;   // digit 0 = the payer's own pick
                    do
                    {
                        std::vector<std::size_t> dig(nf, 0);
                        while (!paid)
                        {
                            std::size_t p = 0;
                            while (p < nf)
                            {
                                const std::size_t lim = nameable[perm[p]] != 0 ? k : 1;
                                if (++dig[p] < lim) { break; }
                                dig[p] = 0; ++p;
                            }
                            if (p == nf) { break; }   // every assignment of this order tried (all-zero was the base)
                            if (++probes > cap) { capped = true; return false; }
                            o = base;
                            for (std::size_t i = 0; i < nf; ++i)
                            {
                                o.taps[at + i] = base.taps[at + perm[i]];
                                o.taps[at + i].feed_color = dig[i] == 0 ? -1 : cands[dig[i] - 1];
                            }
                            g_feed_color_tries.fetch_add(1, std::memory_order_relaxed);
                            paid = PayAndRecord(o, &offered, &left);
                        }
                    } while (!paid && s_fed_order && nf >= 2 && std::next_permutation(perm.begin(), perm.end()));
                    if (paid) { g_feed_color_pays.fetch_add(1, std::memory_order_relaxed); }
                }
            }
            if (!paid) { if (nf < 2 || !s_fed_order) { remember(false); } return false; }
        }
        // Only a multi-unit tap makes a leftover of its own: a set of one-unit taps pays exactly, and
        // the floating pool it was offered is already split by the outer set-aside enumeration.
        remember(true);
        if (whole_float || !HasMultiUnit(picks)) { return true; }
        const int n = left.white + left.blue + left.black + left.red + left.green + left.colorless;
        if (n == 0 || offered.wild != 0 || left.wild != 0) { return true; }
        const int have[6] = { offered.white, offered.blue, offered.black, offered.red, offered.green, offered.colorless };
        const int was[6]  = { left.white, left.blue, left.black, left.red, left.green, left.colorless };
        int k[6] = { 0, 0, 0, 0, 0, 0 };
        lf_e_ok = false;   // the first real leftover probe of this tap set takes E
        std::function<void(int, int)> rec = [&](int c, int rest)
        {
            if (capped) { return; }
            if (c == 6)
            {
                if (rest != 0 || std::equal(k, k + 6, was)) { return; }
                if (++probes > cap) { capped = true; return; }   // a folded probe counts too: the same cut
                PayOption o2 = o;
                o2.stash.white += k[0]; o2.stash.blue += k[1]; o2.stash.black += k[2];
                o2.stash.red   += k[3]; o2.stash.green += k[4]; o2.stash.colorless += k[5];
                const bool lf_live = fold != nullptr && !fold->dead && o2.stash_haste == 0;
                if (lf_live && lf_e_ok)
                {
                    const std::uint64_t fk = LeftoverFoldKey(lf_e, o2.stash);
                    const auto it = fold->reg.find(fk);
                    if (it != fold->reg.end())
                    {
                        g_lf_folded.fetch_add(1, std::memory_order_relaxed);
                        if (LeftoverFoldCheck())
                        {
                            lf_dry = true; lf_dry_paid = false;
                            PayAndRecord(o2, nullptr, nullptr);
                            lf_dry = false;
                            g_lf_checked.fetch_add(1, std::memory_order_relaxed);
                            if (lf_dry_paid && (lf_dry_key != it->second || seen.count(lf_dry_key) == 0))
                            {
                                g_lf_bad.fetch_add(1, std::memory_order_relaxed);
                                std::lock_guard<std::mutex> lk(g_print_mu);
                                std::fprintf(stderr, "[leftover-fold] MISMATCH %s stash %s: the folded probe pays into another result\n",
                                             TapsText(o2).c_str(), PoolText(o2.stash, 0).c_str());
                            }
                        }
                        return;
                    }
                    lf_pred_on = true; lf_pred = fk;
                }
                else if (lf_live) { lf_want_e = true; }
                PayAndRecord(o2, nullptr, nullptr);
                lf_pred_on = false; lf_want_e = false;
                return;
            }
            for (int v = 0; v <= std::min(have[c], rest); ++v) { k[c] = v; rec(c + 1, rest - v); }
            k[c] = 0;
        };
        rec(0, n);
        return true;
    }

    // `offered` / `left` (optional): the general float the payment was offered (after the taps, less
    // the set-aside; `wild` set when a haste-tagged {C} or a wild unit is in it) and what it left of it.
    bool PayAndRecord(PayOption o, ManaPool* offered, ManaPool* left)
    {
        OracleScratch scr(state);
        GameState& sc = scr.Board();
        auto why = [&](const char* w)
        {
            if (Level() >= 4)
            {
                std::lock_guard<std::mutex> lk(g_print_mu);
                std::fprintf(stderr, "[mana-oracle]         verify %s -> %s (float after taps %s)\n",
                             TapsText(o).c_str(), w, PoolText(sc.floating_mana, sc.floating_haste_c).c_str());
            }
            return false;
        };
        if (!PerformTaps(sc, o)) { return why("a tap was refused"); }
        if (lf_want_e && LeftoverFoldPlain(sc)) { lf_e = LeftoverFoldE(sc); lf_e_ok = true; }
        // A batch option leaves this pool FLOATING before the first cast. Two colour
        // choices can pay the same aggregate bill and leave the same post-payment
        // board, yet differ in which ordered cast can spend the float. Keep those
        // choices apart by the post-TAP state, before the verification payment.
        const std::uint64_t batch_key = whole_float ? TurnSolver::MidTurnStateKeyOfPayment(sc) : 0;
        bool verify_hit = false;
        if (want_tap_key && offered != nullptr)
        {
            static const bool s_mv = EnvOn("MTG_ORACLE_TAP_MEMO_VERIFY");
            const std::uint64_t k = TapFoldKey(sc) ^ memo_salt;
            tap_key_ok = true;
            tap_key    = k;
            const auto it = tap_memo.find(k);
            if (it != tap_memo.end() && !s_mv) { tap_hit = true; tap_val = it->second; return it->second; }
            if (it != tap_memo.end()) { verify_hit = true; verify_from = memo_text[k] + (it->second ? " paid" : " FAILED"); }
            else if (s_mv)            { memo_text[k] = TapsText(o); }
        }
        ManaPool& sf = sc.floating_mana;
        if (sf.white < o.stash.white || sf.blue < o.stash.blue || sf.black < o.stash.black
            || sf.red < o.stash.red || sf.green < o.stash.green || sf.colorless < o.stash.colorless)
        { return false; }
        sf.white -= o.stash.white; sf.blue -= o.stash.blue; sf.black -= o.stash.black;
        sf.red -= o.stash.red; sf.green -= o.stash.green; sf.colorless -= o.stash.colorless;
        sc.floating_haste_c -= o.stash_haste;
        sf.snow_units = std::min(sf.snow_units, sf.Total());
        if (offered != nullptr)
        {
            *offered = sf;
            if (sc.floating_haste_c > 0) { offered->wild = std::max(1, offered->wild); }
        }
        t_float_only = true;
        const bool paid = TapForCostShared(sc, cost, for_creature, nullptr, true);
        t_float_only = false;
        if (!paid) { return why("the float-only payment failed"); }
        if (left != nullptr) { *left = sf; }
        sf.white += o.stash.white; sf.blue += o.stash.blue; sf.black += o.stash.black;
        sf.red += o.stash.red; sf.green += o.stash.green; sf.colorless += o.stash.colorless;
        sc.floating_haste_c += o.stash_haste;
        // One option per distinct RESULT: two set-asides the payment never touched are one payment. The
        // engine's key does not say which copy of identical permanents is tapped, so a plan source's tapped
        // flag is folded in (see t_plan_srcs): tapping it is not the same result as tapping its twin.
        std::uint64_t rkey = whole_float ? batch_key : TurnSolver::MidTurnStateKeyOfPayment(sc);
        if ((t_plan_srcs != nullptr && !t_plan_srcs->empty()) || t_key_twin_taps)
        {
            for (const Permanent& p : sc.battlefield)
            {
                if (!p.tapped || !KeyedApart(sc, p)) { continue; }
                rkey = (rkey ^ (0x51A9ull + static_cast<std::uint64_t>(p.card.m_number))) * 0x9E3779B97F4A7C15ULL;
            }
        }
        if (lf_dry) { lf_dry_paid = true; lf_dry_key = rkey; return true; }
        if (fold != nullptr && lf_e_ok && offered == nullptr && !fold->dead)
        {
            // A real leftover probe of a tap set with E: record its result; checks (a) and (b).
            const bool plain = LeftoverFoldPlain(sc);
            const std::uint64_t fk = plain ? LeftoverFoldKey(lf_e, sc.floating_mana) : 0;
            if (lf_pred_on && (!plain || fk != lf_pred))
            { fold->dead = true; g_lf_spill.fetch_add(1, std::memory_order_relaxed); }
            else if (plain)
            {
                const auto ins = fold->reg.emplace(fk, rkey);
                if (!ins.second && ins.first->second != rkey)
                { fold->dead = true; g_lf_conflict.fetch_add(1, std::memory_order_relaxed); }
            }
        }
        if (seen.insert(rkey).second)
        {
            if (verify_hit)
            {
                std::lock_guard<std::mutex> lk(g_print_mu);
                std::fprintf(stderr, "[tap-memo-LOST] %s  (memo from %s)\n", TapsText(o).c_str(), verify_from.c_str());
            }
            out.push_back(std::move(o));
            if (out.size() >= want) { capped = true; lazy = true; }
            if (rep != nullptr) { rep->emplace(rkey, out.size() - 1); }
            if (on_record) { on_record(out.size() - 1, true, nullptr); }
        }
        else if (rep != nullptr && on_record)
        {
            const auto it = rep->find(rkey);
            if (it != rep->end()) { on_record(it->second, false, &o); }
        }
        return true;
    }

    int UsedCopies(int cls) const
    {
        int n = 0;
        for (const Pick& pk : cur) { if (pk.cls == cls) { ++n; } }
        return n;
    }

    // A SUPERSET WORTH TAPPING (EDF seed 3101 T4): a source that makes two or more units in one tap
    // (an Aura'd land, Aether Hub under Trace of Abundance) may pay part of this bill and float the
    // rest -- but only if another tap covers what that rest would have paid. Conservatory {G} + the
    // Hub's {C}+{U} pays Overgrowth's {2}{G} exactly, so the minimal search never taps Mariposa with
    // them; the engine does, keeps the Hub's {U} for Training Grounds, and leaves Overgrowth's host
    // untapped for its {G}{G}. So a paying set holding a multi-unit tap is also tried with ONE more
    // free one-unit tap (its leftovers enumerated by Verify). One, not more, and one-unit: deeper
    // supersets are not generated, a limit of this table (unbounded, they multiplied EDF seed 3353's
    // turn-8 table -- an Aether Hub under two Overgrowths, five Aura'd lands -- by ~40x).
    bool HasMultiUnit(const std::vector<Pick>& picks) const
    {
        for (const Pick& pk : picks)
        {
            const Face& f = srcs[static_cast<std::size_t>(pk.cls)].faces[static_cast<std::size_t>(pk.face)];
            if (!f.fed && f.net >= 2) { return true; }
        }
        return false;
    }
    void ExtendSurplus()
    {
        if (!HasMultiUnit(cur)) { return; }
        if (defer != nullptr) { defer->push_back({ cur, out.size() }); return; }
        ExtendSurplusNow();
    }
    void ExtendSurplusNow()
    {
        // A MULTI-UNIT EXTRA TAP, in the audit's own table only (MTG_ORACLE_SURPLUS_MULTI, DEFAULT ON; =0 one-unit
        // faces only). Angels mana-clean pass 1, the "Youthful Valkyrie + Lightstall Inquisitor" ORACLE-GAPs: the
        // engine paid Youthful's {1}{W} off Remote Farm's {W}{W} AND Sol Ring's {C}{C}, floating {W}{C}, so
        // Lightstall's {W} came off the float and Giada stayed up to attack. Remote Farm alone is the minimal
        // payment, and the one more tap beside it was offered only as a one-unit face, so the oracle never
        // reproduced the engine's own outcome (I1). Still ONE extra tap; the refine (whole_float, which compares
        // only subsets of the engine's own taps) keeps the one-unit rule, so play does not move.
        static const bool s_multi = EnvOn("MTG_ORACLE_SURPLUS_MULTI", true);
        const bool multi_ok = s_multi && !whole_float;
        for (std::size_t c = 0; c < srcs.size() && !capped; ++c)
        {
            const SrcClass& sc = srcs[c];
            if (UsedCopies(static_cast<int>(c)) >= static_cast<int>(sc.nums.size())) { continue; }
            for (std::size_t fi = 0; fi < sc.faces.size() && !capped; ++fi)
            {
                // The added tap stands in for the unit that floats on, so a ONE-unit face: a second
                // multi-unit tap is a deeper superset (see above) -- except in the audit (multi_ok).
                if (sc.faces[fi].fed || sc.faces[fi].net < 1 || (sc.faces[fi].net != 1 && !multi_ok)) { continue; }
                if (Hopeless(1)) { return; }
                cur.push_back({ static_cast<int>(c), static_cast<int>(fi) });
                t_trc_site = 2; Verify(cur); t_trc_site = 0;
                cur.pop_back();
            }
        }
    }

    void ExtendLineSurplus()
    {
        // Worldfire can pre-tap two one-unit lands beside a charged Bazaar
        // for an open payoff after a red three-mana spell. The Bazaar is a
        // multi-unit member of the paying set; the caller requests these
        // two extra taps only for the audited Song/Rift shapes.
        const bool wf_red3_storage = line_surplus_taps >= 2 && cost.generic == 2 && cost.red == 1
            && cost.ManaValue() == 3 && std::strcmp(ResolveProvider(state).Name(), "Worldfire") == 0
            && StorageAmountExact(state);
        if (line_surplus_taps == 0 || (HasMultiUnit(cur) && !wf_red3_storage)) { return; }
        // Worldfire's Brainstorm put-back and Ponder/Preordain dig rankings can read which
        // red sources remain untapped. A joint engine prepay can tap Bazaar or
        // Needle before that blue spell, though their mana pays the later
        // Halberdier or Rift Bolt. Keep those timing outcomes in the audit.
        // Each audit extension has its own =0 lever, so A/B on one shape
        // keeps the previously covered shape in the table.
        static const bool s_wf_early_multi = EnvOn("MTG_ORACLE_WF_EARLY_MULTI", true); // DEFAULT ON; =0 removes Brainstorm shape
        static const bool s_wf_ponder_rift = EnvOn("MTG_ORACLE_WF_PONDER_RIFT_EARLY", true); // DEFAULT ON; =0 removes this shape
        static const bool s_wf_preordain_halberdier = EnvOn("MTG_ORACLE_WF_PREORDAIN_HALBERDIER_EARLY", true); // DEFAULT ON; =0 removes this shape
        const bool wf_early_red = cost.ManaValue() == 1 && cost.blue == 1 && line_surplus_taps >= 2
            && std::strcmp(ResolveProvider(state).Name(), "Worldfire") == 0
            && ((s_wf_early_multi
                 && std::any_of(state.ActivePlayer().hand.begin(), state.ActivePlayer().hand.end(),
                             [](const Card& c) { return c.m_name == "Brainstorm"; })
                 && std::any_of(state.ActivePlayer().hand.begin(), state.ActivePlayer().hand.end(),
                                [](const Card& c) { return c.m_name == "Keldon Halberdier"; }))
                || (s_wf_ponder_rift
                    && std::any_of(state.ActivePlayer().hand.begin(), state.ActivePlayer().hand.end(),
                                [](const Card& c) { return c.m_name == "Ponder"; })
                    && std::any_of(state.ActivePlayer().hand.begin(), state.ActivePlayer().hand.end(),
                                   [](const Card& c) { return c.m_name == "Rift Bolt"; }))
                || (s_wf_preordain_halberdier
                    && std::any_of(state.ActivePlayer().hand.begin(), state.ActivePlayer().hand.end(),
                                [](const Card& c) { return c.m_name == "Preordain"; })
                    && std::any_of(state.ActivePlayer().hand.begin(), state.ActivePlayer().hand.end(),
                                   [](const Card& c) { return c.m_name == "Keldon Halberdier"; })));
        // Seed 30359628 T4: Overmaster's red payment prepays a two-blue
        // Skerry before Brainstorm. Its last depletion counter consumes the
        // land, so Brainstorm's put-back ranking sees a different board and
        // places Ponder above Brainstorm. The one-unit surplus table misses
        // that timing even though the final mana totals match.
        static const bool s_wf_overmaster_skerry = EnvOn("MTG_ORACLE_WF_OVERMASTER_SKERRY_PREPAY", true); // DEFAULT ON; =0 disables
        const bool wf_overmaster_skerry = s_wf_overmaster_skerry && cost.ManaValue() == 1 && cost.red == 1
            && line_surplus_taps >= 1 && std::strcmp(ResolveProvider(state).Name(), "Worldfire") == 0
            && std::any_of(state.ActivePlayer().hand.begin(), state.ActivePlayer().hand.end(),
                           [](const Card& c) { return c.m_name == "Overmaster"; })
            && std::any_of(state.ActivePlayer().hand.begin(), state.ActivePlayer().hand.end(),
                           [](const Card& c) { return c.m_name == "Brainstorm"; });
        const std::size_t mark = cur.size();
        std::function<void(std::size_t, int)> rec = [&](std::size_t from, int left)
        {
            if (capped || left == 0) { return; }
            for (std::size_t c = from; c < srcs.size() && !capped; ++c)
            {
                const SrcClass& sc = srcs[c];
                if (UsedCopies(static_cast<int>(c)) >= static_cast<int>(sc.nums.size())) { continue; }
                for (std::size_t fi = 0; fi < sc.faces.size() && !capped; ++fi)
                {
                    const Face& f = sc.faces[fi];
                    if (f.fed || (f.net != 1 && !(wf_early_red && f.net > 1
                        && (sc.name == "Mercadian Bazaar" || sc.name == "Sandstone Needle"))
                        && !(wf_overmaster_skerry && f.net > 1 && sc.name == "Saprazzan Skerry"))) { continue; }
                    cur.push_back({ static_cast<int>(c), static_cast<int>(fi) });
                    t_trc_site = 2; Verify(cur); t_trc_site = 0;
                    rec(c, left - 1);
                    cur.pop_back();
                }
            }
        };
        rec(0, line_surplus_taps);
        cur.resize(mark);
    }

    // A paying set, extended with ANY number of further taps of the scaled dorks in `ahead` (every count vector
    // over their remaining copies; one extra tap is ExtendSurplus's, so two or more). Each such tap's yield drops
    // by one the moment the cast's additional cost sacrifices a creature it counts, so tapping it NOW, while this
    // payment is made, floats more than any later payment can draw from it -- and mana floats until the phase
    // ends (CR 106.4), so a later cast of the same main spends it. StompySurprise mana-clean pass 1, seed
    // 30004080 T4 {Natural Order + Terastodon}: the engine's joint prepay taps Archdruid AND both Priests (four
    // Elves each) before Natural Order eats the Archdruid, so Terastodon's {6}{G}{G} comes off the float and
    // Elvish Mystic stays up; the oracle offered Archdruid alone or one tap more, never both Priests, and could
    // not reproduce the engine's outcome (ORACLE-GAP). Audit-only: the table is the oracle's own.
    void ExtendScaledAhead()
    {
        if (ahead.empty() || whole_float) { return; }
        std::vector<int> avail(ahead.size()), k(ahead.size(), 0);
        for (std::size_t i = 0; i < ahead.size(); ++i)
        {
            avail[i] = static_cast<int>(srcs[static_cast<std::size_t>(ahead[i].cls)].nums.size())
                     - UsedCopies(ahead[i].cls);
        }
        std::function<void(std::size_t, int)> rec = [&](std::size_t i, int sum)
        {
            if (capped) { return; }
            if (i == ahead.size())
            {
                if (sum < 2) { return; }
                const std::size_t mark = cur.size();
                for (std::size_t j = 0; j < ahead.size(); ++j)
                { for (int q = 0; q < k[j]; ++q) { cur.push_back(ahead[j]); } }
                t_trc_site = 2; Verify(cur); t_trc_site = 0;
                cur.resize(mark);
                return;
            }
            for (int v = 0; v <= avail[i] && !capped; ++v) { k[i] = v; rec(i + 1, sum + v); }
            k[i] = 0;
        };
        rec(0, 0);
    }

    // Add fed conversions to a paying set, one at a time, classes from `from` on.
    void ExtendFed(std::size_t from)
    {
        for (std::size_t c = from; c < srcs.size() && !capped; ++c)
        {
            const SrcClass& sc = srcs[c];
            if (UsedCopies(static_cast<int>(c)) >= static_cast<int>(sc.nums.size())) { continue; }
            for (std::size_t fi = 0; fi < sc.faces.size() && !capped; ++fi)
            {
                if (!sc.faces[fi].fed) { continue; }
                if (Hopeless(1)) { return; }
                cur.push_back({ static_cast<int>(c), static_cast<int>(fi) });
                const int site = t_trc_site; t_trc_site = 1;
                const bool vok = Verify(cur);
                t_trc_site = site;
                if (vok) { ExtendFed(c); }
                cur.pop_back();
            }
        }
    }

    void Dfs(std::size_t ci, const int col[6], int total)
    {
        if (capped || halt || Hopeless(0)) { return; }
        if (++dfs_nodes > node_cap) { capped = true; return; }
        if (size_limit >= 0)
        {
            const std::size_t lim = static_cast<std::size_t>(size_limit);
            if (cur.size() > lim) { return; }
            if (MaybeCovers(col, total, cost))
            {
                if (cur.size() < lim)
                {
                    // Verified in its own layer; a paying set is not grown, as in the eager DFS.
                    const auto it = vmemo->find(PickKey());
                    if (it != vmemo->end() ? it->second : false) { return; }
                }
                else
                {
                    std::vector<int> dk = DfsKey();
                    std::vector<int> rk = dk; rk.push_back(0);
                    const bool vok = VerifyAs(0, std::move(rk));
                    vmemo->emplace(PickKey(), vok);
                    if (vok)
                    {
                        std::vector<int> fk = dk; fk.push_back(1);
                        defer_fed->push_back({ cur, out.size(), std::move(fk), 0 });
                        if (HasMultiUnit(cur)) { std::vector<int> sk = dk; sk.push_back(2); defer->push_back({ cur, out.size(), std::move(sk), 0 }); }
                    }
                    return;   // the layer verifies no larger set
                }
            }
            else if (cur.size() == lim) { return; }
        }
        else if (MaybeCovers(col, total, cost) && Verify(cur))
        {
            if (defer_fed != nullptr) { defer_fed->push_back({ cur, out.size() }); } else { ExtendFed(0); }
            ExtendSurplus(); ExtendLineSurplus(); ExtendScaledAhead();
            return;
        }
        if (ci >= srcs.size()) { return; }
        if (total + suffix_max[ci] < cost.ManaValue()) { return; }
        Dfs(ci + 1, col, total);   // skip this class...
        const SrcClass& sc = srcs[ci];
        std::vector<int> faces;
        for (std::size_t m = 1; m <= sc.nums.size() && !capped; ++m)
        {
            if (size_limit >= 0 && cur.size() + m > static_cast<std::size_t>(size_limit)) { break; }   // past the layer
            faces.assign(m, 0);
            while (true)
            {
                int c2[6]; std::copy(col, col + 6, c2);
                int t2 = total;
                const std::size_t mark = cur.size();
                for (int fi : faces)
                {
                    const Face& f = sc.faces[static_cast<std::size_t>(fi)];
                    for (int c = 0; c < 6; ++c) { c2[c] += f.col[c]; }
                    t2 += f.net;
                    cur.push_back({ static_cast<int>(ci), fi });
                }
                Dfs(ci + 1, c2, t2);
                cur.resize(mark);
                if (capped || halt) { return; }
                int pos = static_cast<int>(m) - 1;
                while (pos >= 0 && faces[static_cast<std::size_t>(pos)] == static_cast<int>(sc.faces.size()) - 1) { --pos; }
                if (pos < 0) { break; }
                const int v = faces[static_cast<std::size_t>(pos)] + 1;
                for (std::size_t q = static_cast<std::size_t>(pos); q < m; ++q) { faces[q] = v; }
            }
        }
    }
};

// The distinct set-asides of the general floating pool: every sub-multiset of its typed units, the
// haste-tagged {C} split from the plain {C}. Capped; a pool too large to enumerate is reported.
std::vector<PayOption> StashChoices(const GameState& s, std::vector<std::string>* unmodeled)
{
    std::vector<PayOption> out;
    const ManaPool& f = s.floating_mana;
    const int haste = std::min(s.floating_haste_c, f.colorless);
    const int plain_c = f.colorless - haste;
    const int cnt[7] = { f.white, f.blue, f.black, f.red, f.green, plain_c, haste };
    long long combos = 1;
    for (int c : cnt) { combos *= (c + 1); }
    if (combos > 256)
    {
        if (unmodeled != nullptr) { unmodeled->push_back("floating pool too large to enumerate set-asides"); }
        out.push_back(PayOption{});
        return out;
    }
    int k[7] = { 0, 0, 0, 0, 0, 0, 0 };
    while (true)
    {
        PayOption o;
        o.stash.white = k[0]; o.stash.blue = k[1]; o.stash.black = k[2]; o.stash.red = k[3]; o.stash.green = k[4];
        o.stash.colorless = k[5] + k[6];
        o.stash_haste = k[6];
        out.push_back(o);
        int i = 0;
        while (i < 7 && k[i] == cnt[i]) { k[i] = 0; ++i; }
        if (i == 7) { break; }
        ++k[i];
    }
    return out;
}

} // namespace

NoSacActionRouteScope::NoSacActionRouteScope() : m_saved(t_no_sac_action) { t_no_sac_action = true; }
NoSacActionRouteScope::~NoSacActionRouteScope() { t_no_sac_action = m_saved; }

void ScriptedBatchPrepay(GameState& state, const ManaCost& combined, bool for_creature)
{
    Hook& h = *t_hook;
    if (h.ended || (h.safe && h.abandoned)) { return; }
    if (h.next >= h.script.size())
    {
        if (h.safe) { h.abandoned = true; return; }
        h.ended = true;
        h.frontier = true;
        if (h.f_state != nullptr) { *h.f_state = state; } h.f_tapped_n = h.tapped_by_script.size();
        h.f_line_unpaid = g_line_unpaid_cost;
        h.f_line_opens_unseen = g_line_opens_unseen;
        h.f_line_has_acts = g_line_hold_has_acts;
        h.f_dropped = h.DroppedSoFar();
        h.f_cost = combined;
        h.f_for_creature = for_creature;
        h.f_batch = true;
        return;
    }
    const PayOption& opt = h.script[h.next];
    if (opt.what != "batch " + combined.ToString())
    {
        if (h.safe) { h.abandoned = true; }
        else { h.tap_error = "joint prepay script entry is not a batch choice"; h.ended = true; }
        return;
    }
    ++h.next;
    h.pay_steps.push_back(t_seq_step);
    if (opt.batch_skip) { return; }
    // The engine can settle PlanExact storage activations against the batch
    // bill and an owed continuation. The oracle offers both the raw burst
    // and the small settled variants selected at this frontier.
    const auto st_before = opt.batch_storage_keep >= 0 && StorageAmountExact(state)
        ? StorageChargedBefore(state.battlefield, state.active_player_index)
        : std::vector<std::pair<int, int>>{};
    std::optional<GameState> before;
    if (h.safe) { before.emplace(state); }
    if (!PerformTaps(state, opt))
    {
        if (h.safe) { state = *before; h.abandoned = true; }
        else { h.tap_error = "joint prepay tap refused"; h.ended = true; }
        return;
    }
    for (const TurnSolver::PreTap& t : opt.taps) { h.tapped_by_script.push_back(t.num); }
    if (!st_before.empty())
    {
        ManaCost keep = combined;
        AddManaCost(keep, StorageLineRestAfter(combined));
        keep.generic += opt.batch_storage_keep;
        StorageTrimToBill(state, st_before, keep);
    }
}

// The `ahead` classes of PayEnum::ExtendScaledAhead: every source class whose copies are untapped scaled dorks
// (Priest of Titania, Elvish Archdruid) counting `victim` -- the creature (Card::m_number) the paid-for cast
// sacrifices as an additional cost (g_pay_sac_victim at the frontier) -- each with its largest unfed face.
std::vector<Pick> ScaledAheadClasses(const GameState& state, const std::vector<SrcClass>& srcs, int victim)
{
    std::vector<Pick> out;
    if (victim <= 0) { return out; }
    const int a = state.active_player_index;
    const Permanent* vp = nullptr;
    for (const Permanent& p : state.battlefield)
    {
        if (p.card.m_number == victim && p.controller_index == a && p.card.IsCreature()) { vp = &p; break; }
    }
    if (vp == nullptr) { return out; }
    for (std::size_t c = 0; c < srcs.size(); ++c)
    {
        const SrcClass& sc = srcs[c];
        if (sc.land || sc.nums.empty()) { continue; }
        const Permanent* sp = nullptr;
        for (const Permanent& p : state.battlefield) { if (p.card.m_number == sc.nums[0]) { sp = &p; break; } }
        if (sp == nullptr) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(sp->card);
        if (d == nullptr || !IsScaledManaDork(*d) || d->params.mana_per_life_gained) { continue; }
        if (!d->params.mana_per_creature_count_all && vp->controller_index != sp->controller_index) { continue; }
        if (!ScaledDorkCountsPermanent(*vp, d->params)) { continue; }   // subtype or keyword (Battlement)
        int best = -1;
        for (std::size_t fi = 0; fi < sc.faces.size(); ++fi)
        {
            if (sc.faces[fi].fed) { continue; }
            if (best < 0 || sc.faces[fi].net > sc.faces[static_cast<std::size_t>(best)].net) { best = static_cast<int>(fi); }
        }
        if (best >= 0 && sc.faces[static_cast<std::size_t>(best)].net >= 2)
        { out.push_back({ static_cast<int>(c), best }); }
    }
    return out;
}

static std::vector<PayOption> MinimalPaymentsImpl(const GameState& state, const ManaCost& cost, bool for_creature,
                                                  std::vector<std::string>* unmodeled, bool creature_ability,
                                                  bool whole_float, const Card* spell, const Card* ability_src,
                                                  int sac_victim, std::size_t max_opts, int line_surplus_taps,
                                                  bool sac_fodder);

std::vector<PayOption> MinimalPayments(const GameState& state, const ManaCost& cost, bool for_creature,
                                       std::vector<std::string>* unmodeled, bool creature_ability, bool whole_float,
                                       const Card* spell, const Card* ability_src, int sac_victim,
                                       std::size_t max_opts, int line_surplus_taps, bool sac_fodder)
{
    ++t_ph_tables;
    // FODDER ONLY WHERE THE PAYER EATS (the fodder-last block in TapForCostSharedImpl). The payer pays fodder-free
    // whenever the board can, and eats only when it cannot. A table offering a body beside a land that could pay is
    // a payment the engine never makes -- and on a wide Goblin board (T7, a dozen distinct bodies) every subset of
    // them, with every float the batch prepay can keep, is a combinatorial table (Goblins s30126235 T7: >470 MB of
    // level-3 trace before it was stopped). So: the fodder-free table first, and the table with fodder only when that
    // one is EMPTY. Every minimal option of the fodder table is kept, not only the fewest-bodies ones: the payer's
    // k-ladder means to eat the fewest, and an engine payment that eats more than it needed must be COVERED here so
    // the comparison grades it (DOMINATED-*) instead of reporting an uncovered outcome (ORACLE-GAP). The flip side,
    // disclosed: an engine payment that eats where a fodder-free one existed is not covered (ORACLE-GAP) -- the
    // payer's own contract says that never happens.
    if (sac_fodder && OracleSacFodderOn() && LiveSacPayOutlet(state, state.active_player_index).valid())
    {
        std::vector<PayOption> nf = MinimalPaymentsImpl(state, cost, for_creature, unmodeled, creature_ability,
                                                        whole_float, spell, ability_src, sac_victim, max_opts,
                                                        line_surplus_taps, false);
        if (!nf.empty()) { return nf; }
        // `unmodeled` already holds the real sources' notes; the fodder classes add none.
        return MinimalPaymentsImpl(state, cost, for_creature, nullptr, creature_ability, whole_float, spell,
                                   ability_src, sac_victim, max_opts, line_surplus_taps, true);
    }
    return MinimalPaymentsImpl(state, cost, for_creature, unmodeled, creature_ability, whole_float, spell, ability_src,
                               sac_victim, max_opts, line_surplus_taps, false);
}

static std::vector<PayOption> MinimalPaymentsImpl(const GameState& state, const ManaCost& cost, bool for_creature,
                                                  std::vector<std::string>* unmodeled, bool creature_ability,
                                                  bool whole_float, const Card* spell, const Card* ability_src,
                                                  int sac_victim, std::size_t max_opts, int line_surplus_taps,
                                                  bool sac_fodder)
{
    // The payment's context, as the frontier saw it: a creature's activated ability being paid (the
    // Secluded Courtyard clause), the spell being paid for (a subtype restriction). Replayed around every
    // measure and verification below.
    std::optional<CreatureAbilityPayScope> _cap;
    if (creature_ability)
    {
        if (ability_src != nullptr) { _cap.emplace(ability_src); }
        else                        { _cap.emplace(); }
    }
    std::optional<SpellSubtypePayScope> _ssp;
    if (spell != nullptr) { _ssp.emplace(spell); }
    std::vector<PayOption> out;
    static const bool s_tap_memo = EnvOn("MTG_ORACLE_TAP_MEMO", true);   // DEFAULT ON; =0 off (PayEnum::memo_on)
    const bool memo = s_tap_memo && !whole_float;
    const bool fe_saved = t_face_effect;
    t_face_effect = memo;
    const std::vector<SrcClass> srcs = BuildSources(state, for_creature, unmodeled, UsefulColorMask(state, cost),
                                                    sac_fodder, sac_victim);
    t_face_effect = fe_saved;
    if (Level() >= 4)
    {
        std::lock_guard<std::mutex> lk(g_print_mu);
        std::fprintf(stderr, "[mana-oracle]       table for %s%s%s:\n", cost.ToString().c_str(),
                     for_creature ? " creature" : "", creature_ability ? " creature-ability" : "");
        for (const SrcClass& c : srcs)
        {
            std::string fs;
            for (const Face& f : c.faces)
            {
                PayOption o; o.taps.push_back(f.pt); o.creature_route.push_back(f.creature ? 1 : 0);
                fs += " [" + TapsText(o) + (f.fed ? " fed" : "") + " net" + std::to_string(f.net) + "]";
            }
            std::fprintf(stderr, "[mana-oracle]         %s x%zu:%s\n", c.name.c_str(), c.nums.size(), fs.c_str());
        }
    }
    std::vector<int> suffix_max(srcs.size() + 1, 0);
    for (std::size_t i = srcs.size(); i-- > 0;)
    { suffix_max[i] = suffix_max[i + 1] + srcs[i].max_net * static_cast<int>(srcs[i].nums.size()); }
    // Restricted floating pools (creature-only, big-spell-only) are the payer's to drain -- it spends
    // them first where they are legal, which is never worse -- so they count as supply but are never
    // set aside.
    const ManaPool& fc  = state.floating_creature_mana;
    const ManaPool& fbg = state.floating_bigspell_mana;
    const int extra[6] = { (for_creature ? fc.white : 0) + fbg.white, (for_creature ? fc.blue : 0) + fbg.blue,
                           (for_creature ? fc.black : 0) + fbg.black, (for_creature ? fc.red : 0) + fbg.red,
                           (for_creature ? fc.green : 0) + fbg.green,
                           (for_creature ? fc.colorless : 0) + fbg.colorless };
    std::unordered_set<std::uint64_t> seen;
    // THE LEFTOVER FOLD (LeftoverFold): one record per table, shared by its set-asides like `seen`. A whole-float
    // table splits no leftover.
    LeftoverFold lfold;
    const bool lf_on = !whole_float && LeftoverFoldActive();
    if (lf_on) { g_lf_tables.fetch_add(1, std::memory_order_relaxed); }
    for (const PayOption& st : whole_float ? std::vector<PayOption>(1) : StashChoices(state, unmodeled))
    {
        if (out.size() >= max_opts) { break; }   // the lazy stop (PayEnum::want): the caller can use no more
        const ManaPool& f = state.floating_mana;
        int col[6] = { f.white - st.stash.white, f.blue - st.stash.blue, f.black - st.stash.black,
                       f.red - st.stash.red, f.green - st.stash.green, f.colorless - st.stash.colorless };
        for (int c = 0; c < 6; ++c) { col[c] += extra[c]; }
        // ...and their WILD units too (Smokebraider's leftover floats wild in its reserve): optimistic, like f.wild.
        const int wild = f.wild + fbg.wild + (for_creature ? fc.wild : 0);
        int total = col[0] + col[1] + col[2] + col[3] + col[4] + col[5] + wild;
        if (wild > 0) { for (int c = 0; c < 5; ++c) { col[c] += wild; } }
        PayEnum pe{ state, cost, for_creature, srcs, suffix_max, st, seen, out };
        pe.whole_float = whole_float;
        pe.line_surplus_taps = line_surplus_taps;
        pe.want        = max_opts;
        pe.memo_on = memo;
        pe.fold = lf_on ? &lfold : nullptr;
        // MTG_ORACLE_PAY_PROBES: the table's probe ceiling (default 131072; it was 4096). With the tap memo a probe is a
        // DISTINCT post-tap board, so what is left past 4096 is real breadth -- Prevent Damage seed 30020166 T8 paid
        // {2}{R} into 1,666 distinct results. The gate's 326 flagged games (play byte-identical in every arm): ceiling
        // 4096 -> UNMODELED 430, 16384 -> 56, 65536 -> 20; oracle CPU +13% / +16%. Prevent Damage
        // seed 30094874 T8 needs more than 65536: 131072 clears all seven flags at that one
        // decision (12.98 oracle seconds for the game). A pre-tap memo hit is not a probe.
        { static const int s_pc = std::max(1, EnvInt("MTG_ORACLE_PAY_PROBES", 131072)); pe.cap = static_cast<std::size_t>(s_pc); }
        // MTG_ORACLE_SCALED_AHEAD (DEFAULT ON; =0 the one-extra-tap table alone): audit-only, see ExtendScaledAhead.
        static const bool s_ahead = EnvOn("MTG_ORACLE_SCALED_AHEAD", true);
        if (!whole_float && s_ahead) { pe.ahead = ScaledAheadClasses(state, srcs, sac_victim); }
        t_trc_v[0] = t_trc_v[1] = t_trc_v[2] = 0;
        pe.Dfs(0, col, total);
        static const bool s_probe_trc = EnvOn("MTG_ORACLE_PAY_PROBES_TRACE");   // diagnostic: one line per table
        if (s_probe_trc)
        {
            std::lock_guard<std::mutex> lk(g_print_mu);
            std::fprintf(stderr, "[pay-probes] cost=%s probes=%zu out=%zu capped=%d lazy=%d srcs=%zu dfs=%ld fed=%ld surplus=%ld memo_hits=%zu pre_hits=%zu\n", cost.ToString().c_str(),
                         pe.probes, out.size(), pe.capped ? 1 : 0, pe.lazy ? 1 : 0, srcs.size(), t_trc_v[0], t_trc_v[1], t_trc_v[2], pe.memo_hits, pe.pre_hits);
        }
        if (pe.capped && !pe.lazy && unmodeled != nullptr) { unmodeled->push_back("payment enumeration capped"); }
    }
    return out;
}

// The TAP-AHEAD frontier's options: tap nothing ahead, or any set of up to `count` sources (lands only for
// an ETB "untap N lands"), each for any useful face -- every one verified by performing it on a copy.
std::vector<PayOption> TapAheadOptions(const GameState& state, int count, bool lands_only,
                                       std::vector<std::string>* unmodeled)
{
    std::vector<PayOption> out;
    out.push_back(PayOption{});   // tap nothing ahead
    std::vector<SrcClass> srcs = BuildSources(state, /*for_creature=*/false, nullptr, UsefulColorMask(state, ManaCost{}));
    if (lands_only)
    {
        srcs.erase(std::remove_if(srcs.begin(), srcs.end(), [](const SrcClass& c) { return !c.land; }), srcs.end());
    }
    std::unordered_set<std::uint64_t> seen;
    seen.insert(TurnSolver::MidTurnStateKeyOfPayment(state));
    const std::size_t cap = 512;
    std::vector<Pick> cur;
    bool capped = false;
    std::function<void(std::size_t, int)> rec = [&](std::size_t ci, int left)
    {
        if (out.size() >= cap) { capped = true; return; }
        if (!cur.empty())
        {
            PayOption o;
            std::map<int, int> used;
            std::vector<TurnSolver::PreTap> fed;
            for (const Pick& pk : cur)
            {
                const SrcClass& sc = srcs[static_cast<std::size_t>(pk.cls)];
                const Face& f = sc.faces[static_cast<std::size_t>(pk.face)];
                TurnSolver::PreTap t = f.pt;
                t.num = sc.nums[static_cast<std::size_t>(used[pk.cls]++)];
                (f.fed ? fed : o.taps).push_back(t);
            }
            for (const TurnSolver::PreTap& t : fed) { o.taps.push_back(t); }
            GameState sc = state;
            if (PerformTaps(sc, o) && seen.insert(TurnSolver::MidTurnStateKeyOfPayment(sc)).second) { out.push_back(o); }
        }
        if (left <= 0) { return; }
        for (std::size_t c = ci; c < srcs.size(); ++c)
        {
            const SrcClass& sc = srcs[c];
            // m copies of class c, faces non-decreasing, then recurse past c.
            std::vector<int> faces;
            for (std::size_t m = 1; m <= sc.nums.size() && static_cast<int>(m) <= left; ++m)
            {
                faces.assign(m, 0);
                while (true)
                {
                    const std::size_t mark = cur.size();
                    for (int fi : faces) { cur.push_back({ static_cast<int>(c), fi }); }
                    rec(c + 1, left - static_cast<int>(m));
                    cur.resize(mark);
                    if (out.size() >= cap) { capped = true; return; }
                    int pos = static_cast<int>(m) - 1;
                    while (pos >= 0 && faces[static_cast<std::size_t>(pos)] == static_cast<int>(sc.faces.size()) - 1) { --pos; }
                    if (pos < 0) { break; }
                    const int v = faces[static_cast<std::size_t>(pos)] + 1;
                    for (std::size_t q = static_cast<std::size_t>(pos); q < m; ++q) { faces[q] = v; }
                }
            }
        }
    };
    rec(0, count);
    if (capped && unmodeled != nullptr) { unmodeled->push_back("tap-ahead enumeration capped"); }
    return out;
}

// ---- THE NON-MANA TAP CHOICE (Maze's End mana-clean gate, 2026-11-20) ---------------------------------------------
// Guild Summit's ETB ("tap any number of untapped Gates you control; draw a card for each") and Heap Gate's "{1}, {T},
// tap an untapped Gate you control" cost tap permanents for something other than mana. The COUNT is the search's (the
// ETB choice axis; one Gate for the cost); WHICH Gates is the provider's EtbTapSubtypeOrder (mana-source rank, least
// valuable first -- the mana-payment exemption, Maze's End ledger decisions 2/10/30). A Gate tapped that way cannot pay
// later, so the pick is a MANA choice, and until this the oracle could not drive it: every outcome with a Summit
// resolution or a Heap activation in it carried an "engine tapped a mana source outside any payment" note and gave no
// verdict (gate claude-queue-20261119i: 139,000 of maze_s_end's 139,380 UNMODELED, every top signature naming the
// Gate the rank picked -- Gond Gate, Talon Gates of Madara). Now the pick is a scripted step, served like a payment:
// the frontier's options are every DISTINCT multiset of n resource classes (Resources' own key, so two picks the
// oracle's comparisons cannot tell apart are one option; the provider's own pick is listed first). DEFAULT ON; =0
// restores the engine's order on the oracle's copy (and the UNMODELED notes). Oracle-only: play never reaches it.
bool TapChoiceOn()
{
    static const bool v = EnvOn("MTG_ORACLE_TAP_CHOICE", true);   // DEFAULT ON; =0 disables
    return v;
}
// The most options one tap-choice frontier lists (MTG_ORACLE_TAP_CHOICE_CAP, default 512); past it the frontier is
// cut and the realisation notes "tap-choice enumeration capped" (UNMODELED, never a verdict).
std::size_t TapChoiceCap()
{
    static const std::size_t v = static_cast<std::size_t>(std::max(1, EnvInt("MTG_ORACLE_TAP_CHOICE_CAP", 512)));
    return v;
}
std::string TapChoiceClass(const GameState& s, const Permanent& p)
{
    std::string k = ResClassKey(s, p) + AttachedKey(s, p);
    if (KeyedApart(s, p)) { k += "|plan#" + std::to_string(p.card.m_number); }
    return k;
}

bool OracleTapChoice(GameState& state, std::vector<int>& elig, int n, int kind)
{
    Hook* const hp = t_hook;
    if (hp == nullptr || hp->target != &state || !TapChoiceOn()) { return false; }
    Hook& h = *hp;
    const bool untap = kind == 2;   // an untap's pick: nothing to record as tapped; true = accounted for
    auto num_at = [&](int i) { return state.battlefield[static_cast<std::size_t>(i)].card.m_number; };
    const int m = static_cast<int>(elig.size());
    bool choice = n > 0 && n < m;   // none or every one: nothing to choose
    if (choice)
    {
        std::string first;
        bool two = false;
        for (int i : elig)
        {
            const std::string k = TapChoiceClass(state, state.battlefield[static_cast<std::size_t>(i)]);
            if (first.empty()) { first = k; } else if (k != first) { two = true; break; }
        }
        choice = two;   // one class: every pick is the same board
    }
    if (!choice)
    {
        // The taps are FORCED (all of them, or interchangeable copies): no mana choice was made, so they are the
        // line's own -- recorded as the script's, never "an engine tap outside any payment". No step is taken.
        if (!h.ended && !h.safe && !untap)
        { for (int k = 0; k < std::min(n, m); ++k) { h.tapped_by_script.push_back(num_at(elig[static_cast<std::size_t>(k)])); } }
        return untap;
    }
    auto serve = [&](const PayOption& opt) -> bool
    {
        if (static_cast<int>(opt.taps.size()) != n) { return false; }
        std::vector<int> front, rest = elig;
        for (const TurnSolver::PreTap& t : opt.taps)
        {
            const auto it = std::find_if(rest.begin(), rest.end(), [&](int i) { return num_at(i) == t.num; });
            if (it == rest.end()) { return false; }
            front.push_back(*it);
            rest.erase(it);
        }
        front.insert(front.end(), rest.begin(), rest.end());
        elig.swap(front);
        return true;
    };
    auto note_taps = [&]() { for (int k = 0; k < n && !untap; ++k) { h.tapped_by_script.push_back(num_at(elig[static_cast<std::size_t>(k)])); } };
    // SAFE (RealPayScope, the real board): the entry only while it fits; else the script is given up.
    if (h.safe)
    {
        if (h.abandoned || h.next >= h.script.size()) { h.abandoned = true; return false; }
        const PayOption& opt = h.script[h.next];
        if (opt.engine || opt.fail || opt.what != kTapChoiceWhat) { h.abandoned = true; return false; }
        ++h.next;
        h.pay_steps.push_back(t_seq_step);
        if (!serve(opt)) { h.abandoned = true; return false; }
        return true;
    }
    if (h.ended) { return untap; }
    // ENGINE STEP (the rollback census): the provider's own pick, counted as one of the engine's mana decisions.
    if (h.next < h.script.size() ? h.script[h.next].engine : h.all_engine)
    {
        ++h.next;
        h.pay_steps.push_back(t_seq_step);
        note_taps();
        return untap;
    }
    if (h.next >= h.script.size())
    {
        h.ended         = true;
        h.frontier      = true;
        if (h.f_state != nullptr) { *h.f_state = state; } h.f_tapped_n = h.tapped_by_script.size();
        h.f_dbl_combat_hold = g_dbl_combat_held_attacker;
        h.f_line_unpaid = g_line_unpaid_cost;
        h.f_line_opens_unseen = g_line_opens_unseen;
        h.f_line_has_acts = g_line_hold_has_acts;
        h.f_dropped     = h.DroppedSoFar();
        h.f_cost        = ManaCost{};
        h.f_tapchoice   = n;
        h.f_tc_kind     = kind;
        h.f_tc_elig.clear();
        for (int i : elig) { h.f_tc_elig.push_back(num_at(i)); }
        return untap;
    }
    const PayOption& opt = h.script[h.next++];
    h.pay_steps.push_back(t_seq_step);
    if (opt.fail || opt.engine || opt.what != kTapChoiceWhat || !serve(opt))
    {
        h.ended = true;
        h.tap_error = "a tap-choice step met a script entry that is not its choice (" + opt.what + ")";
        return false;
    }
    note_taps();
    return true;
}
[[maybe_unused]] static const bool s_tap_choice_registered = (g_oracle_tap_choice = &OracleTapChoice, true);

// The TAP-CHOICE frontier's options: every distinct multiset of `n` resource classes among the eligible permanents
// (`nums`, in the provider's order; within a class the provider's earliest copies), the provider's own pick first.
std::vector<PayOption> TapChoiceOptions(const GameState& s, const std::vector<int>& nums, int n,
                                        std::vector<std::string>* unmodeled)
{
    std::vector<std::string> keys;
    std::vector<std::vector<int>> groups;          // card numbers per class, provider order
    std::vector<std::string> names;                // per class (display)
    for (int num : nums)
    {
        const Permanent* p = nullptr;
        for (const Permanent& q : s.battlefield) { if (q.card.m_number == num) { p = &q; break; } }
        if (p == nullptr) { continue; }
        const std::string k = TapChoiceClass(s, *p);
        const auto it = std::find(keys.begin(), keys.end(), k);
        if (it == keys.end()) { keys.push_back(k); groups.push_back({ num }); names.push_back(p->card.m_name.str()); }
        else { groups[static_cast<std::size_t>(it - keys.begin())].push_back(num); }
    }
    std::vector<PayOption> out;
    auto make = [&](const std::vector<int>& cnt)
    {
        PayOption o;
        o.what = kTapChoiceWhat;
        for (std::size_t g = 0; g < groups.size(); ++g)
        {
            for (int c = 0; c < cnt[g]; ++c)
            {
                TurnSolver::PreTap t;
                t.name = names[g];
                t.num  = groups[g][static_cast<std::size_t>(c)];
                o.taps.push_back(t);
            }
        }
        out.push_back(std::move(o));
    };
    // The provider's own pick: its first n in order.
    std::vector<int> engine_cnt(groups.size(), 0);
    {
        int left = n;
        for (int num : nums)
        {
            if (left <= 0) { break; }
            for (std::size_t g = 0; g < groups.size(); ++g)
            { if (std::find(groups[g].begin(), groups[g].end(), num) != groups[g].end()) { ++engine_cnt[g]; --left; break; } }
        }
    }
    make(engine_cnt);
    const std::size_t cap = TapChoiceCap();
    bool capped = false;
    std::vector<int> cnt(groups.size(), 0);
    std::function<void(std::size_t, int)> rec = [&](std::size_t g, int left)
    {
        if (capped) { return; }
        if (g == groups.size())
        {
            if (left != 0 || cnt == engine_cnt) { return; }
            if (out.size() >= cap) { capped = true; return; }
            make(cnt);
            return;
        }
        int rest = 0;   // what the classes after g can still take
        for (std::size_t q = g + 1; q < groups.size(); ++q) { rest += static_cast<int>(groups[q].size()); }
        const int hi = std::min(left, static_cast<int>(groups[g].size()));
        for (int c = hi; c >= 0 && !capped; --c)
        {
            if (left - c > rest) { break; }
            cnt[g] = c;
            rec(g + 1, left - c);
        }
        cnt[g] = 0;
    };
    rec(0, n);
    if (capped && unmodeled != nullptr) { unmodeled->push_back("tap-choice enumeration capped"); }
    return out;
}

bool PerformPayTaps(GameState& state, const PayOption& o) { return PerformTaps(state, o); }

// ---- PAY REFINE (ManaOracle.h) ------------------------------------------------------------------------
// WHY A SUBSET IS THE WHOLE QUESTION. The census's DOMINATED classes compare resources, and a tapped source
// is a resource: an oracle payment can only dominate the engine's if it taps nothing the engine's left
// untapped. So the better payment, when there is one, is always made of the engine's own taps -- fewer of
// them (a Plains beside a Remote Farm for Giada's {1}{W}), or the same ones on cheaper faces (Llanowar
// Wastes' {C} where the bill had a generic pip). The minimal payments of the bill on a board where ONLY
// those sources are untapped are exactly the candidates; each is then made on a copy of the REAL board (the
// mask only narrows the table: an Arbor Elf's untap target reads differently on it) and kept only if it
// dominates.
namespace
{
// Taps, set-aside and the float-only payment: MinimalPayments' own verification, on `sc`.
bool PayOptionOn(GameState& sc, const PayOption& o, const ManaCost& cost, bool for_creature)
{
    if (!PerformTaps(sc, o)) { return false; }
    ManaPool& sf = sc.floating_mana;
    if (sf.white < o.stash.white || sf.blue < o.stash.blue || sf.black < o.stash.black
        || sf.red < o.stash.red || sf.green < o.stash.green || sf.colorless < o.stash.colorless
        || sc.floating_haste_c < o.stash_haste)
    { return false; }
    sf.white -= o.stash.white; sf.blue -= o.stash.blue; sf.black -= o.stash.black;
    sf.red -= o.stash.red; sf.green -= o.stash.green; sf.colorless -= o.stash.colorless;
    sc.floating_haste_c -= o.stash_haste;
    sf.snow_units = std::min(sf.snow_units, sf.Total());
    t_float_only = true;
    const bool paid = TapForCostShared(sc, cost, for_creature, nullptr, true);
    t_float_only = false;
    sf.white += o.stash.white; sf.blue += o.stash.blue; sf.black += o.stash.black;
    sf.red += o.stash.red; sf.green += o.stash.green; sf.colorless += o.stash.colorless;
    sc.floating_haste_c += o.stash_haste;
    return paid;
}

// A face THE PAID-UNTAPPER COVER admits (GameState::deck_untap_cover; RefinePaymentImpl's untapper rule): tapping
// source `num` on `f` from board `c` does nothing but tap that source and add coloured units, each colour no more
// than every untapper in the deck must spend on one untap. Then the engine's (source tapped + that float) is never
// worth more than (source untapped): an untap of it spends a payment M that covers the float colour by colour, so
// whatever the engine does with the float and an untap, the untapped source does with M left unspent, and anything
// it does with the float alone, the untapped source does by tapping (ReachesByTapping). No life, energy, opponent
// life, {C}, wild, snow, haste-tag or other permanent may move: those are not what M covers.
bool UntapCoverAdmits(const GameState& c, int num, const Face& f, std::uint16_t cover)
{
    if (!f.regular || f.gains || f.fed) { return false; }
    OracleScratch tscr(c);
    GameState& t = tscr.Board();
    if (!(f.creature ? OracleCreatureTap(t, f.pt) : ApplyEnginePreTap(t, f.pt)).empty()) { return false; }
    if (t.battlefield.size() != c.battlefield.size()) { return false; }
    for (std::size_t i = 0; i < c.battlefield.size(); ++i)
    {
        const Permanent& p0 = c.battlefield[i];
        const Permanent& p1 = t.battlefield[i];
        if (p0.card.m_number != p1.card.m_number) { return false; }
        const bool self = p0.card.m_number == num && p0.controller_index == c.active_player_index;
        if (self ? (p0.tapped || !p1.tapped) : p0.tapped != p1.tapped) { return false; }
    }
    for (int pl = 0; pl < 2; ++pl)
    {
        if (t.players[pl].life != c.players[pl].life || t.players[pl].energy_counters != c.players[pl].energy_counters
            || t.players[pl].poison_counters != c.players[pl].poison_counters) { return false; }
    }
    if (t.floating_haste_c != c.floating_haste_c) { return false; }
    const ManaPool* tp[3] = { &t.floating_mana, &t.floating_creature_mana, &t.floating_bigspell_mana };
    const ManaPool* cp[3] = { &c.floating_mana, &c.floating_creature_mana, &c.floating_bigspell_mana };
    int col[5] = { 0, 0, 0, 0, 0 };
    for (int k = 0; k < 3; ++k)
    {
        const ManaPool& a = *tp[k];
        const ManaPool& b = *cp[k];
        if (a.colorless != b.colorless || a.wild != b.wild || a.snow_units != b.snow_units) { return false; }
        const int d[5] = { a.white - b.white, a.blue - b.blue, a.black - b.black, a.red - b.red, a.green - b.green };
        for (int x = 0; x < 5; ++x) { if (d[x] < 0) { return false; } col[x] += d[x]; }
    }
    for (int x = 0; x < 5; ++x) { if (col[x] > UntapCoverAt(cover, x)) { return false; } }
    return true;
}

// Can mana abilities alone take `c` to at least `e`'s resources, floating pools included? Only by tapping the
// sources `c` left untapped that `e` tapped -- each on any of its faces (BuildSources' table for them, every
// colour useful). Bounded: a few sources, a few faces. `cover` (nonzero: RefinePaymentImpl's untapper rule) admits
// only the faces UntapCoverAdmits.
bool ReachesByTapping(const GameState& c, const GameState& e, std::uint16_t cover = 0)
{
    const int a = c.active_player_index;
    std::vector<int> released;
    OracleScratch mscr(c);
    GameState& masked = mscr.Board();
    for (std::size_t i = 0; i < masked.battlefield.size(); ++i)
    {
        Permanent& p = masked.battlefield[i];
        if (p.controller_index != a || p.tapped) { continue; }
        if (e.battlefield[i].tapped) { released.push_back(p.card.m_number); continue; }
        p.tapped = true;
    }
    if (released.empty()) { return CoversBoards(c, e, true, nullptr); }
    if (released.size() > 4) { return false; }
    // (for_creature: the table then also holds a restricted source's creature-only route.)
    const std::vector<SrcClass> srcs = BuildSources(masked, /*for_creature=*/true, nullptr, 31);
    std::vector<std::vector<std::pair<TurnSolver::PreTap, bool>>> faces_of;   // per released source: (tap, restricted)
    for (int num : released)
    {
        std::vector<std::pair<TurnSolver::PreTap, bool>> fs;
        for (const SrcClass& sc : srcs)
        {
            if (std::find(sc.nums.begin(), sc.nums.end(), num) == sc.nums.end()) { continue; }
            for (const Face& f : sc.faces)
            {
                TurnSolver::PreTap t = f.pt;
                t.num = num;
                if (cover != 0)
                {
                    Face g = f;
                    g.pt = t;
                    if (!UntapCoverAdmits(c, num, g, cover)) { continue; }
                }
                fs.emplace_back(t, f.creature);
            }
        }
        if (fs.empty()) { return false; }
        faces_of.push_back(std::move(fs));
    }
    std::vector<std::size_t> k(faces_of.size(), 0);
    for (int guard = 0; guard < 256; ++guard)
    {
        OracleScratch cscr(c);
        GameState& c2 = cscr.Board();
        bool ok = true;
        for (std::size_t r = 0; r < faces_of.size() && ok; ++r)
        {
            const auto& f = faces_of[r][k[r]];
            ok = (f.second ? OracleCreatureTap(c2, f.first) : ApplyEnginePreTap(c2, f.first)).empty();
        }
        if (ok && CoversBoards(c2, e, true, nullptr)) { return true; }
        std::size_t r = 0;
        while (r < k.size() && ++k[r] == faces_of[r].size()) { k[r] = 0; ++r; }
        if (r == k.size()) { break; }
    }
    return false;
}
} // namespace

namespace
{
std::atomic<long long> g_refine_wild_out{0};   // refines the wild cap answered (MTG_PAY_REFINE_STATS)
}

// MTG_REFINE_VICTIM_SPENT (DEFAULT ON; =0 the victim counts like any source) -- see RefinePaymentImpl. A heurarm lever,
// so it is also in the refine memo's key (a pooled batch runs both arms on one thread).
static bool RefineVictimSpentOn()
{
    static const bool s_on = EnvOn("MTG_REFINE_VICTIM_SPENT", true);
    return heurarm::Flag(heurarm::REFINE_VICTIM_SPENT, s_on);
}

// MTG_PAY_REFINE_UNTAP_COVER (DEFAULT ON, a sound fold; =0 the full no-trade rule) -- the paid-untapper cover that
// narrows the refine's untapper rule (GameState::deck_untap_cover; see RefinePaymentImpl's `consider`). A heurarm slot
// so a play-change A/B pools both arms; also in the refine memo's key. 0 = no cover (the full rule).
static std::uint16_t RefineUntapCover(const GameState& pre)
{
    static const bool s_on = EnvOn("MTG_PAY_REFINE_UNTAP_COVER", true);
    // (The at-will bit, UntapCover.h, is no colour cover: masked off, so the cover reads as it did before the bit.)
    return (pre.deck_has_mana_untapper && heurarm::Flag(heurarm::PAY_REFINE_UNTAP_COVER, s_on))
               ? static_cast<std::uint16_t>(pre.deck_untap_cover & ~kUntapCoverAtWill)
               : std::uint16_t{0};
}

// THE REFINE'S NO-TRADE RULE (RefinePaymentImpl's `consider`) protects an untap a line can make AFTER the payment.
// MTG_PAY_REFINE_ATWILL (DEFAULT ON, a sound dominance fold; =0 -> every untapper deck keeps the rule): when every
// untapper in the deck is a mana face (UntapCover.h kUntapCoverAtWill -- Arbor Elf, Voyaging Satyr: the untap is priced
// as the Forest's yield inside a payment, never made on its own) there is no such untap, so a released source
// dominates the source tapped plus its float as in a deck with no untapper. Triple Triad's owned untapper model
// (triad_rules_observable) keeps the rule. Census 2026-12-27 (logs/payer-rank/report.md): Jumbo Cactuar's 939
// DOMINATED-LAND flags were the greedy's over-taps around an Arbor Elf (two Forests and a {G}{G} float for Jumbo's
// {5}{G}{G}), which the refine found and then refused here.
static bool RefineNoTrade(const GameState& pre)
{
    static const bool s_on = EnvOn("MTG_PAY_REFINE_ATWILL", true);
    return pre.deck_has_mana_untapper
        && !(s_on && UntapCoverAtWill(pre.deck_untap_cover) && !pre.triad_rules_observable);
}

// MTG_PAY_REFINE_BOUND_VERIFY=1 (diagnostic only): every refine the release bound answers is answered again with the
// fed extensions eager and no bound (the enumeration before the bound), and the two choices compared; mismatches are
// counted apart by whether either enumeration hit the probe cap. The recompute pays, so the priced meter moves.
static thread_local bool t_refine_eager_fed = false;   // the verify's recompute
static thread_local bool t_refine_capped    = false;   // the last RefinePaymentImpl's enumeration hit the probe cap
// MTG_PAY_REFINE_NOTRADE_BOUND (DEFAULT ON; guarded goldfish heuristic, USER 2026-12-23). In a deck with a
// same-phase untapper (no_trade) a candidate must keep the engine's float outright, so it must make at least the mana
// the engine's payment made (E = float growth + the bill). When the table's whole-tap ceiling (suffix_max[0], every
// tapped source on its largest net face) is no more than E and no face raises life or energy, only the engine's own
// taps at their largest faces can match it, and nothing is left to be strictly better. Triple Triad gi4 (on arm,
// 2026-12-20): every one of 183,426 traced refines had ceiling <= E; 0 found; the refine was ~40% of the game's CPU.
// Not proven: `net` is measured on the masked board, and a candidate's real yield could exceed it (45% of those
// refines had ceiling < E, i.e. the engine made more than the table credits). _DIAG=1 runs every refine anyway and
// counts the eligible ones that found a payment (any nonzero count refutes the lever on that deck).
// Equality originally missed saved activation costs: Brushland / Aether Hub + Wild Growth paying {1}{G} can
// switch {G} to free {C}, preserving life / energy with identical taps/output. No face GAINS either resource.
// Retain full refinement whenever the engine's payment reduced life or energy. This repairs those counterexamples
// (including a subsequent blue payment possible only with the saved energy), not the independent ceiling proof.
// A zero-net converter can be released without lowering the total ceiling: Forest + Astrolabe can pay {1}
// with Astrolabe needlessly tapped. Retain refinement unless every class contributes strictly positive net mana.
// USER adopted guarded ON for goldfishing after the paired study; life/energy/positive-net guards remain.
// Interacting 1v1 is unvalidated and must explicitly disable this flag until separately qualified.
static thread_local bool t_ntb_eligible = false;
static thread_local bool t_ntb_life_only = false;
static thread_local bool t_ntb_life_guard = true;
static std::atomic<long long> g_ntb_eligible{0}, g_ntb_found{0};
static std::atomic<long long> g_ntb_resource_veto{0}, g_ntb_zero_net_veto{0};
static std::atomic<long long> g_ntb_diag_eligible[2]{}, g_ntb_diag_life_only[2]{}, g_ntb_diag_other[2]{};
static bool NotradeBoundOn()
{
    static const bool on = EnvOn("MTG_PAY_REFINE_NOTRADE_BOUND", true); // DEFAULT ON; =0 disables
    return heurarm::Flag(heurarm::PAY_REFINE_NOTRADE_BOUND, on);
}
static bool NotradeBoundDiagOn()
{
    static const bool on = EnvOn("MTG_PAY_REFINE_NOTRADE_BOUND_DIAG"); // DEFAULT OFF; observation only
    return heurarm::Flag(heurarm::PAY_REFINE_NOTRADE_BOUND_DIAG, on);
}
static bool NotradeLifeGuardOn()
{
    static const bool on = EnvOn("MTG_PAY_REFINE_NOTRADE_LIFE_GUARD", true); // DEFAULT ON; =0 measurement only
    return heurarm::Flag(heurarm::PAY_REFINE_NOTRADE_LIFE_GUARD, on);
}
struct NotradeBoundReport
{
    ~NotradeBoundReport()
    {
        static const bool s_on = EnvOn("MTG_PAY_REFINE_STATS");
        if (!s_on) { return; }
        std::fprintf(stderr, "=== PAY REFINE (no-trade bound): eligible=%lld found_among_eligible=%lld ===\n",
                     g_ntb_eligible.load(), g_ntb_found.load());
        std::fprintf(stderr, "=== PAY REFINE (no-trade resource guard): vetoed=%lld ===\n",
                     g_ntb_resource_veto.load());
        std::fprintf(stderr, "=== PAY REFINE (no-trade zero-net guard): vetoed=%lld ===\n",
                     g_ntb_zero_net_veto.load());
        for (int life_guard : { 0, 1 })
        {
            std::fprintf(stderr, "=== PAY REFINE (no-trade diagnostic): life_guard=%d eligible=%lld life_only=%lld other=%lld ===\n",
                         life_guard, g_ntb_diag_eligible[life_guard].load(),
                         g_ntb_diag_life_only[life_guard].load(), g_ntb_diag_other[life_guard].load());
        }
    }
} g_ntb_report;
static std::atomic<long long> g_rbound_cmp{0}, g_rbound_bad{0}, g_rbound_bad_capped{0}, g_rbound_capped{0};
struct RefineBoundReport
{
    ~RefineBoundReport()
    {
        if (g_rbound_cmp.load() == 0) { return; }
        std::fprintf(stderr, "=== PAY REFINE BOUND VERIFY: compared=%lld mismatched=%lld (with a capped side %lld) capped=%lld ===\n",
                     g_rbound_cmp.load(), g_rbound_bad.load(), g_rbound_bad_capped.load(), g_rbound_capped.load());
    }
};
static RefineBoundReport g_refine_bound_report;

static bool RefinePaymentImpl(const GameState& pre, const GameState& post, const ManaCost& cost, bool for_creature,
                              bool creature_ability, int useful, bool no_trade, PayOption& out)
{
    t_refine_capped = false;
    t_ntb_eligible = false; // Also clear on every early return: never attribute the previous refine's result.
    t_ntb_life_only = false;
    const int a = pre.active_player_index;
    const std::size_t n = pre.battlefield.size();
    if (post.battlefield.size() != n) { return false; }
    std::set<int> taps;
    for (std::size_t i = 0; i < n; ++i)
    {
        const Permanent& p0 = pre.battlefield[i];
        const Permanent& p1 = post.battlefield[i];
        if (p0.card.m_number != p1.card.m_number) { return false; }
        if (p0.controller_index == a && !p0.tapped && p1.tapped) { taps.insert(p0.card.m_number); }
    }
    if (taps.empty()) { return false; }
    OracleScratch mscr(pre);
    GameState& masked = mscr.Board();
    for (Permanent& p : masked.battlefield)
    { if (p.controller_index == a && !p.tapped && taps.count(p.card.m_number) == 0) { p.tapped = true; } }
    std::optional<CreatureAbilityPayScope> _cap;
    if (creature_ability) { _cap.emplace(); }
    // MinimalPayments' whole-float table on the masked board, its PayEnum held here so the surplus supersets can
    // be verified lazily (below).
    const std::vector<SrcClass> srcs = BuildSources(masked, for_creature, nullptr, useful);
    bool all_regular = true;
    for (const SrcClass& sc : srcs) { for (const Face& fx : sc.faces) { if (!fx.regular) { all_regular = false; } } }
    // A FLOAT NO PAYMENT OF THESE TAPS CAN MAKE. Every acceptance below ends in covering the engine's floating pools
    // key by key -- the candidate itself, or the candidate with its released sources re-tapped (ReachesByTapping) --
    // and a `wild` unit is a key of its own: the payer credits an any-colour land Aura's bonus as wild, where the
    // table's faces take a concrete colour. Those taps (every face regular: a candidate and its re-taps tap the
    // engine's own sources, each once) can float no more wild than was floating already plus each source's wildest
    // face. When the engine's payment leaves more than that, no candidate covers it and there is nothing to search:
    // EDF seed 1130464 gi463, 136,104 of 248,589 refines (Brushland under Fertile Ground / Trace of Abundance).
    if (all_regular && PayRefineWildOutOn())
    {
        auto wild_all = [](const GameState& g)
        { return g.floating_mana.wild + g.floating_creature_mana.wild + g.floating_bigspell_mana.wild; };
        int wild_cap = wild_all(pre);
        for (const SrcClass& sc : srcs)
        {
            int mw = 0;
            for (const Face& fx : sc.faces) { mw = std::max(mw, fx.wild); }
            wild_cap += mw * static_cast<int>(sc.nums.size());
        }
        if (wild_all(post) > wild_cap) { g_refine_wild_out.fetch_add(1, std::memory_order_relaxed); return false; }
    }
    std::vector<int> suffix_max(srcs.size() + 1, 0);
    for (std::size_t i = srcs.size(); i-- > 0;)
    { suffix_max[i] = suffix_max[i + 1] + srcs[i].max_net * static_cast<int>(srcs[i].nums.size()); }
    {
        const bool s_ntb = NotradeBoundOn();
        const bool s_ntb_diag = NotradeBoundDiagOn();
        // (Not under a paid-untapper cover: its premise, that a candidate must keep the engine's float outright,
        // no longer holds there -- see the untapper rule in `consider`.)
        if ((s_ntb || s_ntb_diag) && no_trade && RefineUntapCover(pre) == 0)
        {
            t_ntb_life_guard = NotradeLifeGuardOn();
            auto ftot = [](const GameState& g) { return g.floating_mana.Total() + g.floating_creature_mana.Total()
                                                     + g.floating_bigspell_mana.Total() + g.floating_haste_c; };
            const int made = ftot(post) - ftot(pre) + cost.ManaValue();
            bool gains = false, nonpositive = false;
            for (const SrcClass& sc : srcs)
            {
                nonpositive = nonpositive || sc.max_net <= 0;
                for (const Face& fx : sc.faces) { gains = gains || fx.gains; }
            }
            if (!gains && suffix_max[0] <= made)
            {
                // A face need not GAIN a resource to improve on a payment that SPENT it.
                // The free face may also preserve energy needed for a later colored payment.
                const bool spent = (t_ntb_life_guard && post.players[a].life < pre.players[a].life)
                                || post.players[a].energy_counters < pre.players[a].energy_counters;
                if (spent) { g_ntb_resource_veto.fetch_add(1, std::memory_order_relaxed); }
                else if (nonpositive) { g_ntb_zero_net_veto.fetch_add(1, std::memory_order_relaxed); }
                else
                {
                    t_ntb_eligible = true;
                    g_ntb_eligible.fetch_add(1, std::memory_order_relaxed);
                    if (s_ntb_diag) { g_ntb_diag_eligible[t_ntb_life_guard ? 1 : 0].fetch_add(1, std::memory_order_relaxed); }
                    if (!s_ntb_diag) { return false; }
                }
            }
        }
    }
    const ManaPool& fc  = masked.floating_creature_mana;
    const ManaPool& fbg = masked.floating_bigspell_mana;
    const ManaPool& f   = masked.floating_mana;
    int col[6] = { f.white + (for_creature ? fc.white : 0) + fbg.white, f.blue + (for_creature ? fc.blue : 0) + fbg.blue,
                   f.black + (for_creature ? fc.black : 0) + fbg.black, f.red + (for_creature ? fc.red : 0) + fbg.red,
                   f.green + (for_creature ? fc.green : 0) + fbg.green,
                   f.colorless + (for_creature ? fc.colorless : 0) + fbg.colorless };
    const int wild = f.wild + fbg.wild + (for_creature ? fc.wild : 0);   // the restricted reserves' wild (MinimalPayments)
    const int total = col[0] + col[1] + col[2] + col[3] + col[4] + col[5] + wild;
    if (wild > 0) { for (int c = 0; c < 5; ++c) { col[c] += wild; } }
    // THE LAZY SURPLUS. A paying set holding a multi-unit tap is also tried with one more one-unit tap (PayEnum's
    // ExtendSurplus) -- the bulk of the work on a big board (FiveColour's Nicol Bolas over six taps: 830 sets,
    // 3,267 supersets, and the 4,096-probe cap hit). A superset taps one more of the engine's own sources, so with
    // every face REGULAR (it taps its own source and nothing else) it releases exactly |taps| - |set| - 1, and the
    // choice below takes the most released first: a set whose supersets cannot reach the best release found is
    // never extended. The rest are verified in their own place in the order, so the choice is the one the eager
    // enumeration makes (an irregular face anywhere -- a sacrifice, an untap -- keeps the eager order).
    std::unordered_set<std::uint64_t> seen;
    std::vector<PayOption> opts;
    const PayOption st0;
    std::vector<PayEnum::Slot> slots;
    PayEnum pe{ masked, cost, for_creature, srcs, suffix_max, st0, seen, opts };
    pe.whole_float = true;
    // The Dfs node cap (PayEnum::node_cap): MTG_PAY_REFINE_NODE_CAP, default 64x the probe cap (the pre-tap memo's
    // own 64 * cap ceiling); 0 = unbounded.
    { static const long long s_nc = EnvInt("MTG_PAY_REFINE_NODE_CAP", 64 * 4096);
      if (s_nc > 0) { pe.node_cap = static_cast<std::size_t>(s_nc); } }
    // MTG_PAY_REFINE_BOUND_VERIFY_UNCAPPED=1 (diagnostic, with MTG_PAY_REFINE_BOUND_VERIFY): the eager recompute runs
    // with no probe cap, so every mismatch it reports is one the layers got wrong or left capped.
    { static const bool s_unc = EnvOn("MTG_PAY_REFINE_BOUND_VERIFY_UNCAPPED"); if (s_unc && t_refine_eager_fed) { pe.cap = static_cast<std::size_t>(1) << 40; pe.node_cap = static_cast<std::size_t>(-1); } }
    if (PayRefineLazyOn() && all_regular) { pe.defer = &slots; }
    // THE SACRIFICE VICTIM IS NOT A RESOURCE (MTG_REFINE_VICTIM_SPENT, DEFAULT ON; =0 the victim counts like any
    // source). While this payment's cast sacrifices a creature as an additional cost (g_pay_sac_victim, Natural
    // Order), that creature leaves as the cost is paid, so leaving it untapped buys nothing -- the reason the payer
    // taps it first (MTG_SAC_FODDER_PAYS). The dominance test below counted it as a source released all the same:
    // StompySurprise mana-clean, seed 31000062 T3, Natural Order's {2}{G}{G} off {Elvish Mystic (the victim),
    // Forest, Elvish Archdruid (three Elves)} floated one {G}; the refine kept {Forest, Archdruid} (the victim
    // "released", first in order) over {Mystic, Archdruid} (the Forest released), and Worldly Tutor's {G} had no
    // source left (APPLY-DROP). Read as tapped, the victim neither counts toward `rel` nor makes a candidate strictly
    // better, so a candidate giving back a real source wins and one giving back only the victim is no improvement.
    // The {C} fold (t_cover_c_fold, above CoversBoards) for this refine's acceptance tests, restored on every exit.
    struct CFoldScope
    {
        bool prev;
        explicit CFoldScope(bool on) : prev(t_cover_c_fold) { t_cover_c_fold = on; }
        ~CFoldScope() { t_cover_c_fold = prev; }
    } _cfold(!pre.deck_spends_c_pip && PayRefineCFoldOn());
    int victim_idx = -1;
    {
        if (RefineVictimSpentOn() && g_pay_sac_victim != 0)
        {
            for (std::size_t i = 0; i < n; ++i)
            {
                if (pre.battlefield[i].card.m_number == g_pay_sac_victim && taps.count(g_pay_sac_victim) != 0)
                { victim_idx = static_cast<int>(i); break; }
            }
        }
    }
    const std::uint16_t untap_cover = no_trade ? RefineUntapCover(pre) : std::uint16_t{0};
    std::size_t expanded = 0;
    bool found = false;
    int  best_rel = -1, best_life = 0, best_energy = 0;
    // Order of the eager enumeration: option i of the first pass sits at (i, 2, 0); the j-th fed extension of the
    // set parked at `pos` at (pos, 0, j), its j-th surplus superset at (pos, 1, j) -- after the set, its fed
    // extensions before its supersets, all before the next option.
    std::vector<int> best_at{ 0, 0, 0 };
    auto consider = [&](const PayOption& o, const std::vector<int>& at)
    {
        OracleScratch cscr(pre);
        GameState& c = cscr.Board();
        if (!PayOptionOn(c, o, cost, for_creature) || c.battlefield.size() != n) { ++t_trc_rej[0]; return; }
        int rel = 0;
        bool subset = true;
        int vi = -1;   // the sacrifice victim this candidate gives back (see victim_idx above)
        for (std::size_t i = 0; i < n && subset; ++i)
        {
            if (c.battlefield[i].tapped && !post.battlefield[i].tapped) { subset = false; }
            if (!c.battlefield[i].tapped && post.battlefield[i].tapped)
            {
                if (static_cast<int>(i) == victim_idx) { vi = victim_idx; } else { ++rel; }
            }
        }
        if (!subset) { ++t_trc_rej[1]; return; }
        // A given-back victim is no resource: the cover tests read it as tapped, so it neither counts as a source
        // released nor makes a payment strictly better (restored for ReachesByTapping below, which may re-tap it).
        if (vi >= 0) { c.battlefield[static_cast<std::size_t>(vi)].tapped = true; }
        const int life = c.players[a].life, energy = c.players[a].energy_counters;
        // Only a candidate the choice would take is worth proving: the acceptance below is the costly part (the
        // resource tables, the re-tapping), and a candidate it would not take changes nothing either way.
        const bool better = !found || rel > best_rel
                         || (rel == best_rel && (life > best_life || (life == best_life
                             && (energy > best_energy || (energy == best_energy && at < best_at)))));
        if (!better) { ++t_trc_rej[2]; return; }
        // Covers(end) reads life and energy as they are: less of either is no cover.
        if (life < post.players[a].life || energy < post.players[a].energy_counters) { ++t_trc_rej[3]; return; }
        // Strictly better somewhere: a source given back, or more of what the payment spends (life, energy;
        // a haste-tagged {C} still floating is a mid-turn resource).
        bool strict_end = false, strict_mid = false;
        if (!CoversBoards(c, post, false, &strict_end)) { ++t_trc_rej[4]; return; }
        if (rel == 0 && !strict_end && !(CoversBoards(c, post, true, &strict_mid) && strict_mid)) { ++t_trc_rej[5]; return; }
        if (vi >= 0) { c.battlefield[static_cast<std::size_t>(vi)].tapped = false; }
        // NO FLOAT FOR A SOURCE WHERE A SAME-PHASE UNTAPPER LIVES (GameState::deck_has_mana_untapper). An
        // untapped source is worth the mana it would float only while nothing can untap it again this phase:
        // Cloud of Faeries' enter untaps two lands, so the engine's {1}{U} off Brushland AND Adarkar Wastes
        // (one unit floating) comes back with both lands up AND the unit, where Adarkar alone leaves Brushland
        // up and nothing floating -- one mana down, and the go-off turn short (EDF seed 1170039 gi38 and
        // seed 2110 gi108, T3 -> T4 at d8 b0). There the candidate must keep the engine's float outright.
        // NARROWED BY THE PAID-UNTAPPER COVER (GameState::deck_untap_cover; a sound fold, MTG_PAY_REFINE_UNTAP_COVER
        // default on -- RefineUntapCover): an untap that
        // costs at least the unit it gives back cannot make the float worth more than the source. Wellwisher Elves
        // claude_s4_gi3 T3: Imperious Perfect's {2}{G} off Llanowar Elves AND Elvish Archdruid (three Elves, {G}{G}{G})
        // floated a {G}; Wirewood Lodge ({G},{T}: untap target Elf) is the deck's only untapper, and untapping Llanowar
        // with it spends the very {G} Llanowar makes, so Archdruid alone dominates and Llanowar keeps its attack.
        // Every released source must re-make the engine's float on a face the cover admits (UntapCoverAdmits); a
        // source whose float exceeds the cover (Archdruid's burst under Lodge's {G}) keeps the rule, as does every
        // deck with a free untapper (cover 0 -- Cloud of Faeries' enter, Arbor Elf's tap).
        const bool kept_float = no_trade ? (CoversBoards(c, post, true, nullptr)
                                            || (untap_cover != 0 && ReachesByTapping(c, post, untap_cover)))
                                         : ReachesByTapping(c, post);
        if (!kept_float) { ++t_trc_rej[6]; return; }
        found = true; best_rel = rel; best_life = life; best_energy = energy; best_at = at; out = o;
        if (t_ntb_eligible)
        {
            // Diagnose the chosen improvement without another payment or priced work.
            // Full outcome-board equality, after restoring only life, is stricter than
            // the payment resource comparator (and includes counters, pools and zones).
            c.players[a].life = post.players[a].life;
            t_ntb_life_only = life > post.players[a].life && boardid::BoardsEqual(c, post);
            c.players[a].life = life;
        }
    };
    // THE RELEASE BOUND (with the lazy surplus, every face regular). The choice ranks by release first, and a set of n
    // taps releases at most |taps| - n, so the enumeration ranks each result as it is recorded and stops growing a set
    // that can no longer reach the best release accepted (PayEnum::Hopeless): a set and every set grown from it.
    // A paying set's FED extensions (one more converter tap each -- Talon Gates' {1},{T}, Baldur's Gate's {2},{T})
    // are parked like its surplus supersets and verified after the first pass, each where the eager order puts it:
    // before the next option, ahead of the set's supersets. A result an extension makes again that the first pass
    // already recorded LATER in that order takes the extension's place, as the eager enumeration would have recorded
    // it there first. So the choice is the eager one, out of every payment the enumeration reaches; what changes is
    // how far the 4,096-probe cap reaches. Maze's End's whole-line bills ({7}{G} over seven Gates, Baldur's Gate's
    // {2},{T} and Talon Gates' {1},{T} among them): 3,573 of a refine's 4,097 verifies were fed extensions of sets
    // whose release could not win, and the cap cut the enumeration before a release-2 payment it reached in another
    // battlefield order. MTG_PAY_REFINE_LAZY=0 -> the eager enumeration.
    const bool bound = PayRefineLazyOn() && all_regular && !t_refine_eager_fed;
    // THE LAYER'S BEST IS FINAL once nothing later can beat it: every candidate of layer L releases |taps| - L
    // (no sacrifice victim), and with no face that raises life or energy none has more of either than before the
    // payment -- so an accepted one at the layer's release, life and energy is beaten only by an earlier place in
    // the eager order. The first pass visits its sets in that order, so it stops there (PayEnum::halt), and a
    // parked extension is expanded only if its place can still come first.
    bool halt_ok = victim_idx < 0;
    for (const SrcClass& sc : srcs) { for (const Face& fx : sc.faces) { if (fx.gains) { halt_ok = false; } } }
    const int pre_life = pre.players[a].life, pre_energy = pre.players[a].energy_counters;
    auto settle = [&]()
    {
        if (halt_ok && found && best_rel == static_cast<int>(taps.size()) - pe.size_limit && best_life >= pre_life
            && best_energy >= pre_energy) { pe.halt = true; }
    };
    std::vector<std::vector<int>> at_of;   // bound: each recorded option's place
    std::vector<PayEnum::Slot> fed_slots, fed_next, sur_slots, sur_next;
    std::map<std::vector<std::pair<int, int>>, bool> vmemo;
    std::unordered_map<std::uint64_t, std::size_t> rep;
    if (bound)
    {
        pe.defer_fed  = &fed_next;
        pe.defer      = &sur_next;
        pe.vmemo      = &vmemo;
        pe.rel_best   = &best_rel;
        pe.rel_taps   = static_cast<int>(taps.size());
        pe.rep        = &rep;
        pe.on_record = [&](std::size_t idx, bool fresh, const PayOption* again)
        {
            std::vector<int> at = pe.ctx;
            at.push_back(pe.ctx_k++);
            if (fresh) { at_of.push_back(at); consider(opts[idx], at); settle(); return; }
            // A repeat: the record the eager enumeration makes first is the earliest first-pass or fed one in its
            // order (fed extensions are verified inline there); a surplus superset (verified after the whole first
            // pass) never displaces a record. Same-result records tap the same sources, so they share a layer.
            if (pe.ctx_kind != 2 && at < at_of[idx]) { opts[idx] = *again; at_of[idx] = at; consider(opts[idx], at); settle(); }
        };
    }
    t_trc_v[0] = t_trc_v[1] = t_trc_v[2] = 0;
    for (long& r : t_trc_rej) { r = 0; }
    if (!bound) { pe.Dfs(0, col, total); }
    static const bool s_trc = EnvOn("MTG_PAY_REFINE_TRACE");
    std::string trc_taps;
    if (s_trc)
    {
        for (const Permanent& p : pre.battlefield)
        { if (taps.count(p.card.m_number) != 0) { trc_taps += (trc_taps.empty() ? "" : ", ") + p.card.m_name.str(); } }
        trc_taps += " | float " + PoolText(pre.floating_mana, pre.floating_haste_c);
    }
    struct TrcOut { std::size_t T, nopt, nslot; const std::size_t& nexp; const ManaCost& c; int* rel; bool* f;
        const std::string& taps; const PayOption& out;
        ~TrcOut() { if (s_trc) { std::lock_guard<std::mutex> lk(g_print_mu);
            std::fprintf(stderr, "[refine-trc] T=%zu bill=%s v=%ld/%ld/%ld opts=%zu slots=%zu/%zu found=%d rel=%d rej=%ld/%ld/%ld/%ld/%ld/%ld/%ld taps=[%s] -> %s\n", T,
                         c.ToString().c_str(), t_trc_v[0], t_trc_v[1], t_trc_v[2], nopt, nexp, nslot, *f ? 1 : 0, *rel,
                         t_trc_rej[0], t_trc_rej[1], t_trc_rej[2], t_trc_rej[3], t_trc_rej[4], t_trc_rej[5], t_trc_rej[6],
                         taps.c_str(), *f ? TapsText(out).c_str() : "-"); } } };
    TrcOut _trc{ taps.size(), opts.size(), slots.size(), expanded, cost, &best_rel, &found, trc_taps, out };
    if (bound)
    {
        // THE RELEASE LAYERS. Layer L verifies the first pass's sets of exactly L taps (each smaller set's outcome
        // from its own layer), then the fed extensions and surplus supersets of the paying sets of layer L - 1 --
        // every candidate of release |taps| - L, each ranked at its place in the eager order. The first layer that
        // accepts a payment holds the most released one, so the search stops there instead of first enumerating
        // the larger sets (the face combinations of 8-10 Gates) that the eager DFS reaches first. Same choice as
        // the eager enumeration wherever either finishes; the cap now cuts the layers with the least release.
        const int T = static_cast<int>(taps.size());
        for (int L = 0; L <= T && !pe.capped; ++L)
        {
            if (found && T - L < best_rel) { break; }
            fed_next.clear(); sur_next.clear();
            pe.size_limit = L;
            pe.cur.clear();
            pe.Dfs(0, col, total);
            for (const PayEnum::Slot& sl : fed_slots)
            {
                if (pe.capped) { break; }
                if (pe.halt && !(sl.key < best_at)) { continue; }
                ++expanded; pe.FedStep(sl, fed_next);
            }
            for (const PayEnum::Slot& sl : sur_slots)
            {
                if (pe.capped) { break; }
                if (pe.halt && !(sl.key < best_at)) { continue; }
                ++expanded; pe.SurplusStep(sl);
            }
            fed_slots.swap(fed_next); sur_slots.swap(sur_next);
            if (fed_slots.empty() && sur_slots.empty() && L >= T) { break; }
        }
        t_refine_capped = pe.capped;
        return found;
    }
    const std::size_t first = opts.size();
    for (std::size_t i = 0; i < first; ++i) { consider(opts[i], { static_cast<int>(i), 2, 0 }); }
    for (const PayEnum::Slot& sl : slots)
    {
        const int reach = static_cast<int>(taps.size()) - static_cast<int>(sl.picks.size()) - 1;
        if (found && reach < best_rel) { continue; }
        ++expanded;
        pe.cur = sl.picks;
        const std::size_t from = opts.size();
        pe.ExtendSurplusNow();
        for (std::size_t j = from; j < opts.size(); ++j) { consider(opts[j], { static_cast<int>(sl.pos), 1, static_cast<int>(j - from) }); }
    }
    t_refine_capped = pe.capped;
    return found;
}

// THE REFINE IS A FUNCTION OF ITS BOARDS, so it is memoised. The search pays the same bill from the same board
// over and over (FiveColour seed 1110001: 432 of 903 refines were one Nicol Bolas payment, ~3,200 verified
// candidates each). Keyed on the engine's own mid-turn identity of the board before, plus every field a
// payment moves, read on BOTH boards -- the restricted pools, which that identity does not fold, among them --
// and on the bill, its context, the payer's own context (PayContextDigest: the line it pays in decides which
// floating units a float-only payment spends) and the useful-colour mask (BuildSources folds faces by it; the
// identity reads a library by size and front only). A plan-source mask (the oracle's own Realize) is not keyed: not memoised.
// MTG_PAY_REFINE_MEMO=0 turns it off; MTG_PAY_REFINE_MEMO_VERIFY=1 recomputes every hit and counts mismatches.
namespace
{
std::uint64_t RefineMix(std::uint64_t h, std::uint64_t v)
{
    h ^= v + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2);
    return h * 0xBF58476D1CE4E5B9ULL;
}
std::uint64_t PoolWord(const ManaPool& f)
{
    return (static_cast<std::uint64_t>(f.white & 0xFF) << 56) ^ (static_cast<std::uint64_t>(f.blue & 0xFF) << 48)
         ^ (static_cast<std::uint64_t>(f.black & 0xFF) << 40) ^ (static_cast<std::uint64_t>(f.red & 0xFF) << 32)
         ^ (static_cast<std::uint64_t>(f.green & 0xFF) << 24) ^ (static_cast<std::uint64_t>(f.colorless & 0xFF) << 16)
         ^ (static_cast<std::uint64_t>(f.wild & 0xFF) << 8) ^ static_cast<std::uint64_t>(f.snow_units & 0xFF);
}
std::uint64_t PayFieldsDigest(const GameState& s)
{
    std::uint64_t h = 0x51ED27A1ULL;
    h = RefineMix(h, s.battlefield.size());
    for (const Permanent& p : s.battlefield)
    {
        h = RefineMix(h, static_cast<std::uint32_t>(p.card.m_number));
        h = RefineMix(h, (p.tapped ? 1u : 0u) | (p.temp_haste ? 2u : 0u)
                         | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.controller_index)) << 2));
        h = RefineMix(h, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.charge_counters)) << 32)
                         | static_cast<std::uint32_t>(p.storage_counters));
    }
    const ManaPool* pools[3] = { &s.floating_mana, &s.floating_creature_mana, &s.floating_bigspell_mana };
    for (const ManaPool* f : pools)
    {
        h = RefineMix(h, PoolWord(*f));
        h = RefineMix(h, (static_cast<std::uint64_t>(f->wild_c & 0xFFFF) << 32) ^ (static_cast<std::uint64_t>(f->wild_phantom & 0xFFFF) << 16)
                         ^ static_cast<std::uint64_t>(f->wild_conv & 0xFFFF));
    }
    h = RefineMix(h, static_cast<std::uint32_t>(s.floating_haste_c));
    if (const std::uint64_t pw = PrepayWildTrueKey(s); pw != 0) { h = RefineMix(h, pw); }   // MTG_PREPAY_WILD_TRUE
    for (const Player& pl : s.players)
    {
        h = RefineMix(h, static_cast<std::uint32_t>(pl.life));
        h = RefineMix(h, static_cast<std::uint32_t>(pl.energy_counters));
        h = RefineMix(h, pl.graveyard.size());
    }
    h = RefineMix(h, s.opponent_lost_life_this_turn ? 1u : 0u);
    h = RefineMix(h, static_cast<std::uint32_t>(s.active_player_index));
    return h;
}
struct RefineKey
{
    std::uint64_t board = 0, pay_pre = 0, pay_post = 0, payer = 0;
    std::uint64_t bill = 0;
    int           ctx = 0;
    int           ntb_mode = 0;
    bool operator==(const RefineKey& o) const
    {
        return board == o.board && pay_pre == o.pay_pre && pay_post == o.pay_post && payer == o.payer && ctx == o.ctx
            && bill == o.bill && ntb_mode == o.ntb_mode;
    }
};
struct RefineKeyHash
{
    std::size_t operator()(const RefineKey& k) const
    {
        return static_cast<std::size_t>(k.board ^ (k.pay_pre * 0x9E3779B97F4A7C15ULL) ^ (k.pay_post * 0xC2B2AE3D27D4EB4FULL)
                                        ^ (k.payer * 0x165667B19E3779F9ULL) ^ (k.bill * 0x27D4EB2F165667C5ULL)
                                        ^ (static_cast<std::uint64_t>(k.ntb_mode) * 0x94D049BB133111EBULL));
    }
};
struct RefineMemoEntry { bool found = false; PayOption opt; };
thread_local std::unordered_map<RefineKey, RefineMemoEntry, RefineKeyHash> t_refine_memo;
std::atomic<long long> g_rmemo_hit{0}, g_rmemo_miss{0}, g_rmemo_bad{0};
struct RefineMemoReport
{
    ~RefineMemoReport()
    {
        static const bool s_on = EnvOn("MTG_PAY_REFINE_STATS");
        if (!s_on) { return; }
        std::fprintf(stderr, "=== PAY REFINE MEMO: hits=%lld misses=%lld verify_mismatch=%lld wild_out=%lld ===\n",
                     g_rmemo_hit.load(), g_rmemo_miss.load(), g_rmemo_bad.load(), g_refine_wild_out.load());
    }
} g_refine_memo_report;
bool SameOption(bool fa, const PayOption& a, bool fb, const PayOption& b)
{
    if (fa != fb) { return false; }
    if (!fa) { return true; }
    return TapsText(a) == TapsText(b) && a.creature_route == b.creature_route && a.stash == b.stash
        && a.stash_haste == b.stash_haste;
}
} // namespace

// Per game (TurnSolver::ClearPerGameCaches): the refine memo is pure, but a memo that outlives the game makes
// how often RefinePaymentImpl runs -- and so the payments it counts (workctr::kPay), which the priced budget and
// the priced ceiling read -- depend on which games shared the worker thread (2026-11-04).
void ClearRefineMemoPerGame() { t_refine_memo.clear(); }
// The observer's isolation (TurnSolver::ObserverIsolationScope): the oracle's applies pay through the same refine, so
// without the swap a later play refine was served the oracle's entry and skipped the payments it counts (kPay).
void RefineMemoObserverSwap(bool restore)
{
    static thread_local std::unordered_map<RefineKey, RefineMemoEntry, RefineKeyHash> s_stash;
    std::swap(t_refine_memo, s_stash);
    if (restore) { s_stash.clear(); }
}

// RefinePaymentImpl under MTG_PAY_REFINE_BOUND_VERIFY (see there).
static bool RefineImplChecked(const GameState& pre, const GameState& post, const ManaCost& cost, bool for_creature,
                              bool creature_ability, int useful, bool no_trade, PayOption& out)
{
    const bool found = RefinePaymentImpl(pre, post, cost, for_creature, creature_ability, useful, no_trade, out);
    if (found && t_ntb_eligible)
    {
        const int mode = t_ntb_life_guard ? 1 : 0;
        (t_ntb_life_only ? g_ntb_diag_life_only[mode] : g_ntb_diag_other[mode]).fetch_add(1, std::memory_order_relaxed);
        const long long index = g_ntb_found.fetch_add(1, std::memory_order_relaxed);
        if (index < 20)
        {
            std::lock_guard<std::mutex> lk(g_print_mu);
            std::fprintf(stderr, "[pay-refine-notrade] COUNTEREXAMPLE turn=%d bill=%s life=%d->%d energy=%d->%d taps=%s life_only=%d life_guard=%d\n",
                         pre.turn_number, cost.ToString().c_str(), pre.players[pre.active_player_index].life,
                         post.players[pre.active_player_index].life, pre.players[pre.active_player_index].energy_counters,
                         post.players[pre.active_player_index].energy_counters, TapsText(out).c_str(),
                         t_ntb_life_only ? 1 : 0, mode);
        }
    }
    static const bool s_verify = EnvOn("MTG_PAY_REFINE_BOUND_VERIFY");
    if (!s_verify || t_refine_eager_fed) { return found; }
    const bool cap1 = t_refine_capped;
    PayOption o2;
    t_refine_eager_fed = true;
    const bool f2 = RefinePaymentImpl(pre, post, cost, for_creature, creature_ability, useful, no_trade, o2);
    t_refine_eager_fed = false;
    const bool capped = cap1 || t_refine_capped;
    g_rbound_cmp.fetch_add(1, std::memory_order_relaxed);
    if (capped) { g_rbound_capped.fetch_add(1, std::memory_order_relaxed); }
    if (!SameOption(found, out, f2, o2))
    {
        g_rbound_bad.fetch_add(1, std::memory_order_relaxed);
        if (capped) { g_rbound_bad_capped.fetch_add(1, std::memory_order_relaxed); }
        std::lock_guard<std::mutex> lk(g_print_mu);
        std::fprintf(stderr, "[pay-refine-bound] MISMATCH%s bill %s: bound %s, eager %s\n", capped ? " (capped)" : "",
                     cost.ToString().c_str(), found ? TapsText(out).c_str() : "-", f2 ? TapsText(o2).c_str() : "-");
    }
    return found;
}

bool RefinePayment(const GameState& pre, const GameState& post, const ManaCost& cost, bool for_creature,
                   bool creature_ability, PayOption& out)
{
    OppKeyScope engine_tables(0);   // the engine's payer: its tables never key the opponent's life (t_opp_keyed)
    static const bool s_verify = EnvOn("MTG_PAY_REFINE_MEMO_VERIFY");
    // (The masked board the refine builds its table on differs from `pre` only in tapped flags: one useful-colour mask.)
    const int useful = UsefulColorMask(pre, cost);
    const bool no_trade = RefineNoTrade(pre);
    if (!PayRefineMemoOn() || t_plan_srcs != nullptr || pre.casting_library_mask != 0)
    { return RefineImplChecked(pre, post, cost, for_creature, creature_ability, useful, no_trade, out); }
    RefineKey k;
    k.ntb_mode = (NotradeBoundOn() ? 1 : 0) | (NotradeBoundDiagOn() ? 2 : 0);
    if (k.ntb_mode != 0 && !NotradeLifeGuardOn()) { k.ntb_mode |= 4; }
    // Blood Sun's mana sources are lands whose payment behavior is determined by the ordered
    // battlefield, float, life/energy, bill and payer context already folded below. Its library,
    // hand order and unrelated turn history need not split a payment memo entry. The provider gate
    // keeps every other deck on the full mid-turn key; memo-verify recomputes every compact hit.
    static const bool s_bloodsun_compact = EnvOn("MTG_BLOODSUN_PAY_REFINE_BOARDKEY", true)
                                    && !EnvOn("MTG_LEGACY_BLOODSUN_PAY_REFINE_BOARDKEY"); // DEFAULT ON; legacy off
    const bool compact = s_bloodsun_compact && pre.active_player_index == 0
        && std::strcmp(ResolveProvider(pre).Name(), "BloodSun") == 0;
    k.board    = compact ? 0xB100D5F00D5A11ull : TurnSolver::MidTurnStateKeyOfPayment(pre);
    k.pay_pre  = PayFieldsDigest(pre);
    k.pay_post = PayFieldsDigest(post);
    k.payer    = PayContextDigest();
    k.bill     = ManaCostDigest(cost);
    k.ctx      = (for_creature ? 1 : 0) | (creature_ability ? 2 : 0) | (PayingCreatureAbility() ? 4 : 0)
               | (useful << 3) | (no_trade ? (1 << 12) : 0) | (RefineVictimSpentOn() ? (1 << 13) : 0);
    // The paid-untapper cover (a deck constant) narrows the no-trade rule, so it is part of the answer's context.
    if (no_trade && RefineUntapCover(pre) != 0) { k.bill ^= 0x0C0E'7A9D'0000'0000ULL | RefineUntapCover(pre); }
    // The {C} fold (MTG_PAY_REFINE_C_FOLD) changes the answer, and ctx's high bits are the subtype sources' below.
    if (!pre.deck_spends_c_pip && PayRefineCFoldOn()) { k.bill ^= 0xC0F0'1D5D'0000'0001ULL; }
    // The PAYING identity, where a SUBTYPE source reads it (Giada / Smokebraider: the spell's subtype, the ability
    // source's): the same bill on the same board is a different table for an Elemental and for a Metallic Mimic. One
    // bit per such source on the board (or holding the reserve), so every other board keeps its key.
    {
        int bit = 14;
        auto add = [&](const CardParams& q)
        {
            if (bit < 30 && RestrictedManaUsable(q, for_creature, 1)) { k.ctx |= 1 << bit; }
            ++bit;
        };
        for (const Permanent& p : pre.battlefield)
        {
            if (p.controller_index != pre.active_player_index || p.tapped || p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d != nullptr && ((d->params.creature_mana_only && !d->params.mana_only_subtype.empty())
                                 || (BigSpellOnlySource(d->params) && OracleBigSpellOn())))   // Troyan: the spell's MV
            { add(d->params); }
            // A TYPED Cavern (colored_creature_chosen_type, a stored chosen type): its colours pay a creature spell of
            // that type only, so the same bill is a different table for a Cleric and for Heliod (a God).
            if (d != nullptr && for_creature && p.chosen_subtype_id != SubtypeRegistry::kNone
                && d->params.colored_creature_chosen_type)
            {
                if (bit < 30 && CcoChosenTypeOk(*d, &p)) { k.ctx |= 1 << bit; }
                ++bit;
            }
        }
        if (pre.floating_bigspell_pp != nullptr && pre.floating_bigspell_mana.Total() > 0)
        { add(*pre.floating_bigspell_pp); }
    }
    auto it = t_refine_memo.find(k);
    if (it != t_refine_memo.end())
    {
        g_rmemo_hit.fetch_add(1, std::memory_order_relaxed);
        if (s_verify)
        {
            PayOption o2;
            const bool f2 = RefineImplChecked(pre, post, cost, for_creature, creature_ability, useful, no_trade, o2);
            if (!SameOption(it->second.found, it->second.opt, f2, o2))
            {
                g_rmemo_bad.fetch_add(1, std::memory_order_relaxed);
                std::lock_guard<std::mutex> lk(g_print_mu);
                std::fprintf(stderr, "[pay-refine-memo] MISMATCH bill %s: memo %s, fresh %s\n", cost.ToString().c_str(),
                             it->second.found ? TapsText(it->second.opt).c_str() : "-", f2 ? TapsText(o2).c_str() : "-");
            }
        }
        if (it->second.found) { out = it->second.opt; }
        return it->second.found;
    }
    g_rmemo_miss.fetch_add(1, std::memory_order_relaxed);
    RefineMemoEntry e;
    e.found = RefineImplChecked(pre, post, cost, for_creature, creature_ability, useful, no_trade, e.opt);
    if (e.found) { out = e.opt; }
    const bool found = e.found;
    // Not inside a MUTED recompute (workctr::StoresAllowed): it stands in for a plan-cache hit that never ran, and an
    // entry it left would let a later refine skip the payments it counts -- the priced meter (and through the priced
    // ceiling, the units) then followed plan-pool residency. Hinata regression d5 s3003 gi27, 2026-11-11.
    if (!workctr::StoresAllowedAt(workctr::kRefRefine)) { return found; }
    // Keeping exact results across the long Blood Sun bottoming search avoids
    // repeating refinements after the old 8K clear. The legacy hatch restores
    // that capacity; the numeric override is for measured capacity screens.
    static const int s_refine_memo_cap = [] {
        if (EnvOn("MTG_LEGACY_PAY_REFINE_MEMO_CAP")) { return 8192; }   // DEFAULT OFF; restores old cap
        return std::max(8192, EnvInt("MTG_PAY_REFINE_MEMO_CAP", 262144));   // DEFAULT 262144
    }();
    if (t_refine_memo.size() >= static_cast<std::size_t>(s_refine_memo_cap)) { t_refine_memo.clear(); }
    t_refine_memo.emplace(std::move(k), std::move(e));
    return found;
}

namespace
{
// THE ORACLE'S BOARD MEMORY BUDGET (Maze's End mana-clean, 2026-11-19). Realize keeps a whole GameState per
// outcome and per frontier, and under the 400,000-apply retry one plan's search can hold hundreds of thousands of
// them: Maze's End seed 30000000 T6 {Heap Gate + Sylvan Scrying + Burgeoning + Manabond} held 97,402 outcomes and
// 99,839 frontier boards (~21 KB each, ~4 GB) on one thread, and a later plan took that single game past 8 GB; at
// 32 workers the gate's oracle arm passed the 40 GB RSS cap in 25 s. The apply ceiling and the priced decision
// budget bound TIME, not memory. So every board the oracle holds in a Realize -- its outcomes, its frontiers, the
// capped pass's saved cursor -- is counted per thread (BoardAcct: an estimate from the board's contents, so the
// count and every verdict are a function of the game alone, on every machine and at every thread count), and a
// Realize that finds the thread's total past MTG_MANA_ORACLE_BOARD_MB stops as CAPPED, named as the memory
// budget, exactly as the apply ceiling stops it; its escalation is skipped (the same boards would stop it again).
// Default 768 MB per thread: 32 workers x 768 MB (24 GB) stays under a 40 GB cap beside the engine's own ~5 GB.
// Measured 2026-11-19: Maze's End gi 0-199, 32 threads, MTG_RSS_CAP_GB=40, oracle 2 -- all 200 games finished,
// peak RSS 27.4 GB (560 searches stopped by this budget); a single game holding one capped search peaks at
// ~1.1-1.6 GB RSS (the estimate undercounts the heap by roughly a third). Lower it before raising the worker count.
// 0 = unbounded. Checker-only: play never reads it.
thread_local long long t_board_live = 0;   // bytes of oracle boards alive on this thread (BoardAcct)
long long BoardBudgetBytes()
{
    static const long long v = static_cast<long long>(std::max(0, EnvInt("MTG_MANA_ORACLE_BOARD_MB", 768))) << 20;
    return v;
}
inline bool BoardsOut() { return BoardBudgetBytes() > 0 && t_board_live >= BoardBudgetBytes(); }
// A held board's footprint, estimated from its contents (deterministic; within a few % of RSS on Maze's End).
long long BoardBytes(const GameState& s)
{
    long long b = static_cast<long long>(sizeof(GameState) + s.battlefield.size() * sizeof(Permanent)
                                         + (s.exile.size() + s.stack.size()) * sizeof(Card)
                                         + s.delayed_death_nodes.capacity() * sizeof(DelayedDeathNode));
    for (const Player& pl : s.players)
    { b += static_cast<long long>((pl.hand.size() + pl.library.size() + pl.graveyard.size()) * sizeof(Card)); }
    return b;
}
long long ScriptBytes(const std::vector<PayOption>& sc)
{
    long long b = static_cast<long long>(sc.size() * sizeof(PayOption));
    for (const PayOption& o : sc) { b += static_cast<long long>(o.taps.size() * sizeof(TurnSolver::PreTap)); }
    return b;
}
// One holder's share of t_board_live: added when set, carried by a move, added again by a copy, given back at death.
struct BoardAcct
{
    long long n = 0;
    BoardAcct() = default;
    BoardAcct(const BoardAcct& o) : n(o.n) { t_board_live += n; }
    BoardAcct(BoardAcct&& o) noexcept : n(o.n) { o.n = 0; }
    BoardAcct& operator=(const BoardAcct& o) { if (this != &o) { Set(o.n); } return *this; }
    BoardAcct& operator=(BoardAcct&& o) noexcept { if (this != &o) { t_board_live -= n; n = o.n; o.n = 0; } return *this; }
    ~BoardAcct() { t_board_live -= n; }
    void Set(long long v) { t_board_live += v - n; n = v; }
};
// ONE HELD BOARD, SHARED BY EVERY OUTCOME THAT ENDS ON IT (2026-11-19; the BoardPool in Realize). Immutable once
// made; its footprint is counted against the board budget ONCE, however many outcomes hold it.
struct HeldBoard
{
    GameState     st;
    BoardAcct     acct;
    std::uint64_t hash = 0;   // boardid::BoardHash(st)
};
using BoardRef = std::shared_ptr<const HeldBoard>;
const GameState& EmptyBoard()
{
    static const GameState s;
    return s;
}
struct Outcome
{
    BoardRef                   board;       // the end board (shared: Realize's BoardPool); null once released
    BoardAcct                  acct;        // the script, counted against the board budget (the board counts itself)
    bool                       released = false;   // hit-only: the board was given back (a non-Clean outcome; see Realize)
    const GameState& St() const { return board != nullptr ? board->st : EmptyBoard(); }
    std::vector<std::string>   cast_drops;
    std::vector<std::string>   act_drops;
    std::multiset<std::string> left;        // hand cards the line used
    std::string                line;        // LineKey
    std::vector<PayOption>     script;
    std::vector<int>           pay_steps;   // Hook::pay_steps: the human-sequence step of each payment
    std::vector<int>           scaled_counted;   // Hook::scaled_counted
    std::vector<int>           top_free_casts; // Hook::top_free_casts, survives a later shuffle
    std::string                unscripted;  // a mana source the ENGINE tapped outside any payment
    std::vector<int>           sweep_taps;  // lands the end-of-main-1 sweep tapped (g_endm1_sweep_tap_sink)
    int                        presweep_life[2] = { 0, 0 };   // both life totals at its first tap
    int                        first_fail = -1;  // the first ENGINE step that failed (the census replay)
    // No drop reported: the engine-comparable sense (an optional payment with no option fails the same
    // way in the engine's own realisation, so such an outcome is still the engine's line).
    bool Full() const { return cast_drops.empty() && act_drops.empty(); }
    // ...AND no payment that had no option: the sense a CLAIM needs ("every action pays"), because an
    // unpayable step that is not a cast -- a suspend, an aura swap -- fails without a drop-sink entry.
    //
    // ...AND a line that leaves us alive. A realisation at 0 life is no line the engine could take: the
    // search skips every plan that kills the active player through its own on-cast triggers (TurnSolver
    // "A plan that kills the active player", CR 603.3 -- Eidolon's trigger resolves before the spell), so
    // "this order pays every action" about it claims a lost line that is a suicide. Burn seed 30017261
    // T5 (two Eidolons, life 8): Searing Blaze then Light Up the Stage is one Mountain short, and the
    // claimed order -- Light Up first, Blaze off the staged Mountain -- takes us 8 -> 4 -> 0.
    bool Clean() const
    {
        if (!Full()) { return false; }
        if (released) { return false; }   // only a non-Clean outcome's board is ever released
        const GameState& st = St();
        if (st.players[static_cast<std::size_t>(st.active_player_index)].life <= 0) { return false; }
        for (const PayOption& p : script) { if (p.fail) { return false; } }
        return true;
    }
};

struct Realization
{
    std::vector<Outcome>     outcomes;
    std::vector<std::string> unmodeled;
    bool                     capped = false;
    bool                     mem_capped = false;   // ...by the board budget (BoardsOut), not the apply ceiling
    int                      hit = -1;    // stop_at_full: the index of the outcome the search stopped at
};
// A caller's further test of a full outcome (Realize's `accept`): false = not this caller's hit, search on.
using OutcomeTest = std::function<bool(const Outcome&)>;

bool IsManaSourceNow(const GameState& s, const Permanent& p)
{
    const HumanPreTapOffer o = HumanPreTapOfferFor(s, p);
    return !o.free_faces.empty() || !o.fed_faces.empty() || o.why_not.find("may be spent only") != std::string::npos;
}

// The frontier prune (Realize): frontier i is dropped when a frontier j still kept, with the same key, covers it --
// Covers(res[j], res[i]) -- strictly, or equally and j comes first; frontiers are taken in index order. Exactly that
// pairwise rule, made cheap for a layer with thousands of frontiers on one key (LandfallElementals gi4793 T6 m1: a
// 6,524-plan menu, the string-table Covers ~37% of the oracle): only a key's own bucket is compared (no other j can
// prune i, so the buckets are independent), on dense integer rows over the bucket's resource names (a name a table
// lacks reads 0, as Get does; `strict` counts only a name the COVERING table holds, as Covers' second loop does), and
// a pair whose totals rule the cover out is skipped (a >= b on every resource implies sum a >= sum b).
std::vector<char> ParetoKeep(const std::vector<std::uint64_t>& keys, const std::vector<Res>& res)
{
    const std::size_t n = keys.size();
    std::vector<char> keep(n, 1);
    std::unordered_map<std::uint64_t, std::vector<std::size_t>> buckets;
    for (std::size_t i = 0; i < n; ++i) { buckets[keys[i]].push_back(i); }
    for (const auto& kv : buckets)
    {
        const std::vector<std::size_t>& b = kv.second;   // ascending indices
        const std::size_t g = b.size();
        if (g < 2) { continue; }
        std::map<std::string, std::size_t> col;
        for (std::size_t i : b) { for (const auto& r : res[i]) { col.emplace(r.first, 0); } }
        std::size_t w = 0;
        for (auto& c : col) { c.second = w++; }
        std::vector<int> val(g * w, 0);
        std::vector<char> has(g * w, 0);
        std::vector<long long> sum(g, 0);
        for (std::size_t x = 0; x < g; ++x)
        {
            for (const auto& r : res[b[x]])
            {
                const std::size_t c = col.find(r.first)->second;
                val[x * w + c] = r.second;
                has[x * w + c] = 1;
                sum[x] += r.second;
            }
        }
        for (std::size_t x = 0; x < g; ++x)
        {
            const int* vi = &val[x * w];
            for (std::size_t y = 0; y < g && keep[b[x]]; ++y)
            {
                if (y == x || !keep[b[y]] || sum[y] < sum[x]) { continue; }
                const int* vj = &val[y * w];
                const char* hj = &has[y * w];
                bool covers = true, strict = false;
                for (std::size_t c = 0; c < w; ++c)
                {
                    if (vj[c] < vi[c]) { covers = false; break; }
                    if (hj[c] && vj[c] > vi[c]) { strict = true; }
                }
                if (covers && (strict || y < x)) { keep[b[x]] = 0; }
            }
        }
    }
    return keep;
}

struct FrontierRec
{
    std::vector<PayOption> script;
    GameState              st;
    BoardAcct              acct;          // st + script, counted against the board budget
    std::uint64_t          pkey = 0;      // the Pareto prune's key (FrontKey) and resources, taken at capture
    Res                    pres;
    bool                   pdrop = false; // pruned (online, as it arrived): st and script were given back
    ManaCost               cost;
    bool                   for_creature = false;
    std::size_t            index = 0;
    int                    tapahead = 0;
    bool                   lands_only = true;
    int                    tapchoice = 0;        // > 0: a NON-MANA TAP CHOICE frontier (Hook::f_tapchoice)
    int                    tc_kind = 0;
    std::vector<int>       tc_elig;
    bool                   creature_ability = false;
    bool                   has_spell = false;   // the spell the frontier payment is for (Hook::f_spell)
    Card                   spell;
    bool                   has_ability_src = false;   // the ability's source (Hook::f_ability_src)
    Card                   ability_src;
    int                    sac_victim = 0;      // Hook::f_sac_victim
    int                    sac_spare_source = 0;   // Hook::f_sac_spare_source
    int                    sac_spare_victim = 0;   // Hook::f_sac_spare_victim
    int                    self_tap_src = 0;       // Hook::f_self_tap_src
    std::uint64_t          cont_sig = 0;           // Hook::cont_sig at the frontier
    std::int32_t           dbl_combat_hold = 0; // temporarily held attacker during this payment
    ManaCost               line_unpaid;       // the apply scope has ended before enumeration
    bool                   line_opens_unseen = false;
    bool                   line_has_acts = false;
    bool                   batch = false;      // joint pre-cast float
    // The goal fold (Realize): every root mana source the unscripted-tap check reads is already tapped by this
    // frontier's own script, so no outcome below it can be unscripted that way.
    bool                   goal_cands_scripted = false;
};

// The frontier prune's key for one frontier (Realize): its core board and everything about the pending payment and
// the line around it that two frontiers must share before their resources are compared.
std::uint64_t FrontKey(const FrontierRec& f, bool line_context)
{
    std::uint64_t k = CoreKey(f.st, /*canonical=*/false) ^ (0x9e3779b97f4a7c15ULL * (f.index + 1))
            ^ std::hash<std::string>{}(f.cost.ToString() + (f.for_creature ? "c" : "n")
                                       + (f.creature_ability ? "a" : "s")
                                       + (f.batch ? "b" : "p")
                                       + "t" + std::to_string(f.tapahead)
                                       + (f.tapchoice > 0 ? "k" + std::to_string(f.tapchoice) + "/" + std::to_string(f.tc_kind) : "")
                                       + (f.has_spell ? "|" + f.spell.m_name.str() : "")
                                       + "v" + std::to_string(f.sac_victim)
                                       + (f.self_tap_src != 0 ? "h" + std::to_string(f.self_tap_src) : ""));
    // A failed payment can leave the same board as a successful but
    // effect-free activation. It still drops an action from the line,
    // and a later payment cannot repair that drop. Keep frontiers with
    // different failed steps apart before comparing their resources.
    std::uint64_t failures = 0;
    for (std::size_t step = 0; step < f.script.size(); ++step)
    {
        if (!f.script[step].fail) { continue; }
        failures = (failures ^ (step + 1)) * 0x100000001b3ULL;
    }
    if (failures != 0) { k ^= failures; }
    // A continuation can choose a different sacrifice victim even when its earlier
    // payments reach the same board and bill. That pending action lives in the
    // payment scope, not the board: keep its source/victim in the frontier key.
    if (f.sac_spare_source != 0 || f.sac_spare_victim != 0)
    {
        k ^= (static_cast<std::uint64_t>(static_cast<std::uint32_t>(f.sac_spare_source))
                    * 0x9E37'79B9'7F4A'7C15ULL)
                 ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(f.sac_spare_victim))
                    * 0xD1A5'AC51'B11D'AB1EULL);
    }
    // ...and the same for a breakpoint continuation's pending ACTIONS (Hook::cont_sig): the
    // continuation was solved on the board its breakpoint saw, which two payment histories
    // can leave different although the frontier boards agree. Keyed only when one was applied.
    if (f.cont_sig != 0)
    { k ^= f.cont_sig * 0xC2B2'AE3D'27D4'EB4FULL; }
    // The attacker is tapped only DURING a combat-step payment and released after it.
    // Do not let a permanently tapped creature with extra float prune that frontier.
    if (f.dbl_combat_hold != 0)
    {
        k ^= std::hash<std::string>{}("combat-hold#" + std::to_string(f.dbl_combat_hold));
    }
    // Identical boards with different remaining-line bills can spend the same
    // float differently. Keep those payment frontiers distinct.
    if (line_context)
    {
        k ^= std::hash<std::string>{}("line#" + f.line_unpaid.ToString()
            + (f.line_opens_unseen ? "u" : "k")
            + (f.line_has_acts ? "a" : "c"));
    }
    return k;
}
// ParetoKeep's pairwise rule for two frontiers of one key: y covers x when y >= x on every resource either table
// names (a name a table lacks reads 0), strictly when y is larger on a name y's table holds.
// One MERGE WALK over the two (sorted) tables: the same answer as a lookup per name, without the log-n string
// compares a lookup costs (Maze's End gate 2026-11-20: g30 T6's capped decision spent ~75% of its wall in this
// rule's map lookups, unpriced).
bool ParetoCovers(const Res& y, const Res& x, bool& strict)
{
    strict = false;
    auto yi = y.begin();
    auto xi = x.begin();
    while (yi != y.end() || xi != x.end())
    {
        if (xi == x.end() || (yi != y.end() && yi->first < xi->first))
        {   // a name only y holds: x reads 0
            if (yi->second < 0) { return false; }
            if (yi->second > 0) { strict = true; }
            ++yi;
        }
        else if (yi == y.end() || xi->first < yi->first)
        {   // a name only x holds: y reads 0
            if (xi->second > 0) { return false; }
            ++xi;
        }
        else
        {
            if (yi->second < xi->second) { return false; }
            if (yi->second > xi->second) { strict = true; }
            ++yi;
            ++xi;
        }
    }
    return true;
}
// THE PARETO SCREEN: two necessary conditions of ParetoCovers(y, x), cheap enough to test before it. If y covers x
// then sum(y) >= sum(x) (strictly, when the cover is strict), and every name x holds a POSITIVE amount of, y holds a
// positive amount of too -- so x's positive-name mask (one hashed bit per name) is a subset of y's. A pair failing
// either is not a cover, so the online prune keeps and drops exactly the frontiers it did without the screen.
//
// THE FAST FORM (MTG_ORACLE_PARETO_FAST, DEFAULT ON; =0 the string-map walk). Blood Sun seed 30000005 T5 m1: 933,526
// frontiers and not one pruned, so every admission compared the newcomer with its whole key bucket, twice; perf put
// 75% of the decision's 349 s in that loop (ParetoCovers' std::map walk: string memcmp and tree increments), none of it
// priced. The fast form keeps, per frontier, (1) its table as a vector of (name id, amount) sorted by id -- ids are
// interned per thread, so every table of the walk is sorted by the same total order and the merge walk below gives
// ParetoCovers' answer name for name -- and (2) eight GROUP SUMS (names hashed into eight groups): y >= x on every
// name implies y's sum over any group of names >= x's, so a pair failing a group is no cover, the screen's argument
// again. Exact by construction; MTG_ORACLE_PARETO_FAST_CHECK=1 also runs the map walk on every pair and reports a
// [pareto-fast] MISMATCH.
struct ParetoSig
{
    long long     sum = 0;
    std::uint64_t pos = 0;
    bool          set = false;
    long long     grp[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    std::vector<std::pair<std::uint32_t, int>> cv;   // the fast form's table (filled only with it on)
};
bool ParetoFastOn() { static const bool v = EnvOn("MTG_ORACLE_PARETO_FAST", true); return v; }
bool ParetoFastCheckOn() { static const bool v = EnvOn("MTG_ORACLE_PARETO_FAST_CHECK"); return v; }
std::atomic<long long> g_pf_checked{0}, g_pf_bad{0};
struct ParetoFastReport
{
    ~ParetoFastReport()
    {
        if (!ParetoFastCheckOn()) { return; }
        std::fprintf(stderr, "=== MANA ORACLE pareto fast check: checked=%lld mismatch=%lld ===\n", g_pf_checked.load(), g_pf_bad.load());
    }
} g_pareto_fast_report;
thread_local std::unordered_map<std::string, std::uint32_t> t_res_ids;   // the fast form's name ids (per thread)
ParetoSig ParetoSigOf(const Res& r, bool fast = false)
{
    ParetoSig g;
    g.set = true;
    if (fast) { g.cv.reserve(r.size()); }
    for (const auto& kv : r)
    {
        g.sum += kv.second;
        const std::size_t h = std::hash<std::string>{}(kv.first);
        if (kv.second > 0) { g.pos |= 1ULL << (h & 63U); }
        if (fast)
        {
            g.grp[(h >> 6) & 7U] += kv.second;
            const auto ins = t_res_ids.emplace(kv.first, static_cast<std::uint32_t>(t_res_ids.size()));
            g.cv.emplace_back(ins.first->second, kv.second);
        }
    }
    if (fast) { std::sort(g.cv.begin(), g.cv.end()); }
    return g;
}
bool ParetoSigMayCover(const ParetoSig& y, const ParetoSig& x, bool need_strict)
{
    if (need_strict ? y.sum <= x.sum : y.sum < x.sum) { return false; }
    return (x.pos & ~y.pos) == 0;
}
// ParetoCovers on the fast form (the same merge walk over interned ids).
bool ParetoCoversFast(const ParetoSig& y, const ParetoSig& x, bool& strict)
{
    for (int k = 0; k < 8; ++k) { if (y.grp[k] < x.grp[k]) { strict = false; return false; } }
    strict = false;
    auto yi = y.cv.begin();
    auto xi = x.cv.begin();
    while (yi != y.cv.end() || xi != x.cv.end())
    {
        if (xi == x.cv.end() || (yi != y.cv.end() && yi->first < xi->first))
        {
            if (yi->second < 0) { return false; }
            if (yi->second > 0) { strict = true; }
            ++yi;
        }
        else if (yi == y.cv.end() || xi->first < yi->first)
        {
            if (xi->second > 0) { return false; }
            ++xi;
        }
        else
        {
            if (yi->second < xi->second) { return false; }
            if (yi->second > xi->second) { strict = true; }
            ++yi;
            ++xi;
        }
    }
    return true;
}
bool OrderFoldCheck();

// Where a realisation's next layer was first cut by the apply ceiling, and what the capped pass had there, so a
// retry under a larger ceiling continues instead of starting over (Realize's `cursor`, lever (b)).
struct RealizeCut
{
    bool        set = false;
    std::size_t i = 0;   // the kept frontier the cut fell in (or before)
    std::size_t k = 0;   // the layer's script count before that frontier's options
    std::size_t u = 0;   // r.unmodeled's size before that frontier was enumerated
};
struct RealizeCursor
{
    bool                                valid = false;
    RealizeCut                          cut;
    int                                 nodes_build = 0;   // applies made when the cut layer was built
    std::vector<FrontierRec>            fronts_build;      // that layer's frontiers, and which the prune kept
    std::vector<char>                   keep;
    std::vector<std::vector<PayOption>> prefix;            // its scripts before the cut frontier
    std::size_t                         cut_size = 0;      // its script count as cut (all applied)
    std::size_t                         u_apply = 0;       // r.unmodeled's size before they were applied
    std::vector<FrontierRec>            fronts_next;       // the frontier boards those applies reached
    int                                 nodes_after = 0;
    Realization                         r;                 // the outcomes and notes at the end of the capped pass
};

// SHARED OUTCOME BOARDS (exact; 2026-11-19, docs/design/mana-oracle-board-memory-2026-11-19.md section 8). A
// capped Realize holds tens of thousands of outcomes over a few hundred distinct end boards (Maze's End: 34,083
// outcomes, 346 distinct core boards): the payment scripts differ, the boards they end on mostly do not. Each
// distinct board is held ONCE, in a per-Realize pool keyed by boardid::BoardHash with the COMPLETE equality
// boardid::BoardsEqual deciding (never a key: CoreKey ignores the graveyard, exile and more), and every outcome
// ending on it points at it. The board budget counts it once (HeldBoard::acct), so the budget meters the
// boards actually held. Boards are immutable once pooled (const), and an outcome's board is the one its own apply
// produced up to the equality, which compares every member -- so every reader sees exactly what it saw before.
// MTG_ORACLE_BOARD_SHARE=0 holds every board apart (the old memory shape; the identity A/B).
// MTG_ORACLE_BOARD_SHARE_CHECK=1 checks every share against the unshared board it replaces with an independent
// fingerprint (core keys, resources, board text, every zone in order, life, floating mana), and every new board
// against the whole pool (an equal board in another bucket would mean the hash is inconsistent); it aborts on
// either, and counts the checks in the summary line.
bool BoardShareOn()
{
    static const bool v = EnvOn("MTG_ORACLE_BOARD_SHARE", true);
    return v;
}
bool BoardShareCheck()
{
    static const bool v = EnvOn("MTG_ORACLE_BOARD_SHARE_CHECK");
    return v;
}
std::string BoardFingerprint(const GameState& s)
{
    std::string f = std::to_string(CoreKey(s, false)) + "/" + std::to_string(CoreKey(s, true)) + "|" + BoardText(s)
                  + "|" + PoolText(s.floating_mana, 0) + "|t" + std::to_string(s.turn_number) + "a"
                  + std::to_string(s.active_player_index) + "c" + std::to_string(s.spells_cast_this_turn) + "|";
    for (const auto& kv : Resources(s, true)) { f += kv.first + "=" + std::to_string(kv.second) + ";"; }
    auto zone = [&f](const char* tag, const std::vector<Card>& z)
    { f += tag; for (const Card& c : z) { f += std::to_string(c.m_number) + c.m_name.str() + ","; } };
    for (const Player& pl : s.players)
    {
        f += "|L" + std::to_string(pl.life) + "E" + std::to_string(pl.energy_counters)
           + "P" + std::to_string(pl.lands_played_this_turn);
        zone("H", pl.hand);
        zone("G", pl.graveyard);
        f += "Y";
        for (std::size_t i = 0; i < pl.library.size(); ++i) { f += std::to_string(pl.library.RawAt(i).m_number) + ","; }
    }
    zone("|X", s.exile);
    f += "|S" + std::to_string(s.stack.size());
    for (const Permanent& p : s.battlefield)
    {
        f += "|" + std::to_string(p.card.m_number) + (p.tapped ? "T" : "") + "c" + std::to_string(p.controller_index)
           + "k" + p.counters.KeyFragment();
    }
    return f;
}
struct BoardPool
{
    std::unordered_map<std::uint64_t, std::vector<BoardRef>> by_hash;
    // A board already held (a resumed pass's outcomes): later equal boards share it.
    void Adopt(const BoardRef& b)
    {
        if (b == nullptr || !BoardShareOn()) { return; }
        std::vector<BoardRef>& v = by_hash[b->hash];
        for (const BoardRef& x : v) { if (x == b) { return; } }
        v.push_back(b);
    }
    // The board an outcome holds: the pooled board equal to its own fresh one, or the fresh one, now pooled and
    // counted. (The fresh board is never moved from, so a holder the caller's test may have kept stays valid.)
    BoardRef Intern(std::shared_ptr<HeldBoard> fresh)
    {
        const GameState& st = fresh->st;
        if (!BoardShareOn())
        {
            fresh->acct.Set(BoardBytes(st));
            return fresh;
        }
        const std::uint64_t h = boardid::BoardHash(st);
        std::vector<BoardRef>& v = by_hash[h];
        for (const BoardRef& x : v)
        {
            if (!boardid::BoardsEqual(x->st, st)) { continue; }
            if (BoardShareCheck())
            {
                g_board_share_checks.fetch_add(1, std::memory_order_relaxed);
                if (BoardFingerprint(x->st) != BoardFingerprint(st))
                {
                    std::fprintf(stderr, "[mana-oracle] BOARD-SHARE MISMATCH: equal boards fingerprint apart\n  pooled %s\n  "
                                 "unshared %s\n", BoardFingerprint(x->st).c_str(), BoardFingerprint(st).c_str());
                    std::abort();
                }
            }
            g_board_shared.fetch_add(1, std::memory_order_relaxed);
            return x;
        }
        if (BoardShareCheck())
        {
            g_board_share_checks.fetch_add(1, std::memory_order_relaxed);
            for (const auto& kv : by_hash)
            {
                if (kv.first == h) { continue; }
                for (const BoardRef& x : kv.second)
                {
                    if (boardid::BoardsEqual(x->st, st))
                    {
                        std::fprintf(stderr, "[mana-oracle] BOARD-SHARE MISMATCH: equal boards hash apart (%llu vs %llu)\n",
                                     static_cast<unsigned long long>(kv.first), static_cast<unsigned long long>(h));
                        std::abort();
                    }
                }
            }
        }
        fresh->hash = h;
        fresh->acct.Set(BoardBytes(st));
        g_board_pooled.fetch_add(1, std::memory_order_relaxed);
        v.push_back(fresh);
        return fresh;
    }
};

// ---- THE FRONTIER PAYMENT-TABLE MEMO (MTG_ORACLE_PAY_TABLE_MEMO, DEFAULT ON; =0 every frontier enumerates its own) --
// A frontier's option table (MinimalPayments) is a pure function of the frontier board, the bill and the payment
// context the frontier carries -- plus the oracle's own scopes around it (the plan's keyed-apart sources, the twin /
// Karoo keying, the opponent-life keying, the ENUM-GAP pass's no-sac-action route, the {C} cover fold) and `want`, the
// lazy stop. Within ONE decision every one of those is either a field of the frontier or one of those scopes; the
// engine's ambient state is the decision's own and does not move (the audit runs on copies, ObserverIsolationScope).
// So two frontiers that agree on all of it get the same table, and the second need not enumerate it again.
//
// WHERE IT REPEATS. A menu fans one plan over choices that are made AFTER the payment: Blood Sun's Ulamog, the
// Ceaseless Hunger is fanned over its cast trigger's two exile targets (Plan::cast_trigger_target_choice; identity-
// folded multisets of our own permanents in goldfish), so {City of Brass + Ulamog} sat on the menu 95 times. Every
// copy reaches the SAME first frontier -- {10} on the pre-cast board; the targets are chosen once the spell is cast --
// and enumerated the same {10} table, a 131,072-probe table on a 20-land Blood Sun board (seed 30000389 T4 m1: 181
// plans, 442,495 applies, 24 M verify payments and 24 M state keys, 156 priced s, almost all of it these copies). The
// realisations still differ where the copies differ (what the trigger exiles), so each copy keeps its own audit and
// verdict: only the table is shared, never an outcome.
//
// EXACT. A hit returns the options the table would have returned, in order, and appends the notes it would have
// appended (the BuildSources / StashChoices / "payment enumeration capped" notes, which Realize's verdicts read). The
// key holds the whole frontier board (complete equality, boardid::BoardsEqual), every field MinimalPayments or its
// scopes read, and `want` itself, so a lazy-stopped table is served only to a request with the same stop. What a hit
// does skip is the table's priced work (workctr kPay / kSimKey), which the decision budget reads -- so a decision that
// spent its budget on copies can now reach plans it skipped (CAPPED-DECISION -> a verdict). Play is untouched: the
// oracle never feeds play, and the memo lives inside AuditDecision's isolation scope.
//
// BOUNDED. A table is kept only on its key's SECOND enumeration (a once-seen hash set), so a decision's thousands of
// one-off deep frontiers cost a 64-bit entry each, not a board; kept tables are capped at MTG_ORACLE_PAY_TABLE_MEMO_MB
// (default 256) per decision thread, past which nothing more is kept (a miss enumerates, as before). The memo is
// emptied when its decision ends, so what it holds is a function of the game alone.
// MTG_ORACLE_PAY_TABLE_MEMO_CHECK=1 (diagnostic): every hit is enumerated again and compared; a difference prints
// [pay-table-memo] MISMATCH and the fresh table is used.
struct PayTableCtx
{
    ManaCost         cost;
    bool             for_creature = false, creature_ability = false, batch = false, sac_fodder = false;
    bool             has_spell = false, has_ability_src = false;
    Card             spell, ability_src;
    int              sac_victim = 0, line_surplus = 0;
    std::size_t      want = 0;
    bool             line_context = false, line_opens_unseen = false, line_has_acts = false;
    ManaCost         line_unpaid;
    int              spare_source = 0, spare_victim = 0, self_tap_src = 0;
    std::int32_t     combat_hold = 0;
    std::vector<int> plan_srcs;
    bool             key_twin = false, key_karoo = false, no_sac_action = false, cover_c = false, gate_observe = false;
    int              opp_keyed = 0;
    bool operator==(const PayTableCtx&) const = default;
};
struct PayTableMemo
{
    struct Entry
    {
        GameState                st;
        PayTableCtx              ctx;
        std::vector<PayOption>   opts;
        std::vector<std::string> notes;
    };
    std::unordered_map<std::uint64_t, std::vector<Entry>> kept;
    std::unordered_set<std::uint64_t>                     once;
    long long                                             bytes = 0;
};
thread_local PayTableMemo* t_pay_table_memo = nullptr;
std::atomic<long long> g_ptm_lookups{0}, g_ptm_hits{0}, g_ptm_kept{0}, g_ptm_full{0}, g_ptm_checked{0}, g_ptm_bad{0};
bool PayTableMemoOn()
{
    static const bool v = EnvOn("MTG_ORACLE_PAY_TABLE_MEMO", true);
    return v;
}
long long PayTableMemoBudget()
{
    static const long long v = static_cast<long long>(std::max(0, EnvInt("MTG_ORACLE_PAY_TABLE_MEMO_MB", 256))) << 20;
    return v;
}
// AuditDecision's scope: the decision's memo (MTG_ORACLE_PAY_TABLE_MEMO). A nested decision audit never happens
// (AuditDecision returns under a hook), and AuditRoute's link audits run with no memo (PayTableMemoOff): a link is
// audited inside its route's frame (EquipRouteLinkFrame), a payment context the key does not hold.
struct PayTableMemoScope
{
    PayTableMemo  memo;
    PayTableMemo* saved;
    explicit PayTableMemoScope(bool on = PayTableMemoOn()) : saved(t_pay_table_memo) { t_pay_table_memo = on ? &memo : nullptr; }
    ~PayTableMemoScope() { t_pay_table_memo = saved; }
    PayTableMemoScope(const PayTableMemoScope&) = delete;
    PayTableMemoScope& operator=(const PayTableMemoScope&) = delete;
};
struct PayTableMemoOff
{
    PayTableMemo* saved;
    PayTableMemoOff() : saved(t_pay_table_memo) { t_pay_table_memo = nullptr; }
    ~PayTableMemoOff() { t_pay_table_memo = saved; }
    PayTableMemoOff(const PayTableMemoOff&) = delete;
    PayTableMemoOff& operator=(const PayTableMemoOff&) = delete;
};
std::uint64_t PayTableCtxHash(const PayTableCtx& c)
{
    std::uint64_t h = RefineMix(0x9A7Eull, std::hash<std::string>{}(c.cost.ToString() + "|" + c.line_unpaid.ToString()));
    h = RefineMix(h, (c.for_creature ? 1u : 0u) | (c.creature_ability ? 2u : 0u) | (c.batch ? 4u : 0u)
                     | (c.sac_fodder ? 8u : 0u) | (c.has_spell ? 16u : 0u) | (c.has_ability_src ? 32u : 0u)
                     | (c.line_context ? 64u : 0u) | (c.line_opens_unseen ? 128u : 0u) | (c.line_has_acts ? 256u : 0u)
                     | (c.key_twin ? 512u : 0u) | (c.key_karoo ? 1024u : 0u) | (c.no_sac_action ? 2048u : 0u)
                     | (c.cover_c ? 4096u : 0u) | (c.gate_observe ? 8192u : 0u));
    h = RefineMix(h, static_cast<std::uint64_t>(c.want));
    h = RefineMix(h, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.sac_victim)) << 32)
                     | static_cast<std::uint32_t>(c.line_surplus));
    h = RefineMix(h, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.spare_source)) << 32)
                     | static_cast<std::uint32_t>(c.spare_victim));
    h = RefineMix(h, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.self_tap_src)) << 32)
                     | static_cast<std::uint32_t>(c.combat_hold));
    h = RefineMix(h, static_cast<std::uint32_t>(c.opp_keyed));
    if (c.has_spell) { h = RefineMix(h, static_cast<std::uint32_t>(c.spell.m_number)); }
    if (c.has_ability_src) { h = RefineMix(h, static_cast<std::uint32_t>(c.ability_src.m_number)); }
    for (int n : c.plan_srcs) { h = RefineMix(h, static_cast<std::uint32_t>(n)); }
    return h;
}
bool SamePayOption(const PayOption& a, const PayOption& b)
{
    return TapsText(a) == TapsText(b) && a.creature_route == b.creature_route && a.stash == b.stash
        && a.stash_haste == b.stash_haste && a.fail == b.fail && a.engine == b.engine && a.batch_skip == b.batch_skip
        && a.storage_keep_extra == b.storage_keep_extra
        && a.what == b.what;
}
struct PayTableMemoReport
{
    ~PayTableMemoReport()
    {
        if (Level() <= 0 || g_ptm_lookups.load() == 0) { return; }
        std::fprintf(stderr, "=== MANA ORACLE pay-table memo: lookups=%lld hits=%lld kept=%lld budget_full=%lld checked=%lld "
                             "mismatch=%lld ===\n", g_ptm_lookups.load(), g_ptm_hits.load(), g_ptm_kept.load(),
                     g_ptm_full.load(), g_ptm_checked.load(), g_ptm_bad.load());
    }
} g_pay_table_memo_report;
struct LeftoverFoldReport
{
    ~LeftoverFoldReport()
    {
        if (Level() <= 0 || g_lf_tables.load() == 0) { return; }
        std::fprintf(stderr, "=== MANA ORACLE leftover fold: tables=%lld folded=%lld checked=%lld mismatch=%lld conflicts=%lld "
                             "spills=%lld ===\n", g_lf_tables.load(), g_lf_folded.load(), g_lf_checked.load(), g_lf_bad.load(),
                     g_lf_conflict.load(), g_lf_spill.load());
    }
} g_leftover_fold_report;

// Apply `plan` to a copy of `root` once per payment script, LAYERED by payment index: every script of
// length k is applied, the frontier boards they reach are Pareto-pruned (same core, dominated
// resources INCLUDING floating mana -> dropped; under goldfish monotonicity a board with every
// resource another has reaches everything that one reaches), and the survivors' minimal payments
// make layer k+1. `stop_at_full`: return at the first outcome that realises every action.
// The ROLLBACK CENSUS's two modes: `prefix` -- every script starts with these steps (k ENGINE steps: keep
// the engine's first k mana decisions, enumerate the rest); `all_engine` -- one apply whose every step is
// the engine's, i.e. the engine's own line replayed through the hook.
// `want` (with stop_at_full): stop only at a full outcome that used at least these hand cards.
// `accept` (with stop_at_full): ...and that this test passes (Realization::hit names the one it stopped at).
Realization Realize(const GameState& root, const TurnSolver::Plan& plan, bool pre, bool stop_at_full,
                    const std::vector<PayOption>& prefix = {}, bool all_engine = false,
                    const std::multiset<std::string>* want = nullptr, const OutcomeTest* accept = nullptr,
                    RealizeCursor* cursor = nullptr, bool hit_only = false)
{
    Realization r;
    struct FreshHoldScope   // OracleFreshHeld: live for an oracle check, released on a fresh-spend variant (d)
    {
        bool saved;
        explicit FreshHoldScope(bool on) : saved(t_fresh_hold_live) { t_fresh_hold_live = on; }
        ~FreshHoldScope() { t_fresh_hold_live = saved; }
    } _fresh_hold(!t_no_fodder && plan.freshmode_choice != 1);
    // MTG_MANA_ORACLE_MEM_TRACE=<n> (diagnostic, default 0 = off): print every Realize that kept >= n outcomes or
    // frontier boards in one layer -- outcomes, peak frontier / kept / script counts, how many outcome boards are
    // distinct, the boards the thread held (t_board_live) and the process RSS: the oracle's memory sizing data.
    static const int s_mem_trace = std::max(0, EnvInt("MTG_MANA_ORACLE_MEM_TRACE", 0));
    std::size_t peak_fronts = 0, peak_next = 0, peak_kept = 0, layers = 0;
    long long peak_live = 0;
    struct MemTrace
    {
        const Realization& r; const GameState& root; const TurnSolver::Plan& plan; bool pre, stop, hit_only;
        const std::size_t& pf; const std::size_t& pn; const std::size_t& pk; const std::size_t& nl; const long long& pl;
        ~MemTrace()
        {
            if (s_mem_trace <= 0) { return; }
            const std::size_t held = std::max(r.outcomes.size(), pf);
            if (held < static_cast<std::size_t>(s_mem_trace)) { return; }
            std::unordered_set<std::uint64_t> exact, canon;
            std::unordered_set<const HeldBoard*> held_boards;   // the boards actually held (BoardPool)
            std::size_t clean = 0, rel = 0;
            for (const Outcome& o : r.outcomes)
            {
                if (o.released) { ++rel; continue; }
                const GameState& st = o.St();
                exact.insert(CoreKey(st, false) ^ std::hash<std::string>{}(PoolText(st.floating_mana, 0))
                             ^ (static_cast<std::uint64_t>(st.players[st.active_player_index].life) << 40));
                canon.insert(CoreKey(st, true));
                held_boards.insert(o.board.get());
                clean += o.Clean() ? 1 : 0;
            }
            // WHY FINGERPRINT-EQUAL BOARDS ARE NOT EQUAL (diagnostic): for each pair of distinct held boards with one
            // BoardFingerprint, the first part found to differ (each part is overwritten from the representative in
            // turn, so the last bucket counts the members of GameState itself).
            {
                std::unordered_map<std::string, const GameState*> rep;
                std::map<std::string, long long> why;
                for (const HeldBoard* hb : held_boards)
                {
                    if (hb == nullptr) { continue; }
                    auto ins = rep.emplace(BoardFingerprint(hb->st), &hb->st);
                    if (ins.second) { continue; }
                    const GameState& a = *ins.first->second;
                    GameState b = hb->st;
                    auto nodef = [](std::vector<Permanent> v) { for (Permanent& p : v) { p.card.m_def = nullptr; } return v; };
                    if (b.battlefield != a.battlefield)
                    { ++why[nodef(b.battlefield) == nodef(a.battlefield) ? "battlefield(m_def only)" : "battlefield"]; continue; }
                    bool done = false;
                    for (std::size_t i = 0; i < b.players.size() && !done; ++i)
                    {
                        if (b.players[i] == a.players[i]) { continue; }
                        Player q = b.players[i];
                        q.hand = a.players[i].hand; q.library = a.players[i].library; q.graveyard = a.players[i].graveyard;
                        ++why[q == a.players[i] ? "player zones" : "player other"];
                        done = true;
                    }
                    if (done) { continue; }
                    if (b.stack != a.stack) { ++why["stack"]; continue; }
                    if (b.exile != a.exile) { ++why["exile"]; continue; }
                    ++why["other GameState member"];
                }
                std::string w;
                for (const auto& kv : why) { w += " " + kv.first + "=" + std::to_string(kv.second); }
                std::lock_guard<std::mutex> lk(g_print_mu);
                std::fprintf(stderr, "[mana-oracle] MEMWHY fingerprints=%zu held=%zu:%s\n", rep.size(), held_boards.size(),
                             w.c_str());
            }
            std::lock_guard<std::mutex> lk(g_print_mu);
            std::fprintf(stderr, "[mana-oracle] MEM %s plan={%s} stop=%d hit_only=%d cap=%d outcomes=%zu released=%zu "
                         "peak_fronts=%zu peak_kept=%zu peak_scripts=%zu layers=%zu distinct_core=%zu distinct_canon=%zu "
                         "held_boards=%zu clean=%zu capped=%d mem_capped=%d peak_live=%lldMB live_now=%lldMB rss=%lldMB\n",
                         Ctx(root, pre).c_str(), PlanText(plan).c_str(), stop ? 1 : 0, hit_only ? 1 : 0, NodeCap(),
                         r.outcomes.size(), rel, pf, pk, pn, nl, exact.size(), canon.size(), held_boards.size(), clean,
                         r.capped ? 1 : 0,
                         r.mem_capped ? 1 : 0, pl >> 20, t_board_live >> 20, membudget::CurrentRssBytes() / (1024 * 1024));
        }
    } _mem_trace{ r, root, plan, pre, stop_at_full, hit_only, peak_fronts, peak_next, peak_kept, layers, peak_live };
    // DEFAULT ON; =0 restores the old audit table for a focused A/B.
    static const bool s_line_context = EnvOn("MTG_ORACLE_LINE_CONTEXT", true);
    std::vector<std::vector<PayOption>> layer(1, prefix);
    int nodes = 0;
    // The goal fold applies to the complete side's own realisation only (AuditPlan sets t_goal_k around it).
    const KeyedMap* const goal_k = (stop_at_full || hit_only || !prefix.empty() || all_engine) ? nullptr : t_goal_k;
    struct GoalHide   // a realisation nested inside this one's applies is not the one the target belongs to
    {
        const KeyedMap* saved = t_goal_k;
        GoalHide() { t_goal_k = nullptr; }
        ~GoalHide() { t_goal_k = saved; }
    } _goal_hide;
    // MTG_ORACLE_FOLD_STATS (diagnostic): each script's parent frontier and whether a frontier on its path already had
    // fewer keyed copies of some card than the engine's end board (FsFails) -- the subtree a goal fold would skip.
    bool fs_track = FoldStatsOn() && t_fs_goal != nullptr;
    const KeyedMap fs_root_k = fs_track ? KeyedCards(root, nullptr) : KeyedMap{};
    std::vector<int>    fs_par(1, -1);   // aligned with `layer`; -1 = the root
    std::vector<char>   fs_bad(1, 0);
    std::vector<char>   fs_tbad(1, 0);   // ...by the name-blind TOTAL test alone
    std::vector<KeyedMap> fs_pk;           // the previous layer's frontiers' keyed counts
    // Battlefield permanents the plan itself uses (a {T}-cost activation, a sacrifice): an engine tap
    // of one of THOSE is the action, not an unscripted payment.
    std::set<int> plan_srcs;
    std::set<std::string> plan_names;
    bool has_karoo_in_hand = false;
    for (const Card& c : root.players[root.active_player_index].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && EffectiveLandDef(root, *d).params.etb_bounce_land) { has_karoo_in_hand = true; break; }   // Blood Sun
    }
    for (const Action& a : plan.actions)
    {
        if (a.sac_source_id != 0) { plan_srcs.insert(a.sac_source_id); }
        if (a.sac_victim_id != 0) { plan_srcs.insert(a.sac_victim_id); }
        // ...and an Aura's HOST (Wild Growth@13): it is not its twins' equal -- the engine pays the Aura with the
        // other copy and keeps the host up for the bonus (Bruna seed 30000319 gi319 T4, two Botanical Sanctums: the
        // fold let #13 stand for #12, and the engine's "#12 pays, #13 carries Wild Growth" was an ORACLE-GAP).
        if (a.enchant_target > 0 && OracleAuraHostApartOn()) { plan_srcs.insert(a.enchant_target); }
        // ...and a cast's pinned sacrifice (Fireblast's two Mountains, Walk the Aeons' buyback Islands).
        InsertCostPinSources(a, plan_srcs);
        if (a.kind != Action::Kind::CastFromHand) { plan_names.insert(a.card_name.str()); }
    }
    if (OracleAuraHostApartOn()) { plan_srcs.insert(t_line_aura_hosts.begin(), t_line_aura_hosts.end()); }
    // The apply audit's per-plan crack names (see t_plan_sac_audit).
    std::set<std::string> plan_sac_names;
    for (const Action& a : plan.actions)
    {
        if (a.kind != Action::Kind::SacForMana) { continue; }
        plan_sac_names.insert(a.card_name.str());
        for (const Permanent& p0 : root.battlefield)
        { if (p0.card.m_number == a.sac_source_id) { plan_sac_names.insert(p0.card.m_name.str()); } }
    }
    struct PlanSacScope
    {
        const std::set<std::string>* saved;
        explicit PlanSacScope(const std::set<std::string>* s) : saved(t_plan_sac_names)
        { if (t_plan_sac_audit && OraclePlanSacOnlyOn()) { t_plan_sac_names = s; } }
        ~PlanSacScope() { t_plan_sac_names = saved; }
    } _plan_sac_scope(&plan_sac_names);
    struct PlanSrcScope
    {
        const std::set<int>* saved;
        bool                 saved_twin;
        bool                 saved_karoo;
        PlanSrcScope(const std::set<int>* s, bool karoo)
            : saved(t_plan_srcs), saved_twin(t_key_twin_taps), saved_karoo(t_key_karoo_lands)
        { t_plan_srcs = s; t_key_twin_taps = true; t_key_karoo_lands = karoo; }
        ~PlanSrcScope() { t_plan_srcs = saved; t_key_twin_taps = saved_twin; t_key_karoo_lands = saved_karoo; }
    } _plan_src_scope(&plan_srcs, has_karoo_in_hand);   // + the continuation's twinned {T} sources (KeyedApart)
    const int act = root.active_player_index;
    // THE GOAL FOLD'S UNSCRIPTED GUARD: the root permanents the unscripted-tap check below reads (untapped, a mana
    // source now, not the plan's own) -- a frontier is folded only once its script has tapped every one of them.
    std::vector<int> goal_cands;
    if (goal_k != nullptr)
    {
        for (const Permanent& p0 : root.battlefield)
        {
            if (p0.controller_index != act || p0.tapped) { continue; }
            if (plan_srcs.count(p0.card.m_number) != 0 || plan_names.count(p0.card.m_name.str()) != 0) { continue; }
            if (IsManaSourceNow(root, p0)) { goal_cands.push_back(p0.card.m_number); }
        }
    }
    // THE CAPPED RETRY CONTINUES FROM THE CUT (lever (b) of docs/design/mana-oracle-memory-time.md, USER 2026-11-06).
    // Under a larger ceiling the scripts are applied in exactly the same order -- a layer's scripts are its kept
    // frontiers' options in order, and the ceiling only decides where that list is cut -- so a retry from scratch
    // first repeats every apply of the capped pass. With a `cursor`, the capped pass leaves what it had at the
    // cut (the kept frontiers of the layer it was building, where the cut fell, the scripts before it, the boards
    // the applied part of the next layer reached, the outcomes and notes so far), and the retry rebuilds that
    // layer from the cut under its own room and applies only the scripts past the ones already applied. The
    // notes are put back in the order a fresh run makes them (a later check reads the FIRST one), so the retry's
    // Realization is the from-scratch one; MTG_ORACLE_RESUME_CHECK=1 runs both and aborts on any difference.
    const bool may_save = cursor != nullptr && !cursor->valid && !stop_at_full;
    bool resume = cursor != nullptr && cursor->valid && !stop_at_full;
    bool pending_save = false;
    std::size_t start = 0;
    std::vector<FrontierRec> carried;   // a resumed layer's frontier boards its applied prefix already reached
    RealizeCut cut;
    BoardPool board_pool;   // the distinct outcome boards held (SHARED OUTCOME BOARDS, above)
    while (resume || !layer.empty())
    {
        std::vector<FrontierRec> fronts;
        std::vector<char> keep;
        std::vector<std::vector<PayOption>> next;
        std::size_t first_i = 0;
        std::vector<std::string> apply_notes;
        std::vector<KeyedMap> fs_fk;     // aligned with `fronts`
        std::vector<char>   fs_fbad, fs_ftbad;
        std::vector<int>    fs_npar;   // aligned with `next`
        std::vector<char>   fs_nbad, fs_ntbad;
        if (fs_track && (resume || start != 0 || fs_par.size() != layer.size())) { fs_track = false; ++t_fs_untracked; }
        if (resume)
        {
            r = std::move(cursor->r);
            r.capped = false;
            for (const Outcome& o : r.outcomes) { board_pool.Adopt(o.board); }
            apply_notes.assign(r.unmodeled.begin() + static_cast<std::ptrdiff_t>(cursor->u_apply), r.unmodeled.end());
            r.unmodeled.resize(cursor->cut.u);
            nodes   = cursor->nodes_build;
            fronts  = std::move(cursor->fronts_build);
            keep    = std::move(cursor->keep);
            next    = std::move(cursor->prefix);
            first_i = cursor->cut.i;
        }
        else
        {
            fronts = std::move(carried);
            carried.clear();
            // THE ONLINE PRUNE (memory, Maze's End 2026-11-19). ParetoKeep drops frontier i when a frontier j of the
            // same key covers it -- strictly, or equally with j first -- among the frontiers still kept, taken in
            // index order. Applied as each frontier arrives it keeps exactly that set: a newcomer prunes every kept
            // frontier it strictly covers (ParetoKeep lets any later frontier do so, kept or not), and is pruned
            // itself when a kept earlier one covers it (an earlier one pruned since was pruned by a frontier that
            // covers the newcomer too, strictly: covering is transitive). So a pruned board is given back as soon as
            // it is pruned, not after the whole layer has been held. A resumed layer's carried frontiers were
            // admitted the same way in the pass that reached them.
            // A key's kept frontiers, GROUPED BY THEIR SCREEN (THE PARETO SCREEN's sum and positive-name mask): the
            // admission tests the screen once per group and visits only the members of groups that pass it. It used to
            // test every kept frontier, twice per newcomer: Blood Sun seed 30000005 T5 m1 made 31.1 G such visits (933,526
            // frontiers, none pruned), most of the decision's 627 CPU s. Exact: a member of a group that fails the screen
            // fails it itself, and which frontiers are released, and whether the newcomer is covered, do not depend on
            // the order the members are visited in.
            struct LiveGrp { long long sum; std::uint64_t pos; std::vector<std::size_t> m; };
            struct LiveBucket { std::vector<LiveGrp> g; std::map<std::pair<long long, std::uint64_t>, std::size_t> at; };
            std::unordered_map<std::uint64_t, LiveBucket> live;
            auto live_add = [&](LiveBucket& b, std::size_t i, long long sum, std::uint64_t pos)
            {
                const auto ins = b.at.emplace(std::make_pair(sum, pos), b.g.size());
                if (ins.second) { b.g.push_back(LiveGrp{ sum, pos, {} }); }
                b.g[ins.first->second].m.push_back(i);
            };
            std::vector<ParetoSig> psig;   // per frontier index, filled on first use (THE PARETO SCREEN)
            const bool pf_fast = ParetoFastOn();
            // (A reference: psig grows only before an admission's first sig(), when a frontier has been added.)
            auto sig = [&](std::size_t i) -> const ParetoSig&
            {
                if (psig.size() < fronts.size()) { psig.resize(fronts.size()); }
                if (!psig[i].set) { psig[i] = ParetoSigOf(fronts[i].pres, pf_fast); }
                return psig[i];
            };
            // ParetoCovers(fronts[y].pres, fronts[x].pres) -- through the fast form when it is on.
            auto covers = [&](std::size_t y, std::size_t x, bool& strict) -> bool
            {
                if (!pf_fast) { return ParetoCovers(fronts[y].pres, fronts[x].pres, strict); }
                const bool c = ParetoCoversFast(sig(y), sig(x), strict);
                if (ParetoFastCheckOn())
                {
                    bool st2 = false;
                    const bool c2 = ParetoCovers(fronts[y].pres, fronts[x].pres, st2);
                    g_pf_checked.fetch_add(1, std::memory_order_relaxed);
                    if (c2 != c || (c && st2 != strict))
                    {
                        if (g_pf_bad.fetch_add(1, std::memory_order_relaxed) < 10)
                        { std::fprintf(stderr, "[pareto-fast] MISMATCH covers %d/%d strict %d/%d\n", c ? 1 : 0, c2 ? 1 : 0, strict ? 1 : 0, st2 ? 1 : 0); }
                    }
                }
                return c;
            };
            auto release = [&](std::size_t i)
            {
                FrontierRec& f = fronts[i];
                f.pdrop = true;
                f.st = GameState();
                std::vector<PayOption>().swap(f.script);
                f.acct.Set(0);
                g_front_released.fetch_add(1, std::memory_order_relaxed);
            };
            for (std::size_t i = 0; i < fronts.size(); ++i)
            {
                if (fronts[i].pdrop) { continue; }
                const ParetoSig& g = sig(i);
                live_add(live[fronts[i].pkey], i, g.sum, g.pos);
            }
            auto admit = [&](std::size_t i)
            {
                LiveBucket& b = live[fronts[i].pkey];
                bool strict = false;
                const ParetoSig& xs = sig(i);
                const long long xsum = xs.sum;
                const std::uint64_t xpos = xs.pos;
                // the newcomer strictly covers: ParetoSigMayCover(xs, sig(y), need_strict) per group
                for (LiveGrp& g : b.g)
                {
                    t_ph_pareto += 1;
                    if (!(xsum > g.sum && (g.pos & ~xpos) == 0)) { continue; }
                    t_ph_pareto += static_cast<long long>(g.m.size());
                    bool released = false;
                    for (std::size_t y : g.m)
                    { if (covers(i, y, strict) && strict) { release(y); released = true; } }
                    if (released)
                    { g.m.erase(std::remove_if(g.m.begin(), g.m.end(), [&](std::size_t y) { return fronts[y].pdrop; }), g.m.end()); }
                }
                // ...and is covered: ParetoSigMayCover(sig(y), xs, !need_strict) per group
                bool covered = false;
                for (const LiveGrp& g : b.g)
                {
                    t_ph_pareto += 1;
                    if (!(g.sum >= xsum && (xpos & ~g.pos) == 0)) { continue; }
                    t_ph_pareto += static_cast<long long>(g.m.size());
                    for (std::size_t y : g.m) { if (covers(y, i, strict)) { covered = true; break; } }
                    if (covered) { break; }
                }
                if (covered) { release(i); } else { live_add(b, i, xsum, xpos); }
                peak_live = std::max(peak_live, t_board_live);
            };
            for (std::size_t li = start; li < layer.size(); ++li)
            {
                std::vector<PayOption>& script = layer[li];
                if (nodes >= NodeCap() || DecisionOut() || BoardsOut())
                {
                    r.capped = true;
                    if (nodes < NodeCap() && !DecisionOut() && !r.mem_capped)
                    { r.mem_capped = true; g_mem_capped.fetch_add(1, std::memory_order_relaxed); }
                    break;
                }
                const KeyedMap* fs_parent_k = !fs_track ? nullptr : (fs_par[li] < 0 ? &fs_root_k : &fs_pk[static_cast<std::size_t>(fs_par[li])]);
                const bool fs_isbad = fs_track && fs_bad[li] != 0;
                const bool fs_istbad = fs_track && fs_tbad[li] != 0;
                ++nodes;
                ++t_dec_applies;
                g_applies.fetch_add(1, std::memory_order_relaxed);
                GameState copy = root;
                FrontierRec fr;
                Hook h;
                h.target  = &copy;
                h.script  = script;
                h.f_state = &fr.st;
                h.all_engine = all_engine;
                std::vector<std::string> cast_drops, act_drops;
                h.drops_cast = &cast_drops;
                h.drops_act  = &act_drops;
                std::vector<std::string>* saved_cast = g_play_dropped_cast_sink;
                std::vector<std::string>* saved_act  = g_act_drop_sink;
                g_play_dropped_cast_sink = &cast_drops;
                g_act_drop_sink          = &act_drops;
                const long long ta0 = g_tap_ahead_calls;
                const long long uc0 = g_untap_choice_calls;
                const GameState* saved_ta_watch = g_tap_ahead_watch;
                g_tap_ahead_watch = &copy;
                // The {T}-cost activation sources the apply resolved on this copy -- the plan's AND its
                // continuations' (a breakpoint continuation's Voldaren Estate Blood) -- for the unscripted check.
                std::vector<int> act_tap_srcs;
                const GameState*  saved_tap_target = g_perm_ability_tap_target;
                std::vector<int>* saved_tap_sink   = g_perm_ability_tap_sink;
                g_perm_ability_tap_target = &copy;
                g_perm_ability_tap_sink   = &act_tap_srcs;
                // ...and the lands the END-OF-MAIN-1 SWEEP tapped (TapPainSourcesIfUseful / TapDripLandsIfUseful):
                // the policy firing every leftover pain / drip land for its damage or drip trigger once the plan's
                // last payment is made. Not a payment: nothing is paid with that mana (it empties with the phase),
                // so no action of the plan can be dropped by it, and it is a deterministic function of the board
                // each payment leaves -- the oracle's outcomes and the engine's own line both end with it, so the
                // end boards it compares already carry its damage, gains and drains. Its own choice (sweep or keep)
                // is the search's (Plan::sweep_choice), not a mana choice. Prevent Damage pass 1: 574,601 plans
                // were UNMODELED for these taps alone, in 12,000 games.
                std::vector<int> sweep_taps;
                std::vector<int>* saved_sweep_sink   = g_endm1_sweep_tap_sink;
                const GameState*  saved_sweep_target = g_endm1_sweep_tap_target;
                g_endm1_sweep_tap_sink   = &sweep_taps;
                g_endm1_sweep_tap_target = &copy;
                t_hook = &h;
                auto restore_apply_sinks = [&]
                {
                    t_hook = nullptr;
                    g_tap_ahead_watch = saved_ta_watch;
                    g_endm1_sweep_tap_sink    = saved_sweep_sink;
                    g_endm1_sweep_tap_target  = saved_sweep_target;
                    g_perm_ability_tap_target = saved_tap_target;
                    g_perm_ability_tap_sink   = saved_tap_sink;
                    g_play_dropped_cast_sink = saved_cast;
                    g_act_drop_sink          = saved_act;
                };
                try { AuditApply(copy, plan, pre); }
                catch (const std::logic_error& e)
                {
                    restore_apply_sinks();
                    // A different payment can change the response menu that a
                    // plan's owned preparation was pinned to. That script is
                    // not a valid realization of this plan; keep the gap
                    // visible instead of aborting the entire oracle census.
                    if (std::strcmp(e.what(), "invalid owned main preparation") != 0
                        && std::strcmp(e.what(), "invalid continuation main preparation") != 0)
                    { throw; }
                    r.unmodeled.push_back(std::string("payment invalidated main preparation: ") + e.what());
                    if (fs_isbad) { ++t_fs_bad_unm; }
                    continue;
                }
                catch (...) { restore_apply_sinks(); throw; }
                t_hook = nullptr;
                const int presweep_life[2] = { g_endm1_presweep_life[0], g_endm1_presweep_life[1] };
                restore_apply_sinks();
                // (A tap-ahead inside an ENGINE step is the engine's step, not a tap outside the script.)
                const bool engine_tapahead = (g_tap_ahead_calls - ta0) != h.engine_tapaheads;
                const bool engine_untap    = g_untap_choice_calls != uc0;
                if (!h.tap_error.empty())
                {
                    r.unmodeled.push_back("scripted payment refused: " + h.tap_error);
                    if (fs_isbad) { ++t_fs_bad_unm; }
                    continue;
                }
                if (h.frontier)
                {
                    // HIT-ONLY, DROPPED PREFIX (item 5f): an action this script already dropped before the frontier
                    // (an equip ordered ahead of its Equipment, a cast the earlier payments starved) is dropped again
                    // by every script extending it -- the prefix replays identically -- so nothing below this frontier
                    // is Full, hence never Clean, hence never a hit, and `accept` is never asked about it. Exactly
                    // the fail-option argument below; the fail-free, drop-free scripts are applied in the same order.
                    // Jumbo seed 30094355 T4: most of a 7-action plan's 5,039 other orders put an equip first.
                    if (hit_only && stop_at_full && h.f_dropped)
                    { g_hit_only_drop_cut.fetch_add(1, std::memory_order_relaxed); continue; }
                    g_frontiers.fetch_add(1, std::memory_order_relaxed);
                    ++t_ph_fronts;
                    fr.script       = std::move(script);
                    fr.cost         = h.f_cost;
                    fr.for_creature = h.f_for_creature;
                    fr.index        = h.next;
                    fr.tapahead     = h.f_tapahead;
                    fr.lands_only   = h.f_lands_only;
                    fr.tapchoice    = h.f_tapchoice;
                    fr.tc_kind      = h.f_tc_kind;
                    fr.tc_elig      = h.f_tc_elig;
                    fr.creature_ability = h.f_creature_ability;
                    fr.has_spell    = h.f_has_spell;
                    if (h.f_has_spell) { fr.spell = h.f_spell; }
                    fr.has_ability_src = h.f_has_ability_src;
                    if (h.f_has_ability_src) { fr.ability_src = h.f_ability_src; }
                    fr.sac_victim   = h.f_sac_victim;
                    fr.sac_spare_source = h.f_sac_spare_source;
                    fr.sac_spare_victim = h.f_sac_spare_victim;
                    fr.self_tap_src = h.f_self_tap_src;
                    fr.cont_sig = h.cont_sig;
                    fr.dbl_combat_hold = h.f_dbl_combat_hold;
                    fr.line_unpaid = h.f_line_unpaid;
                    fr.line_opens_unseen = h.f_line_opens_unseen;
                    fr.line_has_acts = h.f_line_has_acts;
                    fr.batch        = h.f_batch;
                    if (goal_k != nullptr)
                    {
                        fr.goal_cands_scripted = true;
                        const auto tb = h.tapped_by_script.begin();
                        const auto te = tb + static_cast<std::ptrdiff_t>(std::min(h.f_tapped_n, h.tapped_by_script.size()));
                        for (int c : goal_cands)
                        { if (std::find(tb, te, c) == te) { fr.goal_cands_scripted = false; break; } }
                    }
                    if (fs_track)
                    {
                        KeyedMap ck = KeyedCards(fr.st, nullptr);   // the TRUE counts (the paying spell is in hand)
                        if (FsRises(ck, *fs_parent_k, &fr.st)) { ++t_fs_mono; }
                        fs_fk.push_back(std::move(ck));
                        fs_fbad.push_back(fs_isbad ? 1 : 0);
                        fs_ftbad.push_back(fs_istbad ? 1 : 0);
                    }
                    fr.pkey         = FrontKey(fr, s_line_context);
                    fr.pres         = Resources(fr.st, /*with_float=*/true);
                    fr.acct.Set(BoardBytes(fr.st) + ScriptBytes(fr.script));
                    fronts.push_back(std::move(fr));
                    admit(fronts.size() - 1);
                    continue;
                }
                Outcome o;
                o.cast_drops = std::move(cast_drops);
                o.act_drops  = std::move(act_drops);
                o.script     = script;
                o.pay_steps  = h.pay_steps;
                o.scaled_counted = h.scaled_counted;
                o.top_free_casts = h.top_free_casts;
                o.first_fail = h.first_fail;
                o.left       = LeftHand(root, copy);
                o.line       = LineKey(root, copy);
                // Did the ENGINE tap a mana source on its own (a tap-ahead, an untap effect's choice)? The
                // oracle did not choose that tap, so it cannot vouch for completeness there.
                if (engine_tapahead) { o.unscripted = "(an engine tap-ahead before an untap effect)"; }
                // ...or chose WHICH lands an untap effect brought back (Cloud of Faeries, Reality Spasm, an
                // untap ritual): a heuristic pick among different lands that the oracle does not branch on.
                if (engine_untap)
                { o.unscripted += (o.unscripted.empty() ? "" : ", ") + std::string("(an untap effect's choice of lands)"); }
                std::set<int> by_script(h.tapped_by_script.begin(), h.tapped_by_script.end());
                // Mode 2's Steam Vents tap is a searched, deterministic plan instruction
                // before Brainstorm, not an engine choice outside the oracle's payment
                // script. Realize applies the same pin before enumerating each payment;
                // only the first eligible Vents in root order is exempt here.
                int blue_bank_source = 0;
                if (plan.tapmode_choice == 2)
                {
                    for (const Permanent& q : root.battlefield)
                    {
                        if (q.controller_index == act && !q.tapped && q.card.m_name == "Steam Vents")
                        { blue_bank_source = q.card.m_number; break; }
                    }
                }
                int red_bank_source = 0;
                if (plan.tapmode_choice == 3)
                {
                    for (const Permanent& q : root.battlefield)
                    {
                        if (q.controller_index == act && !q.tapped && q.card.m_name == "Mercadian Bazaar"
                            && q.storage_counters > 0)
                        { red_bank_source = q.card.m_number; break; }
                    }
                }
                for (const Permanent& p0 : root.battlefield)
                {
                    if (p0.controller_index != act || p0.tapped || by_script.count(p0.card.m_number) != 0) { continue; }
                    if (blue_bank_source != 0 && p0.card.m_number == blue_bank_source) { continue; }
                    if (red_bank_source != 0 && p0.card.m_number == red_bank_source) { continue; }
                    if (plan_srcs.count(p0.card.m_number) != 0 || plan_names.count(p0.card.m_name.str()) != 0) { continue; }
                    // ...nor one a continuation tapped as its own activation's {T} cost (not a mana choice).
                    if (std::find(act_tap_srcs.begin(), act_tap_srcs.end(), p0.card.m_number) != act_tap_srcs.end())
                    { continue; }
                    // ...nor one the end-of-main-1 sweep fired for its trigger (above).
                    if (std::find(sweep_taps.begin(), sweep_taps.end(), p0.card.m_number) != sweep_taps.end())
                    { continue; }
                    for (const Permanent& p1 : copy.battlefield)
                    {
                        if (p1.card.m_number != p0.card.m_number) { continue; }
                        if (p1.tapped && IsManaSourceNow(root, p0))
                        { o.unscripted += (o.unscripted.empty() ? "" : ", ") + p0.card.m_name.str(); }
                        break;
                    }
                }
                // The end board, held apart until the outcome is kept (SHARED OUTCOME BOARDS: interned below).
                std::shared_ptr<HeldBoard> fresh = std::make_shared<HeldBoard>();
                fresh->st = std::move(copy);
                o.board = fresh;
                if (!sweep_taps.empty())
                {
                    o.sweep_taps = std::move(sweep_taps);
                    o.presweep_life[0] = presweep_life[0];
                    o.presweep_life[1] = presweep_life[1];
                }
                // (An outcome resting on a mana choice the engine made on its own is no caller's hit, so it does
                // not end the search either: a scripted payment further on may still realise the line.)
                if (fs_track)
                {
                    const KeyedMap ck = KeyedCards(o.St(), nullptr);
                    if (FsRises(ck, *fs_parent_k, &o.St())) { ++t_fs_mono; }
                    if (fs_isbad) { ++t_fs_bad_out; if (!o.unscripted.empty()) { ++t_fs_bad_uns; } }
                    if (CoreKey(o.St()) == CoreKey(*t_fs_goal) && (fs_isbad || FsFails(ck) || FsRises(ck, t_fs_goal_k)))
                    { ++t_fs_keyviol; }
                }
                const bool full = stop_at_full && o.Clean() && o.unscripted.empty()
                               && (want == nullptr || Includes(o.left, *want)) && (accept == nullptr || (*accept)(o));
                // HIT-ONLY, BOARD GIVEN BACK (memory, 2026-11-19). A hit-only caller reads a non-hit outcome's board
                // only when the outcome is Clean (the order search's hidden-card test); the sibling and ENUM-GAP
                // searches read the hit alone. A non-Clean outcome keeps its script, notes and verdict fields, and
                // Clean() keeps answering false for it (`released`). Kept whole under MTG_ORACLE_ORDER_FOLD_CHECK,
                // whose diagnostic prints every outcome's core key.
                if (hit_only && !full && !o.Clean() && !OrderFoldCheck())
                {
                    o.board.reset();
                    o.released = true;
                    g_hit_only_released.fetch_add(1, std::memory_order_relaxed);
                }
                else { o.board = board_pool.Intern(std::move(fresh)); }
                fresh.reset();
                o.acct.Set(ScriptBytes(o.script));
                peak_live = std::max(peak_live, t_board_live);
                r.outcomes.push_back(std::move(o));
                if (full) { r.hit = static_cast<int>(r.outcomes.size()) - 1; return r; }
            }
            start = 0;
            peak_fronts = std::max(peak_fronts, fronts.size());
            if (r.capped)
            {
                if (pending_save)
                {
                    cursor->fronts_next = std::move(fronts);
                    cursor->nodes_after = nodes;
                    cursor->r           = r;
                    cursor->valid       = true;
                }
                break;
            }
            // ---- Pareto-prune the frontier boards of this layer -----------------------------------
            // Done ONLINE as each frontier arrived (admit, above), which gives a pruned board back at once instead of
            // holding the whole layer until it is complete; the kept set is exactly ParetoKeep's over the layer
            // (MTG_ORACLE_PARETO_ONLINE_CHECK=1 recomputes it and aborts on any difference).
            keep.assign(fronts.size(), 1);
            for (std::size_t i = 0; i < fronts.size(); ++i) { if (fronts[i].pdrop) { keep[i] = 0; } }
            static const bool s_online_check = EnvOn("MTG_ORACLE_PARETO_ONLINE_CHECK");
            if (s_online_check)
            {
                std::vector<std::uint64_t> keys(fronts.size());
                std::vector<Res> res(fronts.size());
                for (std::size_t i = 0; i < fronts.size(); ++i) { keys[i] = fronts[i].pkey; res[i] = fronts[i].pres; }
                if (ParetoKeep(keys, res) != keep)
                {
                    std::fprintf(stderr, "[mana-oracle] PARETO-ONLINE MISMATCH %s plan={%s} fronts=%zu\n",
                                 Ctx(root, pre).c_str(), PlanText(plan).c_str(), fronts.size());
                    std::abort();
                }
            }
            if (FoldStatsOn())
            {
                ++t_fs_layers;
                t_fs_fronts += static_cast<long long>(fronts.size());
                std::unordered_set<std::uint64_t> sym;
                for (std::size_t i = 0; i < fronts.size(); ++i)
                {
                    // A frontier the online prune released holds no board (and keep[i] == 0): its fs_fbad / fs_ftbad
                    // are never read (only a kept frontier is expanded), so it is skipped before its board is read.
                    if (fronts[i].pdrop) { continue; }
                    const KeyedMap fs_k = fs_track ? KeyedCards(fronts[i].st, fronts[i].has_spell ? &fronts[i].spell : nullptr)
                                                   : KeyedMap{};   // the fold's own test (in-flight counted)
                    if (fs_track && i < fs_fk.size() && FsFails(fs_k)) { fs_fbad[i] = 1; }
                    if (fs_track && i < fs_fk.size() && FsFailsTot(fs_k)) { fs_ftbad[i] = 1; }
                    if (fs_track && keep[i] && i < fs_ftbad.size() && fs_ftbad[i] != 0) { ++t_fs_tfail; }
                    if (!keep[i]) { continue; }
                    ++t_fs_kept;
                    if (fs_track && i < fs_fbad.size() && fs_fbad[i] != 0) { ++t_fs_kfail; }
                    std::string rs;
                    for (const auto& kv : fronts[i].pres) { rs += kv.first + "=" + std::to_string(kv.second) + ";"; }
                    const std::uint64_t sk = (fronts[i].pkey ^ CoreKey(fronts[i].st, /*canonical=*/false))
                                           ^ CoreKey(fronts[i].st, /*canonical=*/true) ^ std::hash<std::string>{}(rs);
                    if (!sym.insert(sk).second) { ++t_fs_sym_dup; }
                    if (t_fs_goal != nullptr)
                    {
                        std::multiset<int> g;
                        for (const Player& pl : t_fs_goal->players) { for (const Card& c : pl.graveyard) { g.insert(c.m_number); } }
                        bool out = false;
                        for (const Player& pl : fronts[i].st.players)
                        {
                            for (const Card& c : pl.graveyard)
                            {
                                auto it = g.find(c.m_number);
                                if (it == g.end()) { out = true; break; }
                                g.erase(it);
                            }
                            if (out) { break; }
                        }
                        if (out) { ++t_fs_gy_out; }
                    }
                }
            }
            if (s_mem_trace > 0)
            {
                ++layers;
                const std::size_t kept_n = static_cast<std::size_t>(std::count(keep.begin(), keep.end(), 1));
                peak_kept = std::max(peak_kept, kept_n);
                if (kept_n >= static_cast<std::size_t>(s_mem_trace))
                {
                    // How many of the kept frontier boards are distinct (BoardsEqual): the sizing data for sharing them.
                    std::unordered_map<std::uint64_t, std::vector<const GameState*>> d;
                    std::size_t distinct = 0;
                    for (std::size_t i = 0; i < fronts.size(); ++i)
                    {
                        if (!keep[i]) { continue; }
                        std::vector<const GameState*>& v = d[boardid::BoardHash(fronts[i].st)];
                        bool seen = false;
                        for (const GameState* x : v) { if (boardid::BoardsEqual(*x, fronts[i].st)) { seen = true; break; } }
                        if (!seen) { v.push_back(&fronts[i].st); ++distinct; }
                    }
                    std::lock_guard<std::mutex> lk(g_print_mu);
                    std::fprintf(stderr, "[mana-oracle] MEMFRONT %s layer=%zu fronts=%zu kept=%zu distinct_kept_boards=%zu\n",
                                 Ctx(root, pre).c_str(), layers, fronts.size(), kept_n, distinct);
                }
            }
        }
        const std::size_t n = fronts.size();
        // THE NEXT LAYER IS BUILT ONLY AS FAR AS THE APPLY CEILING REACHES (memory, 2026-11-05). The layer loop
        // above applies scripts in order and stops at the first one it meets with `nodes >= NodeCap()`, marking
        // the realisation CAPPED -- so of this layer's scripts only the first `room` can ever be applied, and
        // any script past them does exactly one thing: it makes the next layer cap. Building them all is pure
        // waste, and it was the oracle's memory blow-up: Galadriel seed 30000910 T4 (Crackle with Power on a
        // 10+ land board, ~7,500 payment options per frontier) materialised a 2,027,521-script layer, ~3 GB,
        // for a 2,000-apply ceiling, and a few threads doing that at once took the 47 GB box past the RSS cap
        // (pass1-galadriel-r2, pass1-selesnyalifegain; the container OOM of 2026-11-04 ~12:50Z). Lossless:
        // the applied prefix, every outcome and the CAPPED verdict are unchanged (a dropped script sets
        // `capped`, as meeting it at the ceiling would).
        const std::size_t room = nodes < NodeCap() ? static_cast<std::size_t>(NodeCap() - nodes) : 0;
        for (std::size_t i = first_i; i < n; ++i)
        {
            if (!keep[i]) { g_pruned.fetch_add(1, std::memory_order_relaxed); continue; }
            if (goal_k != nullptr && fronts[i].goal_cands_scripted
                && KeyedShort(KeyedCards(fronts[i].st, fronts[i].has_spell ? &fronts[i].spell : nullptr), *goal_k))
            { ++t_goal_folded; g_goal_folded.fetch_add(1, std::memory_order_relaxed); continue; }
            const std::size_t k0 = next.size(), u0 = r.unmodeled.size();   // where a cut here resumes (lever (b))
            auto note_cut = [&] { r.capped = true; if (!cut.set) { cut.set = true; cut.i = i; cut.k = k0; cut.u = u0; } };
            // ...AND ITS OPTIONS ARE ENUMERATED ONLY AS FAR AS THAT (USER 2026-11-06, lever (c) of
            // docs/design/mana-oracle-memory-time.md: "that sounds fine"). With the layer already full, a kept
            // frontier would only cut it -- it always yields at least one script (the fail option below) -- so
            // it is not enumerated; and a frontier's own DFS stops at room - next.size() + 1 options, the one
            // extra telling the loop below whether the layer is cut. The scripts built, their order, every
            // outcome and the CAPPED verdict are those of the full enumeration. What is lost: the "payment
            // enumeration capped" UNMODELED note, on plans already CAPPED (the note is not computed past the
            // point the search is cut). Galadriel seed 30000596 T4 enumerated 18-22k options per frontier,
            // each verified by a scratch pay, to apply a few hundred of them.
            if (next.size() >= room) { note_cut(); break; }
            const std::size_t want = room - next.size() + 1;
            FrontierRec& f = fronts[i];
            // Verification must spend floating generic mana under the same remaining-line
            // bill as the scripted apply. Otherwise a Karoo's natural leftover can be
            // mistaken for the opposite colour and its missing set-aside is never offered.
            std::optional<LineUnpaidCostScope> _line_cost;
            std::optional<LineOpensUnseenScope> _line_unseen;
            if (s_line_context)
            {
                _line_cost.emplace(f.line_unpaid);
                g_line_hold_has_acts = f.line_has_acts;
                _line_unseen.emplace(f.line_opens_unseen);
            }
            // DEFAULT ON; =0 disables. The audit may prepay ordinary lands for the line's later
            // named mana bill after a one-mana first payment (Gods Study -> Magus).
            // Play is untouched; an unspecified continuation is not charged here.
            static const bool s_line_surplus = EnvOn("MTG_ORACLE_LINE_SURPLUS", true);
            int line_surplus = 0;
            if (s_line_surplus && f.index == 0 && f.cost.ManaValue() == 1)
            {
                for (const Action& a : plan.actions) { line_surplus += a.cost.ManaValue(); }
                line_surplus = std::min(2, std::max(0, line_surplus - f.cost.ManaValue()));
            }
            // A two-mana opener can also need ONE advance tap when the named
            // continuation owes a colour this bill does not. Spirits s30025459:
            // Millicent's {W}{W} prepays Watery Grave's {U}; the other two taps
            // pay Millicent, and the floated {U} pays White Orchid Phantom.
            // The minimal-payment table omitted that three-tap line because
            // every source is one unit. The extra tap is audit-only; it is not
            // offered as a searched play choice.
            static const bool s_two_mana_line_surplus = EnvOn("MTG_ORACLE_LINE_SURPLUS2", true);
            if (s_line_surplus && s_two_mana_line_surplus && f.index == 0 && f.cost.ManaValue() == 2
                && f.line_unpaid.ManaValue() > f.cost.ManaValue())
            {
                ManaCost later = f.line_unpaid;
                SubManaCost(later, f.cost);
                const int cur[5] = { f.cost.white, f.cost.blue, f.cost.black, f.cost.red, f.cost.green };
                const int next[5] = { later.white, later.blue, later.black, later.red, later.green };
                for (int c = 0; c < 5; ++c)
                { if (next[c] > 0 && cur[c] == 0) { line_surplus = 1; break; } }
            }
            static const bool s_wf_song_surplus = EnvOn("MTG_ORACLE_WF_SONG_SURPLUS", true); // DEFAULT ON; =0 disables
            if (s_line_surplus && s_wf_song_surplus && f.index == 0 && f.has_spell
                && f.spell.m_name == "Seething Song" && f.cost.generic == 2 && f.cost.red == 1
                && f.cost.ManaValue() == 3 && plan.actions.size() == 1
                && std::strcmp(ResolveProvider(f.st).Name(), "Worldfire") == 0
                && StorageAmountExact(f.st))
            { line_surplus = 2; }
            // Seed 30356019 T5: Rift Bolt has the same red three-mana
            // payment shape. The engine spends both ordinary lands beside
            // Bazaar for an open payoff and puts two Bazaar counters back.
            static const bool s_wf_rift_surplus = EnvOn("MTG_ORACLE_WF_RIFT_SURPLUS", true); // DEFAULT ON; =0 disables
            if (s_line_surplus && s_wf_rift_surplus && f.index == 0 && f.has_spell
                && f.spell.m_name == "Rift Bolt" && f.cost.generic == 2 && f.cost.red == 1
                && f.cost.ManaValue() == 3 && plan.actions.size() == 1
                && std::strcmp(ResolveProvider(f.st).Name(), "Worldfire") == 0
                && StorageAmountExact(f.st))
            { line_surplus = 2; }
            std::optional<PaySacSpareScope> _spare;
            if (f.sac_spare_source != 0 || f.sac_spare_victim != 0)
            { _spare.emplace(f.sac_spare_source, f.sac_spare_victim); }
            const SelfTapSrcTableScope _self_src(f.self_tap_src);
            const auto table = [&]
            {
                const LeftoverFoldScope _lf;   // the oracle's own table: the leftover fold may run (LeftoverFold)
                return MinimalPayments(f.st, f.cost, f.for_creature, &r.unmodeled, f.creature_ability,
                                       /*whole_float=*/f.batch,
                                       f.has_spell ? &f.spell : nullptr, f.has_ability_src ? &f.ability_src : nullptr,
                                       f.sac_victim, want, f.batch ? 0 : line_surplus,
                                       /*sac_fodder=*/!t_no_fodder);   // the checks' table (OracleSacFodderOn)
            };
            // The frontier payment-table memo (PayTableMemo, above): the same table on the same frontier is
            // enumerated once per decision.
            const auto memo_table = [&]() -> std::vector<PayOption>
            {
                PayTableMemo* const m = t_pay_table_memo;
                if (m == nullptr || t_hook != nullptr) { return table(); }
                g_ptm_lookups.fetch_add(1, std::memory_order_relaxed);
                PayTableCtx c;
                c.cost = f.cost; c.for_creature = f.for_creature; c.creature_ability = f.creature_ability;
                c.batch = f.batch; c.sac_fodder = !t_no_fodder;
                c.has_spell = f.has_spell; if (f.has_spell) { c.spell = f.spell; }
                c.has_ability_src = f.has_ability_src; if (f.has_ability_src) { c.ability_src = f.ability_src; }
                c.sac_victim = f.sac_victim; c.line_surplus = f.batch ? 0 : line_surplus; c.want = want;
                c.line_context = s_line_context;
                if (s_line_context)
                { c.line_unpaid = f.line_unpaid; c.line_opens_unseen = f.line_opens_unseen; c.line_has_acts = f.line_has_acts; }
                c.spare_source = f.sac_spare_source; c.spare_victim = f.sac_spare_victim; c.self_tap_src = f.self_tap_src;
                c.combat_hold = g_dbl_combat_held_attacker;
                if (t_plan_srcs != nullptr) { c.plan_srcs.assign(t_plan_srcs->begin(), t_plan_srcs->end()); }
                c.key_twin = t_key_twin_taps; c.key_karoo = t_key_karoo_lands; c.no_sac_action = t_no_sac_action;
                c.cover_c = t_cover_c_fold; c.gate_observe = t_gate_observe; c.opp_keyed = t_opp_keyed;
                const std::uint64_t h = RefineMix(boardid::BoardHash(f.st), PayTableCtxHash(c));
                static const bool s_check = EnvOn("MTG_ORACLE_PAY_TABLE_MEMO_CHECK");
                const auto it = m->kept.find(h);
                if (it != m->kept.end())
                {
                    for (const PayTableMemo::Entry& e : it->second)
                    {
                        if (!(e.ctx == c) || !boardid::BoardsEqual(e.st, f.st)) { continue; }
                        g_ptm_hits.fetch_add(1, std::memory_order_relaxed);
                        if (s_check)
                        {
                            const std::size_t u0 = r.unmodeled.size();
                            std::vector<PayOption> fresh = table();
                            const std::vector<std::string> notes(r.unmodeled.begin() + static_cast<std::ptrdiff_t>(u0),
                                                                 r.unmodeled.end());
                            bool same = fresh.size() == e.opts.size() && notes == e.notes;
                            for (std::size_t k = 0; same && k < fresh.size(); ++k) { same = SamePayOption(fresh[k], e.opts[k]); }
                            g_ptm_checked.fetch_add(1, std::memory_order_relaxed);
                            if (!same)
                            {
                                g_ptm_bad.fetch_add(1, std::memory_order_relaxed);
                                std::lock_guard<std::mutex> lk(g_print_mu);
                                std::fprintf(stderr, "[pay-table-memo] MISMATCH %s plan={%s} cost=%s: memo %zu options/%zu notes, "
                                             "fresh %zu/%zu\n", Ctx(root, pre).c_str(), PlanText(plan).c_str(),
                                             f.cost.ToString().c_str(), e.opts.size(), e.notes.size(), fresh.size(),
                                             notes.size());
                            }
                            return fresh;
                        }
                        r.unmodeled.insert(r.unmodeled.end(), e.notes.begin(), e.notes.end());
                        return e.opts;
                    }
                }
                const std::size_t u0 = r.unmodeled.size();
                std::vector<PayOption> opts_now = table();
                if (m->once.insert(h).second) { return opts_now; }   // first enumeration of this key: remember the key only
                const long long add = BoardBytes(f.st) + ScriptBytes(opts_now) + static_cast<long long>(sizeof(PayTableMemo::Entry));
                if (m->bytes + add > PayTableMemoBudget())
                { g_ptm_full.fetch_add(1, std::memory_order_relaxed); return opts_now; }
                m->bytes += add;
                g_ptm_kept.fetch_add(1, std::memory_order_relaxed);
                PayTableMemo::Entry e;
                e.st    = f.st;
                e.ctx   = std::move(c);
                e.opts  = opts_now;
                e.notes.assign(r.unmodeled.begin() + static_cast<std::ptrdiff_t>(u0), r.unmodeled.end());
                m->kept[h].push_back(std::move(e));
                return opts_now;
            };
            std::vector<PayOption> opts = f.tapchoice > 0
                ? TapChoiceOptions(f.st, f.tc_elig, f.tapchoice, &r.unmodeled)
                : f.tapahead > 0
                ? TapAheadOptions(f.st, f.tapahead, f.lands_only, &r.unmodeled)
                : memo_table();
            // An open Worldfire dig can reveal a second blue spell after the
            // frontier captured its line bill. The scripted Seething Song
            // payment then sees one fewer future mana than the engine's
            // completed line, and PlanExact puts back a Bazaar counter the
            // engine spent (seed 30276399 T4). Offer the ordinary settlement
            // with one extra unit owed, while keeping its original option.
            static const bool s_wf_song_storage_keep = EnvOn("MTG_ORACLE_WF_SONG_STORAGE_KEEP", true); // DEFAULT ON; =0 disables
            if (s_wf_song_storage_keep && !f.batch && f.tapchoice == 0 && f.tapahead == 0
                && f.cost.generic == 2 && f.cost.red == 1 && f.cost.ManaValue() == 3
                && std::strcmp(ResolveProvider(f.st).Name(), "Worldfire") == 0
                && StorageAmountExact(f.st))
            {
                const auto charged = StorageChargedBefore(f.st.battlefield, f.st.active_player_index);
                std::vector<PayOption> held;
                for (const PayOption& o : opts)
                {
                    const bool taps_storage = std::any_of(o.taps.begin(), o.taps.end(), [&](const TurnSolver::PreTap& tap)
                    { return std::any_of(charged.begin(), charged.end(), [&](const auto& c) { return tap.num == c.first; }); });
                    if (!taps_storage) { continue; }
                    PayOption copy = o;
                    copy.storage_keep_extra = 1;
                    held.push_back(std::move(copy));
                }
                for (PayOption& o : held) { opts.push_back(std::move(o)); }
            }
            // A two-spell Tutor/Song line can settle Bazaar against one less
            // red owed when the joint payment also taps a red land. Keep this
            // audit-only settlement beside the ordinary amount.
            static const bool s_wf_personal_song_storage = EnvOn("MTG_ORACLE_WF_PERSONAL_SONG_STORAGE", true);
            if (s_wf_personal_song_storage && !f.batch && f.tapchoice == 0 && f.tapahead == 0
                && f.has_spell && f.spell.m_name == "Seething Song"
                && std::strcmp(ResolveProvider(f.st).Name(), "Worldfire") == 0
                && StorageAmountExact(f.st) && plan.actions.size() == 2
                && std::any_of(plan.actions.begin(), plan.actions.end(), [](const Action& a)
                   { return a.card_name == "Personal Tutor"; }))
            {
                const auto charged = StorageChargedBefore(f.st.battlefield, f.st.active_player_index);
                std::vector<PayOption> held;
                for (const PayOption& o : opts)
                {
                    const bool taps_storage = std::any_of(o.taps.begin(), o.taps.end(), [&](const auto& tap)
                    { return std::any_of(charged.begin(), charged.end(), [&](const auto& c) { return tap.num == c.first; }); });
                    if (!taps_storage) { continue; }
                    PayOption copy = o;
                    copy.storage_keep_extra = -1;
                    held.push_back(std::move(copy));
                }
                for (PayOption& o : held) { opts.push_back(std::move(o)); }
            }
            // Seed 30304717 T4: the joint prepay keeps an additional red
            // unit for the two tutors after Halberdier. The ordinary
            // Halberdier payment settles Bazaar as if that unit were spare,
            // leaving one counter on the land and omitting the engine's board.
            static const bool s_wf_halberdier_tutor_keep = EnvOn("MTG_ORACLE_WF_HALBERDIER_TUTOR_STORAGE_KEEP", true);
            if (s_wf_halberdier_tutor_keep && !f.batch && f.tapchoice == 0 && f.tapahead == 0
                && f.cost.ManaValue() == 5 && f.cost.red == 1 && f.has_spell
                && f.spell.m_name == "Keldon Halberdier"
                && std::strcmp(ResolveProvider(f.st).Name(), "Worldfire") == 0
                && StorageAmountExact(f.st) && plan.land_to_play.empty()
                && plan.actions.size() == 4)
            {
                bool ponder = false, mystical = false, personal = false;
                for (const Action& a : plan.actions)
                {
                    ponder |= a.card_name == "Ponder";
                    mystical |= a.card_name == "Mystical Tutor";
                    personal |= a.card_name == "Personal Tutor";
                }
                if (ponder && mystical && personal)
                {
                    const auto charged = StorageChargedBefore(f.st.battlefield, f.st.active_player_index);
                    std::vector<PayOption> held;
                    for (const PayOption& o : opts)
                    {
                        const bool taps_storage = std::any_of(o.taps.begin(), o.taps.end(), [&](const auto& tap)
                        { return std::any_of(charged.begin(), charged.end(), [&](const auto& c) { return tap.num == c.first; }); });
                        if (!taps_storage) { continue; }
                        PayOption copy = o;
                        copy.storage_keep_extra = 1;
                        held.push_back(std::move(copy));
                    }
                    for (PayOption& o : held) { opts.push_back(std::move(o)); }
                }
            }
            if (f.batch)
            {
                // Worldfire can owe one more red mana after a joint prepay
                // than the visible batch itself: a dig's continuation is
                // still open. Its PlanExact Bazaar then settles one fewer
                // counter than the batch-only bill would. Keep the raw
                // burst and offer both settled amounts, audit-only.
                static const bool s_storage_batch_settle = EnvOn("MTG_ORACLE_STORAGE_BATCH_SETTLE", true); // DEFAULT ON; =0 disables
                if (s_storage_batch_settle && std::strcmp(ResolveProvider(f.st).Name(), "Worldfire") == 0
                    && StorageAmountExact(f.st))
                {
                    const auto charged = StorageChargedBefore(f.st.battlefield, f.st.active_player_index);
                    std::vector<PayOption> settled;
                    for (const PayOption& o : opts)
                    {
                        const bool taps_storage = std::any_of(o.taps.begin(), o.taps.end(), [&](const TurnSolver::PreTap& tap)
                        { return std::any_of(charged.begin(), charged.end(), [&](const auto& c) { return tap.num == c.first; }); });
                        if (!taps_storage) { continue; }
                        for (int extra = 0; extra <= 1; ++extra)
                        { PayOption copy = o; copy.batch_storage_keep = extra; settled.push_back(std::move(copy)); }
                    }
                    for (PayOption& o : settled) { opts.push_back(std::move(o)); }
                }
                PayOption skip;
                skip.batch_skip = true;
                opts.insert(opts.begin(), std::move(skip));
            }
            g_options.fetch_add(static_cast<long long>(opts.size()), std::memory_order_relaxed);
            if (Level() >= 3 && (TraceTurn() == 0 || TraceTurn() == root.turn_number))
            {
                std::lock_guard<std::mutex> lk(g_print_mu);
                std::fprintf(stderr, "[mana-oracle]   frontier pay%zu %s%s after %s | %s\n", f.index + 1,
                             f.tapchoice > 0 ? ("TAP-CHOICE " + std::to_string(f.tapchoice) + " of "
                                                + std::to_string(f.tc_elig.size())).c_str()
                             : f.tapahead > 0 ? ("TAP-AHEAD up to " + std::to_string(f.tapahead)).c_str()
                                            : ("cost=" + f.cost.ToString()).c_str(),
                             f.for_creature ? " (creature)" : "",
                             ScriptText(f.script).c_str(), BoardText(f.st).c_str());
                for (const PayOption& o : opts)
                { std::fprintf(stderr, "[mana-oracle]     option %s\n", TapsText(o).c_str()); }
            }
            if (opts.empty())
            {
                // HIT-ONLY: a caller that reads nothing but the hit (`hit_only`, with stop_at_full) cannot use this
                // branch. Every script past here carries the fail option, and a hit needs Outcome::Clean, which
                // refuses any fail -- so neither the script nor anything it reaches can ever be a hit (accept is
                // consulted only for a clean outcome). Not building it removes exactly the scripts that cannot
                // answer the question; the others are applied in the same order, and the frontiers it would have
                // reached are keyed apart from every fail-free frontier in the Pareto prune (the `failures` hash
                // above), so no kept frontier changes. Extra Turns seed 30000003 T4 (2026-11-11): ENUM-GAP checks
                // of plans casting Ulamog + Emrakul + three Walk the Aeons spent most of their applies paying the
                // casts after the one that could not be paid, in every order.
                if (hit_only && stop_at_full) { g_hit_only_cut.fetch_add(1, std::memory_order_relaxed); continue; }
                // No way to pay this one: the cast is dropped, as the engine would drop it, and the rest
                // of the line is still explored.
                PayOption fail;
                fail.fail = true;
                opts.push_back(fail);
            }
            const bool fs_fb = fs_track && i < fs_fbad.size() && fs_fbad[i] != 0;
            const bool fs_ftb = fs_track && i < fs_ftbad.size() && fs_ftbad[i] != 0;
            if (fs_fb) { t_fs_bad_unm += static_cast<long long>(r.unmodeled.size() - u0); }
            for (PayOption& o : opts)
            {
                if (next.size() >= room) { note_cut(); break; }
                if (fs_track)
                {
                    fs_npar.push_back(static_cast<int>(i));
                    fs_nbad.push_back(fs_fb ? 1 : 0);
                    fs_ntbad.push_back(fs_ftb ? 1 : 0);
                    if (fs_fb) { ++t_fs_kfail_opts; }
                    if (fs_ftb) { ++t_fs_tfail_opts; }
                }
                std::vector<PayOption> s = f.script;
                o.what = f.batch ? std::string("batch ") + f.cost.ToString()
                    : f.tapchoice > 0 ? std::string(kTapChoiceWhat)
                    : (f.tapahead > 0 ? std::string("tap-ahead") : f.cost.ToString());
                s.push_back(std::move(o));
                next.push_back(std::move(s));
            }
        }
        peak_next = std::max(peak_next, next.size());
        if (resume)
        {
            r.unmodeled.insert(r.unmodeled.end(), apply_notes.begin(), apply_notes.end());
            start   = cursor->cut_size;
            carried = std::move(cursor->fronts_next);
            nodes   = cursor->nodes_after;
            cursor->valid = false;
            resume = false;
        }
        else if (may_save && cut.set && !pending_save)
        {
            pending_save         = true;
            cursor->cut          = cut;
            cursor->nodes_build  = nodes;
            cursor->fronts_build = std::move(fronts);
            cursor->keep         = std::move(keep);
            cursor->prefix.assign(next.begin(), next.begin() + static_cast<std::ptrdiff_t>(cut.k));
            cursor->cut_size     = next.size();
            cursor->u_apply      = r.unmodeled.size();
        }
        layer.swap(next);
        if (fs_track)
        { fs_pk = std::move(fs_fk); fs_par = std::move(fs_npar); fs_bad = std::move(fs_nbad); fs_tbad = std::move(fs_ntbad); }
    }
    return r;
}

// What separates the engine's outcome from an oracle outcome, field by field (an ORACLE-GAP is only
// actionable if it says WHICH field the two realisations disagree on).
std::string DiffText(const GameState& e, const GameState& o)
{
    std::string s;
    const int a = e.active_player_index;
    auto add = [&](const std::string& t) { s += (s.empty() ? "" : "; ") + t; };
    std::map<int, const Permanent*> om;
    for (const Permanent& p : o.battlefield) { om[p.card.m_number] = &p; }
    std::set<int> seen;
    for (const Permanent& p : e.battlefield)
    {
        seen.insert(p.card.m_number);
        auto it = om.find(p.card.m_number);
        const std::string nm = p.card.m_name.str() + "#" + std::to_string(p.card.m_number);
        if (it == om.end()) { add(nm + " only in engine"); continue; }
        const Permanent& q = *it->second;
        if (p.tapped != q.tapped)
        { add(nm + (p.tapped ? std::string(" tapped by engine only") : std::string(" tapped by oracle only"))); }
        if (p.counters.KeyFragment() != q.counters.KeyFragment())
        { add(nm + " counters engine{" + p.counters.KeyFragment() + "} oracle{" + q.counters.KeyFragment() + "}"); }
        if (p.storage_counters != q.storage_counters)
        { add(nm + " storage counters engine=" + std::to_string(p.storage_counters)
                 + " oracle=" + std::to_string(q.storage_counters)); }
        if (p.temp_haste != q.temp_haste) { add(nm + " haste differs"); }
        if (p.temp_power_bonus != q.temp_power_bonus || p.temp_tough_bonus != q.temp_tough_bonus)
        { add(nm + " pump differs"); }
        if (p.aura_attached_to != q.aura_attached_to || p.equipped_to != q.equipped_to)
        {
            add(nm + " on #" + std::to_string(p.aura_attached_to != 0 ? p.aura_attached_to : p.equipped_to)
                + " by engine, #" + std::to_string(q.aura_attached_to != 0 ? q.aura_attached_to : q.equipped_to)
                + " by oracle");
        }
    }
    for (const Permanent& q : o.battlefield)
    { if (seen.count(q.card.m_number) == 0) { add(q.card.m_name.str() + "#" + std::to_string(q.card.m_number) + " only in oracle"); } }
    if (e.players[a].life != o.players[a].life)
    { add("life engine " + std::to_string(e.players[a].life) + " oracle " + std::to_string(o.players[a].life)); }
    if (e.players[a].energy_counters != o.players[a].energy_counters) { add("energy differs"); }
    if (e.players[a].hand.size() != o.players[a].hand.size())  { add("hand size differs"); }
    else
    {
        std::multiset<std::string> eh, oh;
        for (const Card& c : e.players[a].hand) { eh.insert(c.m_name.str()); }
        for (const Card& c : o.players[a].hand) { oh.insert(c.m_name.str()); }
        if (eh != oh) { add("hand cards differ"); }
    }
    if (e.players[a].sideboard.size() != o.players[a].sideboard.size()) { add("sideboard size differs"); }
    if (e.players[a].graveyard.size() != o.players[a].graveyard.size()) { add("graveyard size differs"); }
    else
    {
        std::multiset<std::string> eg, og;
        for (const Card& c : e.players[a].graveyard) { eg.insert(c.m_name.str()); }
        for (const Card& c : o.players[a].graveyard) { og.insert(c.m_name.str()); }
        if (eg != og)
        {
            std::string t;
            for (const std::string& x : eg) { if (og.count(x) < eg.count(x) && t.find(x) == std::string::npos) { t += " +" + x; } }
            for (const std::string& x : og) { if (eg.count(x) < og.count(x) && t.find(x) == std::string::npos) { t += " -" + x; } }
            add("graveyard cards differ (engine vs oracle:" + t + ")");
        }
    }
    if (e.players[a].library.size() != o.players[a].library.size()) { add("library size differs"); }
    else
    {
        const Library& el = e.players[a].library;
        const Library& ol = o.players[a].library;
        for (std::size_t i = 0; i < el.size(); ++i)
        {
            if (el.RawAt(i).m_number != ol.RawAt(i).m_number)
            {
                add("library order differs at " + std::to_string(i) + ": engine "
                    + el.RawAt(i).m_name.str() + "#" + std::to_string(el.RawAt(i).m_number)
                    + " oracle " + ol.RawAt(i).m_name.str() + "#" + std::to_string(ol.RawAt(i).m_number));
                break;
            }
        }
    }
    if (e.players[1 - a].life != o.players[1 - a].life)
    { add("opponent life engine " + std::to_string(e.players[1 - a].life) + " oracle " + std::to_string(o.players[1 - a].life)); }
    if (e.spells_cast_this_turn != o.spells_cast_this_turn) { add("spells cast differs"); }
    if (e.scripted_early_ondemand_crack != o.scripted_early_ondemand_crack)
    { add(std::string("early-crack pin engine ") + (e.scripted_early_ondemand_crack ? "set" : "spent") + " oracle "
          + (o.scripted_early_ondemand_crack ? "set" : "spent")); }
    if (CoreKey(e) == CoreKey(o)) { add("same core"); }
    else if (s.empty())
    {
        // Name the field by SUBSTITUTION: graft one engine field onto a copy of the oracle state and see which graft
        // makes the cores agree (each test is one key build; this text is built only for a reported gap).
        const std::uint64_t ek = CoreKey(e);
        std::string hit;
        auto test = [&](const char* nm, auto&& graft)
        {
            GameState t = o;
            graft(t);
            if (CoreKey(t) == ek) { hit += (hit.empty() ? "" : ",") + std::string(nm); }
        };
        test("player", [&](GameState& t) { t.players[a] = e.players[a]; });
        test("hand", [&](GameState& t) { t.players[a].hand = e.players[a].hand; });
        test("graveyard", [&](GameState& t) { t.players[a].graveyard = e.players[a].graveyard; });
        test("library", [&](GameState& t) { t.players[a].library = e.players[a].library; });
        test("opponent", [&](GameState& t) { t.players[1 - a] = e.players[1 - a]; });
        test("battlefield", [&](GameState& t) { delayeddeath::ImportBattlefield(t, e); });
        test("exile", [&](GameState& t) { t.exile = e.exile; });
        test("player-zones-kept", [&](GameState& t)
        {
            Player p = e.players[a];
            p.hand = t.players[a].hand; p.graveyard = t.players[a].graveyard; p.library = t.players[a].library;
            t.players[a] = p;
        });
        test("state-scalars", [&](GameState& t)
        {
            GameState x = e;
            x.players = t.players; delayeddeath::ImportBattlefield(x, t); x.exile = t.exile;
            t = x;
        });
        for (const Permanent& p : e.battlefield)
        {
            test(("#" + std::to_string(p.card.m_number)).c_str(), [&](GameState& t)
            { for (Permanent& q : t.battlefield) { if (q.card.m_number == p.card.m_number) { q = delayeddeath::ImportPermanent(t, e, p); } } });
        }
        if (EnvOn("MTG_ORACLE_GAP_FIELD_DUMP"))   // DIAGNOSTIC: the scalar fields of every differing permanent
        {
            auto dump = [](const Permanent& p)
            {
                char b[512];
                std::snprintf(b, sizeof b, "ctl%d own%d tap%d tok%d new%d anim%d hold%d skip%d etbtap%d echo%d"
                              " dmg%d pt%d/%d eq%d au%d pair%d chg%d stor%d ice%d age%d fade%d cby%d lx%d ctr{%s}"
                              " cardnum%d",
                              p.controller_index, p.owner_index, p.tapped, p.is_token, p.entered_this_turn,
                              p.is_animated, p.storage_hold_this_turn, p.skip_next_untap, p.etb_tap_pending,
                              p.echo_resolved, p.damage, p.temp_power_bonus, p.temp_tough_bonus, p.equipped_to,
                              p.aura_attached_to, p.paired_with, p.charge_counters, p.storage_counters,
                              p.ice_counters, p.age_counters, p.fade_counters, p.created_by_number,
                              p.linked_exile_number, p.counters.KeyFragment().c_str(), p.card.m_number);
                return std::string(b);
            };
            for (std::size_t i = 0; i < e.battlefield.size() && i < o.battlefield.size(); ++i)
            {
                const std::string de = dump(e.battlefield[i]), dd = dump(o.battlefield[i]);
                add("[" + std::to_string(i) + "] " + e.battlefield[i].card.m_name.str() + " E{" + de + "}"
                    + (de == dd && e.battlefield[i].card.m_name == o.battlefield[i].card.m_name
                           ? std::string(" O=same")
                           : " O " + o.battlefield[i].card.m_name.str() + "{" + dd + "}"));
            }
        }
        add("core keys differ in a field not listed here (engine graft that equalizes: "
            + (hit.empty() ? std::string("none") : hit) + ")");
    }
    add("float engine " + PoolText(e.floating_mana, e.floating_haste_c) + " oracle " + PoolText(o.floating_mana, o.floating_haste_c));
    return s;
}

std::string DropText(const std::vector<std::string>& c, const std::vector<std::string>& a)
{
    std::string s;
    for (const std::string& x : c) { s += (s.empty() ? "" : ", ") + std::string("cast ") + x; }
    for (const std::string& x : a) { s += (s.empty() ? "" : ", ") + std::string("act ") + x; }
    return s;
}

// The resources o has that e does not, as text and as a class.
Cls DominanceClass(const Res& o, const Res& e, bool pre, std::string* what)
{
    Cls worst = C_DOM_LAND;
    auto rank = [](Cls c)
    {
        switch (c)
        {
            case C_DOM_CREATURE: return 5;
            case C_DOM_ONESHOT:  return 4;
            case C_DOM_HASTE:    return 3;
            case C_DOM_LIFE:     return 2;
            case C_DOM_OTHER:    return 1;
            default:             return 0;
        }
    };
    for (const auto& kv : o)
    {
        const std::string& k = kv.first;
        const int d = kv.second - Get(e, k);
        if (d <= 0) { continue; }
        Cls c = C_DOM_OTHER;
        std::string w;
        if (k.rfind("U:", 0) == 0)
        {
            const std::string body = k.substr(2);
            const std::string name = body.substr(0, body.find('|'));
            const bool crea = body.find("|C|") != std::string::npos;
            const bool newb = body.find("|new|") != std::string::npos;
            const CardDefinition* d0 = CardDatabase::Instance().Lookup(name);
            const bool oneshot = d0 != nullptr && IsPaySacSource(*d0);
            if (oneshot)                   { c = C_DOM_ONESHOT;  w = "keeps " + name; }
            else if (crea && pre && !newb) { c = C_DOM_CREATURE; w = "keeps " + name + " untapped (attacker)"; }
            else                           { c = C_DOM_LAND;     w = "keeps " + name + " untapped"; }
            if (d > 1) { w += " x" + std::to_string(d); }
        }
        else if (k.rfind("H:", 0) == 0) { c = C_DOM_HASTE; w = "haste on " + k.substr(2, k.find('|') - 2); }
        else if (k == "L:life")          { c = C_DOM_LIFE;  w = "+" + std::to_string(d) + " life"; }
        else if (k == "O:opp")           { c = C_DOM_LIFE;  w = "opponent -" + std::to_string(d) + " life"; }
        else if (k == "E:energy")        { c = C_DOM_OTHER; w = "+" + std::to_string(d) + " energy"; }
        else                             { c = C_DOM_OTHER; w = "+" + std::to_string(d) + " " + k; }
        if (what != nullptr) { *what += (what->empty() ? "" : "; ") + w; }
        if (rank(c) > rank(worst)) { worst = c; }
    }
    return worst;
}

// DropVerdict's capture (unit tests): while set, Emit records the class here instead of counting or printing.
thread_local std::vector<std::string>* t_emit_capture = nullptr;
// Prefixed to every flag's detail: where inside a macro the audited plan sits (a combo route's link).
thread_local const std::string* t_emit_prefix = nullptr;

void Emit(Cls c, const GameState& root, bool pre, const TurnSolver::Plan& plan, const std::string& detail)
{
    if (t_emit_capture != nullptr) { t_emit_capture->push_back(kClsName[c]); return; }
    // Past the decision budget a verdict may rest on a search the budget cut, so it is no verdict (DecisionCap).
    std::string conv;
    if (c != C_CAPPED_DECISION && DecisionOut())
    {
        conv = DecisionCapLabel() + " spent; the search behind this verdict may be cut. Would-be " + kClsName[c] + ": ";
        c = C_CAPPED_DECISION;
    }
    if (!Count(c)) { return; }
    std::lock_guard<std::mutex> lk(g_print_mu);
    std::fprintf(stderr, "[mana-oracle] %s %s plan={%s} | %s%s | %s\n", kClsName[c], Ctx(root, pre).c_str(),
                 PlanText(plan).c_str(), t_emit_prefix != nullptr ? t_emit_prefix->c_str() : "", (conv + detail).c_str(),
                 BoardText(root).c_str());
}

// A plan's casts permuted (searched_order: the apply casts them in vector order).
// One action as text: what it is, and every choice that makes two actions on the same card differ.
std::string ActionKey(const Action& x)
{
    std::string t = std::string(KindText(x.kind)) + ":" + x.card_name.str();
    if (x.chosen_x > 0)        { t += "(x" + std::to_string(x.chosen_x) + ")"; }
    if (x.enchant_target > 0)  { t += "->" + std::to_string(x.enchant_target); }
    if (!x.tutor_target.empty()) { t += ">" + x.tutor_target; }
    if (x.sac_source_id > 0)   { t += "@" + std::to_string(x.sac_source_id); }
    return t;
}

// Every other order of a plan's casts -- and, with `with_acts`, of its activations too (the land
// drop and a sacrifice-a-land cast keep their places). Bound the number of DISTINCT orders, rather
// than the number of actions: repeated copies of a card do not add any order to try. Six different
// actions still exceed the bound; six actions with two repeated pairs can be checked exactly.
// `max_distinct`: the bound. A YES search (does another order pay?) keeps the small default; the PHANTOM claim
// ("no order and no payment realises it", a NO claim that needs EVERY order) passes kPhantomOrderBound, because a
// six-action line with one repeated pair (360 orders) or six distinct actions (720) is the common Shadowborn shape
// and stopping short of it left ~1,650 per 5,000 games without a verdict (UNMODELED "too many actions"). The
// per-decision work budget (MTG_MANA_ORACLE_DECISION_S) still bounds the cost: past it the verdict is
// CAPPED-DECISION, never a claim.
constexpr std::size_t kPhantomOrderBound = 5040;   // seven distinct movable actions
constexpr std::size_t kPhantomClassBound = 40320;  // the fold-class walk's (OtherOrders): eight distinct positional actions

// THE TRAILING-ACTIVATION FOLD (item 5f, Jumbo seed 30094355 T4). An order variant is applied on the explicit
// route (Plan::searched_order), and outside the viewer's human sequence (human_action_order / human_sequence, the
// only route that dispatches an activation inline at its vector position) that route walks the vector's CASTS --
// CastFromHand, an ordered Garth copy, a Vial put -- in order and runs every board activation in the TRAILING PASS
// after them, in the activations' own relative order (or the provider's rank). So two orders with the same casts
// in the same order and the same activations in the same order are ONE apply, whatever their interleaving, and an
// order search permuting both (OtherOrders with_acts) repeats each realisation C(n, k) times: the T&N + Chariot +
// Finale + Greaves + Arbor Elf + two equips plan's 5,039 orders are 240 distinct applies. Folded: one order per
// class, the FIRST one the permutation walk meets (so the walk's first hit, and the order its APPLY-DROP-ORDER
// names, are unchanged). Garth stays positional (GarthOrderedEnabled puts it in the cast walk). A sound identity
// fold, default ON; MTG_ORACLE_ORDER_FOLD=0 restores the unfolded walk, MTG_ORACLE_ORDER_FOLD_CHECK=1 realises
// every folded order too and aborts on any difference from its class's order (AuditPlan's orders loop).
bool OrderFoldOn()
{
    static const bool v = EnvOn("MTG_ORACLE_ORDER_FOLD", true);
    return v;
}
bool OrderFoldCheck()
{
    static const bool v = EnvOn("MTG_ORACLE_ORDER_FOLD_CHECK");
    return v;
}
bool OrderFoldTrailing(const Action& a)
{
    return TurnSolver::IsTrailingActivation(a.kind) && a.kind != Action::Kind::GarthActivate;
}

std::vector<TurnSolver::Plan> OtherOrders(const TurnSolver::Plan& plan, bool with_acts = false,
                                          bool* all_tried = nullptr, std::size_t max_distinct = 180,
                                          bool fold = false,
                                          std::vector<std::vector<TurnSolver::Plan>>* folded = nullptr)
{
    const std::size_t kMaxDistinctOrders = max_distinct; // default: bounded near the old five-action ceiling (120)
    // MTG_ORACLE_WALK_BOUND_TEST=<n> (DIAGNOSTIC ONLY): the PHANTOM walk's FULL-order bound drops to n while its
    // fold-class walk keeps kPhantomOrderBound, so plans the full walk completes go through the class walk instead
    // -- the check that the class walk reaches the same verdicts (compare a batch's PHANTOM / ORDER counts).
    static const std::size_t s_walk_test = []
    { const char* v = std::getenv("MTG_ORACLE_WALK_BOUND_TEST"); return v != nullptr ? std::size_t(std::strtoull(v, nullptr, 10)) : std::size_t(0); }();
    std::vector<TurnSolver::Plan> out;
    std::vector<std::size_t> slots;
    for (std::size_t i = 0; i < plan.actions.size(); ++i)
    {
        const Action& a = plan.actions[i];
        if (a.kind == Action::Kind::PlayLand || a.sacrifice_land) { continue; }
        if (a.kind == Action::Kind::CastFromHand || with_acts) { slots.push_back(i); }
    }
    fold = fold && with_acts && OrderFoldOn() && !plan.human_action_order && !plan.human_sequence;
    const std::size_t full_bound = (s_walk_test != 0 && max_distinct == kPhantomOrderBound && fold) ? s_walk_test : kMaxDistinctOrders;
    std::vector<std::string> keys;
    std::map<std::string, std::size_t> copies;
    std::size_t distinct = 1;
    for (const std::size_t slot : slots)
    {
        const std::string key = ActionKey(plan.actions[slot]);
        keys.push_back(key);
        const std::size_t count = ++copies[key];
        distinct = distinct * keys.size() / count; // exact multiset-permutation recurrence
        if (distinct > full_bound) { break; }
    }
    const bool complete = distinct <= full_bound;
    if (all_tried != nullptr) { *all_tried = complete; }
    if (slots.size() >= 2 && !complete && fold)
    {
        // THE FOLD-CLASS WALK (item 6, Shadowborn seed 30043153 T1: Thrumming Stone + 2 Apostles + 2 Rituals + Diabolic
        // Intent + suspend Lotus Bloom + the Apostle activation, 10,080 orders but 1,260 apply classes). The bound is
        // on the orders WALKED, and under the trailing-activation fold above only one order per class is ever applied,
        // so a plan whose CLASS count fits the bound can be searched in full: walk the casts' (positional) multiset
        // orders times the trailing activations' multiset orders, each class realised once by its representative
        // (positional items in the plan's positional slots, trailing ones in its trailing slots). The original's own
        // class is skipped (it realises exactly as the plan, which the caller has already applied). Only reached where
        // the full walk exceeds the bound, so every plan the full walk completes is untouched. Sound by the fold's own
        // argument; MTG_ORACLE_ORDER_FOLD=0 turns both off.
        // The class walk's own bound: a PHANTOM walk takes kPhantomClassBound (eight distinct positional actions);
        // the per-decision work budget still bounds the cost, past it the verdict is CAPPED-DECISION, never a claim.
        const std::size_t class_bound = max_distinct == kPhantomOrderBound ? kPhantomClassBound : kMaxDistinctOrders;
        while (keys.size() < slots.size()) { keys.push_back(ActionKey(plan.actions[slots[keys.size()]])); }   // the count loop stops early
        std::vector<std::size_t> pos_at, trail_at;   // indices into `slots`
        for (std::size_t i = 0; i < slots.size(); ++i)
        { (OrderFoldTrailing(plan.actions[slots[i]]) ? trail_at : pos_at).push_back(i); }
        auto count_of = [&](const std::vector<std::size_t>& at)
        {
            std::map<std::string, std::size_t> c;
            std::size_t n = 1, len = 0;
            for (const std::size_t i : at)
            {
                ++len;
                n = n * len / ++c[keys[i]];
                if (n > class_bound) { return class_bound + 1; }
            }
            return n;
        };
        const std::size_t np = count_of(pos_at), nt = count_of(trail_at);
        if (np <= class_bound && nt <= class_bound && np * nt <= class_bound)
        {
            if (all_tried != nullptr) { *all_tried = true; }
            g_order_fold_class_walk.fetch_add(1, std::memory_order_relaxed);
            const auto by_key = [&](std::size_t a, std::size_t b) { return keys[a] < keys[b]; };
            std::vector<std::size_t> pp = pos_at, tp0 = trail_at;
            std::sort(pp.begin(), pp.end(), by_key);
            std::sort(tp0.begin(), tp0.end(), by_key);
            auto same = [&](const std::vector<std::size_t>& perm, const std::vector<std::size_t>& at)
            {
                for (std::size_t i = 0; i < at.size(); ++i) { if (keys[perm[i]] != keys[at[i]]) { return false; } }
                return true;
            };
            do
            {
                const bool pos_orig = same(pp, pos_at);
                std::vector<std::size_t> tp = tp0;
                do
                {
                    if (pos_orig && same(tp, trail_at)) { continue; }
                    TurnSolver::Plan p = plan;
                    for (std::size_t i = 0; i < pos_at.size(); ++i)   { p.actions[slots[pos_at[i]]]   = plan.actions[slots[pp[i]]]; }
                    for (std::size_t i = 0; i < trail_at.size(); ++i) { p.actions[slots[trail_at[i]]] = plan.actions[slots[tp[i]]]; }
                    p.searched_order = true;
                    if (folded != nullptr) { folded->emplace_back(); }
                    out.push_back(std::move(p));
                } while (std::next_permutation(tp.begin(), tp.end(), by_key));
            } while (std::next_permutation(pp.begin(), pp.end(), by_key));
            return out;
        }
    }
    if (slots.size() < 2 || !complete) { return out; }
    // The fold's class of an order: its casts in order, then its trailing activations in order.
    std::set<std::string> seen_class;
    std::map<std::string, std::size_t> class_at;   // class -> its order's index in `out` (the check's list)
    auto class_of = [&](const TurnSolver::Plan& p)
    {
        std::string pos, trail;
        for (const std::size_t slot : slots)
        {
            const Action& a = p.actions[slot];
            (OrderFoldTrailing(a) ? trail : pos) += ActionKey(a) + "\x1f";
        }
        return pos + "\x1e" + trail;
    };
    std::vector<std::size_t> perm(slots.size());
    for (std::size_t i = 0; i < perm.size(); ++i) { perm[i] = i; }
    const auto less_key = [&](std::size_t a, std::size_t b) { return keys[a] < keys[b]; };
    std::sort(perm.begin(), perm.end(), less_key);
    do
    {
        bool original = true;
        for (std::size_t i = 0; i < perm.size(); ++i)
        { if (keys[perm[i]] != keys[i]) { original = false; break; } }
        if (original) { continue; }
        TurnSolver::Plan p = plan;
        for (std::size_t i = 0; i < slots.size(); ++i) { p.actions[slots[i]] = plan.actions[slots[perm[i]]]; }
        p.searched_order = true;
        if (fold)
        {
            const std::string c = class_of(p);
            if (!seen_class.insert(c).second)
            {
                g_order_fold.fetch_add(1, std::memory_order_relaxed);
                if (folded != nullptr) { (*folded)[class_at[c]].push_back(std::move(p)); }
                continue;
            }
            class_at[c] = out.size();
            if (folded != nullptr) { folded->emplace_back(); }
        }
        out.push_back(p);
    } while (std::next_permutation(perm.begin(), perm.end(), less_key));
    return out;
}

// MTG_ORACLE_DOM_REVEAL_POINT (DEFAULT ON; =0 -> no reveal points recorded, the verdict as before; checker-only):
// see the reveal-point rule in AuditPlan.
bool RevealPointRuleOn()
{
    static const bool v = EnvOn("MTG_ORACLE_DOM_REVEAL_POINT", true);
    return v;
}

// The engine's own realisation of a plan (no hook: exactly what the search scores).
struct EngineReal
{
    GameState                st;
    std::vector<std::string> cast, act;
    std::shared_ptr<const RouteTape> route;   // a ComboRoute plan's recorded links (RouteTape)
    std::vector<int>         sweep_taps;               // Outcome::sweep_taps, for the engine's own line
    int                      presweep_life[2] = { 0, 0 };
    std::vector<GameState>   reveal_pts;               // RevealTrack::points of the engine's own apply
    bool Full() const { return cast.empty() && act.empty(); }
};
bool HasComboRoute(const TurnSolver::Plan& plan)
{
    for (const Action& a : plan.actions) { if (a.kind == Action::Kind::ComboRoute) { return true; } }
    return false;
}
EngineReal EngineApply(const GameState& root, bool pre, const TurnSolver::Plan& plan)
{
    EngineReal e{ root, {}, {}, nullptr };
    // A combo-route macro's links are recorded (RouteTape) so the audit can check each payment it made.
    std::shared_ptr<RouteTape> tape = HasComboRoute(plan) ? std::make_shared<RouteTape>() : nullptr;
    struct ApplyScope
    {
        std::vector<std::string>* saved_cast = g_play_dropped_cast_sink;
        std::vector<std::string>* saved_act = g_act_drop_sink;
        RouteTape* saved_tape = t_route_tape;
        RevealTrack* saved_reveal = t_reveal_track;
        std::vector<int>* saved_sweep_sink = g_endm1_sweep_tap_sink;
        const GameState* saved_sweep_target = g_endm1_sweep_tap_target;
        bool debug_incremented = false;
        ~ApplyScope()
        {
            t_reveal_track = saved_reveal;
            g_endm1_sweep_tap_sink = saved_sweep_sink;
            g_endm1_sweep_tap_target = saved_sweep_target;
            if (debug_incremented) { --g_tapdbg_oracle_apply; }
            t_route_tape = saved_tape;
            g_play_dropped_cast_sink = saved_cast;
            g_act_drop_sink = saved_act;
        }
    };
    static const bool s_tdbg = EnvOn("MTG_TAPDBG");
    static const bool s_prt = EnvOn("MTG_PAYRANK_TRACE");   // DIAGNOSTIC (ManaPayment.cpp TapForCostShared)
    if (s_prt)
    {
        std::lock_guard<std::mutex> lk(g_print_mu);
        std::fprintf(stderr, "[payrank] APPLY T%d m%d plan={%s} %s\n", root.turn_number, pre ? 1 : 2,
                     PlanText(plan).c_str(), BoardText(root).c_str());
    }
    {
        // A human priority boundary (or another exception) must not leave dangling pointers to e.
        ApplyScope restore;
        g_play_dropped_cast_sink = &e.cast;
        g_act_drop_sink = &e.act;
        t_route_tape = tape.get();
        if (s_tdbg)
        {
            std::string b;
            for (const Permanent& p : root.battlefield)
            {
                if (p.controller_index != root.active_player_index) { continue; }
                b += " #" + std::to_string(p.card.m_number) + (p.tapped ? "T" : "") + "c" + std::to_string(p.charge_counters);
            }
            std::string h;
            for (const Card& c : root.ActivePlayer().hand) { h += " " + std::to_string(c.m_number); }
            std::fprintf(stderr, "[tapdbg] ORACLE-ENGINE-APPLY T%d plan={%s} root:%s hand:%s float=%d/%d/%d/%d/%d/%d pre=%d spells=%d\n",
                         root.turn_number, PlanText(plan).c_str(), b.c_str(), h.c_str(), root.floating_mana.white,
                         root.floating_mana.blue, root.floating_mana.black, root.floating_mana.red, root.floating_mana.green,
                         root.floating_mana.colorless, pre ? 1 : 0, root.spells_cast_this_turn);
            ++g_tapdbg_oracle_apply;
            restore.debug_incremented = true;
        }
        // The end-of-main-1 sweep's taps on the engine's own line (Outcome::sweep_taps), for the sweep-undone cover.
        g_endm1_sweep_tap_sink   = &e.sweep_taps;
        g_endm1_sweep_tap_target = &e.st;
        linepay::CtxScope _linepay_ctx(e.st, 3);   // MTG_LINEPAY_PROBE: frames of the oracle's engine apply count as "oracle"
        // The reveal points of the engine's own line (RevealTrack; MTG_ORACLE_DOM_REVEAL_POINT), for the DOMINATED verdict.
        RevealTrack rt;
        if (RevealPointRuleOn()) { rt.target = &e.st; t_reveal_track = &rt; }
        AuditApply(e.st, plan, pre);
        t_reveal_track = restore.saved_reveal;
        e.reveal_pts = std::move(rt.points);
        if (!e.sweep_taps.empty()) { e.presweep_life[0] = g_endm1_presweep_life[0]; e.presweep_life[1] = g_endm1_presweep_life[1]; }
    }
    if (s_tdbg)
    {
        std::string b;
        for (const Permanent& p : e.st.battlefield)
        {
            if (p.controller_index != e.st.active_player_index) { continue; }
            b += " #" + std::to_string(p.card.m_number) + (p.tapped ? "T" : "") + "c" + std::to_string(p.charge_counters);
        }
        std::fprintf(stderr, "[tapdbg] ORACLE-ENGINE-APPLY END board:%s float=%d/%d/%d/%d/%d/%d\n", b.c_str(),
                     e.st.floating_mana.white, e.st.floating_mana.blue, e.st.floating_mana.black,
                     e.st.floating_mana.red, e.st.floating_mana.green, e.st.floating_mana.colorless);
    }
    e.route = std::move(tape);
    return e;
}

// A plan's ACTIONS as a set (order, and an order variant's searched_order, ignored) plus its land:
// two plans with the same key offer the search the same option.
std::string SiblingKey(const TurnSolver::Plan& p)
{
    std::vector<std::string> a;
    for (const Action& x : p.actions) { a.push_back(ActionKey(x)); }
    std::sort(a.begin(), a.end());
    std::string k = !p.land_decided ? "land?" : ("land=" + p.land_to_play);
    for (const std::string& t : a) { k += "|" + t; }
    return k;
}

// A fixed sacrifice-victim policy can require a hand creature to be cast before
// the spell that eats it. Reordering that spell ahead of the creature may still
// be rules-legal by sacrificing a different battlefield creature, but it is a
// different victim choice, not an alternate payment/order of this searched line.
// Shadowborn's Apostle-before-Culling policy is one such case (seed 30075090).
bool ViolatesHandSacVictimOrder(const TurnSolver::Plan& p)
{
    std::set<std::string> earlier_casts;
    for (const Action& a : p.actions)
    {
        if (a.kind != Action::Kind::CastFromHand) { continue; }
        if (!a.trick_hand_target.empty() && a.def != nullptr
            && a.def->params.sac_additional_creature
            && earlier_casts.count(a.trick_hand_target) == 0)
        { return true; }
        earlier_casts.insert(a.card_name.str());
    }
    return false;
}

// The hand cards a plan means to use (a cast, a Vial put, a put-from-hand).
std::multiset<std::string> PlanHandCards(const TurnSolver::Plan& p)
{
    std::multiset<std::string> m;
    for (const Action& x : p.actions)
    {
        if (x.kind == Action::Kind::CastFromHand || x.kind == Action::Kind::ActivateVial
            || x.kind == Action::Kind::PutFromHandAbility)
        { m.insert(x.card_name.str()); }
    }
    return m;
}

// ---- ENUM-GAP: what a paying realisation of a gate-rejected plan must show (EnumGapPlan) ----------------------------
// The hand cards a line really USED -- cast, put, pitched: LeftHand less any card that went back to the LIBRARY.
// NivMizzetCombo seed 1100005 gi4 T3: Brainstorm put the plan's Generator Servant back, its breakpoint continuation cast
// Izzet Signet instead, and "left the hand" read the Servant as cast.
std::multiset<std::string> UsedFromHand(const GameState& root, const GameState& fin)
{
    const int a = fin.active_player_index;
    std::multiset<int> now, lib;
    for (const Card& c : fin.players[a].hand) { now.insert(c.m_number); }
    // (RawAt: identities only, and the oracle is no game decision -- see Library.h's index-carry note.)
    const Library& fl = fin.players[a].library;
    for (std::size_t i = 0; i < fl.size(); ++i) { lib.insert(fl.RawAt(i).m_number); }
    std::multiset<std::string> out;
    for (const Card& c : root.players[root.active_player_index].hand)
    {
        auto it = now.find(c.m_number);
        if (it != now.end()) { now.erase(it); continue; }
        auto jt = lib.find(c.m_number);
        if (jt != lib.end()) { lib.erase(jt); continue; }
        out.insert(c.m_name.str());
    }
    return out;
}

// HIDDEN INFORMATION. The cards a realisation took off the TOP of the library -- the root library's leading cards
// that are gone at the end, up to the first one still there: a reveal, a dig or a draw takes them in order, a search
// (a fetch land, Rampant Growth) takes its card from anywhere. A payment that taps one of those spent mana no player
// could plan on when the plan was chosen, because the library's ORDER is hidden (a top card Courser of Kruphix
// reveals is not). Selesnya / Landfall eg1, 11 ENUM-GAPs: Genesis Wave, then Feed the Clan / Rampant Growth off the
// lands the Wave put onto the battlefield (Forest #21, Brushland #19, Wirewood Lodge #60...). `what`: the card.
static bool s_run_wrap()
{
    static const bool v = EnvOn("MTG_ORACLE_HIDDEN_SCALED", true);
    return v;
}
// The cards a realisation ending on `end` took off the TOP of the library since `root` (a draw, a reveal, a look --
// never a search, which takes its card from inside the library): TapsHiddenCard's test, shared with the DOMINATED
// verdict's reveal rule (AuditPlan). Empty when the library did not shrink.
std::set<int> TopTakenSet(const GameState& root, const GameState& end)
{
    const int a = root.active_player_index;
    const Library& lib0 = root.players[a].library;
    const Library& lib1 = end.players[a].library;
    if (lib1.size() >= lib0.size()) { return {}; }
    std::set<int> still;
    for (std::size_t i = 0; i < lib1.size(); ++i) { still.insert(lib1.RawAt(i).m_number); }
    std::set<int> top;
    for (std::size_t i = 0; i < lib0.size() && still.count(lib0.RawAt(i).m_number) == 0; ++i)
    { top.insert(lib0.RawAt(i).m_number); }
    // (MTG_ORACLE_HIDDEN_SCALED=0 also drops this run test.)
    // A LOOK AT THE TOP N whose rest goes to the BOTTOM (Turntimber Symbiosis's seven) leaves the first looked-at card
    // still in the library, so the run above stops at once. When the end library still STARTS with an unbroken run
    // of the root library from some depth j (nothing shuffled it), every card above j was taken off the top: a draw,
    // a reveal, a look -- never a search, which takes its card from inside the run and leaves the top in place.
    {
        static const bool s_run = EnvOn("MTG_ORACLE_HIDDEN_SCALED", true);
        const std::size_t m = s_run ? std::min<std::size_t>(4, lib1.size()) : 0;
        for (std::size_t j = 0; m > 0 && j + m <= lib0.size() && j < 64; ++j)
        {
            bool run = true;
            for (std::size_t q = 0; q < m && run; ++q) { run = lib0.RawAt(j + q).m_number == lib1.RawAt(q).m_number; }
            if (!run) { continue; }
            for (std::size_t i = 0; i < j; ++i) { top.insert(lib0.RawAt(i).m_number); }
            break;
        }
    }
    // ...and when the reveals WRAPPED the library (a long Thrumming Stone ripple chain reveals four cards per Apostle
    // and puts the rest on the bottom, so it cycles a ~50-card library and the end library starts with cards it
    // already put back: no unbroken run from any depth survives). With no SHUFFLE the end library is still the root
    // library's order with cards taken out, ROTATED -- each reveal moves its top cards to the bottom in reveal order --
    // so its cards' root positions ascend with at most one wrap. A search shuffles (Diabolic Intent, a fetch land),
    // which breaks that order, so a library that keeps it lost every missing card off the TOP. Shadowborn gate
    // sb-D2-20261114, ENUM-GAP s30055462 T3 {Ritual, Stone, Apostle, Ritual, Stone}: the second hand Ritual's ripple
    // cast a library Ritual after the Apostles' chain had cycled the library, and the second Stone's {5} was paid
    // from that hidden float. (MTG_ORACLE_HIDDEN_SCALED=0 also drops this test.)
    if (s_run_wrap() && top.empty() && lib1.size() >= 4)
    {
        std::unordered_map<int, std::size_t> pos;
        for (std::size_t i = 0; i < lib0.size(); ++i) { pos.emplace(lib0.RawAt(i).m_number, i); }
        bool ok = true;
        int wraps = 0;
        std::size_t first = 0, prev = 0;
        for (std::size_t q = 0; q < lib1.size() && ok; ++q)
        {
            const auto it = pos.find(lib1.RawAt(q).m_number);
            if (it == pos.end()) { ok = false; break; }
            if (q == 0) { first = it->second; }
            else if (it->second < prev) { ++wraps; }
            prev = it->second;
        }
        ok = ok && (wraps == 0 || (wraps == 1 && prev < first));
        if (ok)
        {
            for (std::size_t i = 0; i < lib0.size(); ++i)
            { if (still.count(lib0.RawAt(i).m_number) == 0) { top.insert(lib0.RawAt(i).m_number); } }
        }
    }
    if (!top.empty() && LibraryTopLookable(root)) { top.erase(lib0.RawAt(0).m_number); }
    return top;
}

bool TapsHiddenCard(const GameState& root, const Outcome& o, std::string* what)
{
    const int a = root.active_player_index;
    const Library& lib0 = root.players[a].library;
    const Library& lib1 = o.St().players[a].library;
    // A cascade / reveal / ripple free cast came from the library's top.
    // Keep that provenance in the hook: a later Creative Technique or tutor
    // shuffle defeats the root/end-library order comparison below. A
    // Sakashima's Protege revealed by the first cast can copy an entered
    // Mountain and pay the second cast, but the first plan cannot know that.
    for (int n : o.top_free_casts)
    {
        if (LibraryTopLookable(root) && lib0.size() > 0 && n == lib0.RawAt(0).m_number) { continue; }
        for (const PayOption& p : o.script)
        {
            for (const TurnSolver::PreTap& t : p.taps)
            {
                if (t.num != n) { continue; }
                if (what != nullptr) { *what = t.name + "#" + std::to_string(n) + " (free-cast from the top)"; }
                return true;
            }
        }
        for (const Card& c : o.St().players[a].graveyard)
        {
            if (c.m_number != n) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || d->params.ritual_floating_mana <= 0) { continue; }
            if (what != nullptr) { *what = c.m_name.str() + "#" + std::to_string(n) + " (a ritual rippled off the top)"; }
            return true;
        }
    }
    if (lib1.size() >= lib0.size()) { return false; }
    const std::set<int> top = TopTakenSet(root, o.St());
    if (top.empty()) { return false; }
    for (const PayOption& p : o.script)
    {
        for (const TurnSolver::PreTap& t : p.taps)
        {
            if (top.count(t.num) == 0) { continue; }
            if (what != nullptr) { *what = t.name + "#" + std::to_string(t.num); }
            return true;
        }
    }
    // ...or a RITUAL taken off the top and cast for free (Thrumming Stone's ripple): its floating mana is the hidden
    // card's exactly as a tapped one's is. Shadowborn gate sb-victimclaim-20261110, ENUM-GAP s30028086 T3 {Apostle +
    // Thrumming Stone + Dark Ritual} off two Swamps: the hand Ritual's ripple revealed and cast a library Dark Ritual,
    // and Thrumming Stone's {5} was paid from the float only that hidden Ritual made.
    for (const Card& c : o.St().players[a].graveyard)
    {
        if (top.count(c.m_number) == 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->params.ritual_floating_mana <= 0) { continue; }
        if (what != nullptr) { *what = c.m_name.str() + "#" + std::to_string(c.m_number) + " (a ritual cast off the top)"; }
        return true;
    }
    // ...or a SCALED dork's tap that COUNTED such a card (StompySurprise mana-clean pass 1, 302 of 459 ENUM-GAPs,
    // seed 30008581 T4 {Craterhoof + Turntimber Symbiosis}): Turntimber Symbiosis puts a Priest of Titania off the
    // top seven, and the other Priest then taps for one Elf more than the board held when the plan was chosen --
    // Craterhoof's eighth mana is the hidden card's, exactly as if it had been tapped itself.
    // MTG_ORACLE_HIDDEN_SCALED (DEFAULT ON; =0 only a tapped hidden card is hidden): audit-only.
    static const bool s_hidden_scaled = EnvOn("MTG_ORACLE_HIDDEN_SCALED", true);
    for (int n : o.scaled_counted)
    {
        if (!s_hidden_scaled) { break; }
        if (top.count(n) == 0) { continue; }
        if (what != nullptr)
        {
            std::string nm = "#" + std::to_string(n);
            for (const Permanent& q : o.St().battlefield) { if (q.card.m_number == n) { nm = q.card.m_name.str() + nm; break; } }
            *what = nm + " (counted by a scaled dork's tap)";
        }
        return true;
    }
    return false;
}

// A LAND DROP THE PLAN DID NOT MAKE. A plan decides its land (`land=X`, or `no land`); a breakpoint's continuation,
// re-solved inside the apply, may then play a land from hand itself. Mana from that land is the continuation's, not
// the plan's: the plan with that land drop is its own entry of the observe-mode enumeration, checked on its own.
// NivMizzetCombo seed 1100005 gi4 T3, "no land + Izzet Signet + crack Generator Servant + Servant + Curiosity +
// Brainstorm": after Brainstorm the continuation played Island #19, and the Island paid for the plan's own Curiosity.
// True (and `what` = the land, `land` = its name) when the script taps a land card from the root hand other than the
// plan's own drop. A plan whose land is left to the heuristic (`land_decided` false) is not asked.
bool TapsContinuationLand(const GameState& root, const TurnSolver::Plan& plan, const Outcome& o, std::string* what,
                          std::string* land, int* num = nullptr)
{
    if (!plan.land_decided) { return false; }
    std::map<int, std::string> hand_lands;
    for (const Card& c : root.players[root.active_player_index].hand)
    {
        if (PlayableAsLand(CardDatabase::Instance().LookupCached(c))) { hand_lands[c.m_number] = c.m_name.str(); }
    }
    if (hand_lands.empty()) { return false; }
    int own = plan.land_to_play.empty() ? 0 : 1;   // copies of the plan's own land the script may tap
    std::set<int> seen;
    for (const PayOption& p : o.script)
    {
        for (const TurnSolver::PreTap& t : p.taps)
        {
            const auto it = hand_lands.find(t.num);
            if (it == hand_lands.end() || !seen.insert(t.num).second) { continue; }
            if (own > 0 && it->second == plan.land_to_play) { --own; continue; }
            if (what != nullptr) { *what = t.name + "#" + std::to_string(t.num); }
            if (land != nullptr) { *land = it->second; }
            if (num != nullptr) { *num = t.num; }
            return true;
        }
    }
    return false;
}

// One apply of `plan` on a copy of `root` with exactly this payment script and nothing past it. True when it ran to
// the end -- no frontier, no refused tap, every entry consumed, no drop -- with `out` the board it ended on.
bool ReplayScript(const GameState& root, bool pre, const TurnSolver::Plan& plan, const std::vector<PayOption>& script,
                  GameState& out)
{
    out = root;
    Hook h;
    h.target = &out;
    h.script = script;
    std::vector<std::string> cast_drops, act_drops;
    std::vector<std::string>* saved_cast = g_play_dropped_cast_sink;
    std::vector<std::string>* saved_act  = g_act_drop_sink;
    g_play_dropped_cast_sink = &cast_drops;
    g_act_drop_sink          = &act_drops;
    Hook* const saved_hook = t_hook;
    t_hook = &h;
    AuditApply(out, plan, pre);
    t_hook = saved_hook;
    g_play_dropped_cast_sink = saved_cast;
    g_act_drop_sink          = saved_act;
    ++t_dec_applies;
    g_applies.fetch_add(1, std::memory_order_relaxed);
    return h.tap_error.empty() && !h.frontier && h.next == script.size() && cast_drops.empty() && act_drops.empty();
}

// ReplayScript with the reveal points of the replay recorded (RevealTrack): `points` gets every board on which the
// replayed line first paid after a draw or a reveal.
bool ReplayScriptRevealPoints(const GameState& root, bool pre, const TurnSolver::Plan& plan,
                              const std::vector<PayOption>& script, GameState& out, std::vector<GameState>& points)
{
    RevealTrack rt;
    rt.target = &out;
    RevealTrack* const saved = t_reveal_track;
    t_reveal_track = &rt;
    const bool ok = ReplayScript(root, pre, plan, script, out);
    t_reveal_track = saved;
    points = std::move(rt.points);
    return ok;
}

// A CONTINUATION LAND PAID A CAST THE DECK'S PROVIDER REFUSES THERE. The ENUM-GAP pass's paying realisation of a
// `no land` plan may play a land from hand inside a breakpoint (the land the reveal let it choose) and pay a LATER
// cast of the plan with it. The engine reaches that line only as the breakpoint's continuation `land=X + <cast>`, and
// the enumerator's one cast choke point (CollectActions) asks the deck's provider first whether a FLOOD ENGINE -- a
// DrawUntilNonland card, a cascade / retrace card, a shuffle-reveal or exile-until-nonland -- may be cast at all
// (DecisionProvider::ShouldCastDrawEngine). Treasure Hunt's provider refuses one once the land drop is spent with
// no outlet for the lands it draws (THStrictFlood, the USER's "don't play a land BEFORE Treasure Hunt / Throes":
// docs/design/treasure-hunt-land-rule-provider.md). A provider prune that restricts the options is no mana gate, so
// such a realisation is no option a mana gate kept off the menu. Treasure Hunt gate (gi 100000-119999), 2026-11-27:
// 70+ of 76 ENUM-GAPs were {no land + Treasure Hunt + Treasure Hunt} (s30100161 T3: the second Treasure Hunt off
// Temple of Epiphany + a Ferrous Lake played after the first resolved, no Land's Edge or Reliquary Tower out).
// True (and `what` = the cast) when the payment of the script that first taps card `land_num` pays a flood-engine
// cast the provider refuses on the board that payment is asked on (a replay of the script up to that payment).
// MTG_ORACLE_EG_PROVIDER_PRUNE (DEFAULT ON; =0 -> not asked, the verdict as before).
bool ContLandCastProviderPruned(const GameState& root, bool pre, const TurnSolver::Plan& plan, const Outcome& o,
                                int land_num, std::string* what)
{
    // Read per call (not cached), so a unit test can pin it either way: the oracle is a checker, never a hot path.
    if (!EnvOn("MTG_ORACLE_EG_PROVIDER_PRUNE", true)) { return false; }
    std::size_t j = o.script.size();
    for (std::size_t i = 0; i < o.script.size() && j == o.script.size(); ++i)
    {
        for (const TurnSolver::PreTap& t : o.script[i].taps) { if (t.num == land_num) { j = i; break; } }
    }
    if (j == o.script.size()) { return false; }
    GameState copy = root;
    GameState fs;
    Hook h;
    h.target  = &copy;
    h.script.assign(o.script.begin(), o.script.begin() + static_cast<std::ptrdiff_t>(j));
    h.f_state = &fs;
    std::vector<std::string> cast_drops, act_drops;
    std::vector<std::string>* saved_cast = g_play_dropped_cast_sink;
    std::vector<std::string>* saved_act  = g_act_drop_sink;
    g_play_dropped_cast_sink = &cast_drops;
    g_act_drop_sink          = &act_drops;
    Hook* const saved_hook = t_hook;
    t_hook = &h;
    AuditApply(copy, plan, pre);
    t_hook = saved_hook;
    g_play_dropped_cast_sink = saved_cast;
    g_act_drop_sink          = saved_act;
    ++t_dec_applies;
    g_applies.fetch_add(1, std::memory_order_relaxed);
    // The frontier must be the payment of a SPELL (not a tap-ahead or a tap choice), asked on a board where the land
    // is in play: the replayed prefix is the same script, so it is the same board the realisation paid on.
    if (!h.tap_error.empty() || !h.frontier || !h.f_has_spell || h.f_tapahead > 0 || h.f_tapchoice > 0) { return false; }
    bool land_in_play = false;
    for (const Permanent& p : fs.battlefield) { if (p.card.m_number == land_num) { land_in_play = true; break; } }
    if (!land_in_play) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(h.f_spell);
    if (d == nullptr) { return false; }
    // The flood-engine set, exactly as CollectActions' gate names it (TurnSolver.cpp, "Flood-engine gate").
    const bool flood = d->tmpl == CardTemplate::DrawUntilNonland || d->params.cascade_max_mv > 0 || d->params.retrace
                    || d->params.shuffle_reveal_freecast || d->params.etb_exile_until_nonland;
    if (!flood || ResolveProvider(fs).ShouldCastDrawEngine(fs, fs.active_player_index, *d)) { return false; }
    if (what != nullptr) { *what = h.f_spell.m_name.str(); }
    return true;
}

// THE ACTIONS A REALISATION REALLY PERFORMED. An apply can skip an action and report no drop: a TapForTokenPay or an
// AnimateLand whose source a scripted payment had tapped (ApplyPlanDirect's trailing pass `break`s on a stale source --
// Slivers eg1, 34 ENUM-GAPs: Sliver Hive's {5},{T} after the Hive paid Plated Sliver), an equip onto the creature the
// Equipment's own entry trigger attached it to (Sigarda's Aid -- Colossus Hammer, 4), a cast a breakpoint's
// continuation replaced (Brainstorm put the card back -- NivMizzetCombo, 2). Such an outcome realises the plan WITHOUT
// that action, paid this way. Test: an action whose removal, replayed with the same payment script, ends on the same
// board -- exact identity, every resource, the floating pools, the whole script consumed -- did nothing here. Returns
// the plan less every such action (the plan itself when it performed them all), and -- `chain` -- every plan the
// removals passed through on the way, each realised by the same script on the same board.
// ACTIVATIONS BEFORE CASTS. Removal is one action at a time, so which goes first decides which plans the chain holds:
// a cast a continuation would re-make anyway also "does nothing", so trying the casts first can drop one copy of a
// card cast twice and reach a plan no enumeration offers. KittyEquipment mana-clean r2, 36 ENUM-GAPs: {Cathar's
// Shield, Sram, Sigarda's Aid, Bone Saw x2 + equip:Bone Saw} lost a Bone Saw first and then the equip (Aid had
// attached it), ending on {.. + one Bone Saw}; the menu holds {.. + Bone Saw x2}, the plan less the equip alone.
// `acts_first` = false: one pass in the plan's own order (how it always ran; the noop test takes both chains).
TurnSolver::Plan PerformedPlan(const GameState& root, bool pre, const TurnSolver::Plan& plan, const Outcome& o,
                               std::vector<TurnSolver::Plan>* chain = nullptr, bool acts_first = false)
{
    TurnSolver::Plan cur = plan;
    const std::uint64_t k0 = CoreKey(o.St(), /*canonical=*/false);
    const Res           r0 = Resources(o.St(), /*with_float=*/true);
    GameState out;
    for (int pass = acts_first ? 0 : 2; pass < 3; ++pass)
    {
        for (std::size_t i = 0; i < cur.actions.size();)
        {
            const Action& a = cur.actions[i];
            if (a.kind == Action::Kind::PlayLand || a.sacrifice_land
                || (pass < 2 && (a.kind == Action::Kind::CastFromHand) != (pass == 1))) { ++i; continue; }
            TurnSolver::Plan t = cur;
            t.actions.erase(t.actions.begin() + static_cast<std::ptrdiff_t>(i));
            if (ReplayScript(root, pre, t, o.script, out) && CoreKey(out, /*canonical=*/false) == k0
                && Resources(out, /*with_float=*/true) == r0)
            {
                cur = std::move(t);
                if (chain != nullptr) { chain->push_back(cur); }
                continue;
            }
            ++i;
        }
        if (acts_first && pass == 1) { break; }
    }
    return cur;
}

// A LAND AURA'S HOST IS A CHOICE OF THE PLAN, NOT A RESOURCE. A mana land Aura (Wild Growth, Fertile Ground, Trace of
// Abundance, Overgrowth) adds its bonus whenever its host is tapped for mana, so two boards that differ only in which
// land carries it make the same mana from the next untap on; this turn, what differs is whether the bonus is still
// available -- its host untapped. EDF seed 1100009 gi8 T2 (2 ENUM-GAPs): "Wild Growth on Brushland, then Cloud of
// Faeries" pays only Cloud-first, while the menu's Wild Growth on Adarkar Wastes pays Wild Growth off Brushland's {G}
// and Cloud off the Wastes' {U}+{G} and ends with a land more untapped. USER: "With Adarkar Wastes and Brushland you
// would play Wild Growth first ... I see no need to change the order for that case".
bool IsManaLandAura(const Permanent& q)
{
    if (q.aura_attached_to <= 0 || q.pay_sac_eaten) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
    return d != nullptr && d->params.is_land_aura && d->params.land_aura_extra_mana > 0;
}
bool HasManaLandAura(const GameState& s)
{
    // Host blindness is not lossless with a delayed death effect: losing one host
    // can kill its animated Aura, while moving the Aura to another can preserve it.
    for (const Permanent& p : s.battlefield) { if (p.delayed_death_head != 0) { return false; } }
    bool found = false;
    for (const Permanent& q : s.battlefield)
    {
        if (!IsManaLandAura(q)) { continue; }
        // HostBlindRes accounts for own Aura resources only. Forgetting foreign wiring would
        // equate boards whose land controllers receive different mana; keep the exact core key.
        if (q.controller_index != s.active_player_index) { return false; }
        const Permanent* host = nullptr;
        for (const Permanent& p : s.battlefield)
        { if (p.card.m_number == q.aura_attached_to) { host = &p; break; } }
        if (host == nullptr || host->controller_index != s.active_player_index) { return false; }
        found = true;
    }
    return found;
}
// CoreKey with every mana land Aura's host forgotten.
std::uint64_t HostBlindCore(const GameState& s)
{
    GameState n = s;
    for (Permanent& q : n.battlefield) { if (IsManaLandAura(q)) { q.aura_attached_to = 0; } }
    return CoreKey(n);
}
// Resources with every mana land Aura's host forgotten: a land is keyed without those Auras, and each Aura whose host
// is untapped counts as a resource of its own ("AU:"), the bonus still to be had.
Res HostBlindRes(const GameState& s)
{
    Res r;
    const int a = s.active_player_index;
    std::map<int, const Permanent*> by_num;
    for (const Permanent& p : s.battlefield) { by_num[p.card.m_number] = &p; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != a) { continue; }
        std::vector<std::string> on;
        for (const Permanent& q : s.battlefield)
        {
            if ((q.aura_attached_to == p.card.m_number && !IsManaLandAura(q)) || q.equipped_to == p.card.m_number)
            { on.push_back(q.card.m_name.str() + (q.delayed_death_head != 0 ? "|death:" + delayeddeath::Key(s, q.delayed_death_head) : "")); }
        }
        std::sort(on.begin(), on.end());
        std::string k = ResClassKey(s, p);
        if (!on.empty()) { k += "|on:"; for (const std::string& x : on) { k += x + ";"; } }
        if (!p.tapped)    { ++r["U:" + k]; }
        if (p.temp_haste) { ++r["H:" + k]; }
        if (IsManaLandAura(p))
        {
            const auto it = by_num.find(p.aura_attached_to);
            if (it != by_num.end() && !it->second->tapped) { ++r["AU:" + p.card.m_name.str()]; }
        }
    }
    r["L:life"]   = s.players[a].life;
    if (OppLifeKeyed()) { r["O:opp"] = -s.players[1 - a].life; }
    r["E:energy"] = s.players[a].energy_counters;
    return r;
}

// ---- the ROLLBACK CENSUS for one lost line (an APPLY-DROP) ------------------------------------------
// The engine's line is replayed through the hook with every mana decision the ENGINE's own (an ENGINE
// step: ManaOracle.h) -- it must reproduce the engine's line exactly, or the census has no verdict -- and
// the first engine payment that failed is step f. Then for k = f, f-1, ..., 0: keep the engine's first k
// decisions and let the oracle re-make the rest. The largest k that pays for every action gives the
// DEPTH f - k: how far back a rollback has to reach. RollbackCore measures; RollbackCensus counts it and
// returns the verdict for the flag's detail; AuditLine hands it to the viewer.
struct Census
{
    Rb                     bucket = RB_INCONSISTENT;
    int                    keep = -1;      // the largest k that pays (a depth bucket)
    int                    failed = -1;    // f
    std::vector<PayOption> script;         // ...and how it pays (k engine steps, then the oracle's)
    std::string            detail;         // why, for every bucket that is not a depth
    bool                   later = false;  // a lost cast the plan did not declare
};
// A lost cast the plan does not name (RollbackCore's `later`): it came from a continuation, after the plan's payments.
bool LostUndeclared(const TurnSolver::Plan& plan, const EngineReal& er)
{
    std::multiset<std::string> declared;
    for (const Action& a : plan.actions) { declared.insert(a.kind == Action::Kind::CastFromHand ? a.card_name.str() : ActionKey(a)); }
    for (const std::string& x : er.cast) { if (declared.count(x) == 0) { return true; } }
    return false;
}
Census RollbackCore(const GameState& root, bool pre, const TurnSolver::Plan& plan, const EngineReal& er,
                    const std::multiset<std::string>& e_want)
{
    Census c;
    // Was every lost action declared in the plan (so it was known before any of the plan's payments)?
    // Anything else -- an activation or cast the plan does not name -- came later.
    std::multiset<std::string> declared;
    for (const Action& a : plan.actions) { declared.insert(a.kind == Action::Kind::CastFromHand ? a.card_name.str() : ActionKey(a)); }
    for (const std::string& x : er.cast) { if (declared.count(x) == 0) { c.later = true; } }
    const Realization all = Realize(root, plan, pre, /*stop_at_full=*/false, {}, /*all_engine=*/true);
    auto sorted = [](std::vector<std::string> v) { std::sort(v.begin(), v.end()); return v; };
    if (all.outcomes.size() != 1 || all.outcomes[0].St().battlefield.size() != er.st.battlefield.size()
        || CoreKey(all.outcomes[0].St(), /*canonical=*/false) != CoreKey(er.st, /*canonical=*/false)
        || Resources(all.outcomes[0].St(), true) != Resources(er.st, true)
        || sorted(all.outcomes[0].cast_drops) != sorted(er.cast) || sorted(all.outcomes[0].act_drops) != sorted(er.act))
    {
        c.bucket = RB_UNFAITHFUL;
        c.detail = all.outcomes.size() == 1
            ? "the hooked replay of the engine's own payments ended elsewhere (" + DiffText(er.st, all.outcomes[0].St()) + ")"
            : "the hooked replay of the engine's own payments did not finish (" + std::to_string(all.outcomes.size())
              + " outcomes" + (all.unmodeled.empty() ? "" : ", " + all.unmodeled.front()) + ")";
        return c;
    }
    c.failed = all.outcomes[0].first_fail;
    if (c.failed < 0)
    {
        c.bucket = RB_NO_FAIL;
        c.detail = "no engine payment failed -- the action dropped for another reason";
        return c;
    }
    bool capped = false;
    std::string unscripted;   // a paying outcome that rests on a mana choice the oracle does not drive
    for (int k = c.failed; k >= 0; --k)
    {
        std::vector<PayOption> prefix(static_cast<std::size_t>(k));
        for (PayOption& o : prefix) { o.engine = true; }
        const Realization rk = Realize(root, plan, pre, /*stop_at_full=*/true, prefix, false, &e_want);
        capped = capped || rk.capped;
        for (const Outcome& o : rk.outcomes)
        {
            if (!o.Clean() || !Includes(o.left, e_want)) { continue; }
            if (!o.unscripted.empty()) { if (unscripted.empty()) { unscripted = o.unscripted; } continue; }
            const int d = c.failed - k;
            c.bucket = d == 0 ? RB_D0 : d == 1 ? RB_D1 : d == 2 ? RB_D2 : RB_D3P;
            c.keep   = k;
            c.script = o.script;
            return c;
        }
    }
    // Every paying line found rests on an engine choice the oracle does not drive (the blink loop's
    // tap-ahead, an untap effect's choice of lands): the audit's APPLY-DROP accepts such a line, the census
    // cannot vouch for a depth -- UNMODELED, not a disagreement.
    c.bucket = capped ? RB_CAPPED : !unscripted.empty() ? RB_UNMODELED : RB_INCONSISTENT;
    c.detail = capped ? "the payment search hit its cap before a prefix was found"
             : !unscripted.empty() ? "every paying line rests on a mana choice the oracle does not drive: " + unscripted
                                   : "no prefix of the engine's decisions reaches it, not even none -- the census disagrees with the audit";
    return c;
}
std::string RollbackCensus(const GameState& root, bool pre, const TurnSolver::Plan& plan, const EngineReal& er,
                           const std::multiset<std::string>& e_want)
{
    const Census c = RollbackCore(root, pre, plan, er, e_want);
    (c.later ? g_rb_need_later : g_rb_need_plan).fetch_add(1, std::memory_order_relaxed);
    g_rb[c.bucket].fetch_add(1, std::memory_order_relaxed);
    const std::string t = c.keep < 0 ? c.detail
        : "keep the engine's first " + std::to_string(c.keep) + " mana decision" + (c.keep == 1 ? "" : "s")
          + ", re-make the rest (decision #" + std::to_string(c.failed + 1) + " is the payment that failed) "
          + "and every action pays: " + ScriptText(c.script);
    return std::string(" || ROLLBACK ") + kRbName[c.bucket] + ": " + t
         + (c.later ? "; a lost action was not declared in the plan" : "");
}

// One decision's record of its menu plans' hit-only payment searches (AuditPlan's sibling-payment check).
struct SibPayMemo
{
    struct Rec
    {
        std::multiset<std::string> left;
        std::uint64_t              key = 0;
        Res                        res;
    };
    struct Entry
    {
        bool             complete = false;
        std::vector<Rec> recs;
    };
    const GameState* root = nullptr;
    bool             pre  = false;
    std::map<const TurnSolver::Plan*, Entry> by_plan;
};
thread_local SibPayMemo* t_sib_memo = nullptr;
// The decision's whole menu, as the engine realised it (AuditDecision's `real`): the undeclared-drop cover test reads
// every entry's board (AuditPlan). Null outside a decision audit (the viewer's line audit), where that test is off.
thread_local const std::vector<EngineReal>* t_menu_real = nullptr;
// Does any entry of that menu win the game in its own engine line (OpponentHasLost)? (MTG_ORACLE_DROP_WON.)
bool MenuHoldsWin()
{
    if (t_menu_real == nullptr) { return false; }
    for (const EngineReal& m : *t_menu_real) { if (OpponentHasLost(m.st)) { return true; } }
    return false;
}

void AuditPlan(const GameState& root, bool pre, const TurnSolver::Plan& plan, const EngineReal& er_in,
               const std::vector<const EngineReal*>& full_sibs,
               const std::vector<const TurnSolver::Plan*>& sib_plans);

// A COMBO-ROUTE MACRO, AUDITED LINK BY LINK (KittyEquipment mana-clean, 2026-11-04). The equip route
// (equiproute::Run) realises its macro as a chain of plain menu plans, each applied with ApplyPlan on the board the
// last one left -- so every mana decision it makes is one of the shared payer's, inside one link. The replay
// (EngineApply) taped them (RouteTape); each link is audited here as the plain plan it is, on the board it was
// applied to and in the frame it ran in (EquipRouteLinkFrame), against the engine's own apply of it as the route
// made it. A link's menu is the route's own walk, not a decision's menu, so it has no siblings and no ENUM-GAP
// pass: the macro is emitted only when that walk proves a kill, and a kill is maximal. The EDF and Alchemist
// routes hand-roll their casts and payments and are not taped: they stay UNMODELED.
void AuditRoute(const GameState& root, bool pre, const TurnSolver::Plan& plan, const EngineReal& er)
{
    const RouteTape* tape = er.route.get();
    if (tape == nullptr || !tape->equip_route)
    {
        NoteUnmodeled("combo-route macro");
        Emit(C_UNMODELED, root, pre, plan, "a combo-route macro (a loop with its own payment and tap-ahead "
                                           "machinery) -- not driven by the oracle");
        return;
    }
    if (tape->result != 1)
    {
        NoteUnmodeled("equip route: the replay found no kill");
        Emit(C_UNMODELED, root, pre, plan, "the equip route's apply did not realise the kill its trial proved ("
                                           + std::to_string(tape->links.size()) + " links)");
        return;
    }
    g_route_macros.fetch_add(1, std::memory_order_relaxed);
    const auto t0 = std::chrono::steady_clock::now();
    static const std::vector<const EngineReal*>       kNoSibs;
    static const std::vector<const TurnSolver::Plan*> kNoSibPlans;
    const std::string* const saved_prefix = t_emit_prefix;
    const PayTableMemoOff no_table_memo;   // a link's payments run inside its route frame (PayTableMemoScope)
    for (std::size_t i = 0; i < tape->links.size(); ++i)
    {
        const RouteLink& l = tape->links[i];
        const std::string prefix = (saved_prefix != nullptr ? *saved_prefix : std::string()) + "equip-route link "
                                 + std::to_string(i + 1) + "/" + std::to_string(tape->links.size()) + " of {"
                                 + PlanText(plan) + "}: ";
        t_emit_prefix = &prefix;
        EquipRouteLinkFrame frame(l.in_dfs);
        g_route_links.fetch_add(1, std::memory_order_relaxed);
        AuditPlan(l.before, /*pre=*/true, l.plan, EngineReal{ l.after, l.cast, l.act, nullptr }, kNoSibs, kNoSibPlans);
        t_emit_prefix = saved_prefix;
    }
    g_route_us.fetch_add(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0)
                             .count(), std::memory_order_relaxed);
}

// THE GOAL FOLD'S PRECONDITIONS (AuditPlan). The fold's argument is that KeyedCards never rises along a realisation
// and that the unscripted-tap check cannot fire below a frontier it does not expand. Each condition below is what
// that needs, read off the deck stamps (a clear bit PROVES the deck has no such card; an unstamped state has them
// all set, so the fold is off there) and the cards themselves (an unknown card turns it off):
//  - deck_gy_readers == 0: no graveyard reader is keyed, so no card comes back out of a graveyard (the frontier prune
//    already merges boards that differ only there, which is sound only if none can);
//  - !deck_has_mana_untapper: the engine's tap-ahead and untap-choice counters move only under such a card;
//  - !deck_has_tap_steal / !deck_has_transform, and no card of the active player's (any zone; tokens aside) that
//    renames a card (a face, an adventure, a face-down cast), enters as or makes a copy, or steals: KeyedCards counts
//    NAMES of nontoken cards the active player controls, which only such an effect could raise or fake;
//  - the engine's own end board has an empty stack.
// (The unscripted-tap check's other half -- a root mana source tapped outside every payment -- is guarded per
// frontier in Realize: goal_cands_scripted.)
bool GoalFoldAdmissible(const GameState& root, const GameState& e)
{
    if (root.deck_gy_readers != 0 || root.deck_has_mana_untapper || root.deck_has_tap_steal || root.deck_has_transform)
    { return false; }
    if (!e.stack.empty()) { return false; }
    const int a = root.active_player_index;
    auto changer = [](const Card& c)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { return true; }
        const CardParams& q = d->params;
        return !q.transform_back_name.empty() || !q.transform_front_name.empty() || !q.daybound_back_name.empty()
            || !q.face_down_real_name.empty() || !q.adventure_parent_name.empty() || q.enter_as_copy_of_entrant
            || q.enter_as_copy_of_creature || q.token_copy_of_target || q.landfall_copy_self_at_lands != 0
            || q.frontline_copy_tokens != 0 || q.endstep_token_ascend_copy || q.dies_trigger_copy_self_token
            || q.garth_copy_ability || q.steal_tap_count != 0
            || !q.tap_sac_transform_back_name.empty();   // Westvale Abbey: a land that becomes Ormendahl (Clerics E)
    };
    const Player& pl = root.players[static_cast<std::size_t>(a)];
    for (const Card& c : pl.hand)      { if (changer(c)) { return false; } }
    for (const Card& c : pl.graveyard) { if (changer(c)) { return false; } }
    for (const Card& c : pl.sideboard) { if (changer(c)) { return false; } }
    for (std::size_t i = 0; i < pl.library.size(); ++i) { if (changer(pl.library.RawAt(i))) { return false; } }
    for (const Card& c : root.exile)   { if (changer(c)) { return false; } }
    for (const Permanent& p : root.battlefield)
    {
        if (p.controller_index != a && p.owner_index != a) { continue; }
        if (!p.is_token && changer(p.card)) { return false; }
    }
    return true;
}

// A board with its END-OF-MAIN-1 SWEEP undone: the lands the sweep tapped stand untapped again and both life
// totals are the ones its first tap found (g_endm1_presweep_life). The sweep is not a payment: it is a policy that
// fires every leftover pain land once the plan's last payment is made, and whether a land is worth firing depends
// on the life the payments left (TapPainSourcesIfUseful skips a tap whose damage would kill before Tamanoa's gain
// resolves). So a payment that kept MORE life can sweep MORE and end incomparable with the engine's line even though
// it beat it on every mana resource: Prevent Damage s30109140 T5 {Brushland, Green Sun's Zenith x3, Rolling
// Earthquake} -- the engine's Brushland {G} left 3 life, the oracle's Reflecting Pool {G} + Brushland {C} left 4,
// enough to sweep Tarnished Citadel (3 damage, +3 Tamanoa, 3 Vito drain), and that tapped Citadel was the only
// thing the engine's board had more of (ORACLE-GAP x6). Only lands and life totals are restored, so any other
// trace of the sweep (a lifegain counter, a death) keeps the boards apart: fail closed.
GameState UnSwept(const GameState& s, const std::vector<int>& taps, const int life[2])
{
    GameState u = s;
    if (taps.empty()) { return u; }
    for (Permanent& p : u.battlefield)
    {
        if (std::find(taps.begin(), taps.end(), p.card.m_number) == taps.end()) { continue; }
        p.tapped        = false;
        p.mana_tap_mark = 0;
        p.mana_tap_life_loss = 0;
    }
    for (int i = 0; i < 2 && i < static_cast<int>(u.players.size()); ++i) { u.players[i].life = life[i]; }
    return u;
}

// Does `r` hold an outcome that COVERS the engine's whole-plan realisation -- the I1 test of AuditPlan's engine-full
// branch (same line, same CoreKey, at least the resources; or both lost the same way; or the same with the end-of-
// main-1 sweep undone)? The goal fold keeps its realisation only when this holds (AuditPlan).
bool RealizationCovers(const Realization& r, const GameState& root, const EngineReal& er_in)
{
    const GameState& e = er_in.st;
    const std::string e_line = LineKey(root, e);
    const std::uint64_t ek = CoreKey(e);
    const Res er = Resources(e, /*with_float=*/false);
    for (const Outcome& o : r.outcomes)
    {
        if (!o.Full() || o.line != e_line || CoreKey(o.St()) != ek) { continue; }
        if (Covers(Resources(o.St(), /*with_float=*/false), er, nullptr)) { return true; }
    }
    if (SelfHasLost(e))
    {
        const bool engine_draw = dmgev::OpponentLostRaw(e);
        for (const Outcome& o : r.outcomes)
        {
            if (o.Full() && o.line == e_line && SelfHasLost(o.St()) && dmgev::OpponentLostRaw(o.St()) == engine_draw)
            { return true; }
        }
        return false;
    }
    bool any = !er_in.sweep_taps.empty();
    for (const Outcome& o : r.outcomes) { if (!o.sweep_taps.empty()) { any = true; break; } }
    if (!any) { return false; }
    const GameState eu = UnSwept(e, er_in.sweep_taps, er_in.presweep_life);
    const std::uint64_t euk = CoreKey(eu);
    const Res swept_er = Resources(eu, /*with_float=*/false);
    for (const Outcome& o : r.outcomes)
    {
        if (!o.Full() || o.line != e_line || SelfHasLost(o.St())) { continue; }
        const GameState ou = UnSwept(o.St(), o.sweep_taps, o.presweep_life);
        if (SelfHasLost(ou) || CoreKey(ou) != euk) { continue; }
        if (Covers(Resources(ou, /*with_float=*/false), swept_er, nullptr)) { return true; }
    }
    return false;
}

// THE DIG PICK IS NOT A PAYMENT (Knights gate claude-queue-20261128b, 543 ORACLE-GAPs on 5,000 games, every one
// "hand cards differ; library order differs"). A plan's searched ETB-dig pin (Plan::etbdig_choice) is an index into the
// deck provider's RANKING of the dig's matches, and the ranking reads the board at the moment the trigger resolves:
// KnightsProvider::EtbDigCandidates (MTG_KN_ETBDIG_RANK, default ON since a6dcaafa8) puts the matches castable off the
// lands still UNTAPPED first. The engine's own payment and an oracle payment that tap the same sources can tap them at
// different moments (the engine's payer may tap a land for a later cast before Acclaimed Contender's trigger resolves),
// so one pin names two different cards and the two end boards differ only in the card the dig put into hand (and so in
// the library's bottom). The mana outcome is the same. Every rank is its own menu plan (the axis is as wide as the
// matches), so the engine's board is still reached by the ORACLE'S OWN PAYMENT under another pin. This cover replays a
// same-line outcome's exact script with each other pin and asks for the engine's board EXACTLY (core key, line,
// resources): a pin changes only which match is taken, so an outcome that differs in mana -- a tapped source, a
// counter, life, the floating pool -- can never match, and still flags. Only reached for an outcome that would
// otherwise be reported, and only when a same-line outcome's hand or battlefield names differ from the engine's (a dig's
// signature).
// MTG_ORACLE_DIG_PIN_COVER (DEFAULT ON, oracle-only; =0 -> not tried, the verdict as before). Read per call (the path
// is reached only for a would-be gap) so a unit test can pin it.
bool DigPinCovers(const GameState& root, bool pre, const TurnSolver::Plan& plan, const Realization& r,
                  const GameState& e, const std::string& e_line, std::uint64_t ek, const Res& er)
{
    if (!EnvOn("MTG_ORACLE_DIG_PIN_COVER", true)) { return false; }
    const int a = e.active_player_index;
    // The dig's signature: the names in hand AND on the battlefield differ. The battlefield too, because a dug card
    // can be put onto it the same turn (Aether Vial: Knights s30321458 T4, Benalish Marshal in the engine's board,
    // Knight Exemplar in the oracle's, both hands empty).
    const auto names = [a](const GameState& g)
    {
        std::multiset<std::string> m;
        for (const Card& c : g.players[static_cast<std::size_t>(a)].hand) { m.insert(c.m_name.str()); }
        for (const Permanent& p : g.battlefield) { if (p.controller_index == a) { m.insert(p.card.m_name.str()); } }
        return m;
    };
    const std::multiset<std::string> eh = names(e);
    // The widest dig a plan can hold is Acclaimed Contender's five; the pin clamps to the last rank, so 0..7 reaches
    // every match of any dig the card pool has (a larger index is a duplicate of the last).
    constexpr int kPins = 8;
    for (const Outcome& o : r.outcomes)
    {
        if (!o.Full() || o.line != e_line || SelfHasLost(o.St())) { continue; }
        if (names(o.St()) == eh) { continue; }   // not a dig difference
        for (int k = 0; k < kPins; ++k)
        {
            if (k == plan.etbdig_choice || (k == 0 && plan.etbdig_choice < 0)) { continue; }   // -1 is rank 0
            TurnSolver::Plan v = plan;
            v.etbdig_choice = k;
            GameState out;
            if (!ReplayScript(root, pre, v, o.script, out)) { continue; }
            if (SelfHasLost(out) || LineKey(root, out) != e_line || CoreKey(out) != ek) { continue; }
            if (Covers(Resources(out, /*with_float=*/false), er, nullptr)) { return true; }
        }
    }
    return false;
}

void AuditPlan(const GameState& root, bool pre, const TurnSolver::Plan& plan, const EngineReal& er_in,
               const std::vector<const EngineReal*>& full_sibs,
               const std::vector<const TurnSolver::Plan*>& sib_plans)
{
    g_plans.fetch_add(1, std::memory_order_relaxed);
    if (HasComboRoute(plan)) { AuditRoute(root, pre, plan, er_in); return; }
    struct PlanSacAudit
    {
        bool saved;
        PlanSacAudit() : saved(t_plan_sac_audit) { t_plan_sac_audit = true; }
        ~PlanSacAudit() { t_plan_sac_audit = saved; }
    } _plan_sac_audit;   // engine plans: only the plan's own cracks pay (see t_plan_sac_audit)
    // ---- the engine's own realisation (no hook: exactly what the search scores) --------------------
    const GameState& e = er_in.st;
    const std::vector<std::string>& e_cast = er_in.cast;
    const std::vector<std::string>& e_act  = er_in.act;
    const bool e_full = er_in.Full();
    if (!e_full) { g_engine_drop.fetch_add(1, std::memory_order_relaxed); }
    if (Level() >= 3 && (TraceTurn() == 0 || TraceTurn() == root.turn_number))
    {
        std::lock_guard<std::mutex> lk(g_print_mu);
        std::fprintf(stderr, "[mana-oracle] PLAN %s plan={%s} pb=%d/%d engine-ended %s%s\n", Ctx(root, pre).c_str(),
                     PlanText(plan).c_str(), plan.putback_choice, plan.putback_group, BoardText(e).c_str(),
                     e_full ? "" : (" DROPPED[" + DropText(e_cast, e_act) + "]").c_str());
    }
    // What the engine's line meant to use from hand: what it did use, plus the casts it dropped.
    std::multiset<std::string> e_want = LeftHand(root, e);
    for (const std::string& c : e_cast) { e_want.insert(c); }
    // LeftHand counts a Brainstorm put-back as a card used from hand. A dropped cast that
    // started in the hand cannot be rescued merely by putting that copy into the library:
    // Worldfire s33001048's alleged Seething Song rescue paid {U} for Brainstorm, which
    // put Song back. Keep the existing line comparison, but require the root-hand copies
    // of dropped casts to have actually left both hand and library before calling it a hit.
    std::multiset<std::string> root_available, dropped_root_casts;
    if (!e_cast.empty())
    {
        for (const Card& c : root.players[root.active_player_index].hand) { root_available.insert(c.m_name.str()); }
        for (const std::string& c : e_cast)
        {
            const auto it = root_available.find(c);
            if (it != root_available.end()) { dropped_root_casts.insert(c); root_available.erase(it); }
        }
    }
    const OutcomeTest dropped_casts_used = [&](const Outcome& o)
    { return dropped_root_casts.empty() || Includes(UsedFromHand(root, o.St()), dropped_root_casts); };
    // ---- the complete side, in the engine's own order ----------------------------------------------
    const LineAuraHostScope _line_aura_hosts(root, e);
    const long long main_a0 = t_dec_applies;
    struct MainCost { const long long& a0; bool done = false; void Stop() { if (!done) { g_cost_main.fetch_add(t_dec_applies - a0); done = true; } } ~MainCost() { Stop(); } } _main_cost{ main_a0 };
    t_fs_goal = (FoldStatsOn() && e_full) ? &e : nullptr;
    t_fs_kept = t_fs_gy_out = t_fs_sym_dup = t_fs_layers = t_fs_fronts = 0;
    t_fs_kfail = t_fs_kfail_opts = t_fs_mono = t_fs_keyviol = t_fs_bad_out = t_fs_bad_uns = t_fs_bad_unm = t_fs_untracked = 0;
    t_fs_tfail = t_fs_tfail_opts = 0;
    if (t_fs_goal != nullptr) { t_fs_goal_k = KeyedCards(e, nullptr); }
    // ESCALATION (Fluctuator 2026-11-03), ALWAYS ON: a plan that hits the per-plan ceiling is realized again
    // under a 400000-apply ceiling, so only the plans that need it pay for it. CAPPED fails the mana-clean gate
    // (USER 2026-11-03), so the checker must be able to conclude. Fluctuator's cycling turns (each cycle a
    // payment off several coloured lands) put 75 plans per 3,000 games past 2000 applies; at 20000 every one
    // sampled finished. Gods' six capped games on the 30000-34999 block need up to 100000; that ceiling
    // cleared all 46 flags for 28.4 extra oracle seconds across the six games. One new Gods game (s30035423)
    // still capped at 100000; 200000 clears its two flags for 2.6 extra batch seconds, with identical play.
    // Prevent Damage's 107000-111999 gate (2026-11-17) left 22 CAPPED flags at 200000, all late-game plans in
    // seeds 30111776 T8 (Manabarbs / Spellshock + Dina) and 30108897 T8 (Living Wish); at 400000 both seeds
    // finish every retried plan (140/140 and 15/15) with zero CAPPED, ORACLE-GAP or UNMODELED. The ceiling
    // binds only a plan that already exhausted the previous one, so the added work is bounded by
    // (plans capped at 200000) x 200000 applies -- 4.4M against that gate's 218M. Seed 30090056 / 30090194
    // (games 87000-91999) needed the same, 1.2M / 2.1M applies.
    // Checker-only: play never reads it.
    // MTG_MANA_ORACLE_NODES_RETRY overrides the NUMBER
    // only (a value <= 0 is ignored; it is not an off switch). Not under AuditLine's own ceiling (the viewer
    // stays interactive).
    static const int s_retry = []
    {
        const int v = EnvInt("MTG_MANA_ORACLE_NODES_RETRY", 400000);
        return v > 0 ? v : 400000;
    }();
    int cap_used = NodeCap();
    Realization r;
    // The complete side's own realisation under `goal` (the goal fold's target, or none), with its escalation.
    const auto realize_main = [&](const KeyedMap* goal)
    {
    const KeyedMap* const saved_goal = t_goal_k;
    t_goal_k      = goal;
    t_goal_folded = 0;
    RealizeCursor cursor;   // lever (b): the retry below continues from where this pass was cut
    cap_used = NodeCap();
    // A previous pass's realisation (the goal fold's, before a redo) is replaced whole: give its boards back first,
    // so they do not count against the board budget (MTG_MANA_ORACLE_BOARD_MB) of the pass that replaces it.
    r = Realization();
    r = Realize(root, plan, pre, /*stop_at_full=*/false, {}, false, nullptr, nullptr, &cursor);
    if (r.capped && !r.mem_capped && t_node_cap == 0 && s_retry > cap_used && !DecisionOut())
    {
        const int saved = t_node_cap;
        t_node_cap = s_retry;
        const bool resumed = cursor.valid;
        r = Realize(root, plan, pre, /*stop_at_full=*/false, {}, false, nullptr, nullptr, &cursor);
        // MTG_ORACLE_RESUME_CHECK=1 (diagnostic, default off): the from-scratch retry must equal the resumed one.
        static const bool s_resume_check = EnvOn("MTG_ORACLE_RESUME_CHECK");
        if (s_resume_check && resumed)
        {
            const Realization f = Realize(root, plan, pre, /*stop_at_full=*/false);
            bool same = f.capped == r.capped && f.unmodeled == r.unmodeled && f.outcomes.size() == r.outcomes.size();
            for (std::size_t i = 0; same && i < f.outcomes.size(); ++i)
            {
                const Outcome& a = f.outcomes[i];
                const Outcome& b = r.outcomes[i];
                same = ScriptText(a.script) == ScriptText(b.script) && a.line == b.line && a.left == b.left
                    && a.unscripted == b.unscripted && a.cast_drops == b.cast_drops && a.act_drops == b.act_drops
                    && a.pay_steps == b.pay_steps && a.first_fail == b.first_fail && a.Clean() == b.Clean()
                    && a.scaled_counted == b.scaled_counted && a.top_free_casts == b.top_free_casts
                    && CoreKey(a.St(), /*canonical=*/false) == CoreKey(b.St(), /*canonical=*/false);
            }
            if (!same)
            {
                std::fprintf(stderr, "[mana-oracle] RESUME-CHECK MISMATCH %s plan={%s}: fresh %zu outcomes/%zu notes "
                             "capped=%d, resumed %zu/%zu capped=%d\n", Ctx(root, pre).c_str(), PlanText(plan).c_str(),
                             f.outcomes.size(), f.unmodeled.size(), f.capped ? 1 : 0, r.outcomes.size(),
                             r.unmodeled.size(), r.capped ? 1 : 0);
                std::abort();
            }
            g_resume_checked.fetch_add(1, std::memory_order_relaxed);
        }
        t_node_cap = saved;
        cap_used = s_retry;
        g_cap_retry.fetch_add(1, std::memory_order_relaxed);
        if (!r.capped) { g_cap_retry_ok.fetch_add(1, std::memory_order_relaxed); }
    }
    t_goal_k = saved_goal;
    };
    // THE GOAL FOLD (MTG_ORACLE_GOAL_FOLD, DEFAULT ON; docs/design/goblins-oracle-eat-fold-2026-11-19.md). When the
    // engine realised the whole plan, its verdict (cover, domination) reads only outcomes whose canonical CoreKey is
    // the engine end board's. That key holds every card name in a hand, a library, a sideboard and on the battlefield
    // (KeyedCards' zones), so an outcome on the engine's key has exactly the engine's KeyedCards counts. Along a
    // realisation those counts never rise (KeyedCards: a nontoken card leaves them only for a zone no key holds -- a
    // graveyard under deck_gy_readers == 0, exile -- and the frontier prune already rests on such a card never
    // coming back: frontiers that differ only there share a key and one is dropped). So a frontier with FEWER copies
    // of some name than the engine's end board -- Goblins: it ate a Piledriver where the engine ate a token -- has
    // no outcome on the engine's key, and is not expanded. Two side channels read every outcome, so the fold runs
    // only where neither can fire: the unscripted-tap check (a frontier is folded only once its own script has tapped
    // every root mana source that check reads, and the deck has no same-phase untapper: the tap-ahead / untap-choice
    // counters move only under one), and
    // a verdict other than "covered" (ORACLE-GAP's outcome count and nearest script, CONTINUATION-DIFFERS) -- such
    // a plan is realised again in full and judged on that. The apply notes of the frontiers not expanded feed
    // only the UNMODELED census on a covered plan (not a flag), and a capped plan may now conclude.
    KeyedMap goal_k;
    const bool goal_fold = OracleGoalFoldOn() && e_full && GoalFoldAdmissible(root, e);
    if (goal_fold) { goal_k = KeyedCards(e, nullptr); }
    realize_main(goal_fold ? &goal_k : nullptr);
    if (goal_fold)
    {
        g_goal_fold_plans.fetch_add(1, std::memory_order_relaxed);
        if (t_goal_folded > 0 && !RealizationCovers(r, root, er_in))
        {
            g_goal_fold_redo.fetch_add(1, std::memory_order_relaxed);
            realize_main(nullptr);
        }
        // MTG_ORACLE_GOAL_FOLD_CHECK=1 (diagnostic, default off): realise the plan in full as well, abort unless the
        // full realisation covers too, holds the same outcomes on the engine's key in the same order, and has no
        // unscripted outcome anywhere; the full realisation is the one judged (so the flags are the unfolded ones).
        static const bool s_gf_check = EnvOn("MTG_ORACLE_GOAL_FOLD_CHECK");
        if (s_gf_check && t_goal_folded > 0)
        {
            const std::string e_line = LineKey(root, e);
            const std::uint64_t ekk = CoreKey(e);
            auto on_key = [&](const Realization& x)
            {
                std::vector<std::string> v;
                for (const Outcome& o : x.outcomes)
                {
                    if (o.Full() && o.line == e_line && CoreKey(o.St()) == ekk) { v.push_back(ScriptText(o.script)); }
                }
                return v;
            };
            // Only what the comparison reads is kept of the folded realisation (its on-key scripts, its CAPPED), so
            // its boards do not count against the board budget of the full realisation run beside it.
            const std::vector<std::string> folded_on_key = on_key(r);
            const bool folded_capped = r.capped;
            realize_main(nullptr);
            if (!r.capped && !folded_capped)
            {
                bool uns = false;
                for (const Outcome& o : r.outcomes) { if (!o.unscripted.empty()) { uns = true; break; } }
                if (uns || !RealizationCovers(r, root, er_in) || on_key(r) != folded_on_key)
                {
                    std::fprintf(stderr, "[mana-oracle] GOAL-FOLD-CHECK MISMATCH %s plan={%s}: unscripted=%d covers=%d "
                                 "on-key full %zu folded %zu\n", Ctx(root, pre).c_str(), PlanText(plan).c_str(),
                                 uns ? 1 : 0, RealizationCovers(r, root, er_in) ? 1 : 0, on_key(r).size(),
                                 folded_on_key.size());
                    std::abort();
                }
                g_goal_fold_checked.fetch_add(1, std::memory_order_relaxed);
            }
        }
    }
    _main_cost.Stop();
    if (FoldStatsOn())
    {
        long long full = 0, ek_n = 0, uns = 0;
        const std::uint64_t ekk = e_full ? CoreKey(e) : 0;
        // Root candidates of the unscripted check's third part: untapped active mana sources the plan does not name.
        int p1 = 0;
        {
            std::set<int> srcs;
            std::set<std::string> names;
            for (const Action& a : plan.actions)
            {
                if (a.sac_source_id != 0) { srcs.insert(a.sac_source_id); }
                if (a.sac_victim_id != 0) { srcs.insert(a.sac_victim_id); }
                InsertCostPinSources(a, srcs);
                if (a.kind != Action::Kind::CastFromHand) { names.insert(a.card_name.str()); }
            }
            for (const Permanent& p0 : root.battlefield)
            {
                if (p0.controller_index != root.active_player_index || p0.tapped) { continue; }
                if (srcs.count(p0.card.m_number) != 0 || names.count(p0.card.m_name.str()) != 0) { continue; }
                if (IsManaSourceNow(root, p0)) { ++p1; }
            }
        }
        for (const Outcome& o : r.outcomes)
        {
            if (!o.unscripted.empty()) { ++uns; }
            if (!o.Full()) { continue; }
            ++full;
            if (e_full && CoreKey(o.St()) == ekk) { ++ek_n; }
        }
        std::lock_guard<std::mutex> lk(g_print_mu);
        std::fprintf(stderr, "[mana-oracle] FOLD-STATS %s applies=%lld engine=%s capped=%d layers=%lld fronts=%lld kept=%lld "
                     "gy_out=%lld sym_dup=%lld outcomes=%zu full=%lld ek=%lld unscripted=%lld unmodeled=%zu "
                     "kfail=%lld kfail_opts=%lld mono=%lld keyviol=%lld bad_out=%lld bad_uns=%lld bad_unm=%lld "
                     "untracked=%lld tfail=%lld tfail_opts=%lld gyr=%x stack=%zu p1=%d untapper=%d plan={%s}\n",
                     Ctx(root, pre).c_str(), t_dec_applies - main_a0, e_full ? "full" : "drop", r.capped ? 1 : 0,
                     t_fs_layers, t_fs_fronts, t_fs_kept, t_fs_gy_out, t_fs_sym_dup, r.outcomes.size(), full, ek_n, uns,
                     r.unmodeled.size(), t_fs_kfail, t_fs_kfail_opts, t_fs_mono, t_fs_keyviol, t_fs_bad_out, t_fs_bad_uns,
                     t_fs_bad_unm, t_fs_untracked, t_fs_tfail, t_fs_tfail_opts, static_cast<unsigned>(root.deck_gy_readers), e.stack.size(), p1,
                     root.deck_has_mana_untapper ? 1 : 0, PlanText(plan).c_str());
        t_fs_goal = nullptr;
    }
    // A staged land-Aura prepay can change the cast order after the plan was assembled. The ordinary
    // oracle route bypasses that joint prepay, so its rank walk may ask for the non-Aura first even
    // when the engine cast the Aura first. Replay only explicit order variants whose engine apply has
    // the SAME complete result. Keep their matching outcomes in the normal I1/I2 comparison, so a
    // strictly better payment is still reported rather than treating the first cover as the verdict.
    static const bool s_aura_stage_order = EnvOn("MTG_ORACLE_AURA_STAGE_ORDER_COVER", true);
    if (e_full && s_aura_stage_order && !r.capped && r.unmodeled.empty()
        && !RealizationCovers(r, root, er_in))
    {
        int casts = 0;
        bool land_aura = false;
        // ...and a bounce land played before an untap sorcery (Plan::land_slot <= -2): the apply puts either spell first
        // (Cipher seed 7310038 gi37 T4: Hands of Binding off the Pool the Growth Chamber then returns, and Hidden Strings
        // after it, where the payment walk casts the Strings first).
        for (const Action& a : plan.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            ++casts;
            const CardDefinition* d = a.def ? a.def : CardDatabase::Instance().LookupInterned(a.card_name);
            land_aura = land_aura || (d != nullptr && d->params.is_land_aura && a.enchant_target > 0)
                || (plan.land_slot <= -2 && d != nullptr && !d->card.IsCreature() && d->params.etb_untap_lands > 0);
        }
        if (land_aura && casts >= 2 && casts <= 4)
        {
            const std::uint64_t engine_key = CoreKey(e);
            const Res engine_res = Resources(e, true);
            const std::string engine_line = LineKey(root, e);
            // The canonical apply may reorder the plan's own vector. In particular,
            // an Aura-first vector can be realised Aura-first by staged prepay while
            // the unhooked oracle's canonical walk asks for the creature first.
            // OtherOrders excludes that original vector, so try it explicitly too.
            std::vector<TurnSolver::Plan> orders = OtherOrders(plan, false, nullptr, 24);
            if (!plan.searched_order)
            {
                TurnSolver::Plan explicit_original = plan;
                explicit_original.searched_order = true;
                orders.push_back(std::move(explicit_original));
            }
            for (const TurnSolver::Plan& order : orders)
            {
                const EngineReal oe = EngineApply(root, pre, order);
                if (!oe.Full() || CoreKey(oe.st) != engine_key || Resources(oe.st, true) != engine_res) { continue; }
                Realization alt = Realize(root, order, pre, false);
                if (alt.capped || !alt.unmodeled.empty() || !RealizationCovers(alt, root, er_in)) { continue; }
                for (Outcome& o : alt.outcomes)
                {
                    if (o.Full() && o.unscripted.empty() && o.line == engine_line && CoreKey(o.St()) == engine_key)
                    { r.outcomes.push_back(std::move(o)); }
                }
            }
        }
    }
    for (const std::string& u : r.unmodeled) { NoteUnmodeled(u); }
    if (r.capped)
    {
        Emit(C_CAPPED, root, pre, plan, r.mem_capped
             ? "payment search hit the oracle's board memory budget (MTG_MANA_ORACLE_BOARD_MB=" + std::to_string(BoardBudgetBytes() >> 20)
               + "); the complete side is partial for this plan"
             : "payment search hit " + std::to_string(cap_used)
               + " applies (MTG_MANA_ORACLE_NODES, then _RETRY); the complete side is partial for this plan");
    }
    std::string unscripted;
    for (const Outcome& o : r.outcomes) { if (!o.unscripted.empty()) { unscripted = o.unscripted; break; } }
    if (!unscripted.empty())
    {
        NoteUnmodeled(unscripted.find("untap effect's choice") != std::string::npos
                          ? "untap effect chose among different lands"
                          : "engine tapped a mana source outside any payment");
        Emit(C_UNMODELED, root, pre, plan, "a mana choice the oracle does not drive: " + unscripted);
    }

    if (!e_full)
    {
        const std::string dropped = "engine dropped [" + DropText(e_cast, e_act) + "]";
        const bool partial = r.capped || !r.unmodeled.empty() || !unscripted.empty();
        // A LINE ON THE MENU WINS. A drop on a line that has already won the game (the opponent has lost: Land's
        // Edge threw the hand) costs nothing: no payment of the plan can end better than a win in this main. Nor can
        // a drop anywhere on a menu that holds such a win: the search has the win, and the game's measure (the turn
        // it is won) cannot improve on it. Treasure Hunt gate (gi 100000-119999), 2026-11-27: every APPLY-DROP-ORDER
        // was {land + Treasure Hunt + Throes of Chaos} whose breakpoint continuation cast Land's Edge off the reveal
        // and threw ~30 lands (s30109829 T5, 41 flags: opponent -48), leaving Throes' {3}{R} unpaid; 13 of the 41
        // were the entries whose continuation casts the Edge and fires it after the main, beside the entries that
        // win in the main itself. A verdict is emitted as DROP-COVERED naming the class it would have had.
        // MTG_ORACLE_DROP_WON (DEFAULT ON; =0 -> the verdicts as before). (Read per call, as the oracle's other
        // test-pinned levers: a checker, not a hot path.)
        const bool e_won = EnvOn("MTG_ORACLE_DROP_WON", true) && (OpponentHasLost(e) || MenuHoldsWin());
        auto won_cover = [&](Cls would) -> bool
        {
            if (!e_won) { return false; }
            Emit(C_DROP_COVERED, root, pre, plan, dropped + (OpponentHasLost(e)
                     ? "; the engine's line wins here (the opponent has lost)"
                     : "; another menu entry's engine line wins here (the opponent has lost)")
                 + ", so nothing it dropped can matter (would-be " + kClsName[would] + ")");
            return true;
        };
        // Another menu entry with the SAME actions (a cast-order variant, a land position) that pays for
        // them all answers this drop only if it reaches every board a full payment of THIS order
        // reaches, with at least the resources. Order variants exist because order can matter.
        std::vector<std::pair<std::uint64_t, Res>> sib;
        for (const EngineReal* s : full_sibs) { sib.emplace_back(CoreKey(s->st), Resources(s->st, false)); }
        auto sib_covers = [&](const Outcome& o)
        {
            const std::uint64_t k = CoreKey(o.St());
            const Res orr = Resources(o.St(), false);
            for (const auto& [sk, sr] : sib) { if (sk == k && Covers(sr, orr, nullptr)) { return true; } }
            return false;
        };
        // A full oracle realisation that used everything the engine's line meant to use.
        const Outcome* full = nullptr;
        const Outcome* uncovered = nullptr;
        std::vector<const Outcome*> uncovered_all;
        bool other_full = false;   // full, but a continuation chose different cards
        for (const Outcome& o : r.outcomes)
        {
            if (!o.Clean()) { continue; }
            if (!Includes(o.left, e_want) || !dropped_casts_used(o)) { other_full = true; continue; }
            if (full == nullptr) { full = &o; }
            if (!sib_covers(o)) { uncovered_all.push_back(&o); if (uncovered == nullptr) { uncovered = &o; } }
        }
        if (full != nullptr && !sib.empty() && uncovered == nullptr)
        {
            Emit(C_DROP_COVERED, root, pre, plan, dropped + "; this order pays them all too, and every board it "
                                                  "reaches, another menu entry with the same actions reaches "
                                                  "with at least the resources");
            return;
        }
        // ...OR UNDER ONE OF ITS OWN PAYMENTS (oracle audit only). The test above compares this order's boards with
        // the boards the siblings' ENGINE payments reach. But which of several incomparable payments realises a plan is the payer's standing exemption: a
        // sibling's own audit flags its engine payment only when another payment of it strictly dominates. So a
        // board of this order that a sibling reaches under some payment of its own is not lost -- the sibling is on
        // the menu, and its own audit vouches for the payment the engine picks there. Slivers mana-clean pass 1,
        // ~3,700 APPLY-DROPs: the unpinned replicate cast (replicate_count -1, greedy copies at resolution; deleted
        // from the search window 2026-11-03) drops
        // the co-planned Plated Sliver; the oracle realises both by overpaying Predatory Sliver so no copy is
        // affordable, leaving Mutavault up; the pinned-zero sibling pays Predatory with Mutavault + Cavern and leaves
        // Secluded Courtyard up -- incomparable, yet the sibling's own payments include the Mutavault-up board.
        // Each uncovered board must be reached (same core, at least the resources) by a sibling's realisation in the
        // sibling's own order; a capped or unmodelled sibling search reaches nothing (fail closed).
        if (full != nullptr && !uncovered_all.empty() && sib_plans.size() == full_sibs.size())
        {
            // THE SIBLINGS' PAYMENTS ARE SEARCHED ONCE PER DECISION (SibPayMemo). A sibling's hit-only search applies
            // its scripts in one fixed order and stops only at a hit, so a search that ran to its end without one
            // has seen EVERY outcome any later search of that sibling can see (same root, same plan, same apply
            // ceiling: the scripts each applies are a prefix of that list). Its clean, fully scripted outcomes are
            // recorded (the hand they leave, CoreKey and Resources, read inside the search exactly where `acc` reads
            // them), and every later question to that sibling -- another uncovered board, another plan of the same
            // group -- is answered from the record: a hit exists in it iff the search would stop at one. A search
            // that DID stop at a hit records nothing (it saw only a prefix), so no search is ever longer than before.
            // Extra Turns seed 30000003 T4: groups of 16-20 plans (land-search pins, dig choices, orders) each asked
            // every sibling the same question about the same boards.
            SibPayMemo* const memo = (t_sib_memo != nullptr && t_sib_memo->root == &root && t_sib_memo->pre == pre)
                                   ? t_sib_memo : nullptr;
            auto sib_pay_covers = [&](const Outcome& u)
            {
                const std::uint64_t k = CoreKey(u.St());
                const Res ur = Resources(u.St(), false);
                const OutcomeTest acc = [&](const Outcome& o)
                { return CoreKey(o.St()) == k && Covers(Resources(o.St(), false), ur, nullptr); };
                for (const TurnSolver::Plan* sp : sib_plans)
                {
                    SibPayMemo::Entry* const done = memo != nullptr ? &memo->by_plan[sp] : nullptr;
                    if (done != nullptr && done->complete)
                    {
                        for (const SibPayMemo::Rec& x : done->recs)
                        {
                            if (x.key == k && Includes(x.left, e_want) && Covers(x.res, ur, nullptr)) { return true; }
                        }
                        continue;
                    }
                    std::vector<SibPayMemo::Rec> recs;
                    const OutcomeTest rec_acc = [&](const Outcome& o)
                    {
                        // Realize asks only about clean, fully scripted outcomes; `want` is applied here instead.
                        recs.push_back(SibPayMemo::Rec{ o.left, CoreKey(o.St()), Resources(o.St(), false) });
                        const SibPayMemo::Rec& x = recs.back();
                        return x.key == k && Includes(x.left, e_want) && Covers(x.res, ur, nullptr);
                    };
                    const Realization rs = done != nullptr
                        ? Realize(root, *sp, pre, /*stop_at_full=*/true, {}, false, nullptr, &rec_acc, nullptr, /*hit_only=*/true)
                        : Realize(root, *sp, pre, /*stop_at_full=*/true, {}, false, &e_want, &acc, nullptr, /*hit_only=*/true);
                    if (rs.hit >= 0) { return true; }
                    // Complete unless the DECISION budget cut it (a later search would be cut elsewhere); the apply
                    // ceiling cuts every search of this sibling at the same script, so a capped search is complete.
                    if (done != nullptr && !DecisionOut()) { done->complete = true; done->recs = std::move(recs); }
                }
                return false;
            };
            const Outcome* still = nullptr;
            const long long sp_a0 = t_dec_applies;
            for (const Outcome* u : uncovered_all) { if (!sib_pay_covers(*u)) { still = u; break; } }
            g_cost_sibpay.fetch_add(t_dec_applies - sp_a0, std::memory_order_relaxed);
            if (still == nullptr)
            {
                Emit(C_DROP_COVERED, root, pre, plan, dropped + "; this order pays them all too, and every board it "
                                                      "reaches, another menu entry with the same actions reaches "
                                                      "under one of its own payments");
                return;
            }
            uncovered = still;
        }
        if (full != nullptr && won_cover(C_APPLY_DROP)) { return; }
        // AN UNDECLARED DROP THE MENU REACHES ANYWAY. A lost cast the plan does not name came from a breakpoint's
        // continuation, re-solved on the board the plan's payments left (a Treasure Hunt's reveal, then Land's Edge).
        // When every board a full payment of this plan reaches is also reached by ANOTHER menu entry's own engine
        // line, with at least the resources (the cover ENUM-GAP's JudgeHit asks of the whole menu), the drop loses
        // no option: the search holds that board under the other entry. The same-action siblings above ask this of
        // a declared drop only. Treasure Hunt s30106563 T4 {no land + Treasure Hunt}: the continuation's Reliquary
        // Tower + Land's Edge lost Land's Edge; the oracle's payment plays Cascade Bluffs instead and casts it, the
        // board {land=Cascade Bluffs + Treasure Hunt} reaches (Vampires s30230089, 2026-11-17, the same shape).
        // MTG_ORACLE_UNDECL_MENU_COVER (DEFAULT ON; =0 -> APPLY-DROP as before).
        if (full != nullptr && t_menu_real != nullptr && EnvOn("MTG_ORACLE_UNDECL_MENU_COVER", true)
            && LostUndeclared(plan, er_in))
        {
            std::vector<const Outcome*> need = uncovered_all;
            if (need.empty())
            {
                for (const Outcome& o : r.outcomes) { if (o.Clean() && Includes(o.left, e_want)) { need.push_back(&o); } }
            }
            auto menu_covers = [&](const Outcome& o)
            {
                const std::uint64_t k = CoreKey(o.St());
                const Res orr = Resources(o.St(), false);
                for (const EngineReal& m : *t_menu_real)
                {
                    if (&m == &er_in || !m.Full()) { continue; }
                    if (CoreKey(m.st) == k && Covers(Resources(m.st, false), orr, nullptr)) { return true; }
                }
                return false;
            };
            bool all = !need.empty();
            for (const Outcome* o : need) { if (!menu_covers(*o)) { all = false; break; } }
            if (all)
            {
                Emit(C_DROP_COVERED, root, pre, plan, dropped + "; a lost action was not declared in the plan, and "
                                                      "every board a full payment reaches, another menu entry's own "
                                                      "line reaches with at least the resources (would-be APPLY-DROP)");
                return;
            }
        }
        if (full != nullptr)
        {
            const Outcome* show = uncovered != nullptr ? uncovered : full;
            std::string why = dropped + "; every action pays with " + ScriptText(show->script);
            if (!sib.empty())
            {
                why += ", reaching a board the menu's other order of these actions does not ("
                     + DiffText(full_sibs.front()->st, show->St()) + ")";
            }
            Emit(C_APPLY_DROP, root, pre, plan, why + RollbackCensus(root, pre, plan, er_in, e_want));
            return;
        }
        if (!sib.empty())
        {
            if (partial) { return; }   // no verdict on a partial side (CAPPED / UNMODELED said so above)
            Emit(C_DROP_COVERED, root, pre, plan, dropped + "; no payment of this order realises them all, "
                                                  "and another menu entry with the same actions does");
            return;
        }
        bool all_tried = true, other_partial = false;
        std::string other_why;   // the first reason another order's search was partial
        std::string order_hidden;   // an order that pays only off a hidden card (TapsHiddenCard): its card
        struct OrdersCost { long long a0 = t_dec_applies; ~OrdersCost() { g_cost_orders.fetch_add(t_dec_applies - a0); } } _orders_cost;
        std::vector<std::vector<TurnSolver::Plan>> folded;
        const std::vector<TurnSolver::Plan> alts = OtherOrders(plan, /*with_acts=*/true, &all_tried, kPhantomOrderBound,
                                                               /*fold=*/true, OrderFoldCheck() ? &folded : nullptr);
        // A sibling order is a hit-only search, but a partial NO cannot prove
        // PHANTOM. Give it the same on-demand cap retry as the plan's own
        // complete-side search. The hit-only path does not save a cursor, so
        // its rare retry starts from the root; ordinary orders still stop at
        // the initial 2,000-apply ceiling. Gods seed 30034901 reaches a full
        // sibling verdict below 20,000 and otherwise reports UNMODELED.
        const auto realize_order = [&](const TurnSolver::Plan& candidate)
            -> std::pair<Realization, int>
        {
            int cap = NodeCap();
            Realization got = Realize(root, candidate, pre, /*stop_at_full=*/true, {}, false,
                                      &e_want, &dropped_casts_used, nullptr, /*hit_only=*/true);
            if (got.capped && !got.mem_capped && t_node_cap == 0 && s_retry > cap && !DecisionOut())
            {
                const int saved = t_node_cap;
                t_node_cap = s_retry;
                got = Realize(root, candidate, pre, /*stop_at_full=*/true, {}, false,
                              &e_want, &dropped_casts_used, nullptr, /*hit_only=*/true);
                t_node_cap = saved;
                cap = s_retry;
                g_cap_retry.fetch_add(1, std::memory_order_relaxed);
                if (!got.capped) { g_cap_retry_ok.fetch_add(1, std::memory_order_relaxed); }
            }
            return { std::move(got), cap };
        };
        bool victim_order_skipped = false;
        const bool fixed_sac_victim = ResolveProvider(root).SacCostVictimFixed(root);
        for (std::size_t ai = 0; ai < alts.size(); ++ai)
        {
            const TurnSolver::Plan& alt = alts[ai];
            if (fixed_sac_victim && ViolatesHandSacVictimOrder(alt))
            { victim_order_skipped = true; continue; }
            if (DecisionOut())
            { other_partial = true; if (other_why.empty()) { other_why = "the decision work budget ran out"; } break; }
            // HIT-ONLY (item 5f, Jumbo seed 30094355 T4: 80 engine-drop T&N x Finale x Greaves plans spent the
            // decision's whole 300 priced s here, 6.76M of 6.77M applies). This loop reads only a HIT -- a Clean
            // outcome holding e_want -- and the partial signals. A script carrying a fail option can never be a hit
            // (Clean refuses any fail), nor can anything it reaches, so not building it (Realize's hit_only) drops
            // exactly the subtrees that cannot answer the question. The partial signals lose only notes from those
            // subtrees: an UNMODELED / unscripted / capped there says nothing about a fail-free payment, and every
            // fail-free script is still applied, in the same order, with the same Pareto prune (fail frontiers are
            // keyed apart). So the YES verdict (APPLY-DROP-ORDER) is unchanged, and the NO claim (PHANTOM) still
            // needs every fail-free payment of every order searched in full.
            auto [ra, alt_cap] = realize_order(alt);
            if (OrderFoldCheck() && ai < folded.size())
            {
                // MTG_ORACLE_ORDER_FOLD_CHECK: every order the fold skipped must realise exactly as its class's order.
                auto print = [&](const Realization& x)
                {
                    std::string t = "capped=" + std::to_string(x.capped ? 1 : 0) + " hit=" + std::to_string(x.hit)
                                  + " outs=" + std::to_string(x.outcomes.size());
                    for (const std::string& u : x.unmodeled) { t += " unm[" + u + "]"; }
                    for (const Outcome& o : x.outcomes)
                    {
                        t += " {" + std::to_string(CoreKey(o.St())) + " clean=" + std::to_string(o.Clean() ? 1 : 0)
                           + " " + ScriptText(o.script) + " u=" + o.unscripted + "}";
                    }
                    return t;
                };
                const std::string want_txt = print(ra);
                for (const TurnSolver::Plan& dup : folded[ai])
                {
                    const Realization rd = realize_order(dup).first;
                    const std::string got = print(rd);
                    if (got != want_txt && !DecisionOut())
                    {
                        std::fprintf(stderr, "[mana-oracle] ORDER-FOLD MISMATCH %s\n  class order {%s}: %s\n  folded order {%s}: %s\n",
                                     Ctx(root, pre).c_str(), PlanText(alt).c_str(), want_txt.c_str(), PlanText(dup).c_str(),
                                     got.c_str());
                        std::abort();
                    }
                }
            }
            if (ra.capped || !ra.unmodeled.empty())
            {
                other_partial = true;
                if (other_why.empty())
                {
                    other_why = ra.mem_capped ? std::string("an order's payment search hit the oracle's board memory budget")
                              : ra.capped ? "an order's payment search hit its cap (" + std::to_string(alt_cap) + " applies)"
                                          : ra.unmodeled.front();
                }
            }
            for (const Outcome& o : ra.outcomes)
            {
                if (!o.unscripted.empty())
                {
                    other_partial = true;
                    if (other_why.empty()) { other_why = "a mana choice the oracle does not drive: " + o.unscripted; }
                }
                if (!o.Clean() || !Includes(o.left, e_want) || !dropped_casts_used(o)) { continue; }
                // HIDDEN INFORMATION, as the ENUM-GAP pass reads it (TapsHiddenCard): an order is chosen when the plan
                // is, so an order that pays only off a card taken from the top of the library (a ritual Thrumming
                // Stone's ripple revealed) is no order the engine could have picked. Shadowborn gate sb-D2-20261114
                // s30057997 T4 {Apostle + Stone + Sire + Ritual}: Stone > Ritual pays Sire only with the library
                // Ritual the hand Ritual's ripple casts. Reported HIDDEN-INFO when no other order pays without one.
                {
                    std::string card;
                    if (TapsHiddenCard(root, o, &card))
                    {
                        if (order_hidden.empty()) { order_hidden = card; }
                        continue;
                    }
                }
                std::string order;
                for (const Action& a : alt.actions)
                {
                    if (a.kind == Action::Kind::PlayLand) { continue; }
                    order += (order.empty() ? "" : " > ")
                           + (a.kind == Action::Kind::CastFromHand ? a.card_name.str() : ActionKey(a));
                }
                if (won_cover(C_APPLY_DROP_ORDER)) { return; }
                g_rb[RB_ORDER].fetch_add(1, std::memory_order_relaxed);
                Emit(C_APPLY_DROP_ORDER, root, pre, plan,
                     dropped + "; the order " + order + " pays every action with " + ScriptText(o.script));
                return;
            }
        }
        if (!order_hidden.empty())
        {
            Emit(C_HIDDEN_INFO, root, pre, plan, dropped + "; the only order that pays every action uses " + order_hidden
                 + ", a card taken off the top of the library (hidden information, not an order's to know)");
            return;
        }
        if (other_full)
        {
            Emit(C_CONT_DIFFERS, root, pre, plan, dropped + "; the oracle's full realisations continued with different cards");
            return;
        }
        if (partial) { return; }   // no verdict on a partial side (CAPPED / UNMODELED said so above)
        // ...and a partial OTHER order is no verdict either, but it is said: the NO claim below needs every order's
        // search complete, and a silent return here would let an unchecked drop vanish from the counts.
        if (other_partial)
        {
            NoteUnmodeled("another order's search was partial");
            Emit(C_UNMODELED, root, pre, plan, dropped + "; no payment of this order realises it, and another order's "
                                               "search was partial: " + other_why);
            return;
        }
        // PHANTOM is a NO claim -- "no order and no payment realises it" -- so it needs every order tried.
        if (!all_tried)
        {
            NoteUnmodeled("too many actions to try every order");
            Emit(C_UNMODELED, root, pre, plan, dropped + "; no payment of this order realises it, and it has too "
                                               "many actions to try every order");
            return;
        }
        Emit(C_PHANTOM, root, pre, plan, dropped + (victim_order_skipped
            ? "; no policy-admissible order or payment realises it (a rejected order would cast the "
              "sacrifice spell before its fixed hand victim)"
            : "; no order or payment realises it"));
        return;
    }
    // ---- the engine realised the whole plan: I1 (cover) and I2 (domination) --------------------------
    // Only the oracle outcomes that played the SAME LINE are comparable: a plan cut at a draw
    // (a breakpoint) is continued by a solver inside the apply, from the board the payments left, so
    // two payments can lead to two different continuations. Those are different plans, not a mana
    // verdict on this one.
    const std::multiset<std::string> e_left = LeftHand(root, e);
    const std::string e_line = LineKey(root, e);
    bool same_line = false, more_line = false;
    for (const Outcome& o : r.outcomes)
    {
        if (!o.Full()) { continue; }
        if (o.line == e_line) { same_line = true; }
        else if (Includes(o.left, e_left)) { more_line = true; }
    }
    if (!same_line && !r.outcomes.empty() && !r.capped && unscripted.empty())
    {
        Emit(C_CONT_DIFFERS, root, pre, plan,
             std::string(more_line ? "every oracle realisation continued with MORE cards than the engine's"
                                   : "every oracle realisation continued with different cards")
             + " (the engine's continuation solver saw a different board)");
        return;
    }
    const std::uint64_t ek = CoreKey(e);
    const Res er = Resources(e, /*with_float=*/false);
    bool covered = false;
    const Outcome* best = nullptr;
    Res best_res;
    // THE REVEAL RULE (MTG_ORACLE_DOM_REVEAL_FLOAT, DEFAULT ON; =0 flags as before; checker-only). The comparison reads
    // the END boards without their floating pools (the plan is the whole main phase, so a unit still floating there is
    // spent on nothing). That is hindsight when the line took cards off the top of the library: a unit the engine's
    // payment floated BEFORE the draw was an option on the unseen card, and an untapped source that cannot make that
    // unit again is no cover for it -- the trade (Cascade Bluffs fed for {U}{U} to cycle Curator of Mysteries with a
    // {U} left for the card it draws, against the Bluffs kept up for a {C}) is decided by the card, which no payment
    // may read ("we cannot look at our actual future first", USER). So when the engine's line drew or looked
    // (TopTakenSet) and ended with mana floating, an oracle payment DOMINATES only if the sources it keeps up can
    // re-make that float (ReachesByTapping, the refine's float test); one that cannot still COVERS the engine's
    // outcome (no gap), it is just no strictly better payment. Census 2026-12-27: 972 of Unpredictable Cyclone's 1,002
    // DOMINATED-LAND flags (logs/payer-rank/report.md). The line DREW when the active player's cards_drawn_this_turn rose
    // (a cycle after Myriad Landscape's shuffling search leaves no library order for TopTakenSet to read) or took cards
    // off the top. Limitation: the float is read at the END, so a surplus floated AFTER the last draw is excused too.
    static const bool s_reveal_float = EnvOn("MTG_ORACLE_DOM_REVEAL_FLOAT", true);
    const bool reveal_float = s_reveal_float && !SelfHasLost(e)
        && e.floating_mana.Total() + e.floating_creature_mana.Total() + e.floating_bigspell_mana.Total()
               + e.floating_haste_c > 0
        && (e.players[static_cast<std::size_t>(e.active_player_index)].cards_drawn_this_turn
                > root.players[static_cast<std::size_t>(root.active_player_index)].cards_drawn_this_turn
            || !TopTakenSet(root, e).empty());
    // A candidate that taps a card the line took off the top (TapsHiddenCard) pays with the draw itself: no cover
    // either (Mirrorwing Dragon s7310019 T3, Forest#13 off Oracle's Restoration).
    // THE REVEAL POINTS (MTG_ORACLE_DOM_REVEAL_POINT, DEFAULT ON; =0 -> the verdict as before; checker-only). The rule
    // above judges a float at the END. A payment made BEFORE a mid-line draw or reveal is judged there too, by needs only
    // the revealed card creates. Unpredictable Cyclone s7310040 T4 {Ponder + dig:Curator}: the engine pays Ponder with
    // an Island, Ponder draws Brainstorm, and the continuation casts it off the other Island. The oracle's candidate
    // feeds Cascade Bluffs for {U}{U} to pay Ponder, floats the {U} through the draw, spends it on Brainstorm, and so
    // keeps an Island up at the end: a trade (an untapped Island and Bluffs for one {U}) that only the drawn Brainstorm
    // makes good. 358 of the census's ~930 Cyclone DOMINATED-LAND lines were that one decision. A payment may not read
    // the card ("We need to make the tricky payment decision before we reveal the new cards", USER). So at every
    // REVEAL POINT of the engine's line -- the board of its first payment request after a draw or a card taken off the
    // top (RevealTrack, recorded by EngineApply) -- the candidate, replayed with the same tracker, must stand on the
    // same battlefield and cover the engine's board there, floating pools included, by tapping what it kept up
    // (ReachesByTapping). Its later payments then differ from the engine's only in what the revealed cards let both
    // see. A candidate that fails still COVERS (no gap); it is no strictly better payment. A replay that does not
    // reproduce the candidate or meets a different number of reveal points is set aside the same way.
    auto points_ok = [&](const Outcome& oc) -> bool
    {
        if (er_in.reveal_pts.empty()) { return true; }
        std::vector<GameState> opts;
        GameState out;
        bool ok = ReplayScriptRevealPoints(root, pre, plan, oc.script, out, opts) && opts.size() == er_in.reveal_pts.size();
        for (std::size_t k = 0; ok && k < opts.size(); ++k)
        {
            const GameState& ob = opts[k];
            const GameState& eb = er_in.reveal_pts[k];
            const int a = eb.active_player_index;
            ok = ob.battlefield.size() == eb.battlefield.size()
              && ob.players[static_cast<std::size_t>(a)].library.size() == eb.players[static_cast<std::size_t>(a)].library.size()
              && ob.players[static_cast<std::size_t>(a)].cards_drawn_this_turn
                     == eb.players[static_cast<std::size_t>(a)].cards_drawn_this_turn;
            for (std::size_t i = 0; ok && i < eb.battlefield.size(); ++i)
            { ok = ob.battlefield[i].card.m_number == eb.battlefield[i].card.m_number; }
            ok = ok && ReachesByTapping(ob, eb);
        }
        if (!ok) { g_dom_reveal_point.fetch_add(1, std::memory_order_relaxed); }
        return ok;
    };
    auto dominance_ok = [&](const Outcome& oc, const GameState& ob, const GameState& eb) -> bool
    {
        if (reveal_float)
        {
            bool aligned = !TapsHiddenCard(root, oc, nullptr);
            aligned = aligned && ob.battlefield.size() == eb.battlefield.size();
            for (std::size_t i = 0; aligned && i < eb.battlefield.size(); ++i)
            { aligned = ob.battlefield[i].card.m_number == eb.battlefield[i].card.m_number; }
            if (!aligned || !ReachesByTapping(ob, eb))
            {
                g_dom_reveal_float.fetch_add(1, std::memory_order_relaxed);
                return false;
            }
        }
        return points_ok(oc);
    };
    for (const Outcome& o : r.outcomes)
    {
        if (!o.Full() || o.line != e_line || CoreKey(o.St()) != ek) { continue; }
        const Res orr = Resources(o.St(), /*with_float=*/false);
        bool strict = false;
        if (Covers(orr, er, &strict))
        {
            covered = true;
            if (strict && (best == nullptr || Covers(orr, best_res, nullptr)) && dominance_ok(o, o.St(), e))
            { best = &o; best_res = orr; }
        }
    }
    // Once the active player has lost, later life totals, shuffle order and permanents cannot
    // improve that outcome. In an armed damage line one replay may pay one more pain land after
    // the sticky-loss sentinel, producing kLostLife-1 while the engine has kLostLife. A loss
    // and a draw are different outcomes, so compare the opponent's raw loss as well. Keep the
    // ordinary resource comparison above first: it still reports a surviving improvement.
    if (!covered && SelfHasLost(e))
    {
        const bool engine_draw = dmgev::OpponentLostRaw(e);
        for (const Outcome& o : r.outcomes)
        {
            if (o.Full() && o.line == e_line && SelfHasLost(o.St())
                && dmgev::OpponentLostRaw(o.St()) == engine_draw)
            { covered = true; break; }
        }
    }
    // THE SWEEP UNDONE (UnSwept): when either side's end-of-main-1 sweep tapped lands, compare the boards the
    // payments left before it. Only a fallback, so every verdict the full boards reach stands; the class of a
    // cover found here is read off the pre-sweep resources.
    Res swept_er;
    bool swept_cover = false;
    if (!covered && !SelfHasLost(e))
    {
        bool any = !er_in.sweep_taps.empty();
        for (const Outcome& o : r.outcomes) { if (!o.sweep_taps.empty()) { any = true; break; } }
        if (any)
        {
            const GameState eu = UnSwept(e, er_in.sweep_taps, er_in.presweep_life);
            const std::uint64_t euk = CoreKey(eu);
            swept_er = Resources(eu, /*with_float=*/false);
            for (const Outcome& o : r.outcomes)
            {
                if (!o.Full() || o.line != e_line || SelfHasLost(o.St())) { continue; }
                const GameState ou = UnSwept(o.St(), o.sweep_taps, o.presweep_life);
                if (SelfHasLost(ou) || CoreKey(ou) != euk) { continue; }
                const Res orr = Resources(ou, /*with_float=*/false);
                bool strict = false;
                if (!Covers(orr, swept_er, &strict)) { continue; }
                covered = swept_cover = true;
                if (strict && (best == nullptr || Covers(orr, best_res, nullptr)) && dominance_ok(o, ou, eu))
                { best = &o; best_res = orr; }
            }
        }
    }
    // The engine's board under another ETB-dig pin, on the oracle's own payment (DigPinCovers): the dig pick is no
    // payment. Covered, nothing more to say (no strict-domination question: the boards are equal).
    if (!covered && !SelfHasLost(e) && DigPinCovers(root, pre, plan, r, e, e_line, ek, er)) { return; }
    if (!covered)
    {
        if (r.capped || !unscripted.empty()) { return; }
        // A gap the oracle can NAME (a source class it does not drive yet) is UNMODELED, not a defect in
        // what it does drive; only an unexplained gap is an ORACLE-GAP.
        if (!r.unmodeled.empty())
        {
            Emit(C_UNMODELED, root, pre, plan, "the engine reached a board the oracle cannot ("
                                               + r.unmodeled.front() + ")");
            return;
        }
        // ...but a same-line realisation only REACHED the engine's line; it is not the oracle's best payment.
        // EDF seed 3946 T4 (Conservatory, Eldrazi Displacer; the engine's continuation casts Training
        // Grounds): the painless payments the engine's own matches -- Brushland {C} + Trace of Abundance,
        // Mariposa + Fertile Ground -- float a {U}, and the continuation solver on THAT board cast nothing
        // more, while a one-tap-wider payment (a land more, 1 life more) happened to reach the engine's line.
        // Judged against that one alone, the plan read as a gap. When a different-line realisation is at
        // least the engine's life, the payment question is open on the continuation, not on the mana.
        const int e_life = e.players[static_cast<std::size_t>(e.active_player_index)].life;
        for (const Outcome& o : r.outcomes)
        {
            if (!o.Full() || o.line == e_line) { continue; }
            if (o.St().players[static_cast<std::size_t>(o.St().active_player_index)].life < e_life) { continue; }
            Emit(C_CONT_DIFFERS, root, pre, plan,
                 "the realisations on the engine's line do not cover it, and one at least as healthy continued "
                 "with different cards (the engine's continuation solver saw a different board)");
            return;
        }
        std::string why = r.outcomes.empty() ? std::string("the oracle reached no outcome at all")
                                             : std::to_string(r.outcomes.size()) + " oracle outcomes, none covers the engine's";
        for (const Outcome& o : r.outcomes)
        {
            if (!o.Full() || o.line != e_line) { continue; }
            why += " -- nearest " + ScriptText(o.script) + ": " + DiffText(e, o.St());
            break;
        }
        if (EnvOn("MTG_ORACLE_GAP_ALL"))   // DIAGNOSTIC: every outcome, not just the first same-line one
        {
            int k = 0;
            for (const Outcome& o : r.outcomes)
            {
                why += " ## o" + std::to_string(k++) + (o.Full() ? "" : "(partial)")
                     + (o.line == e_line ? "" : "(other line)") + " " + ScriptText(o.script) + ": " + DiffText(e, o.St());
            }
        }
        Emit(C_ORACLE_GAP, root, pre, plan, why + "; engine ended " + BoardText(e));
        return;
    }
    if (best != nullptr)
    {
        std::string what;
        const Cls c = DominanceClass(best_res, swept_cover ? swept_er : er, pre, &what);
        // Context tags (text only): cards the line took off the library (a draw, a look), and a dominating payment that
        // taps a card taken off the top (TapsHiddenCard).
        const int a = root.active_player_index;
        const long long dl = static_cast<long long>(root.players[a].library.size())
                           - static_cast<long long>(e.players[a].library.size());
        std::string tags;
        if (dl != 0) { tags += " [lib-" + std::to_string(dl) + "]"; }
        {
            std::string card;
            if (TapsHiddenCard(root, *best, &card)) { tags += " [hidden-tap " + card + "]"; }
        }
        Emit(c, root, pre, plan, what + " -- by paying " + ScriptText(best->script) + "; the engine ended "
                                 + BoardText(e) + tags);
    }
}

// ---- ENUM-GAP: one plan a MANA GATE kept off the menu ---------------------------------------------------------------
// What the menu offers, as the per-plan check reads it.
struct MenuView
{
    std::set<std::string>              on_menu;    // SiblingKey of every menu entry
    std::set<std::string>              observed;   // ...of every plan the observe-mode enumeration holds
    std::multimap<std::uint64_t, Res>  cores;      // every menu entry's engine end board: CoreKey -> resources
    std::vector<const GameState*>      boards;     // ...the boards themselves
    // The same, every mana land Aura's host forgotten (HostBlindCore / HostBlindRes; the entry's index in `boards`):
    // built on first use.
    mutable bool                                                        hb_built = false;
    mutable std::multimap<std::uint64_t, std::pair<Res, std::size_t>>   hb_cores;
};

// Level-3 trace of the ENUM-GAP pass's rejections (which rule set a paying realisation aside, and why).
void EgTrace(const GameState& root, bool pre, const TurnSolver::Plan& t, const std::string& what)
{
    if (Level() < 3 || (TraceTurn() != 0 && TraceTurn() != root.turn_number)) { return; }
    std::lock_guard<std::mutex> lk(g_print_mu);
    std::fprintf(stderr, "[mana-oracle]   enum-gap %s plan={%s}: %s\n", Ctx(root, pre).c_str(), PlanText(t).c_str(),
                 what.c_str());
}
MenuView MakeMenuViewOf(const std::vector<std::string>& keys, const std::vector<EngineReal>& real)
{
    MenuView mv;
    mv.on_menu.insert(keys.begin(), keys.end());
    for (const EngineReal& e : real)
    {
        mv.cores.emplace(CoreKey(e.st), Resources(e.st, /*with_float=*/false));
        mv.boards.push_back(&e.st);
    }
    return mv;
}
MenuView MakeMenuView(const std::vector<std::string>& keys, const std::vector<EngineReal>& real,
                      const std::vector<TurnSolver::Plan>& observed)
{
    MenuView mv = MakeMenuViewOf(keys, real);
    for (const TurnSolver::Plan& p : observed) { mv.observed.insert(SiblingKey(p)); }
    return mv;
}
// The same from the LAZILY held observe-mode menu (TurnSolver::MainPlanSeq). SiblingKey reads only land_decided,
// land_to_play and the actions, and no fan varies any of them, so every entry of a fan has its prototype's key:
// one key per fan is the same set.
MenuView MakeMenuView(const std::vector<std::string>& keys, const std::vector<EngineReal>& real,
                      const TurnSolver::MainPlanSeq& observed)
{
    MenuView mv = MakeMenuViewOf(keys, real);
    for (std::size_t i = 0, n = observed.size(); i < n; i = observed.FanEnd(i))
    { mv.observed.insert(SiblingKey(observed.Shared(i))); }
    return mv;
}

struct GapVerdict
{
    Cls         cls = C_N;    // C_N: nothing to report
    std::string detail;
};

// The verdict on one paying realisation `o` of `t` (an order of the gate-rejected plan `p`; `reordered`: not p's own
// order): C_N when it is no missing option -- it did not use the plan's cards or cast its spells, or the menu reaches
// its board with at least its resources (exactly, or with the land Auras' hosts aside) -- else the class and text.
GapVerdict JudgeHit(const GameState& state, bool pre, const TurnSolver::Plan& t, bool reordered, const Outcome& o,
                    const std::multiset<std::string>& want, int n_casts, const MenuView& mv)
{
    GapVerdict v;
    // KEYED AS THE MENU IS. JudgeHit runs inside Realize, which keys the plan's own sources apart (t_plan_srcs: an
    // equip's Equipment and its creature, a sac source; t_key_twin_taps) -- but the menu's boards were keyed outside
    // any realisation (MakeMenuView). Compared that way, the same board reads "fewer resources" on exactly the keyed
    // entries ("U:Golem-Skin Gauntlets|..|plan#25 1>0"): 147 of KittyEquipment's 183 ENUM-GAPs (mana-clean r2,
    // 2026-11-04) were Sigarda's Aid boards a menu entry reaches. Another plan's sources mean nothing here.
    struct Unkeyed
    {
        const std::set<int>* saved_srcs = t_plan_srcs;
        bool                 saved_twin = t_key_twin_taps;
        Unkeyed()  { t_plan_srcs = nullptr; t_key_twin_taps = false; }
        ~Unkeyed() { t_plan_srcs = saved_srcs; t_key_twin_taps = saved_twin; }
    } _unkeyed;
    // Every hand card the plan names really used (not put back on the library), and every cast really cast (an
    // action can also be skipped silently -- its card no longer in hand -- which no drop sink reports).
    if (!Includes(UsedFromHand(state, o.St()), want)) { return v; }
    if (o.St().spells_cast_this_turn - state.spells_cast_this_turn < n_casts) { return v; }
    const auto range = mv.cores.equal_range(CoreKey(o.St()));
    const Res hr = Resources(o.St(), /*with_float=*/false);
    // The menu reaches this board already, with at least the resources.
    for (auto it = range.first; it != range.second; ++it) { if (Covers(it->second, hr, nullptr)) { return v; } }
    // ...or reaches it with a land Aura on another host and still at least the resources (see IsManaLandAura).
    if (HasManaLandAura(o.St()))
    {
        if (!mv.hb_built)
        {
            for (std::size_t i = 0; i < mv.boards.size(); ++i)
            {
                if (!HasManaLandAura(*mv.boards[i])) { continue; }
                mv.hb_cores.emplace(HostBlindCore(*mv.boards[i]), std::make_pair(HostBlindRes(*mv.boards[i]), i));
            }
            mv.hb_built = true;
        }
        const auto hb = mv.hb_cores.equal_range(HostBlindCore(o.St()));
        const Res hbr = HostBlindRes(o.St());
        for (auto it = hb.first; it != hb.second; ++it)
        {
            if (!Covers(it->second.first, hbr, nullptr)) { continue; }
            g_eg_host_blind.fetch_add(1, std::memory_order_relaxed);
            EgTrace(state, pre, t, "host-blind: paying it with " + ScriptText(o.script) + " ends " + BoardText(o.St())
                                   + "; menu entry #" + std::to_string(it->second.second) + " ends "
                                   + BoardText(*mv.boards[it->second.second]));
            return v;
        }
    }
    // The menu reaches this board but with LESS of something, and nothing more: that is a payment dominating a menu
    // entry's -- the same finding, and the same class, as a DOMINATED-* on the entry itself (an extra untapped land
    // stays DOMINATED-LAND, counted, not flagged).
    for (auto it = range.first; it != range.second; ++it)
    {
        if (!Covers(hr, it->second, nullptr)) { continue; }
        std::string what;
        v.cls    = DominanceClass(hr, it->second, pre, &what);
        v.detail = what + " -- a mana gate kept this plan off the menu, and paying it with " + ScriptText(o.script)
                 + " reaches a menu entry's board with more";
        return v;
    }
    std::string order;
    if (reordered)
    {
        for (const Action& a : t.actions)
        { if (a.kind == Action::Kind::CastFromHand) { order += (order.empty() ? "" : " > ") + a.card_name.str(); } }
    }
    v.cls    = C_ENUM_GAP;
    v.detail = "a mana gate kept this plan off the menu, but " + (order.empty() ? std::string("it") : "casting " + order)
             + " pays every action with " + ScriptText(o.script)
             + (range.first != range.second
                    ? " (the menu reaches this board only with fewer resources: " + MoreText(hr, range.first->second) + ")"
                    : "");
    return v;
}

// Is the gate-rejected plan `p` an option the menu lacks? Each order of it is realised, every payment, until one pays
// every action; that realisation is then judged (JudgeHit). A paying realisation that is no realisation of `p` itself
// does not stop the search: one that skipped an action of the plan (PerformedPlan) is the plan without it -- on the
// menu, or a plan of the observe-mode enumeration checked on its own; one that tapped a land a continuation played
// (TapsContinuationLand) is the plan with that land drop, checked on its own too; one that tapped a card it took off
// the top of the library (TapsHiddenCard) is clairvoyant, and reported as HIDDEN-INFO when nothing else pays.
GapVerdict EnumGapPlan(const GameState& state, bool pre, const TurnSolver::Plan& p, const MenuView& mv)
{
    GapVerdict v;
    // Combo machinery the oracle does not drive: a combo-route macro, or a LOOP-COUNT variant (a chosen_x on a spell
    // with no {X} -- AccomplishedAlchemist's Galvanic Alchemist untap loops carry their iteration count there,
    // x1000000 meaning "until done").
    for (const Action& a : p.actions)
    {
        const bool combo = a.kind == Action::Kind::ComboRoute
                        || (a.chosen_x > 0 && a.def != nullptr && !a.def->card.m_mana_cost.has_x
                            && a.def->card.m_mana_cost.x_pips == 0);
        if (combo) { NoteUnmodeled("gate-rejected loop / combo variant (not driven)"); return v; }
    }
    const std::multiset<std::string> want = PlanHandCards(p);
    int n_casts = 0;
    for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { ++n_casts; } }
    NoSacActionScope _no_sac_route;
    GapVerdict hidden;   // the first clairvoyant realisation that would otherwise have been reported
    std::vector<TurnSolver::Plan> tries{ p };
    for (const TurnSolver::Plan& alt : OtherOrders(p)) { tries.push_back(alt); }
    for (std::size_t ti = 0; ti < tries.size(); ++ti)
    {
        const TurnSolver::Plan& t = tries[ti];
        // The first full outcome ends this order's search, as it always has -- and when its verdict is nothing to
        // report (the menu reaches it), that is the order's answer. Only an outcome that WOULD be reported is
        // asked the costlier questions (a replay per action), and one that fails them lets the search go on.
        GapVerdict w;
        const OutcomeTest accept = [&](const Outcome& o) -> bool
        {
            w = JudgeHit(state, pre, t, ti > 0, o, want, n_casts, mv);
            if (w.cls == C_N) { return true; }
            std::vector<TurnSolver::Plan> chain;   // every plan the removals pass through, in both orders (PerformedPlan)
            PerformedPlan(state, pre, t, o, &chain, /*acts_first=*/true);
            PerformedPlan(state, pre, t, o, &chain, /*acts_first=*/false);
            for (const TurnSolver::Plan& done : chain)
            {
                const std::string dk = SiblingKey(done);
                if (mv.on_menu.count(dk) != 0 || mv.observed.count(dk) != 0)
                {
                    g_eg_noop.fetch_add(1, std::memory_order_relaxed);
                    EgTrace(state, pre, t, "noop: paying it with " + ScriptText(o.script) + " realises {" + PlanText(done)
                                           + "}, which is " + (mv.on_menu.count(dk) != 0 ? "on the menu" : "enumerated"));
                    return false;
                }
            }
            std::string card, land;
            int land_num = 0;
            if (TapsContinuationLand(state, t, o, &card, &land, &land_num))
            {
                TurnSolver::Plan with_land = t;
                with_land.land_to_play = land;
                const std::string lk = SiblingKey(with_land);
                if (mv.on_menu.count(lk) != 0 || mv.observed.count(lk) != 0)
                {
                    g_eg_cont_land.fetch_add(1, std::memory_order_relaxed);
                    EgTrace(state, pre, t, "cont-land: paying it with " + ScriptText(o.script) + " taps " + card
                                           + ", a land from hand the plan did not play; the plan playing it is "
                                           + (mv.on_menu.count(lk) != 0 ? "on the menu" : "enumerated"));
                    return false;
                }
                // ...or the cast that land paid is one the deck's provider refuses once that land is played
                // (ContLandCastProviderPruned): a provider prune, not a mana gate.
                std::string pruned;
                if (ContLandCastProviderPruned(state, pre, t, o, land_num, &pruned))
                {
                    g_eg_provider.fetch_add(1, std::memory_order_relaxed);
                    EgTrace(state, pre, t, "provider: paying it with " + ScriptText(o.script) + " taps " + card
                                           + ", a land from hand the plan did not play, for " + pruned
                                           + ", which the deck's provider refuses once that land is played");
                    return false;
                }
            }
            if (TapsHiddenCard(state, o, &card))
            {
                g_eg_hidden.fetch_add(1, std::memory_order_relaxed);
                EgTrace(state, pre, t, "hidden: paying it with " + ScriptText(o.script) + " uses " + card);
                if (hidden.cls == C_N)
                {
                    hidden.cls    = C_HIDDEN_INFO;
                    hidden.detail = "the only payments found use " + card + ", a card the plan took off the top of "
                                    "the library (hidden information, not a gate's to know): " + w.detail;
                }
                return false;
            }
            return true;
        };
        const Realization r = Realize(state, t, pre, /*stop_at_full=*/true, {}, false, nullptr, &accept, nullptr,
                                      /*hit_only=*/true);
        if (r.hit < 0 || w.cls == C_N) { continue; }   // another order may reach a board the menu does not
        if (w.cls == C_ENUM_GAP) { g_rb[RB_OFF_MENU].fetch_add(1, std::memory_order_relaxed); }
        return w;
    }
    return hidden;
}
} // namespace

void NoteRevealPayImpl(const GameState& s)
{
    RevealTrack& t = *t_reveal_track;
    if (t.requests > 0)
    {
        const int a = s.active_player_index;
        const bool drew = s.players[static_cast<std::size_t>(a)].cards_drawn_this_turn
                        > t.last.players[static_cast<std::size_t>(a)].cards_drawn_this_turn;
        if (drew || !TopTakenSet(t.last, s).empty()) { t.points.push_back(s); }
    }
    ++t.requests;
    t.last = s;
}

void NoteContinuation(const GameState& s, const TurnSolver::Plan& cp)
{
    Hook* const h = t_hook;
    if (h == nullptr || &s != h->target || h->ended || h->safe) { return; }
    std::uint64_t x = std::hash<std::string>{}(cp.land_decided ? "land=" + cp.land_to_play : std::string("land?"));
    for (const Action& a : cp.actions) { x = (x ^ std::hash<std::string>{}(ActionKey(a))) * 0x100000001b3ULL; }
    // Order-sensitive and never 0 once a continuation was noted (a FrontierRec's 0 means "none").
    h->cont_sig = ((h->cont_sig ^ x) * 0x9E3779B97F4A7C15ULL) | 1ULL;
}

bool DecisionBudgetActive() { return t_dec_limit > 0; }

namespace
{
std::atomic<long long> g_dcen_n[8], g_dcen_ns[8];
bool DeriveCensusOn() { static const bool v = EnvOn("MTG_ORACLE_DERIVE_CENSUS"); return v; }
struct DeriveCensusReport
{
    ~DeriveCensusReport()
    {
        if (!DeriveCensusOn()) { return; }
        for (int i = 0; i < 8; ++i)
        {
            if (g_dcen_n[i].load() == 0) { continue; }
            std::fprintf(stderr, "=== MANA ORACLE derive census: muted=%d post_frontier=%d front_only=%d n=%lld cpu_ms=%lld ===\n",
                         i & 1, (i >> 1) & 1, (i >> 2) & 1, g_dcen_n[i].load(), g_dcen_ns[i].load() / 1000000);
        }
    }
} g_derive_census_report;
}
bool ParetoFastAgreesForTest(const std::map<std::string, int>& y, const std::map<std::string, int>& x)
{
    bool s1 = false, s2 = false;
    const bool c1 = ParetoCovers(y, x, s1);
    const bool c2 = ParetoCoversFast(ParetoSigOf(y, true), ParetoSigOf(x, true), s2);
    const bool screen_ok = !c1 || ParetoSigMayCover(ParetoSigOf(y, true), ParetoSigOf(x, true), s1);
    return c1 == c2 && (!c1 || s1 == s2) && screen_ok;
}
int DeriveCensusSlot(bool front_only)
{
    if (t_dec_limit > 0) { ++t_ph_derives; }
    if (!DeriveCensusOn() || t_dec_limit <= 0) { return -1; }
    const bool post = t_hook != nullptr && t_hook->ended;
    return (workctr::t_mute > 0 ? 1 : 0) | (post ? 2 : 0) | (front_only ? 4 : 0);
}
void DeriveCensusAdd(int slot, long long ns)
{
    if (slot < 0) { return; }
    g_dcen_n[slot].fetch_add(1, std::memory_order_relaxed);
    g_dcen_ns[slot].fetch_add(ns, std::memory_order_relaxed);
}

bool DecisionBudgetExceededWithOdo(long long pending_visits, bool force_wall_poll)
{
    if (t_dec_limit <= 0) { return false; }
    if (DecisionOut()) { return true; }
    // EnumChargeScope posts its odometer work at EXIT, so a long breakpoint
    // derivation otherwise cannot see the priced decision limit while it runs.
    // Count its pending visits here, even inside a muted virtual-cache recompute:
    // stopping an incomplete observer audit must be reported as capped, never
    // allowed to create a clean verdict from a truncated continuation list.
    if (DecisionSpentNs() + workctr::kPriceNs[workctr::kOdoVisit] * pending_visits >= t_dec_limit)
    { t_dec_forced_cap = true; return true; }
    // Physical work in a muted cache recompute is deliberately absent from
    // workctr::t_priced. The oracle still did that work, and one audit can
    // repeat thousands of such derivations. This wall backstop is diagnostic
    // only: it never turns a miss into a clean result, and is polled at a
    // stride so the ordinary breakpoint walk does not read a clock per plan.
    if (BackstopUnitsOn())
    {   // deterministic: the counted oracle-side work (DecisionOut's backstop), with the pending odometer visits
        if (DecisionSpentNs() + OracleSideNs() + workctr::kPriceNs[workctr::kOdoVisit] * pending_visits >= t_dec_limit)
        { t_dec_wall_cap = true; t_dec_forced_cap = true; return true; }
        return false;
    }
    if (force_wall_poll || ++t_dec_wall_polls >= 4096)
    {
        t_dec_wall_polls = 0;
        if (BackstopNowNs() - t_dec_wall_start >= t_dec_limit)
        { t_dec_wall_cap = true; t_dec_forced_cap = true; return true; }
    }
    return false;
}

bool CoversEngineOutcome(const GameState& state, bool pre, const TurnSolver::Plan& plan, bool scripted_only)
{
    RevealLogPause pause;
    const EngineReal er = EngineApply(state, pre, plan);
    if (!er.Full()) { return false; }
    const LineAuraHostScope line_aura_hosts(state, er.st);
    const Realization r = Realize(state, plan, pre, /*stop_at_full=*/false);
    const std::string e_line = LineKey(state, er.st);
    const std::uint64_t ek = CoreKey(er.st);
    const Res eres = Resources(er.st, /*with_float=*/false);
    for (const Outcome& o : r.outcomes)
    {
        if (!o.Full() || o.line != e_line || CoreKey(o.St()) != ek) { continue; }
        if (scripted_only && !o.unscripted.empty()) { continue; }
        if (Covers(Resources(o.St(), /*with_float=*/false), eres, nullptr)) { return true; }
    }
    return !scripted_only && !SelfHasLost(er.st) && DigPinCovers(state, pre, plan, r, er.st, e_line, ek, eres);
}

std::vector<std::string> PlanVerdict(const GameState& state, bool pre, const TurnSolver::Plan& plan,
                                     const std::vector<TurnSolver::Plan>& menu)
{
    RevealLogPause pause;
    std::vector<EngineReal> real;
    real.reserve(menu.size());
    for (const TurnSolver::Plan& p : menu) { real.push_back(EngineApply(state, pre, p)); }
    const std::string key = SiblingKey(plan);
    std::vector<const EngineReal*>       sibs;
    std::vector<const TurnSolver::Plan*> sib_plans;
    for (std::size_t i = 0; i < menu.size(); ++i)
    {
        if (!real[i].Full() || SiblingKey(menu[i]) != key) { continue; }
        sibs.push_back(&real[i]);
        sib_plans.push_back(&menu[i]);
    }
    std::vector<std::string> got;
    std::vector<std::string>* saved = t_emit_capture;
    t_emit_capture = &got;
    const std::vector<EngineReal>* saved_menu = t_menu_real;
    t_menu_real = &real;   // the whole menu, as AuditDecision hands it (the undeclared-drop cover)
    AuditPlan(state, pre, plan, EngineApply(state, pre, plan), sibs, sib_plans);
    t_menu_real = saved_menu;
    t_emit_capture = saved;
    return got;
}

std::vector<std::vector<std::string>> MenuVerdicts(const GameState& state, bool pre,
                                                   const std::vector<TurnSolver::Plan>& menu, bool table_memo,
                                                   long long* hits)
{
    RevealLogPause pause;
    PayTableMemoScope memo(table_memo);
    const long long h0 = g_ptm_hits.load();
    std::vector<EngineReal> real;
    real.reserve(menu.size());
    for (const TurnSolver::Plan& p : menu) { real.push_back(EngineApply(state, pre, p)); }
    std::vector<std::vector<std::string>> out;
    const std::vector<EngineReal>* saved_menu = t_menu_real;
    t_menu_real = &real;
    std::vector<std::string>* saved = t_emit_capture;
    for (std::size_t i = 0; i < menu.size(); ++i)
    {
        std::vector<const EngineReal*>       sibs;
        std::vector<const TurnSolver::Plan*> sib_plans;
        for (std::size_t j = 0; j < menu.size(); ++j)
        {
            if (!real[j].Full() || SiblingKey(menu[j]) != SiblingKey(menu[i])) { continue; }
            sibs.push_back(&real[j]);
            sib_plans.push_back(&menu[j]);
        }
        std::vector<std::string> got;
        t_emit_capture = &got;
        AuditPlan(state, pre, menu[i], real[i], sibs, sib_plans);
        out.push_back(std::move(got));
    }
    t_emit_capture = saved;
    t_menu_real = saved_menu;
    if (hits != nullptr) { *hits = g_ptm_hits.load() - h0; }
    return out;
}

long long GoalFoldedFrontiers() { return g_goal_folded.load(); }
long long GoalFoldRedos() { return g_goal_fold_redo.load(); }
void LeftoverFoldOverrideForTest(int v) { t_lf_override = v; }
long long LeftoverFoldedProbes() { return g_lf_folded.load(); }
long long LeftoverFoldMismatches() { return g_lf_bad.load() + g_lf_conflict.load() + g_lf_spill.load(); }

// ---- THE EXECUTOR'S PAYMENT SCRIPT (ManaOracle.h) -------------------------------------------------------
}   // namespace manaoracle
// TurnSolver.cpp (next to SimulateOneCombat, sharing its pre-declaration body CombatPreDeclare): the rollout combat's
// DECLARATION alone, on `state` (mutated -- call on a copy); indices into `state` as it stands afterwards.
std::vector<int> RolloutCombatDeclaration(GameState& state);
namespace manaoracle
{
// MTG_REAL_PAY_ATTACK_PIN: real declarations the scored-combat pin changed (AIEngine::DeclareAttackers).
std::atomic<long long> g_real_pay_atk_pin_changed{0};
namespace
{
std::atomic<long long> g_rps_asked{0}, g_rps_dom{0}, g_rps_served{0}, g_rps_abandoned{0}, g_rps_us{0};
struct RpsReport
{
    ~RpsReport()
    {
        static const bool s_on = EnvOn("MTG_PAY_REFINE_STATS");
        if (!s_on) { return; }
        std::fprintf(stderr, "=== REAL PAY SCRIPT: asked=%lld dominating=%lld served-to-end=%lld abandoned=%lld "
                     "atk-pin-changed=%lld ms=%lld ===\n",
                     g_rps_asked.load(), g_rps_dom.load(), g_rps_served.load(), g_rps_abandoned.load(),
                     g_real_pay_atk_pin_changed.load(), g_rps_us.load() / 1000);
    }
} g_rps_report;
}

bool PlanPaymentScript(const GameState& state, const TurnSolver::Plan& plan, bool pre,
                       std::vector<PayOption>& script, std::string* what,
                       std::vector<int>* attack_pin, bool* attack_pin_ok)
{
    if (attack_pin_ok != nullptr) { *attack_pin_ok = false; }
    if (attack_pin != nullptr)    { attack_pin->clear(); }
    if (t_hook != nullptr || state.dmg_events_armed || plan.actions.empty()) { return false; }
    for (const Action& x : plan.actions) { if (x.kind == Action::Kind::ComboRoute) { return false; } }
    g_rps_asked.fetch_add(1, std::memory_order_relaxed);
    struct Clock
    {
        std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
        ~Clock()
        {
            g_rps_us.fetch_add(std::chrono::duration_cast<std::chrono::microseconds>(
                                   std::chrono::steady_clock::now() - t0).count(), std::memory_order_relaxed);
        }
    } clock;
    RevealLogPause quiet;
    // No eaten body in a script real play runs (the default-OFF MTG_REAL_PAY_SCRIPT stays exactly as it was: the
    // fodder faces are the audit's, OracleSacFodderOn).
    const NoFodderScope no_fodder;
    const int a = state.active_player_index;
    const EngineReal er = EngineApply(state, pre, plan);
    // A line that draws, reveals or casts what the plan did not name continues on cards nobody knew when it
    // was paid for: its later payments are not the oracle's to fix (the real continuation is searched).
    if (er.st.players[a].library.size() != state.players[a].library.size()) { return false; }
    {
        std::multiset<std::string> named = PlanHandCards(plan);
        if (plan.land_decided && !plan.land_to_play.empty()) { named.insert(plan.land_to_play); }
        if (!Includes(named, LeftHand(state, er.st))) { return false; }
    }
    const bool full = er.Full();
    const bool spent = er.st.players[a].life < state.players[a].life
                    || er.st.players[a].energy_counters < state.players[a].energy_counters;
    if (full && !spent && AllFloat(er.st) == 0) { return false; }
    struct CapScope
    {
        int saved;
        explicit CapScope(int c) : saved(t_node_cap) { t_node_cap = c; }
        ~CapScope() { t_node_cap = saved; }
    };
    static const int s_cap = std::max(1, EnvInt("MTG_REAL_PAY_NODES", 600));
    // Run the script on the REAL (unmasked) board, one apply: what it reaches, if it reaches the end.
    auto replay = [&](const std::vector<PayOption>& sc, Outcome& out) -> bool
    {
        CapScope one(1);
        Realization rr = Realize(state, plan, pre, /*stop_at_full=*/false, sc);
        if (rr.outcomes.size() != 1) { return false; }
        out = std::move(rr.outcomes.front());
        return out.Clean() && out.unscripted.empty();
    };
    // A DROPPED action is not this script's to pay. The search scored the plan by exactly this apply -- the cast it
    // drops included -- so paying it plays a line nobody evaluated. The A/B said so plainly (seed 1130001, 39
    // decks, 20,910 paired games): 17 slower, 0 faster, 15 of them this branch -- Preordain cast beside Izzet
    // Signet (NivMizzetCombo gi214 T4 -> T5), Dragonlord Kolaghan after Pyretic Ritual (Dragonstorm gi234 T5 ->
    // T7), Predatory Sliver's replicate traded for Aether Vial (slivers gi27 T4 -> T5). A drop is the search's
    // apply to fix, where the evaluation sees it.
    if (!full) { return false; }
    // Every action paid: a realisation that DOMINATES the engine's, out of the sources the engine's line tapped
    // (a dominating one can tap nothing else -- see RefinePayment). The table is narrowed by masking every source
    // the line left untapped; each candidate is then replayed on the real board and compared there.
    GameState masked = state;
    for (std::size_t i = 0; i < masked.battlefield.size() && i < er.st.battlefield.size(); ++i)
    {
        Permanent& p = masked.battlefield[i];
        if (p.controller_index != a || p.tapped || er.st.battlefield[i].card.m_number != p.card.m_number) { continue; }
        if (!er.st.battlefield[i].tapped && IsManaSourceNow(state, p)) { p.tapped = true; }
    }
    Realization r;
    {
        CapScope cap(s_cap);
        r = Realize(masked, plan, pre, /*stop_at_full=*/false);
    }
    const std::string   e_line = LineKey(state, er.st);
    const std::uint64_t ek     = CoreKey(er.st);
    const Res           eres   = Resources(er.st, /*with_float=*/false);
    bool found = false;
    int  best_untapped = -1, best_life = 0, best_energy = 0;
    for (const Outcome& o : r.outcomes)
    {
        if (!o.Clean() || !o.unscripted.empty()) { continue; }
        Outcome real;
        if (!replay(o.script, real) || real.line != e_line || CoreKey(real.St()) != ek) { continue; }
        bool strict = false;
        if (!Covers(Resources(real.St(), /*with_float=*/false), eres, &strict) || !strict) { continue; }
        int untapped = 0;
        for (const Permanent& p : real.St().battlefield) { if (p.controller_index == a && !p.tapped) { ++untapped; } }
        const int life = real.St().players[a].life, energy = real.St().players[a].energy_counters;
        if (!found || untapped > best_untapped || (untapped == best_untapped
            && (life > best_life || (life == best_life && energy > best_energy))))
        {
            found = true; best_untapped = untapped; best_life = life; best_energy = energy;
            script = real.script;
        }
    }
    if (found && what != nullptr) { *what = "dominates the engine's payment"; }
    if (found) { g_rps_dom.fetch_add(1, std::memory_order_relaxed); }
    // THE SCORED COMBAT (MTG_REAL_PAY_ATTACK_PIN). The search priced this line on er.st -- the engine's own taps --
    // and its combat declared the attackers the provider chose THERE. Declared on the script's board instead, an
    // attack rule that reads untapped mana sees the sources the script saved and can hold a creature the scored
    // line swung (FiveColour s1130288 gi287 T5: Breeding Pool left untapped -> 2 mana -> Bloom Tender {1}{G} is
    // castable -> Deathrite Shaman held; the line scored at 8 life realised 9 and the T6 kill slipped to T7). Read
    // under the plan's own searched dork-combat variant (Plan::atk_dork_release), as the search's combat was.
    if (found && pre && attack_pin != nullptr)
    {
        const int saved_ov = g_dork_atk_override;
        const int rel = plan.atk_dork_release;
        if (DorkAtkSearchEnabled() && rel >= 1)
        { g_dork_atk_override = (rel == 1) ? 1 : (rel == 2 ? 0 : (rel == 3 ? 3 : (rel == 4 ? 4 : -1))); }
        // One entry per creature we control on the scored board: +number = it attacked there, -number = it did
        // not. A body that is not listed (one a beginning-of-combat effect creates) is left to the heuristic.
        // Declared the way the search's combat declares (TurnSolver RolloutCombatDeclaration: the pool empties first
        // -- a float the engine's payment left is gone by the declaration, and the attack rule must not count it).
        bool ok = er.st.pending_extra_combats == 0;   // an extra combat runs first: the boards part after it
        GameState cb = er.st;
        const std::vector<int> atk = ok ? ::RolloutCombatDeclaration(cb) : std::vector<int>{};
        for (int i = 0; ok && i < static_cast<int>(cb.battlefield.size()); ++i)
        {
            const Permanent& q = cb.battlefield[static_cast<std::size_t>(i)];
            if (q.controller_index != a) { continue; }
            const bool attacked = std::find(atk.begin(), atk.end(), i) != atk.end();
            if (!attacked && !q.card.IsCreature() && !q.is_animated) { continue; }
            if (q.card.m_number == 0) { ok = false; break; }   // an unnumbered body cannot be re-found
            attack_pin->push_back(attacked ? q.card.m_number : -q.card.m_number);
        }
        g_dork_atk_override = saved_ov;
        static const bool s_rpat = EnvOn("MTG_REAL_PAY_ATK_TRACE");   // DIG TRACE (default off)
        if (s_rpat)
        {
            std::string eb, rb;
            for (const Permanent& q : er.st.battlefield)
            { if (q.controller_index == a) { eb += std::to_string(q.card.m_number) + (q.tapped ? "T " : " "); } }
            Outcome real;
            if (replay(script, real))
            {
                for (const Permanent& q : real.St().battlefield)
                { if (q.controller_index == a) { rb += std::to_string(q.card.m_number) + (q.tapped ? "T " : " "); } }
            }
            std::fprintf(stderr, "[rp-atk] engine-apply board: %s| script board: %s| opp %d\n", eb.c_str(), rb.c_str(),
                         er.st.players[1 - a].life);
        }
        if (!ok) { attack_pin->clear(); }
        if (attack_pin_ok != nullptr) { *attack_pin_ok = ok; }
    }
    return found;
}

RealPayScope::RealPayScope(GameState& s, std::vector<PayOption> script)
{
    h.target = &s;
    h.script = std::move(script);
    h.safe   = true;
    saved    = t_hook;
    t_hook   = &h;
    static const bool s_rpt = EnvOn("MTG_REAL_PAY_TRACE");   // DIG TRACE (default off)
    if (s_rpt)
    {
        std::fprintf(stderr, "[rp-script] T%d %zu entries:\n", s.turn_number, h.script.size());
        for (const PayOption& o : h.script)
        {
            std::string t;
            for (const TurnSolver::PreTap& x : o.taps) { t += " " + x.name + "#" + std::to_string(x.num) + "/" + std::to_string(x.color); }
            std::fprintf(stderr, "[rp-script]   %s eng=%d fail=%d stash=%d taps:%s\n", o.what.c_str(), o.engine ? 1 : 0,
                         o.fail ? 1 : 0, o.stash.Total(), t.c_str());
        }
    }
}

RealPayScope::~RealPayScope()
{
    t_hook = saved;
    if (h.abandoned) { g_rps_abandoned.fetch_add(1, std::memory_order_relaxed); }
    else if (h.next >= h.script.size()) { g_rps_served.fetch_add(1, std::memory_order_relaxed); }
}

struct CoinFlipWorstCaseScope   // SpellEffects.h g_coin_flip_worst_case: the oracle's copies lose every flip
{
    bool saved;
    CoinFlipWorstCaseScope() : saved(g_coin_flip_worst_case) { g_coin_flip_worst_case = true; }
    ~CoinFlipWorstCaseScope() { g_coin_flip_worst_case = saved; }
    CoinFlipWorstCaseScope(const CoinFlipWorstCaseScope&)            = delete;
    CoinFlipWorstCaseScope& operator=(const CoinFlipWorstCaseScope&) = delete;
};

void AuditDecision(const GameState& state, bool is_pre_combat)
{
    if (!On() || t_hook != nullptr) { return; }
    // MTG_MANA_ORACLE_ONLY_TURN=<t> (diagnostic, default 0 = off): audit only turn t's decisions -- a cheap repro of
    // one turn of a game whose earlier turns cost hours to audit (play is the same with the oracle on or off).
    static const int s_only_turn = std::max(0, EnvInt("MTG_MANA_ORACLE_ONLY_TURN", 0));
    if (s_only_turn > 0 && state.turn_number != s_only_turn) { return; }
    const auto t0 = std::chrono::steady_clock::now();
    g_decisions.fetch_add(1, std::memory_order_relaxed);
    RevealLogPause pause;   // quiet: no logger, no viewer sink, not the real game (g_real_resolution)
    const CoinFlipWorstCaseScope worst_flips;   // no payment rests on a flip not yet won
    // CHECKER ONLY: the engine's caches, decision epoch and work counters come back exactly as they were, so
    // play is byte-identical with the oracle on or off (TurnSolver::ObserverIsolationScope; Bruna seed
    // 30003487 gi3487 won T4 on / T5 off before it).
    TurnSolver::ObserverIsolationScope isolate;
    OppKeyScope opp_keyed(1);
    PayTableMemoScope pay_table_memo;   // MTG_ORACLE_PAY_TABLE_MEMO: this decision's frontier tables
    struct DecBudgetScope
    {
        long long saved_n, saved_start, saved_lim;
        bool saved_forced, saved_wall;
        unsigned saved_polls;
        long long saved_wall_start;
        long long saved_f0, saved_p0;
        DecBudgetScope() : saved_n(t_dec_applies), saved_start(t_dec_start), saved_lim(t_dec_limit),
                           saved_forced(t_dec_forced_cap), saved_wall(t_dec_wall_cap),
                           saved_polls(t_dec_wall_polls), saved_wall_start(t_dec_wall_start),
                           saved_f0(t_dec_ph_fronts0), saved_p0(t_dec_ph_pareto0)
        { t_dec_applies = 0; t_dec_start = workctr::t_priced; t_dec_limit = DecisionCapNs();
          t_dec_forced_cap = false; t_dec_wall_cap = false; t_dec_wall_polls = 0;
          t_dec_wall_start = BackstopNowNs(); t_dec_ph_fronts0 = t_ph_fronts; t_dec_ph_pareto0 = t_ph_pareto; }
        ~DecBudgetScope()
        { t_dec_applies = saved_n; t_dec_start = saved_start; t_dec_limit = saved_lim;
          t_dec_forced_cap = saved_forced; t_dec_wall_cap = saved_wall;
          t_dec_wall_polls = saved_polls; t_dec_wall_start = saved_wall_start;
          t_dec_ph_fronts0 = saved_f0; t_dec_ph_pareto0 = saved_p0; }
    } dec_budget;
    long long dec_n0[workctr::kKinds];   // the decision's work by kind (DECISION-COST's breakdown)
    const long long ph0[4] = { t_ph_fronts, t_ph_pareto, t_ph_tables, t_ph_derives };
    for (int k = 0; k < workctr::kKinds; ++k) { dec_n0[k] = workctr::t_n[k]; }
    long long dec_skipped = 0;
    auto skip_out = [&](const TurnSolver::Plan& p, const char* what)
    {
        ++dec_skipped;
        Emit(C_CAPPED_DECISION, state, is_pre_combat, p,
             DecisionCapLabel() + " spent before this " + what + " was audited");
    };
    std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(state, is_pre_combat);
    // MTG_MANA_ORACLE_ONLY_MENU=<n> (diagnostic, default 0 = off): audit only the decisions whose menu holds exactly
    // n plans -- a cheap repro of one costly decision (the game itself plays the same with the oracle on or off).
    static const int s_only_menu = std::max(0, EnvInt("MTG_MANA_ORACLE_ONLY_MENU", 0));
    if (s_only_menu > 0 && plans.size() != static_cast<std::size_t>(s_only_menu)) { return; }
    const std::size_t cap = MaxPlans() > 0 ? static_cast<std::size_t>(MaxPlans()) : plans.size();
    if (plans.size() > cap)
    {
        g_plans_skipped.fetch_add(static_cast<long long>(plans.size() - cap), std::memory_order_relaxed);
        plans.resize(cap);
    }
    if (Level() >= 2)
    {
        std::lock_guard<std::mutex> lk(g_print_mu);
        std::fprintf(stderr, "[mana-oracle] DECISION %s plans=%zu\n", Ctx(state, is_pre_combat).c_str(), plans.size());
    }
    // The engine's realisation of every menu entry first: a drop is only a miss when no entry with the
    // same actions realises them.
    std::vector<EngineReal> real;
    real.reserve(plans.size());
    std::vector<std::string> keys;
    for (const TurnSolver::Plan& p : plans)
    {
        real.push_back(EngineApply(state, is_pre_combat, p));
        keys.push_back(SiblingKey(p));
    }
    std::map<std::string, std::vector<const EngineReal*>> full_by_key;
    std::map<std::string, std::vector<const TurnSolver::Plan*>> full_plans_by_key;   // parallel to full_by_key
    for (std::size_t i = 0; i < plans.size(); ++i)
    {
        if (!real[i].Full()) { continue; }
        full_by_key[keys[i]].push_back(&real[i]);
        full_plans_by_key[keys[i]].push_back(&plans[i]);
    }
    static const std::vector<const EngineReal*> kNone;
    static const std::vector<const TurnSolver::Plan*> kNoPlans;
    SibPayMemo sib_memo;   // the menu plans' sibling-payment searches, shared by the whole decision
    sib_memo.root = &state;
    sib_memo.pre  = is_pre_combat;
    struct SibMemoScope
    {
        SibPayMemo* saved;
        explicit SibMemoScope(SibPayMemo* m) : saved(t_sib_memo) { t_sib_memo = m; }
        ~SibMemoScope() { t_sib_memo = saved; }
    } sib_memo_scope(&sib_memo);
    struct MenuRealScope
    {
        const std::vector<EngineReal>* saved;
        explicit MenuRealScope(const std::vector<EngineReal>* m) : saved(t_menu_real) { t_menu_real = m; }
        ~MenuRealScope() { t_menu_real = saved; }
    } menu_real_scope(&real);
    for (std::size_t i = 0; i < plans.size(); ++i)
    {
        if (DecisionOut()) { skip_out(plans[i], "plan"); continue; }
        const auto it = full_by_key.find(keys[i]);
        const auto pt = full_plans_by_key.find(keys[i]);
        const long long plan_a0 = t_dec_applies;
        AuditPlan(state, is_pre_combat, plans[i], real[i], it == full_by_key.end() ? kNone : it->second,
                  pt == full_plans_by_key.end() ? kNoPlans : pt->second);
        if (CostTrace())
        {
            std::lock_guard<std::mutex> lk(g_print_mu);
            std::fprintf(stderr, "[mana-oracle] PLAN-COST %s applies=%lld engine=%s key=%s plan={%s}\n", Ctx(state, is_pre_combat).c_str(),
                         t_dec_applies - plan_a0, real[i].Full() ? "full" : "drop", keys[i].c_str(), PlanText(plans[i]).c_str());
        }
    }
    const long long plan_applies = t_dec_applies;   // DECISION-COST: the menu audits' share (the rest is ENUM-GAP)

    // ---- ENUM-GAP: the plans a MANA GATE kept off the menu ----------------------------------------
    // The same enumeration with every mana gate in observe mode is "every plan the non-mana rules
    // allow"; what it holds that the menu does not was refused on mana. Each is realised (every order,
    // every payment): one that pays in full is an option the search never had (EnumGapPlan).
    // HELD LAZILY (TurnSolver::MainPlanSeq): with every mana gate open, a fanned axis multiplies plans the menu never
    // offered -- the Wanderwine Prophets champion fan took Merfolk Turns seed 30000013 gi13 past 10 GB here
    // (docs/design/merfolk-oracle-observe-enum-rss-2026-11-19.md). The loop below reads it in the same order.
    TurnSolver::MainPlanSeq observed;
    bool observed_axis_capped = false;
    {
        t_gate_observe = true;
        try { observed = TurnSolver::EnumerateMainPlansSeq(state, is_pre_combat); }
        catch (const ObservedAxisCap&) { observed_axis_capped = true; }
        t_gate_observe = false;
    }
    if (observed_axis_capped)
    {
        const TurnSolver::Plan empty;
        Emit(C_CAPPED_DECISION, state, is_pre_combat, plans.empty() ? empty : plans.front(),
             "observed cast-target axis exceeded 50000 variants before the mana-gate audit; rejected plans unverified");
    }
    // The OPTIONS the menu really offers are outcomes, not action lists: a gate-rejected plan whose
    // payable outcome is a board some menu entry already reaches (Ghalta, Stampede Tyrant cast alone
    // puts the Hulk and the Craterhoof it would otherwise have cast) is no missing option -- if it is
    // reached with at least the resources (life, energy, haste, sources left untapped): the same board
    // with less is still an option the menu does not have.
    const MenuView mv = MakeMenuView(keys, real, observed);
    std::set<std::string> done;
    int checked = 0;
    // Position by position, as the materialised list was read -- but one entry per fan: the rest of a fan share its
    // SiblingKey (MakeMenuView), so the first is the only one that can pass the `done` test below; the others were
    // skipped there before any counter or verdict.
    TurnSolver::Plan obs_syn;
    for (std::size_t oi = 0, on = observed.size(); oi < on; oi = observed.FanEnd(oi))
    {
        const TurnSolver::Plan& p = observed.At(oi, obs_syn);
        const std::string k = SiblingKey(p);
        if (mv.on_menu.count(k) != 0 || !done.insert(k).second) { continue; }
        g_gate_rejects.fetch_add(1, std::memory_order_relaxed);
        if (DecisionOut()) { skip_out(p, "gate-rejected plan"); continue; }
        if (MaxGateChecks() > 0 && checked >= MaxGateChecks())
        { g_gate_rejects_skipped.fetch_add(1, std::memory_order_relaxed); continue; }
        ++checked;
        g_gate_rejects_checked.fetch_add(1, std::memory_order_relaxed);
        const long long gate_a0 = t_dec_applies;
        const GapVerdict v = EnumGapPlan(state, is_pre_combat, p, mv);
        if (v.cls != C_N) { Emit(v.cls, state, is_pre_combat, p, v.detail); }
        if (CostTrace())
        {
            std::lock_guard<std::mutex> lk(g_print_mu);
            std::fprintf(stderr, "[mana-oracle] GATE-COST %s applies=%lld verdict=%s key=%s plan={%s}\n", Ctx(state, is_pre_combat).c_str(),
                         t_dec_applies - gate_a0, v.cls == C_N ? "-" : kClsName[v.cls], k.c_str(), PlanText(p).c_str());
        }
    }
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    g_ms.fetch_add(ms, std::memory_order_relaxed);
    if (DecisionOut())
    {
        g_dec_capped.fetch_add(1, std::memory_order_relaxed);
        g_dec_capped_plans.fetch_add(dec_skipped, std::memory_order_relaxed);
    }
    if (DecisionOut() || (HeavyDecision() > 0 && t_dec_applies >= HeavyDecision()))
    {
        // ...and where the priced work went, by kind: priced ms (count) per workctr kind.
        std::string by_kind;
        for (int k = 0; k < workctr::kKinds; ++k)
        {
            const long long d = workctr::t_n[k] - dec_n0[k];
            if (d <= 0) { continue; }
            by_kind += std::string(" ") + workctr::KindName(k) + "=" + std::to_string(d * workctr::kPriceNs[k] / 1000000LL)
                     + "ms(" + std::to_string(d) + ")";
        }
        by_kind += " | phys: cpu_ms=" + std::to_string((BackstopNowNs() - t_dec_wall_start) / 1000000LL)
                 + " fronts=" + std::to_string(t_ph_fronts - ph0[0]) + " pareto=" + std::to_string(t_ph_pareto - ph0[1])
                 + " tables=" + std::to_string(t_ph_tables - ph0[2]) + " derives=" + std::to_string(t_ph_derives - ph0[3])
                 + " oracle_side_ms=" + std::to_string(OracleSideNs() / 1000000LL);
        std::lock_guard<std::mutex> lk(g_print_mu);
        std::fprintf(stderr, "[mana-oracle] DECISION-COST %s plans=%zu gate_checked=%d applies=%lld (menu %lld, gate %lld) "
                             "priced_ms=%lld ms=%lld%s%s |%s\n",
                     Ctx(state, is_pre_combat).c_str(), plans.size(), checked, t_dec_applies, plan_applies,
                     t_dec_applies - plan_applies, DecisionSpentNs() / 1000000LL, ms,
                     DecisionOut() ? (" BUDGET-SPENT skipped=" + std::to_string(dec_skipped)).c_str() : "",
                     t_dec_wall_cap ? " WALL-BP-CAP" : (t_dec_forced_cap ? " FORCED-BP-CAP" : ""), by_kind.c_str());
    }
}

// ---- the viewer's line check (ManaOracle.h) ---------------------------------------------------------
// The same questions AuditPlan asks of an APPLY-DROP, for one plan, answered as data: the engine's own
// apply first (the common case, one apply, and the only cost a line the search pays for ever pays), then
// a same-actions menu entry, then the oracle in this order with the rollback census, then the other orders.
LineAudit AuditLine(const GameState& state, bool pre, const TurnSolver::Plan& plan,
                    const std::vector<TurnSolver::Plan>* menu, int node_cap, bool deep)
try
{
    LineAudit a;
    if (t_hook != nullptr) { a.partial = "inside an oracle apply"; return a; }
    const CoinFlipWorstCaseScope worst_flips;   // no payment rests on a flip not yet won
    for (const Action& x : plan.actions)
    {
        if (x.kind == Action::Kind::ComboRoute)
        { a.partial = "a combo-route macro (the oracle does not drive its payments)"; return a; }
    }
    // Quiet and chooser-free, like the commit preview's trial applies (PrepareHumanCommit): no logger, no
    // viewer sink, no human chooser asked anything, not the real game.
    ComboOffApplyPause co_quiet;
    RevealLogPause     quiet;
    TurnSolver::ObserverIsolationScope isolate;   // a validation leaves the engine's caches as it found them
    OppKeyScope opp_keyed(1);
    struct CapScope
    {
        int saved;
        explicit CapScope(int v) : saved(t_node_cap) { t_node_cap = std::max(1, v); }
        ~CapScope() { t_node_cap = saved; }
    } cap_scope(node_cap);
    a.audited = true;
    const EngineReal er = EngineApply(state, pre, plan);
    a.dropped = DropText(er.cast, er.act);
    if (er.Full()) { a.engine_full = true; return a; }
    if (menu != nullptr)
    {
        const std::string key = SiblingKey(plan);
        for (std::size_t i = 0; i < menu->size(); ++i)
        {
            const TurnSolver::Plan& m = (*menu)[i];
            if (&m == &plan || SiblingKey(m) != key) { continue; }
            if (EngineApply(state, pre, m).Full()) { a.sibling = static_cast<int>(i); return a; }
        }
    }
    if (!deep) { a.partial = "not checked (the oracle is asked about the first few dropping lines only)"; return a; }
    // What the engine's line meant to use from hand: what it did use, plus the casts it dropped.
    std::multiset<std::string> want = LeftHand(state, er.st);
    for (const std::string& c : er.cast) { want.insert(c); }
    auto to_pays = [](const std::vector<PayOption>& script, const std::vector<int>& steps)
    {
        std::vector<LinePayment> v;
        for (std::size_t k = 0; k < script.size(); ++k)
        {
            const PayOption& o = script[k];
            LinePayment p;
            p.step   = k < steps.size() ? steps[k] : -1;
            p.what   = o.what;
            p.engine = o.engine;
            p.fail   = o.fail;
            // A non-mana tap choice (Guild Summit's ETB taps, a "tap an untapped Gate" cost) is no viewer pre-tap:
            // it is named in the text only, so the viewer never taps those Gates for mana.
            if (o.what == kTapChoiceWhat)
            {
                p.text = "tap (not for mana):";
                for (const TurnSolver::PreTap& t : o.taps) { p.text += " " + t.name + "#" + std::to_string(t.num); }
                v.push_back(std::move(p));
                continue;
            }
            for (std::size_t i = 0; i < o.taps.size(); ++i)
            {
                const TurnSolver::PreTap& t = o.taps[i];
                std::string face;
                if (!t.combo.empty()) { for (int c : t.combo) { face.push_back(kLetters[c]); } }
                else if (t.color >= 0 && t.color < 6) { face.push_back(kLetters[t.color]); }
                std::string tok = "tap=" + t.name + "#" + std::to_string(t.num) + ":" + face;
                std::string txt = t.name + " for " + face;
                for (int ac : t.aura_colors) { tok += "+"; tok.push_back(kLetters[ac]); txt += "+"; txt.push_back(kLetters[ac]); }
                if (i < o.creature_route.size() && o.creature_route[i]) { txt += " (creature-only mana)"; }
                p.taps.push_back(std::move(tok));
                p.text += (p.text.empty() ? "" : ", ") + txt;
            }
            if (o.stash.Total() > 0) { p.keep_floating = PoolText(o.stash, o.stash_haste); }
            v.push_back(std::move(p));
        }
        return v;
    };
    // A payment the oracle can VOUCH for: every action paid, the cards the line meant to use used, and no
    // mana choice the engine made on its own along the way.
    auto hit_of = [&](const Realization& r) -> const Outcome*
    {
        if (a.partial.empty() && r.capped)
        { a.partial = "the payment search hit its cap (" + std::to_string(NodeCap()) + " applies)"; }
        if (a.partial.empty() && !r.unmodeled.empty()) { a.partial = r.unmodeled.front(); }
        for (const Outcome& o : r.outcomes)
        {
            if (!o.unscripted.empty())
            {
                if (a.partial.empty()) { a.partial = "a mana choice the oracle does not drive: " + o.unscripted; }
                continue;
            }
            if (o.Clean() && Includes(o.left, want)) { return &o; }
        }
        return nullptr;
    };
    const Realization r = Realize(state, plan, pre, /*stop_at_full=*/true, {}, false, &want);
    if (const Outcome* hit = hit_of(r))
    {
        a.payable = true;
        a.partial.clear();
        a.pays    = to_pays(hit->script, hit->pay_steps);
        const Census c = RollbackCore(state, pre, plan, er, want);
        a.rollback     = kRbName[c.bucket];
        a.keep         = c.keep;
        a.failed       = c.failed;
        a.later        = c.later;
        return a;
    }
    for (const TurnSolver::Plan& alt : OtherOrders(plan, /*with_acts=*/true))
    {
        const Realization ra = Realize(state, alt, pre, /*stop_at_full=*/true, {}, false, &want);
        const Outcome* hit = hit_of(ra);
        if (hit == nullptr) { continue; }
        a.payable = true;
        a.partial.clear();
        a.pays    = to_pays(hit->script, hit->pay_steps);
        for (const Action& x : alt.actions)
        {
            if (x.kind == Action::Kind::PlayLand) { continue; }
            a.other_order += (a.other_order.empty() ? "" : " > ")
                           + (x.kind == Action::Kind::CastFromHand ? x.card_name.str() : ActionKey(x));
        }
        return a;
    }
    return a;
}
catch (const HumanMainPriorityBoundary&)
{
    // Viewer diagnostics cannot certify a line that needs the human's actual priority choices.
    // Discard any partial certificates and stop; autonomous audits keep their normal semantics.
    LineAudit a;
    a.partial = "requires actual priority decisions";
    return a;
}

std::string EnumGapVerdict(const GameState& state, bool pre, const TurnSolver::Plan& plan,
                           const std::vector<TurnSolver::Plan>& menu, const std::vector<TurnSolver::Plan>* observed,
                           std::string* detail)
{
    RevealLogPause pause;
    std::vector<EngineReal> real;
    std::vector<std::string> keys;
    real.reserve(menu.size());
    for (const TurnSolver::Plan& m : menu)
    {
        real.push_back(EngineApply(state, pre, m));
        keys.push_back(SiblingKey(m));
    }
    std::vector<TurnSolver::Plan> obs;
    if (observed != nullptr) { obs = *observed; }
    obs.push_back(plan);
    const MenuView mv = MakeMenuView(keys, real, obs);
    const GapVerdict v = EnumGapPlan(state, pre, plan, mv);
    if (detail != nullptr) { *detail = v.detail; }
    return v.cls == C_N ? std::string() : std::string(kClsName[v.cls]);
}
} // namespace manaoracle
