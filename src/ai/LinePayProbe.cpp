// LINE-PAYER STEP-0 PROBE (MTG_LINEPAY_PROBE). See LinePayProbe.h. DIAGNOSTIC, DEFAULT OFF, count-only.
#include "LinePayProbe.h"
#include "TurnSolver.h"
#include "EscStats.h"
#include "EngineFlags.h"
#include "ManaOracle.h"
#include "ManaPayment.h"
#include "../cards/CardDatabase.h"
#include "../core/GameLogger.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"
#include "../core/WorkCounters.h"
#include <algorithm>
#include <array>
#include <functional>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <set>
#include <string>
#include <vector>

// ManaPayment.cpp: the offer ApplyEnginePreTap enforces (declared here, not in ManaPayment.h, so the probe does not
// rebuild every includer of that header).
HumanPreTapOffer EnginePreTapOfferFor(const GameState& state, const Permanent& p);
std::string ApplyEnginePreTapKnownOffer(GameState& state, const TurnSolver::PreTap& t, const HumanPreTapOffer& offer,
                                        int num);

namespace linepay
{
// One pinned payment: the cast at ordinal `ord` of the attempt (its `card`), paid as the backtracker found it -- the
// board it was chosen on (`pre`) and the board after it (`post`), both mana snapshots.
struct Pin
{
    int ord = -1, card = 0;
    GameState pre, post;
};
namespace { struct Frame; }
struct LiveState
{
    bool allow = false;   // this apply may restart
    bool bound = false;   // the attempt's body frame is bound
    int kind = 0;         // 0 an apply, 1 a payability walk, 2 a walk counting only, 3 a demand walk (LiveScope)
    Frame* parent = nullptr;        // kind 3: the apply's frame whose opener the demand walk follows
    bool demand_realised = false;   // kind 3: the backtracker realised the apply's line with the rest
    bool demand_done = false;       // kind 0: this apply already restarted (or counted) for a demand
    const GameState* entry = nullptr;   // kind 0: the apply's entry board (SetEntry)
    unsigned long long entry_epoch = 0; // kind 0: t_hidden_epoch at the entry
    std::vector<Pin> pins, next;
    int restarts = 0;
    std::size_t max_recs = 0;   // the most cast records an attempt made (the restart guard scales with it)
};
namespace
{
thread_local std::vector<LiveState*> t_live;
// ---- per-job counters ------------------------------------------------------------------------------------------
constexpr int kHist = 8;   // payer-call buckets: 0, 1, 2-4, 5-16, 17-64, 65-256, 257-1024, >1024
int Bucket(long long n)
{
    if (n <= 0) { return 0; }
    if (n == 1) { return 1; }
    if (n <= 4) { return 2; }
    if (n <= 16) { return 3; }
    if (n <= 64) { return 4; }
    if (n <= 256) { return 5; }
    if (n <= 1024) { return 6; }
    return 7;
}
struct Stats
{
    std::atomic<long long> applies{0}, frames_rec{0}, casts{0}, cast_unmodeled{0}, act_recs{0};
    // hook A
    std::atomic<long long> drops{0}, drops_unrec{0}, a_single{0}, a_after_drop{0}, a_unmodeled{0}, a_root_inf{0},
        a_realised{0}, a_exhausted{0}, a_capped{0}, a_error{0}, a_nodes{0}, a_us{0}, a_conflicts{0}, a_bound_prunes{0},
        a_realised_nodes{0}, a_realised_us{0}, a_max_us{0}, a_float_line{0}, a_float_pre{0}, a_enum_trunc{0},
        a_realised_float{0}, a_float_calls{0}, a_float_opts{0}, a_last_float{0}, a_pretaps{0}, a_root_restored{0};
    std::atomic<long long> a_hist_real[kHist]{}, a_hist_fail[kHist]{};
    // mana-only snapshots (MTG_LINEPAY_PROBE_SNAPCHECK): payer verdicts compared on the full and the stripped board
    std::atomic<long long> snap_checks{0}, snap_bad{0};
    std::atomic<long long> lines_logged{0};
    // live (MTG_LINE_PAYER): restarts = realised drops re-applied for real; stale = a pinned payment whose board no
    // longer matched on the re-apply (paid by the payer instead); guard = applies that hit the restart guard;
    // inelig = applies the backtracker could not restart (by reason); arrival = RestBound proofs by the arrival bound
    std::atomic<long long> live_rs_ret{0};   // restarts RETURNED through the status chain (LinePayProbe.h)
    std::atomic<long long> live_applies{0}, live_restarts{0}, live_stale{0}, live_guard{0}, live_pinned{0},
        live_inelig_ctx{0}, live_inelig_rollout{0}, live_inelig_bp{0}, live_inelig_short{0}, a_arrival{0},
        live_redrop{0};
    // NC soundness of a restart (step 1c): realised restarts whose attempt saw hidden information between the apply's
    // entry and the failing cast, by kind (HiddenKinds), and those the non-clairvoyant guard refused (native stands)
    std::atomic<long long> h_any{0}, h_draw{0}, h_look{0}, h_opp{0}, h_flip{0}, h_blocked{0};
    // walks (MTG_LINE_PAYER_WALKS; counted under job@walk): pass2 = failed walks re-run recorded; flip = a pass 2 that
    // paid after a restart (the walk's verdict changed to agree with the apply); would = count-only realisations
    std::atomic<long long> w_pass2{0}, w_flip{0}, w_would{0}, w_frames{0};
    // demand (MTG_LINE_PAYER_DEMAND; counted under the apply's ctx): walks = opener rests walked; strands = rests the
    // payer's payments strand; realised = strands the backtracker realises (restarts when live)
    std::atomic<long long> d_walks{0}, d_strands{0}, d_realised{0}, d_restarts{0};
    // haste (MTG_LINE_PAYER_HASTE; under the apply's ctx): strands = creature casts that found no tagged {C} an earlier
    // cast of the apply still saw; realised = strands the backtracker realised with the tag (restarts when live)
    std::atomic<long long> hs_strands{0}, hs_realised{0};
    // one-cast demand (MTG_LINE_PAYER_ONECAST; under the apply's ctx): checks = casts of an apply that cannot restart
    // with a known rest; nfail = the payer's own payment failed (nothing to do); strands = the rest's walk strands after
    // it; realised = the backtracker realised the line; applied = its payment applied; stale = board mismatch; us = time
    std::atomic<long long> oc_checks{0}, oc_nfail{0}, oc_strands{0}, oc_realised{0}, oc_applied{0}, oc_stale{0},
        oc_us{0};
};
std::mutex g_mu;
// PER-THREAD counters (step-1c perf): every apply, cast and payment bumps a counter, and the batch runs many games of
// one job at once, so one shared Stats per job@ctx made those increments contend for the same cache lines across all
// worker threads. Each thread now counts into its own Stats per key; the exit report sums them (MergedStats).
static_assert(sizeof(Stats) % sizeof(std::atomic<long long>) == 0, "Stats must be atomics only (MergedStats)");
std::map<std::string, std::vector<std::unique_ptr<Stats>>>& Table()
{
    // Leaked on purpose: the exit report (a namespace-scope static constructed before this) reads it.
    static auto* t = new std::map<std::string, std::vector<std::unique_ptr<Stats>>>();
    return *t;
}
// The sum of every thread's counters for one key (the two max_us fields: the max).
void MergedStats(const std::vector<std::unique_ptr<Stats>>& v, Stats& out)
{
    constexpr std::size_t n = sizeof(Stats) / sizeof(std::atomic<long long>);
    auto* o = reinterpret_cast<std::atomic<long long>*>(&out);
    const std::size_t i_a = static_cast<std::size_t>(&out.a_max_us - o);
    for (const auto& sp : v)
    {
        const auto* a = reinterpret_cast<const std::atomic<long long>*>(sp.get());
        for (std::size_t i = 0; i < n; ++i)
        {
            const long long x = a[i].load(std::memory_order_relaxed);
            if (i == i_a) { if (x > o[i].load(std::memory_order_relaxed)) { o[i].store(x, std::memory_order_relaxed); } }
            else { o[i].fetch_add(x, std::memory_order_relaxed); }
        }
    }
}
thread_local int t_cur_ctx = 0;   // the innermost frame's context (0 search, 1 trial, 2 real)
const char* CtxName(int c)
{ return c == 5 ? "demand" : c == 4 ? "walk" : c == 3 ? "oracle" : c == 2 ? "real" : c == 1 ? "trial" : "search"; }
Stats& S()
{
    // A per-context cache for the current job: the contexts alternate constantly (an apply's search frame, a walk's
    // pass 2, a demand walk), and each switch used to rebuild the "job@ctx" string and look it up in a map.
    constexpr int kCtxs = 8;
    thread_local std::string last;
    thread_local const char* last_ptr = nullptr;   // the fast path: the same job string object as last time
    thread_local Stats* cache[kCtxs] = {};
    const char* j = escstats::t_job != nullptr ? escstats::t_job : "-";
    if (j != last_ptr)
    {
        if (last_ptr == nullptr || last != j) { for (Stats*& c : cache) { c = nullptr; } last = j; }
        last_ptr = j;
    }
    const int c = t_cur_ctx;
    Stats** slot = (c >= 0 && c < kCtxs) ? &cache[c] : nullptr;
    if (slot != nullptr && *slot != nullptr) { return **slot; }
    // This thread's own Stats for the key (found by thread: the cache above holds only the current job's).
    thread_local std::map<std::string, Stats*> mine;
    const std::string key = std::string(j) + "@" + CtxName(c);
    Stats*& m = mine[key];
    if (m == nullptr)
    {
        std::lock_guard<std::mutex> lk(g_mu);
        auto& v = Table()[key];
        v.push_back(std::make_unique<Stats>());
        m = v.back().get();
    }
    if (slot != nullptr) { *slot = m; }
    return *m;
}
void MaxInto(std::atomic<long long>& a, long long v)
{
    long long cur = a.load(std::memory_order_relaxed);
    while (v > cur && !a.compare_exchange_weak(cur, v, std::memory_order_relaxed)) {}
}

std::FILE* Out()
{
    static std::FILE* f = []() -> std::FILE*
    {
        // Value-carrying path (not a switch): where the per-event lines go; unset -> none.
        const char* p = std::getenv("MTG_LINEPAY_PROBE_OUT");
        if (p == nullptr || *p == '\0') { return nullptr; }
        std::FILE* o = std::fopen(p, "a");
        if (o != nullptr) { std::setvbuf(o, nullptr, _IOFBF, 1 << 16); }
        return o;
    }();
    return f;
}
// The backtracker's TEXT (tap names, enumeration labels, "how" strings) feeds only the per-event lines (Out) and the
// probe's report; the live payer without either builds none of it (step-1c perf: string building was a measurable part
// of an exhausted backtrack's overhead). Play never reads it.
bool Verbose() { static const bool v = ProbeOn() || Out() != nullptr; return v; }
thread_local int t_node_cap_force = 0;   // test seam (NodeCapForceForTest): > 0 pins the node cap on this thread
int NodeCap()
{
    if (t_node_cap_force > 0) { return t_node_cap_force; }
    static const int v = []
    {
        const char* e = std::getenv("MTG_LINEPAY_PROBE_NODES");   // value-carrying: payer calls per backtrack
        const int n = (e != nullptr && *e != '\0') ? std::atoi(e) : 0;
        return n > 0 ? n : 3000;
    }();
    return v;
}

struct Report
{
    ~Report()
    {
        std::lock_guard<std::mutex> lk(g_mu);
        for (const auto& [job, sv] : Table())
        {
            Stats merged;
            MergedStats(sv, merged);
            const Stats& s = merged;
            std::fprintf(stderr,
                "[linepay-live] job=%s live_applies=%lld restarts=%lld redrop=%lld pinned=%lld stale=%lld guard=%lld"
                " inelig_ctx=%lld inelig_rollout=%lld inelig_bp=%lld inelig_short=%lld drops=%lld single=%lld"
                " root_inf=%lld arrival=%lld realised=%lld exhausted=%lld capped=%lld unmod=%lld nodes=%lld us=%lld"
                " max_us=%lld enum_trunc=%lld w_pass2=%lld w_frames=%lld w_flip=%lld w_would=%lld"
                " d_walks=%lld d_strands=%lld d_realised=%lld d_restarts=%lld"
                " h_any=%lld h_draw=%lld h_look=%lld h_opp=%lld h_flip=%lld h_blocked=%lld hs_strands=%lld"
                " hs_realised=%lld oc_checks=%lld oc_nfail=%lld oc_strands=%lld oc_realised=%lld oc_applied=%lld"
                " oc_stale=%lld oc_us=%lld rs_ret=%lld\n",
                job.c_str(), s.live_applies.load(), s.live_restarts.load(), s.live_redrop.load(), s.live_pinned.load(),
                s.live_stale.load(), s.live_guard.load(), s.live_inelig_ctx.load(), s.live_inelig_rollout.load(),
                s.live_inelig_bp.load(), s.live_inelig_short.load(), s.drops.load(), s.a_single.load(),
                s.a_root_inf.load(), s.a_arrival.load(), s.a_realised.load(), s.a_exhausted.load(), s.a_capped.load(),
                s.a_unmodeled.load(), s.a_nodes.load(), s.a_us.load(), s.a_max_us.load(), s.a_enum_trunc.load(),
                s.w_pass2.load(), s.w_frames.load(), s.w_flip.load(), s.w_would.load(),
                s.d_walks.load(), s.d_strands.load(), s.d_realised.load(), s.d_restarts.load(),
                s.h_any.load(), s.h_draw.load(), s.h_look.load(), s.h_opp.load(), s.h_flip.load(), s.h_blocked.load(),
                s.hs_strands.load(), s.hs_realised.load(), s.oc_checks.load(), s.oc_nfail.load(),
                s.oc_strands.load(), s.oc_realised.load(), s.oc_applied.load(), s.oc_stale.load(), s.oc_us.load(),
                s.live_rs_ret.load());
            if (!ProbeOn()) { continue; }
            auto h = [](const std::atomic<long long>* a)
            {
                std::string o;
                for (int i = 0; i < kHist; ++i) { o += (i ? "/" : "") + std::to_string(a[i].load()); }
                return o;
            };
            std::fprintf(stderr,
                "[linepay] job=%s applies=%lld frames_rec=%lld casts=%lld cast_unmod=%lld snap_checks=%lld snap_bad=%lld"
                " | A drops=%lld unrec=%lld single=%lld after_drop=%lld unmod=%lld root_inf=%lld realised=%lld"
                " exhausted=%lld capped=%lld err=%lld nodes=%lld us=%lld max_us=%lld conflicts=%lld bound_prunes=%lld"
                " real_nodes=%lld real_us=%lld float_line=%lld float_pre=%lld enum_trunc=%lld realised_float=%lld"
                " float_calls=%lld float_opts=%lld last_float=%lld pretaps=%lld root_restored=%lld"
                " hist_real=%s hist_fail=%s\n",
                job.c_str(), s.applies.load(), s.frames_rec.load(), s.casts.load(), s.cast_unmodeled.load(),
                s.snap_checks.load(), s.snap_bad.load(),
                s.drops.load(), s.drops_unrec.load(), s.a_single.load(), s.a_after_drop.load(), s.a_unmodeled.load(),
                s.a_root_inf.load(), s.a_realised.load(), s.a_exhausted.load(), s.a_capped.load(), s.a_error.load(),
                s.a_nodes.load(), s.a_us.load(), s.a_max_us.load(), s.a_conflicts.load(), s.a_bound_prunes.load(),
                s.a_realised_nodes.load(), s.a_realised_us.load(), s.a_float_line.load(), s.a_float_pre.load(),
                s.a_enum_trunc.load(), s.a_realised_float.load(), s.a_float_calls.load(), s.a_float_opts.load(),
                s.a_last_float.load(), s.a_pretaps.load(), s.a_root_restored.load(),
                h(s.a_hist_real).c_str(), h(s.a_hist_fail).c_str());
        }
        if (Out() != nullptr) { std::fflush(Out()); }
    }
} g_report;

// ---- frames and records ----------------------------------------------------------------------------------------
struct Rec
{
    GameState pre, post;                  // mana snapshots (SnapCopy): the libraries left out
    std::unique_ptr<GameState> pre_full;  // MTG_LINEPAY_PROBE_SNAPCHECK only: the full board before the payment
    ManaCost bill;
    bool for_creature = false;
    Card spell;
    int sac_victim = 0;
    bool done = false, ok = false;
    std::string name;
    std::string unmodeled;
    int x = -1;   // the cast's chosen X (an X spell only; the oracle cross-check pairs plans on it)
    bool after_hidden = false;   // NC guard only: hidden information was revealed between the apply's entry and this cast
    bool haste_strand = false;   // MTG_LINE_PAYER_HASTE: a creature cast that could take a tagged {C} and found none
    int haste_pre = 0;           // HasteFloatUnits of the board before the payment (CastPost's haste strand test)
    // THE VIEWER'S STATED REST (src/ai/HumanStatedRest.h; TurnSolver.cpp LinePayStatedSteps): an item whose cost taps
    // a permanent of ours -- an activation's {T}, an attack -- names it here. Its payment requires that permanent present
    // and untapped, taps it (unless `tap_keep`: a vigilant attacker), then pays the bill (Pay). 0 for every cast.
    int tap_first = 0;
    bool tap_keep = false;
    // AN ACTIVATION'S PAYMENT (LinePayProbe.h ActsOn): `spell` is the ability's source card, and the payment's ability
    // context as the dispatcher published it (the bodies it may not eat, the creature-ability scope and its source) is
    // re-published around every re-payment (Pay), so an alternative obeys what the native payment obeyed.
    bool act = false;
    int act_spare[2] = { 0, 0 };
    bool act_creature = false;
    bool act_has_src = false;
    Card act_src;
    ManaCost act_cur, act_paid;   // the pass's pending-activation hold state (ManaPayment.h ActLinePayScope)
    // POISONED-FRAME SNAPSHOT SKIP (Frame::poisoned): `pre` / `post` were NOT taken -- they hold whatever an earlier use
    // of this warm record left. Nothing reads them (SnapSkipOk lists why).
    bool snapless = false;
    // AN ETB-UNTAP CAST'S TAP-AHEAD (LinePayProbe.h TapAheadPre): the board before and after the cast site's tap-ahead
    // and its inputs. `pre` is the board after it (the payment's board), as for every record.
    bool ta = false;
    GameState ta_pre, ta_post;
    int ta_count = 0, ta_mask = 0;
    ManaCost ta_pending, ta_line;
    // MTG_LINE_PAYER_MEMO: the memo's interned id of `pre` / `post`, valid while the stamp equals the store's generation
    // (memo::t_gen); set by the memo, cleared whenever the snapshot is (re)written.
    mutable std::uint64_t mg_pre = 0, mg_post = 0;
    mutable std::uint32_t mi_pre = 0, mi_post = 0;
    // Everything but the two snapshots (whose buffers a reused record keeps warm: SnapCopy copy-assigns into them, and
    // `post` is read only for a record that paid, which assigns it).
    void Reset()
    {
        pre_full.reset(); bill = ManaCost{}; for_creature = false; spell = Card{}; sac_victim = 0;
        done = ok = false; name.clear(); unmodeled.clear(); x = -1; after_hidden = false;
        haste_strand = false; haste_pre = 0; snapless = false; mg_pre = mg_post = 0; ta = false;
        tap_first = 0; tap_keep = false;
        act = false; act_spare[0] = act_spare[1] = 0; act_creature = false; act_has_src = false;
        act_cur = ManaCost{}; act_paid = ManaCost{};
    }
};
// A frame's records: stable addresses (each record its own allocation), REUSED across applies -- the frames come from a
// per-thread pool (FramePool), so a recorded cast copy-assigns into a record whose snapshots already hold a board's
// buffers instead of allocating two fresh boards per cast (the live payer's fixed cost: step-1c, "overhead").
struct RecList
{
    std::vector<std::unique_ptr<Rec>> v;
    std::size_t n = 0;
    template <class P, class R> struct It
    {
        P p;
        R& operator*() const { return **p; }
        R* operator->() const { return p->get(); }
        It& operator++() { ++p; return *this; }
        bool operator!=(const It& o) const { return p != o.p; }
    };
    using I = It<std::unique_ptr<Rec>*, Rec>;
    using CI = It<const std::unique_ptr<Rec>*, const Rec>;
    I begin() { return I{ v.data() }; }
    I end() { return I{ v.data() + n }; }
    CI begin() const { return CI{ v.data() }; }
    CI end() const { return CI{ v.data() + n }; }
    std::size_t size() const { return n; }
    bool empty() const { return n == 0; }
    Rec& back() { return *v[n - 1]; }
    const Rec& back() const { return *v[n - 1]; }
    Rec& operator[](std::size_t i) { return *v[i]; }
    const Rec& operator[](std::size_t i) const { return *v[i]; }
    Rec& emplace_back()
    {
        if (n == v.size()) { v.push_back(std::make_unique<Rec>()); }
        Rec& r = *v[n++];
        r.Reset();
        return r;
    }
    void clear() { n = 0; }
};
struct Frame
{
    const GameState* s = nullptr;
    bool pre_combat = false;
    RecList recs;   // stable addresses
    bool pending = false;
    int uncaught = 0;
    int soft_unwind = 0;   // t_restart_unwinding at construction (the status-path twin of `uncaught`)
    int ctx = 0, saved_ctx = 0;
    LiveState* live = nullptr;   // MTG_LINE_PAYER: the attempt context this frame's apply restarts through
    // Live only (no probe), the apply not restartable: the frame keeps its place on the stack (so a nested apply on the
    // same board can never record into the enclosing frame) but records nothing -- the recording is most of the live
    // overhead, and the beyond-horizon rollouts are most of the applies.
    bool disabled = false;
    bool restart = false;        // HookA realised the drop live: CastPost throws Restart
    // A cast of this frame PAID with a record the backtracker does not model (Rec::unmodeled): every later line of the
    // frame holds it, so HookA answers "unmodeled" for each before it reads a snapshot (SnapSkipOk).
    bool poisoned = false;
    const void* plan = nullptr;  // FrameScope's plan (diagnostic: InnermostFramePlan)
};
thread_local std::vector<std::unique_ptr<Frame>> t_frames;
// Frames handed back by FrameScope / WalkFrame, records and all, for the next apply on this thread (see RecList).
thread_local std::vector<std::unique_ptr<Frame>> t_frame_pool;
std::unique_ptr<Frame> TakeFrame()
{
    if (t_frame_pool.empty()) { return std::make_unique<Frame>(); }
    std::unique_ptr<Frame> f = std::move(t_frame_pool.back());
    t_frame_pool.pop_back();
    f->s = nullptr; f->pre_combat = false; f->recs.clear(); f->pending = false; f->uncaught = 0; f->soft_unwind = 0; f->ctx = 0;
    f->saved_ctx = 0; f->live = nullptr; f->disabled = false; f->restart = false; f->plan = nullptr;
    f->poisoned = false;
    return f;
}
void GiveFrame(std::unique_ptr<Frame> f) { if (t_frame_pool.size() < 64) { t_frame_pool.push_back(std::move(f)); } }
thread_local int t_busy = 0;

// The scope every probe computation runs under: the observer isolation (caches, epoch, work counters swapped back),
// the reveal logger paused, the line-keep rung suppressed, and nothing recorded.
struct ProbeScope
{
    RevealLogPause quiet;
    TurnSolver::ObserverIsolationScope iso;
    ProbeScope() { ++t_busy; ++t_suppress_lrk; }
    ~ProbeScope() { --t_busy; --t_suppress_lrk; }
    ProbeScope(const ProbeScope&) = delete;
    ProbeScope& operator=(const ProbeScope&) = delete;
};

// The live backtracker's scope: the reveal logger paused, the line-keep rung suppressed (as in the enumeration the probe
// measured), nothing recorded -- and NO observer isolation: its payer calls are real work of this search and are
// counted (workctr::kPay) like the payer's other work.
struct LiveCalcScope
{
    RevealLogPause quiet;
    LiveCalcScope() { ++t_busy; ++t_suppress_lrk; }
    ~LiveCalcScope() { --t_busy; --t_suppress_lrk; }
    LiveCalcScope(const LiveCalcScope&) = delete;
    LiveCalcScope& operator=(const LiveCalcScope&) = delete;
};

// ---- mana snapshots -----------------------------------------------------------------------------------------------
// The board a payment is recorded on: the whole GameState but the three LIBRARIES (ours, the opponent's, a second
// opponent's), which are most of a copy's bytes and which no payment reads. Step 0 copied the whole state before and
// after every cast payment (~13% of the probe's CPU). Taken by swapping the libraries out of the live state for the
// copy and back (the live state is the applier's own board, on this thread; its libraries come back byte for byte:
// buffers, drawn prefix, seal). MTG_LINEPAY_PROBE_FULLSNAP=1 copies everything (diagnostic);
// MTG_LINEPAY_PROBE_SNAPCHECK=1 also keeps the full board and checks that the payer pays the stripped board exactly
// as the full one (snap_checks / snap_bad; expected 0 bad).
bool FullSnapOn() { static const bool v = EnvOn("MTG_LINEPAY_PROBE_FULLSNAP"); return v; }    // DIAGNOSTIC, default off
bool SnapCheckOn() { static const bool v = EnvOn("MTG_LINEPAY_PROBE_SNAPCHECK"); return v; }  // DIAGNOSTIC, default off
void SnapCopy(const GameState& s, GameState& out)
{
    if (FullSnapOn()) { out = s; return; }
    GameState& m = const_cast<GameState&>(s);   // the applier's own (non-const) board; restored before returning
    Library l0, l1, l2;
    std::swap(m.players[0].library, l0);
    std::swap(m.players[1].library, l1);
    std::swap(m.opponent2_library, l2);
    struct Back
    {
        GameState& m; Library& a; Library& b; Library& c;
        ~Back() { std::swap(m.players[0].library, a); std::swap(m.players[1].library, b); std::swap(m.opponent2_library, c); }
    } back{ m, l0, l1, l2 };
    out = s;
}

// POISONED-FRAME SNAPSHOT SKIP (2026-12-25, line-payer CPU round 3, logs/line-payer/cpu3-report.md; exact: no payer
// call, counter or decision moves). Once a cast of a frame PAID with a record the backtracker does not model
// (Rec::unmodeled: an untap ritual's tap-ahead, a power doubler), every later drop's line on that frame -- and every line
// a demand walk composes with it -- holds that record, and HookA answers "unmodeled" from its tag before it reads a
// snapshot. So a record made after it needs no pre / post snapshot. The other readers of a record's snapshots, and why
// none reads one here:
//   * HookA's float stats (probe output only: computed under ProbeOn() || Out()), its Log (Out()),
//     the verdict memo and the rest bound (past UnmodeledIn), UnmodeledIn's duplicate-number scan (after its tag scan);
//   * CastPost's haste strand test (reads Rec::haste_pre, taken off the live board for every record);
//   * PinPay's board check (an attempt with pins: the skip is off there);
//   * the snapshot check (MTG_LINEPAY_PROBE_SNAPCHECK: the skip is off).
bool SnapSkipOk(const Frame& f)
{
    if (ProbeOn() || Out() != nullptr || SnapCheckOn() || f.live == nullptr || !f.live->pins.empty()) { return false; }
    if (f.poisoned) { return true; }
    return f.live->kind == 3 && f.live->parent != nullptr && f.live->parent->poisoned;
}

// ---- board helpers ---------------------------------------------------------------------------------------------
int Find(const GameState& s, int num)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    { if (s.battlefield[i].card.m_number == num) { return static_cast<int>(i); } }
    return -1;
}
// Every number the payer can touch or record is unambiguous on `s`: the active player's permanents hold pairwise
// distinct numbers, and no other player's permanent holds one of them. Other players' permanents may share numbers
// among THEMSELVES (a legacy reference's passive opponent lands all carry number 0). That is sound because the payer
// never looks an opponent's permanent up by number:
//   * a payment taps, sacrifices or counts only the paying player's permanents (TapForCostDirect, a pre-tap: by number
//     AND controller, ApplyPreTapImpl; a stated-rest tap: TapFirst), and the payer pays only for the active player;
//   * every number the payer records or looks up (TappedBy, Key / CKey, ClassOfInto, FirstOfClass, Rec::tap_first, a
//     pin, the stated rest's items) comes from an active player's permanent, and Find of such a number reaches that
//     permanent, since no other permanent holds it (the check below);
//   * Transfer carries only the active player's permanents and takes every other permanent from the native world as is,
//     and ApplyDelta moves only the active player's permanents (a duplicate opponent number is in both `pre` and `post`,
//     so it is never re-added);
//   * SnapHash is a bucket hash (operator== decides): equal opponent numbers only make two boards share a bucket.
bool NumbersUnique(const GameState& s)
{
    thread_local std::vector<int> v;   // warm (nothing below re-enters)
    v.clear();
    const int act = s.active_player_index;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == act) { v.push_back(p.card.m_number); } }
    std::sort(v.begin(), v.end());
    if (std::adjacent_find(v.begin(), v.end()) != v.end()) { return false; }
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index != act && std::binary_search(v.begin(), v.end(), p.card.m_number)) { return false; } }
    return true;
}
// The active player's permanents a payment spent: untapped in `pre`, tapped or gone in `post`.
std::vector<int> TappedBy(const GameState& pre, const GameState& post)
{
    std::vector<int> out;
    for (const Permanent& p : pre.battlefield)
    {
        if (p.controller_index != pre.active_player_index || p.tapped) { continue; }
        const int j = Find(post, p.card.m_number);
        if (j < 0 || post.battlefield[j].tapped) { out.push_back(p.card.m_number); }
    }
    return out;
}
std::string TapNames(const GameState& pre, const GameState& post)
{
    std::string o;
    for (int n : TappedBy(pre, post))
    {
        const int i = Find(pre, n);
        if (!o.empty()) { o += ","; }
        o += pre.battlefield[i].card.m_name.str() + "#" + std::to_string(n);
        if (Find(post, n) < 0) { o += "(gone)"; }
    }
    return o;
}
void PoolInts(const ManaPool& p, int* v)
{
    v[0] = p.white; v[1] = p.blue; v[2] = p.black; v[3] = p.red; v[4] = p.green; v[5] = p.colorless; v[6] = p.wild;
    v[7] = p.wild_c; v[8] = p.wild_phantom; v[9] = p.wild_conv; v[10] = p.snow_units;
}
// out = base + a - b, field by field; false when a field would go negative.
bool PoolShift(ManaPool& out, const ManaPool& base, const ManaPool& a, const ManaPool& b)
{
    int x[11], y[11], z[11];
    PoolInts(base, x); PoolInts(a, y); PoolInts(b, z);
    int r[11];
    for (int i = 0; i < 11; ++i) { r[i] = x[i] + y[i] - z[i]; if (r[i] < 0) { return false; } }
    out.white = r[0]; out.blue = r[1]; out.black = r[2]; out.red = r[3]; out.green = r[4]; out.colorless = r[5];
    out.wild = r[6]; out.wild_c = r[7]; out.wild_phantom = r[8]; out.wild_conv = r[9]; out.snow_units = r[10];
    return true;
}
// The first Depletion counter entry's count (Remote Farm, Peat Bog), -1 when there is none -- the same field the
// payer's own pay snapshot (ManaPayment.cpp SnapPayFields) treats as a payment field.
int Depl(const Permanent& p)
{
    for (const Counter& c : p.counters) { if (c.type == Counter::Type::Depletion) { return c.count; } }
    return -1;
}
void SetDepl(Permanent& p, int v)
{
    for (Counter& c : p.counters) { if (c.type == Counter::Type::Depletion) { c.count = v; return; } }
}
// The mana-relevant board: the active player's permanents (number, tapped, storage, charge, depletion), the floats,
// life, energy.
std::vector<int> Key(const GameState& s)
{
    std::vector<int> k;
    k.reserve(s.battlefield.size() * 3 + 40);
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index) { continue; }
        k.push_back(p.card.m_number); k.push_back(p.tapped ? 1 : 0); k.push_back(p.storage_counters);
        k.push_back(p.charge_counters); k.push_back(Depl(p));
    }
    k.push_back(-1);
    int v[11];
    for (const ManaPool* p : { &s.floating_mana, &s.floating_creature_mana, &s.floating_bigspell_mana })
    { PoolInts(*p, v); k.insert(k.end(), v, v + 11); }
    k.push_back(s.floating_haste_c);
    k.push_back(s.players[s.active_player_index].life);
    k.push_back(s.players[s.active_player_index].energy_counters);
    return k;
}

