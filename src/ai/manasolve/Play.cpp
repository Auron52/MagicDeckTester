// PROTOTYPE A IN PLAY: see Play.h. EXPERIMENTAL, DEFAULT OFF (MTG_MANA_SOLVER_PLAY).
#include "Play.h"

#include "Certificate.h"
#include "ResourceSolver.h"
#include "../../core/EnvFlags.h"
#include "../HeuristicArm.h"
#include "../EscStats.h"
#include "../../core/GameLogger.h"   // RevealLogPause
#include "../../core/SpellEffects.h"  // canonical fresh-source spending policy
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

namespace { thread_local bool t_native_mana_tail = false; }

// Per-job overridable (heurarm, the manifest's "flags" block) so ONE pooled batch runs both arms.
bool AugmentOn()
{
    static const bool v = EnvOn("MTG_MANA_SOLVER_AUGMENT");
    return heurarm::Flag(heurarm::MANA_SOLVER_AUGMENT, v);
}
bool NativeManaTailActive() { return t_native_mana_tail; }
namespace { bool (*g_generation_gate)() = nullptr; }
void SetGenerationGate(bool (*gated_off)()) { g_generation_gate = gated_off; }
static bool GenerationGatedOff() { return g_generation_gate != nullptr && g_generation_gate(); }
bool AugmentGenerationOn() { return AugmentOn() && !NativeManaTailActive() && !GenerationGatedOff(); }
bool NativeManaTailMatters() { return NativeManaTailActive() && AugmentOn() && !GenerationGatedOff(); }
NativeManaTailScope::NativeManaTailScope(bool native) : previous(t_native_mana_tail)
{ t_native_mana_tail = previous || (native && AugmentOn()); }
NativeManaTailScope::~NativeManaTailScope() { t_native_mana_tail = previous; }

bool PlanCertificateOn()
{
    static const bool v = EnvOn("MTG_MANA_PLAN_CERT");  // experimental, DEFAULT OFF
    return heurarm::Flag(heurarm::MANA_PLAN_CERT, v);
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
    long long sr_hits = 0;      // scaled refusal memo hits (each answered -1 without a query)
    long long sr_checked = 0;   // MTG_AUGMENT_REFUSAL_MEMO_CHECK: hits recomputed by the full route
    long long sr_mismatch = 0;  // ...whose recomputation was not the same model refusal
    long long sr_ns = 0;        // time of the hits
};
constexpr int kSites = static_cast<int>(shadow::Site::kCount);
thread_local Acc t_acc[kSites];
std::mutex g_print_mu;
thread_local long long t_game0 = 0;
thread_local int t_wt = -2, t_ggi = -1;
thread_local unsigned long long t_fp = 0;
thread_local unsigned long long t_binds0 = 0, t_reads0 = 0;
struct WalkPriceAcc { long long probes = 0, credits = 0, visits = 0; };
thread_local WalkPriceAcc t_walk_price;

// Per-ask timing: the steady clock (a vDSO read), not ThreadCpuNs (a clock_gettime(CLOCK_THREAD_CPUTIME_ID) syscall):
// augment asks ~10^4-10^5 times a game, and two syscalls an ask were themselves a visible share of its cost. On an
// uncontended worker the two agree; the per-game game_ns stays thread CPU.
long long NowNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
thread_local long long t_pf_asks0 = 0, t_pf_ref0 = 0, t_pf_rb0 = 0, t_pf_cb0 = 0;
thread_local std::array<long long, 6> t_bill0{};
thread_local std::array<long long, 6> t_life0{};
thread_local std::array<long long, 4> t_scaled0{};
thread_local long long t_retire_fires0 = 0, t_retire_tries0 = 0, t_retire_ns0 = 0;
thread_local long long t_priority_probes0 = 0, t_priority_hits0 = 0, t_priority_ns0 = 0, t_priority_complete0 = 0;
thread_local unsigned long long t_scope = 0, t_scope_next = 0;   // AugScope: the open scope's id (0 = none)
struct PlanCertAcc { long long asks = 0, payable = 0, pass = 0, order = 0, failed = 0, ns = 0, old_drop = 0, rescued = 0; };
thread_local PlanCertAcc t_plan_cert;
struct PlanRepairAcc { long long probes = 0, complete = 0, ns = 0; };
thread_local PlanRepairAcc t_plan_repair;
struct PolicyProofAcc { long long asks = 0, pass = 0, ns = 0, native_asks = 0, native_pass = 0, native_ns = 0; };
thread_local PolicyProofAcc t_policy_proof;
struct WalkCheckAcc { long long asks = 0, refused = 0, emitted = 0, complete = 0, ns = 0; };
thread_local WalkCheckAcc t_walk_check;
thread_local int t_plan_cert_depth = 0;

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
}  // namespace

