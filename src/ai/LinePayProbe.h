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
inline bool ProbeOn() { static const bool v = EnvOn("MTG_LINEPAY_PROBE"); return v; }   // DEFAULT OFF; =1 enables
// THE LINE PAYER, LIVE (MTG_LINE_PAYER, DEFAULT ON since 2026-12-24, USER adoption; =0 restores the native payer byte
// for byte). Search, real play and the beyond-horizon rollouts (MTG_LINE_PAYER_ROLLOUT). docs/design/line-payer-plan-2026-12-24.md.
// When the one applier (ApplyPlanDirect) drops a cast of the plan for mana and an earlier cast of the same apply paid,
// the line backtracker (HookA: the earlier casts' payments re-chosen, the payer's own choice first, then the generic
// per-cast enumeration, lazily; never a permuted order) looks for payments that pay the whole line in the plan's
// order. When it finds them, the apply is RESTARTED from its entry board with those payments pinned (PinPay), so every
// cast, resolution and action between is replayed for real by the same applier -- the search's scored apply and the
// real game's apply stay one code path. The backtracker's proposal walks a delta model of the recorded line (the
// probe's Transfer); the re-apply is the truth: a pinned payment whose real board no longer matches is paid by the
// payer instead (counted `stale`), and a drop that recurs runs the backtracker again on the re-apply's real records.
// Its work is charged as the payer's other work (no observer isolation; every payer call counts workctr::kPay), and
// its caps bind under a finite budget only (CapsOn: nothing is refused at --budget-ms 0).
// MTG_LINE_PAYER_ROLLOUT (DEFAULT ON since 2026-12-24; =0 disables): also in the beyond-horizon rollouts (the playout
// past the search's horizon). Off: the search's applies and the real game's apply only (the split the USER asked for to
// start, 2026-12-18). Adopted on 12,000 held-out games (logs/line-payer/rollouts-report.md): every deck net <= 0 (niv -2,
// cyclone -1), all 4 slower games recover at --depth 8 --budget-ms 0.
// Test seam: t_live_force >= 0 pins MTG_LINE_PAYER on this thread (unit tests); -1 = the environment.
inline thread_local int t_live_force = -1;
// Test seam (RAII): pins MTG_LINE_PAYER on this thread for a scope, e.g. LiveForce(0) to pin a native-payer hole.
struct LiveForce
{
    int saved;
    explicit LiveForce(int v) : saved(t_live_force) { t_live_force = v; }
    ~LiveForce() { t_live_force = saved; }
    LiveForce(const LiveForce&) = delete;
    LiveForce& operator=(const LiveForce&) = delete;
};
inline bool LiveOn()
{
    static const bool v = EnvOn("MTG_LINE_PAYER", true);   // DEFAULT ON; =0 disables
    return t_live_force >= 0 ? t_live_force != 0 : v;
}
// HIDDEN-INFORMATION EVENTS THE BOARD DOES NOT SHOW (the NC guard, LinePayProbe.cpp HiddenKinds). A library draw, look,
// shuffle or coin flip is read off the board; an event that leaves no trace there -- an opponent's decision or response
// in 1v1 play (origin/feature/control-mode) -- is reported here by the code that makes it, on the thread applying.
inline thread_local unsigned long long t_hidden_epoch = 0;
inline void NoteHiddenEvent() { ++t_hidden_epoch; }
// Test seam: t_nc_force >= 0 pins the non-clairvoyant guard (MTG_NC_SEARCH / human play) on this thread; -1 = as run.
inline thread_local int t_nc_force = -1;
// RUNG DELETIONS (step 1c C; MTG_LINE_PAYER_DROP, a bitmask, DEFAULT kDropAdopted; =0 = every rung as before). A set bit stands the rung
// down ONLY where the line payer can repair the payment it would have protected: a payment inside a live, restartable
// apply (or a walk's pass 2) on that board, outside the NC guard (under NC the casts before a hidden event cannot be
// re-chosen, so the forward rungs stay). Everywhere else (rollouts with MTG_LINE_PAYER_ROLLOUT=0, walk pass 1, an
// apply past its restart guard) the rung runs as before. The default is the adopted set (kDropAdopted).
// THE LINE-KEEP RUNG IS NOT A BIT ANY MORE (2026-12-24, logs/line-payer/onecast-report.md): with the one-cast demand
// (MTG_LINE_PAYER_ONECAST) the line payer protects the known line in every apply, restartable or not, so the whole rung
// (LineReducerKeepHold, the payer's only use of the oracle's MinimalPayments) and its sub-modes -- crit (1), crit-multi
// (2), rock (4), seq-walk (8), the whole rung in live frames (128), in the rollouts (256) and everywhere (512), all
// stood down by the earlier bits -- are retired wherever the line payer is on outside the NC guard (LineKeepRetired).
// They run only with MTG_LINE_PAYER=0 (the native payer, byte for byte) and under the NC guard.
enum DropBit
{
    kDropSpareTight = 16, // MTG_LINE_SPARE_TIGHT (per payment)
    kDropFloatPool = 32,  // MTG_PREPAY_FLOAT_POOL (the apply's whole-turn prepay)
    kDropRampFeed = 64,   // MTG_RAMP_FEED_ROUTE (per payment)
    // Adopted 2026-12-24 (logs/line-payer/step1c-report.md, section C: no slower game on 6,000 held-out games each).
    // kDropFloatPool adopted 2026-12-24 too (logs/line-payer/float-report.md): the niv s8500105 gi104 turn it cost was
    // a lost Generator Servant haste, which the line payer now realises itself (MTG_LINE_PAYER_HASTE).
    kDropAdopted = kDropSpareTight | kDropFloatPool | kDropRampFeed,
};
int DropMask();
// CastPre..CastPost of a payment the line payer can repair (set only when DropMask() != 0).
inline thread_local bool t_cast_live = false;
inline bool RungDropped(int bit) { return t_cast_live && (DropMask() & bit) != 0; }
// DropMask() when the innermost frame on `s` is a live restartable apply or walk pass 2 (not under the NC guard), else 0.
int LiveFrameDrop(const GameState& s);
// The line-keep rung (LineReducerKeepHold) is retired: the line payer is on and the NC guard is off. See DropBit.
bool LineKeepRetired();
// Diagnostic (MTG_LINE_REDUCER_KEEP_STATS's per-context split): why LiveFrameDrop(s) is 0 -- 0 it is not (a live
// restartable frame), 1 line payer off, 2 backtracker busy, 3 no frame, 4 the innermost frame is another board's,
// 5 frame disabled (records nothing), 6 the frame's apply was ineligible (no live scope), 7 restart not allowed,
// 8 a counting walk / demand walk, 9 the NC guard.
int LiveFrameWhy(const GameState& s);
// Diagnostic (MTG_LKX_TRACE): the plan of the innermost frame on `s` (FrameScope's `plan`), or nullptr.
const void* InnermostFramePlan(const GameState& s);
inline bool LiveRolloutOn() { static const bool v = EnvOn("MTG_LINE_PAYER_ROLLOUT", true); return v; }   // DEFAULT ON; =0 disables
// Recording (frames, cast records) runs for either the count-only probe or the live backtracker.
inline bool On() { return ProbeOn() || LiveOn(); }
// > 0 while a probe or backtracker payment runs: the line-keep rung stands down (ManaPayment.cpp TapForCostSharedCore). 0 always when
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
// `haste_missed`: a creature spell (not bestowed) that took NO haste-tagged {C} at the cast site
// (TakeHasteFloatForCreatureSpell returned false). See HasteOn().
void CastPre(const GameState& s, const ManaCost& bill, bool for_creature, const Card& spell, int sac_victim,
             int reserved_host, const char* name, const char* unmodeled_why, int chosen_x = -1,
             bool haste_missed = false);
