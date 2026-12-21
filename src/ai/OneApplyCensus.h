#pragma once
// ONE-APPLIER CENSUS (MTG_ONE_APPLY_CENSUS, DIAGNOSTIC, DEFAULT OFF; =1 enables). Step 0 of the one-applier
// refactor (the executor applies its chosen plan through the SEARCH's applier, TurnSolver::ApplyPlan, and its
// own inline twin in AIEngine::TakeTurn is deleted). This measures how far apart the two appliers are TODAY
// without changing play: when a real main phase's plan is chosen, TakeTurn copies the state and applies the
// plan to the copy through TurnSolver::ApplyPlan -- quietly (RevealLogPause) and with every per-game cache,
// epoch and work counter isolated (TurnSolver::ObserverIsolationScope, the mana oracle's precedent) -- and at
// the end of the phase (GameEngine::MainPhase's exit) the copy's fingerprint is compared with the real state.
// One JSON line per phase goes to $MTG_ONE_APPLY_CENSUS_OUT (appended; stderr when unset).
// Play must be byte-identical with the census on or off (checked by a smoke run against ground truth).
#include "../core/EnvFlags.h"
#include <chrono>
#include <string>

struct GameState;

namespace onecensus
{
// DEFAULT OFF; =1 enables (diagnostic only, no play change).
inline bool On() { static const bool v = EnvOn("MTG_ONE_APPLY_CENSUS"); return v; }

// The executor's solves (AIEngine's SolveWithLookahead / Solve / ReshuffleAvgChoosePlan call sites), outermost
// only, so a phase's executor apply time can be reported net of its fresh re-solves.
inline thread_local int       t_solve_depth = 0;
inline thread_local long long t_solve_calls = 0;
inline thread_local long long t_solve_ns    = 0;
// Executor breakpoint re-solves (resolve_draw_breakpoint / the pod chain): all, and the MISMATCH ones (the
// occurrence carried the plan's searched continuation and it could not be replayed).
// ONE-APPLIER STEP 3, item 3: the live apply's breakpoint re-solve hook, one entry per call ("<site>:r" re-solved,
// "<site>:m" the executor's committed-line mirror, "<site>:0" depth 0), appended by AIEngine's hook and read by the
// census into its copy's record ("lr").
inline thread_local std::string t_lr_trace;
inline thread_local long long t_bp_resolves = 0;
inline thread_local long long t_bp_mismatch = 0;

struct SolveTimer
{
    bool outer = false;
    std::chrono::steady_clock::time_point t0{};
    SolveTimer()
    {
        if (!On()) { return; }
        outer = t_solve_depth++ == 0;
        if (outer) { t0 = std::chrono::steady_clock::now(); }
    }
    ~SolveTimer()
    {
        if (!On()) { return; }
        --t_solve_depth;
        if (!outer) { return; }
        ++t_solve_calls;
        t_solve_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now() - t0).count();
    }
    SolveTimer(const SolveTimer&) = delete;
    SolveTimer& operator=(const SolveTimer&) = delete;
};

// One executor solve call, timed (the call's value is returned unchanged).
template <class F> inline auto Timed(F&& f) -> decltype(f())
{
    SolveTimer t;
    return f();
}

inline void NoteExecBpResolve(bool mismatch)
{
    if (!On()) { return; }
    ++t_bp_resolves;
    if (mismatch) { ++t_bp_mismatch; }
}

// Compare and emit the pending census record of THIS real phase (no-op unless one is pending for `state`'s
// address, turn sequence and phase). Defined in AIEngine.cpp.
void PhaseEnd(const GameState& state, bool is_pre_combat, bool exceptional);

// MTG_ONE_APPLIER (step 2): record the lever's gate verdict on this phase's pending record ("apply" or the reason
// the plan stays on the executor path). Evaluated whenever the census is on, lever on or off, so a lever-off census
// names the phases the lever would take. No-op without a pending record.
void NoteOneApplier(const GameState& state, bool is_pre_combat, const char* verdict);

// MTG_POST_APPLY_ORACLE (PostApplyOracle.h): the post-apply payment audit's per-entry result on this phase's pending
// record ("pa"). No-op without a pending record.
void NotePayAudit(const GameState& state, bool is_pre_combat, const std::string& text);

// GameEngine::MainPhase's exit: every return path, after the trailing ResolveStack, the re-entry passes, the
// M2 fixpoint loop, Land's Edge and the damage backstop.
struct PhaseEndScope
{
    const GameState& state;
    bool pre;
    ~PhaseEndScope();
};
}   // namespace onecensus
