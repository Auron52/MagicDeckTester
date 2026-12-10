// PROTOTYPE A IN PLAY: see Play.h. EXPERIMENTAL, DEFAULT OFF (MTG_MANA_SOLVER_PLAY).
#include "Play.h"

#include "Certificate.h"
#include "ResourceSolver.h"
#include "../../core/EnvFlags.h"
#include "../HeuristicArm.h"
#include "../EscStats.h"
#include "../../core/GameLogger.h"   // RevealLogPause
#include "../ManaOracle.h"             // RealPayScope (the fallback payer's SAFE hook)
#include "../SearchBudget.h"           // budgetbind::t_binds / t_reads (per-game budget pressure)

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace manasolve
{
namespace play
{

// Per-job overridable (heurarm, the manifest's "flags" block) so ONE pooled batch runs both arms.
bool AugmentOn()
{
    static const bool v = EnvOn("MTG_MANA_SOLVER_AUGMENT");
    return heurarm::Flag(heurarm::MANA_SOLVER_AUGMENT, v);
}
// The extension (the choice DFS after the direct route): DEFAULT OFF since session 7. On ip500s6 (500 games x six decks)
// direct-only matched it on quality on every deck while the extension cost 0.8-48 s of CPU per deck (USER: extra search
// kept to a minimum; report section 9.3).
bool AugmentExtOn()
{
    static const bool v = EnvOn("MTG_MANA_SOLVER_AUGMENT_EXT");
    return heurarm::Flag(heurarm::MANA_SOLVER_AUGMENT_EXT, v);
}
bool On()
{
    static const bool v = EnvOn("MTG_MANA_SOLVER_PLAY");
    return heurarm::Flag(heurarm::MANA_SOLVER_PLAY, v) && !AugmentOn();
}
bool AuditOn() { static const bool v = EnvOn("MTG_MANA_SOLVER_PLAY_AUDIT"); return v; }
// MTG_MANA_SOLVER_PLAY_STATS=1: print the per-game line for EVERY game, lever on or off (the off arm's game CPU).
bool StatsOn() { static const bool v = EnvOn("MTG_MANA_SOLVER_PLAY_STATS"); return v; }

namespace
{
thread_local std::unique_ptr<IPaySolver> t_solver;
thread_local int t_depth = 0;   // Ask is not re-entered (an audit's applies reach the gates again)

struct Acc
{
    long long asks = 0, pay = 0, refuse = 0, nover = 0, memo = 0, ns = 0;
    // audit
    long long pay_drop = 0;        // A pays, the engine's own apply drops an action (downstream waste)
    long long pay_drop_cert = 0;   // ...and A's certificate replays (Stage 2 would realise it)
    long long pay_drop_fb = 0;     // ...and the engine's apply with the FALLBACK PAYER forced on realises it (session 8)
    long long ref_eng_pays = 0;    // A refuses, the engine's own apply realises every action
    long long audit_ns = 0;
    // augment's funnel: by route (Stats::route; 0 = memo hit / unknown; 7 = the scalar prefilter refused before any
    // query was built), and the extension's CPU
    long long route[8] = {};
    long long ext_ns = 0;
    // augment's per-path time (steady clock, ns): 0..7 = the memo-miss routes above (0 = a solver-memo hit), 8 = a
    // fast-probe memo hit (ResourceAugmentMemoProbe). Where the per-ask cost goes (session 7's CPU funnel).
    long long route_ns[9] = {};
    long long pf_unsound = 0;   // MTG_AUGMENT_PREFILTER_CHECK: prefilter refusals the full route pays
    long long unscoped = 0;     // augment asks outside any AugScope (no fast path)
    long long key_mismatch = 0; // MTG_AUGMENT_KEY_CHECK: fast-probe key or verdict != the full route's
    long long dom = 0;          // refused by the subset dominance (session 8)
    long long dom_unsound = 0;  // MTG_AUGMENT_DOMINANCE_CHECK: ...that the full route pays
};
constexpr int kSites = static_cast<int>(shadow::Site::kCount);
thread_local Acc t_acc[kSites];
std::mutex g_print_mu;
thread_local long long t_game0 = 0;
thread_local int t_wt = -2, t_ggi = -1;
thread_local unsigned long long t_fp = 0;
thread_local unsigned long long t_binds0 = 0, t_reads0 = 0;

// Per-ask timing: the steady clock (a vDSO read), not ThreadCpuNs (a clock_gettime(CLOCK_THREAD_CPUTIME_ID) syscall):
// augment asks ~10^4-10^5 times a game, and two syscalls an ask were themselves a visible share of its cost. On an
// uncontended worker the two agree; the per-game game_ns stays thread CPU.
long long NowNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
thread_local long long t_pf_asks0 = 0, t_pf_ref0 = 0, t_pf_rb0 = 0, t_pf_cb0 = 0;
thread_local unsigned long long t_scope = 0, t_scope_next = 0;   // AugScope: the open scope's id (0 = none)
thread_local std::uint64_t t_dom_tag = 0;          // the subset dominance's refused subsets (masks over the scope's cands)
thread_local std::vector<std::uint64_t> t_dom;

IPaySolver* Solver()
{
    if (!t_solver) { t_solver = MakeSolver("resource"); }
    return t_solver.get();
}
// AUGMENT'S CONSIDER BOARD (session 8; Play.h): the landed board per (scope, phase, hold) tag. Tags carry the scope id
// (never reused), so a stale entry is only garbage; the map is cleared at 16 entries, together with
// ResourceSolver's per-tag probe data (which point at these boards).
thread_local std::unordered_map<std::uint64_t, std::unique_ptr<GameState>> t_landed;
const GameState* LandedBoard(std::uint64_t tag, const GameState& st, int hold)
{
    auto it = t_landed.find(tag);
    if (it != t_landed.end()) { return it->second.get(); }
    if (t_landed.size() >= 16) { t_landed.clear(); ResourceAugmentLandedClear(); }
    auto b = std::make_unique<GameState>(TurnSolver::BoardWithLandHold(st, hold));
    const GameState* r = b.get();
    t_landed.emplace(tag, std::move(b));
    return r;
}
// The fallback payer's counters (session 8): asks / A pays / paid (the cast was realised) / A refuses / no certificate /
// A's payment did not fit the site's bill (the SAFE hook gave it up) / steady-clock ns. t_fb = the lever in play; t_fba =
// the audit's forced replays (MTG_MANA_SOLVER_PLAY_AUDIT), kept apart so the audit never shows in the play counters.
struct FbAcc { long long asks = 0, apay = 0, paid = 0, refused = 0, nocert = 0, nofit = 0, ns = 0; };
thread_local FbAcc t_fb, t_fba;
thread_local int t_fb_depth = 0, t_fb_force = 0;
std::string FbText(const FbAcc& f)
{
    return std::to_string(f.asks) + "/" + std::to_string(f.apay) + "/" + std::to_string(f.paid) + "/" + std::to_string(f.refused)
         + "/" + std::to_string(f.nocert) + "/" + std::to_string(f.nofit) + "/" + std::to_string(f.ns);
}
}  // namespace

bool FallbackOn()
{
    static const bool v = EnvOn("MTG_MANA_FALLBACK_PAY");
    return heurarm::Flag(heurarm::MANA_FALLBACK_PAY, v);
}
bool FallbackActive() { return t_fb_force > 0 || FallbackOn(); }

bool FallbackPay(GameState& st, const Action& a, const std::function<bool()>& pay)
{
    if (t_fb_depth > 0 || shadow::InShadow()) { return false; }
    IPaySolver* solver = Solver();
    if (solver == nullptr) { return false; }
    FbAcc& f = t_fb_force > 0 ? t_fba : t_fb;
    const long long c0 = NowNs();
    ++t_fb_depth;
    ++f.asks;
    std::vector<manaoracle::PayOption> script;
    {
        RevealLogPause pause;
        const bool pre = st.phase != Phase::PostCombatMain;
        TurnSolver::Plan p;
        p.land_decided   = true;
        p.searched_order = true;
        p.actions.push_back(a);
        LineQuery q = LineQueryFromPlan(st, p, pre);
        q.order = OrderPolicy::NearestPayable;
        q.site  = "fallback";
        q.want_fail_step = false;
        q.want_cert = true;   // mode 1's memo key (not augment's): every entry under it was built with its certificate
        const Verdict v = SolveChecked(*solver, q);
        if (v.kind != Verdict::Payable) { ++f.refused; }
        else
        {
            ++f.apay;
            if (!v.cert.Empty())
            { script = (v.cert.script.empty() && !v.cert.per_step.empty()) ? ScriptFromSteps(q, v.cert) : v.cert.script; }
            if (script.empty()) { ++f.nocert; }
        }
    }
    bool ok = false;
    if (!script.empty())
    {
        manaoracle::RealPayScope scope(st, std::move(script));
        ok = pay();
        if (ok) { ++f.paid; } else { ++f.nofit; }
    }
    --t_fb_depth;
    f.ns += NowNs() - c0;
    return ok;
}

namespace
{
int AskImpl(shadow::Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
            bool plan_land, bool augment)
{
    if (t_depth > 0 || shadow::InShadow()) { return -1; }
    IPaySolver* solver = Solver();
    if (solver == nullptr) { return -1; }
    const long long c0 = augment ? NowNs() : shadow::ThreadCpuNs();
    auto now = [augment]() { return augment ? NowNs() : shadow::ThreadCpuNs(); };
    // AUGMENT'S FAST PATHS (before any query is built), both exact: the scalar prefilter (ResourceSolver.h; it refuses
    // only what the order-free bound would), then the fast memo probe (the solver memo's verdict, its key assembled from
    // cached per-candidate pieces). Session 6's verdict cache is gone: keyed per scope it never hit.
    // MTG_AUGMENT_PREFILTER_CHECK=1 (diagnostic, default off): a prefilter refusal still runs the full route, and a
    // line A pays there is counted (pfu=) and printed -- the prefilter's soundness check. The answer stays the
    // prefilter's refusal, so play is the lever's.
    bool pf_refused = false;
    // MTG_AUGMENT_CONSIDER_CACHE (session 8; exact, default ON within augment; =0 = session 7's per-ask landed board).
    static const bool s_consider_cache = EnvOn("MTG_AUGMENT_CONSIDER_CACHE", true);
    const GameState* landed_c = nullptr;   // the cached consider board (plan_land asks inside a scope)
    // MTG_AUGMENT_KEY_CHECK=1 (diagnostic): every fast-probe answer is also computed by the full route, and a key or
    // verdict that differs is counted (kcx=) and printed. The answer is the full route's.
    static const bool s_key_check = EnvOn("MTG_AUGMENT_KEY_CHECK");
    int fast = -2;
    if (augment && t_scope == 0) { ++t_acc[static_cast<int>(s)].unscoped; }   // no scope: no fast path
    if (augment && t_scope != 0)
    {
        const bool pre_c = st.phase != Phase::PostCombatMain;
        // The scope's id (and the board / phase bits) is the prefilter's tag: exact within the scope (Play.h).
        const std::uint64_t tag = (t_scope * 4 + (plan_land ? 2 : 0) + (pre_c ? 1 : 0)) * 0x9E3779B97F4A7C15ULL;
        Acc& a = t_acc[static_cast<int>(s)];
        static const bool s_pf_check = EnvOn("MTG_AUGMENT_PREFILTER_CHECK");
        const bool may = ResourceAugmentMayPay(st, acts, sel, plan_land, pre_c, tag);
        if (!may && s_pf_check) { pf_refused = true; }
        else if (!may)
        {
            ++a.asks; ++a.refuse; ++a.route[7];
            const long long dt = now() - c0;
            a.ns += dt; a.route_ns[7] += dt;
            return 0;
        }
        if (!pf_refused)
        {
            if (plan_land && s_consider_cache)
            {
                // AUGMENT'S CONSIDER BOARD (session 8, Play.h): the landed board for this subset's hold count, cached
                // per (scope, phase, hold), and the probe on it.
                TurnSolver::Plan pu;
                pu.land_decided = false;
                pu.actions.reserve(sel.size());
                for (int i : sel) { pu.actions.push_back(acts[static_cast<std::size_t>(i)]); }
                const int hold = TurnSolver::UndecidedLandHold(st, pu);
                const std::uint64_t ltag = ((t_scope * 2 + (pre_c ? 1 : 0)) * 0x9E3779B97F4A7C15ULL)
                                         ^ (static_cast<std::uint64_t>(static_cast<std::int64_t>(hold)) * 0xC2B2AE3D27D4EB4FULL + 1);
                landed_c = LandedBoard(ltag, st, hold);
                fast = ResourceAugmentMemoProbeOn(*landed_c, acts, sel, ltag, pre_c, AugmentExtOn());
            }
            else { fast = ResourceAugmentMemoProbe(st, acts, sel, plan_land, tag, AugmentExtOn()); }
            if (fast != -2 && !AuditOn() && !s_key_check)
            {
                ++a.asks; ++a.memo; (fast == 1 ? a.pay : fast == 0 ? a.refuse : a.nover) += 1;
                const long long dt = now() - c0;
                a.ns += dt; a.route_ns[8] += dt;
                return fast;
            }
        }
    }
    // AUGMENT'S SUBSET DOMINANCE (session 8; MTG_AUGMENT_DOMINANCE, exact, default ON within augment; =0 off). A gate
    // subset S' that is a subset A already refused in this scope (R) plus only PURE CONSUMERS (ResourceSolver.h: steps
    // that add no supply, no untap / re-tap, no growth, no haste grant -- demand only) is refused too: if S' paid in any
    // order A tries, S would pay in that order restricted to S (removing demand keeps a flow feasible; the plan order and
    // the rule's reorders of S' restrict to S's), so A's own answer for S' is a refusal (or no verdict, which augment also
    // reads as a refusal). Only before the full route (after the prefilter and the probe), extension off.
    // MTG_AUGMENT_DOMINANCE_CHECK=1 (diagnostic): a dominated subset still runs the full route; one A pays is counted
    // (domx=) and printed. The answer stays the dominance's refusal (play as the lever's).
    static const bool s_dom = EnvOn("MTG_AUGMENT_DOMINANCE", true);
    static const bool s_dom_check = EnvOn("MTG_AUGMENT_DOMINANCE_CHECK");
    bool dom_ok = false, dom_refused = false;
    std::uint64_t dmask = 0;
    if (augment && s_dom && t_scope != 0 && !plan_land && !pf_refused && !AugmentExtOn() && acts.size() <= 64)
    {
        const bool pre_c = st.phase != Phase::PostCombatMain;
        const std::uint64_t tag = (t_scope * 4 + (pre_c ? 1 : 0)) * 0x9E3779B97F4A7C15ULL;   // the prefilter's tag
        dom_ok = true;
        std::uint64_t pure = 0;
        for (int i : sel)
        {
            dmask |= 1ULL << i;
            if (ResourceAugmentCandPure(static_cast<std::size_t>(i))) { pure |= 1ULL << i; }
        }
        if (t_dom_tag != tag) { t_dom_tag = tag; t_dom.clear(); }
        for (std::uint64_t R : t_dom)
        {
            if ((R & ~dmask) == 0 && ((dmask & ~R) & ~pure) == 0) { dom_refused = true; break; }
        }
        if (dom_refused && !s_dom_check && !AuditOn())
        {
            Acc& a = t_acc[static_cast<int>(s)];
            ++a.asks; ++a.refuse; ++a.dom;
            a.ns += now() - c0;
            return 0;
        }
    }
    ++t_depth;
    RevealLogPause pause;
    const bool pre = st.phase != Phase::PostCombatMain;
    TurnSolver::Plan p;
    p.land_decided   = true;
    p.searched_order = true;   // the site's given order IS the anchor
    p.actions.reserve(sel.size());
    for (int i : sel) { p.actions.push_back(acts[static_cast<std::size_t>(i)]); }
    // Solve::consider's line is "greedy pre-combat drop + subset" (the R4 board); the gate's subset carries no land.
    GameState landed;
    const GameState* board = &st;
    if (plan_land && landed_c != nullptr) { board = landed_c; }
    else if (plan_land)
    {
        TurnSolver::Plan undecided = p;
        undecided.land_decided = false;
        landed = TurnSolver::BoardWithPlanLandDrop(st, undecided);
        board  = &landed;
    }
    LineQuery q = LineQueryFromPlan(*board, p, pre);
    q.order = OrderPolicy::NearestPayable;
    q.site  = shadow::SiteName(s);
    q.want_fail_step = false;   // reporting only; play never reads it
    q.augment = augment;
    q.augment_ext = augment && AugmentExtOn();
    q.want_cert = !augment || AuditOn();   // augment never reads the certificate outside the audit
    static const long long s_slow_us0 = EnvInt("MTG_MANA_SOLVER_PLAY_SLOW_US", 0);
    const long long s0 = s_slow_us0 > 0 ? shadow::ThreadCpuNs() : 0;
    const Verdict v = SolveChecked(*solver, q);
    // MTG_MANA_SOLVER_PLAY_SLOW_US=<us> (diagnostic): one stderr line per Solve slower than that (thread CPU), with
    // the line, the verdict and each extra-search kind's fires / leaves / time -- where the in-play cost goes.
    static const long long s_slow_us = EnvInt("MTG_MANA_SOLVER_PLAY_SLOW_US", 0);
    if (s_slow_us > 0 && shadow::ThreadCpuNs() - s0 > s_slow_us * 1000)
    {
        std::string acts_s, uses_s;
        for (const Action& a : p.actions) { acts_s += (acts_s.empty() ? "" : ", ") + a.card_name.str(); }
        for (const ChoiceUse& u : v.stats.uses)
        { uses_s += " " + u.kind + "=" + std::to_string(u.fires) + "/" + std::to_string(u.leaves) + "/" + std::to_string(u.ns / 1000) + "us"; }
        std::fprintf(stderr, "[mana-play-slow] site=%s T%d gi=%d us=%lld kind=%s steps=%zu leaves=%lld memo=%d [%s]%s\n",
                     shadow::SiteName(s), st.turn_number, escstats::t_gi, (shadow::ThreadCpuNs() - s0) / 1000,
                     KindName(v.kind), q.steps.size(), v.stats.leaves, v.stats.memo_hit ? 1 : 0, acts_s.c_str(), uses_s.c_str());
    }
    int r = -1;
    if (v.kind == Verdict::Payable) { r = 1; }
    else if (v.kind == Verdict::Unpayable) { r = 0; }
    if (pf_refused)
    {
        Acc& a = t_acc[static_cast<int>(s)];
        if (r == 1)
        {
            ++a.pf_unsound;
            std::string acts_s;
            for (const Action& x : p.actions) { acts_s += (acts_s.empty() ? "" : ", ") + x.card_name.str(); }
            acts_s += " hand:";
            for (const Card& c : st.players[static_cast<std::size_t>(st.active_player_index)].hand) { acts_s += " " + c.m_name.str() + (c.m_is_staged ? "(S)" : ""); }
            acts_s += " bf " + std::to_string(st.battlefield.size()) + "->" + std::to_string(board->battlefield.size());
            for (const Permanent& pm : board->battlefield)
            {
                bool old_one = false;
                for (const Permanent& q0 : st.battlefield) { if (q0.card.m_number == pm.card.m_number) { old_one = true; } }
                if (!old_one) { acts_s += " +" + pm.card.m_name.str(); }
            }
            std::fprintf(stderr, "[augment-prefilter-unsound] site=%s gi=%d T%d [%s] %s\n", shadow::SiteName(s), escstats::t_gi,
                         st.turn_number, acts_s.c_str(), ResourceAugmentLastRefusal().c_str());
        }
        ++a.asks; ++a.refuse; ++a.route[7];
        const long long dt = now() - c0;
        a.ns += dt; a.route_ns[7] += dt;
        --t_depth;
        return 0;
    }
    if (augment && s_key_check && fast != -2 && (ResourceAugmentFastKey() != ResourceLastModelKey() || fast != r))
    {
        ++t_acc[static_cast<int>(s)].key_mismatch;
        std::fprintf(stderr, "[augment-key-mismatch] site=%s gi=%d T%d fast=%d full=%d keys_equal=%d\n", shadow::SiteName(s),
                     escstats::t_gi, st.turn_number, fast, r, ResourceAugmentFastKey() == ResourceLastModelKey() ? 1 : 0);
    }
    Acc& a = t_acc[static_cast<int>(s)];
    if (dom_refused)
    {
        ++a.dom;
        if (r == 1)
        {
            ++a.dom_unsound;
            std::fprintf(stderr, "[augment-dominance-unsound] site=%s gi=%d T%d\n", shadow::SiteName(s), escstats::t_gi, st.turn_number);
        }
        r = 0;   // the dominance's answer (the check only counts)
    }
    else if (dom_ok && r == 0 && t_dom.size() < 512) { t_dom.push_back(dmask); }
    ++a.asks;
    if (r == 1) { ++a.pay; } else if (r == 0) { ++a.refuse; } else { ++a.nover; }
    static const bool s_bt = EnvOn("MTG_AUGMENT_BOUND_TRACE");
    if (s_bt && augment && !v.stats.memo_hit && v.stats.route == 1)
    {
        std::fprintf(stderr, "[augment-bound-refusal] site=%s gi=%d T%d %s\n", shadow::SiteName(s), escstats::t_gi, st.turn_number,
                     ResourceAugmentLastRefusal().c_str());
    }
    const long long dt = now() - c0;
    if (v.stats.memo_hit) { ++a.memo; a.route_ns[0] += dt; }
    else { ++a.route[std::clamp(v.stats.route, 0, 6)]; a.ext_ns += v.stats.ext_ns; a.route_ns[std::clamp(v.stats.route, 0, 6)] += dt; }
    a.ns += dt;
    if (AuditOn() && r >= 0 && q.plan != nullptr && !q.steps.empty())
    {
        const long long a0 = shadow::ThreadCpuNs();
        TurnSolver::Plan fp = *q.plan;
        fp.searched_order = false;   // the subset is applied the way its plan is: the apply orders it
        const CertCheck e = CheckScript(*board, fp, pre, {}, /*engine_payments=*/true);
        const bool dropped = e.result == CertCheck::Dropped;
        if (r == 1 && dropped)
        {
            ++a.pay_drop;
            if (!v.cert.Empty() && CheckCertificate(q, v.cert).ok()) { ++a.pay_drop_cert; }
            // The FALLBACK PAYER on the same line (session 8): the engine's own apply again, A asked at each failed cast.
            ++t_fb_force;
            const CertCheck ef = CheckScript(*board, fp, pre, {}, /*engine_payments=*/true);
            --t_fb_force;
            if (ef.result == CertCheck::Pass) { ++a.pay_drop_fb; }
        }
        if (r == 0 && e.result == CertCheck::Pass) { ++a.ref_eng_pays; }
        // MTG_MANA_SOLVER_PLAY_AUDIT_TRACE=<n> (diagnostic): the first n audited disagreements per thread, with the line.
        static const int s_trace = EnvInt("MTG_MANA_SOLVER_PLAY_AUDIT_TRACE", 0);
        static thread_local int t_traced = 0;
        const bool refuse_pays = r == 0 && e.result == CertCheck::Pass;
        if (s_trace > 0 && t_traced < s_trace && (refuse_pays || (r == 1 && dropped)))
        {
            ++t_traced;
            std::string acts_s;
            for (const Action& x : p.actions) { acts_s += (acts_s.empty() ? "" : ", ") + x.card_name.str(); }
            std::fprintf(stderr, "[mana-play-audit] %s site=%s job=%s gi=%d seed=%llu T%d m%d fail_step=%d why=%s [%s]\n",
                         refuse_pays ? "REFUSES-ENGINE-PAYS" : "PAYS-ENGINE-DROPS", shadow::SiteName(s),
                         escstats::t_job != nullptr ? escstats::t_job : "-", escstats::t_gi,
                         static_cast<unsigned long long>(st.game_seed), st.turn_number, pre ? 1 : 2, v.fail_step,
                         e.why.c_str(), acts_s.c_str());
        }
        a.audit_ns += shadow::ThreadCpuNs() - a0;
    }
    --t_depth;
    return r;
}
}  // namespace

int Ask(shadow::Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
        bool plan_land)
{
    return AskImpl(s, st, acts, sel, plan_land, /*augment=*/false);
}

bool AugmentAdmits(shadow::Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
                   bool plan_land)
{
    return AskImpl(s, st, acts, sel, plan_land, /*augment=*/true) == 1;
}

AugScope::AugScope()
{
    if (!AugmentOn()) { return; }
    active = true;
    saved = t_scope;
    t_scope = ++t_scope_next;
}
AugScope::~AugScope() { if (active) { t_scope = saved; } }

void GameBegin()
{
    if (!On() && !AugmentOn() && !StatsOn() && !FallbackOn()) { return; }
    for (Acc& a : t_acc) { a = Acc{}; }
    t_fb = FbAcc{}; t_fba = FbAcc{};
    t_game0 = shadow::ThreadCpuNs();
    t_binds0 = budgetbind::t_binds; t_reads0 = budgetbind::t_reads;
    ResourceAugmentPrefilterStats(t_pf_asks0, t_pf_ref0, t_pf_rb0, t_pf_cb0);
}

void NoteResult(const GameState& end, int win_turn, int global_gi)
{
    if (!On() && !AugmentOn() && !StatsOn()) { return; }
    t_wt = win_turn;
    t_ggi = global_gi;
    unsigned long long h = 1469598103934665603ULL;
    auto mix = [&](unsigned long long x) { h ^= x; h *= 1099511628211ULL; };
    auto mixs = [&](const std::string& x) { for (char c : x) { mix(static_cast<unsigned char>(c)); } mix(0xff); };
    mix(static_cast<unsigned long long>(end.turn_number));
    for (const auto& p : end.players)
    {
        mix(static_cast<unsigned long long>(p.life + 1000));
        mix(p.library.size());
        for (const Card& c : p.hand) { mixs(c.m_name.str()); }
        mix(0xfe);
        for (const Card& c : p.graveyard) { mixs(c.m_name.str()); }
        mix(0xfd);
    }
    for (const Permanent& pm : end.battlefield) { mixs(pm.card.m_name.str()); mix(pm.tapped ? 1 : 2); }
    t_fp = h;
}

void GameEnd(const char* job, int gi, unsigned long long seed)
{
    if (!On() && !AugmentOn() && !StatsOn() && !FallbackOn()) { return; }
    std::string line = "[mana-play] job=" + std::string(job != nullptr ? job : "-") + " gi=" + std::to_string(gi)
                     + " seed=" + std::to_string(seed) + " lever=" + (AugmentOn() ? "2" : On() ? "1" : "0")
                     + " binds=" + std::to_string(budgetbind::t_binds - t_binds0)
                     + " reads=" + std::to_string(budgetbind::t_reads - t_reads0)
                     + " game_ns=" + std::to_string(shadow::ThreadCpuNs() - t_game0)
                     + " ggi=" + std::to_string(t_ggi) + " wt=" + std::to_string(t_wt) + " fp=" + std::to_string(t_fp);
    for (shadow::Site s : { shadow::Site::Gate, shadow::Site::Consider })
    {
        const Acc& a = t_acc[static_cast<int>(s)];
        // <site>=asks/pay/refuse/nover/memo/ns[/pay_drop/pay_drop_cert/ref_eng_pays/audit_ns]
        line += " " + std::string(shadow::SiteName(s)) + "=" + std::to_string(a.asks) + "/" + std::to_string(a.pay)
              + "/" + std::to_string(a.refuse) + "/" + std::to_string(a.nover) + "/" + std::to_string(a.memo) + "/"
              + std::to_string(a.ns);
        if (AuditOn())
        {
            line += "/" + std::to_string(a.pay_drop) + "/" + std::to_string(a.pay_drop_cert) + "/"
                  + std::to_string(a.ref_eng_pays) + "/" + std::to_string(a.audit_ns);
        }
        // routes: r<site>=memo-miss route counts 0..6 (1 bound, 2 direct plan order, 3 direct rule order, 4 DFS /
        // extension, 5 refused, 6 diagnostic order search) / extension ns
        line += " r" + std::string(shadow::SiteName(s)) + "=";
        for (int k = 0; k < 8; ++k) { line += std::to_string(a.route[k]) + "/"; }
        line += std::to_string(a.ext_ns);
        // t<site>= per-path ns: solver-memo hit, routes 1..7 (7 = the scalar prefilter), fast-probe memo hit
        line += " t" + std::string(shadow::SiteName(s)) + "=";
        for (int k = 0; k < 9; ++k) { line += (k ? "/" : "") + std::to_string(a.route_ns[k]); }
    }
    if (AugmentOn())
    {
        // pf= the scalar prefilter's asks / refusals / per-(board, cands) rebuilds this game
        long long pa = 0, pr = 0, pb = 0, pc = 0;
        ResourceAugmentPrefilterStats(pa, pr, pb, pc);
        long long pfu = 0, uns = 0, kcx = 0;
        for (const Acc& x : t_acc) { pfu += x.pf_unsound; uns += x.unscoped; kcx += x.key_mismatch; }
        long long dom = 0, domx = 0;
        for (const Acc& x : t_acc) { dom += x.dom; domx += x.dom_unsound; }
        line += " pfu=" + std::to_string(pfu) + " unscoped=" + std::to_string(uns) + " kcx=" + std::to_string(kcx)
              + " dom=" + std::to_string(dom) + " domx=" + std::to_string(domx);
        line += " pf=" + std::to_string(pa - t_pf_asks0) + "/" + std::to_string(pr - t_pf_ref0) + "/" + std::to_string(pb - t_pf_rb0)
              + "/" + std::to_string(pc - t_pf_cb0);
    }
    // fb= the fallback payer in play (MTG_MANA_FALLBACK_PAY): asks/apay/paid/refused/nocert/nofit/ns; afb= the audit's
    // forced replays (same fields) and afb<site>= its lines realised (A pays, the engine's apply drops, the fallback realises).
    if (FallbackOn()) { line += " fb=" + FbText(t_fb); }
    if (AuditOn())
    {
        line += " afb=" + FbText(t_fba);
        for (shadow::Site s : { shadow::Site::Gate, shadow::Site::Consider })
        { line += " afb" + std::string(shadow::SiteName(s)) + "=" + std::to_string(t_acc[static_cast<int>(s)].pay_drop_fb); }
    }
    std::lock_guard<std::mutex> lk(g_print_mu);
    std::fprintf(stderr, "%s\n", line.c_str());
}

}  // namespace play
}  // namespace manasolve