namespace
{
bool NeedsPolicyProof(const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel)
{
    if (!FreshHoldActive()) { return false; }
    for (int i : sel)
    {
        const Action& action = acts[static_cast<std::size_t>(i)];
        const CardDefinition* def = action.def != nullptr ? action.def : CardDatabase::Instance().LookupInterned(action.card_name);
        if (def == nullptr || action.kind != Action::Kind::CastFromHand) { continue; }
        if (def->params.creates_treasures > 0
            || (def->params.etb_creates_treasures > 0 && !EtbTreasureSpendOn()))
        { return !FreshMintSpendableNow(st, st.active_player_index); }
    }
    for (const Permanent& permanent : st.battlefield)
    {
        if (permanent.controller_index != st.active_player_index || !permanent.entered_this_turn) { continue; }
        const CardDefinition* def = CardDatabase::Instance().LookupCached(permanent.card);
        if (def != nullptr && IsPaySacSource(*def) && !PaySacSpendableNow(st, permanent, *def)) { return true; }
    }
    return false;
}

int AskImpl(shadow::Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
            bool plan_land, bool augment, int freshmode = 0)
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
    bool policy_proof = false;
    // MTG_AUGMENT_CONSIDER_CACHE (session 8; exact, default ON within augment; =0 = session 7's per-ask landed board).
    static const bool s_consider_cache = EnvOn("MTG_AUGMENT_CONSIDER_CACHE", true);
    const GameState* landed_c = nullptr;   // the cached consider board (plan_land asks inside a scope)
    // MTG_AUGMENT_KEY_CHECK=1 (diagnostic): every fast-probe answer is also computed by the full route, and a key or
    // verdict that differs is counted (kcx=) and printed. The answer is the full route's.
    static const bool s_key_check = EnvOn("MTG_AUGMENT_KEY_CHECK");
    int fast = -2;
    // The scaled refusal memo's board and scope (see below): the gate's board under the prefilter's tag, or the cached
    // consider board under its landed tag.
    const GameState* sr_board = nullptr;
    std::uint64_t sr_tag = 0;
    bool sr_landed = false;
    const bool pre_c = st.phase != Phase::PostCombatMain;
    if (augment && t_scope == 0) { ++t_acc[static_cast<int>(s)].unscoped; }   // no scope: no fast path
    if (augment && t_scope != 0)
    {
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
                sr_board = landed_c; sr_tag = ltag; sr_landed = true;
            }
            else
            {
                fast = ResourceAugmentMemoProbe(st, acts, sel, plan_land, tag, AugmentExtOn());
                if (!plan_land) { sr_board = &st; sr_tag = tag; }
            }
            if (fast == 1)
            {
                // The resource memo answers legal payment, while this gate also
                // promises an autonomous spend. Reprove policy on the actual board.
                if (plan_land && landed_c == nullptr) { fast = -2; }
                else
                {
                    policy_proof = NeedsPolicyProof(landed_c != nullptr ? *landed_c : st, acts, sel);
                    if (policy_proof) { fast = -2; }
                }
            }
            if (fast != -2 && !AuditOn() && !s_key_check)
            {
                ++a.asks; ++a.memo; (fast == 1 ? a.pay : fast == 0 ? a.refuse : a.nover) += 1;
                const long long dt = now() - c0;
                a.ns += dt; a.route_ns[8] += dt;
                return fast;
            }
        }
    }
    // AUGMENT'S SCALED REFUSAL MEMO (ResourceScaledRefusalProbe; exact, default ON within augment): a subset the resource
    // model has already refused on this scaled board is answered -1 -- what the full route returns for it -- without
    // building its query. Only model refusals are stored; a payable line always takes the full route below. The memo
    // charges no budget: a scaled gate query carries none (LineQuery::budget is never set here), so skipping it leaves the
    // search's units unchanged. MTG_AUGMENT_REFUSAL_MEMO_CHECK=1 (diagnostic, default off): every hit is also recomputed
    // by the full route, and a recomputation that is not the same model refusal is counted (srm mismatch) and printed;
    // the answer is the recomputed one.
    static const bool s_sr_check = EnvOn("MTG_AUGMENT_REFUSAL_MEMO_CHECK");
    std::string sr_key;
    bool sr_hit = false;
    if (sr_board != nullptr && fast == -2 && !pf_refused && !AuditOn()
        && ResourceScaledRefusalProbe(*sr_board, acts, sel, sr_tag, sr_landed, pre_c, AugmentExtOn(), sr_key))
    {
        Acc& a = t_acc[static_cast<int>(s)];
        if (!s_sr_check)
        {
            ++a.asks; ++a.nover; ++a.sr_hits;
            const long long dt = now() - c0;
            a.ns += dt; a.sr_ns += dt;
            return -1;
        }
        sr_hit = true;
        ++a.sr_checked;
    }
    ++t_depth;
    RevealLogPause pause;
    const bool pre = st.phase != Phase::PostCombatMain;
    TurnSolver::Plan p;
    p.land_decided   = true;
    p.freshmode_choice = freshmode;
    // A coupled cost query describes an ordinary subset, not a declared cast
    // order. Compile its provider order as execution does; literal Fixed queries
    // retain their own order. This family already bypasses the fast model memo.
    p.searched_order = !augment || !ResourceSubsetNeedsBillProof(acts, sel);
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
    policy_proof |= augment && NeedsPolicyProof(*board, acts, sel);
    if (policy_proof) { fast = -2; }   // the legal fast memo does not store this proof
    q.want_cert = !augment || AuditOn() || policy_proof;
    static const long long s_slow_us0 = EnvInt("MTG_MANA_SOLVER_PLAY_SLOW_US", 0);
    const long long s0 = s_slow_us0 > 0 ? shadow::ThreadCpuNs() : 0;
    Verdict v = SolveChecked(*solver, q);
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
    if (!sr_key.empty())
    {
        const bool model_refused = ResourceScaledLastModelRefusal();
        if (sr_hit && (!model_refused || r != -1))
        {
            ++t_acc[static_cast<int>(s)].sr_mismatch;
            std::string acts_s;
            for (const Action& x : p.actions) { acts_s += (acts_s.empty() ? "" : ", ") + x.card_name.str(); }
            std::fprintf(stderr, "[augment-refusal-memo-mismatch] site=%s gi=%d T%d r=%d model_refused=%d kind=%s [%s]\n",
                         shadow::SiteName(s), escstats::t_gi, st.turn_number, r, model_refused ? 1 : 0, KindName(v.kind),
                         acts_s.c_str());
        }
        else if (!sr_hit && model_refused && r == -1) { ResourceScaledRefusalStore(std::move(sr_key)); }
    }
    if (policy_proof && r == 1)
    {
        const long long start = NowNs();
        ++t_policy_proof.asks;
        // Preserve the ordinary no-drop path, as the final-plan payer does.
        // The resource model may omit a native source and choose a held mint
        // even though the ordinary payer completes without spending that mint.
        const auto ordered = PlanInOrder(q, v.cert.order);
        ++t_policy_proof.native_asks;
        const bool ordinary = CheckScript(*q.board, ordered, q.pre_combat, {}, true).ok()
            && CheckScript(*q.board, ordered, q.pre_combat, {}, true, nullptr, true).ok();
        t_policy_proof.native_ns += NowNs() - start;
        if (ordinary) { ++t_policy_proof.native_pass; }
        if (ordinary || CheckCompleteCertificate(q, v.cert)) { ++t_policy_proof.pass; }
        else { r = -1; }   // one rejected witness is not a proof of impossibility
        t_policy_proof.ns += NowNs() - start;
    }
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
    // A hard-board non-answer has no line key. Check its verdict against the
    // full solver; memo-backed answers must also retain identical keys.
    if (augment && s_key_check && fast != -2
        && ((!ResourceAugmentFastKey().empty() && ResourceAugmentFastKey() != ResourceLastModelKey()) || fast != r))
    {
        ++t_acc[static_cast<int>(s)].key_mismatch;
        std::fprintf(stderr, "[augment-key-mismatch] site=%s gi=%d T%d fast=%d full=%d keys_equal=%d\n", shadow::SiteName(s),
                     escstats::t_gi, st.turn_number, fast, r, ResourceAugmentFastKey() == ResourceLastModelKey() ? 1 : 0);
    }
    Acc& a = t_acc[static_cast<int>(s)];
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
                   bool plan_land, int freshmode)
{
    if (NativeManaTailActive() || GenerationGatedOff()) { return false; }
    return AskImpl(s, st, acts, sel, plan_land, /*augment=*/true, freshmode) == 1;
}