void CastPost(const GameState& s, bool ok);

// ---- live (MTG_LINE_PAYER) ----
// Thrown by CastPost when the backtracker realised a dropped cast live; caught only by the LiveScope's owner
// (TurnSolver.cpp ApplyPlanDirect), which rewinds the apply to its entry and runs it again with the pins.
struct Restart {};
struct LiveState;
// ApplyPlanDirect's attempt context. `allow` = this apply may restart (eligible context); the body's frame binds to
// the innermost unbound scope. After catching Restart, Next() moves the realised payments into the pins for the next
// attempt; it returns false when the restart guard is hit (the next attempt then runs with restarts disallowed).
class LiveScope
{
public:
    // kind: 0 an apply (ApplyPlanDirect), 1 a payability walk (WalkLinePay), 2 a walk counting only (no restart),
    // 3 the demand walk of a breakpoint opener's known rest (DemandCheck, LinePayProbe.cpp)
    explicit LiveScope(bool allow, int kind = 0);
    ~LiveScope();
    bool Next();
    int Restarts() const;
    // The apply's entry board (ApplyPlanDirect's rewind copy): the hidden-information test of a restart compares it
    // with the board at the failing cast (HiddenKinds, LinePayProbe.cpp).
    void SetEntry(const GameState* entry);
    LiveScope(const LiveScope&) = delete;
    LiveScope& operator=(const LiveScope&) = delete;
private:
    LiveState* st;
};
// Why an apply is not eligible (counted per job@ctx): 1 ctx (oracle copy / backtracker busy), 2 rollout (sub-flag
// off), 3 breakpoint prefix capture already holding a snapshot, 4 fewer than two casts in the plan.
void NoteIneligible(int why);
// Is `s` the REAL game's board (AIEngine::TakeTurn's own state, a real decision)?
inline bool IsRealBoard(const GameState& s) { return t_ctx_state == &s && t_ctx_kind == 2; }
// apply_one, right after CastPre: when the current attempt pins this cast's payment and the board matches the pin's,
// applies the pinned payment to `s` (the reserved Aura host released first) and sets paid_ok; returns false (and
// leaves `s` as it was) otherwise, so the caller pays as ever.
bool PinPay(GameState& s, int reserved_host, bool& paid_ok);