enum class Tx { Ok, Conflict, Unmodeled };
// THE DELTA MODEL. The alternative world before the next cast = the native world before it (n_next), with the
// difference this payment made (a_post against the native n_post) carried over: tapped flags, storage counters, the
// permanents a payment spent, the floats, life and energy. Everything a resolution or another action did between the
// two casts is taken from the native world as is -- the probe's one approximation (no effect reads which sources paid).
// Conflict: an action between tapped a source the alternative had already tapped, or spent float it did not leave.
// restore_removed (the summed bound's carry only): a permanent of ours the alternative still holds that left between the
// two casts (Natural Order's sacrifice) is put back, so the carried board over-admits -- a relaxation, never a refusal of
// a line payable in the given order. `restored` counts them.
// The battlefield's card numbers in index order (a contiguous copy: Find's scans over a board's Permanents stride
// several cache lines per entry), and the first index holding `num` (Find's answer), -1 when none.
void NumsOf(const GameState& s, std::vector<int>& v)
{
    v.clear();
    for (const Permanent& p : s.battlefield) { v.push_back(p.card.m_number); }
}
int FindNum(const std::vector<int>& v, int num)
{
    for (std::size_t i = 0; i < v.size(); ++i) { if (v[i] == num) { return static_cast<int>(i); } }
    return -1;
}
Tx Transfer(const GameState& a_post, const GameState& n_post, const GameState& n_next, GameState& out, std::string* why,
            bool restore_removed = false, int* restored = nullptr)
{
    out = n_next;
    const int act = n_next.active_player_index;
    thread_local std::vector<int> nn_post, na_post, nn_next, n_out;
    NumsOf(n_post, nn_post);
    NumsOf(a_post, na_post);
    thread_local std::vector<int> erase_idx;
    erase_idx.clear();
    for (std::size_t i = 0; i < out.battlefield.size(); ++i)
    {
        Permanent& r = out.battlefield[i];
        if (r.controller_index != act) { continue; }   // a payment never touches another player's permanent: native's
        const int ni = FindNum(nn_post, r.card.m_number);
        if (ni < 0) { continue; }   // entered between: as in the native world
        const Permanent& n = n_post.battlefield[ni];
        const int ai = FindNum(na_post, r.card.m_number);
        if (ai < 0) { erase_idx.push_back(static_cast<int>(i)); continue; }   // the alternative spent it
        const Permanent& a = a_post.battlefield[ai];
        Permanent a2 = a;
        a2.tapped = n.tapped; a2.storage_counters = n.storage_counters; a2.mana_flex = n.mana_flex;
        a2.mana_tap_mark = n.mana_tap_mark; a2.pay_sac_eaten = n.pay_sac_eaten;
        a2.mana_tap_life_loss = n.mana_tap_life_loss; a2.charge_counters = n.charge_counters;
        const int a_dep = Depl(a), n_dep = Depl(n);
        if ((a_dep < 0) == (n_dep < 0)) { SetDepl(a2, n_dep); }   // the payer's payment fields (SnapPayFields)
        if (!(a2 == n))
        {
            if (why != nullptr) { *why = "perm-field:" + a.card.m_name.str(); }
            return Tx::Unmodeled;
        }
        if (n.tapped != r.tapped)
        {
            if (r.tapped && a.tapped) { return Tx::Conflict; }   // tapped between, already tapped by the alternative
        }
        else { r.tapped = a.tapped; }
        r.storage_counters += a.storage_counters - n.storage_counters;
        if (r.storage_counters < 0) { return Tx::Conflict; }
        r.charge_counters += a.charge_counters - n.charge_counters;
        if (r.charge_counters < 0) { return Tx::Conflict; }
        if (a_dep != n_dep)
        {
            const int r_dep = Depl(r);
            if (r_dep < 0 || r_dep + a_dep - n_dep < 0) { return Tx::Conflict; }
            SetDepl(r, r_dep + a_dep - n_dep);
        }
    }
    for (auto it = erase_idx.rbegin(); it != erase_idx.rend(); ++it) { out.battlefield.erase(out.battlefield.begin() + *it); }
    NumsOf(out, n_out);
    NumsOf(n_next, nn_next);
    for (const Permanent& a : a_post.battlefield)
    {
        // n_out tracks `out` (the pushes below append to both)
        if (FindNum(n_out, a.card.m_number) >= 0 || FindNum(nn_next, a.card.m_number) >= 0) { continue; }   // native's object stands
        if (FindNum(nn_post, a.card.m_number) < 0) { out.battlefield.push_back(a); n_out.push_back(a.card.m_number); continue; }   // native spent it, alt kept it
        if (restore_removed && a.controller_index == act)
        {
            out.battlefield.push_back(a);   // left between the casts (a sacrifice): back on the bound's board
            n_out.push_back(a.card.m_number);
            if (restored != nullptr) { ++*restored; }
        }
    }
    if (!PoolShift(out.floating_mana, n_next.floating_mana, a_post.floating_mana, n_post.floating_mana)
        || !PoolShift(out.floating_creature_mana, n_next.floating_creature_mana, a_post.floating_creature_mana,
                      n_post.floating_creature_mana)
        || !PoolShift(out.floating_bigspell_mana, n_next.floating_bigspell_mana, a_post.floating_bigspell_mana,
                      n_post.floating_bigspell_mana))
    { return Tx::Conflict; }
    out.floating_haste_c = n_next.floating_haste_c + a_post.floating_haste_c - n_post.floating_haste_c;
    if (out.floating_haste_c < 0) { return Tx::Conflict; }
    out.players[act].life += a_post.players[act].life - n_post.players[act].life;
    out.players[act].energy_counters += a_post.players[act].energy_counters - n_post.players[act].energy_counters;
    if (out.players[act].energy_counters < 0) { return Tx::Conflict; }
    return Tx::Ok;
}

// The board an alternative payment `a_post` of record `r` (whose native payment is r.post) leaves for the next record
// `nx`'s payment. A record with a tap-ahead (Rec::ta) is carried to the tap-ahead's entry, the cast site's SAME tap-ahead
// is run there (it reads the board, so it may tap other lands than native's did), and the result is carried on to the
// payment's board: native's tap-ahead is never transplanted onto a board it does not fit.
Tx CarryTo(const GameState& a_post, const Rec& r, const Rec& nx, GameState& out, std::string* why);
// ---- the line backtracker --------------------------------------------------------------------------------------
// WARM SCRATCH BOARDS (step-1c perf). The backtracker copies a mana snapshot for every payment it tries (the payer
// mutates its board), and every fresh GameState allocates each of its containers. A Scratch leases a board from a
// per-thread LIFO pool whose buffers stay allocated across leases, so a copy-ASSIGN into it reuses them. Leases are
// scoped (RAII, strictly nested), and a leased board's contents are whatever the last user left: always assign first.
thread_local std::vector<std::unique_ptr<GameState>> t_scratch;
thread_local std::size_t t_scratch_top = 0;
struct Scratch
{
    GameState* g;
    Scratch()
    {
        if (t_scratch_top == t_scratch.size()) { t_scratch.push_back(std::make_unique<GameState>()); }
        g = t_scratch[t_scratch_top++].get();
    }
    ~Scratch() { --t_scratch_top; }
    GameState& operator*() const { return *g; }
    GameState* operator->() const { return g; }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
};
Tx CarryTo(const GameState& a_post, const Rec& r, const Rec& nx, GameState& out, std::string* why)
{
    if (!nx.ta) { return Transfer(a_post, r.post, nx.pre, out, why); }
    Scratch b;
    const Tx tx = Transfer(a_post, r.post, nx.ta_pre, *b, why);
    if (tx != Tx::Ok) { return tx; }
    try
    {
        EtbUntapTapAheadIntoFloat(*b, b->active_player_index, nx.ta_count, nx.ta_mask, &nx.ta_pending, &nx.ta_line);
    }
    catch (...) { if (why != nullptr) { *why = "tap-ahead-throw"; } return Tx::Unmodeled; }
    return Transfer(*b, nx.ta_post, nx.pre, out, why);
}

struct Run
{
    int calls = 0, cap = 3000, conflicts = 0, unmod = 0, bound_prunes = 0, memo_hits = 0, float_calls = 0,
        float_opts = 0, pretaps = 0, restored = 0, gen_dominated = 0, gen_prof_dups = 0;
    bool capped = false, error = false, enum_trunc = false, last_float = false;
    std::string unmod_why;
    std::vector<std::string> alt_taps;   // the realised path's taps, per line step
    std::vector<int> choice;             // the realised path's option index, per line step
    std::vector<int> stage;              // the realised path's enumeration stage per step (0 payer/hold-out, 1 float)
    std::vector<std::string> how;        // the realised path's float move per step ("" = none)
    std::vector<int> final_key;          // the realised path's board after the last cast (Key)
    std::set<std::pair<std::size_t, std::vector<int>>> dead;   // (step, board) proven to fail
    // the realised path's boards per line step: the board the step's payment was chosen on and the board after it
    // (the live backtracker re-applies these payments for real; LinePayProbe.h, MTG_LINE_PAYER)
    std::vector<GameState> path_pre, path_post;
    bool split_refused = false;   // GrowingLandShort refused the line and the verify mode walks it anyway
    int arrival_proofs = 0;   // RestBound refusals by the arrival-aware tightening (not the summed bill)
    std::size_t fixed = 0;    // NC guard: the line's first `fixed` steps keep their recorded (native) payment
    // MTG_LINE_PAYER_HASTE: the line's last cast is a haste strand. Its demand is "take one tagged {C}
    // (TakeHasteFloatForCreatureSpell), then pay the rest": `haste_rec` is that cast with the rest as its bill.
    const Rec* haste_rec = nullptr;
    bool dead_skip = false;   // MTG_LINE_PAYER_MEMO: skip the rest bound on a (step, board) already proven dead
    int dead_skips = 0;
    long long pays = 0;    // workctr::kPay counted by the walk's own payer calls
    bool nested = false;   // one of them made a payer call of its own (RootPay, memo::PlainWork)
};
// The walk's payer call.
bool PayCounted(Run& R, GameState& s, const ManaCost& c, bool fc)
{
    const long long n0 = workctr::t_n[workctr::kPay];
    const bool ok = TapForCostDirect(s, c, fc);
    const long long d = workctr::t_n[workctr::kPay] - n0;
    R.pays += d;
    R.nested = R.nested || d > 1;
    return ok;
}

// A stated-rest item's own tap (Rec::tap_first), before its bill: false when the permanent is gone or tapped.
bool TapFirst(GameState& s, int num, bool keep)
{
    for (Permanent& p : s.battlefield)
    {
        if (p.card.m_number != num || p.controller_index != s.active_player_index) { continue; }
        if (p.tapped) { return false; }
        if (!keep) { p.tapped = true; }
        return true;
    }
    return false;
}
// An activation record's ability-payment context, published for one re-payment (Rec::act) and put back after it.
struct ActCtxScope
{
    bool armed = false;
    int spare0 = 0, spare1 = 0;
    bool cre = false;
    const Card* src = nullptr;
    ManaCost cur, paid;
    explicit ActCtxScope(const Rec& r)
    {
        if (!r.act) { return; }
        armed = true;
        spare0 = g_pay_sac_spare[0]; spare1 = g_pay_sac_spare[1];
        cre = PayingCreatureAbility(); src = PayingAbilitySource();
        cur = g_act_line_current; paid = g_act_line_paid;
        g_act_line_current = r.act_cur; g_act_line_paid = r.act_paid;
        g_pay_sac_spare[0] = r.act_spare[0]; g_pay_sac_spare[1] = r.act_spare[1];
        PayingCreatureAbility() = r.act_creature;
        PayingAbilitySource() = r.act_has_src ? &r.act_src : nullptr;
    }
    ~ActCtxScope()
    {
        if (!armed) { return; }
        g_pay_sac_spare[0] = spare0; g_pay_sac_spare[1] = spare1;
        PayingCreatureAbility() = cre; PayingAbilitySource() = src;
        g_act_line_current = cur; g_act_line_paid = paid;
    }
    ActCtxScope(const ActCtxScope&) = delete;
    ActCtxScope& operator=(const ActCtxScope&) = delete;
};
bool Pay(GameState& s, const Rec& r, Run& R)
{
    ++R.calls;
    if (r.tap_first != 0 && !TapFirst(s, r.tap_first, r.tap_keep)) { return false; }
    SpellSubtypePayScope sp(r.act ? nullptr : &r.spell);
    PaySacVictimScope sv(r.sac_victim);
    ActCtxScope ac(r);
    try { return PayCounted(R, s, r.bill, r.for_creature); }
    catch (...) { R.error = true; return false; }
}

// The same into a caller's (warm) board; false when there is no first payment.
bool PayerFirstInto(Run& R, const GameState& a_pre, const Rec& r, bool recorded_first, GameState& out)
{
    if (recorded_first) { out = r.post; return true; }
    out = a_pre;
    return Pay(out, r, R);
}

// ---- helpers of the generic enumeration ------------------------------------------------------------------------
std::string FaceLabel(const TurnSolver::PreTap& t)
{
    static const char kL[] = "WUBRGC";
    std::string o = t.name + "#" + std::to_string(t.num) + ":";
    if (!t.combo.empty()) { for (int c : t.combo) { o.push_back(kL[c]); } }
    else if (t.color >= 0 && t.color < 6) { o.push_back(kL[t.color]); }
    return o;
}
int LetterColor(char ch)
{
    static const char kL[] = "WUBRGC";
    for (int i = 0; i < 6; ++i) { if (kL[i] == ch) { return i; } }
    return -1;
}
int* PoolField(ManaPool& f, int ci)
{
    switch (ci)
    {
        case 0: return &f.white; case 1: return &f.blue; case 2: return &f.black;
        case 3: return &f.red;   case 4: return &f.green; default: return &f.colorless;
    }
}
int PoolGet(const ManaPool& f, int ci)
{
    switch (ci)
    {
        case 0: return f.white; case 1: return f.blue; case 2: return f.black;
        case 3: return f.red;   case 4: return f.green; default: return f.colorless;
    }
}
// ---- THE GENERIC PER-CAST ENUMERATION -------------------------------------------------------------------------------
// One cast's payments over the PAYER's own model, complete by construction for what that model holds, instead of one
// move per miss pattern (step 0's hold-out stage and step 1a's float moves 1-6, deleted after it matched them: step-1a
// report).
// A payment is: which of our sources tap, with which output, and which produced units stay floating.
//   * PRE-TAPPED sources (the set M): a source whose output face can matter after the payment -- a multi-unit face (Sol
//     Ring {C}{C}, a filter's {U}{R}, Gilded Lotus, an enchanted land, Alchemist's X: part may be spent, part floats),
//     a FED face (a filter land, a Signet: its feed paid from the float -- per floating colour, the other colours set
//     aside for the activation -- or from a plain pre-tap of one other source), and a source that LEAVES before the
//     next cast (the cast's own sacrifice, a permanent gone on the next native board). A pre-tap is ApplyEnginePreTap
//     (the payer's per-source mechanic; legality from EnginePreTapOfferFor).
//   * A one-unit source's face never matters once its unit is spent, so for it only WHETHER it taps is a choice: the
//     payer (TapForCostDirect) taps it, and the hold-out move controls that. This also keeps the payer's own handling of
//     what it cannot pre-tap (restricted creature / big-spell mana) inside the enumeration. M sources not pre-tapped
//     are left to the payer too.
//   * One best-first search over states (the board after the pre-taps so far, the sources held out by class, the units
//     set aside), cheapest first, each state's bill paid by the payer. Children: PRE-TAP one more M source (only before
//     any hold-out or set-aside: one canonical order); HOLD OUT one more source the payer used; SET ASIDE one more unit
//     of a colour it spent. Every minimal spend and every subset of payer-tapped sources is reachable (each step removes
//     one unit or source the last payment used but the target does not), so the search is complete up to the payer's
//     own completeness on a restricted board, and up to the caps below (counted as `enum_trunc`).
// Pruning, both sound: (1) monotone -- a failed payment has no hold-out / set-aside children; (2) dominance -- an outcome
// whose floating remainder still holds the WHOLE gross output of one pre-tap of a source that stays is dropped: the same
// spend without that pre-tap leaves the source untapped instead, and it can make that output later. Boards and outcomes
// are deduplicated by the symmetry-folded mana board (CKey).
// What it does NOT model (a miss there is a payer-model gap, fixed in one place): pre-tapping restricted mana (no payer
// mechanic exists), sacrifice-action sources (MTG_LKR_NO_SAC_ACTION's rule), setting aside restricted floating units.
constexpr int kMaxGenCalls = 256;             // payer calls per cast enumeration
constexpr std::size_t kMaxGenBoards = 96;     // distinct pre-tapped boards per cast
constexpr std::size_t kMaxGenOpts = 48;       // distinct payments per cast