bool PlanCertificateScript(const GameState& st, const TurnSolver::Plan& plan, bool pre_combat,
                           std::vector<manaoracle::PayOption>& script)
{
    // The same reader serves both apply worlds. A certificate replay itself has an oracle hook and must not recurse.
    if (!PlanCertificateOn() || !AugmentOn() || !plan.mana_solver_added || plan.actions.empty()
        || manaoracle::t_hook != nullptr || t_depth > 0 || t_plan_cert_depth > 0 || shadow::InShadow()) { return false; }
    // Whole-apply replay derives its continuation; it does not verify arbitrary attached
    // records. Keep those outside this port except the existing matched land-only tail.
    if (!plan.breakpoint_actions.empty() && !HasRecordedLandTail(plan)) { return false; }
    // A land-first final plan cannot use a land that this start board already spent. The search may carry a
    // marked land variant into a nested apply after its drop; otherwise A models a virtual third Forest and
    // produces an unexecutable certificate (Elves gi5). A later land slot can still follow an extra-drop effect.
    const Player& ap = st.players[static_cast<std::size_t>(st.active_player_index)];
    if (plan.land_decided && !plan.land_to_play.empty() && plan.land_slot == 0
        && ap.lands_played_this_turn >= ap.LandDropsAvailable()) { return false; }
    const long long start = NowNs();
    ++t_plan_cert_depth;
    ++t_plan_cert.asks;
    bool ok = false;
    {
        RevealLogPause quiet;
        TurnSolver::Plan final = plan;
        // An undecided pre-combat drop is applied greedily before this plan's cast payments. The gate and
        // consider site price that landed board, so the final-plan certificate must use it too. Replaying
        // the certificate on this board is faithful: the land drop has already used this turn's drop, while
        // the live RealPayScope starts on the original board and observes the same drop before its first bill.
        GameState landed;
        const GameState* board = &st;
        if (pre_combat && !final.land_decided)
        {
            landed = TurnSolver::BoardWithPlanLandDrop(st, final);
            board = &landed;
        }
        LineQuery q = LineQueryFromPlan(*board, final, pre_combat);
        // Solve only the listed bills here; this verdict alone is not a proof of the
        // continuation. The strict whole apply and BOTH SAFE replays below must consume
        // exactly this script without drops. Any unseen continuation bill fails them.
        // Keeping the marker here refused even an empty child after its base prefix had
        // been repaired, so a resumed node scored casts the committed child could not pay.
        q.has_continuation = false;
        q.order = OrderPolicy::NearestPayable;
        q.site = "plan-cert";
        q.augment = true;
        q.augment_ext = false;
        q.want_cert = true;
        q.want_fail_step = false;
        IPaySolver* solver = Solver();
        const Verdict v = solver != nullptr ? SolveChecked(*solver, q) : Verdict{};
        static const int solve_trace_limit = EnvInt("MTG_MANA_SOLVER_PLAY_AUDIT_TRACE", 0);
        static thread_local int solve_traced = 0;
        if (solve_trace_limit > 0 && solve_traced++ < solve_trace_limit)
        {
            std::string names;
            for (const Action& a : final.actions) { names += a.card_name.str() + "|"; }
            std::fprintf(stderr, "[mana-plan-proof] T%d solve=%s why=%s bp=%d records=%zu [%s]\n",
                         st.turn_number, KindName(v.kind), v.unmodeled_reason.c_str(), final.bp_choice,
                         final.breakpoint_actions.size(), names.c_str());
        }
        const bool old_dropped = AuditOn()
            && CheckScript(st, final, pre_combat, {}, /*engine_payments=*/true).result == CertCheck::Dropped;
        if (old_dropped) { ++t_plan_cert.old_drop; }
        if (v.kind == Verdict::Payable && !v.cert.Empty())
        {
            ++t_plan_cert.payable;
            bool anchor = v.cert.order.empty() || v.cert.order.size() == q.steps.size();
            for (std::size_t i = 0; anchor && i < v.cert.order.size(); ++i)
            { anchor = v.cert.order[i] == static_cast<int>(i); }
            if (!anchor)
            {
                ++t_plan_cert.order;
            }
            const CertCheck replay = CheckCertificate(q, v.cert);
            if (replay.ok())
            {
                std::vector<int> entry_step;
                script = v.cert.script.empty() ? ScriptFromSteps(q, v.cert, &entry_step) : v.cert.script;
                // ScriptFromSteps' "step N" labels are for the oracle's strict replay. RealPayScope's SAFE hook
                // requires the actual bill string, so translate every derived payment entry before installing it.
                for (std::size_t i = 0; i < script.size() && i < entry_step.size(); ++i)
                { script[i].what = q.steps[static_cast<std::size_t>(entry_step[i])].pins.cost.ToString(); }
                std::string safe_why;
                ok = !script.empty() && CheckSafeScript(st, final, pre_combat, script, &safe_why);
                // Search records inline continuations; execution does not. Both must
                // consume this complete script before either is allowed to install it.
                // Otherwise the search can score the old payer's untapped attackers
                // while execution taps them to preserve the certificate's Treasures.
                if (ok)
                { ok = CheckSafeScript(st, final, pre_combat, script, &safe_why, true); }
                if (ok) { ++t_plan_cert.pass; if (old_dropped) { ++t_plan_cert.rescued; } }
                else
                {
                    ++t_plan_cert.failed;
                    static const int trace_n = EnvInt("MTG_MANA_SOLVER_PLAY_AUDIT_TRACE", 0);
                    static thread_local int traced = 0;
                    if (trace_n > 0 && traced++ < trace_n)
                    { std::fprintf(stderr, "[mana-plan-cert-safe-fail] gi=%d T%d why=%s\n",
                                   escstats::t_gi, st.turn_number, safe_why.c_str()); }
                }
            }
            else
            {
                ++t_plan_cert.failed;
                static const int trace_n = EnvInt("MTG_MANA_SOLVER_PLAY_AUDIT_TRACE", 0);
                static thread_local int traced = 0;
                if (trace_n > 0 && traced++ < trace_n)
                {
                    std::string acts;
                    for (const Action& a : final.actions)
                    { acts += (acts.empty() ? "" : ", ") + a.card_name.str(); }
                    std::fprintf(stderr, "[mana-plan-cert-fail] gi=%d T%d why=%s [%s]\n",
                                 escstats::t_gi, st.turn_number, replay.why.c_str(), acts.c_str());
                    GameState after;
                    (void)CheckCertificate(q, v.cert, &after);
                    std::string lands;
                    for (const Permanent& p : after.battlefield)
                    {
                        if (p.controller_index != after.active_player_index || !p.card.IsLand()) { continue; }
                        lands += " " + p.card.m_name.str() + "#" + std::to_string(p.card.m_number)
                               + (p.tapped ? "(T)" : "");
                    }
                    const Player& before_pl = st.players[static_cast<std::size_t>(st.active_player_index)];
                    const Player& after_pl = after.players[static_cast<std::size_t>(after.active_player_index)];
                    std::fprintf(stderr, "[mana-plan-cert-board] land=%s slot=%d drops=%d->%d lands:%s\n",
                                 final.land_to_play.c_str(), final.land_slot, before_pl.lands_played_this_turn,
                                 after_pl.lands_played_this_turn, lands.c_str());
                }
            }
        }
    }
    --t_plan_cert_depth;
    t_plan_cert.ns += NowNs() - start;
    return ok;
}

