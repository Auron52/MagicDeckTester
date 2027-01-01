#pragma once
// FILL MODE (MTG_FILL=1; USER 2027-01-01): "if we have a process tapering off maybe it actually makes sense to have an
// auto mode that track the number of cores in use and occasionally bump our usage up as the previous runner tapers off".
//
// A batch started with it runs at the lowest priority and plays games only on cores nothing else is using. A sampler
// reads the WHOLE machine (every process, build and container on this kernel) and sets how many workers may take a new
// game; each worker asks before every game. Use scripts/box_fill.sh, which also bounds the memory and allows one filler.
//
// SCHEDULING ONLY: a game is seeded by its job + index and its budget is in work units, so when it runs cannot change its
// result. A game in flight is never stopped: when the main run wants its cores back the filler is at nice 19 until that
// game ends. Wall and ms figures of a fill run, and of anything beside it, mean nothing: a timing run goes through
// scripts/quiet_box.sh, which makes the filler stop taking games and waits for the ones in flight.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include "../core/EnvFlags.h"
#if defined(__linux__)
#include <fcntl.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace fillgate
{
struct Sample
{
    int       cores        = 1;
    double    idle         = 0;   // idle cores, averaged over the sampling interval
    double    runnable     = 0;   // threads running or waiting for a core, averaged over the interval
    long long mem_avail_mb = 0;
    bool      quiet        = false;   // a timing run has asked for the machine
};
struct Limits
{
    int       max_workers       = 1;
    long long reserve_mb        = 0;      // never grow into this much available memory
    long long mb_per_new_worker = 2048;   // what one more worker may need before the next sample shows it
};

// How many workers may take a new game, given how many may now. Pure: the whole policy is here.
inline int NextAllowed(int now, const Sample& s, const Limits& l)
{
    if (s.quiet) { return 0; }
    if (s.mem_avail_mb < l.reserve_mb) { return std::max(0, now - 1); }
    // More threads want a core than there are cores: give back the excess.
    const int over = static_cast<int>(s.runnable - s.cores + 0.5);
    if (over > 0) { return std::max(0, now - over); }
    if (s.idle < 1.5) { return now; }
    // Half of what is idle per step: the main run may be between stages and about to take it all back.
    const int by_cpu = std::max(1, static_cast<int>(s.idle / 2));
    const int by_mem = static_cast<int>((s.mem_avail_mb - l.reserve_mb) / std::max<long long>(1, l.mb_per_new_worker));
    return std::min(l.max_workers, now + std::min(by_cpu, by_mem));
}

// /proc/stat's "cpu" line -> (idle, total) ticks; iowait counts as idle. `runnable` = its procs_running.
inline bool ParseProcStat(std::istream& in, unsigned long long& idle, unsigned long long& total, int& runnable)
{
    bool cpu = false, run = false;
    std::string line;
    while (std::getline(in, line))
    {
        std::istringstream ls(line);
        std::string key;
        ls >> key;
        if (key == "cpu")
        {
            unsigned long long v = 0; idle = total = 0;
            for (int i = 0; i < 8 && (ls >> v); ++i) { total += v; if (i == 3 || i == 4) { idle += v; } }
            cpu = total > 0;
        }
        else if (key == "procs_running") { run = static_cast<bool>(ls >> runnable); }
    }
    return cpu && run;
}

class Gate
{
public:
    explicit Gate(int workers)
    {
        static const bool want = EnvOn("MTG_FILL");
        if (!want) { return; }
#if defined(__linux__)
        lim_.max_workers = workers;
        cores_ = std::max(1, static_cast<int>(::sysconf(_SC_NPROCESSORS_ONLN)));
        lim_.reserve_mb = static_cast<long long>(EnvInt("MTG_FILL_RESERVE_GB", 12)) * 1024;
        if (const char* q = std::getenv("MTG_FILL_QUIET_LOCK")) { quiet_fd_ = ::open(q, O_RDWR | O_CREAT | O_CLOEXEC, 0666); }
        if (const char* b = std::getenv("MTG_FILL_BUSY_LOCK"))  { busy_fd_  = ::open(b, O_RDWR | O_CREAT | O_CLOEXEC, 0666); }
        ::setpriority(PRIO_PROCESS, 0, 19);   // before the workers start, so they inherit it
        on_ = true;
        std::fprintf(stderr, "[batch] FILL mode: nice 19, up to %d workers on idle cores, %lld MB kept free "
                             "(a parked worker reads as idle in the heartbeat; timings of this run mean nothing)\n",
                     workers, lim_.reserve_mb);
        sampler_ = std::thread([this] { Run(); });
#else
        std::fprintf(stderr, "[batch] WARNING: MTG_FILL needs Linux -- running as an ordinary batch\n");
#endif
    }
    ~Gate()
    {
        { std::lock_guard<std::mutex> lk(mu_); stop_ = true; }
        cv_.notify_all();
        if (sampler_.joinable()) { sampler_.join(); }
#if defined(__linux__)
        if (quiet_fd_ >= 0) { ::close(quiet_fd_); }
        if (busy_fd_ >= 0)  { ::close(busy_fd_); }
#endif
    }
    Gate(const Gate&) = delete;
    Gate& operator=(const Gate&) = delete;

    // Blocks until one more game may start, or `drained()` says none is left to start. `true` = counted in flight:
    // pair it with Leave().
    template <class Drained>
    bool Enter(Drained drained)
    {
        if (!on_) { return false; }
        std::unique_lock<std::mutex> lk(mu_);
        while (!(in_flight_ < allowed_ && MarkBusy()))
        {
            if (stop_ || drained()) { return false; }
            cv_.wait_for(lk, std::chrono::seconds(1));
        }
        ++in_flight_;
        return true;
    }
    void Leave()
    {
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (--in_flight_ == 0) { ClearBusy(); }
        }
        cv_.notify_one();
    }

private:
    // The busy lock is held (shared) while any game is in flight: scripts/quiet_box.sh waits on it. Under mu_.
    bool MarkBusy()
    {
#if defined(__linux__)
        if (in_flight_ == 0 && busy_fd_ >= 0) { return ::flock(busy_fd_, LOCK_SH | LOCK_NB) == 0; }
#endif
        return true;
    }
    void ClearBusy()
    {
#if defined(__linux__)
        if (busy_fd_ >= 0) { ::flock(busy_fd_, LOCK_UN); }
#endif
    }
#if defined(__linux__)
    bool QuietAsked() const
    {
        if (quiet_fd_ < 0) { return false; }
        if (::flock(quiet_fd_, LOCK_SH | LOCK_NB) != 0) { return true; }
        ::flock(quiet_fd_, LOCK_UN);
        return false;
    }
    void Run()
    {
        constexpr int kTicks = 15;   // one sample a second, one decision every 15
        unsigned long long idle0 = 0, total0 = 0;
        int run = 0;
        { std::ifstream f("/proc/stat"); ParseProcStat(f, idle0, total0, run); }
        for (;;)
        {
            double runnable = 0;
            unsigned long long idle1 = idle0, total1 = total0;
            bool ok = true, quiet = false;
            for (int i = 0; i < kTicks && !quiet; ++i)
            {
                {
                    std::unique_lock<std::mutex> lk(mu_);
                    if (cv_stop_wait(lk)) { return; }
                }
                std::ifstream f("/proc/stat");
                ok = ParseProcStat(f, idle1, total1, run) && ok;
                runnable += run;
                quiet = QuietAsked();   // acted on within a second
            }
            Sample s;
            s.cores        = cores_;
            s.quiet        = quiet;
            s.runnable     = runnable / kTicks;
            s.idle         = ok && total1 > total0
                           ? static_cast<double>(cores_) * static_cast<double>(idle1 - idle0) / static_cast<double>(total1 - total0) : 0;
            s.mem_avail_mb = MemAvailMb();
            idle0 = idle1; total0 = total1;
            {
                std::lock_guard<std::mutex> lk(mu_);
                // Grow from what is really running: near the end of the queue the allowance would otherwise run away.
                const int base = s.idle >= 1.5 ? std::min(allowed_, in_flight_ + 1) : allowed_;
                allowed_ = NextAllowed(base, s, lim_);
            }
            cv_.notify_all();
        }
    }
    // One second, or true when the gate is going away.
    bool cv_stop_wait(std::unique_lock<std::mutex>& lk)
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(1);
        while (!stop_ && std::chrono::steady_clock::now() < until) { cv_.wait_until(lk, until); }
        return stop_;
    }
    static long long MemAvailMb()
    {
        std::ifstream f("/proc/meminfo");
        std::string key, unit;
        long long kb = 0;
        while (f >> key >> kb) { std::getline(f, unit); if (key == "MemAvailable:") { return kb / 1024; } }
        return 0;
    }
#endif

    bool                    on_ = false;
    bool                    stop_ = false;
    int                     cores_ = 1;
    int                     allowed_ = 0;
    int                     in_flight_ = 0;
    int                     quiet_fd_ = -1, busy_fd_ = -1;
    Limits                  lim_;
    std::mutex              mu_;
    std::condition_variable cv_;
    std::thread             sampler_;
};

// One game's place in the filler (left on every exit from the worker's iteration).
struct Seat
{
    template <class Drained>
    Seat(Gate& g, Drained drained) : g_(g), held_(g.Enter(drained)) {}
    ~Seat() { if (held_) { g_.Leave(); } }
    Seat(const Seat&) = delete;
    Seat& operator=(const Seat&) = delete;
    Gate& g_;
    bool  held_;
};
}   // namespace fillgate