// (`b` is a permanent of one of this file's own warm boards or snapshots: its number and tapped flag are set to `a`'s for
// the comparison and put back, instead of copying the permanent.)
bool SameSource(const Permanent& a, const Permanent& b)
{
    if (!(a.card.m_name == b.card.m_name) || a.controller_index != b.controller_index) { return false; }
    Permanent& c = const_cast<Permanent&>(b);
    const auto num = c.card.m_number;
    const auto tapped = c.tapped;
    c.card.m_number = a.card.m_number;
    c.tapped = a.tapped;
    const bool same = c == a;
    c.card.m_number = num;
    c.tapped = tapped;
    return same;
}
// Per battlefield index: the m_number of the first identical permanent of the active player (tapped ignored; a
// permanent something is attached to is its own class); -1 for other players' permanents.
// (The candidates j < i are the class REPRESENTATIVES -- cls[j] is j's own number -- that are not hosts, scanned in index
// order: kept in `reps` as they appear instead of re-testing every earlier permanent; the same first match.)
void ClassOfInto(const GameState& s, std::vector<int>& cls)
{
    const int act = s.active_player_index;
    thread_local std::vector<int> hosts;
    thread_local std::vector<std::size_t> reps;
    hosts.clear();
    reps.clear();
    for (const Permanent& p : s.battlefield) { if (p.aura_attached_to != 0) { hosts.push_back(p.aura_attached_to); } }
    auto is_host = [](int num) { return std::find(hosts.begin(), hosts.end(), num) != hosts.end(); };
    cls.assign(s.battlefield.size(), -1);
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        const Permanent& p = s.battlefield[i];
        if (p.controller_index != act) { continue; }
        cls[i] = p.card.m_number;
        if (is_host(p.card.m_number)) { continue; }
        for (std::size_t j : reps)
        {
            const Permanent& q = s.battlefield[j];
            if (SameSource(p, q)) { cls[i] = q.card.m_number; break; }
        }
        if (cls[i] == p.card.m_number) { reps.push_back(i); }
    }
}
std::vector<int> ClassOf(const GameState& s)
{
    std::vector<int> cls;
    ClassOfInto(s, cls);
    return cls;
}
// Key with identical permanents folded: rows (class, tapped, storage, charge, depletion), sorted. Written into `k`
// (a caller's warm buffer: the dedup sets look a key up before they copy it in, InsertCKey).
void CKeyInto(const GameState& s, std::vector<int>& k)
{
    thread_local std::vector<int> cls;
    thread_local std::vector<std::array<int, 5>> rows;
    ClassOfInto(s, cls);
    rows.clear();
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (cls[i] < 0) { continue; }
        const Permanent& p = s.battlefield[i];
        rows.push_back({ cls[i], p.tapped ? 1 : 0, p.storage_counters, p.charge_counters, Depl(p) });
    }
    std::sort(rows.begin(), rows.end());
    k.clear();
    k.reserve(rows.size() * 5 + 40);
    for (const auto& r : rows) { k.insert(k.end(), r.begin(), r.end()); }
    k.push_back(-1);
    int v[11];
    for (const ManaPool* p : { &s.floating_mana, &s.floating_creature_mana, &s.floating_bigspell_mana })
    { PoolInts(*p, v); k.insert(k.end(), v, v + 11); }
    k.push_back(s.floating_haste_c);
    k.push_back(s.players[s.active_player_index].life);
    k.push_back(s.players[s.active_player_index].energy_counters);
}
struct IntsHash
{
    std::size_t operator()(const std::vector<int>& v) const
    {
        std::uint64_t h = 0x9E3779B97F4A7C15ULL ^ v.size();
        for (int x : v) { h = (h ^ static_cast<std::uint32_t>(x)) * 0xBF58476D1CE4E5B9ULL; h ^= h >> 29; }
        return static_cast<std::size_t>(h);
    }
};
using CKeySet = std::unordered_set<std::vector<int>, IntsHash>;   // membership only: never iterated
// keys.insert(CKey(s)).second without allocating a fresh key when it is already there (duplicates are common).
bool InsertCKey(CKeySet& keys, const GameState& s)
{
    thread_local std::vector<int> k;
    CKeyInto(s, k);
    if (keys.find(k) != keys.end()) { return false; }
    keys.insert(k);
    return true;
}
// The mana one activation of a filter may eat from the float ("{1}", "{U/R}", "{2}"): a number counts itself, any other
// symbol one. Over-counting is safe (GenEnum::Doomed).
int FeedUnits(const std::string& feed)
{
    int n = 0;
    for (std::size_t i = 0; i < feed.size(); ++i)
    {
        if (feed[i] != '{') { continue; }
        const int v = std::atoi(feed.c_str() + i + 1);
        n += std::max(1, v);
    }
    return n;
}
int FloatUnits(const GameState& s)
{
    return s.floating_mana.Total() + s.floating_creature_mana.Total() + s.floating_bigspell_mana.Total()
         + s.floating_haste_c;
}
using Pool6 = std::array<int, 6>;
Pool6 P6(const ManaPool& f) { Pool6 o{}; for (int c = 0; c < 6; ++c) { o[c] = PoolGet(f, c); } return o; }

struct GenAct
{
    TurnSolver::PreTap tap;
    bool fed = false;
    int feeder_cls = 0;   // fed face only: the class of the plain source pre-tapped as its feed (0 = from the float)
    int feed_color = -1;  // float-fed only: the colour that pays the feed (every other colour set aside for the
                          // activation, MakeLineKeepOption's stash arithmetic); -1 = the mechanic's own pick
    bool prunable = true; // false: the source leaves before the next cast (no dominance by staying untapped)
    std::string label;
};
struct GenSrc
{
    int num = 0, cls = 0;
    std::vector<GenAct> opts;
};
// An untapped permanent of ours of class `c` on `x` not in `skip`; -1 when none.
int FirstOfClass(const GameState& x, const std::map<int, int>& cls_of, int c, const std::vector<int>& skip)
{
    for (std::size_t i = 0; i < x.battlefield.size(); ++i)
    {
        const Permanent& p = x.battlefield[i];
        if (p.controller_index != x.active_player_index || p.tapped) { continue; }
        const auto it = cls_of.find(p.card.m_number);
        if (it == cls_of.end() || it->second != c) { continue; }
        if (std::find(skip.begin(), skip.end(), p.card.m_number) != skip.end()) { continue; }
        return static_cast<int>(i);
    }
    return -1;
}

// The caps below (and the backtrack's node cap) bound the enumeration's work under a FINITE play budget only. At
// --budget-ms 0 (g_unbudgeted_play, raised by the frame that owns the real play budget) nothing is refused by a cap,
// so every payment the enumeration can express stays findable at unlimited budget (USER 2026-10-06: a budget may
// re-price work, it may not make a line unfindable). Under a finite budget the work is charged as the payer's other
// work is (the live backtracker runs outside the observer isolation, so every payer call counts workctr::kPay).
bool CapsOn() { return g_unbudgeted_play == 0; }
// THE ENUMERATION ROOT'S PAYMENT, KNOWN (2026-12-25, line-payer CPU round 3, logs/line-payer/cpu3-report.md). The
// enumeration's root node -- nothing pre-tapped, held out or set aside -- is the payer's own payment of the cast on its
// board, and Dfs has just made exactly that payment (stage 0's PayerFirstInto, or the last cast's first try) on the same
// board with the same bill and scopes before it builds the enumeration. So the root takes that outcome instead of paying
// again: the board it left (or its failure), with the payer call's WORK COUNTERS replayed (workctr: every kind, the
// replayed share too) and the call counted (Run::calls, the enumeration's own cap), so the budget, the caps and every
// decision see what they saw before. Only when that call made NO nested payer call (exactly one workctr::kPay): a call
// that did (the payment refine's own verification payments) leaves a table entry the repeat would hit, so the repeat
// costs less and its counters differ (MTG_LINE_PAYER_ROOTPAY_VERIFY on prof.json: 551 of 101,211 roots, every one with
// nested calls; 0 of the 100,482 single-call roots; boards identical in all). Not when stage 0 used the RECORDED native
// payment (no payer call was made), nor when the root's float clamp could change the board.
// MTG_LINE_PAYER_ROOTPAY_VERIFY=1 (diagnostic, default off): pays the root anyway and counts every board or counter that
// differs from the known outcome ([linepay-rootpay] mismatch=; expected 0).
struct RootPay
{
    bool known = false;
    bool ok = false;
    const GameState* paid = nullptr;   // the payment's board (ok only); read during the enumeration's first Next()
    long long dn[workctr::kKinds] = {}, dr[workctr::kKinds] = {};
};
struct WorkMark
{
    long long n[workctr::kKinds], r[workctr::kKinds];
    WorkMark() { for (int k = 0; k < workctr::kKinds; ++k) { n[k] = workctr::t_n[k]; r[k] = workctr::t_replayed[k]; } }
    void Into(RootPay& rp) const
    {
        for (int k = 0; k < workctr::kKinds; ++k)
        { rp.dn[k] = workctr::t_n[k] - n[k]; rp.dr[k] = workctr::t_replayed[k] - r[k]; }
    }
};
void ReplayWork(const RootPay& rp)
{
    for (int k = 0; k < workctr::kKinds; ++k)
    {
        if (rp.dr[k] != 0) { workctr::IncReplayed(k, rp.dr[k]); }
        if (rp.dn[k] != rp.dr[k]) { workctr::Inc(k, rp.dn[k] - rp.dr[k]); }
    }
}
bool RootPayVerifyOn() { static const bool v = EnvOn("MTG_LINE_PAYER_ROOTPAY_VERIFY"); return v; }   // DIAGNOSTIC
std::atomic<long long> g_rootpay_checks{ 0 }, g_rootpay_bad{ 0 }, g_rootpay_bad_board{ 0 }, g_rootpay_bad_kind[workctr::kKinds];
struct RootPayReport
{
    ~RootPayReport()
    {
        if (RootPayVerifyOn())
        {
            std::fprintf(stderr, "[linepay-rootpay] checks=%lld mismatch=%lld board=%lld", g_rootpay_checks.load(),
                         g_rootpay_bad.load(), g_rootpay_bad_board.load());
            for (int k = 0; k < workctr::kKinds; ++k)
            { std::fprintf(stderr, " %s=%lld", workctr::KindName(k), g_rootpay_bad_kind[k].load()); }
            std::fprintf(stderr, "\n");
        }
    }
} g_rootpay_report;
// The root may take the known outcome: the enumeration's float clamp (snow units within the pool) is a no-op on `b`.
bool RootPayUsable(const RootPay* rp, const GameState& b)
{
    return rp != nullptr && rp->known && rp->dn[workctr::kPay] == 1 && b.floating_mana.snow_units <= b.floating_mana.Total();
}

// THE ENUMERATION'S OFFER LOOKUPS, ONCE PER BOARD (2026-12-25, line-payer CPU round 4, logs/line-payer/cpu4-report.md).
// ApplyEnginePreTap asks the source's offer (EnginePreTapOfferFor: ManaTapOfferFor's legality walk) before every pre-tap.
// The enumeration pre-taps the same source on copies of ONE board once per face and per feed colour, and its
// classification has just asked that offer on that board. So the offer is asked once per (board, source) and handed in
// (ApplyEnginePreTapKnownOffer): exact where the pre-tap's board is the board the offer was asked on, or differs from it
// only in the floating pools (a fed face's set-aside colours) -- the offer reads no floating pool (ManaTapOfferFor and
// its callees: controller, tapped, life, counters, graveyard, battlefield). A FEEDER's pre-tap first taps another
// permanent, so the fed face after it asks its own offer as before.
// MTG_LINE_PAYER_OFFER_VERIFY=1 (diagnostic, default off): asks the offer on the pre-tap's own board too and counts every
// difference ([linepay-offer] mismatch=; expected 0).
bool OfferVerifyOn() { static const bool v = EnvOn("MTG_LINE_PAYER_OFFER_VERIFY"); return v; }   // DIAGNOSTIC
std::atomic<long long> g_offer_checks{ 0 }, g_offer_bad{ 0 }, g_offer_asks{ 0 };   // asks: offers ExpandPretaps asked
struct OfferReport
{
    ~OfferReport()
    {
        if (OfferVerifyOn())
        {
            std::fprintf(stderr, "[linepay-offer] checks=%lld mismatch=%lld expand_asks=%lld\n", g_offer_checks.load(),
                         g_offer_bad.load(), g_offer_asks.load());
        }
    }
} g_offer_report;
bool SameOffer(const HumanPreTapOffer& a, const HumanPreTapOffer& b)
{
    return a.route == b.route && a.free_faces == b.free_faces && a.fed_faces == b.fed_faces && a.feed == b.feed
        && a.sacrifice == b.sacrifice && a.sac_amount == b.sac_amount && a.note == b.note && a.why_not == b.why_not;
}
// The pre-tap of `t` on `y` with the source's offer `o` (asked on a board that reads the same for it), verified on demand.
std::string PreTapKnown(GameState& y, const TurnSolver::PreTap& t, const HumanPreTapOffer& o)
{
    if (OfferVerifyOn())
    {
        const int i = Find(y, t.num);
        if (i >= 0)
        {
            g_offer_checks.fetch_add(1, std::memory_order_relaxed);
            if (!SameOffer(o, EnginePreTapOfferFor(y, y.battlefield[i]))) { g_offer_bad.fetch_add(1, std::memory_order_relaxed); }
        }
    }
    return ApplyEnginePreTapKnownOffer(y, t, o, t.num);
}

thread_local std::vector<std::unique_ptr<GameState>> t_gen_boards;   // GenEnum's pre-tapped boards (GenEnum::GenSlot)
thread_local std::size_t t_gen_top = 0;

// THE LAZY ENUMERATION (step 1b's first CPU cut): the best-first search yields its payments one at a time, in the same
// order the eager version produced them, so the backtrack takes the first option that completes the line without
// building the rest. Next() returns false when the search is exhausted (or capped: `trunc`).
thread_local int t_dom_prune_force = -1;   // test seam (PaymentsForTest): >= 0 pins GenEnum::dom_prune
struct GenEnum
{
    Run& R;
    const GameState& a_pre;
    const Rec& r;
    CKeySet& keys;
    int calls = 0;
    bool trunc = false;
    int act = 0;
    std::map<int, int> cls_of;
    std::vector<GenSrc> msrc;
    std::vector<std::pair<int, TurnSolver::PreTap>> feeders;   // (class, a free-face pre-tap of its first copy)
    struct Board
    {
        GameState* x = nullptr;    // a warm board leased from t_gen_boards; board 0 (nothing pre-tapped) reads a_pre (BX)
        std::vector<Pool6> outs;   // per pre-tap: its GROSS output (the units a later activation would remake)
        std::vector<char> prun;
        std::vector<int> used;     // M sources pre-tapped (numbers), and feeders
        std::string label;
        int nact = 0;
        std::vector<int> ci;       // per battlefield index: the class's index (GenEnum::class_ids), -1 none; BoardCi
    };
    std::vector<Board> boards;
    CKeySet board_keys;
    // THE SEARCH'S NODES: (board, sources held out by class, units set aside). Every move costs one and a node is pushed when
    // it is first seen, so cheapest-first with ties in push order is plain push order: the nodes live in one flat arena,
    // read front to back (`head`), and the seen-set is an index over the same arena. A node is `stride` words: the board,
    // the six set-aside counts (ten bits each), then the held count of each class in its own bit field. (It was a priority
    // queue plus a std::set, both of nodes that owned a vector: 6 GB for one enumeration of Maze's End s2002 gi384.)
    std::vector<std::uint64_t> arena;
    std::size_t stride = 2, n_nodes = 0, head = 0;
    std::vector<std::uint32_t> table;          // open addressing over the arena: node index + 1, 0 = empty
    std::vector<int> class_ids;                // the classes of our permanents, ascending
    struct Field { std::uint32_t word = 0, shift = 0; std::uint64_t mask = 0; };
    std::vector<Field> fields;                 // per class index: where its held count lives
    std::vector<std::uint64_t> v_node;         // the node being built
    const std::uint64_t* NodeAt(std::size_t i) const { return arena.data() + i * stride; }
    std::uint64_t NodeHash(const std::uint64_t* w) const
    {
        std::uint64_t h = 0x51ED270B0A1F39C7ULL;
        for (std::size_t k = 0; k < stride; ++k) { h = (h ^ w[k]) * 0xBF58476D1CE4E5B9ULL; h ^= h >> 31; }
        return h;
    }
    // Pushes the node `w` (stride words, not inside the arena) unless it was seen before.
    void Push(const std::uint64_t* w)
    {
        if ((n_nodes + 1) * 2 > table.size())
        {
            table.assign(std::max<std::size_t>(64, table.size() * 2), 0);
            const std::size_t m = table.size() - 1;
            for (std::size_t i = 0; i < n_nodes; ++i)
            {
                std::size_t at = NodeHash(NodeAt(i)) & m;
                while (table[at] != 0) { at = (at + 1) & m; }
                table[at] = static_cast<std::uint32_t>(i + 1);
            }
        }
        const std::size_t m = table.size() - 1;
        std::size_t at = NodeHash(w) & m;
        while (table[at] != 0)
        {
            if (std::equal(w, w + stride, NodeAt(table[at] - 1))) { return; }
            at = (at + 1) & m;
        }
        table[at] = static_cast<std::uint32_t>(++n_nodes);
        arena.insert(arena.end(), w, w + stride);
    }
    void PushBoard(std::size_t b)
    {
        v_node.assign(stride, 0);
        v_node[0] = b;
        Push(v_node.data());
    }
    int ClassIndex(int cls) const
    {
        const auto it = std::lower_bound(class_ids.begin(), class_ids.end(), cls);
        return it != class_ids.end() && *it == cls ? static_cast<int>(it - class_ids.begin()) : -1;
    }
    // Board `bi`'s class index per battlefield index, built once.
    const std::vector<int>& BoardCi(std::size_t bi)
    {
        std::vector<int>& ci = boards[bi].ci;
        const GameState& b = BX(bi);
        if (ci.empty())
        {
            ci.reserve(b.battlefield.size());
            for (const Permanent& p : b.battlefield)
            {
                int k = -1;
                if (p.controller_index == act)
                {
                    const auto it = cls_of.find(p.card.m_number);
                    if (it != cls_of.end()) { k = ClassIndex(it->second); }
                }
                ci.push_back(k);
            }
        }
        return ci;
    }
    // DOOMED BOARDS. Next() drops a payment whose remainder still holds the whole output of a pre-tap of a source that
    // stays (dominance). The bill and the filters' feeds eat at most `mv` + the feeds of the filters not yet pre-tapped
    // from the float, so when leaving every such output broken takes more units than that, every payment on this board --
    // and on every board made from it by more pre-taps, which only add float -- is dropped: none of it is enumerated. It
    // changes no payment the enumeration yields, only the work (Maze's End s2002 gi384: a {2}{U} cast with the turn's mana
    // floated and the lands still pre-tappable walked 29.8M payments for 295; with this, 8,613).
    // At every budget. Under a finite one the caps count payments TRIED, so the same cap now reaches further down the list
    // (more lines found; 5 of 126 check jobs moved their units, none its digest).
    const bool dom_prune = t_dom_prune_force != 0;
    int spend_cap = 0;                         // the bill's units plus every untapped filter's feed
    std::vector<std::pair<int, int>> feeds;    // (number, feed units) of the filters
    bool Doomed(const Board& B, const GameState& x) const
    {
        if (B.outs.empty()) { return false; }
        int cap = spend_cap;
        for (const auto& [n, u] : feeds) { if (std::find(B.used.begin(), B.used.end(), n) != B.used.end()) { cap -= u; } }
        const Pool6 f = P6(x.floating_mana);
        Pool6 need{};
        int most = 0;
        for (std::size_t a = 0; a < B.outs.size(); ++a)
        {
            if (!B.prun[a]) { continue; }
            int nc = 0, last = -1, least = 1 << 20;
            for (int c = 0; c < 6; ++c)
            {
                if (B.outs[a][c] <= 0) { continue; }
                ++nc; last = c;
                least = std::min(least, std::max(0, f[c] - B.outs[a][c] + 1));
            }
            if (nc == 0) { continue; }
            if (nc == 1) { need[last] = std::max(need[last], least); }   // one colour: broken only there
            most = std::max(most, least);
        }
        int sum = 0;
        for (int c = 0; c < 6; ++c) { sum += need[c]; }
        return std::max(sum, most) > cap;
    }
    // ... and a node that sets aside a pre-tap's whole output keeps it in every remainder: dropped with its children.
    bool DoomedStash(const Board& B, const Pool6& stash) const
    {
        for (std::size_t a = 0; a < B.outs.size(); ++a)
        {
            if (!B.prun[a]) { continue; }
            bool inside = false, all = true;
            for (int c = 0; c < 6; ++c)
            {
                if (B.outs[a][c] > 0) { inside = true; }
                if (B.outs[a][c] > stash[c]) { all = false; break; }
            }
            if (inside && all) { return true; }
        }
        return false;
    }
    int max_act = 0;
    Scratch xs, ys;   // warm boards: a node's payment (Next), a pre-tap's board (the classification, ExpandPretaps)
    const GameState& BX(std::size_t bi) const { return bi == 0 ? a_pre : *boards[bi].x; }
    // The pre-tapped boards' storage: a per-thread stack of warm boards (GenEnums nest strictly -- a deeper Dfs step's
    // enumeration is gone before the outer one expands again -- so each leases from the top and gives back at its end).
    // A candidate board is copy-assigned into the slot at the top and kept only when it is new (ExpandPretaps), so a
    // duplicate or failed pre-tap costs no allocation and a kept board keeps its buffers for the next enumeration.
    std::size_t gen_lease0 = t_gen_top;
    GameState& GenSlot()
    {
        if (t_gen_top == t_gen_boards.size()) { t_gen_boards.push_back(std::make_unique<GameState>()); }
        return *t_gen_boards[t_gen_top];
    }
    ~GenEnum()
    {
        t_gen_top = gen_lease0;
        // An uncapped enumeration may have leased thousands: keep a warm few, not the largest one's.
        constexpr std::size_t kWarm = 2 * kMaxGenBoards;
        if (t_gen_boards.size() > gen_lease0 + 2 * kWarm) { t_gen_boards.resize(gen_lease0 + kWarm); }
    }