bool AddedPlanPaymentScript(const GameState& st, const TurnSolver::Plan& plan, bool pre_combat,
                            std::vector<manaoracle::PayOption>& script)
{
    script.clear();
    if (!PlanCertificateOn() || !AugmentOn() || !plan.mana_solver_added || plan.actions.empty()
        || manaoracle::t_hook != nullptr || t_depth > 0 || t_plan_cert_depth > 0 || shadow::InShadow()) { return false; }
    // Probe the ordinary whole apply before changing its payment. CheckScript isolates
    // observations and starts on a copy; the depth scope suppresses recursive certificates.
    const long long start = NowNs();
    ++t_plan_repair.probes;
    ++t_plan_cert_depth;
    bool complete = CheckScript(st, plan, pre_combat, {}, /*engine_payments=*/true).ok();
    // A RECORDED plan is complete only when the ordinary payer re-derives ITS records (fd NivMizzetCombo 1541369
    // T3, 2026-12-19). The probe above re-solves the breakpoint on the ordinary payer's board: Servant #1 took
    // both filtered {R} and left Sol Ring's {C}{C}, the re-solve found one Generator Servant, nothing dropped, and
    // the probe read "complete" -- while the committed records hold two Servants, the search paid that child
    // with the base plan's certificate (BpPrefixSnap::safe_payment), and the executor's record replay on the
    // ordinary payer failed the second. Execution replays the records, so they are part of what has to be paid.
    if (complete && !plan.breakpoint_actions.empty()) { complete = OrdinaryApplyKeepsRecords(st, plan, pre_combat); }
    --t_plan_cert_depth;
    t_plan_repair.ns += NowNs() - start;
    static const int probe_trace_limit = EnvInt("MTG_MANA_SOLVER_PLAY_AUDIT_TRACE", 0);
    static thread_local int probe_traced = 0;
    if (probe_trace_limit > 0 && probe_traced++ < probe_trace_limit)
    {
        std::string names;
        for (const Action& a : plan.actions) { names += a.card_name.str() + "|"; }
        std::fprintf(stderr, "[mana-plan-proof] T%d ordinary=%d bp=%d records=%zu [%s]\n",
                     st.turn_number, complete ? 1 : 0, plan.bp_choice, plan.breakpoint_actions.size(), names.c_str());
    }
    if (complete) { ++t_plan_repair.complete; return false; }
    if (PlanCertificateScript(st, plan, pre_combat, script)) { return true; }
    // THE SEARCH'S OWN PAIR (fd1048; EldraziDisplacerFlicker 1517114 T4). A search node certifies its plan BEFORE
    // that apply records the continuation: ApplyPlanDirect asks this helper with the node's bp_choice and NO
    // records, and the records it derives are attached to the committed phase only afterwards. The executor and
    // every replay then ask with the records attached, which PlanCertificateScript refuses for a selected child,
    // and the empty-child prefix below is a different apply (the trailing passes run where the child ran: EDF's
    // Emiel blinks bill {3} past its end). So a line the search paid with A's certificate executed on the old
    // payer, which tapped the Trace host for {G} where the certificate tapped it for {U}, and Cloud of Faeries was
    // never cast. Certify the record-free plan -- exactly the (board, plan) pair the search certified -- and install
    // it only when the recorded plan's complete apply consumes it (CompletePrefixScript: same records, no drops,
    // the strict replay and both SAFE modes). No order, rank or strategic choice changes.
    if (!plan.breakpoint_actions.empty()
        && std::none_of(plan.actions.begin(), plan.actions.end(), [](const Action& a)
           { return !a.breakpoint_casts.empty(); }))
    {
        TurnSolver::Plan searched = plan;
        searched.breakpoint_actions.clear();
        script.clear();
        const bool cert = PlanCertificateScript(st, searched, pre_combat, script);
        const bool whole = cert && CompletePrefixScript(st, plan, pre_combat, script);
        if (probe_trace_limit > 0 && probe_traced < probe_trace_limit)
        {
            std::fprintf(stderr, "[mana-plan-proof] T%d searched-pair cert=%d complete=%d bp=%d records=%zu entries=%zu\n",
                         st.turn_number, cert ? 1 : 0, whole ? 1 : 0, plan.bp_choice,
                         plan.breakpoint_actions.size(), whole ? script.size() : std::size_t{0});
        }
        if (whole) { return true; }
        script.clear();
    }
    // A recorded child may contain cards drawn after the repaired main prefix.
    // Re-solve that prefix with its child empty, then certify the actual whole
    // line using the ordinary suffix. No child rank or strategic choice changes.
    if (plan.breakpoint_actions.empty() || plan.bp_choice < 0
        || plan.bp_choice == TurnSolver::kBpEmptyChoice || plan.bp_all || !plan.bp_pre.empty()
        || std::any_of(plan.actions.begin(), plan.actions.end(), [](const Action& a)
           { return !a.breakpoint_casts.empty(); })) { return false; }
    TurnSolver::Plan prefix = plan;
    prefix.bp_choice = TurnSolver::kBpEmptyChoice;
    prefix.breakpoint_actions.clear();
    script.clear();
    if (!PlanCertificateScript(st, prefix, pre_combat, script)) { return false; }
    if (CompletePrefixScript(st, plan, pre_combat, script)) { return true; }
    script.clear();
    return false;
}

