#!/usr/bin/env python3
"""Task 2 (allowance-inner): replace the delta walk's hand-kept restore list by ONE output-channel frame.
Applied once to src/ai/TurnSolver.cpp; every edit is asserted unique."""
import sys
P = 'src/ai/TurnSolver.cpp'
s = open(P).read()


def rep(old, new):
    global s
    n = s.count(old)
    assert n == 1, (n, old[:120])
    s = s.replace(old, new)


# 1. The registry and the frame, ahead of every channel's declaration.
rep("""}   // namespace unitsite
// MTG_AUG_ALLOWANCE thread-level bookkeeping""", """}   // namespace unitsite
// ---- A's OUTPUT-CHANNEL FRAME (MTG_AUG_ALLOWANCE split games) ----------------------------------------------------------
// A per-thread OUTPUT CHANNEL is state a walk or a scored subtree leaves for the HOST that called it, read by that host
// after the call: an interrupted flag, a stride accumulator that decides where the host polls its budget, a counter
// whose value becomes a price, a "something is pending" count. A's work (the delta walk of a split enumeration, an
// allowance-billed subtree) must leave every such channel exactly as the original engine's work left it, or the base
// search pays for A through the host. Each channel registers itself ONCE, beside its own definition, with
// AUG_OUT_CHANNEL (or AUG_OUT_SAVER for one that is not a plain variable); augout::Frame captures every registered
// channel when A's work starts and restores them all when it ends -- one swap point for all of A's work, so a channel is
// never restored at one site and forgotten at another. A NEW output channel must carry AUG_OUT_CHANNEL at its
// definition; nothing can enumerate thread-locals, so the registry is opt-in (the base == original drift check is what
// catches a missed one). Inert in a game without the split: no frame is ever opened.
namespace augout
{
using Saver = std::function<void()> (*)();   // captures the calling thread's value; returns its restorer
inline std::vector<Saver>& Registry() { static std::vector<Saver> r; return r; }
inline bool Add(Saver f) { Registry().push_back(f); return true; }
struct Frame
{
    std::vector<std::function<void()>> undo;
    Frame() { undo.reserve(Registry().size()); for (Saver f : Registry()) { undo.push_back(f()); } }
    ~Frame() { for (auto it = undo.rbegin(); it != undo.rend(); ++it) { (*it)(); } }
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
};
}
#define AUG_OUT_CAT2(a, b) a##b
#define AUG_OUT_CAT(a, b) AUG_OUT_CAT2(a, b)
#define AUG_OUT_SAVER(...) [[maybe_unused]] static const bool AUG_OUT_CAT(aug_out_reg_, __COUNTER__) = augout::Add(__VA_ARGS__)
#define AUG_OUT_CHANNEL(var) \\
    AUG_OUT_SAVER(+[]() -> std::function<void()> { auto v = (var); return [v]() { (var) = v; }; })
// decisionwork (DecisionWorkMeter.h): the priced-work stride accumulator.
AUG_OUT_CHANNEL(decisionwork::t_charge_acc);
// MTG_AUG_ALLOWANCE thread-level bookkeeping""")

# 2. Register the channels beside their definitions.
rep("static thread_local int g_walk_abandon_acc = 0;\n",
    "static thread_local int g_walk_abandon_acc = 0;\nAUG_OUT_CHANNEL(g_walk_abandon_acc);   // A's output-channel frame (augout)\n")
rep("""inline bool Take() { const bool b = g_from_odometer; g_from_odometer = false; return b; }
}   // namespace foldsel
""", """inline bool Take() { const bool b = g_from_odometer; g_from_odometer = false; return b; }
}   // namespace foldsel
AUG_OUT_CHANNEL(foldsel::g_from_odometer);   // A's output-channel frame (augout)
""")
rep("static thread_local bool g_bp_derive_interrupted = false;\n",
    "static thread_local bool g_bp_derive_interrupted = false;\nAUG_OUT_CHANNEL(g_bp_derive_interrupted);   // A's output-channel frame (augout)\n")
