#!/usr/bin/env python3
"""Task 2b (allowance-inner): two base-side residues of Task 1/2, applied on top of task2_patch.py.
1. A breakpoint-node A child polled budget->Overrun() BEFORE its allowance scope opened, so the poll's read / bind (and,
   on an overrun, a g_fs_trunc_events bump) landed in the BASE counters, where the original engine never polled (its
   loop ended at EMPTY). The A child now polls inside its scope (both node hosts).
2. Output channels the frame did not cover: the budget READ counters (budgetbind::t_reads / t_preads: a cacheable
   computation that saw a read is stored as budget-dependent) and the breakpoint apply's OUT channels (the BpChannels
   set: g_bp_*_last, g_look_top_resolved, augview::t_cands_aug_last) that a host reads after an apply.
   Behind MTG_AUG_OUT_FRAME_EXTRA (default ON; =0 drops only these registrations, for attribution).
Every edit is asserted unique. Run from the worktree root."""
P = 'src/ai/TurnSolver.cpp'
s = open(P).read()


def rep(old, new, count=1):
    global s
    n = s.count(old)
    assert n == count, (n, old[:160])
    s = s.replace(old, new)


# 1. The A child's overrun poll moves inside its scope (both hosts carry the same text).
rep("""                    const bool a_child = node_n >= 0 && k > node_n;   // augview: A tail entry k - node_n - 1
                    // Mid-pass overrun: same abort the recursion's entry guards take (see the
                    // m2 host for what g_child_cut is measuring).
                    if (budget != nullptr && budget->Overrun())""",
    """                    const bool a_child = node_n >= 0 && k > node_n;   // augview: A tail entry k - node_n - 1
                    // Mid-pass overrun: same abort the recursion's entry guards take (see the
                    // m2 host for what g_child_cut is measuring). An A child polls inside its scope (below).
                    if (!a_child && budget != nullptr && budget->Overrun())""", count=1)
rep("""                    const bool a_child = node_n >= 0 && k > node_n;   // augview: A tail entry k - node_n - 1
                    // Mid-pass overrun: same abort the recursion's entry guards take.
                    if (budget != nullptr && budget->Overrun())""",
    """                    const bool a_child = node_n >= 0 && k > node_n;   // augview: A tail entry k - node_n - 1
                    // Mid-pass overrun: same abort the recursion's entry guards take. An A child polls inside its
                    // scope (below).
                    if (!a_child && budget != nullptr && budget->Overrun())""", count=1)
rep("""                    const AugAllowanceScope _aas_c(budget, a_outer);
                    ConsumeAt(budget, unitsite::kFsBpNode);""",
    """                    const AugAllowanceScope _aas_c(budget, a_outer);
                    if (a_child && budget != nullptr && budget->Overrun()) { break; }   // A's poll, A's counters
                    ConsumeAt(budget, unitsite::kFsBpNode);""", count=2)

# 2. The extra channels, registered where every one of them is declared.
i = s.index('static void BpSideReplay(const cachecharge::Cost& c)')
j = s.index('\n}\n', i)
s = s[:j + 3] + """// A's output-channel frame (augout), second ring (MTG_AUG_OUT_FRAME_EXTRA, experiment, DEFAULT ON): the budget READ
// counters (a cacheable computation that saw a read is stored budget-dependent) and the breakpoint apply's OUT channels
// (BpChannels) a host reads after an apply. The scope's own hand list (AugAllowanceScope) keeps the trunc / bind / drop
// counters, which it must NOT restore after a decision or game ceiling fired.
static bool AugOutExtraOn() { static const bool v = EnvOn("MTG_AUG_OUT_FRAME_EXTRA", true); return v; }
#define AUG_OUT_CHANNEL_X(var) AUG_OUT_SAVER(+[]() -> std::function<void()> \\
    { if (!AugOutExtraOn()) { return []() {}; } auto v = (var); return [v]() { (var) = v; }; })
AUG_OUT_CHANNEL_X(budgetbind::t_reads);
AUG_OUT_CHANNEL_X(budgetbind::t_preads);
AUG_OUT_CHANNEL_X(g_bp_any_last);
AUG_OUT_CHANNEL_X(g_bp_classon_last);
AUG_OUT_CHANNEL_X(g_bp_latent9_last);
AUG_OUT_CHANNEL_X(g_bp_truncasym_last);
AUG_OUT_CHANNEL_X(g_look_top_resolved);
AUG_OUT_CHANNEL_X(g_bp_seen_last);
AUG_OUT_CHANNEL_X(g_bp_fired_last);
AUG_OUT_CHANNEL_X(g_bp_cands_last);
AUG_OUT_CHANNEL_X(augview::t_cands_aug_last);
AUG_OUT_CHANNEL_X(g_bp_demoted_last);
AUG_OUT_CHANNEL_X(g_bp_chain_ci_last);
""" + s[j + 3:]
open(P, 'w').write(s)
print('task2b patch applied')
