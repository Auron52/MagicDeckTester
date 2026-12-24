// LINE-PAYER STEP-0 PROBE (MTG_LINEPAY_PROBE). See LinePayProbe.h. DIAGNOSTIC, DEFAULT OFF, count-only.
#include "LinePayProbe.h"
#include "TurnSolver.h"
#include "EscStats.h"
#include "ManaOracle.h"
#include "../cards/CardDatabase.h"
#include "../core/GameLogger.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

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
        a_realised_nodes{0}, a_realised_us{0}, a_max_us{0}, a_float_line{0}, a_float_pre{0}, a_prefix_inf{0}, a_prefix_inf_real{0}, a_prefix_inf_exh{0}, a_enum_trunc{0};
    std::atomic<long long> a_hist_real[kHist]{}, a_hist_fail[kHist]{};
    // hook B
    std::atomic<long long> lrk_fires_all{0}, lrk_fires_cast{0}, b_frames{0}, b_last{0}, b_unmodeled{0},
        b_greedy_ok{0}, b_greedy_strands{0}, b_realised{0}, b_exhausted{0}, b_capped{0}, b_error{0}, b_nodes{0},
        b_us{0}, b_max_us{0}, b_same_end{0};
    std::atomic<long long> b_hist[kHist]{};
    std::atomic<long long> lines_logged{0};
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
                "[linepay] job=%s applies=%lld frames_rec=%lld casts=%lld cast_unmod=%lld | A drops=%lld unrec=%lld "
                "single=%lld after_drop=%lld unmod=%lld root_inf=%lld realised=%lld exhausted=%lld capped=%lld err=%lld "
                "nodes=%lld us=%lld max_us=%lld conflicts=%lld bound_prunes=%lld real_nodes=%lld real_us=%lld float_line=%lld float_pre=%lld prefix_inf=%lld prefix_inf_real=%lld prefix_inf_exh=%lld enum_trunc=%lld "
                "hist_real=%s hist_fail=%s | B lrk_all=%lld lrk_cast=%lld frames=%lld last=%lld unmod=%lld greedy_ok=%lld "
                "greedy_strands=%lld realised=%lld exhausted=%lld capped=%lld err=%lld nodes=%lld us=%lld max_us=%lld "
                "same_end=%lld hist=%s\n",
                job.c_str(), s.applies.load(), s.frames_rec.load(), s.casts.load(), s.cast_unmodeled.load(),
                s.drops.load(), s.drops_unrec.load(), s.a_single.load(), s.a_after_drop.load(), s.a_unmodeled.load(),
                s.a_root_inf.load(), s.a_realised.load(), s.a_exhausted.load(), s.a_capped.load(), s.a_error.load(),
                s.a_nodes.load(), s.a_us.load(), s.a_max_us.load(), s.a_conflicts.load(), s.a_bound_prunes.load(),
                s.a_realised_nodes.load(), s.a_realised_us.load(), s.a_float_line.load(), s.a_float_pre.load(), s.a_prefix_inf.load(), s.a_prefix_inf_real.load(), s.a_prefix_inf_exh.load(), s.a_enum_trunc.load(), h(s.a_hist_real).c_str(), h(s.a_hist_fail).c_str(),
                s.lrk_fires_all.load(), s.lrk_fires_cast.load(), s.b_frames.load(), s.b_last.load(),
                s.b_unmodeled.load(), s.b_greedy_ok.load(), s.b_greedy_strands.load(), s.b_realised.load(),
                s.b_exhausted.load(), s.b_capped.load(), s.b_error.load(), s.b_nodes.load(), s.b_us.load(),
                s.b_max_us.load(), s.b_same_end.load(), h(s.b_hist).c_str());
        }
        if (Out() != nullptr) { std::fflush(Out()); }
    }
} g_report;

