// LINE-PAYER STEP-0 PROBE (MTG_LINEPAY_PROBE). See LinePayProbe.h. DIAGNOSTIC, DEFAULT OFF, count-only.
#include "LinePayProbe.h"
#include "TurnSolver.h"
#include "EscStats.h"
#include "ManaOracle.h"
#include "ManaPayment.h"
#include "../cards/CardDatabase.h"
#include "../core/GameLogger.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"
#include <algorithm>
#include <array>
#include <functional>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <tuple>
#include <set>
#include <string>
#include <vector>

// ManaPayment.cpp: the offer ApplyEnginePreTap enforces (declared here, not in ManaPayment.h, so the probe does not
// rebuild every includer of that header).
HumanPreTapOffer EnginePreTapOfferFor(const GameState& state, const Permanent& p);

namespace linepay
{
namespace
{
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
    std::atomic<long long> applies{0}, frames_rec{0}, casts{0}, cast_unmodeled{0};
    // hook A
    std::atomic<long long> drops{0}, drops_unrec{0}, a_single{0}, a_after_drop{0}, a_unmodeled{0}, a_root_inf{0},
        a_realised{0}, a_exhausted{0}, a_capped{0}, a_error{0}, a_nodes{0}, a_us{0}, a_conflicts{0}, a_bound_prunes{0},
        a_realised_nodes{0}, a_realised_us{0}, a_max_us{0}, a_float_line{0}, a_float_pre{0}, a_enum_trunc{0},
        a_realised_float{0}, a_float_calls{0}, a_float_opts{0}, a_last_float{0}, a_pretaps{0}, a_root_restored{0};
    std::atomic<long long> a_hist_real[kHist]{}, a_hist_fail[kHist]{};
    // hook B
    std::atomic<long long> lrk_fires_all{0}, lrk_fires_cast{0}, b_frames{0}, b_last{0}, b_unmodeled{0},
        b_greedy_ok{0}, b_greedy_strands{0}, b_realised{0}, b_exhausted{0}, b_capped{0}, b_error{0}, b_nodes{0},
        b_us{0}, b_max_us{0}, b_same_end{0}, b_realised_float{0}, b_float_calls{0}, b_gap{0}, b_nogap{0};
    // mana-only snapshots (MTG_LINEPAY_PROBE_SNAPCHECK): payer verdicts compared on the full and the stripped board
    std::atomic<long long> snap_checks{0}, snap_bad{0};
    std::atomic<long long> b_hist[kHist]{};
    std::atomic<long long> lines_logged{0}, lines_logged_b{0};
};
std::mutex g_mu;
std::map<std::string, std::unique_ptr<Stats>>& Table()
{
    // Leaked on purpose: the exit report (a namespace-scope static constructed before this) reads it.
    static auto* t = new std::map<std::string, std::unique_ptr<Stats>>();
    return *t;
}
thread_local int t_cur_ctx = 0;   // the innermost frame's context (0 search, 1 trial, 2 real)
const char* CtxName(int c) { return c == 3 ? "oracle" : c == 2 ? "real" : c == 1 ? "trial" : "search"; }
Stats& S()
{
    thread_local std::string last;
    thread_local int last_ctx = -1;
    thread_local Stats* st = nullptr;
    const char* j = escstats::t_job != nullptr ? escstats::t_job : "-";
    if (st == nullptr || last_ctx != t_cur_ctx || last != j)
    {
        std::lock_guard<std::mutex> lk(g_mu);
        auto& p = Table()[std::string(j) + "@" + CtxName(t_cur_ctx)];
        last_ctx = t_cur_ctx;
        if (!p) { p = std::make_unique<Stats>(); }
        st = p.get();
        last = j;
    }
    return *st;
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
int NodeCap()
{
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
        if (!On()) { return; }
        std::lock_guard<std::mutex> lk(g_mu);
        for (const auto& [job, sp] : Table())
        {
            const Stats& s = *sp;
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
                " hist_real=%s hist_fail=%s | B lrk_all=%lld lrk_cast=%lld frames=%lld last=%lld unmod=%lld greedy_ok=%lld"
                " greedy_strands=%lld realised=%lld exhausted=%lld capped=%lld err=%lld nodes=%lld us=%lld max_us=%lld"
                " same_end=%lld realised_float=%lld float_calls=%lld gap=%lld nogap=%lld hist=%s\n",
                job.c_str(), s.applies.load(), s.frames_rec.load(), s.casts.load(), s.cast_unmodeled.load(),
                s.snap_checks.load(), s.snap_bad.load(),
                s.drops.load(), s.drops_unrec.load(), s.a_single.load(), s.a_after_drop.load(), s.a_unmodeled.load(),
                s.a_root_inf.load(), s.a_realised.load(), s.a_exhausted.load(), s.a_capped.load(), s.a_error.load(),
                s.a_nodes.load(), s.a_us.load(), s.a_max_us.load(), s.a_conflicts.load(), s.a_bound_prunes.load(),
                s.a_realised_nodes.load(), s.a_realised_us.load(), s.a_float_line.load(), s.a_float_pre.load(),
                s.a_enum_trunc.load(), s.a_realised_float.load(), s.a_float_calls.load(), s.a_float_opts.load(),
                s.a_last_float.load(), s.a_pretaps.load(), s.a_root_restored.load(),
                h(s.a_hist_real).c_str(), h(s.a_hist_fail).c_str(),
                s.lrk_fires_all.load(), s.lrk_fires_cast.load(), s.b_frames.load(), s.b_last.load(),
                s.b_unmodeled.load(), s.b_greedy_ok.load(), s.b_greedy_strands.load(), s.b_realised.load(),
                s.b_exhausted.load(), s.b_capped.load(), s.b_error.load(), s.b_nodes.load(), s.b_us.load(),
                s.b_max_us.load(), s.b_same_end.load(), s.b_realised_float.load(), s.b_float_calls.load(),
                s.b_gap.load(), s.b_nogap.load(), h(s.b_hist).c_str());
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
    bool done = false, ok = false, lrk_fired = false;
    std::string name;
    std::string unmodeled;
    unsigned long long lrk0 = 0;
};
struct Frame
{
    const GameState* s = nullptr;
    bool pre_combat = false;
    std::deque<Rec> recs;   // stable addresses
    bool pending = false;
    int uncaught = 0;
    int ctx = 0, saved_ctx = 0;
};
thread_local std::vector<std::unique_ptr<Frame>> t_frames;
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

// ---- board helpers ---------------------------------------------------------------------------------------------
int Find(const GameState& s, int num)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    { if (s.battlefield[i].card.m_number == num) { return static_cast<int>(i); } }
    return -1;
}
bool NumbersUnique(const GameState& s)
{
    std::vector<int> v;
    v.reserve(s.battlefield.size());
    for (const Permanent& p : s.battlefield) { v.push_back(p.card.m_number); }
    std::sort(v.begin(), v.end());
    return std::adjacent_find(v.begin(), v.end()) == v.end();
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
Tx Transfer(const GameState& a_post, const GameState& n_post, const GameState& n_next, GameState& out, std::string* why,
            bool restore_removed = false, int* restored = nullptr)
{
    out = n_next;
    const int act = n_next.active_player_index;
    std::vector<int> erase_idx;
    for (std::size_t i = 0; i < out.battlefield.size(); ++i)
    {
        Permanent& r = out.battlefield[i];
        const int ni = Find(n_post, r.card.m_number);
        if (ni < 0) { continue; }   // entered between: as in the native world
        const Permanent& n = n_post.battlefield[ni];
        const int ai = Find(a_post, r.card.m_number);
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
    for (const Permanent& a : a_post.battlefield)
    {
        if (Find(out, a.card.m_number) >= 0 || Find(n_next, a.card.m_number) >= 0) { continue; }   // native's object stands
        if (Find(n_post, a.card.m_number) < 0) { out.battlefield.push_back(a); continue; }   // native spent it, alt kept it
        if (restore_removed && a.controller_index == act)
        {
            out.battlefield.push_back(a);   // left between the casts (a sacrifice): back on the bound's board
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

// ---- the line backtracker --------------------------------------------------------------------------------------
constexpr std::size_t kMaxOpts = 16;   // distinct payments per cast (the hold-out stage)
constexpr std::size_t kMaxHold = 3;    // sources held out at once
constexpr int kMaxEnumCalls = 48;      // payer calls per cast's hold-out enumeration
constexpr std::size_t kMaxFloatOpts = 24;   // distinct payments per cast (the float stage)
constexpr int kMaxFloatCalls = 64;          // payer calls per cast's float enumeration

// MTG_LINEPAY_PROBE_FLOAT (DEFAULT ON with the probe; =0 -> step 0's hold-out-only enumeration, for comparison).
bool FloatOn() { static const bool v = EnvOn("MTG_LINEPAY_PROBE_FLOAT", true); return v; }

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
};

bool Pay(GameState& s, const Rec& r, Run& R)
{
    ++R.calls;
    SpellSubtypePayScope sp(&r.spell);
    PaySacVictimScope sv(r.sac_victim);
    try { return TapForCostDirect(s, r.bill, r.for_creature); }
    catch (...) { R.error = true; return false; }
}

// The cast's distinct payments on `a_pre`, the payer's own first: the payer's choice (or the recorded native payment),
// then the payer with one, two, three of the sources it spent held out (breadth-first), deduplicated by the board.
void Enumerate(Run& R, const GameState& a_pre, const Rec& r, bool recorded_first, bool native_only,
               std::vector<GameState>& out, std::set<std::vector<int>>& keys)
{
    GameState o0;
    if (recorded_first) { o0 = r.post; }
    else { o0 = a_pre; if (!Pay(o0, r, R)) { return; } }
    keys.insert(Key(o0));
    out.push_back(std::move(o0));
    if (native_only) { return; }
    std::deque<std::vector<int>> q;
    std::set<std::vector<int>> seen;
    for (int t : TappedBy(a_pre, out[0])) { std::vector<int> h{ t }; seen.insert(h); q.push_back(h); }
    int calls = 0;
    while (!q.empty() && out.size() < kMaxOpts && calls < kMaxEnumCalls && R.calls < R.cap)
    {
        const std::vector<int> h = q.front();
        q.pop_front();
        GameState x = a_pre;
        std::vector<int> held;
        for (int n : h)
        {
            const int i = Find(x, n);
            if (i >= 0 && !x.battlefield[i].tapped) { x.battlefield[i].tapped = true; held.push_back(n); }
        }
        if (held.empty()) { continue; }
        ++calls;
        if (!Pay(x, r, R)) { continue; }
        for (int n : held) { const int i = Find(x, n); if (i >= 0) { x.battlefield[i].tapped = false; } }
        if (!keys.insert(Key(x)).second) { continue; }
        if (h.size() < kMaxHold)
        {
            for (int t : TappedBy(a_pre, x))
            {
                if (std::find(h.begin(), h.end(), t) != h.end()) { continue; }
                std::vector<int> h2 = h;
                h2.push_back(t);
                std::sort(h2.begin(), h2.end());
                if (seen.insert(h2).second) { q.push_back(std::move(h2)); }
            }
        }
        out.push_back(std::move(x));
    }
    if (!q.empty()) { R.enum_trunc = true; }   // a cap (options, calls, node cap) cut the hold-out enumeration short
}

// ---- THE FLOAT STAGE: payments a source hold-out cannot express ---------------------------------------------------
// Every move goes through the PAYER's own mechanics, never the mana oracle's: a pre-tap is ApplyEnginePreTap (the one
// mechanic the payer and the executor use per source, legality from EnginePreTapOfferFor), a set-aside float unit is
// MakeLineKeepOption's own stash arithmetic, and the bill is then paid by the payer (TapForCostDirect) from the board
// and the float as it stands. The moves, in order (payer-native first: the stage runs only after every hold-out failed):
//   1. STASH: set aside floating units of one colour (one, or all of them) for the span of the payment -- the payer
//      cannot spend them, they stay floating for a later cast (Remote Farm's second {W}).
//   2. PRE-TAP: tap one untapped source into the float for one of its faces first -- an any-colour source's colour, a
//      filter's output (Cascade Bluffs' {U}{R}), a big tap whose excess floats (Accomplished Alchemist's X, Arbor
//      Elf's untap) -- then the payer pays from float and board.
//   3. PRE-TAP + STASH: a pre-tap, then one unit of a colour it made set aside (the payer would have spent it).
//   4. FEED + CONVERSION: a conversion source whose fed face needs a floating feed (a filter land), fed by one plain
//      pre-tap first (Island -> Bluffs {U}{R}).
//   5. FEED + CONVERSION + STASH: move 4, then one unit of a colour the two pre-taps made set aside.
//   6. FEED + CONVERSION + CONVERSION: a conversion fed by another conversion's output (a Signet chain).
// Options are deduplicated by the resulting mana board against every earlier option of the cast (both stages).
struct FloatMove
{
    TurnSolver::PreTap tap;
    bool fed = false;
    std::string label;
};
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
// The pre-tap moves on `s`: every untapped source of ours the engine may pre-tap, every face (free faces first, then
// fed faces not spelled like a free one). No sacrifice-action source (Generator Servant, Lotus): no payer cracks one
// mid-payment (MTG_LKR_NO_SAC_ACTION's rule; the search branches on that sacrifice).
std::vector<FloatMove> PreTapMoves(const GameState& s)
{
    std::vector<FloatMove> mv;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.tapped) { continue; }
        const HumanPreTapOffer o = EnginePreTapOfferFor(s, p);
        if (o.route == HumanPreTapOffer::Route::None || o.route == HumanPreTapOffer::Route::SacAction) { continue; }
        for (char ch : o.free_faces)
        {
            const int c = LetterColor(ch);
            if (c < 0) { continue; }
            FloatMove m;
            m.tap.name = p.card.m_name.str(); m.tap.num = p.card.m_number; m.tap.color = c;
            m.label = FaceLabel(m.tap);
            mv.push_back(std::move(m));
        }
        for (const std::string& f : o.fed_faces)
        {
            if (f.size() == 1 && o.free_faces.find(f[0]) != std::string::npos) { continue; }   // the free face wins
            FloatMove m;
            m.tap.name = p.card.m_name.str(); m.tap.num = p.card.m_number; m.fed = true;
            if (f.size() == 1) { m.tap.color = LetterColor(f[0]); }
            else { for (char ch : f) { const int c = LetterColor(ch); if (c >= 0) { m.tap.combo.push_back(c); } } }
            if (m.tap.color < 0 && m.tap.combo.empty()) { continue; }
            m.label = FaceLabel(m.tap);
            mv.push_back(std::move(m));
        }
    }
    return mv;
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
// Pay `r` on `x` with `k` floating units of colour `ci` set aside (MakeLineKeepOption's stash arithmetic).
bool PayStashed(GameState& x, const Rec& r, Run& R, int ci, int k)
{
    ManaPool& f = x.floating_mana;
    int* fld = PoolField(f, ci);
    if (*fld < k) { return false; }
    *fld -= k;
    f.snow_units = std::min(f.snow_units, f.Total());
    const bool ok = Pay(x, r, R);
    fld = PoolField(x.floating_mana, ci);
    *fld += k;
    return ok;
}
void EnumerateFloat(Run& R, const GameState& a_pre, const Rec& r, std::set<std::vector<int>>& keys,
                    std::vector<GameState>& out, std::vector<std::string>& how, bool first_only)
{
    int calls = 0;
    bool trunc = false;
    auto room = [&]() -> bool
    {
        if (calls >= kMaxFloatCalls || out.size() >= kMaxFloatOpts || R.calls >= R.cap) { trunc = true; return false; }
        return true;
    };
    auto take = [&](GameState&& x, std::string label) -> bool
    {
        if (!keys.insert(Key(x)).second) { return false; }
        out.push_back(std::move(x));
        how.push_back(std::move(label));
        ++R.float_opts;
        return true;
    };
    auto done = [&]() { return first_only && !out.empty(); };
    static const char kL[] = "WUBRGC";
    // 1. stash
    for (int ci = 0; ci < 6 && !done(); ++ci)
    {
        const int n = PoolGet(a_pre.floating_mana, ci);
        for (int k = 1; k <= n && !done(); k = (k == n ? n + 1 : n))   // one unit, then all of them
        {
            if (!room()) { break; }
            ++calls; ++R.float_calls;
            GameState x = a_pre;
            if (PayStashed(x, r, R, ci, k)) { take(std::move(x), std::string("stash:") + std::to_string(k) + kL[ci]); }
        }
    }
    if (done() || !room()) { R.enum_trunc = R.enum_trunc || trunc; return; }
    // 2. pre-tap, then the payer
    const std::vector<FloatMove> moves = PreTapMoves(a_pre);
    std::vector<std::pair<std::size_t, GameState>> tapped;   // (move, the pre-tapped board) for move 3
    std::vector<std::size_t> needs_feed;
    for (std::size_t i = 0; i < moves.size() && !done(); ++i)
    {
        if (!room()) { break; }
        GameState x = a_pre;
        ++R.pretaps;
        if (!ApplyEnginePreTap(x, moves[i].tap).empty()) { if (moves[i].fed) { needs_feed.push_back(i); } continue; }
        GameState xt = x;
        ++calls; ++R.float_calls;
        if (Pay(x, r, R)) { take(std::move(x), "pretap:" + moves[i].label); }
        tapped.emplace_back(i, std::move(xt));
    }
    // 3. pre-tap + stash one unit of a colour the pre-tap made
    for (const auto& [i, xt] : tapped)
    {
        if (done()) { break; }
        for (int ci = 0; ci < 6 && !done(); ++ci)
        {
            if (PoolGet(xt.floating_mana, ci) <= PoolGet(a_pre.floating_mana, ci)) { continue; }
            if (!room()) { break; }
            ++calls; ++R.float_calls;
            GameState x = xt;
            if (PayStashed(x, r, R, ci, 1))
            { take(std::move(x), "pretap:" + moves[i].label + "+stash:1" + kL[ci]); }
        }
    }
    // 4. a conversion's feed, pre-tapped from one plain source first; then 5. the same with one unit of a colour the
    // two pre-taps made set aside (Sol Ring's {C} into Skycloud Expanse, the other {C} kept for a noncreature {1})
    std::vector<std::pair<std::string, GameState>> fed_boards;
    for (std::size_t ci : needs_feed)
    {
        if (done()) { break; }
        for (std::size_t fi = 0; fi < moves.size() && !done(); ++fi)
        {
            if (moves[fi].fed || moves[fi].tap.num == moves[ci].tap.num) { continue; }
            if (!room()) { break; }
            GameState x = a_pre;
            R.pretaps += 2;
            if (!ApplyEnginePreTap(x, moves[fi].tap).empty() || !ApplyEnginePreTap(x, moves[ci].tap).empty()) { continue; }
            const std::string label = "pretap:" + moves[fi].label + ">" + moves[ci].label;
            fed_boards.emplace_back(label, x);
            ++calls; ++R.float_calls;
            if (Pay(x, r, R)) { take(std::move(x), label); }
        }
    }
    for (const auto& [label, xf] : fed_boards)
    {
        if (done()) { break; }
        for (int c = 0; c < 6 && !done(); ++c)
        {
            if (PoolGet(xf.floating_mana, c) <= PoolGet(a_pre.floating_mana, c)) { continue; }
            if (!room()) { break; }
            ++calls; ++R.float_calls;
            GameState x = xf;
            if (PayStashed(x, r, R, c, 1)) { take(std::move(x), label + "+stash:1" + kL[c]); }
        }
    }
    // 6. a conversion fed by ANOTHER conversion's output, that one fed by a plain pre-tap (Sol Ring -> Izzet Signet ->
    // Izzet Signet: the third Signet tapped beyond the bill so a {U} floats)
    for (std::size_t c2 : needs_feed)
    {
        if (done()) { break; }
        for (std::size_t fi = 0; fi < moves.size() && !done(); ++fi)
        {
            if (moves[fi].fed || moves[fi].tap.num == moves[c2].tap.num) { continue; }
            for (std::size_t c1 : needs_feed)
            {
                if (done()) { break; }
                if (c1 == c2 || moves[c1].tap.num == moves[c2].tap.num || moves[c1].tap.num == moves[fi].tap.num) { continue; }
                if (!room()) { break; }
                GameState x = a_pre;
                R.pretaps += 3;
                if (!ApplyEnginePreTap(x, moves[fi].tap).empty() || !ApplyEnginePreTap(x, moves[c1].tap).empty()
                    || !ApplyEnginePreTap(x, moves[c2].tap).empty())
                { continue; }
                ++calls; ++R.float_calls;
                if (Pay(x, r, R)) { take(std::move(x), "pretap:" + moves[fi].label + ">" + moves[c1].label + ">" + moves[c2].label); }
            }
        }
    }
    R.enum_trunc = R.enum_trunc || trunc;
}

// ---- THE GENERIC PER-CAST ENUMERATION (MTG_LINEPAY_PROBE_GENERIC, DEFAULT ON with the probe) ----------------------
// One cast's payments over the PAYER's own model, complete by construction for what that model holds, instead of one
// move per miss pattern (the hold-out stage + float moves 1-6 above, kept for the GENERIC=0 comparison arm only).
// A payment is: which of our sources tap, with which output, and which produced units stay floating. Split by what the
// choice can change on the board the next cast sees:
//   * ACTIVATED sources (the set M): a source whose output face matters after the payment -- a multi-unit face (Sol
//     Ring {C}{C}, a filter's {U}{R}, Gilded Lotus, an enchanted land, Alchemist's X: part may be spent, part floats),
//     a FED face (a filter land, a Signet: its feed comes from the float, or from a plain pre-tap of one other source),
//     and a source that LEAVES before the next cast (the cast's own sacrifice, a permanent gone on the next native
//     board: floating its mana first is worth something). Each M source is either held out or activated for one of its
//     faces (ApplyEnginePreTap, the payer's per-source mechanic; legality from EnginePreTapOfferFor). These profiles are
//     enumerated in order of fewest activations, identical sources folded into multisets.
//   * Every OTHER source is left to the payer (TapForCostDirect): a one-unit source's face never matters once its unit
//     is spent, so only WHETHER it taps is a choice -- the hold-out move below. This also keeps the payer's own handling
//     of what it cannot pre-tap (restricted creature / big-spell mana) inside the enumeration.
//   * After a profile, a breadth-first closure over two moves, from the payer's own payment: HOLD OUT one source the
//     payer tapped (by symmetry class), and SET ASIDE one floating unit of a colour the payer spent. Every minimal spend
//     of the profile's pool and every subset of tapped left-to-payer sources is reachable this way (each step removes
//     one unit or source the last payment used but the target does not), so the closure is complete up to the payer's
//     own completeness on a restricted board.
// Pruning, both sound: (1) monotone -- a failed payment has no children (more held out / set aside only makes it
// harder); (2) dominance -- an outcome whose floating remainder still holds the WHOLE output of one activation of a
// source that stays is dropped: the same spend without that activation leaves the source untapped instead, and the
// untapped source can make that output later. Deduplicated by the symmetry-folded mana board (CKey).
// What it does NOT model (a miss there is a payer-model gap, fixed in one place): pre-tapping restricted mana (no payer
// mechanic exists), sacrifice-action sources (MTG_LKR_NO_SAC_ACTION's rule), setting aside restricted floating units.
bool GenericOn() { static const bool v = EnvOn("MTG_LINEPAY_PROBE_GENERIC", true); return v; }
constexpr int kMaxGenCalls = 256;             // payer calls per cast enumeration
constexpr std::size_t kMaxGenBoards = 96;     // distinct pre-tapped boards per cast
constexpr std::size_t kMaxGenOpts = 48;       // distinct payments per cast

bool SameSource(const Permanent& a, const Permanent& b)
{
    if (!(a.card.m_name == b.card.m_name) || a.controller_index != b.controller_index) { return false; }
    Permanent c = b;
    c.card.m_number = a.card.m_number;
    c.tapped = a.tapped;
    return c == a;
}
// Per battlefield index: the m_number of the first identical permanent of the active player (tapped ignored; a
// permanent something is attached to is its own class); -1 for other players' permanents.
std::vector<int> ClassOf(const GameState& s)
{
    const int act = s.active_player_index;
    std::set<int> hosts;
    for (const Permanent& p : s.battlefield) { if (p.aura_attached_to != 0) { hosts.insert(p.aura_attached_to); } }
    std::vector<int> cls(s.battlefield.size(), -1);
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        const Permanent& p = s.battlefield[i];
        if (p.controller_index != act) { continue; }
        cls[i] = p.card.m_number;
        if (hosts.count(p.card.m_number) != 0) { continue; }
        for (std::size_t j = 0; j < i; ++j)
        {
            const Permanent& q = s.battlefield[j];
            if (cls[j] != q.card.m_number || hosts.count(q.card.m_number) != 0) { continue; }
            if (SameSource(p, q)) { cls[i] = q.card.m_number; break; }
        }
    }
    return cls;
}
// Key with identical permanents folded: rows (class, tapped, storage, charge, depletion), sorted.
std::vector<int> CKey(const GameState& s)
{
    const std::vector<int> cls = ClassOf(s);
    std::vector<std::array<int, 5>> rows;
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (cls[i] < 0) { continue; }
        const Permanent& p = s.battlefield[i];
        rows.push_back({ cls[i], p.tapped ? 1 : 0, p.storage_counters, p.charge_counters, Depl(p) });
    }
    std::sort(rows.begin(), rows.end());
    std::vector<int> k;
    k.reserve(rows.size() * 5 + 40);
    for (const auto& r : rows) { k.insert(k.end(), r.begin(), r.end()); }
    k.push_back(-1);
    int v[11];
    for (const ManaPool* p : { &s.floating_mana, &s.floating_creature_mana, &s.floating_bigspell_mana })
    { PoolInts(*p, v); k.insert(k.end(), v, v + 11); }
    k.push_back(s.floating_haste_c);
    k.push_back(s.players[s.active_player_index].life);
    k.push_back(s.players[s.active_player_index].energy_counters);
    return k;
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

void EnumerateGeneric(Run& R, const GameState& a_pre, const Rec& r, const GameState* n_next, bool first_only,
                      std::vector<GameState>& out, std::vector<std::string>& how, std::set<std::vector<int>>& keys)
{
    static const char kL[] = "WUBRGC";
    int calls = 0;
    bool trunc = false;
    const int act = a_pre.active_player_index;
    const std::vector<int> cls = ClassOf(a_pre);
    std::map<int, int> cls_of;
    for (std::size_t i = 0; i < a_pre.battlefield.size(); ++i)
    { if (cls[i] >= 0) { cls_of[a_pre.battlefield[i].card.m_number] = cls[i]; } }
    // 1. classify: M sources with their activation options; plain one-unit feeders (one per class)
    std::vector<GenSrc> msrc;
    std::vector<std::pair<int, TurnSolver::PreTap>> feeders;   // (class, a free-face pre-tap of its first copy)
    std::set<int> feeder_cls;
    std::vector<std::size_t> fed_at;   // (msrc index << 8 | option index) of fed options, to expand with feeders
    for (std::size_t i = 0; i < a_pre.battlefield.size(); ++i)
    {
        const Permanent& p = a_pre.battlefield[i];
        if (p.controller_index != act || p.tapped) { continue; }
        const HumanPreTapOffer o = EnginePreTapOfferFor(a_pre, p);
        if (o.route == HumanPreTapOffer::Route::None || o.route == HumanPreTapOffer::Route::SacAction) { continue; }
        const int num = p.card.m_number;
        const bool leaving = num == r.sac_victim || (n_next != nullptr && Find(*n_next, num) < 0);
        bool multi = leaving || !o.fed_faces.empty();
        if (!multi && !o.free_faces.empty())
        {
            GameState x = a_pre;
            TurnSolver::PreTap t;
            t.name = p.card.m_name.str(); t.num = num; t.color = LetterColor(o.free_faces[0]);
            const int before = FloatUnits(x);
            ++R.pretaps;
            if (t.color >= 0 && ApplyEnginePreTap(x, t).empty() && FloatUnits(x) - before > 1) { multi = true; }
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
            a.label = FaceLabel(a.tap);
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
            a.label = FaceLabel(a.tap);
            fed_at.push_back((msrc.size() << 8) | g.opts.size());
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
    struct Board
    {
        GameState x;
        std::vector<Pool6> outs;   // per pre-tap: its GROSS output (the units a later activation would remake)
        std::vector<char> prun;
        std::vector<int> used;     // M sources pre-tapped (numbers), and feeders
        std::string label;
        int nact = 0;
    };
    std::vector<Board> boards;
    boards.reserve(32);
    boards.push_back(Board{ a_pre, {}, {}, {}, std::string(), 0 });
    std::set<std::vector<int>> board_keys{ CKey(a_pre) };
    struct Node { std::size_t b = 0; std::vector<int> hold; Pool6 stash{}; };
    struct QE { int cost; long long seq; Node nd; };
    auto qcmp = [](const QE& x, const QE& y) { return x.cost != y.cost ? x.cost > y.cost : x.seq > y.seq; };
    std::priority_queue<QE, std::vector<QE>, decltype(qcmp)> pq(qcmp);
    std::set<std::tuple<std::size_t, std::vector<int>, Pool6>> seen;
    long long seq = 0;
    pq.push(QE{ 0, seq++, Node{} });
    seen.insert({ 0, std::vector<int>{}, Pool6{} });
    const int max_act = r.bill.ManaValue() + 2;
    auto face_units = [](const TurnSolver::PreTap& t)
    {
        Pool6 o{};
        if (!t.combo.empty()) { for (int c : t.combo) { if (c >= 0 && c < 6) { ++o[c]; } } }
        else if (t.color >= 0 && t.color < 6) { ++o[t.color]; }
        return o;
    };
    // the pre-tap children of board `bi` (pushed at cost `cost`)
    auto expand_pretaps = [&](std::size_t bi, int cost)
    {
        if (boards[bi].nact >= max_act || boards.size() >= kMaxGenBoards) { if (boards.size() >= kMaxGenBoards) { trunc = true; } return; }
        for (const GenSrc& g : msrc)
        {
            const Board& B = boards[bi];   // re-read: boards may grow below
            if (std::find(B.used.begin(), B.used.end(), g.num) != B.used.end()) { continue; }
            const int gi = Find(B.x, g.num);
            if (gi < 0 || B.x.battlefield[gi].tapped) { continue; }
            for (const GenAct& a : g.opts)
            {
                // variants: free face (one); fed face from the float (per floating colour); fed face via a feeder class
                std::vector<std::pair<int, int>> variants;   // (feed colour or -1, feeder class or 0)
                if (!a.fed) { variants.emplace_back(-1, 0); }
                else
                {
                    for (int c = 0; c < 6; ++c) { if (PoolGet(boards[bi].x.floating_mana, c) > 0) { variants.emplace_back(c, 0); } }
                    for (const auto& f : feeders) { variants.emplace_back(-1, f.first); }
                }
                for (const auto& [fc, fcls] : variants)
                {
                    if (boards.size() >= kMaxGenBoards) { trunc = true; return; }
                    const Board& B0 = boards[bi];
                    GameState y = B0.x;
                    std::vector<int> used = B0.used;
                    const Pool6 b = P6(y.floating_mana);
                    bool ok = true;
                    std::string lab = a.label;
                    if (fcls != 0)
                    {
                        const int fi = FirstOfClass(y, cls_of, fcls, used);
                        if (fi < 0) { continue; }
                        TurnSolver::PreTap ft;
                        for (const auto& [k, t0] : feeders) { if (k == fcls) { ft = t0; break; } }
                        ft.num = y.battlefield[fi].card.m_number;
                        ++R.pretaps;
                        ok = ApplyEnginePreTap(y, ft).empty();
                        used.push_back(ft.num);
                        lab = ft.name + ">" + lab;
                    }
                    Pool6 hidden{};
                    if (ok && fc >= 0)
                    {
                        for (int c = 0; c < 6; ++c)
                        {
                            if (c == fc) { continue; }
                            hidden[c] = PoolGet(y.floating_mana, c);
                            *PoolField(y.floating_mana, c) -= hidden[c];
                        }
                        lab += std::string("(feed") + kL[fc] + ")";
                    }
                    ++R.pretaps;
                    ok = ok && ApplyEnginePreTap(y, a.tap).empty();
                    for (int c = 0; c < 6; ++c) { *PoolField(y.floating_mana, c) += hidden[c]; }
                    if (!ok) { continue; }
                    if (!board_keys.insert(CKey(y)).second) { ++R.gen_prof_dups; continue; }
                    Board nb;
                    nb.outs = B0.outs; nb.prun = B0.prun; nb.nact = B0.nact + 1;
                    Pool6 o{};
                    if (a.fed) { o = face_units(a.tap); }   // the feed can cancel a unit of the same colour in the delta
                    else { const Pool6 e = P6(y.floating_mana); for (int c = 0; c < 6; ++c) { o[c] = std::max(0, e[c] - b[c]); } }
                    nb.outs.push_back(o); nb.prun.push_back(a.prunable ? 1 : 0);
                    used.push_back(g.num);
                    nb.used = std::move(used);
                    nb.label = B0.label + (B0.label.empty() ? "" : "+") + lab;
                    nb.x = std::move(y);
                    boards.push_back(std::move(nb));
                    const std::size_t nbi = boards.size() - 1;
                    seen.insert({ nbi, std::vector<int>{}, Pool6{} });
                    pq.push(QE{ cost, seq++, Node{ nbi, {}, Pool6{} } });
                }
            }
        }
    };
    while (!pq.empty())
    {
        if (calls >= kMaxGenCalls || out.size() >= kMaxGenOpts || R.calls >= R.cap) { trunc = true; break; }
        QE e = pq.top();
        pq.pop();
        const Node& nd = e.nd;
        const bool pure = nd.hold.empty() && nd.stash == Pool6{};
        if (pure) { expand_pretaps(nd.b, e.cost + 1); }
        const Board& B = boards[nd.b];
        GameState x = B.x;
        std::vector<int> held;
        bool okh = true;
        for (int c : nd.hold)
        {
            const int i = FirstOfClass(x, cls_of, c, held);
            if (i < 0) { okh = false; break; }
            x.battlefield[i].tapped = true;
            held.push_back(x.battlefield[i].card.m_number);
        }
        if (!okh) { continue; }
        bool oks = true;
        for (int c = 0; c < 6; ++c)
        {
            int* fld = PoolField(x.floating_mana, c);
            if (*fld < nd.stash[c]) { oks = false; break; }
            *fld -= nd.stash[c];
        }
        if (!oks) { continue; }
        x.floating_mana.snow_units = std::min(x.floating_mana.snow_units, x.floating_mana.Total());
        const Pool6 pre_pool = P6(x.floating_mana);
        std::vector<int> untapped_before;
        for (const Permanent& p : x.battlefield)
        { if (p.controller_index == act && !p.tapped) { untapped_before.push_back(p.card.m_number); } }
        ++calls; ++R.float_calls;
        if (!Pay(x, r, R)) { continue; }   // monotone for hold / set-aside: no such children
        const Pool6 post_pool = P6(x.floating_mana);
        std::vector<int> paid_cls;   // classes of the sources this payment tapped or spent
        for (int n : untapped_before)
        {
            const int i = Find(x, n);
            if (i >= 0 && !x.battlefield[i].tapped) { continue; }
            const auto it = cls_of.find(n);
            if (it != cls_of.end()) { paid_cls.push_back(it->second); }
        }
        for (int c = 0; c < 6; ++c) { *PoolField(x.floating_mana, c) += nd.stash[c]; }
        for (int n : held) { const int i = Find(x, n); if (i >= 0) { x.battlefield[i].tapped = false; } }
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
        if (dominated) { ++R.gen_dominated; }
        else if (keys.insert(CKey(x)).second)
        {
            std::string h = B.label.empty() ? std::string() : "pretap:" + B.label;
            if (!nd.hold.empty())
            {
                h += h.empty() ? "hold:" : ";hold:";
                for (std::size_t k = 0; k < nd.hold.size(); ++k)
                {
                    const int i = Find(a_pre, nd.hold[k]);
                    h += (k ? "," : "") + (i >= 0 ? a_pre.battlefield[i].card.m_name.str() : std::string("?"));
                }
            }
            std::string st;
            for (int c = 0; c < 6; ++c) { for (int k = 0; k < nd.stash[c]; ++k) { st.push_back(kL[c]); } }
            if (!st.empty()) { h += (h.empty() ? "stash:" : ";stash:") + st; }
            out.push_back(std::move(x));
            how.push_back(std::move(h));
            ++R.float_opts;
            if (first_only) { R.enum_trunc = R.enum_trunc || trunc; return; }
        }
        std::sort(paid_cls.begin(), paid_cls.end());
        paid_cls.erase(std::unique(paid_cls.begin(), paid_cls.end()), paid_cls.end());
        for (int c : paid_cls)
        {
            Node ch{ nd.b, nd.hold, nd.stash };
            ch.hold.push_back(c);
            std::sort(ch.hold.begin(), ch.hold.end());
            if (seen.insert({ ch.b, ch.hold, ch.stash }).second) { pq.push(QE{ e.cost + 1, seq++, std::move(ch) }); }
        }
        for (int c = 0; c < 6; ++c)
        {
            if (pre_pool[c] <= post_pool[c]) { continue; }
            Node ch{ nd.b, nd.hold, nd.stash };
            ++ch.stash[c];
            if (seen.insert({ ch.b, ch.hold, ch.stash }).second) { pq.push(QE{ e.cost + 1, seq++, std::move(ch) }); }
        }
    }
    R.enum_trunc = R.enum_trunc || trunc;
}

// The relaxed rest-of-line bound: carry `x` (the board before line[from]) through the native world to the line's last
// cast WITHOUT paying anything (every later source arrives, untapped; a source that LEFT between casts -- a sacrifice
// -- is put back), then ask the payer for the SUMMED bill of line[from..]. A relaxation of paying them one at a time in
// the given order, so a failure proves no payment of the earlier casts helps.
bool RestBound(Run& R, const std::vector<const Rec*>& line, std::size_t from, const GameState& x)
{
    GameState cur = x;
    for (std::size_t m = from; m + 1 < line.size(); ++m)
    {
        GameState nx;
        if (Transfer(cur, line[m]->post, line[m + 1]->pre, nx, nullptr, /*restore_removed=*/true, &R.restored) != Tx::Ok)
        { return true; }   // no proof
        cur = std::move(nx);
    }
    ManaCost sum{};
    bool fc = false;
    for (std::size_t m = from; m < line.size(); ++m) { AddManaCost(sum, line[m]->bill); fc = fc || line[m]->for_creature; }
    ++R.calls;   // no spell / victim scope: an unset scope answers YES (permissive), so the bound stays a relaxation
    try { return TapForCostDirect(cur, sum, fc); }
    catch (...) { R.error = true; return true; }
}

bool Dfs(Run& R, const std::vector<const Rec*>& line, std::size_t t, const GameState& a_pre, bool native_path,
         bool use_recorded, bool native_only)
{
    if (R.calls >= R.cap) { R.capped = true; return false; }
    const Rec& r = *line[t];
    if (t + 1 == line.size())
    {
        GameState x = a_pre;
        bool ok = Pay(x, r, R);
        R.stage[t] = 0;
        R.how[t].clear();
        if (!ok && !native_only && FloatOn())
        {
            // The last cast: any float-stage payment that pays it (the first one found).
            std::set<std::vector<int>> keys;
            std::vector<GameState> fo;
            std::vector<std::string> fh;
            if (GenericOn()) { EnumerateGeneric(R, a_pre, r, nullptr, /*first_only=*/true, fo, fh, keys); }
            else { EnumerateFloat(R, a_pre, r, keys, fo, fh, /*first_only=*/true); }
            if (!fo.empty()) { ok = true; x = std::move(fo[0]); R.stage[t] = 1; R.how[t] = fh[0]; R.last_float = true; }
        }
        if (ok) { R.alt_taps[t] = TapNames(a_pre, x); R.final_key = Key(x); }
        return ok;
    }
    std::pair<std::size_t, std::vector<int>> memo{ t, Key(a_pre) };
    if (!native_only && R.dead.count(memo) != 0) { ++R.memo_hits; return false; }
    std::set<std::vector<int>> keys;
    int idx = 0;
    const bool generic = GenericOn() && !native_only;
    for (int stage = 0; stage < (native_only || (!FloatOn() && !generic) ? 1 : 2); ++stage)
    {
        std::vector<GameState> opts;
        std::vector<std::string> how;
        if (stage == 0 && generic)
        {
            // the payer's own choice (or the recorded native payment) first, then the generic enumeration
            std::set<std::vector<int>> k0;
            Enumerate(R, a_pre, r, native_path && use_recorded, /*native_only=*/true, opts, k0);
            if (!opts.empty()) { keys.insert(CKey(opts[0])); }
        }
        else if (stage == 1 && generic)
        { EnumerateGeneric(R, a_pre, r, line[t + 1]->pre.battlefield.empty() ? nullptr : &line[t + 1]->pre, false, opts, how, keys); }
        else if (stage == 0) { Enumerate(R, a_pre, r, native_path && use_recorded, native_only, opts, keys); }
        else { EnumerateFloat(R, a_pre, r, keys, opts, how, /*first_only=*/false); }
        for (std::size_t o = 0; o < opts.size(); ++o, ++idx)
        {
            const bool nat = stage == 0 && native_path && use_recorded && o == 0;
            GameState next;
            if (nat) { next = line[t + 1]->pre; }
            else
            {
                std::string why;
                const Tx tx = Transfer(opts[o], r.post, line[t + 1]->pre, next, &why);
                if (tx == Tx::Conflict) { ++R.conflicts; continue; }
                if (tx == Tx::Unmodeled) { ++R.unmod; R.unmod_why = why; continue; }
                if (!native_only && t + 2 < line.size() && !RestBound(R, line, t + 1, next)) { ++R.bound_prunes; continue; }
            }
            R.choice[t] = idx;
            R.how[t] = stage == 1 ? how[o] : std::string();
            R.stage[t] = (stage == 1 && generic && R.how[t].find("pretap") == std::string::npos
                          && R.how[t].find("stash") == std::string::npos) ? 0 : stage;   // a pure hold-out is stage 0
            R.alt_taps[t] = TapNames(a_pre, opts[o]);
            if (Dfs(R, line, t + 1, next, nat, use_recorded, native_only)) { return true; }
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
    // Separate caps per hook, so hook A's volume never crowds out the hook-B misses the report classifies.
    if ((ev[0] == 'B' ? st.lines_logged_b : st.lines_logged).fetch_add(1, std::memory_order_relaxed) >= 4000) { return; }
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
        if (r.done && r.ok) { j += ",\"native\":" + JStr(TapNames(r.pre, r.post)); }
        if (r.lrk_fired) { j += ",\"lrk\":1"; }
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

std::string PoolStr(const GameState& s)
{
    static const char kL[] = "WUBRGC";
    std::string o;
    for (int ci = 0; ci < 6; ++ci)
    {
        const int n = PoolGet(s.floating_mana, ci) + PoolGet(s.floating_creature_mana, ci);
        if (n > 0) { o += kL[ci] + std::to_string(n); }
    }
    if (s.floating_mana.wild > 0) { o += "*" + std::to_string(s.floating_mana.wild); }
    return o.empty() ? "-" : o;
}
void InitRun(Run& R, std::size_t n)
{
    R.cap = NodeCap();
    R.alt_taps.assign(n, std::string());
    R.choice.assign(n, 0);
    R.stage.assign(n, 0);
    R.how.assign(n, std::string());
}

// HOOK A: a dropped cast. The line is the frame's paid casts before it, then it.
void HookA(Frame& f, Rec& dropped)
{
    Stats& st = S();
    st.drops.fetch_add(1, std::memory_order_relaxed);
    std::vector<const Rec*> line;
    bool after_drop = false;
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
    bool float_line = line.size() > 1;
    for (std::size_t i = 0; i + 1 < line.size(); ++i)
    { if (!TappedBy(line[i]->pre, line[i]->post).empty()) { float_line = false; break; } }
    const bool float_pre = line[0]->pre.floating_mana.Total() + line[0]->pre.floating_creature_mana.Total() > 0;
    if (float_line) { st.a_float_line.fetch_add(1, std::memory_order_relaxed); }
    if (float_pre) { st.a_float_pre.fetch_add(1, std::memory_order_relaxed); }
    const std::string fx = std::string(float_line ? ",\"float_line\":1" : "") + (float_pre ? ",\"float_pre\":1" : "");
    Run R;
    InitRun(R, line.size());
    const std::string um = UnmodeledIn(line);
    if (!um.empty())
    {
        st.a_unmodeled.fetch_add(1, std::memory_order_relaxed);
        R.unmod_why = um;
        Log(st, "A", f, line, "unmodeled", R, 0, (after_drop ? ",\"after_drop\":1" : "") + fx);
        return;
    }
    if (line.size() == 1)
    {
        st.a_single.fetch_add(1, std::memory_order_relaxed);
        Log(st, "A", f, line, "single", R, 0, (after_drop ? ",\"after_drop\":1" : "") + fx);
        return;
    }
    const auto t0 = std::chrono::steady_clock::now();
    const char* res = nullptr;
    bool ok = false;
    {
        ProbeScope scope;
        if (!RestBound(R, line, 0, line[0]->pre)) { res = "root-infeasible"; }
        else
        {
            ok = Dfs(R, line, 0, line[0]->pre, /*native_path=*/true, /*use_recorded=*/true, /*native_only=*/false);
            res = ok ? "realised" : R.error ? "error" : R.capped ? "capped" : "exhausted";
        }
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
    if (R.restored > 0) { st.a_root_restored.fetch_add(1, std::memory_order_relaxed); }
    const bool used_float = ok && PathUsedFloat(R);
    if (ok)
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
        else if (std::string(res) == "root-infeasible") { st.a_root_inf.fetch_add(1, std::memory_order_relaxed); }
        else if (R.capped) { st.a_capped.fetch_add(1, std::memory_order_relaxed); }
        else { st.a_exhausted.fetch_add(1, std::memory_order_relaxed); }
    }
    if (!ok && R.enum_trunc) { st.a_enum_trunc.fetch_add(1, std::memory_order_relaxed); }
    Log(st, "A", f, line, res, R, us,
        std::string(R.enum_trunc ? ",\"enum_trunc\":1" : "") + (used_float ? ",\"float\":1" : "")
        + (R.last_float ? ",\"last_float\":1" : "") + (R.restored > 0 ? ",\"restored\":1" : "")
        + std::string(after_drop ? ",\"after_drop\":1" : "") + ",\"memo_hits\":" + std::to_string(R.memo_hits)
        + ",\"unmod_skips\":" + std::to_string(R.unmod) + ",\"float_calls\":" + std::to_string(R.float_calls) + fx);
}

// HOOK B's miss diagnostic: the first line-keep payment of the line whose result is NOT among the enumerated payments
// (both stages) on its own recorded board -- an enumeration gap -- with what it did against the payer's own payment.
// -1 when every line-keep payment is enumerable (the miss is then not the enumeration's: transfer, bound, memo, caps).
int GapAt(const std::vector<const Rec*>& line, std::string& detail)
{
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const Rec& r = *line[i];
        if (!r.lrk_fired) { continue; }
        Run E;
        InitRun(E, 1);
        E.cap = 1 << 30;
        std::set<std::vector<int>> keys;
        std::vector<GameState> opts;
        std::vector<std::string> how;
        if (GenericOn())
        {
            std::set<std::vector<int>> k0;
            Enumerate(E, r.pre, r, false, true, opts, k0);
            if (!opts.empty()) { keys.insert(CKey(opts[0])); }
            EnumerateGeneric(E, r.pre, r, i + 1 < line.size() ? &line[i + 1]->pre : nullptr, false, opts, how, keys);
            if (keys.count(CKey(r.post)) != 0) { continue; }
        }
        else
        {
            Enumerate(E, r.pre, r, false, false, opts, keys);
            if (FloatOn()) { EnumerateFloat(E, r.pre, r, keys, opts, how, false); }
            if (keys.count(Key(r.post)) != 0) { continue; }
        }
        GameState g = r.pre;
        Run G;
        InitRun(G, 1);
        const bool gok = Pay(g, r, G);
        detail = ",\"gap_at\":" + std::to_string(i) + ",\"gap_card\":" + JStr(r.name) + ",\"gap_bill\":"
               + JStr(r.bill.ToString()) + ",\"gap_pre_float\":" + JStr(PoolStr(r.pre)) + ",\"gap_lrk_taps\":"
               + JStr(TapNames(r.pre, r.post)) + ",\"gap_lrk_float\":" + JStr(PoolStr(r.post))
               + ",\"gap_payer_taps\":" + JStr(gok ? TapNames(r.pre, g) : std::string("FAIL")) + ",\"gap_payer_float\":"
               + JStr(gok ? PoolStr(g) : std::string("-")) + ",\"gap_opts\":" + std::to_string(opts.size())
               + (E.enum_trunc ? ",\"gap_trunc\":1" : "");
        return static_cast<int>(i);
    }
    return -1;
}

// HOOK B: the frame's recorded payments fired the line-keep rung. From the first such payment on, replay the frame's
// paid casts with the rung suppressed: the payer's choice alone (strands?), then the backtracker (realises?).
void HookB(Frame& f)
{
    std::size_t first = f.recs.size();
    int fired = 0;
    for (std::size_t i = 0; i < f.recs.size(); ++i)
    {
        const Rec& r = f.recs[i];
        if (r.done && r.ok && r.lrk_fired) { ++fired; if (first == f.recs.size()) { first = i; } }
    }
    if (fired == 0) { return; }
    Stats& st = S();
    st.b_frames.fetch_add(1, std::memory_order_relaxed);
    std::vector<const Rec*> line;
    for (std::size_t i = first; i < f.recs.size(); ++i)
    { if (f.recs[i].done && f.recs[i].ok) { line.push_back(&f.recs[i]); } }
    Run R;
    InitRun(R, line.size());
    if (line.size() == 1)
    {
        st.b_last.fetch_add(1, std::memory_order_relaxed);   // no later recorded cast: the rest it kept is not a cast here
        Log(st, "B", f, line, "last", R, 0, "");
        return;
    }
    const std::string um = UnmodeledIn(line);
    if (!um.empty())
    {
        st.b_unmodeled.fetch_add(1, std::memory_order_relaxed);
        R.unmod_why = um;
        Log(st, "B", f, line, "unmodeled", R, 0, "");
        return;
    }
    const auto t0 = std::chrono::steady_clock::now();
    const char* res = nullptr;
    bool greedy_ok = false, bt_ok = false;
    int greedy_calls = 0;
    std::string greedy_taps, gap;
    int gap_at = -1;
    {
        ProbeScope scope;
        Run G;
        InitRun(G, line.size());
        greedy_ok = Dfs(G, line, 0, line[0]->pre, false, false, /*native_only=*/true);
        greedy_calls = G.calls;
        if (G.conflicts + G.unmod > 0 && !greedy_ok) { res = "unmodeled"; R.unmod_why = G.unmod_why; }
        else if (G.error) { res = "error"; }
        else if (greedy_ok) { res = "greedy-ok"; }
        else
        {
            for (std::size_t i = 0; i < G.alt_taps.size(); ++i)
            { if (!G.alt_taps[i].empty()) { greedy_taps += (greedy_taps.empty() ? "" : " | ") + G.alt_taps[i]; } }
            bt_ok = Dfs(R, line, 0, line[0]->pre, false, false, false);
            res = bt_ok ? "realised" : R.error ? "error" : R.capped ? "capped" : "exhausted";
        }
        R.calls += greedy_calls;
    }
    const long long us = Since(t0);   // the miss diagnostic below is not the backtracker's cost
    if (!greedy_ok && !bt_ok && std::string(res) != "unmodeled")
    {
        ProbeScope scope;
        gap_at = GapAt(line, gap);
    }
    st.b_nodes.fetch_add(R.calls, std::memory_order_relaxed);
    st.b_us.fetch_add(us, std::memory_order_relaxed);
    st.b_float_calls.fetch_add(R.float_calls, std::memory_order_relaxed);
    MaxInto(st.b_max_us, us);
    st.b_hist[Bucket(R.calls)].fetch_add(1, std::memory_order_relaxed);
    const std::string r(res);
    bool same_end = false;
    const bool used_float = bt_ok && PathUsedFloat(R);
    if (r == "unmodeled") { st.b_unmodeled.fetch_add(1, std::memory_order_relaxed); }
    else if (r == "error") { st.b_error.fetch_add(1, std::memory_order_relaxed); }
    else if (r == "greedy-ok") { st.b_greedy_ok.fetch_add(1, std::memory_order_relaxed); }
    else
    {
        st.b_greedy_strands.fetch_add(1, std::memory_order_relaxed);
        if (r == "realised")
        {
            st.b_realised.fetch_add(1, std::memory_order_relaxed);
            if (used_float) { st.b_realised_float.fetch_add(1, std::memory_order_relaxed); }
            same_end = R.final_key == Key(line.back()->post);
            if (same_end) { st.b_same_end.fetch_add(1, std::memory_order_relaxed); }
        }
        else
        {
            if (r == "capped") { st.b_capped.fetch_add(1, std::memory_order_relaxed); }
            else { st.b_exhausted.fetch_add(1, std::memory_order_relaxed); }
            (gap_at >= 0 ? st.b_gap : st.b_nogap).fetch_add(1, std::memory_order_relaxed);
        }
    }
    Log(st, "B", f, line, res, R, us,
        ",\"fired\":" + std::to_string(fired) + (same_end ? ",\"same_end\":1" : "") + (used_float ? ",\"float\":1" : "")
        + (R.enum_trunc ? ",\"enum_trunc\":1" : "") + ",\"float_calls\":" + std::to_string(R.float_calls)
        + ",\"conf\":" + std::to_string(R.conflicts) + ",\"unmod_skips\":" + std::to_string(R.unmod)
        + (greedy_taps.empty() ? std::string() : ",\"greedy\":" + JStr(greedy_taps)) + gap);
}
}   // namespace

FrameScope::FrameScope(GameState& s, bool is_pre_combat, const void*)
{
    if (!On() || t_busy != 0 || manaoracle::t_hook != nullptr) { return; }
    armed = true;
    auto f = std::make_unique<Frame>();
    f->ctx = (&s == t_ctx_state) ? t_ctx_kind : 0;
    f->saved_ctx = t_cur_ctx;
    t_cur_ctx = f->ctx;
    S().applies.fetch_add(1, std::memory_order_relaxed);
    f->s = &s;
    f->pre_combat = is_pre_combat;
    f->uncaught = std::uncaught_exceptions();
    t_frames.push_back(std::move(f));
}

FrameScope::~FrameScope()
{
    if (!armed) { return; }
    std::unique_ptr<Frame> f = std::move(t_frames.back());
    t_frames.pop_back();
    struct Restore { int v; ~Restore() { t_cur_ctx = v; } } restore{ f->saved_ctx };
    if (std::uncaught_exceptions() > f->uncaught) { return; }   // an aborted apply: nothing settled
    if (!f->recs.empty()) { S().frames_rec.fetch_add(1, std::memory_order_relaxed); }
    try { HookB(*f); } catch (...) { S().b_error.fetch_add(1, std::memory_order_relaxed); }
}

void NoteLrkFire()
{
    if (!On() || t_busy != 0) { return; }
    ++t_lrk_fires;
    S().lrk_fires_all.fetch_add(1, std::memory_order_relaxed);
}

void CastPre(const GameState& s, const ManaCost& bill, bool for_creature, const Card& spell, int sac_victim,
             int reserved_host, const char* name, const char* unmodeled_why)
{
    if (!On() || t_busy != 0 || t_frames.empty()) { return; }
    Frame& f = *t_frames.back();
    if (f.s != &s) { return; }
    f.recs.emplace_back();
    Rec& r = f.recs.back();
    SnapCopy(s, r.pre);
    if (SnapCheckOn()) { r.pre_full = std::make_unique<GameState>(s); }
    if (reserved_host > 0)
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
    r.name = name != nullptr ? name : "?";
    if (unmodeled_why != nullptr) { r.unmodeled = unmodeled_why; }
    r.lrk0 = t_lrk_fires;
    f.pending = true;
    Stats& st = S();
    st.casts.fetch_add(1, std::memory_order_relaxed);
    if (unmodeled_why != nullptr) { st.cast_unmodeled.fetch_add(1, std::memory_order_relaxed); }
}

void CastPost(const GameState& s, bool ok)
{
    if (!On() || t_busy != 0 || t_frames.empty()) { return; }
    Frame& f = *t_frames.back();
    if (f.s != &s || !f.pending) { return; }
    f.pending = false;
    Rec& r = f.recs.back();
    r.done = true;
    r.ok = ok;
    r.lrk_fired = t_lrk_fires != r.lrk0;
    if (r.lrk_fired) { S().lrk_fires_cast.fetch_add(static_cast<long long>(t_lrk_fires - r.lrk0), std::memory_order_relaxed); }
    if (ok)
    {
        SnapCopy(s, r.post);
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
        return;
    }
    try { HookA(f, r); } catch (...) { S().a_error.fetch_add(1, std::memory_order_relaxed); }
}
}   // namespace linepay