rep("""    inline void NoteContPending(int rollout_nest)
    { if (t_cont_scope != nullptr && t_cont_scope->nest == rollout_nest) { ++t_cont_scope->n; } }
}
""", """    inline void NoteContPending(int rollout_nest)
    { if (t_cont_scope != nullptr && t_cont_scope->nest == rollout_nest) { ++t_cont_scope->n; } }
}
// A's output-channel frame (augout): the package waves' OUT state, and the innermost host's pending-read count.
AUG_OUT_CHANNEL(revwave::g_state);
AUG_OUT_SAVER(+[]() -> std::function<void()>
{
    revwave::ContPendScope* const sc = revwave::t_cont_scope;
    const long long n = sc != nullptr ? sc->n : 0;
    return [sc, n]() { if (sc != nullptr) { sc->n = n; } };
});
""")
# groupwave: its State carries OUT fields (bound_exceeded, call_active, max_dropped) the host reads after its
# enumeration -- not on the old hand list.
i = s.index('namespace groupwave\n{')
j = s.index('\n}\n', i)
s = s[:j + 3] + 'AUG_OUT_CHANNEL(groupwave::g_state);   // A\'s output-channel frame (augout): bound_exceeded / call_active / max_dropped\n' + s[j + 3:]

# 3. The delta walk: the frame replaces the hand-kept list.
rep("""    // What the delta walk leaves in the thread's running channels is A's, not the original walk's: restore them (the
    // stride accumulators decide where the base polls its budget, the interrupted flag whether a caller keeps a list).
    const bool interrupted = g_bp_derive_interrupted;
    const int abandon_acc = g_walk_abandon_acc;
    const long long charge_acc = decisionwork::t_charge_acc;
    const bool from_odo = foldsel::g_from_odometer;
    // The Revelation package waves' OUT channels (revwave): the wave's price is the packages the HOST'S enumeration
    // emitted (RevWaveTranche), and a host walks the continuation waves only when its own applies read a list past its
    // wave (ContPendScope) -- the delta walk's emissions and reads are A's, not the original walk's (Blood Sun 1541874:
    // the base priced 38 packages where the original priced 10).
    const revwave::State rv_state = revwave::g_state;
    revwave::ContPendScope* const rv_scope = revwave::t_cont_scope;
    const long long rv_pend = rv_scope != nullptr ? rv_scope->n : 0;
    cachecharge::Rec* const rec = cachecharge::t_rec;""", """    // What the delta walk leaves in the thread's output channels is A's, not the original walk's: the frame puts every
    // registered channel back (augout; e.g. Blood Sun 1541874, where the delta's Revelation packages priced base 38
    // where the original priced 10).
    std::optional<augout::Frame> out_frame;
    out_frame.emplace();
    cachecharge::Rec* const rec = cachecharge::t_rec;""")
rep("""    cachecharge::t_rec = rec;
    g_bp_derive_interrupted = interrupted;
    g_walk_abandon_acc = abandon_acc;
    decisionwork::t_charge_acc = charge_acc;
    foldsel::g_from_odometer = from_odo;
    revwave::g_state = rv_state;
    if (rv_scope != nullptr) { rv_scope->n = rv_pend; }
""", """    cachecharge::t_rec = rec;
    out_frame.reset();
""")

# 4. Every allowance-billed subtree: the thread's outermost A scope opens the same frame.
rep("""struct AugAllowanceScope
{
    SearchBudget* b = nullptr;""", """struct AugAllowanceScope
{
    std::optional<augout::Frame> out_frame;   // the thread's outermost A scope: A's output channels (augout)
    SearchBudget* b = nullptr;""")
rep("""        if (augtrace::t_open++ == 0)
        {   // the thread's outermost scope: the game's allowance tally is the per-game meter's delta while any
            // scope is open, whichever budget objects the work charged (print-only; see [aug-allow])
            ++gamework::t_allow_scopes;""", """        if (augtrace::t_open++ == 0)
        {   // the thread's outermost scope: the game's allowance tally is the per-game meter's delta while any
            // scope is open, whichever budget objects the work charged (print-only; see [aug-allow])
            if (FrameAllScopes()) { out_frame.emplace(); }
            ++gamework::t_allow_scopes;""")
rep("""        if (--augtrace::t_open == 0)
        {
            gamework::t_allow_units += gamework::t_used - augtrace::t_gw_at_open;""", """        if (--augtrace::t_open == 0)
        {
            out_frame.reset();
            gamework::t_allow_units += gamework::t_used - augtrace::t_gw_at_open;""")
rep("""struct AugAllowanceScope
{""", """// MTG_AUG_OUT_FRAME_SCOPES (experiment, DEFAULT ON): the output-channel frame around every allowance-billed subtree,
// not only around the delta walk. =0 limits it to the delta walk (the shape the hand list covered).
static bool FrameAllScopes() { static const bool v = EnvOn("MTG_AUG_OUT_FRAME_SCOPES", true); return v; }
struct AugAllowanceScope
{""")
open(P, 'w').write(s)
print('task2 patch applied')