AugScope::AugScope()
{
    if (!AugmentGenerationOn()) { return; }
    active = true;
    saved = t_scope;
    t_scope = ++t_scope_next;
}
AugScope::~AugScope() { if (active) { t_scope = saved; } }

int AugmentWalkExtra(const GameState& st, const std::vector<Action>& acts, int credited_mana_bound)
{
    if (!AugmentGenerationOn() || manaoracle::t_gate_observe) { return 0; }
    const bool pre = st.phase != Phase::PostCombatMain;
    const std::uint64_t tag = t_scope == 0 ? 0 : (t_scope * 4 + (pre ? 1 : 0)) * 0x9E3779B97F4A7C15ULL;
    return ResourceAugmentWalkExtra(st, acts, pre, tag, credited_mana_bound);
}

bool WalkCheckOn()
{
    static const bool check = EnvOn("MTG_AUGMENT_WALK_CHECK");   // diagnostic, DEFAULT OFF
    return check && AugmentGenerationOn() && t_depth == 0
        && !shadow::InShadow() && !manaoracle::t_gate_observe;
}

bool WalkCheckRefusal(const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel)
{
    if (t_scope == 0) { return false; }
    const bool pre = st.phase != Phase::PostCombatMain;
    const std::uint64_t tag = (t_scope * 4 + (pre ? 1 : 0)) * 0x9E3779B97F4A7C15ULL;
    ++t_walk_check.asks;
    const bool refused = !ResourceAugmentMayPay(st, acts, sel, false, pre, tag);
    if (refused) { ++t_walk_check.refused; }
    return refused;
}

