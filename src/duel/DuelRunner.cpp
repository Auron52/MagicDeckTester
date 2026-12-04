// The duel driver. See DuelRunner.h and docs/design/duel-s1-plan.md.
#include "DuelRunner.h"
#include "../ai/AIEngine.h"
#include "../ai/GameWorkMeter.h"
#include "../core/GameEngine.h"
#include "../core/GameLogger.h"
#include "../core/GameSetup.h"
#include "../core/SpellEffects.h"
#include "../runner/GoldFishRunner.h"
#include <condition_variable>
#include <cstdio>
#include <exception>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <algorithm>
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
    bool deviated = false;      // this turn's declaration differed from RulePlan (the attacker's lookahead model)
};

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
    const long long c0 = ThisThreadCpuUs();
    std::string info;
    BlockSearchStats bs;
    ctrlblock::Plan p = SearchBlocks(s, atk_idx, exalted_bonus, declared_n, c.unlimited, c.log ? &info : nullptr, &bs);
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
    SideThread thread;
    std::optional<AIEngine> ai;
    std::optional<GameEngine> engine;
    GameLogger log{ /*digest_only=*/true };
    GameState st;
    Given given;
    BlockCtx block;   // used when the OTHER side attacks into this one -- registered on the attacker's thread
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
    std::string last_foreign_sig;   // this side's view of the other at the end of its last turn
    bool msgs_since_turn = false;
    bool last_block_deviated = false;
    bool abandoned = false;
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
            x.log.StartGame(std::string(), sgi, std::string(cfg.job) + ":" + c.name, c.seed, {});
            x.engine->SetLogger(&x.log);
            gamework::Begin(cfg.abandon_units);
        });
    };
    setup(A, -1);
    res.a_on_play = A.st.on_the_play;
    res.parity_forced = (cfg.a.seed % 2) == (cfg.b.seed % 2);
    setup(B, res.a_on_play ? 0 : 1);

    auto begin = [&](Side& x)
    {
        x.thread.Run([&]
        {
            x.engine->BeginDuelGame(x.st, cfg.max_turns);   // the mulligan, on the goldfish state
            for (const Card& h : x.st.players[0].hand) { x.hand += (x.hand.empty() ? "" : ",") + std::to_string(h.m_number); }
            PrepareDuelState(x.st);
            x.start_life = x.st.players[0].life;
            x.setup_cpu_us = ThisThreadCpuUs();
        });
    };
    begin(A);
    begin(B);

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
            x.cpu_us = ThisThreadCpuUs();   // the side thread lives for this duel only: its whole CPU is the side's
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
            Y.thread.Run([&] { pv = Snapshot(Y.st); });
            pv.life = ViewLife(Y);
            // X's turn: its defender (Y) declares blocks through the hook, which runs on X's thread inside X's real
            // combat (the probe copies are X's states; the score is Y's race leaf on them).
            Y.block.unlimited = Y.cfg->budget_ms == 0;
            Y.block.mode = Y.cfg->blocks;
            Y.block.log = cfg.log;
            Y.block.job = cfg.job;
            Y.block.gi = gi;
            Y.block.attacker = name(X);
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
                const long long u0 = gamework::Used(), c0 = ThisThreadCpuUs(), b0 = Y.block.cpu_us;
                ctrlblock::SetDuelBlockHook(&X.st, &BlockHook, &Y.block);
                X.engine->RunDuelTurn(X.st);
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
                Apply(Y.st, msgs, cfg.log ? &applied : nullptr);
                for (const Msg& m : msgs) { if (m.kind == MsgKind::Life && m.amount < 0) { Y.dmg_in -= m.amount; } }
                if (!msgs.empty()) { Y.msgs_since_turn = true; }
                y_lost = Lost(Y);
            });
            res.msgs += static_cast<int>(msgs.size());
            if (cfg.log)
            {
                std::fprintf(stderr, "[duel-turn] job=%s gi=%d round=%d side=%s life=%d/%d opp_view=%d\n", cfg.job,
                             gi, round, name(X), X.st.players[0].life, Y.st.players[0].life, X.st.players[1].life);
                for (const std::string& m : applied)
                { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, name(X), m.c_str()); }
                for (const std::string& n : notes)
                { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, name(X), n.c_str()); }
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
        c.blk_calls = x.block.calls; c.blk_cands = x.block.cands; c.blk_cpu_us = x.block.cpu_us;   // as DEFENDER
    }
    res.abandoned = res.abandoned || A.abandoned || B.abandoned;
    // The engines and states are torn down on their own threads (thread-affine caches in their destructors).
    for (Side* xp : { &A, &B })
    {
        Side& x = *xp;
        x.thread.Run([&] { x.engine.reset(); x.ai.reset(); x.st = GameState{}; });
    }
    return res;
}
}  // namespace duel