    const RootPay* root = nullptr;   // the root's known payment (RootPay), consumed by the first node popped
    GenEnum(Run& R_, const GameState& a_pre_, const Rec& r_, const GameState* n_next, CKeySet& keys_,
            const RootPay* root_ = nullptr)
        : R(R_), a_pre(a_pre_), r(r_), keys(keys_), root(RootPayUsable(root_, a_pre_) ? root_ : nullptr)
    {
        const bool verbose = Verbose();
        act = a_pre.active_player_index;
        const std::vector<int> cls = ClassOf(a_pre);
        for (std::size_t i = 0; i < a_pre.battlefield.size(); ++i)
        { if (cls[i] >= 0) { cls_of[a_pre.battlefield[i].card.m_number] = cls[i]; class_ids.push_back(cls[i]); } }
        {
            // one bit field per class, wide enough for its number of copies (no field straddles a word)
            std::sort(class_ids.begin(), class_ids.end());
            std::vector<int> copies;
            std::size_t w = 0;
            for (std::size_t i = 0; i < class_ids.size(); ++i)
            {
                if (w == 0 || class_ids[w - 1] != class_ids[i]) { class_ids[w++] = class_ids[i]; copies.push_back(0); }
                ++copies.back();
            }
            class_ids.resize(w);
            fields.resize(w);
            std::uint32_t word = 0, at = 0;
            for (std::size_t k = 0; k < w; ++k)
            {
                std::uint32_t bits = 1;
                while ((1 << bits) <= copies[k]) { ++bits; }
                if (at + bits > 64) { ++word; at = 0; }
                fields[k] = Field{ word, at, (std::uint64_t{ 1 } << bits) - 1 };
                at += bits;
            }
            stride = 2 + (w == 0 ? 0 : word + 1);
        }
        spend_cap = r.bill.ManaValue() + r.bill.twobrid_count;
        // 1. classify: M sources with their activation options; plain one-unit feeders (one per class)
        std::set<int> feeder_cls;
        for (std::size_t i = 0; i < a_pre.battlefield.size(); ++i)
        {
            const Permanent& p = a_pre.battlefield[i];
            if (p.controller_index != act || p.tapped) { continue; }
            const HumanPreTapOffer o = EnginePreTapOfferFor(a_pre, p);
            // A Lotus Bloom (a one-colour LUMP, IsOnDemandSacDef) is a source of the line too: the payer cracks it only for a
            // cost it cannot pay otherwise, so a lump that should pay part of this cast and part of the next was never an
            // option here and the line was given up as unpayable (Wild Pair seed 7320021 gi20 T4: Rushwood Grove's two and
            // the Lotus' three pay Rhonas + Sterling Grove only together). Used once, so no "stays untapped" dominance.
            bool lump = false;
            if (o.route == HumanPreTapOffer::Route::SacAction)
            {
                const CardDefinition* d = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
                lump = d != nullptr && IsOnDemandSacDef(*d) && d->params.sac_for_mana_victim_land_subtype.empty();
            }
            if (o.route == HumanPreTapOffer::Route::None || (o.route == HumanPreTapOffer::Route::SacAction && !lump)) { continue; }
            const int num = p.card.m_number;
            if (!o.fed_faces.empty() || o.route == HumanPreTapOffer::Route::Conversion)
            {
                feeds.emplace_back(num, std::max(1, FeedUnits(o.feed)));
                spend_cap += feeds.back().second;
            }
            bool leaving = lump || num == r.sac_victim || (n_next != nullptr && Find(*n_next, num) < 0);
            bool multi = leaving || !o.fed_faces.empty();
            if (!multi && !o.free_faces.empty())
            {
                GameState& x = *ys;
                x = a_pre;
                TurnSolver::PreTap t;
                t.name = p.card.m_name.str(); t.num = num; t.color = LetterColor(o.free_faces[0]);
                const int before = FloatUnits(x);
                ++R.pretaps;
                const int gain = t.color >= 0 && PreTapKnown(x, t, o).empty() ? FloatUnits(x) - before : 0;
                if (gain > 1)
                {
                    multi = true;
                    // A SCALED producer (Elvish Archdruid / Priest of Titania: one {G} per Elf) whose output SHRINKS by
                    // the next cast -- this cast sacrifices an Elf (Natural Order's victim) -- is no longer worth the
                    // same untapped: the dominance below ("the remainder still holds its whole pre-tap, so staying
                    // untapped is as good") would cut the very pre-tap that pays. Measured on the next cast's native
                    // board, untapped there. Stompy census 2026-12-27 s7310031 T4: {Natural Order sacrificing Priest,
                    // Terastodon} pays only with Archdruid AND Priest tapped for Natural Order (4 + 4, four floating).
                    if (n_next != nullptr)
                    {
                        x = *n_next;
                        const int k = Find(x, num);
                        if (k >= 0)
                        {
                            x.battlefield[k].tapped = false;
                            const HumanPreTapOffer o2 = EnginePreTapOfferFor(x, x.battlefield[k]);
                            const int before2 = FloatUnits(x);
                            ++R.pretaps;
                            const int gain2 = PreTapKnown(x, t, o2).empty() ? FloatUnits(x) - before2 : 0;
                            if (gain2 < gain) { leaving = true; }   // as a leaving source: no dominance by staying
                        }
                    }
                }
            }
            if (!multi)
            {
                if (!o.free_faces.empty() && feeder_cls.insert(cls[i]).second)
                {
                    TurnSolver::PreTap t;
                    t.name = p.card.m_name.str(); t.num = num; t.color = LetterColor(o.free_faces[0]);
                    if (t.color >= 0) { feeders.emplace_back(cls[i], t); }
                }
                continue;
            }
            GenSrc g;
            g.num = num; g.cls = cls[i];
            for (char ch : o.free_faces)
            {
                const int c = LetterColor(ch);
                if (c < 0) { continue; }
                GenAct a;
                a.tap.name = p.card.m_name.str(); a.tap.num = num; a.tap.color = c; a.prunable = !leaving;
                if (verbose) { a.label = FaceLabel(a.tap); }
                g.opts.push_back(std::move(a));
            }
            for (const std::string& f : o.fed_faces)
            {
                if (f.size() == 1 && o.free_faces.find(f[0]) != std::string::npos) { continue; }   // the free face wins
                GenAct a;
                a.tap.name = p.card.m_name.str(); a.tap.num = num; a.fed = true; a.prunable = !leaving;
                if (f.size() == 1) { a.tap.color = LetterColor(f[0]); }
                else { for (char ch : f) { const int c = LetterColor(ch); if (c >= 0) { a.tap.combo.push_back(c); } } }
                if (a.tap.color < 0 && a.tap.combo.empty()) { continue; }
                if (verbose) { a.label = FaceLabel(a.tap); }
                g.opts.push_back(std::move(a));
            }
            if (!g.opts.empty()) { msrc.push_back(std::move(g)); }
        }
        // 2. ONE best-first search over payment states, cheapest first (cost = moves made), deduplicated by state:
        //    state = (the board after the pre-taps made so far, the sources held out by class, the units set aside).
        //    The payer pays every state's bill from what is left (TapForCostDirect); its payment is one outcome. Moves:
        //      PRE-TAP one more M source for one of its faces (a fed face: per feed colour floating now -- the other colours
        //        set aside for the activation, MakeLineKeepOption's stash arithmetic -- or per plain feeder class). Only
        //        from states with nothing held or set aside yet (pre-taps come first: one canonical order), and whether
        //        or not that state's payment succeeded (a pre-tap ADDS mana).
        //      HOLD OUT one more source the payer tapped (by class), or SET ASIDE one more floating unit of a colour it
        //        spent. Only after a successful payment (monotone: holding or setting aside more cannot make a failed one
        //        succeed).
        //    The root (nothing pre-tapped, held or set aside) is the payer's own payment.
        boards.reserve(32);
        boards.emplace_back();   // board 0 = a_pre itself (BX), not a copy
        (void)InsertCKey(board_keys, a_pre);
        PushBoard(0);
        max_act = r.bill.ManaValue() + 2;
    }
    static Pool6 FaceUnits(const TurnSolver::PreTap& t)
    {
        Pool6 o{};
        if (!t.combo.empty()) { for (int c : t.combo) { if (c >= 0 && c < 6) { ++o[c]; } } }
        else if (t.color >= 0 && t.color < 6) { ++o[t.color]; }
        return o;
    }
    // the pre-tap children of board `bi`
    void ExpandPretaps(std::size_t bi)
    {
        const bool caps = CapsOn();
        const bool verbose = Verbose();
        if (caps && (boards[bi].nact >= max_act || boards.size() >= kMaxGenBoards))
        { if (boards.size() >= kMaxGenBoards) { trunc = true; } return; }
        // The feeders' offers on this board (a feeder pre-tap runs on a fresh copy of BX(bi): PreTapKnown), by number.
        std::vector<std::pair<int, HumanPreTapOffer>>& feeder_offers = v_feeder_offers;
        feeder_offers.clear();
        for (const GenSrc& g : msrc)
        {
            const Board& B = boards[bi];   // re-read: boards may grow below
            if (std::find(B.used.begin(), B.used.end(), g.num) != B.used.end()) { continue; }
            const GameState& bx = BX(bi);
            const int gi = Find(bx, g.num);
            if (gi < 0 || bx.battlefield[gi].tapped) { continue; }
            // The source's offer on this board, asked once for all its faces and feed colours (PreTapKnown).
            // BX(bi) is not touched below: boards only grows (the slots are separate warm boards).
            std::optional<HumanPreTapOffer> g_offer;
            // A SCALED fed land (Three Tree City, Nykthos: {2} -> one mana per creature / devotion): its feed, 0 = not one.
            const CardDefinition* const gd = bx.battlefield[gi].def_absent ? nullptr
                                                 : CardDatabase::Instance().LookupCached(bx.battlefield[gi].card);
            const int scaled_feed = gd != nullptr && IsScaledManaLand(*gd) ? gd->params.mana_per_creature_feeder_generic : 0;
            for (const GenAct& a : g.opts)
            {
                // variants: free face (one); fed face from the float (per floating colour); fed face via a feeder class
                struct Variant { int fc; int cls; int cls2; };   // (feed colour or -1, feeder class or 0, a second feeder or 0)
                std::vector<Variant> variants;
                if (!a.fed) { variants.push_back({ -1, 0, 0 }); }
                else
                {
                    for (int c = 0; c < 6; ++c) { if (PoolGet(BX(bi).floating_mana, c) > 0) { variants.push_back({ c, 0, 0 }); } }
                    for (const auto& f : feeders) { variants.push_back({ -1, f.first, 0 }); }
                    // A {2} feed (Three Tree City, Nykthos) with nothing floating is paid by TWO plain sources. With one
                    // feeder only, the fed tap never existed on a board without float, and a line that needs it under an
                    // early cast was given up (Merfolk Turns seed 7310040 T6: Island + Rogue's Passage feed the City
                    // while Deeproot Pilgrimage is paid, and the rest of its blue pays Wanderwine Prophets).
                    if (scaled_feed == 2 && FloatUnits(BX(bi)) == 0)
                    {
                        for (std::size_t f = 0; f < feeders.size(); ++f)
                        {
                            for (std::size_t h = f; h < feeders.size(); ++h)
                            { variants.push_back({ -1, feeders[f].first, feeders[h].first }); }
                        }
                    }
                }
                for (const auto& [fc, fcls, fcls2] : variants)
                {
                    if (caps && boards.size() >= kMaxGenBoards) { trunc = true; return; }
                    const Board& B0 = boards[bi];
                    GameState& y = GenSlot();
                    y = BX(bi);
                    std::vector<int> used = B0.used;
                    const Pool6 b = P6(y.floating_mana);
                    bool ok = true;
                    std::string lab;
                    if (verbose) { lab = a.label; }
                    bool have = true;
                    for (const int fk : { fcls, fcls2 })
                    {
                        if (fk == 0 || !ok) { continue; }
                        const int fi = FirstOfClass(y, cls_of, fk, used);
                        if (fi < 0) { have = false; break; }
                        TurnSolver::PreTap ft;
                        for (const auto& [k, t0] : feeders) { if (k == fk) { ft = t0; break; } }
                        ft.num = y.battlefield[fi].card.m_number;
                        ++R.pretaps;
                        const HumanPreTapOffer* fo = nullptr;
                        for (const auto& [n, o] : feeder_offers) { if (n == ft.num) { fo = &o; break; } }
                        if (fo == nullptr)
                        {
                            feeder_offers.emplace_back(ft.num, EnginePreTapOfferFor(y, y.battlefield[fi]));
                            if (OfferVerifyOn()) { g_offer_asks.fetch_add(1, std::memory_order_relaxed); }
                            fo = &feeder_offers.back().second;
                        }
                        ok = PreTapKnown(y, ft, *fo).empty();
                        used.push_back(ft.num);
                        if (verbose) { lab = ft.name + ">" + lab; }
                    }
                    if (!have) { continue; }
                    Pool6 hidden{};
                    if (ok && fc >= 0)
                    {
                        static const char kL[] = "WUBRGC";
                        for (int c = 0; c < 6; ++c)
                        {
                            if (c == fc) { continue; }
                            hidden[c] = PoolGet(y.floating_mana, c);
                            *PoolField(y.floating_mana, c) -= hidden[c];
                        }
                        if (verbose) { lab += std::string("(feed") + kL[fc] + ")"; }
                    }
                    ++R.pretaps;
                    if (ok && fcls == 0)
                    {
                        // y is BX(bi), its floating pools aside: the offer reads the same (PreTapKnown)
                        if (!g_offer)
                        {
                            const GameState& b0 = BX(bi);
                            g_offer = EnginePreTapOfferFor(b0, b0.battlefield[gi]);
                            if (OfferVerifyOn()) { g_offer_asks.fetch_add(1, std::memory_order_relaxed); }
                        }
                        ok = PreTapKnown(y, a.tap, *g_offer).empty();
                    }
                    else { ok = ok && ApplyEnginePreTap(y, a.tap).empty(); }
                    for (int c = 0; c < 6; ++c) { *PoolField(y.floating_mana, c) += hidden[c]; }
                    if (!ok) { continue; }
                    if (!InsertCKey(board_keys, y)) { ++R.gen_prof_dups; continue; }
                    Board nb;
                    nb.outs = B0.outs; nb.prun = B0.prun; nb.nact = B0.nact + 1;
                    Pool6 o{};
                    // A scaled land's gross is its whole yield, not the one unit its face names: with {U} recorded for a
                    // City making six, any payment that left one {U} over was cut as "staying untapped is as good".
                    if (a.fed && scaled_feed > 0 && a.tap.color >= 0 && a.tap.color < 6)
                    {
                        o[a.tap.color] = std::max(1, FloatUnits(y) - FloatUnits(BX(bi)) - (fcls != 0) - (fcls2 != 0) + scaled_feed);
                    }
                    else if (a.fed) { o = FaceUnits(a.tap); }   // the feed can cancel a unit of the same colour in the delta
                    else { const Pool6 e = P6(y.floating_mana); for (int c = 0; c < 6; ++c) { o[c] = std::max(0, e[c] - b[c]); } }
                    nb.outs.push_back(o); nb.prun.push_back(a.prunable ? 1 : 0);
                    used.push_back(g.num);
                    nb.used = std::move(used);
                    if (verbose) { nb.label = B0.label + (B0.label.empty() ? "" : "+") + lab; }
                    nb.x = &y;
                    if (dom_prune && Doomed(nb, y)) { ++R.gen_dominated; continue; }
                    ++t_gen_top;   // the slot is this board's until the enumeration ends
                    boards.push_back(std::move(nb));
                    const std::size_t nbi = boards.size() - 1;
                    PushBoard(nbi);
                }
            }
        }
    }
    // The next distinct, undominated payment in best-first order; false when none is left. `pretap_or_stash`: the
    // payment pre-taps or sets a unit aside (a pure hold-out is not a float move). `how_out` only when Verbose().
    bool Next(GameState& out, std::string& how_out, bool* pretap_or_stash = nullptr)
    {
        static const char kL[] = "WUBRGC";
        const bool caps = CapsOn();
        while (head < n_nodes)
        {
            if (caps && (calls >= kMaxGenCalls || R.calls >= R.cap)) { trunc = true; break; }
            if (t_menu_proof > 0 && R.calls >= R.cap) { trunc = true; break; }   // the human menu's probe (MenuProofScope)
            const std::size_t ni = head++;
            const std::size_t nb = static_cast<std::size_t>(NodeAt(ni)[0]);
            Pool6 stash;
            for (int c = 0; c < 6; ++c) { stash[c] = static_cast<int>((NodeAt(ni)[1] >> (10 * c)) & 0x3FF); }
            std::vector<int>& need = v_need;   // per class index: how many to hold
            need.assign(fields.size(), 0);
            int nhold = 0;
            for (std::size_t k = 0; k < fields.size(); ++k)
            {
                need[k] = static_cast<int>((NodeAt(ni)[2 + fields[k].word] >> fields[k].shift) & fields[k].mask);
                nhold += need[k];
            }
            const bool no_stash = stash == Pool6{};
            if (nhold == 0 && no_stash) { ExpandPretaps(nb); }
            const std::vector<int>& ci = BoardCi(nb);
            const Board& B = boards[nb];
            if (!no_stash && dom_prune && DoomedStash(B, stash)) { ++R.gen_dominated; continue; }
            // The held sources and the set-aside units are resolved on the node's board BEFORE it is copied, so a
            // node that cannot be built costs no copy. The first untapped copies of each held class, in index order.
            const GameState& src = BX(nb);
            std::vector<int>& held_idx = v_held_idx;
            held_idx.clear();
            int missing = nhold;
            for (std::size_t i = 0; missing > 0 && i < ci.size(); ++i)
            {
                if (ci[i] < 0 || need[ci[i]] == 0 || src.battlefield[i].tapped) { continue; }
                --need[ci[i]];
                --missing;
                held_idx.push_back(static_cast<int>(i));
            }
            if (missing > 0) { continue; }
            bool oks = true;
            for (int c = 0; c < 6; ++c) { if (PoolGet(src.floating_mana, c) < stash[c]) { oks = false; break; } }
            if (!oks) { continue; }
            GameState& x = *xs;
            x = src;
            for (int i : held_idx) { x.battlefield[i].tapped = true; }
            // MTG_LINE_PAYER_HASTE: a {C} set aside is a haste-TAGGED one first (the same mana, plus its rider; the
            // tag is a subset count of the {C}), and it keeps its tag while it is off the pool -- otherwise the payer's
            // clamp (ClampHasteFloat) erases the tag of a unit it cannot see.
            const int hs = HasteOn() ? std::min(stash[5], HasteFloatUnits(x)) : 0;
            for (int c = 0; c < 6; ++c) { *PoolField(x.floating_mana, c) -= stash[c]; }
            x.floating_haste_c -= hs;
            x.floating_mana.snow_units = std::min(x.floating_mana.snow_units, x.floating_mana.Total());
            const Pool6 pre_pool = P6(x.floating_mana);
            std::vector<int>& untapped_before = v_untapped;   // battlefield indices (of `src`, whose order x has)
            untapped_before.clear();
            for (std::size_t i = 0; i < x.battlefield.size(); ++i)
            { if (ci[i] >= 0 && !x.battlefield[i].tapped) { untapped_before.push_back(static_cast<int>(i)); } }
            ++calls; ++R.float_calls;
            // The root (the first node popped: cost 0, sequence 0) takes Dfs's known payment (RootPay above).
            const RootPay* rp = (root != nullptr && ni == 0) ? root : nullptr;
            root = nullptr;
            if (rp != nullptr)
            {
                ++R.calls;
                if (RootPayVerifyOn())
                {
                    GameState v = x;
                    const WorkMark wm;
                    const bool vok = Pay(v, r, R);
                    --R.calls;
                    RootPay got;
                    wm.Into(got);
                    bool board_same = vok == rp->ok;
                    if (board_same && vok) { board_same = v.battlefield == rp->paid->battlefield && Key(v) == Key(*rp->paid); }
                    bool same = board_same;
                    for (int k = 0; k < workctr::kKinds; ++k)
                    {
                        if (got.dn[k] == rp->dn[k] && got.dr[k] == rp->dr[k]) { continue; }
                        same = false;
                        g_rootpay_bad_kind[k].fetch_add(1, std::memory_order_relaxed);
                    }
                    g_rootpay_checks.fetch_add(1, std::memory_order_relaxed);
                    if (!board_same) { g_rootpay_bad_board.fetch_add(1, std::memory_order_relaxed); }
                    if (!same) { g_rootpay_bad.fetch_add(1, std::memory_order_relaxed); }
                    for (int k = 0; k < workctr::kKinds; ++k)   // undo the check's counts: the replay below stands for it
                    { workctr::t_n[k] -= got.dn[k]; workctr::t_replayed[k] -= got.dr[k]; workctr::t_priced -= workctr::kPriceNs[k] * got.dn[k]; }
                }
                ReplayWork(*rp);
                R.pays += rp->dn[workctr::kPay];
                if (!rp->ok) { continue; }
                x = *rp->paid;
            }
            else if (!Pay(x, r, R)) { continue; }   // monotone for hold / set-aside: no such children
            const Pool6 post_pool = P6(x.floating_mana);
            std::vector<int>& paid = v_paid;   // class indices of the sources this payment tapped or spent, ascending
            paid.clear();
            // x's index of the permanent at src's index i: the same one unless the payment removed something.
            const bool aligned = x.battlefield.size() == src.battlefield.size();
            const auto at = [&](int i) -> int
            {
                const int num = src.battlefield[i].card.m_number;
                return aligned && x.battlefield[i].card.m_number == num ? i : Find(x, num);
            };
            for (int i0 : untapped_before)
            {
                const int i = at(i0);
                if (i >= 0 && !x.battlefield[i].tapped) { continue; }
                paid.push_back(ci[i0]);
            }
            for (int c = 0; c < 6; ++c) { *PoolField(x.floating_mana, c) += stash[c]; }
            x.floating_haste_c += hs;
            for (int i0 : held_idx) { const int i = at(i0); if (i >= 0) { x.battlefield[i].tapped = false; } }
            // children first (they do not depend on whether this outcome is yielded)
            std::sort(paid.begin(), paid.end());
            paid.erase(std::unique(paid.begin(), paid.end()), paid.end());
            v_node.assign(NodeAt(ni), NodeAt(ni) + stride);
            for (int k : paid)
            {
                const Field& fd = fields[k];
                v_node[2 + fd.word] += std::uint64_t{ 1 } << fd.shift;
                Push(v_node.data());
                v_node[2 + fd.word] -= std::uint64_t{ 1 } << fd.shift;
            }
            for (int c = 0; c < 6; ++c)
            {
                if (pre_pool[c] <= post_pool[c] || stash[c] >= 0x3FF) { continue; }
                v_node[1] += std::uint64_t{ 1 } << (10 * c);
                Push(v_node.data());
                v_node[1] -= std::uint64_t{ 1 } << (10 * c);
            }
            // dominance: the remainder still holds the whole gross output of one pre-tap of a source that stays
            const Pool6 rem = P6(x.floating_mana);
            bool dominated = false;
            for (std::size_t a = 0; a < B.outs.size() && !dominated; ++a)
            {
                if (!B.prun[a]) { continue; }
                bool inside = false;
                for (int c = 0; c < 6; ++c) { if (B.outs[a][c] > 0) { inside = true; } }
                for (int c = 0; c < 6 && inside; ++c) { if (B.outs[a][c] > rem[c]) { inside = false; } }
                dominated = inside;
            }
            if (dominated) { ++R.gen_dominated; continue; }
            if (!InsertCKey(keys, x)) { continue; }
            if (pretap_or_stash != nullptr) { *pretap_or_stash = B.nact > 0 || !no_stash; }
            std::string h;
            if (Verbose())
            {
                h = B.label.empty() ? std::string() : "pretap:" + B.label;
                if (nhold > 0)
                {
                    h += h.empty() ? "hold:" : ";hold:";
                    bool first = true;
                    for (std::size_t k = 0; k < fields.size(); ++k)
                    {
                        const int i = Find(a_pre, class_ids[k]);
                        const int n = static_cast<int>((NodeAt(ni)[2 + fields[k].word] >> fields[k].shift) & fields[k].mask);
                        for (int q = 0; q < n; ++q)
                        {
                            h += (first ? "" : ",") + (i >= 0 ? a_pre.battlefield[i].card.m_name.str() : std::string("?"));
                            first = false;
                        }
                    }
                }
                std::string st;
                for (int c = 0; c < 6; ++c) { for (int k = 0; k < stash[c]; ++k) { st.push_back(kL[c]); } }
                if (!st.empty()) { h += (h.empty() ? "stash:" : ";stash:") + st; }
            }
            std::swap(out, x);   // the lease keeps out's old buffers warm for the next node
            how_out = std::move(h);
            ++R.float_opts;
            if (caps && ++opts_out >= static_cast<int>(kMaxGenOpts)) { head = n_nodes; trunc = true; }
            R.enum_trunc = R.enum_trunc || trunc;
            return true;
        }
        R.enum_trunc = R.enum_trunc || trunc;
        return false;
    }
    int opts_out = 0;
    std::vector<int> v_held_idx, v_untapped, v_paid, v_need;   // Next's per-node lists, reused (warm)
    std::vector<std::pair<int, HumanPreTapOffer>> v_feeder_offers;    // ExpandPretaps' feeder offers, reused (warm)
};

// The colours a permanent or float ARRIVING between two boards can make (bit c = WUBRGC c), for the arrival-aware
// bound. Over-approximates: anything the offer does not describe (a land or a non-creature with no offered face, a
// sacrifice action, wild / any-colour float) counts as every colour, so the tightened bound stays a relaxation. A creature
// that entered this turn with no offered face is summoning sick and makes nothing.
int ArrivalColours(const GameState& se, const GameState& late)
{
    constexpr int kAll = 0x3F;
    int m = 0;
    const int act = late.active_player_index;
    for (const Permanent& p : late.battlefield)
    {
        if (p.controller_index != act || p.tapped) { continue; }
        const int i = Find(se, p.card.m_number);
        if (i >= 0 && !se.battlefield[i].tapped) { continue; }   // present and untapped already: not an arrival
        const HumanPreTapOffer o = EnginePreTapOfferFor(late, p);
        if (o.route == HumanPreTapOffer::Route::None)
        {
            if (!p.card.IsLand() && p.card.IsCreature() && p.entered_this_turn) { continue; }
            return kAll;
        }
        if (o.route == HumanPreTapOffer::Route::SacAction) { return kAll; }
        for (char ch : o.free_faces) { const int c = LetterColor(ch); if (c < 0) { return kAll; } m |= 1 << c; }
        for (const std::string& f : o.fed_faces)
        { for (char ch : f) { const int c = LetterColor(ch); if (c < 0) { return kAll; } m |= 1 << c; } }
    }
    for (const auto pr : { std::make_pair(&se.floating_mana, &late.floating_mana),
                           std::make_pair(&se.floating_creature_mana, &late.floating_creature_mana),
                           std::make_pair(&se.floating_bigspell_mana, &late.floating_bigspell_mana) })
    {
        int a[11], b[11];
        PoolInts(*pr.first, a); PoolInts(*pr.second, b);
        for (int c = 0; c < 6; ++c) { if (b[c] > a[c]) { m |= 1 << c; } }
        for (int k = 6; k < 10; ++k) { if (b[k] > a[k]) { return kAll; } }   // wild / any-colour units
    }
    if (late.floating_haste_c > se.floating_haste_c) { m |= 1 << 5; }
    // A FILTER turns an arriving unit into its own faces (Cascade Bluffs fed a ritual's {R} makes {U}{U}; a Signet fed a
    // rock's {C} makes {U}{R}): with anything arriving, every untapped filter's fed faces arrive too. Without this the
    // bound charged Brainsurge's and Long-Term Plans' {U}s to the lands before Seething Song, while the Song's {R} fed
    // to the Bluffs pays them (Cyclone census 2026-12-27 s7310030 T4: a "root-infeasible" verdict on a payable line).
    if (m != 0)
    {
        for (const Permanent& p : late.battlefield)
        {
            if (p.controller_index != act || p.tapped) { continue; }
            const HumanPreTapOffer o = EnginePreTapOfferFor(late, p);
            if (o.route != HumanPreTapOffer::Route::Conversion) { continue; }
            for (const std::string& f : o.fed_faces)
            { for (char ch : f) { const int c = LetterColor(ch); if (c < 0) { return kAll; } m |= 1 << c; } }
        }
    }
    return m;
}