void WalkCheckPlan(const GameState& st, const TurnSolver::Plan& plan, bool pre_combat)
{
    ++t_walk_check.emitted;
    // The native gate emitting a plan is not a legal-payment proof. Preserve its
    // normal execution and isolate the probe's caches, work counters and logging.
    const long long start = NowNs();
    ++t_depth;
    const CertCheck proof = CheckScript(st, plan, pre_combat, {}, /*engine_payments=*/true);
    --t_depth;
    t_walk_check.ns += NowNs() - start;
    if (!proof.ok()) { return; }
    ++t_walk_check.complete;
    if (t_walk_check.complete <= 8)
    {
        std::string names;
        for (const Action& action : plan.actions) { names += action.card_name.str() + "|"; }
        std::fprintf(stderr, "[mana-walk-check] ENGINE-COMPLETES t%d pre=%d [%s]\n",
                     st.turn_number, pre_combat ? 1 : 0, names.c_str());
    }
}

void NoteWalkPrice(bool credited, long long visits)
{
    ++t_walk_price.probes;
    if (credited) { ++t_walk_price.credits; t_walk_price.visits += visits; }
}

std::size_t LandedBoardsHeld() { return t_landed.size(); }
void LandedBoardsRelease() { std::unordered_map<std::uint64_t, std::unique_ptr<GameState>>().swap(t_landed); }