// ---- the haste-tagged {C} as part of the line (MTG_LINE_PAYER_HASTE) ----
// Generator Servant's {C}{C} hastes every creature spell it is spent on (CR: "if any of that mana is spent on a
// creature spell, it gains haste"); a creature spell takes ONE tagged unit first (TakeHasteFloatForCreatureSpell), the
// rest of every bill takes the untagged {C} first. Per cast, the payer still drains the float first, so an earlier
// creature's {1} (or a noncreature's generic) spends the tagged unit a LATER creature of the same line needed: that
// later cast PAYS, so it was no drop and the line backtracker never ran -- but it lost its haste (NivMizzetCombo
// s8500105 gi104 T3: crack Servant #12, Tandem Lookout {2}{U} took both tagged {C}, Servant #13 {1}{R} lost its haste,
// one attacker and one card fewer -> T5 for T4; only the whole-turn float prepay, MTG_PREPAY_FLOAT_POOL, kept both).
// With this on (DEFAULT ON under MTG_LINE_PAYER; =0 disables), such a HASTE STRAND -- a creature cast of a live,
// restartable apply that could take a tagged unit, finds none, while an earlier paid cast of the same apply still saw
// one -- runs the line backtracker like a drop, with the stranded cast's demand being "take a tagged {C}, then pay the
// rest"; a realised line restarts the apply with its payments pinned. And the enumeration's SET ASIDE move keeps the
// tag on the {C} it sets aside (tagged units first; the payer's clamp otherwise erased the tag while the unit was off
// the pool), so a payment that leaves a tagged unit for a later creature is expressible at all. Only Generator Servant
// makes tagged mana, so every deck without it is unchanged by construction.
inline bool HasteOn() { static const bool v = EnvOn("MTG_LINE_PAYER_HASTE", true); return v; }   // DEFAULT ON; =0 disables