// The relaxed rest-of-line bound: carry `x` (the board before line[from]) through the native world to the line's last
// cast WITHOUT paying anything (every later source arrives, untapped; a source that LEFT between casts -- a sacrifice
// -- is put back), then ask the payer for the SUMMED bill of line[from..]. A relaxation of paying them one at a time in
// the given order, so a failure proves no payment of the earlier casts helps.
// ARRIVAL-AWARE TIGHTENING (step 1b's second CPU cut): a source that arrives after cast e cannot pay casts from..e. So
// for each split e, the casts from..e PLUS every coloured pip of the casts after e whose colour no arriving source can
// make (ArrivalColours) must be payable from the board carried to cast e. Still a relaxation (generic pips and pips an
// arrival could make are dropped; arrivals are over-approximated), so a failure is still a proof. It turns the
// rock-pays-for-itself lines (Sol Ring {1} > Avacyn's Pilgrim {G} off one Forest) into one-call proofs.
// The carried boards live in this thread's warm pool (RestBound runs to completion without re-entering the
// backtracker, so one pool serves every call); carried[0] is `x` itself, not a copy.
thread_local std::vector<std::unique_ptr<GameState>> t_rb_pool;

// A LAND THAT GROWS WITH THE LINE (Serra's Sanctum: {W} for each enchantment you control). The summed bill above lets it
// make its FINAL mana for every cast, but it taps once, at the size it has then. If it taps while line[k] is paid (or
// before it, for line[k] on), then
//   - the casts before k were paid without it, and
//   - the whole bill plus the mana it had not grown yet at k is payable on the last board, where it has grown.
// Both are asked of the payer. When no k passes, no payment makes the line in this order. Human menus only: they list
// orders the search never does, and on Shrines seed 9111 T6 the walks this refuses were nine tenths of the menu's time.
// No claim unless there is one such land, untapped, every spell of the line is an enchantment, and nothing untapped
// between two of the recorded casts.
bool LandSplitOn()
{
    static const bool v = EnvOn("MTG_LINE_PAYER_LAND_SPLIT", true);   // DEFAULT ON; =0 walks every such line
    return t_split_force >= 0 ? t_split_force != 0 : v && HumanPlayActive();
}
bool LandSplitVerifyOn() { static const bool v = EnvOn("MTG_LINE_PAYER_LAND_SPLIT_VERIFY"); return v || t_split_verify; }   // DIAGNOSTIC
bool GrowingLandShort(Run& R, const std::vector<const Rec*>& line, const std::vector<const GameState*>& carried, const ManaCost& sum)
{
    const GameState& first = *carried.front();
    const GameState& last = *carried.back();
    if (!first.deck_has_enchantment_land) { return false; }
    const int me = first.active_player_index;
    const CardDefinition* land_def = nullptr;
    int land = 0;
    for (const Permanent& p : last.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || !d->params.mana_per_own_enchantment) { continue; }
        if (land_def != nullptr || p.tapped) { return false; }
        land_def = d;
        land = p.card.m_number;
    }
    if (land_def == nullptr) { return false; }
    for (const Rec* q : line) { if (!q->spell.IsEnchantment() || q->for_creature) { return false; } }
    for (std::size_t m = 0; m + 1 < line.size(); ++m)
    {
        for (const Permanent& a : line[m]->post.battlefield)
        {
            if (!a.tapped) { continue; }
            for (const Permanent& b : line[m + 1]->pre.battlefield)
            { if (b.card.m_number == a.card.m_number && !b.tapped) { return false; } }
        }
    }
    const int grown = ScaledDorkCount(last, me, *land_def);
    ManaCost before{};   // the casts before k
    for (std::size_t k = 0; k < line.size(); ++k)
    {
        bool can = true;
        if (k > 0)
        {
            AddManaCost(before, line[k - 1]->bill);
            Scratch w_s;
            GameState& w = *w_s;
            w = *carried[k - 1];
            for (Permanent& p : w.battlefield) { if (p.card.m_number == land) { p.tapped = true; } }
            ++R.calls;
            can = PayCounted(R, w, before, false);
        }
        if (!can) { continue; }
        ManaCost all = sum;
        all.generic += std::max(0, grown - ScaledDorkCount(*carried[k], me, *land_def));
        Scratch w_s;
        GameState& w = *w_s;
        w = last;
        ++R.calls;
        if (PayCounted(R, w, all, false)) { return false; }
    }
    return true;
}

bool RestBound(Run& R, const std::vector<const Rec*>& line, std::size_t from, const GameState& x)
{
    // A later cast's tap-ahead (Rec::ta) commits colours the carried board cannot reproduce soundly (carrying native's
    // commits is not a relaxation, and skipping the tap-ahead loses the float its ETB untap gives back): no proof.
    for (std::size_t m = from + 1; m < line.size(); ++m) { if (line[m]->ta) { return true; } }
    std::vector<const GameState*> carried;
    carried.reserve(line.size() - from);
    carried.push_back(&x);
    for (std::size_t m = from; m + 1 < line.size(); ++m)
    {
        const std::size_t k = carried.size() - 1;   // pool slot of the board carried to line[m + 1]
        if (k == t_rb_pool.size()) { t_rb_pool.push_back(std::make_unique<GameState>()); }
        GameState& nx = *t_rb_pool[k];
        if (Transfer(*carried.back(), line[m]->post, line[m + 1]->pre, nx, nullptr, /*restore_removed=*/true, &R.restored) != Tx::Ok)
        { return true; }   // no proof
        carried.push_back(&nx);
    }
    ManaCost sum{};
    bool fc = false;
    for (std::size_t m = from; m < line.size(); ++m) { AddManaCost(sum, line[m]->bill); fc = fc || line[m]->for_creature; }
    ++R.calls;   // no spell / victim scope: an unset scope answers YES (permissive), so the bound stays a relaxation
    Scratch cur_s;
    GameState& cur = *cur_s;
    try
    {
        cur = *carried.back();
        if (!PayCounted(R, cur, sum, fc)) { return false; }
    }
    catch (...) { R.error = true; return true; }
    if (from == 0 && line.size() > 1 && LandSplitOn())
    {
        bool is_short = false;
        try { is_short = GrowingLandShort(R, line, carried, sum); }
        catch (...) { R.error = true; return true; }
        if (is_short)
        {
            ++t_split_refused;
            if (!LandSplitVerifyOn()) { return false; }
            R.split_refused = true;
            return true;
        }
    }
    for (std::size_t e = from; e + 1 < line.size(); ++e)
    {
        const GameState& se = *carried[e - from];
        const int am = ArrivalColours(se, *carried.back());
        if (am == 0x3F) { continue; }
        ManaCost late{};
        bool any = false;
        // A creature cast's pips moved into the split's payment keep their creature-spell context: creature-only mana
        // (Secluded Courtyard's any colour, a creature float) may pay them. Paid as a noncreature bill they read short
        // -- Spirits {Lingering Souls, White Orchid Phantom} off Plains, Azorius Chancery, Watery Grave and a Spirit
        // Courtyard was "proved" unpayable while Chancery + Grave pay the Souls and Plains + Courtyard the Phantom
        // (test_spirits_geist_wanderer.cpp). As in the summed bill above: the bill is for a creature when any part is.
        bool late_fc = false;
        for (std::size_t m = e + 1; m < line.size(); ++m)
        {
            const ManaCost& b = line[m]->bill;
            if (b.hybrid_count > 0 || b.twobrid_count > 0 || b.phyrexian_count > 0) { continue; }   // pips with a choice
            int* dst[5] = { &late.white, &late.blue, &late.black, &late.red, &late.green };
            const int src[5] = { b.white, b.blue, b.black, b.red, b.green };
            bool moved = false;
            for (int c = 0; c < 5; ++c) { if (src[c] > 0 && (am & (1 << c)) == 0) { *dst[c] += src[c]; moved = true; } }
            if (b.colorless > 0 && (am & (1 << 5)) == 0) { late.colorless += b.colorless; moved = true; }
            if (moved) { any = true; late_fc = late_fc || line[m]->for_creature; }
        }
        if (!any) { continue; }
        ManaCost dem = late;
        bool fc2 = late_fc;
        for (std::size_t m = from; m <= e; ++m) { AddManaCost(dem, line[m]->bill); fc2 = fc2 || line[m]->for_creature; }
        ++R.calls;
        try
        {
            cur = se;
            if (!PayCounted(R, cur, dem, fc2)) { ++R.arrival_proofs; return false; }
        }
        catch (...) { R.error = true; return true; }
    }
    return true;
}

// The node cap (payer calls per backtrack) binds under a FINITE budget only (CapsOn), and in the human menu's drop
// probes (MenuProofScope), where a capped verdict is reported as unproven.
bool OverCap(Run& R)
{
    if ((!CapsOn() && t_menu_proof == 0) || R.calls < R.cap) { return false; }
    R.capped = true;
    return true;
}

// The realised path's step t (Run::path_pre / path_post), sized to the line on first use.
void PathAt(Run& R, std::size_t n, std::size_t t, const GameState& pre, GameState&& post)
{
    if (R.path_pre.size() != n) { R.path_pre.resize(n); R.path_post.resize(n); }
    R.path_pre[t] = pre;
    R.path_post[t] = std::move(post);
}
bool Dfs(Run& R, const std::vector<const Rec*>& line, std::size_t t, const GameState& a_pre, bool native_path,
         bool use_recorded, bool native_only)
{
    if (OverCap(R)) { return false; }
    const Rec& r = *line[t];
    const bool verbose = Verbose();
    if (t + 1 == line.size())
    {
        // A haste strand (MTG_LINE_PAYER_HASTE): the cast takes one tagged {C} first, exactly as the cast site does,
        // and the rest of its bill is what the payer pays; no tagged unit left -> this path fails.
        const GameState* base = &a_pre;
        const Rec* pr = &r;
        std::optional<Scratch> hb;
        if (R.haste_rec != nullptr)
        {
            hb.emplace();
            **hb = a_pre;
            ManaCost b = r.bill;
            if (!TakeHasteFloatForCreatureSpell(**hb, b)) { return false; }
            base = &**hb;
            pr = R.haste_rec;
        }
        Scratch xs;
        GameState& x = *xs;
        x = *base;
        const WorkMark wm;
        bool ok = Pay(x, *pr, R);
        R.stage[t] = 0;
        R.how[t].clear();
        if (!ok && !native_only && !R.error)
        {
            // The last cast: any enumerated payment that pays it (the first one found). Its root is this failed payment.
            RootPay rp;
            rp.known = true;
            wm.Into(rp);
            CKeySet keys;
            GenEnum g(R, *base, *pr, nullptr, keys, &rp);
            std::string h;
            if (g.Next(x, h)) { ok = true; R.stage[t] = 1; R.how[t] = h; R.last_float = true; }
        }
        if (ok)
        {
            if (verbose) { R.alt_taps[t] = TapNames(*base, x); }
            R.final_key = Key(x);
            PathAt(R, line.size(), t, *base, std::move(x));
        }
        return ok;
    }
    if (t < R.fixed)
    {
        // NC guard: a payment made before hidden information was revealed is not re-chosen after it (the replay keeps
        // the recorded payment, so the restart reaches the reveal unchanged: "back to the event, never past it").
        if (!(native_path && use_recorded)) { return false; }
        R.choice[t] = 0; R.how[t].clear(); R.stage[t] = 0;
        if (verbose) { R.alt_taps[t] = TapNames(a_pre, r.post); }
        if (!Dfs(R, line, t + 1, line[t + 1]->pre, true, use_recorded, native_only)) { return false; }
        PathAt(R, line.size(), t, a_pre, GameState(r.post));
        return true;
    }
    std::pair<std::size_t, std::vector<int>> memo{ t, Key(a_pre) };
    if (!native_only && R.dead.count(memo) != 0) { ++R.memo_hits; return false; }
    CKeySet keys;
    int idx = 0;
    // stage 0: the payer's own choice (or the recorded native payment) first; stage 1: the lazy generic enumeration.
    // The option and the board carried to the next cast are this depth's warm boards (Scratch).
    Scratch opt_s, next_s;
    GameState& opt = *opt_s;
    const bool recorded = native_path && use_recorded;
    const WorkMark wm;
    const bool have_first = PayerFirstInto(R, a_pre, r, recorded, opt);
    if (have_first) { (void)InsertCKey(keys, opt); }
    // The enumeration's root is stage 0's payment, still in `opt` when the enumeration's first Next() runs (stage 0 only
    // reads it), unless stage 0 used the recorded payment (RootPay).
    RootPay rp;
    if (!recorded && !R.error)
    {
        rp.known = true;
        rp.ok = have_first;
        rp.paid = &opt;
        wm.Into(rp);
    }
    std::unique_ptr<GenEnum> gen;
    for (int stage = 0; stage < (native_only ? 1 : 2); ++stage)
    {
        if (stage == 1) { gen = std::make_unique<GenEnum>(R, a_pre, r, &line[t + 1]->pre, keys, &rp); }
        for (std::size_t o = 0;; ++o, ++idx)
        {
            std::string how;
            bool float_move = false;
            if (stage == 0) { if (o >= (have_first ? 1u : 0u)) { break; } }   // opt already holds the first payment
            else if (!gen->Next(opt, how, &float_move)) { break; }
            const bool nat = stage == 0 && native_path && use_recorded && o == 0;
            const GameState* next = &line[t + 1]->pre;
            if (!nat)
            {
                std::string why;
                const Tx tx = CarryTo(opt, r, *line[t + 1], *next_s, &why);
                if (tx == Tx::Conflict) { ++R.conflicts; continue; }
                if (tx == Tx::Unmodeled) { ++R.unmod; R.unmod_why = why; continue; }
                if (!native_only && t + 2 < line.size())
                {
                    // MTG_LINE_PAYER_MEMO's dead-board skip: Dfs at t + 1 on a board this run already proved dead
                    // returns false at its own memo check (t + 1 is past the NC guard's fixed prefix: nothing before
                    // it is ever recorded dead), so the bound's payer calls on it decide nothing.
                    if (R.dead_skip && !R.dead.empty() && R.dead.count({ t + 1, Key(*next_s) }) != 0) { ++R.dead_skips; continue; }
                    if (!RestBound(R, line, t + 1, *next_s)) { ++R.bound_prunes; continue; }
                }
                next = &*next_s;
            }
            R.choice[t] = idx;
            R.how[t] = how;
            R.stage[t] = (stage == 1 && !float_move) ? 0 : stage;   // a pure hold-out is stage 0
            if (verbose) { R.alt_taps[t] = TapNames(a_pre, opt); }
            if (Dfs(R, line, t + 1, *next, nat, use_recorded, native_only))
            {
                PathAt(R, line.size(), t, a_pre, std::move(opt));
                return true;
            }
            if (R.capped || R.error) { return false; }
        }
        if (R.capped || R.error) { return false; }
    }
    if (!native_only && !R.capped) { R.dead.insert(std::move(memo)); }
    return false;
}
bool PathUsedFloat(const Run& R)
{
    for (int st : R.stage) { if (st == 1) { return true; } }
    return false;
}

std::string JStr(const std::string& s)
{
    std::string o = "\"";
    for (char c : s)
    {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (static_cast<unsigned char>(c) < 0x20) { o += ' '; }
        else { o += c; }
    }
    return o + "\"";
}

void Log(Stats& st, const char* ev, const Frame& f, const std::vector<const Rec*>& line, const char* res, const Run& R,
         long long us, const std::string& extra)
{
    std::FILE* o = Out();
    if (o == nullptr) { return; }
    if (st.lines_logged.fetch_add(1, std::memory_order_relaxed) >= 4000) { return; }
    const GameState& s = line.empty() ? *f.s : line.back()->pre;
    std::string j = std::string("{\"ev\":\"") + ev + "\",\"job\":" + JStr(escstats::t_job ? escstats::t_job : "-")
                  + ",\"ctx\":\"" + CtxName(f.ctx) + "\",\"gi\":" + std::to_string(escstats::t_gi) + ",\"seed\":" + std::to_string(s.game_seed)
                  + ",\"turn\":" + std::to_string(s.turn_number) + ",\"phase\":\"" + (f.pre_combat ? "m1" : "m2")
                  + "\",\"res\":\"" + res + "\",\"nodes\":" + std::to_string(R.calls) + ",\"us\":" + std::to_string(us)
                  + ",\"conflicts\":" + std::to_string(R.conflicts) + ",\"bound_prunes\":" + std::to_string(R.bound_prunes)
                  + ",\"line\":[";
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const Rec& r = *line[i];
        j += (i ? "," : "") + std::string("{\"card\":") + JStr(r.name) + ",\"bill\":" + JStr(r.bill.ToString());
        if (r.x >= 0) { j += ",\"x\":" + std::to_string(r.x); }
        if (r.done && r.ok) { j += ",\"native\":" + JStr(TapNames(r.pre, r.post)); }
        if (i < R.alt_taps.size() && !R.alt_taps[i].empty()) { j += ",\"alt\":" + JStr(R.alt_taps[i]); }
        if (i < R.choice.size() && R.choice[i] > 0) { j += ",\"opt\":" + std::to_string(R.choice[i]); }
        if (i < R.how.size() && !R.how[i].empty()) { j += ",\"how\":" + JStr(R.how[i]); }
        j += "}";
    }
    j += "]";
    if (!R.unmod_why.empty()) { j += ",\"unmod_why\":" + JStr(R.unmod_why); }
    j += extra + "}\n";
    std::lock_guard<std::mutex> lk(g_mu);
    std::fputs(j.c_str(), o);
}

long long Since(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
}

std::string UnmodeledIn(const std::vector<const Rec*>& line)
{
    for (const Rec* r : line) { if (!r->unmodeled.empty()) { return r->name + ":" + r->unmodeled; } }
    for (const Rec* r : line)
    { if (!NumbersUnique(r->pre) || (r->done && r->ok && !NumbersUnique(r->post))) { return "duplicate-numbers"; } }
    return std::string();
}

void InitRun(Run& R, std::size_t n)
{
    R.cap = NodeCap();
    R.alt_taps.assign(n, std::string());
    R.choice.assign(n, 0);
    R.stage.assign(n, 0);
    R.how.assign(n, std::string());
    R.path_pre.clear();    // sized by the first realised step (PathAt): an exhausted run never builds n boards
    R.path_post.clear();
}

// HIDDEN INFORMATION SINCE THE APPLY'S ENTRY (NC soundness of a restart). A restart rewinds the apply -- in the real game
// too -- and replays it with payments a trial run chose. If that trial saw hidden information, a non-clairvoyant player
// has taken a move back. Bits: 1 our library lost cards (a draw, a dig, a mill), 2 our library changed otherwise (a
// look that left a known top, a scry, a shuffle: Library::operator== compares the known-top / bottom flags too, and a
// library search's shuffle bumps search_count), 4 an opponent's library changed, 8 a coin flip happened.
int HiddenKinds(const GameState& e, const GameState& n)
{
    int m = 0;
    const int a = n.active_player_index;
    const Library& le = e.players[a].library;
    const Library& ln = n.players[a].library;
    if (ln.size() < le.size()) { m |= 1; }
    else if (!(ln == le) || n.search_count != e.search_count) { m |= 2; }
    if (!(n.players[1 - a].library == e.players[1 - a].library) || !(n.opponent2_library == e.opponent2_library)) { m |= 4; }
    if (n.coin_flip_events_by_card != e.coin_flip_events_by_card) { m |= 8; }
    return m;
}
// The guard: non-clairvoyant search (MTG_NC_SEARCH) and human play (the viewer). Clairvoyant play is untouched (its
// search already sees the library), so its games stay byte-identical. USER 2026-12-24: under NC a restart past hidden
// information is legitimate only when the payment choice does not depend on the revealed outcome (the world-robust
// choice, to come); until then native's drop stands.
// MTG_LINE_PAYER_NC_GUARD (DEFAULT ON; =0 lifts it -- measurement only, to show the guard's effect in an NC A/B).
bool NcGuardOn()
{
    static const bool v = EnvOn("MTG_LINE_PAYER_NC_GUARD", true);
    return v && (t_nc_force >= 0 ? t_nc_force != 0 : (NcSearchOn() || HumanPlayActive()));
}
// Counts a realised restart's hidden kinds (measurement; the guard itself is the fixed prefix, HookA).
void HiddenCount(const LiveState* ls, const GameState* now)
{
    if (ls == nullptr || ls->entry == nullptr || now == nullptr) { return; }
    const int h = HiddenKinds(*ls->entry, *now);
    if (h == 0) { return; }
    Stats& st = S();
    st.h_any.fetch_add(1, std::memory_order_relaxed);
    if (h & 1) { st.h_draw.fetch_add(1, std::memory_order_relaxed); }
    if (h & 2) { st.h_look.fetch_add(1, std::memory_order_relaxed); }
    if (h & 4) { st.h_opp.fetch_add(1, std::memory_order_relaxed); }
    if (h & 8) { st.h_flip.fetch_add(1, std::memory_order_relaxed); }
}