void GameBegin()
{
    if (!On() && !AugmentOn() && !StatsOn()) { return; }
    for (Acc& a : t_acc) { a = Acc{}; }
    t_plan_cert = PlanCertAcc{};
    t_plan_repair = PlanRepairAcc{};
    t_policy_proof = PolicyProofAcc{};
    t_walk_check = WalkCheckAcc{};
    t_walk_price = WalkPriceAcc{};
    t_game0 = shadow::ThreadCpuNs();
    ResourceScaledRefusalClear();
    t_binds0 = budgetbind::t_binds; t_reads0 = budgetbind::t_reads;
    ResourceAugmentPrefilterStats(t_pf_asks0, t_pf_ref0, t_pf_rb0, t_pf_cb0);
    ResourceConditionalBillStats(t_bill0);
    ResourceLifeBudgetStats(t_life0);
    ResourceScaledStats(t_scaled0);
    ResourceOutletRetireStats(t_retire_fires0, t_retire_tries0, t_retire_ns0);
    ResourceAuraPriorityStats(t_priority_probes0, t_priority_hits0, t_priority_ns0, t_priority_complete0);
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
        line += " pfu=" + std::to_string(pfu) + " unscoped=" + std::to_string(uns) + " kcx=" + std::to_string(kcx);
        // srm= the scaled refusal memo: hits / checked hits / check mismatches / hit ns / stores / scope builds /
        // fragment builds (the last three are this thread's running totals)
        long long srh = 0, src = 0, srx = 0, srn = 0;
        for (const Acc& x : t_acc) { srh += x.sr_hits; src += x.sr_checked; srx += x.sr_mismatch; srn += x.sr_ns; }
        std::array<long long, 4> srs{};
        ResourceScaledRefusalStats(srs);
        line += " srm=" + std::to_string(srh) + "/" + std::to_string(src) + "/" + std::to_string(srx) + "/" + std::to_string(srn)
              + "/" + std::to_string(srs[1]) + "/" + std::to_string(srs[2]) + "/" + std::to_string(srs[3]);
        line += " pf=" + std::to_string(pa - t_pf_asks0) + "/" + std::to_string(pr - t_pf_ref0) + "/" + std::to_string(pb - t_pf_rb0)
              + "/" + std::to_string(pc - t_pf_cb0);
        line += " pc=" + std::to_string(t_plan_cert.asks) + "/" + std::to_string(t_plan_cert.payable) + "/"
              + std::to_string(t_plan_cert.pass) + "/" + std::to_string(t_plan_cert.order) + "/"
              + std::to_string(t_plan_cert.failed) + "/" + std::to_string(t_plan_cert.ns) + "/"
              + std::to_string(t_plan_cert.old_drop) + "/" + std::to_string(t_plan_cert.rescued);
        line += " repair=" + std::to_string(t_plan_repair.probes) + "/" + std::to_string(t_plan_repair.complete)
              + "/" + std::to_string(t_plan_repair.ns);
        line += " policy=" + std::to_string(t_policy_proof.asks) + "/" + std::to_string(t_policy_proof.pass)
              + "/" + std::to_string(t_policy_proof.ns);
        line += " policy_native=" + std::to_string(t_policy_proof.native_asks) + "/"
              + std::to_string(t_policy_proof.native_pass) + "/" + std::to_string(t_policy_proof.native_ns);
        line += " walk_price=" + std::to_string(t_walk_price.probes) + "/"
              + std::to_string(t_walk_price.credits) + "/" + std::to_string(t_walk_price.visits);
        std::array<long long, 6> bill;
        ResourceConditionalBillStats(bill);
        line += " bill=";
        for (std::size_t i = 0; i < bill.size(); ++i)
        { line += (i ? "/" : "") + std::to_string(bill[i] - t_bill0[i]); }
        std::array<long long, 6> life;
        ResourceLifeBudgetStats(life);
        line += " life=";
        for (std::size_t i = 0; i < life.size(); ++i)
        { line += (i ? "/" : "") + std::to_string(life[i] - t_life0[i]); }
        std::array<long long, 4> scaled;
        ResourceScaledStats(scaled);
        line += " scaled=";
        for (std::size_t i = 0; i < scaled.size(); ++i)
        { line += (i ? "/" : "") + std::to_string(scaled[i] - t_scaled0[i]); }
        long long rf = 0, rt = 0, rn = 0;
        ResourceOutletRetireStats(rf, rt, rn);
        line += " retire=" + std::to_string(rf - t_retire_fires0) + "/" + std::to_string(rt - t_retire_tries0)
              + "/" + std::to_string(rn - t_retire_ns0);
        long long complete = 0;
        ResourceAuraPriorityStats(rf, rt, rn, complete);
        line += " priority=" + std::to_string(rf - t_priority_probes0) + "/" + std::to_string(rt - t_priority_hits0)
              + "/" + std::to_string(rn - t_priority_ns0) + "/" + std::to_string(complete - t_priority_complete0);
        if (WalkCheckOn())
        {
            line += " walk_check=" + std::to_string(t_walk_check.asks) + "/" + std::to_string(t_walk_check.refused)
                  + "/" + std::to_string(t_walk_check.emitted) + "/" + std::to_string(t_walk_check.complete)
                  + "/" + std::to_string(t_walk_check.ns);
        }
    }
    std::lock_guard<std::mutex> lk(g_print_mu);
    std::fprintf(stderr, "%s\n", line.c_str());
}

}  // namespace play
}  // namespace manasolve
