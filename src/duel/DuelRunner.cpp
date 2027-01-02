// The duel driver. See DuelRunner.h and docs/design/duel-s1-plan.md.
#include "DuelPruneStats.h"   // duel-prunes (diagnostic counters)
#include "../ai/BudgetBindLog.h"   // duel-prunes item 5 (diagnostic)
#include "NcKeepCond.h"
#include "DuelRunner.h"
#include "DuelSpeed.h"   // duel-speed: [duel-dcost] forecast-game booking
#include "../ai/duel/PruneGate.h"   // spd-prunefw: the prune census root
#include "DuelParWorlds.h"   // duel-parworlds: the NC-K worlds on parallel lanes
#include "../core/Tier1Ledger.h"   // duel-parworlds: a lane starts from the deciding thread's memory ledger
#include "DuelWire.h"
#include "DuelProc.h"
#include "../ai/AIEngine.h"
#include "../ai/Combat.h"
#include "../ai/GameWorkMeter.h"
#include "../ai/TurnSolver.h"
#include "../ai/Dominance.h"
#include "../ai/RootTrace.h"   // the root candidate recorder (log only): the replay's own-turn search "why"
#include "../ai/DecisionProviders.h"   // OnPlayFetchCandidates / NarrowOnPlayFetch (the end-step crack's targets)
#include "../core/GameEngine.h"
#include "../core/GameLogger.h"
#include "../core/GameSetup.h"
#include "../core/DuelHooks.h"
#include "../core/DuelResponseHooks.h"
#include "DuelDpe.h"      // DPE (measurement only; DuelConfig::dpe)
#include "DuelCensus.h"   // WP-S0: the priority-point census (logging only; MTG_DUEL_CENSUS=1)
#include "DuelExchange.h"   // W3-R3: the exchange (duel-control-response-architecture.md section 3)
#include "DuelXdeckRules.h"   // XDECK-1 / XDECK-2 (docs/design/duel-idea-xdeck-rules.md)
#include "DuelXOp.h"       // W3-R45 / R4: window_x_op (the active side's library ops in a split exchange)
#include "DuelHold.h"       // W3-HOLD H4: the end-step playout of the window scorer (EndStepPlayout)
#include "FcFidelity.h"   // fcfid: the read-side fidelity audit (MTG_DUEL_FC_FID, print only)
#include "../ai/duel/DuelResponse.h"   // the generalised windows' menus (WP10a)
#include "../ai/duel/OpponentResponses.h"   // WP10d: the mana helpers of the tax counters
#include "../ai/duel/DuelProviders.h"   // s10fix-cyc2: duelprov::EotFetchHoldName (the end-of-turn fetch rule's log)
#include "../core/SpellEffects.h"
#include "../core/EnvFlags.h"
#include "../ai/ManaPayment.h"
#include "../cards/CardDatabase.h"
#include "../runner/GoldFishRunner.h"
#include "../core/OpponentDiscard.h"   // duel hidden hand: oppdiscard::DuelHiddenHandOn
#if __has_include("../core/OpponentChoice.h")
#include "../core/OpponentChoice.h"   // W3-MODAL (R8): P8's opponent-choice module (Fact or Fiction / Intuition / Gifts)
#define MTG_W3_MODAL_OPPCHOICE 1
#else
#define MTG_W3_MODAL_OPPCHOICE 0      // W3-MODAL stacked without P8: the separator hook compiles to nothing
#endif
#include <nlohmann/json.hpp>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include "../ai/NcK.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <optional>
#include <climits>
#include <thread>
#include <algorithm>
#include <iterator>
#include <array>
#include <map>
#include <memory>
#include <set>
#include <unordered_map>
#if !defined(_WIN32)
#include <time.h>
#endif

// MTG_DUEL_AH_TRACE (print only): the state of the real turn running on this thread, so the [ah] line marks the REAL
// declaration (real=1) apart from the scratch engines (forecasts, window scorers) that declare on copies. Defined in
// ai/DuelDefenderModel.cpp; declared here rather than in its header, which HeuristicArm.h pulls into every TU.
namespace dueldef { extern thread_local const GameState* t_ah_real; }

namespace duel
{
// MTG_DUEL_LA_TRACE (DuelChannel.cpp, diagnostic only): the joint sample whose searches run on this thread.
extern thread_local int t_la_trace_k;
// duel-parworlds (defined at the end of this file, after DuelSplit.inc): the lane hooks a side's real turn installs, and
// the parallel prefetch of its main forecasts (one per joint sample) for the turn's span.
const parworlds::Hooks* ParWorldsHooks();
struct ParWorldsPrefetch
{
    ParWorldsPrefetch(const std::vector<const Forecast*>& f, int k);
    ~ParWorldsPrefetch();
    ParWorldsPrefetch(const ParWorldsPrefetch&) = delete;
    ParWorldsPrefetch& operator=(const ParWorldsPrefetch&) = delete;
    std::vector<std::thread> m_th;
};
// duel-cfcost (DuelLandForecast.cpp; MTG_DUEL_CF_TRACE, log only): a forecast game's output signature / hit numbers.
std::uint64_t CfOutputSig(const std::vector<ForecastTurn>& turns);
std::string CfTouched(const std::vector<ForecastTurn>& turns);
namespace
{
// Is card `number` in the shared exile of `s`? (WP6: a Wave response's target that was sacrificed -- a Phantasmal Image
// copy's own trigger -- is not there, so the defender parks nothing for it.)
bool InExile(const GameState& s, int number)
{
    for (const Card& c : s.exile) { if (c.m_number == number) { return true; } }
    return false;
}
// Join and destroy every side thread this thread keeps in its pool (t_side_pool, below). See SideThread::Loop.
void DrainThisThreadPool();
// One side's helper thread (3.1): every engine call on that side's state runs here, so the side's thread-local state
// (search caches, per-game counters, the per-job arms) is its own for the whole duel. Run() posts one task and blocks
// until it is done: the two sides never run at once, and the order is the driver's, so a duel is deterministic.
class SideThread
{
public:
    SideThread() : m_th([this] { Loop(); }) {}
    ~SideThread()
    {
        { std::lock_guard<std::mutex> lk(m_mx); m_quit = true; }
        m_cv.notify_all();
        m_th.join();
    }
    SideThread(const SideThread&) = delete;
    SideThread& operator=(const SideThread&) = delete;

    void Run(const std::function<void()>& f)
    {
        std::unique_lock<std::mutex> lk(m_mx);
        m_task = &f;
        m_done = false;
        m_err = nullptr;
        m_cv.notify_all();
        m_cv.wait(lk, [this] { return m_done; });
        if (m_err) { std::rethrow_exception(m_err); }
    }

private:
    void Loop()
    {
        std::unique_lock<std::mutex> lk(m_mx);
        for (;;)
        {
            m_cv.wait(lk, [this] { return m_quit || m_task != nullptr; });
            if (m_task == nullptr)
            {
                // Join the side threads THIS thread pooled (a forecast or counterfactual run from inside a side's task
                // takes and returns a PooledThread here) while this thread is still running normally. Left to
                // t_side_pool's thread_local destructor they would be joined during THIS thread's exit, which on
                // Windows runs under the loader lock: the joined thread cannot finish exiting without that lock, so
                // the join never returns. That hung mtg-test.exe at process exit on Windows CI from the moment the
                // development forecast defaulted on (2026-12-07); glibc has no such lock, so Linux never showed it.
                lk.unlock();
                DrainThisThreadPool();
                return;
            }
            const std::function<void()>* f = m_task;
            m_task = nullptr;
            lk.unlock();
            std::exception_ptr err;
            try { (*f)(); } catch (...) { err = std::current_exception(); }
            lk.lock();
            m_err = err;
            m_done = true;
            m_cv.notify_all();
        }
    }

    std::mutex m_mx;
    std::condition_variable m_cv;
    const std::function<void()>* m_task = nullptr;
    bool m_done = false;
    bool m_quit = false;
    std::exception_ptr m_err;
    std::thread m_th;   // last: started after every member above exists
};

// SIDE-THREAD POOL (MTG_DUEL_THREAD_POOL, DEFAULT ON; =0 restores a fresh thread per side; 2026-12-04). A fresh
// SideThread per duel side (and per computed mulligan) churns 2-3 threads per duel, and every discarded thread leaves
// its search-cache memory behind: measured on one thread (Merfolk vs Goblins d3, 20 duels) the live heap grows
// +1.2 MB per duel under jemalloc AND under glibc malloc (so it is not allocator accounting), while with the pool it
// stays flat with byte-identical play (every duel's winner, round and every cache counter equal). The owner is not
// named yet (valgrind: the bytes are never freed, only interior pointers remain: thread_local storage whose
// destructors did not run is the lead). A goldfish batch never shows it because its workers live for the run. With the pool on, each calling (batch worker)
// thread keeps its finished side threads and hands them to its next duel, exactly like a goldfish worker that plays
// game after game: every per-game cache is cleared at the start of the side's game (HandleMulligan, or the shared
// mulligan's explicit TurnSolver::ClearPerGameCaches), the same contract a reused goldfish worker relies on.
bool ThreadPoolOn() { static const bool v = EnvOn("MTG_DUEL_THREAD_POOL", true); return v; }
thread_local std::vector<std::unique_ptr<SideThread>> t_side_pool;
void DrainThisThreadPool()
{
    std::vector<std::unique_ptr<SideThread>> v;
    v.swap(t_side_pool);
    v.clear();   // each ~SideThread joins its thread, which first drains ITS pool the same way
}
long long ThisThreadCpuUs();
struct PooledThread
{
    std::unique_ptr<SideThread> p;
    PooledThread()
    {
        if (ThreadPoolOn() && !t_side_pool.empty()) { p = std::move(t_side_pool.back()); t_side_pool.pop_back(); }
        else { p = std::make_unique<SideThread>(); }
        // A reused thread carries its earlier duels' CPU: every per-duel reading subtracts this (before the fix the
        // [duel] a_cpu_ms / b_cpu_ms and [duel-cost] setup_cpu_ms were cumulative per batch worker with the pool on).
        p->Run([this] { cpu_base = ThisThreadCpuUs(); });
    }
    long long cpu_base = 0;   // the thread's CPU when this duel took it
    ~PooledThread() { if (ThreadPoolOn() && p) { t_side_pool.push_back(std::move(p)); } }
    PooledThread(const PooledThread&) = delete;
    PooledThread& operator=(const PooledThread&) = delete;
    void Run(const std::function<void()>& f) { p->Run(f); }
};

struct BlockCtx
{
    bool unlimited = false;
    int budget_ms = 0;          // the defender's play budget (0 = unlimited): sizes the annihilator candidates (SacCandidateCap)
    Blocks mode = Blocks::Searched;
    bool log = false;
    const char* job = "";
    int gi = 0;
    const char* attacker = "";
    int searched = 0;
    // cost instrumentation
    int calls = 0;              // declarations made through the hook (any mode)
    long long cands = 0;        // declarations resolved by the searched mode
    long long cpu_us = 0;       // CPU inside the hook (on the attacker's thread)
    BlockPrune prune;           // the defender's block prune (atk null = off)
    long long pruned = 0;       // declarations it removed
    bool deviated = false;      // this turn's declaration differed from RulePlan (the attacker's lookahead model)
    // The declaration the response window's joint Wave + block search already chose for this combat (consumed once).
    bool has_preset = false;
    ctrlblock::Plan preset;
    HumanSide* human = nullptr;   // the DEFENDER is a human side (DuelHuman.h): it declares its own blocks
};

// RESPONSE WINDOW context of the RESPONDING side (Y), read on the ACTIVE side's (X's) thread during X's real turn.
// Y's resources are read on Y's thread before X's turn (Y does not act until X's turn ends); what Y did is applied in
// Y's state on Y's thread after X's turn.
struct RespCtx
{
    const GameState* real = nullptr;   // X's real state
    BlockCtx* block = nullptr;         // Y's blocking context (mode, budget, prune)
    std::uint64_t seed = 0;            // the determinisation seed base (public information only)
    bool log = false;
    const char* job = "";
    int gi = 0;
    // Y's resources, read before X's turn. A window never trusts them as they stand: it re-derives what is still
    // usable from X's CURRENT state when it opens (G4: LiveWaves, LiveCanPay; duel-audit-round2.md R2-10).
    std::vector<std::pair<int, int>> waves;   // (Y's card number, fade counters) of Y's Parallax Waves, battlefield order
    std::vector<std::pair<int, int>> wave_all;   // the same for EVERY Wave of Y's, a spent one (0 counters) included:
                                                 // the leaf's Wave returns (WP14a, DuelChannel.h t_leaf_waves)
    std::vector<int> fov;              // Force of Vigor card numbers in Y's hand
    ManaCost fov_cost;                 // one Force of Vigor's mana cost
    // STAGE-2 MILL M-C2 (MenuCtx::active_searched): X's search_count when this context was reset for X's turn (the
    // pre-turn read, before X's end-of-turn fetch cracks). kNoSearchBase = unknown (no free Archive Trap offered).
    static constexpr std::uint64_t kNoSearchBase = ~std::uint64_t{0};
    std::uint64_t x_search_base = kNoSearchBase;
    std::vector<int> ee_proj;          // the projection numbers of Y's Enchanted Evenings (layer-4 "all permanents are
                                       // enchantments": SearchFov's targets, duel-fov-audit.md defect A)
    // FORCE OF VIGOR WINDOWS (DuelChannel.h SearchFovTargets; duel-fov-audit.md section 7): the scorer plays X forward
    // with a copy of X's engine (FovForecast), taken at the start of X's turn on X's thread while Y holds a Force.
    const SideConfig* x_cfg = nullptr;
    std::shared_ptr<const AIEngine> x_ai;
    int max_turns = 15;
    long long abandon_units = 0;
    bool unlimited = false;            // Y's budget is unlimited: every pair candidate is scored
    long long fov_cpu_us = 0;          // the forecasts' CPU (scratch threads), booked to Y
    int fov_windows = 0;               // windows searched (a Force castable and a legal target)
    long long fov_scored = 0;          // candidates scored over them
    // THE WHOLE-POSITION SCORER's responder side (FovForecast): Y's settings, Y's state and engine as of the start of
    // X's turn (copies made on Y's thread while Y holds a Force; the engine copy is released there after X's turn), X's
    // projection baseline (Diff), the round (the pitch's seed), the current window's seed (Y's library in the
    // forecast), and the searched pitches already computed this turn (FovPitch; the real pitch reads the same memo).
    const SideConfig* y_cfg = nullptr;
    std::shared_ptr<const GameState> y_st;
    std::shared_ptr<const AIEngine> y_ai;
    const Given* x_given = nullptr;
    int round = 0;
    std::uint64_t win_seed = 0;
    // E8 IN THE SCORER: which side's deck reads the other's library (Side::reads_lib). The real exchange sends a view
    // with the other side's library only to a reader (HiddenLibrary), and Project empties the projected library of
    // every view without one -- so the scorer's views must carry it exactly as the real ones do, or a reader's state
    // holds the other side's projection with NO library and its first end-of-turn draw decks it (a forecast "won" on
    // turn 3 by a deck-out; the size of the other side's library is public).
    bool x_reads_lib = false, y_reads_lib = false;
    int fc_n = 0;                      // the current window's candidate bound (FovForecastMs)
    // duel-speed5 (MTG_DUEL_WINDOW_POOL, DEFAULT OFF; DuelSpeed.h): the current window's priced pool (WinPoolScope
    // arms it at the window's start; FovForecast draws each leaf's share from it). Unarmed = off / unlimited / no window.
    duelspeed::VotePool win_pool;
    // W3-R3 / D4 (3.6, PER-DECIDER PRICING): the settings that price the current decision's forecasts (FovForecastMs:
    // the play budget and fov_turns). Null = the responder's (y_cfg), today's price for every decision. The exchange sets
    // it to the decider's config only when its Limits::price_by_decider is on -- off at cap 2 (it would move play when
    // the sides' configs differ, against the cap-2 identity), so it activates with the uncap (R5).
    const SideConfig* price_cfg = nullptr;
    struct PitchMemo { std::vector<int> key; int pick = 0; int ties = 0; };
    std::vector<PitchMemo> pitch_memo;
    // WP-C2 (duelresp::OwnerChoose, DuelResponse.h): the responder's choices at resolution, SEARCHED (OwnerPick) and
    // memoised for the turn so every reconstruction of Y's state agrees with the real application. owner_search =
    // false only on the window scorer's own copy (FovForecast), whose leaf plays the provider's default.
    bool owner_search = true;
    mutable std::vector<PitchMemo> owner_memo;
    long long fov_cpu_x_us = 0, fov_cpu_y_us = 0, fov_cpu_pitch_us = 0;   // instrumentation: the scorer's CPU by part
    // what Y did
    int wave_spent = 0;
    // E10: each Wave exile of the window -- the paying Wave (Y's number), the exiled attacker as Y's projection card,
    // and whether it was a token (it ceases to exist: nothing to park).
    using WaveEx = FovWaveUse;
    std::vector<WaveEx> wave_ex;
    std::vector<WaveEx> fov_probe_wave_ex;   // current FoV combat candidate only
    // THE SPLIT'S PATCH RECORD (DuelSplit.inc: combat_response, annihilator, cycle / end-step responses): when set,
    // every change a response makes to the active side's state is appended in the order it is made -- a Wave exile
    // {exiled attacker's number, paying Wave's number in Y's state (0 = a plain exile)}, or a Force of Vigor's Destroy
    // of `destroy` -- so the scratch run's effect can be replayed on the real state. Null in-process.
    // `patch` (the window split): a state patch (DuelSplit.inc StatePatchOf, JSON text) of a change no other op form
    // carries -- the active side's counter-answer to a Force (CastFov), its closures applied on the scratch.
    struct XOp { int n = 0; int wave = 0; std::vector<int> destroy; std::string patch; };
    std::vector<XOp>* x_ops = nullptr;
    // THE WINDOW SPLIT (DuelSplit.inc; docs/design/duel-proc-split-plan.md "The window split under NC"): set only while
    // the responder's process runs a window or response on its SCRATCH import of the active side (whose hand there is
    // a sample). The active side's own ANSWERS come from its real hand, so `x_hand` fetches that hand from the active
    // side's process and puts it into the scratch (x_hand_known); GenericWindow / FovCounterStep call it only once the
    // responder's choice is fixed (non-clairvoyant: nc on), or before the joint search (nc off: the legacy joint search
    // reads the hand by design). Null in-process, where the real hand is already in the state.
    std::function<void(GameState&)> x_hand;
    bool x_hand_known = false;
    int x_unsplit = 0;   // changes to the active state the patch record cannot carry (the split counts them as gaps)
    // W3-R45 / R4 (DuelXOp.h, `window_x_op`): set with x_hand, only on the split's scratch. Sends one active-side library
    // operation (DuelXOp.h OpToJson) to the active side's process, which applies it to X's REAL state, and returns the
    // reply (ReplyToJson: the real cards drawn and X's real hand). The real path of an exchange calls it through
    // WindowXLibSync after every step (GenericWindowY, CastFov). Null in-process (the state there is X's real one).
    // `x_xop_used`: an op was mirrored during the current window / response (the patch exempts the library it moved);
    // `x_xop_unsupported`: a library change no op shape carries (a named gap, window_xop_unsupported).
    std::function<wire::json(const wire::json& op)> x_xop;
    bool x_xop_used = false;
    int x_xop_unsupported = 0;
    int x_xop_miss = 0;   // a real drawn card the scratch's pool did not hold (counted as window_hand_pool)
    // pitched = the alternative cost (ApplyResponses chooses); window = 0 a cycle, 1 declare attackers, 2 end step.
    struct Fov { int card = 0; bool pitched = false; int window = 0; };
    std::vector<Fov> fov_cast;
    std::vector<std::string> lines;
    // GENERALISED WINDOWS (core/DuelResponseHooks.h t_priority; GenericWindow, WP10a). Y's menu interface and the windows
    // it named before X's turn (0 = none: the hook is not installed), Y's REAL state (read, never written, on X's thread
    // while Y's thread is idle -- AnnihCtx's rule), X's menu interface (its counter-responses), and what was done: the
    // closures to run in Y's state after the turn (ApplyResponses), those of the leaf being scored (FovForecast), and
    // whether the scorer must resolve the probe's stack before the rest of X's turn (an after-cast window).
    const duelresp::Responder* y_menu = nullptr;
    const duelresp::Responder* x_menu = nullptr;
    unsigned win_mask = 0;
    // Q9 (a) (docs/design/duel-vial-instant-speed.md): the windows at which the ACTIVE side X has an instant-speed
    // action of its own (opresp::ActiveWindows: a lord Vial put after blockers), read on X's state before its turn. Kept
    // apart from win_mask so Y's menus open exactly where Y's provider named them.
    unsigned x_win_mask = 0;
    // W3-TRIG: the S1 trigger-point kinds (duelresp::KindBit) at which Y holds an answer to a trigger
    // (opresp::TriggerWindowKinds, read on Y's state before X's turn beside win_mask). 0 for every list on the base.
    unsigned trig_mask = 0;
    const GameState* owner = nullptr;
    using PitchChoice = std::function<int(const GameState&, const std::vector<int>&)>;
    using OwnerPay = std::function<void(GameState&, const PitchChoice&)>;
    std::vector<OwnerPay> owner_ops;
    // WP10b: where each owner op falls among the combat Wave's exiles (wave_ex.size() when it was taken), so
    // ApplyResponses replays both in the order they happened (a blink that returns the Wave's exiles must follow them).
    // An op without an entry runs after every exile (the scorer's leaf ops).
    std::vector<std::size_t> owner_ops_at;
    std::vector<OwnerPay> probe_owner_ops;
    bool resolve_stack_first = false;
    // W3-HOLD H4 (duel/DuelHold.h EndStepPlayout, lever MTG_DUEL_HOLD_WINDOW_EOT): the generic window being scored is not
    // the end step itself, so the scorer's continuation of X's turn still reaches X's end step, where Y's held mana has
    // its fallback (draw-go). Set by GenericWindow for its search, false everywhere else.
    bool hold_eot_after = false;
    // WP10c: projections a taken response PUT onto X's battlefield (an Aether Vial / Soulstoke put): (number, tapped),
    // added to X's projection baseline before the turn's Diff, so what happens to them on X's turn (dies blocking, is
    // exiled, is sacrificed at the end step) crosses to Y's real permanent. probe_added_perms: the scored leaf's own.
    std::vector<std::pair<int, bool>> added_perms;
    std::vector<std::pair<int, bool>> probe_added_perms;
    // WP10c (WP10a open item 2, ONE-WAY LIFE): the damage Y's taken responses dealt to X's own life this turn. A
    // life_taken_only X loses only to the other side's view of its life (ViewLife: start minus the damage that crossed),
    // and this damage never crosses the channel (it is dealt in X's own state), so it is booked to X's dmg_in after the
    // turn and GameOverCheck reads it against x_view_life (X's ViewLife at the turn start).
    int x_window_dmg = 0;
    int x_view_life = 0;
    // s8fix-burn2 item 3b: the life Y PAID ITSELF in this turn's taken responses (a pain land's tap -- Waterlogged Grove
    // paying a flashed Hexcatcher -- a shock, a Phyrexian pip): mirrored into X's real view at once (GenericWindow, after
    // the real path) and taken off X's projection baseline before the turn's Diff, so the Life message does not send it
    // back to Y a second time (Y's own state already paid it).
    int y_window_life_paid = 0;
    // WP10e: the EtbTrigger option's after-resolve part for the probe being scored (installed on the scorer's X thread
    // as duelhook::t_after_resolve for its playout; empty otherwise).
    duelhook::AfterResolve probe_after;
    int gw_windows = 0, gw_taken = 0, gw_answered = 0;   // windows searched (a non-empty menu), actions taken, answered
    // WP10b, THE WAVE SYNC: a menu's Wave actions spend (and a blink refreshes) the counters on Y's Wave PROJECTIONS in
    // X's state, where the earlier combat Wave exiles of the turn never wrote them. So at the first searched generic
    // window the projections are set to the live count (gw_synced), and from then on a Wave's live count is its
    // projection's counters less the combat exiles recorded after that point (wave_ex from gw_mark on). Unsynced (no
    // generic window searched this turn) the count is read exactly as before (WaveLeft).
    bool gw_synced = false;
    std::size_t gw_mark = 0;
    long long gw_scored = 0;                              // leaves scored over them
    // THE GAME ENDED IN A WINDOW (CR 704.5a, 704.5b, 104.3; GenericWindow's state-based-action check after a taken
    // response). x_life_counts / y_life_counts: whether X's / Y's own life total can lose the game (false for a
    // life_taken_only side, which loses only to the other side's view of it, as Lost() reads). turn_over: a response
    // ended the game (duelhook::t_turn_over is set, so the engine plays nothing more of the turn); x_dead / y_dead: who
    // lost by it; dead_state: X's real state at that moment, which the driver restores after the engine has unwound.
    bool x_life_counts = true, y_life_counts = true;
    bool turn_over = false, x_dead = false, y_dead = false;
    std::shared_ptr<const GameState> dead_state;
    // AGREEMENT METRIC (log only, MTG_DUEL_AGREE=1; AgreeNote, docs/design/duel-nc.md 7.8): per searched window, the
    // scorer's forecast of the rest of X's turn for the candidate Y chose (FovScore::x_line), and where X's real action
    // record stood (x_acts: X's real CAST_SPELL / PLAY_LAND lines, (turn, line), fed by X's logger observer). Compared
    // with what X really did after X's turn (RunDuel). Null / empty unless the metric is on.
    struct AgreeRec
    {
        std::string window, chose;
        int turn = 0;
        std::size_t at = 0;
        std::shared_ptr<const std::vector<std::string>> pred;
        // The draw-step probe's ORACLE run: the same engine on X's REAL state (AgreeProbe), so pred vs orc is the
        // information gap alone and orc vs real is everything that is not information. Null for the windows.
        std::shared_ptr<const std::vector<std::string>> orc;
        // What Y knew of X at the record (AgreeKnow): rev = X's hand revealed (Telepathy); hu = X's hand cards Y does
        // not know; kt = X's library top cards X knows (Ponder / Brainstorm / scry; never public); hm = the probe
        // model's hand cards that are not X's real ones (-1 for the windows).
        int rev = -1, hu = -1, kt = -1, hm = -1;
    };
    std::vector<AgreeRec> agree;
    const std::vector<std::pair<int, std::string>>* x_acts = nullptr;
    void Reset() { *this = RespCtx{}; }
};

RespCtx::OwnerPay OwnerPayOf(const std::function<void(GameState&)>& pay)
{
    return [pay](GameState& st, const RespCtx::PitchChoice&) { pay(st); };
}
thread_local RespCtx* t_resp = nullptr;

// ---- THE AGREEMENT METRIC (log only; MTG_DUEL_AGREE=1, docs/design/duel-nc.md 7.8) ------------------------------
// USER (Q6): with both hands public (both sides start with Telepathy), the responder's forecast of the active side's
// line should (nearly) match the active side's own line. At every searched window the scorer's continuation of the
// active side's turn for the chosen candidate is recorded and compared, after the turn, with the active side's real
// CAST_SPELL / PLAY_LAND actions from that point to the end of the turn: one "[agree]" line per window. Needs full
// loggers (a game trace directory); play is unchanged (the forecast logger and an observer only record).
static bool AgreeOn() { static const bool v = EnvOn("MTG_DUEL_AGREE"); return v; }
// "TYPE card" for a line of the metric: the compared decisions (CAST_SPELL / PLAY_LAND) and the draws (context for the
// report's classes: a draw inside the turn is a card the model sampled), else empty.
static std::string AgreeAct(const std::string& type, const std::string& card)
{
    if (type != "CAST_SPELL" && type != "PLAY_LAND" && type != "DRAW") { return std::string(); }
    return type + " " + card;
}
// The metric's lines of `lg`'s turn `turn` (ActionLines: "T<turn> <PHASE> <TYPE> <card>[: ...]"), as "PHASE TYPE card".
static std::vector<std::string> AgreeLines(const GameLogger& lg, int turn)
{
    std::vector<std::string> out;
    const std::string pre = "T" + std::to_string(turn) + " ";
    for (const std::string& l : lg.ActionLines())
    {
        if (l.compare(0, pre.size(), pre) != 0) { continue; }
        const std::size_t a = l.find(' ', pre.size());            // after the phase
        if (a == std::string::npos) { continue; }
        const std::size_t b = l.find(' ', a + 1);                 // after the type
        if (b == std::string::npos) { continue; }
        std::string card = l.substr(b + 1);
        const std::size_t colon = card.find(": ");
        if (colon != std::string::npos) { card.resize(colon); }
        const std::string act = AgreeAct(l.substr(a + 1, b - a - 1), card);
        if (!act.empty()) { out.push_back(l.substr(pre.size(), a - pre.size()) + " " + act); }
    }
    return out;
}
// What the other side knows of the active side of `s` (X's real state) under the NC public-knowledge rule
// (DeterminiseSample): rev, hu and kt of RespCtx::AgreeRec.
static void AgreeKnow(const GameState& s, RespCtx::AgreeRec& a)
{
    const int x = s.active_player_index;
    const Player& p = s.players[static_cast<std::size_t>(x)];
    a.rev = HandRevealed(s, x) ? 1 : 0;
    a.hu = 0;
    if (a.rev == 0) { for (const Card& c : p.hand) { if (!c.m_public_known && !c.m_is_staged) { ++a.hu; } } }
    a.kt = p.library.KnownTopRun();
}
// A searched window's decision: Y chose `chose`, scored `sc` (its forecast of X carries x_line when the metric is on).
static void AgreeNote(RespCtx& r, const std::string& window, const FovScore& sc, const std::string& chose)
{
    if (!AgreeOn() || r.x_acts == nullptr || r.real == nullptr) { return; }
    RespCtx::AgreeRec a;
    a.window = window;
    a.chose = chose;
    a.turn = r.real->turn_number;
    a.at = r.x_acts->size();
    a.pred = sc.x_line;
    AgreeKnow(*r.real, a);
    r.agree.push_back(std::move(a));
}

// ---- DUEL REPLAY RECORDER (tools/replay/duel.html; docs/design/duel-references.md "Duel replay viewer") -----------
// LOG ONLY. With a trace directory set, RunDuel writes <job>_gi<n>_duel.json besides the two per-side logs: ONE
// timeline in true game order across both sides, one step per action (each side's GameLogger action through its
// observer, the responder's window decisions as they return, attack declarations and blocks at the block hook, the
// cross-side sync after each turn), each step carrying a snapshot of BOTH boards and the [duel-*] trace lines printed
// since the previous step (the "why"). Every read is of a state whose thread is idle or the calling thread's own (the
// side threads run one at a time, RunDuel's Run() blocks), and nothing is written back: play is byte-identical with
// the recorder on or off (proved by digests, docs/design/duel-references.md).
struct ReplayRec
{
    const GameState* st[2] = { nullptr, nullptr };       // A's and B's real states
    const GameLogger* log[2] = { nullptr, nullptr };     // their full loggers (the observer's identity check)
    int active = -1;                                     // the side whose turn runs (0 A, 1 B), -1 between turns
    int round = 0;
    std::string phase[2];                                // each logger's open phase
    bool attack_open = false;                            // the current combat's attack declaration is recorded
    const RespCtx* resp = nullptr;                       // the responder's context during the active side's turn
    std::size_t resp_seen = 0;                           // resp->lines already turned into steps
    std::vector<std::string> why;                        // trace lines waiting for the next step
    std::vector<roottrace::Solve> search[2];             // each side thread's root solves since the last step
    std::vector<roottrace::FdSolve> fdsearch[2];         // ...and its full-line ([fd]) decisions since the last step
    nlohmann::json steps = nlohmann::json::array();
    std::mutex mx;

    static nlohmann::json Perm(const Permanent& p, bool proj, const GameState& in)
    {
        nlohmann::json j;
        int n = p.card.m_number;
        std::string nm = p.card.m_name.str();
        if (proj && n >= kProjBase) { n -= kProjBase; }
        if (proj && nm.size() > 6 && nm.compare(nm.size() - 6, 6, " (opp)") == 0) { nm.resize(nm.size() - 6); }
        j["card"] = n;
        j["cardName"] = nm;
        j["tapped"] = p.tapped;
        j["isLand"] = p.card.IsLand();
        if (p.card.IsCreature() || p.is_animated) { j["isCreature"] = true; }
        if (p.is_token) { j["token"] = true; }
        if (p.entered_this_turn) { j["new"] = true; }
        if (p.card.m_power && p.card.m_toughness)
        {
            // The CURRENT P/T in the state the board is read from (lords, counters, Auras, Equipment, animation, CDAs:
            // CombatPowerOf / LethalToughness, the values combat and the SBA use), for both sides; the printed one
            // as "ptPrinted" when it differs. Read only. (It showed the printed P/T: a lord's +1/+1 was invisible.)
            const std::string printed = std::to_string(*p.card.m_power) + "/" + std::to_string(*p.card.m_toughness);
            const std::string cur = std::to_string(CombatPowerOf(p, in)) + "/" + std::to_string(LethalToughness(p, in));
            j["pt"] = cur;
            if (cur != printed) { j["ptPrinted"] = printed; }
        }
        int at = (p.equipped_to != 0) ? p.equipped_to : p.aura_attached_to;
        if (proj && at >= kProjBase) { at -= kProjBase; }
        if (at != 0) { j["attachedTo"] = at; }
        nlohmann::json cs = nlohmann::json::array();
        for (const Counter& c : p.counters)
        {
            const char* kind = c.type == Counter::Type::PlusOnePlusOne   ? "+1/+1"
                             : c.type == Counter::Type::MinusOneMinusOne ? "-1/-1"
                             : c.type == Counter::Type::Loyalty          ? "loyalty"
                             : c.type == Counter::Type::Poison           ? "poison"
                             : c.type == Counter::Type::Depletion        ? "depletion"
                             :                                             "counter";
            if (c.count != 0) { cs.push_back({ { "kind", kind }, { "count", c.count } }); }
        }
        auto add = [&](const char* k, int v) { if (v != 0) { cs.push_back({ { "kind", k }, { "count", v } }); } };
        add("charge", p.charge_counters);
        add("verse", p.verse_counters);
        add("storage", p.storage_counters);
        add("spore", p.spore_counters);
        add("quest", p.quest_counters);
        add("time", p.time_counters);
        add("oil", p.oil_counters);
        if (!cs.empty()) { j["counters"] = cs; }
        return j;
    }
    static nlohmann::json Cards(const std::vector<Card>& v, bool proj)
    {
        nlohmann::json a = nlohmann::json::array();
        for (const Card& c : v)
        {
            if (!proj && c.m_number >= kProjBase) { continue; }   // the other side's card (shown on its own board)
            if (proj && c.m_number < kProjBase) { continue; }
            std::string nm = c.m_name.str();
            if (nm.size() > 6 && nm.compare(nm.size() - 6, 6, " (opp)") == 0) { nm.resize(nm.size() - 6); }
            a.push_back({ { "card", proj ? c.m_number - kProjBase : c.m_number }, { "cardName", nm } });
        }
        return a;
    }
    // Side `x`'s board. During the OTHER side's turn the live battlefield and life are that side's state's view of x
    // (its projections: blockers, Wave exiles, damage happen there first); x's hidden zones are always x's own state.
    nlohmann::json Board(int x) const
    {
        nlohmann::json b;
        const GameState& own = *st[x];
        const Player& p = own.players[0];
        const bool viewed = active >= 0 && active != x;
        const GameState& live = viewed ? *st[active] : own;
        b["life"] = viewed ? live.players[1].life : p.life;
        nlohmann::json bf = nlohmann::json::array();
        for (const Permanent& q : live.battlefield)
        {
            if (viewed ? q.controller_index != 1 : q.controller_index != 0) { continue; }
            bf.push_back(Perm(q, viewed, live));
        }
        b["battlefield"] = bf;
        nlohmann::json hand = Cards(p.hand, false);
        for (const StagedCard& sc : p.staged_cards)
        {
            if (sc.expiry_turn < own.TurnSeq()) { continue; }
            hand.push_back({ { "card", sc.card.m_number }, { "cardName", sc.card.m_name.str() }, { "staged", true } });
        }
        b["hand"] = hand;
        b["graveyard"] = Cards(p.graveyard, false);
        nlohmann::json ex = Cards(own.exile, false);
        if (viewed)   // exiled during this turn (once: a card already in x's own exile is not listed again)
        {
            // A card the active side's view has returned to the battlefield (a Parallax Wave exile that came back)
            // is still in x's own exile until the SYNC: the battlefield wins.
            nlohmann::json kept = nlohmann::json::array();
            for (auto& e : ex)
            {
                bool back = false;
                for (const auto& q : bf) { if (q["card"] == e["card"] && !q.contains("token")) { back = true; break; } }
                if (!back) { kept.push_back(e); }
            }
            ex = std::move(kept);
            for (auto& e : Cards(live.exile, true))
            {
                bool dup = false;
                for (const auto& o : ex) { if (o["card"] == e["card"]) { dup = true; break; } }
                if (!dup) { ex.push_back(e); }
            }
        }
        // SUSPENDED cards (Rift Bolt): public, in exile with time counters (Player::suspended_cards; arrive_turn is the
        // owner's TurnSeq at whose upkeep the last counter comes off, -1 = declined, stranded with none).
        for (const SuspendedCard& sc : p.suspended_cards)
        {
            nlohmann::json e = { { "card", sc.card.m_number }, { "cardName", sc.card.m_name.str() }, { "suspended", true } };
            // REBOUND (Consuming Vapors): no time counters -- "may cast it free at the next upkeep".
            if (sc.rebound) { e["rebound"] = true; ex.push_back(std::move(e)); continue; }
            if (sc.arrive_turn >= 0)
            {
                e["counters"] = nlohmann::json::array(
                    { { { "kind", "time" }, { "count", std::max(1, sc.arrive_turn - own.TurnSeq()) } } });
            }
            ex.push_back(std::move(e));
        }
        b["exile"] = ex;
        b["library"] = static_cast<int>(p.library.size());
        if (own.on_the_play) { b["onPlay"] = true; }
        return b;
    }
    // Side x's own-turn searches (roottrace, filled on x's thread, which is idle or the caller here) as "why" lines:
    // one header per outermost solve, then its committed pass's best-scored candidates.
    void DrainSearch(int x)
    {
        static constexpr std::size_t kShow = 8;
        for (roottrace::Solve& r : search[x])
        {
            // Only a BUDGETED root is a decision: the unbudgeted outermost solves on a side thread are playouts and
            // forecasts (smoke B9__cyclone e125: 782 such records against 3 decisions), noise in the panel.
            if (!r.budgeted) { continue; }
            char buf[512];
            std::snprintf(buf, sizeof buf, "[search] %s T%d %s d%d: ", x == 0 ? "A" : "B", r.turn,
                          r.main1 ? "main1" : "main2", r.depth);
            std::string h = buf;
            auto win = [&](int w) { return w > r.max_turns ? std::string("no win") : "win T" + std::to_string(w); };
            if (r.sub_depth < 0) { h += "no pass committed (a forced or single line)"; why.push_back(h); continue; }
            std::snprintf(buf, sizeof buf, "pass %d, %zu scored; chose %s (%s)", r.sub_depth, r.cands.size(),
                          r.chosen.empty() ? "no cast" : r.chosen.c_str(), win(r.chosen_win).c_str());
            why.push_back(h + buf);
            std::vector<const roottrace::Cand*> o;
            for (const roottrace::Cand& c : r.cands) { o.push_back(&c); }
            std::stable_sort(o.begin(), o.end(), [](const roottrace::Cand* a, const roottrace::Cand* b)
            {
                if (a->win != b->win) { return a->win < b->win; }
                if (a->tb != b->tb) { return a->tb < b->tb; }
                return a->value > b->value;
            });
            // THE PLAYED ENTRY (s7fix-cyc item 1, LOG ONLY): the display order (win, leaf, value) is an approximation of
            // the search's tie rules, and `v` is the plan's STATIC value (the enumeration's last tie key, not a score);
            // a (wave) variant takes no tie on it. The set7 review read "v=300 (wave) Brainstorm" listed above the chosen
            // "v=100 Ponder" as the search preferring Brainstorm (S7__Cyclone__Merfolk__02 seq 63). So the entry the
            // search committed (the first whose plan text and win turn are the header's `chose`) is marked.
            const roottrace::Cand* played = nullptr;
            for (const roottrace::Cand& c : r.cands)
            { if (c.desc == r.chosen && c.win == r.chosen_win) { played = &c; break; } }
            for (std::size_t k = 0; k < o.size() && k < kShow; ++k)
            {
                const roottrace::Cand& c = *o[k];
                std::string tb = c.tb == roottrace::kInvalidTb ? std::string()
                               : c.tb == roottrace::kOwnDeathTb ? std::string(" leaf=own-death")
                               : " leaf=" + std::to_string(c.tb);
                std::snprintf(buf, sizeof buf, "    %s%s v=%lld%s  %s%s", win(c.win).c_str(), tb.c_str(), c.value,
                              c.wave ? " (wave)" : "", c.desc.empty() ? "(no cast)" : c.desc.c_str(),
                              &c == played ? "  <= chosen" : "");
                why.push_back(buf);
            }
            if (o.size() > kShow) { why.push_back("    ... " + std::to_string(o.size() - kShow) + " more"); }
        }
        search[x].clear();
        // The full-line decisions (FullSearchLine*, the [fd] path: Enchanted Evening's own turns). One header per
        // budgeted outermost decision (unbudgeted ones are forecasts / playouts, as above), its passes in one line, then
        // the committed pass's root options, best line first. Branch and bound: an option whose line did not beat the
        // incumbent it was scored against reads "no better than T<n>" (it was cut there, not proved winless).
        for (roottrace::FdSolve& r : fdsearch[x])
        {
            if (!r.budgeted) { continue; }
            auto win = [&](int w) { return w > r.max_turns ? std::string("no win") : "win T" + std::to_string(w); };
            char buf[1024];
            if (!r.note.empty())   // a decision summary (the K-world vote): text, no search of its own
            {
                std::size_t a = 0;
                bool first = true;
                while (a <= r.note.size())
                {
                    std::size_t b = r.note.find('\n', a);
                    if (b == std::string::npos) { b = r.note.size(); }
                    if (b > a)
                    {
                        why.push_back(first ? std::string("[fd] ") + (x == 0 ? "A" : "B") + " T" + std::to_string(r.turn) + " "
                                              + r.note.substr(a, b - a)
                                            : "    " + r.note.substr(a, b - a));
                        first = false;
                    }
                    a = b + 1;
                }
                continue;
            }
            // An empty first plan with no win is "no winning line found", NOT a decision to cast nothing: under the
            // K-world vote one world's search finding nothing sits beside the vote's played pick (set6 review B7).
            const std::string chose = !r.chosen.empty() ? r.chosen
                                    : r.win > r.max_turns ? std::string("no winning line") : std::string("the idle pass");
            std::snprintf(buf, sizeof buf, "[fd] %s T%d %s%sfull-line%s d%d: %zu pass%s, committed %s; %s %s (%s)",
                          x == 0 ? "A" : "B", r.turn, r.label.c_str(), r.label.empty() ? "" : " -- ",
                          r.hybrid ? " (hybrid)" : "", r.depth, r.passes.size(),
                          r.passes.size() == 1 ? "" : "es",
                          r.committed_pass < 0 ? "pass ?" : ("pass " + std::to_string(r.committed_pass + 1)).c_str(),
                          r.label.empty() ? "chose" : "found", chose.c_str(), win(r.win).c_str());
            why.push_back(buf);
            if (!r.passes.empty())
            {
                std::string ps = "    passes:";
                for (std::size_t i = 0; i < r.passes.size(); ++i)
                {
                    const roottrace::FdPass& q = r.passes[i];
                    const char* leaf = q.leaf == 'v' ? "value" : q.leaf == 'c' ? "no-leaf" : "rollout";
                    std::snprintf(buf, sizeof buf, "%s %zu=d%d/%s/%zu opts/%s%s", i == 0 ? "" : ",", i + 1, q.depth, leaf,
                                  q.opts.size(), win(q.win).c_str(), static_cast<int>(i) == r.committed_pass ? "*" : "");
                    ps += buf;
                }
                why.push_back(ps);
            }
            const int cp = r.committed_pass >= 0 ? r.committed_pass : static_cast<int>(r.passes.size()) - 1;
            if (cp < 0) { continue; }
            int show = cp;   // a pass answered from the line memo scored nothing itself: show the pass that scored that line
            while (show >= 0 && r.passes[static_cast<std::size_t>(show)].opts.empty()) { --show; }
            if (show >= 0 && show != cp)
            {
                const roottrace::FdPass& a = r.passes[static_cast<std::size_t>(show)];
                const roottrace::FdPass& c = r.passes[static_cast<std::size_t>(cp)];
                if (a.win != c.win || a.first != c.first) { show = -1; }
            }
            if (show < 0)
            {
                why.push_back("    (pass " + std::to_string(cp + 1) + " scored no root option itself: answered from its line memo"
                              " or a this-turn kill on the first option)");
                continue;
            }
            if (show != cp)
            {
                why.push_back("    (pass " + std::to_string(cp + 1) + " answered from its line memo; the options below are pass "
                              + std::to_string(show + 1) + "'s, which returned the same line)");
            }
            const roottrace::FdPass& q = r.passes[static_cast<std::size_t>(show)];
            std::vector<const roottrace::FdOpt*> o;
            for (const roottrace::FdOpt& c : q.opts) { o.push_back(&c); }
            auto eff = [&](const roottrace::FdOpt* c) { return c->win <= r.max_turns ? c->win : r.max_turns + 1; };
            std::stable_sort(o.begin(), o.end(), [&](const roottrace::FdOpt* a, const roottrace::FdOpt* b)
            { return eff(a) < eff(b); });
            std::snprintf(buf, sizeof buf, "    pass %d (d%d) root options, best line first:", show + 1, q.depth);
            why.push_back(buf);
            for (std::size_t k = 0; k < o.size() && k < kShow; ++k)
            {
                const roottrace::FdOpt& c = *o[k];
                std::string res = c.win <= r.max_turns ? win(c.win)
                                : c.incumbent <= r.max_turns ? "no better than T" + std::to_string(c.incumbent)
                                : std::string("no win");
                const char* kind = c.kind == 'c' ? " [bp child]" : c.kind == 'w' ? " [bp wave]"
                                 : c.kind == 't' ? " [tranche]" : c.kind == 'r' ? " [package]" : "";
                std::snprintf(buf, sizeof buf, "    %s v=%lld%s  %s", res.c_str(), c.value, kind,
                              c.desc.empty() ? "(no cast)" : c.desc.c_str());
                why.push_back(buf);
            }
            if (o.size() > kShow) { why.push_back("    ... " + std::to_string(o.size() - kShow) + " more"); }
        }
        fdsearch[x].clear();
    }
    void Step(int actor, const std::string& kind, nlohmann::json action, const std::string& text)
    {
        std::lock_guard<std::mutex> lk(mx);
        DrainSearch(0);
        DrainSearch(1);
        nlohmann::json s;
        s["seq"] = static_cast<int>(steps.size());
        s["round"] = round;
        s["actor"] = actor == 0 ? "A" : "B";
        s["active"] = active < 0 ? "" : (active == 0 ? "A" : "B");
        s["turn"] = st[actor] != nullptr ? st[actor]->turn_number : 0;
        s["phase"] = phase[actor];
        s["kind"] = kind;
        if (!action.is_null()) { s["action"] = std::move(action); }
        if (!text.empty()) { s["text"] = text; }
        if (!why.empty()) { s["why"] = why; why.clear(); }
        s["boards"] = { { "A", Board(0) }, { "B", Board(1) } };
        steps.push_back(std::move(s));
    }
    void Why(const std::string& line)
    {
        std::lock_guard<std::mutex> lk(mx);
        why.push_back(line);
    }
    // The responder's window lines since the last flush: a decision line is a step of the responder (a cast or exile
    // RESPONSE, a pass HOLD), a window's cost line is the next step's "why".
    void FlushResp()
    {
        if (resp == nullptr || active < 0) { return; }
        const int y = 1 - active;
        for (; resp_seen < resp->lines.size(); ++resp_seen)
        {
            const std::string& l = resp->lines[resp_seen];
            if (l.rfind("force of vigor window cost", 0) == 0) { Why(l); continue; }
            const bool hold = l.find(": pass") != std::string::npos || l.find("race tie") != std::string::npos;
            Step(y, hold ? "HOLD" : "RESPONSE", nullptr, l);
        }
    }
    // The active side's attack declaration (once per combat), from the attacker indices in its real state.
    void Attackers(const GameState& s, const std::vector<int>& atk_idx)
    {
        if (attack_open || active < 0 || &s != st[active]) { return; }
        attack_open = true;
        nlohmann::json a = nlohmann::json::array();
        std::string names;
        for (int i : atk_idx)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
            a.push_back({ { "card", p.card.m_number }, { "cardName", p.card.m_name.str() } });
            names += (names.empty() ? "" : ", ") + p.card.m_name.str();
        }
        Step(active, "DECLARE_ATTACK", { { "attackers", a } }, "attacks with " + names);
    }
    void BlockStep(const GameState& s, const std::vector<int>& atk_idx, const ctrlblock::Plan& plan)
    {
        if (active < 0 || &s != st[active]) { return; }
        nlohmann::json bl = nlohmann::json::array();
        std::string text;
        for (std::size_t k = 0; k < atk_idx.size() && k < plan.by_atk.size(); ++k)
        {
            const Permanent& at = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
            for (int b : plan.by_atk[k])
            {
                std::string bn = std::to_string(b);
                for (const Permanent& q : s.battlefield) { if (q.card.m_number == b) { bn = q.card.m_name.str(); break; } }
                if (bn.size() > 6 && bn.compare(bn.size() - 6, 6, " (opp)") == 0) { bn.resize(bn.size() - 6); }
                bl.push_back({ { "blocker", b >= kProjBase ? b - kProjBase : b }, { "blockerName", bn },
                               { "attacker", at.card.m_number }, { "attackerName", at.card.m_name.str() } });
                text += (text.empty() ? "" : "; ") + bn + " blocks " + at.card.m_name.str();
            }
        }
        Step(1 - active, "BLOCK", { { "blocks", bl } }, text.empty() ? std::string("no blocks") : text);
    }
    // The newest trace line becomes a step of its own (an end-of-turn fetch crack, a gift choice).
    void PromoteWhy(int actor, const char* kind)
    {
        std::string l;
        {
            std::lock_guard<std::mutex> lk(mx);
            if (why.empty()) { return; }
            l = why.back();
            why.pop_back();
        }
        Step(actor, kind, nullptr, l);
    }
    // Side x's mulligan decisions (its logger's mulligan sequence): one step per hand seen.
    void Mulligan(int x, const GameLogger& g)
    {
        const nlohmann::json doc = nlohmann::json::parse(g.ToJsonString());
        phase[x] = "MULLIGAN";
        if (!doc.contains("mulliganSequence")) { return; }
        for (const nlohmann::json& m : doc["mulliganSequence"])
        {
            const bool kept = m.value("kept", false);
            std::string names;
            for (const nlohmann::json& c : m["hand"]) { names += (names.empty() ? "" : ", ") + c.value("cardName", std::string()); }
            nlohmann::json a = { { "attempt", m.value("attempt", 0) }, { "kept", kept }, { "hand", m["hand"] } };
            std::string text = std::string(kept ? "keeps " : "mulligans ") + std::to_string(m["hand"].size()) + ": " + names;
            if (m.contains("bottomed"))
            {
                a["bottomed"] = m["bottomed"];
                std::string b;
                for (const nlohmann::json& c : m["bottomed"]) { b += (b.empty() ? "" : ", ") + c.value("cardName", std::string()); }
                text += " (bottoms " + b + ")";
            }
            Step(x, kept ? "KEEP" : "MULLIGAN", std::move(a), text);
        }
    }
    static void OnLog(void* ctx, const GameLogger& g, int ev)
    {
        ReplayRec& r = *static_cast<ReplayRec*>(ctx);
        const int x = (&g == r.log[0]) ? 0 : (&g == r.log[1]) ? 1 : -1;
        if (x < 0 || !g_real_resolution) { return; }
        if (ev == GameLogger::kObsStartPhase)
        {
            r.phase[x] = g.CurrentPhaseName();
            if (x == r.active) { r.attack_open = false; }
            return;
        }
        if (ev != GameLogger::kObsAction) { return; }
        r.FlushResp();
        const std::string aj = g.LastActionJson();
        nlohmann::json a = aj.empty() ? nlohmann::json() : nlohmann::json::parse(aj);
        const std::string kind = a.is_object() ? a.value("type", std::string("ACTION")) : std::string("ACTION");
        r.Step(x, kind, std::move(a), std::string());
    }
};
thread_local ReplayRec* t_rec = nullptr;

// WP-B 7 (review set 1): a board diff for the replay's end-step steps (log only). A permanent is keyed by controller
// and card number; the other side's projections keep their " (opp)" names, so a line reads "leaves: Ghalta (opp)".
struct BfKey { int ctrl; int num; std::string name; };
static std::vector<BfKey> BfKeys(const GameState& s)
{
    std::vector<BfKey> v;
    v.reserve(s.battlefield.size());
    for (const Permanent& p : s.battlefield) { v.push_back(BfKey{ p.controller_index, p.card.m_number, p.card.m_name.str() }); }
    return v;
}
static std::string BfDiffText(const std::vector<BfKey>& before, const std::vector<BfKey>& after)
{
    auto has = [](const std::vector<BfKey>& v, const BfKey& k)
    { for (const BfKey& o : v) { if (o.ctrl == k.ctrl && o.num == k.num) { return true; } } return false; };
    std::string left, entered;
    for (const BfKey& k : before) { if (!has(after, k)) { left += (left.empty() ? "" : ", ") + k.name; } }
    for (const BfKey& k : after) { if (!has(before, k)) { entered += (entered.empty() ? "" : ", ") + k.name; } }
    if (left.empty() && entered.empty()) { return "no change"; }
    std::string t;
    if (!left.empty()) { t = "leaves: " + left; }
    if (!entered.empty()) { t += (t.empty() ? "" : "; ") + std::string("enters: ") + entered; }
    return t;
}

// The agreement metric's observer on a side's real logger (log only): the replay recorder's, then the side's decision
// actions of the real game (g_real_resolution, as the recorder reads them).
struct AgreeObsCtx { ReplayRec* rec = nullptr; std::vector<std::pair<int, std::string>>* acts = nullptr; };
static void AgreeObserve(void* ctx, const GameLogger& g, int ev)
{
    const AgreeObsCtx& o = *static_cast<const AgreeObsCtx*>(ctx);
    if (o.rec != nullptr) { ReplayRec::OnLog(o.rec, g, ev); }
    // An off-phase record (the replay's UPKEEP / RESPONSE detail) is not a decision the metric has ever counted.
    if (ev != GameLogger::kObsAction || !g_real_resolution || o.acts == nullptr || g.InOffPhase()) { return; }
    const std::string aj = g.LastActionJson();
    if (aj.empty()) { return; }
    const nlohmann::json a = nlohmann::json::parse(aj);
    if (!a.is_object()) { return; }
    const std::string act = AgreeAct(a.value("type", std::string()), a.value("cardName", std::string()));
    if (!act.empty()) { o.acts->emplace_back(g.CurrentPhaseTurn(), g.CurrentPhaseName() + " " + act); }
}

// START PERMANENTS (manifest duel "start_perms" / "a_start_perms" / "b_start_perms"; the Telepathy information test,
// docs/design/duel-nc.md 7.8): a permanent the side controls from the first turn, outside its deck and library, put
// straight onto its battlefield after the mulligan (no cast, no enter triggers: a test fixture, as a scenario's board).
// Numbered kStartPermBase + i: below the tokens' range (GameState::kFirstTokenNumber), above every deck card.
constexpr int kStartPermBase = 900;
static void AddStartPermanents(GameState& s, const std::vector<std::string>& names)
{
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(names[i]);
        if (d == nullptr) { throw std::runtime_error("duel start_perms: no card named \"" + names[i] + "\""); }
        Permanent p;
        p.card = d->card;
        p.card.m_number = kStartPermBase + static_cast<int>(i);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(std::move(p));
    }
}
// The [duel-*] trace lines: printed to stderr exactly as before, and also kept as the replay's "why" when recording.
void Trace(const char* fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;
void Trace(const char* fmt, ...)
{
    char buf[4096];
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    std::string s;
    if (n >= static_cast<int>(sizeof buf))
    {
        s.resize(static_cast<std::size_t>(n) + 1);
        va_start(ap, fmt);
        std::vsnprintf(&s[0], s.size(), fmt, ap);
        va_end(ap);
        s.resize(static_cast<std::size_t>(n));
    }
    else if (n > 0) { s.assign(buf, static_cast<std::size_t>(n)); }
    std::fputs(s.c_str(), stderr);
    if (t_rec != nullptr)
    {
        while (!s.empty() && s.back() == '\n') { s.pop_back(); }
        t_rec->Why(s);
    }
}
// Flushes the responder's window lines into the replay when a response hook returns (every return path).
struct RespFlush
{
    ~RespFlush() { if (t_rec != nullptr) { t_rec->FlushResp(); } }
};
long long ThisThreadCpuUs();

// Y's Wave `wnum`'s live fade counters in X's state `s` (`cnt` = its count read before the turn). Unsynced: `cnt` less
// every exile it paid this turn (LiveWaves' rule). Synced (WP10b, RespCtx::gw_synced): its projection's counters less
// the exiles it paid since the sync.
int WaveLeft(const GameState& s, const RespCtx& r, int wnum, int cnt)
{
    if (!r.gw_synced)
    {
        int spent = 0;
        for (const RespCtx::WaveEx& ex : r.wave_ex) { if (ex.wave == wnum) { ++spent; } }
        return cnt - spent;
    }
    int base = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.card.m_number == kProjBase + wnum && p.controller_index != s.active_player_index)
        { base = p.fade_counters; break; }
    }
    int spent = 0;
    for (std::size_t i = r.gw_mark; i < r.wave_ex.size(); ++i) { if (r.wave_ex[i].wave == wnum) { ++spent; } }
    return base - spent;
}

// Y's usable Waves in X's state (LiveWaves' contract): exactly LiveWaves(s, r.waves, <the Wave of every exile>) until
// a generic window synced the projections (WP10b), then WaveLeft's count for every Wave of Y's still in X's view.
std::vector<std::pair<int, int>> LiveWavesR(const GameState& s, const RespCtx& r)
{
    if (!r.gw_synced)
    {
        std::vector<int> paid_by;
        for (const RespCtx::WaveEx& ex : r.wave_ex) { paid_by.push_back(ex.wave); }
        return LiveWaves(s, r.waves, paid_by);
    }
    std::vector<std::pair<int, int>> out;
    for (const auto& [wnum, cnt] : r.wave_all)
    {
        bool live = false;
        for (const Permanent& p : s.battlefield)
        {
            if (p.card.m_number == kProjBase + wnum) { live = p.controller_index != s.active_player_index; break; }
        }
        if (!live) { continue; }
        const int left = WaveLeft(s, r, wnum, cnt);
        if (left > 0) { out.emplace_back(wnum, left); }
    }
    return out;
}

// THE WAVE SYNC (WP10b; RespCtx::gw_synced): write each of Y's Waves' live count onto its projection in X's REAL state
// `s`, and count the combat exiles from here on. Run when a generic window is about to search a non-empty menu, so the
// menu's Wave closures act on exact counters (they spend from, and a blink refreshes, the projection).
void SyncWaveProjections(GameState& s, RespCtx& r)
{
    std::vector<std::pair<int, int>> now;
    for (const auto& [wnum, cnt] : r.wave_all) { now.emplace_back(wnum, std::max(0, WaveLeft(s, r, wnum, cnt))); }
    for (const auto& [wnum, left] : now)
    {
        for (Permanent& p : s.battlefield)
        {
            if (p.card.m_number != kProjBase + wnum) { continue; }
            if (p.controller_index != s.active_player_index) { p.fade_counters = left; }
            break;
        }
    }
    r.gw_synced = true;
    r.gw_mark = r.wave_ex.size();
}

// Y's Waves as the leaf sees them in X's state `s` (WP14a): each Wave's projection number, its counters less this
// window's spends (the first Waves first), and the attackers each holds in X's exile.
std::vector<LeafWave> RespLeafWaves(const GameState& s, const RespCtx& r)
{
    std::vector<std::pair<int, int>> w;
    if (r.gw_synced)   // WP10b: the synced count (WaveLeft)
    {
        for (const auto& [num, cnt] : r.wave_all) { w.emplace_back(kProjBase + num, std::max(0, WaveLeft(s, r, num, cnt))); }
        return LeafWavesOf(s, w);
    }
    int spent = r.wave_spent;
    for (const auto& [num, cnt] : r.wave_all)
    {
        const int u = std::min(spent, std::max(0, cnt));
        spent -= u;
        w.emplace_back(kProjBase + num, cnt - u);
    }
    return LeafWavesOf(s, w);
}

// FovForecast (defined below, after the forecast's capture hook): the window scorer -- X's state `probe` played forward
// by a copy of X's engine (the rest of its current turn from `resume`, then fov_turns turns), scored from Y's side.
FovScore FovForecast(RespCtx& r, GameState& probe, int resume, bool cast, int det, bool combat_probe);
// The searched pitch (SearchPitch) for Y's state `st` and candidates, memoised per turn in r.pitch_memo.
int FovPitch(RespCtx& r, const GameState& st, const std::vector<int>& cands);
// WP-C2: the responder's choice at resolution (duelresp::OwnerChoose), SEARCHED and memoised (defined after SearchPitch).
int OwnerPick(const RespCtx& r, const GameState& st, const duelresp::OwnerChoice& c);
std::vector<int> PitchKey(const GameState& st, const std::vector<int>& cands);
long long PitchRes(const GameState& g);
RespCtx::OwnerPay FovCostOp(RespCtx& r, int card, bool pitched, int preset_pitch = 0);
std::vector<int> PitchCandidates(const GameState& st, const std::vector<int>& exclude, Color color = Color::Green);
GameState PaidOwnerState(RespCtx& r);

const char* const kFovWindowName[3] = { "a cycle", "declare attackers", "the end step" };

// Can Y cast a Force of Vigor now, and how is it paid? MANA DOMINATES THE PITCH (a sound dominance, not a pick): the
// sources untap at Y's untap step before Y can use them, and the only other instant-speed use of Y's mana on X's turn
// is another Force of Vigor -- for which the exchange argument holds (paying mana now and pitching for the second, or
// the reverse, spends the same multiset). WHICH green card is exiled is a SEARCHED choice, made on Y's thread after
// X's turn (ApplyResponses -> SearchPitch): X's turn cannot observe it (Y's hand and exile are not in X's view until
// Y's state is applied), and the search reads Y's state as of before X's turn, so it uses no information Y did not
// have at the cast.
bool FovPayable(RespCtx& r, bool& pitched)
{
    if (r.owner == nullptr || r.real == nullptr) { return false; }
    // P11 THE CAST LOCK: Force of Vigor is a spell; a responder locked this turn (bit 1 of X's real state, the active
    // side's own-turn Orim's Chant) cannot cast it, pitched or paid.
    if (AllSpellsCastLocked(*r.real, 1)) { return false; }
    // The initial hand list is only an identity/order cache. A generic response may have spent a
    // Force or a green pitch since then; replay all earlier costs before testing this window.
    GameState paid = PaidOwnerState(r);
    r.fov.erase(std::remove_if(r.fov.begin(), r.fov.end(), [&](int num)
                { return std::none_of(paid.players[0].hand.begin(), paid.players[0].hand.end(),
                                      [num](const Card& c) { return c.m_number == num; }); }), r.fov.end());
    if (r.fov.empty()) { return false; }
    const int card = r.fov.back();
    pitched = false;
    // LiveCanPay also removes sources X has destroyed or tapped on its side of the channel.
    if (LiveCanPay(*r.real, paid, r.fov_cost)) { return true; }
    if (PitchCandidates(paid, { card }).empty()) { return false; }
    pitched = true;
    return true;
}

// Y's Enchanted Evening still on the battlefield (X's turn may have removed its projection): every X permanent is then
// an enchantment and a legal target (SearchFov's note; defect A).
bool EeOut(const GameState& s, const RespCtx& r)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 0
            && std::find(r.ee_proj.begin(), r.ee_proj.end(), p.card.m_number) != r.ee_proj.end())
        { return true; }
    }
    return false;
}

std::string NamesOf(const GameState& s, const std::vector<int>& nums)
{
    std::string names;
    for (int n : nums)
    {
        for (const Permanent& p : s.battlefield)
        { if (p.card.m_number == n) { names += (names.empty() ? "" : ",") + p.card.m_name.str(); break; } }
    }
    return names;
}

std::uint64_t FovSeed(const RespCtx& r, const GameState& s, int window, std::uint64_t salt)
{
    return r.seed ^ (static_cast<std::uint64_t>(s.turn_number) * 0x9E3779B97F4A7C15ull)
         ^ (static_cast<std::uint64_t>(window + 1) << 40) ^ salt;
}

// FORECAST PRICING (duel-fov-audit.md section 7.3; a budget RE-PRICING, inert at unlimited budget). A window is ONE
// decision of Y, so it is priced at Y's own decision budget B (SideConfig::PlayBudgetMs, 100 in the duel): B is split
// evenly over the searched plies the window's forecasts play -- at most `fc_n` candidates (FovCandidateBound) times
// 2 * fov_turns plies -- and each forecast engine searches every decision of its ply with that share, never more than
// its side's model budget (budget_ms, what every other forecast uses) and never less than 1 virtual ms. Every candidate
// is still scored; a larger B buys each forecast more search, up to the model budget; at an unlimited B (budget_ms 0)
// the forecasts run at the model budget, exactly the scorer without the price.
// S11FIX-FCAST item 1 (MTG_DUEL_FOV_MODEL_PRICE, DEFAULT ON; =0 restores the split price below as the A/B control arm).
// USER 2026-12-31: "I don't think cutting the forecast games or turns is a particularly good idea because it misses too
// much." The split price made every window forecast SHORTER in search than every other forecast: at the set11 shape (play
// budget 100, model budget 20, fov_turns 2) a 2-leaf window priced each forecast decision at 12 virtual ms and a 48-leaf
// one at 1-5, so the "hold it for my own turn" branch was scored by a starved copy of the responder while the "use it
// now" branch was scored exactly (s11fix-sb items 2 and C: Burn's copy never found the landfall Searing Blaze or the
// Archdruid kill on its own turn). Now each window forecast decision searches at its side's MODEL budget, exactly what the
// development forecast (PlayForecast) and every other scratch copy use: a window forecast is as good a model of a turn as
// a main-phase forecast. The window's CPU then grows with its leaf count (measured in logs/duel/s11fix-fcast.md); the
// exchange's depth waves (ExchLeafFloorMs below) keep their own admission rule.
static bool FovModelPriceOn()
{
    static const bool on = EnvOn("MTG_DUEL_FOV_MODEL_PRICE", true);   // DEFAULT ON (a completeness fix); =0 = old price
    return on;
}

// idea-mburn item A (duelspeed::FovOwnTurnMs, DuelSpeed.h): the window scorer's y1 at the responder's play budget. DEFAULT
// OFF (it moves window decisions; the parent's A/B decides). The diagnostic MTG_FOV_FC_MS (every forecast decision at a
// fixed price) wins over it: with that set the lever stands down, so a root-cause probe stays one price everywhere.
static bool FovOwnTurnFullOn()
{
    static const bool on = []
    {
        const char* fc = std::getenv("MTG_FOV_FC_MS");   // FovForecastMs' diagnostic: active when > 0
        return EnvOn("MTG_DUEL_WINDOW_OWN_TURN_FULL") && !(fc != nullptr && std::atoi(fc) > 0);
    }();
    return on;
}

int FovForecastMs(const RespCtx& r, int model_ms)
{
    // DIAGNOSTIC (MTG_FOV_FC_MS=<ms>, root-cause probes only): every forecast decision at this many virtual ms.
    static const int s_fc_ms = [] { const char* v = std::getenv("MTG_FOV_FC_MS"); return v != nullptr ? std::atoi(v) : 0; }();
    if (s_fc_ms > 0) { return s_fc_ms; }
    if (FovModelPriceOn()) { return model_ms; }
    const SideConfig& pc = r.price_cfg != nullptr ? *r.price_cfg : *r.y_cfg;   // W3-R3 / D4: the decider's price
    const int b = pc.PlayBudgetMs();
    // W3 review (D4): the DECIDER's unlimited budget when the decision is priced by its settings (r.unlimited is Y's).
    const bool unlimited = r.price_cfg != nullptr ? pc.budget_ms == 0 : r.unlimited;
    if (unlimited || b <= 0 || r.fc_n <= 0) { return model_ms; }
    const int share = std::max(1, b / (r.fc_n * 2 * pc.fov_turns));
    return model_ms > 0 ? std::min(model_ms, share) : share;
}

// W3-R45 / R5: THE EXCHANGE'S DEPTH WAVES (duel-control-response-architecture.md 3.8; a PRICE, inert at unlimited budget).
// A decision's waves 1-2 (its own act and the other side's answer) are always admitted; wave k >= 3 while the leaves up
// to it times kExchLeafFloorMs fit the decider's window share PlayBudgetMs / (2 * fov_turns) (FovForecastMs' formula
// without the leaf divisor). A node beyond the admitted wave scores as "both pass from here" (the horizon policy, never a
// pick). Never read at an unlimited budget (every wave admitted); raising the budget admits more depth monotonically.
// The default (1 virtual ms) is FovForecastMs' own floor: a wave is admitted while every leaf can still be priced at or
// above the minimum a forecast decision already gets. MTG_DUEL_EXCH_LEAF_FLOOR_MS (a numeric setting, not a lever)
// re-prices it; sized from the census (USER question in the R45 report).
constexpr int kExchLeafFloorMs = 1;
int ExchLeafFloorMs()
{
    static const int v = []
    {
        const char* e = std::getenv("MTG_DUEL_EXCH_LEAF_FLOOR_MS");
        return (e != nullptr && *e != '\0') ? std::max(1, std::atoi(e)) : kExchLeafFloorMs;
    }();
    return v;
}

FovScorer ScorerFor(RespCtx& r, bool combat_probe = false)
{
    if (r.x_cfg == nullptr || !r.x_ai || r.y_cfg == nullptr || !r.y_ai || !r.y_st || r.x_given == nullptr)
    { return &FovLeafScore; }
    return [&r, combat_probe](GameState& probe, int resume, bool cast, int det)
    { return FovForecast(r, probe, resume, cast, det, combat_probe); };
}

// The window's tie rule (SideConfig::fov_race_ties; SearchFovTargets' RACE TIES).
bool RaceTies(const RespCtx& r) { return r.y_cfg != nullptr && r.y_cfg->fov_race_ties; }
// s12fix-levers #42: the end-step untap-use tie rule (exch::RootRules::untap_use). Per job through heurarm (a manifest
// "flags" / "duel.b_flags" arm), read on the responder's window thread. DEFAULT OFF until the USER rules (AB-analysis-2 Q4).
bool EndStepUseTieOn()
{
    static const bool env = EnvOn("MTG_DUEL_ENDSTEP_USE_TIE");   // DEFAULT OFF (a USER-owned tie-break)
    return heurarm::Flag(heurarm::DUEL_ENDSTEP_USE_TIE, env);
}
// The window's determinisations per candidate (SideConfig::fov_k; SearchFovTargets' k_dets).
int FovK(const RespCtx& r) { return r.y_cfg != nullptr ? std::max(1, r.y_cfg->fov_k) : 1; }

std::string KeysOf(const FovScore& f)
{
    return std::to_string(f.outcome) + "/" + std::to_string(f.won) + "/" + std::to_string(f.leaf.tier) + "/"
         + std::to_string(f.leaf.clock) + "/" + std::to_string(f.leaf.clock2) + "/" + std::to_string(f.leaf.board) + "/"
         + std::to_string(f.leaf.life);
}

// The window split's state patch (DuelSplit.inc): `post` as a patch over `pre` (JSON text; a "gap" member names what the
// patch cannot carry). `hand_known`: the active side's hand in both is its REAL hand (RespCtx::x_hand_known).
std::string StatePatchText(const GameState& pre, const GameState& post, bool hand_known);
// W3-R45 / R4 (DuelXOp.h): after ONE step of an exchange's real path on the split's scratch of the active side, the
// change to its library since (lib0, hand0) is sent to the active side's process as window_x_op requests and the
// scratch takes the real cards drawn. A no-op unless RespCtx::x_xop is set (in-process it never is). DuelSplit.inc.
bool WindowXLibSync(RespCtx& r, GameState& s, const std::vector<int>& lib0, const std::vector<int>& hand0);

// Y casts the Force: X's targets destroyed in X's real state (dies triggers fire), Y's resources updated.
// WP10d: `answer` = X's counter that the counter step (FovCounterStep) chose: the Force is countered (its costs stand,
// CR 601.2h; nothing is destroyed), X's answer is paid and resolves in X's real state, and its part in Y's state (a
// Remand's return to Y's hand) is queued with Y's other window actions.
void CastFov(GameState& s, RespCtx& r, const FovSearchResult& fr, bool pitched, int window,
             const duelresp::Option* answer = nullptr, int preset_pitch = 0)
{
    const std::vector<int>& targets = fr.cands[static_cast<std::size_t>(fr.best)];
    const int card = r.fov.back();
    const std::string names = NamesOf(s, targets);
    // The Force's card, pitch or mana leaves Y's resources at this window, before any counter's
    // cost and before a later Wave exile. `ApplyResponses` replays this ordered owner operation.
    r.owner_ops.push_back(FovCostOp(r, card, pitched, preset_pitch));
    r.owner_ops_at.push_back(r.wave_ex.size());
    if (answer == nullptr)
    {
        ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Destroy, targets);
        if (r.x_ops != nullptr) { r.x_ops->push_back(RespCtx::XOp{ 0, 0, targets }); }   // the split replays it
    }
    else
    {
        // The split: X's answer is applied on the scratch (its real hand fetched, RespCtx::x_hand) and crosses as a
        // state patch, replayed in order with the other ops on X's real state.
        std::optional<GameState> pre;
        if (r.x_ops != nullptr) { pre.emplace(s); }
        // W3-R45 / R4: the answer's library operations (a Dismiss draw) go to the active side's real state in the split.
        const std::vector<int> lib0 = r.x_xop ? xop::LibNums(s) : std::vector<int>();
        const std::vector<int> hand0 = r.x_xop ? xop::HandNums(s) : std::vector<int>();
        // W3-R45 / R5 (D2): a card-numbered answer's card is the driver's move -- cast (hand -> casting) before its
        // costs, and to its zone when it has resolved (this step never lets the answer be answered: R5-FOV, below).
        if (answer->card_number != 0) { (void)exch::CastToStack(s, 0, answer->card_number); }
        (void)exch::NoteExchangeCast(s, *answer);   // S1 (duel-stage2-dragonstorm.md): the answer spell counts for storm
        if (answer->pay_active) { answer->pay_active(s); }
        if (answer->resolve) { answer->resolve(s); }
        if (answer->card_number != 0)
        { (void)exch::LeaveCasting(s, 0, answer->card_number, exch::LeaveDest(answer->leave, exch::kGraveyard)); }
        (void)SbaKillDeadCreatures(s, "a duel response");
        // Mirrored on the real state already: the patch below must not name the library (it carries no library).
        if (r.x_xop && WindowXLibSync(r, s, lib0, hand0) && pre) { xop::ExemptMirrored(*pre, s); }
        if (answer->pay) { r.owner_ops.push_back(OwnerPayOf(answer->pay)); r.owner_ops_at.push_back(r.wave_ex.size()); }
        // Its effect in Y's state on resolution (a Remand's return of the Force, which has no card_number here).
        if (answer->resolve_own)
        { r.owner_ops.push_back(OwnerPayOf(answer->resolve_own)); r.owner_ops_at.push_back(r.wave_ex.size()); }
        if (r.x_ops != nullptr) { r.x_ops->push_back(RespCtx::XOp{ 0, 0, {}, StatePatchText(*pre, s, r.x_hand_known) }); }
        if (r.log) { r.lines.push_back("force of vigor on " + names + " countered by " + answer->label); }
    }
    r.fov.pop_back();
    r.fov_cast.push_back(RespCtx::Fov{ card, pitched, window });
    if (r.log)
    {
        r.lines.push_back("force of vigor on " + names + " at " + kFovWindowName[window]
                          + (pitched ? " (pitched)" : " (mana)") + " [cands=" + std::to_string(fr.cands.size())
                          + " scored=" + std::to_string(fr.scored) + " leaf " + std::to_string(fr.pass_score.leaf.tier)
                          + "/" + std::to_string(fr.pass_score.leaf.clock) + "->"
                          + std::to_string(fr.best_score.leaf.tier) + "/" + std::to_string(fr.best_score.leaf.clock)
                          + " keys " + KeysOf(fr.pass_score) + "->" + KeysOf(fr.best_score) + "]");
    }
}

struct FovCpuMark
{
    long long all = 0, x = 0, y = 0, pitch = 0;
    explicit FovCpuMark(const RespCtx& r) : all(r.fov_cpu_us), x(r.fov_cpu_x_us), y(r.fov_cpu_y_us), pitch(r.fov_cpu_pitch_us) {}
};

// duel-speed5: MTG_DUEL_WINDOW_POOL (DEFAULT OFF; DuelSpeed.h "THE PER-WINDOW PRICED POOL"). RAII at a window's start (next
// to its FovCpuMark): arms r.win_pool at MTG_DUEL_WINDOW_POOL_MULT window budgets (the responder's PlayBudgetMs) of priced
// work, unless a pool is already armed (a window nested in another shares the outer one). Unarmed when the switch is off or
// the responder's budget is unlimited (inert there). With MTG_DUEL_DCOST: one "[duel-win]" line per armed window (LOG ONLY).
struct WinPoolScope
{
    RespCtx* r = nullptr;
    long long cpu0 = 0, leaves0 = 0, cut0 = 0;
    const char* site = "";
    WinPoolScope(RespCtx& rc, const char* s)
    {
        if (!duelspeed::WinPoolOn() || rc.win_pool.Armed() || rc.y_cfg == nullptr || rc.unlimited) { return; }
        const int b = rc.y_cfg->PlayBudgetMs();
        if (b <= 0) { return; }
        rc.win_pool = duelspeed::VotePool::Make(true, SearchBudget::FromVirtualMs(b).Limit(), 1, duelspeed::WinPoolMult(),
                                                duelspeed::VotePoolFloorPct(), duelspeed::VotePoolRefNs(), /*fixed=*/false);
        if (!rc.win_pool.Armed()) { return; }
        r = &rc; site = s;
        cpu0 = rc.fov_cpu_us; leaves0 = duelcost::t_win_leaves; cut0 = duelcost::t_win_cut;
        ++duelcost::t_win_pools;
        duelcost::t_win_pool_ns += rc.win_pool.total;
    }
    ~WinPoolScope()
    {
        if (r == nullptr) { return; }
        duelcost::t_win_spent_ns += r->win_pool.spent;
        if (duelcost::TraceOn())
        {
            std::fprintf(stderr, "[duel-win] job=%s gi=%d round=%d site=%s pool_ms=%lld spent_ms=%lld leaves=%lld cut=%lld "
                         "cpu_ms=%lld\n", r->job, r->gi, r->round, site, r->win_pool.total / 1000000,
                         r->win_pool.spent / 1000000, duelcost::t_win_leaves - leaves0, duelcost::t_win_cut - cut0,
                         (r->fov_cpu_us - cpu0) / 1000);
        }
        r->win_pool = duelspeed::VotePool{};
    }
    WinPoolScope(const WinPoolScope&) = delete;
    WinPoolScope& operator=(const WinPoolScope&) = delete;
};

// The ACTIVE side (X) is a human side: its answer to the engine's response is ASKED (USER Q5, 2026-12-11: "It should look
// at what it thinks the best play is, but then adjust to what I actually do."), and its hand is never read.
HumanSide* HumanActive(const RespCtx* r) { return (r != nullptr && r->x_cfg != nullptr) ? r->x_cfg->human : nullptr; }

static GameState NcModelOf(const GameState& g, int p, std::uint64_t seed);

// W3-MODAL (R8; DuelModal.inc): the real opponent decides Fact or Fiction's separation (Intuition / Gifts' pick).
bool ModalListHasOppChoice(const std::vector<Card>& mainboard);
void ModalInstallSeparator(RespCtx* r, const GameState* x_real, bool remote);
void ModalUninstallSeparator();

// X's OWN answer decision under X's nc (SideConfig::nc of X): the scorer's copy of Y (RespCtx::y_st) is Y's hidden zones
// sampled, so X's answer never reads Y's hand. Restores the real copy on scope exit. Off => untouched.
struct XBlindY
{
    RespCtx& r;
    std::shared_ptr<const GameState> saved;
    // W3-R9: `force` = sample even with X's nc off (an engine X deciding against a HUMAN responder: USER Q5).
    XBlindY(RespCtx& rr, std::uint64_t seed, bool force = false) : r(rr), saved(rr.y_st)
    {
        if ((force || (r.x_cfg != nullptr && r.x_cfg->nc)) && r.y_st)
        { r.y_st = std::make_shared<const GameState>(NcModelOf(*r.y_st, 0, seed ^ 0x4E43594Dull)); }
    }
    ~XBlindY() { r.y_st = saved; }
    XBlindY(const XBlindY&) = delete;
    XBlindY& operator=(const XBlindY&) = delete;
};

// The human active side answers the engine's response `what` with one of the answers labelled `labels` (0 = no
// answer). Asked on X's thread. W3-R3: by label, so the exchange's flattened choices (the tax "pay {N}", the Chain
// Lightning copy-backs) are offered at their old positions -- the same duel_answer prompt as before.
int AskActiveAnswerLabels(HumanSide& human, const GameState& s, duelhook::Window w, const std::string& what,
                          const std::vector<std::string>& labels)
{
    HumanAsk a;
    a.type = "duel_answer";
    (void)s;   // X's own state: the frame shows it as the human's own (no `active`)
    a.prompt = std::string("The opponent responds at ") + duelhook::WindowName(w) + ": " + what + ". Your answer?";
    a.extra_json = std::string("\"window\": \"") + duelhook::WindowName(w) + "\"";
    a.options.push_back(HumanOption{ "No answer", {} });
    for (const std::string& l : labels) { a.options.push_back(HumanOption{ l, {} }); }
    return std::clamp(human.Ask(a), 0, static_cast<int>(labels.size()));
}
int AskActiveAnswer(HumanSide& human, const GameState& s, duelhook::Window w, const std::string& what,
                    const std::vector<duelresp::Option>& answers)
{
    std::vector<std::string> labels;
    for (const duelresp::Option& o : answers) { labels.push_back(o.label); }
    return AskActiveAnswerLabels(human, s, w, what, labels);
}

// W3-R3 / D4: the decider's price for the scope of one decision (RespCtx::price_cfg), only when `on`.
struct ScopedPriceCfg
{
    RespCtx& r;
    const SideConfig* saved;
    ScopedPriceCfg(RespCtx& rr, const SideConfig* c, bool on) : r(rr), saved(rr.price_cfg) { if (on) { r.price_cfg = c; } }
    ~ScopedPriceCfg() { r.price_cfg = saved; }
    ScopedPriceCfg(const ScopedPriceCfg&) = delete;
    ScopedPriceCfg& operator=(const ScopedPriceCfg&) = delete;
};

// W3-R3 / R3b: THE FORCE OF VIGOR COUNTER STEP AS AN EXCHANGE (DuelExchange.h; duel-control-response-architecture.md
// 3.9): Y's menu is the chosen Force (its resolution destroys the chosen targets), X acts on top of it with its answers.
// The leaf is the step's own continuation and scorer, the Y-side ops are the answers' `pay` closures, and the creature
// SBA runs only after an answer (the one-level step never ran it after the Force's destroy alone).
std::vector<RespCtx::OwnerPay> OwnerOpsOf(RespCtx& r, const std::vector<exch::YOp>& yops);   // below
struct FovSpace final : exch::Space
{
    const std::vector<duelresp::Option>* menu = nullptr;   // [the Force]
    const std::vector<duelresp::Option>* ans = nullptr;    // X's answers on top of it
    const std::function<int(GameState& probe, int det)>* cont = nullptr;
    const FovScorer* scorer = nullptr;
    RespCtx* r = nullptr;
    std::uint64_t seed = 0;
    int k = 1;
    void Menu(const GameState& x, const GameState* y, const exch::Node& n, std::vector<exch::OptPtr>& out) override
    {
        (void)x;
        (void)y;
        if (n.holder == 1 && n.acts == 0) { for (const duelresp::Option& o : *menu) { out.push_back(exch::Ref(o)); } return; }
        if (n.holder == 0 && n.acts == 1 && ans != nullptr) { for (const duelresp::Option& o : *ans) { out.push_back(exch::Ref(o)); } }
    }
    void Sba(GameState& x, GameState* y, const exch::Node& n) override
    {
        (void)y;
        if (n.acts_x > 0) { (void)SbaKillDeadCreatures(x, "a duel response"); }
    }
    FovScore Leaf(const GameState& x, const GameState* y, const exch::Node& n) override
    {
        (void)y;
        FovScore sum;
        const int me = x.active_player_index;
        for (int d = 0; d < k; ++d)
        {
            GameState probe = x;
            int resume = 0;
            {
                RevealLogPause pause;   // the probes' reveals are not the real game's
                resume = (*cont)(probe, d);
            }
            Determinise(probe, me, FovDetSeed(seed, d));
            // W3-R45 / R5: every Y-side op kind (an answer's resolve_own -- the legacy Remand return -- now sits there).
            r->probe_owner_ops = OwnerOpsOf(*r, n.yops);
            const FovScore f = (*scorer)(probe, resume, /*cast=*/n.root_act >= 0, d);
            r->probe_owner_ops.clear();
            if (d == 0) { sum = f; }
            else { sum.Add(f); }
        }
        return sum;
    }
};

// WP10d (R2-15): THE ACTIVE SIDE ANSWERS Y'S FORCE OF VIGOR (a counterspell: Remand, Counterspell, Drown in the Loch,
// Sink into Stupor's spell mode, a Hexcatcher / Wanderer tax counter Y cannot pay). The Force windows choose the
// Force's targets with no counter in view; once one is chosen, and only when X has an answer to it (X's duel provider,
// DuelCounterMenu; with none this returns at once and the window is exactly as before), an exchange (cap 2, R5-FOV) decides the
// exchange: Y's candidates are pass and the chosen Force, X answers the Force with each of its counters or passes,
// X's answer minimises Y's score and Y takes the Force only if its answered score beats pass (ties keep pass). A
// sequential decomposition (the targets first, then the exchange), stated; every leaf is scored with the window's
// own continuation `cont` and scorer. Returns the answer X takes (0 = none) and Y's choice (`cast` false = Y passes).
struct FovCounterResult
{
    bool asked = false;                    // X had an answer: the exchange was searched
    bool cast = true;                      // Y still casts the Force
    int x = 0;                             // X's answer (1-based in `answers`), 0 = none
    std::vector<duelresp::Option> answers;
};
FovCounterResult FovCounterStep(GameState& s, RespCtx& r, const FovSearchResult& fr, bool pitched,
                                duelhook::Window as_window, std::uint64_t seed,
                                const std::function<int(GameState& probe, int det)>& cont, const FovScorer& scorer)
{
    FovCounterResult out;
    if (r.x_menu == nullptr || r.owner == nullptr || r.fov.empty() || fr.best <= 0) { return out; }
    const int card = r.fov.back();
    const CardDefinition* fd = nullptr;
    for (const Card& c : r.owner->players[0].hand)
    { if (c.m_number == card) { fd = CardDatabase::Instance().LookupCached(c); break; } }
    if (fd == nullptr) { return out; }
    duelresp::Option fo;
    fo.label = fd->card.m_name.str();
    fo.spell_def = fd;
    fo.spell_number = card;
    duelresp::CounterCtx cc;
    cc.window = as_window;
    cc.active = &s;
    cc.answering = &fo;
    GameState paid = PaidOwnerState(r);
    cc.responder = &paid;
    // Y's mana left after the Force: the Force's own mana (unless pitched) plus n more, from Y's sources still untapped.
    cc.payer_can_pay = [&r, &paid, pitched](int n)
    {
        if (r.real == nullptr) { return false; }
        ManaCost c;
        if (!pitched) { c = r.fov_cost; }
        c.generic += n;
        return LiveCanPay(*r.real, paid, c);
    };
    // NC, the RESPONDER's side (SideConfig::nc of Y), and always against a HUMAN active side: Y's cast-or-hold choice is
    // searched on Y's MODEL of X (NcModelOf: X's hidden zones sampled, pins cleared) with the answers that model holds,
    // so whether X really has an answer never reaches Y's choice; X's real answer is X's own decision afterwards (a
    // search under X's nc, or the human's pick). Off: the joint search on X's real answers, unchanged.
    HumanSide* const human_x = HumanActive(&r);
    const bool y_blind = (r.y_cfg != nullptr && r.y_cfg->nc) || human_x != nullptr;
    // X's REAL answers (X's real hand). In-process they are built here, as always; in the split (RespCtx::x_hand) the
    // real hand reaches the scratch only once Y's choice is fixed (nc on), so they are built then.
    bool have_answers = false;
    auto real_answers = [&]
    {
        if (have_answers) { return; }
        have_answers = true;
        if (r.x_hand) { r.x_hand(s); }
        r.x_menu->DuelCounterMenu(cc, out.answers);
        duelresp::DropLockedCasts(s, 0, out.answers);   // P11: a cast-locked active side has no spell answer
    };
    if (!y_blind || !r.x_hand) { real_answers(); }
    GameState xd;
    std::vector<duelresp::Option> model;
    if (y_blind)
    {
        xd = NcModelOf(s, s.active_player_index, seed ^ 0x4E43464Full);
        duelresp::CounterCtx mc = cc;
        mc.active = &xd;
        r.x_menu->DuelCounterMenu(mc, model);
        duelresp::DropLockedCasts(xd, 0, model);   // P11 (the lock is public: the model's state carries it)
    }
    // (The split, nc on: with no answer in Y's model Y casts the Force, so the real hand may be fetched here.)
    if (y_blind && model.empty()) { real_answers(); }
    if ((y_blind ? model : out.answers).empty() && out.answers.empty()) { return out; }
    const std::vector<int> targets = fr.cands[static_cast<std::size_t>(fr.best)];
    // W3-R3 / R3b: THE EXCHANGE rooted at the Force (FovSpace above), at cap 2. `x_only` = X's decision on the Force Y
    // fixed (rooted at X's node: holder X, after Y's Force and Y's pass).
    // W3-R45 / R5-FOV (a NAMED DEFERRAL): this step stays at cap 2 after the uncap. CastFov applies ONE answer to the
    // real state (no Y re-answer, no stacking), so an uncapped search here would choose lines the application cannot
    // play. Lifting it needs CastFov to follow the exchange's principal line, as GenericWindowY's real path does.
    duelresp::Option force = fo;
    force.resolve = [targets](GameState& g) { ctrlinject::ApplyOwnerOp(g, ctrlinject::OwnerOp::Destroy, targets); };
    const std::vector<duelresp::Option> force_menu{ force };
    FovSpace fsp;
    fsp.menu = &force_menu;
    fsp.cont = &cont;
    fsp.scorer = &scorer;
    fsp.r = &r;
    fsp.seed = seed ^ 0xC0FFEE10Dull;
    fsp.k = FovK(r);
    exch::Exchange ex(fsp, exch::Limits::Cap2());
    std::string x_keys;   // s9fix-cycgap item 3 (LOG ONLY): stage 2's real keys, written by the x_only exchange
    auto exchange = [&](const GameState& base, const std::vector<duelresp::Option>& ans, bool x_only)
    {
        fsp.ans = &ans;
        RespSearchResult rr_out;
        if (!x_only)
        {
            r.fc_n = ex.CountLeaves(base, nullptr, exch::RootNode());   // 2 + |ans|, as before
            exch::RootRules rr;
            rr.race_ties = RaceTies(r);
            const exch::Result er = ex.Search(base, nullptr, exch::RootNode(), rr);
            duelcensus::OnExchange(static_cast<int>(as_window), er.max_level, er.scored, er.transposed);
            rr_out.y = er.best;
            rr_out.x = (er.best > 0 && !er.pv[static_cast<std::size_t>(er.best)].empty()) ? er.pv[static_cast<std::size_t>(er.best)].front() : 0;
            rr_out.scored = er.scored;
            rr_out.demoted = er.demoted;
            rr_out.best_score = er.best_score;
            rr_out.pass_score = er.pass_score;
            return rr_out;
        }
        GameState xs = base;
        exch::Node xn = exch::RootNode();
        {
            RevealLogPause pause;
            exch::Cand c;
            c.act = 0;   // Y casts the Force; Y's pass is forced (no stacking at cap 2)
            ex.Apply(xs, nullptr, xn, c);
            ex.Forward(xs, nullptr, xn);
        }
        // W3-R45 / R5: the cap-2 identity leftovers are deleted (the dummy pass row run K times first, and "X's answer
        // only when it beats that row's worst score"): X's decision is the exchange's own, its leaves are its own.
        r.fc_n = ex.CountLeaves(xs, nullptr, xn);
        const ScopedPriceCfg price(r, r.x_cfg, ex.limits().price_by_decider);   // D4: off at cap 2
        const exch::Result er = ex.Search(xs, nullptr, xn);
        // X's node: [pass, answers...] -- the old answer numbering.
        rr_out.y = 1;
        rr_out.x = er.best;
        rr_out.scored = er.scored;
        // s9fix-cycgap item 3 (LOG ONLY, set9 S9__Cyclone__EE__02 seq 79-83): X's real decision's keys, every candidate
        // (exch::Result::vals: Y's side, as every key on this line), so a declined answer shows its score beside the pass.
        if (r.log)
        {
            x_keys = " x-vals";
            for (std::size_t i = 0; i < er.vals.size(); ++i)
            {
                x_keys += std::string(i == 0 ? " " : " | ")
                        + (i == 0 ? std::string("pass") : (i - 1 < ans.size() ? ans[i - 1].label : "#" + std::to_string(i)))
                        + "=" + KeysOf(er.vals[i]);
            }
        }
        duelcensus::OnExchange(static_cast<int>(as_window), er.max_level, er.scored, er.transposed);
        return rr_out;
    };
    RespSearchResult res;
    if (!y_blind) { res = exchange(s, out.answers, false); }
    else
    {
        // Stage 1: Y's choice on its model of X (the model's answer is Y's belief, discarded). With no answer in the
        // model, Y casts the Force (the step does not run, as when X has no answer).
        if (!model.empty()) { res = exchange(xd, model, false); }
        else { res.y = 1; }
        res.x = 0;
        real_answers();   // Y's choice is fixed: X's real hand may be read now (the split fetches it here)
        // Stage 2: X's real answer to the Force Y fixed.
        if (res.y == 1 && !out.answers.empty())
        {
            if (human_x != nullptr) { res.x = AskActiveAnswer(*human_x, s, as_window, fo.label, out.answers); }
            else
            {
                const XBlindY blind(r, seed);
                const RespSearchResult ax = exchange(s, out.answers, true);
                res.x = ax.x;
                res.scored += ax.scored;
            }
        }
    }
    out.asked = !out.answers.empty() || !model.empty();
    const int n_x = static_cast<int>(out.answers.size());
    out.cast = res.y == 1;
    out.x = res.x;
    if (r.log)
    {
        r.lines.push_back(std::string("force of vigor counter step: ")
                          + (res.y == 0 ? std::string("pass (the Force is held)")
                                        : (res.x == 0 ? std::string("cast, not answered")
                                                      : "cast, answered by " + out.answers[static_cast<std::size_t>(res.x - 1)].label))
                          + " [answers=" + std::to_string(n_x) + " leaves=" + std::to_string(res.scored) + " keys "
                          + KeysOf(res.pass_score) + "->" + KeysOf(res.best_score) + x_keys + "]");
    }
    return out;
}

// MTG_DUEL_FOV_VIAL0_MAJORITY (DEFAULT OFF; DuelChannel.h FovMajorityGate): a PITCHED Force at a 0-counter Aether
// Vial is cast only when it is at least as good as pass in most of the window's determinisations. The predicate reads
// the window's real state `s` (the Vial's counters before the Force), captured by reference for the scope's lifetime.
bool FovVial0GateOn(bool pitched) { return pitched && DuelFovVial0MajorityOn(); }
std::function<bool(const std::vector<int>&)> FovVial0Needs(const GameState& s)
{
    return [&s](const std::vector<int>& t) { return FovTargetsHoldZeroCounterVial(s, t); };
}

void NoteFovWindow(RespCtx& r, const FovSearchResult& fr, int window, const FovCpuMark& m)
{
    ++r.fov_windows;
    r.fov_scored += fr.scored;
    AgreeNote(r, std::string("fov ") + kFovWindowName[window], fr.best_score, fr.best == 0 ? "pass" : "cast");
    if (r.log)
    {
        r.lines.push_back(std::string("force of vigor window cost at ") + kFovWindowName[window] + ": scored="
                          + std::to_string(fr.scored) + " folded=" + std::to_string(fr.folded) + " fc_ms="
                          + std::to_string(FovForecastMs(r, r.y_cfg != nullptr ? r.y_cfg->budget_ms : 0)) + " best=" + std::to_string(fr.best) + " cpu_ms="
                          + std::to_string((r.fov_cpu_us - m.all) / 1000) + " x=" + std::to_string((r.fov_cpu_x_us - m.x) / 1000)
                          + " y=" + std::to_string((r.fov_cpu_y_us - m.y) / 1000) + " pitch="
                          + std::to_string((r.fov_cpu_pitch_us - m.pitch) / 1000));
    }
    if (r.log && fr.best == 0)
    {
        r.lines.push_back(std::string("force of vigor window at ") + kFovWindowName[window] + ": pass [cands="
                          + std::to_string(fr.cands.size()) + " scored=" + std::to_string(fr.scored) + "]");
    }
    if (r.log && fr.majority_dropped != 0)
    {
        // MTG_DUEL_FOV_VIAL0_MAJORITY: pitched casts at a 0-counter Aether Vial below pass in most determinisations.
        r.lines.push_back(std::string("force of vigor vial0 majority at ") + kFovWindowName[window] + ": "
                          + std::to_string(fr.majority_dropped) + " pitched cast(s) at a 0-counter Vial not eligible");
    }
    if (r.log && fr.demoted != 0)
    {
        // RACE TIES kept pass: the full order's best cast was equal to pass on the race keys.
        r.lines.push_back(std::string("force of vigor race tie at ") + kFovWindowName[window] + ": pass kept over "
                          + std::to_string(fr.cands[static_cast<std::size_t>(fr.demoted)].size()) + "-target cast [keys "
                          + KeysOf(fr.pass_score) + " vs cast below the race keys]");
    }
}

// ---- HUMAN DEFENDER (DuelHuman.h; duel-references.md stage 1c) ----------------------------------------------------
// Each helper builds the human's menu from the same candidates the search would consider, "pass" first, and asks.
// Called on the ACTIVE side's thread with its real state `s`; the human side's own state is idle.
HumanSide* HumanResponder(const RespCtx* r) { return (r != nullptr && r->y_cfg != nullptr) ? r->y_cfg->human : nullptr; }

std::string PermLabel(const GameState& s, const Permanent& p)
{
    std::string l = p.card.m_name.str();
    if (p.card.IsCreature()) { l += " " + std::to_string(CombatPowerOf(p, s)) + "/" + std::to_string(LethalToughness(p, s)); }
    return l;
}
// The card number a frame names: a projection's OWNER number (the human's own card, or the opponent's own number).
int FrameNumber(int n) { return IsProjection(n) ? OwnerNumber(n) : n; }
// What the attacker `p` attacks in the attacker's state `s` (duel Claude-play sweep 2, MBurn flag 2): the planeswalker the
// combat suffix sends it at (dmgrx::AttackPwTarget), else the defending player. `walker` receives the walker's card
// number as a frame names it (0 = the player).
std::string AttackedLabel(const GameState& s, const Permanent& p, int* walker = nullptr)
{
    const int w = dmgrx::AttackPwTarget(s, p.card.m_number);
    if (walker != nullptr) { *walker = w != 0 ? FrameNumber(w) : 0; }
    if (w != 0)
    {
        for (const Permanent& q : s.battlefield)
        {
            if (q.card.m_number != w) { continue; }
            return q.card.m_name.str() + " (loyalty " + std::to_string(q.loyalty) + ")";
        }
    }
    return "the player";
}

// Force of Vigor targets, chosen by the human: up to two, "don't cast" first. Empty = pass.
std::vector<int> HumanFovTargets(HumanSide& h, const GameState& s, const std::vector<std::vector<int>>& classes,
                                 int window, bool pitched)
{
    std::vector<int> all;
    for (const std::vector<int>& c : classes)
    { for (int n : c) { if (std::find(all.begin(), all.end(), n) == all.end()) { all.push_back(n); } } }
    auto label_of = [&](int n)
    {
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == n) { return PermLabel(s, p); } }
        return std::to_string(n);
    };
    const std::string how = pitched ? "exiling a green card from your hand" : "paying its mana cost";
    HumanAsk a;
    a.type = "duel_fov";
    a.active = &s;
    a.prompt = std::string("Force of Vigor at ") + kFovWindowName[window] + " (" + how + ")? Pick a first target.";
    a.extra_json = std::string("\"window\": \"") + kFovWindowName[window] + "\", \"pitched\": " + (pitched ? "true" : "false");
    a.options.push_back(HumanOption{ "Don't cast Force of Vigor", {} });
    for (int n : all) { a.options.push_back(HumanOption{ "Destroy " + label_of(n), { FrameNumber(n) } }); }
    const int first = h.Ask(a);
    if (first <= 0) { return {}; }
    std::vector<int> picked{ all[static_cast<std::size_t>(first - 1)] };
    HumanAsk b;
    b.type = "duel_fov_second";
    b.active = &s;
    b.prompt = "Force of Vigor: a second target?";
    b.extra_json = a.extra_json;
    b.options.push_back(HumanOption{ "Only " + label_of(picked[0]), {} });
    std::vector<int> rest;
    for (int n : all) { if (n != picked[0]) { rest.push_back(n); } }
    for (int n : rest) { b.options.push_back(HumanOption{ "Also destroy " + label_of(n), { FrameNumber(n) } }); }
    if (!rest.empty())
    {
        const int second = h.Ask(b);
        if (second > 0) { picked.push_back(rest[static_cast<std::size_t>(second - 1)]); }
    }
    return picked;
}

// Cast the human's Force of Vigor (the search's CastFov, on a one-candidate result).
// THE PITCH IS CHOSEN AT THE CAST (sweep 2, EE N3): a pitched Force's green card is part of its cost (CR 601.2h), so the
// human picks it here, right after the targets, from Y's hand as it stands at this window (PaidOwnerState: every earlier
// cost of the turn replayed, the Forces being cast excluded). The pick rides in the Force's cost operation (FovCostOp's
// preset), which ApplyResponses replays on Y's thread in both routes; it used to be asked there, after X's half ended.
void CastHumanFov(HumanSide& h, GameState& s, RespCtx& r, const std::vector<int>& targets, bool pitched, int window)
{
    FovSearchResult fr;
    fr.cands = { {}, targets };
    fr.best = 1;
    ++r.fov_windows;
    int preset = 0;
    if (pitched && !r.fov.empty())
    {
        const GameState paid = PaidOwnerState(r);
        std::vector<int> casting{ r.fov.back() };
        for (const RespCtx::Fov& f : r.fov_cast) { casting.push_back(f.card); }
        const std::vector<int> cands = PitchCandidates(paid, casting);
        if (cands.size() == 1) { preset = cands[0]; }
        else if (cands.size() > 1)
        {
            HumanAsk a;
            a.type = "duel_fov_pitch";
            a.active = &s;
            a.prompt = "Force of Vigor: exile which green card from your hand?";
            for (int n : cands)
            {
                std::string nm = std::to_string(n);
                for (const Card& c : paid.players[0].hand) { if (c.m_number == n) { nm = c.m_name.str(); break; } }
                a.options.push_back(HumanOption{ "Exile " + nm, { n } });
            }
            preset = cands[static_cast<std::size_t>(std::clamp(h.Ask(a), 0, static_cast<int>(cands.size()) - 1))];
        }
    }
    CastFov(s, r, fr, pitched, window, nullptr, preset);
}

// The human's Parallax Wave exiles at the attacker's declare-attackers step: one attacker per fade counter, "done"
// first. Card numbers of the attackers (in the active state).
// THE FRAME'S BOARD (sweep 2, EE N4; display only): the window runs at declare attackers before the attackers are tapped
// (CR 508.1f taps them as they are declared), and the picks are applied together after the last one, so every frame
// showed the attackers untapped and the Wave with its counters before the first pick. Each frame is drawn off a copy
// with the non-vigilant attackers tapped and the picks so far paid from `live` (the responder's Waves and counters, in
// the order the application below spends them). The picks are made against `s` itself.
std::vector<int> HumanWaveExiles(HumanSide& h, const GameState& s, const std::vector<int>& atk_idx, int wave_left,
                                 const std::vector<std::pair<int, int>>& live)
{
    std::vector<int> exile;
    GameState view = s;
    for (int i : atk_idx)
    {
        Permanent& p = view.battlefield[static_cast<std::size_t>(i)];
        if (!p.HasKeyword(Keyword::Vigilance)) { p.tapped = true; }
    }
    auto shown_left = [&](int wnum, int cnt)
    {
        // The counters of Wave `wnum` once exile.size() picks are paid in `live`'s order.
        int k = static_cast<int>(exile.size());
        for (const auto& [w, c] : live)
        {
            const int paid = std::min(k, c);
            if (w == wnum) { return cnt - paid; }
            k -= paid;
        }
        return cnt;
    };
    while (static_cast<int>(exile.size()) < wave_left)
    {
        for (const auto& [wnum, cnt] : live)
        {
            for (Permanent& p : view.battlefield)
            {
                if (p.card.m_number == kProjBase + wnum && p.controller_index != view.active_player_index)
                { p.fade_counters = shown_left(wnum, cnt); break; }
            }
        }
        HumanAsk a;
        a.type = "duel_wave";
        a.active = &view;
        a.prompt = "Parallax Wave: exile an attacker? (" + std::to_string(wave_left - static_cast<int>(exile.size()))
                 + " fade counter(s) left)";
        a.options.push_back(HumanOption{ exile.empty() ? "Don't use Parallax Wave" : "Done", {} });
        std::vector<int> cand;
        for (int i : atk_idx)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
            if (std::find(exile.begin(), exile.end(), p.card.m_number) != exile.end() || !WaveTargetable(p, s)) { continue; }
            cand.push_back(p.card.m_number);
            a.options.push_back(HumanOption{ "Exile " + PermLabel(s, p), { p.card.m_number } });
        }
        if (cand.empty()) { break; }
        a.extra_json = "\"counters_left\": " + std::to_string(wave_left - static_cast<int>(exile.size()));
        const int k = h.Ask(a);
        if (k <= 0) { break; }
        exile.push_back(cand[static_cast<std::size_t>(k - 1)]);
    }
    return exile;
}

// The human's block declaration: one frame per potential blocker (its legal attackers, "no block" first). A menace
// attacker left with one blocker, or a "can't be blocked by more than one" attacker with several, is corrected to a
// legal declaration (CR 509.1c) and the correction is said on stderr.
ctrlblock::Plan HumanBlocks(HumanSide& h, const GameState& s, const std::vector<int>& atk_idx)
{
    ctrlblock::Plan plan{ std::vector<std::vector<int>>(atk_idx.size()) };
    const int defender = 1 - s.active_player_index;
    std::string atk_json = "\"attackers\": [";
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        int walker = 0;
        const std::string at = AttackedLabel(s, a, &walker);
        // "attacking": what this attacker attacks -- "the player" or a planeswalker's label -- and "attacking_walker" its
        // card number (0 = the player): chumping is right only for some of them (sweep 2, MBurn flag 2).
        atk_json += std::string(k ? ", " : "") + "{ \"num\": " + std::to_string(a.card.m_number) + ", \"label\": \""
                  + PermLabel(s, a) + "\", \"menace\": " + (ctrlblock::HasMenace(a, s) ? "true" : "false")
                  + ", \"attacking\": \"" + at + "\", \"attacking_walker\": " + std::to_string(walker) + " }";
    }
    atk_json += "]";
    for (const Permanent& b : s.battlefield)
    {
        if (!ctrlblock::IsPotentialBlocker(b, defender)) { continue; }
        HumanAsk q;
        q.type = "duel_block";
        q.active = &s;
        q.prompt = "Block with " + PermLabel(s, b) + "?";
        // Gorgons (Sisters of Stone Death): a creature FORCED to block an attacking Sisters this turn (must_block_source,
        // CR 509.1c) and able to: only "Block <Sisters>" (or a lure attacker it can block -- one requirement either way)
        // is offered, and the prompt says why. A menace / max-one Sisters keeps the full menu (the repair below fixes it).
        const int fk = ctrlblock::ForcedAttackerOf(s, atk_idx, b);
        const bool forced = fk >= 0
            && ctrlblock::CanBlock(s, b, s.battlefield[static_cast<std::size_t>(atk_idx[static_cast<std::size_t>(fk)])])
            && !ctrlblock::HasMenace(s.battlefield[static_cast<std::size_t>(atk_idx[static_cast<std::size_t>(fk)])], s)
            && !ctrlblock::MaxOneBlocker(s, s.battlefield[static_cast<std::size_t>(atk_idx[static_cast<std::size_t>(fk)])]);
        if (forced) { q.prompt += " (it must block " + PermLabel(s, s.battlefield[static_cast<std::size_t>(atk_idx[static_cast<std::size_t>(fk)])]) + " this turn if able)"; }
        else { q.options.push_back(HumanOption{ "No block", {} }); }
        std::vector<std::size_t> ks;
        for (std::size_t k = 0; k < atk_idx.size(); ++k)
        {
            const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
            if (!ctrlblock::CanBlock(s, b, a)) { continue; }
            if (forced && static_cast<int>(k) != fk && !ctrlblock::HasLure(s, a)) { continue; }
            ks.push_back(k);
            q.options.push_back(HumanOption{ "Block " + PermLabel(s, a) + " (attacking " + AttackedLabel(s, a) + ")",
                                             { a.card.m_number } });
        }
        if (ks.empty()) { continue; }
        q.extra_json = "\"blocker\": " + std::to_string(FrameNumber(b.card.m_number)) + ", " + atk_json;
        const int pick = h.Ask(q);
        if (forced)   // no "No block" entry: option i is ks[i] (the default 0 = its Sisters or the first lure attacker)
        { plan.by_atk[ks[static_cast<std::size_t>(std::clamp(pick, 0, static_cast<int>(ks.size()) - 1))]].push_back(b.card.m_number); }
        else if (pick > 0) { plan.by_atk[ks[static_cast<std::size_t>(pick - 1)]].push_back(b.card.m_number); }
    }
    if (!ctrlblock::LegalDeclaration(s, atk_idx, plan))
    {
        for (std::size_t k = 0; k < atk_idx.size(); ++k)
        {
            const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
            std::vector<int>& row = plan.by_atk[k];
            if (ctrlblock::HasMenace(a, s) && row.size() == 1)
            {
                std::fprintf(stderr, "[duel-human] %s has menace: its single blocker is removed\n", a.card.m_name.str().c_str());
                row.clear();
            }
            if (ctrlblock::MaxOneBlocker(s, a) && row.size() > 1)
            {
                std::fprintf(stderr, "[duel-human] %s can't be blocked by more than one creature: first blocker kept\n",
                             a.card.m_name.str().c_str());
                row.resize(1);
            }
        }
    }
    return plan;
}

bool CombatResponse(GameState& s, std::vector<int>& atk_idx, int exalted_bonus, int& declared_n)
{
    RespFlush replay_flush;   // the replay's response steps (log only)
    RespCtx* r = t_resp;
    if (r == nullptr || &s != r->real || r->block == nullptr) { return false; }
    BlockCtx& b = *r->block;
    b.has_preset = false;   // a preset belongs to one combat
    if (atk_idx.empty()) { return false; }
    if (t_rec != nullptr) { t_rec->Attackers(s, atk_idx); }   // the replay's attack declaration (log only)
    // FORCE OF VIGOR at the declare-attackers step, searched JOINTLY with the Wave + blocks below (SearchFovCombat:
    // each target set is scored with the responder's own combat decision on the board it leaves). A cast changes the
    // board the existing decision then runs on; a pass leaves this window exactly as it was.
    // A Force window can run even when no Wave is available. The current state determines live counters.
    const std::vector<std::pair<int, int>> live = LiveWavesR(s, *r);
    int wave_left = 0;
    for (const auto& w : live) { wave_left += w.second; }
    bool changed = false;
    bool pitched = false;
    if (FovPayable(*r, pitched))
    {
        const bool ee = EeOut(s, *r);
        std::vector<int> nums;
        for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        HumanSide* const human = HumanResponder(r);
        const std::vector<std::vector<int>> hclasses = human != nullptr ? FovTargetClasses(s, ee, nums, false)
                                                                        : std::vector<std::vector<int>>{};
        if (human != nullptr && !hclasses.empty())
        {
            const std::vector<int> t = HumanFovTargets(*human, s, hclasses, 1, pitched);
            if (!t.empty())
            {
                CastHumanFov(*human, s, *r, t, pitched, 1);
                RebuildAttackers(s, nums, declared_n, atk_idx, declared_n);
                changed = true;
                if (atk_idx.empty()) { return true; }
            }
        }
        else if (human == nullptr && !FovTargetClasses(s, ee, nums, /*fold_spared=*/true).empty())
        {
            const FovCpuMark m(*r);
            const WinPoolScope wpool(*r, "fov_combat");   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
            r->win_seed = FovSeed(*r, s, 1, 0);
            r->fc_n = FovCandidateBound(FovTargetClasses(s, ee, nums, /*fold_spared=*/true), 2, b.unlimited);
            const ScopedFovMajorityGate vial0(s, FovVial0GateOn(pitched), FovVial0Needs(s));
            const FovSearchResult fr = SearchFovCombat(s, atk_idx, exalted_bonus, declared_n, wave_left, b.mode,
                                                       b.unlimited, &b.prune, ee, r->win_seed, ScorerFor(*r, true),
                                                       RaceTies(*r), FovK(*r), &live,
                                                       [r](std::vector<FovWaveUse> uses)
                                                       { r->fov_probe_wave_ex = std::move(uses); });
            NoteFovWindow(*r, fr, 1, m);
            // WP10d: X may answer the chosen Force (FovCounterStep); its leaves play the rest of the combat with Y's
            // existing Wave / block decision, as the generalised after-attackers window does.
            FovCounterResult cr;
            if (fr.best != 0)
            {
                const int dn = declared_n;
                cr = FovCounterStep(s, *r, fr, pitched, duelhook::Window::AfterAttackers, r->win_seed,
                                    [&, dn](GameState& g, int) -> int
                                    {
                                        RevealLogPause pause;
                                        return ResolveRestOfCombat(g, nums, dn, exalted_bonus, wave_left, b.mode,
                                                                   b.unlimited, &b.prune, &live, {});
                                    },
                                    ScorerFor(*r));
            }
            if (fr.best != 0 && cr.cast)
            {
                CastFov(s, *r, fr, pitched, 1, cr.x > 0 ? &cr.answers[static_cast<std::size_t>(cr.x - 1)] : nullptr);
                RebuildAttackers(s, nums, declared_n, atk_idx, declared_n);
                changed = true;
                if (atk_idx.empty()) { return true; }
            }
        }
    }
    if (wave_left <= 0 || b.mode != Blocks::Searched) { return changed; }
    WaveChoice wc;
    if (HumanSide* const human = HumanResponder(r))
    {
        // The human's exiles first; its blocks then come through BlockHook (no preset), on the rebuilt attackers.
        wc.exile = HumanWaveExiles(*human, s, atk_idx, wave_left, live);
    }
    else
    {
        const long long c0 = ThisThreadCpuUs();
        const std::vector<LeafWave> leaf_waves = RespLeafWaves(s, *r);
        wc = SearchWaveBlocks(s, atk_idx, exalted_bonus, declared_n, wave_left, b.unlimited, &b.prune,
                              /*real_exile=*/true, &leaf_waves);
        b.cpu_us += ThisThreadCpuUs() - c0;   // booked as the defender's block CPU, like the block search
        b.cands += wc.cands;
        b.preset = wc.plan;
        b.has_preset = true;
    }
    if (wc.exile.empty()) { return changed; }
    std::vector<int> nums;
    for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    std::string names;
    for (int n : wc.exile)
    {
        for (const Permanent& p : s.battlefield)
        { if (p.card.m_number == n) { names += (names.empty() ? "" : ",") + p.card.m_name.str(); break; } }
    }
    // E10: each exile is the Wave's own linked exile ("until it leaves", CR 607.2a), paid by Y's LIVE Waves in
    // battlefield order (ApplyResponses spends the same counters). In X's state the attacker is parked linked to the Wave's
    // PROJECTION, so the owner holds the link: it returns when that projection leaves here, or when Y's Wave leaves in
    // Y's state (Y parks its own copy below, and its Diff sends Return; Project's ReturnUnlinked is the safety net).
    {
        const PublicView xv = Snapshot(s);   // X's attackers as Y sees them (the card Y parks)
        int spent = 0;   // distribute this window's exiles across live counters, in battlefield order
        for (int n : wc.exile)
        {
            int wave = 0;
            int k = spent;
            for (const auto& [wnum, cnt] : live)
            {
                if (k < cnt) { wave = wnum; break; }
                k -= cnt;
            }
            ++spent;
            RespCtx::WaveEx ex;
            ex.wave = wave;
            for (const PubPerm& pp : xv.perms)
            { if (pp.perm.card.m_number == kProjBase + n) { ex.proj = pp.perm.card; ex.token = pp.perm.is_token; break; } }
            if (wave != 0) { FadeExilePermanent(s, 1, kProjBase + wave, "Parallax Wave", n, /*linked=*/true); }
            else { ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Exile, { n }); }
            if (r->x_ops != nullptr) { r->x_ops->push_back(RespCtx::XOp{ n, wave, {} }); }
            if (!InExile(s, n)) { ex.proj = Card{}; }   // WP6: sacrificed (a targeted Image), not exiled: nothing to park
            r->wave_ex.push_back(std::move(ex));
        }
    }
    RebuildAttackers(s, nums, declared_n, atk_idx, declared_n);
    r->wave_spent += static_cast<int>(wc.exile.size());
    if (r->log)
    {
        r->lines.push_back("wave exiles " + names + " (subsets=" + std::to_string(wc.subsets) + ", counters left "
                           + std::to_string(wave_left - static_cast<int>(wc.exile.size())) + ")");
    }
    return true;
}

// ANNIHILATOR, THE DEFENDER'S EDICT (R2-7 / R2-8, WP4; core/DuelHooks.h t_annihilator). Installed on X's thread for its
// real turn when Y searches its blocks (the defender's search model); `owner` = Y's real state, read (never written) on
// X's thread while Y's thread is idle, for what X's projections cannot show (the Auras on a land).
struct AnnihCtx
{
    const GameState* real = nullptr;    // X's real state
    const GameState* owner = nullptr;   // Y's real state
    BlockCtx* block = nullptr;          // Y's blocking context (budget, prune, CPU booking)
    RespCtx* resp = nullptr;            // Y's response context (its Waves), null when Y does not respond
    int n = 0;                          // instrumentation: annihilator choices made
    bool rebuilt = false;               // out (the split): the last call re-found the attackers (RebuildAttackers)
};
thread_local AnnihCtx* t_annih = nullptr;

// A1: the defender's kill-blocker case for Vexing Devil. Score the take-four outcome against a
// legal single-Devil attack with its best block. This is a one-combat counterfactual, not a
// creature-card rule: the defender leaf includes its race and deck-owned permanent values.
thread_local HumanSide* t_human_devil = nullptr;   // the defender of this turn's Vexing Devil, when it is a human side
bool HumanDevilChoice(const GameState& s, int defender, int amount, int devil_number)
{
    HumanAsk a;
    a.type = "duel_devil";
    a.active = &s;
    a.prompt = "Vexing Devil entered: have it deal " + std::to_string(amount) + " damage to you (it is sacrificed)?";
    a.options.push_back(HumanOption{ "Let Vexing Devil stay (take no damage)", { devil_number } });
    a.options.push_back(HumanOption{ "Take " + std::to_string(amount) + " damage (Vexing Devil is sacrificed)", { devil_number } });
    a.extra_json = "\"amount\": " + std::to_string(amount) + ", \"life\": "
                 + std::to_string(s.players[static_cast<std::size_t>(defender)].life);
    return t_human_devil->Ask(a) == 0;   // true = lets it through
}

bool DevilKillChoice(const GameState& s, int defender, int amount, int devil_number)
{
    return SearchDevilKillChoice(s, defender, amount, devil_number, duelhook::t_devil.defender_provider);
}

// W3-CC: the NON-active side's Confusion in the Ranks choice inside the active side's real state (duelhook::
// t_exchange_choice; SpellEffects.h FireExchangeWatchersFor). Its own model scores every legal target (SearchExchangeChoice),
// or the human chooser is asked over the full list (`duel_res_choice`: candidate 0 = the engine order's front).
thread_local HumanSide* t_human_exchange = nullptr;   // the non-active side of this turn, when it is a human side
int HumanExchangeChoice(const GameState& s, int chooser, int entrant_number, const std::vector<int>& cands)
{
    (void)chooser;
    if (t_human_exchange == nullptr || cands.empty()) { return -1; }
    HumanAsk a;
    a.type = "duel_res_choice";
    a.active = &s;
    std::string entrant = "your permanent";
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == entrant_number) { entrant = p.card.m_name.str(); break; } }
    a.prompt = "Confusion in the Ranks: " + entrant + " entered -- choose the permanent to exchange it for";
    for (const int bi : cands)
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
        a.options.push_back(HumanOption{ "Exchange for " + q.card.m_name.str(), { entrant_number, q.card.m_number } });
    }
    const int k = t_human_exchange->Ask(a);
    return (k >= 0 && k < static_cast<int>(cands.size())) ? cands[static_cast<std::size_t>(k)] : cands.front();
}
int ExchangeChoice(const GameState& s, int chooser, int entrant_number, const std::vector<int>& cands)
{
    return SearchExchangeChoice(s, chooser, entrant_number, cands, duelhook::t_exchange_choice.chooser_provider);
}

bool AnnihilatorHook(GameState& s, int defender, int n, std::vector<int>& atk_idx, int& declared_n,
                     std::vector<int>& victims)
{
    RespFlush replay_flush;   // the replay's response steps (log only)
    AnnihCtx* a = t_annih;
    if (a == nullptr || &s != a->real || defender != 1 || a->owner == nullptr || a->block == nullptr) { return false; }
    RespCtx* r = a->resp;
    auto on_bf = [&](int num)
    {
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == num && p.controller_index == 1) { return true; } }
        return false;
    };
    std::vector<std::pair<int, int>> waves;   // (projection number, counters) of Y's Waves still in X's view
    int wave_left = 0;
    if (r != nullptr)
    {
        for (const auto& [wnum, cnt] : LiveWavesR(s, *r))
        { if (on_bf(kProjBase + wnum)) { waves.emplace_back(kProjBase + wnum, cnt); wave_left += cnt; } }
    }
    // WP-S2 (duel Claude-play sweep flag 4): a HUMAN defender chooses its own sacrifices (CR 702.86a: "defending
    // player sacrifices N permanents" -- the defending player picks them). One frame per sacrifice over every permanent
    // it still controls; fewer than N permanents: all of them, no frame. Not offered: spending a sacrificed Parallax
    // Wave's counters first (the engine defender's W0 pre-exile) -- the human's Wave window comes at declare attackers.
    if (HumanSide* const human = a->block->human)
    {
        std::vector<int> picked = HumanAnnihilatorPicks(*human, s, 1, n);
        ++a->n;
        if (r != nullptr)
        {
            for (int v : picked)   // a sacrificed Wave's unspent counters go with it (as below)
            {
                if (!IsProjection(v)) { continue; }
                for (auto& [wnum, cnt] : r->waves) { if (kProjBase + wnum == v) { cnt = 0; } }
            }
            if (r->log) { r->lines.push_back("annihilator " + std::to_string(n) + ": the human sacrifices "
                                             + std::to_string(picked.size())); }
        }
        victims = std::move(picked);
        return true;
    }
    const long long c0 = ThisThreadCpuUs();
    const SacClasses sc = DefenderSacClasses(s, *a->owner, a->block->prune.defender_provider);
    const SacChoice ch = SearchAnnihilator(s, atk_idx, declared_n, n, sc.classes, waves, wave_left,
                                           a->block->unlimited, &a->block->prune, &sc.attach,
                                           SacCandidateCap(a->block->budget_ms));
    a->block->cpu_us += ThisThreadCpuUs() - c0;   // booked as the defender's block CPU, like the window's search
    a->block->cands += ch.cands;
    ++a->n;
    // R2-8: the counters of the Waves it sacrifices, spent first with the trigger on the stack (E10: linked exiles; the
    // owner parks its copies, ApplyResponses).
    if (!ch.pre_exile.empty() && r != nullptr)
    {
        std::vector<int> nums;
        for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        const PublicView xv = Snapshot(s);
        for (const auto& [an, wproj] : ch.pre_exile)
        {
            RespCtx::WaveEx ex;
            ex.wave = OwnerNumber(wproj);
            for (const PubPerm& pp : xv.perms)
            { if (pp.perm.card.m_number == kProjBase + an) { ex.proj = pp.perm.card; ex.token = pp.perm.is_token; break; } }
            if (!FadeExilePermanent(s, 1, wproj, "Parallax Wave", an, /*linked=*/true)) { continue; }
            if (r->x_ops != nullptr) { r->x_ops->push_back(RespCtx::XOp{ an, ex.wave, {} }); }   // the split replays it on X's real state
            if (!InExile(s, an)) { ex.proj = Card{}; }   // WP6: sacrificed (a targeted Image), not exiled
            r->wave_ex.push_back(std::move(ex));
            ++r->wave_spent;
        }
        RebuildAttackers(s, nums, declared_n, atk_idx, declared_n);
        a->rebuilt = true;
    }
    // The sacrificed Waves' unspent counters go with them.
    if (r != nullptr)
    {
        for (int v : ch.sacrifice)
        {
            if (!IsProjection(v)) { continue; }
            for (auto& [wnum, cnt] : r->waves)
            { if (kProjBase + wnum == v) { cnt = 0; } }
        }
        if (r->log)
        {
            std::string names;
            for (int v : ch.sacrifice)
            {
                for (const Permanent& p : s.battlefield)
                { if (p.card.m_number == v) { names += (names.empty() ? "" : ",") + p.card.m_name.str(); break; } }
            }
            r->lines.push_back("annihilator " + std::to_string(n) + ": sacrifices " + (names.empty() ? "-" : names)
                               + " (cands=" + std::to_string(ch.cands) + ", wave exiles first "
                               + std::to_string(ch.pre_exile.size()) + ")");
        }
    }
    victims = ch.sacrifice;
    return true;
}

// W3-ZN: THE DEFENDER'S CHOICE OUTSIDE COMBAT (core/DuelHooks.h t_defender_pick). Installed on X's thread for its real
// turn beside the annihilator hook, with the SAME context (t_zn: X's real state, Y's real state, Y's blocking context
// for its budget, prune, provider and CPU booking). Y chooses: its searched DefenderPickChoice, or a HUMAN Y's own frames.
thread_local AnnihCtx* t_zn = nullptr;

bool DefenderPickHook(GameState& s, int defender, int kind, int n, std::vector<int>& picks)
{
    AnnihCtx* a = t_zn;
    if (a == nullptr || &s != a->real || defender != 1 || a->owner == nullptr || a->block == nullptr) { return false; }
    if (HumanSide* const human = a->block->human)
    {
        picks = HumanDefenderPicks(*human, s, 1, kind, n);
        return true;
    }
    const long long c0 = ThisThreadCpuUs();
    int cands = 0;
    picks = DefenderPickChoice(s, *a->owner, kind, n, a->block->prune.defender_provider, a->block->unlimited,
                               &a->block->prune, SacCandidateCap(a->block->budget_ms), &cands);
    a->block->cpu_us += ThisThreadCpuUs() - c0;   // booked as the defender's CPU, like the annihilator's search
    a->block->cands += cands;
    if (t_resp != nullptr && t_resp->log)
    {
        t_resp->lines.push_back(std::string(kind == static_cast<int>(duelhook::DefenderPick::EdictCreatures)
                                            ? "edict " : "graveyard exile ")
                                + std::to_string(n) + ": " + std::to_string(picks.size()) + " chosen (cands="
                                + std::to_string(cands) + ")");
    }
    return true;
}

bool CycleResponse(GameState& s, const CardDefinition& cycled)
{
    RespFlush replay_flush;   // the replay's response steps (log only)
    RespCtx* r = t_resp;
    if (r == nullptr || &s != r->real) { return false; }
    bool pitched = false;
    if (!FovPayable(*r, pitched)) { return false; }
    const bool ee = EeOut(s, *r);
    HumanSide* const human = HumanResponder(r);
    // CY2: the search's classes drop spared (indestructible) targets; a human responder is offered every legal one.
    const std::vector<std::vector<int>> classes = FovTargetClasses(s, ee, {}, /*fold_spared=*/human == nullptr);
    if (classes.empty()) { return false; }
    if (human != nullptr)
    {
        const std::vector<int> t = HumanFovTargets(*human, s, classes, 0, pitched);
        if (t.empty()) { return false; }
        CastHumanFov(*human, s, *r, t, pitched, 0);
        return true;
    }
    const std::uint64_t seed = r->seed ^ (static_cast<std::uint64_t>(s.turn_number) * 0x9E3779B97F4A7C15ull)
                             ^ static_cast<std::uint64_t>(cycled.card.m_name.str().size());
    const FovCpuMark m(*r);
    const WinPoolScope wpool(*r, "fov_cycle");   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
    r->win_seed = seed;
    r->fc_n = FovCandidateBound(classes, 2, r->unlimited);
    const ScopedFovMajorityGate vial0(s, FovVial0GateOn(pitched), FovVial0Needs(s));
    const FovSearchResult fr = SearchFovCycle(s, cycled, seed, 2, ee, r->unlimited, ScorerFor(*r), RaceTies(*r), FovK(*r));
    NoteFovWindow(*r, fr, 0, m);
    if (fr.best == 0) { return false; }
    // WP10d (R2-15): the active side may answer the Force (Remand in Unpredictable Cyclone); same continuation.
    const int resume = FovResumeAfter(s);
    const FovCounterResult cr = FovCounterStep(s, *r, fr, pitched, duelhook::Window::AfterCast, seed,
                                               [&cycled, seed, resume](GameState& g, int det)
                                               {
                                                   RevealLogPause pause;
                                                   FovCycleResolve(g, cycled, seed, det);
                                                   return resume;
                                               },
                                               ScorerFor(*r));
    if (!cr.cast) { return false; }
    CastFov(s, *r, fr, pitched, 0, cr.x > 0 ? &cr.answers[static_cast<std::size_t>(cr.x - 1)] : nullptr);
    return true;
}

// THE END STEP (core/DuelResponseHooks.h t_end_step_response): after X's end-step triggers, before its cleanup.
bool EndStepResponse(GameState& s)
{
    RespFlush replay_flush;   // the replay's response steps (log only)
    RespCtx* r = t_resp;
    if (r == nullptr || &s != r->real) { return false; }
    bool pitched = false;
    if (!FovPayable(*r, pitched)) { return false; }
    const bool ee = EeOut(s, *r);
    HumanSide* const human = HumanResponder(r);
    // CY2: the search's classes drop spared (indestructible) targets; a human responder is offered every legal one.
    const std::vector<std::vector<int>> classes = FovTargetClasses(s, ee, {}, /*fold_spared=*/human == nullptr);
    if (classes.empty()) { return false; }
    if (human != nullptr)
    {
        const std::vector<int> t = HumanFovTargets(*human, s, classes, 2, pitched);
        if (t.empty()) { return false; }
        CastHumanFov(*human, s, *r, t, pitched, 2);
        return true;
    }
    const int resume = FovResumeAfter(s);
    const FovCpuMark m(*r);
    const WinPoolScope wpool(*r, "fov_targets");   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
    r->win_seed = FovSeed(*r, s, 2, 0);
    r->fc_n = FovCandidateBound(classes, 2, r->unlimited);
    const ScopedFovMajorityGate vial0(s, FovVial0GateOn(pitched), FovVial0Needs(s));
    const FovSearchResult fr = SearchFovTargets(s, classes, 2, r->unlimited, r->win_seed,
                                                [resume](GameState&, std::size_t, int) { return resume; }, ScorerFor(*r),
                                                RaceTies(*r), FovK(*r));
    NoteFovWindow(*r, fr, 2, m);
    if (fr.best == 0) { return false; }
    // WP10d: the active side may answer the Force (FovCounterStep); same continuation.
    const FovCounterResult cr = FovCounterStep(s, *r, fr, pitched, duelhook::Window::EndStep, r->win_seed,
                                               [resume](GameState&, int) { return resume; }, ScorerFor(*r));
    if (!cr.cast) { return false; }
    CastFov(s, *r, fr, pitched, 2, cr.x > 0 ? &cr.answers[static_cast<std::size_t>(cr.x - 1)] : nullptr);
    return true;
}

// Y's response resources, read on Y's thread.
void ReadResources(const GameState& st, RespCtx& r)
{
    for (const Permanent& p : st.battlefield)
    {
        if (p.controller_index == 0 && p.fade_counters > 0 && p.card.m_name.str().rfind("Parallax Wave", 0) == 0)
        { r.waves.emplace_back(p.card.m_number, p.fade_counters); }
        if (p.controller_index == 0 && p.card.m_name.str().rfind("Parallax Wave", 0) == 0)
        { r.wave_all.emplace_back(p.card.m_number, p.fade_counters); }
        if (p.controller_index == 0 && !p.def_absent)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d != nullptr && d->params.static_all_permanents_enchantments) { r.ee_proj.push_back(kProjBase + p.card.m_number); }
        }
    }
    const CardDefinition* fov_def = nullptr;
    for (const Card& c : st.players[0].hand)
    {
        // Hand cards may be DeckLoader placeholders with empty masks: read the definition.
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        if (c.m_name.str() == "Force of Vigor")
        {
            r.fov.push_back(c.m_number);
            if (fov_def == nullptr) { fov_def = d; }
        }
    }
    if (fov_def != nullptr) { r.fov_cost = EffectiveSpellCostFor(*fov_def, st, 0); }   // WP-C1: Y's reducers
}

// The distinct nonland cards of `color` in Y's hand that may pay a pitch alternative cost (Force of Vigor: green; Force
// of Will: blue): one card number per NAME (identical copies are interchangeable: an identity fold), never a card in
// `exclude` (the Forces being cast).
std::vector<int> PitchCandidates(const GameState& st, const std::vector<int>& exclude, Color color)
{
    std::vector<int> out, mv;
    std::vector<std::string> seen;
    for (const Card& c : st.players[0].hand)
    {
        if (std::find(exclude.begin(), exclude.end(), c.m_number) != exclude.end()) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand() || !d->card.HasColor(color)) { continue; }
        const std::string n = c.m_name.str();
        if (std::find(seen.begin(), seen.end(), n) != seen.end()) { continue; }
        seen.push_back(n);
        out.push_back(c.m_number);
        mv.push_back(d->card.m_mana_cost.ManaValue());
    }
    // Candidate ORDER (an ordering, not a prune): cheapest first, so a tied search keeps the cheaper card.
    std::vector<std::size_t> ord(out.size());
    for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = i; }
    std::stable_sort(ord.begin(), ord.end(), [&](std::size_t x, std::size_t y) { return mv[x] < mv[y]; });
    std::vector<int> sorted;
    for (std::size_t i : ord) { sorted.push_back(out[i]); }
    return sorted;
}

// A Force cast is one owner-side payment at the point where it was cast, even if the active side
// countered it. The older Force windows keep their searched pitch choice, evaluated on the owner
// state as it stands at this operation. `fov_cast` names every Force reserved by those windows;
// none of those cards may be pitched to pay another one.
RespCtx::OwnerPay FovCostOp(RespCtx& r, int card, bool pitched, int preset_pitch)
{
    return [&r, card, pitched, preset_pitch](GameState& st, const RespCtx::PitchChoice& choose_pitch)
    {
        Player& me = st.players[0];
        auto take = [&](int num, std::vector<Card>& to) -> const Card*
        {
            for (std::size_t i = 0; i < me.hand.size(); ++i)
            {
                if (me.hand[i].m_number != num) { continue; }
                to.push_back(me.hand[i]);
                me.hand.erase(me.hand.begin() + static_cast<std::ptrdiff_t>(i));
                return &to.back();
            }
            return nullptr;
        };
        const Card* c = take(card, me.graveyard);
        if (c == nullptr) { return; }
        if (!pitched)
        {
            if (const CardDefinition* d = CardDatabase::Instance().LookupCached(*c))
            {
                // The exact payment (duel Claude-play sweep 2; LiveCanPay's shape, which offered the cast): the shared
                // payment when the flat pool allows it, else the direct payer, each on a trial copy.
                ManaPool pool = AvailableManaPool(st);
                const ManaCost cost = EffectiveSpellCostFor(*d, st, 0);   // WP-C1: Y's reducers
                GameState trial = st;
                if (pool.CanPay(cost)
                    && TapForCostSharedOnce(trial, cost, /*for_creature=*/false, 0, &pool,
                                            /*honor_legacy_cco=*/false))
                { st = std::move(trial); }
                else
                {
                    trial = st;
                    if (TapForCostDirect(trial, cost, /*for_creature=*/false)) { st = std::move(trial); }
                }
            }
            return;
        }
        std::vector<int> casting;
        for (const RespCtx::Fov& f : r.fov_cast) { casting.push_back(f.card); }
        const std::vector<int> cands = PitchCandidates(st, casting);
        // A human's pick made at the cast (CastHumanFov) stands while that card is still in hand and not a Force being
        // cast; otherwise the choice falls back to `choose_pitch` as before.
        const bool preset_ok = preset_pitch != 0
            && std::find(casting.begin(), casting.end(), preset_pitch) == casting.end()
            && std::any_of(me.hand.begin(), me.hand.end(), [preset_pitch](const Card& c) { return c.m_number == preset_pitch; });
        const int pick = preset_ok ? preset_pitch
                       : (cands.empty() ? 0 : (cands.size() == 1 ? cands[0] : choose_pitch(st, cands)));
        std::vector<Card> ex;
        if (pick == 0 || take(pick, ex) == nullptr) { return; }
        if (r.log)
        {
            Trace("[duel-resp] job=%s gi=%d force of vigor pitched %s (of %zu names)\n", r.job,
                  r.gi, ex.back().m_name.str().c_str(), cands.size());
        }
        for (Card& x : ex) { st.exile.push_back(std::move(x)); }
    };
}

// A GENERIC menu option's pitch (Option::pitch_color: Force of Will), in Y's state right after the option's `pay`: one card
// of that colour exiled from Y's hand, WHICH one the searched pitch (`choose_pitch`: SearchPitch / FovPitch, memoised; a
// human is asked) -- Force of Vigor's route with a colour. The cast Force already left the hand (its `pay`); a Force
// reserved by a Force of Vigor window this turn is never pitched (FovCostOp's rule).
RespCtx::OwnerPay PitchOp(RespCtx& r, const std::string& color)
{
    const Color col = color == "W" ? Color::White : color == "U" ? Color::Blue : color == "B" ? Color::Black
                    : color == "R" ? Color::Red : Color::Green;
    return [&r, col](GameState& st, const RespCtx::PitchChoice& choose_pitch)
    {
        std::vector<int> casting;
        for (const RespCtx::Fov& f : r.fov_cast) { casting.push_back(f.card); }
        const std::vector<int> cands = PitchCandidates(st, casting, col);
        const int pick = cands.empty() ? 0 : (cands.size() == 1 ? cands[0] : choose_pitch(st, cands));
        Player& me = st.players[0];
        for (std::size_t i = 0; pick != 0 && i < me.hand.size(); ++i)
        {
            if (me.hand[i].m_number != pick) { continue; }
            if (r.log)
            {
                Trace("[duel-resp] job=%s gi=%d pitched %s (of %zu names)\n", r.job, r.gi,
                      me.hand[i].m_name.str().c_str(), cands.size());
            }
            st.exile.push_back(me.hand[i]);
            me.hand.erase(me.hand.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    };
}

// THE RESPONDER'S OWN-STATE OPERATIONS of one taken (option, answer) pair, in order (WP-C3, Counterspells 2026-12-24):
// the option's cost (`pay`, paid even when answered: CR 601.2h), its pitch (PitchOp), the answer's part in Y's state
// (Remand's return), then -- only when the answer did NOT counter it -- the option's resolution in Y's own state
// (`resolve_own`: Remand's / Dismiss's draw, Brainstorm's draws, a flash creature entering). Every path that replays a
// taken pair into Y's state (the window scorers' probes and the real application) builds it here, so they agree.
// W3-R3: the Y-side effects of an exchange path (DuelExchange.h YOp, in path order) as owner ops: the real path's queue
// (ApplyResponses) and the scored leaf's probe_owner_ops (FovForecast). At cap 2 the order is the one-level window's
// ResponderOwnerOps, which this replaces: Y's pay, its pitches, X's answer's pay (in Y's state), then Y's resolve_own
// when Y's object resolved.
std::vector<RespCtx::OwnerPay> OwnerOpsOf(RespCtx& r, const std::vector<exch::YOp>& yops)
{
    std::vector<RespCtx::OwnerPay> ops;
    for (const exch::YOp& op : yops)
    {
        switch (op.kind)
        {
            case exch::YOp::Kind::Pay: if (op.opt != nullptr && op.opt->pay) { ops.push_back(OwnerPayOf(op.opt->pay)); } break;
            case exch::YOp::Kind::Pitch: if (op.opt != nullptr) { ops.push_back(PitchOp(r, op.opt->pitch_color)); } break;
            case exch::YOp::Kind::ResolveOwn:
                if (op.opt != nullptr && op.opt->resolve_own) { ops.push_back(OwnerPayOf(op.opt->resolve_own)); }
                break;
            case exch::YOp::Kind::Fn: if (op.fn) { ops.push_back(OwnerPayOf(op.fn)); } break;
        }
    }
    return ops;
}

// W3-R3: GENERICWINDOW'S EXCHANGE SPACE (DuelExchange.h). Its menus at cap 2 are exactly the one-level window's: Y's
// window menu at the root, X's answers (DuelCounterMenu) on top of the root option; the driver-made "pay {N}" answer is
// now the exchange's tax choice node and the Chain Lightning copy-backs its follow-ups (R3b), both FLATTENED into X's
// decision in their old positions. Deeper nodes (reached only uncapped, R5) ask the holder's DuelExchangeMenu. The leaf
// is the window's continuation and scorer, K determinisations, as SearchResponse scored them.
struct WindowSpace final : exch::Space
{
    RespCtx* r = nullptr;
    const duelhook::PrioritySite* site = nullptr;
    const std::vector<duelresp::Option>* menu = nullptr;                   // Y's root menu
    const GameState* owner_view = nullptr;                                 // Y's state as the window opened
    bool sweep_choice = false;     // ALWAYS-SWEEP with several variants: pass and the unflagged options score worst
    bool etb_after = false;        // an EtbTrigger window whose menu holds an after_resolve part (the scorer reads it)
    std::uint64_t seed = 0;
    int k_dets = 1;
    // (W3-R45 / R5, W3-R9: every window is uncapped -- X's level-2 menu is built from the node (its CounterCtx on the
    // node's states: a sample's hand under nc); the root's precomputed answer lists and the `uncapped` switch are gone.)
    // W3-R45 / R5: the leaf scores ONLY determinisation `det_only` (>= 0): one K sample of an nc decision owns one det, and
    // exch::Combine sums the samples (common random numbers). -1 = every det (k_dets), as before.
    int det_only = -1;
    // The leaf's window outputs and continuation (GenericWindowY's finalize + cont), on a probe; returns the resume point.
    std::function<int(GameState& probe, const exch::Node& n)> finalize_cont;
    FovScorer scorer;
    std::deque<std::vector<duelresp::Option>> arena;   // deeper menus' storage (uncapped only)

    void Menu(const GameState& x, const GameState* y, const exch::Node& n, std::vector<exch::OptPtr>& out) override
    {
        if (n.holder == 1 && n.acts == 0 && n.st.objs.size() == 1)
        { for (const duelresp::Option& o : *menu) { out.push_back(exch::Ref(o)); } return; }
        const duelresp::ExObj* top = n.st.TopLive();
        const bool level2 = n.holder == 0 && n.acts == 1 && top != nullptr && top->ctrl == 1 && top->ordinal == 1
                         && n.root_act >= 0;
        if (level2)
        {
            // The level-2 shape from the node: X's answers (DuelCounterMenu) to Y's object, on X's state with it cast
            // (its pay_active applied: this node's x) and Y's mana after it (this node's tracked y) -- what build_answers
            // computed at the root, now per sample.
            if (r->x_menu == nullptr || top->opt == nullptr || !top->opt->answerable) { return; }
            const GameState* yv = y != nullptr ? y : owner_view;
            duelresp::CounterCtx cc;
            cc.window = site->window;
            cc.active = &x;
            cc.answering = top->opt.get();
            cc.site = site;
            cc.responder = yv;
            cc.payer_can_pay = [&x, yv](int k) { return yv != nullptr && opresp::CanPayGeneric(x, *yv, k); };
            arena.emplace_back();
            {
                // W3 review: X's decision, X's levers -- as the deeper nodes below (in the split this runs in Y's process).
                const ScopedSideFlags levers(r->x_cfg);
                r->x_menu->DuelCounterMenu(cc, arena.back());
            }
            // P11 (PREMERGE-W3: moved here from GenericWindowY's deleted build_answers): a cast-locked active side
            // answers with no spell.
            duelresp::DropLockedCasts(x, 0, arena.back());
            for (const duelresp::Option& o : arena.back()) { out.push_back(exch::Ref(o)); }
            return;
        }
        // DEEPER NODES (uncapped, R5): the holder's DuelExchangeMenu on this node's public stack.
        const duelresp::Responder* m = n.holder == 1 ? r->y_menu : r->x_menu;
        if (m == nullptr) { return; }
        duelresp::ExchangeCtx c;
        c.window = site->window;
        c.site = site;
        c.holder_is_active = n.holder == 0;
        c.active = &x;
        c.owner = y;
        c.level = n.acts;
        c.human = n.holder == 1 ? HumanResponder(r) != nullptr : HumanActive(r) != nullptr;
        // Can the OTHER player pay {k} now: read for the active side's tax counters (offered only when the responder
        // cannot pay, the U2 prune); the responder's are always offered (X's payment is the tax choice node).
        if (n.holder == 0 && y != nullptr) { c.other_can_pay = [&x, y](int k) { return opresp::CanPayGeneric(x, *y, k); }; }
        for (const duelresp::ExObj& o : n.st.objs)
        {
            duelresp::ExchangeCtx::Item it;
            it.ordinal = o.ordinal;
            it.ctrl = o.ctrl;
            // W3-R45 / R5: the window's object once countered (Fin::countered) has left the stack (CR 701.5a): no further
            // counter may target it (the exchange keeps it as object 0 for the leaf's bookkeeping only).
            it.gone = o.gone || (o.ordinal == 0 && n.fin.countered);
            it.target = o.target;
            if (o.opt != nullptr)
            {
                it.obj = duelresp::ObjOf(*o.opt);
                // STAGE2-DELVER C2: a SPELL the option casts without spell_def (an active side's answer carries cast_def
                // only; a Chain Lightning copy is a copy of a spell, CR 707.10) is a spell, never an ability: Sublime's
                // counter-ability mode must not target it. Only ExchangeMenu reads Item::obj, and its spell branch still
                // needs `def` (unset here), so the hand counters' menu is unchanged.
                if (o.opt->obj == duelresp::Option::Obj::Auto && it.obj == duelresp::Option::Obj::Activated
                    && (o.opt->cast_def != nullptr || o.opt->chain_hit >= 0))
                { it.obj = duelresp::Option::Obj::Spell; }
                it.def = o.opt->spell_def;
                it.number = o.opt->card_number != 0 ? o.opt->card_number : o.opt->spell_number;
                it.label = o.opt->label;
            }
            else if (const StackEntry* e = site->spell != nullptr ? site->spell : site->object)
            {
                // STAGE2-DELVER C2: an S1 point's object 0 is the TRIGGER (as the root menu's item, GenericWindowY): a
                // triggered ability, never a spell -- before, it defaulted to Spell here, so a hand counter could have
                // targeted a trigger at a deeper node once the S1 points open.
                if (site->spell == nullptr) { it.obj = duelresp::Option::Obj::Triggered; }
                it.def = CardDatabase::Instance().LookupCached(e->source);
                it.number = e->source.m_number;
                it.label = e->source.m_name.str();
            }
            c.stack.push_back(std::move(it));
        }
        arena.emplace_back();
        {
            const ScopedSideFlags levers(n.holder == 1 ? r->y_cfg : r->x_cfg);   // the holder's decision, its levers
            m->DuelExchangeMenu(c, arena.back());
        }
        // P11 (PREMERGE-W3: the uncapped nodes are new with R45, so P11 never saw them): a cast-locked holder has no spell
        // here either; the lock masks are public and live in X's (the active side's) state.
        duelresp::DropLockedCasts(x, n.holder, arena.back());
        for (const duelresp::Option& o : arena.back()) { out.push_back(exch::Ref(o)); }
    }
    void ApplyOwner(GameState& y, const exch::YOp& op) override
    {
        // W3-R9 review: the TRACKED Y state is always a copy (a search copy, or the real path's `ys` in GenericWindowY;
        // Y's real state takes rn.yops later through owner_ops), so its owner ops never run as the real game: no reveal
        // log, play event, human chooser or blind-outcome chooser of the thread that runs the window (X's, in-process).
        // The search's copies were paused already; the REAL path's `ys` was not -- with a human side (W3-R9 lifted its
        // cap) a resolve_own on `ys` could ask the human X's choosers about Y's resolution, or put Y's copy's events into
        // the human Y's history (EventSinkScope) ahead of the real application. Paused, `ys` evolves as the search's did.
        RevealLogPause pause;
        if (op.kind == exch::YOp::Kind::Pitch && op.opt != nullptr)
        {
            RespCtx& rr = *r;
            PitchOp(rr, op.opt->pitch_color)(y, [&rr](const GameState& g, const std::vector<int>& c) { return FovPitch(rr, g, c); });
            return;
        }
        exch::Space::ApplyOwner(y, op);
    }
    const GameState* OwnerView() const override { return owner_view; }
    // Baral's counter loot (exch::Space::Obj0IsSpell): object 0 is a spell only at the AfterCast window (the cast spell
    // about to resolve); at an S1 trigger point it is an ability.
    bool Obj0IsSpell() const override
    {
        return site != nullptr && site->kind == duelhook::PrioritySite::Kind::Window
            && site->window == duelhook::Window::AfterCast && site->spell != nullptr;
    }
    // R3b: the Chain Lightning copy-backs, a FOLLOW-UP of the responder's copy that hit the active side ("that player
    // may pay {R}{R} ... and copy"), decided by X ("decline" = candidate 0, today's pass). Built on the state after Y's
    // copy resolved: a copy-back aims only at the responder's side, which Y's copy (at X's side) never touched, and its
    // {R}{R} reads X's sources, which Y's copy never taps -- so the list is the one the one-level window built before Y's
    // copy resolved.
    std::vector<duelresp::Option> FollowUps(const GameState& x, const exch::ExObj& resolved, int& decider, bool& may) override
    {
        decider = -1;
        may = true;
        std::vector<duelresp::Option> out;
        if (site->window != duelhook::Window::ChainCopy || site->chain_def == nullptr || resolved.ctrl != 1
            || resolved.opt == nullptr || resolved.opt->chain_hit != x.active_player_index)
        { return out; }
        opresp::ChainCopyBacks(x, *site->chain_def, out);
        if (!out.empty()) { decider = 0; }
        return out;
    }
    int LeafClass(const exch::Node& n) const override { return (sweep_choice || etb_after) ? n.root_act : -2; }
    FovScore Leaf(const GameState& x, const GameState* y, const exch::Node& n) override
    {
        (void)y;
        FovScore sum;
        const int me = x.active_player_index;
        const bool worst = sweep_choice
            && (n.root_act < 0 || !(*menu)[static_cast<std::size_t>(n.root_act)].wins_ties);
        for (int d = 0; d < k_dets; ++d)
        {
            if (det_only >= 0 && d != det_only) { continue; }
            GameState probe = x;
            int resume = 0;
            {
                RevealLogPause pause;   // the probes' reveals are not the real game's
                resume = finalize_cont(probe, n);
            }
            Determinise(probe, me, FovDetSeed(seed, d));
            FovScore f;
            if (worst) { f.outcome = -1; }
            else
            {
                r->probe_owner_ops.clear();
                r->probe_after = duelhook::AfterResolve{};
                if (n.root_act >= 0)
                {
                    const duelresp::Option& yo = (*menu)[static_cast<std::size_t>(n.root_act)];
                    // WP10e (cand11): an EtbTrigger option's after-resolve part.
                    if (yo.after_resolve && site->spell != nullptr && site->window == duelhook::Window::EtbTrigger)
                    { r->probe_after = duelhook::AfterResolve{ site->spell->source.m_number, yo.after_resolve }; }
                    r->probe_owner_ops = OwnerOpsOf(*r, n.yops);
                }
                f = scorer(probe, resume, /*cast=*/false, d);
                r->probe_owner_ops.clear();
                r->probe_after = duelhook::AfterResolve{};
            }
            if (d == 0 || d == det_only) { sum = f; }
            else { sum.Add(f); }
        }
        return sum;
    }
};

// What Y did on X's turn, applied in Y's state (Y's thread). Returns true if anything changed. `choose_pitch` is the
// SEARCHED alternative-cost choice (SearchPitch): given Y's state and the candidates (one per name), the card to exile.
bool ApplyResponses(GameState& st, const RespCtx& r,
                    const std::function<int(const GameState&, const std::vector<int>&)>& choose_pitch)
{
    bool changed = false;
    // WP-C2: a choice an action makes while it resolves in Y's state (Brainstorm's put-back, a cycling scry, Cyclone's
    // free cast) is SEARCHED here (OwnerPick, memoised for the turn); the scorer's leaf copy (owner_search false) plays
    // the provider's default instead (DuelResponse.h OwnerChoice).
    duelresp::OwnerChooser chooser;
    if (r.owner_search) { chooser = [&r](const GameState& g, const duelresp::OwnerChoice& c) { return OwnerPick(r, g, c); }; }
    const duelresp::OwnerChooserScope owner_scope(r.owner_search ? &chooser : nullptr);
    // Generic actions and Force costs are in their actual order among Wave exiles (owner_ops_at).
    // An operation without a position runs after all exiles, as before.
    std::size_t op = 0;
    auto run_ops = [&](std::size_t at)
    {
        for (; op < r.owner_ops.size(); ++op)
        {
            if (op >= r.owner_ops_at.size() || r.owner_ops_at[op] > at) { break; }
            if (!r.owner_ops[op]) { continue; }
            r.owner_ops[op](st, choose_pitch);
            changed = true;
        }
    };
    // Each window exile: one fade counter off the Wave that paid it (CR 602.2b), and the exiled attacker parked in our
    // exile linked to that Wave (E10), so it comes back here when the Wave leaves.
    for (std::size_t xi = 0; xi < r.wave_ex.size(); ++xi)
    {
        run_ops(xi);
        const RespCtx::WaveEx& ex = r.wave_ex[xi];
        for (Permanent& p : st.battlefield)
        {
            if (p.controller_index != 0 || p.card.m_number != ex.wave || p.fade_counters <= 0) { continue; }
            p.fade_counters -= 1;
            changed = true;
            break;
        }
        if (!ex.token && ex.wave != 0 && ex.proj.m_number != 0) { ParkLinked(st, ex.wave, ex.proj); changed = true; }
    }
    // Any final operations after the last Wave exile.
    for (; op < r.owner_ops.size(); ++op)
    {
        if (!r.owner_ops[op]) { continue; }
        r.owner_ops[op](st, choose_pitch);
        changed = true;
    }
    return changed;
}

GameState PaidOwnerState(RespCtx& r)
{
    GameState own = *r.owner;
    RevealLogPause pause;   // reconstructing resources is not a real draw, payment or reveal
    (void)ApplyResponses(own, r, [&r](const GameState& g, const std::vector<int>& c)
                         { return FovPitch(r, g, c); });
    return own;
}

// THE STATE-BASED-ACTION CHECK AFTER A TAKEN RESPONSE (CR 704.3, 704.5a, 704.5b; USER ruling for WP10a: a player at 0
// or less life loses at once, not at the end of the turn). Run on X's REAL state once a window's choice is applied.
// X lost: its own life (or poison) in its state, or a draw from an empty library; Y lost: its own state with every
// response of this turn applied (a life payment to 0); or X's view of Y is lost (an answer of X's hit Y). Any of them
// ends the game here: duelhook::t_turn_over stops the engine at the window site and at every step boundary of the turn,
// every other duel hook is uninstalled (nothing may respond to, block in or sacrifice to a game that is over), and
// X's state as of now is recorded for the driver to restore after the engine unwinds. A spell an after-cast window did
// not counter is still on the stack when the game ends, so the record holds it there.
// Inert without a taken response, so with the WP10a menus (all empty) it never runs.
static void GameOverCheck(RespCtx& r, const GameState& s, const duelhook::PrioritySite& site)
{
    GameState own = *r.owner;
    {
        // A copy of Y's state with the turn's responses applied (a Remand's draw): not the real game's events, and on X's
        // thread in-process -- unpaused, they went into X's real log (the split runs this on its scratch: never logged).
        RevealLogPause pause;
        (void)ApplyResponses(own, r, [&r](const GameState& g, const std::vector<int>& c) { return FovPitch(r, g, c); });
    }
    // P3: Everybody Lives! resolves in X's (active) state, so X's state carries both sides' "can't lose the game" locks.
    const bool x_dead = !PlayerCantLoseGameNow(s, 0)
                     && (s.player_lost_on_draw || (r.x_life_counts && s.players[0].HasLost())
                         || (!r.x_life_counts && r.x_window_dmg > 0 && r.x_view_life - r.x_window_dmg <= 0));
    const bool y_dead = !PlayerCantLoseGameNow(s, 1)
                     && (own.player_lost_on_draw || (r.y_life_counts && own.players[0].HasLost()));
    if (!x_dead && !y_dead && !OpponentHasLost(s)) { return; }
    r.turn_over = true;
    r.x_dead = x_dead;
    r.y_dead = y_dead;
    GameState snap = s;
    if (site.window == duelhook::Window::AfterCast && !site.countered && site.spell != nullptr)
    { snap.stack.push_back(*site.spell); }
    r.dead_state = std::make_shared<const GameState>(std::move(snap));
    duelhook::t_turn_over = true;
    duelhook::t_priority = nullptr;
    duelhook::t_combat_response = nullptr;
    duelhook::t_cycle_response = nullptr;
    duelhook::t_end_step_response = nullptr;
    duelhook::t_annihilator = nullptr;
    if (r.log) { r.lines.push_back(std::string("window ") + duelhook::WindowName(site.window) + ": the game is over ("
                                   + (x_dead ? "the active side lost" : "") + (x_dead && y_dead ? ", " : "")
                                   + (y_dead ? "the responder lost" : "") + (!x_dead && !y_dead ? "the active side won" : "")
                                   + ", CR 704.5a)"); }
}

// THE GENERALISED NON-ACTIVE-SIDE WINDOWS (core/DuelResponseHooks.h t_priority; WP10a, duel-audit-round2.md WP10 / E2).
// Installed on X's thread for its real turn while Y's duel provider named at least one window before the turn
// (duelresp::Responder::DuelResponseWindows); it opens only at those windows, and only on X's REAL state.
//   1. Y's MENU (DuelResponseMenu) on X's real state and Y's state NOW (as before the turn, with this turn's earlier
//      responses paid: ApplyResponses on a copy). An empty menu returns at once: nothing copied, nothing searched, so
//      a window that has nothing to offer is the old game byte for byte.
//   2. X's ANSWERS (DuelCounterMenu) to each answerable option, on X's state with that option cast.
//   3. THE EXCHANGE (W3-R3; uncapped for engine sides from W3-R45 / R5) over pass + Y's options, each answered by X's best answer or pass. A leaf applies the pair to a
//      copy of X's state (Y casts; X's answer resolves first, LIFO; Y's action resolves unless X countered it; the
//      creature SBA), runs the window's continuation (the rest of the combat with Y's existing Wave / block decision,
//      the declared blocks, or the interrupted spell back on the stack), and is scored by the Force of Vigor windows'
//      whole-position scorer (FovForecast: the rest of X's turn, Y paying with the leaf's closures, Y's next turns),
//      at the same price, race-tie rule and K as those windows.
//   4. The choice is applied to X's real state the same way, and Y's closures queued for Y's state (ApplyResponses).
// Approximations (scorer only; the real game is exact): a begin-combat window's continuation replays the whole combat
// phase from its start (begin-combat triggers fire again in the probe); an after-cast window resumes the current phase
// at its start after the stack (as the cycle window does).
// GenericWindow's MENU: the responder's options at `site` against the active state `s`, built on the responder's own state
// with this turn's earlier responses paid (`own` receives that state; the options' closures read it). Shared with the
// split's `window` request (DuelSplit.inc LocalPeer::Window), which builds it on a scratch import of the active side.
void BuildWindowMenu(RespCtx& r, const GameState& s, const duelhook::PrioritySite& site, GameState& own,
                     std::vector<duelresp::Option>& menu)
{
    // Built on COPIES (the responder's state, the active one read): nothing here is the real game, so its reveals and
    // draws stay out of the calling thread's log. In-process that thread is the ACTIVE side's, whose real log got the
    // responder's copy's draws (a Brainstorm the menu sized up): the split, building the menu in the responder's
    // process on a scratch, never logged them, so the two digests differed with identical play.
    RevealLogPause pause;
    // The menu is the RESPONDER's decision, so it reads the responder's per-job levers (fix 3, 2026-12-20). In-process
    // this runs on the ACTIVE side's thread (whose heurarm::t_arm is the active side's); the split's `window` request
    // runs it on the responder's own thread, where this swap is a no-op. So in-process and split agree, and a side-only
    // lever (a "b_flags" arm) reaches only its own side's menus.
    const ScopedSideFlags responder_levers(r.y_cfg);
    own = *r.owner;
    (void)ApplyResponses(own, r, [&r](const GameState& g, const std::vector<int>& c) { return FovPitch(r, g, c); });
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &s;
    mc.owner = &own;
    mc.site = &site;
    mc.human = HumanResponder(&r) != nullptr;
    // STAGE-2 MILL M-C2: X searched its library this turn (Archive Trap's free cost; -1 = unknown).
    // int13k-f (xdeck author note a): the active side's TRUE search mark (duel::LibrarySearchMark: lib_searches[0] under
    // MTG_DUEL_TRUE_SEARCH, else search_count), the same counter x_search_base was read with.
    if (r.x_search_base != RespCtx::kNoSearchBase) { mc.active_searched = LibrarySearchMark(s) != r.x_search_base ? 1 : 0; }
    // The ChainCopy window's menu is the card's own option (pay {R}{R} and copy at each legal target), built by the driver
    // for every responder (OpponentResponses.h ChainCopyMenu); every other window asks the responder's duel provider.
    if (site.window == duelhook::Window::ChainCopy)
    {
        if (site.chain_def != nullptr) { opresp::ChainCopyMenu(mc, *site.chain_def, menu); }
        return;
    }
    r.y_menu->DuelResponseMenu(mc, menu);
    // P11 THE CAST LOCK: a responder locked by the active side's own-turn Orim's Chant (bit 1 of X's state: the
    // responder is player 1 here) casts no spell this turn -- its abilities, puts and tax payments stay. Central, so
    // every deck's menu obeys it (duelresp::DropLockedCasts).
    duelresp::DropLockedCasts(s, 1, menu);
}

static void ClearPrivatePins(GameState& s);

// NON-CLAIRVOYANT WINDOWS (docs/design/duel-proc-split-plan.md "The window split under NC"): a copy of `g` whose
// player `p`'s hidden zones are the canonical-order sample (Determinise under t_nc_canon: only WHICH cards are hidden
// and the seed matter) and whose private plan pins are cleared -- what the other side may know of `p`.
static GameState NcModelOf(const GameState& g, int p, std::uint64_t seed)
{
    GameState m = g;
    const bool saved = t_nc_canon;
    t_nc_canon = true;
    Determinise(m, p, seed);
    t_nc_canon = saved;
    // As PlayForecast's NC copy: a fetch / tutor shuffle inside the model does not land on the real post-shuffle order.
    nclib::RekeySalts(m, nclib::Mix(seed, 0x4E434D53ull));
    ClearPrivatePins(m);
    for (Permanent& pmt : m.battlefield)
    { if (pmt.owner_index == p) { wire::HideFaceDownCardIdentity(pmt.card); } }
    for (StackEntry& e : m.stack)
    {
        if (e.controller_index != p) { continue; }
        wire::ClearPrivateStackRiders(e);
        wire::HideFaceDownCardIdentity(e.source);
    }
    return m;
}

// The agreement metric's draw-step probe (log only; defined after FovForecast).
static void AgreeProbe(RespCtx& r, const GameState& s);

// Q9 (a): THE ACTIVE SIDE'S OWN PRIORITY at the after-blockers step of its real turn (CR 117.3b: the active player
// receives priority first), before the responder's window (USER 2026-12-22, Q9: "Vialing in the creature in combat if it
// is useful there"). X's options are opresp::ActivePuts (a lord put by an untapped Aether Vial). W3-R45 / R5: SEARCHED
// beside pass as an EXCHANGE rooted at X's own priority (ActivePutSpace: holder X, no pass made yet; X's menu = the puts,
// Y's menu empty here), X's decision minimising Y's whole-position score (FovForecast, zero-sum), pass first so it wins
// every tie. One act: a put is a special action that never uses the stack in the game, so Y gets no answer to it inside
// this decision (Cap2 limits; it is not a cap on a counter war). A leaf runs the creature SBA, resolves the declared
// combat (ResolveDeclaredCombat), then the scorer plays the rest of the turn and Y's next turns. Y's own response after X's put is the window that follows (not modelled in
// X's leaf: a stated approximation). Under X's nc the scorer's copy of Y is sampled (XBlindY). The Vial puts are not offered
// to a human active side (a stated gap). Returns true iff X acted.
struct ActivePutSpace final : exch::Space
{
    const std::vector<duelresp::Option>* opts = nullptr;
    const std::vector<int>* nums = nullptr;
    const std::vector<std::vector<int>>* rows = nullptr;
    const duelhook::PrioritySite* site = nullptr;
    const FovScorer* scorer = nullptr;
    RespCtx* r = nullptr;
    std::uint64_t seed = 0;
    int k = 1;
    void Menu(const GameState& x, const GameState* y, const exch::Node& n, std::vector<exch::OptPtr>& out) override
    {
        (void)x;
        (void)y;
        if (n.holder == 0 && n.acts == 0) { for (const duelresp::Option& o : *opts) { out.push_back(exch::Ref(o)); } }
    }
    void Sba(GameState& x, GameState* y, const exch::Node& n) override
    {
        (void)x;
        (void)y;
        (void)n;   // the leaf runs it, before the combat (the one-level search's order)
    }
    FovScore Leaf(const GameState& x, const GameState* y, const exch::Node& n) override
    {
        (void)y;
        (void)n;
        FovScore sum;
        const int me = x.active_player_index;
        for (int d = 0; d < k; ++d)
        {
            GameState probe = x;
            int resume = 0;
            {
                RevealLogPause pause;   // the probes' reveals are not the real game's
                (void)SbaKillDeadCreatures(probe, "a duel response");
                resume = ResolveDeclaredCombat(probe, *nums, site->declared_n, site->exalted_bonus, *rows);
            }
            Determinise(probe, me, FovDetSeed(seed, d));
            r->probe_owner_ops.clear();
            r->probe_after = duelhook::AfterResolve{};
            const FovScore f = (*scorer)(probe, resume, /*cast=*/false, d);
            if (d == 0) { sum = f; }
            else { sum.Add(f); }
        }
        return sum;
    }
};

// ON THE SPLIT ROUTE (Wave attack 912b4eec3) this runs inside the responder's window request on its scratch import of
// X (DuelSplit.inc: XInfo::x_own_windows -> RespCtx::x_win_mask); X's REAL hand is fetched into the scratch first
// (RespCtx::x_hand; X's own decision reads its own hand, as in-process), and X's change crosses back in the window
// reply's state patch. W3-OFF: the split's x_own_windows is opresp::ActiveWindows only (not OffTurnActiveWindows), so
// where W3-OFF's own-combat options exist the split still counts the named gap active_combat_split
// (NoteActiveCombatSplitGap, DuelSplit.inc: RemoteWindow / EmuWindow) -- PREMERGE-INT: unify and retire the gap.
// THE FADE-EXILE ANSWER TO BLOCKS (USER 2026-12-24: "With the combo active we should be attacking with at least Parallax
// Wave every turn."): X's options also hold opresp::ActiveBlockExiles -- its Parallax Wave exiling blockers (every
// subset within its counters), searched the same way; a HUMAN active side is asked for this one (duel_window). Returns true
// iff X acted.
static bool ActiveAfterBlockersPut(RespCtx& r, GameState& s, const duelhook::PrioritySite& site)
{
    if (site.window != duelhook::Window::AfterBlockers || (r.x_win_mask & duelhook::WindowBit(site.window)) == 0)
    { return false; }
    if (site.atk_idx == nullptr || site.atk_idx->empty()) { return false; }
    HumanSide* const human = HumanActive(&r);
    std::vector<duelresp::Option> opts;
    {
        RevealLogPause pause;   // built on the real state but only read
        if (human == nullptr)   // the Vial puts and W3-OFF's Maze / removal / pinger: not offered to a human (gap)
        {
            opresp::ActivePuts(s, site, opts);
            opresp::OffTurnActiveOptions(s, site, opts);   // W3-OFF: Maze on our attacker, removal / a pinger at a blocker
        }
        opresp::ActiveBlockExiles(s, site, opts);   // the fade-exile answer to blocks (USER 2026-12-24)
        opresp::ReaperActiveOptions(s, site, opts);   // Gorgons: Reaper of the Wilds' deathtouch (human included)
        opresp::ActiveCombatPartnerExiles(s, site, opts);   // Gorgons: Sisters' {B}{G} exiles (a human is asked too)
        opresp::GuardActiveOptions(s, site, opts);   // WK-D1: Dauntless Bodyguard for our blocked chosen attacker (human too)
    }
    if (opts.empty()) { return false; }
    // A HUMAN active side picks its own answer (the duel human channel; "pass" first and the default).
    if (human != nullptr)
    {
        HumanAsk a;
        a.type = "duel_window";
        a.prompt = "Your attackers are blocked (after-blockers, before combat damage). Use an ability?";
        a.extra_json = std::string("\"window\": \"") + duelhook::WindowName(site.window) + "\"";
        a.options.push_back(HumanOption{ "Pass", {} });
        for (const duelresp::Option& o : opts) { a.options.push_back(HumanOption{ o.label, {} }); }
        const int pick = std::clamp(human->Ask(a), 0, static_cast<int>(opts.size()));
        if (r.log)
        {
            r.lines.push_back(std::string("active after-blockers (human): ")
                              + (pick == 0 ? std::string("pass") : opts[static_cast<std::size_t>(pick - 1)].label)
                              + " [options=" + std::to_string(opts.size()) + "]");
        }
        if (pick == 0) { return false; }
        opts[static_cast<std::size_t>(pick - 1)].pay_active(s);
        (void)SbaKillDeadCreatures(s, "a duel response");
        return true;
    }
    // The split: X's real hand into the scratch before X's own search (in-process the real hand is already there).
    if (r.x_hand && !r.x_hand_known) { r.x_hand(s); }
    std::vector<int> nums;
    for (int i : *site.atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const std::vector<std::vector<int>> none(nums.size());
    const std::vector<std::vector<int>>& rows = site.blocks != nullptr ? *site.blocks : none;
    // 8 + 7: the window count before ChainCopy was added (kept, so this decision's seed did not move).
    r.win_seed = FovSeed(r, s, 8 + 7, static_cast<std::uint64_t>(r.gw_windows));
    r.resolve_stack_first = false;
    const FovScorer scorer = ScorerFor(r);
    ActivePutSpace sp;
    sp.opts = &opts;
    sp.nums = &nums;
    sp.rows = &rows;
    sp.site = &site;
    sp.scorer = &scorer;
    sp.r = &r;
    sp.seed = r.win_seed;
    sp.k = FovK(r);
    exch::Exchange ex(sp, exch::Limits::Cap2());
    const exch::Node root = exch::RootNode(/*holder=*/0, /*passes=*/0);
    RespSearchResult ax;
    {
        const XBlindY blind(r, r.win_seed);
        const ScopedPriceCfg price(r, r.x_cfg, /*on=*/true);   // D4: X's decision, X's price (R5)
        r.fc_n = ex.CountLeaves(s, nullptr, root);
        const exch::Result er = ex.Search(s, nullptr, root);
        ax.x = er.best;   // [pass, puts...]: the old answer numbering
        ax.scored = er.scored;
        duelcensus::OnExchange(static_cast<int>(site.window), er.max_level, er.scored, er.transposed);
    }
    r.gw_scored += ax.scored;
    if (r.log)
    {
        r.lines.push_back(std::string("active after-blockers: ")
                          + (ax.x == 0 ? std::string("pass") : opts[static_cast<std::size_t>(ax.x - 1)].label)
                          + " [options=" + std::to_string(opts.size()) + " leaves=" + std::to_string(ax.scored) + "]");
    }
    if (ax.x == 0) { return false; }
    // The real path: X's put, Y's pass (forced: no menu), to the leaf; then the creature SBA (as the leaf ran it).
    {
        exch::Node rn = root;
        ex.Follow(s, nullptr, rn, { ax.x });
    }
    (void)SbaKillDeadCreatures(s, "a duel response");
    return true;
}

static bool GenericWindowY(GameState& s, duelhook::PrioritySite& site);

// W3-TRIG: THE CONTINUATION OF AN S1 TRIGGER POINT on a window probe `g` (a copy of X's state at the point, the chosen
// response applied): the trigger itself, then the rest of X's turn. A NATIVE cast trigger (site.kind CastTrigger) was
// popped from the stack before the point opened (GameEngine::ResolveStack's local `entry`), so unless the exchange
// countered it, it goes back on top -- above its spell, which is still on the probe's stack -- and the scorer resolves
// the stack first (RespCtx::resolve_stack_first must be true for a CastTrigger point). An INLINE trigger's effect is
// engine code that runs after the point returns; the probe cannot re-enter it, so the probe resumes after it (a stated
// approximation of the scorer: a response that only changes how that one inline trigger resolves is scored without
// the trigger in either line; the real game is exact). Returns the GameEngine::ResumeAt to continue from.
// Called by W3-R3's GenericWindowY continuation (`if (s1) { return TrigContinuation(g, site, countered); }`) once R3
// lands; on the base no S1 point opens a window, so nothing calls it yet.
[[maybe_unused]] static int TrigContinuation(GameState& g, const duelhook::PrioritySite& site, bool countered)
{
    if (site.kind == duelhook::PrioritySite::Kind::CastTrigger && site.object != nullptr && !countered)
    { g.stack.push_back(*site.object); }
    return FovResumeAfter(g);
}

// THE REPLAY'S ATTACK DECLARATION BEFORE THE AFTER-ATTACKERS WINDOW (set8 fix, burn group item 2; log only). The DECLARE_ATTACK
// step was written by CombatResponse / BlockHook, which run AFTER this window (GameEngine: t_priority's after-attackers
// window first, then t_combat_response), from the attacker list the window LEFT. An attacker the responder killed here
// was missing from the declaration, so the trace read as if it never attacked and as if the responder had shot a
// creature at home: S8__EE__MBurn__02 r5 (seq 79-80) -- Enchanted Evening attacked with Enchantress's Presence AND the
// Opalescence-animated Oblivion Ring, Burn's Bolt killed the attacking O-Ring (returning its Swiftspear), and the step
// said "attacks with Enchantress's Presence" while the window line said "Lightning Bolt -> Oblivion Ring [options=2]"
// (options counts the menu WITHOUT pass: the two Bolt targets, both attackers). The menu was right; the record was
// late. Now the declaration is recorded as the window opens, on the board as declared (ReplayRec::Attackers' own
// attack_open guard keeps it once per combat, so the later calls are no-ops; responses already queued from earlier
// windows are flushed first, so the step order stays the game's). Nothing here reaches play or a digest.
static void RecordDeclaredAttackers(const GameState& s, const duelhook::PrioritySite& site)
{
    if (t_rec == nullptr || site.kind != duelhook::PrioritySite::Kind::Window
        || site.window != duelhook::Window::AfterAttackers || site.atk_idx == nullptr || site.atk_idx->empty())
    { return; }
    t_rec->FlushResp();
    t_rec->Attackers(s, *site.atk_idx);
}

bool GenericWindow(GameState& s, duelhook::PrioritySite& site)
{
    RecordDeclaredAttackers(s, site);   // log only (see above)
    bool x_acted = false;
    if (RespCtx* rp = t_resp; rp != nullptr && &s == rp->real && site.kind == duelhook::PrioritySite::Kind::Window
        && !duelhook::TurnOver())
    { x_acted = ActiveAfterBlockersPut(*rp, s, site); }
    const bool y_acted = GenericWindowY(s, site);
    return x_acted || y_acted;
}

static bool GenericWindowY(GameState& s, duelhook::PrioritySite& site)
{
    RespCtx* rp = t_resp;
    // TELEPATHY (duel-nc.md 7.8): while Y sees X's hand, every card in it at a priority point is seen and stays known. The turn
    // start and turn end marks alone forget a card X drew this turn when the revealer leaves later in the same turn (a
    // Calming Verse on Y's Telepathy: its after-cast window comes before it resolves). RunDuel installs the hook for
    // this whenever X's hand is revealed; with Y's window mask empty a legacy window returns below.
    if (rp != nullptr && &s == rp->real && rp->x_cfg != nullptr && rp->x_cfg->nc) { MarkRevealedHand(s, s.active_player_index); }
    // S1 points (C9, duel-control-response-architecture.md 3.9): an exchange opens there only for a responder whose
    // DuelExchangeMenu names the point's kind (Responder::DuelExchangeKinds; 0 for every deck today, so they stay closed).
    const bool s1 = site.kind != duelhook::PrioritySite::Kind::Window;
    // STAGE2-DELVER C3: and where Y's trigger mask names it (RespCtx::trig_mask, opresp::TriggerWindowKinds read on Y's
    // state before X's turn: a castable Sublime Epiphany) -- the W3-TRIG design's "DuelExchangeKinds() | trig_mask",
    // whose trig_mask half was never read in-process (only the split's GAP notes read it).
    if (s1 && (rp == nullptr || rp->y_menu == nullptr
               || ((rp->y_menu->DuelExchangeKinds() | rp->trig_mask) & duelresp::KindBit(site.kind)) == 0))
    { return false; }
    // THE AGREEMENT METRIC (log only, MTG_DUEL_AGREE): at X's draw step, Y's model of X plays X's main phases out.
    if (AgreeOn() && rp != nullptr && &s == rp->real && rp->x_acts != nullptr && site.window == duelhook::Window::DrawStep
        && !duelhook::TurnOver())
    { AgreeProbe(*rp, s); }
    // Duel sweep 9: a HUMAN responder's public log gets the spell the active side cast (public: it is on the stack),
    // whether or not the window below offers it anything (or the human has a menu at all). Zone diffs alone missed a
    // spell that came and went in one half (Emrakul cast twice, the second dying to the legend rule) and every instant
    // or sorcery.
    if (HumanSide* const hy = HumanResponder(rp); hy != nullptr && &s == rp->real && !duelhook::TurnOver()
        && site.window == duelhook::Window::AfterCast && site.spell != nullptr)
    { hy->NotePublic(s, "cast " + site.spell->source.m_name.str()); }
    // nowindow diagnostic (MTG_DUEL_FETCH_RESP_TRACE, DEFAULT OFF, log only): every after-cast window on the real state,
    // with the gates below -- a responder menu, the window bit in Y's mask, and whether the menu reads the public copy.
    if (opresp::FetchResponseTraceOn() && rp != nullptr && &s == rp->real && site.window == duelhook::Window::AfterCast
        && site.spell != nullptr)
    {
        std::fprintf(stderr, "[fetch-resp] window after-cast spell=%s carrier='%s' y_menu=%d owner=%d win_mask_aftercast=%d"
                             " y_nc=%d turn_over=%d\n",
                     site.spell->source.m_name.str().c_str(), site.spell->tutor_target.c_str(), rp->y_menu != nullptr ? 1 : 0,
                     rp->owner != nullptr ? 1 : 0, (rp->win_mask & duelhook::WindowBit(site.window)) != 0 ? 1 : 0,
                     rp->y_cfg != nullptr && rp->y_cfg->nc ? 1 : 0, duelhook::TurnOver() ? 1 : 0);
    }
    const bool chain_copy = site.window == duelhook::Window::ChainCopy;   // the driver's menu: no provider needed
    if (rp == nullptr || &s != rp->real || (rp->y_menu == nullptr && !chain_copy) || rp->owner == nullptr) { return false; }
    if (duelhook::TurnOver()) { return false; }   // the game already ended in an earlier window
    if (!s1 && (rp->win_mask & duelhook::WindowBit(site.window)) == 0) { return false; }
    RespCtx& r = *rp;
    using duelresp::Option;
    // The responder must enumerate from the same information set it scores.
    // In particular, a face-down spell's real synthesized name and a pending
    // resolution pin cannot decide whether a counter option is offered.
    HumanSide* const human_x = HumanActive(&r);
    const bool y_blind = (r.y_cfg != nullptr && r.y_cfg->nc) || human_x != nullptr;
    GameState xd;
    duelhook::PrioritySite public_site = site;
    StackEntry public_spell;
    const GameState* menu_active = &s;
    const duelhook::PrioritySite* menu_site = &site;
    if (y_blind)
    {
        xd = NcModelOf(s, s.active_player_index,
                       FovSeed(r, s, 8 + static_cast<int>(site.window), static_cast<std::uint64_t>(r.gw_windows)) ^ 0x4E43584Dull);
        menu_active = &xd;
        if (site.spell != nullptr)
        {
            public_spell = *site.spell;
            wire::ClearPrivateStackRiders(public_spell);
            wire::HideFaceDownCardIdentity(public_spell.source);
            public_site.spell = &public_spell;
        }
        menu_site = &public_site;
    }
    std::vector<Option> menu;
    GameState own;
    if (!s1) { BuildWindowMenu(r, *menu_active, *menu_site, own, menu); }
    else
    {
        // W3-R3: an S1 point's root menu is the responder's DuelExchangeMenu with object 0 = the trigger (no level-1
        // window shape: a deck's DuelResponseMenu is never asked at a point it did not name as a window).
        RevealLogPause pause;
        const ScopedSideFlags responder_levers(r.y_cfg);
        own = *r.owner;
        (void)ApplyResponses(own, r, [&r](const GameState& g, const std::vector<int>& c) { return FovPitch(r, g, c); });
        duelresp::ExchangeCtx xc;
        xc.window = site.window;
        xc.site = menu_site;
        xc.active = menu_active;
        xc.owner = &own;
        xc.human = HumanResponder(&r) != nullptr;
        duelresp::ExchangeCtx::Item it;
        if (const StackEntry* e = menu_site->object)
        {
            it.obj = duelresp::Option::Obj::Triggered;
            it.def = CardDatabase::Instance().LookupCached(e->source);
            it.number = e->source.m_number;
            it.label = e->source.m_name.str();
        }
        xc.stack.push_back(std::move(it));
        r.y_menu->DuelExchangeMenu(xc, menu);
    }
    duelcensus::OnWindow(static_cast<int>(site.window), !menu.empty());   // WP-S0 census (logging only; null when off)
    if (menu.empty()) { return false; }
    if (!r.wave_all.empty()) { SyncWaveProjections(s, r); }   // WP10b: exact Wave counters for the closures below
    // X's REAL hand (W3-R9: the one-level window's precomputed answer lists went with the cap-2 path; every X menu is
    // built at its node by WindowSpace). In-process the state holds it; in the split (RespCtx::x_hand, the responder's
    // scratch of X) it is fetched into the scratch before the first search or decision that may read it: Y's root search
    // when nc is off (the joint read), otherwise X's first real decision -- under nc Y's root choice is fixed by then, so
    // Y never reads X's real hand. A HUMAN active side is always modelled so (y_blind): its hand is never read by Y.
    bool have_hand = false;
    auto real_hand = [&]
    {
        if (have_hand) { return; }
        have_hand = true;
        if (r.x_hand) { r.x_hand(s); }
    };
    // WP10e: the spell's permanent targets by card number (Option::remap_spell_targets re-finds them after an option that
    // moved other permanents); `remap_now` carries the applied path's flag from `finalize` to the continuation.
    std::vector<int> tgt_nums;
    if (site.spell != nullptr)
    {
        for (const Target& t : site.spell->targets)
        {
            const bool perm = t.type == Target::Type::Permanent && t.permanent_index >= 0
                           && t.permanent_index < static_cast<int>(s.battlefield.size());
            tgt_nums.push_back(perm ? s.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number : 0);
        }
    }
    bool remap_now = false;
    std::vector<int> drop_now;   // Option::drop_spell_targets of the applied path (finalize -> the continuation)
    auto remap = [&tgt_nums, &drop_now](StackEntry& e, const GameState& g)
    {
        for (std::size_t k = 0; k < e.targets.size() && k < tgt_nums.size(); ++k)
        {
            if (tgt_nums[k] == 0) { continue; }
            if (std::find(drop_now.begin(), drop_now.end(), tgt_nums[k]) != drop_now.end())
            { e.targets[k].permanent_index = -1; continue; }   // it left; a return with the same number is a new object
            bool found = false;
            for (std::size_t i = 0; i < g.battlefield.size(); ++i)
            {
                if (g.battlefield[i].card.m_number == tgt_nums[k])
                { e.targets[k].permanent_index = static_cast<int>(i); found = true; break; }
            }
            if (!found) { e.targets[k].permanent_index = -1; }   // the response destroyed this target (CR 608.2b)
        }
    };
    // W3-R3: THE WINDOW'S OUTPUTS of an exchange path (the tail of the one-level window's apply_pair), on a leaf's probe
    // or on the real state after the real path: the spell's targets to re-find or drop, the countered spell moved to its
    // zone, the projections the path put onto X's battlefield (WP10c: RespCtx::added_perms), and the life X lost to Y's
    // objects (RespCtx::x_window_dmg). The exchange itself (DuelExchange.h) applied the closures in apply_pair's order and
    // ran the creature SBA. Returns whether the window's spell is countered.
    std::vector<int> root_proj;   // Y's projections on the window's battlefield (apply_pair's `before`)
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 1 && IsProjection(p.card.m_number)) { root_proj.push_back(p.card.m_number); } }
    auto finalize = [&](GameState& g, const exch::Node& n, std::vector<std::pair<int, bool>>* added, int* x_dmg) -> bool
    {
        remap_now = n.fin.remap;
        drop_now = n.fin.drop;
        if (n.fin.departures)
        {
            const std::vector<int>& departed = n.fin.departed;
            drop_now.erase(std::remove_if(drop_now.begin(), drop_now.end(), [&g, &departed](int num)
            {
                return std::find(departed.begin(), departed.end(), num) == departed.end()
                    && std::any_of(g.battlefield.begin(), g.battlefield.end(),
                                   [num](const Permanent& p) { return p.card.m_number == num; });
            }), drop_now.end());
        }
        const bool spell_countered = n.fin.countered && site.window == duelhook::Window::AfterCast && site.spell != nullptr;
        if (spell_countered) { (void)ctrlinject::MoveCounteredSpell(g, *site.spell, n.fin.obj0_dest); }
        if (added != nullptr && n.next_ord > 1)
        {
            for (const Permanent& p : g.battlefield)
            {
                if (p.controller_index != 1 || !IsProjection(p.card.m_number)) { continue; }
                if (std::find(root_proj.begin(), root_proj.end(), p.card.m_number) != root_proj.end()) { continue; }
                added->emplace_back(p.card.m_number, p.tapped);
            }
        }
        if (x_dmg != nullptr) { *x_dmg += n.fin.x_dmg; }
        return spell_countered;
    };
    std::vector<int> nums;
    if (site.atk_idx != nullptr)
    { for (int i : *site.atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); } }
    BlockCtx* b = r.block;
    auto cont = [&](GameState& g, bool spell_countered) -> int
    {
        using RA = GameEngine::ResumeAt;
        // W3-R3: an S1 point's exchange resumes the current step after the trigger (a stated approximation, as the
        // after-cast window's; the engine site reads site.countered for the trigger itself).
        if (s1) { return FovResumeAfter(g); }
        switch (site.window)
        {
            case duelhook::Window::BeginCombat:
                return static_cast<int>(RA::Combat);
            case duelhook::Window::AfterAttackers:
            {
                const std::vector<std::pair<int, int>> live = LiveWavesR(g, r);
                int wave_left = 0;
                for (const auto& w : live) { wave_left += w.second; }
                const Blocks mode = b != nullptr ? b->mode : Blocks::None;
                return ResolveRestOfCombat(g, nums, site.declared_n, site.exalted_bonus, wave_left, mode,
                                           b != nullptr && b->unlimited, b != nullptr ? &b->prune : nullptr, &live, {});
            }
            case duelhook::Window::AfterBlockers:
            {
                const std::vector<std::vector<int>> none(nums.size());
                return ResolveDeclaredCombat(g, nums, site.declared_n, site.exalted_bonus,
                                             site.blocks != nullptr ? *site.blocks : none);
            }
            case duelhook::Window::EndStep:
                return FovResumeAfter(g);
            case duelhook::Window::AfterCast:
            case duelhook::Window::EtbTrigger:   // WP10e: the spell then resolves, its creature entering
                if (!spell_countered && site.spell != nullptr)
                {
                    g.stack.push_back(*site.spell);
                    if (remap_now) { remap(g.stack.back(), g); }
                    DropPinTargets(g.stack.back(), drop_now);
                }
                return FovResumeAfter(g);
            case duelhook::Window::DrawStep:
                return static_cast<int>(GameEngine::ResumeAt::Main1);   // WP10d: the first main phase comes next
            case duelhook::Window::ChainCopy:
                // The rest of the resolving spell's stack, then the current phase (the scorer's after-cast shape). A
                // stated approximation: the resolving original is in no zone of the probe (it reaches its owner's
                // graveyard in the real game once the chain is done).
                return FovResumeAfter(g);
        }
        return FovResumeAfter(g);
    };
    // W3-R3: THE EXCHANGE (DuelExchange.h, duel-control-response-architecture.md 3.1-3.10). Its space (WindowSpace)
    // holds the window's menus, its leaf the window's continuation and scorer. W3-R45 / R5 uncapped it for engine sides;
    // W3-R9 for EVERY side: a HUMAN decider is asked at each of its nodes (duel_priority and the choice-node prompts,
    // exch::AskHumanAt), so the cap-2 path that kept a window with a human side at the one-level shape is deleted.
    WindowSpace wsp;
    wsp.r = &r;
    wsp.site = &site;
    wsp.menu = &menu;
    wsp.owner_view = &own;
    wsp.k_dets = FovK(r);
    wsp.etb_after = site.spell != nullptr && site.window == duelhook::Window::EtbTrigger
        && std::any_of(menu.begin(), menu.end(), [](const Option& o) { return static_cast<bool>(o.after_resolve); });
    wsp.finalize_cont = [&](GameState& g, const exch::Node& n) -> int
    {
        r.probe_added_perms.clear();   // WP10c (cand11): the leaf's own projections
        return cont(g, finalize(g, n, &r.probe_added_perms, nullptr));
    };
    // UNCAPPED (Limits::Uncapped: stacking, re-priority, SBA after each resolution, Y's state tracked, per-decider
    // pricing) with depth waves (decide_uncapped below). Each decision counts its own leaves (decide_uncapped), on its own
    // states and admitted waves; a human's decision is asked, never priced.
    exch::Exchange ex(wsp, exch::Limits::Uncapped());
    if (!y_blind) { real_hand(); }   // nc off: Y's root search reads X's real zones (the joint read)
    const FovCpuMark m(r);
    const WinPoolScope wpool(r, "generic");   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
    r.win_seed = FovSeed(r, s, 8 + static_cast<int>(site.window), static_cast<std::uint64_t>(r.gw_windows));
    r.fc_n = 1;
    r.resolve_stack_first = site.window == duelhook::Window::AfterCast || site.window == duelhook::Window::EtbTrigger
                         || chain_copy;
    r.hold_eot_after = site.window != duelhook::Window::EndStep;   // W3-HOLD H4
    struct HoldEotReset { bool& f; ~HoldEotReset() { f = false; } } hold_eot_reset{ r.hold_eot_after };   // any exit
    const FovScorer scorer = ScorerFor(r);
    wsp.scorer = scorer;
    wsp.seed = r.win_seed;
    // ALWAYS-SWEEP (USER 2026-12-11 Q2: "Always sweep makes sense for any opponent creatures."; 2026-12-09: "always
    // sweeping creatures immediately upon combo availability and when new creatures enter is possibly the best option."):
    // a USER-owned PRUNE of the hold, read from the RESPONDER's duel provider (DuelAlwaysSweepsCreatures; Enchanted
    // Evening). While the active side controls a creature the responder's Wave can target (checked here, on the active
    // side's real state: the responder is its non-active player), a window whose menu holds the loop sweep
    // (Option::wins_ties, EE's WP10e Parallax Wave + Opalescence loop) takes it UNSEARCHED: the hold is pruned. Without
    // such a creature the window stays searched (pass offered). Never for a human responder: the person decides. The
    // other side's answer to it stays X's own searched decision (stage 2 below; no deck answers the loop today).
    int force_y = 0;
    if (HumanResponder(&r) == nullptr && ResolveProvider(own).DuelAlwaysSweepsCreatures()
        && OpponentHasWaveTargetCreature(s, 1 - s.active_player_index))
    {
        for (std::size_t y = 0; y < menu.size(); ++y)
        {
            if (menu[y].wins_ties) { force_y = static_cast<int>(y) + 1; break; }
        }
    }
    const bool forced_sweep = force_y > 0;
    // SEVERAL sweep variants (EE's loop sweep, and the sweep followed by a Wave save of what the spell would remove:
    // USER 2026-12-12, "The combo can be used defensively"): the hold stays pruned, but WHICH sweep is searched -- every
    // wins_ties option is a candidate, pass and the unflagged options score below every leaf. One variant: taken
    // unsearched as before.
    const bool sweep_choice = forced_sweep
        && std::count_if(menu.begin(), menu.end(), [](const Option& o) { return o.wins_ties; }) > 1;
    wsp.sweep_choice = sweep_choice;
    RespSearchResult res;
    HumanSide* const human_y = HumanResponder(&r);
    // W3-R45 / R5: ONE REAL DECISION of the uncapped exchange at node `n` (the real path's node; x = s, y = ys there),
    // searched by its DECIDER (3.7): priced by its settings (D4, ScopedPriceCfg), its own depth waves admitted first.
    // nc on for the decider: K samples (its fov_k) of the OTHER side's hidden zones (NcModelOf: X's hand for Y's decision,
    // Y's hand for X's), each sample scoring its own determinisation (WindowSpace::det_only), combined by exch::Combine
    // (per-key sums; one sample = Search). nc off: one search on the real states, every determinisation. Returns the
    // decider's Cands index (0 = pass / the choice's default). Pass is always candidate 0 (Exchange::Cands).
    // W3-R9: an ENGINE decision against a HUMAN is always made on its model of the human's hidden zones (USER Q5,
    // duel-control-response-architecture.md section 10): X's decisions sample Y's hand when Y is human whatever X's nc
    // (and the scorer's copy of Y is sampled too: XBlindY's force), as Y's decisions sample X's when X is human (y_blind).
    GameState ys = own;   // Y's state along the real path (the tracked owner state; Y's real state takes rn.yops later)
    int dec_no = 0;
    std::vector<std::string> path_labels;              // the real path's acts after Y's root act (the log line)
    std::vector<std::string> path_zero_choices;        // log only (s8fix-burn2 3a): choice nodes that took option 0
    std::vector<std::pair<int, std::string>> path_events;   // ...by decider (0 = X, 1 = Y), for a human's play events
    int waves_max = 0;
    auto admit_waves = [&](const GameState& x0, const GameState& y0, const exch::Node& n, const SideConfig* dcfg,
                           bool unlimited)
    {
        const int b = dcfg != nullptr ? dcfg->PlayBudgetMs() : 0;
        const double share = (unlimited || b <= 0) ? 0.0
                           : static_cast<double>(b) / (2.0 * std::max(1, dcfg->fov_turns));
        const int k = exch::AdmitWaves(ex, x0, &y0, n, share, static_cast<double>(ExchLeafFloorMs()));
        waves_max = std::max(waves_max, k);
    };
    auto decide_uncapped = [&](const exch::Node& n, const exch::RootRules& rr, RespSearchResult* info) -> int
    {
        const int dec = exch::Decider(n);
        const SideConfig* dcfg = dec == 1 ? r.y_cfg : r.x_cfg;
        const bool nc = dec == 1 ? y_blind : ((r.x_cfg != nullptr && r.x_cfg->nc) || human_y != nullptr);
        const int kd = dcfg != nullptr ? std::max(1, dcfg->fov_k) : 1;
        const std::uint64_t dseed = r.win_seed ^ (0x9E3779B97F4A7C15ull * static_cast<std::uint64_t>(++dec_no));
        const ScopedPriceCfg price(r, dcfg, ex.limits().price_by_decider);
        wsp.k_dets = kd;
        auto sample = [&](int k, GameState& xk, GameState& yk)
        {
            xk = s;
            yk = ys;
            if (!nc) { return; }
            const std::uint64_t sk = dseed + 0x632BE59BD9B4E019ull * static_cast<std::uint64_t>(k + 1);
            if (dec == 1) { xk = NcModelOf(s, s.active_player_index, sk ^ 0x4E43584Dull); }
            else { yk = NcModelOf(ys, 0, sk ^ 0x4E43594Dull); }
        };
        std::vector<exch::Result> per;
        const int samples = nc ? kd : 1;
        for (int k = 0; k < samples; ++k)
        {
            GameState xk, yk;
            sample(k, xk, yk);
            if (k == 0) { admit_waves(xk, yk, n, dcfg, dec == 1 && r.unlimited); }
            // X's nc: the scorer's copy of Y is sampled too (XBlindY), with this sample's seed.
            std::optional<XBlindY> blind;
            if (dec == 0)
            { blind.emplace(r, dseed + 0x632BE59BD9B4E019ull * static_cast<std::uint64_t>(k + 1), human_y != nullptr); }
            wsp.det_only = nc ? k : -1;
            r.fc_n = ex.CountLeaves(xk, &yk, n);
            per.push_back(ex.Search(xk, &yk, n, rr));
            duelcensus::OnExchange(static_cast<int>(site.window), per.back().max_level, per.back().scored,
                                   per.back().transposed);
        }
        wsp.det_only = -1;
        const exch::Result er = exch::Combine(per, rr, dec == 1);
        if (info != nullptr)
        {
            info->scored += er.scored;
            info->demoted = er.demoted;
            info->untap_tie = er.untap_tie;
            info->best_score = er.best_score;
            info->pass_score = er.pass_score;
            // LOG ONLY: the decider's best candidate other than pass (Y maximises, X minimises; ties: the earlier).
            info->has_alt = false;
            for (std::size_t k = 1; k < er.vals.size(); ++k)
            {
                const FovScore& v = er.vals[k];
                if (!info->has_alt || (dec == 1 ? info->alt_score < v : v < info->alt_score))
                { info->alt_score = v; info->has_alt = true; }
            }
        }
        return er.best;
    };
    // W3-R9: ONE REAL DECISION of a HUMAN decider at node `n` (DuelExchange.h AskHumanAt: duel_priority at a priority
    // node -- pass first, its acts, and a flattened resolution choice as a second prompt after pass -- or the choice
    // node's own prompt type). A human RESPONDER is asked in the active side's live state (`active`: the frame shows the
    // window's board, the human's own permanents relabelled), as duel_window was; a human ACTIVE side without one, so the
    // ask crosses the split (RemoteHuman), as duel_answer did. Returns the Cands index of `cs`.
    auto ask_human = [&](HumanSide& h, int asked, const exch::Node& n, const std::vector<exch::Cand>& cs) -> int
    {
        exch::AskDecor d;
        d.active = asked == 1 ? &s : nullptr;
        const StackEntry* const obj = site.spell != nullptr ? site.spell : site.object;
        d.obj0_present = obj != nullptr;
        if (obj != nullptr)
        {
            const std::string what = obj->source.m_name.str();
            d.obj0_name = what;
            d.obj0_num = FrameNumber(obj->source.m_number);
            // Duel sweep 11: name what the window responds to (a spell cast, an enters trigger). Public: it was cast.
            d.extra_json = std::string("\"spell\": ") + wire::json(what).dump() + ", \"spell_num\": "
                         + std::to_string(FrameNumber(obj->source.m_number));
            if (n.acts == 0 && n.pend.kind == exch::Pending::Kind::None)
            { d.prompt = std::string("Respond at ") + duelhook::WindowName(site.window) + " (" + what + ")?"; }
        }
        else if (n.acts == 0 && n.pend.kind == exch::Pending::Kind::None)
        { d.prompt = std::string("Respond at ") + duelhook::WindowName(site.window) + "?"; }
        return exch::AskHumanAt(ex, h, site.window, s, &ys, n, cs, asked, d);
    };
    // Y's ROOT decision: asked of a human responder (its menu unpruned: MenuCtx::human), else searched with the root
    // rules (race ties, the ALWAYS-SWEEP tie winners; the forced sweep is taken unsearched -- never for a human). X's
    // decisions, and every later one, follow on the real path (below), each its own search or ask.
    if (human_y != nullptr)
    {
        // (Cands pauses the reveals of its own look-ahead copies; the ask itself is not paused: the human's frame.)
        const std::vector<exch::Cand> rc = ex.Cands(s, &ys, exch::RootNode());
        res.y = rc.size() > 1 ? ask_human(*human_y, 1, exch::RootNode(), rc) : 0;
    }
    else if (forced_sweep && !sweep_choice) { res.y = force_y; }
    else
    {
        exch::RootRules rr;
        rr.race_ties = RaceTies(r);
        rr.wins_ties = [&menu](int act) { return act >= 0 && menu[static_cast<std::size_t>(act)].wins_ties; };
        // s12fix-levers #42 (MTG_DUEL_ENDSTEP_USE_TIE, DEFAULT OFF; a USER tie-break question; set11 F1: mVIAL
        // Cyclone__Merfolk__01 r5 seq69 kept pass over Aether Vial -> Vodalian Hexcatcher on a race tie and lost the
        // activation; cIW's deferred Brainstorm declined 3 times): at the active side's END STEP only, an option that
        // spends only what our untap restores wins an exact race-key tie with pass (exch::RootRules::untap_use).
        bool untap_tie_on = false;
        if (site.window == duelhook::Window::EndStep)
        {
            const ScopedSideFlags responder_levers(r.y_cfg);   // the responder's decision reads its own levers
            untap_tie_on = EndStepUseTieOn();
        }
        if (untap_tie_on)
        {
            rr.untap_use = [&menu](int act)
            { return act >= 0 && act < static_cast<int>(menu.size()) && menu[static_cast<std::size_t>(act)].untap_restored; };
        }
        res.y = decide_uncapped(exch::RootNode(), rr, &res);
    }
    res.x = 0;
    r.resolve_stack_first = false;
    r.hold_eot_after = false;   // W3-HOLD H4
    r.probe_added_perms.clear();
    ++r.gw_windows;
    r.gw_scored += res.scored;
    (void)m;
    if (r.log)
    {
        const std::string what = res.y == 0 ? std::string("pass") : menu[static_cast<std::size_t>(res.y - 1)].label;
        r.lines.push_back(std::string("window ") + duelhook::WindowName(site.window) + ": " + what + " [options="
                          + std::to_string(menu.size()) + " leaves=" + std::to_string(res.scored)
                          + (res.demoted != 0 ? " race-tie kept pass" : "")
                          + (res.untap_tie != 0 ? " end-step untap-use tie taken" : "")
                          + (forced_sweep ? (sweep_choice ? " always-sweep forced (variant searched)"
                                                          : " always-sweep forced") : "")
                          // cand11 (log only): a wins_ties option (EE's WP10e loop sweep) was on the menu, so a pass
                          // here is a window where the loop was live and the responder held.
                          + (std::any_of(menu.begin(), menu.end(), [](const Option& o) { return o.wins_ties; })
                                 ? " tie-winner-offered" : "")
                          + " keys " + KeysOf(res.pass_score) + "->" + KeysOf(res.best_score)
                          // LOG ONLY: what a pass passed over (the best other candidate's keys), so a pass no longer
                          // reads as a tie with the option (set8 review G3 seq 29).
                          + (res.y == 0 && res.has_alt ? " best-alt " + KeysOf(res.alt_score) : std::string()) + "]");
        // W3-R3 census line (log only, and only with the census on: the existing logs stay byte-identical).
        if (duelcensus::Enabled())
        {
            r.lines.push_back(std::string("[duel-exch] window ") + duelhook::WindowName(site.window)
                              + " cap=0 leaves=" + std::to_string(res.scored));
        }
    }
    AgreeNote(r, std::string("window ") + duelhook::WindowName(site.window), res.best_score,
              res.y == 0 ? std::string("pass") : menu[static_cast<std::size_t>(res.y - 1)].label);
    if (res.y == 0) { return false; }
    // The choice, in X's real state; Y's side of it queued for Y's state.
    // In-process, this window runs on X's thread, which has no human event sink when Y is the human
    // responder. The split runs the same real choice on Y's thread. Capture the committed pair in
    // both routes and carry its events back to the human history; searched copies stay paused.
    std::vector<PlayEvent> responder_events;
    HumanSide* const event_human = HumanResponder(&r);
    bool pair_countered;
    exch::Node rn = exch::RootNode();   // the real path's node: its Y-side ops and chain outcome are read below
    {
        struct EventSinkScope
        {
            std::vector<PlayEvent>* saved = g_play_event_sink;
            EventSinkScope(HumanSide* human, std::vector<PlayEvent>& events)
            { if (human != nullptr) { g_play_event_sink = &events; } }
            ~EventSinkScope() { g_play_event_sink = saved; }
        } event_sink(event_human, responder_events);
        // W3-R45 / R4: the real path ONE STEP AT A TIME (Exchange::Follow's walk), so that in the split each step's
        // change to the active side's library goes to its real state (WindowXLibSync, window_x_op) before the next step
        // -- and the window's own output (Memory Lapse putting the countered spell on top) after `finalize`.
        // W3-R45 / R5: every decision after Y's root act is searched HERE, by its decider, on the real path's states at
        // that node (decide_uncapped) -- the line is played one decision at a time, never read off a stale principal
        // variation, so a deeper decision sees what the earlier steps really did (a real draw in the split).
        // W3-R9: a HUMAN decider is ASKED at each of its nodes instead (ask_human); the engine side's decisions around
        // it stay searched. A node with nothing but pass is never asked (the auto-pass: no legal action).
        {
            std::size_t at = 0;
            GameState* const yp = &ys;
            while (!rn.leaf)
            {
                // X's real hand reaches the scratch before X's first decision is listed (the split; nc: Y's root choice
                // is fixed by then), so the candidates below are X's real ones.
                if (at > 0 && exch::Decider(rn) == 0) { real_hand(); }
                const std::vector<exch::Cand> cs = ex.Cands(s, yp, rn);
                int k = 0;
                // A CHOICE node (a pending payment / resolution choice, e.g. Hexcatcher's "counter unless its controller
                // pays {1}") whose option 0 is taken leaves no path label, so "unanswered" could not tell "pay was never
                // offered" from "pay was offered and declined" (set8 S8__Merfolk__MBurn__00 r4 seq 39-42). Log-only.
                const bool choice_node = rn.pend.kind != exch::Pending::Kind::None && !cs.empty();
                const std::size_t zero_at = path_zero_choices.size();
                if (choice_node)
                {
                    path_zero_choices.push_back(std::string(exch::Decider(rn) == 0 ? "X: " : "Y: ") + cs[0].label
                        + (cs.size() == 1 ? " (only option)" : " (of " + std::to_string(cs.size()) + ")"));
                }
                if (cs.size() > 1)
                {
                    const int dec = exch::Decider(rn);
                    if (at == 0) { k = res.y; }
                    else
                    {
                        HumanSide* const hd = dec == 1 ? human_y : human_x;
                        if (hd != nullptr) { k = ask_human(*hd, dec, rn, cs); }
                        else
                        {
                            RespSearchResult deeper;   // the leaves only: the root's scores stay the window's (log, agreement)
                            k = decide_uncapped(rn, exch::RootRules{}, &deeper);
                            res.scored += deeper.scored;
                            r.gw_scored += deeper.scored;
                        }
                        if (k > 0 && k < static_cast<int>(cs.size()))
                        {
                            const std::string& lab = cs[static_cast<std::size_t>(k)].label;
                            path_labels.push_back((dec == 0 ? "X: " : "Y: ") + lab);
                            path_events.emplace_back(dec, lab);
                            if (dec == 0 && res.x == 0) { res.x = 1; }
                        }
                    }
                    ++at;
                    if (k < 0 || k >= static_cast<int>(cs.size())) { k = 0; }
                }
                if (choice_node && k != 0) { path_zero_choices.resize(zero_at); }
                const std::vector<int> lib0 = r.x_xop ? xop::LibNums(s) : std::vector<int>();
                const std::vector<int> hand0 = r.x_xop ? xop::HandNums(s) : std::vector<int>();
                ex.Apply(s, yp, rn, cs[static_cast<std::size_t>(k)]);
                if (r.x_xop) { WindowXLibSync(r, s, lib0, hand0); }
            }
        }
        const std::vector<int> lib0 = r.x_xop ? xop::LibNums(s) : std::vector<int>();
        const std::vector<int> hand0 = r.x_xop ? xop::HandNums(s) : std::vector<int>();
        pair_countered = finalize(s, rn, &r.added_perms, &r.x_window_dmg);
        if (r.x_xop) { WindowXLibSync(r, s, lib0, hand0); }
    }
    // THE RESPONDER'S OWN LIFE PAYMENTS REACH THE ACTIVE SIDE NOW (s8fix-burn2 item 3b; set8 S8__Merfolk__MBurn__00 r4 seq
    // 39-42). Y's side of the real path ran on `ys` (Y's state along it; Y's real state takes rn.yops later), so life Y
    // paid as a COST there -- Merfolk tapped Waterlogged Grove ("{T}, Pay 1 life") for the Hexcatcher it flashed in --
    // never touched X's view of Y unless the option's projection (pay_active) mirrored it: X's real state read Y at 15 for
    // the rest of the turn, while Y was at 14, and its opponent_lost_life_this_turn stayed false, so Light Up the Stage's
    // spectacle (CR 702.137a: "if an opponent lost life this turn") was not castable for {R}. Y's life reached X only at
    // the next turn's SYNC. The exchange measures both halves per Y act (Fin::y_cost_life in Y's tracked state,
    // Fin::y_cost_life_seen in X's view); the unmirrored part is applied here to X's view of Y and booked for the turn's
    // Diff (RespCtx::y_window_life_paid), and the spectacle flag is set. A responder whose life does not count
    // (life_taken_only) keeps the old view; the flag is set either way, since it records only that the life was lost.
    {
        const int extra = rn.fin.y_cost_life - std::max(0, rn.fin.y_cost_life_seen);
        if (rn.fin.y_cost_life > 0 && s.active_player_index == 0) { s.opponent_lost_life_this_turn = true; }
        if (extra > 0 && r.y_life_counts)
        {
            s.players[1].life -= extra;
            r.y_window_life_paid += extra;
        }
    }
    // W3-R45 / R5: the uncapped exchange's real line (log only): every act after Y's root act, by side, and the waves.
    if (r.log)
    {
        std::string line = std::string("window ") + duelhook::WindowName(site.window) + " exchange:";
        if (path_labels.empty()) { line += " unanswered"; }
        for (const std::string& l : path_labels) { line += " [" + l + "]"; }
        for (const std::string& l : path_zero_choices) { line += " {" + l + "}"; }
        line += " waves=" + (waves_max == INT_MAX ? std::string("all") : std::to_string(waves_max))
              + " leaves=" + std::to_string(res.scored);
        r.lines.push_back(std::move(line));
    }
    // D1 (3.3): no card is left on the stack in passing once the exchange is done.
    if (!exch::CastingEmpty(s, nullptr)) { std::abort(); }
    // Duel sweep 9/11: what the ENGINE did in the window, as a play event for a human on the other end -- a human
    // ACTIVE side saw its spell vanish into the graveyard with no word of Hexcatcher's counter. On X's thread the
    // human X's event sink is the live one; a human responder's goes through RecordEvents with its own events.
    {
        const std::string spell = site.spell != nullptr ? site.spell->source.m_name.str() : std::string();
        const std::string countered = pair_countered && !spell.empty() ? " -- " + spell + " is countered" : std::string();
        // W3-R9: the exchange's line after the root act, as the human on that end saw it ("; then you: ..." / "; then the
        // opponent: ..."), so a counter war reads in order.
        auto line_for = [&path_events](int human_side)
        {
            std::string t;
            for (const auto& e : path_events)
            { t += std::string("; then ") + (e.first == human_side ? "you: " : "the opponent: ") + e.second; }
            return t;
        };
        if (human_x != nullptr)
        {
            const std::string t = "Opponent responds: " + menu[static_cast<std::size_t>(res.y - 1)].label + line_for(0);
            EmitPlayEvent(s.turn_number, "duel_response", t + countered);
        }
        else if (event_human != nullptr && !path_events.empty())
        {
            responder_events.push_back(PlayEvent{ s.turn_number, "duel_response",
                "Your response: " + menu[static_cast<std::size_t>(res.y - 1)].label + line_for(1) + countered });
        }
    }
    if (event_human != nullptr && !responder_events.empty()) { event_human->RecordEvents(responder_events); }
    if (pair_countered) { site.countered = true; }
    // WP10e: the engine's own copy of the spell (ResolveStack's local entry, handed in read-only) keeps its targets.
    if (remap_now && !site.countered && site.spell != nullptr) { remap(*const_cast<StackEntry*>(site.spell), s); }
    if (!site.countered && site.spell != nullptr) { DropPinTargets(*const_cast<StackEntry*>(site.spell), drop_now); }
    const Option& yo = menu[static_cast<std::size_t>(res.y - 1)];
    if (site.window == duelhook::Window::EtbTrigger && yo.after_resolve) { site.after_resolve = yo.after_resolve; }
    for (RespCtx::OwnerPay& op : OwnerOpsOf(r, rn.yops))
    { r.owner_ops.push_back(std::move(op)); r.owner_ops_at.push_back(r.wave_ex.size()); }
    if (res.x > 0) { ++r.gw_answered; }
    if (chain_copy)
    {
        // Who may continue the chain (PrioritySite::chain_next): the side the LAST copy that resolved hit, unless that
        // is X, whose copy-back was its decision here (taken or declined), or the copy was countered (Fin::chain_last
        // = -1). The one-level window's rule, now read off the exchange's real path.
        const int next = rn.fin.chain_last;
        site.chain_next = next == s.active_player_index ? -1 : next;
    }
    ++r.gw_taken;
    GameOverCheck(r, s, site);
    if (r.turn_over) { site.chain_next = -1; }
    return true;
}

long long ThisThreadCpuUs();

ctrlblock::Plan BlockHookImpl(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                              void* ctx)
{
    BlockCtx& c = *static_cast<BlockCtx*>(ctx);
    ++c.calls;
    if (c.mode == Blocks::None)
    {
        ctrlblock::Plan none{ std::vector<std::vector<int>>(atk_idx.size()) };
        if (ctrlblock::RulePlan(s, atk_idx).Any()) { c.deviated = true; }
        return none;
    }
    if (c.mode == Blocks::Rule) { return ctrlblock::RulePlan(s, atk_idx); }
    if (c.human != nullptr)
    {
        // Duel sweep 9: the attack is public; the human's log said nothing of it (only the life it cost, later).
        {
            std::string atk;
            for (int i : atk_idx)   // each with what it attacks (sweep 2, MBurn flag 2)
            {
                const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
                atk += (atk.empty() ? "" : ", ") + PermLabel(s, p) + " -> " + AttackedLabel(s, p);
            }
            if (!atk.empty()) { c.human->NotePublic(s, "attacks with " + atk); }
        }
        // A HUMAN defender declares its own blocks (DuelHuman.h); the Wave exiles were its own too (no preset).
        c.has_preset = false;
        const ctrlblock::Plan p = HumanBlocks(*c.human, s, atk_idx);
        if (ctrlblock::MatchDeclaration(s, atk_idx, { p }, ctrlblock::RulePlan(s, atk_idx)) != 0) { c.deviated = true; }
        ++c.searched;
        return p;
    }
    if (c.has_preset)
    {
        // The response window searched this declaration jointly with the Wave exiles (CombatResponse).
        c.has_preset = false;
        const ctrlblock::Plan rule = ctrlblock::RulePlan(s, atk_idx);
        if (ctrlblock::MatchDeclaration(s, atk_idx, { c.preset }, rule) != 0) { c.deviated = true; }
        ++c.searched;
        return c.preset;
    }
    const long long c0 = ThisThreadCpuUs();
    std::string info;
    BlockSearchStats bs;
    // WAVE RETURNS (WP14a): the defender's Waves -- spent ones too -- hold attackers that come back when they go.
    std::vector<LeafWave> leaf_waves;
    const std::vector<LeafWave>* const saved_waves = t_leaf_waves;
    if (t_resp != nullptr && &s == t_resp->real && !t_resp->wave_all.empty())
    {
        leaf_waves = RespLeafWaves(s, *t_resp);
        t_leaf_waves = &leaf_waves;
    }
    ctrlblock::Plan p = SearchBlocks(s, atk_idx, exalted_bonus, declared_n, c.unlimited, c.log ? &info : nullptr, &bs,
                                     &c.prune);
    t_leaf_waves = saved_waves;
    c.pruned += bs.pruned;
    c.cpu_us += ThisThreadCpuUs() - c0;
    c.cands += bs.cands;
    if (bs.chosen != bs.rule_at) { c.deviated = true; }
    ++c.searched;
    if (c.log)
    {
        Trace("[duel-block] job=%s gi=%d attacker=%s round=%d %s\n", c.job, c.gi, c.attacker,
              s.turn_number, info.c_str());
    }
    return p;
}
// The defender's block declaration, plus the replay's attack declaration and BLOCK step (log only).
ctrlblock::Plan BlockHook(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                          void* ctx)
{
    if (t_rec != nullptr) { t_rec->Attackers(s, atk_idx); }
    ctrlblock::Plan p = BlockHookImpl(s, atk_idx, exalted_bonus, declared_n, ctx);
    if (t_rec != nullptr && static_cast<const BlockCtx*>(ctx)->mode != Blocks::None) { t_rec->BlockStep(s, atk_idx, p); }
    return p;
}

struct Side
{
    const SideConfig* cfg = nullptr;
    int idx = 0;   // 0 = A, 1 = B (the replay recorder's side index)
    PooledThread thread;
    std::optional<AIEngine> ai;
    std::optional<GameEngine> engine;
    GameLogger log{ /*digest_only=*/true };
    GameState st;
    // The split's export (DuelSplit.inc): every card number of this side's list as the setup numbered it (the hand,
    // library and sideboard right after SetupGame), so an export can name the cards in NO zone (ExportOf's `limbo`).
    std::vector<int> universe;
    Given given;
    BlockCtx block;   // used when the OTHER side attacks into this one -- registered on the attacker's thread
    TrickList tricks;   // this deck's possible combat tricks (its decklist; the block prune's public information)
    int burn = 0;       // set6 row D item 2: BurnPerCard of its decklist (the race leaf's burn reach, MTG_DUEL_LEAF_BURN)
    long long units = 0;
    long long cpu_us = 0;
    int start_life = 20;
    long long dmg_in = 0;   // damage dealt to this side across the channel (life_taken_only)
    // COST INSTRUMENTATION (the [duel-cost] line). A turn is FRESH when no plan was queued at its start (a goldfish
    // game would search it too), LIVE when a queued line was dropped because the other side acted (a goldfish game
    // would have replayed it: the duel's extra re-solve), and SKIPPABLE when it is LIVE but provably nothing the line
    // assumed changed: no message reached this side, the other side's public state is exactly what this side's own
    // state held for it at the end of its last turn (tapped flags aside: the passive model untaps), and the
    // defender's blocks at this side's last combat were the RulePlan its lookahead predicted.
    struct Bucket { int n = 0; long long units = 0; long long cpu_us = 0; };
    Bucket fresh, live, skippable;
    long long setup_cpu_us = 0;
    std::string hand;
    int mull = 0;
    long long mull_cpu_us = 0;
    long long la_calls = 0, la_cands = 0;   // CPU of a shared mulligan this duel computed on the helper thread
    long long la_pruned = 0;
    std::string last_foreign_sig;   // this side's view of the other at the end of its last turn
    std::uint64_t search_seen = 0;  // WP8 (R2-16): st.search_count when the other side last viewed this one
    bool msgs_since_turn = false;
    bool last_block_deviated = false;
    bool abandoned = false;
    RespCtx resp;           // this side's responses on the OTHER side's turn (used on the other side's thread)
    // AGREEMENT METRIC (log only, MTG_DUEL_AGREE): this side's real CAST_SPELL / PLAY_LAND actions, (turn, "TYPE card"),
    // recorded by its logger's observer (AgreeObserve), chained in front of the replay recorder's.
    std::vector<std::pair<int, std::string>> acts;
    AgreeObsCtx agree_obs;
    int rsp_wave = 0, rsp_fov = 0;
    long long la_wave = 0, dev_added = 0, dev_alt_used = 0;
    int fov_w[3] = { 0, 0, 0 };    // Force of Vigor casts per window (cycle, declare attackers, end step)
    int fov_windows = 0;           // Force of Vigor windows searched
    // WP10c: the generalised windows (GenericWindow) this side searched / took as the RESPONDER, the leaves scored, and
    // their forecast CPU (also inside fov_cpu_us); printed on the [duel-gw] diagnostic line only.
    int gw_windows = 0, gw_taken = 0;
    long long gw_scored = 0, gw_cpu_us = 0;
    // WP-S0: the priority-point census of THIS side's real turns (MTG_DUEL_CENSUS=1; the [duel-census] line only).
    duelcensus::Tally census_tally;
    long long fov_scored = 0, fov_cpu_us = 0;
    long long fov_cpu_x_us = 0, fov_cpu_y_us = 0, fov_cpu_pitch_us = 0;   // the scorer's CPU by part (instrumentation)
    int pitch_n = 0;               // searched Force of Vigor pitches (SearchPitch)
    // LANDS (diagnostic, the [duel-cost] line's lands=): per own turn "<turn>:<codes>", one code per land that entered
    // in the turn (b basic, s shock, o other), suffixed f when a fetchland was cracked that turn; an end-of-opponent's-
    // turn crack adds "<turn>:x<code>" (the turn it precedes). xc = those cracks / held-on (the search kept holding) /
    // their search CPU (SearchFetchCrack).
    std::string lands;
    int xc = 0, xc_hold = 0;
    int extra_turns = 0, gifts = 0, returns = 0;   // E11 extra turns taken; E1 / E10 messages sent
    bool reads_lib = false;   // E8: this side's deck mills / exiles from the opponent's library
    int milled = 0;           // E8: cards milled or exiled from the top of the other side's library (sent)
    long long xc_cpu_us = 0;
    // WP20 GIFTS (SideConfig::gifts; core/DuelHooks.h): does the deck hold Forbidden Orchard / Varchild's War-Riders;
    // the boundary decisions made (EndOfTurnGifts): searched, pruned-to-gift (DuelGiftAlwaysTaken), Orchard gift-only
    // taps held, War-Riders upkeeps declined, and their search CPU.
    bool gift_orchard = false, gift_cu = false;
    int gd_searched = 0, gd_pruned = 0, gd_orch_held = 0, gd_cu_sac = 0;
    long long gd_cpu_us = 0;
    std::vector<int> xc_held;   // fetches the search held on at this end of turn (not asked again in the same window)
    // The defender's own Vexing Devil reasons (SpellEffects.h DuelDefenderLetsDevilThrough), read on this side's thread
    // before the other side's turn.
    int devil_removal = 0;
    bool devil_soon = false;
    int pitch_ties = 0;            // candidates tied with the best on alive / won / DefenderLeaf (the resources key's cases)
    long long pitch_cpu_us = 0;
    int dev_n = 0;          // forecasts of the other side made for this side
    long long dev_cpu_us = 0;
    // WP9 SWEEP WINDOWS (SweepWindow): own / opponent's end-step windows searched, sweeps taken at our own end step,
    // holds taken at the opponent's, the end-step syncs run, and the windows' search CPU (a scratch thread's).
    int sw_own_n = 0, sw_own_sweep = 0, sw_opp_n = 0, sw_opp_hold = 0, sw_syncs = 0;
    long long sw_cpu_us = 0;
    // s12fix-fitr (MTG_DUEL_FC_R_CARRY, "THE FIT R CARRY" above PlayForecast): the FIT R this side's last half-turn's world-0
    // main forecast of the other side ended with; the next half-turn's forecast games start with it.
    FcFitR fitr_carry;
};

// The per-job thread-local settings a batch worker sets before building an engine, set on the side's own thread.
// `own_side`: the side's own thread (its real turns, its decisions on the other side's turns) or its mulligan helper --
// the threads whose engine decides from the REAL library. A scratch thread (a forecast, a window scorer, a boundary
// search) plays a copy whose library the caller has already resampled (SideConfig::nc), so its engine stays in the
// plain mode there: a second blind layer would only cost time.
void InstallThreadSettings(const SideConfig& c, bool own_side = false)
{
    valuearm::t_arm = c.arm;
    heurarm::t_arm  = c.flags;
    heurarm::t_job_name = c.job_name;   // diagnostic trace attribution only
    bindlog::t_side_name = c.name.c_str();   // duel-prunes item 5: [budget-bind] attribution only
    gamesetup::t_setup = gamesetup::Setup{};
    gamesetup::t_setup.starting_life = c.starting_life;
    gamesetup::t_setup.self_life = c.self_life;        // -1 unset: byte-identical
    gamesetup::t_setup.opponent_life = c.other_life;
    if (own_side && c.nc) { gamesetup::t_setup.blind_salt = 1; }
    // NC about the OTHER side's hidden zones too (every duel thread, scratch included): a determinisation of hidden cards
    // reads only which cards are hidden, never their real order (Determinise; docs/design/duel-nc.md section 2.8).
    t_nc_canon = c.nc;
    t_nc_known = c.nc && c.nc_known;             // keep what the other side knows (docs/design/duel-nc.md 7.5)
    duelhook::t_track_public = c.nc;             // ...and mark it as it happens (Card::m_public_known)
    // The keep evidence and its conditioned model, and the reveal-tracking fixes (duel-nc.md 7.9; per job flags).
    nckeep::Install(c.nc, c.nc_known);
    decknumbering::Clear();
}

// A DUEL SIDE'S SEARCH SWITCHES: the thread-locals a side's own thread installs after its mulligan (RunDuel `begin` /
// SplitBegin) on top of InstallThreadSettings -- the race-aware lookahead (t_lookahead + the opponent-combat hook) and
// the land / fetch / Evening / Devil / Orchard models. The per-turn hooks (t_devil, t_annihilator, the response hooks,
// nck::t_k) belong to the side's REAL turn and are not part of this set; t_lookahead.forecast is (it is a member of `la`),
// and a scratch copy gets the side's current forecast only where that turn's forecast applies (ModelSwitchesOf).
struct DuelSwitches
{
    LookaheadCfg la;
    duelhook::OppCombatFn opp_combat = nullptr;
    bool land_life = false;
    int fetch_mode = 0;
    int ee_tutor = 0;
    bool ee_cast = false;
    bool vexing = false;
    bool orchard = false;
    duelhook::GiftPin gift{};
    static DuelSwitches Read()
    {
        DuelSwitches s;
        s.la = t_lookahead;
        s.opp_combat = duelhook::t_opp_combat;
        s.land_life = duelhook::t_land_life;
        s.fetch_mode = duelhook::t_fetch_mode;
        s.ee_tutor = duelhook::t_ee_tutor;
        s.ee_cast = duelhook::t_ee_cast_draft;
        s.vexing = duelhook::t_vexing_defender;
        s.orchard = duelhook::t_orchard_tap;
        s.gift = duelhook::t_gift_pin;
        return s;
    }
    void Install() const
    {
        t_lookahead = la;
        duelhook::t_opp_combat = opp_combat;
        duelhook::t_land_life = land_life;
        duelhook::t_fetch_mode = fetch_mode;
        duelhook::t_ee_tutor = ee_tutor;
        duelhook::t_ee_cast_draft = ee_cast;
        duelhook::t_vexing_defender = vexing;
        duelhook::t_orchard_tap = orchard;
        duelhook::t_gift_pin = gift;
    }
};

// Does the deck hold a Forbidden Orchard (Side::gift_orchard, computed from the same list on the side's thread)?
bool DeckGiftOrchard(const Decklist& d)
{
    for (const Card& mc : d.mainboard)
    {
        const CardDefinition* def = CardDatabase::Instance().LookupCached(mc);
        if (def != nullptr && def->params.taps_spawn_opp_token) { return true; }
    }
    return false;
}

// The budget a scratch copy of side `c`'s REAL engine searches at: the model settings when the side has them, else the
// real engine's own (its turn budget once the mulligan is over).
int CopyBudgetMs(const SideConfig& c)
{
    return (c.model_depth >= 0 || c.model_budget_ms >= 0) ? c.ModelBudgetMs() : c.PlayBudgetMs();
}

// THE SWITCHES A SCRATCH COPY OF SIDE `c` SEARCHES WITH (duel sweep S1 follow-up, the scratch-thread race defect): every
// copy of a side's engine that plays the side's turns on a scratch thread -- the development forecast (PlayForecast),
// the window scorer's two sides (FovForecast), the searched variant choice (SearchVariants: the Force pitch, the
// resolution choices) and the boundary playouts (SearchBoundary: the fetch crack, the gifts, the sweep windows, the
// crack-shuffle response) -- models that side, so it must search as that side's own thread does. Those threads were
// prepared by InstallThreadSettings alone, which never armed the opponent-combat hook (the copy's rollouts never saw the
// other side attack, so they could not die), nor the land / fetch / Evening / Devil / Orchard models (the boundary
// playouts set five of the seven by hand). Built from the side's CONFIG exactly as RunDuel's `begin` builds the side's
// own thread: the race lookahead with the side's `blocks` / `respond`, unlimited iff `budget_ms` (the budget the copy
// really searches at) is 0. The block prune is deliberately left out (it needs both sides' trick lists, which a scratch
// thread does not hold; default off).
// THE DEVELOPMENT FORECAST (`fc`; scratch-race forecast follow-up, 2026-12-25): the side's own thread searches its real
// turn with its forecast of the other side installed (t_lookahead.forecast: inside its rollouts the other side's board
// grows and burns per the forecast). A copy that plays the rest of that same turn, or the side's next turn straight
// after it, predicts a side that searches WITH that forecast, so it gets the same one: `fc` is the forecast the side's
// real turn holds (FovForecast's active-side copy: captured where the window opens, on the side's thread; the own-end-step
// sweep window: the forecast its turn used). The hook indexes it by turn (k = turn_number - base_turn + 1), so the copy
// reads exactly the forecast turns the real side's lookahead reads. Null where no such forecast exists yet (the copies of
// the RESPONDING side, the variant choice, the fetch crack, the gifts, the crack-shuffle response: the side's next real
// turn will be searched with a forecast built later, from a board the candidate changes) and in the forecast games
// themselves (a forecast inside a forecast is not modelled): the other side's board as it stands attacks there.
DuelSwitches ModelSwitchesOf(const SideConfig& c, int budget_ms, const Forecast* fc)
{
    DuelSwitches s;
    if (c.race)
    {
        s.la.unlimited = budget_ms == 0;
        s.la.blocks = c.blocks;
        s.la.respond = c.respond;
        s.la.forecast = fc;
        s.opp_combat = &LookaheadOpponentCombat;
    }
    s.land_life = c.land_life;
    s.fetch_mode = c.fetch_mode;
    s.ee_tutor = c.ee_tutor;
    s.ee_cast = c.ee_cast_draft;
    s.vexing = c.vexing_defender;
    s.orchard = c.gifts && c.deck != nullptr && DeckGiftOrchard(*c.deck);
    return s;
}

// TEST INSTRUMENTATION (DuelRunner.h ScratchModelRec): one record per closed scope while armed. Play never reads it.
std::atomic<bool> g_scratch_rec_on{ false };
std::mutex g_scratch_rec_mx;
std::vector<ScratchModelRec> g_scratch_recs;

// Installs ModelSwitchesOf(c, budget_ms, fc) on the calling (scratch) thread for the scope and restores the thread's
// previous switches after it (a pooled scratch thread runs other work later). Construct and destroy on the SAME thread,
// and clear the thread's per-game search caches after constructing it (every site does: a cache entry made under another
// forecast must not be read under this one, as on the side's own thread). `fc` must outlive the scope.
class ScratchModelScope
{
public:
    ScratchModelScope(const SideConfig& c, int budget_ms, const char* site, const Forecast* fc = nullptr)
        : saved_(DuelSwitches::Read()), site_(site), race_(c.race)
    {
        ModelSwitchesOf(c, budget_ms, fc).Install();
    }
    ~ScratchModelScope()
    {
        if (g_scratch_rec_on.load(std::memory_order_relaxed))
        {
            ScratchModelRec rec;
            rec.site = site_;
            rec.race = race_;
            rec.hook = duelhook::t_opp_combat != nullptr;
            rec.hook_calls = t_lookahead.hook_calls;
            rec.kills = t_lookahead.kills;
            rec.forecast = t_lookahead.forecast;
            rec.dev_alt_used = t_lookahead.dev_alt_used;
            rec.unlimited = t_lookahead.unlimited;
            rec.blocks = t_lookahead.blocks;
            rec.respond = t_lookahead.respond;
            rec.land_life = duelhook::t_land_life;
            rec.fetch_mode = duelhook::t_fetch_mode;
            rec.ee_tutor = duelhook::t_ee_tutor;
            rec.ee_cast = duelhook::t_ee_cast_draft;
            rec.vexing = duelhook::t_vexing_defender;
            rec.orchard = duelhook::t_orchard_tap;
            std::lock_guard<std::mutex> lk(g_scratch_rec_mx);
            g_scratch_recs.push_back(std::move(rec));
        }
        saved_.Install();
    }
    ScratchModelScope(const ScratchModelScope&) = delete;
    ScratchModelScope& operator=(const ScratchModelScope&) = delete;
private:
    DuelSwitches saved_;
    const char* site_;
    bool race_;
};

// The non-clairvoyant copy for a duel scratch scorer (SideConfig::nc), keyed by the scorer's own seed so every
// candidate of one decision shares the sample (common random numbers). Off => untouched.
static void NcBlind(const SideConfig& c, GameState& g, std::uint64_t key)
{
    if (c.nc) { nclib::BlindCopy(g, nclib::Mix(key, 0x4E43ull)); }
}

long long ThisThreadCpuUs()
{
#if defined(_WIN32)
    return 0;
#else
    timespec ts{}; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<long long>(ts.tv_sec) * 1000000LL + ts.tv_nsec / 1000;
#endif
}

bool SideLost(const GameState& s)
{ return !PlayerCantLoseGameNow(s, 0) && (s.player_lost_on_draw || s.players[0].HasLost()); }   // P3 lock

// The other side's public state as held in `s` (controller-1 permanents + player 1's life / poison), with tapped
// flags normalised away: a canonical string for the skippable-re-solve identity test.
std::string ForeignSig(const GameState& s)
{
    std::vector<std::string> ps;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        char buf[160];
        // m_power / m_toughness are std::optional<int> (null for a non-creature): passing them to "%d" was UB.
        std::snprintf(buf, sizeof buf, "%d:%d/%d:%llx:%d", p.card.m_number, p.card.m_power.value_or(0),
                      p.card.m_toughness.value_or(0), static_cast<unsigned long long>(p.card.m_keyword_mask), p.damage);
        ps.push_back(buf);
    }
    std::sort(ps.begin(), ps.end());
    std::string out = std::to_string(s.players[1].life) + "|" + std::to_string(s.players[1].poison_counters);
    for (const std::string& x : ps) { out += "|" + x; }
    return out;
}

// SHARED MULLIGAN (L1). One entry per share key: the post-mulligan state, the engine that took it (copied, so every
// member the mulligan set -- kept hand, bottomed cards, mulligan count, pins, the leaf cache -- comes along), the
// digest logger, and the work meter. Computed on a FRESH helper thread whether or not anybody shares it, so the side
// thread that plays the duel is in the same state on a hit as on a miss: it ran the goldfish setup (cheap: its
// thread-local side effects are kept) and never the mulligan, and its per-game caches are cleared before the first
// turn. That makes a shared duel byte-identical to an unshared one BY CONSTRUCTION; against the first slice (the
// mulligan on the side's own thread) the only difference is that the duel's turns no longer inherit the bottoming
// playouts' warm per-game caches. Entries live for the process (a few hundred per experiment, each one game state +
// one engine). A second duel that finds its key still being computed computes its own copy rather than wait (the
// batch's same_seed_inflight keeps that rare); the two results are identical, the first one published wins.
struct MullEntry
{
    GameState st;                        // after the mulligan, before PrepareDuelState
    std::optional<AIEngine> ai;          // the engine that took the mulligan (logger detached)
    GameLogger log{ /*digest_only=*/true };
    long long used = 0;                  // gamework units spent by the mulligan
    bool abandoned = false;
    gamework::Cause cause = gamework::Cause::kNone;
    long long cpu_us = 0;                // what computing it cost
};
std::mutex g_mull_mx;
std::unordered_map<std::string, std::shared_ptr<const MullEntry>> g_mull_cache;

// The profile pointers AIEngine::HandleMulligan stamps first (keep in lockstep with it): a state copied out of the
// shared entry is re-pointed at this duel's profile object, whose content is the mulligan engine's own (the engine is
// built from *c.profile and holds a copy of it).
void AttachProfile(GameState& st, const MulliganProfile& p)
{
    st.m_required_pieces = &p.required_pieces;
    st.m_discard_protect = p.discard_protect;
    st.m_card_scores     = p.card_scores.empty() ? nullptr : &p.card_scores;
    st.m_evaluator       = p.eval_model.empty() ? nullptr : &p.eval_model;
    st.m_value_model     = p.value_model.empty() ? nullptr : &p.value_model;
    st.m_model_feat_mask = dominance::ModelFeatureMask(st.m_evaluator) | dominance::ModelFeatureMask(st.m_value_model);
}

std::shared_ptr<const MullEntry> ComputeMulligan(const SideConfig& c, int gi, int force_play, int max_turns,
                                                 long long abandon_units, const std::string* trace_id = nullptr)
{
    auto e = std::make_shared<MullEntry>();
    PooledThread m;   // fresh (pool off) or reused with its per-game caches cleared by HandleMulligan (pool on)
    m.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        InstallThreadSettings(c, /*own_side=*/true);
        const int sgi = c.game_index >= 0 ? c.game_index : gi;
        GameState st = GoldFishRunner::SetupGame(*c.deck, c.seed, sgi);
        GoldFishRunner::PopulateOpponentSpawns(st, sgi);
        if (force_play >= 0) { st.on_the_play = force_play != 0; }
        if (c.provider != nullptr) { st.m_provider = c.provider; }   // WP11: the duel provider, before the mulligan
        {
            AIEngine ai(*c.profile, c.depth, c.budget_ms);
            ai.SetSearchPostCombat(c.second_main);
            if (c.fm_count >= 0) { ai.SetForcedMulligan(c.fm_count, c.fm_bottom); }   // SideConfig::fm_count (6.2)
            GameEngine eng(ai);
            // A traced duel's mulligan is logged in full (its trace shows the mulligan); the digest is the same.
            GameLogger lg{ /*digest_only=*/trace_id == nullptr };
            lg.StartGame(std::string(), sgi, trace_id != nullptr ? *trace_id : std::string(), c.seed, {});
            eng.SetLogger(&lg);
            gamework::Begin(abandon_units);
            eng.BeginDuelGame(st, max_turns);
            e->used = gamework::Used();
            e->abandoned = gamework::Abandoned();
            e->cause = gamework::t_cause;
            gamework::End();
            eng.SetLogger(nullptr);
            if (c.fm_count >= 0) { ai.ClearForcedMulligan(); }   // the directive is the mulligan's only: never copied on
            e->ai.emplace(ai);
            e->ai->SetLogger(nullptr);
            e->log = lg;
        }
        AttachProfile(st, *c.profile);   // the stored state points at the profile object, not the dead engine
        e->st = std::move(st);
        e->cpu_us = ThisThreadCpuUs() - c0;
    });
    return e;
}

// DEVELOPMENT FORECAST (DuelChannel.h Forecast). The capture hook stands in for the duel block hook at each of the
// forecast's real combats: the defender (our side, as projections in the forecast state) blocks by the rule -- the
// opponent model the forecasting side's own lookahead uses -- and the board, the attackers and the combat damage are
// recorded (the damage on a probe, so the turn's non-combat damage is the rest of its life loss).
struct Capture
{
    ForecastTurn* ft = nullptr;
    int combat_dmg = 0;
};
// W3-HOLD H1: THE CAST RECORDER (DuelChannel.h ForecastEvent; core/DuelHooks.h t_fc_cast_record). One per forecast game,
// on the forecast's scratch thread. A MARK (a cast, the turn's combat, its end) closes the interval since the previous
// mark: the life the other side (player 1 of the forecast state) lost and the nonland permanents that entered the
// forecast side's battlefield go to the event the interval belongs to (`open`), else to the turn's burn_other.
struct CastRecorder
{
    const GameState* real = nullptr;   // the forecast game's own state: every other state (a search, a rollout) is ignored
    ForecastTurn* ft = nullptr;
    int mark_life = 0;
    std::vector<int> mark_perms;       // the forecast side's nonland permanents (its own numbers) at the last mark
    int open = -1;                     // the event the current interval belongs to (-1: none)
    bool after_combat = false;
    // H5: a COUNTER COUNTERFACTUAL's replay (DuelChannel.h ForecastCounterAlts): the strikes to apply (PackStrike codes;
    // null in every forecast as made) and the forecast turn being played (1-based, as the codes count it).
    const std::vector<int>* strikes = nullptr;
    int turn = 0;
    // HOLD-TIE FIX (DuelChannel.h ForecastHit): our permanents (the other side's: player 1's projections) and our cards
    // in its linked exile at the last mark; what changed by the next mark is the interval's hits.
    ForecastBase mark_x;
};
thread_local CastRecorder* t_cast_rec = nullptr;
}  // namespace
bool StrikeTaxPaid(const GameState& s, int code)
{
    const int tax = StrikeTax(code);
    if (tax <= 0) { return false; }
    ManaCost c;
    c.generic = tax;
    return AvailableManaPool(s).CanPay(c);
}
namespace
{
std::vector<int> NonlandPermsOf(const GameState& s)
{
    std::vector<int> out;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && !p.card.IsLand()) { out.push_back(p.card.m_number); } }
    return out;
}
// Close the open interval at `s` and start the next one at life `next_life` (the life the interval after this mark
// starts from: the combat mark passes its life minus the combat damage about to be dealt).
// HOLD-TIE FIX: `x_base` (null = `s`) is the state the next interval's baseline of OUR permanents is read from: the
// combat mark passes the combat's damage probe, so our creatures that die in that combat are not read as hits (the
// lookahead resolves the attack itself).
void RecMark(CastRecorder& r, const GameState& s, int next_life, const GameState* x_base = nullptr)
{
    if (r.ft == nullptr) { return; }
    const int lost = r.mark_life - s.players[1].life;
    std::vector<ForecastHit> hits = ForecastHitsSince(s, r.mark_x, r.after_combat);
    r.mark_x = ForecastBaseOf(x_base != nullptr ? *x_base : s);
    if (r.open >= 0 && r.open < static_cast<int>(r.ft->events.size()))
    {
        ForecastEvent& ev = r.ft->events[static_cast<std::size_t>(r.open)];
        ev.hits.insert(ev.hits.end(), hits.begin(), hits.end());
        ev.burn += lost;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != 0 || p.card.IsLand()) { continue; }
            if (std::find(r.mark_perms.begin(), r.mark_perms.end(), p.card.m_number) != r.mark_perms.end()) { continue; }
            ev.produced.push_back(kProjBase + p.card.m_number);
        }
    }
    else
    {
        r.ft->burn_other += lost;
        r.ft->hits_other.insert(r.ft->hits_other.end(), hits.begin(), hits.end());
    }
    r.mark_life = next_life;
    r.mark_perms = NonlandPermsOf(s);
}
bool RecordCast(GameState& s, const StackEntry& e)
{
    CastRecorder* r = t_cast_rec;
    if (r == nullptr || &s != r->real || r->ft == nullptr) { return false; }
    RecMark(*r, s, s.players[1].life);
    ForecastEvent ev;
    ev.seq = static_cast<int>(r->ft->events.size());
    ev.after_combat = r->after_combat;
    ev.card = e.source;
    ev.card.m_number = kProjBase + e.source.m_number;
    ev.x_value = e.chosen_x.value_or(0);
    const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
    ev.mv = (d != nullptr ? d->card.m_mana_cost.ManaValue() : e.source.m_mana_cost.ManaValue()) + ev.x_value;
    ev.counterable = d == nullptr || !SpellUncounterableNow(s, *d, e.controller_index);   // P24 E42
    // H5: the replay counters this spell (the strike names its turn and its place among the turn's casts, which the
    // replay reproduces: the same game up to here). The card goes where the counter sends it, the mana stays spent, and
    // what follows until the next mark belongs to no event (the countered spell produced nothing).
    int dest = -1;
    if (r->strikes != nullptr && ev.counterable)
    {
        for (int code : *r->strikes)
        {
            if (StrikeTurn(code) != r->turn || StrikeSeq(code) != ev.seq) { continue; }
            dest = StrikeDest(code);
            // S10FIX MERFOLK: a tax counter the forecast side can pay does nothing -- the spell resolves (the tax is not
            // taken from its mana: the own-turn search's Hexcatcher prediction's model, TurnSolver.cpp hex_countered).
            if (StrikeTaxPaid(s, code)) { ev.tax_paid = true; dest = -1; }
            break;
        }
    }
    if (dest >= 0) { ev.countered = 1 + dest; }
    r->ft->events.push_back(std::move(ev));
    r->open = static_cast<int>(r->ft->events.size()) - 1;
    if (dest < 0) { return false; }
    r->open = -1;
    (void)ctrlinject::MoveCounteredSpell(s, e, dest);
    return true;
}
ctrlblock::Plan CaptureHook(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                            void* ctx)
{
    Capture& c = *static_cast<Capture*>(ctx);
    const ctrlblock::Plan plan = s.ctrl_block == 0 ? ctrlblock::Plan{ std::vector<std::vector<int>>(atk_idx.size()) }
                                                   : ctrlblock::RulePlan(s, atk_idx);
    if (c.ft != nullptr)
    {
        // READ-SIDE FIDELITY AUDIT (duel/FcFidelity.h, print only): our untapped creatures at its first combat (our
        // projections here are player 1, numbered CrossNumber(our n) = kProjBase + n).
        if (fcfid::On() && !c.ft->had_combat)
        {
            for (const Permanent& q : s.battlefield)
            {
                if (q.controller_index == 1 && !q.tapped && (q.card.IsCreature() || q.is_animated) && IsProjection(q.card.m_number))
                { c.ft->fid_blockers.push_back(q.card.m_number - kProjBase); }
            }
            c.ft->fid_rule = s.ctrl_block != 0;
        }
        c.ft->had_combat = true;
        c.ft->combat = Snapshot(s);
        for (int i : atk_idx) { c.ft->attackers.push_back(kProjBase + s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        GameState probe = s;
        RevealLogPause pause;
        ctrlblock::ForcePlanForTest(&plan);
        ResolveCombatDamage(probe, atk_idx, exalted_bonus, /*collect_descs=*/false, declared_n);
        ctrlblock::ForcePlanForTest(nullptr);
        c.combat_dmg += s.players[1].life - probe.players[1].life;
        // W3-HOLD H1: the combat is a mark; the interval after it starts from the life its damage leaves.
        if (t_cast_rec != nullptr && &s == t_cast_rec->real)
        {
            RecMark(*t_cast_rec, s, probe.players[1].life, &probe);
            t_cast_rec->open = -1;
            t_cast_rec->after_combat = true;
        }
    }
    return plan;
}

// NON-CLAIRVOYANT DUELS (docs/design/duel-nc.md section 2.8): the OWNER's private plan pins riding its state (every
// GameState::scripted_* field, plus dies_tuck_pin: a next-upkeep tutor or land search, a Herald's Horn take/leave
// mask, an echo, a boundary dredge / Klothys / Keranos pick, an end-step face-up, ...). The forecaster's model must not read what
// the opponent privately decided, so its copy starts unpinned (each field's default = the playout's default rule).
// The list is every scripted_* member of GameState (regenerate it when one is added).
static void ClearPrivatePins(GameState& s)
{
    static const GameState kFresh{};
    s.dies_tuck_pin = kFresh.dies_tuck_pin;
    s.scripted_demon_trigger = kFresh.scripted_demon_trigger;
    s.scripted_early_ondemand_crack = kFresh.scripted_early_ondemand_crack;
    s.scripted_miracle_choice = kFresh.scripted_miracle_choice;
    s.scripted_doth_put = kFresh.scripted_doth_put;
    s.scripted_doth_put_ext.clear();   // P17
    s.scripted_attack_reanimate = kFresh.scripted_attack_reanimate;
    s.scripted_combat_landfall_target = kFresh.scripted_combat_landfall_target;
    s.scripted_combat_transform = kFresh.scripted_combat_transform;
    s.scripted_legend_keep = kFresh.scripted_legend_keep;
    s.scripted_militia_pride_pay = kFresh.scripted_militia_pride_pay;
    s.scripted_mihail_trigger_ordinal = kFresh.scripted_mihail_trigger_ordinal;
    s.scripted_attack_put = kFresh.scripted_attack_put;
    s.scripted_fb_hold = kFresh.scripted_fb_hold;
    s.scripted_echo = kFresh.scripted_echo;
    s.scripted_upkeep_tutor = kFresh.scripted_upkeep_tutor;
    s.scripted_upkeep_plan.clear();   // P21
    s.scripted_upkeep_horn = kFresh.scripted_upkeep_horn;
    s.scripted_suspend_tutor = kFresh.scripted_suspend_tutor;
    s.scripted_draw_dredge = kFresh.scripted_draw_dredge;
    s.scripted_upkeep_may_draw = kFresh.scripted_upkeep_may_draw;   // P25 Arcane Denial's may-draw rank
    s.scripted_boundary_dredge_cursor = kFresh.scripted_boundary_dredge_cursor;
    s.scripted_boundary_klothys = kFresh.scripted_boundary_klothys;
    s.scripted_boundary_keranos = kFresh.scripted_boundary_keranos;
    s.scripted_eot_face_up = kFresh.scripted_eot_face_up;
    s.scripted_crossing_lands = kFresh.scripted_crossing_lands;
    s.scripted_cheat_choice = kFresh.scripted_cheat_choice;
    s.scripted_prophets_sac_cursor = kFresh.scripted_prophets_sac_cursor;
    s.scripted_fling_victim = kFresh.scripted_fling_victim;
    s.scripted_tectonic_mode = kFresh.scripted_tectonic_mode;
    s.scripted_tectonic_keep = kFresh.scripted_tectonic_keep;
    s.scripted_bruna_gather = kFresh.scripted_bruna_gather;
    s.scripted_combat_aura_swap = kFresh.scripted_combat_aura_swap;
    s.scripted_combat_aura_swap_in = kFresh.scripted_combat_aura_swap_in;
    s.scripted_discard_choice = kFresh.scripted_discard_choice;
    s.scripted_vial_charge = kFresh.scripted_vial_charge;
    s.scripted_saga_target = kFresh.scripted_saga_target;
    s.scripted_exchange_entrant = kFresh.scripted_exchange_entrant;   // P27
    s.scripted_exchange_targets = kFresh.scripted_exchange_targets;
    s.scripted_attack_land_search = kFresh.scripted_attack_land_search;
    s.scripted_upkeep_land_search = kFresh.scripted_upkeep_land_search;
    s.scripted_combat_land_search_crack = kFresh.scripted_combat_land_search_crack;
    s.scripted_attack_attach = kFresh.scripted_attack_attach;
    s.scripted_grace_choice = kFresh.scripted_grace_choice;
    s.scripted_athreos_coin = kFresh.scripted_athreos_coin;
    s.scripted_combat_dig = kFresh.scripted_combat_dig;
    s.scripted_trigger_ext = kFresh.scripted_trigger_ext;   // P1b / P18 trigger-pin extension
    s.scripted_upkeep_gy_reanimate = kFresh.scripted_upkeep_gy_reanimate;
    s.scripted_attack_choose_mode = kFresh.scripted_attack_choose_mode;
    s.scripted_attack_destroy = kFresh.scripted_attack_destroy;   // W1-7 Leveler
    // These containers are also private plan choices. The split scalar patch skips them,
    // so retaining them in the in-process NC model makes the two responder models differ.
    s.scripted_mihail_pay_choice.Clear();
    s.scripted_boundary_dredge.clear();
    s.scripted_prophets_sac.clear();
    s.scripted_combat_reflect.clear();
    s.scripted_opp_reaction.clear();   // W3-HOLD: the reaction pin (a crossing's, never live between turns)
    // REBOUND (Consuming Vapors): the per-arrival suspend-burn stream then carries our private rebound rank (cast / target
    // / decline). Cleared only when a rebound entry is pending, so a state without one (a Rift Bolt deck's) is untouched.
    for (const Player& pl : s.players)
    {
        if (std::any_of(pl.suspended_cards.begin(), pl.suspended_cards.end(),
                        [](const SuspendedCard& sc) { return sc.rebound; }))
        { s.scripted_suspend_burn_targets.clear(); s.scripted_suspend_burn_cursor = 0; break; }
    }
}

// RESUMED COUNTER REPLAYS (MTG_DUEL_CTR_RESUME, DEFAULT OFF until its verification and A/B; logs/duel/slow-cases.md P2).
// A counter counterfactual's replay (CounterAltsFor) plays the forecast game again FROM ITS START with the strikes applied,
// and every turn before the first struck turn replays the forecast exactly (common random numbers: the same frozen state,
// engine copy, seed and sample, on a scratch thread prepared the same way; the recorder strikes nothing before that turn).
// Measured on CEN__EE__Cyclone__00 gi 7020 round 1 (MTG_DUEL_FC_TRACE): that identical prefix is 29% of the replays' wall
// and 31% of their units, and the replays are ~2/3 of Unpredictable Cyclone's forecasts of Enchanted Evening.
// With the flag on, the game that a chain replays (the main forecast, or a removal alternative's) records its state at the
// start of each forecast turn k >= 1 (FcSnap: the game state, the engine copy, the digest logger and the game's unit meter),
// and a replay whose first strike is in forecast turn k + 1 resumes from that snapshot: the earlier turns are copied from
// the recorded game, and the meter starts where the recorded game's stood.
// THE ONE THING A SNAPSHOT CANNOT HOLD is the scratch thread's per-game caches (TurnSolver::ClearPerGameCaches' memos, the
// previous decision's id hints): a replay from the start reaches turn k with them warm, a resumed one would start cold, and
// under a finite budget warmth can move a search. So with the flag on EVERY forecast game (main, alternatives, replays)
// clears its per-game caches at the start of each forecast turn k >= 1 (a per-turn cache scope). That part IS a play change
// (each forecast turn of the model searches from cold caches, as a forecast's first turn always has); the resume is then
// an identity: the replay from the snapshot is the replay from the start, byte for byte. CHECKED by
// MTG_DUEL_CTR_RESUME_VERIFY (diagnostic, default off: every resumed replay is also played from the start and the two
// compared -- turns fingerprint and units; `[ctr-resume] verify` lines, the from-start one is used) and by the unit test
// "Duel forecast: a counter replay resumed from the turn snapshot equals the replay from the start"
// (test_duel_forecast_threat.cpp, DuelCtrResumeCheckForTest). Memory: one snapshot per forecast turn after the first
// (2 at develop_turns 3) per recorded game, only while lazy counter alternatives exist.
// s12fix-fullresume (MTG_DUEL_FC_FULL_RESUME, DEFAULT ON; DuelChannel.h FcFullResumeOn): FULL RESUME IDENTITY. The snapshot
// ALSO holds the scratch thread's per-game state (TurnSolver::SavePerGameState), and a resumed game restores it right after its
// game-start clear, so the per-turn cache scope above is no longer needed and is not applied: every forecast game keeps its
// caches warm across its turns exactly as the default forecast does, and a game resumed from a snapshot is that game, byte for
// byte (turns, units, digest). MTG_DUEL_CTR_RESUME defaults ON with it. CHECKED by the unit test "s12fix-fullresume: an
// addition game resumed from its parent's snapshot equals the DEFAULT forecast game" (DuelFullResumeCheckForTest: additions at
// rounds 2 and 3) and, in a run, by MTG_DUEL_CTR_RESUME_VERIFY / MTG_DUEL_FC_ADD_RESUME_VERIFY (their from-start game is now the
// default forecast game). MEMORY: each snapshot's per-game state is estimated (TurnSolver::PerGameStateBytes) and admitted
// against ONE process-wide budget, MTG_DUEL_FC_FULL_RESUME_MB (default 1024); a snapshot that does not fit is not recorded, and
// a game that would have resumed from it plays from its start -- the same turns, units and digest, only slower -- so the bound
// never changes a result. A snapshot returns its bytes when it is destroyed (its forecast's stores die with the forecast).
// `[fc-full-resume]` at exit (MTG_DUEL_PRUNE_STATS or MTG_DUEL_CF_TRACE): snapshots taken / refused, bytes, peak held.
namespace fcfull
{
inline std::atomic<long long> g_held{0}, g_peak{0}, g_taken{0}, g_refused_mem{0}, g_refused_contract{0}, g_bytes{0}, g_max{0};
inline long long BudgetBytes()
{
    static const long long v = static_cast<long long>(std::max(0, EnvInt("MTG_DUEL_FC_FULL_RESUME_MB", 1024))) << 20;   // value flag
    return v;
}
struct Reporter
{
    ~Reporter()
    {
        if (g_taken.load() + g_refused_mem.load() + g_refused_contract.load() == 0) { return; }
        if (!EnvOn("MTG_DUEL_PRUNE_STATS") && !EnvOn("MTG_DUEL_CF_TRACE")) { return; }
        std::fprintf(stderr, "[fc-full-resume] snaps=%lld refused_mem=%lld refused_contract=%lld bytes_total=%lld bytes_max=%lld "
                     "held_peak=%lld budget=%lld\n", g_taken.load(), g_refused_mem.load(), g_refused_contract.load(),
                     g_bytes.load(), g_max.load(), g_peak.load(), BudgetBytes());
    }
};
inline Reporter g_reporter;
// The per-game state a snapshot holds, and its share of the budget (returned on destruction).
struct Hold
{
    std::shared_ptr<const TurnSolver::PerGameState> state;
    long long bytes = 0;
    Hold() = default;
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;
    ~Hold() { if (bytes > 0) { g_held.fetch_sub(bytes, std::memory_order_relaxed); } }
    // Take this thread's per-game state now; false (nothing held) when the contract does not hold or the budget is full.
    bool Take()
    {
        std::shared_ptr<const TurnSolver::PerGameState> s = TurnSolver::SavePerGameState();
        if (s == nullptr) { g_refused_contract.fetch_add(1, std::memory_order_relaxed); return false; }
        const long long b = std::max(1LL, TurnSolver::PerGameStateBytes(*s));
        const long long cap = BudgetBytes();
        long long now = g_held.load(std::memory_order_relaxed);
        do
        {
            if (now + b > cap) { g_refused_mem.fetch_add(1, std::memory_order_relaxed); return false; }
        } while (!g_held.compare_exchange_weak(now, now + b, std::memory_order_relaxed));
        long long pk = g_peak.load(std::memory_order_relaxed);
        while (now + b > pk && !g_peak.compare_exchange_weak(pk, now + b, std::memory_order_relaxed)) {}
        long long mx = g_max.load(std::memory_order_relaxed);
        while (b > mx && !g_max.compare_exchange_weak(mx, b, std::memory_order_relaxed)) {}
        g_taken.fetch_add(1, std::memory_order_relaxed);
        g_bytes.fetch_add(b, std::memory_order_relaxed);
        state = std::move(s);
        bytes = b;
        return true;
    }
};
}   // namespace fcfull
struct FcSnap
{
    GameState st;
    AIEngine ai;
    GameLogger lg;
    long long used = 0;   // gamework::Used() at the snapshot
    // s12fix-budget #28 (MTG_DUEL_FC_CARRY_LEARNED, DuelChannel.h FcCarryLearnedOn): the hybrid's learned cost model at the
    // snapshot (the per-turn scope carries it across the turn boundary, so a resumed game must start with it too).
    TurnSolver::HybridLearnedState learned;
    fcfull::Hold pgs;   // s12fix-fullresume: the thread's whole per-game state (full resume only; else empty)
};
struct FcSnapStore
{
    std::mutex mu;
    bool filled = false;                        // set (under mu) once the recorded game is over: `at` and `turns` final
    std::vector<ForecastTurn> turns;            // the recorded game's turns (a resumed replay's prefix)
    std::vector<std::unique_ptr<FcSnap>> at;    // at[k]: the start of forecast loop index k (null for k = 0)
    // s12fix-cf (MTG_DUEL_FC_ADD_RESUME, below): an addition set game records only the indices a child set can resume at
    // (`from` and up; 1 = every index, the counter replays' store), and a game truncated to fewer rounds than the horizon
    // (MTG_DUEL_FC_ADD_TRUNC) also records the state after its last round (`final_at`: index = the rounds it played).
    int from = 1;
    bool final_at = false;
};
// s12fix-cf item 1 (MTG_DUEL_FC_ADD_RESUME; DuelChannel.h FcAddResumeOn): one forecast's addition set games' snapshot stores,
// keyed by the set's key (FcSetKey; the main game's store under the empty key). Entries are never erased while the forecast
// lives; a store is registered (unfilled) when its game starts and is usable once `filled`. At most FcAddResumeMax() stores
// per forecast (the memory bound: each holds one or two FcSnap); past it a game records nothing and its children play from
// the start -- the same turns and units either way, so the bound never changes a result.
struct FcAddResumeReg
{
    struct Entry
    {
        std::shared_ptr<FcSnapStore> store;
        std::vector<ForecastRemoval> removed;   // the set the store's game was played for (projections included)
    };
    std::mutex mu;
    std::map<std::vector<std::array<int, 3>>, Entry> stores;
};
static int FcAddResumeMax()
{
    static const int v = std::max(1, EnvInt("MTG_DUEL_FC_ADD_RESUME_MAX", 64));   // value-carrying (stores per forecast)
    return v;
}
// The flag, with a thread-local override for the unit test's entry (-1 = read the environment).
thread_local int t_ctr_resume_force = -1;
static bool CtrResumeOn()
{
    if (t_ctr_resume_force >= 0) { return t_ctr_resume_force != 0; }
    // s12fix-fullresume: DEFAULT ON when full resume is on (the resume is then an identity with the default forecast);
    // DEFAULT OFF (the per-turn-clear scope, a play change) when it is off.
    static const bool v = EnvOn("MTG_DUEL_CTR_RESUME", FcFullResumeOn());
    return v;
}
// s12fix-fullresume: the full-resume flag, with a thread-local override for the unit test's entry (-1 = the flag).
thread_local int t_full_resume_force = -1;
static bool FullResumeOn()
{
    if (t_full_resume_force >= 0) { return t_full_resume_force != 0; }
    return FcFullResumeOn();
}
// TEST HOOK (DuelFullResumeCheckForTest): when set, PlayForecast writes its game's digest (GameLogger::Digest) here at its end.
thread_local std::uint64_t* t_fc_digest_out = nullptr;
// A forecast game's turns as text (MTG_DUEL_CTR_RESUME_VERIFY and the unit test): everything a reader of ForecastTurn
// reads, the public views by number, name and tap state.
static void FcFingerprintView(std::string& o, const PublicView& v)
{
    o += "life=" + std::to_string(v.life) + " poison=" + std::to_string(v.poison) + " hand=" + std::to_string(v.hand_n)
       + " lib=" + std::to_string(v.library.size()) + " perms=";
    for (const PubPerm& pp : v.perms)
    {
        o += std::to_string(pp.perm.card.m_number) + ":" + pp.perm.card.m_name.str() + (pp.perm.tapped ? "T" : "")
           + (pp.perm.is_animated ? "A" : "") + (pp.perm.is_token ? "K" : "") + ",";
    }
    o += " gy=";
    for (const Card& c : v.graveyard) { o += std::to_string(c.m_number) + ","; }
}
static void FcFingerprintHit(std::string& o, const ForecastHit& h)
{
    o += "{" + std::to_string(static_cast<int>(h.kind)) + "," + std::to_string(h.number) + "," + std::to_string(h.amount)
       + "," + std::to_string(h.link) + "," + (h.after_combat ? "1" : "0") + "}";
}
static void FcFingerprintTurn(std::string& o, const ForecastTurn& t)
{
    o += "[combat=" + std::string(t.had_combat ? "1 " : "0 ");
    if (t.had_combat) { FcFingerprintView(o, t.combat); }
    o += " atk=";
    for (int a : t.attackers) { o += std::to_string(a) + ","; }
    o += " end: ";
    FcFingerprintView(o, t.end);
    o += " burn=" + std::to_string(t.burn) + " other=" + std::to_string(t.burn_other)
       + " alt_loss=" + (t.opp_alt_loss ? "1" : "0") + " ev=";
    for (const ForecastEvent& e : t.events)
    {
        o += "(" + std::to_string(e.seq) + (e.after_combat ? "m2 " : " ") + std::to_string(e.card.m_number) + ":"
           + e.card.m_name.str() + " mv=" + std::to_string(e.mv) + " x=" + std::to_string(e.x_value)
           + (e.counterable ? "" : " uncounterable") + " ctr=" + std::to_string(e.countered) + " burn="
           + std::to_string(e.burn) + " prod=";
        for (int n : e.produced) { o += std::to_string(n) + ","; }
        o += " hits=";
        for (const ForecastHit& h : e.hits) { FcFingerprintHit(o, h); }
        o += ")";
    }
    o += " hits_other=";
    for (const ForecastHit& h : t.hits_other) { FcFingerprintHit(o, h); }
    for (const ForecastTurn& x : t.extra) { o += " extra"; FcFingerprintTurn(o, x); }
    o += "]";
}
static std::string FcFingerprint(const std::vector<ForecastTurn>& f)
{
    std::string o;
    for (const ForecastTurn& t : f) { FcFingerprintTurn(o, t); o += "\n"; }
    return o;
}

// DUEL HIDDEN HAND H2 (+ v12): the hand a forecast's determinisation dealt, from the determinised state `st` (player 0 =
// the forecast side). PlayForecast records it right after DeterminiseSample; S8FIX LAZYFC's up-front step (MakeForecast)
// records the same from the same determinisation without playing the game. MakeForecast drops det_hand_on / det_hidden
// afterwards when the other side reads no hand (`hh` false).
static void RecordDealtHand(Forecast& out, const GameState& st)
{
    out.det_hand = st.players[0].hand;
    out.det_hidden.clear();
    for (const Card& c : st.players[0].hand) { out.det_hidden.push_back(kProjBase + c.m_number); }
    for (std::size_t i = 0; i < st.players[0].library.size(); ++i)
    { out.det_hidden.push_back(kProjBase + st.players[0].library.RawAt(i).m_number); }
    std::sort(out.det_hidden.begin(), out.det_hidden.end());
    out.det_hand_on = true;
    out.det_hand_dealt = true;   // v12: the defender-hand model's hand (MakeForecast keeps it when !hh)
}

// Install engine `ai`'s searched-play flag on the CALLING thread, exactly as its constructor and SetSearchSettings do
// (TurnSolver::SetSearchedPlay(depth > 0); LookaheadBottoming() is that same depth > 0, by its definition in AIEngine.h).
static void InstallSearchedPlay(const AIEngine& ai) { TurnSolver::SetSearchedPlay(ai.LookaheadBottoming()); }

// SEARCHED-PLAY FLAG FOR A SCRATCH GAME (int13i). g_searched_play is thread_local and set only by an AIEngine's
// constructor or SetSearchSettings; a copied engine sets nothing. Forecast and scratch games play on pooled threads
// (MTG_DUEL_THREAD_POOL) that are reused across duels, so without this the game's searched-play gates (cantrip-first,
// the land-timing fold's shock deferral, ...) followed the THREAD'S HISTORY: a fresh thread read false, a reused one
// read whatever its last game left. Seen as Cyclone vs EE seed 22 deciding differently in-process vs over the split
// (the split ran second, on reused threads). The scope installs the playing engine's own value and restores the
// thread's on exit, so a forecast run inline on a side's thread does not leave its flag behind.
struct SearchedPlayScope
{
    bool saved;
    explicit SearchedPlayScope(const AIEngine& ai) : saved(g_searched_play) { InstallSearchedPlay(ai); }
    ~SearchedPlayScope() { TurnSolver::SetSearchedPlay(saved); }
    SearchedPlayScope(const SearchedPlayScope&) = delete;
    SearchedPlayScope& operator=(const SearchedPlayScope&) = delete;
};

// S11FIX-FCAST item 2: THE FORECAST SIDE'S END-STEP WINDOW IN A FORECAST GAME (a MODEL COMPLETENESS FIX, DEFAULT ON).
// WHAT WAS MISSING (s11fix-sb item 5, S11__Stompy__MBurn__00 seq 36): the real duel gives the non-active side priority at
// the active side's end step (GenericWindow at Window::EndStep, DuelRunner / DuelSplit), where Stompy casts Worldly Tutor
// for Craterhoof (drawn next turn) and Burn points its open mana at a face or a creature. A forecast game never did: the
// development forecast (PlayForecast) runs Y's turns back to back with X passive, and the window scorer (FovForecast)
// plays X's and Y's turns with no priority hook installed, so Y's open mana at X's end step did nothing. The forecast then
// played such a card in Y's own main phase, a full turn slower (Worldly Tutor in Stompy's r3/r4 main), and a held card's
// "later" value at a window was scored with its end-step use missing.
// THE FIX: at the start of each forecast turn of Y that follows an end step of X (every regular turn of PlayForecast;
// FovForecast's Y plies after an X ply that reached X's end step), Y's end-step menu (hold::ForecastEndStepWidth: the
// provider's EndStep menu, exactly the reaction walk's) is SEARCHED, as the project's other end-of-turn decisions are
// (SearchBoundary: the fetch crack, the gifts, the sweep windows): each candidate -- pass FIRST, then each option -- is
// applied to a COPY of Y's state, Y's next turn is played on it by a COPY of the forecast's own engine (same settings, same
// determinised library: common random numbers), and the candidates are compared by BoundaryKey (alive, won, DefenderLeaf,
// nonland mana value on the battlefield); exact ties keep the earlier candidate, so pass keeps every tie and "do nothing"
// is always a candidate. A taken option is applied to Y's real forecast state and the point re-opens (re-priority, CR
// 117.3b) until pass wins or the menu empties (the bound only guards a provider bug). The option's own resolution
// sub-choices take the provider's default (the window scorer's leaf does the same: RespCtx::owner_search false). No
// nested window and no nested forecast: each candidate's playout is one plain forecast turn. An empty menu (no responder,
// no EndStep window named, no usable option -- the common case) costs one menu read and changes nothing. The playouts run
// inside the forecast game's unit meter (its abandon ceiling and FCOST price see them).
// Stated model limits: the window's EFFECTS on X (end-step burn at X's face, a removed X permanent) are applied to X's
// projection in Y's state like Y's own-turn spells (in PlayForecast the burn is counted in that turn's ForecastTurn::burn,
// since the window runs inside the turn's accounting); an X permanent destroyed there is not a ForecastEvent hit (the
// consumer's hit list only records casts of Y's turn). The candidates' playouts cost one forecast turn each.
// =0 restores the old forecast (the A/B control arm). Two switches: PlayForecast's and FovForecast's, so each CPU share can
// be measured alone.
// TEST HOOK (DuelFcEotWindowForTest): -1 = the flags, 0 = both windows off, 1 = both on. Play never sets it.
std::atomic<int> g_fc_eot_test{ -1 };
}  // namespace (closed so the test hook has external linkage: test_duel_forecast_threat.cpp declares duel::DuelFcEotWindowForTest)
void DuelFcEotWindowForTest(int v) { g_fc_eot_test.store(v, std::memory_order_relaxed); }
namespace {
static bool FcEotWindowOn()
{
    const int t = g_fc_eot_test.load(std::memory_order_relaxed);
    if (t >= 0) { return t != 0; }
    static const bool on = EnvOn("MTG_DUEL_FC_EOT_WINDOW", true);   // DEFAULT ON (completeness fix); =0 = no window
    return on;
}
static bool FovEotWindowOn()
{
    const int t = g_fc_eot_test.load(std::memory_order_relaxed);
    if (t >= 0) { return t != 0; }
    static const bool on = EnvOn("MTG_DUEL_FOV_EOT_WINDOW", true);   // DEFAULT ON (completeness fix); =0 = no window
    return on;
}

// The searched end-step window above, on Y's forecast state `st` (player 0 = Y), with `ai` the forecast game's own engine
// (copied per candidate, never mutated). Returns the options taken. MTG_DUEL_FC_EOT_TRACE=1 (diagnostic) prints each
// decided point: site, turn, width, pick, the candidates' keys and the playouts' CPU.
static int ForecastEndStepWindow(GameState& st, const AIEngine& ai, const char* site)
{
    static const bool s_trace = EnvOn("MTG_DUEL_FC_EOT_TRACE");
    int taken = 0;
    const int bound = 2 * static_cast<int>(st.players[0].hand.size() + st.battlefield.size()) + 8;
    for (int it = 0; it < bound && !SideLost(st) && !OpponentHasLost(st) && !gamework::Abandoned(); ++it)
    {
        const int width = hold::ForecastEndStepWidth(st);
        if (width <= 1) { break; }
        const long long c0 = ThisThreadCpuUs();
        // s12fix-fitr (MTG_DUEL_FC_R_CARRY): the forecast game's FIT R as it stood before the candidates' playouts, put back
        // after the clear below (which drops what the playouts left, as it always did) so the game's next FIT decision does not
        // recalibrate. Off: the clear forgets R, exactly as before.
        FcFitR keep_r;
        const bool keep_fitr = FcRCarryOn() && !FcRCarryVerifyOn();
        if (keep_fitr) { TurnSolver::FitRGet(keep_r.key, keep_r.R, keep_r.n); }
        std::vector<BoundaryKey> keys(static_cast<std::size_t>(width));
        for (int c = 0; c < width; ++c)
        {
            GameState g = st;
            hold::ForecastEndStepTake(g, c);
            BoundaryKey& key = keys[static_cast<std::size_t>(c)];
            if (SideLost(g)) { key.alive = 0; }
            else if (OpponentHasLost(g)) { key.won = 2; }   // the window itself won: earlier than any playout win
            else
            {
                AIEngine a(ai);
                a.SetLogger(nullptr);
                GameEngine e(a);
                GameLogger lg{ /*digest_only=*/true };
                lg.StartGame(std::string(), 0, std::string(), 0, {});
                e.SetLogger(&lg);
                e.RunDuelTurn(g);
                g.proven_no_win = false;
                e.SetLogger(nullptr);
                if (SideLost(g)) { key.alive = 0; }
                else if (OpponentHasLost(g)) { key.won = 1; }
            }
            GameState v = g;
            v.active_player_index = 1;   // DefenderLeaf scores the non-active player: Y (player 0)
            key.leaf = DefenderLeaf(v);
            for (const Permanent& p : g.battlefield)
            { if (p.controller_index == 0 && !p.card.IsLand()) { key.res += p.card.m_mana_cost.ManaValue(); } }
        }
        // A candidate playout's cache entries must not leak into the forecast's own turn (as SearchBoundary clears).
        TurnSolver::ClearPerGameCaches();
        if (keep_fitr && keep_r.Valid()) { TurnSolver::FitRPut(keep_r.key, keep_r.R, keep_r.n); }
        const int pick = BoundaryBest(keys);
        if (s_trace)
        {
            std::string ks;
            for (std::size_t i = 0; i < keys.size(); ++i)
            {
                char buf[96];
                std::snprintf(buf, sizeof buf, "%s%zu:a%d/w%d/t%d/c%d/b%lld/r%lld", i == 0 ? "" : " ", i, keys[i].alive,
                              keys[i].won, keys[i].leaf.tier, keys[i].leaf.clock, keys[i].leaf.board, keys[i].res);
                ks += buf;
            }
            std::fprintf(stderr, "[fc-eot] site=%s turn=%d it=%d width=%d pick=%d keys=[%s] cpu_ms=%lld\n", site,
                         st.turn_number, it, width, pick, ks.c_str(), (ThisThreadCpuUs() - c0) / 1000);
        }
        if (pick == 0) { break; }
        hold::ForecastEndStepTake(st, pick);
        ++taken;
    }
    return taken;
}

// THE FIT R CARRY (s12fix-fitr, FIX-QUEUE #29; MTG_DUEL_FC_R_CARRY, DEFAULT ON since int13k-h; DuelChannel.h FcRCarryOn).
// WHAT IT REMOVES. A FIT deck's model (value_play ladder "single": Unpredictable Cyclone, Merfolk, Midrange Burn) calibrates its
// R -- units per rollout leaf, the price the FIT walk puts on a rollout pass -- at the first FIT decision of each GAME: a d1
// leafless pass plus a d1 rollout pass from the root, charged to that decision and exempt from its start gate. Every forecast
// game is a new game (PlayForecast clears the per-game caches first), so every one of them paid it: S10r__Cyclone__EE__00 r1,
// the 8 main forecasts of Cyclone, 296,529 of 1,062,319 units (28%; 38% of the units past the decisions' limits), and the same
// again in every counterfactual game played from the start (logs/duel/s12fix-budget.md section 1).
// WHAT IT DOES. The forecaster keeps, per side (Side::fitr_carry), the R its world-0 main forecast game ENDED with (PlayForecast
// records it in the forecast, Forecast::fit_r), harvested at the end of its half-turn (FcFitRHarvest). The next half-turn's
// MakeForecast hands it to every game it builds -- each K main game and every counterfactual made from one (removal, counter,
// land / mana / hand / addition set) -- through FcFitRScope, and PlayForecast seeds the cleared game with it
// (TurnSolver::FitRSeed): the first FIT decision finds R learned and skips the calibration; each FIT pass then refines R as it
// does today. The key check in FullSearchLineHybrid still resets a seed whose key (deck, value profile, game seed) is not the
// game's own, so a seed can only reach the model it was learned by.
// DETERMINISM. The seed is frozen when the half-turn's forecasts are made, identical for every game of that half-turn, and
// comes from ONE game (world 0's main game of the previous half-turn: a pure function of its frozen inputs) read at a serial
// point of the duel driver. No game's seed depends on which thread ran what, nor on which other worlds a vote read.
// WHY IT WAS OFF, AND WHY IT IS ON (int13k-h). It is not an identity BY CONSTRUCTION: (1) R is a previous forecast's estimate, not this position's d1 measurement, so where a depth
// is affordable the walk can pick another one; (2) the budget the calibration spent stays with the decision (the FIT pass runs
// on what the probe left, where today it often ran on an exhausted budget, its in-search enumerations stopping at Exhausted());
// (3) a calibration its 25x ceiling would cut no longer ends the decision on the probe's line. What it cannot do: make a line
// unfindable at a large budget (the FIT walk and the calibration exist only at a finite budget), or shorten / drop a forecast.
// MEASURED an identity in play: int13k-e r3-C (build/scratch/int13ke/VALIDATION.md) played every step of the repro exactly as
// the off arm (27/27, same digest) at -12.5% cpu, so it defaults ON under the USER's 2027-01-02 ruling ("If these give us the
// same decisions with less time then sure."). =0 restores the per-game calibration.
// The first half-turn of a duel has no carry and calibrates exactly as before. MTG_DUEL_FC_R_CARRY_VERIFY (diagnostic, play
// unchanged) seeds nothing, remembers the carry, and prints at each seeded game's first FIT decision `[fitr-carry] verify
// R_carry= R_cal= rem_pre= rem_post= dpass_cal= dpass_carry= cal_units=` (and a total line at exit): the depth-pick agreement.
thread_local std::shared_ptr<const FcFitR> t_fc_fitr;
struct FcFitRScope
{
    std::shared_ptr<const FcFitR> prev;
    explicit FcFitRScope(std::shared_ptr<const FcFitR> v) : prev(std::move(t_fc_fitr)) { t_fc_fitr = std::move(v); }
    ~FcFitRScope() { t_fc_fitr = std::move(prev); }
    FcFitRScope(const FcFitRScope&) = delete;
    FcFitRScope& operator=(const FcFitRScope&) = delete;
};
// TEST HOOK (DuelPlayForecastFitRForTest): -1 = the flags; 0 = off, 1 = apply, 2 = verify, for this thread. Play never sets it.
thread_local int t_fitr_force = -1;
// The seed (or its verify shadow) for the game this thread is starting; called right after the game-start clear.
static void FcFitRApply()
{
    const FcFitR* r = t_fc_fitr.get();
    if (r == nullptr || !r->Valid()) { return; }
    const int mode = t_fitr_force >= 0 ? t_fitr_force : (FcRCarryVerifyOn() ? 2 : (FcRCarryOn() ? 1 : 0));
    if (mode == 2) { TurnSolver::FitRSeed(r->key, r->R, r->n, /*apply=*/false); }
    else if (mode == 1) { TurnSolver::FitRSeed(r->key, r->R, r->n, /*apply=*/true); }
}
// The carry a half-turn's forecasts are made with (null: none yet, or the lever off).
static std::shared_ptr<const FcFitR> FcFitRFor(const Side& X)
{
    if (!(FcRCarryOn() || FcRCarryVerifyOn()) || !X.fitr_carry.Valid()) { return nullptr; }
    return std::make_shared<const FcFitR>(X.fitr_carry);
}

// One forecast game: `turns` turns of Y from `st` (X's board projected in), its hidden zones determinised with `seed`,
// played by a COPY of Y's engine `yai` at Y's settings. Runs on the CALLER's thread, which must be a scratch thread
// prepared as MakeForecast prepares one (InstallThreadSettings + the goldfish setup's side effects); its per-game
// caches are cleared first, as at any game start. The copy's opponent (X) is passive: X's board as it stands.
// `stats` (the S1 test entry below; null elsewhere): {lookahead hook calls, deaths in them, the game's units}.
// MTG_DUEL_CTR_RESUME (FcSnap above): `record` receives this game's turn-start snapshots and turns; `resume` with
// `resume_at` >= 1 continues a recorded game from its snapshot at loop index `resume_at` instead of playing from `st`
// (`st`, the determinisation and the hand edits are then the recorded game's; the caller passes the same inputs).
static std::vector<ForecastTurn> PlayForecast(const SideConfig& ycfg, const AIEngine& yai, GameState st, int turns,
                                              std::uint64_t seed, long long abandon_units, int sample = 0,
                                              long long* stats = nullptr, const std::vector<int>* strikes = nullptr,
                                              const std::vector<ForecastRemoval>* hand_edits = nullptr,
                                              Forecast* det_out = nullptr, FcSnapStore* record = nullptr,
                                              const FcSnapStore* resume = nullptr, int resume_at = -1,
                                              const std::vector<ForecastRemoval>* adds = nullptr)
{
    // duel-prunes item 5: the [budget-bind] record tags this game's searches as a forecast's (diagnostic only).
    struct FcTag { FcTag() { ++bindlog::t_in_forecast; } ~FcTag() { --bindlog::t_in_forecast; } } fc_tag;
    std::vector<ForecastTurn> out;
    const FcSnap* rs = (resume != nullptr && resume_at >= 1 && static_cast<std::size_t>(resume_at) < resume->at.size())
                     ? resume->at[static_cast<std::size_t>(resume_at)].get() : nullptr;
    const bool turn_scope = CtrResumeOn();   // the per-turn cache scope (FcSnap above)
    // s12fix-fullresume: with full resume the snapshots carry the per-game state and the scope clears nothing. A snapshot
    // recorded without it (never, in one process: a full-resume game records only with it) is not resumed from.
    const bool full = turn_scope && FullResumeOn();
    if (full && rs != nullptr && rs->pgs.state == nullptr) { rs = nullptr; }
    AIEngine ai(rs != nullptr ? rs->ai : yai);
    if (rs != nullptr)
    {
        // RESUMED (FcSnap above): the recorded game's state, engine and earlier turns; everything below up to the
        // turn loop was already applied to them.
        st = rs->st;
        out.assign(resume->turns.begin(), resume->turns.begin() + resume_at);
    }
    else
    {
    ai.DetachExternalControl();   // a probe plays as the engine, never the viewer's human
    ai.SetLogger(nullptr);
    ai.DropCommittedLineForCtrlInject();
    // TURN BUDGET (SideConfig::turn_budget_ms) is Y's OWN in-duel budget; the other side's model of Y keeps
    // Y's budget_ms, so a turn-budget pair isolates Y's own decisions.
    if (ycfg.turn_budget_ms >= 0 || ycfg.model_depth >= 0 || ycfg.model_budget_ms >= 0)
    { ai.SetSearchSettings(ycfg.ModelDepth(), ycfg.ModelBudgetMs()); }
    DeterminiseSample(st, 0, seed, sample);   // sample 0 = Determinise(seed); k > 0 = joint sample k (NcK.h)
    // DUEL HIDDEN HAND (logs/duel/duel-hiddenhand.md): H2 records the hand this determinisation dealt (the receiver's
    // hand is aligned to it) and the hidden pool's numbers; H3's hand counterfactual edits the dealt hand as the line did.
    if (det_out != nullptr) { RecordDealtHand(*det_out, st); }
    if (hand_edits != nullptr && !hand_edits->empty()) { ApplyForecastHandEdits(st, *hand_edits); }
    // NC (SideConfig::nc of the forecast side; an A/B arm sets both sides alike): re-key the salts, so a fetch or tutor in the
    // forecast does not land on Y's real post-shuffle order.
    if (ycfg.nc) { nclib::RekeySalts(st, nclib::Mix(seed, 0x46435354ull)); ClearPrivatePins(st); }
    }   // rs == nullptr
    const SearchedPlayScope sp_scope(ai);   // the forecast engine's own flag, never the pooled thread's (above)
    TurnSolver::ClearPerGameCaches();
    // s12fix-fitr (THE FIT R CARRY above): a game played from its start takes the carried R. A resumed game does not: it starts
    // from the recorded game's turn k, where (under MTG_DUEL_FC_CARRY_LEARNED) the restore below gives it the R that game held
    // then -- the carry's own descendant -- and without that lever the recorded game's per-turn scope had forgotten it too.
    if (rs == nullptr) { FcFitRApply(); }
    // s12fix-budget #28: a resumed game starts with the learned cost model the recorded game carried into that turn.
    const bool carry_learned = turn_scope && !full && FcCarryLearnedOn();
    if (rs != nullptr && carry_learned) { TurnSolver::RestoreHybridLearnedState(rs->learned); }
    // s12fix-fullresume: a resumed game continues with the recorded game's whole per-game state (its learned model included).
    if (rs != nullptr && full) { TurnSolver::RestorePerGameState(*rs->pgs.state); }
    GameEngine eng(ai);
    GameLogger lg{ /*digest_only=*/true };
    if (rs != nullptr) { lg = rs->lg; }
    else { lg.StartGame(std::string(), 0, std::string(), seed, {}); }
    eng.SetLogger(&lg);
    gamework::Begin(abandon_units);
    if (rs != nullptr) { gamework::t_used = rs->used; }   // the recorded game's meter at the snapshot
    // MTG_DUEL_FC_TRACE (DIAGNOSTIC, default off): the forecast game's units and wall, per turn and every 5 s from a
    // watchdog (the game's unit meter is published through gamework::PublishTo, which nothing else arms here).
    static const bool s_fc_trace = EnvOn("MTG_DUEL_FC_TRACE");
    std::atomic<long long> fc_units{0};
    std::atomic<bool> fc_done{false};
    std::atomic<int> fc_turn{0};
    std::thread fc_watch;
    const auto fc_t0 = std::chrono::steady_clock::now();
    if (s_fc_trace)
    {
        gamework::PublishTo(&fc_units, nullptr);
        fc_watch = std::thread([&] {
            int ticks = 0;
            while (!fc_done.load())
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                if (++ticks % 50 != 0) { continue; }
                std::fprintf(stderr, "[fc-trace] seed=%llu sample=%d turn=%d wall=%.1fs units=%lld\n",
                             static_cast<unsigned long long>(seed), sample, fc_turn.load(),
                             std::chrono::duration<double>(std::chrono::steady_clock::now() - fc_t0).count(),
                             fc_units.load());
            }
        });
    }
    // THE MODEL'S OPPONENT CLOCK (duel sweep S1, Merfolk vs Enchanted Evening; USER 2026-12-24: "That makes no sense
    // that nothing kills it. With the combo active we should be attacking with at least Parallax Wave every turn."). Y
    // plays its real turns with the race-aware lookahead armed on its own thread (RunDuel / SplitBegin: c.race), so its
    // searches see X's creatures attack at every notional X turn. This forecast models Y's play, so its copy of Y's
    // engine must search the same way. It ran on a scratch thread prepared only by InstallThreadSettings, which never
    // set duelhook::t_opp_combat: inside the forecast X's creatures never attacked, so Y's rollouts could not die, and
    // where Y could not win either (Enchanted Evening's animated blockers) every rollout played on to max_turns, with
    // the nested per-turn searches in every step (the 936 s Merfolk replay). Armed here as on Y's thread, with no
    // development forecast of X (X's board as it stands attacks; a forecast inside a forecast is not modelled) and
    // the block prune off (it needs both sides' trick lists, which this scratch thread does not hold; default off).
    // The forecast game's own top level stays as it was: the notional X turns between Y's forecast turns are passive
    // (GameEngine runs the hook in rollouts only), so the forecast still records Y's development against X's board as
    // it stands. Saved and restored: the pooled scratch thread runs other work afterwards.
    // Since the scratch-race follow-up the copy carries the side's whole switch set (ScratchModelScope: also the land /
    // fetch / Evening / Devil / Orchard models, which this forecast used to run without).
    const duelhook::OppCombatFn saved_opp_combat = duelhook::t_opp_combat;
    std::optional<ScratchModelScope> model_scope;
    model_scope.emplace(ycfg, ycfg.ModelBudgetMs(), "forecast");
    if (s_fc_trace)
    {
        std::fprintf(stderr, "[fc-trace] seed=%llu sample=%d start race=%d hook_before=%d hook_now=%d y_life=%d x_life=%d\n",
                     static_cast<unsigned long long>(seed), sample, ycfg.race ? 1 : 0, saved_opp_combat != nullptr ? 1 : 0,
                     duelhook::t_opp_combat != nullptr ? 1 : 0, st.players[0].life, st.players[1].life);
        // The determinised hand (sample k's model of Y's hidden hand; '*' = a card the other side knows, m_public_known).
        std::string yh;
        for (const Card& c : st.players[0].hand) { yh += c.m_name.str() + (c.m_public_known ? "*" : "") + "; "; }
        std::fprintf(stderr, "[fc-trace] seed=%llu sample=%d y_hand=[%s] y_lib=%zu\n", static_cast<unsigned long long>(seed),
                     sample, yh.c_str(), st.players[0].library.size());
    }
    Capture cap;
    ctrlblock::SetDuelBlockHook(&st, &CaptureHook, &cap);
    // W3-HOLD H1: the cast recorder (read-only), installed for this forecast game only and restored after it.
    CastRecorder rec;
    rec.real = &st;
    rec.strikes = strikes;   // H5: null in a forecast as made
    CastRecorder* const saved_rec = t_cast_rec;
    const duelhook::CastRecordFn saved_record = duelhook::t_fc_cast_record;
    t_cast_rec = &rec;
    duelhook::t_fc_cast_record = &RecordCast;
    // FCOST R2 (ai/ForecastTurnPool.h; MTG_FCAST_TURN_POOL, DEFAULT OFF until its A/B and the USER's call): the decisions
    // of one forecast TURN (an extra turn taken in the same round is a turn of its own, with its own pool) share a pool of
    // MTG_FCAST_TURN_POOL_MULT x the model's decision budget. Armed only at a FINITE model budget (pool_units stays 0 at
    // budget_ms <= 0, and CapUnits never caps an unlimited budget), so an unlimited forecast is untouched. Read here, on
    // the forecast game's thread, which carries the forecast subject's job flags (PrepareForecastThread).
    static const bool s_pool_env = EnvOn("MTG_FCAST_TURN_POOL");   // DEFAULT OFF (a re-price: A/B + the USER's call)
    static const double s_pool_mult = []
    {
        const char* e = std::getenv("MTG_FCAST_TURN_POOL_MULT");   // value flag (default 3); <= 0 -> 3
        const double v = (e != nullptr && *e) ? std::atof(e) : 3.0;
        return v > 0.0 ? v : 3.0;
    }();
    long long pool_units = 0;
    if (heurarm::Flag(heurarm::FCAST_TURN_POOL, s_pool_env))
    {
        const SearchBudget model = SearchBudget::FromVirtualMs(ycfg.ModelBudgetMs());
        if (!model.Unlimited()) { pool_units = std::max(1LL, SearchBudget::SatMulD(s_pool_mult, model.Limit())); }
    }
    // One turn of the forecast side into `ft` (`rec_turn`: the H5 recorder's turn number, 0 = never struck). `k` is the
    // forecast round (trace only).
    // `eot`: the turn follows an end step of X, where Y's end-step window opens first (S11FIX-FCAST item 2; an extra turn
    // of Y follows Y's own turn: no X end step before it).
    auto play_turn = [&](ForecastTurn& ft, int k, int rec_turn, bool eot)
    {
        const fcastpool::TurnScope pool_scope(pool_units);   // FCOST R2: this turn's pool (unarmed at 0)
        cap.ft = &ft;
        cap.combat_dmg = 0;
        const int life0 = st.players[1].life;
        rec.ft = &ft;
        rec.mark_life = life0;
        rec.mark_perms = NonlandPermsOf(st);
        rec.mark_x = ForecastBaseOf(st);   // HOLD-TIE FIX
        rec.open = -1;
        rec.after_combat = false;
        rec.turn = rec_turn;
        fc_turn.store(k);
        const long long hook0 = t_lookahead.hook_calls, atk0 = t_lookahead.calls, kill0 = t_lookahead.kills;
        // S11FIX-FCAST item 2: Y's end-step window at X's end step, inside this turn's accounting (its burn at X's face is
        // this turn's burn; a flash creature it puts is this turn's development).
        if (eot && FcEotWindowOn()) { (void)ForecastEndStepWindow(st, ai, "fc"); }
        eng.RunDuelTurn(st);
        if (s_fc_trace)
        {
            // X's creatures as the hook reads them (the attackers of every notional X turn in this turn's lookahead).
            std::string xa;
            for (const Permanent& p : st.battlefield)
            {
                if (p.controller_index != 1 || !(p.card.IsCreature() || p.is_animated)) { continue; }
                xa += p.card.m_name.str() + " " + std::to_string(CombatPowerOf(p, st)) + "/"
                    + std::to_string(p.card.m_toughness.value_or(0)) + (p.card.HasKeyword(Keyword::Defender) ? " defender" : "")
                    + "; ";
            }
            std::fprintf(stderr, "[fc-trace] seed=%llu sample=%d turn %d done wall=%.2fs units=%lld y_life=%d x_life=%d "
                         "hook_calls=%lld attacks=%lld kills=%lld x_creatures=[%s]\n",
                         static_cast<unsigned long long>(seed), sample, k,
                         std::chrono::duration<double>(std::chrono::steady_clock::now() - fc_t0).count(),
                         gamework::Used(), st.players[0].life, st.players[1].life, t_lookahead.hook_calls - hook0,
                         t_lookahead.calls - atk0, t_lookahead.kills - kill0, xa.c_str());
            std::string ya, yh;
            for (const Permanent& p : st.battlefield)
            {
                if (p.controller_index != 0 || p.card.IsLand()) { continue; }
                ya += p.card.m_name.str() + ((p.card.IsCreature() || p.is_animated)
                      ? " " + std::to_string(CombatPowerOf(p, st)) : std::string()) + "; ";
            }
            for (const Card& c : st.players[0].hand) { yh += c.m_name.str() + "; "; }
            std::fprintf(stderr, "[fc-trace] seed=%llu sample=%d turn %d y_dmg=%d y_board=[%s] y_hand=[%s]\n",
                         static_cast<unsigned long long>(seed), sample, k, life0 - st.players[1].life, ya.c_str(), yh.c_str());
        }
        cap.ft = nullptr;
        RecMark(rec, st, st.players[1].life);   // W3-HOLD H1: the end of the turn closes its last interval
        rec.ft = nullptr;
        ft.end = Snapshot(st);
        ft.burn = std::max(0, life0 - st.players[1].life - cap.combat_dmg);
        ft.combat_dmg = cap.combat_dmg;   // READ-SIDE FIDELITY AUDIT (duel/FcFidelity.h): recorded, never read in play
        // NON-DAMAGE LOSS (ForecastTurn::opp_alt_loss): a deck-out or an alternate win during this turn.
        ft.opp_alt_loss = (st.opponent_decked || st.won_by_effect) && !SideLost(st);
        // W3-HOLD H1 INVARIANT (diagnostic, MTG_DUEL_HOLD_CENSUS): the intervals partition the raw non-combat life loss.
        // A mismatch means a mark was missed (a combat the capture hook saw on a copy, a cast resolved off ResolveStack).
        static const bool s_hold_census = EnvOn("MTG_DUEL_HOLD_CENSUS");
        if (s_hold_census)
        {
            int sum = ft.burn_other;
            for (const ForecastEvent& ev : ft.events) { sum += ev.burn; }
            const int raw = life0 - st.players[1].life - cap.combat_dmg;
            if (sum != raw)
            {
                std::fprintf(stderr, "[duel-hold] H1 burn partition mismatch: seed=%llu sample=%d turn=%d events=%zu "
                             "sum=%d raw=%d\n", static_cast<unsigned long long>(seed), sample, k, ft.events.size(), sum, raw);
            }
        }
        if (s_fc_trace)
        {
            // What the turn did (its casts, its attackers) and, when the game stops here, why (diagnostic only).
            std::string ev, at;
            for (const ForecastEvent& e : ft.events) { ev += e.card.m_name.str() + (e.after_combat ? "(m2)" : "") + "; "; }
            for (int n : ft.attackers)
            {
                std::string nm = std::to_string(n);
                for (const Permanent& q : st.battlefield) { if (q.card.m_number == n - kProjBase) { nm = q.card.m_name.str(); } }
                at += nm + "; ";
            }
            std::fprintf(stderr, "[fc-trace] seed=%llu sample=%d turn %d%s casts=[%s] attackers=[%s] burn=%d round=%d "
                         "extra_pending=%d in_extra=%d y_lost=%d(draw=%d life=%d) x_lost=%d(life=%d decked=%d effect=%d) "
                         "abandoned=%d\n", static_cast<unsigned long long>(seed), sample, k, rec_turn == 0 ? " (extra)" : "",
                         ev.c_str(), at.c_str(),
                         ft.burn, st.turn_number, static_cast<int>(st.pending_extra_turns), st.in_extra_turn ? 1 : 0,
                         SideLost(st) ? 1 : 0, st.player_lost_on_draw ? 1 : 0, st.players[0].life,
                         OpponentHasLost(st) ? 1 : 0, st.players[1].life, st.opponent_decked ? 1 : 0,
                         st.won_by_effect ? 1 : 0, gamework::Abandoned() ? 1 : 0);
        }
        st.proven_no_win = false;
    };
    auto ended = [&] { return SideLost(st) || OpponentHasLost(st) || gamework::Abandoned(); };
    // s12fix-fullresume: record loop index `idx`'s snapshot with the per-game state, or nothing when it cannot be held (the
    // contract or the memory budget; a game that would resume there then plays from its start, with the same result).
    auto record_full = [&](int idx)
    {
        std::unique_ptr<FcSnap> snap(new FcSnap{ st, ai, lg, gamework::Used() });
        if (!snap->pgs.Take()) { return; }
        if (record->at.size() <= static_cast<std::size_t>(idx)) { record->at.resize(static_cast<std::size_t>(idx) + 1); }
        record->at[static_cast<std::size_t>(idx)] = std::move(snap);
    };
    // EXTRA TURNS (ForecastTurn::extra; MTG_DUEL_FC_EXTRA_TURNS, DEFAULT ON, =0 keeps each extra turn as the next entry,
    // the forecast before 2026-12-27): the forecast is indexed by round, as RunDuel's order takes an extra turn at once,
    // before the other side's next turn (E11). kMaxExtra bounds a chain of them inside one round.
    static const bool s_extra_rounds = EnvOn("MTG_DUEL_FC_EXTRA_TURNS", true);
    constexpr int kMaxExtra = 4;
    for (int k = rs != nullptr ? resume_at : 0; k < turns; ++k)
    {
        if (k >= 1 && full)
        {
            // s12fix-fullresume (FcSnap above): no cache scope; the snapshot takes the per-game state as the game holds it.
            if (record != nullptr && k >= record->from) { record_full(k); }
        }
        else if (k >= 1 && turn_scope)
        {
            // MTG_DUEL_CTR_RESUME (FcSnap above): the per-turn cache scope, then this turn's snapshot.
            // s12fix-budget #28 (MTG_DUEL_FC_CARRY_LEARNED): the scope keeps the hybrid's learned cost model (the FIT R), as
            // the default forecast does; the snapshot records it, so the resumed game is still the game from the start.
            const TurnSolver::HybridLearnedState learned = TurnSolver::SaveHybridLearnedState();
            TurnSolver::ClearPerGameCaches();
            if (carry_learned) { TurnSolver::RestoreHybridLearnedState(learned); }
            if (record != nullptr && k >= record->from)
            {
                if (record->at.size() <= static_cast<std::size_t>(k)) { record->at.resize(static_cast<std::size_t>(k) + 1); }
                record->at[static_cast<std::size_t>(k)].reset(new FcSnap{ st, ai, lg, gamework::Used() });
                if (carry_learned) { record->at[static_cast<std::size_t>(k)]->learned = learned; }
            }
        }
        // S9FIX CYCGAP (Gap B, DuelChannel.h "THE ADDITION COUNTERFACTUAL"): our permanents a lookahead line added enter
        // the forecast side's board at the start of the round the line added them in (round k + 1 here).
        if (adds != nullptr) { InsertForecastAdditions(st, *adds, k + 1); }
        ForecastTurn ft;
        play_turn(ft, k, k + 1, /*eot=*/true);
        for (int x = 0; s_extra_rounds && x < kMaxExtra && !ended() && st.NextExtraTurnIsOurs(); ++x)
        {
            ForecastTurn e;
            play_turn(e, k, 0, /*eot=*/false);
            ft.opp_alt_loss = ft.opp_alt_loss || e.opp_alt_loss;
            ft.extra.push_back(std::move(e));
        }
        out.push_back(std::move(ft));
        if (ended()) { break; }
    }
    // s12fix-cf (MTG_DUEL_FC_ADD_RESUME): a set game truncated to `turns` rounds also records the state the next loop
    // index would start from -- exactly what the loop's top does there (the per-turn cache scope, then the snapshot),
    // before any addition of the next round is inserted -- so a child set whose additions enter one round later can
    // resume from it. Only when the game did not end (an ended game has no next round; a child then plays from the start).
    if (record != nullptr && record->final_at && full && turns >= 1 && static_cast<int>(out.size()) == turns
        && !ended() && turns >= record->from)
    {
        record_full(turns);   // s12fix-fullresume: the state the next loop index would start from, no cache scope
    }
    else if (record != nullptr && record->final_at && turn_scope && turns >= 1 && static_cast<int>(out.size()) == turns
        && !ended() && turns >= record->from)
    {
        const TurnSolver::HybridLearnedState learned = TurnSolver::SaveHybridLearnedState();   // s12fix-budget #28
        TurnSolver::ClearPerGameCaches();
        if (carry_learned) { TurnSolver::RestoreHybridLearnedState(learned); }
        if (record->at.size() <= static_cast<std::size_t>(turns)) { record->at.resize(static_cast<std::size_t>(turns) + 1); }
        record->at[static_cast<std::size_t>(turns)].reset(new FcSnap{ st, ai, lg, gamework::Used() });
        if (carry_learned) { record->at[static_cast<std::size_t>(turns)]->learned = learned; }
    }
    ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
    t_cast_rec = saved_rec;
    duelhook::t_fc_cast_record = saved_record;
    if (stats != nullptr) { stats[0] = t_lookahead.hook_calls; stats[1] = t_lookahead.kills; stats[2] = gamework::Used(); }
    // s12fix-fitr: the main game's R at its end (FcFitRHarvest reads it; recorded whatever the lever says, nothing reads it then).
    if (det_out != nullptr) { TurnSolver::FitRGet(det_out->fit_r.key, det_out->fit_r.R, det_out->fit_r.n); }
    if (t_fc_digest_out != nullptr) { *t_fc_digest_out = lg.Digest(); }   // s12fix-fullresume test hook
    if (record != nullptr)
    {
        const std::lock_guard<std::mutex> lk(record->mu);
        record->turns = out;
        record->filled = true;
    }
    model_scope.reset();
    if (s_fc_trace) { fc_done.store(true); fc_watch.join(); gamework::PublishTo(nullptr, nullptr); }
    gamework::End();
    eng.SetLogger(nullptr);
    return out;
}

// K JOINT SAMPLES (NcK.h): the forecasts of one real turn, by sample (null = no forecast: only the own library is sampled).
struct NcKSamples { std::vector<const Forecast*> f; };
static void InstallNcKSample(void* ctx, int k)
{
    const NcKSamples& c = *static_cast<const NcKSamples*>(ctx);
    const std::size_t i = static_cast<std::size_t>(k);
    const Forecast* f = (i < c.f.size()) ? c.f[i] : (c.f.empty() ? nullptr : c.f[0]);
    // A forecast changes what the lookahead's opponent turns do without changing the state: no per-game cache entry
    // made under another sample's forecast (or another sample's library) may be read under this one.
    TurnSolver::ClearPerGameCaches();
    t_lookahead.forecast = f;
    t_la_trace_k = k;   // MTG_DUEL_LA_TRACE's sample filter (DuelChannel.cpp; diagnostic only)
}

// A forecast scratch thread's preparation: Y's thread settings, and the goldfish setup's thread-local side effects
// (deck numbering, ...) as on Y's own thread; the state it builds is discarded.
static void PrepareForecastThread(const SideConfig& ycfg, int gi)
{
    InstallThreadSettings(ycfg);
    const int sgi = ycfg.game_index >= 0 ? ycfg.game_index : gi;
    GameState scratch = GoldFishRunner::SetupGame(*ycfg.deck, ycfg.seed, sgi);
    GoldFishRunner::PopulateOpponentSpawns(scratch, sgi);
}
}  // namespace

bool HumanLiveWaveCounters(const GameState& act, std::vector<std::pair<int, int>>& out)
{
    out.clear();
    const RespCtx* rp = t_resp;
    if (rp == nullptr || &act != rp->real || (HumanResponder(rp) == nullptr && HumanActive(rp) == nullptr)) { return false; }
    for (const auto& [wnum, cnt] : rp->wave_all)
    {
        bool present = false;
        for (const Permanent& p : act.battlefield)
        {
            if (p.card.m_number == kProjBase + wnum && p.controller_index != act.active_player_index) { present = true; break; }
        }
        if (present) { out.emplace_back(wnum, std::max(0, WaveLeft(act, *rp, wnum, cnt))); }
    }
    return !out.empty();
}

std::vector<std::pair<int, int>> HumanAttackDeclaration(HumanSide& human, const GameState& s, const std::vector<int>& natural)
{
    const int active = s.active_player_index;
    std::vector<const Permanent*> walkers;
    for (const Permanent& q : s.battlefield)
    { if (q.controller_index != active && q.card.HasType(CardType::Planeswalker)) { walkers.push_back(&q); } }
    std::string walkers_json = "[";
    for (std::size_t w = 0; w < walkers.size(); ++w)
    {
        walkers_json += std::string(w ? ", " : "") + "{ \"num\": " + std::to_string(FrameNumber(walkers[w]->card.m_number))
                      + ", \"loyalty\": " + std::to_string(walkers[w]->loyalty) + " }";
    }
    walkers_json += "]";
    std::vector<std::pair<int, int>> decl;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != active || !CanAttackFull(p, s.battlefield, active)) { continue; }
        if (BridgeForbidsAttack(s, p)) { continue; }   // 8 Rack R8-E: Ensnaring Bridge (CR 101.2)
        const int num = p.card.m_number;
        HumanAsk a;
        a.type = "duel_attack";
        a.prompt = "Attack with " + PermLabel(s, p) + "?";
        a.options.push_back(HumanOption{ "Don't attack", {} });
        a.options.push_back(HumanOption{ "Attack the opponent", { num } });
        for (const Permanent* w : walkers)
        {
            std::string wn = w->card.m_name.str();   // a projection's name ends " (opp)": the walker is the opponent's
            if (wn.size() > 6 && wn.compare(wn.size() - 6, 6, " (opp)") == 0) { wn.resize(wn.size() - 6); }
            a.options.push_back(HumanOption{ "Attack " + wn + " (loyalty "
                                             + std::to_string(w->loyalty) + ")", { num, FrameNumber(w->card.m_number) } });
        }
        const bool engine_attacks = std::find(natural.begin(), natural.end(), num) != natural.end();
        a.default_index = engine_attacks ? 1 : 0;
        if (engine_attacks)
        {
            const int nw = dmgrx::AttackPwTarget(s, num);
            for (std::size_t w = 0; w < walkers.size(); ++w)
            { if (walkers[w]->card.m_number == nw) { a.default_index = 2 + static_cast<int>(w); } }
        }
        a.extra_json = "\"attacker\": " + std::to_string(num) + ", \"engine_attacks\": "
                     + (engine_attacks ? "true" : "false") + ", \"walkers\": " + walkers_json;
        const int k = std::clamp(human.Ask(a), 0, static_cast<int>(a.options.size()) - 1);
        if (k == 1) { decl.emplace_back(num, 0); }
        else if (k >= 2) { decl.emplace_back(num, walkers[static_cast<std::size_t>(k - 2)]->card.m_number); }
    }
    return decl;
}

namespace
{
thread_local HumanSide* t_human_atk_side = nullptr;
thread_local const GameState* t_human_atk_state = nullptr;
bool HumanAttackHook(GameState& s, const std::vector<int>& natural, std::vector<std::pair<int, int>>& decl)
{
    if (t_human_atk_side == nullptr || &s != t_human_atk_state) { return false; }
    decl = HumanAttackDeclaration(*t_human_atk_side, s, natural);
    return true;
}
}  // namespace

void InstallHumanAttack(HumanSide* h, const GameState* own)
{
    t_human_atk_side = h;
    t_human_atk_state = h != nullptr ? own : nullptr;
    duelhook::t_human_attack = h != nullptr ? &HumanAttackHook : nullptr;
}

// W3-ZN: a HUMAN defender's choice outside combat (DuelHuman.h HumanDefenderPicks).
std::vector<int> HumanDefenderPicks(HumanSide& human, const GameState& s, int defender, int kind, int n)
{
    const bool edict = kind == static_cast<int>(duelhook::DefenderPick::EdictCreatures);
    std::vector<int> pool;
    std::vector<std::string> labels;
    if (edict)
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != defender || !(p.card.IsCreature() || p.is_animated)) { continue; }
            pool.push_back(p.card.m_number);
            labels.push_back("Sacrifice " + PermLabel(s, p));
        }
    }
    else
    {
        for (const Card& c : s.players[static_cast<std::size_t>(defender)].graveyard)
        {
            pool.push_back(c.m_number);
            labels.push_back("Exile " + c.m_name.str() + " from your graveyard");
        }
    }
    if (static_cast<int>(pool.size()) <= n) { return pool; }   // all of them: no choice, no frame
    std::vector<int> picked;
    while (static_cast<int>(picked.size()) < n && !pool.empty())
    {
        HumanAsk q;
        q.type = edict ? "duel_edict" : "duel_graveyard_exile";
        q.active = &s;
        const int left = n - static_cast<int>(picked.size());
        q.prompt = edict ? ("Sacrifice " + std::to_string(n) + " creatures: which one? (" + std::to_string(left) + " left)")
                         : ("Exile " + std::to_string(n) + " card(s) from your graveyard: which one? (" + std::to_string(left)
                            + " left)");
        for (std::size_t i = 0; i < pool.size(); ++i) { q.options.push_back(HumanOption{ labels[i], { pool[i] } }); }
        q.extra_json = std::string("\"kind\": ") + std::to_string(kind) + ", \"n\": " + std::to_string(n)
                     + ", \"left\": " + std::to_string(left);
        const int k = std::clamp(human.Ask(q), 0, static_cast<int>(pool.size()) - 1);
        picked.push_back(pool[static_cast<std::size_t>(k)]);
        pool.erase(pool.begin() + k);
        labels.erase(labels.begin() + k);
    }
    return picked;
}

std::vector<int> HumanAnnihilatorPicks(HumanSide& human, const GameState& s, int defender, int n)
{
    std::vector<int> pool;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == defender) { pool.push_back(p.card.m_number); } }
    if (static_cast<int>(pool.size()) <= n) { return pool; }   // all of them: no choice, no frame
    std::vector<int> picked;
    while (static_cast<int>(picked.size()) < n && !pool.empty())
    {
        HumanAsk q;
        q.type = "duel_annihilator";
        q.active = &s;
        const int left = n - static_cast<int>(picked.size());
        q.prompt = "Annihilator " + std::to_string(n) + ": sacrifice which permanent? (" + std::to_string(left)
                 + " left to sacrifice)";
        for (int num : pool)
        {
            for (const Permanent& p : s.battlefield)
            {
                if (p.card.m_number != num) { continue; }
                q.options.push_back(HumanOption{ "Sacrifice " + PermLabel(s, p), { num } });
                break;
            }
        }
        q.extra_json = "\"annihilator\": " + std::to_string(n) + ", \"left\": " + std::to_string(left);
        const int k = std::clamp(human.Ask(q), 0, static_cast<int>(pool.size()) - 1);
        picked.push_back(pool[static_cast<std::size_t>(k)]);
        pool.erase(pool.begin() + k);
    }
    return picked;
}

// TEST ENTRY (test_duel_sweep_s1.cpp): one forecast game of Y from `st`, on a fresh thread prepared as MakeForecast
// prepares its scratch thread. `out` = {lookahead hook calls, deaths in them, the game's units, forecast turns played}.
void DuelSweepS1PlayForecastForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns,
                                    std::uint64_t seed, int gi, long long out[4])
{
    std::thread t([&]
    {
        PrepareForecastThread(ycfg, gi);
        const std::vector<ForecastTurn> f = PlayForecast(ycfg, yai, st, turns, seed, /*abandon_units=*/0, 0, out);
        out[3] = static_cast<long long>(f.size());
        TurnSolver::ClearPerGameCaches();
    });
    t.join();
}

// TEST ENTRY (test_duel_forecast_threat.cpp): one forecast game of Y from `st` as above, returning its turns.
std::vector<ForecastTurn> DuelPlayForecastForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns,
                                                  std::uint64_t seed, int gi)
{
    std::vector<ForecastTurn> f;
    std::thread t([&]
    {
        PrepareForecastThread(ycfg, gi);
        f = PlayForecast(ycfg, yai, st, turns, seed, /*abandon_units=*/0, 0);
        TurnSolver::ClearPerGameCaches();
    });
    t.join();
    return f;
}

// TEST ENTRY (test_s12fix_fitr.cpp): one forecast game of Y from `st` as PlayForecast plays a MAIN game (it records its FIT R),
// on a fresh thread prepared as MakeForecast prepares its scratch thread, with `seed_r` as the carried R (null: none) and the
// carry forced to `mode` (0 off, 1 apply, 2 verify). Out: the game's recorded R, its turns fingerprint and its game units.
void DuelPlayForecastFitRForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                                 int gi, const FcFitR* seed_r, int mode, FcFitR& out_r, std::string& fp, long long& units)
{
    std::thread t([&]
    {
        t_fitr_force = mode;
        const FcFitRScope scope(seed_r != nullptr ? std::make_shared<const FcFitR>(*seed_r) : nullptr);
        PrepareForecastThread(ycfg, gi);
        Forecast rec;
        long long st3[3] = { 0, 0, 0 };
        const std::vector<ForecastTurn> f = PlayForecast(ycfg, yai, st, turns, seed, /*abandon_units=*/0, 0, st3, nullptr,
                                                         nullptr, &rec);
        TurnSolver::ClearPerGameCaches();
        out_r = rec.fit_r;
        fp = FcFingerprint(f);
        units = st3[2];
        t_fitr_force = -1;
    });
    t.join();
}

// TEST ENTRY (test_duel_forecast_threat.cpp): MTG_DUEL_CTR_RESUME's identity (FcSnap above), forced on for this thread.
// On one thread prepared as MakeForecast prepares its scratch thread: the forecast game of Y from `st`, recorded; a chain
// returning (to hand) the first spell of the first forecast turn after the first that casts one; that chain's replay from
// the start and the replay resumed from the recorded snapshot. fp = {the recorded game, the replay from the start, the
// resumed replay} (FcFingerprint), units = {from the start, resumed}, `resume_at` = the loop index resumed at. False when
// no forecast turn after the first casts a spell (nothing to strike).
bool DuelCtrResumeCheckForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns,
                               std::uint64_t seed, int gi, std::string fp[3], long long units[2], int& resume_at)
{
    bool found = false;
    std::thread t([&]
    {
        t_ctr_resume_force = 1;
        t_full_resume_force = 0;   // s12fix-fullresume: this entry checks the per-turn-clear scope (the full route has its own)
        FcSnapStore store;
        PrepareForecastThread(ycfg, gi);
        const std::vector<ForecastTurn> rec = PlayForecast(ycfg, yai, st, turns, seed, /*abandon_units=*/0, 0, nullptr,
                                                           nullptr, nullptr, nullptr, &store);
        TurnSolver::ClearPerGameCaches();
        std::vector<int> chain;
        for (std::size_t k = 1; k < rec.size() && chain.empty(); ++k)
        {
            if (rec[k].events.empty()) { continue; }
            chain.push_back(PackStrike(static_cast<int>(k) + 1, rec[k].events[0].seq, 1));
            resume_at = static_cast<int>(k);
        }
        if (!chain.empty() && static_cast<std::size_t>(resume_at) < store.at.size()
            && store.at[static_cast<std::size_t>(resume_at)] != nullptr)
        {
            long long a[3] = { 0, 0, 0 }, b[3] = { 0, 0, 0 };
            PrepareForecastThread(ycfg, gi);
            const std::vector<ForecastTurn> r0 = PlayForecast(ycfg, yai, st, turns, seed, 0, 0, a, &chain);
            TurnSolver::ClearPerGameCaches();
            PrepareForecastThread(ycfg, gi);
            const std::vector<ForecastTurn> r1 = PlayForecast(ycfg, yai, st, turns, seed, 0, 0, b, &chain, nullptr, nullptr,
                                                              nullptr, &store, resume_at);
            TurnSolver::ClearPerGameCaches();
            fp[0] = FcFingerprint(rec);
            fp[1] = FcFingerprint(r0);
            fp[2] = FcFingerprint(r1);
            units[0] = a[2];
            units[1] = b[2];
            found = true;
        }
        t_ctr_resume_force = -1;
    });
    t.join();
    return found;
}

// TEST ENTRY (test_s12fix_cf.cpp): MTG_DUEL_FC_ADD_RESUME's identity, under MTG_DUEL_CTR_RESUME's per-turn cache scope (forced
// on for this thread). On one thread prepared as the maker prepares its scratch thread, for the forecast game of Y from `st`:
//   case 0: the parent is the game with no addition (recorded, every index); the child adds `a` at round `turns`.
//   case 1: the parent adds `a` at round 2 and is truncated to 2 rounds (MTG_DUEL_FC_ADD_TRUNC's shape: recorded from index
//           2, with the state after its last round); the child adds `a` at round 2 and `b` at round `turns` (= 3).
// fp[c] = {the child from the start, the child resumed from the parent's snapshot} (FcFingerprint), units[c] likewise.
// False when a parent snapshot is missing (the parent's game ended early).
bool DuelAddResumeCheckForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                               int gi, const Permanent& a, const Permanent& b, std::string fp[2][2], long long units[2][2])
{
    bool ok = true;
    std::thread t([&]
    {
        t_ctr_resume_force = 1;
        t_full_resume_force = 0;   // s12fix-fullresume: this entry checks the per-turn-clear scope (the full route has its own)
        auto add = [](const Permanent& p, int at)
        {
            ForecastRemoval r;
            r.num = p.card.m_number;
            r.dest = 8;
            r.at = at;
            r.pos = (at << 24) | FcAddKey(p);
            r.add = std::make_shared<const Permanent>(p);
            return r;
        };
        for (int c = 0; c < 2 && ok; ++c)
        {
            std::vector<ForecastRemoval> parent_adds, child_adds;
            if (c == 1) { parent_adds.push_back(add(a, 2)); }
            child_adds = parent_adds;
            child_adds.push_back(add(c == 0 ? a : b, turns));
            const int parent_turns = c == 0 ? turns : 2;
            const int resume_at = turns - 1;
            FcSnapStore store;
            store.from = c == 0 ? 1 : 2;
            store.final_at = c == 1;
            PrepareForecastThread(ycfg, gi);
            (void)PlayForecast(ycfg, yai, st, parent_turns, seed, 0, 0, nullptr, nullptr, nullptr, nullptr, &store, nullptr, -1,
                               parent_adds.empty() ? nullptr : &parent_adds);
            TurnSolver::ClearPerGameCaches();
            if (static_cast<std::size_t>(resume_at) >= store.at.size() || store.at[static_cast<std::size_t>(resume_at)] == nullptr)
            { ok = false; break; }
            long long u0[3] = { 0, 0, 0 }, u1[3] = { 0, 0, 0 };
            PrepareForecastThread(ycfg, gi);
            const std::vector<ForecastTurn> r0 = PlayForecast(ycfg, yai, st, turns, seed, 0, 0, u0, nullptr, nullptr, nullptr,
                                                              nullptr, nullptr, -1, &child_adds);
            TurnSolver::ClearPerGameCaches();
            PrepareForecastThread(ycfg, gi);
            const std::vector<ForecastTurn> r1 = PlayForecast(ycfg, yai, st, turns, seed, 0, 0, u1, nullptr, nullptr, nullptr,
                                                              nullptr, &store, resume_at, &child_adds);
            TurnSolver::ClearPerGameCaches();
            fp[c][0] = FcFingerprint(r0);
            fp[c][1] = FcFingerprint(r1);
            units[c][0] = u0[2];
            units[c][1] = u1[2];
        }
        t_ctr_resume_force = -1;
    });
    t.join();
    return ok;
}

// TEST ENTRY (test_s12fix_fullresume.cpp): FULL RESUME IDENTITY (MTG_DUEL_FC_FULL_RESUME, FcSnap above). For the forecast game of
// Y from `st` over `turns` (= 3) rounds, and an addition `a` entering at round r = 2 (case 0) or r = 3 (case 1):
//   DEFAULT: the child game {a@r} played from its start with MTG_DUEL_CTR_RESUME OFF -- the default forecast game, warm caches
//            across its rounds, no snapshot, no scope;
//   FULL:    the parent game (no addition) played with MTG_DUEL_CTR_RESUME + full resume ON, recording every index; then the
//            child resumed from the parent's snapshot at the start of round r (loop index r - 1). Case 0 resumes on the
//            recording thread (its decision epoch has run ahead of the snapshot's: the epoch rebase), case 1 on a fresh thread.
// fp[c] / units[c] / digest[c] = {DEFAULT child, resumed child}. parent_fp / parent_units / parent_digest = {the parent played
// with the default forecast, the parent recorded under full resume}: recording a snapshot must not move the game either.
// False when a snapshot is missing (the parent ended early, or the per-game state could not be held).
bool DuelFullResumeCheckForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                                int gi, const Permanent& a, std::string fp[2][2], long long units[2][2],
                                std::uint64_t digest[2][2], std::string parent_fp[2], long long parent_units[2],
                                std::uint64_t parent_digest[2])
{
    bool ok = true;
    std::thread t([&]
    {
        auto add = [](const Permanent& p, int at)
        {
            ForecastRemoval r;
            r.num = p.card.m_number;
            r.dest = 8;
            r.at = at;
            r.pos = (at << 24) | FcAddKey(p);
            r.add = std::make_shared<const Permanent>(p);
            return r;
        };
        // One forecast game on this thread, prepared as the maker prepares its scratch thread; `ctr` / `fullr` force the flags.
        auto play = [&](int ctr, int fullr, const std::vector<ForecastRemoval>* adds, FcSnapStore* record,
                        const FcSnapStore* resume, int resume_at, std::string& f, long long& u, std::uint64_t& d)
        {
            t_ctr_resume_force = ctr;
            t_full_resume_force = fullr;
            long long st3[3] = { 0, 0, 0 };
            std::uint64_t dg = 0;
            t_fc_digest_out = &dg;
            PrepareForecastThread(ycfg, gi);
            const std::vector<ForecastTurn> r = PlayForecast(ycfg, yai, st, turns, seed, 0, 0, st3, nullptr, nullptr, nullptr,
                                                             record, resume, resume_at, adds);
            TurnSolver::ClearPerGameCaches();
            t_fc_digest_out = nullptr;
            t_ctr_resume_force = -1;
            t_full_resume_force = -1;
            f = FcFingerprint(r);
            u = st3[2];
            d = dg;
        };
        FcSnapStore store;
        store.from = 1;
        play(0, 0, nullptr, nullptr, nullptr, -1, parent_fp[0], parent_units[0], parent_digest[0]);
        play(1, 1, nullptr, &store, nullptr, -1, parent_fp[1], parent_units[1], parent_digest[1]);
        for (int c = 0; c < 2 && ok; ++c)
        {
            const int r = c + 2;
            const std::vector<ForecastRemoval> adds = { add(a, r) };
            const std::size_t j = static_cast<std::size_t>(r - 1);
            if (j >= store.at.size() || store.at[j] == nullptr || store.at[j]->pgs.state == nullptr) { ok = false; break; }
            play(0, 0, &adds, nullptr, nullptr, -1, fp[c][0], units[c][0], digest[c][0]);
            if (c == 0) { play(1, 1, &adds, nullptr, &store, r - 1, fp[c][1], units[c][1], digest[c][1]); }
            else
            {
                std::thread t2([&] { play(1, 1, &adds, nullptr, &store, r - 1, fp[c][1], units[c][1], digest[c][1]); });
                t2.join();
            }
        }
    });
    t.join();
    return ok;
}

// TEST ENTRY (test_idea_reuse.cpp): THE COPY FOLD's premise on one fixture (DuelChannel.h CfCopyFoldOn). On a thread prepared
// as the maker prepares its scratch thread, Y's forecast game from `st` is played twice: once with `a` added at round `at`,
// once with `b` (the same projection under another number) added at round `at`. sig[0] = the `a` game's output renamed to
// `b`'s number (CfRemapTurns: what the fold would hand the `b` line), sig[1] = the `b` game's own output (CfOutputSig);
// units[0] / units[1] their game units. The fold's premise on this fixture: sig[0] == sig[1] and units[0] == units[1].
void DuelCopyFoldCheckForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                              int gi, const Permanent& a, const Permanent& b, int at, std::uint64_t sig[2], long long units[2])
{
    std::thread t([&]
    {
        auto add = [at](const Permanent& p)
        {
            ForecastRemoval r;
            r.num = p.card.m_number;
            r.dest = 8;
            r.at = at;
            r.pos = (at << 24) | FcAddKey(p);
            r.add = std::make_shared<const Permanent>(p);
            return r;
        };
        const std::vector<ForecastRemoval> adds_a = { add(a) }, adds_b = { add(b) };
        long long ua[3] = { 0, 0, 0 }, ub[3] = { 0, 0, 0 };
        PrepareForecastThread(ycfg, gi);
        std::vector<ForecastTurn> ra = PlayForecast(ycfg, yai, st, turns, seed, 0, 0, ua, nullptr, nullptr, nullptr, nullptr,
                                                    nullptr, -1, &adds_a);
        TurnSolver::ClearPerGameCaches();
        PrepareForecastThread(ycfg, gi);
        const std::vector<ForecastTurn> rb = PlayForecast(ycfg, yai, st, turns, seed, 0, 0, ub, nullptr, nullptr, nullptr,
                                                          nullptr, nullptr, -1, &adds_b);
        TurnSolver::ClearPerGameCaches();
        CfRemapTurns(ra, { { a.card.m_number - kProjBase, b.card.m_number - kProjBase } });
        sig[0] = CfOutputSig(ra);
        sig[1] = CfOutputSig(rb);
        units[0] = ua[2];
        units[1] = ub[2];
    });
    t.join();
}

// TEST ENTRY (test_duel_wave_attack.cpp): the active side's after-blockers priority (ActiveAfterBlockersPut) on `s`,
// with the window mask read as RunDuel reads it and no scorer side installed (the leaf scorer is FovLeafScore). Returns
// whether X acted; `line` receives the window's log line ("active after-blockers: ...").
bool DuelWaveActiveAfterBlockersForTest(GameState& s, const duelhook::PrioritySite& site, std::string* line)
{
    RespCtx r;
    r.real = &s;
    r.log = true;
    r.x_win_mask = opresp::ActiveWindows(s);
    const bool acted = ActiveAfterBlockersPut(r, s, site);
    if (line != nullptr) { *line = r.lines.empty() ? std::string() : r.lines.back(); }
    return acted;
}

namespace
{

// LAZY COUNTERFACTUALS (DuelChannel.h ForecastAlt; MTG_DUEL_ALT_LAZY, DEFAULT ON, =0 restores the eager loop).
static bool AltLazyOn() { static const bool v = EnvOn("MTG_DUEL_ALT_LAZY", true); return v; }

// S8FIX LAZYFC (logs/duel/s8fix-lazyfc.md; DuelChannel.h ForecastLazy): MTG_FCAST_LAZY, DEFAULT ON (a sound fold: every
// read sees the forecast the up-front route computes, and a forecast nobody reads is never played); =0 plays every main
// forecast up front, exactly as before (the identity check's control arm). Per job (heurarm FCAST_LAZY), read on the duel
// driver's thread in MakeForecast, so the job's "flags" (side A's block) govern BOTH sides' forecasts.
// t_fcast_lazy_force: the unit tests' seam (-1 = the lever; 0 / 1 = forced on this thread).
thread_local int t_fcast_lazy_force = -1;
static bool FcastLazyOn()
{
    if (t_fcast_lazy_force >= 0) { return t_fcast_lazy_force != 0; }
    static const bool env = EnvOn("MTG_FCAST_LAZY", true);   // DEFAULT ON; =0 disables
    return heurarm::Flag(heurarm::FCAST_LAZY, env);
}
// AN ANIMATED NONCREATURE KEEPS ITS COUNTERFACTUAL (s8fix-eefov item 3; MTG_DUEL_FC_ALT_ANIMATED, DEFAULT ON, =0 restores
// the old skip). MakeForecast plays "Y without permanent p" for each noncreature nonland permanent, and for a creature only
// when the forecast burns us: a creature's threat is its attack, which the lookahead already takes off the board when a line
// removes it. The test read the CURRENT types, so a noncreature that the OTHER side's Opalescence animates (cross-side type
// statics: Enchanted Evening's Opalescence makes Unpredictable Cyclone a 5/5) counted as a creature and got no
// counterfactual. Its value is not its attack: S8__EE__Cyclone__00 r4 seq 43-44, the forecast of Cyclone's next round read
// `extra=1` (the cycle's walk into Emrakul and the extra turn), and with no alternative for the animated Cyclone a line that
// hard-casts Force of Vigor on it read the very same forecast as one that ignores it, so every world was no-win and the
// turn cast a second Opalescence. The test now reads the PRINTED card: a permanent that is a creature only by another
// effect is a noncreature here. Completeness only (one more LAZY alternative, played only when a line removes that
// permanent); nothing is pruned.
static bool FcAltAnimatedOn() { static const bool v = EnvOn("MTG_DUEL_FC_ALT_ANIMATED", true); return v; }
}   // namespace
bool ForecastAltSkipsAsCreature(const Permanent& p)
{
    if (!(p.card.IsCreature() || p.is_animated)) { return false; }
    if (!FcAltAnimatedOn()) { return true; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
    return d == nullptr || d->card.IsCreature();
}
namespace
{

// A lazy counterfactual's CPU into `lazy_cpu_us` (MakeForecast's): every lazy alternative of one forecast -- removal
// (ForecastAlt), land (W3-LDF ForecastRemovalAlt), counter (W3-HOLD ForecastCounterAlts) -- may be first read on a
// different thread (the scratch-race forecast follow-up), so every booking takes this one lock (W3-LDF review item 5).
static void BookLazyCpu(long long* lazy_cpu_us, long long d)
{
    if (lazy_cpu_us == nullptr) { return; }
    static std::mutex s_mx;
    const std::lock_guard<std::mutex> lk(s_mx);
    *lazy_cpu_us += d;
}

// W3-HOLD H5: THE COUNTER COUNTERFACTUALS of one forecast (DuelChannel.h ForecastCounterAlts): each chain of strikes is the
// forecast game from `st` replayed by the same engine copy with the same seed and sample, on a fresh scratch thread
// prepared exactly as the forecast's (so every turn before a strike, and the strike's turn up to the countered spell,
// replay identically), its recorder countering the struck spells. Lazy and memoised per chain; its CPU goes to
// `lazy_cpu_us` as a lazy removal alternative's does. Each replay also carries its game units (the reader's price,
// MTG_DUEL_CTR_REPLAY_CHARGE: DuelHold.h ChargeCtrReplay).
// `snaps` (MTG_DUEL_CTR_RESUME, FcSnap above): the recorded game this forecast's replays may resume from (null or
// unfilled: every replay plays from the start, as before).
static std::shared_ptr<const ForecastCounterAlts> CounterAltsFor(const SideConfig* ycfg, std::shared_ptr<const AIEngine> yai,
                                                                 std::shared_ptr<const GameState> st, int turns,
                                                                 std::uint64_t seed, long long abandon_units, int gi,
                                                                 long long* lazy_cpu_us, int sample,
                                                                 std::shared_ptr<FcSnapStore> snaps = nullptr,
                                                                 std::shared_ptr<const FcFitR> fitr = nullptr)
{
    auto c = std::make_shared<ForecastCounterAlts>();
    c->make = [ycfg, yai, st, turns, seed, abandon_units, gi, lazy_cpu_us, sample, snaps, fitr](const std::vector<int>& chain)
    {
        ForecastCounterAlts::Made m;
        duelcost::Acc* const dc_sink = &duelcost::t_acc;   // duel-speed (LOG ONLY): the READER's accumulator
        PooledThread t;
        t.Run([&]
        {
            const FcFitRScope fitr_scope(fitr);   // s12fix-fitr: the forecast's carried FIT R (THE FIT R CARRY)
            const long long l0 = ThisThreadCpuUs();
            // MTG_DUEL_CTR_RESUME: the loop index of the first struck forecast turn (a strike code's turn is 1-based), when
            // the recorded game holds a snapshot there; -1 = play from the start.
            int j = -1;
            if (snaps != nullptr && CtrResumeOn() && !chain.empty())
            {
                int first = INT_MAX;
                for (const int code : chain) { first = std::min(first, StrikeTurn(code)); }
                const std::lock_guard<std::mutex> lk(snaps->mu);
                if (snaps->filled && first >= 2 && static_cast<std::size_t>(first - 1) < snaps->at.size()
                    && snaps->at[static_cast<std::size_t>(first - 1)] != nullptr)
                { j = first - 1; }
            }
            static const bool s_verify = EnvOn("MTG_DUEL_CTR_RESUME_VERIFY");   // DIAGNOSTIC, default off
            if (j < 0 || s_verify)
            {
                long long st3[3] = { 0, 0, 0 };
                PrepareForecastThread(*ycfg, gi);
                m.turns = PlayForecast(*ycfg, *yai, *st, turns, seed, abandon_units, sample, st3, &chain);
                TurnSolver::ClearPerGameCaches();
                m.units = st3[2];
            }
            if (j >= 1)
            {
                long long r3[3] = { 0, 0, 0 };
                PrepareForecastThread(*ycfg, gi);
                std::vector<ForecastTurn> r = PlayForecast(*ycfg, *yai, *st, turns, seed, abandon_units, sample, r3, &chain,
                                                           nullptr, nullptr, nullptr, snaps.get(), j);
                TurnSolver::ClearPerGameCaches();
                if (s_verify)
                {
                    // The from-start replay above is the one used; the resumed one must equal it.
                    const bool same = FcFingerprint(r) == FcFingerprint(m.turns) && r3[2] == m.units;
                    std::fprintf(stderr, "[ctr-resume] verify seed=%llu sample=%d chain=%zu resume_at=%d same=%d units=%lld/%lld "
                                 "turns=%zu/%zu\n", static_cast<unsigned long long>(seed), sample, chain.size(), j,
                                 same ? 1 : 0, m.units, r3[2], m.turns.size(), r.size());
                }
                else
                {
                    m.turns = std::move(r);
                    m.units = r3[2];
                }
            }
            {
                const long long d = ThisThreadCpuUs() - l0;
                BookLazyCpu(lazy_cpu_us, d);
                duelcost::Book(dc_sink, duelcost::kCtr, d, m.units);   // duel-speed (LOG ONLY): counter replay
            }
        });
        return m;
    };
    return c;
}

// E8 IN THE DEVELOPMENT FORECAST (duel forecast fix, 2026-12-27; logs/duel/duel-forecast.md; MTG_DUEL_FC_LIBRARY, DEFAULT
// ON, =0 restores the defect for an A/B). The forecaster X projects its own board into Y's forecast state (xv). The real
// exchange sends a library READER (a deck that mills or exiles from the other side's library: ReadsOpponentLibrary --
// Unpredictable Cyclone's Ulamog, the Ceaseless Hunger) the other side's library, hidden (HiddenLibrary), and Project empties
// the projected library of every view without one. The forecast's xv carried none, while the reader's state keeps
// opponent_library_dealt (sticky), so the forecast side's first end-of-turn opponent draw DECKED X: every forecast of a
// reader ended after one turn as a "win" (OpponentHasLost), and the reader's own searches inside the forecast saw every line
// win that turn, so it developed nothing. In set6 every Cyclone forecast read `burn=0 atk=0` (66 of 74 were one turn
// long), so Enchanted Evening's lookahead saw no Cyclone threat at all (CEN__Cyclone__EE__00 round 3: Oblivion Ring on its
// own Utopia Sprawl). The window scorer (FovForecast's with_lib) and the end-step sync (CarryProjectedLibrary) had been
// fixed for this same defect; this is the third site. The library is X's hidden one as the next real view would carry
// it: its size is public, its cards a seeded shuffle of X's hidden pool (hand and library), never X's real order.
void ForecastViewLibrary(PublicView& xv, const GameState& xst, bool y_reads_lib, std::uint64_t fseed)
{
    static const bool on = EnvOn("MTG_DUEL_FC_LIBRARY", true);
    if (!on || !y_reads_lib) { return; }
    xv.has_library = true;
    xv.library = HiddenLibrary(xst, fseed ^ 0x46434C4942ull);
}

// FCOST S3 (logs/duel/forecast-cost.md S3; MTG_FCAST_SOUND_FOLDS, DEFAULT ON): the [duel-dev] line's alternatives of
// sample 0. It summed fa.Turns() for every one ("the log forces a lazy one"), which played every lazy alternative of
// sample 0 in every `log: true` batch, defeating the lazy fix there (set7: 126 forced in Cyclone's 53 Enchanted Evening
// forecast rounds). Now a not-yet-played alternative prints `alt#<n>:lazy`; a played one (or one computed up front,
// MTG_DUEL_ALT_LAZY=0) prints its burn as before. LOG ONLY: a lazy game is a pure function of the forecast's inputs, so
// when (or whether) the log plays it changes no game; the duel digests are unchanged. =0 restores the forcing log.
static std::string DevAltLog(const Forecast& fc)
{
    std::string fl;
    const bool fold = FcastSoundFoldsOn();
    for (const ForecastAlt& fa : fc.alt)
    {
        if (fold && !fa.Ready()) { fl += " alt#" + std::to_string(fa.num - kProjBase) + ":lazy"; continue; }
        int b = 0;
        for (const ForecastTurn& ft : fa.Turns()) { b += ft.burn; }
        fl += " alt#" + std::to_string(fa.num - kProjBase) + ":burn=" + std::to_string(b);
    }
    return fl;
}

// The [duel-dev] line's forecast part for sample 0: "turns=<n>", each turn, and the alternatives (DevAltLog), from its
// content. S8FIX LAZYFC: a deferred forecast that nothing has read prints "turns=lazy" -- the log never plays it (as S3
// for the alternatives) -- and with the lever on the line is printed after the turn (RunDuel / RunSplitHalf), so it shows
// the forecast whenever the turn read it. LOG ONLY.
static std::string DevForecastLog(const Forecast& fc0)
{
    if (!fc0.Played()) { return "turns=lazy"; }
    const Forecast& fc = fc0.Content();
    std::string fl = "turns=" + std::to_string(fc.turns.size());
    for (const ForecastTurn& ft : fc.turns)
    {
        fl += " [burn=" + std::to_string(ft.burn) + " atk=" + std::to_string(ft.attackers.size())
            + " perms=" + std::to_string(ft.end.perms.size()) + ForecastHitsLog(ft)
            + (ft.extra.empty() ? std::string() : " extra=" + std::to_string(ft.extra.size()) + ":atk="
               + std::to_string(ft.extra.back().attackers.size()))
            + (ft.opp_alt_loss ? " altloss" : "") + "]";
    }
    fl += DevAltLog(fc);   // FCOST S3: a lazy alternative not yet played prints as lazy
    return fl;
}

// S8FIX LAZYFC instrumentation (LOG ONLY; the [duel-turn] fc_read / fc_made / fc_k fields): of this half-turn's K main
// forecasts, how many some reader asked for (Body()) and how many were computed (up front: all K; deferred: the ones
// played), and the deferred games' CPU (for the [duel-dev] line's cpu_ms). Read after the turn, when every reader is done.
// The identity check: fc_made with the lever on equals fc_read with it off, half-turn by half-turn.
struct FcReads
{
    int k = 0, read = 0, made = 0;
    long long lazy_us = 0;
};
static FcReads CountFcReads(const std::optional<Forecast>& fc, const std::vector<Forecast>& fck)
{
    FcReads r;
    const auto one = [&r](const Forecast& f)
    {
        ++r.k;
        const bool deferred = f.lazy && f.lazy->deferred;
        if (f.lazy && f.lazy->read.load(std::memory_order_relaxed)) { ++r.read; }
        if (!deferred) { ++r.made; }
        else if (f.lazy->done.load(std::memory_order_acquire)) { ++r.made; r.lazy_us += f.lazy->cpu_us; }
    };
    if (fc) { one(*fc); }
    for (const Forecast& f : fck) { one(f); }
    return r;
}

// FCOST O1: a side's CPU so far in this duel, by the same sum as its final [duel] / [duel-cost] figure (`finish`): its
// own pooled thread's CPU since the duel took it plus every scratch booking (mulligan, forecasts and their
// counterfactuals, pitch, exchange, devil, windows, sweeps). Two readings bracket a half-turn, so the [duel-turn] line
// can carry the turn's CPU. Log only (cfg.log): runs a no-op read on the side's thread, which changes nothing in play.
static long long SideCpuSoFarUs(Side& x)
{
    long long own = 0;
    x.thread.Run([&] { own = ThisThreadCpuUs() - x.thread.cpu_base; });
    return own + x.mull_cpu_us + x.dev_cpu_us + x.pitch_cpu_us + x.xc_cpu_us + x.gd_cpu_us + x.fov_cpu_us + x.sw_cpu_us;
}

// THE FORECAST'S CONTENT (MakeForecast's game and everything built from it), on the calling thread, which must be a
// scratch thread prepared by PrepareForecastThread(*ycp, gi): the main game of Y from `st0` (Y's state with X's board
// projected in), its dealt hand (det_*; dropped again when `hh` is false), and with `with_alt` the counterfactuals.
// `fc.start` must be set first (the land counterfactuals read it). `yai_main` plays the main game (and the counterfactuals
// when MTG_DUEL_ALT_LAZY=0); `yai_shared` (null on the up-front route) is the frozen copy the lazy counterfactuals share --
// on the up-front route they copy `yai_main` here, as they always did, and on the deferred route (S8FIX LAZYFC)
// `yai_main` IS that frozen copy, so both routes hand every game an engine equal to Y's engine as of the forecast.
static void FillForecast(Forecast& fc, const SideConfig* ycp, const AIEngine& yai_main,
                         const std::shared_ptr<const AIEngine>& yai_shared, const GameState& st0, bool hh, int turns,
                         std::uint64_t seed, long long abandon_units, int gi, bool with_alt, long long* lazy_cpu_us,
                         int sample, const std::shared_ptr<const FcFitR>& fitr = nullptr)
{
    // s12fix-fitr (THE FIT R CARRY above PlayForecast): the main game and the alternatives played here on this thread take the
    // carry from this scope; every lazy game below captures `fitr` and opens the same scope on its own scratch thread.
    const FcFitRScope fitr_scope(fitr);
    const auto yai_of = [&]() -> std::shared_ptr<const AIEngine>
    { return yai_shared ? yai_shared : std::make_shared<const AIEngine>(yai_main); };
    // MTG_DUEL_CTR_RESUME (FcSnap above): the main forecast records its turn-start snapshots for its counter replays.
    std::shared_ptr<FcSnapStore> main_snaps;
    if (with_alt && AltLazyOn() && CtrResumeOn()) { main_snaps = std::make_shared<FcSnapStore>(); }
    // v12 (VERIFY-int12d tera item 4): the dealt hand is recorded in EVERY main forecast, because the defender-hand
    // model reads it (DuelChannel.cpp DefenderHandForModel -> ApplyDefenderHandForce, MTG_DUEL_DEF_HAND_FOV, DEFAULT
    // ON). It used to be recorded only under `hh`, so against a list with no hand reader (Stompy vs EE) the hook
    // always returned null and EE's sampled Force of Vigor never met a Craterhoof swing (S7__EE__Stompy__01 r4: all
    // 8 worlds "win T4"). Without `hh` the hidden-hand state is dropped again, so every hand reader (hand
    // counterfactual, zone wire) sees exactly what it saw before: det_hand_on false, det_hidden empty.
    long long main_stats[3] = { 0, 0, 0 };   // int13i-split: [2] = the game's units (ForecastRemovalAlt::base_units)
    fc.turns = PlayForecast(*ycp, yai_main, st0, turns, seed, abandon_units, sample, main_stats, nullptr, nullptr,
                            &fc, main_snaps.get());
    if (!hh) { fc.det_hand_on = false; fc.det_hidden.clear(); }
    if (with_alt)
    {
        // COUNTERFACTUALS (DuelChannel.h ForecastAlt): without each noncreature nonland permanent of Y's, and when
        // the forecast burns us, without each nontoken creature as well (Suture Priest, Plague Drone: a creature
        // can be the burn engine).
        bool burns = false;
        for (const ForecastTurn& ft : fc.turns) { burns = burns || ft.burn > 0; }
        // LAZY: the inputs are frozen here (Y's engine and state as of this forecast); the game is played the
        // first time a lookahead line reads it, on a fresh scratch thread prepared exactly as this one was.
        std::shared_ptr<const AIEngine> yai;
        if (AltLazyOn()) { yai = yai_of(); }
        // W3-HOLD H5: the main forecast's counter counterfactuals (lazy: nothing is played until a line reads one).
        if (yai)
        {
            fc.ctr = CounterAltsFor(ycp, yai, std::make_shared<const GameState>(st0), turns, seed, abandon_units, gi,
                                    lazy_cpu_us, sample, main_snaps, fitr);
        }
        for (std::size_t i = 0; i < st0.battlefield.size(); ++i)
        {
            const Permanent& p = st0.battlefield[i];
            if (p.controller_index != 0 || p.card.IsLand()) { continue; }
            if (ForecastAltSkipsAsCreature(p) && (!burns || p.is_token)) { continue; }   // s8fix-eefov item 3
            GameState alt = st0;
            const bool token = alt.battlefield[i].is_token;
            Card gone = alt.battlefield[i].card;
            alt.battlefield.erase(alt.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
            if (!token) { alt.players[0].graveyard.push_back(std::move(gone)); }
            ForecastAlt fa;
            fa.num = kProjBase + p.card.m_number;
            if (yai)
            {
                auto alt_st = std::make_shared<const GameState>(std::move(alt));
                const SideConfig* ycfg = ycp;
                // MTG_DUEL_CTR_RESUME: the alternative's own game records the snapshots its counter replays resume
                // from (its replays are read only after it was played: a line reads fa.ctr through fa.Turns()).
                std::shared_ptr<FcSnapStore> alt_snaps;
                if (CtrResumeOn()) { alt_snaps = std::make_shared<FcSnapStore>(); }
                // First read from any thread (ForecastAlt::Turns: once, synchronised): the side's own thread or
                // a scratch copy of the side holding this forecast (ScratchModelScope). The CPU is booked under a
                // lock, since alternatives of one forecast may be first read on different threads.
                // FCOST R1: metered -- the game's units (PlayForecast's stats[2]) travel with it, the price a
                // reading decision pays under MTG_FCAST_CF_CHARGE. Recording them changes nothing in the game.
                fa = ForecastAlt::MakeLazyMetered(fa.num,
                                           [ycfg, yai, alt_st, turns, seed, abandon_units, gi, lazy_cpu_us, sample,
                                            alt_snaps, fitr](long long* units)
                {
                    std::vector<ForecastTurn> out;
                    duelcost::Acc* const dc_sink = &duelcost::t_acc;   // duel-speed (LOG ONLY): the READER's accumulator
                    PooledThread t;
                    t.Run([&]
                    {
                        const FcFitRScope fitr_scope(fitr);   // s12fix-fitr
                        const long long l0 = ThisThreadCpuUs();
                        PrepareForecastThread(*ycfg, gi);
                        long long stats[3] = { 0, 0, 0 };
                        out = PlayForecast(*ycfg, *yai, *alt_st, turns, seed, abandon_units, sample, stats, nullptr,
                                           nullptr, nullptr, alt_snaps.get());
                        if (units != nullptr) { *units = stats[2]; }
                        TurnSolver::ClearPerGameCaches();
                        BookLazyCpu(lazy_cpu_us, ThisThreadCpuUs() - l0);
                        duelcost::Book(dc_sink, duelcost::kAlt, ThisThreadCpuUs() - l0, stats[2]);   // duel-speed (LOG ONLY)
                    });
                    return out;
                });
                fa.ctr = CounterAltsFor(ycfg, yai, alt_st, turns, seed, abandon_units, gi, lazy_cpu_us, sample,
                                        alt_snaps, fitr);   // H5 (after MakeLazy, which builds a fresh alternative)
            }
            else { fa.turns = PlayForecast(*ycp, yai_main, std::move(alt), turns, seed, abandon_units, sample); }
            fc.alt.push_back(std::move(fa));
        }
        // W3-LDF: LAND COUNTERFACTUALS (DuelChannel.h ForecastRemovalAlt). Y's nontoken lands on the starting
        // board, and a maker that plays this same forecast (same frozen state, engine copy, seed and sample) without
        // a lookahead line's removed set. Always lazy: the set is the line's, never known here. A copy of the
        // frozen state and of the engine is the whole cost when no line removes a land.
        // Only lands in the starting VIEW (fc.start, what the lookahead side's state was given): a land of Y's state
        // that view did not carry could never be "found" in a lookahead line, so it would read as removed in every
        // line and break the identity below (review hardening; Snapshot sends every Y permanent today).
        for (const Permanent& p : st0.battlefield)
        {
            if (p.controller_index != 0 || !p.card.IsLand() || p.is_token) { continue; }
            const int num = kProjBase + p.card.m_number;
            if (std::find(fc.start.begin(), fc.start.end(), num) != fc.start.end()) { fc.start_lands.push_back(num); }
        }
        // MANA-CREATURE COUNTERFACTUALS (DuelChannel.h Forecast::start_mana; MTG_DUEL_FC_MANA_CF, DEFAULT ON): Y's
        // nontoken mana creatures in the starting view, read by the same set-keyed maker as the lands.
        if (FcManaCfOn())
        {
            for (const Permanent& p : st0.battlefield)
            {
                if (p.controller_index != 0 || p.card.IsLand() || p.is_token || !(p.card.IsCreature() || p.is_animated))
                { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (d == nullptr || d->tmpl != CardTemplate::ManaDork) { continue; }
                const int num = kProjBase + p.card.m_number;
                if (std::find(fc.start.begin(), fc.start.end(), num) != fc.start.end()) { fc.start_mana.push_back(num); }
            }
        }
        // S9FIX CYCGAP (Gap B): our permanents on the board this forecast was made against (the other side's projections
        // here), so a lookahead line's ADDITIONS can be found (RemovalCounterfactual, MTG_DUEL_FC_ADD_CF).
        for (const Permanent& p : st0.battlefield)
        {
            if (p.controller_index == 1 && IsProjection(p.card.m_number)) { fc.start_ours.push_back(p.card.m_number); }
        }
        std::sort(fc.start_ours.begin(), fc.start_ours.end());
        fc.start_ours_on = true;
        // DUEL HIDDEN HAND H3: the same maker carries a line's hand entries (applied after the determinisation).
        // S9FIX CYCGAP: and a line's additions (dest 8), so it is made for every forecast with counterfactuals (whether a
        // line reads one is decided on the reading side's thread, FcAddCfOn); a copy of the frozen state and the engine
        // is the whole cost when no line reads it.
        {
            if (!yai) { yai = yai_of(); }
            auto base_st = std::make_shared<const GameState>(st0);
            const SideConfig* ycfg = ycp;
            auto ra = std::make_shared<ForecastRemovalAlt>();
            ra->zone_blind = ForecastZoneBlind(st0);   // S9SLOW-CYC ZONE FOLD (RemovalCounterfactual reads the lever)
            // IDEA-REUSE COPY FOLD (DuelChannel.h CfCopyCanonicalize): every card of the other side's (a projection number
            // here) the frozen state holds, in any zone, so a canonical copy number never collides with one. Recorded
            // whatever the lever says (the reading side's thread decides whether to fold).
            {
                std::vector<int>& op = ra->ours_present;
                auto take = [&op](int n) { if (IsProjection(n)) { op.push_back(n - kProjBase); } };
                for (const Permanent& p : st0.battlefield) { take(p.card.m_number); }
                for (const Player& pl : st0.players)
                {
                    for (const Card& c : pl.hand) { take(c.m_number); }
                    for (const Card& c : pl.graveyard) { take(c.m_number); }
                    for (std::size_t i = 0; i < pl.library.size(); ++i) { take(pl.library.RawAt(i).m_number); }
                }
                for (const Card& c : st0.exile) { take(c.m_number); }
                std::sort(op.begin(), op.end());
                op.erase(std::unique(op.begin(), op.end()), op.end());
                ra->ours_present_set = true;
            }
            // int13i-split (MTG_DUEL_FC_ADD_CF_AFFORD): this forecast's own game units, the price estimate of a counterfactual
            // game of it (every one replays this game with a different set). Recorded whatever the lever says.
            ra->base_units = main_stats[2];
            // addcf-bound (DuelChannel.h "THE BLIND FOLD"): the forecast side's half of the blind fold, on its frozen state
            // and open list. Computed whatever the lever says (the reading side's thread decides whether to use it).
            ra->add_blind = ycp->deck != nullptr
                         && FcAddBlindPremise(st0, &ycp->deck->mainboard, &ycp->deck->sideboard);
            // S10FIX MERFOLK item 2 (DuelChannel.h FcAddCounted): the creature subtypes its open list counts on both sides.
            if (ycp->deck != nullptr) { ra->add_counted = FcAddCountedSubtypes(&ycp->deck->mainboard, &ycp->deck->sideboard); }
            // FCOST R1: the metered maker (ForecastRemovalAlt::make_u): the game's units travel with its entry.
            // s12fix-cf item 1 (MTG_DUEL_FC_ADD_RESUME, DuelChannel.h FcAddResumeOn): the forecast's registry of set games'
            // turn-start snapshots, keyed by the set's key (the main game's under the empty key), so a set whose latest
            // additions enter at round a >= 2 resumes from its parent's snapshot at the start of round a. Made only under
            // MTG_DUEL_CTR_RESUME (the per-turn cache scope the identity rests on); null = every set game from its start.
            std::shared_ptr<FcAddResumeReg> resume_reg;
            if (CtrResumeOn() && FcAddResumeOn())
            {
                resume_reg = std::make_shared<FcAddResumeReg>();
                if (main_snaps)
                { resume_reg->stores.emplace(std::vector<std::array<int, 3>>{}, FcAddResumeReg::Entry{ main_snaps, {} }); }
            }
            ra->make_u = [ycfg, yai, base_st, turns, seed, abandon_units, gi, lazy_cpu_us, sample, resume_reg, fitr]
                         (const std::vector<ForecastRemoval>& removed, long long* units)
            {
                GameState alt = *base_st;
                ApplyForecastRemovals(alt, removed);   // the board entries (a hand entry or an addition is skipped there)
                std::vector<ForecastRemoval> hand, adds;
                for (const ForecastRemoval& r : removed)
                {
                    if (r.dest == 8) { adds.push_back(r); }   // S9FIX CYCGAP: inserted at their round (PlayForecast)
                    else if (r.dest >= 4) { hand.push_back(r); }
                }
                // duel-prunes item 1: THE ONE-READ-ROUND TRUNCATION (MTG_DUEL_FC_ADD_TRUNC, DEFAULT ON; =0 plays every
                // set game for the whole horizon -- the identity check's control arm). A SOUND FOLD of unread work.
                // An addition enters at round `at` = the crossing k that read it when it entered in the turn just played
                // (RemovalCounterfactual: `p.entered_this_turn && k >= 1 ? k : 1`), else at 1. So a set holding an addition
                // with at = a >= 2 is built ONLY at crossing k = a (any other crossing gives that permanent at 1 or another
                // k, i.e. another key), and its one reader (DuelChannel.cpp's lookahead hook, the only caller of
                // RemovalCounterfactual) reads exactly (*src)[k - 1] and (*src)[k - 2] (the previous round's end board) of
                // it -- the FCOST S1 comment there. Rounds a + 1 .. horizon of that game are therefore never read, and the
                // game is causal (round r is played from the state rounds 1 .. r - 1 left; nothing in a round reads how many
                // rounds follow: PlayForecast's loop bound is the only use of `turns`), so playing `a` rounds yields rounds
                // 1 .. a byte for byte. What differs: the entry's units (smaller), read only by the DEFAULT-OFF charges
                // (MTG_FCAST_CF_CHARGE / MTG_DUEL_FC_ADD_CF_CHARGE / _AFFORD), which then pay for the game actually played,
                // the lazy CPU booked, and the [duel-cf] / [fc-trace] diagnostics. Per job is not needed: a forecast
                // maker reads the process environment (the lever is an identity, never a play setting).
                static const bool s_add_trunc = EnvOn("MTG_DUEL_FC_ADD_TRUNC", true);
                int play_turns = turns;
                if (s_add_trunc)
                {
                    int max_at = 0;
                    for (const ForecastRemoval& r : adds) { max_at = std::max(max_at, r.at); }
                    if (max_at >= 2 && max_at < turns)
                    {
                        play_turns = max_at;
                        duelprune::Stats().add_trunc.fetch_add(turns - max_at, std::memory_order_relaxed);
                    }
                }
                // s12fix-cf item 1 (MTG_DUEL_FC_ADD_RESUME): the parent's snapshot at the start of round max_at, when its game
                // was made (and recorded) already; and this game's own store, when a child set can resume from it (it records
                // only the indices a child can use: from its own latest entry round on, plus the state after its last round
                // when MTG_DUEL_FC_ADD_TRUNC cut it short).
                std::shared_ptr<FcSnapStore> parent, mine;
                int resume_at = -1;
                std::vector<std::array<int, 3>> set_key;
                if (resume_reg)
                {
                    const int max_at = FcAddMaxAt(removed);
                    set_key = FcSetKey(removed);
                    const std::lock_guard<std::mutex> lk(resume_reg->mu);
                    if (max_at >= 2 && max_at <= play_turns)
                    {
                        const auto it = resume_reg->stores.find(FcAddParentKey(removed, max_at));
                        if (it != resume_reg->stores.end() && FcAddIsParent(removed, it->second.removed, max_at))
                        {
                            FcSnapStore& ps = *it->second.store;
                            const std::lock_guard<std::mutex> pk(ps.mu);
                            const std::size_t j = static_cast<std::size_t>(max_at - 1);
                            if (ps.filled && j < ps.at.size() && ps.at[j] != nullptr && ps.turns.size() >= j)
                            { parent = it->second.store; resume_at = max_at - 1; }
                        }
                    }
                    const int from = std::max(max_at, 1);
                    if (from <= turns - 1 && resume_reg->stores.count(set_key) == 0
                        && static_cast<int>(resume_reg->stores.size()) < FcAddResumeMax())
                    {
                        mine = std::make_shared<FcSnapStore>();
                        mine->from = from;
                        mine->final_at = play_turns < turns;
                        resume_reg->stores.emplace(set_key, FcAddResumeReg::Entry{ mine, removed });
                    }
                }
                static const bool s_resume_verify = EnvOn("MTG_DUEL_FC_ADD_RESUME_VERIFY");   // DIAGNOSTIC, default off
                std::vector<ForecastTurn> out;
                duelcost::Acc* const dc_sink = &duelcost::t_acc;   // duel-speed (LOG ONLY): the READER's accumulator
                PooledThread t;
                t.Run([&]
                {
                    const FcFitRScope fitr_scope(fitr);   // s12fix-fitr
                    const long long l0 = ThisThreadCpuUs();
                    PrepareForecastThread(*ycfg, gi);
                    long long stats[3] = { 0, 0, 0 };
                    const std::vector<ForecastRemoval>* const adds_p = adds.empty() ? nullptr : &adds;
                    if (resume_at < 1)
                    {
                        out = PlayForecast(*ycfg, *yai, std::move(alt), play_turns, seed, abandon_units, sample, stats,
                                           nullptr, &hand, nullptr, mine.get(), nullptr, -1, adds_p);
                    }
                    else if (s_resume_verify)
                    {
                        // MTG_DUEL_FC_ADD_RESUME_VERIFY: the game from the start is the one used (and the one recorded); the
                        // resumed one below is only compared with it.
                        out = PlayForecast(*ycfg, *yai, alt, play_turns, seed, abandon_units, sample, stats, nullptr, &hand,
                                           nullptr, mine.get(), nullptr, -1, adds_p);
                    }
                    if (resume_at >= 1)
                    {
                        long long r3[3] = { 0, 0, 0 };
                        if (s_resume_verify) { TurnSolver::ClearPerGameCaches(); PrepareForecastThread(*ycfg, gi); }
                        // The state argument is unused on the resumed path (the snapshot's state is played).
                        std::vector<ForecastTurn> r = PlayForecast(*ycfg, *yai, std::move(alt), play_turns, seed, abandon_units, sample, r3,
                                                                   nullptr, &hand, nullptr, s_resume_verify ? nullptr : mine.get(),
                                                                   parent.get(), resume_at, adds_p);
                        duelprune::Stats().add_resume.fetch_add(1, std::memory_order_relaxed);
                        duelprune::Stats().add_resume_rounds.fetch_add(resume_at, std::memory_order_relaxed);
                        if (s_resume_verify)
                        {
                            const bool same = FcFingerprint(r) == FcFingerprint(out) && r3[2] == stats[2];
                            std::fprintf(stderr, "[cf-resume] verify seed=%llu sample=%d resume_at=%d same=%d units=%lld/%lld "
                                         "turns=%zu/%zu\n", static_cast<unsigned long long>(seed), sample, resume_at,
                                         same ? 1 : 0, stats[2], r3[2], out.size(), r.size());
                        }
                        else
                        {
                            out = std::move(r);
                            stats[0] = r3[0]; stats[1] = r3[1]; stats[2] = r3[2];
                        }
                    }
                    static const bool s_cf_trace_mk = EnvOn("MTG_DUEL_CF_TRACE");   // LOG ONLY
                    if (s_cf_trace_mk && resume_reg)
                    {
                        std::fprintf(stderr, "[cf-resume] seed=%llu sample=%d max_at=%d resume_at=%d recorded=%d units=%lld\n",
                                     static_cast<unsigned long long>(seed), sample, FcAddMaxAt(removed), resume_at,
                                     mine ? 1 : 0, stats[2]);
                    }
                    if (units != nullptr) { *units = stats[2]; }
                    TurnSolver::ClearPerGameCaches();
                    BookLazyCpu(lazy_cpu_us, ThisThreadCpuUs() - l0);
                    duelcost::Book(dc_sink, adds.empty() ? duelcost::kSet : duelcost::kAdd, ThisThreadCpuUs() - l0,
                                   stats[2]);   // duel-speed (LOG ONLY)
                });
                return out;
            };
            // duel-cfcost (MTG_DUEL_CF_TRACE, LOG ONLY): the main game's output signature, keyed by the same forecast
            // object the set games print, so an offline count can compare a set game with the main game too.
            static const bool s_cf_trace = EnvOn("MTG_DUEL_CF_TRACE");
            if (s_cf_trace)
            {
                std::fprintf(stderr, "[duel-cf] main fc=%p units=%lld sig=%016llx touched=%s\n",
                             static_cast<const void*>(ra.get()), main_stats[2],
                             static_cast<unsigned long long>(CfOutputSig(fc.turns)), CfTouched(fc.turns).c_str());
            }
            fc.removal = std::move(ra);
        }
    }
}

// Y's next `turns` turns, played by a COPY of Y's engine at Y's settings on a COPY of Y's state whose hidden zones are
// one seeded determinisation, on a scratch thread (Y's own thread-local caches are never touched; the scratch thread's
// per-game caches are cleared first, as at any game start). The copy's opponent (X) is passive: X's board as it stands.
// `lazy_cpu_us` receives the CPU of the counterfactuals computed later, on first read (X's thread adds it there), and under
// MTG_FCAST_LAZY the CPU of the deferred main game; `cpu_us` = the CPU spent here (with the lever: the dealt hand only).
// `fitr` (s12fix-fitr, THE FIT R CARRY above PlayForecast): the forecaster's carried FIT R, frozen here for every game of this
// forecast (null: none -- every game calibrates as before).
Forecast MakeForecast(const Side& Y, const PublicView& yv, const PublicView& xv, int base_turn, int turns,
                      std::uint64_t seed, long long abandon_units, int gi, bool with_alt, long long& cpu_us,
                      long long* lazy_cpu_us, int sample = 0, std::shared_ptr<const FcFitR> fitr = nullptr)
{
    Forecast fc;
    fc.base_turn = base_turn;
    fc.horizon = turns;   // FCOST S1: every game below is played for `turns` rounds (DuelChannel.h Forecast::horizon)
    for (const PubPerm& pp : yv.perms) { fc.start.push_back(pp.perm.card.m_number); }
    // S8FIX LAZYFC (MTG_FCAST_LAZY, DEFAULT ON): defer the game to its first read (ForecastLazy). Read on the calling
    // thread (the duel driver: the job's side-A flags govern both sides' forecasts). The lazy state also carries the
    // read mark in the up-front position (=0), which computes exactly what it computed before.
    const bool lazy = FcastLazyOn();
    fc.lazy = std::make_shared<ForecastLazy>();
    PooledThread f;
    f.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        PrepareForecastThread(*Y.cfg, gi);
        GameState st0 = Y.st;
        Project(st0, xv);   // X's board and life as they stand now (Y.st still holds X as of Y's last turn)
        // One forecast: Y's next `turns` turns from `st`, the hidden zones determinised with `seed` (the same seed for
        // the counterfactuals below: common random numbers, so they differ from the main one only by the removal).
        // DUEL HIDDEN HAND H2/H3: recorded only when the other side reads Y's hand (Y's send stamp, ArmCrossSide), so a
        // duel whose lists hold no hand reader builds exactly the forecast it did before.
        const bool hh = oppdiscard::DuelHiddenHandOn() && (Y.st.duel_send_zones & kZoneHand) != 0;
        if (!lazy)
        {
            FillForecast(fc, Y.cfg, *Y.ai, nullptr, st0, hh, turns, seed, abandon_units, gi, with_alt, lazy_cpu_us, sample,
                         fitr);
        }
        else
        {
            // S8FIX LAZYFC: THE DEALT HAND NOW, THE GAME ON ITS FIRST READ. The determinisation PlayForecast would make
            // (the same state, seed and sample, on a thread prepared the same way), recorded as it records it: the
            // receiver's hand is aligned to it at the turn's start (AlignOpponentHandToForecast) and the defender-hand model
            // reads every world's (DefenderHandForModel), whether or not the game is ever read.
            {
                GameState dealt = st0;
                DeterminiseSample(dealt, 0, seed, sample);
                RecordDealtHand(fc, dealt);
                if (!hh) { fc.det_hand_on = false; fc.det_hidden.clear(); }
            }
            // The game's inputs, frozen here: Y's projected state, a copy of Y's engine (Y's own engine and state may
            // change before the first read -- the split's direct route forecasts from Y's REAL side), Y's config (it
            // outlives the duel's forecasts, as the lazy counterfactuals already assume), the seed and the sample.
            auto st_c = std::make_shared<const GameState>(std::move(st0));
            auto yai = std::make_shared<const AIEngine>(*Y.ai);
            ForecastLazy* const lz = fc.lazy.get();
            lz->deferred = true;
            lz->make = [ycp = Y.cfg, yai, st_c, hh, start = fc.start, base_turn, turns, seed, abandon_units, gi, with_alt,
                        lazy_cpu_us, sample, lz, fitr](Forecast& body)
            {
                body.base_turn = base_turn;
                body.horizon = turns;
                body.start = start;
                duelcost::Acc* const dc_sink = &duelcost::t_acc;   // duel-speed (LOG ONLY): the READER's accumulator
                PooledThread t;
                t.Run([&]
                {
                    const long long l0 = ThisThreadCpuUs();
                    PrepareForecastThread(*ycp, gi);
                    FillForecast(body, ycp, *yai, yai, *st_c, hh, turns, seed, abandon_units, gi, with_alt, lazy_cpu_us,
                                 sample, fitr);
                    TurnSolver::ClearPerGameCaches();
                    const long long d = ThisThreadCpuUs() - l0;
                    lz->cpu_us = d;
                    BookLazyCpu(lazy_cpu_us, d);   // X's dev CPU, as a lazy counterfactual's
                    duelcost::Book(dc_sink, duelcost::kMain, d, 0);   // duel-speed (LOG ONLY): a main forecast
                });
            };
        }
        TurnSolver::ClearPerGameCaches();
        cpu_us = ThisThreadCpuUs() - c0;
    });
    return fc;
}

// Defined in DuelSplit.inc. Both duel routes must forecast the opponent from the same public export: a copy of the
// opponent's real hidden zones lets the in-process route use cards that the acting side has not seen.
wire::json ExportJsonOf(const Side& s, bool reveal_hand = false);
void ScratchForecast(std::optional<Forecast>& fc, const wire::json& exp, const SideConfig& model, const Side& X,
                     const PublicView& pv, const PublicView& xv, int base_turn, int turns, std::uint64_t fseed,
                     const DuelConfig& cfg, long long& fcpu, long long* dev_cpu, const Side* real_y,
                     int fc_diag, std::vector<Forecast>* fck, int nk);

// THE FORCE OF VIGOR WINDOW SCORER, WHOLE POSITION (DuelChannel.h FovScore; duel-fov-audit.md section 7.2). Called on
// X's thread inside X's real turn with X's state `probe` after the candidate (targets destroyed, the window's
// continuation run, X's hidden zones determinised by the caller). Both sides are played forward on two scratch threads
// -- the development forecast's method (MakeForecast / PlayForecast): copies of the engines, the scratch threads'
// per-game caches cleared first, neither side's real thread-local state touched -- and exchanged exactly as RunDuel
// exchanges them (Snapshot / Project / Diff / Apply):
//   1. the rest of X's current turn (from `resume`), by X's engine copy (r.x_ai, at X's model budget as PlayForecast);
//   2. Y pays for the candidate on a copy of Y's state as of X's turn start (r.y_st), by the real ApplyResponses: the
//      Wave counters and the Forces of this turn so far, plus this Force when `cast` (its mana, or the pitch -- chosen
//      by the same searched pitch as the real one, FovPitch), then X's turn's effects are applied (Diff / Apply);
//   3. Y's next fov_turns turns by Y's engine copy (r.y_ai), with X's turn between them; Y's library is shuffled with
//      the window's seed (common random numbers; Y's hand is its own and stays known);
//   4. read from Y's state as SearchPitch reads it: alive, won (earlier better), DefenderLeaf from Y's side, resources.
// Combats inside the forecast block by the rule (CaptureHook); no response windows run inside it (as every forecast).
// DIAGNOSTIC (MTG_FOV_DUMP=1, log only; play unchanged): one line per forecast ply -- the side's battlefield, hand,
// graveyard / exile sizes and both life totals -- so a window's scores can be traced to what each forecast played.
void FovDump(const RespCtx& r, const char* tag, const GameState& s, int me)
{
    std::string bf, hand;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == me) { bf += (bf.empty() ? "" : ",") + p.card.m_name.str() + (p.tapped ? "(T)" : ""); } }
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand) { hand += (hand.empty() ? "" : ",") + c.m_name.str(); }
    const Player& m = s.players[static_cast<std::size_t>(me)];
    const Player& o = s.players[static_cast<std::size_t>(1 - me)];
    std::fprintf(stderr, "[fov-dump] job=%s gi=%d %s turn=%d life=%d/%d gy=%zu lib=%zu bf=[%s] hand=[%s] flags=%d%d%d%d%d/%d/%d\n",
                 r.job, r.gi, tag, s.turn_number, m.life, o.life, m.graveyard.size(), m.library.size(), bf.c_str(),
                 hand.c_str(), s.opponent_decked ? 1 : 0, s.won_by_effect ? 1 : 0, s.own_death_live ? 1 : 0,
                 s.player_lost_on_draw ? 1 : 0, OpponentHasLost(s) ? 1 : 0, o.poison_counters, s.active_player_index);
}

// THE RESPONDER'S FORCE AT THE CYCLE, INSIDE THE LEAF (s8fix-eefov item 1; MTG_DUEL_LEAF_CYCLE_FOV, DEFAULT OFF: a playout
// rule, so a model change that needs its held-out A/B and the USER before it ships; docs/design/duel-counter-hold-value.md
// option A, widened from a held counter to a held Force of Vigor).
// What it fixes. S8__EE__Cyclone__01 r5 seq 72: in the after-cast window on Unpredictable Cyclone, Enchanted Evening pitched
// Force of Vigor on two of Cyclone's LANDS (`6/0/8/... -> 7/0/10/...`). The Cyclone then resolved and the Street Wraith
// cycle (2 life, no mana) walked into Emrakul. Holding the Force for the cycle -- the real game's CycleResponse window,
// which destroys the replacer so the cycle simply draws -- was the set7 answer in 4 of 6 games. The window's leaf could
// not see it: FovForecast plays the rest of X's turn with NO response windows (duelhook::t_cycle_response is installed
// only on a side's real turn), so a Force the responder holds is worth nothing in the pass leaf, and spending it on
// anything with a tempo effect is at least as good as keeping it.
// The rule, past the window's search (a permitted beyond-search greedy, like the leaf's blocks by RulePlan and W3-HOLD
// H4's end-step playout): while the leaf plays the REST OF THE ACTIVE SIDE'S CURRENT TURN, a cycle whose draw a replacer
// (Unpredictable Cyclone) would replace meets the responder's Force of Vigor whenever the responder still holds one it can
// pay (mana first, else the pitch: FovPayable's dominance) on its state at X's turn start with this turn's and this
// leaf's responses paid; the Force destroys the replacer(s) (legal targets only, FovTargetClasses), and its cost joins the
// leaf's responder record (`pay`), which Y's copy pays right after the ply (ApplyResponses, the searched pitch). Only that
// ply: X's later forecast turns are not covered (a stated remainder; a new Cyclone cast in a later forecast turn).
// Lever off: the hook is never installed, so every leaf plays exactly as before.
namespace
{
struct LeafCycleCtx
{
    GameState* xs = nullptr;   // the leaf's copy of the active side; the hook answers only on it
    RespCtx* r = nullptr;      // the window's context: Y's state at X's turn start, the Force's cost
    RespCtx* pay = nullptr;    // the leaf's responder record
    int casts = 0;
};
thread_local LeafCycleCtx* t_leaf_cyc = nullptr;
}   // namespace

bool LeafCycleFovOn() { static const bool v = EnvOn("MTG_DUEL_LEAF_CYCLE_FOV"); return v; }

bool LeafCycleResponse(GameState& s, const CardDefinition& cycled)
{
    (void)cycled;
    LeafCycleCtx* c = t_leaf_cyc;
    if (c == nullptr || &s != c->xs || c->r == nullptr || c->pay == nullptr || !c->r->y_st) { return false; }
    if (AllSpellsCastLocked(s, 1)) { return false; }   // P11: the responder (player 1 here) cannot cast a spell
    const int me = s.active_player_index;
    // The replacer(s) the cycle is about to use, where the responder may legally destroy them.
    const std::vector<std::vector<int>> classes = FovTargetClasses(s, EeOut(s, *c->r), {}, /*fold_spared=*/true);
    std::vector<int> targets;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || targets.size() >= 2) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || !d->params.cycle_draw_exile_shared_type_freecast) { continue; }
        for (const std::vector<int>& cls : classes)
        {
            if (std::find(cls.begin(), cls.end(), p.card.m_number) != cls.end()) { targets.push_back(p.card.m_number); break; }
        }
    }
    if (targets.empty()) { return false; }
    // The responder's resources now (PaidOwnerState's reconstruction on the leaf's record; the pitch here only decides
    // what is left, the cheapest card, as the leaf's own choices are the playout's).
    GameState own = *c->r->y_st;
    {
        RevealLogPause pause;
        (void)ApplyResponses(own, *c->pay, [](const GameState&, const std::vector<int>& cands)
                             { return cands.empty() ? 0 : cands.front(); });
    }
    int card = 0;
    for (const Card& h : own.players[0].hand) { if (h.m_name.str() == "Force of Vigor") { card = h.m_number; break; } }
    if (card == 0) { return false; }
    bool pitched = false;
    if (!LiveCanPay(s, own, c->r->fov_cost))
    {
        if (PitchCandidates(own, { card }).empty()) { return false; }
        pitched = true;
    }
    {
        RevealLogPause pause;
        ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Destroy, targets);
    }
    c->pay->fov_cast.push_back(RespCtx::Fov{ card, pitched, 0 });
    c->pay->owner_ops.push_back(FovCostOp(*c->r, card, pitched));
    c->pay->owner_ops_at.push_back(c->pay->wave_ex.size());
    ++c->casts;
    return true;
}

// THE RESPONDER'S HELD COUNTER INSIDE THE LEAF (s10fix-counterhold; MTG_DUEL_LEAF_HELD_COUNTER, DEFAULT OFF: a playout
// rule, so a model change that needs its held-out A/B and the USER before it ships; docs/design/duel-counter-hold-value.md
// option A, the general rule section 7 left open).
// USER 2026-12-31: "Why do forecasts never cast it? That seems to be the first thing to address." The window's leaf played
// the rest of the active side's turn and its later forecast turns with NO response windows, so a counter the responder
// HOLDS was worth nothing there and spending it on anything with a tempo effect was at least as good as keeping it:
// S10__Cyclone__EE (R14__Cyclone__EE__02 seq 36) Remanded a 1-mana Utopia Sprawl with its only Remand, S10__Cyclone__MBurn__00
// seq 58 Remanded Light Up the Stage at 3 life and died to the Fireblast it found.
// The rule, past the window's search (a permitted beyond-search greedy, like LeafCycleResponse above and W3-HOLD H4's
// end-step playout): while the leaf plays the active side's spells -- the rest of its current turn (FovForecast step 1,
// AFTER the window's own spell has resolved: the window's candidates decide that one) and its later forecast turns (step
// 3's X plies) -- each spell reaching its after-cast point (GameEngine::ResolveStack's duelhook::t_fc_cast_record point,
// also the in-resolution free casts) meets the responder's counter when
//   * the responder's provider rates it a threat (duelresp::Responder::PlayoutCounters: DuelBase's
//     opresp::PlayoutCounterWorthy -- lethal fixed burn, an owner-declared tier >= T1, else mana value >= 4), and
//   * the responder's OWN menu at that after-cast point (DuelResponseMenu, on its state now: as at the turn start with
//     every response of this leaf paid -- the same menu the real window searches; cast locks dropped) offers a counter
//     paid with mana: the cheapest one is cast. A tax counter ("unless its controller pays", Vodalian Hexcatcher) only when
//     the active side cannot pay the tax at that point (AvailableManaPool: floating mana, untapped lands and creatures --
//     the s10fix-merfolk replay's test; a payable tax does nothing, so it is never spent). Pitch counters, the
//     discard-your-hand counter and counters with resolution choices / follow-ups are not cast here (stated remainder).
// What it does: X's side at once (the counter's pay_active, its resolve, the countered card moved by
// ctrlinject::MoveCounteredSpell: Remand to the hand -- X's engine re-decides, it may recast it -- a hard counter to the
// graveyard); the responder's side as an owner op in the exchange's order (the card onto the stack, its cost, off the stack
// to its zone, its own resolution: Remand's draw), queued in the leaf's record (step 1: Y's copy pays it with the window's
// responses before its first ply) or the ply's record (step 3: paid on Y's copy right after that X ply, before the
// channel's messages, as the real round applies a turn's responses). One level: the active side never answers it.
// Deterministic: a pure function of the leaf's states and the provider's rule; no clock, no sampling.
// Cost: one provider check per active-side cast in a leaf while the hook is installed; only for a spell it rates a threat,
// one reconstruction of the responder's state (a GameState copy + its record replayed) and one menu. No extra search and
// no extra forecast game: a counter only changes the continuation the leaf already plays (X's engine re-plans the rest of
// the phase at the leaf's own per-decision price). Not charged separately; the window's leaves are priced as before.
// Lever off: the hook is never installed, so every leaf plays exactly as before.
namespace
{
struct LeafCtrCtx
{
    GameState* xs = nullptr;           // the leaf's copy of the active side; the hook answers only on it
    RespCtx* r = nullptr;              // the window's context: the responder's menu interface and settings
    const GameState* y_base = nullptr; // the responder's state the record below is replayed on (its state "now")
    RespCtx* rec = nullptr;            // the record the counter's responder-side op joins
    int casts = 0;
};
thread_local LeafCtrCtx* t_leaf_ctr = nullptr;
// Installs the hook for one scope (an X ply) and restores what was there.
struct LeafCtrScope
{
    duelhook::CastRecordFn saved_fn;
    LeafCtrCtx* saved_ctx;
    explicit LeafCtrScope(LeafCtrCtx* c, bool on);
    ~LeafCtrScope();
    LeafCtrScope(const LeafCtrScope&) = delete;
    LeafCtrScope& operator=(const LeafCtrScope&) = delete;
};
}   // namespace

bool LeafHeldCounterOn()
{
    static const bool env = EnvOn("MTG_DUEL_LEAF_HELD_COUNTER");   // DEFAULT OFF (a playout rule: A/B + the USER)
    return heurarm::Flag(heurarm::DUEL_LEAF_HELD_COUNTER, env);
}

bool LeafCounterResponse(GameState& s, const StackEntry& e)
{
    LeafCtrCtx* c = t_leaf_ctr;
    if (c == nullptr || &s != c->xs || c->r == nullptr || c->r->y_menu == nullptr || c->y_base == nullptr
        || c->rec == nullptr) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
    if (d == nullptr || SpellUncounterableNow(s, *d, e.controller_index)) { return false; }
    const ScopedSideFlags responder_levers(c->r->y_cfg);   // the responder's decision reads its own levers
    if (!c->r->y_menu->PlayoutCounters(s, e)) { return false; }
    GameState own = *c->y_base;
    std::vector<duelresp::Option> menu;
    {
        RevealLogPause pause;   // reconstructing resources and sizing up a menu is not a real draw or reveal
        (void)ApplyResponses(own, *c->rec, [](const GameState&, const std::vector<int>& cands)
                             { return cands.empty() ? 0 : cands.front(); });
        duelhook::PrioritySite site;
        site.window = duelhook::Window::AfterCast;
        site.spell = &e;
        duelresp::MenuCtx mc;
        mc.window = duelhook::Window::AfterCast;
        mc.active = &s;
        mc.owner = &own;
        mc.site = &site;
        c->r->y_menu->DuelResponseMenu(mc, menu);
        duelresp::DropLockedCasts(s, 1, menu);   // P11: the responder is player 1 here
    }
    const duelresp::Option* best = nullptr;
    int best_mv = 0;
    for (const duelresp::Option& o : menu)
    {
        if (o.counter == duelresp::Option::Counter::None || !o.pitch_color.empty() || o.unless_discard_hand
            || o.res_choices || o.on_resolve_push) { continue; }
        if (o.tax > 0)
        {
            ManaCost tax;
            tax.generic = o.tax;
            if (AvailableManaPool(s).CanPay(tax)) { continue; }   // a tax it pays does nothing
        }
        const int mv = o.spell_def != nullptr ? o.spell_def->card.m_mana_cost.ManaValue() : 0;
        if (best == nullptr || mv < best_mv) { best = &o; best_mv = mv; }
    }
    if (best == nullptr) { return false; }
    auto o = std::make_shared<const duelresp::Option>(*best);
    {
        RevealLogPause pause;
        (void)exch::NoteExchangeCast(s, *o);   // S1 (duel-stage2-dragonstorm.md): the playout counter counts for storm
        if (o->pay_active) { o->pay_active(s); }
        if (o->resolve) { o->resolve(s); }
        (void)ctrlinject::MoveCounteredSpell(s, e, exch::CounterDest(*o));
    }
    c->rec->owner_ops.push_back([o](GameState& g, const RespCtx::PitchChoice&)
    {
        if (o->card_number != 0) { (void)exch::CastToStack(g, 0, o->card_number); }
        if (o->pay) { o->pay(g); }
        if (o->card_number != 0)
        { (void)exch::LeaveCasting(g, 0, o->card_number, exch::LeaveDest(o->leave, exch::kGraveyard)); }
        if (o->resolve_own) { o->resolve_own(g); }
    });
    c->rec->owner_ops_at.push_back(c->rec->wave_ex.size());
    ++c->casts;
    return true;
}

namespace
{
LeafCtrScope::LeafCtrScope(LeafCtrCtx* c, bool on) : saved_fn(duelhook::t_fc_cast_record), saved_ctx(t_leaf_ctr)
{
    if (on && c != nullptr) { duelhook::t_fc_cast_record = &LeafCounterResponse; t_leaf_ctr = c; }
}
LeafCtrScope::~LeafCtrScope()
{
    duelhook::t_fc_cast_record = saved_fn;
    t_leaf_ctr = saved_ctx;
}
}   // namespace

FovScore FovForecast(RespCtx& r, GameState& probe, int resume, bool cast, int det, bool combat_probe)
{
    FovScore out;
    static const bool s_dump = EnvOn("MTG_FOV_DUMP");
    // s10fix-counterhold (LeafCounterResponse above; MTG_DUEL_LEAF_HELD_COUNTER, DEFAULT OFF): the responder's decision,
    // so read with the responder's levers.
    bool held_ctr = false;
    {
        const ScopedSideFlags responder_levers(r.y_cfg);
        held_ctr = r.y_menu != nullptr && LeafHeldCounterOn();
    }
    const SideConfig& xc = *r.x_cfg;
    const SideConfig& yc = *r.y_cfg;
    const int gi = r.gi;
    RespCtx pay;
    pay.owner_search = false;   // WP-C2: the leaf's own resolution choices are the playout's (provider default)
    pay.wave_spent = r.wave_spent;
    pay.wave_ex = r.wave_ex;
    if (combat_probe)
    { pay.wave_ex.insert(pay.wave_ex.end(), r.fov_probe_wave_ex.begin(), r.fov_probe_wave_ex.end()); }
    pay.fov_cast = r.fov_cast;
    pay.owner_ops = r.owner_ops;
    pay.owner_ops_at = r.owner_ops_at;
    if (cast)
    {
        bool pitched = false;
        if (!FovPayable(r, pitched)) { FovScore impossible; impossible.outcome = -1; return impossible; }
        const int card = r.fov.back();
        pay.fov_cast.push_back(RespCtx::Fov{ card, pitched, 0 });
        pay.owner_ops.push_back(FovCostOp(r, card, pitched));
        pay.owner_ops_at.push_back(r.wave_ex.size());
    }
    // The candidate's answer or generic-menu cost happens after its Force cost but before
    // combat's candidate Wave exiles. All are scored on the same chronological owner state.
    for (const RespCtx::OwnerPay& op : r.probe_owner_ops)
    { pay.owner_ops.push_back(op); pay.owner_ops_at.push_back(r.wave_ex.size()); }
    // Each side's forecast engine searches at the window's price (FovForecastMs) of its model budget (budget_ms).
    const int x_ms = FovForecastMs(r, xc.ModelBudgetMs()), y_ms = FovForecastMs(r, yc.ModelBudgetMs());
    // idea-mburn item A (MTG_DUEL_WINDOW_OWN_TURN_FULL, DEFAULT OFF; duelspeed::FovOwnTurnMs): the responder's first forecast
    // turn (y1, its next real turn: where the held card is used) at the responder's PLAY budget. Off: y_ms, as before.
    const int y1_ms = duelspeed::FovOwnTurnMs(FovOwnTurnFullOn(), y_ms, yc.PlayBudgetMs());
    // MTG_DUEL_WINDOW_POOL (DEFAULT OFF; DuelSpeed.h): this leaf's share of the window's pool; every ply below runs under it
    // (WinLeafPlyScope on the scratch thread) and the leaf's priced work is booked into the pool at the end.
    duelspeed::WinLeaf wleaf;
    if (r.win_pool.Armed())
    {
        // A FIXED fair share: the pool / (the window's candidate bound x its determinisations), never more than the pool has
        // left, never less than the floor.
        const long long plan = static_cast<long long>(std::max(1, r.fc_n)) * static_cast<long long>(FovK(r));
        wleaf.cap = std::max(r.win_pool.floor, std::min(r.win_pool.Remaining(), r.win_pool.total / plan));
        wleaf.left = wleaf.cap;
    }
    struct WinLeafBook
    {
        RespCtx& r; duelspeed::WinLeaf& l;
        ~WinLeafBook()
        {
            if (l.left < 0 || !r.win_pool.Armed()) { return; }
            r.win_pool.Spend(l.spent);
            ++duelcost::t_win_leaves;
            if (l.spent >= l.cap)
            {
                ++duelcost::t_win_cut;
                // [budget-bind] (LOG ONLY): the leaf spent its whole share of the window's pool; the responder (Y) is the
                // side whose decision the window serves.
                duelspeed::BudgetBindLine(r.real != nullptr ? 1 - r.real->active_player_index : -1,
                                          r.real != nullptr ? r.real->turn_number : 0, "window_leaf", r.job, l.cap, l.spent);
            }
        }
    } wleaf_book{ r, wleaf };
    // The plies (FovForecastSchedule): the rest of X's turn, then Y, X, ..., Y (manifest "fov_window_turns" Y turns),
    // then X once more when the window closes on X's turn (manifest "fov_window_close": "opp").
    const std::string sched = FovForecastSchedule(yc.fov_turns, yc.fov_close_opp);
    const int kPlies = static_cast<int>(sched.size()) - 1;
    // S11FIX-FCAST item 3 (MTG_DUEL_FOV_LAST_PLY_WIN, DEFAULT ON: a scoring bug fix; =0 = the old keys). `won` is "the
    // plies of the forecast left when the responder won (earlier = larger); else 0", counted as kPlies - ply, so a win ON
    // the schedule's last ply (Y's last forecast turn, "XYXY": ply 3; or the closing X ply) scored won = 0 -- exactly "no
    // win" -- and the leaf's outcome stayed 1 (neither). Every window's HOLD branch, whose kill comes on the responder's
    // LATER turn, lost its wins this way while the act-now branch's earlier kills counted (set11: S11__MBurn__Stompy__00
    // seq 39, the end-step Fireblast: the pass branch killed Stompy on y2 in 4 of 8 worlds, all read as neither; item C's
    // after-blockers Blaze: the pass branch killed Cyclone on y2 in all 8). The ply itself now counts as left: won =
    // kPlies - ply + 1 >= 1 for every win, one more for every win than before (the order among wins is unchanged).
    static const bool s_last_ply_win = EnvOn("MTG_DUEL_FOV_LAST_PLY_WIN", true);
    const int kWinBase = s_last_ply_win ? kPlies + 1 : kPlies;
    GameState xs = probe;
    const int probe_turn = probe.turn_number;   // the agreement metric's turn (AgreeLines)
    Given xg = *r.x_given;
    // WP10c: the projections this turn's responses put onto X's battlefield, and the scored leaf's own, are part of the
    // baseline (RespCtx::added_perms).
    xg.perms.insert(xg.perms.end(), r.added_perms.begin(), r.added_perms.end());
    xg.perms.insert(xg.perms.end(), r.probe_added_perms.begin(), r.probe_added_perms.end());
    std::optional<GameState> ys;
    Given yg;
    std::vector<Msg> msgs;
    PublicView xv, yv;
    std::optional<AIEngine> xai, yai;
    std::optional<GameEngine> xe, ye;
    // Each copy searches as its side's own thread does (ScratchModelScope: the race lookahead -- the other side attacks
    // at every notional turn inside the copy's searches -- and the land / fetch / Evening / Devil / Orchard models), at
    // the budget it really searches at. The scorer's own top level already plays both sides' real turns (its clock);
    // the scopes give the searches inside each ply the same clock. Opened on each scratch thread at its first ply and
    // closed there at the end (a pooled thread runs other work later).
    std::optional<ScratchModelScope> x_scope, y_scope;
    // X's DEVELOPMENT FORECAST of Y (ModelSwitchesOf `fc`): the window opens inside X's real turn, on X's thread, where X's
    // forecast for this turn is installed right now -- the one X's own searches of the rest of this turn read. X's copy
    // plays the rest of this turn and X's later plies, so it searches with the same forecast (the hook reads it by turn
    // number, as X's lookahead does). Captured here, on the calling thread: in-process and in the split's direct peer
    // that is X's thread. In the split's scratch import the scorer runs on Y's thread between Y's turns, where no forecast
    // is installed (Y's own forecast of X is cleared after Y's turn), so X's copy there has none: X's forecast lives in
    // X's process (a stated split gap). Y's copy gets none (its next real turn's forecast does not exist yet).
    const Forecast* const x_fc = t_lookahead.forecast;
    GameLogger xlg{ /*digest_only=*/!AgreeOn() }, ylg{ /*digest_only=*/true };   // AgreeOn: x0's lines (log only)
    Capture xcap, ycap;
    int y_lost = 0, won = 0;
    bool stop = false;
    bool y_gained_extra = false;   // WP-C2: Y's first forecast ply is two turns (the gained extra turn, then its own)
    long long xcpu = 0, ycpu = 0;
    // E8 (RespCtx::x_reads_lib / y_reads_lib): a side's view of the other carries the other's library, hidden as the
    // real exchange hides it (HiddenLibrary: the owner's hand and library pooled and shuffled, the hand's share drawn),
    // only when the receiver reads it. Its seed is the window's and the ply's, so every candidate sees the same one.
    auto with_lib = [&](PublicView& v, const GameState& owner, bool reader, int ply)
    {
        if (!reader) { return; }
        v.has_library = true;
        v.library = HiddenLibrary(owner, FovDetSeed(r.win_seed, det) ^ 0x4C49425649455700ull
                                         ^ (static_cast<std::uint64_t>(ply) << 40));
    };
    auto x_after = [&](int ply)
    {
        if (OpponentHasLost(xs)) { y_lost = 1; }
        else if (SideLost(xs)) { won = kWinBase - ply; }
        stop = stop || y_lost != 0 || won != 0 || gamework::Abandoned();
    };
    PooledThread fx, fy;
    fx.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        const duelspeed::WinLeafPlyScope wply(&wleaf);   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
        PrepareForecastThread(xc, gi);
        x_scope.emplace(xc, x_ms, "fov_x", x_fc);
        // NC: the caller determinised X's hidden zones; the salts are re-keyed too, so a fetch X makes in this ply
        // does not land on X's real post-shuffle order.
        if (yc.nc) { nclib::RekeySalts(xs, nclib::Mix(FovDetSeed(r.win_seed, det), 0x58534C54ull)); }
        xai.emplace(*r.x_ai);
        xai->DetachExternalControl();   // a probe plays as the engine, never the viewer's human
        xai->SetLogger(nullptr);
        xai->DropCommittedLineForCtrlInject();
        xai->SetSearchSettings(xc.ModelDepth(), x_ms);
        TurnSolver::ClearPerGameCaches();
        xe.emplace(*xai);
        xlg.StartGame(std::string(), 0, std::string(), xc.seed, {});
        xe->SetLogger(&xlg);
        gamework::Begin(r.abandon_units);
        ctrlblock::SetDuelBlockHook(&xs, &CaptureHook, &xcap);
        DuelLifeScope life_rec(xs);   // WP7: the scorer's turns carry life events like the real ones (replies dropped)
        if (resume != static_cast<int>(GameEngine::ResumeAt::NewTurn) && !SideLost(xs) && !OpponentHasLost(xs))
        {
            // The rest of the current turn only: PlayOutFrom finishes it from `resume`, then stops at once.
            xe->SetStopAfterTurn(xs.turn_number);
            // s8fix-eefov item 1 (MTG_DUEL_LEAF_CYCLE_FOV, DEFAULT OFF): the responder's Force at a replaced cycle.
            LeafCycleCtx lc;
            lc.xs = &xs;
            lc.r = &r;
            lc.pay = &pay;
            const duelhook::CycleRespFn saved_cyc = duelhook::t_cycle_response;
            LeafCycleCtx* const saved_lc = t_leaf_cyc;
            if (LeafCycleFovOn()) { duelhook::t_cycle_response = &LeafCycleResponse; t_leaf_cyc = &lc; }
            // WP10a: an after-cast window's probe holds the spell (unless countered) and the stack below it, which
            // resolve before the rest of the phase, as in the real ResolveStack the window interrupted.
            duelhook::t_after_resolve = r.probe_after;   // WP10e: empty unless an EtbTrigger option is scored
            if (r.resolve_stack_first && !xs.stack.empty()) { xe->ResolveStackForDuelWindow(xs); }
            // s10fix-counterhold: the responder's held counter at X's LATER spells this turn (installed only after the
            // window's own spell resolved above: that spell is the window's candidates' to decide).
            LeafCtrCtx ctr;
            ctr.xs = &xs;
            ctr.r = &r;
            ctr.y_base = r.y_st.get();
            ctr.rec = &pay;
            const LeafCtrScope ctr_scope(&ctr, held_ctr && r.y_st != nullptr);
            (void)xe->PlayOutFrom(xs, r.max_turns, static_cast<GameEngine::ResumeAt>(resume));
            duelhook::t_cycle_response = saved_cyc;
            t_leaf_cyc = saved_lc;
            duelhook::t_after_resolve = duelhook::AfterResolve{};
            xe->SetStopAfterTurn(0);
        }
        xs.proven_no_win = false;   // a goldfish proof was made against a passive opponent
        msgs = Diff(xs, xg, xc.channel);
        xv = Snapshot(xs);
        with_lib(xv, xs, r.y_reads_lib, 0);
        x_after(0);
        if (AgreeOn() && det == 0)
        { out.x_line = std::make_shared<const std::vector<std::string>>(AgreeLines(xlg, probe_turn)); }
        if (s_dump) { FovDump(r, cast ? "cast x0" : "pass x0", xs, 0); }
        xcpu += ThisThreadCpuUs() - c0;
    });
    fy.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        const duelspeed::WinLeafPlyScope wply(&wleaf);   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
        PrepareForecastThread(yc, gi);
        y_scope.emplace(yc, y_ms, "fov_y");
        ys.emplace(*r.y_st);
        // NC (SideConfig::nc; docs/design/duel-nc.md): Y's library is sampled BEFORE the option's pays run (a cast-draw
        // trick or Remand would otherwise put Y's real top card into the leaf's hand), keeping what Y knows; off = the
        // full reshuffle after the pays.
        if (yc.nc) { NcBlind(yc, *ys, FovDetSeed(r.win_seed, det) ^ 0x5953454544ull); }
        (void)ApplyResponses(*ys, pay, [&r](const GameState& s, const std::vector<int>& cands)
                             { return FovPitch(r, s, cands); });
        y_gained_extra = ys->NextExtraTurnIsOurs();   // WP-C2: a response gave Y an extra turn (see below)
        Apply(*ys, msgs);
        if (!yc.nc) { ys->players[0].library.Shuffle(FovDetSeed(r.win_seed, det) ^ 0x5953454544ull); }
        yai.emplace(*r.y_ai);
        yai->DetachExternalControl();
        yai->SetLogger(nullptr);
        yai->DropCommittedLineForCtrlInject();
        yai->SetSearchSettings(yc.ModelDepth(), y_ms);
        TurnSolver::ClearPerGameCaches();
        ye.emplace(*yai);
        ylg.StartGame(std::string(), 0, std::string(), yc.seed, {});
        ye->SetLogger(&ylg);
        gamework::Begin(r.abandon_units);
        ctrlblock::SetDuelBlockHook(&*ys, &CaptureHook, &ycap);
        // W3-HOLD H4 WINDOW COHERENCE (duel/DuelHold.h EndStepPlayout; lever MTG_DUEL_HOLD_WINDOW_EOT, DEFAULT OFF): the
        // window's continuation played the rest of X's turn; Y's mana that this leaf did not spend now has its end-step
        // fallback (an instant draw, cycling, a flash creature), as our own-turn lookahead assumed when it held. Past the
        // window's search, so a playout rule (permitted); X's state is read on a copy (X's thread is idle: PooledThread
        // runs are sequential here) and only Y's own state keeps the result.
        if (r.hold_eot_after && hold::HoldWindowEotOn() && r.y_menu != nullptr
            && resume != static_cast<int>(GameEngine::ResumeAt::NewTurn) && !SideLost(xs) && !OpponentHasLost(xs))
        {
            GameState act = xs;
            (void)hold::EndStepPlayout(*r.y_menu, act, *ys);
        }
        ycpu += ThisThreadCpuUs() - c0;
    });
    const int kTurns = std::max(1, yc.fov_turns);
    bool closed_on_x = false;   // the schedule's closing X ply ran ("fov_window_close": "opp")
    // S11FIX-FCAST item 2: did x0 pass through X's end step (the window resumed before it), and did the H4 end-step
    // playout (MTG_DUEL_HOLD_WINDOW_EOT, default off) already play Y's end step there (the condition it ran under above)?
    const bool x0_reached_end = resume != static_cast<int>(GameEngine::ResumeAt::NewTurn)
                             && resume <= static_cast<int>(GameEngine::ResumeAt::End);
    const bool h4_eot = r.hold_eot_after && hold::HoldWindowEotOn() && r.y_menu != nullptr;
    for (int k = 0; k < kTurns && !stop; ++k)
    {
        fy.Run([&]
        {
            const long long c0 = ThisThreadCpuUs();
            const duelspeed::WinLeafPlyScope wply(&wleaf);   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
            yg = Project(*ys, xv);
            DuelLifeScope life_rec(*ys);
            yai->DropCommittedLineForCtrlInject();   // the other side acted since any line was committed
            // S11FIX-FCAST item 2 (ForecastEndStepWindow): Y's end-step window at the X end step this ply follows -- x1,
            // x2, ... always end at X's end step; x0 only when the continuation reached it (the scored window is before
            // X's end step) and the H4 end-step playout has not already played that end step (its lever, default off).
            // After Project: its effects on X's projection reach X through this ply's Diff, as Y's own-turn spells do.
            if (FovEotWindowOn() && (k > 0 || (x0_reached_end && !h4_eot)))
            { (void)ForecastEndStepWindow(*ys, *yai, "fov"); }
            // idea-mburn item A: y1's own turn (and WP-C2's gained extra turn with it) at y1_ms; the end-step window above
            // keeps the window price (its candidate playouts are this ply's width, not the turn the held card is used on).
            // ye holds a reference to *yai, so the setting reaches the turn's searches; restored to y_ms after the ply.
            const bool own_full = k == 0 && y1_ms != y_ms;
            if (own_full) { yai->SetSearchSettings(yc.ModelDepth(), y1_ms); }
            ye->RunDuelTurn(*ys);
            ys->proven_no_win = false;
            // WP-C2: the extra turn a response of this window gave Y (Emrakul cast for free at X's end step) is taken
            // right after X's turn, as the real round loop does; the ply then holds both of Y's turns.
            if (k == 0 && y_gained_extra && !SideLost(*ys) && !OpponentHasLost(*ys) && !gamework::Abandoned())
            {
                yai->DropCommittedLineForCtrlInject();
                ye->RunDuelTurn(*ys);
                ys->proven_no_win = false;
            }
            if (own_full) { yai->SetSearchSettings(yc.ModelDepth(), y_ms); }
            msgs = Diff(*ys, yg, yc.channel);
            yv = Snapshot(*ys);
            with_lib(yv, *ys, r.x_reads_lib, 2 * k + 1);
            if (SideLost(*ys)) { y_lost = 1; }
            else if (OpponentHasLost(*ys)) { won = kWinBase - (2 * k + 1); }
            if (s_dump) { FovDump(r, k == 0 ? "y1" : k == 1 ? "y2" : "y3+", *ys, 0); }
            stop = stop || y_lost != 0 || won != 0 || gamework::Abandoned();
            ycpu += ThisThreadCpuUs() - c0;
        });
        if (stop || 2 * k + 2 > kPlies) { break; }   // the schedule's next ply is X's, if it has one
        // s10fix-counterhold: the responder's held counter at X's spells in this later forecast turn; its own-state ops
        // are paid on Y's copy right after the ply (below), before the channel's messages.
        RespCtx ply_rec;
        ply_rec.owner_search = false;   // the leaf's resolution choices are the playout's (provider default)
        fx.Run([&]
        {
            const long long c0 = ThisThreadCpuUs();
            const duelspeed::WinLeafPlyScope wply(&wleaf);   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
            Apply(xs, msgs);
            xg = Project(xs, yv);
            DuelLifeScope life_rec(xs);
            xai->DropCommittedLineForCtrlInject();
            LeafCtrCtx ctr;
            ctr.xs = &xs;
            ctr.r = &r;
            ctr.y_base = ys ? &*ys : nullptr;   // Y's state now (its thread is idle: PooledThread runs are sequential)
            ctr.rec = &ply_rec;
            const LeafCtrScope ctr_scope(&ctr, held_ctr && ys.has_value());
            xe->RunDuelTurn(xs);
            xs.proven_no_win = false;
            msgs = Diff(xs, xg, xc.channel);
            xv = Snapshot(xs);
            with_lib(xv, xs, r.y_reads_lib, 2 * k + 2);
            x_after(2 * k + 2);
            if (s_dump) { FovDump(r, k == 0 ? "x1" : k == 1 ? "x2" : "x3+", xs, 0); }
            xcpu += ThisThreadCpuUs() - c0;
        });
        closed_on_x = 2 * k + 2 == kPlies;
        if (stop && !closed_on_x) { break; }
        fy.Run([&]
        {
            const long long c0 = ThisThreadCpuUs();
            const duelspeed::WinLeafPlyScope wply(&wleaf);   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
            if (!ply_rec.owner_ops.empty())   // s10fix-counterhold: the counters Y cast in X's ply, in Y's own state
            {
                RevealLogPause pause;
                (void)ApplyResponses(*ys, ply_rec, [&r](const GameState& g, const std::vector<int>& c)
                                     { return FovPitch(r, g, c); });
            }
            Apply(*ys, msgs);
            ycpu += ThisThreadCpuUs() - c0;
        });
        if (stop) { break; }
    }
    fy.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        const duelspeed::WinLeafPlyScope wply(&wleaf);   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
        // Closing on X: X's board reaches Y's state as it would at Y's next turn start (Project), so the leaf sees it.
        if (closed_on_x) { (void)Project(*ys, xv); }
        GameState v = *ys;
        v.active_player_index = 1;   // DefenderLeaf scores the non-active player: Y (player 0)
        out.leaf = DefenderLeaf(v);
        out.res = yc.pitch_res ? PitchRes(*ys) : 0;
        ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
        gamework::End();
        ye->SetLogger(nullptr);
        ye.reset();
        yai.reset();
        ys.reset();
        TurnSolver::ClearPerGameCaches();
        y_scope.reset();
        ycpu += ThisThreadCpuUs() - c0;
    });
    fx.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        const duelspeed::WinLeafPlyScope wply(&wleaf);   // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
        ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
        gamework::End();
        xe->SetLogger(nullptr);
        xe.reset();
        xai.reset();
        TurnSolver::ClearPerGameCaches();
        x_scope.reset();
        xcpu += ThisThreadCpuUs() - c0;
    });
    out.outcome = y_lost != 0 ? 0 : (won != 0 ? 2 : 1);
    out.won = won;
    if (s_dump)
    {
        std::fprintf(stderr, "[fov-dump] job=%s gi=%d keys=%s x_ms=%d y_ms=%d\n", r.job, r.gi, KeysOf(out).c_str(), x_ms, y_ms);
    }
    r.fov_cpu_us += xcpu + ycpu;
    r.fov_cpu_x_us += xcpu;
    r.fov_cpu_y_us += ycpu;
    return out;
}

// THE AGREEMENT METRIC'S DRAW-STEP PROBE (log only, MTG_DUEL_AGREE; docs/design/duel-nc.md 7.8). After X's draw, Y's
// model of X -- X's hidden zones as Y knows them (NcModelOf under Y's nc: a revealed hand is kept whole, the library
// sampled), X's plan pins cleared -- is played to the end of X's turn by a copy of X's engine at X's OWN play settings
// (depth, PlayBudgetMs) and searching blind as X does, so a difference from X's real turn is information (a library
// top X knows and Y does not), the random draws, or the search's warm state -- never a budget. On a scratch thread with X's forecast-thread settings; nothing is written back. One record per X turn.
static void AgreeProbe(RespCtx& r, const GameState& s)
{
    if (r.x_cfg == nullptr || !r.x_ai || r.y_cfg == nullptr) { return; }
    const std::uint64_t seed = FovSeed(r, s, 15, 0x41475245ull);
    const GameState xm = r.y_cfg->nc ? NcModelOf(s, s.active_player_index, seed) : s;
    const SideConfig& xc = *r.x_cfg;
    const int turn = s.turn_number;
    // X's duel switches, read here on X's thread (the race lookahead with X's own development forecast of Y, the land /
    // fetch / gift / Devil / Evening models), installed on the scratch thread for the probe and restored after it (the
    // pooled thread runs other forecasts later). X's LIVE switches (DuelSwitches), not the config model the other scratch
    // copies use (ScratchModelScope): this probe runs on X's thread and replays X exactly, its forecast of Y included.
    const DuelSwitches xsw = DuelSwitches::Read();
    // Played twice: on Y's model of X (pred) and on X's real state (the oracle, orc) -- same engine, same settings.
    auto play = [&](GameState xd, bool model) -> std::vector<std::string>
    {
    std::vector<std::string> lines;
    PooledThread t;
    t.Run([&]
    {
        const DuelSwitches saved = DuelSwitches::Read();
        xsw.Install();
        PrepareForecastThread(xc, r.gi);
        // X's real decisions search BLIND under nc (InstallThreadSettings own_side: unknown library positions re-randomised
        // per search, known ones kept); the probe's engine searches the same way, so the model differs from X only in
        // what Y knows (a library top X knows and Y does not) and in the random draws.
        if (xc.nc) { gamesetup::t_setup.blind_salt = 1; }
        if (model && r.y_cfg->nc) { nclib::RekeySalts(xd, nclib::Mix(seed, 0x58534C54ull)); }
        AIEngine ai(*r.x_ai);
        ai.SetLogger(nullptr);
        ai.DropCommittedLineForCtrlInject();
        ai.SetSearchSettings(xc.depth, xc.PlayBudgetMs());
        TurnSolver::ClearPerGameCaches();
        GameEngine eng(ai);
        eng.SetDuelRealSide(true);   // as X's own engine (WP9: the other side's end step is the driver's)
        GameLogger lg{ /*digest_only=*/false };
        lg.StartGame(std::string(), 0, std::string(), xc.seed, {});
        eng.SetLogger(&lg);
        gamework::Begin(r.abandon_units);
        Capture cap;
        ctrlblock::SetDuelBlockHook(&xd, &CaptureHook, &cap);
        {
            DuelLifeScope life_rec(xd);
            eng.SetStopAfterTurn(xd.turn_number);
            (void)eng.PlayOutFrom(xd, r.max_turns, GameEngine::ResumeAt::Main1);
            eng.SetStopAfterTurn(0);
        }
        lines = AgreeLines(lg, turn);
        ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
        gamework::End();
        eng.SetLogger(nullptr);
        TurnSolver::ClearPerGameCaches();
        saved.Install();
    });
    return lines;
    };
    RespCtx::AgreeRec a;
    a.window = "probe draw-step";
    a.chose = "-";
    a.turn = turn;
    a.at = r.x_acts->size();
    AgreeKnow(s, a);
    {
        // hm: the model's hand cards that are not X's real ones (by card number, as a multiset).
        std::vector<int> real_h, mod_h, miss;
        for (const Card& c : s.players[static_cast<std::size_t>(s.active_player_index)].hand) { real_h.push_back(c.m_number); }
        for (const Card& c : xm.players[static_cast<std::size_t>(s.active_player_index)].hand) { mod_h.push_back(c.m_number); }
        std::sort(real_h.begin(), real_h.end());
        std::sort(mod_h.begin(), mod_h.end());
        std::set_difference(mod_h.begin(), mod_h.end(), real_h.begin(), real_h.end(), std::back_inserter(miss));
        a.hm = static_cast<int>(miss.size());
    }
    a.pred = std::make_shared<const std::vector<std::string>>(play(xm, true));
    a.orc = std::make_shared<const std::vector<std::string>>(play(s, false));
    r.agree.push_back(std::move(a));
}

// FORCE OF VIGOR'S ALTERNATIVE COST, SEARCHED (USER hard rule: no greedy pick inside the search window). Each candidate
// (one green card per name, PitchCandidates) is exiled on a COPY of Y's state (as of before X's turn: no information
// Y did not have at the cast), Y's library shuffled with ONE seed shared by all candidates (common random numbers; Y's
// hand is its own and stays known), and Y's next kPitchTurns turns played by a COPY of Y's engine at Y's settings on a
// scratch thread (Y's thread-local caches untouched; the opponent's projections passive, as in the forecast). Scored:
// a loss lowest, a win highest (earlier better), else DefenderLeaf from Y's side. Ties go to the earlier candidate
// (cheapest first). Complete over the candidates at every budget; each continuation's search runs at Y's own budget.
constexpr int kPitchTurns = 2;
static_assert(kPitchTurns == kFovTurnsDefault, "the window scorer's default horizon is the pitch search's");
// SearchPitch's resources key (pitch_res): the mana value of Y's nonland permanents plus the cards in Y's hand.
long long PitchRes(const GameState& g)
{
    long long res = 0;
    for (const Permanent& p : g.battlefield)
    {
        if (p.controller_index == 0 && !p.card.IsLand()) { res += p.card.m_mana_cost.ManaValue(); }
    }
    return res + static_cast<long long>(g.players[0].hand.size());
}
// THE SEARCHED CHOICE AMONG VARIANTS OF Y'S STATE (the pitch search, generalised for WP-C2's resolution choices): each
// variant `apply(g, i)` of a copy of `st`, i = 0..n-1, played forward kPitchTurns turns by a copy of Y's engine and
// scored as the pitch is. Returns the best index (ties keep the lower one: the provider's order).
int SearchVariants(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int n,
                   const std::function<void(GameState&, int)>& apply, std::uint64_t seed, long long abandon_units,
                   int gi, bool pitch_res, int& pitch_ties, long long& cpu_us)
{
    int best_idx = 0;
    PooledThread f;
    f.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        PrepareForecastThread(ycfg, gi);
        // Y's continuations search as Y's own thread does (ScratchModelScope: the race lookahead, so X attacks inside
        // them, and Y's land / fetch / Evening / Devil / Orchard models), at the budget the copy searches at.
        const ScratchModelScope model_scope(ycfg, CopyBudgetMs(ycfg), "variants");
        bool have = false;
        int best_won = 0;   // 0 = not won; else kPitchTurns + 1 - (turn of the win): higher is better
        int best_alive = 0;
        long long best_res = 0;
        LeafScore best;
        for (int ci = 0; ci < n; ++ci)
        {
            GameState g = st;
            Player& me = g.players[0];
            apply(g, ci);
            if (ycfg.nc) { NcBlind(ycfg, g, seed); }   // NC: sample the unknown order, keep what Y knows
            else         { me.library.Shuffle(seed); }
            AIEngine ai(yai);
            ai.DetachExternalControl();
            ai.SetLogger(nullptr);
            ai.DropCommittedLineForCtrlInject();
            if (ycfg.model_depth >= 0 || ycfg.model_budget_ms >= 0)
            { ai.SetSearchSettings(ycfg.ModelDepth(), ycfg.ModelBudgetMs()); }
            const SearchedPlayScope sp_scope(ai);   // the playing engine's flag, not the thread's history (PlayForecast)
            TurnSolver::ClearPerGameCaches();
            int won = 0, alive = 1;
            {
                GameEngine eng(ai);
                GameLogger lg{ /*digest_only=*/true };
                lg.StartGame(std::string(), 0, std::string(), seed, {});
                eng.SetLogger(&lg);
                gamework::Begin(abandon_units);
                for (int k = 0; k < kPitchTurns; ++k)
                {
                    eng.RunDuelTurn(g);
                    g.proven_no_win = false;
                    if (SideLost(g)) { alive = 0; break; }
                    if (OpponentHasLost(g)) { won = kPitchTurns - k; break; }
                    if (gamework::Abandoned()) { break; }
                }
                gamework::End();
                eng.SetLogger(nullptr);
            }
            GameState v = g;
            v.active_player_index = 1;   // DefenderLeaf scores the non-active player: Y (player 0)
            const LeafScore sc = DefenderLeaf(v);
            // RESOURCES, the last key (pitch_res; tenth duel agent): DefenderLeaf prices the race and the creature
            // board, not EE's lock pieces, so most candidates tie on it. Among those ties, the continuation that put
            // more mana value of nonland permanents onto Y's battlefield, plus the cards still in Y's hand, is better
            // (keeping Opalescence or Enchanted Evening lets the continuation cast it; keeping Wild Growth adds 1).
            // Y's own state only, all of it Y's information. An ORDER over the searched candidates (none is removed);
            // remaining ties still keep the cheapest. Off: the ninth agent's order (ties -> cheapest).
            const long long res = pitch_res ? PitchRes(g) : 0;
            const bool tie_leaf = !(best < sc) && !(sc < best);
            const bool better = !have || alive > best_alive
                             || (alive == best_alive && (won > best_won || (won == best_won
                                 && (best < sc || (tie_leaf && res > best_res)))));
            if (have && alive == best_alive && won == best_won && tie_leaf) { ++pitch_ties; }
            if (better) { have = true; best_alive = alive; best_won = won; best = sc; best_idx = ci; best_res = res; }
        }
        TurnSolver::ClearPerGameCaches();
        cpu_us = ThisThreadCpuUs() - c0;
    });
    return best_idx;
}

int SearchPitch(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, const std::vector<int>& cands_in,
                std::uint64_t seed, long long abandon_units, int gi, bool pitch_res, int& pitch_ties, long long& cpu_us)
{
    // s12fix-ee item 8: the deck's provider may RESTRICT the candidates (DecisionProvider::DuelPitchRestrict: the discard
    // bucketing picks the card it can best afford to lose; Enchanted Evening). One card left: no playout.
    std::vector<int> cands = cands_in;
    if (!cands.empty()) { ResolveProvider(st).DuelPitchRestrict(st, 0, cands); }
    if (cands.empty()) { cands = cands_in; }
    if (cands.size() == 1) { cpu_us = 0; return cands[0]; }
    const int k = SearchVariants(ycfg, yai, st, static_cast<int>(cands.size()), [&cands](GameState& g, int i)
    {
        Player& me = g.players[0];
        for (std::size_t h = 0; h < me.hand.size(); ++h)
        {
            if (me.hand[h].m_number != cands[static_cast<std::size_t>(i)]) { continue; }
            g.exile.push_back(me.hand[h]);
            me.hand.erase(me.hand.begin() + static_cast<std::ptrdiff_t>(h));
            break;
        }
    }, seed, abandon_units, gi, pitch_res, pitch_ties, cpu_us);
    return cands.empty() ? 0 : cands[static_cast<std::size_t>(k)];
}

std::vector<int> PitchKey(const GameState& st, const std::vector<int>& cands)
{
    std::vector<int> key;
    for (const Card& c : st.players[0].hand) { key.push_back(c.m_number); }
    key.push_back(-1);
    for (const Permanent& p : st.battlefield) { if (p.controller_index == 0) { key.push_back(p.fade_counters); } }
    key.push_back(-2);
    key.insert(key.end(), cands.begin(), cands.end());
    return key;
}

// The pitch Y's real ApplyResponses will choose (the same SearchPitch on the same state, seed and settings), computed
// when a window's scorer first needs it and memoised for the turn; the real choice reads the memo (RunDuel).
std::uint64_t PitchSeed(const RespCtx& r) { return r.seed ^ 0x5049544348ull ^ (static_cast<std::uint64_t>(r.round) << 20); }
int FovPitch(RespCtx& r, const GameState& st, const std::vector<int>& cands)
{
    const std::vector<int> key = PitchKey(st, cands);
    for (const RespCtx::PitchMemo& m : r.pitch_memo) { if (m.key == key) { return m.pick; } }
    int ties = 0;
    long long pc = 0;
    const int pick = SearchPitch(*r.y_cfg, *r.y_ai, st, cands, PitchSeed(r), r.abandon_units, r.gi, r.y_cfg->pitch_res,
                                 ties, pc);
    r.pitch_memo.push_back(RespCtx::PitchMemo{ key, pick, ties });
    r.fov_cpu_us += pc;
    r.fov_cpu_pitch_us += pc;
    return pick;
}

// WP-C2: the responder's choice at resolution (duelresp::OwnerChoose; DuelResponse.h OwnerChoice), keyed on Y's hand,
// library top, battlefield and the choice, memoised for the turn (every reconstruction of Y's state within the turn and
// the real application then agree). A human responder is asked; otherwise SearchVariants over the candidates with Y's
// engine copy (r.y_ai, X's turn start) at Y's model settings. Without an engine copy: candidate 0.
int OwnerPick(const RespCtx& r, const GameState& st, const duelresp::OwnerChoice& c)
{
    std::vector<int> key;
    for (const Card& h : st.players[0].hand) { key.push_back(h.m_number); }
    key.push_back(-1);
    const std::size_t top = std::min<std::size_t>(st.players[0].library.size(), 16);
    for (std::size_t i = 0; i < top; ++i) { key.push_back(st.players[0].library[i].m_number); }
    key.push_back(-2);
    for (const Permanent& p : st.battlefield)
    { if (p.controller_index == 0) { key.push_back(p.card.m_number * 2 + (p.tapped ? 1 : 0)); } }
    key.push_back(-3);
    key.push_back(c.n);
    for (char ch : c.what) { key.push_back(static_cast<int>(ch)); }
    for (const RespCtx::PitchMemo& m : r.owner_memo) { if (m.key == key) { return m.pick; } }
    int pick = 0, ties = 0;
    if (HumanSide* const human = HumanResponder(&r))
    {
        HumanAsk a;
        a.type = "duel_owner_choice";
        a.prompt = c.what + ": which?";
        for (int i = 0; i < c.n; ++i)
        { a.options.push_back(HumanOption{ c.describe ? c.describe(i) : std::to_string(i), {} }); }
        pick = std::clamp(human->Ask(a), 0, c.n - 1);
    }
    else if (r.y_cfg != nullptr && r.y_ai)
    {
        long long pc = 0;
        pick = SearchVariants(*r.y_cfg, *r.y_ai, st, c.n, c.apply, r.seed ^ 0x4F574E4552ull
                              ^ (static_cast<std::uint64_t>(r.round) << 20), r.abandon_units, r.gi, r.y_cfg->pitch_res,
                              ties, pc);
        const_cast<RespCtx&>(r).fov_cpu_us += pc;   // instrumentation only (the scorer's CPU booked to Y)
    }
    if (r.log)
    {
        Trace("[duel-resp] job=%s gi=%d resolution choice %s: %s (of %d)\n", r.job, r.gi, c.what.c_str(),
              c.describe ? c.describe(pick).c_str() : std::to_string(pick).c_str(), c.n);
    }
    r.owner_memo.push_back(RespCtx::PitchMemo{ key, pick, ties });
    return pick;
}

// THE DEFENDER'S OWN VEXING DEVIL REASONS (USER 2026-12-05; SpellEffects.h DuelDefenderLetsDevilThrough (b) and (c)),
// read on the defender's thread from its own state (player 0) before the other side's turn. removal = Parallax Wave fade
// counters + exile-a-nonland-permanent cards in hand (Oblivion Ring) castable with next turn's mana; soon = each lock
// piece (an "all permanents are enchantments" static, an "enchantments are creatures" static) is on the battlefield or
// in hand, and the ones in hand fit next turn's mana together. Next turn's mana = lands + land auras' extra mana + 1 if
// a land is in hand. A deck without both pieces in its list is never "soon".
void DevilDefenderReasons(const GameState& st, int& removal, bool& soon)
{
    removal = 0;
    soon = false;
    int mana = 0;
    bool land_in_hand = false;
    bool ev_bf = false, op_bf = false;
    for (const Permanent& p : st.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (p.card.IsLand()) { ++mana; }
        if (d->params.is_land_aura) { mana += d->params.land_aura_extra_mana; }
        if (p.fade_counters > 0 && p.card.m_name.str().rfind("Parallax Wave", 0) == 0) { removal += p.fade_counters; }
        if (d->params.static_all_permanents_enchantments) { ev_bf = true; }
        if (d->params.static_animate_other_nonaura_enchantments_mv) { op_bf = true; }
    }
    int ev_mv = -1, op_mv = -1;
    std::vector<int> ring_mv;
    for (const Card& c : st.players[0].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        const int mv = d->card.m_mana_cost.ManaValue();
        if (d->card.IsLand()) { land_in_hand = true; }
        if (d->params.etb_exile_nonland_until_leaves) { ring_mv.push_back(mv); }
        if (d->params.static_all_permanents_enchantments && (ev_mv < 0 || mv < ev_mv)) { ev_mv = mv; }
        if (d->params.static_animate_other_nonaura_enchantments_mv && (op_mv < 0 || mv < op_mv)) { op_mv = mv; }
    }
    const int next = mana + (land_in_hand ? 1 : 0);
    for (int mv : ring_mv) { if (mv <= next) { ++removal; } }
    if ((ev_bf || ev_mv >= 0) && (op_bf || op_mv >= 0))
    { soon = (ev_bf ? 0 : ev_mv) + (op_bf ? 0 : op_mv) <= next; }
}

// A held fetch that can crack at instant speed: the modern zero-mana, one-life, sacrifice-self, find-one template.
bool InstantFetch(const CardDefinition& d)
{
    const CardParams& p = d.params;
    return d.card.IsLand() && !p.fetch_land_types.empty() && p.land_search_activation_cost.has_value()
        && p.land_search_activation_cost->ManaValue() == 0 && p.land_search_activation_life_cost == 1
        && p.land_search_activation_sacrifice_self && p.land_search_count == 1;
}

// Crack the held fetch `num` of player 0 for `target`, the fetched land entering TAPPED (the end of the opponent's turn:
// it untaps in our untap step, so the shock's 2 life are never paid). Returns false if the fetch is gone.
bool CrackHeldFetch(GameState& st, int num, const std::string& target)
{
    for (std::size_t i = 0; i < st.battlefield.size(); ++i)
    {
        const Permanent& p = st.battlefield[i];
        if (p.card.m_number != num || p.controller_index != 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { return false; }
        const Card c = p.card;
        st.battlefield.erase(st.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
        st.players[0].graveyard.push_back(c);
        PerformFetch(st, 0, d->params, target, LandEntryTap::ForcedTapped);
        return true;
    }
    return false;
}

}  // namespace (reopened below)

// TEST ENTRY (test_s8fix_eefov.cpp): the leaf's cycle hook (LeafCycleResponse, s8fix-eefov item 1) on the leaf's active
// state `xs`, with the window context built from the responder's state `y_st` as RunDuel builds it (ReadResources) and an
// empty leaf record; then the record is paid on a copy of `y_st` (ApplyResponses, cheapest pitch). Returns whether the
// Force was cast; `y_after` (optional) receives the responder's paid state.
bool DuelLeafCycleFovForTest(GameState& xs, const GameState& y_st, const CardDefinition& cycled, GameState* y_after)
{
    RespCtx r;
    r.real = &xs;
    r.y_st = std::make_shared<const GameState>(y_st);
    ReadResources(y_st, r);
    RespCtx pay;
    pay.owner_search = false;
    LeafCycleCtx lc;
    lc.xs = &xs;
    lc.r = &r;
    lc.pay = &pay;
    LeafCycleCtx* const saved = t_leaf_cyc;
    t_leaf_cyc = &lc;
    const bool cast = LeafCycleResponse(xs, cycled);
    t_leaf_cyc = saved;
    if (y_after != nullptr)
    {
        *y_after = y_st;
        (void)ApplyResponses(*y_after, pay, [](const GameState&, const std::vector<int>& c) { return c.empty() ? 0 : c.front(); });
    }
    return cast;
}

// s10fix-counterhold test entry: one leaf counter decision (LeafCounterResponse) on the active side's spell `e` (the
// AfterCast hook point: `e` is already off xs's stack), the responder `y_menu` holding `y_st`. Returns whether it countered;
// `y_after` = y_st with the recorded responder op applied (the counter cast, paid and gone to its zone).
bool DuelLeafHeldCounterForTest(GameState& xs, const GameState& y_st, const duelresp::Responder* y_menu,
                                const StackEntry& e, GameState* y_after)
{
    RespCtx r;
    r.real = &xs;
    r.y_st = std::make_shared<const GameState>(y_st);
    r.y_menu = y_menu;
    ReadResources(y_st, r);
    RespCtx rec;
    rec.owner_search = false;
    LeafCtrCtx c;
    c.xs = &xs;
    c.r = &r;
    c.y_base = r.y_st.get();
    c.rec = &rec;
    LeafCtrScope scope(&c, true);
    const bool cast = LeafCounterResponse(xs, e);
    if (y_after != nullptr)
    {
        *y_after = y_st;
        (void)ApplyResponses(*y_after, rec, [](const GameState&, const std::vector<int>& cand) { return cand.empty() ? 0 : cand.front(); });
    }
    return cast;
}

bool BoundaryBetter(const BoundaryKey& c, const BoundaryKey& best)
{
    if (c.alive != best.alive) { return c.alive > best.alive; }
    if (c.won != best.won) { return c.won > best.won; }
    if (best.leaf < c.leaf) { return true; }
    if (c.leaf < best.leaf) { return false; }
    return c.res > best.res;
}

int BoundaryBest(const std::vector<BoundaryKey>& keys)
{
    int best = 0;
    for (std::size_t i = 1; i < keys.size(); ++i)
    { if (BoundaryBetter(keys[i], keys[static_cast<std::size_t>(best)])) { best = static_cast<int>(i); } }
    return best;
}

namespace
{
// THE END-OF-OPPONENT'S-TURN CRACK (the USER's timing model, 2026-12-05: "Except for with the fetch, we cannot react on
// this decision at instant speed."; and its RULE, USER 2026-12-31: "I'm not suggesting that we search such things. I'm
// suggesting that we don't search and just simply crack it as late as we can prior to needing the mana. We should only
// hold beyond the end of the opponents turn if we need the landfall."). A fetch our line did not need is held
// (DuelLandTimingFold: on our own turn a crack survives only where its land pays for the line) and reaches here, the
// opponent's end step -- the last point before our untap. The provider's rule (DecisionProvider::DuelEotFetchHold,
// DuelProviders.h EotFetchHoldOf) decides crack vs hold WITHOUT a search: crack, unless a landfall payoff, an
// unaffordable life point or a known library top we care about holds it. On a crack, WHICH land is SEARCHED among the
// fetch's ruled targets (OnPlayFetchCandidates + NarrowOnPlayFetch, off turn: basics first vs a nonbasic punisher, USER
// 2026-12-28 "not a hard prune"): each target is applied to a COPY of our state, our library is ordered on the copy by
// ONE keyed shuffle shared by all candidates (common random numbers; our next draw is unknown -- the real shuffle is
// never read), and our next kCrackTurns turns are played by a COPY of our engine at our settings on a scratch thread.
// Scored as SearchPitch scores: a loss lowest, a win highest (earlier better), else DefenderLeaf, then the nonland mana
// value we put onto the battlefield (the colour a target gives is spent on spells); remaining ties keep the earlier
// candidate (the provider's order). One target: cracked with no playout.
// HELD-UP MANA ORDER (USER 2026-12-30: the crack "runs only after our last chance to cast the held instant that turn"):
// this crack runs at the START of our turn's iteration (RunDuel / the split's turn), i.e. after the opponent's turn and
// after that turn's response windows -- its END-STEP window included -- were applied to our state (ApplyResponses at
// the end of the opponent's iteration). A held fetch is held-up mana at every one of those windows (opresp::FetchPayMenu:
// cracked AT PAYMENT for the instant, the target chosen for that instant), so this crack never strands an end-step
// Brainstorm or a Remand: by the time it runs, the instant was cast (and the fetch possibly cracked to pay for it) or
// passed. So (s10fix-cyc2 1a) an end-step Brainstorm paid by OTHER mana resolves first and the crack's shuffle then
// takes the put-back cards away -- unless the put-back was one the deck wants on top (the known-top exception, the
// provider's KnownTopWorthHolding: a SETUP put-back holds, a JUNK put-back cracks).
constexpr int kCrackTurns = 1;
// The playout search shared by the end-of-turn decisions (the fetch crack; WP20's gift taps / War-Riders upkeep):
// `n_cands` candidates, candidate `ci` applied to a COPY of `st` by apply(ci, copy), then played and scored as below.
// `between` (WP9; empty for every other window): run on each candidate's copy after the library order is keyed and
// before our turn is played -- the own-end-step sweep window plays the projected opponent's turn there. false = we died
// in it (the candidate scores as a loss, below every live one).
// `fc` (ModelSwitchesOf): the development forecast X's playout searches with -- the own-end-step sweep window's, X's
// forecast for the turn just played, since the playout's turn is X's next one and X's real lookahead reads that
// forecast's next turns there; null for every other window (X's next real turn will be searched with a forecast built
// later, from a board the candidate changes).
template <class Apply>
int SearchBoundary(const Side& X, const GameState& st, std::size_t n_cands, const Apply& apply, std::uint64_t seed,
                   long long abandon_units, int gi, long long& cpu_us,
                   const std::function<bool(GameState&)>& between = {}, std::string* keys = nullptr,
                   const Forecast* fc = nullptr)
{
    int best_i = 0;
    PooledThread f;
    f.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        PrepareForecastThread(*X.cfg, gi);
        // X's playouts search as X's own thread does (ScratchModelScope): the race lookahead -- the other side attacks at
        // every notional turn inside the playout's searches; `between` plays the top-level opponent turn -- and X's land /
        // fetch / Evening / Devil / Orchard models (this used to set five of them by hand, with no hook and no Devil).
        const ScratchModelScope model_scope(*X.cfg, CopyBudgetMs(*X.cfg), "boundary", fc);
        bool have = false;
        BoundaryKey best;
        for (std::size_t ci = 0; ci < n_cands; ++ci)
        {
            GameState g = st;
            apply(ci, g);
            // WP21: keyed library order gives candidate fetch targets common random numbers.
            // NC: the known-respecting sample with re-keyed salts (the key is shared, so the CRN property holds).
            if (X.cfg->nc) { NcBlind(*X.cfg, g, seed); }
            else           { g.players[0].library.ShuffleByKey(seed); }
            AIEngine ai(*X.ai);
            ai.DetachExternalControl();
            ai.SetLogger(nullptr);
            ai.DropCommittedLineForCtrlInject();
            if (X.cfg->model_depth >= 0 || X.cfg->model_budget_ms >= 0)
            { ai.SetSearchSettings(X.cfg->ModelDepth(), X.cfg->ModelBudgetMs()); }
            const SearchedPlayScope sp_scope(ai);   // the playing engine's flag, not the thread's history (PlayForecast)
            TurnSolver::ClearPerGameCaches();
            int won = 0, alive = 1;
            int b_life = 0, b_olife = 0;   // WP9b keys log: our / their life right after `between`
            {
                GameEngine eng(ai);
                GameLogger lg{ /*digest_only=*/true };
                lg.StartGame(std::string(), 0, std::string(), seed, {});
                eng.SetLogger(&lg);
                gamework::Begin(abandon_units);
                if (between && !between(g)) { alive = 0; }
                if (keys != nullptr) { b_life = g.players[0].life; b_olife = g.players[1].life; }
                for (int k = 0; k < kCrackTurns && alive != 0; ++k)
                {
                    eng.RunDuelTurn(g);
                    g.proven_no_win = false;
                    if (SideLost(g)) { alive = 0; break; }
                    if (OpponentHasLost(g)) { won = kCrackTurns - k; break; }
                    if (gamework::Abandoned()) { break; }
                }
                gamework::End();
                eng.SetLogger(nullptr);
            }
            duelhook::t_gift_pin = duelhook::GiftPin{};   // WP20: a candidate's pin never outlives its playout
            GameState v = g;
            v.active_player_index = 1;   // DefenderLeaf scores the non-active player: us (player 0)
            const LeafScore sc = DefenderLeaf(v);
            long long res = 0;
            for (const Permanent& p : g.battlefield)
            { if (p.controller_index == 0 && !p.card.IsLand()) { res += p.card.m_mana_cost.ManaValue(); } }
            if (keys != nullptr)
            {
                // WP9b (log only): every candidate's keys, in comparison order.
                char buf[200];
                std::snprintf(buf, sizeof buf, "%s%zu:a%d/w%d/t%d/c%d/c2%d/b%lld/l%lld/r%lld[between %d/%d, end %d/%d]",
                              keys->empty() ? "" : " ", ci, alive, won, sc.tier, sc.clock, sc.clock2, sc.board, sc.life,
                              res, b_life, b_olife, g.players[0].life, g.players[1].life);
                *keys += buf;
            }
            const BoundaryKey key{ alive, won, sc, res };
            if (!have || BoundaryBetter(key, best))
            {
                have = true; best = key;
                best_i = static_cast<int>(ci);
            }
        }
        TurnSolver::ClearPerGameCaches();
        cpu_us = ThisThreadCpuUs() - c0;
    });
    return best_i;
}

// THE CRACK'S TARGET SEARCH (s10fix-cyc2 item 1). Under the USER's end-of-turn fetch rule (DecisionProvider::
// DuelEotFetchHold, DuelProviders.h EotFetchHoldOf: crack unless a landfall payoff, an unaffordable life point or a known
// top we care about holds it) the TIMING is not searched: when the rule says crack, only WHICH land is, among the ruled
// targets (`with_hold` false; one target -> no playout at all). The rule replaced the searched crack-vs-hold and with it
// the hold-ties order (MTG_DUEL_EOT_HOLD_TIES, duel-fetchhold) and s10fix-cyclone's known-order samples
// (MTG_DUEL_EOT_KNOWN_SAMPLES): a crack's shuffle of a known top is now the rule's known-top exception, a heuristic, not
// a K-sample valuation. `with_hold` true is the rule's ESCAPE (MTG_DUEL_EOT_FETCH_RULE=0, the A/B control arm): HOLD is
// candidate 0 and keeps exact ties (a crack must score strictly better), then each target. Returns the index into
// `cands`, or cands.size() = hold on.
int SearchFetchCrack(const Side& X, const GameState& st, int num, const std::vector<std::string>& cands, bool with_hold,
                     std::uint64_t seed, long long abandon_units, int gi, long long& cpu_us, std::string* keys)
{
    cpu_us = 0;
    if (!with_hold && cands.size() <= 1) { return 0; }
    const std::size_t off = with_hold ? 1 : 0;
    const auto apply = [&](std::size_t ci, GameState& g)
    { if (ci >= off) { CrackHeldFetch(g, num, cands[ci - off]); } };
    const int best = SearchBoundary(X, st, cands.size() + off, apply, seed, abandon_units, gi, cpu_us, {}, keys);
    if (with_hold) { return best == 0 ? static_cast<int>(cands.size()) : best - 1; }
    return best;
}

// Q9 (e) THE END-OF-TURN CRACK'S SHUFFLE, FROM THE OTHER SIDE (USER 2026-12-22, Q9: "Cards like Cosi's Trickster could be
// vialed in response to a library shuffle effect"; docs/design/duel-vial-instant-speed.md 2(e)). X cracks a held fetch at
// the end of Y's turn (the timing model above), i.e. in Y's own end step. In response Y may put, with an untapped Aether
// Vial, a creature that watches the other side's shuffles (Cosi's Trickster), so the crack's shuffle triggers it.
// SEARCHED with SearchBoundary on Y's state: HOLD first (ties hold: "do nothing" is always a candidate), then one
// candidate per (Vial level, creature name) put. Every candidate then takes the crack's shuffle trigger (Tricksters
// already out get theirs on both sides of the comparison), `between` plays X's coming turn as Y's lookahead plays it
// (its combat; no development forecast here), and Y's next turn is played and scored. Inert unless Y holds such a put;
// in-process route only, and not offered to a human side (stated gaps). Called on the driver thread.
void CrackShuffleResponse(Side& Y, int round, const DuelConfig& cfg, int gi, int fetch_num)
{
    if (Y.cfg->human != nullptr) { return; }
    std::vector<opresp::WatcherPut> puts;
    GameState snap;
    LookaheadCfg la;
    Y.thread.Run([&]
    {
        puts = opresp::ShuffleWatcherPuts(Y.st);
        if (puts.empty()) { return; }
        snap = Y.st;
        la = t_lookahead;
        la.forecast = nullptr;
    });
    if (puts.empty()) { return; }
    const auto apply = [&](std::size_t ci, GameState& g)
    {
        if (ci > 0) { (void)opresp::VialPut(g, puts[ci - 1].vial, puts[ci - 1].card); }
        FireOpponentShuffleWatchers(g, /*shuffler=*/1);   // the crack's shuffle (X is player 1 in Y's state)
    };
    const bool race = Y.cfg->race;
    const std::function<bool(GameState&)> between = [race, la](GameState& g)
    {
        if (!race) { return true; }
        const LookaheadCfg model = t_lookahead;   // the playout's own (ScratchModelScope), restored for its searches
        t_lookahead = la;
        const bool alive = LookaheadOpponentCombat(g);
        t_lookahead = model;
        return alive;
    };
    const std::uint64_t seed = (Y.cfg->seed * 0xA0761D6478BD642Full) ^ (static_cast<std::uint64_t>(round) << 24)
                             ^ static_cast<std::uint64_t>(fetch_num) ^ 0x434F5349ull;   // "COSI"
    long long c = 0;
    const int pick = SearchBoundary(Y, snap, puts.size() + 1, apply, seed, cfg.abandon_units, gi, c, between);
    Y.xc_cpu_us += c;
    bool put = false;
    if (pick > 0)
    {
        Y.thread.Run([&] { put = opresp::VialPut(Y.st, puts[static_cast<std::size_t>(pick - 1)].vial,
                                                 puts[static_cast<std::size_t>(pick - 1)].card); });
    }
    if (cfg.log)
    {
        Trace("[duel-resp] job=%s gi=%d by=%s round=%d crack-response %s (of %zu, searched)\n", cfg.job, gi,
              Y.cfg->name.c_str(), round,
              put ? ("Aether Vial -> " + puts[static_cast<std::size_t>(pick - 1)].name).c_str() : "hold",
              puts.size() + 1);
        if (put && t_rec != nullptr) { t_rec->PromoteWhy(Y.idx, "END_STEP_ACTION"); }
    }
}

void EndOfTurnFetchCracks(Side& X, int round, const DuelConfig& cfg, int gi, Side* Y = nullptr)
{
    for (int guard = 0; guard < 8; ++guard)
    {
        int num = 0;
        std::vector<std::string> cands;
        GameState snap;
        bool any = false;
        int rule = -1;   // DecisionProvider::DuelEotFetchHold: -1 no rule (searched crack-vs-hold), 0 crack, > 0 hold (why)
        X.thread.Run([&]
        {
            const GameState& st = X.st;
            if (st.players[0].life <= 1) { return; }   // paying the 1 life would lose
            for (const Permanent& p : st.battlefield)
            {
                if (p.controller_index != 0 || p.card.m_number <= 0) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (d == nullptr || !InstantFetch(*d) || LandNonManaAbilitiesSuppressed(st)) { continue; }
                if (LandTypeChangedToIsland(st, p)) { continue; }   // WP8 (R2-20): a Seas'd fetch has no ability
                // Held on by an earlier search this turn: not asked again.
                if (std::find(X.xc_held.begin(), X.xc_held.end(), p.card.m_number) != X.xc_held.end()) { continue; }
                {
                    const bool off0 = duelhook::t_fetch_off_turn;
                    duelhook::t_fetch_off_turn = true;   // WP21: the mana is not needed this turn (it enters tapped)
                    // The candidate list too (DUEL-FETCH's provider-ranked route, DuelFetchDeferFront, reads it there;
                    // nothing else reads the flag outside NarrowOnPlayFetch, so this is byte-identical lever-off).
                    cands = OnPlayFetchCandidates(st, 0, *d);
                    NarrowOnPlayFetch(st, 0, *d, cands);
                    duelhook::t_fetch_off_turn = off0;
                }
                if (cands.empty()) { continue; }
                num = p.card.m_number;
                any = true;
                snap = st;
                // THE USER'S RULE (s10fix-cyc2 item 1): read on X's thread (its per-job levers), human sides excepted
                // (a human is asked below, every option offered).
                if (X.cfg->human == nullptr) { rule = ResolveProvider(st).DuelEotFetchHold(st, 0); }
                return;
            }
        });
        if (!any) { break; }
        long long c = 0;
        const std::uint64_t seed = (X.cfg->seed * 0xC2B2AE3D27D4EB4Full) ^ (static_cast<std::uint64_t>(round) << 24)
                                 ^ static_cast<std::uint64_t>(num);
        int pick = 0;
        if (X.cfg->human != nullptr)
        {
            std::string fetch;
            for (const Permanent& p : snap.battlefield) { if (p.card.m_number == num) { fetch = p.card.m_name.str(); break; } }
            HumanAsk a;
            a.type = "duel_fetch_crack";
            a.prompt = "End of the opponent's turn: crack " + fetch + "? (the land enters tapped; pay 1 life)";
            a.options.push_back(HumanOption{ "Hold " + fetch, { num } });
            for (const std::string& t : cands) { a.options.push_back(HumanOption{ "Crack for " + t, { num } }); }
            a.extra_json = "\"fetch\": " + std::to_string(num);
            const int k = X.cfg->human->Ask(a);
            pick = k <= 0 ? static_cast<int>(cands.size()) : k - 1;
        }
        else if (rule > 0)
        {
            // The rule HOLDS (a landfall payoff, an unaffordable life point, a known top we care about): no search.
            pick = static_cast<int>(cands.size());
            if (cfg.log)
            {
                Trace("[duel-resp] job=%s gi=%d by=%s round=%d end-of-turn hold fetch=%d (rule: %s)\n", cfg.job, gi,
                      X.cfg->name.c_str(), round, num, duelprov::EotFetchHoldName(rule));
            }
        }
        else
        {
            // rule == 0: CRACK, the target searched among the ruled targets (none when there is one); rule < 0 (the
            // escape lever): the searched crack-vs-hold, hold first.
            std::string keys;
            pick = SearchFetchCrack(X, snap, num, cands, /*with_hold=*/rule < 0, seed, cfg.abandon_units, gi, c,
                                    cfg.log ? &keys : nullptr);
            // Log only: every candidate's comparison keys (SearchBoundary's WP9b format; candidate order as scored).
            if (cfg.log && !keys.empty())
            {
                Trace("[duel-resp] job=%s gi=%d by=%s round=%d end-of-turn crack keys fetch=%d %s %s\n", cfg.job, gi,
                      X.cfg->name.c_str(), round, num, rule < 0 ? "searched-hold=first" : "rule=crack", keys.c_str());
            }
        }
        X.xc_cpu_us += c;
        if (pick >= static_cast<int>(cands.size()))
        {
            ++X.xc_hold;
            X.xc_held.push_back(num);
            continue;
        }
        // Q9 (e): the other side's response to the crack (its ability on the stack), before it resolves.
        if (Y != nullptr) { CrackShuffleResponse(*Y, round, cfg, gi, num); }
        std::string code;
        long long shuffles = 0;
        X.thread.Run([&]
        {
            const std::size_t n0 = X.st.battlefield.size();
            const long long sc0 = static_cast<long long>(X.st.search_count);
            if (!CrackHeldFetch(X.st, num, cands[static_cast<std::size_t>(pick)])) { return; }
            shuffles = static_cast<long long>(X.st.search_count) - sc0;
            // VERIFY8 bug 2 (same class): the crack is at the END of the other side's turn, so a landfall pump it set
            // (Akoum Hellhound, Brushfire Elemental) ends at that turn's cleanup, never reached in X's state.
            EotWindowEndOfTurnReset(X.st);
            const Permanent& q = X.st.battlefield.back();
            const CardDefinition* d = X.st.battlefield.size() >= n0 ? CardDatabase::Instance().LookupCached(q.card)
                                                                    : nullptr;
            code = d == nullptr ? "?" : IsBasicLandCard(*d) ? "b" : d->params.etb_pay_life_to_untap > 0 ? "s" : "o";
        });
        // Q9 (e): the crack's shuffle triggers Y's Cosi's Tricksters. In X's state it put the counter on their OLD
        // projections, which Project erases before X's turn (so nothing double-counts); Y's real permanents get it here.
        if (Y != nullptr && shuffles > 0)
        {
            Y->thread.Run([&]
            { for (long long k = 0; k < shuffles; ++k) { FireOpponentShuffleWatchers(Y->st, /*shuffler=*/1); } });
        }
        ++X.xc;
        X.lands += (X.lands.empty() ? "" : ",") + std::to_string(X.st.turn_number + 1) + ":x" + code;
        if (cfg.log)
        {
            Trace("[duel-resp] job=%s gi=%d by=%s round=%d end-of-turn crack %s -> %s (of %zu)\n",
                  cfg.job, gi, X.cfg->name.c_str(), round, std::to_string(num).c_str(),
                  cands[static_cast<std::size_t>(pick)].c_str(), cands.size());
            if (t_rec != nullptr) { t_rec->PromoteWhy(X.idx, "END_STEP_ACTION"); }
        }
    }
    X.xc_held.clear();
}

// WP20 THE END-OF-OPPONENT'S-TURN GIFTS (USER 2026-12-06 Q4: "What widening is needed? Being careful about when to gift I
// suppose? If you are gaining life it is probably safe to always gift. As a side note, we probably should fix the
// Forbidden Orchard timing to actually match the card. One reason is that a typical play when you don't need the mana is
// to drop it on their turn."). Called on X's thread after the other side's board is projected in, before X's turn:
//   * each Forbidden Orchard still untapped at the end of the opponent's turn may be tapped for its Spirit alone (the
//     mana is lost; the Orchard untaps in our untap step) -- the gift-only tap;
//   * Varchild's War-Riders' cumulative upkeep at our coming upkeep: pay (gift age Survivors) or sacrifice. No hidden
//     information is revealed between the end of their turn and our upkeep, so deciding both here is not clairvoyant.
// SEARCHED with the fetch crack's playout (SearchBoundary): every Orchard count from all down to none, crossed with pay /
// sacrifice when a War-Riders is out; the gift / pay options first (ties keep them: the goldfish's play) and "do
// nothing" (no gift, no payment) last. PRUNED to "gift everything, pay" while the provider's DuelGiftAlwaysTaken holds
// (a USER-given provider prune: a gain-on-enter watcher is out). The result is the pin the real turn consumes
// (duelhook::t_gift_pin: the untap step's Orchard spawn, the upkeep's War-Riders payment). Inert unless the deck holds
// an Orchard or a War-Riders and the side runs "gifts": "searched".
void EndOfTurnGifts(Side& X, int round, const DuelConfig& cfg, int gi)
{
    GameState& st = X.st;
    duelhook::t_gift_pin = duelhook::GiftPin{};
    const int n_orch = X.gift_orchard && !LandNonManaAbilitiesSuppressed(st) ? DuelOrchardsUntapped(st, 0) : 0;
    bool cu = false;
    if (X.gift_cu)
    {
        for (const Permanent& p : st.battlefield)
        {
            if (p.controller_index != 0 || p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d != nullptr && d->params.cumulative_upkeep_opp_token) { cu = true; break; }
        }
    }
    if (n_orch == 0 && !cu) { return; }
    struct Cand { int orch; int cu; };
    std::vector<Cand> cands;
    for (int k = n_orch; k >= 0; --k)
    {
        if (cu) { cands.push_back({ k, 1 }); cands.push_back({ k, 0 }); }
        else    { cands.push_back({ k, -1 }); }
    }
    int pick = 0;
    const bool pruned = ResolveProvider(st).DuelGiftAlwaysTaken(st, 0);
    if (pruned) { ++X.gd_pruned; }
    else
    {
        const std::uint64_t seed = (X.cfg->seed * 0x94D049BB133111EBull) ^ (static_cast<std::uint64_t>(round) << 24)
                                 ^ 0x4749465453ull;   // "GIFTS"
        const auto apply = [&](std::size_t ci, GameState& g)
        { duelhook::t_gift_pin = duelhook::GiftPin{ &g, cands[ci].orch, cands[ci].cu }; };
        long long c = 0;
        pick = SearchBoundary(X, st, cands.size(), apply, seed, cfg.abandon_units, gi, c);
        X.gd_cpu_us += c;
        ++X.gd_searched;
    }
    const Cand& ch = cands[static_cast<std::size_t>(pick)];
    X.gd_orch_held += n_orch - ch.orch;
    if (ch.cu == 0) { ++X.gd_cu_sac; }
    duelhook::t_gift_pin = duelhook::GiftPin{ &st, ch.orch, ch.cu };
    if (cfg.log)
    {
        Trace("[duel-resp] job=%s gi=%d by=%s round=%d end-of-turn gifts orchard=%d/%d upkeep=%s (%s, of %zu)\n",
              cfg.job, gi, X.cfg->name.c_str(), round, ch.orch, n_orch,
              ch.cu < 0 ? "-" : ch.cu ? "pay" : "sacrifice", pruned ? "pruned: watcher" : "searched", cands.size());
        if (t_rec != nullptr) { t_rec->PromoteWhy(X.idx, "END_STEP_ACTION"); }
    }
}

// WP9 THE PARALLAX WAVE + OPALESCENCE SWEEP WINDOWS (docs/design/duel-audit-round2.md G5, R2-11; the EE sweep ruling
// put it "at the OPPONENT's end step"; USER 2026-12-06 Q2: "if you have an instant speed sweep then sure. If it is
// Sorcery speed you cast it in your main phase." -> a SEARCHED sweep / hold at BOTH end steps, the opponent's end step
// first). The goldfish sweeps at its notional opponent end step, which a duel side's real state used to run straight after
// its OWN cleanup -- before the opponent's real turn -- so a creature the opponent cast was never swept that turn and
// blocked our next attack, while our lookahead (opponent combat, then sweep) priced the reverse order. Now:
//   * THE OPPONENT'S END STEP: the deferred end-step half (GameEngine::RunDeferredOpponentEndStep) runs at the end of the
//     other side's real turn, after its board is projected in; candidates {sweep, hold} -- ties keep the sweep, the
//     ruled slot. The lookahead's order (its combat, then the sweep) is now the executor's.
//   * OUR OWN END STEP (after our turn and a sync that brings back what the other state did with it -- R2-12: a
//     Worldspine Wurm's tokens, a Vaultborn copy, Millicent's Spirits): candidates {hold, sweep} -- ties keep the hold, so
//     the opponent's end step stays the first-enumerated slot. Each candidate is scored with the projected opponent's
//     turn played on the copy first (its combat as our lookahead plays it, with the development forecast, then the
//     ruled sweep at its end step), so what a sweep before its attack saves is what decides.
// Both are SearchBoundary playouts (the fetch crack's), with "hold" (do nothing) always a candidate. Offered only when a
// copy's sweep does something (SweepChanges): otherwise both candidates leave the same state, an identity fold.
// SweepEngineOut / SweepChanges: DuelRunner.h (defined after this namespace).
bool SweepWindow(Side& X, bool own_end, int round, const DuelConfig& cfg, int gi, const Forecast* fc)
{
    if (!SweepChanges(X.st)) { return !own_end; }   // inert either way: the slot's tie default
    // WP9b OWN-END TIE ORDER (MTG_DUEL_OWN_END_SWEEP_TIES, DEFAULT ON since cand11): on = {sweep, hold}, so an exact tie
    // at our own end step sweeps there; hold stays a searched candidate and wins whenever it scores strictly better.
    // =0 restores WP9's {hold, sweep} order (ties hold). USER 2026-12-09 on the tie order: "2 is fine. In fact, as I
    // mentioned, always sweeping creatures immediately upon combo availability and when new creatures enter is possibly
    // the best option."
    static const bool s_own_sweep_ties = EnvOn("MTG_DUEL_OWN_END_SWEEP_TIES", true);
    const std::vector<bool> cands = (own_end && !s_own_sweep_ties) ? std::vector<bool>{ false, true }
                                                                    : std::vector<bool>{ true, false };
    const auto apply = [&](std::size_t ci, GameState& g) { if (cands[ci]) { PerformWaveOpalSweep(g); } };
    std::function<bool(GameState&)> between;
    if (own_end)
    {
        // The opponent's turn between our end step and our next turn, as our lookahead plays it (t_lookahead is this
        // side thread's; the copy runs on the search's scratch thread), then its end step's ruled sweep.
        const bool race = X.cfg->race;
        LookaheadCfg la = t_lookahead;
        la.forecast = fc;
        between = [race, la](GameState& g)
        {
            if (race)
            {
                const LookaheadCfg model = t_lookahead;   // the playout's own (ScratchModelScope), restored after
                t_lookahead = la;
                const bool alive = LookaheadOpponentCombat(g);
                if (EnvOn("MTG_DUEL_SWEEP_KEYS_DIAG"))
                {
                    // WP9b DIAGNOSTIC (log only): what the projected opponent's turn did on this candidate's copy.
                    std::fprintf(stderr, "[duel-swdiag] calls=%lld wave_used=%lld dev_added=%lld cands=%lld life=%d/%d\n",
                                 t_lookahead.calls - la.calls, t_lookahead.wave_used - la.wave_used,
                                 t_lookahead.dev_added - la.dev_added, t_lookahead.cands - la.cands,
                                 g.players[0].life, g.players[1].life);
                }
                t_lookahead = model;
                if (!alive) { return false; }
            }
            PerformWaveOpalSweep(g);
            return true;
        };
    }
    const std::uint64_t seed = (X.cfg->seed * 0xD6E8FEB86659FD93ull) ^ (static_cast<std::uint64_t>(round) << 24)
                             ^ (own_end ? 0x53574F574Eull : 0x5357455050ull);   // "SWOWN" / "SWEEP"
    long long c = 0;
    std::string keys;   // WP9b (log only): the candidates' keys on the window's log line
    int pick = 0;
    if (X.cfg->human != nullptr)
    {
        HumanAsk a;
        a.type = "duel_sweep";
        a.prompt = std::string("Parallax Wave + Opalescence at ") + (own_end ? "your" : "the opponent's")
                 + " end step: sweep (exile and return your enchantment creatures, resetting the Wave's counters)?";
        a.options.push_back(HumanOption{ "Hold (no sweep)", {} });
        a.options.push_back(HumanOption{ "Sweep", {} });
        a.extra_json = std::string("\"own_end\": ") + (own_end ? "true" : "false");
        const bool sw = X.cfg->human->Ask(a) == 1;
        pick = static_cast<int>(std::find(cands.begin(), cands.end(), sw) - cands.begin());
    }
    else
    {
        // ALWAYS-SWEEP (USER 2026-12-11 Q2; GenericWindow's comment): both end-step windows sweep, unsearched (the hold
        // is pruned), while the opponent controls a creature our Wave can target (X.st: our state, the opponent's board
        // projected in; the sweeper is PerformWaveOpalSweep's, our active_player_index). The provider's prune; a human
        // side is asked above instead. Without such a creature the window is searched as before.
        if (ResolveProvider(X.st).DuelAlwaysSweepsCreatures()
            && OpponentHasWaveTargetCreature(X.st, X.st.active_player_index))
        {
            pick = static_cast<int>(std::find(cands.begin(), cands.end(), true) - cands.begin());
            keys = "always-sweep: hold pruned";
        }
        else
        {
            // OUR OWN END STEP: the playout of our next turn searches with this turn's forecast of the opponent, as our
            // real lookahead does (the hook reads its next turns by turn number; `between` read its first). The
            // opponent's end step has none (its forecast for our next turn is built after this window): fc is null.
            pick = SearchBoundary(X, X.st, cands.size(), apply, seed, cfg.abandon_units, gi, c, between,
                                  cfg.log ? &keys : nullptr, own_end ? fc : nullptr);
        }
    }
    X.sw_cpu_us += c;
    const bool sweep = cands[static_cast<std::size_t>(pick)];
    if (own_end) { ++X.sw_own_n; if (sweep) { ++X.sw_own_sweep; } }
    else         { ++X.sw_opp_n; if (!sweep) { ++X.sw_opp_hold; } }
    if (cfg.log)
    {
        Trace("[duel-resp] job=%s gi=%d by=%s round=%d %s end step sweep window: %s [keys %s: %s]\n",
              cfg.job, gi, X.cfg->name.c_str(), round, own_end ? "own" : "opponent's", sweep ? "sweep" : "hold",
              cands[0] ? "sweep,hold" : "hold,sweep", keys.c_str());   // WP-B 7: also the replay step's "why"
    }
    return sweep;
}

int ViewLife(const Side& x)
{
    return x.cfg->life_taken_only ? static_cast<int>(x.start_life - x.dmg_in) : x.st.players[0].life;
}
bool Lost(const Side& x)
{
    return x.cfg->life_taken_only ? (x.st.player_lost_on_draw || ViewLife(x) <= 0) : SideLost(x.st);
}
}  // namespace

GameState NcModelOfPlayer(const GameState& g, int p, std::uint64_t seed) { return NcModelOf(g, p, seed); }

void ScratchModelRecordForTest(bool on)
{
    std::lock_guard<std::mutex> lk(g_scratch_rec_mx);
    if (on) { g_scratch_recs.clear(); }   // arming starts a fresh record; disarming keeps it for the reader
    g_scratch_rec_on.store(on);
}
std::vector<ScratchModelRec> ScratchModelRecsForTest()
{
    std::lock_guard<std::mutex> lk(g_scratch_rec_mx);
    return g_scratch_recs;
}

// TEST ENTRY (test_duel_forecast_threat.cpp): the development forecast's view of X as the forecast side receives it.
void DuelForecastViewLibraryForTest(PublicView& xv, const GameState& xst, bool y_reads_lib, std::uint64_t fseed)
{ ForecastViewLibrary(xv, xst, y_reads_lib, fseed); }

// TEST ENTRIES (test_duel_sweep_s1.cpp): each scratch-thread site once, from the calling thread, with every candidate
// a no-op (the site's model of the side is what is tested, not its pick). Read the scopes with ScratchModelRecsForTest.
int DuelScratchVariantsForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int n,
                               std::uint64_t seed, int gi)
{
    int ties = 0;
    long long cpu = 0;
    return SearchVariants(ycfg, yai, st, n, [](GameState&, int) {}, seed, /*abandon_units=*/0, gi, false, ties, cpu);
}
int DuelScratchBoundaryForTest(const SideConfig& xcfg, const AIEngine& xai, const GameState& st, int n,
                               std::uint64_t seed, int gi)
{
    Side x;
    x.cfg = &xcfg;
    x.ai.emplace(xai);
    long long cpu = 0;
    return SearchBoundary(x, st, static_cast<std::size_t>(n), [](std::size_t, GameState&) {}, seed, /*abandon_units=*/0,
                          gi, cpu);
}
// The window scorer on X's state `xst` (X = player 0 there) and Y's `yst` (Y = player 0 there), each projected with the
// other's board as RunDuel projects them, the rest of X's turn skipped (a new-turn resume): Y's turns and X's between.
int DuelScratchFovForTest(const SideConfig& xcfg, const AIEngine& xai, const GameState& xst, const SideConfig& ycfg,
                          const AIEngine& yai, const GameState& yst, std::uint64_t seed, int gi)
{
    GameState xs = xst, ys = yst;
    const PublicView yv = Snapshot(ys);
    const Given xg = Project(xs, yv);
    (void)Project(ys, Snapshot(xs));
    RespCtx r;
    r.x_cfg = &xcfg;
    r.y_cfg = &ycfg;
    r.x_ai = std::make_shared<const AIEngine>(xai);
    r.y_ai = std::make_shared<const AIEngine>(yai);
    r.y_st = std::make_shared<const GameState>(ys);
    r.x_given = &xg;
    r.gi = gi;
    r.win_seed = seed;
    r.max_turns = 15;
    const FovScore sc = FovForecast(r, xs, static_cast<int>(GameEngine::ResumeAt::NewTurn), /*cast=*/false, 0, false);
    return sc.outcome;
}
// The sweep window at X's own end step (own_end) or the opponent's, on X's state `xst` (a Wave + Opalescence board whose
// sweep changes something), with `fc` as the forecast X's turn held. Returns whether it sweeps.
bool DuelScratchSweepForTest(const SideConfig& xcfg, const AIEngine& xai, const GameState& xst, bool own_end,
                             const Forecast* fc, int gi)
{
    Side x;
    x.cfg = &xcfg;
    x.ai.emplace(xai);
    x.st = xst;
    DuelConfig cfg;
    return SweepWindow(x, own_end, /*round=*/1, cfg, gi, fc);
}

// TEST ENTRY (test_s8fix_lazyfc.cpp): MakeForecast of Y (config `ycfg`, a copy of engine `yai`, state `yst`) against X's
// view `xv`, with MTG_FCAST_LAZY forced to `lazy` for the call (S8FIX LAZYFC). `lazy_cpu_us` receives the deferred game's
// and the counterfactuals' CPU as X's dev CPU would. `ycfg` and `lazy_cpu_us` must outlive every read of the result.
Forecast DuelMakeForecastForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& yst, const PublicView& xv,
                                 int base_turn, int turns, std::uint64_t seed, int gi, bool with_alt, int sample, bool lazy,
                                 long long* lazy_cpu_us)
{
    Side y;
    y.cfg = &ycfg;
    y.ai.emplace(yai);
    y.st = yst;
    const PublicView yv = Snapshot(yst);
    long long cpu = 0;
    const int saved = t_fcast_lazy_force;
    t_fcast_lazy_force = lazy ? 1 : 0;
    Forecast fc = MakeForecast(y, yv, xv, base_turn, turns, seed, /*abandon_units=*/0, gi, with_alt, cpu, lazy_cpu_us, sample);
    t_fcast_lazy_force = saved;
    return fc;
}
// TEST ENTRY (test_s8fix_lazyfc.cpp): a forecast's turns as the CTR_RESUME check compares them (FcFingerprint).
std::string DuelForecastFingerprintForTest(const std::vector<ForecastTurn>& f) { return FcFingerprint(f); }

bool SweepEngineOut(const GameState& st)
{
    if (!st.deck_has_wave_opal_sweep) { return false; }
    bool opal = false, wave = false;
    for (const Permanent& p : st.battlefield)
    {
        if (p.controller_index != 0 || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        opal = opal || d->params.static_animate_other_nonaura_enchantments_mv;
        wave = wave || d->params.fade_exile_target_creature;
    }
    return opal && wave;
}

bool SweepChanges(const GameState& st)
{
    if (!SweepEngineOut(st)) { return false; }
    TapSpeculationScope spec;   // a probe: no play events
    // Duel sweep 10: the probe runs on the sweeper's own thread, which for a HUMAN side carries the viewer's live
    // event sink and choosers; the copy's sweep returned the exiled cards ("Parallax Wave -- returned to the
    // battlefield") into the human's event stream although the real Wave never left. Pause them for the probe.
    RevealLogPause pause;
    GameState g = st;
    return PerformWaveOpalSweep(g) > 0;
}

void ReleaseThreadSidePool() { DrainThisThreadPool(); }

namespace
{
// WIRE LOOPBACK (docs/design/duel-protocol-v1.md section 7; diagnostic, default off): every turn-level crossing of the
// in-process duel -- the PublicView a side projects, the messages Diff sends and Apply's replies -- goes through the v1
// JSON wire (encode, serialise, parse, decode) exactly as it would between two processes. A loopback run must be byte
// identical to the plain run: that is the proof the wire is lossless for the turn-level channel.
bool WireLoopback()
{
    static const bool v = EnvOn("MTG_DUEL_WIRE_LOOPBACK");
    return v;
}
void Loop(PublicView& v)
{
    if (WireLoopback()) { v = wire::ViewFromJson(wire::json::parse(wire::ViewToJson(v).dump())); }
}
void Loop(std::vector<Msg>& ms)
{
    if (WireLoopback()) { ms = wire::MsgsFromJson(wire::json::parse(wire::MsgsToJson(ms).dump())); }
}
}  // namespace

thread_local bool t_scorer_lib_off = false;
std::string HalfTurnDigest(const GameState& s)
{
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&h](long long v) { h ^= static_cast<std::uint64_t>(v); h *= 1099511628211ull; };
    mix(s.players[0].life); mix(s.players[0].poison_counters); mix(s.players[1].life); mix(s.turn_number);
    for (const Card& c : s.players[0].hand) { mix(c.m_number); }
    mix(-1);
    for (const Card& c : s.players[0].library) { mix(c.m_number); }
    mix(-2);
    for (const Card& c : s.players[0].graveyard) { mix(c.m_number); }
    mix(-3);
    for (const Card& c : s.exile) { mix(c.m_number); }
    mix(-4);
    for (const Permanent& p : s.battlefield)
    { mix(p.card.m_number); mix(p.controller_index); mix(p.tapped ? 1 : 0); mix(p.damage); mix(p.fade_counters); }
    char buf[17];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(h));
    return buf;
}

// DPE (DpeCtl::cont): from the divergent half-turn's end on, side `x` plays with `from`'s LEVERS -- the per-job flags,
// the value arm and the duel switches read during play -- written into its live config (`live`, which x.cfg points at,
// so every scratch thread that installs x's settings later reads them too) and into the thread-locals begin() set on
// x's own thread. A structural difference (what the side IS, or what begin() built once) cannot change mid-game, so it
// throws: the driver passes a continuation that differs from the arm only in levers.
static void DpeLevers(Side& x, SideConfig& live, const SideConfig& from, const TrickList& other_tricks)
{
    std::string bad;
    auto need = [&bad](bool same, const char* what) { if (!same) { bad += (bad.empty() ? "" : ", ") + std::string(what); } };
    need(live.seed == from.seed, "seed");
    need(live.depth == from.depth, "depth");
    need(live.budget_ms == from.budget_ms, "budget_ms");
    need(live.second_main == from.second_main, "second_main");
    need(live.blocks == from.blocks, "blocks");
    need(live.channel == from.channel, "channel");
    need(live.life_taken_only == from.life_taken_only, "life_taken_only");
    need(live.race == from.race, "race");
    need(live.nc == from.nc, "nc");
    need(live.starting_life == from.starting_life, "starting_life");
    need(live.human == nullptr && from.human == nullptr, "human");
    need(live.deck != nullptr && from.deck != nullptr && live.deck->mainboard.size() == from.deck->mainboard.size(), "deck");
    if (!bad.empty())
    { throw std::runtime_error("dpe: the continuation differs from side " + live.name + " in structure: " + bad); }
    const bool budget_changed = live.turn_budget_ms != from.turn_budget_ms;
    live.flags = from.flags;
    live.arm = from.arm;
    live.turn_budget_ms = from.turn_budget_ms;
    live.land_life = from.land_life;
    live.gifts = from.gifts;
    live.fetch_mode = from.fetch_mode;
    live.ee_tutor = from.ee_tutor;
    live.ee_cast_draft = from.ee_cast_draft;
    live.vexing_defender = from.vexing_defender;
    live.block_prune = from.block_prune;
    live.respond = from.respond;
    live.develop = from.develop;
    live.develop_turns = from.develop_turns;
    live.develop_alt = from.develop_alt;
    live.pitch_res = from.pitch_res;
    live.fov_turns = from.fov_turns;
    live.fov_race_ties = from.fov_race_ties;
    live.fov_close_opp = from.fov_close_opp;
    live.fov_k = from.fov_k;
    live.nc_k = from.nc_k;
    live.nc_known = from.nc_known;
    x.thread.Run([&]
    {
        const SideConfig& c = live;
        valuearm::t_arm = c.arm;
        heurarm::t_arm  = c.flags;
        t_nc_known = c.nc && c.nc_known;
        if (budget_changed) { x.ai->SetSearchSettings(c.depth, c.PlayBudgetMs()); }
        if (c.race)
        {
            t_lookahead.unlimited = c.PlayBudgetMs() == 0;
            t_lookahead.prune = c.block_prune ? BlockPrune{ &other_tricks, &x.tricks } : BlockPrune{};
            t_lookahead.respond = c.respond;
        }
        duelhook::t_land_life = c.land_life;
        duelhook::t_orchard_tap = c.gifts && x.gift_orchard;
        duelhook::t_fetch_mode = c.fetch_mode;
        duelhook::t_ee_tutor = c.ee_tutor;
        duelhook::t_ee_cast_draft = c.ee_cast_draft;
        duelhook::t_vexing_defender = c.vexing_defender;
    });
}

DuelResult RunDuel(const DuelConfig& cfg)
{
    DuelResult res;
    const bool scorer_lib = !t_scorer_lib_off;   // DIAGNOSTIC (the A/B's old arm); on everywhere else
    Side A, B;
    A.cfg = &cfg.a;
    B.cfg = &cfg.b;
    // DPE (DuelConfig::dpe, measurement only): each side reads a mutable copy of its config, so the continuation's
    // levers can replace the arm's at the divergent half-turn's end (DpeLevers). Without DPE the sides read cfg.
    const DpeCtl* const dpe_ctl = cfg.dpe;
    std::optional<SideConfig> a_live, b_live;
    if (dpe_ctl != nullptr)
    {
        a_live.emplace(cfg.a);
        b_live.emplace(cfg.b);
        A.cfg = &*a_live;
        B.cfg = &*b_live;
    }
    A.idx = 0;
    B.idx = 1;
    // THE DUEL REPLAY (log only; ReplayRec): recorded whenever the per-side traces are written.
    std::unique_ptr<ReplayRec> rec;
    if (!cfg.trace_dir.empty()) { rec = std::make_unique<ReplayRec>(); }
    struct RecScope
    {
        ReplayRec* prev;
        explicit RecScope(ReplayRec* r) : prev(t_rec) { t_rec = r; }
        ~RecScope() { t_rec = prev; }
    } rec_scope(rec.get());
    const int gi = cfg.game_index;
    auto setup = [&](Side& x, int force_play)
    {
        x.thread.Run([&]
        {
            const SideConfig& c = *x.cfg;
            InstallThreadSettings(c, /*own_side=*/true);
            const int sgi = c.game_index >= 0 ? c.game_index : gi;
            // The GOLDFISH setup, exactly as the side's solo game (and its control-mode cell) has it: the mulligan
            // below then plays its bottoming playouts against the same passive opponent, so each side keeps the same
            // hand and library order as in its cached game (the spec's pairing contract, 2.6). The duel state is
            // prepared only after the mulligan.
            x.st = GoldFishRunner::SetupGame(*c.deck, c.seed, sgi);
            x.universe.clear();
            for (const Card& h : x.st.players[0].hand) { x.universe.push_back(h.m_number); }
            for (const Card& h : x.st.players[0].library) { x.universe.push_back(h.m_number); }
            for (const Card& h : x.st.players[0].sideboard) { x.universe.push_back(h.m_number); }
            GoldFishRunner::PopulateOpponentSpawns(x.st, sgi);
            if (force_play >= 0) { x.st.on_the_play = force_play != 0; }
            if (c.provider != nullptr) { x.st.m_provider = c.provider; }   // WP11: the duel provider, before the mulligan
            x.ai.emplace(*c.profile, c.depth, c.budget_ms);
            x.ai->SetSearchPostCombat(c.second_main);
            // SideConfig::fm_count (the keep counterfactual, 6.2). Set on the side's own engine too, for the route that
            // mulligans on the side thread (no shared key); a shared mulligan replaces this engine with its own (begin(), below).
            if (c.fm_count >= 0 && c.human == nullptr) { x.ai->SetForcedMulligan(c.fm_count, c.fm_bottom); }
            if (c.human != nullptr)   // stage 1c: before the mulligan
            {
                c.human->InstallOnThread(*x.ai, x.st);
                InstallHumanAttack(c.human, &x.st);   // sweep 2: the human declares its own attacks
            }
            x.engine.emplace(*x.ai);
            x.tricks = TricksOf(c.deck->mainboard);
            x.burn = BurnPerCard(c.deck->mainboard);
            // s9fix-rules item 1: a copier / stealer of the other deck's library readers reads its library too.
            x.reads_lib = ReadsOpponentLibrary(c.deck->mainboard, ((&x == &A) ? *B.cfg : *A.cfg).deck->mainboard);
            for (const Card& mc : c.deck->mainboard)   // WP20: the deck's gift cards (EndOfTurnGifts, t_orchard_tap)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(mc);
                if (d == nullptr) { continue; }
                x.gift_orchard = x.gift_orchard || d->params.taps_spawn_opp_token;
                x.gift_cu = x.gift_cu || d->params.cumulative_upkeep_opp_token;
            }
            if (!cfg.trace_dir.empty()) { x.log = GameLogger(/*digest_only=*/false); }
            x.log.StartGame(std::string(), sgi, std::string(cfg.job) + ":" + c.name, c.seed, {});
            x.engine->SetLogger(&x.log);
            gamework::Begin(cfg.abandon_units);
        });
    };
    setup(A, -1);
    res.a_on_play = A.st.on_the_play;
    res.parity_forced = (cfg.a.seed % 2) == (cfg.b.seed % 2);
    setup(B, res.a_on_play ? 0 : 1);

    auto begin = [&](Side& x, int force_play)
    {
        const SideConfig& c = *x.cfg;
        const TrickList& other_tricks = (&x == &A) ? B.tricks : A.tricks;
        std::shared_ptr<const MullEntry> e;
        long long computed_cpu = 0;
        if (c.human != nullptr) {}   // a human side mulligans on its own thread, through its own choosers
        else if (!c.share_key.empty() && !cfg.trace_dir.empty())
        {
            // TRACED: the mulligan is computed on a helper thread exactly as an untraced duel's (with a full logger,
            // never cached), so a traced replay plays the SAME game as the batch run it replays. It used to run on the
            // side's own thread (the first slice's route), which left that thread in a different state from the batch
            // route's (warm per-game caches from the bottoming playouts, the mulligan's own GameEngine): 1 of 24 exp5
            // develop replays (RD antilife e008) played a different game under --game-trace-dir (eleventh duel agent,
            // 2026-12-05; the batch route itself reproduced the exp5 digest alone, after its R0 twin, and with log on).
            const std::string tid = std::string(cfg.job) + ":" + c.name;
            e = ComputeMulligan(c, gi, force_play, cfg.max_turns, cfg.abandon_units, &tid);
            computed_cpu = e->cpu_us;
            x.mull = 1;
        }
        else if (!c.share_key.empty())
        {
            const std::string key = c.share_key + "|play=" + std::to_string(force_play);
            {
                std::lock_guard<std::mutex> lk(g_mull_mx);
                auto it = g_mull_cache.find(key);
                if (it != g_mull_cache.end()) { e = it->second; x.mull = 2; }
            }
            if (!e)
            {
                e = ComputeMulligan(c, gi, force_play, cfg.max_turns, cfg.abandon_units);
                computed_cpu = e->cpu_us;
                x.mull = 1;
                std::lock_guard<std::mutex> lk(g_mull_mx);
                g_mull_cache.emplace(key, e);   // a concurrent identical entry may already be there: keep it
            }
        }
        x.thread.Run([&]
        {
            if (e)
            {
                // The side thread ran the goldfish setup (setup() above) but not the mulligan: take the shared result.
                x.engine.reset();
                x.st = e->st;
                x.ai.emplace(*e->ai);
                InstallSearchedPlay(*x.ai);   // a copy sets no flag: this side's thread plays with its own engine's
                AttachProfile(x.st, *c.profile);
                if (c.provider != nullptr) { x.st.m_provider = c.provider; }   // WP11: this duel's instance (same key)
                x.engine.emplace(*x.ai);
                x.log = e->log;
                x.engine->SetLogger(&x.log);
                gamework::t_used = e->used;
                gamework::t_abandoned = e->abandoned;
                gamework::t_cause = e->cause;
                TurnSolver::ClearPerGameCaches();   // the duel starts from cold per-game caches, hit or miss
            }
            else
            {
                x.engine->BeginDuelGame(x.st, cfg.max_turns);   // the mulligan, on the goldfish state
                if (c.fm_count >= 0 && c.human == nullptr) { x.ai->ClearForcedMulligan(); }   // the mulligan's only
            }
            for (const Card& h : x.st.players[0].hand) { x.hand += (x.hand.empty() ? "" : ",") + std::to_string(h.m_number); }
            // nckeep (duel-nc.md 7.9; duelhook::t_track_keep only): the kept hand and the public facts of the keep.
            StampKeptHand(x.st.players[0], x.ai->LastMulliganCount(), x.st.on_the_play);
            x.engine->SetDuelRealSide(true);   // WP9 (G5): the notional opponent's end step is the driver's from here on
            // TURN BUDGET (SideConfig::turn_budget_ms): the in-duel search budget, set after the mulligan.
            if (c.turn_budget_ms >= 0) { x.ai->SetSearchSettings(c.depth, c.turn_budget_ms); }
            PrepareDuelState(x.st);
            if (!c.start_perms.empty()) { AddStartPermanents(x.st, c.start_perms); }   // the Telepathy test fixture
            ArmCrossSide(x.st, ((&x == &A) ? *B.cfg : *A.cfg).deck->mainboard);   // E3: the other side's punishers
            x.start_life = x.st.players[0].life;
            if (c.race)
            {
                // After the mulligan (its bottoming playouts are goldfish games): from here on, this thread's
                // lookahead lets the projected opponent attack.
                t_lookahead = LookaheadCfg{};
                t_lookahead.unlimited = c.PlayBudgetMs() == 0;
                t_lookahead.blocks = c.blocks;
                // Keep the permanent-value experiment on the actual defender declaration.
                // Main-phase combat forecasts otherwise alter unrelated cast ordering.
                t_lookahead.prune = c.block_prune ? BlockPrune{ &other_tricks, &x.tricks }
                                                  : BlockPrune{};
                t_lookahead.respond = c.respond;
                duelhook::t_opp_combat = &LookaheadOpponentCombat;
            }
            // After the mulligan (its bottoming playouts are goldfish games): the duel's own switches.
            duelhook::t_land_life = c.land_life;
            duelhook::t_orchard_tap = c.gifts && x.gift_orchard;   // WP20: Forbidden Orchard as printed
            duelhook::t_gift_pin = duelhook::GiftPin{};
            duelhook::t_fetch_mode = c.fetch_mode;
            duelhook::t_ee_tutor = c.ee_tutor;
            duelhook::t_ee_cast_draft = c.ee_cast_draft;
            duelhook::t_vexing_defender = c.vexing_defender;
            x.setup_cpu_us = ThisThreadCpuUs() - x.thread.cpu_base + computed_cpu;
            x.mull_cpu_us = computed_cpu;
        });
    };
    begin(A, -1);
    begin(B, res.a_on_play ? 0 : 1);
    if (cfg.a.human != nullptr) { cfg.a.human->Bind(&A.st, &B.st); }
    if (cfg.b.human != nullptr) { cfg.b.human->Bind(&B.st, &A.st); }

    Side& first  = res.a_on_play ? A : B;
    Side& second = res.a_on_play ? B : A;
    if (rec)
    {
        rec->st[0] = &A.st;
        rec->st[1] = &B.st;
        rec->log[0] = &A.log;
        rec->log[1] = &B.log;
        for (Side* xp : { &A, &B })
        {
            xp->thread.Run([&]
            {
                if (AgreeOn())
                {
                    xp->agree_obs.rec = rec.get();
                    xp->agree_obs.acts = &xp->acts;
                    xp->log.SetObserver(&AgreeObserve, &xp->agree_obs);
                }
                else { xp->log.SetObserver(&ReplayRec::OnLog, rec.get()); }
                xp->log.SetReplayDetail(true);   // the replay's extra records (GameLogger; log only, never folded)
                t_rec = rec.get();
                roottrace::t_sink = &rec->search[xp->idx];   // own-turn search candidates (log only)
                roottrace::t_fd_sink = &rec->fdsearch[xp->idx];   // ...and full-line ([fd]) decisions (log only)
            });
        }
        for (Side* xp : { &first, &second }) { rec->Mulligan(xp->idx, xp->log); }
    }
    auto name = [&](const Side& x) { return x.cfg->name.c_str(); };
    auto finish = [&](Side& x)
    {
        x.thread.Run([&]
        {
            x.units = gamework::Used();
            x.abandoned = x.abandoned || gamework::Abandoned();
            gamework::End();
            x.engine->SetLogger(nullptr);
            x.log.SetObserver(nullptr, nullptr);   // the replay recorder (log only)
            t_rec = nullptr;
            roottrace::t_sink = nullptr;
            roottrace::t_fd_sink = nullptr;
            x.la_calls = t_lookahead.calls;
            x.la_cands = t_lookahead.cands;
            x.la_pruned = t_lookahead.pruned;
            x.la_wave = t_lookahead.wave_used;
            x.dev_added = t_lookahead.dev_added;
            x.dev_alt_used = t_lookahead.dev_alt_used;
            duelhook::t_opp_combat = nullptr;
            duelhook::t_land_life = false;
            duelhook::t_fetch_mode = 0;
            duelhook::t_ee_tutor = 0;
            duelhook::t_ee_cast_draft = false;
            duelhook::t_vexing_defender = false;
            duelhook::t_orchard_tap = false;
            duelhook::t_gift_pin = duelhook::GiftPin{};
            t_lookahead = LookaheadCfg{};
            x.cpu_us = ThisThreadCpuUs() - x.thread.cpu_base + x.mull_cpu_us + x.dev_cpu_us + x.pitch_cpu_us
                     + x.xc_cpu_us + x.gd_cpu_us + x.fov_cpu_us
                     + x.sw_cpu_us;   // this duel’s share of the pooled side thread
        });
    };
    // WP7: the replies bounce between the two real states, each applied on its owner's thread, until nothing more
    // crosses (a drain is a plain loss, so this ends after one bounce in every current deck; the cap only guards a
    // future loop). WP7b: a reply follows ANY batch whose replay touched X's life, not only one carrying life events
    // (Scourge of Valkas's enter ping on a Wave return, e116). X = the side whose batch Y replayed (WP9: shared with the
    // end-step syncs).
    auto bounce = [&](Side& X, Side& Y, std::vector<Msg>& reply, std::vector<std::string>& bounced) -> bool
    {
        bool hopped = false;
        for (int hop = 0; hop < 4 && !reply.empty(); ++hop)
        {
            hopped = true;
            Side& to = (hop % 2 == 0) ? X : Y;
            const Side& from = (hop % 2 == 0) ? Y : X;
            const int from_life = from.st.players[0].life;   // WP7b: the replier's real life (its threads are idle)
            std::vector<Msg> in;
            in.swap(reply);
            Loop(in);
            to.thread.Run([&]
            {
                std::vector<std::string> lines;
                const bool to_changed = Apply(to.st, in, cfg.log ? &lines : nullptr, &reply, from_life);
                for (const Msg& m : in) { if (m.kind == MsgKind::Life && m.amount < 0) { to.dmg_in -= m.amount; } }
                if (to_changed || !OnlyLifeEvents(in)) { to.msgs_since_turn = true; }
                for (const std::string& l : lines) { bounced.push_back(std::string("reply to ") + name(to) + ": " + l); }
            });
            res.msgs += static_cast<int>(in.size());
        }
        return hopped;
    };
    // WP9 THE END-STEP SYNC (G5; R2-11, R2-12): S acts in an end step (its own, or the other side's) on its state brought
    // up to date first -- O's public board projected in, so what O's state did with the last batch is there (a dies /
    // leave trigger's tokens) -- and what `body` did crosses to O at once, with the replies, as any batch does. Run only
    // around a sweep window (SweepEngineOut): every other side keeps the one projection per turn. s_lost / o_lost: a side
    // lost in the crossing.
    auto end_step_sync = [&](Side& S, Side& O, int rnd, const std::function<void()>& body, bool& s_lost, bool& o_lost)
    {
        PublicView pv2;
        // No `searched` bit: the next turn's view sends it. No library from O either: a READER (S.reads_lib) keeps the
        // library it already projects (CarryProjectedLibrary, below), so its own end-of-turn opponent draw does not deck
        // an emptied projection (the scorer's E8 defect, in the real state).
        O.thread.Run([&] { pv2 = Snapshot(O.st); FillZoneView(O.st, pv2); });   // W3-LDF: zones as at the turn view
        pv2.life = ViewLife(O);
        Loop(pv2);
        std::vector<Msg> m2;
        std::vector<std::string> notes2;
        std::vector<BfKey> s_before, s_after, o_before, o_after;   // the replay's board diffs (log only, rec set)
        S.thread.Run([&]
        {
            if (S.reads_lib) { CarryProjectedLibrary(S.st, pv2); }   // E8: a reader keeps its projected library
            const Given g2 = Project(S.st, pv2);
            if (rec) { s_before = BfKeys(S.st); }
            DuelLifeScope life_rec(S.st);
            body();
            if (rec) { s_after = BfKeys(S.st); }
            m2 = Diff(S.st, g2, S.cfg->channel, &notes2);
        });
        Loop(m2);
        ++S.sw_syncs;
        // WP-B 7 (review set 1): THE SWEEP WINDOW AS A REPLAY STEP of S -- its decision line (SweepWindow's Trace, the
        // step's "why") and what it did on S's board: the opponent creatures it exiled or returned and S's own blinks.
        // Recorded on the calling thread with both side threads idle (ReplayRec's contract); log only.
        if (rec)
        {
            // What crosses (m2, the Diff): a Wave cycle that re-exiles an already-exiled creature leaves S's board as it
            // was, so the board diff alone would read "no change" for a sweep that did act.
            std::string crossed;
            for (const Msg& m : m2)
            {
                if (m.kind == MsgKind::Life) { continue; }
                crossed += (crossed.empty() ? "" : ", ") + std::string(MsgKindName(m.kind))
                         + (m.name.empty() ? std::string() : " " + m.name);
            }
            const std::string bd = BfDiffText(s_before, s_after);
            std::string t = "end step sweep window: ";
            if (crossed.empty() && bd == "no change") { t += "nothing done"; }
            else
            {
                t += bd == "no change" ? std::string() : bd;
                if (!crossed.empty()) { t += (bd == "no change" ? "" : "; ") + std::string("crosses: ") + crossed; }
            }
            rec->Step(S.idx, "END_STEP_ACTION", nullptr, t);
        }
        std::vector<Msg> reply;
        std::vector<std::string> applied, bounced;
        const int s_life = S.st.players[0].life;
        O.thread.Run([&]
        {
            if (rec) { o_before = BfKeys(O.st); }
            const bool ch = Apply(O.st, m2, (cfg.log || rec) ? &applied : nullptr, &reply, s_life);
            for (const Msg& m : m2) { if (m.kind == MsgKind::Life && m.amount < 0) { O.dmg_in -= m.amount; } }
            if (!m2.empty() && (ch || !OnlyLifeEvents(m2))) { O.msgs_since_turn = true; }
            o_lost = Lost(O);
        });
        res.msgs += static_cast<int>(m2.size());
        const bool hopped = bounce(S, O, reply, bounced);
        s_lost = (hopped || HasLifeEvents(m2)) && Lost(S);
        o_lost = o_lost || ((hopped || HasLifeEvents(m2)) && Lost(O));
        // WP-B 7: THE OTHER SIDE'S CONSEQUENCES as O's SYNC step -- the messages applied in O's real state, the replies,
        // and O's own board change (a creature the Wave returned re-entering, what its enter trigger made).
        if (rec && (!m2.empty() || hopped))
        {
            O.thread.Run([&] { o_after = BfKeys(O.st); });
            std::string t;
            for (const std::vector<std::string>* v : { &applied, &bounced })
            { for (const std::string& m : *v) { t += (t.empty() ? "" : "; ") + m; } }
            const std::string d = BfDiffText(o_before, o_after);
            if (d != "no change") { t += (t.empty() ? "" : "; ") + std::string("board: ") + d; }
            rec->phase[O.idx] = "SYNC";
            rec->Step(O.idx, "SYNC", nullptr,
                      t.empty() ? std::to_string(m2.size()) + " end-step message(s) from " + name(S) + " applied" : t);
        }
        if (cfg.log)
        {
            for (const std::string& m : applied)
            { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s (end step) %s\n", cfg.job, gi, rnd, name(S), m.c_str()); }
            for (const std::string& m : bounced)
            { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s (end step) %s\n", cfg.job, gi, rnd, name(S), m.c_str()); }
            for (const std::string& n : notes2)
            { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s (end step) %s\n", cfg.job, gi, rnd, name(S), n.c_str()); }
        }
    };
    auto sweep_out = [&](Side& S) { bool out = false; S.thread.Run([&] { out = SweepEngineOut(S.st); }); return out; };
    int round = 0;
    bool over = false;
    // DIAGNOSTIC MTG_DUEL_STOP_AFTER_ROUND=N (default 0 = off; measurement only, never a play setting): end the duel after
    // round N, unfinished. The search horizon (cfg.max_turns) is untouched, so every decision made up to round N is the
    // same decision the full game makes -- a cheap way to replay the opening turns of many deals (the EE T1-pass check).
    static const int s_stop_after_round_env = EnvInt("MTG_DUEL_STOP_AFTER_ROUND", 0);
    const int s_stop_after_round = cfg.stop_after_round > 0 ? cfg.stop_after_round : s_stop_after_round_env;   // per job first
    // DPE (DpeCtl): the half-turn counter and the hook run at the start of each half-turn, with both side threads idle.
    // Returns true to stop the duel there (the other arm reached the same position).
    int dpe_ht = 0;
    auto dpe_digest = [&] { return dpe::PositionDigest(A.st, B.st, A.log.Digest(), B.log.Digest()); };
    auto dpe_search = [&](Side& x, int depth, int budget_ms)
    {
        x.thread.Run([&]
        {
            x.ai->SetSearchSettings(depth, budget_ms);
            if (x.cfg->race) { t_lookahead.unlimited = budget_ms == 0; }
        });
    };
    auto dpe_step = [&](int ht, int rnd, Side& X) -> bool
    {
        const DpeCtl& c = *dpe_ctl;
        const std::string d = dpe_digest();
        if (c.trace)
        {
            std::fprintf(stderr, "[dpe-ht] job=%s gi=%d ht=%d round=%d mover=%s pos=%s\n", cfg.job, gi, ht, rnd, name(X),
                         d.c_str());
        }
        Side& dec = c.decider == 0 ? A : B;
        Side& oth = c.decider == 0 ? B : A;
        const bool search_override = c.dec_depth >= 0 || c.dec_budget_ms >= 0;
        if (ht == c.half)
        {
            res.dpe_reached = true;
            res.dpe_round = rnd;
            res.dpe_mover = (&X == &A) ? 1 : 2;
            res.dpe_pre = d;
            if (c.redraw != 0)
            {
                dec.thread.Run([&] { dpe::RedrawDecider(dec.st, dpe::RedrawSeed(c.redraw, 0), c.keep_top); });
                const std::uint64_t mo = c.redraw_other != 0 ? c.redraw_other : c.redraw;
                oth.thread.Run([&] { dpe::RedrawOther(oth.st, dpe::RedrawSeed(mo, 1)); });
            }
            res.dpe_drawn = dpe_digest();
            if (search_override)
            {
                dpe_search(dec, c.dec_depth >= 0 ? c.dec_depth : dec.cfg->depth,
                           c.dec_budget_ms >= 0 ? c.dec_budget_ms : dec.cfg->PlayBudgetMs());
            }
        }
        else if (ht == c.half + 1)
        {
            res.dpe_after = d;
            if (!c.stop_digest.empty() && d == c.stop_digest) { res.dpe_stopped = true; return true; }
            if (search_override) { dpe_search(dec, dec.cfg->depth, dec.cfg->PlayBudgetMs()); }
            if (c.cont != nullptr)
            {
                DpeLevers(A, *a_live, c.cont->a, B.tricks);
                DpeLevers(B, *b_live, c.cont->b, A.tricks);
            }
        }
        return false;
    };
    for (round = 1; round <= cfg.max_turns && !over && (s_stop_after_round <= 0 || round <= s_stop_after_round); ++round)
    {
        // EXTRA TURNS (E11, duel-deferral-audit.md; CR 500.7): a side whose state holds an extra turn of its own after
        // its turn (Emrakul, the Aeons Torn's cast trigger) takes it at once, before the other side's turn: its half-turn
        // is queued again in this round, with the channel in between as after any turn. The round is not advanced
        // (USER 2026-10-26: "extra turns do not count toward the turn count"), as in the side's own goldfish game.
        std::vector<Side*> order{ &first, &second };
        for (std::size_t oi = 0; oi < order.size(); ++oi)
        {
            Side* const xp = order[oi];
            const bool extra_turn = oi > 0 && order[oi - 1] == xp;   // the other side took no turn before this one
            Side& X = *xp;
            Side& Y = (xp == &A) ? B : A;
            // FCOST O1: both sides' CPU at the half-turn's start (log only), for [duel-turn]'s cpu_ms / dev_ms / opp_cpu_ms.
            const long long cpu0_x = cfg.log ? SideCpuSoFarUs(X) : 0, cpu0_y = cfg.log ? SideCpuSoFarUs(Y) : 0;
            const long long dev0_x = X.dev_cpu_us;
            if (dpe_ctl != nullptr && dpe_step(dpe_ht++, round, X))
            {
                over = true;
                res.round = round;
                break;
            }
            // WP9 (G5): THE END OF Y'S TURN in X's state -- the notional opponent's end step X's last turn deferred
            // (GameEngine::RunDeferredOpponentEndStep), now after Y's REAL turn. With X's Wave + Opalescence out it runs
            // here, inside an end-step sync, with the searched sweep window, so its exiles reach Y before Y's next
            // forecast; otherwise it runs below, after X's projection of Y (Soulstoke puts, morph flips: X's own state).
            int deferred_ends = 0;
            X.thread.Run([&] { deferred_ends = X.engine->TakeDeferredOpponentEndSteps(); });
            if (deferred_ends > 0 && sweep_out(X))
            {
                bool sx = false, sy = false;
                end_step_sync(X, Y, round, [&]
                {
                    for (; deferred_ends > 0; --deferred_ends)
                    { X.engine->RunDeferredOpponentEndStep(X.st, SweepWindow(X, /*own_end=*/false, round, cfg, gi, nullptr)); }
                }, sx, sy);
                if (sx || sy)
                {
                    over = true;
                    res.round = round;
                    if (sx && sy) { res.draw = true; }
                    else { res.winner = ((&X == &A) == sy) ? 1 : 2; }
                    break;
                }
            }
            // Q9 (a): X's own instant-speed actions in its coming turn (a lord Vial put after blockers), read on X's state.
            unsigned x_own_windows = 0;
            // A human X is offered only its fade-exile answer to blocks there (ActiveAfterBlockersPut); W3-OFF's
            // OffTurnActiveWindows stays AI-only (as on W3), PREMERGE-INT.
            X.thread.Run([&]
            {
                x_own_windows = opresp::ActiveWindows(X.st)
                              | (X.cfg->human == nullptr ? opresp::OffTurnActiveWindows(X.st) : 0u)    // W3-OFF
                              | opresp::ReaperActiveWindows(X.st);   // Gorgons: Reaper's deathtouch (human included)
            });
            // Y's public state into X's view.
            PublicView pv;
            std::vector<Card> y_real_hand;   // W3-LDF: Y's real hand for X's executor (RealHandScope), as YBrief::real_hand
            bool y_real_hand_on = false;
            Y.resp.Reset();
            Y.resp.x_search_base = LibrarySearchMark(X.st);   // STAGE-2 MILL M-C2 + XDECK-2 (X's thread is idle here; the split: Brief)
            Y.thread.Run([&]
            {
                pv = Snapshot(Y.st);
                FillZoneView(Y.st, pv);   // W3-LDF (no-op unless X's list reads Y's zones)
                y_real_hand.clear();
                y_real_hand_on = (Y.st.duel_send_zones & kZoneHand) != 0;   // W3-LDF (as the split's ZoneRealHand)
                if (y_real_hand_on)
                {
                    for (Card c : Y.st.players[0].hand) { c.m_number = kProjBase + c.m_number; y_real_hand.push_back(std::move(c)); }
                }
                // WP8 (R2-16): Y searched its library since X last looked (its own turn, an end-of-turn fetch crack, a
                // White Orchid search): X's coming turn counts it as "an opponent searched this turn". search_count
                // counts the post-search shuffles (ShuffleAfterSearch), one per library search.
                // STAGE-2 MILL M-C2: with the end-step Archive Trap on (MTG_DUEL_EOT_ARCHIVE_TRAP, DEFAULT ON) a search
                // is answered in the turn it happened, so the next-turn fold is retired (it made the trap free a turn late,
                // against CR: "searched their library THIS turn").
                // XDECK-2: the mark is Y's real library SEARCHES (GameState::lib_searches), not every shuffle.
                pv.searched = !opresp::EotArchiveTrapOn() && LibrarySearchMark(Y.st) != Y.search_seen;
                Y.search_seen = LibrarySearchMark(Y.st);
                if (X.reads_lib)
                {
                    pv.has_library = true;
                    pv.library = HiddenLibrary(Y.st, (Y.cfg->seed * 0xD1B54A32D192ED03ull) ^ (static_cast<std::uint64_t>(round) << 24)
                                                     ^ static_cast<std::uint64_t>(oi) ^ 0x4C49425241525900ull);
                }
                if (Y.cfg->respond) { ReadResources(Y.st, Y.resp); }
                // WP10a: the generalised windows Y names for X's coming turn (its duel provider's menu interface; 0 =
                // none, the default of every deck: no window opens and nothing below is copied for them).
                Y.resp.y_menu = dynamic_cast<const duelresp::Responder*>(Y.cfg->provider);
                Y.resp.x_menu = dynamic_cast<const duelresp::Responder*>(X.cfg->provider);
                Y.resp.x_reads_lib = X.reads_lib && scorer_lib;   // the scorer's views carry a library as the real ones do (E8)
                Y.resp.y_reads_lib = Y.reads_lib && scorer_lib;
                Y.resp.x_life_counts = !X.cfg->life_taken_only;   // GameOverCheck reads each side's loss as Lost() does
                Y.resp.y_life_counts = !Y.cfg->life_taken_only;
                Y.resp.x_view_life = ViewLife(X);   // WP10c: a one-way-life X's loss in a window (GameOverCheck)
                Y.resp.y_window_life_paid = 0;      // s8fix-burn2 item 3b: this turn's self-paid life (GenericWindow)
                // DIAGNOSTIC (MTG_DUEL_WINDOW_PROBE=1, identity checks only): every window opens for every duel
                // provider, so the open-window path runs with whatever menus the decks have; with the WP10a menus (all
                // empty) a duel must stay byte-identical.
                static const bool s_window_probe = EnvOn("MTG_DUEL_WINDOW_PROBE");
                Y.resp.win_mask = Y.resp.y_menu == nullptr ? 0u
                                : (s_window_probe ? duelhook::kProviderWindowMask
                                                  : Y.resp.y_menu->DuelResponseWindows(Y.st));
                // The Chain Lightning copy (the driver's ChainCopy window): X's list holds one and Y can pay {R}{R}.
                Y.resp.win_mask |= opresp::ChainCopyWindows(Y.st, X.cfg->deck->mainboard);
                // W3-TRIG: the trigger points Y may answer (OpponentResponses.h TriggerWindowKinds; 0 on the base).
                Y.resp.trig_mask = Y.resp.y_menu == nullptr ? 0u : opresp::TriggerWindowKinds(Y.st);
                Y.resp.x_win_mask = x_own_windows;
                Y.resp.owner = &Y.st;
                if ((Y.cfg->respond && !Y.resp.fov.empty()) || Y.resp.win_mask != 0 || Y.resp.x_win_mask != 0
                    || ModalListHasOppChoice(X.cfg->deck->mainboard))   // W3-MODAL (R8): Y separates X's Fact or Fiction
                {
                    // The window scorer's copies of Y (FovForecast): made here, on Y's thread; the engine copy is
                    // released on Y's thread after X's turn.
                    Y.resp.y_st = std::make_shared<const GameState>(Y.st);
                    Y.resp.y_ai = std::make_shared<const AIEngine>(*Y.ai);
                }
                DevilDefenderReasons(Y.st, Y.devil_removal, Y.devil_soon);
            });
            // THE END OF Y'S TURN in X's state (X's held fetches crack now, into tapped lands: the timing model).
            if (X.cfg->land_life && round > 1 && !extra_turn) { EndOfTurnFetchCracks(X, round, cfg, gi, &Y); }
            // DEVELOPMENT FORECAST of Y for X's lookahead (before pv's life is replaced: the forecast reads Y's state).
            std::optional<Forecast> fc;
            std::vector<Forecast> fck;   // K JOINT SAMPLES: forecasts 1..K-1 (fc is sample 0)
            std::function<void()> dev_log;   // S8FIX LAZYFC: the deferred [duel-dev] line (printed before [duel-turn])
            if (X.cfg->race && X.cfg->develop)
            {
                const std::uint64_t fseed = (Y.cfg->seed * 0x9E3779B97F4A7C15ull) ^ (static_cast<std::uint64_t>(round) << 32)
                                          ^ (&X == &A ? 0x51ull : 0xA7ull);
                long long fcpu = 0;
                PublicView xv;
                X.thread.Run([&] { xv = Snapshot(X.st); ForecastViewLibrary(xv, X.st, Y.reads_lib, fseed); });
                xv.life = ViewLife(X);
                wire::json exp;
                // X's Telepathy may be absent from Y's stale projected board before X's first turn.
                // Request the hand X can already see, as the peer and split forecast routes do.
                Y.thread.Run([&] { exp = ExportJsonOf(Y, ViewRevealsHand(xv)); });
                const int nk = (X.cfg->nc && X.cfg->human == nullptr) ? std::max(1, X.cfg->nc_k) : 1;
                // nck::ForecastCount: nk, or the adaptive vote's ceiling under MTG_NCK_ADAPT_K (vote-adaptive; forecast k
                // depends on k alone and an unread one is never played, so worlds 0..nk-1 and play are unchanged).
                ScratchForecast(fc, exp, *Y.cfg, X, pv, xv, X.st.turn_number + 1, X.cfg->develop_turns, fseed,
                                cfg, fcpu, &X.dev_cpu_us, nullptr, 0, &fck, nck::ForecastCount(nk));
                X.dev_n += nk;
                X.dev_cpu_us += fcpu;
                if (cfg.log)
                {
                    // FCOST O1: cpu_ms = the thread CPU of this round's main forecasts (all K samples; the
                    // counterfactuals read during the turn show in [duel-turn]'s dev_ms). S8FIX LAZYFC: with deferred
                    // forecasts the line waits for the turn's end (dev_log below), where it adds the deferred games' CPU.
                    const int life = xv.life;
                    const char* const by = name(X);
                    dev_log = [&cfg, gi, round, by, life, fcpu, &fc, &fck]
                    {
                        const FcReads rd = CountFcReads(fc, fck);
                        Trace("[duel-dev] job=%s gi=%d round=%d by=%s life=%d %s cpu_ms=%lld\n", cfg.job, gi, round, by,
                              life, DevForecastLog(*fc).c_str(), (fcpu + rd.lazy_us) / 1000);
                    };
                    if (!(fc->lazy && fc->lazy->deferred)) { dev_log(); dev_log = nullptr; }   // up front: printed now
                }
            }
            pv.life = ViewLife(Y);
            Loop(pv);
            Y.resp.block = &Y.block;
            Y.resp.real = &X.st;
            Y.resp.seed = Y.cfg->seed ^ (X.cfg->seed << 1) ^ static_cast<std::uint64_t>(gi);
            Y.resp.log = cfg.log;
            Y.resp.job = cfg.job;
            Y.resp.gi = gi;
            Y.resp.x_acts = (AgreeOn() && rec) ? &X.acts : nullptr;   // the agreement metric (log only; full loggers)
            Y.resp.x_cfg = X.cfg;
            Y.resp.y_cfg = Y.cfg;
            Y.resp.x_given = &X.given;
            Y.resp.round = round;
            Y.resp.max_turns = cfg.max_turns;
            Y.resp.abandon_units = cfg.abandon_units;
            Y.resp.unlimited = Y.cfg->budget_ms == 0;
            // X's turn: its defender (Y) declares blocks through the hook, which runs on X's thread inside X's real
            // combat (the probe copies are X's states; the score is Y's race leaf on them).
            Y.block.unlimited = Y.cfg->PlayBudgetMs() == 0;
            Y.block.budget_ms = Y.cfg->PlayBudgetMs();
            Y.block.mode = Y.cfg->blocks;
            Y.block.human = Y.cfg->human;
            Y.block.log = cfg.log;
            Y.block.job = cfg.job;
            Y.block.gi = gi;
            Y.block.attacker = name(X);
            Y.block.prune = Y.cfg->block_prune ? BlockPrune{ &X.tricks, &Y.tricks, Y.cfg->provider }
                                                 : BlockPrune{ nullptr, nullptr, Y.cfg->provider };
            Y.block.prune.atk_burn = X.burn;   // set6 row D item 2 (read only under MTG_DUEL_LEAF_BURN)
            Y.block.prune.def_burn = Y.burn;
            // WP9b: Y's Opalescence loop at the end of X's turn (Y's state is idle while X's turn has not started).
            Y.thread.Run([&] { Y.block.prune.wave_loop_need = WaveLoopNeed(Y.st); });
            if (rec)
            {
                // Both boards from their own states: X's view of Y is projected only inside X's turn (Project).
                rec->round = round;
                rec->active = -1;
                rec->phase[X.idx] = "BEGIN";
                rec->Step(X.idx, "TURN", { { "turn", X.st.turn_number + 1 }, { "extra", extra_turn } },
                          std::string("round ") + std::to_string(round) + ": " + name(X)
                          + (extra_turn ? " takes an extra turn" : "'s turn"));
                rec->active = X.idx;
                rec->attack_open = false;
                rec->resp = &Y.resp;
                rec->resp_seen = 0;
            }
            std::vector<Msg> msgs;
            std::vector<std::string> notes;
            bool x_lost = false, x_won = false;
            X.thread.Run([&]
            {
                X.given = Project(X.st, pv);
                // Duel sweep 8: a human side's frames read the idle side through the live half (DuelHuman.h).
                for (HumanSide* h : { cfg.a.human, cfg.b.human }) { if (h != nullptr) { h->HalfLive(&X.st, &X.given); } }
                // TELEPATHY (duel-nc.md 7.8): while Y reveals X's hand, every card in it is seen (and stays known).
                if (X.cfg->nc) { MarkRevealedHand(X.st, 0); }
                DuelLifeScope life_rec(X.st);   // WP7: this turn's life events touching Y, for the Diff below
                // spd-prunefw: the prune census root of X's half-turn (MTG_DUEL_PRUNE_CENSUS; inert when off).
                duelprune::CensusRoot census_root(&X.st, cfg.job, gi, round, name(X));
                // The attacker's lookahead models the defender's blocks (RulePlan) only when the defender blocks at
                // all; with blocks off nothing blocks, in the lookahead and at the real combat (ctrl_block 0).
                X.st.ctrl_block = Y.cfg->blocks == Blocks::None
                                ? std::uint8_t{ 0 }
                                : static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
                // WP9: the deferred end-step half when no sweep window needed a sync (above): the ruled default throughout.
                for (; deferred_ends > 0; --deferred_ends) { X.engine->RunDeferredOpponentEndStep(X.st, true); }
                // WP20: the end of Y's turn, with Y's board as it stands now (Defense of the Heart counts it).
                if (X.cfg->gifts && (X.gift_orchard || X.gift_cu)) { EndOfTurnGifts(X, round, cfg, gi); }
                // Reality interrupts (plan 3.4): the other side acted since our line was committed (its board, its
                // life), so every queued plan is stale and this turn is searched afresh.
                const bool line_live = X.ai->CommittedLineSize() > 0;
                const bool same_view = !X.last_foreign_sig.empty() && ForeignSig(X.st) == X.last_foreign_sig;
                const bool skippable = line_live && same_view && !X.msgs_since_turn && !X.last_block_deviated;
                X.ai->DropCommittedLineForCtrlInject();
                Y.block.deviated = false;
                Y.block.has_preset = false;
                const long long u0 = gamework::Used(), c0 = ThisThreadCpuUs(), b0 = Y.block.cpu_us;
                ctrlblock::SetDuelBlockHook(&X.st, &BlockHook, &Y.block);
                // R2-7 / R2-8 (WP4): annihilator is the defender's searched edict, with its window first.
                AnnihCtx annih{ &X.st, &Y.st, &Y.block, Y.cfg->respond ? &Y.resp : nullptr };
                if (Y.cfg->blocks == Blocks::Searched)
                {
                    t_annih = &annih;
                    duelhook::t_annihilator = &AnnihilatorHook;
                }
                // W3-ZN: the defender's choices outside combat (Portal's edict, Relic's graveyard exile) are Y's in
                // every blocks mode (CR 701.17a: the defender chooses; no rule-mode stand-in exists for them).
                t_zn = &annih;
                duelhook::t_defender_pick = &DefenderPickHook;
                if (Y.cfg->respond)
                {
                    t_resp = &Y.resp;
                    duelhook::t_combat_response = &CombatResponse;
                    duelhook::t_cycle_response = &CycleResponse;
                    duelhook::t_end_step_response = &EndStepResponse;
                    // The Force of Vigor windows' scorer plays X forward with a copy of X's engine as of now (its
                    // committed line already dropped above), so X's own engine is never used off its turn's path.
                    if (!Y.resp.fov.empty()) { Y.resp.x_ai = std::make_shared<const AIEngine>(*X.ai); }
                }
                // S1: install the priority hook on the real duel turn even when no legacy window is named. New points
                // have empty menus; legacy windows, agreement probes and Telepathy marks still need their context.
                duelhook::t_priority = &GenericWindow;
                duelhook::t_real = &X.st;
                if (Y.resp.win_mask != 0 || Y.resp.x_win_mask != 0 || Y.resp.x_acts != nullptr
                    || (X.cfg->nc && HandRevealed(X.st, 0)))
                {
                    t_resp = &Y.resp;
                    if (!Y.resp.x_ai) { Y.resp.x_ai = std::make_shared<const AIEngine>(*X.ai); }
                }
                // W3-MODAL (R8): an opponent-choice resolution on X's REAL state is Y's decision (DuelModal.inc).
                ModalInstallSeparator(&Y.resp, &X.st, /*remote=*/false);
                if (ModalListHasOppChoice(X.cfg->deck->mainboard) && !Y.resp.x_ai)
                { Y.resp.x_ai = std::make_shared<const AIEngine>(*X.ai); }
                if (fc)
                {
                    // The forecast changes what the lookahead's opponent turns do without changing the state, so no
                    // per-game cache entry made under the previous turn's forecast may be read under this one.
                    TurnSolver::ClearPerGameCaches();
                    t_lookahead.forecast = &*fc;
                }
                // MTG_DUEL_FC_TRACE (DIAGNOSTIC): what X's lookahead read of the forecast during this real turn (its own
                // thread's counters; a sample searched on a scratch thread is not counted).
                static const bool s_fc_read_trace = EnvOn("MTG_DUEL_FC_TRACE");
                const LookaheadCfg la_fc0 = s_fc_read_trace ? t_lookahead : LookaheadCfg{};
                auto fetch_gy = [](const GameState& s)
                {
                    int n = 0;
                    for (const Card& c : s.players[0].graveyard)
                    {
                        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                        if (d != nullptr && d->card.IsLand() && !d->params.fetch_land_types.empty()) { ++n; }
                    }
                    return n;
                };
                const int fgy0 = fetch_gy(X.st);
                duelhook::t_devil = duelhook::DevilDefender{ &X.st, Y.devil_removal, Y.devil_soon,
                                                              &DevilKillChoice, Y.cfg->provider };
                if (Y.cfg->human != nullptr)
                {
                    t_human_devil = Y.cfg->human;
                    duelhook::t_devil.human_choice = &HumanDevilChoice;
                }
                // W3-CC: Y's own choice for an entrant it controls inside X's real turn (Confusion in the Ranks).
                duelhook::t_exchange_choice = duelhook::ExchangeChooser{ &X.st, &ExchangeChoice, Y.cfg->provider };
                if (Y.cfg->human != nullptr)
                {
                    t_human_exchange = Y.cfg->human;
                    duelhook::t_exchange_choice.choose = &HumanExchangeChoice;
                }
                // K JOINT SAMPLES (NcK.h): this side's K for its real turn, and the hook that installs joint sample k's
                // forecast (and clears the per-game caches filled under another forecast, as above).
                NcKSamples nck_ctx;
                nck_ctx.f.push_back(fc ? &*fc : nullptr);
                for (Forecast& f : fck) { nck_ctx.f.push_back(&f); }
                nck::t_k = (X.cfg->nc && X.cfg->human == nullptr) ? std::max(1, X.cfg->nc_k) : 1;
                nck::t_k_avail = static_cast<int>(nck_ctx.f.size());   // the worlds whose forecasts exist (vote-adaptive)
                nck::t_sample = &InstallNcKSample;
                nck::t_sample_ctx = &nck_ctx;
                nck::t_view_sample = &ResampleOpponentHidden;   // W3-LDF: no-op without a zone-view hand
                t_opp_real_hand = y_real_hand_on ? &y_real_hand : nullptr;   // W3-LDF (RealHandScope)
                // 8 RACK STAGE 2 A3-sync (OpponentDiscard.h OwnerSyncedDiscard; MTG_DUEL_OWNER_SYNC): Y's own discard policy,
                // so an owner-choice discard in X's real turn is Y's choice on Y's real hand. An engine Y only (a human Y
                // keeps the DiscardOwner route: its own prompt in its own process). Copied here, as y_real_hand is.
                oppdiscard::OwnerPolicy y_owner_policy;
                y_owner_policy.provider = Y.st.m_provider;
                y_owner_policy.pieces = Y.st.m_required_pieces;
                y_owner_policy.scores = Y.st.m_card_scores;
                y_owner_policy.protect = Y.st.m_discard_protect;
                oppdiscard::t_owner_policy = (y_real_hand_on && Y.cfg->human == nullptr) ? &y_owner_policy : nullptr;
                // duel-parworlds (DuelParWorlds.h; MTG_DUEL_PAR_WORLDS, DEFAULT 0 = sequential): the lane hooks and the
                // main forecasts' parallel prefetch, for this real turn only.
                if (parworlds::Mode()) { TurnSolver::SetPlanPoolPerThreadShare(parworlds::kPlanShare); }   // first set wins
                parworlds::t_hooks = (nck::t_k > 1 && parworlds::Threads() > 1) ? ParWorldsHooks() : nullptr;
                ParWorldsPrefetch pw_prefetch(nck_ctx.f, parworlds::t_hooks != nullptr ? nck::t_k : 1);
                // DUEL HIDDEN HAND H2 (logs/duel/duel-hiddenhand.md): joint sample 0's opponent hand is forecast 0's dealt hand.
                (void)AlignOpponentHandToForecast(X.st, fc ? &*fc : nullptr);
                // WP-S0 PRIORITY-POINT CENSUS (duel/DuelCensus.h; MTG_DUEL_CENSUS=1, default off). LOGGING ONLY: it
                // reads X's real state and Y's own (idle) state at each engine event of this turn and changes nothing.
                static const bool s_census = EnvOn("MTG_DUEL_CENSUS");
                duelcensus::Ctx census_ctx{ &X.st, &Y.st, &X.census_tally };
                if (s_census)
                {
                    X.census_tally.BeginTurn();
                    duelcensus::t_ctx = &census_ctx;
                    duelcensus::t_census = &duelcensus::OnEvent;
                }
                dueldef::t_ah_real = &X.st;   // print-only trace attribution (MTG_DUEL_AH_TRACE)
                X.engine->RunDuelTurn(X.st);
                dueldef::t_ah_real = nullptr;
                nck::t_k_avail = 0;
                if (s_census)
                {
                    duelcensus::t_census = nullptr;
                    duelcensus::t_ctx = nullptr;
                    X.census_tally.EndTurn();
                }
                t_opp_real_hand = nullptr;
                oppdiscard::t_owner_policy = nullptr;
                parworlds::t_hooks = nullptr;
                nck::t_view_sample = nullptr;
                nck::t_k = 1;
                nck::t_sample = nullptr;
                nck::t_sample_ctx = nullptr;
                if (X.cfg->nc) { MarkRevealedHand(X.st, 0); }   // TELEPATHY: what X drew this turn was seen
                // THE AGREEMENT METRIC (log only): each window's forecast of the rest of X's turn vs what X did.
                // Lines are "PHASE TYPE card". The rest of the turn ends at the next DRAW phase (an extra turn keeps the
                // turn number: Emrakul); the compared sequence is the CAST_SPELL / PLAY_LAND lines without the phase,
                // and predx / orcx / realx carry the full lines (draws included) for the report's classes.
                auto cut = [](const std::vector<std::string>& v)
                {
                    std::vector<std::string> o;
                    for (const std::string& e : v)
                    {
                        if (e.compare(0, 5, "DRAW ") == 0) { break; }
                        o.push_back(e);
                    }
                    return o;
                };
                auto dec = [](const std::vector<std::string>& v)
                {
                    std::vector<std::string> o;
                    for (const std::string& e : v)
                    {
                        const std::size_t sp = e.find(' ');
                        const std::string act = sp == std::string::npos ? e : e.substr(sp + 1);
                        if (act.compare(0, 5, "DRAW ") != 0) { o.push_back(act); }
                    }
                    return o;
                };
                auto join = [](const std::vector<std::string>& v)
                {
                    std::string o;
                    for (const std::string& e : v) { o += (o.empty() ? "" : " ; ") + e; }
                    return o;
                };
                auto agrees = [](const std::vector<std::string>& p, const std::vector<std::string>& q, bool first_only)
                {
                    if (!first_only) { return p == q ? 1 : 0; }
                    return ((p.empty() && q.empty()) || (!p.empty() && !q.empty() && p[0] == q[0])) ? 1 : 0;
                };
                for (const RespCtx::AgreeRec& a : Y.resp.agree)
                {
                    std::vector<std::string> realx;
                    for (std::size_t i = a.at; i < X.acts.size(); ++i)
                    { if (X.acts[i].first == a.turn) { realx.push_back(X.acts[i].second); } }
                    realx = cut(realx);
                    const std::vector<std::string> none;
                    const std::vector<std::string> predx = cut(a.pred ? *a.pred : none);
                    const std::vector<std::string> orcx = cut(a.orc ? *a.orc : none);
                    const std::vector<std::string> real = dec(realx), pred = dec(predx), orc = dec(orcx);
                    const bool have = a.pred != nullptr, have_o = a.orc != nullptr;
                    const int first = !have ? -1 : agrees(pred, real, true);
                    const int seq = !have ? -1 : agrees(pred, real, false);
                    const int oseq = !have_o ? -1 : agrees(orc, real, false);
                    const int mo = !(have && have_o) ? -1 : agrees(pred, orc, false);
                    std::fprintf(stderr, "[agree] job=%s gi=%d round=%d active=%s turn=%d window=%s chose=%s rev=%d hu=%d "
                                         "hm=%d kt=%d oseq=%d mo=%d first=%d seq=%d npred=%zu nreal=%zu pred=[%s] real=[%s] "
                                         "orc=[%s] predx=[%s] orcx=[%s] realx=[%s]\n",
                                 cfg.job, gi, round, name(X), a.turn, a.window.c_str(), a.chose.c_str(), a.rev, a.hu,
                                 a.hm, a.kt, oseq, mo, first, seq, pred.size(), real.size(), join(pred).c_str(),
                                 join(real).c_str(), join(orc).c_str(), join(predx).c_str(), join(orcx).c_str(),
                                 join(realx).c_str());
                }
                duelhook::t_devil = duelhook::DevilDefender{};
                t_human_devil = nullptr;
                duelhook::t_exchange_choice = duelhook::ExchangeChooser{};   // W3-CC
                t_human_exchange = nullptr;
                // A response ended the game (GameOverCheck, CR 704.5a): X's state is the one at that moment; whatever the
                // engine did while it unwound the rest of the turn never happened.
                if (Y.resp.turn_over && Y.resp.dead_state) { X.st = *Y.resp.dead_state; }
                duelhook::t_turn_over = false;
                {
                    std::string codes;
                    for (const Permanent& p : X.st.battlefield)
                    {
                        if (p.controller_index != 0 || !p.entered_this_turn || !p.card.IsLand()) { continue; }
                        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                        if (d == nullptr || !d->params.fetch_land_types.empty()) { continue; }
                        codes += IsBasicLandCard(*d) ? 'b' : (d->params.etb_pay_life_to_untap > 0 ? 's' : 'o');
                    }
                    if (fetch_gy(X.st) > fgy0) { codes += 'f'; }
                    if (!codes.empty())
                    { X.lands += (X.lands.empty() ? "" : ",") + std::to_string(X.st.turn_number) + ":" + codes; }
                }
                if (s_fc_read_trace && fc)
                {
                    const LookaheadCfg& la = t_lookahead;
                    std::fprintf(stderr, "[fc-read] job=%s gi=%d round=%d by=%s fc_turns=%zu hook_calls=%lld reads=%lld "
                                 "beyond=%lld extra=%lld burn=%lld alt_loss=%lld dev_added=%lld kills=%lld\n", cfg.job, gi,
                                 round, name(X), fc->Played() ? fc->Content().turns.size() : std::size_t{ 0 }, la.hook_calls - la_fc0.hook_calls,
                                 la.dev_reads - la_fc0.dev_reads, la.dev_beyond - la_fc0.dev_beyond,
                                 la.dev_extra - la_fc0.dev_extra, la.dev_burn - la_fc0.dev_burn,
                                 la.dev_alt_loss - la_fc0.dev_alt_loss, la.dev_added - la_fc0.dev_added,
                                 la.kills - la_fc0.kills);
                }
                t_lookahead.forecast = nullptr;
                t_resp = nullptr;
                ModalUninstallSeparator();   // W3-MODAL (R8)
                t_annih = nullptr;
                duelhook::t_annihilator = nullptr;
                t_zn = nullptr;                          // W3-ZN
                duelhook::t_defender_pick = nullptr;
                duelhook::t_combat_response = nullptr;
                duelhook::t_cycle_response = nullptr;
                duelhook::t_end_step_response = nullptr;
                duelhook::t_priority = nullptr;
                duelhook::t_real = nullptr;
                Y.resp.x_ai.reset();   // the copy is destroyed on X's thread, where it was made
                Y.block.has_preset = false;
                ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
                Side::Bucket& bk = line_live ? X.live : X.fresh;
                const long long du = gamework::Used() - u0, dc = ThisThreadCpuUs() - c0 - (Y.block.cpu_us - b0);
                ++bk.n; bk.units += du; bk.cpu_us += dc;
                if (skippable) { ++X.skippable.n; X.skippable.units += du; X.skippable.cpu_us += dc; }
                X.last_block_deviated = Y.block.deviated;
                X.msgs_since_turn = false;
                X.st.proven_no_win = false;   // a goldfish proof was made against a passive opponent
                X.abandoned = X.abandoned || gamework::Abandoned();
                // WP10c: what the responses put onto X's battlefield is tracked like any projection (RespCtx::added_perms);
                // the damage they dealt to a one-way-life X is booked as the channel's would be.
                X.given.perms.insert(X.given.perms.end(), Y.resp.added_perms.begin(), Y.resp.added_perms.end());
                if (X.cfg->life_taken_only) { X.dmg_in += Y.resp.x_window_dmg; }
                // s8fix-burn2 item 3b: the life Y paid itself in X's windows is already in Y's own state; X's view took
                // it at the window, so the baseline takes it too and the Diff's Life delta does not carry it back.
                X.given.life -= Y.resp.y_window_life_paid;
                Y.resp.y_window_life_paid = 0;
                for (HumanSide* h : { cfg.a.human, cfg.b.human }) { if (h != nullptr) { h->HalfLive(nullptr, nullptr); } }
                msgs = Diff(X.st, X.given, X.cfg->channel, &notes);
                X.last_foreign_sig = ForeignSig(X.st);
                x_lost = (X.cfg->life_taken_only ? X.st.player_lost_on_draw : SideLost(X.st)) || Y.resp.x_dead;
                // E8: a projected library running out is NOT the other side's loss: the projection is a determinised
                // copy, and the owner's REAL library (after Apply below) decides it -- for a fixed-count mill the two
                // agree exactly; for Tasha / Surgical only the real one is right.
                // WP7: with life EVENTS, Y's own replay decides Y's life (Elderscale's floor, Purity, a lifelink gain
                // doubled by Faithmender), so only the non-life part of X's view counts here; y_lost reads the rest.
                {
                    const bool proj_decked = X.st.opponent_decked;
                    const int proj_life = X.st.players[1].life;
                    X.st.opponent_decked = false;
                    if (HasLifeEvents(msgs)) { X.st.players[1].life = std::max(proj_life, 1); }
                    x_won = OpponentHasLost(X.st);
                    X.st.opponent_decked = proj_decked;
                    X.st.players[1].life = proj_life;
                }
            });
            if (rec)
            {
                rec->FlushResp();
                rec->phase[X.idx] = "END";
                rec->Step(X.idx, "END_TURN", nullptr,
                          std::string(name(X)) + " ends its turn: life " + std::to_string(X.st.players[0].life) + ", "
                          + name(Y) + " at " + std::to_string(X.st.players[1].life) + " in " + name(X) + "'s view");
                rec->active = -1;
                rec->resp = nullptr;
            }
            // X's effects on Y, applied in Y's state; Y's committed line is stale if anything changed.
            Loop(msgs);
            std::vector<std::string> applied;
            std::vector<Msg> reply;   // WP7: what Y's replay of X's messages did to X (Vito / Dina drains, a Return's ping)
            const int x_life = X.st.players[0].life;   // WP7b: X's real life, synced into Y's player 1 before the replay
            bool y_lost = false;
            Y.thread.Run([&]
            {
                // Y's committed line is dropped at the start of its turn, which comes next (the turn-start drop
                // also classifies the re-solve for the cost line, so it must see the line still queued).
                auto choose_pitch = [&](const GameState& s, const std::vector<int>& cands)
                {
                    if (Y.cfg->human != nullptr && !cands.empty())
                    {
                        // A human responder pitches the green card of its choice (no pass: the cast is committed). Normally
                        // asked at the cast (CastHumanFov's preset); this is the fallback when that card has left the hand.
                        HumanAsk a;
                        a.type = "duel_fov_pitch";
                        // The pitch's colour is the candidates' (every candidate shares it): Force of Vigor's green,
                        // Force of Will's blue (PitchOp).
                        bool blue = false;
                        for (const Card& h : s.players[0].hand)
                        {
                            if (h.m_number != cands.front()) { continue; }
                            const CardDefinition* hd = CardDatabase::Instance().LookupCached(h);
                            blue = hd != nullptr && hd->card.HasColor(Color::Blue) && !hd->card.HasColor(Color::Green);
                            break;
                        }
                        a.prompt = blue ? "Force of Will: exile which blue card from your hand?"
                                        : "Force of Vigor: exile which green card from your hand?";
                        for (int n : cands)
                        {
                            std::string nm = std::to_string(n);
                            for (const Card& h : s.players[0].hand) { if (h.m_number == n) { nm = h.m_name.str(); break; } }
                            a.options.push_back(HumanOption{ "Exile " + nm, { n } });
                        }
                        return cands[static_cast<std::size_t>(std::clamp(Y.cfg->human->Ask(a), 0,
                                                                         static_cast<int>(cands.size()) - 1))];
                    }
                    // Already searched by a window's scorer on this very state (FovPitch): the same result.
                    const std::vector<int> key = PitchKey(s, cands);
                    for (const RespCtx::PitchMemo& m : Y.resp.pitch_memo)
                    {
                        if (m.key == key) { ++Y.pitch_n; Y.pitch_ties += m.ties; return m.pick; }
                    }
                    long long pc = 0;
                    const int pick = SearchPitch(*Y.cfg, *Y.ai, s, cands, PitchSeed(Y.resp), cfg.abandon_units, gi,
                                                 Y.cfg->pitch_res, Y.pitch_ties, pc);
                    ++Y.pitch_n;   // its CPU (a scratch thread) is booked to the responder below
                    Y.pitch_cpu_us += pc;
                    return pick;
                };
                // DUEL REPLAY DETAIL (log only): Y's own responses resolve HERE, in Y's real state -- a response
                // Brainstorm's draws and put-back, a cycled card's draw. Recorded as Y's "RESPONSE" off-phase (nothing
                // folds into Y's digest; GameLogger::BeginOffPhase) with Y's logger as the reveal logger for its
                // duration, so they are not dropped by the phase guard. Untraced duels: neither happens.
                const std::string resp_prev_phase = rec != nullptr ? rec->phase[Y.idx] : std::string();
                const bool resp_log = rec != nullptr && Y.log.BeginOffPhase(Y.st.turn_number, "RESPONSE");
                GameLogger* const resp_prev_reveal = g_reveal_logger;
                if (resp_log) { g_reveal_logger = &Y.log; }
                if (ApplyResponses(Y.st, Y.resp, choose_pitch)) { Y.msgs_since_turn = true; }
                if (resp_log)
                {
                    g_reveal_logger = resp_prev_reveal;
                    Y.log.EndOffPhase(Y.st.players[0].life, Y.st.players[1].life);
                    rec->phase[Y.idx] = resp_prev_phase;   // the SYNC that follows reads Y's phase as before
                }
                Y.resp.y_ai.reset();   // the scorer's copies, released on Y's thread where they were made
                Y.resp.y_st.reset();
                const bool y_changed = Apply(Y.st, msgs, cfg.log ? &applied : nullptr, &reply, x_life);
                for (const Msg& m : msgs) { if (m.kind == MsgKind::Life && m.amount < 0) { Y.dmg_in -= m.amount; } }
                // WP7: a batch of only no-op life replays changed nothing; any other batch marks as before.
                if (!msgs.empty() && (y_changed || !OnlyLifeEvents(msgs))) { Y.msgs_since_turn = true; }
                y_lost = Lost(Y);
                // E8 / XDECK-1 (DuelXdeckRules.h): the library messages emptied Y's REAL library. Y loses at its next
                // DRAW (CR 704.5b: its own turn marks it, player_lost_on_draw), not now -- it keeps its instant-speed
                // outs until then. MTG_DUEL_DECK_AT_DRAW=0 restores the immediate loss.
                if (DeckOutLosesNow(Y.st, msgs)) { y_lost = true; }
            });
            // WP7 / WP7b: the replies (`bounce`, above).
            std::vector<std::string> bounced;
            const bool hopped = bounce(X, Y, reply, bounced);
            if (hopped || HasLifeEvents(msgs))
            {
                x_lost = x_lost || Lost(X);
                y_lost = y_lost || Lost(Y);
            }
            // WP9 (G5: R2-11, R2-12): X's OWN end step, a searched sweep / hold, after a sync that brings back what Y's
            // state did with this turn's batch (a Worldspine Wurm's tokens can be swept before they attack).
            if (!(X.abandoned || y_lost || x_won || x_lost) && sweep_out(X))
            {
                bool sx = false, sy = false;
                const Forecast* fcp = fc ? &*fc : nullptr;
                end_step_sync(X, Y, round, [&]
                { if (SweepWindow(X, /*own_end=*/true, round, cfg, gi, fcp)) { PerformWaveOpalSweep(X.st, "our end step"); } }, sx, sy);
                x_lost = x_lost || sx;
                y_lost = y_lost || sy;
            }
            if (rec && (!msgs.empty() || hopped || !Y.resp.wave_ex.empty() || !Y.resp.fov_cast.empty()))
            {
                std::string t;
                for (const std::vector<std::string>* v : { &applied, &bounced, &notes })
                { for (const std::string& m : *v) { t += (t.empty() ? "" : "; ") + m; } }
                rec->phase[Y.idx] = "SYNC";
                rec->Step(Y.idx, "SYNC", nullptr,
                          t.empty() ? std::to_string(msgs.size()) + " message(s) from " + name(X) + " applied" : t);
            }
            res.msgs += static_cast<int>(msgs.size());
            for (const Msg& m : msgs)
            {
                if (m.kind == MsgKind::Gift) { ++X.gifts; }
                else if (m.kind == MsgKind::Return) { ++X.returns; }
                else if (m.kind == MsgKind::Mill || m.kind == MsgKind::ExileTop) { X.milled += m.amount; }
            }
            Y.rsp_wave += Y.resp.wave_spent;
            Y.rsp_fov += static_cast<int>(Y.resp.fov_cast.size());
            for (const RespCtx::Fov& f : Y.resp.fov_cast) { ++Y.fov_w[f.window]; }
            Y.fov_windows += Y.resp.fov_windows;
            Y.fov_scored += Y.resp.fov_scored;
            Y.fov_cpu_us += Y.resp.fov_cpu_us;
            Y.gw_windows += Y.resp.gw_windows;
            Y.gw_taken += Y.resp.gw_taken;
            Y.gw_scored += Y.resp.gw_scored;
            if (Y.resp.gw_windows > 0) { Y.gw_cpu_us += Y.resp.fov_cpu_us; }
            Y.fov_cpu_x_us += Y.resp.fov_cpu_x_us;
            Y.fov_cpu_y_us += Y.resp.fov_cpu_y_us;
            Y.fov_cpu_pitch_us += Y.resp.fov_cpu_pitch_us;
            // s12fix-fitr (THE FIT R CARRY above PlayForecast): every read of this half-turn's forecasts is done (they die with
            // this scope); keep the R world 0's main game ended with for X's next half-turn.
            if (FcRCarryOn() || FcRCarryVerifyOn()) { X.fitr_carry = FcFitRHarvest(fc, X.fitr_carry); }
            if (cfg.log)
            {
                // FCOST O1: cpu_ms = the active side's CPU over this half-turn (its own search, its forecast of the other
                // side and the counterfactuals its lines read, its windows); dev_ms = the forecast part of it (main
                // forecasts + counterfactuals); opp_cpu_ms = the responder's CPU in the same span (its windows / blocks).
                if (dev_log) { dev_log(); }   // S8FIX LAZYFC: the deferred [duel-dev] line
                // S8FIX LAZYFC: fc_read / fc_made / fc_k = of the K main forecasts, those some reader asked for, those
                // computed (up front: all), and K (CountFcReads). LOG ONLY.
                const FcReads rd = CountFcReads(fc, fck);
                std::fprintf(stderr, "[duel-turn] job=%s gi=%d round=%d side=%s life=%d/%d opp_view=%d cpu_ms=%lld dev_ms=%lld "
                             "opp_cpu_ms=%lld fc_read=%d fc_made=%d fc_k=%d\n", cfg.job, gi, round, name(X),
                             X.st.players[0].life, Y.st.players[0].life, X.st.players[1].life,
                             (SideCpuSoFarUs(X) - cpu0_x) / 1000, (X.dev_cpu_us - dev0_x) / 1000,
                             (SideCpuSoFarUs(Y) - cpu0_y) / 1000, rd.read, rd.made, rd.k);
                for (const std::string& m : applied)
                { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, name(X), m.c_str()); }
                for (const std::string& m : bounced)
                { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, name(X), m.c_str()); }
                for (const std::string& n : notes)
                { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, name(X), n.c_str()); }
                for (const std::string& n : Y.resp.lines)
                { std::fprintf(stderr, "[duel-resp] job=%s gi=%d round=%d by=%s %s\n", cfg.job, gi, round, name(Y), n.c_str()); }
            }
            if (cfg.on_half_turn) { cfg.on_half_turn(round, &X == &A, A.st, B.st, HalfTurnDigest(A.st), HalfTurnDigest(B.st)); }
            if (X.abandoned || y_lost || x_won || x_lost)
            {
                over = true;
                res.round = round;
                if (X.abandoned) { res.abandoned = true; }
                else if ((y_lost || x_won) && x_lost) { res.draw = true; }
                else if (y_lost || x_won) { res.winner = (&X == &A) ? 1 : 2; }
                else { res.winner = (&X == &A) ? 2 : 1; }
                break;
            }
            // The capped guard is the engine's own (TurnSeqCapped: extra turns beyond 4x the turn limit stop counting).
            if (X.st.NextExtraTurnIsOurs() && !X.st.TurnSeqCapped(cfg.max_turns))
            {
                order.insert(order.begin() + static_cast<std::ptrdiff_t>(oi) + 1, xp);
                ++X.extra_turns;
                if (cfg.log)
                { Trace("[duel-turn] job=%s gi=%d round=%d side=%s takes an extra turn\n", cfg.job, gi, round, name(X)); }
            }
            // WP-C2: an extra turn the OTHER side gained on X's turn (Emrakul, the Aeons Torn cast for free by an
            // Unpredictable Cyclone walk at X's end step, OpponentResponses.cpp section 6): Y takes it right after X's
            // turn (CR 500.7: the most recently created extra turn first, so before X's own), then its normal turn. Y's
            // state holds it as its own pending extra turn, consumed by Y's engine at that turn's start (the round does
            // not advance, as for X's above). No response queues one in a game without such a card: inert there.
            if (Y.st.NextExtraTurnIsOurs() && !Y.st.TurnSeqCapped(cfg.max_turns))
            {
                order.insert(order.begin() + static_cast<std::ptrdiff_t>(oi) + 1, &Y);
                ++Y.extra_turns;
                if (cfg.log)
                { Trace("[duel-turn] job=%s gi=%d round=%d side=%s takes an extra turn (gained on the other side's turn)\n",
                        cfg.job, gi, round, name(Y)); }
            }
        }
    }
    if (!over) { res.round = cfg.max_turns; }
    if (dpe_ctl != nullptr && !res.dpe_stopped)
    {
        const std::string d = dpe_digest();
        if (res.dpe_reached && res.dpe_after.empty()) { res.dpe_after = d; }   // the game ended in the divergent half-turn
        if (dpe_ctl->trace)
        { std::fprintf(stderr, "[dpe-ht] job=%s gi=%d ht=END n=%d pos=%s\n", cfg.job, gi, dpe_ht, d.c_str()); }
    }
    finish(A);
    finish(B);
    res.a_life = ViewLife(A);
    res.b_life = ViewLife(B);
    res.a_digest = A.log.Digest();
    res.b_digest = B.log.Digest();
    if (!cfg.trace_dir.empty())
    {
        for (Side* xp : { &A, &B })
        {
            Side& x = *xp;
            const bool won = (xp == &A && res.winner == 1) || (xp == &B && res.winner == 2);
            x.log.EndGame(won ? res.round : -1);
            const std::string stem = std::string(cfg.job) + "_gi" + std::to_string(gi) + "_" + x.cfg->name;
            const std::filesystem::path dir(cfg.trace_dir);
            x.log.WriteToFile(dir / (stem + ".json"));
            std::ofstream o(dir / (stem + ".txt"));
            for (const std::string& l : x.log.ActionLines()) { o << l << "\n"; }
        }
        if (rec)
        {
            // The merged timeline: <job>_gi<gi>_duel.json (tools/replay/duel.html reads it).
            const char* w = res.abandoned ? "abandoned" : res.draw ? "draw" : res.winner == 1 ? "A" : res.winner == 2 ? "B" : "none";
            rec->active = -1;
            for (int x = 0; x < 2; ++x) { rec->phase[x] = "END"; }
            rec->Step(res.winner == 2 ? 1 : 0, "GAME_OVER", { { "winner", w }, { "round", res.round } },
                      std::string("winner ") + w + " (round " + std::to_string(res.round) + ")");
            char dg[2][24];
            std::snprintf(dg[0], sizeof dg[0], "%016llx", static_cast<unsigned long long>(res.a_digest));
            std::snprintf(dg[1], sizeof dg[1], "%016llx", static_cast<unsigned long long>(res.b_digest));
            nlohmann::json root;
            root["format"] = "duel-replay-1";
            root["job"] = cfg.job;
            root["gi"] = gi;
            root["maxTurns"] = cfg.max_turns;
            root["sides"] = {
                { "A", { { "name", cfg.a.name }, { "seed", cfg.a.seed }, { "gameIndex", cfg.a.game_index >= 0 ? cfg.a.game_index : gi },
                         { "onPlay", res.a_on_play }, { "digest", dg[0] } } },
                { "B", { { "name", cfg.b.name }, { "seed", cfg.b.seed }, { "gameIndex", cfg.b.game_index >= 0 ? cfg.b.game_index : gi },
                         { "onPlay", !res.a_on_play }, { "digest", dg[1] } } } };
            root["result"] = { { "winner", w }, { "round", res.round }, { "aLife", res.a_life }, { "bLife", res.b_life } };
            root["steps"] = std::move(rec->steps);
            std::ofstream o(std::filesystem::path(cfg.trace_dir) / (std::string(cfg.job) + "_gi" + std::to_string(gi) + "_duel.json"));
            o << root.dump();
        }
    }
    res.units = A.units + B.units;
    res.a_cpu_us = A.cpu_us;
    res.b_cpu_us = B.cpu_us;
    res.blocks_searched = A.block.searched + B.block.searched;
    for (Side* xp : { &A, &B })
    {
        const Side& x = *xp;
        DuelResult::SideCost& c = (xp == &A) ? res.a_cost : res.b_cost;
        c.fresh_n = x.fresh.n; c.fresh_units = x.fresh.units; c.fresh_cpu_us = x.fresh.cpu_us;
        c.live_n = x.live.n; c.live_units = x.live.units; c.live_cpu_us = x.live.cpu_us;
        c.skip_n = x.skippable.n; c.skip_units = x.skippable.units; c.skip_cpu_us = x.skippable.cpu_us;
        c.setup_cpu_us = x.setup_cpu_us;
        c.hand = x.hand;
        c.mull = x.mull;
        c.la_calls = x.la_calls;
        c.la_cands = x.la_cands;
        c.blk_calls = x.block.calls; c.blk_cands = x.block.cands; c.blk_cpu_us = x.block.cpu_us;   // as DEFENDER
        c.blk_pruned = x.block.pruned; c.la_pruned = x.la_pruned;
        c.rsp_wave = x.rsp_wave; c.rsp_fov = x.rsp_fov; c.la_wave = x.la_wave;
        c.dev_n = x.dev_n; c.dev_cpu_us = x.dev_cpu_us; c.dev_added = x.dev_added; c.dev_alt_used = x.dev_alt_used;
        c.pitch_n = x.pitch_n; c.pitch_ties = x.pitch_ties;
        c.lands = x.lands; c.xc = x.xc; c.xc_hold = x.xc_hold; c.xc_cpu_us = x.xc_cpu_us;
        c.gd_searched = x.gd_searched; c.gd_pruned = x.gd_pruned; c.gd_orch_held = x.gd_orch_held;
        c.gd_cu_sac = x.gd_cu_sac; c.gd_cpu_us = x.gd_cpu_us;
        c.extra_turns = x.extra_turns; c.gifts = x.gifts; c.returns = x.returns; c.milled = x.milled;
        c.fov_windows = x.fov_windows; c.fov_scored = x.fov_scored; c.fov_cpu_us = x.fov_cpu_us;
        for (int w = 0; w < 3; ++w) { c.fov_w[w] = x.fov_w[w]; }
        // The generic windows' counters, as the split's CostOf reports them (they were missing here: an in-process
        // DuelResult always read 0 windows). Instrumentation only.
        c.gw_windows = x.gw_windows; c.gw_taken = x.gw_taken; c.gw_scored = x.gw_scored; c.gw_cpu_us = x.gw_cpu_us;
    }
    res.abandoned = res.abandoned || A.abandoned || B.abandoned;
    if (cfg.log)
    {
        for (Side* xp : { &A, &B })
        {
            const Side& x = *xp;
            if (x.fov_windows == 0) { continue; }
            std::fprintf(stderr, "[duel-fov] job=%s gi=%d side=%s windows=%d scored=%lld casts=%d/%d/%d cpu_ms=%lld"
                         " x_ms=%lld y_ms=%lld pitch_ms=%lld\n",
                         cfg.job, gi, x.cfg->name.c_str(), x.fov_windows, x.fov_scored, x.fov_w[0], x.fov_w[1],
                         x.fov_w[2], x.fov_cpu_us / 1000, x.fov_cpu_x_us / 1000, x.fov_cpu_y_us / 1000,
                         x.fov_cpu_pitch_us / 1000);
        }
    }
    // WP10c diagnostic (stderr only; no result field moves): the generalised windows each side searched as the responder.
    for (Side* xp : { &A, &B })
    {
        const Side& x = *xp;
        if (x.gw_windows == 0) { continue; }
        std::fprintf(stderr, "[duel-gw] job=%s gi=%d side=%s windows=%d taken=%d scored=%lld cpu_ms=%lld\n", cfg.job, gi,
                     x.cfg->name.c_str(), x.gw_windows, x.gw_taken, x.gw_scored, x.gw_cpu_us / 1000);
    }
    // WP-S0 census (stderr only; MTG_DUEL_CENSUS=1): each side's real turns as the ACTIVE side, the other as holder.
    if (EnvOn("MTG_DUEL_CENSUS"))
    {
        for (Side* xp : { &A, &B })
        {
            const Side& x = *xp;
            const Side& y = xp == &A ? B : A;
            std::fprintf(stderr, "[duel-census] job=%s gi=%d active=%s holder=%s %s\n", cfg.job, gi, x.cfg->name.c_str(),
                         y.cfg->name.c_str(), x.census_tally.Format().c_str());
            // W3-R3: the response exchanges of this side's turns (3.6), on their own line.
            std::fprintf(stderr, "[duel-exch-census] job=%s gi=%d active=%s holder=%s %s\n", cfg.job, gi,
                         x.cfg->name.c_str(), y.cfg->name.c_str(), x.census_tally.FormatExchange().c_str());
        }
    }
    // The engines and states are torn down on their own threads (thread-affine caches in their destructors).
    for (Side* xp : { &A, &B })
    {
        Side& x = *xp;
        x.thread.Run([&] { x.engine.reset(); x.ai.reset(); x.st = GameState{}; });
    }
    return res;
}

// The two-process duel (stage 1b): RunDuelSplit, the opponent server.
#include "DuelModal.inc"   // W3-MODAL (R8): before DuelSplit.inc, whose peers install it
#include "DuelSplit.inc"

// ---- duel-parworlds: THE LANE HOOKS (DuelParWorlds.h; docs/design/duel-parworlds.md) ------------------------------------
// A lane runs world k's searches as the deciding side's own thread would: every thread_local the duel runner, the side's
// setup and the side's real turn put on that thread is COPIED from the deciding thread (never re-derived, never
// inherited from a pooled thread's history), then each world task opens the decision's own scopes (AIEngine.cpp) and
// calls nck::InstallSample(k), which clears the per-game caches. The engine-internal thread_locals left out are caches
// and memos (cleared by that install) and per-search scratch the search opens itself. Not copied, on purpose: the
// real-state-only hooks keyed on the REAL state's address (ctrlblock::SetDuelBlockHook's block hook; it never fires on
// a world's copy) and the log-only census.
namespace
{
struct ParWorldsCap
{
    valuearm::Arm varm; heurarm::Arm harm; const char* job = nullptr; gamesetup::Setup setup;
    bool nc_canon = false, nc_known = false;
    const std::map<std::string, std::vector<int>>* decknum = nullptr;
    bool keepcond = false, landmiss = false;
    bool track_public = false, reveal_fix = false, track_keep = false, fetch_off_turn = false, offturn_own_cast = false;
    duelhook::DevilDefender devil{}; duelhook::ExchangeChooser exchange{};
    duelhook::AnnihilatorFn annihilator = nullptr; duelhook::DefenderPickFn defender_pick = nullptr;
    duelhook::HumanAttackFn human_attack = nullptr; duelhook::CastRecordFn fc_cast_record = nullptr;
    duelhook::ReactProbe* react_probe = nullptr;
    duelhook::CombatRespFn combat_resp = nullptr; duelhook::CycleRespFn cycle_resp = nullptr;
    duelhook::EndStepRespFn end_step_resp = nullptr; duelhook::AfterResolve after_resolve{};
    duelhook::PriorityFn priority = nullptr; const GameState* real = nullptr; bool turn_over = false;
    bool resolution_changed = false; duelhook::Redecide redecide{};
    DuelSwitches sw;
    bool leaf_mana = false, leaf_heal = false; int leaf_clock_horizon = -1;
    const LeafBurn* leaf_burn = nullptr; const std::vector<LeafWave>* leaf_waves = nullptr;
    std::vector<Card>* opp_real_hand = nullptr; void (*zone_gap)(const char*) = nullptr;
    const oppdiscard::OwnerPolicy* owner_policy = nullptr;   // 8 Rack stage 2 A3-sync
    int nck_k = 1; nck::SampleFn sample = nullptr; void* sample_ctx = nullptr; nck::ViewSampleFn view_sample = nullptr;
    int la_trace_k = -1;
    RespCtx* resp = nullptr; ReplayRec* rec = nullptr; AnnihCtx* annih = nullptr; AnnihCtx* zn = nullptr;
    HumanSide* human_devil = nullptr; HumanSide* human_exchange = nullptr; CastRecorder* cast_rec = nullptr;
    int ctr_resume_force = -1; HumanSide* human_atk_side = nullptr; const GameState* human_atk_state = nullptr;
    int fcast_lazy_force = -1; LeafCycleCtx* leaf_cyc = nullptr; bool scorer_lib_off = false;
    const GameState* ah_real = nullptr;
    int fc_diag = 0; const GameState* window_hand_src = nullptr; GameState* window_xop_dst = nullptr;
    int* gap_count = nullptr; const DuelConfig* gap_cfg = nullptr; LocalPeer* emu = nullptr; RemotePeer* remote = nullptr;
    GameState* tp_real = nullptr; duelhook::PriorityFn tp_inner = nullptr;
    bool searched_play = false;
    GameLogger* reveal_logger = nullptr; bool real_resolution = false;
    BlindOutcomeChooser* blind_outcome = nullptr; BlindOutcomeChooser* duel_resolution = nullptr;
    BlindDrawSpellChooser* blind_draw = nullptr; bool le_pitch_ranking = false;
    bool shuffle_eval = false, honest_teacher = false, tap_speculating = false; const GameState* duel_life_real = nullptr;
    bool human_play_suppressed = false; int play_cur_main_ordinal = -1; bool play_frame_no_ordinal = false;
    long long work_used = 0;
    // The tier-1 memory ledger (core/Tier1Ledger.h): its per-thread totals decide whether a cache insert FITS, and the
    // deciding thread's include the tables still live there (the decision's TT), so a lane starts from the same totals.
    long long t1_cur[tier1::kCats] = {}, t1_peak[tier1::kCats] = {}, t1_at_peak[tier1::kCats] = {};
    long long t1_total = 0, t1_peak_total = 0;
};
// The deciding thread's log accumulators a lane adds to (merged back, in lane order, when the decision's lanes join).
#define MTG_PW_LA_COUNTERS(X) X(pruned) X(wave_used) X(dev_added) X(dev_hits) X(dev_alt_used) X(dev_land_alt_used) \
    X(dev_reads) X(dev_beyond) X(dev_extra) X(dev_alt_loss) X(dev_burn) X(calls) X(hook_calls) X(kills) X(cands) \
    X(hold_turns) X(hold_lands) X(hold_answer_turns) X(fc_events) X(react_points) X(react_pinned) X(react_unpinned) \
    X(react_taken) X(react_struck) X(react_folded) X(react_replayed) X(react_ctr_turns) X(react_followups)
struct ParWorldsDelta
{
#define MTG_PW_FIELD(f) long long f = 0;
    MTG_PW_LA_COUNTERS(MTG_PW_FIELD)
#undef MTG_PW_FIELD
    long long work = 0, blk_calls = 0, blk_decl = 0, blk_us = 0, afford_refused = 0, afford_paid = 0;
    long long acc_cpu[duelcost::kKinds] = {}, acc_games[duelcost::kKinds] = {}, acc_units[duelcost::kKinds] = {};
};
std::shared_ptr<void> ParWorldsCapture()
{
    auto c = std::make_shared<ParWorldsCap>();
    c->varm = valuearm::t_arm; c->harm = heurarm::t_arm; c->job = heurarm::t_job_name; c->setup = gamesetup::t_setup;
    c->nc_canon = t_nc_canon; c->nc_known = t_nc_known; c->decknum = decknumbering::t_map;
    c->keepcond = nckeep::t_keepcond; c->landmiss = nckeep::t_landmiss;
    c->track_public = duelhook::t_track_public; c->reveal_fix = duelhook::t_reveal_fix; c->track_keep = duelhook::t_track_keep;
    c->fetch_off_turn = duelhook::t_fetch_off_turn; c->offturn_own_cast = duelhook::t_offturn_own_cast;
    c->devil = duelhook::t_devil; c->exchange = duelhook::t_exchange_choice;
    c->annihilator = duelhook::t_annihilator; c->defender_pick = duelhook::t_defender_pick;
    c->human_attack = duelhook::t_human_attack; c->fc_cast_record = duelhook::t_fc_cast_record;
    c->react_probe = duelhook::t_react_probe;
    c->combat_resp = duelhook::t_combat_response; c->cycle_resp = duelhook::t_cycle_response;
    c->end_step_resp = duelhook::t_end_step_response; c->after_resolve = duelhook::t_after_resolve;
    c->priority = duelhook::t_priority; c->real = duelhook::t_real; c->turn_over = duelhook::t_turn_over;
    c->resolution_changed = duelhook::t_resolution_changed; c->redecide = duelhook::t_redecide;
    c->sw = DuelSwitches::Read();
    c->leaf_mana = t_leaf_mana; c->leaf_heal = t_leaf_heal; c->leaf_clock_horizon = t_leaf_clock_horizon;
    c->leaf_burn = t_leaf_burn; c->leaf_waves = t_leaf_waves; c->opp_real_hand = t_opp_real_hand; c->zone_gap = t_zone_gap;
    c->owner_policy = oppdiscard::t_owner_policy;
    c->nck_k = nck::t_k; c->sample = nck::t_sample; c->sample_ctx = nck::t_sample_ctx; c->view_sample = nck::t_view_sample;
    c->la_trace_k = t_la_trace_k;
    c->resp = t_resp; c->rec = t_rec; c->annih = t_annih; c->zn = t_zn; c->human_devil = t_human_devil;
    c->human_exchange = t_human_exchange; c->cast_rec = t_cast_rec; c->ctr_resume_force = t_ctr_resume_force;
    c->human_atk_side = t_human_atk_side; c->human_atk_state = t_human_atk_state; c->fcast_lazy_force = t_fcast_lazy_force;
    c->leaf_cyc = t_leaf_cyc; c->scorer_lib_off = t_scorer_lib_off; c->ah_real = dueldef::t_ah_real;
    c->fc_diag = t_fc_diag; c->window_hand_src = t_window_hand_src; c->window_xop_dst = t_window_xop_dst;
    c->gap_count = t_gap_count; c->gap_cfg = t_gap_cfg; c->emu = LocalPeer::EmuSlot(); c->remote = t_remote;
    c->tp_real = t_tp_real; c->tp_inner = t_tp_inner;
    c->searched_play = g_searched_play;
    c->reveal_logger = g_reveal_logger; c->real_resolution = g_real_resolution;
    c->blind_outcome = g_blind_outcome_chooser; c->duel_resolution = g_duel_resolution_chooser;
    c->blind_draw = g_blind_draw_chooser; c->le_pitch_ranking = g_le_pitch_ranking;
    c->shuffle_eval = g_shuffle_eval; c->honest_teacher = g_honest_teacher; c->tap_speculating = g_tap_speculating;
    c->duel_life_real = g_duel_life_real;
    c->human_play_suppressed = g_human_play_suppressed; c->play_cur_main_ordinal = g_play_cur_main_ordinal;
    c->play_frame_no_ordinal = g_play_frame_no_ordinal;
    c->work_used = gamework::t_used;
    for (int i = 0; i < tier1::kCats; ++i)
    { c->t1_cur[i] = tier1::t_cur[i]; c->t1_peak[i] = tier1::t_peak[i]; c->t1_at_peak[i] = tier1::t_at_peak[i]; }
    c->t1_total = tier1::t_total; c->t1_peak_total = tier1::t_peak_total;
    return c;
}
void ParWorldsInstall(const void* p)
{
    const ParWorldsCap& c = *static_cast<const ParWorldsCap*>(p);
    valuearm::t_arm = c.varm; heurarm::t_arm = c.harm; heurarm::t_job_name = c.job; gamesetup::t_setup = c.setup;
    t_nc_canon = c.nc_canon; t_nc_known = c.nc_known; decknumbering::t_map = c.decknum;
    nckeep::t_keepcond = c.keepcond; nckeep::t_landmiss = c.landmiss;
    duelhook::t_track_public = c.track_public; duelhook::t_reveal_fix = c.reveal_fix; duelhook::t_track_keep = c.track_keep;
    duelhook::t_fetch_off_turn = c.fetch_off_turn; duelhook::t_offturn_own_cast = c.offturn_own_cast;
    duelhook::t_devil = c.devil; duelhook::t_exchange_choice = c.exchange;
    duelhook::t_annihilator = c.annihilator; duelhook::t_defender_pick = c.defender_pick;
    duelhook::t_human_attack = c.human_attack; duelhook::t_fc_cast_record = c.fc_cast_record;
    duelhook::t_react_probe = c.react_probe;
    duelhook::t_combat_response = c.combat_resp; duelhook::t_cycle_response = c.cycle_resp;
    duelhook::t_end_step_response = c.end_step_resp; duelhook::t_after_resolve = c.after_resolve;
    duelhook::t_priority = c.priority; duelhook::t_real = c.real; duelhook::t_turn_over = c.turn_over;
    duelhook::t_resolution_changed = c.resolution_changed; duelhook::t_redecide = c.redecide;
    c.sw.Install();
    t_leaf_mana = c.leaf_mana; t_leaf_heal = c.leaf_heal; t_leaf_clock_horizon = c.leaf_clock_horizon;
    t_leaf_burn = c.leaf_burn; t_leaf_waves = c.leaf_waves; t_opp_real_hand = c.opp_real_hand; t_zone_gap = c.zone_gap;
    oppdiscard::t_owner_policy = c.owner_policy;
    nck::t_k = c.nck_k; nck::t_sample = c.sample; nck::t_sample_ctx = c.sample_ctx; nck::t_view_sample = c.view_sample;
    t_la_trace_k = c.la_trace_k;
    t_resp = c.resp; t_rec = c.rec; t_annih = c.annih; t_zn = c.zn; t_human_devil = c.human_devil;
    t_human_exchange = c.human_exchange; t_cast_rec = c.cast_rec; t_ctr_resume_force = c.ctr_resume_force;
    t_human_atk_side = c.human_atk_side; t_human_atk_state = c.human_atk_state; t_fcast_lazy_force = c.fcast_lazy_force;
    t_leaf_cyc = c.leaf_cyc; t_scorer_lib_off = c.scorer_lib_off; dueldef::t_ah_real = c.ah_real;
    t_fc_diag = c.fc_diag; t_window_hand_src = c.window_hand_src; t_window_xop_dst = c.window_xop_dst;
    t_gap_count = c.gap_count; t_gap_cfg = c.gap_cfg; LocalPeer::EmuSlot() = c.emu; t_remote = c.remote;
    t_tp_real = c.tp_real; t_tp_inner = c.tp_inner;
    TurnSolver::SetSearchedPlay(c.searched_play);
    g_reveal_logger = c.reveal_logger; g_real_resolution = c.real_resolution;
    g_blind_outcome_chooser = c.blind_outcome; g_duel_resolution_chooser = c.duel_resolution;
    g_blind_draw_chooser = c.blind_draw; g_le_pitch_ranking = c.le_pitch_ranking;
    g_shuffle_eval = c.shuffle_eval; g_honest_teacher = c.honest_teacher; g_tap_speculating = c.tap_speculating;
    g_duel_life_real = c.duel_life_real;
    g_human_play_suppressed = c.human_play_suppressed; g_play_cur_main_ordinal = c.play_cur_main_ordinal;
    g_play_frame_no_ordinal = c.play_frame_no_ordinal;
    gamework::Begin(0);   // the parallel path runs only with no ceiling / deadline armed (AIEngine.cpp ParWorldsAllowed)
    gamework::t_used = c.work_used;
    for (int i = 0; i < tier1::kCats; ++i)
    { tier1::t_cur[i] = c.t1_cur[i]; tier1::t_peak[i] = c.t1_peak[i]; tier1::t_at_peak[i] = c.t1_at_peak[i]; }
    tier1::t_total = c.t1_total; tier1::t_peak_total = c.t1_peak_total;
    TurnSolver::ClearPerGameCaches();
}
std::shared_ptr<void> ParWorldsLaneEnd(const void* p)
{
    const ParWorldsCap& c = *static_cast<const ParWorldsCap*>(p);
    auto d = std::make_shared<ParWorldsDelta>();
#define MTG_PW_DELTA(f) d->f = t_lookahead.f - c.sw.la.f;
    MTG_PW_LA_COUNTERS(MTG_PW_DELTA)
#undef MTG_PW_DELTA
    d->work = gamework::t_used - c.work_used;
    d->blk_calls = duelcost::t_blk_calls; d->blk_decl = duelcost::t_blk_decl; d->blk_us = duelcost::t_blk_us;
    d->afford_refused = duelcost::t_afford_refused; d->afford_paid = duelcost::t_afford_paid_units;
    for (int i = 0; i < duelcost::kKinds; ++i)
    {
        d->acc_cpu[i] = duelcost::t_acc.cpu_us[i].load(); d->acc_games[i] = duelcost::t_acc.games[i].load();
        d->acc_units[i] = duelcost::t_acc.units[i].load();
    }
    TurnSolver::ClearPerGameCaches();
    return d;
}
void ParWorldsMerge(const void* p)
{
    const ParWorldsDelta& d = *static_cast<const ParWorldsDelta*>(p);
#define MTG_PW_ADD(f) t_lookahead.f += d.f;
    MTG_PW_LA_COUNTERS(MTG_PW_ADD)
#undef MTG_PW_ADD
    gamework::t_used += d.work;
    duelcost::t_blk_calls += d.blk_calls; duelcost::t_blk_decl += d.blk_decl; duelcost::t_blk_us += d.blk_us;
    duelcost::t_afford_refused += d.afford_refused; duelcost::t_afford_paid_units += d.afford_paid;
    for (int i = 0; i < duelcost::kKinds; ++i)
    {
        duelcost::t_acc.cpu_us[i].fetch_add(d.acc_cpu[i]); duelcost::t_acc.games[i].fetch_add(d.acc_games[i]);
        duelcost::t_acc.units[i].fetch_add(d.acc_units[i]);
    }
}
#undef MTG_PW_LA_COUNTERS
const parworlds::Hooks g_parworlds_hooks{ &ParWorldsCapture, &ParWorldsInstall, &ParWorldsLaneEnd, &ParWorldsMerge,
                                          &DrainThisThreadPool };
}  // namespace

const parworlds::Hooks* ParWorldsHooks() { return &g_parworlds_hooks; }

// duel-parworlds: PREFETCH the side's main forecasts (one per joint sample) on parallel threads while its real turn runs.
// A deferred main forecast (ForecastLazy, S8FIX LAZYFC) is a pure function of its frozen inputs, played on a fresh
// scratch thread and charged to no budget, so WHEN it is played cannot change what any reader gets (the LAZYFC
// contract); the prefetch only makes the first reader wait less. The read mark (fc_read, log only) is not set.
ParWorldsPrefetch::ParWorldsPrefetch(const std::vector<const Forecast*>& f, int k)
{
    if (k <= 1 || parworlds::Threads() <= 1) { return; }
    for (const Forecast* fc : f)
    {
        if (fc == nullptr || !fc->lazy || !fc->lazy->deferred || fc->Played()) { continue; }
        std::shared_ptr<ForecastLazy> lz = fc->lazy;
        m_th.emplace_back([lz]
        {
            std::call_once(lz->once, [&]
            {
                lz->make(lz->body);
                lz->make = nullptr;
                lz->done.store(true, std::memory_order_release);
            });
            DrainThisThreadPool();
        });
    }
}
ParWorldsPrefetch::~ParWorldsPrefetch() { for (std::thread& t : m_th) { t.join(); } }
}  // namespace duel
