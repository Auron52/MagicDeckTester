#pragma once
// duel-parworlds (2026-12-31): THE NC-K WORLDS ON PARALLEL LANES -- an IDENTITY-CLASS speedup for the human route.
// USER 2026-12-31: "One thing that we absolutely need to deal with is those super slow games. The duel running needs to
// be fast enough for a Human to play against at minimum. That means it cannot take several hours to play 1 game."
//
// A non-clairvoyant duel side decides a main phase on K joint samples (ai/NcK.h). AIEngine::TakeTurn runs the K world
// searches, the stage-2 cells, the deciding-cell re-scores and the death-rank measurements one after another on the
// side's thread, and the forecast games those searches read run on scratch threads the reader joins at once, so a human
// waits the decision's whole CPU while the box is otherwise idle. With MTG_DUEL_PAR_WORLDS=<threads> (DEFAULT 0 = the
// sequential path, unchanged) world k's work runs on LANE k, a thread prepared as the side's own thread (the duel
// runner's capture / install hooks below), at most <threads> lanes at once.
//
// WHY IT IS BYTE-IDENTICAL (docs/design/duel-parworlds.md):
//  * every world's work starts with nck::InstallSample(k), which clears the thread's per-game search caches
//    (TurnSolver::ClearPerGameCaches -- the same boundary that makes a batch game independent of the games that ran
//    before it on a reused worker thread) and installs world k's forecast; a lane runs world k's work in the SAME ORDER
//    as the sequential loop, so its caches see the same history;
//  * the vote's control flow stays on the deciding thread and takes every decision exactly as the sequential loop
//    does, from the same values (a cell runs only once every result its decision reads is in; NcK.h's bound reads only
//    the candidate's own earlier worlds), and results are committed in a fixed order;
//  * budgets are per search (SearchBudget units, never a wall clock), so a world's budget does not depend on when it
//    runs. Configurations whose accounting is shared across worlds fall back to the sequential path (AIEngine.cpp
//    ParWorldsAllowed): MTG_FCAST_POOL (one allowance for the whole decision), an armed game work ceiling or wall
//    deadline (gamework), the replay labels (roottrace::t_fd_sink) and the [nc-k] traces (output order).
// A lane is a fresh thread per decision; it joins (and drains its pooled scratch threads) before the decision ends.
#include "../core/EnvFlags.h"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace parworlds
{
// The lever: MTG_DUEL_PAR_WORLDS=<threads> (value-carrying; 0 or 1 = sequential; unset = g_default_threads, which is 0
// except on the human route, main.cpp RunClaudeDuel). t_threads >= 0 overrides both on this thread (unit tests).
inline int EnvThreads()
{
    static const int v = std::getenv("MTG_DUEL_PAR_WORLDS") != nullptr ? std::max(0, EnvInt("MTG_DUEL_PAR_WORLDS", 0)) : -1;
    return v;
}
inline std::atomic<int> g_default_threads{ 0 };
inline thread_local int t_threads = -1;
// The parallel-worlds MODE: the lever is set (any value >= 1, the sequential reference =1 included) or the human
// route's default is. It switches the plan-cache pool to its per-thread view on both arms (TurnSolver.cpp plancache
// "THE PER-THREAD VIEW"), so the sequential reference and the lanes admit alike. Process-wide (first set wins).
inline bool Mode()
{
    return EnvThreads() >= 1 || g_default_threads.load(std::memory_order_relaxed) > 0;
}
// THE SEQUENTIAL-LEVER HOOK. A lever whose per-search allowance depends on what the EARLIER searches of the vote spent is
// sequential by construction and must keep the vote on one thread. MTG_NCK_VOTE_POOL (wip/duel-speed2 b96e206d60: each
// vote search cut at its fair share of what is left) is one: when it lands, return VotePoolOn() here unless its
// fixed-allotment variant is selected (each search's allowance fixed up front from K and the decision budget), which
// can run on the lanes -- provided its per-search state (duelspeed::t_vote_* / t_vote_pr_end) is set inside the lane
// task from the world's own allotment, not carried across worlds. Until then nothing sets it.
inline bool SequentialLeverOn() { return false; }
// Votes that could have run on lanes, and why the sequential ones did not (bit i of the gate's cause mask, AIEngine.cpp).
// Printed once at exit when any vote was offered lanes. LOG ONLY.
struct Stats
{
    std::atomic<long long> votes{ 0 }, parallel{ 0 };
    std::atomic<long long> cause[7] = {};
    // The speculative stage 1 (AIEngine.cpp MTG_DUEL_PW_SPEC): kept / discarded after world 0.
    std::atomic<long long> spec_kept{ 0 }, spec_discarded{ 0 };
    void NoteSpec(bool kept) { (kept ? spec_kept : spec_discarded).fetch_add(1, std::memory_order_relaxed); }
    static Stats& Get() { static Stats s; return s; }
    void Note(unsigned why)
    {
        votes.fetch_add(1, std::memory_order_relaxed);
        if (why == 0) { parallel.fetch_add(1, std::memory_order_relaxed); }
        for (int i = 0; i < 7; ++i) { if ((why >> i) & 1u) { cause[i].fetch_add(1, std::memory_order_relaxed); } }
    }
    ~Stats()
    {
        if (votes.load() == 0) { return; }
        std::fprintf(stderr, "[parworlds] votes=%lld parallel=%lld sequential: traces=%lld fcast_pool=%lld work_ceiling=%lld "
                     "deadline=%lld turn_pool=%lld admission=%lld seq_lever=%lld spec_kept=%lld spec_discarded=%lld\n", votes.load(),
                     parallel.load(), cause[0].load(), cause[1].load(), cause[2].load(), cause[3].load(), cause[4].load(),
                     cause[5].load(), cause[6].load(), spec_kept.load(), spec_discarded.load());
    }
};
// The view's share of the plan-cache budget per thread in a batch / test (the human route sets max(8, K) first).
inline constexpr int kPlanShare = 8;
inline int Threads()
{
    if (t_threads >= 0) { return t_threads; }
    const int e = EnvThreads();
    return e >= 0 ? e : g_default_threads.load(std::memory_order_relaxed);
}

// The duel runner's hooks for a side's real turn (installed beside nck::t_sample; null = sequential). `capture` runs on
// the deciding thread and returns the thread state a lane must hold; `install` runs on a fresh lane before its first
// task; `lane_end` runs on the lane after its last task and returns what the lane added to the deciding thread's
// accumulators (log counters); `merge` adds that on the deciding thread; `finish` releases the lane's thread resources.
struct Hooks
{
    std::shared_ptr<void> (*capture)() = nullptr;
    void (*install)(const void* cap) = nullptr;
    std::shared_ptr<void> (*lane_end)(const void* cap) = nullptr;
    void (*merge)(const void* delta) = nullptr;
    void (*finish)() = nullptr;
};
inline thread_local const Hooks* t_hooks = nullptr;

// K lanes (one per world), each a thread running its tasks in post order; at most `max_run` tasks run at once.
// Construct and destroy on the deciding thread. Wait / WaitAll rethrow a task's exception there.
class Lanes
{
public:
    Lanes(int n, int max_run, const Hooks& h) : m_h(h), m_max(std::max(1, max_run)), m_lanes(static_cast<std::size_t>(n))
    {
        m_cap = m_h.capture != nullptr ? m_h.capture() : nullptr;
    }
    ~Lanes()
    {
        {
            std::lock_guard<std::mutex> lk(m_mx);
            m_quit = true;
        }
        m_cv.notify_all();
        for (Lane& l : m_lanes) { if (l.th.joinable()) { l.th.join(); } }
        // Merge in lane order (deterministic). A discarded set of lanes (speculative work not used) merges nothing.
        if (!m_discard) { for (Lane& l : m_lanes) { if (l.delta && m_h.merge != nullptr) { m_h.merge(l.delta.get()); } } }
    }
    // Drop everything the lanes did from the deciding thread's books (call after WaitAll; the destructor then merges nothing).
    void Discard() { m_discard = true; }
    Lanes(const Lanes&) = delete;
    Lanes& operator=(const Lanes&) = delete;

    // Post `fn` to lane `k`; returns its task id.
    int Post(int k, std::function<void()> fn)
    {
        Lane& l = m_lanes[static_cast<std::size_t>(k)];
        int id;
        {
            std::lock_guard<std::mutex> lk(m_mx);
            id = static_cast<int>(m_tasks.size());
            m_tasks.push_back(Task{ std::move(fn), false, nullptr });
            l.queue.push_back(id);
        }
        if (!l.th.joinable()) { l.th = std::thread([this, k] { Loop(k); }); }
        m_cv.notify_all();
        return id;
    }
    bool Done(int id)
    {
        std::lock_guard<std::mutex> lk(m_mx);
        return m_tasks[static_cast<std::size_t>(id)].done;
    }
    void Wait(int id)
    {
        std::unique_lock<std::mutex> lk(m_mx);
        m_cv.wait(lk, [&] { return m_tasks[static_cast<std::size_t>(id)].done; });
        if (m_tasks[static_cast<std::size_t>(id)].err) { std::rethrow_exception(m_tasks[static_cast<std::size_t>(id)].err); }
    }
    void WaitAll()
    {
        std::unique_lock<std::mutex> lk(m_mx);
        m_cv.wait(lk, [&] { return m_done == m_tasks.size(); });
        for (const Task& t : m_tasks) { if (t.err) { std::rethrow_exception(t.err); } }
    }
    // The number of finished tasks; WaitChange(n) blocks until it differs from n.
    std::size_t Finished()
    {
        std::lock_guard<std::mutex> lk(m_mx);
        return m_done;
    }
    void WaitChange(std::size_t n)
    {
        std::unique_lock<std::mutex> lk(m_mx);
        m_cv.wait(lk, [&] { return m_done != n; });
    }

private:
    struct Task
    {
        std::function<void()> fn;
        bool done = false;
        std::exception_ptr err;
    };
    struct Lane
    {
        std::thread th;
        std::vector<int> queue;   // task ids, post order
        std::size_t next = 0;
        std::shared_ptr<void> delta;
    };
    void Loop(int k)
    {
        Lane& l = m_lanes[static_cast<std::size_t>(k)];
        if (m_h.install != nullptr) { m_h.install(m_cap.get()); }
        for (;;)
        {
            int id = -1;
            Task* t = nullptr;
            std::function<void()> fn;
            {
                std::unique_lock<std::mutex> lk(m_mx);
                m_cv.wait(lk, [&] { return (l.next < l.queue.size() && m_running < m_max) || (m_quit && l.next >= l.queue.size()); });
                if (l.next >= l.queue.size()) { break; }   // quit with nothing left
                id = l.queue[l.next++];
                ++m_running;
                t = &m_tasks[static_cast<std::size_t>(id)];   // a deque element: its address is stable
                fn = std::move(t->fn);
            }
            std::exception_ptr err;
            try { fn(); } catch (...) { err = std::current_exception(); }
            fn = nullptr;
            {
                std::lock_guard<std::mutex> lk(m_mx);
                t->err = err;
                t->done = true;
                ++m_done;
                --m_running;
            }
            m_cv.notify_all();
        }
        if (m_h.lane_end != nullptr) { l.delta = m_h.lane_end(m_cap.get()); }
        if (m_h.finish != nullptr) { m_h.finish(); }
    }

    Hooks m_h;
    int m_max;
    std::shared_ptr<void> m_cap;
    std::vector<Lane> m_lanes;
    std::deque<Task> m_tasks;   // guarded by m_mx (push_back keeps every element's address: a running lane holds one)
    std::mutex m_mx;
    std::condition_variable m_cv;
    std::size_t m_done = 0;
    int m_running = 0;
    bool m_quit = false;
    bool m_discard = false;
};
}  // namespace parworlds
