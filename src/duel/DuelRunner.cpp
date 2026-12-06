// The duel driver. See DuelRunner.h and docs/design/duel-s1-plan.md.
#include "DuelRunner.h"
#include "../ai/AIEngine.h"
#include "../ai/Combat.h"
#include "../ai/GameWorkMeter.h"
#include "../ai/TurnSolver.h"
#include "../ai/Dominance.h"
#include "../ai/DecisionProviders.h"   // OnPlayFetchCandidates / NarrowOnPlayFetch (the end-step crack's targets)
#include "../core/GameEngine.h"
#include "../core/GameLogger.h"
#include "../core/GameSetup.h"
#include "../core/DuelHooks.h"
#include "../core/DuelResponseHooks.h"
#include "../core/SpellEffects.h"
#include "../core/EnvFlags.h"
#include "../ai/ManaPayment.h"
#include "../cards/CardDatabase.h"
#include "../runner/GoldFishRunner.h"
#include <condition_variable>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <algorithm>
#include <memory>
#include <unordered_map>
#if !defined(_WIN32)
#include <time.h>
#endif

namespace duel
{
namespace
{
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
            if (m_task == nullptr) { return; }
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
struct PooledThread
{
    std::unique_ptr<SideThread> p;
    PooledThread()
    {
        if (ThreadPoolOn() && !t_side_pool.empty()) { p = std::move(t_side_pool.back()); t_side_pool.pop_back(); }
        else { p = std::make_unique<SideThread>(); }
    }
    ~PooledThread() { if (ThreadPoolOn() && p) { t_side_pool.push_back(std::move(p)); } }
    PooledThread(const PooledThread&) = delete;
    PooledThread& operator=(const PooledThread&) = delete;
    void Run(const std::function<void()>& f) { p->Run(f); }
};

struct BlockCtx
{
    bool unlimited = false;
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
    // Y's resources
    int wave_left = 0;
    std::vector<int> fov;              // Force of Vigor card numbers in Y's hand
    bool fov_mana = false;             // Y's untapped sources can pay one Force of Vigor's mana cost
    std::vector<std::pair<int, int>> green;   // (mana value, number) of Y's green nonland hand cards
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
    int fc_n = 0;                      // the current window's candidate bound (FovForecastMs)
    struct PitchMemo { std::vector<int> key; int pick = 0; int ties = 0; };
    std::vector<PitchMemo> pitch_memo;
    long long fov_cpu_x_us = 0, fov_cpu_y_us = 0, fov_cpu_pitch_us = 0;   // instrumentation: the scorer's CPU by part
    // what Y did
    int wave_spent = 0;
    int pending_pitch = 0;   // alternative-cost casts this window, whose exiled card is chosen on Y's thread
    // pitched = the alternative cost (ApplyResponses chooses); window = 0 a cycle, 1 declare attackers, 2 end step.
    struct Fov { int card = 0; bool pitched = false; int window = 0; };
    std::vector<Fov> fov_cast;
    std::vector<std::string> lines;
    void Reset() { *this = RespCtx{}; }
};
thread_local RespCtx* t_resp = nullptr;
long long ThisThreadCpuUs();

// FovForecast (defined below, after the forecast's capture hook): the window scorer -- X's state `probe` played forward
// by a copy of X's engine (the rest of its current turn from `resume`, then fov_turns turns), scored from Y's side.
FovScore FovForecast(RespCtx& r, GameState& probe, int resume, bool cast, int det);
// The searched pitch (SearchPitch) for Y's state `st` and candidates, memoised per turn in r.pitch_memo.
int FovPitch(RespCtx& r, const GameState& st, const std::vector<int>& cands);
std::vector<int> PitchKey(const GameState& st, const std::vector<int>& cands);
long long PitchRes(const GameState& g);

const char* const kFovWindowName[3] = { "a cycle", "declare attackers", "the end step" };

// Can Y cast a Force of Vigor now, and how is it paid? MANA DOMINATES THE PITCH (a sound dominance, not a pick): the
// sources untap at Y's untap step before Y can use them, and the only other instant-speed use of Y's mana on X's turn
// is another Force of Vigor -- for which the exchange argument holds (paying mana now and pitching for the second, or
// the reverse, spends the same multiset). WHICH green card is exiled is a SEARCHED choice, made on Y's thread after
// X's turn (ApplyResponses -> SearchPitch): X's turn cannot observe it (Y's hand and exile are not in X's view until
// Y's state is applied), and the search reads Y's state as of before X's turn, so it uses no information Y did not
// have at the cast.
bool FovPayable(const RespCtx& r, bool& pitched)
{
    if (r.fov.empty()) { return false; }
    const int card = r.fov.back();
    pitched = false;
    if (r.fov_mana) { return true; }
    int other = 0;
    for (const auto& g : r.green) { if (g.second != card) { ++other; } }
    if (other <= r.pending_pitch) { return false; }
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
int FovForecastMs(const RespCtx& r, int model_ms)
{
    // DIAGNOSTIC (MTG_FOV_FC_MS=<ms>, root-cause probes only): every forecast decision at this many virtual ms.
    static const int s_fc_ms = [] { const char* v = std::getenv("MTG_FOV_FC_MS"); return v != nullptr ? std::atoi(v) : 0; }();
    if (s_fc_ms > 0) { return s_fc_ms; }
    const int b = r.y_cfg->PlayBudgetMs();
    if (r.unlimited || b <= 0 || r.fc_n <= 0) { return model_ms; }
    const int share = std::max(1, b / (r.fc_n * 2 * r.y_cfg->fov_turns));
    return model_ms > 0 ? std::min(model_ms, share) : share;
}

FovScorer ScorerFor(RespCtx& r)
{
    if (r.x_cfg == nullptr || !r.x_ai || r.y_cfg == nullptr || !r.y_ai || !r.y_st || r.x_given == nullptr)
    { return &FovLeafScore; }
    return [&r](GameState& probe, int resume, bool cast, int det) { return FovForecast(r, probe, resume, cast, det); };
}

// The window's tie rule (SideConfig::fov_race_ties; SearchFovTargets' RACE TIES).
bool RaceTies(const RespCtx& r) { return r.y_cfg != nullptr && r.y_cfg->fov_race_ties; }
// The window's determinisations per candidate (SideConfig::fov_k; SearchFovTargets' k_dets).
int FovK(const RespCtx& r) { return r.y_cfg != nullptr ? std::max(1, r.y_cfg->fov_k) : 1; }

std::string KeysOf(const FovScore& f)
{
    return std::to_string(f.outcome) + "/" + std::to_string(f.won) + "/" + std::to_string(f.leaf.tier) + "/"
         + std::to_string(f.leaf.clock) + "/" + std::to_string(f.leaf.clock2) + "/" + std::to_string(f.leaf.board) + "/"
         + std::to_string(f.leaf.life);
}

// Y casts the Force: X's targets destroyed in X's real state (dies triggers fire), Y's resources updated.
void CastFov(GameState& s, RespCtx& r, const FovSearchResult& fr, bool pitched, int window)
{
    const std::vector<int>& targets = fr.cands[static_cast<std::size_t>(fr.best)];
    const int card = r.fov.back();
    const std::string names = NamesOf(s, targets);
    ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Destroy, targets);
    r.fov.pop_back();
    if (pitched) { ++r.pending_pitch; }
    else { r.fov_mana = false; }
    r.green.erase(std::remove_if(r.green.begin(), r.green.end(),
                                 [&](const std::pair<int, int>& g) { return g.second == card; }), r.green.end());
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

void NoteFovWindow(RespCtx& r, const FovSearchResult& fr, int window, const FovCpuMark& m)
{
    ++r.fov_windows;
    r.fov_scored += fr.scored;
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
    if (r.log && fr.demoted != 0)
    {
        // RACE TIES kept pass: the full order's best cast was equal to pass on the race keys.
        r.lines.push_back(std::string("force of vigor race tie at ") + kFovWindowName[window] + ": pass kept over "
                          + std::to_string(fr.cands[static_cast<std::size_t>(fr.demoted)].size()) + "-target cast [keys "
                          + KeysOf(fr.pass_score) + " vs cast below the race keys]");
    }
}

bool CombatResponse(GameState& s, std::vector<int>& atk_idx, int exalted_bonus, int& declared_n)
{
    RespCtx* r = t_resp;
    if (r == nullptr || &s != r->real || r->block == nullptr) { return false; }
    BlockCtx& b = *r->block;
    b.has_preset = false;   // a preset belongs to one combat
    if (atk_idx.empty()) { return false; }
    // FORCE OF VIGOR at the declare-attackers step, searched JOINTLY with the Wave + blocks below (SearchFovCombat:
    // each target set is scored with the responder's own combat decision on the board it leaves). A cast changes the
    // board the existing decision then runs on; a pass leaves this window exactly as it was.
    bool changed = false;
    bool pitched = false;
    if (FovPayable(*r, pitched))
    {
        const bool ee = EeOut(s, *r);
        std::vector<int> nums;
        for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        if (!FovTargetClasses(s, ee, nums).empty())
        {
            const FovCpuMark m(*r);
            r->win_seed = FovSeed(*r, s, 1, 0);
            r->fc_n = FovCandidateBound(FovTargetClasses(s, ee, nums), 2, b.unlimited);
            const FovSearchResult fr = SearchFovCombat(s, atk_idx, exalted_bonus, declared_n, r->wave_left, b.mode,
                                                       b.unlimited, &b.prune, ee, r->win_seed, ScorerFor(*r), RaceTies(*r),
                                                       FovK(*r));
            NoteFovWindow(*r, fr, 1, m);
            if (fr.best != 0)
            {
                CastFov(s, *r, fr, pitched, 1);
                RebuildAttackers(s, nums, declared_n, atk_idx, declared_n);
                changed = true;
                if (atk_idx.empty()) { return true; }
            }
        }
    }
    if (r->wave_left <= 0 || b.mode != Blocks::Searched) { return changed; }
    const long long c0 = ThisThreadCpuUs();
    WaveChoice wc = SearchWaveBlocks(s, atk_idx, exalted_bonus, declared_n, r->wave_left, b.unlimited, &b.prune,
                                     /*real_exile=*/true);
    b.cpu_us += ThisThreadCpuUs() - c0;   // booked as the defender's block CPU, like the block search
    b.cands += wc.cands;
    b.preset = wc.plan;
    b.has_preset = true;
    if (wc.exile.empty()) { return changed; }
    std::vector<int> nums;
    for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const std::string names = NamesOf(s, wc.exile);
    ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Exile, wc.exile);
    RebuildAttackers(s, nums, declared_n, atk_idx, declared_n);
    r->wave_left -= static_cast<int>(wc.exile.size());
    r->wave_spent += static_cast<int>(wc.exile.size());
    if (r->log)
    {
        r->lines.push_back("wave exiles " + names + " (subsets=" + std::to_string(wc.subsets) + ", counters left "
                           + std::to_string(r->wave_left) + ")");
    }
    return true;
}

bool CycleResponse(GameState& s, const CardDefinition& cycled)
{
    RespCtx* r = t_resp;
    if (r == nullptr || &s != r->real) { return false; }
    bool pitched = false;
    if (!FovPayable(*r, pitched)) { return false; }
    const bool ee = EeOut(s, *r);
    const std::vector<std::vector<int>> classes = FovTargetClasses(s, ee, {});
    if (classes.empty()) { return false; }
    const std::uint64_t seed = r->seed ^ (static_cast<std::uint64_t>(s.turn_number) * 0x9E3779B97F4A7C15ull)
                             ^ static_cast<std::uint64_t>(cycled.card.m_name.str().size());
    const FovCpuMark m(*r);
    r->win_seed = seed;
    r->fc_n = FovCandidateBound(classes, 2, r->unlimited);
    const FovSearchResult fr = SearchFovCycle(s, cycled, seed, 2, ee, r->unlimited, ScorerFor(*r), RaceTies(*r), FovK(*r));
    NoteFovWindow(*r, fr, 0, m);
    if (fr.best == 0) { return false; }
    CastFov(s, *r, fr, pitched, 0);
    return true;
}

// THE END STEP (core/DuelResponseHooks.h t_end_step_response): after X's end-step triggers, before its cleanup.
bool EndStepResponse(GameState& s)
{
    RespCtx* r = t_resp;
    if (r == nullptr || &s != r->real) { return false; }
    bool pitched = false;
    if (!FovPayable(*r, pitched)) { return false; }
    const bool ee = EeOut(s, *r);
    const std::vector<std::vector<int>> classes = FovTargetClasses(s, ee, {});
    if (classes.empty()) { return false; }
    const int resume = FovResumeAfter(s);
    const FovCpuMark m(*r);
    r->win_seed = FovSeed(*r, s, 2, 0);
    r->fc_n = FovCandidateBound(classes, 2, r->unlimited);
    const FovSearchResult fr = SearchFovTargets(s, classes, 2, r->unlimited, r->win_seed,
                                                [resume](GameState&, std::size_t, int) { return resume; }, ScorerFor(*r),
                                                RaceTies(*r), FovK(*r));
    NoteFovWindow(*r, fr, 2, m);
    if (fr.best == 0) { return false; }
    CastFov(s, *r, fr, pitched, 2);
    return true;
}

// Y's response resources, read on Y's thread.
void ReadResources(const GameState& st, RespCtx& r)
{
    for (const Permanent& p : st.battlefield)
    {
        if (p.controller_index == 0 && p.fade_counters > 0 && p.card.m_name.str().rfind("Parallax Wave", 0) == 0)
        { r.wave_left += p.fade_counters; }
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
        if (!d->card.IsLand() && d->card.HasColor(Color::Green))
        { r.green.emplace_back(d->card.m_mana_cost.ManaValue(), c.m_number); }
    }
    if (fov_def != nullptr) { r.fov_mana = AvailableManaPool(st).CanPay(fov_def->card.m_mana_cost); }
}

// The distinct green nonland cards of Y's hand that may pay a Force of Vigor's alternative cost: one card number per
// NAME (identical copies are interchangeable: an identity fold), never a card in `exclude` (the Forces being cast).
std::vector<int> PitchCandidates(const GameState& st, const std::vector<int>& exclude)
{
    std::vector<int> out, mv;
    std::vector<std::string> seen;
    for (const Card& c : st.players[0].hand)
    {
        if (std::find(exclude.begin(), exclude.end(), c.m_number) != exclude.end()) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand() || !d->card.HasColor(Color::Green)) { continue; }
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

// What Y did on X's turn, applied in Y's state (Y's thread). Returns true if anything changed. `choose_pitch` is the
// SEARCHED alternative-cost choice (SearchPitch): given Y's state and the candidates (one per name), the card to exile.
bool ApplyResponses(GameState& st, const RespCtx& r,
                    const std::function<int(const GameState&, const std::vector<int>&)>& choose_pitch)
{
    bool changed = false;
    int spend = r.wave_spent;
    for (Permanent& p : st.battlefield)
    {
        if (spend <= 0) { break; }
        if (p.controller_index != 0 || p.fade_counters <= 0 || p.card.m_name.str().rfind("Parallax Wave", 0) != 0) { continue; }
        const int u = std::min(spend, p.fade_counters);
        p.fade_counters -= u;
        spend -= u;
        changed = true;
    }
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
    std::vector<int> casting;
    for (const RespCtx::Fov& f : r.fov_cast) { casting.push_back(f.card); }
    for (const RespCtx::Fov& f : r.fov_cast)
    {
        if (f.pitched)
        {
            // Chosen with this Force already out of the hand, on the state the earlier casts of the window changed (a
            // sequential decomposition of a joint choice; two pitched Forces in one window are rare). The Forces still
            // to be cast are not candidates.
            const Card* c = take(f.card, me.graveyard);
            if (c == nullptr) { continue; }
            changed = true;
            const std::vector<int> cands = PitchCandidates(st, casting);
            const int pick = cands.empty() ? 0 : (cands.size() == 1 ? cands[0] : choose_pitch(st, cands));
            std::vector<Card> ex;
            if (pick != 0 && take(pick, ex) != nullptr)
            {
                if (r.log)
                {
                    std::fprintf(stderr, "[duel-resp] job=%s gi=%d force of vigor pitched %s (of %zu names)\n", r.job,
                                 r.gi, ex.back().m_name.str().c_str(), cands.size());
                }
                for (Card& x : ex) { st.exile.push_back(std::move(x)); }
            }
            continue;
        }
        const Card* c = take(f.card, me.graveyard);
        if (c == nullptr) { continue; }
        changed = true;
        if (const CardDefinition* d = CardDatabase::Instance().LookupCached(*c))
        {
            ManaPool pool = AvailableManaPool(st);
            TapForCostSharedOnce(st, d->card.m_mana_cost, /*for_creature=*/false, 0, &pool, /*honor_legacy_cco=*/false);
        }
    }
    return changed;
}

long long ThisThreadCpuUs();

ctrlblock::Plan BlockHook(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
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
    ctrlblock::Plan p = SearchBlocks(s, atk_idx, exalted_bonus, declared_n, c.unlimited, c.log ? &info : nullptr, &bs,
                                     &c.prune);
    c.pruned += bs.pruned;
    c.cpu_us += ThisThreadCpuUs() - c0;
    c.cands += bs.cands;
    if (bs.chosen != bs.rule_at) { c.deviated = true; }
    ++c.searched;
    if (c.log)
    {
        std::fprintf(stderr, "[duel-block] job=%s gi=%d attacker=%s round=%d %s\n", c.job, c.gi, c.attacker,
                     s.turn_number, info.c_str());
    }
    return p;
}

struct Side
{
    const SideConfig* cfg = nullptr;
    PooledThread thread;
    std::optional<AIEngine> ai;
    std::optional<GameEngine> engine;
    GameLogger log{ /*digest_only=*/true };
    GameState st;
    Given given;
    BlockCtx block;   // used when the OTHER side attacks into this one -- registered on the attacker's thread
    TrickList tricks;   // this deck's possible combat tricks (its decklist; the block prune's public information)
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
    long long cpu0 = 0;           // the side thread's CPU when this duel began (a pooled thread carries earlier duels')
    std::string hand;
    int mull = 0;
    long long mull_cpu_us = 0;
    long long la_calls = 0, la_cands = 0;   // CPU of a shared mulligan this duel computed on the helper thread
    long long la_pruned = 0;
    std::string last_foreign_sig;   // this side's view of the other at the end of its last turn
    bool msgs_since_turn = false;
    bool last_block_deviated = false;
    bool abandoned = false;
    RespCtx resp;           // this side's responses on the OTHER side's turn (used on the other side's thread)
    int rsp_wave = 0, rsp_fov = 0;
    long long la_wave = 0, dev_added = 0, dev_alt_used = 0;
    int fov_w[3] = { 0, 0, 0 };    // Force of Vigor casts per window (cycle, declare attackers, end step)
    int fov_windows = 0;           // Force of Vigor windows searched
    long long fov_scored = 0, fov_cpu_us = 0;
    long long fov_cpu_x_us = 0, fov_cpu_y_us = 0, fov_cpu_pitch_us = 0;   // the scorer's CPU by part (instrumentation)
    int pitch_n = 0;               // searched Force of Vigor pitches (SearchPitch)
    // LANDS (diagnostic, the [duel-cost] line's lands=): per own turn "<turn>:<codes>", one code per land that entered
    // in the turn (b basic, s shock, o other), suffixed f when a fetchland was cracked that turn; an end-of-opponent's-
    // turn crack adds "<turn>:x<code>" (the turn it precedes). xc = those cracks / held-on (the search kept holding) /
    // their search CPU (SearchFetchCrack).
    std::string lands;
    int xc = 0, xc_hold = 0;
    long long xc_cpu_us = 0;
    std::vector<int> xc_held;   // fetches the search held on at this end of turn (not asked again in the same window)
    // The defender's own Vexing Devil reasons (SpellEffects.h DuelDefenderLetsDevilThrough), read on this side's thread
    // before the other side's turn.
    int devil_removal = 0;
    bool devil_soon = false;
    int pitch_ties = 0;            // candidates tied with the best on alive / won / DefenderLeaf (the resources key's cases)
    long long pitch_cpu_us = 0;
    int dev_n = 0;          // forecasts of the other side made for this side
    long long dev_cpu_us = 0;
};

// The per-job thread-local settings a batch worker sets before building an engine, set on the side's own thread.
void InstallThreadSettings(const SideConfig& c)
{
    valuearm::t_arm = c.arm;
    heurarm::t_arm  = c.flags;
    gamesetup::t_setup = gamesetup::Setup{};
    gamesetup::t_setup.starting_life = c.starting_life;
    decknumbering::Clear();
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

bool SideLost(const GameState& s) { return s.player_lost_on_draw || s.players[0].HasLost(); }

// The other side's public state as held in `s` (controller-1 permanents + player 1's life / poison), with tapped
// flags normalised away: a canonical string for the skippable-re-solve identity test.
std::string ForeignSig(const GameState& s)
{
    std::vector<std::string> ps;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        char buf[160];
        std::snprintf(buf, sizeof buf, "%d:%d/%d:%llx:%d", p.card.m_number, p.card.m_power, p.card.m_toughness,
                      static_cast<unsigned long long>(p.card.m_keyword_mask), p.damage);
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
        InstallThreadSettings(c);
        const int sgi = c.game_index >= 0 ? c.game_index : gi;
        GameState st = GoldFishRunner::SetupGame(*c.deck, c.seed, sgi);
        GoldFishRunner::PopulateOpponentSpawns(st, sgi);
        if (force_play >= 0) { st.on_the_play = force_play != 0; }
        {
            AIEngine ai(*c.profile, c.depth, c.budget_ms);
            ai.SetSearchPostCombat(c.second_main);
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
ctrlblock::Plan CaptureHook(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                            void* ctx)
{
    Capture& c = *static_cast<Capture*>(ctx);
    const ctrlblock::Plan plan = s.ctrl_block == 0 ? ctrlblock::Plan{ std::vector<std::vector<int>>(atk_idx.size()) }
                                                   : ctrlblock::RulePlan(s, atk_idx);
    if (c.ft != nullptr)
    {
        c.ft->had_combat = true;
        c.ft->combat = Snapshot(s);
        for (int i : atk_idx) { c.ft->attackers.push_back(kProjBase + s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        GameState probe = s;
        RevealLogPause pause;
        ctrlblock::ForcePlanForTest(&plan);
        ResolveCombatDamage(probe, atk_idx, exalted_bonus, /*collect_descs=*/false, declared_n);
        ctrlblock::ForcePlanForTest(nullptr);
        c.combat_dmg += s.players[1].life - probe.players[1].life;
    }
    return plan;
}

// One forecast game: `turns` turns of Y from `st` (X's board projected in), its hidden zones determinised with `seed`,
// played by a COPY of Y's engine `yai` at Y's settings. Runs on the CALLER's thread, which must be a scratch thread
// prepared as MakeForecast prepares one (InstallThreadSettings + the goldfish setup's side effects); its per-game
// caches are cleared first, as at any game start. The copy's opponent (X) is passive: X's board as it stands.
static std::vector<ForecastTurn> PlayForecast(const SideConfig& ycfg, const AIEngine& yai, GameState st, int turns,
                                              std::uint64_t seed, long long abandon_units)
{
    std::vector<ForecastTurn> out;
    AIEngine ai(yai);
    ai.SetLogger(nullptr);
    ai.DropCommittedLineForCtrlInject();
    // TURN BUDGET (SideConfig::turn_budget_ms) is Y's OWN in-duel budget; the other side's model of Y keeps
    // Y's budget_ms, so a turn-budget pair isolates Y's own decisions.
    if (ycfg.turn_budget_ms >= 0) { ai.SetSearchSettings(ycfg.depth, ycfg.budget_ms); }
    Determinise(st, 0, seed);
    TurnSolver::ClearPerGameCaches();
    GameEngine eng(ai);
    GameLogger lg{ /*digest_only=*/true };
    lg.StartGame(std::string(), 0, std::string(), seed, {});
    eng.SetLogger(&lg);
    gamework::Begin(abandon_units);
    Capture cap;
    ctrlblock::SetDuelBlockHook(&st, &CaptureHook, &cap);
    for (int k = 0; k < turns; ++k)
    {
        ForecastTurn ft;
        cap.ft = &ft;
        cap.combat_dmg = 0;
        const int life0 = st.players[1].life;
        eng.RunDuelTurn(st);
        cap.ft = nullptr;
        ft.end = Snapshot(st);
        ft.burn = std::max(0, life0 - st.players[1].life - cap.combat_dmg);
        out.push_back(std::move(ft));
        st.proven_no_win = false;
        if (SideLost(st) || OpponentHasLost(st) || gamework::Abandoned()) { break; }
    }
    ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
    gamework::End();
    eng.SetLogger(nullptr);
    return out;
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

// LAZY COUNTERFACTUALS (DuelChannel.h ForecastAlt; MTG_DUEL_ALT_LAZY, DEFAULT ON, =0 restores the eager loop).
static bool AltLazyOn() { static const bool v = EnvOn("MTG_DUEL_ALT_LAZY", true); return v; }

// Y's next `turns` turns, played by a COPY of Y's engine at Y's settings on a COPY of Y's state whose hidden zones are
// one seeded determinisation, on a scratch thread (Y's own thread-local caches are never touched; the scratch thread's
// per-game caches are cleared first, as at any game start). The copy's opponent (X) is passive: X's board as it stands.
// `lazy_cpu_us` receives the CPU of the counterfactuals computed later, on first read (X's thread adds it there).
Forecast MakeForecast(const Side& Y, const PublicView& yv, const PublicView& xv, int base_turn, int turns,
                      std::uint64_t seed, long long abandon_units, int gi, bool with_alt, long long& cpu_us,
                      long long* lazy_cpu_us)
{
    Forecast fc;
    fc.base_turn = base_turn;
    for (const PubPerm& pp : yv.perms) { fc.start.push_back(pp.perm.card.m_number); }
    PooledThread f;
    f.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        PrepareForecastThread(*Y.cfg, gi);
        GameState st0 = Y.st;
        Project(st0, xv);   // X's board and life as they stand now (Y.st still holds X as of Y's last turn)
        // One forecast: Y's next `turns` turns from `st`, the hidden zones determinised with `seed` (the same seed for
        // the counterfactuals below: common random numbers, so they differ from the main one only by the removal).
        fc.turns = PlayForecast(*Y.cfg, *Y.ai, st0, turns, seed, abandon_units);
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
            if (AltLazyOn()) { yai = std::make_shared<const AIEngine>(*Y.ai); }
            for (std::size_t i = 0; i < st0.battlefield.size(); ++i)
            {
                const Permanent& p = st0.battlefield[i];
                if (p.controller_index != 0 || p.card.IsLand()) { continue; }
                if ((p.card.IsCreature() || p.is_animated) && (!burns || p.is_token)) { continue; }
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
                    const SideConfig* ycfg = Y.cfg;
                    fa.ready = false;
                    fa.make = [ycfg, yai, alt_st, turns, seed, abandon_units, gi, lazy_cpu_us]()
                    {
                        std::vector<ForecastTurn> out;
                        PooledThread t;
                        t.Run([&]
                        {
                            const long long l0 = ThisThreadCpuUs();
                            PrepareForecastThread(*ycfg, gi);
                            out = PlayForecast(*ycfg, *yai, *alt_st, turns, seed, abandon_units);
                            TurnSolver::ClearPerGameCaches();
                            if (lazy_cpu_us != nullptr) { *lazy_cpu_us += ThisThreadCpuUs() - l0; }
                        });
                        return out;
                    };
                }
                else { fa.turns = PlayForecast(*Y.cfg, *Y.ai, std::move(alt), turns, seed, abandon_units); }
                fc.alt.push_back(std::move(fa));
            }
        }
        TurnSolver::ClearPerGameCaches();
        cpu_us = ThisThreadCpuUs() - c0;
    });
    return fc;
}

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
    std::fprintf(stderr, "[fov-dump] job=%s gi=%d %s turn=%d life=%d/%d gy=%zu lib=%zu bf=[%s] hand=[%s]\n", r.job, r.gi, tag,
                 s.turn_number, m.life, o.life, m.graveyard.size(), m.library.size(), bf.c_str(), hand.c_str());
}

FovScore FovForecast(RespCtx& r, GameState& probe, int resume, bool cast, int det)
{
    FovScore out;
    static const bool s_dump = EnvOn("MTG_FOV_DUMP");
    const SideConfig& xc = *r.x_cfg;
    const SideConfig& yc = *r.y_cfg;
    const int gi = r.gi;
    RespCtx pay;
    pay.wave_spent = r.wave_spent;
    pay.fov_cast = r.fov_cast;
    if (cast)
    {
        bool pitched = false;
        (void)FovPayable(r, pitched);
        pay.fov_cast.push_back(RespCtx::Fov{ r.fov.back(), pitched, 0 });
    }
    // Each side's forecast engine searches at the window's price (FovForecastMs) of its model budget (budget_ms).
    const int x_ms = FovForecastMs(r, xc.budget_ms), y_ms = FovForecastMs(r, yc.budget_ms);
    // The plies (FovForecastSchedule): the rest of X's turn, then Y, X, ..., Y (manifest "fov_window_turns" Y turns),
    // then X once more when the window closes on X's turn (manifest "fov_window_close": "opp").
    const std::string sched = FovForecastSchedule(yc.fov_turns, yc.fov_close_opp);
    const int kPlies = static_cast<int>(sched.size()) - 1;
    GameState xs = probe;
    Given xg = *r.x_given;
    std::optional<GameState> ys;
    Given yg;
    std::vector<Msg> msgs;
    PublicView xv, yv;
    std::optional<AIEngine> xai, yai;
    std::optional<GameEngine> xe, ye;
    // MTG_FOV_DUMP_LOG=1 (diagnostic, log only): X's forecast plies keep a full log; each X ply's actions print.
    static const bool s_dump_log = EnvOn("MTG_FOV_DUMP_LOG");
    GameLogger xlg{ /*digest_only=*/!s_dump_log }, ylg{ /*digest_only=*/true };
    std::size_t x_lines = 0;
    auto x_log = [&](const char* tag)
    {
        if (!s_dump_log) { return; }
        const std::vector<std::string> l = xlg.ActionLines();
        for (std::size_t i = x_lines; i < l.size(); ++i)
        { std::fprintf(stderr, "[fov-log] gi=%d %s %s %s\n", r.gi, cast ? "cast" : "pass", tag, l[i].c_str()); }
        x_lines = l.size();
    };
    Capture xcap, ycap;
    int y_lost = 0, won = 0;
    bool stop = false;
    long long xcpu = 0, ycpu = 0;
    auto x_after = [&](int ply)
    {
        if (OpponentHasLost(xs)) { y_lost = 1; }
        else if (SideLost(xs)) { won = kPlies - ply; }
        stop = stop || y_lost != 0 || won != 0 || gamework::Abandoned();
    };
    PooledThread fx, fy;
    fx.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        PrepareForecastThread(xc, gi);
        xai.emplace(*r.x_ai);
        xai->SetLogger(nullptr);
        xai->DropCommittedLineForCtrlInject();
        xai->SetSearchSettings(xc.depth, x_ms);
        TurnSolver::ClearPerGameCaches();
        xe.emplace(*xai);
        xlg.StartGame(std::string(), 0, std::string(), xc.seed, {});
        xe->SetLogger(&xlg);
        gamework::Begin(r.abandon_units);
        ctrlblock::SetDuelBlockHook(&xs, &CaptureHook, &xcap);
        if (resume != static_cast<int>(GameEngine::ResumeAt::NewTurn) && !SideLost(xs) && !OpponentHasLost(xs))
        {
            // The rest of the current turn only: PlayOutFrom finishes it from `resume`, then stops at once.
            xe->SetStopAfterTurn(xs.turn_number);
            (void)xe->PlayOutFrom(xs, r.max_turns, static_cast<GameEngine::ResumeAt>(resume));
            xe->SetStopAfterTurn(0);
        }
        xs.proven_no_win = false;   // a goldfish proof was made against a passive opponent
        msgs = Diff(xs, xg, xc.channel);
        xv = Snapshot(xs);
        x_after(0);
        if (s_dump) { FovDump(r, cast ? "cast x0" : "pass x0", xs, 0); }
        x_log("x0");
        xcpu += ThisThreadCpuUs() - c0;
    });
    fy.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        PrepareForecastThread(yc, gi);
        ys.emplace(*r.y_st);
        (void)ApplyResponses(*ys, pay, [&r](const GameState& s, const std::vector<int>& cands)
                             { return FovPitch(r, s, cands); });
        Apply(*ys, msgs);
        ys->players[0].library.Shuffle(FovDetSeed(r.win_seed, det) ^ 0x5953454544ull);
        yai.emplace(*r.y_ai);
        yai->SetLogger(nullptr);
        yai->DropCommittedLineForCtrlInject();
        yai->SetSearchSettings(yc.depth, y_ms);
        TurnSolver::ClearPerGameCaches();
        ye.emplace(*yai);
        ylg.StartGame(std::string(), 0, std::string(), yc.seed, {});
        ye->SetLogger(&ylg);
        gamework::Begin(r.abandon_units);
        ctrlblock::SetDuelBlockHook(&*ys, &CaptureHook, &ycap);
        ycpu += ThisThreadCpuUs() - c0;
    });
    const int kTurns = std::max(1, yc.fov_turns);
    bool closed_on_x = false;   // the schedule's closing X ply ran ("fov_window_close": "opp")
    for (int k = 0; k < kTurns && !stop; ++k)
    {
        fy.Run([&]
        {
            const long long c0 = ThisThreadCpuUs();
            yg = Project(*ys, xv);
            yai->DropCommittedLineForCtrlInject();   // the other side acted since any line was committed
            ye->RunDuelTurn(*ys);
            ys->proven_no_win = false;
            msgs = Diff(*ys, yg, yc.channel);
            yv = Snapshot(*ys);
            if (SideLost(*ys)) { y_lost = 1; }
            else if (OpponentHasLost(*ys)) { won = kPlies - (2 * k + 1); }
            if (s_dump) { FovDump(r, k == 0 ? "y1" : k == 1 ? "y2" : "y3+", *ys, 0); }
            stop = stop || y_lost != 0 || won != 0 || gamework::Abandoned();
            ycpu += ThisThreadCpuUs() - c0;
        });
        if (stop || 2 * k + 2 > kPlies) { break; }   // the schedule's next ply is X's, if it has one
        fx.Run([&]
        {
            const long long c0 = ThisThreadCpuUs();
            Apply(xs, msgs);
            xg = Project(xs, yv);
            xai->DropCommittedLineForCtrlInject();
            xe->RunDuelTurn(xs);
            xs.proven_no_win = false;
            msgs = Diff(xs, xg, xc.channel);
            xv = Snapshot(xs);
            x_after(2 * k + 2);
            if (s_dump) { FovDump(r, k == 0 ? "x1" : k == 1 ? "x2" : "x3+", xs, 0); }
            x_log(k == 0 ? "x1" : "x2+");
            xcpu += ThisThreadCpuUs() - c0;
        });
        closed_on_x = 2 * k + 2 == kPlies;
        if (stop && !closed_on_x) { break; }
        fy.Run([&] { const long long c0 = ThisThreadCpuUs(); Apply(*ys, msgs); ycpu += ThisThreadCpuUs() - c0; });
        if (stop) { break; }
    }
    fy.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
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
        ycpu += ThisThreadCpuUs() - c0;
    });
    fx.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
        gamework::End();
        xe->SetLogger(nullptr);
        xe.reset();
        xai.reset();
        TurnSolver::ClearPerGameCaches();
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
int SearchPitch(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, const std::vector<int>& cands,
                std::uint64_t seed, long long abandon_units, int gi, bool pitch_res, int& pitch_ties, long long& cpu_us)
{
    int best_card = cands.empty() ? 0 : cands[0];
    PooledThread f;
    f.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        InstallThreadSettings(ycfg);
        {
            const int sgi = ycfg.game_index >= 0 ? ycfg.game_index : gi;
            GameState scratch = GoldFishRunner::SetupGame(*ycfg.deck, ycfg.seed, sgi);
            GoldFishRunner::PopulateOpponentSpawns(scratch, sgi);
        }
        bool have = false;
        int best_won = 0;   // 0 = not won; else kPitchTurns + 1 - (turn of the win): higher is better
        int best_alive = 0;
        long long best_res = 0;
        LeafScore best;
        for (int cand : cands)
        {
            GameState g = st;
            Player& me = g.players[0];
            for (std::size_t i = 0; i < me.hand.size(); ++i)
            {
                if (me.hand[i].m_number != cand) { continue; }
                g.exile.push_back(me.hand[i]);
                me.hand.erase(me.hand.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
            me.library.Shuffle(seed);
            AIEngine ai(yai);
            ai.SetLogger(nullptr);
            ai.DropCommittedLineForCtrlInject();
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
            if (better) { have = true; best_alive = alive; best_won = won; best = sc; best_card = cand; best_res = res; }
        }
        TurnSolver::ClearPerGameCaches();
        cpu_us = ThisThreadCpuUs() - c0;
    });
    return best_card;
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

// THE END-OF-OPPONENT'S-TURN CRACK (the USER's timing model, 2026-12-05: "Except for with the fetch, we cannot react on
// this decision at instant speed."). A fetch our line did not need is held (DuelLandTimingFold) and cracked here, at
// the end of the opponent's turn, into a TAPPED land. WHICH land is SEARCHED: each target of the fetch's list (the
// t_fetch_mode arm: searched / top1 / basic, OnPlayFetchCandidates + NarrowOnPlayFetch) and HOLDING ON (last: "do
// nothing" is always an option) is applied to a COPY of our state, our library is shuffled on the copy with ONE seed
// shared by all candidates (our next draw is unknown -- the real shuffle is never read), and our next kCrackTurns turns
// are played by a COPY of our engine at our settings on a scratch thread. Scored as SearchPitch scores: a loss lowest,
// a win highest (earlier better), else DefenderLeaf, then the nonland mana value we put onto the battlefield (the
// colour a target gives is spent on spells); remaining ties keep the earlier candidate (the provider's order).
constexpr int kCrackTurns = 1;
int SearchFetchCrack(const Side& X, const GameState& st, int num, const std::vector<std::string>& cands,
                     std::uint64_t seed, long long abandon_units, int gi, long long& cpu_us)
{
    int best_i = 0;
    PooledThread f;
    f.Run([&]
    {
        const long long c0 = ThisThreadCpuUs();
        InstallThreadSettings(*X.cfg);
        {
            const int sgi = X.cfg->game_index >= 0 ? X.cfg->game_index : gi;
            GameState scratch = GoldFishRunner::SetupGame(*X.cfg->deck, X.cfg->seed, sgi);
            GoldFishRunner::PopulateOpponentSpawns(scratch, sgi);
        }
        duelhook::t_land_life = X.cfg->land_life;
        duelhook::t_fetch_mode = X.cfg->fetch_mode;
        bool have = false;
        int best_won = 0, best_alive = 0;
        long long best_res = 0;
        LeafScore best;
        for (std::size_t ci = 0; ci <= cands.size(); ++ci)
        {
            GameState g = st;
            if (ci < cands.size()) { CrackHeldFetch(g, num, cands[ci]); }
            g.players[0].library.Shuffle(seed);
            AIEngine ai(*X.ai);
            ai.SetLogger(nullptr);
            ai.DropCommittedLineForCtrlInject();
            TurnSolver::ClearPerGameCaches();
            int won = 0, alive = 1;
            {
                GameEngine eng(ai);
                GameLogger lg{ /*digest_only=*/true };
                lg.StartGame(std::string(), 0, std::string(), seed, {});
                eng.SetLogger(&lg);
                gamework::Begin(abandon_units);
                for (int k = 0; k < kCrackTurns; ++k)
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
            GameState v = g;
            v.active_player_index = 1;   // DefenderLeaf scores the non-active player: us (player 0)
            const LeafScore sc = DefenderLeaf(v);
            long long res = 0;
            for (const Permanent& p : g.battlefield)
            { if (p.controller_index == 0 && !p.card.IsLand()) { res += p.card.m_mana_cost.ManaValue(); } }
            const bool tie_leaf = !(best < sc) && !(sc < best);
            const bool better = !have || alive > best_alive
                             || (alive == best_alive && (won > best_won || (won == best_won
                                 && (best < sc || (tie_leaf && res > best_res)))));
            if (better)
            {
                have = true; best_alive = alive; best_won = won; best = sc; best_res = res;
                best_i = static_cast<int>(ci);
            }
        }
        duelhook::t_land_life = false;
        duelhook::t_fetch_mode = 0;
        TurnSolver::ClearPerGameCaches();
        cpu_us = ThisThreadCpuUs() - c0;
    });
    return best_i;   // == cands.size(): hold on
}

void EndOfTurnFetchCracks(Side& X, int round, const DuelConfig& cfg, int gi)
{
    for (int guard = 0; guard < 8; ++guard)
    {
        int num = 0;
        std::vector<std::string> cands;
        GameState snap;
        bool any = false;
        X.thread.Run([&]
        {
            const GameState& st = X.st;
            if (st.players[0].life <= 1) { return; }   // paying the 1 life would lose
            for (const Permanent& p : st.battlefield)
            {
                if (p.controller_index != 0 || p.card.m_number <= 0) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (d == nullptr || !InstantFetch(*d) || LandNonManaAbilitiesSuppressed(st)) { continue; }
                // Held on by an earlier search this turn: not asked again.
                if (std::find(X.xc_held.begin(), X.xc_held.end(), p.card.m_number) != X.xc_held.end()) { continue; }
                cands = OnPlayFetchCandidates(st, 0, *d);
                NarrowOnPlayFetch(st, 0, *d, cands);
                if (cands.empty()) { continue; }
                num = p.card.m_number;
                any = true;
                snap = st;
                return;
            }
        });
        if (!any) { break; }
        long long c = 0;
        const std::uint64_t seed = (X.cfg->seed * 0xC2B2AE3D27D4EB4Full) ^ (static_cast<std::uint64_t>(round) << 24)
                                 ^ static_cast<std::uint64_t>(num);
        const int pick = SearchFetchCrack(X, snap, num, cands, seed, cfg.abandon_units, gi, c);
        X.xc_cpu_us += c;
        if (pick >= static_cast<int>(cands.size()))
        {
            ++X.xc_hold;
            X.xc_held.push_back(num);
            continue;
        }
        std::string code;
        X.thread.Run([&]
        {
            const std::size_t n0 = X.st.battlefield.size();
            if (!CrackHeldFetch(X.st, num, cands[static_cast<std::size_t>(pick)])) { return; }
            const Permanent& q = X.st.battlefield.back();
            const CardDefinition* d = X.st.battlefield.size() >= n0 ? CardDatabase::Instance().LookupCached(q.card)
                                                                    : nullptr;
            code = d == nullptr ? "?" : IsBasicLandCard(*d) ? "b" : d->params.etb_pay_life_to_untap > 0 ? "s" : "o";
        });
        ++X.xc;
        X.lands += (X.lands.empty() ? "" : ",") + std::to_string(X.st.turn_number + 1) + ":x" + code;
        if (cfg.log)
        {
            std::fprintf(stderr, "[duel-resp] job=%s gi=%d by=%s round=%d end-of-turn crack %s -> %s (of %zu)\n",
                         cfg.job, gi, X.cfg->name.c_str(), round, std::to_string(num).c_str(),
                         cands[static_cast<std::size_t>(pick)].c_str(), cands.size());
        }
    }
    X.xc_held.clear();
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

DuelResult RunDuel(const DuelConfig& cfg)
{
    DuelResult res;
    Side A, B;
    A.cfg = &cfg.a;
    B.cfg = &cfg.b;
    const int gi = cfg.game_index;
    auto setup = [&](Side& x, int force_play)
    {
        x.thread.Run([&]
        {
            x.cpu0 = ThisThreadCpuUs();   // MTG_DUEL_THREAD_POOL: the thread may have played earlier duels
            const SideConfig& c = *x.cfg;
            InstallThreadSettings(c);
            const int sgi = c.game_index >= 0 ? c.game_index : gi;
            // The GOLDFISH setup, exactly as the side's solo game (and its control-mode cell) has it: the mulligan
            // below then plays its bottoming playouts against the same passive opponent, so each side keeps the same
            // hand and library order as in its cached game (the spec's pairing contract, 2.6). The duel state is
            // prepared only after the mulligan.
            x.st = GoldFishRunner::SetupGame(*c.deck, c.seed, sgi);
            GoldFishRunner::PopulateOpponentSpawns(x.st, sgi);
            if (force_play >= 0) { x.st.on_the_play = force_play != 0; }
            x.ai.emplace(*c.profile, c.depth, c.budget_ms);
            x.ai->SetSearchPostCombat(c.second_main);
            x.engine.emplace(*x.ai);
            x.tricks = TricksOf(c.deck->mainboard);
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
        if (!c.share_key.empty() && !cfg.trace_dir.empty())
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
                AttachProfile(x.st, *c.profile);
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
            }
            for (const Card& h : x.st.players[0].hand) { x.hand += (x.hand.empty() ? "" : ",") + std::to_string(h.m_number); }
            // TURN BUDGET (SideConfig::turn_budget_ms): the in-duel search budget, set after the mulligan.
            if (c.turn_budget_ms >= 0) { x.ai->SetSearchSettings(c.depth, c.turn_budget_ms); }
            PrepareDuelState(x.st);
            x.start_life = x.st.players[0].life;
            if (c.race)
            {
                // After the mulligan (its bottoming playouts are goldfish games): from here on, this thread's
                // lookahead lets the projected opponent attack.
                t_lookahead = LookaheadCfg{};
                t_lookahead.unlimited = c.PlayBudgetMs() == 0;
                t_lookahead.blocks = c.blocks;
                if (c.block_prune) { t_lookahead.prune = BlockPrune{ &other_tricks, &x.tricks }; }
                t_lookahead.respond = c.respond;
                duelhook::t_opp_combat = &LookaheadOpponentCombat;
            }
            // After the mulligan (its bottoming playouts are goldfish games): the duel's own switches.
            duelhook::t_land_life = c.land_life;
            duelhook::t_fetch_mode = c.fetch_mode;
            duelhook::t_vexing_defender = c.vexing_defender;
            x.setup_cpu_us = ThisThreadCpuUs() - x.cpu0 + computed_cpu;
            x.mull_cpu_us = computed_cpu;
        });
    };
    begin(A, -1);
    begin(B, res.a_on_play ? 0 : 1);

    Side& first  = res.a_on_play ? A : B;
    Side& second = res.a_on_play ? B : A;
    auto name = [&](const Side& x) { return x.cfg->name.c_str(); };
    auto finish = [&](Side& x)
    {
        x.thread.Run([&]
        {
            x.units = gamework::Used();
            x.abandoned = x.abandoned || gamework::Abandoned();
            gamework::End();
            x.engine->SetLogger(nullptr);
            x.la_calls = t_lookahead.calls;
            x.la_cands = t_lookahead.cands;
            x.la_pruned = t_lookahead.pruned;
            x.la_wave = t_lookahead.wave_used;
            x.dev_added = t_lookahead.dev_added;
            x.dev_alt_used = t_lookahead.dev_alt_used;
            duelhook::t_opp_combat = nullptr;
            duelhook::t_land_life = false;
            duelhook::t_fetch_mode = 0;
            duelhook::t_vexing_defender = false;
            t_lookahead = LookaheadCfg{};
            // The side thread's CPU since this duel began (cpu0: a pooled thread carries its earlier duels' CPU).
            x.cpu_us = ThisThreadCpuUs() - x.cpu0 + x.mull_cpu_us + x.dev_cpu_us + x.pitch_cpu_us + x.xc_cpu_us + x.fov_cpu_us;
        });
    };
    int round = 0;
    bool over = false;
    for (round = 1; round <= cfg.max_turns && !over; ++round)
    {
        for (Side* xp : { &first, &second })
        {
            Side& X = *xp;
            Side& Y = (xp == &A) ? B : A;
            // Y's public state into X's view.
            PublicView pv;
            Y.resp.Reset();
            Y.thread.Run([&]
            {
                pv = Snapshot(Y.st);
                if (Y.cfg->respond) { ReadResources(Y.st, Y.resp); }
                if (Y.cfg->respond && !Y.resp.fov.empty())
                {
                    // The window scorer's copies of Y (FovForecast): made here, on Y's thread; the engine copy is
                    // released on Y's thread after X's turn.
                    Y.resp.y_st = std::make_shared<const GameState>(Y.st);
                    Y.resp.y_ai = std::make_shared<const AIEngine>(*Y.ai);
                }
                DevilDefenderReasons(Y.st, Y.devil_removal, Y.devil_soon);
            });
            // THE END OF Y'S TURN in X's state (X's held fetches crack now, into tapped lands: the timing model).
            if (X.cfg->land_life && round > 1) { EndOfTurnFetchCracks(X, round, cfg, gi); }
            // DEVELOPMENT FORECAST of Y for X's lookahead (before pv's life is replaced: the forecast reads Y's state).
            std::optional<Forecast> fc;
            if (X.cfg->race && X.cfg->develop)
            {
                const std::uint64_t fseed = (Y.cfg->seed * 0x9E3779B97F4A7C15ull) ^ (static_cast<std::uint64_t>(round) << 32)
                                          ^ (&X == &A ? 0x51ull : 0xA7ull);
                long long fcpu = 0;
                PublicView xv;
                X.thread.Run([&] { xv = Snapshot(X.st); });
                xv.life = ViewLife(X);
                fc.emplace(MakeForecast(Y, pv, xv, X.st.turn_number + 1, X.cfg->develop_turns, fseed, cfg.abandon_units,
                                        gi, X.cfg->develop_alt, fcpu, &X.dev_cpu_us));
                ++X.dev_n;
                X.dev_cpu_us += fcpu;
                if (cfg.log)
                {
                    std::string fl;
                    for (const ForecastTurn& ft : fc->turns)
                    {
                        fl += " [burn=" + std::to_string(ft.burn) + " atk=" + std::to_string(ft.attackers.size())
                            + " perms=" + std::to_string(ft.end.perms.size()) + "]";
                    }
                    for (const ForecastAlt& fa : fc->alt)
                    {
                        int b = 0;
                        for (const ForecastTurn& ft : fa.Turns()) { b += ft.burn; }   // (the log forces a lazy one)
                        fl += " alt#" + std::to_string(fa.num - kProjBase) + ":burn=" + std::to_string(b);
                    }
                    std::fprintf(stderr, "[duel-dev] job=%s gi=%d round=%d by=%s life=%d turns=%zu%s\n", cfg.job, gi,
                                 round, name(X), xv.life, fc->turns.size(), fl.c_str());
                }
            }
            pv.life = ViewLife(Y);
            Y.resp.block = &Y.block;
            Y.resp.real = &X.st;
            Y.resp.seed = Y.cfg->seed ^ (X.cfg->seed << 1) ^ static_cast<std::uint64_t>(gi);
            Y.resp.log = cfg.log;
            Y.resp.job = cfg.job;
            Y.resp.gi = gi;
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
            Y.block.mode = Y.cfg->blocks;
            Y.block.log = cfg.log;
            Y.block.job = cfg.job;
            Y.block.gi = gi;
            Y.block.attacker = name(X);
            Y.block.prune = Y.cfg->block_prune ? BlockPrune{ &X.tricks, &Y.tricks } : BlockPrune{};
            std::vector<Msg> msgs;
            std::vector<std::string> notes;
            bool x_lost = false, x_won = false;
            X.thread.Run([&]
            {
                X.given = Project(X.st, pv);
                // The attacker's lookahead models the defender's blocks (RulePlan) only when the defender blocks at
                // all; with blocks off nothing blocks, in the lookahead and at the real combat (ctrl_block 0).
                X.st.ctrl_block = Y.cfg->blocks == Blocks::None
                                ? std::uint8_t{ 0 }
                                : static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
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
                if (fc)
                {
                    // The forecast changes what the lookahead's opponent turns do without changing the state, so no
                    // per-game cache entry made under the previous turn's forecast may be read under this one.
                    TurnSolver::ClearPerGameCaches();
                    t_lookahead.forecast = &*fc;
                }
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
                duelhook::t_devil = duelhook::DevilDefender{ &X.st, Y.devil_removal, Y.devil_soon };
                X.engine->RunDuelTurn(X.st);
                duelhook::t_devil = duelhook::DevilDefender{};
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
                t_lookahead.forecast = nullptr;
                t_resp = nullptr;
                duelhook::t_combat_response = nullptr;
                duelhook::t_cycle_response = nullptr;
                duelhook::t_end_step_response = nullptr;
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
                msgs = Diff(X.st, X.given, X.cfg->channel, &notes);
                X.last_foreign_sig = ForeignSig(X.st);
                x_lost = X.cfg->life_taken_only ? X.st.player_lost_on_draw : SideLost(X.st);
                x_won = OpponentHasLost(X.st);
            });
            // X's effects on Y, applied in Y's state; Y's committed line is stale if anything changed.
            std::vector<std::string> applied;
            bool y_lost = false;
            Y.thread.Run([&]
            {
                // Y's committed line is dropped at the start of its turn, which comes next (the turn-start drop
                // also classifies the re-solve for the cost line, so it must see the line still queued).
                auto choose_pitch = [&](const GameState& s, const std::vector<int>& cands)
                {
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
                if (ApplyResponses(Y.st, Y.resp, choose_pitch)) { Y.msgs_since_turn = true; }
                Y.resp.y_ai.reset();   // the scorer's copies, released on Y's thread where they were made
                Y.resp.y_st.reset();
                Apply(Y.st, msgs, cfg.log ? &applied : nullptr);
                for (const Msg& m : msgs) { if (m.kind == MsgKind::Life && m.amount < 0) { Y.dmg_in -= m.amount; } }
                if (!msgs.empty()) { Y.msgs_since_turn = true; }
                y_lost = Lost(Y);
            });
            res.msgs += static_cast<int>(msgs.size());
            Y.rsp_wave += Y.resp.wave_spent;
            Y.rsp_fov += static_cast<int>(Y.resp.fov_cast.size());
            for (const RespCtx::Fov& f : Y.resp.fov_cast) { ++Y.fov_w[f.window]; }
            Y.fov_windows += Y.resp.fov_windows;
            Y.fov_scored += Y.resp.fov_scored;
            Y.fov_cpu_us += Y.resp.fov_cpu_us;
            Y.fov_cpu_x_us += Y.resp.fov_cpu_x_us;
            Y.fov_cpu_y_us += Y.resp.fov_cpu_y_us;
            Y.fov_cpu_pitch_us += Y.resp.fov_cpu_pitch_us;
            if (cfg.log)
            {
                std::fprintf(stderr, "[duel-turn] job=%s gi=%d round=%d side=%s life=%d/%d opp_view=%d\n", cfg.job,
                             gi, round, name(X), X.st.players[0].life, Y.st.players[0].life, X.st.players[1].life);
                for (const std::string& m : applied)
                { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, name(X), m.c_str()); }
                for (const std::string& n : notes)
                { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, name(X), n.c_str()); }
                for (const std::string& n : Y.resp.lines)
                { std::fprintf(stderr, "[duel-resp] job=%s gi=%d round=%d by=%s %s\n", cfg.job, gi, round, name(Y), n.c_str()); }
            }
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
        }
    }
    if (!over) { res.round = cfg.max_turns; }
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
        c.fov_windows = x.fov_windows; c.fov_scored = x.fov_scored; c.fov_cpu_us = x.fov_cpu_us;
        for (int w = 0; w < 3; ++w) { c.fov_w[w] = x.fov_w[w]; }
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
    // The engines and states are torn down on their own threads (thread-affine caches in their destructors).
    for (Side* xp : { &A, &B })
    {
        Side& x = *xp;
        x.thread.Run([&] { x.engine.reset(); x.ai.reset(); x.st = GameState{}; });
    }
    return res;
}
}  // namespace duel
