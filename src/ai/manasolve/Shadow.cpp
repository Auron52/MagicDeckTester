// THE MANA-SOLVER SPIKE'S SHADOWS AND SITE TIMERS (H2, H3, H5). See Shadow.h and
// docs/design/unified-mana-payment-solver.md §9.1. Recording only: no play reads anything here.
#include "Shadow.h"
#include "ResourceSolver.h"

#include "Certificate.h"
#include "Play.h"
#include "../EscStats.h"
#include "../ManaOracle.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameLogger.h"   // RevealLogPause

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>

#if !defined(_WIN32)
#include <time.h>
#endif

namespace manasolve
{
namespace shadow
{

const char* SiteName(Site s)
{
    switch (s)
    {
        case Site::Gate:     return "gate";
        case Site::Consider: return "consider";
        case Site::Spwf:     return "spwf";
        case Site::Sps:      return "sps";
        case Site::Ops:      return "ops";
        case Site::Apco:     return "apco";
        case Site::Tfcs:     return "tfcs";
        case Site::kCount:   break;
    }
    return "?";
}

long long ThreadCpuNs()
{
#if defined(_WIN32)
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
#else
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<long long>(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
#endif
}

namespace
{
constexpr int kSites = static_cast<int>(Site::kCount);

thread_local int       t_in_shadow = 0;
thread_local long long t_excluded  = 0;   // thread-CPU spent inside shadows (subtracted from H5's site and game times)

// The shadow's own frame: re-entrancy, CPU accounting, isolation from the game's caches, quiet logging.
struct Frame
{
    long long t0;
    TurnSolver::ObserverIsolationScope iso;
    RevealLogPause pause;
    Frame() : t0(ThreadCpuNs()) { ++t_in_shadow; }
    ~Frame() { --t_in_shadow; t_excluded += ThreadCpuNs() - t0; }
};

bool CertOn()        { static const bool v = EnvOn("MTG_MANA_SHADOW_CERT", true); return v; }
bool OracleCertOn()  { static const bool v = EnvOn("MTG_MANA_SHADOW_ORACLE_CERT", true); return v; }
// COST MODE (MTG_MANA_SHADOW_COST=1, with MTG_MANA_SHADOW_SAMPLE=1 and MTG_PAY_SITE_STATS=1): every site call is
// answered by the solver exactly as a migrated caller would ask it -- the query built on the board the engine pays on,
// then Solve -- and NOTHING else: no admit-check apply, no deferred check, no certificate check, no record. The
// [pay-site] line gains `solver_<site>=calls/frame_ns/solve_ns/outer_calls/outer_frame_ns` (thread CPU of the
// whole shadow frame / of Solve alone; outer = not nested in another timed site), so whole-game cost is MEASURED, not extrapolated from a sample. Site arm only (the oracle shadow ignores it).
bool CostOn()        { static const bool v = EnvOn("MTG_MANA_SHADOW_COST"); return v; }
int  SampleEvery()
{
    static const int v = std::max(1, EnvInt("MTG_MANA_SHADOW_SAMPLE", 64));
    return v;
}

// ---- a minimal JSON line ----
std::string Esc(const std::string& s)
{
    std::string o;
    o.reserve(s.size() + 2);
    for (char c : s)
    {
        switch (c)
        {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\t': o += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
                else { o += c; }
        }
    }
    return o;
}
struct Json
{
    std::string s = "{";
    void Key(const char* k) { if (s.size() > 1) { s += ","; } s += "\""; s += k; s += "\":"; }
    void Str(const char* k, const std::string& v) { Key(k); s += "\"" + Esc(v) + "\""; }
    void Int(const char* k, long long v) { Key(k); s += std::to_string(v); }
    void Raw(const char* k, const std::string& v) { Key(k); s += v; }
    std::string Done() { return s + "}"; }
};
std::mutex g_print_mu;
void Emit(const std::string& line)
{
    std::lock_guard<std::mutex> lk(g_print_mu);
    std::fprintf(stderr, "[mana-shadow] %s\n", line.c_str());
}

void Ctx(Json& j, const GameState& s, const char* kind, const char* site)
{
    j.Str("k", kind);
    j.Str("site", site);
    j.Str("solver", ShadowName());
    j.Str("job", escstats::t_job != nullptr ? escstats::t_job : "-");
    j.Int("gi", escstats::t_gi);
    j.Int("seed", static_cast<long long>(s.game_seed));
    j.Int("T", s.turn_number);
    j.Int("m", s.phase == Phase::PostCombatMain ? 2 : 1);
}

std::string StepsText(const LineQuery& q)
{
    std::string o;
    for (const Step& st : q.steps)
    {
        if (!o.empty()) { o += "|"; }
        o += st.kind == StepKind::Land ? "land:" + st.pins.land_name : st.action.card_name.str();
        if (st.pins.x > 0) { o += "(x" + std::to_string(st.pins.x) + ")"; }
    }
    return o;
}

void VerdictFields(Json& j, const LineQuery& q, const Verdict& v)
{
    int approx = 0;
    for (const Step& st : q.steps) { approx += st.anchor_approx ? 1 : 0; }
    j.Int("n", static_cast<long long>(q.steps.size()));
    j.Str("steps", StepsText(q));
    j.Int("approx", approx);
    j.Int("cont", q.has_continuation ? 1 : 0);
    j.Str("v", KindName(v.kind));
    j.Int("fail_step", v.fail_step);
    j.Str("fail_card", v.fail_step >= 0 && v.fail_step < static_cast<int>(q.steps.size())
                           ? q.steps[static_cast<std::size_t>(v.fail_step)].action.card_name.str() : "");
    j.Str("why", v.unmodeled_reason);
    j.Int("ns", v.stats.ns);
    j.Int("leaves", v.stats.leaves);
    j.Int("cp", v.stats.choice_points);
    j.Int("units", v.stats.units);
    j.Int("memo", v.stats.memo_hit ? 1 : 0);
    std::string uses = "[";
    for (const ChoiceUse& u : v.stats.uses)
    {
        if (uses.size() > 1) { uses += ","; }
        Json uj;
        uj.Str("kind", u.kind); uj.Int("fires", u.fires); uj.Int("leaves", u.leaves); uj.Int("ns", u.ns);
        uses += uj.Done();
    }
    j.Raw("uses", uses + "]");
}

void CertFields(Json& j, const char* prefix, const CertCheck* c)
{
    const std::string p(prefix);
    if (c == nullptr) { j.Str((p).c_str(), "-"); return; }
    j.Str(p.c_str(), CertResultName(c->result));
    j.Int((p + "_shape").c_str(), c->ShapeOnly() ? 1 : 0);
    j.Int((p + "_step").c_str(), c->fail_step);
    j.Int((p + "_ns").c_str(), c->ns);
    j.Str((p + "_why").c_str(), c->why);
}

bool Has(const std::vector<std::string>& v, const char* s) { return std::find(v.begin(), v.end(), s) != v.end(); }

// ---- H5 per-thread accumulators ----
struct SiteAcc { long long calls = 0, outer_calls = 0, ns = 0; };
thread_local SiteAcc   t_acc[kSites];
thread_local int       t_site_depth[kSites] = {};
thread_local int       t_any_depth = 0;
thread_local long long t_game_t0 = 0, t_game_ex0 = 0;
// The sampling counters restart with every game (GameBegin), so a sample-N run shadows the SAME calls whichever
// worker thread plays the game: two runs of the same games line up record for record (scripts/mana_regress.py).
thread_local long long t_sample_n[kSites] = {};
struct SolverAcc { long long calls = 0, frame_ns = 0, solve_ns = 0, outer = 0, outer_frame_ns = 0; };
thread_local SolverAcc t_solver[kSites];
// Cost mode: one call's frame CPU. OUTER = not nested in another timed site (t_any_depth counts the open SiteTimers,
// this call's own included; Gate / Consider have none): a migrated outer query replaces its nested calls.
void CostFrame(Site s, long long frame_ns)
{
    SolverAcc& a = t_solver[static_cast<int>(s)];
    a.frame_ns += frame_ns;
    if (t_any_depth <= 1) { ++a.outer; a.outer_frame_ns += frame_ns; }
}
// Cost mode: Solve under thread-CPU timing, accumulated per site.
Verdict CostSolve(IPaySolver& solver, const LineQuery& q, Site s)
{
    const long long c0 = ThreadCpuNs();
    Verdict v = SolveChecked(solver, q);
    SolverAcc& a = t_solver[static_cast<int>(s)];
    ++a.calls;
    a.solve_ns += ThreadCpuNs() - c0;
    return v;
}
}  // namespace

bool InShadow() { return t_in_shadow > 0; }

bool OracleShadowOn() { return ShadowOn() && t_in_shadow == 0 && ShadowSolver() != nullptr; }

void OraclePlan(const GameState& root, bool pre, const TurnSolver::Plan& plan, bool on_menu, int engine_full,
                const manaoracle::ShadowPlanInfo& info)
{
    if (!OracleShadowOn()) { return; }
    IPaySolver* solver = ShadowSolver();
    Frame f;
    LineQuery q = LineQueryFromPlan(root, plan, pre);
    q.site = on_menu ? "oracle-menu" : "oracle-gate";
    if (engine_full < 0)
    {
        const CertCheck e = CheckScript(root, plan, pre, {}, /*engine_payments=*/true);
        engine_full = e.result == CertCheck::Dropped ? 0 : 1;
    }
    const Verdict v = SolveChecked(*solver, q);
    CertCheck cc;
    const bool checked = CertOn() && v.kind == Verdict::Payable && !q.steps.empty();
    if (checked) { cc = CheckCertificate(q, v.cert); }
    // The oracle's own script through the same checker: H4's self-check (the oracle's clean realisation must replay).
    CertCheck oc;
    const bool ochecked = OracleCertOn() && info.clean_anchor == 1 && !info.script.empty();
    if (ochecked) { oc = CheckScript(root, plan, pre, info.script); }

    std::string oracle;
    const std::vector<std::string>& cls = info.classes;
    const bool no_verdict = Has(cls, "CAPPED") || Has(cls, "UNMODELED") || Has(cls, "CAPPED-DECISION");
    if (on_menu)
    {
        if (info.clean_anchor == 1)                   { oracle = "pays"; }
        else if (Has(cls, "APPLY-DROP-ORDER"))        { oracle = "pays-order"; }
        else if (info.clean_anchor < 0 || info.partial || no_verdict || Has(cls, "HIDDEN-INFO")
                 || Has(cls, "CONTINUATION-DIFFERS")) { oracle = "none"; }
        else                                          { oracle = "refuses"; }
    }
    else
    {
        if (info.gap_cls == "ENUM-GAP")               { oracle = "pays-new"; }
        else if (info.gap_cls.empty() && !no_verdict) { oracle = "no-new"; }
        else                                          { oracle = "none"; }
    }
    std::string ocls;
    for (const std::string& c : cls) { ocls += (ocls.empty() ? "" : ",") + c; }
    if (!on_menu && !info.gap_cls.empty() && !Has(cls, info.gap_cls.c_str())) { ocls += (ocls.empty() ? "" : ",") + info.gap_cls; }

    Json j;
    Ctx(j, root, "oracle", on_menu ? "menu" : "gate");
    j.Int("m", pre ? 1 : 2);
    j.Int("on_menu", on_menu ? 1 : 0);
    j.Int("engine", engine_full);
    j.Str("oracle", oracle);
    j.Str("ocls", ocls);
    VerdictFields(j, q, v);
    CertFields(j, "cert", checked ? &cc : nullptr);
    CertFields(j, "ocert", ochecked ? &oc : nullptr);
    Emit(j.Done());
}

// ---- H3 ---------------------------------------------------------------------------------------------

bool SiteSample(Site s)
{
    if (!ShadowOn() || t_in_shadow > 0 || manaoracle::On()) { return false; }
    const int i = static_cast<int>(s);
    if (++t_sample_n[i] % SampleEvery() != 0) { return false; }
    return ShadowSolver() != nullptr;
}

void SiteRun(Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
             OrderPolicy policy, bool engine_payable, const std::vector<int>* engine_order, long long engine_ns,
             const Recompute& recompute)
{
    SiteRun(s, st, acts, sel, policy, engine_payable, engine_order, engine_ns, recompute, AdmitCheck());
}

void SiteRun(Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
             OrderPolicy policy, bool engine_payable, const std::vector<int>* engine_order, long long engine_ns,
             const Recompute& recompute, const AdmitCheck& admit)
{
    IPaySolver* solver = ShadowSolver();
    if (solver == nullptr) { return; }
    Frame f;
    const bool pre = st.phase != Phase::PostCombatMain;
    TurnSolver::Plan p;
    p.land_decided   = true;
    p.searched_order = true;   // the site's given order IS the anchor
    for (int i : sel) { p.actions.push_back(acts[static_cast<std::size_t>(i)]); }
    // R4: the board the engine pays the line on. An undecided plan's apply plays the greedy pre-combat drop before
    // the casts, so the query is asked on that board (the land is down; the plan plays no further land).
    GameState landed;
    const GameState* board = &st;
    int land_played = 0;
    if (admit.plan_land)
    {
        TurnSolver::Plan undecided = p;
        undecided.land_decided = false;
        landed = TurnSolver::BoardWithPlanLandDrop(st, undecided);
        land_played = landed.ActivePlayer().lands_played_this_turn - st.ActivePlayer().lands_played_this_turn;
        board = &landed;
    }
    LineQuery q = LineQueryFromPlan(*board, p, pre);
    q.order = policy;
    q.site  = SiteName(s);
    if (CostOn())
    {
        (void)CostSolve(*solver, q, s);
        CostFrame(s, ThreadCpuNs() - f.t0);
        return;
    }
    // step index <-> acts index (Step::action_index indexes p.actions, which is acts[sel[...]])
    std::vector<int> step_of_act(acts.size(), -1);
    for (std::size_t k = 0; k < q.steps.size(); ++k)
    {
        const int ai = q.steps[k].action_index;
        if (ai >= 0) { step_of_act[static_cast<std::size_t>(sel[static_cast<std::size_t>(ai)])] = static_cast<int>(k); }
    }
    auto to_steps = [&](const std::vector<int>& in_acts, std::vector<int>* out)
    {
        out->clear();
        for (int a : in_acts)
        { if (a >= 0 && a < static_cast<int>(acts.size()) && step_of_act[static_cast<std::size_t>(a)] >= 0) { out->push_back(step_of_act[static_cast<std::size_t>(a)]); } }
    };
    // R5 + the admit check: the engine's FINAL verdict on an admit. A deferred check the engine asks before keeping
    // the subset, then the engine's own apply of the line (its own order; Apco: the order it chose). Rejects are final.
    bool admit_ok = true;
    int  provisional = 0, apply_drop = 0;
    if (engine_payable && admit.deferred)
    {
        provisional = 1;
        admit_ok = admit.deferred();
    }
    if (engine_payable && admit_ok && admit.apply && q.plan != nullptr && !q.steps.empty())
    {
        TurnSolver::Plan fp = *q.plan;
        if (engine_order != nullptr)
        {
            std::vector<int> so;
            to_steps(*engine_order, &so);
            fp = PlanInOrder(q, so);
        }
        else { fp.searched_order = false; }   // a gate's subset is applied the way its plan is: the apply orders it
        const CertCheck e = CheckScript(*board, fp, pre, {}, /*engine_payments=*/true);
        if (e.result == CertCheck::Dropped) { admit_ok = false; apply_drop = 1; }
    }
    const bool final_payable = engine_payable && admit_ok;
    q.engine_site = [&](std::vector<int>* order) -> bool
    {
        if (!recompute)
        {
            if (order != nullptr && engine_order != nullptr) { to_steps(*engine_order, order); }
            return final_payable;
        }
        std::vector<int> o;
        const bool r = recompute(&o);
        if (order != nullptr) { to_steps(o, order); }
        return r && admit_ok;
    };
    const Verdict v = SolveChecked(*solver, q);
    CertCheck cc;
    const bool checked = CertOn() && v.kind == Verdict::Payable && q.plan != nullptr
                      && (!v.cert.script.empty() || !v.cert.per_step.empty());
    if (checked) { cc = CheckCertificate(q, v.cert); }
    int agree = -1;   // -1 = no comparable answer (Unmodeled / Capped)
    if (v.kind == Verdict::Payable || v.kind == Verdict::Unpayable) { agree = (v.kind == Verdict::Payable) == final_payable ? 1 : 0; }
    int order_agree = -1;
    if (engine_order != nullptr && v.kind == Verdict::Payable && final_payable)
    {
        std::vector<int> eo;
        to_steps(*engine_order, &eo);
        std::vector<int> vo = v.cert.order;
        if (vo.empty()) { for (std::size_t k = 0; k < q.steps.size(); ++k) { vo.push_back(static_cast<int>(k)); } }
        order_agree = eo == vo ? 1 : 0;
    }
    Json j;
    Ctx(j, st, "site", SiteName(s));
    j.Int("engine", final_payable ? 1 : 0);   // the engine's final verdict (what `agree` compares with)
    j.Int("site_says", engine_payable ? 1 : 0);   // the site's own answer (an admit may be a bound / provisional)
    j.Int("prov", provisional);
    j.Int("apply_drop", apply_drop);
    j.Int("land", land_played);
    j.Int("eng_ns", engine_ns);
    j.Int("agree", agree);
    j.Int("order_agree", order_agree);
    VerdictFields(j, q, v);
    CertFields(j, "cert", checked ? &cc : nullptr);
    Emit(j.Done());
}

void SitePayment(const GameState& st, const ManaCost& cost, bool for_creature, bool engine_ok, long long engine_ns,
                 const std::function<bool()>& recompute)
{
    IPaySolver* solver = ShadowSolver();
    if (solver == nullptr) { return; }
    Frame f;
    LineQuery q;
    q.board      = &st;
    q.controller = st.active_player_index;
    q.phase      = st.phase;
    q.pre_combat = st.phase != Phase::PostCombatMain;
    q.order      = OrderPolicy::Fixed;
    q.site       = SiteName(Site::Tfcs);
    Step step;
    step.kind        = StepKind::Cast;
    step.action.kind = Action::Kind::CastFromHand;
    step.action.cost = cost;
    step.action.is_noncreature = !for_creature;
    step.pins.cost   = cost;
    q.steps.push_back(step);
    q.engine_site = [&](std::vector<int>*) -> bool { return recompute ? recompute() : engine_ok; };
    if (CostOn())
    {
        (void)CostSolve(*solver, q, Site::Tfcs);
        CostFrame(Site::Tfcs, ThreadCpuNs() - f.t0);
        return;
    }
    const Verdict v = SolveChecked(*solver, q);
    int agree = -1;
    if (v.kind == Verdict::Payable || v.kind == Verdict::Unpayable) { agree = (v.kind == Verdict::Payable) == engine_ok ? 1 : 0; }
    Json j;
    Ctx(j, st, "site", SiteName(Site::Tfcs));
    j.Int("engine", engine_ok ? 1 : 0);
    j.Int("eng_ns", engine_ns);
    j.Int("agree", agree);
    j.Int("order_agree", -1);
    j.Str("bill", cost.ToString());
    j.Int("for_creature", for_creature ? 1 : 0);
    VerdictFields(j, q, v);
    CertFields(j, "cert", nullptr);
    Emit(j.Done());
}

// ---- H5 ---------------------------------------------------------------------------------------------

bool SiteStatsOn() { static const bool v = EnvOn("MTG_PAY_SITE_STATS"); return v; }

SiteTimer::SiteTimer(Site s)
{
    if (!SiteStatsOn() || t_in_shadow > 0) { return; }
    m_site = static_cast<int>(s);
    ++t_acc[m_site].calls;
    ++t_site_depth[m_site];
    m_outer = t_any_depth++ == 0;
    if (m_outer)
    {
        ++t_acc[m_site].outer_calls;
        m_t0 = ThreadCpuNs() - t_excluded;
    }
}

SiteTimer::~SiteTimer()
{
    if (m_site < 0) { return; }
    --t_site_depth[m_site];
    --t_any_depth;
    if (m_outer) { t_acc[m_site].ns += ThreadCpuNs() - t_excluded - m_t0; }
}

void GameBegin()
{
    play::GameBegin();
    for (long long& n : t_sample_n) { n = 0; }
    if (!SiteStatsOn()) { return; }
    for (SiteAcc& a : t_acc) { a = SiteAcc{}; }
    for (SolverAcc& a : t_solver) { a = SolverAcc{}; }
    t_game_t0  = ThreadCpuNs();
    t_game_ex0 = t_excluded;
}

void GameEnd(const char* job, int gi, unsigned long long seed)
{
    play::GameEnd(job, gi, seed);
    ResourceOrderStatsDump(job, gi);
    if (!SiteStatsOn()) { return; }
    const long long game = ThreadCpuNs() - t_game_t0 - (t_excluded - t_game_ex0);
    std::string line = "[pay-site] job=" + std::string(job != nullptr ? job : "-") + " gi=" + std::to_string(gi)
                     + " seed=" + std::to_string(seed) + " game_ns=" + std::to_string(game)
                     + " shadow_ns=" + std::to_string(t_excluded - t_game_ex0);
    for (int i = 0; i < kSites; ++i)
    {
        const SiteAcc& a = t_acc[i];
        line += " " + std::string(SiteName(static_cast<Site>(i))) + "=" + std::to_string(a.calls) + "/"
              + std::to_string(a.outer_calls) + "/" + std::to_string(a.ns);
    }
    if (CostOn())
    {
        for (int i = 0; i < kSites; ++i)
        {
            const SolverAcc& a = t_solver[i];
            line += " solver_" + std::string(SiteName(static_cast<Site>(i))) + "=" + std::to_string(a.calls) + "/"
                  + std::to_string(a.frame_ns) + "/" + std::to_string(a.solve_ns) + "/" + std::to_string(a.outer)
                  + "/" + std::to_string(a.outer_frame_ns);
        }
    }
    std::lock_guard<std::mutex> lk(g_print_mu);
    std::fprintf(stderr, "%s\n", line.c_str());
}

}  // namespace shadow
}  // namespace manasolve