// ---- the payability walks (MTG_LINE_PAYER; step 1c) ----
// The enumeration's payment walks (SubsetPayableWithFilters* -- SubsetPayableAsExecuted's per-cast walk -- and
// SeqWalkFixedOrder -- OrderPaysSequentially's and SubsetPayableSequential's) pay each cast of a subset with the payer
// on a scratch board. With the line payer live, the one applier repairs a drop the walk refused, so the walk called a
// line unpayable that the apply pays: enumeration and apply disagreed (the plan's 32% class). The walks now run the
// SAME backtracker the same way: a walk whose payment fails is re-run with its casts recorded (a WalkFrame on its
// scratch board) inside a walk LiveScope; HookA runs at the failed payment, and a realised line restarts the walk
// with the realised payments pinned (PinPay). Pass 1 (the native walk, nothing recorded) runs first, so a walk that
// pays, or fails for a reason other than a payment, costs what it did.
// MTG_LINE_PAYER_WALKS (value-carrying mode, read only with MTG_LINE_PAYER on): 2 (default) live; 1 count only (the
// walk's verdict stays native, the realisations are counted: the walk-vs-apply disagreement); 0 off.
// OrderPrepaysWholeTurn needs nothing: it asks BatchPrepayMainCasts, the apply's own whole-turn prepay, which pays one
// summed bill (no per-cast payment for the backtracker to re-choose).
int WalkMode();
inline bool WalkOn() { return LiveOn() && WalkMode() > 0; }
// REPAIRABLE walk payment failures on this thread: a failed payment after at least one paid cast of the same walk, with no
// cast the backtracker does not model (HookA would answer "single" / "unmodeled" for the rest, so pass 2 is skipped).
// Pass 1 asks whether one happened.
inline thread_local unsigned long long t_walk_pay_fails = 0;
inline void NoteWalkPayFail() { ++t_walk_pay_fails; }
// Every permanent's card number unique on `s` (HookA answers "duplicate-numbers" -- unmodeled -- otherwise; a walk board
// with a pushed phantom is the common case, so the walks skip pass 2 for it).
bool BoardNumbersUnique(const GameState& s);
inline thread_local unsigned long long t_walk_pass2_runs = 0;   // walk pass 2s started on this thread
// A walk's scratch board: records its cast payments when a walk LiveScope is unbound on top (pass 2). RAII.
struct WalkFrame
{
    bool armed = false;
    explicit WalkFrame(GameState& cp);
    ~WalkFrame();
    WalkFrame(const WalkFrame&) = delete;
    WalkFrame& operator=(const WalkFrame&) = delete;
};
bool WalkPass2Active();   // a walk LiveScope is on top: a nested walk wrapper calls straight through
bool Busy();              // the backtracker is computing (nothing records)
void NoteWalkPass2(bool count_only);
void NoteWalkResult(bool native_ok, bool ok, int restarts);
// The walk wrapper. `walk` must be restartable: a const input board, its own scratch copy per call.
// `native_failed`: the caller already ran pass 1 and a payment failed (SubsetPayableWithFiltersInPlace).
template <class F> bool WalkLinePay(F&& walk, bool native_failed = false)
{
    if (!native_failed)
    {
        if (!WalkOn() || WalkPass2Active() || Busy()) { return walk(); }
        const unsigned long long f0 = t_walk_pay_fails;
        const bool ok = walk();
        if (ok || t_walk_pay_fails == f0) { return ok; }
    }
    const bool count_only = WalkMode() == 1;
    ++t_walk_pass2_runs;
    NoteWalkPass2(count_only);
    LiveScope live(true, count_only ? 2 : 1);
    for (;;)
    {
        try
        {
            const bool ok = walk();
            NoteWalkResult(false, ok, live.Restarts());
            return ok;
        }
        catch (const Restart&) { (void)live.Next(); }
    }
}

