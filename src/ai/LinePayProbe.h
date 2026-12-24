#pragma once
// LINE-PAYER STEP-0 PROBE (MTG_LINEPAY_PROBE, DIAGNOSTIC, DEFAULT OFF; =1 enables). Count-only: play is byte-identical
// with it on. docs/design/line-payer-plan-2026-12-24.md, "Step 0".
//
// The plan's riskiest assumption: a bounded, native-first, line-complete payment backtracker inside the one applier
// (ApplyPlanDirect) realises (a) the casts the applier drops for mana and (b) what the line-keep rung
// (LineReducerKeepHold) rescues today. This probe measures that without changing a game:
//   * every ApplyPlanDirectBody opens a FRAME; every cast payment apply_one makes on the frame's board is recorded
//     (the board before and after it, the bill, the paying context);
//   * HOOK A: a cast the applier drops because its payment failed runs the line backtracker on scratch copies, over
//     the frame's paid casts and the dropped one, in the applier's order (never permuted);
//   * HOOK B: at the frame's end, a frame whose recorded payments fired the line-keep rung replays the line with the
//     rung suppressed: does the per-cast payer alone strand it, and does the backtracker realise it without the rung?
// Alternatives come from the PAYER's own mechanics, never from the mana oracle. STEP 1a
// (docs/design/line-payer-plan-2026-12-24.md): one GENERIC per-cast enumeration (LinePayProbe.cpp, EnumerateGeneric):
// a best-first search over pre-taps of the sources whose output face matters (multi-unit, fed, leaving; per feed
// colour and feeder), hold-outs of any source the payer used, and floating units set aside, each state paid by
// TapForCostDirect, deduplicated by the symmetry-folded mana board, dominated outcomes pruned. It replaced step 0's
// hold-out stage and step 1a's per-pattern float moves. The summed bound restores sources removed between casts.
// Records are mana snapshots (the libraries left out; MTG_LINEPAY_PROBE_SNAPCHECK=1 verifies them against the payer).
// Everything runs under the observer isolation (TurnSolver::ObserverIsolationScope), on copies.
//
// Output: per-event JSON lines to $MTG_LINEPAY_PROBE_OUT (appended; nothing when unset) and a per-job summary on stderr
// at process exit. MTG_LINEPAY_PROBE_NODES (int, default 3000): payer calls per backtrack before it is CAPPED.
#include "../core/EnvFlags.h"

struct GameState;
struct ManaCost;
struct Card;

namespace linepay
{
inline bool On() { static const bool v = EnvOn("MTG_LINEPAY_PROBE"); return v; }   // DEFAULT OFF; =1 enables
// > 0 while a probe payment runs: the line-keep rung stands down (ManaPayment.cpp TapForCostSharedCore). 0 always when
// the probe is off, so the rung's gate reads the same as before.
inline thread_local int t_suppress_lrk = 0;
// Line-keep rung firings (TapForCostSharedCore's lrk.Any() branch) on this thread; counted only with the probe on.
inline thread_local unsigned long long t_lrk_fires = 0;

// The decision context of the frames on a board: AIEngine::TakeTurn marks its own board, 2 = a REAL decision (the
// executor's apply on the game's board), 1 = a TRIAL game's decision (a rollout game's executor). A frame on any other
// board is SEARCH (0): the solver's and rollouts' applies on copies. 3 = the mana oracle's engine apply of a menu plan
// (ManaOracle.cpp EngineApply, MTG_MANA_ORACLE only). Counted per context (job@real/@trial/@search/@oracle).
inline thread_local const GameState* t_ctx_state = nullptr;
inline thread_local int t_ctx_kind = 0;
struct CtxScope
{
    const GameState* saved_s = nullptr;
    int saved_k = 0;
    bool armed = false;
    CtxScope(const GameState& s, int kind)
    {
        if (!On()) { return; }
        armed = true; saved_s = t_ctx_state; saved_k = t_ctx_kind; t_ctx_state = &s; t_ctx_kind = kind;
    }
    ~CtxScope() { if (armed) { t_ctx_state = saved_s; t_ctx_kind = saved_k; } }
    CtxScope(const CtxScope&) = delete;
    CtxScope& operator=(const CtxScope&) = delete;
};
// The line-keep rung fired (TapForCostSharedCore, outermost payment). Call only with On().
void NoteLrkFire();
// ApplyPlanDirectBody's frame (RAII). Inert (one bool test) with the probe off.
struct FrameScope
{
    bool armed = false;
    FrameScope(GameState& s, bool is_pre_combat, const void* plan);
    ~FrameScope();
    FrameScope(const FrameScope&) = delete;
    FrameScope& operator=(const FrameScope&) = delete;
};
// apply_one's cast payment: CastPre right before the payment (the board as the payer will find it, `reserved_host`
// still held tapped -- the record releases it), CastPost right after with the outcome. A failed CastPost is a drop:
// hook A runs there. `name` is the cast's card name.
void CastPre(const GameState& s, const ManaCost& bill, bool for_creature, const Card& spell, int sac_victim,
             int reserved_host, const char* name, const char* unmodeled_why);
void CastPost(const GameState& s, bool ok);
}   // namespace linepay