// ---- frames and records ----------------------------------------------------------------------------------------
struct Rec
{
    GameState pre, post;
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
Tx Transfer(const GameState& a_post, const GameState& n_post, const GameState& n_next, GameState& out, std::string* why)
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
        if (Find(n_post, a.card.m_number) >= 0 || Find(out, a.card.m_number) >= 0) { continue; }
        if (Find(n_next, a.card.m_number) >= 0) { continue; }   // re-entered between: native's object stands
        out.battlefield.push_back(a);   // the native payment spent it, the alternative kept it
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
constexpr std::size_t kMaxOpts = 16;   // distinct payments per cast
constexpr std::size_t kMaxHold = 3;    // sources held out at once
constexpr int kMaxEnumCalls = 48;      // payer calls per cast's enumeration

struct Run
{
    int calls = 0, cap = 3000, conflicts = 0, unmod = 0, bound_prunes = 0, memo_hits = 0;
    bool capped = false, error = false, enum_trunc = false;
    std::string unmod_why;
    std::vector<std::string> alt_taps;   // the realised path's taps, per line step
    std::vector<int> choice;             // the realised path's option index, per line step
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
               std::vector<GameState>& out)
{
    GameState o0;
    if (recorded_first) { o0 = r.post; }
    else { o0 = a_pre; if (!Pay(o0, r, R)) { return; } }
    std::set<std::vector<int>> keys;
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

// The relaxed rest-of-line bound: carry `x` (the board before line[from]) through the native world to the line's last
// cast WITHOUT paying anything (every later source arrives, untapped), then ask the payer for the SUMMED bill of
// line[from..]. A relaxation of paying them one at a time, so a failure proves no payment of the earlier casts helps.
bool RestBound(Run& R, const std::vector<const Rec*>& line, std::size_t from, const GameState& x)
{
    GameState cur = x;
    for (std::size_t m = from; m + 1 < line.size(); ++m)
    {
        GameState nx;
        if (Transfer(cur, line[m]->post, line[m + 1]->pre, nx, nullptr) != Tx::Ok) { return true; }   // no proof
        cur = std::move(nx);
    }
    ManaCost sum{};
    bool fc = false;
    for (std::size_t m = from; m < line.size(); ++m) { AddManaCost(sum, line[m]->bill); fc = fc || line[m]->for_creature; }
    ++R.calls;   // no spell / victim scope: an unset scope answers YES (permissive), so the bound stays a relaxation
    try { return TapForCostDirect(cur, sum, fc); }
    catch (...) { R.error = true; return true; }
}

// The PREFIX bound (diagnostic): the summed bound checked at EVERY later cast, not just the last. For each m in
// (from, last], the summed bill of line[from..m] must be payable from the board before line[m] with nothing paid.
// A sequential payment can only use sources present by the time it pays, so a source that arrives later in the line
// (Sol Ring, a dork) cannot fund an earlier cast -- which the last-cast summed bound lets it do. Still a relaxation
// unless a source LEAVES between casts (the summed bound shares that caveat); the probe checks it against the DFS.
bool PrefixBound(Run& R, const std::vector<const Rec*>& line, std::size_t from, const GameState& x)
{
    GameState cur = x;
    ManaCost sum{};
    bool fc = false;
    for (std::size_t m = from; m < line.size(); ++m)
    {
        if (m > from)
        {
            GameState nx;
            if (Transfer(cur, line[m - 1]->post, line[m]->pre, nx, nullptr) != Tx::Ok) { return true; }   // no proof
            cur = std::move(nx);
        }
        AddManaCost(sum, line[m]->bill);
        fc = fc || line[m]->for_creature;
        if (m == from) { continue; }
        ++R.calls;
        GameState probe = cur;
        try { if (!TapForCostDirect(probe, sum, fc)) { return false; } }
        catch (...) { R.error = true; return true; }
    }
    return true;
}

bool Dfs(Run& R, const std::vector<const Rec*>& line, std::size_t t, const GameState& a_pre, bool native_path,
         bool use_recorded, bool native_only)
{
    if (R.calls >= R.cap) { R.capped = true; return false; }
    const Rec& r = *line[t];
    if (t + 1 == line.size())
    {
        GameState x = a_pre;
        const bool ok = Pay(x, r, R);
        if (ok) { R.alt_taps[t] = TapNames(a_pre, x); R.final_key = Key(x); }
        return ok;
    }
    std::pair<std::size_t, std::vector<int>> memo{ t, Key(a_pre) };
    if (!native_only && R.dead.count(memo) != 0) { ++R.memo_hits; return false; }
    std::vector<GameState> opts;
    Enumerate(R, a_pre, r, native_path && use_recorded, native_only, opts);
    for (std::size_t o = 0; o < opts.size(); ++o)
    {
        const bool nat = native_path && use_recorded && o == 0;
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
        R.choice[t] = static_cast<int>(o);
        R.alt_taps[t] = TapNames(a_pre, opts[o]);
        if (Dfs(R, line, t + 1, next, nat, use_recorded, native_only)) { return true; }
        if (R.capped || R.error) { return false; }
    }
    if (!native_only && !R.capped) { R.dead.insert(std::move(memo)); }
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
        if (r.done && r.ok) { j += ",\"native\":" + JStr(TapNames(r.pre, r.post)); }
        if (r.lrk_fired) { j += ",\"lrk\":1"; }
        if (i < R.alt_taps.size() && !R.alt_taps[i].empty()) { j += ",\"alt\":" + JStr(R.alt_taps[i]); }
        if (i < R.choice.size() && R.choice[i] > 0) { j += ",\"opt\":" + std::to_string(R.choice[i]); }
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
    // mana up front); and FLOAT-PRE: mana floated before the line's first cast. Hold-outs cannot re-choose spent float.
    bool float_line = line.size() > 1;
    for (std::size_t i = 0; i + 1 < line.size(); ++i)
    { if (!TappedBy(line[i]->pre, line[i]->post).empty()) { float_line = false; break; } }
    const bool float_pre = line[0]->pre.floating_mana.Total() + line[0]->pre.floating_creature_mana.Total() > 0;
    if (float_line) { st.a_float_line.fetch_add(1, std::memory_order_relaxed); }
    if (float_pre) { st.a_float_pre.fetch_add(1, std::memory_order_relaxed); }
    const std::string fx = std::string(float_line ? ",\"float_line\":1" : "") + (float_pre ? ",\"float_pre\":1" : "");
    Run R;
    R.cap = NodeCap();
    R.alt_taps.assign(line.size(), std::string());
    R.choice.assign(line.size(), 0);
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
    bool ok = false, prefix_inf = false;
    int prefix_calls = 0;
    {
        ProbeScope scope;
        if (!RestBound(R, line, 0, line[0]->pre)) { res = "root-infeasible"; }
        else
        {
            Run P;
            prefix_inf = !PrefixBound(P, line, 0, line[0]->pre);
            prefix_calls = P.calls;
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
    if (ok)
    {
        st.a_realised.fetch_add(1, std::memory_order_relaxed);
        st.a_realised_nodes.fetch_add(R.calls, std::memory_order_relaxed);
        st.a_realised_us.fetch_add(us, std::memory_order_relaxed);
        st.a_hist_real[Bucket(R.calls)].fetch_add(1, std::memory_order_relaxed);
    }
    else
    {
        st.a_hist_fail[Bucket(R.calls)].fetch_add(1, std::memory_order_relaxed);
        if (R.error) { st.a_error.fetch_add(1, std::memory_order_relaxed); }
        else if (std::string(res) == "root-infeasible") { st.a_root_inf.fetch_add(1, std::memory_order_relaxed); }
        else if (R.capped) { st.a_capped.fetch_add(1, std::memory_order_relaxed); }
        else { st.a_exhausted.fetch_add(1, std::memory_order_relaxed); }
    }
    if (prefix_inf)
    {
        st.a_prefix_inf.fetch_add(1, std::memory_order_relaxed);
        if (ok) { st.a_prefix_inf_real.fetch_add(1, std::memory_order_relaxed); }   // must stay 0 (soundness check)
        else if (!R.capped && !R.error) { st.a_prefix_inf_exh.fetch_add(1, std::memory_order_relaxed); }
    }
    if (!ok && R.enum_trunc) { st.a_enum_trunc.fetch_add(1, std::memory_order_relaxed); }
    Log(st, "A", f, line, res, R, us,
        std::string(prefix_inf ? ",\"prefix_inf\":1,\"prefix_calls\":" + std::to_string(prefix_calls) : "")
        + (R.enum_trunc ? ",\"enum_trunc\":1" : "")
        + std::string(after_drop ? ",\"after_drop\":1" : "") + ",\"memo_hits\":" + std::to_string(R.memo_hits)
        + ",\"unmod_skips\":" + std::to_string(R.unmod) + fx);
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
    R.cap = NodeCap();
    R.alt_taps.assign(line.size(), std::string());
    R.choice.assign(line.size(), 0);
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
    std::string greedy_taps;
    {
        ProbeScope scope;
        Run G;
        G.cap = NodeCap();
        G.alt_taps.assign(line.size(), std::string());
        G.choice.assign(line.size(), 0);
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
    const long long us = Since(t0);
    st.b_nodes.fetch_add(R.calls, std::memory_order_relaxed);
    st.b_us.fetch_add(us, std::memory_order_relaxed);
    MaxInto(st.b_max_us, us);
    st.b_hist[Bucket(R.calls)].fetch_add(1, std::memory_order_relaxed);
    const std::string r(res);
    bool same_end = false;
    if (r == "unmodeled") { st.b_unmodeled.fetch_add(1, std::memory_order_relaxed); }
    else if (r == "error") { st.b_error.fetch_add(1, std::memory_order_relaxed); }
    else if (r == "greedy-ok") { st.b_greedy_ok.fetch_add(1, std::memory_order_relaxed); }
    else
    {
        st.b_greedy_strands.fetch_add(1, std::memory_order_relaxed);
        if (r == "realised")
        {
            st.b_realised.fetch_add(1, std::memory_order_relaxed);
            same_end = R.final_key == Key(line.back()->post);
            if (same_end) { st.b_same_end.fetch_add(1, std::memory_order_relaxed); }
        }
        else if (r == "capped") { st.b_capped.fetch_add(1, std::memory_order_relaxed); }
        else { st.b_exhausted.fetch_add(1, std::memory_order_relaxed); }
    }
    Log(st, "B", f, line, res, R, us,
        ",\"fired\":" + std::to_string(fired) + (same_end ? ",\"same_end\":1" : "") + (greedy_taps.empty() ? std::string() : ",\"greedy\":" + JStr(greedy_taps)));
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
    r.pre = s;
    if (reserved_host > 0)
    {
        const int i = Find(r.pre, reserved_host);
        if (i >= 0) { r.pre.battlefield[i].tapped = false; }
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
    if (ok) { r.post = s; return; }
    try { HookA(f, r); } catch (...) { S().a_error.fetch_add(1, std::memory_order_relaxed); }
}
}   // namespace linepay