// ---- the known line across a breakpoint (MTG_LINE_PAYER; step 1c B) ----
// A cast that opens a breakpoint (Ponder, Preordain, Brainstorm...) ends what the apply can see: the casts the plan
// put after it run after the draw -- in a continuation the search re-solves, often in another apply. The line-keep
// rung protected them at the opener's payment (its "last" firings, ~97% on openers). With the line payer live the
// known rest of the line (the bound sequence's casts after the opener, LineSeq: the plan's own list, known before
// the draw) is carried as the backtracker's DEMAND: right after the opener is paid in a restartable apply, the
// sequential walk pays the rest from the live board, recorded; when it strands and the backtracker realises the
// whole line (the apply's paid casts, the opener, the rest), the apply restarts with the apply's casts pinned. With
// no known rest, or nothing realisable, the payer's own payment stands (as today). At most one demand restart per
// apply. MTG_LINE_PAYER_DEMAND (value-carrying mode, read only with MTG_LINE_PAYER on): 2 live; 1 count
// only; 0 off. Default 2 since 2026-12-24 (adoption batch; outcome-neutral on 6,000 held-out games).
int DemandMode();
// Registered by TurnSolver.cpp: on the live board `s` right after a cast's payment, false when the cast does not open a
// breakpoint or the line has no known rest; otherwise opens a DemandScope, runs the sequential walk of the rest from `s`
// under it and sets `paid`.
using DemandWalkFn = bool (*)(const GameState& s, bool& paid);
// The demand walk's scope (RAII): a kind-3 LiveScope whose walk frame composes the apply's line in HookA. Opened only
// once a rest exists, so a cast that opens nothing costs one call.
class DemandScope
{
public:
    DemandScope();
    ~DemandScope();
    DemandScope(const DemandScope&) = delete;
    DemandScope& operator=(const DemandScope&) = delete;
private:
    LiveState* st;
};
void SetDemandWalk(DemandWalkFn fn);
void NoteDemandMemoHit();   // MTG_LINE_PAYER_WALKMEMO: a demand walk answered from the memo (counted under the apply's ctx)
// ---- the hook-A verdict memo (MTG_LINE_PAYER_MEMO, DEFAULT ON; =0 disables, byte-identical to before it) ----
// A NEGATIVE verdict of the line backtracker's search (HookA past its root bound: exhausted, capped) is a function of
// its input -- the line's mana snapshots, bills, spells, the haste demand, the NC guard's fixed prefix, the caps and the
// payer's thread context -- so a repeat of an equal input in the same game is answered from a per-thread memo instead
// of re-running the backtrack (logs/line-payer/memo-report.md). Snapshots compare EXACTLY (interned,
// GameState::operator==); the context by digest. A root-infeasible line (one summed payment) is recomputed: cheaper
// than a lookup. A sound identity fold that re-prices the search (the skipped payer calls no longer count
// workctr::kPay). Also skips the rest bound on a board the run already proved dead (MTG_LINE_PAYER_MEMO_DEADSKIP,
// default on). MTG_LINE_PAYER_MEMO_VERIFY=1 (diagnostic) recomputes every hit and counts a differing verdict
// ([linepay-memo] mismatch=). LinePayProbe.cpp, "THE HOOK-A VERDICT MEMO".
// Per game: TurnSolver::ClearPerGameCaches empties it; the observer isolation swaps it aside.
void MemoClearPerGame();
void MemoObserverSwap(bool restore);
// Test seams: pin the memo / its verify mode on this thread (-1 = the environment); this thread's counts.
void MemoForceForTest(int on, int verify);
void NodeCapForceForTest(int cap);   // > 0 pins the backtrack's node cap (MTG_LINEPAY_PROBE_NODES) on this thread; 0 = as run
struct MemoCounts { long long lookups = 0, hits = 0, stores = 0, verified = 0, mismatches = 0, entries = 0; };
MemoCounts MemoCountsForTest();
MemoCounts WalkMemoCountsForTest();   // MTG_LINE_PAYER_WALKMEMO's counts on this thread (entries: the shared store's)

// ---- the walk verdict memo (MTG_LINE_PAYER_WALKMEMO, DEFAULT ON; =0 disables) ----
// The demand walk (DemandCheck: the known rest of a line walked after a breakpoint opener's payment) and the one-cast
// check (OneCastPay: is the payer's own payment of a cast that cannot restart one that keeps the known rest payable?)
// re-walk an EQUAL input many times in one game -- the same board, the same bound line, the same payer context (a
// census on hinata / niv / maze / five_colour / walls / elves: 72% of demand walks, 70% of one-cast checks;
// logs/line-payer/cpu2-report.md). Their verdicts are a function of that input, so a repeat is answered from the
// per-game memo the hook-A memo keeps (the board interned exactly, GameState::operator== with the libraries left out --
// neither walk reads them; the context by CtxDigest, which folds the bound line). Memoised: a demand walk that PAID
// ('p'; a strand runs the backtracker over the apply's records and may restart it -- never memoised); a one-cast check
// whose payer payment fails ('f') or whose answer is "the payer pays as ever" ('n': the rest pays after the payer's
// payment, or nothing realises the line). A realised one-cast payment is recomputed. A sound identity fold that
// RE-PRICES the search (the skipped walks' payer calls no longer count workctr::kPay nor touch the caches), so it is a
// play change: held-out A/B before adoption. MTG_LINE_PAYER_MEMO_VERIFY=1 recomputes every hit
// ([linepay-walkmemo] mismatch=). Per game and observer-isolated with the hook-A memo (MemoClearPerGame, MemoObserverSwap).
inline thread_local int t_walkmemo_force = -1;   // test seam: >= 0 pins MTG_LINE_PAYER_WALKMEMO on this thread
bool WalkMemoOn();
bool WalkMemoVerify();
struct WalkMemoKey
{
    unsigned long long ctx = 0, h = 0, snap_h = 0;
    unsigned flags = 0, id = 0;
    bool have = false;
};
// kind 0: a demand walk on `s` (bill, spell null); kind 1: a one-cast check of `spell` paying `bill`. Returns the
// memoised verdict, or 0; fills `k` for WalkMemoPut.
char WalkMemoLookup(const GameState& s, int kind, const ManaCost* bill, const Card* spell, int sac, bool fc,
                    WalkMemoKey& k);