// ---- THE HOOK-A VERDICT MEMO (MTG_LINE_PAYER_MEMO; LinePayProbe.h) ---------------------------------------------
// HookA's verdict is a function of its INPUT: the line's records (each cast's mana snapshot before its payment, the
// snapshot after it for every cast but the last -- the last record's `post` is never read -- its bill, the paying
// spell, the sacrifice victim, for_creature), the haste demand, the NC guard's fixed prefix, the caps (CapsOn: the
// thread's g_unbudgeted_play; the node cap), and the payer's thread context (PayContextDigest plus the line-keep and
// line-sequence context it does not fold). The backtracker reads nothing else: its payer calls run on copies of those
// snapshots (TapForCostDirect), its delta model (Transfer) and bound (RestBound) read the same snapshots, and its own
// state (Run) starts empty. So a second call with an equal input reaches the same verdict, and the verdict of the
// backtrack proper (exhausted, capped -- never an error) is memoised per game; a realisation with its payments (Win). The memo is consulted only once the root bound has passed: a root-infeasible line (most walk drops) costs the
// bound's one summed payment, which is cheaper than a lookup, so it is recomputed every time.
// The key is EXACT on everything but the thread context: the snapshots are interned per game (a cheap hash buckets
// them, GameState::operator== decides; each record caches its id until it is rewritten or the store changes), so two
// records match only if their boards are equal field for field; the bill, the spell (Card::operator==) and the flags
// are compared directly; the context is a 64-bit digest (as the refine memo's, ManaOracle.cpp RefinePayment).
// MTG_LINE_PAYER_MEMO_VERIFY=1 recomputes every hit and counts (and prints) a verdict that differs. A hit skips the
// backtracker's counted payer calls (workctr::kPay), so budgeted play may move: a sound identity fold that re-prices
// the search (CLAUDE.md, "COLLAPSE WASTED SEARCH UNCONDITIONALLY").
// Bounded: past MTG_LINE_PAYER_MEMO_MB (default 256) of stored snapshots in one game a thread's memo starts over
// (emptied, then refilled); cleared at every game start (TurnSolver::ClearPerGameCaches) and swapped aside for an
// observer (ObserverIsolationScope).
namespace memo
{
inline thread_local int t_force = -1;   // test seam (MemoForce): >= 0 pins MTG_LINE_PAYER_MEMO on this thread
inline thread_local int t_verify_force = -1;
bool On()
{
    static const bool v = EnvOn("MTG_LINE_PAYER_MEMO", true);   // DEFAULT ON; =0 disables (byte-identical to before)
    return t_force >= 0 ? t_force != 0 : v;
}
bool VerifyOn()
{
    static const bool v = EnvOn("MTG_LINE_PAYER_MEMO_VERIFY");   // DIAGNOSTIC, default off
    return t_verify_force >= 0 ? t_verify_force != 0 : v;
}
// The dead-board skip in Dfs (Run::dead_skip): DIAGNOSTIC sub-switch, read only with the memo on (DEFAULT ON; =0 off).
bool DeadSkipOn() { static const bool v = EnvOn("MTG_LINE_PAYER_MEMO_DEADSKIP", true); return v; }
std::size_t ByteCap()
{
    static const std::size_t v = static_cast<std::size_t>(std::max(1, EnvInt("MTG_LINE_PAYER_MEMO_MB", 256))) << 20;
    return v;
}
std::uint64_t Mix(std::uint64_t h, std::uint64_t v)
{
    h ^= v + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2);
    return h * 0xBF58476D1CE4E5B9ULL;
}
// A bucket hash of a snapshot (equal boards hash equal; operator== decides). The fields a payment moves.
std::uint64_t SnapHash(const GameState& s)
{
    std::uint64_t h = Mix(0x11AE9A7ull, s.battlefield.size());
    for (const Permanent& p : s.battlefield)
    {
        h = Mix(h, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.card.m_number)) << 8) | (p.tapped ? 1u : 0u)
                   | (static_cast<std::uint64_t>(p.controller_index & 3) << 1));
        h = Mix(h, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.storage_counters)) << 32)
                   | static_cast<std::uint32_t>(p.charge_counters));
    }
    int v[11];
    for (const ManaPool* p : { &s.floating_mana, &s.floating_creature_mana, &s.floating_bigspell_mana })
    { PoolInts(*p, v); for (int x : v) { h = Mix(h, static_cast<std::uint32_t>(x)); } }
    h = Mix(h, static_cast<std::uint32_t>(s.floating_haste_c));
    for (const Player& pl : s.players)
    {
        h = Mix(h, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(pl.life)) << 32)
                   | static_cast<std::uint32_t>(pl.energy_counters));
        h = Mix(h, (pl.hand.size() << 20) ^ pl.graveyard.size());
    }
    return Mix(h, static_cast<std::uint64_t>(s.active_player_index) | (static_cast<std::uint64_t>(s.turn_number) << 8));
}
// What a stored snapshot holds on the heap, roughly (the byte cap).
std::size_t SnapBytes(const GameState& s)
{
    std::size_t b = sizeof(GameState) + s.battlefield.size() * sizeof(Permanent);
    for (const Player& pl : s.players) { b += (pl.hand.size() + pl.graveyard.size()) * sizeof(Card); }
    return b;
}
struct RecK
{
    std::uint32_t pre = 0, post = 0;   // interned snapshot ids (post: kNone for the line's last cast)
    ManaCost bill;
    Card spell;
    int sac = 0;
    bool fc = false;
};
constexpr std::uint32_t kNone = 0xFFFFFFFFu;
struct Entry
{
    std::uint64_t ctx = 0;
    std::uint32_t flags = 0;
    std::vector<RecK> recs;
    char verdict = 0;   // 'x' exhausted, 'c' capped, 'y' realised (Win)
    int win = -1;       // 'y' only: MemoStore::wins
};
// THE REALISED HALF OF THE MEMO (2027-01-02). A realised verdict is the same function of the same input, and a slow game
// asks it far more often than a negative one: Extra Turns s3003 gi52 made 77,096 realised walks, 412 payer calls each,
// for a few dozen distinct lines. So the realised path (Run::path_pre / path_post, what the restart pins) is kept too.
// Unlike a negative hit, a hit here REPLAYS the walk's work counters (workctr), so the priced meters read what they read
// before and play does not move. A walk whose every payment was one payer call with nothing nested counts the same each
// time and is served from its first repeat. A nested one (the payment refine's verification payments) counts less once
// the payer's own tables hold it (RootPay), so it is walked until two walks in a row counted the same, then served.
// Kept small: a payment as what it changed on the board it was made on (PayDelta), a board as how the walk reached it
// (the line's own snapshot, or CarryTo of the step before). Whatever either does not reproduce exactly is kept whole.
struct PermPatch
{
    int idx = 0, storage = 0, charge = 0, depl = -1;
    bool tapped = false;
    decltype(Permanent::mana_flex) flex{};
    decltype(Permanent::mana_tap_mark) mark{};
    decltype(Permanent::pay_sac_eaten) eaten{};
    decltype(Permanent::mana_tap_life_loss) life_loss{};
};
struct PayDelta
{
    std::vector<PermPatch> set;
    std::vector<int> gone;        // indices on the board before the payment, ascending
    ManaPool pool[3];
    int haste = 0, life[2] = {}, energy[2] = {};
    std::unique_ptr<GameState> full;
};
void ApplyPatch(const PayDelta& d, const GameState& pre, GameState& out)
{
    if (d.full) { out = *d.full; return; }
    out = pre;
    for (const PermPatch& q : d.set)
    {
        Permanent& t = out.battlefield[static_cast<std::size_t>(q.idx)];
        t.tapped = q.tapped; t.storage_counters = q.storage; t.charge_counters = q.charge;
        t.mana_flex = q.flex; t.mana_tap_mark = q.mark; t.pay_sac_eaten = q.eaten; t.mana_tap_life_loss = q.life_loss;
        if (q.depl >= 0) { SetDepl(t, q.depl); }
    }
    for (auto it = d.gone.rbegin(); it != d.gone.rend(); ++it) { out.battlefield.erase(out.battlefield.begin() + *it); }
    out.floating_mana = d.pool[0]; out.floating_creature_mana = d.pool[1]; out.floating_bigspell_mana = d.pool[2];
    out.floating_haste_c = d.haste;
    for (int k = 0; k < 2; ++k) { out.players[k].life = d.life[k]; out.players[k].energy_counters = d.energy[k]; }
}
void MakePatch(const GameState& pre, const GameState& post, PayDelta& d)
{
    std::size_t j = 0;
    for (std::size_t i = 0; i < pre.battlefield.size(); ++i)
    {
        const Permanent& a = pre.battlefield[i];
        if (j >= post.battlefield.size() || post.battlefield[j].card.m_number != a.card.m_number)
        { d.gone.push_back(static_cast<int>(i)); continue; }
        const Permanent& b = post.battlefield[j++];
        if (b == a) { continue; }
        PermPatch q;
        q.idx = static_cast<int>(i); q.storage = b.storage_counters; q.charge = b.charge_counters; q.depl = Depl(b);
        q.tapped = b.tapped; q.flex = b.mana_flex; q.mark = b.mana_tap_mark; q.eaten = b.pay_sac_eaten;
        q.life_loss = b.mana_tap_life_loss;
        d.set.push_back(q);
    }
    d.pool[0] = post.floating_mana; d.pool[1] = post.floating_creature_mana; d.pool[2] = post.floating_bigspell_mana;
    d.haste = post.floating_haste_c;
    for (int k = 0; k < 2; ++k) { d.life[k] = post.players[k].life; d.energy[k] = post.players[k].energy_counters; }
    Scratch t;
    ApplyPatch(d, pre, *t);
    if (!(*t == post)) { d.full = std::make_unique<GameState>(post); }
}
struct WinStep
{
    char pre = 'l';                      // 'l' the line's own snapshot, 'c' carried from the step before, 'f' kept whole
    bool native = false;                 // the payment is the recorded one (the line's own snapshot after it)
    std::unique_ptr<GameState> full_pre;
    PayDelta pay;
};
struct Win
{
    std::vector<WinStep> steps;
    std::vector<int> stage;
    bool last_float = false;
    int calls = 0;
    RootPay work;                       // the replayed counter deltas (dn / dr)
    bool steady = false;                // `work` is what a repeat counts: served from here on
};
// An interning pool of one part of a snapshot: a cheap hash buckets, operator== decides.
template <class T> struct PartPool
{
    std::deque<T> v;
    std::unordered_multimap<std::uint64_t, std::uint32_t> idx;
    int Id(const T& x, std::uint64_t h, bool add, std::size_t& bytes)
    {
        const auto [b, e] = idx.equal_range(h);
        for (auto it = b; it != e; ++it) { if (v[it->second] == x) { return static_cast<int>(it->second); } }
        if (!add) { return -1; }
        v.push_back(x);
        idx.emplace(h, static_cast<std::uint32_t>(v.size() - 1));
        bytes += sizeof(T) + 48;
        return static_cast<int>(v.size() - 1);
    }
    void Clear() { v.clear(); idx.clear(); }
};
struct PartsHash
{
    std::size_t operator()(const std::vector<std::uint32_t>& k) const
    {
        std::uint64_t h = 0x3C6EF372FE94F82BULL ^ k.size();
        for (std::uint32_t x : k) { h = Mix(h, x); }
        return static_cast<std::size_t>(h);
    }
};
// The store's generation: a record's cached snapshot id (Rec::mg_pre / mg_post) is valid only while it matches, so
// every Clear and observer swap bumps it.
inline thread_local std::uint64_t t_gen = 1;
struct MemoStore
{
    // A snapshot is interned BY PARTS: its permanents and its cards each once, the rest of the state (`bodies`: the zones
    // emptied), and the list of part ids. Two snapshots are equal exactly when their lists are. A line's snapshots differ
    // in a few permanents, and a whole one is ~12 KB.
    PartPool<GameState> bodies;
    PartPool<Permanent> perms;
    PartPool<Card> cards;
    std::vector<std::size_t> snap_bytes;   // per snapshot: what it holds whole (SnapBytes), the negative half's unit
    std::unordered_map<std::vector<std::uint32_t>, std::uint32_t, PartsHash> snap_idx;
    std::vector<Entry> entries;
    std::unordered_multimap<std::uint64_t, std::uint32_t> entry_idx;
    std::size_t bytes = 0;
    // The realised half has its own byte count and cap (WinByteCap), so it never moves the negative half's: a snapshot
    // is charged to `bytes` when a negative entry first names it (`counted`), to `win_bytes` (what its parts add) when a win interned it.
    std::vector<Win> wins;
    std::vector<char> counted;   // per snapshot: in `bytes`
    std::size_t win_bytes = 0;
    void Clear()
    {
        bodies.Clear(); perms.Clear(); cards.Clear(); snap_bytes.clear(); snap_idx.clear();
        entries.clear(); entry_idx.clear(); bytes = 0; ++t_gen;
        wins.clear(); counted.clear(); win_bytes = 0;
    }
};
inline thread_local MemoStore t_store;
// Per-thread totals (the exit report sums them; the unit test reads this thread's).
struct Counts
{
    long long lookups = 0, hits = 0, stores = 0, full = 0, verified = 0, bad = 0, dead_skips = 0,
              win_hits = 0, win_stores = 0, win_full = 0, win_work_bad = 0;
};
inline thread_local Counts t_counts;
std::mutex g_counts_mu;
Counts g_counts_total;   // under g_counts_mu: the totals of exited threads
struct CountsFlush
{
    ~CountsFlush()
    {
        std::lock_guard<std::mutex> lk(g_counts_mu);
        const Counts& c = t_counts;
        g_counts_total.lookups += c.lookups; g_counts_total.hits += c.hits; g_counts_total.stores += c.stores;
        g_counts_total.full += c.full; g_counts_total.verified += c.verified; g_counts_total.bad += c.bad;
        g_counts_total.dead_skips += c.dead_skips;
        g_counts_total.win_hits += c.win_hits; g_counts_total.win_stores += c.win_stores;
        g_counts_total.win_full += c.win_full; g_counts_total.win_work_bad += c.win_work_bad;
    }
};
inline thread_local CountsFlush t_counts_flush;   // touched by Lookup so each counting thread registers its flush
// The snapshot's part ids into `k`; false when `add` is off and a part is not in the store. The zones are swapped out of
// the (non-const: a record's own) snapshot while the rest of it is hashed and compared, and back.
bool SnapParts(const GameState& s, bool add, std::vector<std::uint32_t>& k, std::size_t& bytes)
{
    GameState& m = const_cast<GameState&>(s);
    std::vector<Permanent> bf;
    std::vector<Card> z[5];
    std::vector<Card>* const zones[5] = { &m.players[0].hand, &m.players[1].hand, &m.players[0].graveyard,
                                          &m.players[1].graveyard, &m.exile };
    struct Back
    {
        std::vector<Permanent>&a, &b; std::vector<Card>* const* p; std::vector<Card>* q;
        void Swap() { std::swap(a, b); for (int i = 0; i < 5; ++i) { std::swap(*p[i], q[i]); } }
        ~Back() { Swap(); }
    } back{ m.battlefield, bf, zones, z };
    back.Swap();
    k.clear();
    k.reserve(bf.size() + z[0].size() + z[1].size() + z[2].size() + z[3].size() + z[4].size() + 7);
    std::uint64_t hb = Mix(0xB0D1E5ull, static_cast<std::uint64_t>(s.turn_number));
    int v[11];
    for (const ManaPool* p : { &s.floating_mana, &s.floating_creature_mana, &s.floating_bigspell_mana })
    { PoolInts(*p, v); for (int x : v) { hb = Mix(hb, static_cast<std::uint32_t>(x)); } }
    for (const Player& pl : s.players) { hb = Mix(hb, static_cast<std::uint32_t>(pl.life)); }
    hb = Mix(hb, static_cast<std::uint32_t>(s.spells_cast_this_turn));
    int id = t_store.bodies.Id(m, hb, add, bytes);
    if (id < 0) { return false; }
    k.push_back(static_cast<std::uint32_t>(id));
    k.push_back(static_cast<std::uint32_t>(bf.size()));
    for (const Permanent& p : bf)
    {
        std::uint64_t hp = Mix(static_cast<std::uint32_t>(p.card.m_number), (p.tapped ? 1u : 0u) | (static_cast<std::uint64_t>(p.controller_index & 3) << 1));
        hp = Mix(hp, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.storage_counters)) << 32)
                     | static_cast<std::uint32_t>(p.charge_counters));
        hp = Mix(hp, static_cast<std::uint32_t>(p.damage) | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.temp_power_bonus)) << 20)
                     | (p.entered_this_turn ? std::uint64_t{ 1 } << 63 : 0));
        for (const Counter& q : p.counters) { hp = Mix(hp, (static_cast<std::uint64_t>(q.type) << 32) | static_cast<std::uint32_t>(q.count)); }
        id = t_store.perms.Id(p, hp, add, bytes);
        if (id < 0) { return false; }
        k.push_back(static_cast<std::uint32_t>(id));
    }
    for (const std::vector<Card>& c : z)
    {
        k.push_back(static_cast<std::uint32_t>(c.size()));
        for (const Card& q : c)
        {
            id = t_store.cards.Id(q, Mix(0xCA2Dull, static_cast<std::uint32_t>(q.m_number)), add, bytes);
            if (id < 0) { return false; }
            k.push_back(static_cast<std::uint32_t>(id));
        }
    }
    return true;
}
int FindSnap(const GameState& s)
{
    thread_local std::vector<std::uint32_t> k;
    std::size_t unused = 0;
    if (!SnapParts(s, false, k, unused)) { return -1; }
    const auto it = t_store.snap_idx.find(k);
    return it == t_store.snap_idx.end() ? -1 : static_cast<int>(it->second);
}
// A record snapshot's interned id (its cached one when still valid), or -1 when the store does not hold it.
int SnapId(const GameState& s, std::uint64_t& gen, std::uint32_t& id)
{
    if (gen == t_gen) { return static_cast<int>(id); }
    const int i = FindSnap(s);
    if (i >= 0) { gen = t_gen; id = static_cast<std::uint32_t>(i); }
    return i;
}
std::size_t WinByteCap() { return ByteCap() / 4; }
// `win`: interned for a realised entry (charged to MemoStore::win_bytes, not to the negative half's `bytes`).
std::uint32_t InternSnap(const GameState& s, std::uint64_t& gen, std::uint32_t& id, bool win = false)
{
    const auto charge = [win](const GameState& g, std::uint32_t i)
    {
        if (win || t_store.counted[i] != 0) { return; }
        t_store.counted[i] = 1;
        t_store.bytes += SnapBytes(g);
    };
    if (gen == t_gen) { charge(s, id); return id; }
    thread_local std::vector<std::uint32_t> k;
    std::size_t added = 0;
    (void)SnapParts(s, true, k, added);
    const auto [it, fresh] = t_store.snap_idx.emplace(k, static_cast<std::uint32_t>(t_store.snap_bytes.size()));
    if (fresh)
    {
        t_store.snap_bytes.push_back(SnapBytes(s));
        t_store.counted.push_back(0);
        added += k.size() * sizeof(std::uint32_t) + 64;
    }
    if (win) { t_store.win_bytes += added; }
    const std::uint32_t i = it->second;
    gen = t_gen;
    id = static_cast<std::uint32_t>(i);
    charge(s, id);
    return id;
}
// The payer's thread context HookA's payments read: PayContextDigest, plus the line-keep / line-sequence context it
// does not fold (read by rungs of TapForCostDirect), the line-keep rung's retirement, the playout flag and the caps.
std::uint64_t CtxDigest()
{
    std::uint64_t h = Mix(0xC7D16E57ull, PayContextDigest());
    h = Mix(h, static_cast<std::uint32_t>(g_line_keep_bound));
    h = Mix(h, static_cast<std::uint32_t>(g_line_reducer_credit));
    h = Mix(h, static_cast<std::uint32_t>(g_line_noncreature_mv));
    h = Mix(h, static_cast<std::uint32_t>(g_line_noncreature_left));
    h = Mix(h, static_cast<std::uint32_t>(g_line_haste_takers));
    h = Mix(h, static_cast<std::uint32_t>(t_pay_self_tap_src));
    h = Mix(h, (g_line_hold_has_acts ? 1u : 0u) | (g_line_unseen_carried ? 2u : 0u)
               | (TurnSolver::InRolloutPlayout() ? 4u : 0u) | (CapsOn() ? 8u : 0u) | (t_suppress_lrk > 0 ? 16u : 0u)
               | (t_menu_proof > 0 ? 32u : 0u)
               | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(NodeCap())) << 8));
    if (const LineSeq* q = g_line_seq; q != nullptr)
    {
        h = Mix(h, 0x5E9u | (q->valid ? 0x10000u : 0u));
        h = Mix(h, static_cast<std::uint32_t>(q->next));
        h = Mix(h, q->order.size());
        for (int o : q->order) { h = Mix(h, static_cast<std::uint32_t>(o)); }
        if (q->acts != nullptr)
        {
            const LineSeqView acts = LineSeqActs(*q);
            h = Mix(h, acts.size());
            for (std::size_t i = 0; i < acts.size(); ++i)
            {
                const Action& a = acts[i];
                h = Mix(h, static_cast<std::uint64_t>(a.kind) | (a.free_cast ? 0x100u : 0u) | (a.alt_cost ? 0x200u : 0u)
                           | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(a.hand_index)) << 16));
                h = Mix(h, reinterpret_cast<std::uintptr_t>(&a.card_name.str()));   // interned: one address per name
                h = Mix(h, reinterpret_cast<std::uintptr_t>(a.def));
                h = Mix(h, ManaCostDigest(a.cost));
            }
        }
    }
    return h;
}
// One HookA call's key: the context, the flags and the records' interned snapshot ids (2 per record, the last
// record's post kNone), complete only when every snapshot is already interned.
struct MKey
{
    std::uint64_t ctx = 0, h = 0;
    std::uint32_t flags = 0;
    std::vector<std::uint32_t> ids;
    bool have_ids = false;
    int win = -1;   // Lookup's 'y': the realised entry
};
std::uint64_t EntryHash(const MKey& k, const std::vector<const Rec*>& line)
{
    std::uint64_t h = Mix(Mix(0xE9721ull, k.ctx), k.flags);
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        h = Mix(h, (static_cast<std::uint64_t>(k.ids[2 * i]) << 32) | k.ids[2 * i + 1]);
        h = Mix(h, ManaCostDigest(line[i]->bill));
        h = Mix(h, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(line[i]->spell.m_number)) << 32)
                   | (static_cast<std::uint32_t>(line[i]->sac_victim) << 1) | (line[i]->for_creature ? 1u : 0u));
    }
    return h;
}
bool SameRecs(const Entry& en, const MKey& k, const std::vector<const Rec*>& line)
{
    if (en.recs.size() != line.size()) { return false; }
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const RecK& a = en.recs[i];
        const Rec& b = *line[i];
        if (a.pre != k.ids[2 * i] || a.post != k.ids[2 * i + 1] || a.sac != b.sac_victim || a.fc != b.for_creature
            || !(a.bill == b.bill) || !(a.spell == b.spell))
        { return false; }
    }
    return true;
}
// The memoised verdict of `line` (0 when none). Fills `k` for Put.
char Lookup(const std::vector<const Rec*>& line, bool haste, std::size_t fixed, MKey& k)
{
    (void)&t_counts_flush;
    ++t_counts.lookups;
    const std::size_t n = line.size();
    k.ctx = CtxDigest();
    k.flags = (haste ? 1u : 0u) | (static_cast<std::uint32_t>(fixed) << 1);
    k.ids.assign(2 * n, kNone);
    k.have_ids = false;
    for (std::size_t i = 0; i < n; ++i)
    {
        const Rec& r = *line[i];
        const int a = SnapId(r.pre, r.mg_pre, r.mi_pre);
        if (a < 0) { return 0; }
        k.ids[2 * i] = static_cast<std::uint32_t>(a);
        if (i + 1 < n)
        {
            const int b = SnapId(r.post, r.mg_post, r.mi_post);
            if (b < 0) { return 0; }
            k.ids[2 * i + 1] = static_cast<std::uint32_t>(b);
        }
    }
    k.have_ids = true;
    k.h = EntryHash(k, line);
    const auto [b, e] = t_store.entry_idx.equal_range(k.h);
    for (auto it = b; it != e; ++it)
    {
        const Entry& en = t_store.entries[it->second];
        if (en.ctx != k.ctx || en.flags != k.flags || !SameRecs(en, k, line)) { continue; }
        if (en.verdict == 'y') { k.win = en.win; } else { ++t_counts.hits; }
        return en.verdict;
    }
    return 0;
}
void Put(const std::vector<const Rec*>& line, MKey& k, char verdict)
{
    const bool win = verdict == 'y';
    if (!win && t_store.bytes >= ByteCap()) { ++t_counts.full; t_store.Clear(); k.have_ids = false; }   // full: start over
    const std::size_t n = line.size();
    if (!k.have_ids)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            const Rec& r = *line[i];
            k.ids[2 * i] = InternSnap(r.pre, r.mg_pre, r.mi_pre, win);
            k.ids[2 * i + 1] = i + 1 < n ? InternSnap(r.post, r.mg_post, r.mi_post, win) : kNone;
        }
        k.have_ids = true;
        k.h = EntryHash(k, line);
    }
    else if (!win)
    {
        // every snapshot already interned: one a win interned is this half's from now on (MemoStore::counted)
        for (std::uint32_t id : k.ids)
        {
            if (id == kNone || t_store.counted[id] != 0) { continue; }
            t_store.counted[id] = 1;
            t_store.bytes += t_store.snap_bytes[id];
        }
    }
    Entry en;
    en.ctx = k.ctx;
    en.flags = k.flags;
    en.verdict = verdict;
    en.recs.resize(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        RecK& rk = en.recs[i];
        rk.pre = k.ids[2 * i]; rk.post = k.ids[2 * i + 1];
        rk.bill = line[i]->bill; rk.spell = line[i]->spell; rk.sac = line[i]->sac_victim; rk.fc = line[i]->for_creature;
    }
    if (win) { en.win = k.win; }
    (win ? t_store.win_bytes : t_store.bytes) += sizeof(Entry) + n * sizeof(RecK);
    t_store.entry_idx.emplace(k.h, static_cast<std::uint32_t>(t_store.entries.size()));
    t_store.entries.push_back(std::move(en));
    ++(win ? t_counts.win_stores : t_counts.stores);
}
bool SameWork(const RootPay& a, const RootPay& b)
{
    for (int i = 0; i < workctr::kKinds; ++i) { if (a.dn[i] != b.dn[i] || a.dr[i] != b.dr[i]) { return false; } }
    return true;
}
bool PlainWork(const RootPay& w, const Run& R, long long pays)   // nothing counted but the walk's own un-nested payments
{
    if (R.nested) { return false; }
    for (int i = 0; i < workctr::kKinds; ++i) { if (w.dn[i] != (i == workctr::kPay ? pays : 0)) { return false; } }
    return true;
}
// The realised path of `w` on the line it was stored for (boards equal to `line`'s by the key).
void Rebuild(const Win& w, const std::vector<const Rec*>& line, std::vector<GameState>& pre, std::vector<GameState>& post)
{
    const std::size_t n = w.steps.size();
    pre.resize(n);
    post.resize(n);
    for (std::size_t t = 0; t < n; ++t)
    {
        const WinStep& q = w.steps[t];
        if (q.pre == 'f') { pre[t] = *q.full_pre; }
        else if (q.pre == 'c') { (void)CarryTo(post[t - 1], *line[t - 1], *line[t], pre[t], nullptr); }
        else { pre[t] = line[t]->pre; }
        if (q.native) { post[t] = line[t]->post; } else { ApplyPatch(q.pay, pre[t], post[t]); }
    }
}
void PutWin(const std::vector<const Rec*>& line, MKey& k, const Run& R, const RootPay& work, int calls, long long pays)
{
    if (workctr::t_mute != 0) { return; }   // a muted run counts nothing: not the counts to replay
    if (t_store.win_bytes >= WinByteCap()) { ++t_counts.win_full; return; }
    Win w;
    const std::size_t n = line.size();
    w.steps.resize(n);
    for (std::size_t t = 0; t < n; ++t)
    {
        WinStep& q = w.steps[t];
        t_store.win_bytes += sizeof(WinStep);
        if (!(R.path_pre[t] == line[t]->pre))
        {
            q.pre = 'f';
            if (t > 0)
            {
                Scratch c;
                if (CarryTo(R.path_post[t - 1], *line[t - 1], *line[t], *c, nullptr) == Tx::Ok && *c == R.path_pre[t]) { q.pre = 'c'; }
            }
            if (q.pre == 'f')
            {
                q.full_pre = std::make_unique<GameState>(R.path_pre[t]);
                t_store.win_bytes += SnapBytes(R.path_pre[t]);
            }
        }
        q.native = t + 1 < n && R.path_post[t] == line[t]->post;
        if (q.native) { continue; }
        MakePatch(R.path_pre[t], R.path_post[t], q.pay);
        t_store.win_bytes += q.pay.set.size() * sizeof(PermPatch) + (q.pay.full ? SnapBytes(*q.pay.full) : 0);
    }
    w.stage = R.stage; w.last_float = R.last_float;
    w.work = work; w.calls = calls; w.steady = PlainWork(work, R, pays);
    k.win = static_cast<int>(t_store.wins.size());
    t_store.wins.push_back(std::move(w));
    Put(line, k, 'y');
}
bool SamePath(const Win& w, const std::vector<const Rec*>& line, const Run& R)
{
    if (w.steps.size() != R.path_pre.size() || w.stage != R.stage || w.last_float != R.last_float) { return false; }
    std::vector<GameState> pre, post;
    Rebuild(w, line, pre, post);
    for (std::size_t i = 0; i < pre.size(); ++i)
    { if (!(pre[i] == R.path_pre[i]) || !(post[i] == R.path_post[i])) { return false; } }
    return true;
}
// MTG_LINE_PAYER_MEMO_VERIFY: the full run of a realised walk the memo holds must end on the same path.
void CheckWin(const Win& w, const std::vector<const Rec*>& line, const Run& R, bool ok, const RootPay& work)
{
    ++t_counts.verified;
    if (w.steady && !SameWork(w.work, work)) { ++t_counts.win_work_bad; }
    if ((!ok || !SamePath(w, line, R)) && t_counts.bad++ < 20)
    {
        std::fprintf(stderr, "[linepay-memo] MISMATCH job=%s gi=%d memo=realised fresh=%s\n",
                     escstats::t_job != nullptr ? escstats::t_job : "-", escstats::t_gi, ok ? "another path" : "none");
    }
}
const char* VerdictRes(char v) { return v == 'r' ? "root-infeasible" : v == 'c' ? "capped" : "exhausted"; }
struct Report
{
    ~Report()
    {
        if (!On()) { return; }
        std::lock_guard<std::mutex> lk(g_counts_mu);
        const Counts c = g_counts_total;   // every thread's, flushed at its exit (the main thread's before statics die)
        std::fprintf(stderr, "[linepay-memo] lookups=%lld hits=%lld stores=%lld full=%lld verified=%lld mismatch=%lld"
                     " dead_skips=%lld win_hits=%lld win_stores=%lld win_full=%lld win_work_mismatch=%lld\n",
                     c.lookups, c.hits, c.stores, c.full, c.verified, c.bad, c.dead_skips, c.win_hits, c.win_stores,
                     c.win_full, c.win_work_bad);
    }
} g_memo_report;
}   // namespace memo

