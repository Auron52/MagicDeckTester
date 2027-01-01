// Fill mode's policy (src/runner/FillGate.h): how many workers may take a new game, given the machine's state.
#include <doctest/doctest.h>
#include "../../src/runner/FillGate.h"
#include <sstream>

namespace
{
fillgate::Sample S(double idle, double runnable, long long mem_mb = 40000, bool quiet = false)
{
    fillgate::Sample s;
    s.cores = 32; s.idle = idle; s.runnable = runnable; s.mem_avail_mb = mem_mb; s.quiet = quiet;
    return s;
}
fillgate::Limits L(int max_workers = 32)
{
    fillgate::Limits l;
    l.max_workers = max_workers; l.reserve_mb = 12000; l.mb_per_new_worker = 2000;
    return l;
}
}

TEST_CASE("fill mode: grows into idle cores, half of them a step, and stops at its maximum")
{
    CHECK(fillgate::NextAllowed(0, S(27, 5), L()) == 13);
    CHECK(fillgate::NextAllowed(13, S(14, 18), L()) == 20);
    CHECK(fillgate::NextAllowed(5, S(1.6, 30), L()) == 6);
    CHECK(fillgate::NextAllowed(5, S(1.0, 31), L()) == 5);      // one core is noise
    CHECK(fillgate::NextAllowed(4, S(20, 10), L(6)) == 6);
}

TEST_CASE("fill mode: gives cores back when more threads want one than there are")
{
    CHECK(fillgate::NextAllowed(10, S(0, 32), L()) == 10);
    CHECK(fillgate::NextAllowed(10, S(0, 36), L()) == 6);
    CHECK(fillgate::NextAllowed(3, S(0, 50), L()) == 0);
}

TEST_CASE("fill mode: memory bounds the growth and a shortage shrinks it")
{
    CHECK(fillgate::NextAllowed(0, S(27, 5, 16000), L()) == 2);    // 4 GB above the reserve = two workers
    CHECK(fillgate::NextAllowed(4, S(27, 5, 13000), L()) == 4);    // above the reserve, no room for one more
    CHECK(fillgate::NextAllowed(4, S(27, 5, 11000), L()) == 3);
    CHECK(fillgate::NextAllowed(0, S(27, 5, 11000), L()) == 0);
}

TEST_CASE("fill mode: a timing run stops it at once")
{
    CHECK(fillgate::NextAllowed(20, S(5, 10, 40000, true), L()) == 0);
}

TEST_CASE("fill mode: reads /proc/stat, counting iowait as idle")
{
    std::istringstream in("cpu  100 20 30 400 50 1 2 3 0 0\ncpu0 1 1 1 1 1 1 1 1 0 0\nctxt 5\nprocs_running 7\nprocs_blocked 0\n");
    unsigned long long idle = 0, total = 0;
    int run = 0;
    CHECK(fillgate::ParseProcStat(in, idle, total, run));
    CHECK(idle == 450);
    CHECK(total == 606);
    CHECK(run == 7);
    std::istringstream none("nothing here\n");
    CHECK_FALSE(fillgate::ParseProcStat(none, idle, total, run));
}

TEST_CASE("fill mode: off by default, a seat never waits")
{
    fillgate::Gate g(4);
    bool asked = false;
    { fillgate::Seat seat(g, [&] { asked = true; return true; }); CHECK_FALSE(seat.held_); }
    CHECK_FALSE(asked);
}