void WalkMemoPut(const GameState& s, WalkMemoKey& k, const ManaCost* bill, const Card* spell, int sac, bool fc,
                 char verdict);
void WalkMemoNoteVerify(char memo_v, char fresh);   // verify mode: a recomputed hit's verdict

// ---- the known rest of a line at a cast that cannot restart (MTG_LINE_PAYER_ONECAST) ----
// The line backtracker re-chooses EARLIER payments of a restartable apply, so an apply that cannot restart -- a plan
// with fewer than two casts (ApplyPlanDirect's `why` 4), a breakpoint prefix capture already holding a snapshot (3),
// an apply past its restart guard -- had no line payer at all: its casts paid as the per-cast payer chose, and only the
// line-keep rung (LineReducerKeepHold, with the oracle's MinimalPayments) kept the rest of the line payable there. The
// common case is a one-cast plan whose cast opens a breakpoint: its CONTINUATION's casts are paid inside the same apply
// (NivMizzetCombo s8600291 gi290, a rollout's T5 [Brainstorm] -> continuation [Tandem Lookout, Brainstorm]: the
// Lookout's {2}{U} took the last {U}, and the second Brainstorm dropped).
// With this on, such a cast -- in an apply whose frame cannot restart, while the bound sequence (LineSeq) holds a KNOWN
// REST after it (its later hand casts matched by name to cards in hand now, the cast's own card excluded) -- is paid
// FORWARD: the payer's own payment on a scratch copy first; when the rest's sequential walk pays after it, the payer
// pays as ever (nothing else is searched). When the walk strands, the line backtracker runs over this cast plus the
// rest (the payer's choice first, then its generic per-cast enumeration, a summed bound; never the mana oracle) and the
// first payment of this cast with which the whole known line pays is applied (as PinPay applies a pinned one). Nothing
// already paid is re-chosen and nothing is restarted, so no rewind snapshot is needed, and the demand reads only the
// line's known casts and the visible board, never a library: non-clairvoyant by construction (it runs under the NC
// guard too). It is what lets the line-keep rung retire outside the NC guard (LineKeepRetired). MTG_LINE_PAYER_ONECAST
// (read only with MTG_LINE_PAYER on): DEFAULT ON since 2026-12-24 (logs/line-payer/onecast-report.md); =0 disables
// (measurement only: the rung does not come back).
// Test seam: t_onecast_force >= 0 pins MTG_LINE_PAYER_ONECAST on this thread (unit tests); -1 = the environment.
inline thread_local int t_onecast_force = -1;
inline bool OneCastOn()
{
    static const bool v = EnvOn("MTG_LINE_PAYER_ONECAST", true);   // DEFAULT ON; =0 disables
    return (t_onecast_force >= 0 ? t_onecast_force != 0 : v) && LiveOn();
}
// Registered by TurnSolver.cpp: `walk_from` null -> does the bound sequence hold a known rest after the cast of `cur` on
// `s`? Otherwise walks that rest from `walk_from` -- under a DemandScope when `record`, else the verdict only -- and sets
// `paid`.
using OneCastRestFn = bool (*)(const GameState& s, const Card& cur, const GameState* walk_from, bool record, bool& paid);
void SetOneCastRest(OneCastRestFn fn);
// apply_one, after CastPre / PinPay found no pin: true when it settled the cast's payment (paid_ok set: a payment applied
// to `s`, or false when the payer's own payment fails on `s`, which is then untouched), false (`s` untouched) when the
// payer should pay as ever.
bool OneCastPay(GameState& s, const ManaCost& bill, bool for_creature, const Card& spell, int sac_victim, bool& paid_ok);
}   // namespace linepay