// HOOK A: a dropped cast. The line is the frame's paid casts before it, then it.
// `haste`: `dropped` PAID but is a haste strand (MTG_LINE_PAYER_HASTE, CastPost): the line is realised only if that cast
// also takes a tagged {C}.
void HookA(Frame& f, Rec& dropped, bool haste = false)
{
    Stats& st = S();
    (haste ? st.hs_strands : st.drops).fetch_add(1, std::memory_order_relaxed);
    if (!ProbeOn() && (f.live == nullptr || !f.live->allow)) { return; }   // live, not restartable: nothing to count
    std::vector<const Rec*> line;
    bool after_drop = false;
    // A demand walk (kind 3): the line is the apply's paid casts (through the opener), then the rest's.
    Frame* const parent = (f.live != nullptr && f.live->kind == 3) ? f.live->parent : nullptr;
    std::size_t nparent = 0;
    if (parent != nullptr)
    {
        for (const Rec& r : parent->recs)
        {
            if (!r.done) { continue; }
            if (!r.ok) { after_drop = true; continue; }
            line.push_back(&r);
        }
        nparent = line.size();
        if (nparent == 0) { return; }
    }
    for (const Rec& r : f.recs)
    {
        if (&r == &dropped) { break; }
        if (!r.done) { continue; }
        if (!r.ok) { after_drop = true; continue; }
        line.push_back(&r);
    }
    line.push_back(&dropped);
    if (after_drop) { st.a_after_drop.fetch_add(1, std::memory_order_relaxed); }
    // FLOAT-FUNDED: the line's earlier casts tapped nothing (the whole-turn prepay, BatchPrepayMainCasts, made their
    // mana up front); and FLOAT-PRE: mana floated before the line's first cast.
    // The per-event line's text is built only when the lines are written (Out); Log drops it otherwise. Both stats are
    // printed by the probe's summary only (Report), so a live-only run skips them (and the boards they read may be
    // snapless: SnapSkipOk).
    const bool logging = Out() != nullptr;
    bool float_line = false, float_pre = false;
    if (ProbeOn() || logging)
    {
        float_line = line.size() > 1;
        for (std::size_t i = 0; i + 1 < line.size(); ++i)
        { if (!TappedBy(line[i]->pre, line[i]->post).empty()) { float_line = false; break; } }
        float_pre = line[0]->pre.floating_mana.Total() + line[0]->pre.floating_creature_mana.Total() > 0;
        if (float_line) { st.a_float_line.fetch_add(1, std::memory_order_relaxed); }
        if (float_pre) { st.a_float_pre.fetch_add(1, std::memory_order_relaxed); }
    }
    const std::string fx = !logging ? std::string()
                         : std::string(float_line ? ",\"float_line\":1" : "") + (float_pre ? ",\"float_pre\":1" : "");
    Run R;   // sized (InitRun) past the two exits below: Log reads its per-step lists only within their size
    Rec hr;   // the haste strand's demand: the cast with the rest of its bill after the tagged {C} it takes
    if (haste)
    {
        hr.bill = dropped.bill;
        if (hr.bill.colorless > 0) { --hr.bill.colorless; } else { --hr.bill.generic; }   // CastPre checked it takes one
        hr.for_creature = dropped.for_creature;
        hr.spell = dropped.spell;
        hr.sac_victim = dropped.sac_victim;
        hr.name = dropped.name;
        R.haste_rec = &hr;
    }
    const std::string um = UnmodeledIn(line);
    if (!um.empty())
    {
        st.a_unmodeled.fetch_add(1, std::memory_order_relaxed);
        R.unmod_why = um;
        if (logging) { Log(st, "A", f, line, "unmodeled", R, 0, (after_drop ? ",\"after_drop\":1" : "") + fx); }
        return;
    }
    if (line.size() == 1)
    {
        st.a_single.fetch_add(1, std::memory_order_relaxed);
        if (logging) { Log(st, "A", f, line, "single", R, 0, (after_drop ? ",\"after_drop\":1" : "") + fx); }
        return;
    }
    InitRun(R, line.size());
    const auto t0 = std::chrono::steady_clock::now();
    const char* res = nullptr;
    bool ok = false;
    const bool live = f.live != nullptr && f.live->allow;
    {
        std::optional<ProbeScope> pscope;
        std::optional<LiveCalcScope> lscope;
        if (live) { lscope.emplace(); } else { pscope.emplace(); }
        // NC GUARD (USER 2026-12-24: "we cannot really look forward and then decide after if we can roll back"): under
        // non-clairvoyant play the casts paid before the first hidden-information event of this apply keep their
        // native payments; only the casts after it may be re-chosen.
        if (live && NcGuardOn())
        {
            std::size_t k = 0;
            while (k < line.size() && !line[k]->after_hidden) { ++k; }
            R.fixed = k < line.size() ? k : 0;   // no event since the entry: nothing is fixed (rule 1)
            if (R.fixed > 0 && k < line.size()) { st.h_blocked.fetch_add(1, std::memory_order_relaxed); }
        }
        // THE VERDICT MEMO (memo:: above): an exhausted / capped verdict this game already reached on an equal input.
        // Consulted only past the root bound: a root-infeasible line costs the bound's one payment, less than a lookup.
        // (Not for a line with a tap-ahead past its first cast: the memo's key holds the payment boards, not the
        // tap-ahead's, so two such lines it calls equal may not be.)
        bool ta_inside = false;
        for (std::size_t i = 1; i < line.size(); ++i) { if (line[i]->ta) { ta_inside = true; break; } }
        // (Nor for a line holding a stated-rest tap, Rec::tap_first: the memo's key does not hold it. Viewer only.)
        for (const Rec* q : line) { if (q->tap_first != 0) { ta_inside = true; break; } }
        const bool use_memo = live && !ProbeOn() && memo::On() && !ta_inside;
        R.dead_skip = use_memo && memo::DeadSkipOn();
        if (!RestBound(R, line, 0, line[0]->pre)) { res = "root-infeasible"; }
        else
        {
            memo::MKey mk;
            const char memo_v = use_memo ? memo::Lookup(line, haste, R.fixed, mk) : 0;
            memo::Win* const win = memo_v == 'y' ? &memo::t_store.wins[static_cast<std::size_t>(mk.win)] : nullptr;
            if (win != nullptr && win->steady && !memo::VerifyOn())
            {
                ++memo::t_counts.win_hits;
                ReplayWork(win->work);
                R.calls += win->calls;
                memo::Rebuild(*win, line, R.path_pre, R.path_post);
                R.stage = win->stage;
                R.last_float = win->last_float;
                ok = true;
                res = "realised";
            }
            else if (memo_v != 0 && win == nullptr && !memo::VerifyOn())
            {
                res = memo::VerdictRes(memo_v);
                R.capped = memo_v == 'c';
            }
            else
            {
                const WorkMark wm;
                const int calls0 = R.calls;
                const long long pays0 = R.pays;
                R.nested = false;
                ok = Dfs(R, line, 0, line[0]->pre, /*native_path=*/true, /*use_recorded=*/true, /*native_only=*/false);
                if (!ok && t_menu_proof > 0 && R.enum_trunc) { R.capped = true; }   // a truncated menu probe proves nothing
                res = ok ? "realised" : R.error ? "error" : R.capped ? "capped" : "exhausted";
                if (ok && R.split_refused && t_split_bad++ < 20)
                { std::fprintf(stderr, "[linepay-split] MISMATCH t%d line=%zu\n", line[0]->pre.turn_number, line.size()); }
                if (win != nullptr)
                {
                    RootPay work;
                    wm.Into(work);
                    if (memo::VerifyOn()) { memo::CheckWin(*win, line, R, ok, work); }
                    if (!win->steady && ok && workctr::t_mute == 0)
                    { win->steady = memo::SameWork(win->work, work); win->work = work; win->calls = R.calls - calls0; }
                }
                else if (memo_v != 0)
                {
                    // MTG_LINE_PAYER_MEMO_VERIFY: the recomputed verdict must be the memoised one.
                    ++memo::t_counts.verified;
                    if (std::strcmp(res, memo::VerdictRes(memo_v)) != 0 && memo::t_counts.bad++ < 20)
                    {
                        std::fprintf(stderr, "[linepay-memo] MISMATCH job=%s gi=%d memo=%s fresh=%s line=%zu\n",
                                     escstats::t_job != nullptr ? escstats::t_job : "-", escstats::t_gi,
                                     memo::VerdictRes(memo_v), res, line.size());
                    }
                }
                else if (use_memo && !ok && !R.error) { memo::Put(line, mk, R.capped ? 'c' : 'x'); }
                else if (use_memo && ok && !R.split_refused)
                {
                    RootPay work;
                    wm.Into(work);
                    memo::PutWin(line, mk, R, work, R.calls - calls0, R.pays - pays0);
                }
            }
        }
        memo::t_counts.dead_skips += R.dead_skips;
        if (!ok && R.capped && t_menu_proof > 0) { ++t_menu_unproven; }
    }
    const long long us = Since(t0);
    st.a_nodes.fetch_add(R.calls, std::memory_order_relaxed);
    st.a_us.fetch_add(us, std::memory_order_relaxed);
    MaxInto(st.a_max_us, us);
    st.a_conflicts.fetch_add(R.conflicts, std::memory_order_relaxed);
    st.a_bound_prunes.fetch_add(R.bound_prunes, std::memory_order_relaxed);
    st.a_float_calls.fetch_add(R.float_calls, std::memory_order_relaxed);
    st.a_float_opts.fetch_add(R.float_opts, std::memory_order_relaxed);
    st.a_pretaps.fetch_add(R.pretaps, std::memory_order_relaxed);
    st.a_arrival.fetch_add(R.arrival_proofs, std::memory_order_relaxed);
    if (R.restored > 0) { st.a_root_restored.fetch_add(1, std::memory_order_relaxed); }
    // NC soundness (measurement): a realised restart whose attempt saw hidden information since the apply's entry. The
    // walks (kinds 1, 2) pay on scratch boards that resolve no draw: no test.
    if (ok && live) { if (parent != nullptr) { HiddenCount(parent->live, parent->s); } else if (f.live->kind == 0) { HiddenCount(f.live, f.s); } }
    if (ok && live && parent != nullptr)
    {
        // A demand walk: the apply's casts are pinned for the APPLY's re-attempt (DemandCheck throws Restart once the
        // walk has returned); the rest's payments are the walk's, not pinned.
        f.live->demand_realised = true;
        if (f.live->allow && parent->live != nullptr)
        {
            std::vector<Pin>& nx = parent->live->next;
            nx.clear();
            for (std::size_t i = 0; i < nparent; ++i)
            {
                Pin pn;
                int ord = 0;
                for (const Rec& q : parent->recs) { if (&q == line[i]) { break; } ++ord; }
                pn.ord = ord;
                pn.card = line[i]->spell.m_number;
                pn.pre = std::move(R.path_pre[i]);
                pn.post = std::move(R.path_post[i]);
                nx.push_back(std::move(pn));
            }
        }
    }
    else if (ok && live)
    {
        // The realised payments, pinned by cast ordinal for the re-apply (CastPost throws Restart).
        std::vector<Pin>& nx = f.live->next;
        nx.clear();
        for (std::size_t i = 0; i < line.size(); ++i)
        {
            Pin pn;
            int ord = 0;
            for (const Rec& q : f.recs) { if (&q == line[i]) { break; } ++ord; }
            pn.ord = ord;
            pn.card = line[i]->spell.m_number;
            pn.pre = std::move(R.path_pre[i]);
            pn.post = std::move(R.path_post[i]);
            nx.push_back(std::move(pn));
        }
        f.restart = true;
    }
    const bool used_float = ok && PathUsedFloat(R);
    if (haste) { if (ok) { st.hs_realised.fetch_add(1, std::memory_order_relaxed); } }
    else if (ok)
    {
        st.a_realised.fetch_add(1, std::memory_order_relaxed);
        st.a_realised_nodes.fetch_add(R.calls, std::memory_order_relaxed);
        st.a_realised_us.fetch_add(us, std::memory_order_relaxed);
        st.a_hist_real[Bucket(R.calls)].fetch_add(1, std::memory_order_relaxed);
        if (used_float) { st.a_realised_float.fetch_add(1, std::memory_order_relaxed); }
        if (R.last_float) { st.a_last_float.fetch_add(1, std::memory_order_relaxed); }
    }
    else
    {
        st.a_hist_fail[Bucket(R.calls)].fetch_add(1, std::memory_order_relaxed);
        if (R.error) { st.a_error.fetch_add(1, std::memory_order_relaxed); }
        else if (std::strcmp(res, "root-infeasible") == 0) { st.a_root_inf.fetch_add(1, std::memory_order_relaxed); }
        else if (R.capped) { st.a_capped.fetch_add(1, std::memory_order_relaxed); }
        else { st.a_exhausted.fetch_add(1, std::memory_order_relaxed); }
    }
    if (!ok && R.enum_trunc) { st.a_enum_trunc.fetch_add(1, std::memory_order_relaxed); }
    if (!logging) { return; }
    Log(st, haste ? "H" : "A", f, line, res, R, us,
        std::string(R.enum_trunc ? ",\"enum_trunc\":1" : "") + (used_float ? ",\"float\":1" : "")
        + (R.last_float ? ",\"last_float\":1" : "") + (R.restored > 0 ? ",\"restored\":1" : "")
        + std::string(after_drop ? ",\"after_drop\":1" : "") + ",\"memo_hits\":" + std::to_string(R.memo_hits)
        + ",\"unmod_skips\":" + std::to_string(R.unmod) + ",\"float_calls\":" + std::to_string(R.float_calls) + fx);
}

}   // namespace

FrameScope::FrameScope(GameState& s, bool is_pre_combat, const void* plan)
{
    if (t_busy != 0 || manaoracle::t_hook != nullptr) { return; }
    armed = true;
    std::unique_ptr<Frame> f = TakeFrame();
    f->ctx = (&s == t_ctx_state) ? t_ctx_kind : 0;
    f->saved_ctx = t_cur_ctx;
    t_cur_ctx = f->ctx;
    S().applies.fetch_add(1, std::memory_order_relaxed);
    f->s = &s;
    f->plan = plan;
    f->pre_combat = is_pre_combat;
    f->uncaught = std::uncaught_exceptions();
    f->soft_unwind = t_restart_unwinding;
    if (!t_live.empty() && !t_live.back()->bound && t_live.back()->kind == 0)
    { f->live = t_live.back(); f->live->bound = true; }
    f->disabled = !ProbeOn() && (f->live == nullptr || !f->live->allow);
    t_frames.push_back(std::move(f));
}

FrameScope::~FrameScope()
{
    if (!armed) { return; }
    struct Back { std::unique_ptr<Frame> f; ~Back() { GiveFrame(std::move(f)); } } back{ std::move(t_frames.back()) };
    t_frames.pop_back();
    Frame* const f = back.f.get();
    struct Restore { int v; ~Restore() { t_cur_ctx = v; } } restore{ f->saved_ctx };
    if (std::uncaught_exceptions() > f->uncaught || t_restart_unwinding > f->soft_unwind) { return; }   // an aborted apply: nothing settled
    if (f->disabled) { return; }
    if (!f->recs.empty()) { S().frames_rec.fetch_add(1, std::memory_order_relaxed); }
}


// ---- an ETB-untap cast's tap-ahead (LinePayProbe.h TapAheadPre) ----
// The capture between TapAheadPre / TapAheadPost and the cast's CastPre, keyed on the recording frame, its record count
// and the spell, so a cast that stops between its tap-ahead and its payment (a gate after the tap-ahead) leaves nothing
// a later cast could take for its own. CastPre consumes it either way.
namespace
{
struct TaCapture
{
    const Frame* f = nullptr;
    std::size_t nrec = 0;
    int card = 0;
    int stage = 0;   // 0 none, 1 pre taken, 2 complete
    GameState pre, post;
    int count = 0, mask = 0;
    ManaCost pending, line;
};
thread_local TaCapture t_ta;
const Frame* RecordingFrame(const GameState& s)
{
    if (t_busy != 0 || t_frames.empty()) { return nullptr; }
    const Frame& f = *t_frames.back();
    return (f.s == &s && !f.disabled) ? &f : nullptr;
}
}   // namespace
void TapAheadPre(const GameState& s, const Card& spell)
{
    t_ta.stage = 0;
    const Frame* f = RecordingFrame(s);
    if (f == nullptr) { return; }
    SnapCopy(s, t_ta.pre);
    t_ta.f = f;
    t_ta.nrec = f->recs.size();
    t_ta.card = spell.m_number;
    t_ta.stage = 1;
}
void TapAheadPost(const GameState& s, const Card& spell, int count, int reserve_mask, const ManaCost& pending,
                  const ManaCost& line_cost)
{
    const Frame* f = RecordingFrame(s);
    if (t_ta.stage != 1 || f == nullptr || f != t_ta.f || f->recs.size() != t_ta.nrec || spell.m_number != t_ta.card)
    { t_ta.stage = 0; return; }
    SnapCopy(s, t_ta.post);
    t_ta.count = count;
    t_ta.mask = reserve_mask;
    t_ta.pending = pending;
    t_ta.line = line_cost;
    t_ta.stage = 2;
}
bool TapAheadArmed(const GameState& s, const Card& spell)
{
    if (t_ta.stage != 2) { return false; }
    const Frame* f = RecordingFrame(s);
    return f != nullptr && f == t_ta.f && f->recs.size() == t_ta.nrec && spell.m_number == t_ta.card;
}

void CastPre(const GameState& s, const ManaCost& bill, bool for_creature, const Card& spell, int sac_victim,
             int reserved_host, const char* name, const char* unmodeled_why, int chosen_x, bool haste_missed,
             int tap_first, bool tap_keep)
{
    if (t_busy != 0 || t_frames.empty()) { return; }
    Frame& f = *t_frames.back();
    if (f.s != &s || f.disabled) { return; }
    const bool ta = TapAheadArmed(s, spell);
    t_ta.stage = 0;   // consumed (attached or stale)
    f.recs.emplace_back();
    Rec& r = f.recs.back();
    r.snapless = SnapSkipOk(f);
    r.haste_pre = HasteFloatUnits(s);
    if (!r.snapless) { SnapCopy(s, r.pre); }
    if (ta)
    {
        r.ta = true;
        std::swap(r.ta_pre, t_ta.pre);
        std::swap(r.ta_post, t_ta.post);
        r.ta_count = t_ta.count;
        r.ta_mask = t_ta.mask;
        r.ta_pending = t_ta.pending;
        r.ta_line = t_ta.line;
    }
    r.mg_pre = 0;
    if (SnapCheckOn()) { r.pre_full = std::make_unique<GameState>(s); }
    if (reserved_host > 0 && !r.snapless)
    {
        const int i = Find(r.pre, reserved_host);
        if (i >= 0) { r.pre.battlefield[i].tapped = false; }
        if (r.pre_full)
        {
            const int k = Find(*r.pre_full, reserved_host);
            if (k >= 0) { r.pre_full->battlefield[k].tapped = false; }
        }
    }
    r.bill = bill;
    r.for_creature = for_creature;
    r.spell = spell;
    r.sac_victim = sac_victim;
    r.tap_first = tap_first;
    r.tap_keep = tap_keep;
    if (Verbose()) { r.name = name != nullptr ? name : "?"; }   // the per-event lines only (Reset cleared it)
    r.x = spell.m_mana_cost.has_x ? chosen_x : -1;
    if (unmodeled_why != nullptr) { r.unmodeled = unmodeled_why; }
    if (f.live != nullptr && f.live->kind == 0 && f.live->entry != nullptr && NcGuardOn())
    { r.after_hidden = t_hidden_epoch != f.live->entry_epoch || HiddenKinds(*f.live->entry, s) != 0; }   // NC guard only
    // A haste strand candidate (MTG_LINE_PAYER_HASTE): the cast site's take found no tagged {C} for a bill that takes one.
    if (haste_missed && HasteOn() && f.live != nullptr && f.live->kind == 0 && f.live->allow
        && (bill.colorless > 0 || bill.generic > static_cast<int>(bill.snow_pips)) && HasteFloatUnits(s) == 0)
    { r.haste_strand = true; }
    f.pending = true;
    if (f.live != nullptr) { f.live->max_recs = std::max(f.live->max_recs, f.recs.size()); }
    Stats& st = S();
    st.casts.fetch_add(1, std::memory_order_relaxed);
    if (unmodeled_why != nullptr) { st.cast_unmodeled.fetch_add(1, std::memory_order_relaxed); }
}

