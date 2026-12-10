// PROTOTYPE A IN PLAY: see Play.h. EXPERIMENTAL, DEFAULT OFF (MTG_MANA_SOLVER_PLAY).
#include "Play.h"

#include "Certificate.h"
#include "ResourceSolver.h"
#include "../../core/EnvFlags.h"
#include "../HeuristicArm.h"
#include "../EscStats.h"
#include "../../core/GameLogger.h"   // RevealLogPause
#include "../SearchBudget.h"           // budgetbind::t_binds / t_reads (per-game budget pressure)

#include <algorithm>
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
bool AugmentExtOn()
{
    static const bool v = EnvOn("MTG_MANA_SOLVER_AUGMENT_EXT", true);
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
    long long ref_eng_pays = 0;    // A refuses, the engine's own apply realises every action
    long long audit_ns = 0;
    // augment's funnel: by route (Stats::route; 0 = memo hit / unknown; 7 = the scalar prefilter refused before any
    // query was built), and the extension's CPU
    long long route[8] = {};
    long long ext_ns = 0;
};
constexpr int kSites = static_cast<int>(shadow::Site::kCount);
thread_local Acc t_acc[kSites];
std::mutex g_print_mu;
thread_local long long t_game0 = 0;
thread_local int t_wt = -2, t_ggi = -1;
thread_local unsigned long long t_fp = 0;
thread_local unsigned long long t_binds0 = 0, t_reads0 = 0;
thread_local std::unordered_map<std::uint64_t, int> t_vcache;   // augment: (tag, site, subset) -> 1 admit / 0 refuse

IPaySolver* Solver()
{
    if (!t_solver) { t_solver = MakeSolver("resource"); }
    return t_solver.get();
}
}  // namespace

namespace
{
int AskImpl(shadow::Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
            bool plan_land, bool augment)
{
    if (t_depth > 0 || shadow::InShadow()) { return -1; }
    IPaySolver* solver = Solver();
    if (solver == nullptr) { return -1; }
    const long long c0 = shadow::ThreadCpuNs();
    // AUGMENT'S FAST PATHS (before any query is built): a per-thread verdict cache keyed by the (board, cands) tag and
    // the subset, then the scalar prefilter (ResourceSolver.h). Both answer exactly what the full route would.
    std::uint64_t vkey = 0;
    if (augment)
    {
        const bool pre_c = st.phase != Phase::PostCombatMain;
        const std::uint64_t tag = ResourceAugmentTag(st, acts, plan_land, pre_c);
        vkey = tag ^ (static_cast<std::uint64_t>(s) * 0x9E3779B97F4A7C15ULL);
        for (int j : sel) { vkey = (vkey ^ static_cast<std::uint64_t>(j + 1)) * 1099511628211ULL; }
        Acc& a = t_acc[static_cast<int>(s)];
        auto it = t_vcache.find(vkey);
        if (it != t_vcache.end() && !AuditOn())
        {
            ++a.asks; ++a.memo; (it->second == 1 ? a.pay : a.refuse) += 1;
            a.ns += shadow::ThreadCpuNs() - c0;
            return it->second;
        }
        if (!ResourceAugmentMayPay(st, acts, sel, plan_land, pre_c, tag))
        {
            ++a.asks; ++a.refuse; ++a.route[7];
            if (t_vcache.size() > 2000000) { t_vcache.clear(); }
            t_vcache.emplace(vkey, 0);
            a.ns += shadow::ThreadCpuNs() - c0;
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
    if (plan_land)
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
    if (augment) { if (t_vcache.size() > 2000000) { t_vcache.clear(); } t_vcache.emplace(vkey, r == 1 ? 1 : 0); }
    Acc& a = t_acc[static_cast<int>(s)];
    ++a.asks;
    if (r == 1) { ++a.pay; } else if (r == 0) { ++a.refuse; } else { ++a.nover; }
    if (v.stats.memo_hit) { ++a.memo; }
    else { ++a.route[std::clamp(v.stats.route, 0, 6)]; a.ext_ns += v.stats.ext_ns; }
    a.ns += shadow::ThreadCpuNs() - c0;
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

void GameBegin()
{
    if (!On() && !AugmentOn() && !StatsOn()) { return; }
    for (Acc& a : t_acc) { a = Acc{}; }
    t_game0 = shadow::ThreadCpuNs();
    t_binds0 = budgetbind::t_binds; t_reads0 = budgetbind::t_reads;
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
    if (!On() && !AugmentOn() && !StatsOn()) { return; }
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
    }
    std::lock_guard<std::mutex> lk(g_print_mu);
    std::fprintf(stderr, "%s\n", line.c_str());
}

}  // namespace play
}  // namespace manasolve
