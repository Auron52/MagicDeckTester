#pragma once
// ---- THE ATTACK RELEASE'S EXACT CUT (MTG_LINE_PAYER_ATTACK; TurnSolver.cpp "THE ATTACK RELEASE", ManaPayment.h atkpay) ----
// The release re-applies a pre-combat plan with its intended attackers held (atkpay::Hold), and most of those re-applies
// only re-make the payer's own line: the payment that tapped an attacker cannot be made without it (typically the idle
// source is the wrong colour), so the hold falls back to the payer's own payment. The cut ends such a re-apply as soon
// as that is known, instead of applying the rest of the plan and comparing the end boards.
//
// THE RECORD. The payer's own apply records, for every OUTERMOST payment on the apply's board (the same sites the hold
// wraps: TapForCostShared and the joint prepay TurnSolver::BatchPrepayMainCasts), the payment's footprint (Sig): which of
// our permanents it tapped or used up, the floating mana after it, both life totals, the battlefield size and whether it
// paid. The intended attack is chosen after that apply (TurnSolver.cpp AtkRelIntendedAttack); `last` is then the last
// recorded payment that tapped an intended attacker.
//
// THE COMPARISON. The held re-apply computes the same footprint for each of its outermost payments. While every
// footprint matches the record, the two lines are the same line so far. The hold changes a payment only through the
// creatures it holds, and from the payment after `last` on, the payer's own line taps none of them: a payment does not
// change because a source it does not use is unavailable. So when payment `last` matches, the rest of the re-apply is
// the payer's line again, and HoldPay throws Cut; the release restores the payer's end board it already holds (no
// apply, no board comparison). A footprint that differs (an attacker kept free, another land, another colour) or a
// line-payer restart in either apply marks the re-apply as diverged: it runs to its end exactly as before. No recorded
// payment tapped an intended attacker at all (`last` < 0) is the same case at payment zero, so no re-apply is made.
#include <cstddef>
#include <vector>
#include "../core/GameState.h"
#include "../core/WorkCounters.h"
#include "DecisionWorkMeter.h"
#include "GameWorkMeter.h"

namespace atkpay
{
struct Sig
{
    std::vector<int> tapped;   // our permanents the payment tapped (card number) or used up (-number), sorted
    ManaPool fm, fcm;          // floating mana after the payment
    int life0 = 0, life1 = 0;
    std::size_t bf = 0;
    bool ok = false;
    bool operator==(const Sig&) const = default;
};
// `untapped` := our untapped permanents' card numbers, sorted (before a payment).
void SigPre(const GameState& s, std::vector<int>& untapped);
// The footprint of the payment between SigPre(`untapped`) and now.
void SigPost(const GameState& s, const std::vector<int>& untapped, bool ok, Sig& out);

// THE WORK THE CUT DOES NOT DO STILL COUNTS. The per-thread work witnesses a full re-apply would have moved -- the
// priced work counts (WorkCounters.h; the priced decision ceiling reads them), the budget read / bind witnesses
// (budgetbind; the memo stores' watermarks), the combat-pin read witness (GameState.h combatpin; SolveWithLookahead's
// main-phase share), and the game / decision work meters -- are snapshotted after each recorded payment and at the end
// of the payer's apply. A cut replays the payer's remainder onto them (end minus the snapshot after payment `last`),
// as a cache hit replays the recompute it stands in for (workctr::IncReplayed), so the search downstream sees exactly
// what the full re-apply would have shown it.
struct Ctr
{
    long long n[workctr::kKinds] = {};
    long long priced = 0;
    unsigned long long reads = 0, binds = 0, preads = 0, cp_reads = 0;
    long long gw_used = 0, dw_used = 0;
    static Ctr Now()
    {
        Ctr c;
        for (int k = 0; k < workctr::kKinds; ++k) { c.n[k] = workctr::t_n[k]; }
        c.priced = workctr::t_priced;
        c.reads = budgetbind::t_reads; c.binds = budgetbind::t_binds; c.preads = budgetbind::t_preads;
        c.cp_reads = combatpin::t_reads;
        c.gw_used = gamework::t_used; c.dw_used = decisionwork::t_used;
        return c;
    }
    // The globals advanced by (to - from); t_replayed records the work kinds as replayed, not done.
    static void Replay(const Ctr& from, const Ctr& to)
    {
        for (int k = 0; k < workctr::kKinds; ++k)
        { const long long d = to.n[k] - from.n[k]; workctr::t_n[k] += d; workctr::t_replayed[k] += d; }
        workctr::t_priced += to.priced - from.priced;
        budgetbind::t_reads += to.reads - from.reads; budgetbind::t_binds += to.binds - from.binds;
        budgetbind::t_preads += to.preads - from.preads;
        combatpin::t_reads += to.cp_reads - from.cp_reads;
        gamework::t_used += to.gw_used - from.gw_used; decisionwork::t_used += to.dw_used - from.dw_used;
    }
};

// The payer's own line's record (one per thread: the release is top-level only and never nests).
struct Rec
{
    const GameState* board = nullptr;
    int depth = 0;             // a recorded payment's own nested payments are not outermost
    std::vector<Sig> sigs;     // [0, n): warm across applies
    std::vector<Ctr> ctr;      // [0, n): the work witnesses after each payment
    Ctr start, end;            // ... and at the start and the end of the payer's apply
    const Ctr& Before(std::ptrdiff_t last) const { return last < 0 ? start : ctr[static_cast<std::size_t>(last)]; }
    std::size_t n = 0;
    bool invalid = false;      // a line-payer restart: the record holds an aborted attempt's payments too
    std::vector<int> pre;
    void Reset(const GameState* b) { board = b; depth = 0; n = 0; invalid = false; }
    Sig& Push() { if (n == sigs.size()) { sigs.emplace_back(); ctr.emplace_back(); } return sigs[n++]; }
};
inline thread_local Rec* t_rec = nullptr;
inline bool RecHere(const GameState& s) { return t_rec != nullptr && t_rec->board == &s && t_rec->depth == 0; }
template <class F> bool RecPay(GameState& s, F&& pay)
{
    Rec& r = *t_rec;
    SigPre(s, r.pre);
    ++r.depth;
    struct Depth { Rec& r; ~Depth() { --r.depth; } } depth_guard{ r };
    const bool ok = pay(s);
    SigPost(s, r.pre, ok, r.Push());
    r.ctr[r.n - 1] = Ctr::Now();
    return ok;
}

// The held re-apply's comparison against the record, armed with atkpay::t_hold on the same board.
struct Cut {};
struct Cmp
{
    const GameState* board = nullptr;
    const Rec* rec = nullptr;
    std::ptrdiff_t last = -1;
    std::size_t next = 0;
    bool diverged = false;
    bool verify = false;       // MTG_LINE_PAYER_ATTACK_CUT_VERIFY: note the cut, run the re-apply to its end
    bool would_cut = false;
    bool after_cut_differs = false;   // verify: a payment after the cut point differed from the record
    Ctr at_cut;                       // verify: the witnesses where the cut would have ended the re-apply
    std::vector<int> pre;
    Sig cur;
};
inline thread_local Cmp* t_cmp = nullptr;
// A line-payer restart on board `s` (TurnSolver.cpp ApplyPlanDirectLinePay): the payment sequence starts again.
inline void NoteRestart(const GameState* s)
{
    if (t_rec != nullptr && t_rec->board == s) { t_rec->invalid = true; }
    if (t_cmp != nullptr && t_cmp->board == s) { t_cmp->diverged = true; }
}
}   // namespace atkpay