namespace { bool DemandCheck(Frame& f, const GameState& s, bool may_return); }
// A restart: returned (the status path, `may_return`) or thrown, exactly at the point the throw always was.
static bool RestartNow(bool may_return)
{
    if (may_return) { t_restart_unwinding = 1; S().live_rs_ret.fetch_add(1, std::memory_order_relaxed); return true; }
    throw Restart{};
}
bool CastPost(const GameState& s, bool ok, bool may_return)
{
    if (t_busy != 0 || t_frames.empty()) { return false; }
    Frame& f = *t_frames.back();
    if (f.s != &s || !f.pending || f.disabled) { return false; }
    f.pending = false;
    Rec& r = f.recs.back();
    r.done = true;
    r.ok = ok;
    if (ok)
    {
        if (!r.unmodeled.empty()) { f.poisoned = true; }   // every later line of this frame holds this record
        if (!r.snapless && !SnapSkipOk(f)) { SnapCopy(s, r.post); }
        else { r.snapless = true; }
        r.mg_post = 0;
        if (r.pre_full)
        {
            // MTG_LINEPAY_PROBE_SNAPCHECK: the payer pays the stripped board exactly as it pays the full one.
            ProbeScope scope;
            Run X;
            InitRun(X, 1);
            GameState a = *r.pre_full, b = r.pre;
            const bool oa = Pay(a, r, X), ob = Pay(b, r, X);
            const bool same = oa == ob && (!oa || (a.battlefield == b.battlefield && Key(a) == Key(b)));
            Stats& st = S();
            st.snap_checks.fetch_add(1, std::memory_order_relaxed);
            if (!same) { st.snap_bad.fetch_add(1, std::memory_order_relaxed); }
            r.pre_full.reset();
        }
        if (r.act) { return false; }   // an activation's payment: no haste strand, no breakpoint opener (ActsOn)
        if (r.haste_strand && f.live != nullptr && f.live->kind == 0 && f.live->allow)
        {
            // MTG_LINE_PAYER_HASTE: a strand only if an earlier paid cast of this apply still saw a tagged {C} (the line
            // spent it; with none ever seen there is nothing to re-choose).
            bool saw = false;
            for (const Rec& q : f.recs)
            {
                if (&q == &r) { break; }
                if (q.done && q.ok && q.haste_pre > 0) { saw = true; break; }
            }
            if (saw)
            {
                try { HookA(f, r, true); } catch (...) { S().a_error.fetch_add(1, std::memory_order_relaxed); f.restart = false; }
                if (f.restart)
                {
                    f.restart = false;
                    S().live_restarts.fetch_add(1, std::memory_order_relaxed);
                    return RestartNow(may_return);
                }
            }
        }
        if (f.live != nullptr && f.live->kind == 0 && f.live->allow && !f.live->demand_done && DemandMode() > 0)
        { return DemandCheck(f, s, may_return); }   // MTG_LINE_PAYER_DEMAND: may restart
        return false;
    }
    try { HookA(f, r); } catch (...) { S().a_error.fetch_add(1, std::memory_order_relaxed); f.restart = false; }
    if (f.live != nullptr && f.live->restarts > 0) { S().live_redrop.fetch_add(1, std::memory_order_relaxed); }
    if (f.restart && f.live != nullptr && f.live->kind == 2)
    {
        // MTG_LINE_PAYER_WALKS=1: count the realisation, keep the walk's native verdict
        f.restart = false;
        S().w_would.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    if (f.restart)
    {
        f.restart = false;
        S().live_restarts.fetch_add(1, std::memory_order_relaxed);
        return RestartNow(may_return);
    }
    return false;
}

// ---- an activation's payment as a line record (MTG_LINE_PAYER_ACTS; LinePayProbe.h ActsOn) ----
ActScope::ActScope(const GameState& st, int src_num, const char* nm)
{
    if (!ActsOn()) { return; }
    s = &st;
    frame = t_frames.empty() ? nullptr : t_frames.back().get();
    src = src_num;
    name = nm;
    prev = t_act_scope;
    t_act_scope = this;
}
ActScope::~ActScope()
{
    if (s == nullptr) { return; }
    if (t_act_scope == this) { t_act_scope = prev; }
}
int ActPre(GameState& s, const ManaCost& bill, bool for_creature, bool& paid_ok)
{
    ActScope* const sc = t_act_scope;
    if (sc == nullptr || sc->busy || sc->s != &s || sc->frame == nullptr || t_busy != 0 || t_frames.empty()) { return 0; }
    Frame& f = *t_frames.back();
    if (&f != sc->frame || f.s != &s || f.disabled || f.pending) { return 0; }
    if (bill.ManaValue() <= 0) { return 0; }   // nothing to pay, nothing to re-choose
    Card src_card;
    bool found = false;
    if (sc->src != 0)
    {
        for (const Permanent& p : s.battlefield)
        { if (p.card.m_number == sc->src && p.controller_index == s.active_player_index) { src_card = p.card; found = true; break; } }
    }
    if (!found) { src_card.m_number = sc->src; }
    const std::string nm = std::string("act:") + (sc->name != nullptr ? sc->name : "?");
    CastPre(s, bill, for_creature, src_card, 0, 0, nm.c_str(), nullptr);
    if (!f.pending) { return 0; }
    Rec& r = f.recs.back();
    r.act = true;
    r.x = -1;
    r.act_spare[0] = g_pay_sac_spare[0];
    r.act_spare[1] = g_pay_sac_spare[1];
    r.act_creature = PayingCreatureAbility();
    r.act_has_src = PayingAbilitySource() != nullptr;
    if (r.act_has_src) { r.act_src = *PayingAbilitySource(); }
    r.act_cur = g_act_line_current;
    r.act_paid = g_act_line_paid;
    sc->busy = true;   // one record per activation: a payment its effect makes (madness, a kicker) stays native
    S().act_recs.fetch_add(1, std::memory_order_relaxed);
    return PinPay(s, 0, paid_ok) ? 1 : 2;
}
void ActPost(const GameState& s, bool ok)
{
    (void)CastPost(s, ok, /*may_return=*/false);   // a realised line throws Restart (never returned from here)
}

// ---- live (the line payer) ----
namespace
{
// Apply the payment pre -> post (the backtracker's mana snapshots) to the live board `s`, whose mana board matches `pre`
// (Key): the payer's own payment fields of every permanent of ours (SnapPayFields' set and mana_flex), the permanents
// it spent, the three floating pools and the haste {C}, life, energy, the opponent-lost-life flag, the wild-prepay
// record, and the cards it moved between the graveyards and exile.
void ApplyDelta(GameState& s, const GameState& pre, const GameState& post)
{
    const int act = s.active_player_index;
    std::vector<int> erase_nums;
    for (const Permanent& a : pre.battlefield)
    {
        if (a.controller_index != act) { continue; }
        const int si = Find(s, a.card.m_number);
        if (si < 0) { continue; }
        const int pi = Find(post, a.card.m_number);
        if (pi < 0) { erase_nums.push_back(a.card.m_number); continue; }
        const Permanent& b = post.battlefield[pi];
        Permanent& t = s.battlefield[si];
        t.tapped = b.tapped; t.storage_counters = b.storage_counters; t.charge_counters = b.charge_counters;
        t.mana_flex = b.mana_flex; t.mana_tap_mark = b.mana_tap_mark; t.pay_sac_eaten = b.pay_sac_eaten;
        t.mana_tap_life_loss = b.mana_tap_life_loss;
        const int bd = Depl(b);
        if (bd >= 0 && Depl(t) >= 0) { SetDepl(t, bd); }
    }
    for (int n : erase_nums) { const int i = Find(s, n); if (i >= 0) { s.battlefield.erase(s.battlefield.begin() + i); } }
    for (const Permanent& b : post.battlefield)
    { if (Find(pre, b.card.m_number) < 0 && Find(s, b.card.m_number) < 0) { s.battlefield.push_back(b); } }
    PoolShift(s.floating_mana, s.floating_mana, post.floating_mana, pre.floating_mana);
    PoolShift(s.floating_creature_mana, s.floating_creature_mana, post.floating_creature_mana, pre.floating_creature_mana);
    PoolShift(s.floating_bigspell_mana, s.floating_bigspell_mana, post.floating_bigspell_mana, pre.floating_bigspell_mana);
    s.floating_haste_c = std::max(0, s.floating_haste_c + post.floating_haste_c - pre.floating_haste_c);
    for (int k = 0; k < 2; ++k)
    {
        s.players[k].life += post.players[k].life - pre.players[k].life;
        s.players[k].energy_counters += post.players[k].energy_counters - pre.players[k].energy_counters;
    }
    if (post.opponent_lost_life_this_turn && !pre.opponent_lost_life_this_turn) { s.opponent_lost_life_this_turn = true; }
    if (!(pre.prepay_wild_true == post.prepay_wild_true)) { s.prepay_wild_true = post.prepay_wild_true; }
    auto zone = [](std::vector<Card>& dst, const std::vector<Card>& a, const std::vector<Card>& b)
    {
        auto has = [](const std::vector<Card>& v, int n)
        { for (const Card& c : v) { if (c.m_number == n) { return true; } } return false; };
        for (const Card& c : a)
        {
            if (has(b, c.m_number)) { continue; }
            for (auto it = dst.begin(); it != dst.end(); ++it) { if (it->m_number == c.m_number) { dst.erase(it); break; } }
        }
        for (const Card& c : b) { if (!has(a, c.m_number) && !has(dst, c.m_number)) { dst.push_back(c); } }
    };
    for (int k = 0; k < 2; ++k) { zone(s.players[k].graveyard, pre.players[k].graveyard, post.players[k].graveyard); }
    zone(s.exile, pre.exile, post.exile);
}
}   // namespace

// LiveStates come from a per-thread pool (an eligible apply, a walk's pass 2 and a demand walk each open one): no
// allocation per scope, and the pins' boards keep their buffers.
namespace
{
thread_local std::vector<LiveState*> t_live_pool;
LiveState* TakeLive()
{
    if (t_live_pool.empty()) { return new LiveState(); }
    LiveState* p = t_live_pool.back();
    t_live_pool.pop_back();
    p->allow = false; p->bound = false; p->kind = 0; p->parent = nullptr; p->demand_realised = false;
    p->demand_done = false; p->entry = nullptr; p->entry_epoch = 0; p->pins.clear(); p->next.clear(); p->restarts = 0;
    p->max_recs = 0;
    return p;
}
void GiveLive(LiveState* p) { if (t_live_pool.size() < 64) { t_live_pool.push_back(p); } else { delete p; } }
}   // namespace
LiveScope::LiveScope(bool allow, int kind) : st(nullptr)
{
    st = TakeLive();
    st->allow = allow;
    st->kind = kind;
    t_live.push_back(st);
    if (allow && kind == 0) { S().live_applies.fetch_add(1, std::memory_order_relaxed); }
}
int LiveScope::Restarts() const { return st != nullptr ? st->restarts : 0; }
void LiveScope::SetEntry(const GameState* entry)
{ if (st != nullptr) { st->entry = entry; st->entry_epoch = t_hidden_epoch; } }
LiveScope::~LiveScope()
{
    if (st == nullptr) { return; }
    if (!t_live.empty() && t_live.back() == st) { t_live.pop_back(); }
    GiveLive(st);
}
bool LiveScope::Next()
{
    st->bound = false;
    st->pins = std::move(st->next);
    st->next.clear();
    ++st->restarts;
    // TERMINATION GUARD, not a work cap: every restart re-applies a line the backtracker realised through a later drop
    // (or re-runs it on the re-apply's real records after a stale pin), so restarts are bounded by the casts; the guard
    // only stops a pathological cycle of stale pins. It scales with the plan, so it never binds a real line.
    const int guard = std::max(8, static_cast<int>(2 * st->max_recs));
    if (st->restarts > guard)
    {
        st->allow = false;
        st->pins.clear();
        S().live_guard.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    return true;
}
void NoteIneligible(int why)
{
    Stats& s = S();
    (why == 1 ? s.live_inelig_ctx : why == 2 ? s.live_inelig_rollout : why == 3 ? s.live_inelig_bp : s.live_inelig_short)
        .fetch_add(1, std::memory_order_relaxed);
}
bool PinPay(GameState& s, int reserved_host, bool& paid_ok)
{
    if (t_busy != 0 || t_frames.empty()) { return false; }
    Frame& f = *t_frames.back();
    if (f.s != &s || f.live == nullptr || f.live->pins.empty() || !f.pending) { return false; }
    const int ord = static_cast<int>(f.recs.size()) - 1;
    const Pin* pin = nullptr;
    for (const Pin& p : f.live->pins) { if (p.ord == ord) { pin = &p; break; } }
    if (pin == nullptr) { return false; }
    const Rec& r = f.recs.back();
    if (pin->card != r.spell.m_number || Key(r.pre) != Key(pin->pre))
    {
        S().live_stale.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    if (reserved_host > 0)
    {
        const int i = Find(s, reserved_host);
        if (i >= 0) { s.battlefield[i].tapped = false; }
    }
    ApplyDelta(s, pin->pre, pin->post);
    paid_ok = true;
    S().live_pinned.fetch_add(1, std::memory_order_relaxed);
    return true;
}

// ---- the known line across a breakpoint (MTG_LINE_PAYER_DEMAND) ----
namespace
{
DemandWalkFn g_demand_walk = nullptr;
thread_local Frame* t_demand_parent = nullptr;   // DemandCheck's apply frame, for the DemandScope it opens
thread_local bool t_demand_realised = false;     // the last DemandScope's verdict
// Right after a cast's payment in a restartable apply: when the cast opens a breakpoint and the line has a known rest,
// walk the rest (recorded, under a kind-3 LiveScope whose frame composes the apply's line in HookA). A realised
// strand restarts the apply with its casts pinned (MTG_LINE_PAYER_DEMAND=2) or is counted (=1).
bool DemandCheck(Frame& f, const GameState& s, bool may_return)
{
    if (g_demand_walk == nullptr) { return false; }
    bool ran = false, paid = true;
    Frame* const saved = t_demand_parent;
    t_demand_parent = &f;
    t_demand_realised = false;
    try { ran = g_demand_walk(s, paid); }
    catch (const Restart&) { ran = true; paid = false; }   // never thrown by a kind-3 frame; defensive
    t_demand_parent = saved;
    const bool realised = t_demand_realised;
    if (!ran) { return false; }
    Stats& st = S();
    st.d_walks.fetch_add(1, std::memory_order_relaxed);
    if (paid) { return false; }
    st.d_strands.fetch_add(1, std::memory_order_relaxed);
    if (!realised) { return false; }
    st.d_realised.fetch_add(1, std::memory_order_relaxed);
    f.live->demand_done = true;
    if (DemandMode() < 2) { return false; }
    st.d_restarts.fetch_add(1, std::memory_order_relaxed);
    S().live_restarts.fetch_add(1, std::memory_order_relaxed);
    return RestartNow(may_return);
}
}   // namespace
bool NcRechoiceAllowed(const GameState& entry, const GameState& now, unsigned long long epoch0)
{ return !NcGuardOn() || (t_hidden_epoch == epoch0 && HiddenKinds(entry, now) == 0); }
int LiveFrameWhy(const GameState& s)
{
    if (t_busy != 0) { return 2; }
    if (t_frames.empty()) { return 3; }
    const Frame& f = *t_frames.back();
    if (f.s != &s) { return 4; }
    if (f.disabled) { return 5; }
    if (f.live == nullptr) { return 6; }
    if (!f.live->allow) { return 7; }
    if (f.live->kind > 1) { return 8; }
    if (NcGuardOn()) { return 9; }
    return 0;
}
const void* InnermostFramePlan(const GameState& s)
{
    if (t_frames.empty() || t_frames.back()->s != &s) { return nullptr; }
    return t_frames.back()->plan;
}
int DemandMode()
{
    static const int v = EnvInt("MTG_LINE_PAYER_DEMAND", 2);   // value-carrying mode: 2 live (default), 1 count, 0 off
    return v;
}
void SetDemandWalk(DemandWalkFn fn) { g_demand_walk = fn; }
DemandScope::DemandScope() : st(nullptr)
{
    if (t_demand_parent == nullptr) { return; }
    st = TakeLive();
    st->allow = true;
    st->kind = 3;
    st->parent = t_demand_parent;
    t_live.push_back(st);
}
DemandScope::~DemandScope()
{
    if (st == nullptr) { return; }
    t_demand_realised = st->demand_realised;
    if (!t_live.empty() && t_live.back() == st) { t_live.pop_back(); }
    GiveLive(st);
}

// ---- the known rest of a line at a cast that cannot restart (MTG_LINE_PAYER_ONECAST) ----
namespace
{
OneCastRestFn g_onecast_rest = nullptr;
thread_local int t_onecast_depth = 0;
}   // namespace
void SetOneCastRest(OneCastRestFn fn) { g_onecast_rest = fn; }
bool OneCastPay(GameState& s, const ManaCost& bill, bool for_creature, const Card& spell, int sac_victim, bool& paid_ok)
{
    if (g_onecast_rest == nullptr || !OneCastOn() || t_busy != 0 || t_onecast_depth != 0 || t_suppress_lrk != 0
        || manaoracle::t_hook != nullptr || t_frames.empty())
    { return false; }
    {
        // Only an apply that cannot restart (a restartable one repairs a later drop itself, HookA / DemandCheck).
        const Frame& f = *t_frames.back();
        if (f.s != &s || (f.live != nullptr && (f.live->allow || f.live->kind != 0))) { return false; }
    }
    bool unused = false;
    if (!g_onecast_rest(s, spell, nullptr, false, unused)) { return false; }   // no known rest: one hand scan, out
    ++t_onecast_depth;
    struct Depth { ~Depth() { --t_onecast_depth; } } depth;
    const auto t0 = std::chrono::steady_clock::now();
    Stats& st = S();
    st.oc_checks.fetch_add(1, std::memory_order_relaxed);
    struct Clock
    {
        Stats& st; std::chrono::steady_clock::time_point t0;
        ~Clock() { st.oc_us.fetch_add(Since(t0), std::memory_order_relaxed); }
    } clock{ st, t0 };
    // The payer's own payment, on a scratch copy of the board as the cast site found it (a warm per-thread buffer; a mana
    // snapshot, the libraries left out: neither the payer nor the walk reads them).
    static thread_local GameState t_x;
    SnapCopy(s, t_x);
    bool ok;
    {
        RevealLogPause quiet;
        PaySacVictimScope sv(sac_victim);
        try { ok = TapForCostDirect(t_x, bill, for_creature); }
        catch (...) { ok = false; }
    }
    if (!ok)
    {
        // The payer's own payment fails on this board, so the cast site's would too (the same call on the same board; a
        // failed payment leaves the board as it was): report it failed rather than pay it a second time.
        st.oc_nfail.fetch_add(1, std::memory_order_relaxed);
        paid_ok = false;
        return true;
    }
    // Pass 1: the rest's walk after the payer's payment, nothing recorded. It pays in the common case: done.
    {
        bool paid1 = true;
        (void)g_onecast_rest(s, spell, &t_x, false, paid1);
        if (paid1) { return false; }   // the payer's payment keeps the rest payable: it pays as ever
    }
    // Pass 2 (the rest strands): the line so far -- this cast alone, paid as the payer chose -- is the record the demand
    // walk's HookA composes with the rest's records (as DemandCheck does for an apply's casts through an opener).
    std::unique_ptr<Frame> pf = TakeFrame();
    struct Back { std::unique_ptr<Frame>& f; ~Back() { GiveFrame(std::move(f)); } } back{ pf };
    LiveState ls;
    ls.allow = false;
    pf->s = &s;
    pf->live = &ls;
    Rec& r = pf->recs.emplace_back();
    SnapCopy(s, r.pre);
    SnapCopy(t_x, r.post);
    r.bill = bill;
    r.for_creature = for_creature;
    r.spell = spell;
    r.sac_victim = sac_victim;
    r.name = spell.m_name.str();
    r.x = -1;
    r.done = r.ok = true;
    bool paid = true;
    Frame* const saved = t_demand_parent;
    t_demand_parent = pf.get();
    t_demand_realised = false;
    try { (void)g_onecast_rest(s, spell, &t_x, true, paid); }
    catch (const Restart&) { paid = false; t_demand_realised = false; }   // never thrown by a kind-3 frame; defensive
    t_demand_parent = saved;
    if (paid) { return false; }   // (pass 1 stranded, so this does not happen: the walk pays the same recorded or not)
    st.oc_strands.fetch_add(1, std::memory_order_relaxed);
    if (!t_demand_realised || ls.next.empty()) { return false; }
    st.oc_realised.fetch_add(1, std::memory_order_relaxed);
    const Pin& pin = ls.next[0];
    if (pin.card != spell.m_number || Key(r.pre) != Key(pin.pre))
    {
        st.oc_stale.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    ApplyDelta(s, pin.pre, pin.post);
    paid_ok = true;
    st.oc_applied.fetch_add(1, std::memory_order_relaxed);
    return true;
}

// ---- the payability walks (MTG_LINE_PAYER_WALKS) ----
int WalkMode()
{
    static const int v = EnvInt("MTG_LINE_PAYER_WALKS", 2);   // value-carrying mode: 2 live (default), 1 count, 0 off
    return v;
}
bool BoardNumbersUnique(const GameState& s) { return NumbersUnique(s); }
bool WalkPass2Active() { return !t_live.empty() && t_live.back()->kind != 0; }
bool Busy() { return t_busy != 0; }
namespace
{
// The walk counters live under job@walk whatever frame the wrapper runs in.
struct WalkCtx
{
    int saved;
    WalkCtx() : saved(t_cur_ctx) { t_cur_ctx = 4; }
    ~WalkCtx() { t_cur_ctx = saved; }
};
}   // namespace
void NoteWalkPass2(bool)
{
    WalkCtx c;
    S().w_pass2.fetch_add(1, std::memory_order_relaxed);
}
void NoteWalkResult(bool, bool ok, int restarts)
{
    if (!ok || restarts == 0) { return; }
    WalkCtx c;
    S().w_flip.fetch_add(1, std::memory_order_relaxed);
}
WalkFrame::WalkFrame(GameState& cp)
{
    if (t_busy != 0 || manaoracle::t_hook != nullptr || t_live.empty()) { return; }
    LiveState* ls = t_live.back();
    if (ls->kind == 0 || ls->bound) { return; }
    armed = true;
    std::unique_ptr<Frame> f = TakeFrame();
    f->ctx = ls->kind == 3 ? 5 : 4;
    f->saved_ctx = t_cur_ctx;
    t_cur_ctx = f->ctx;
    f->s = &cp;
    f->uncaught = std::uncaught_exceptions();
    f->live = ls;
    ls->bound = true;
    f->disabled = !ls->allow;
    t_frames.push_back(std::move(f));
    S().w_frames.fetch_add(1, std::memory_order_relaxed);
}
WalkFrame::~WalkFrame()
{
    if (!armed) { return; }
    std::unique_ptr<Frame> f = std::move(t_frames.back());
    t_frames.pop_back();
    t_cur_ctx = f->saved_ctx;
    GiveFrame(std::move(f));
}
}   // namespace linepay

// ---- the hook-A verdict memo's per-game scope and test seams (LinePayProbe.h) ----
namespace linepay
{
void MemoClearPerGame() { memo::t_store.Clear(); }
void MemoObserverSwap(bool restore)
{
    static thread_local memo::MemoStore s_stash;
    std::swap(memo::t_store, s_stash);
    ++memo::t_gen;   // the records' cached ids name the other store's snapshots
    if (restore) { s_stash.Clear(); }
}
void MemoForceForTest(int on, int verify) { memo::t_force = on; memo::t_verify_force = verify; }
void NodeCapForceForTest(int cap) { t_node_cap_force = cap; }
std::vector<std::vector<int>> PaymentsForTest(const GameState& s, const ManaCost& bill, bool prune, int& tried)
{
    struct Unpin { ~Unpin() { t_dom_prune_force = -1; } } unpin;
    t_dom_prune_force = prune ? 1 : 0;
    UnbudgetedPlayScope uncapped(true);
    LiveCalcScope calc;
    Run R;
    InitRun(R, 1);
    Rec r;
    r.bill = bill;
    std::vector<std::vector<int>> out;
    CKeySet keys;
    GenEnum g(R, s, r, nullptr, keys);
    GameState x;
    std::string how;
    while (g.Next(x, how)) { out.push_back(Key(x)); }
    tried = g.calls;
    return out;
}
MemoCounts MemoCountsForTest()
{
    MemoCounts c;
    const memo::Counts& m = memo::t_counts;
    c.lookups = m.lookups; c.hits = m.hits; c.stores = m.stores; c.verified = m.verified; c.mismatches = m.bad;
    c.entries = static_cast<long long>(memo::t_store.entries.size());
    c.win_hits = m.win_hits; c.win_stores = m.win_stores;
    return c;
}
}   // namespace linepay
