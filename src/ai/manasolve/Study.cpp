#include "Study.h"

#include "LineQuery.h"
#include "ResourceSolver.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <mutex>
#include <string>

namespace manasolve::study
{
namespace
{
std::mutex g_output_mutex;

std::FILE* Output()
{
    static std::FILE* out = [] {
        const char* path = std::getenv("MTG_MANA_L2_STUDY_OUT");
        if (path == nullptr || *path == '\0') { return stderr; }
        std::FILE* f = std::fopen(path, "a");
        return f != nullptr ? f : stderr;
    }();
    return out;
}

void Write(const GameState& state, const char* source, const char* job, int game_index,
           int root_actions, int nested, int recorded, int steps, const char* verdict,
           long long micros, const char* reason)
{
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::fprintf(Output(), "[l2-root] job=%s gi=%d seed=%llu turn=%d src=%s root=%d nested=%d recorded=%d steps=%d verdict=%s us=%lld reason=%s\n",
                 job != nullptr ? job : "-", game_index,
                 static_cast<unsigned long long>(state.game_seed), state.turn_number,
                 source != nullptr ? source : "-", root_actions, nested, recorded, steps,
                 verdict, micros, reason != nullptr ? reason : "-");
    std::fflush(Output());
}
}

void ObserveRoot(const GameState& state, const TurnSolver::Plan& selected, bool pre_combat,
                 const char* source, const char* job, int game_index)
{
    const bool recorded = !selected.breakpoint_actions.empty();
    if (!recorded && selected.bp_choice < 0) { return; }

    int nested = 0;
    for (const Action& a : selected.actions) { nested += !a.breakpoint_casts.empty(); }

    // A's level-1 query describes only the root actions. Removing the
    // continuation pins makes that model question explicit. Its answer is not
    // evidence that the selected full plan pays, or even that this is the exact
    // prefix before the first draw; the later experiment will replay candidates.
    TurnSolver::Plan root = selected;
    root.breakpoint_actions.clear();
    root.bp_choice = -1;
    root.bp_pre.clear();
    root.bp_all = false;
    try
    {
        const auto start = std::chrono::steady_clock::now();
        LineQuery q = LineQueryFromPlan(state, root, pre_combat);
        q.site = "l2-root-coverage";
        SearchBudget budget(100000);
        q.budget = &budget;
        auto solver = MakeResourceSolver();
        const Verdict v = SolveChecked(*solver, q);
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - start).count();
        std::string reason = v.unmodeled_reason.substr(0, 160);
        for (char& c : reason) { if (c == '\n' || c == '\r' || c == '\t' || c == ' ') { c = '_'; } }
        if (reason.empty()) { reason = "-"; }
        Write(state, source, job, game_index, static_cast<int>(root.actions.size()), nested,
              recorded ? 1 : 0, static_cast<int>(q.steps.size()), KindName(v.kind), us, reason.c_str());
    }
    catch (const std::exception&)
    {
        Write(state, source, job, game_index, static_cast<int>(root.actions.size()), nested,
              recorded ? 1 : 0, -1, "exception", -1, "std");
    }
    catch (...)
    {
        Write(state, source, job, game_index, static_cast<int>(root.actions.size()), nested,
              recorded ? 1 : 0, -1, "exception", -1, "unknown");
    }
}
}
