// THE TWO-PROCESS DUEL (stage 1b of docs/design/duel-references.md; wire: docs/design/duel-protocol-v1.md; plan and
// status: docs/design/duel-proc-split-plan.md). Included at the end of DuelRunner.cpp (inside namespace duel) so it
// shares the in-process duel's anonymous-namespace machinery (Side, BlockHook, MakeForecast, ...) without moving it;
// RunDuel itself is untouched, so the in-process duel stays byte-identical.
//
// SHAPE. One half-turn (`Half`) always runs in the ACTIVE side X's process, against a `Peer` for the responder Y:
//   * LocalPeer  -- Y lives in this process. Direct mode (both sides here, "proc":"peer") installs the in-process
//                   hooks exactly as RunDuel does; it is the refactor's identity check. Scratch mode (X is remote) runs
//                   Y's UNCHANGED hook code on a scratch state imported from X's export (DuelProc.h ImportScratch).
//   * RemotePeer -- Y lives in the other process; every Y operation is a wire call, the hooks are stubs.
// The driver owns side A; the opponent server owns side B. When B is active the driver sends `turn` and answers the
// server's Y operations (nested callbacks) with its LocalPeer of A; when A is active it runs Half with a RemotePeer of
// B. Both processes answer Y operations with the same dispatcher (ServeYOp).
//
// SPLIT: blocks, Vexing Devil, the forecast, combat_response's Wave exiles (Y's CombatResponse on a scratch import, its
// changes replayed on X's real state: ApplyCombatReply), and the annihilator edict (Y's AnnihilatorHook on a scratch
// import: ApplyAnnihReply).
// A Force of Vigor in hand crosses too (combat / cycle / end-step responses: the request carries X's Given, the scorer's
// X engine is a fresh one for Y's model of X: ScratchResponse).
// A WP10 window runs in Y's process (`window`: GenericWindow on a scratch import of X, LocalPeer::Window); X's real hand
// reaches it only through a nested `window_hand` once Y's choice is fixed, and the effect comes back as a self-checked
// state patch (StatePatchOf). A change the patch cannot carry is a GAP (logged, counted in DuelResult::proc_gaps, never
// approximated); a duel with a gap is reported but is not comparable.

// DIAGNOSTIC: the batch job's "fc_diag" (ScratchForecast), read by LocalPeer at construction on the job's thread.
thread_local int t_fc_diag = 0;

namespace
{
using wire::json;

// ---- side setup (RunDuel's setup / begin lambdas, as free functions) -------------------------------------------------
void SplitSetup(Side& x, int force_play, const DuelConfig& cfg)
{
    const int gi = cfg.game_index;
    x.thread.Run([&]
    {
        const SideConfig& c = *x.cfg;
        InstallThreadSettings(c, /*own_side=*/true);   // the side's own thread (NC: its real decisions run blind)
        const int sgi = c.game_index >= 0 ? c.game_index : gi;
        x.st = GoldFishRunner::SetupGame(*c.deck, c.seed, sgi);
        x.universe.clear();
        for (const Card& h : x.st.players[0].hand) { x.universe.push_back(h.m_number); }
        for (const Card& h : x.st.players[0].library) { x.universe.push_back(h.m_number); }
        for (const Card& h : x.st.players[0].sideboard) { x.universe.push_back(h.m_number); }
        GoldFishRunner::PopulateOpponentSpawns(x.st, sgi);
        if (force_play >= 0) { x.st.on_the_play = force_play != 0; }
        if (c.provider != nullptr) { x.st.m_provider = c.provider; }
        x.ai.emplace(*c.profile, c.depth, c.budget_ms);
        x.ai->SetSearchPostCombat(c.second_main);
        if (c.human != nullptr)   // stage 1c: before the mulligan
        {
            c.human->InstallOnThread(*x.ai, x.st);
            InstallHumanAttack(c.human, &x.st);   // sweep 2: the human declares its own attacks (as in-process)
        }
        x.engine.emplace(*x.ai);
        x.tricks = TricksOf(c.deck->mainboard);
        x.reads_lib = ReadsOpponentLibrary(c.deck->mainboard);
        for (const Card& mc : c.deck->mainboard)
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
}

void SplitBegin(Side& x, int force_play, const DuelConfig& cfg, const TrickList& other_tricks,
                const std::vector<Card>& other_mainboard)
{
    const int gi = cfg.game_index;
    const SideConfig& c = *x.cfg;
    std::shared_ptr<const MullEntry> e;
    long long computed_cpu = 0;
    if (c.human != nullptr) {}   // a human side mulligans on its own thread, through its own choosers
    else if (!c.share_key.empty() && !cfg.trace_dir.empty())
    {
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
            g_mull_cache.emplace(key, e);
        }
    }
    x.thread.Run([&]
    {
        if (e)
        {
            x.engine.reset();
            x.st = e->st;
            x.ai.emplace(*e->ai);
            InstallSearchedPlay(*x.ai);   // a copy sets no flag: this side's thread plays with its own engine's
            AttachProfile(x.st, *c.profile);
            if (c.provider != nullptr) { x.st.m_provider = c.provider; }
            x.engine.emplace(*x.ai);
            x.log = e->log;
            x.engine->SetLogger(&x.log);
            gamework::t_used = e->used;
            gamework::t_abandoned = e->abandoned;
            gamework::t_cause = e->cause;
            TurnSolver::ClearPerGameCaches();
        }
        else
        {
            x.engine->BeginDuelGame(x.st, cfg.max_turns);
        }
        for (const Card& h : x.st.players[0].hand) { x.hand += (x.hand.empty() ? "" : ",") + std::to_string(h.m_number); }
        StampKeptHand(x.st.players[0], x.ai->LastMulliganCount(), x.st.on_the_play);   // nckeep (as RunDuel)
        x.engine->SetDuelRealSide(true);
        if (c.turn_budget_ms >= 0) { x.ai->SetSearchSettings(c.depth, c.turn_budget_ms); }
        PrepareDuelState(x.st);
        if (!c.start_perms.empty()) { AddStartPermanents(x.st, c.start_perms); }   // the Telepathy test fixture (as RunDuel)
        ArmCrossSide(x.st, other_mainboard);
        x.start_life = x.st.players[0].life;
        if (c.race)
        {
            t_lookahead = LookaheadCfg{};
            t_lookahead.unlimited = c.PlayBudgetMs() == 0;
            t_lookahead.blocks = c.blocks;
            t_lookahead.prune = c.block_prune ? BlockPrune{ &other_tricks, &x.tricks } : BlockPrune{};
            t_lookahead.respond = c.respond;
            duelhook::t_opp_combat = &LookaheadOpponentCombat;
        }
        duelhook::t_land_life = c.land_life;
        duelhook::t_orchard_tap = c.gifts && x.gift_orchard;
        duelhook::t_gift_pin = duelhook::GiftPin{};
        duelhook::t_fetch_mode = c.fetch_mode;
        duelhook::t_ee_tutor = c.ee_tutor;
        duelhook::t_ee_cast_draft = c.ee_cast_draft;
        duelhook::t_vexing_defender = c.vexing_defender;
        x.setup_cpu_us = ThisThreadCpuUs() - x.thread.cpu_base + computed_cpu;
        x.mull_cpu_us = computed_cpu;
    });
}

void SplitFinish(Side& x)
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
        duelhook::t_ee_tutor = 0;
        duelhook::t_ee_cast_draft = false;
        duelhook::t_vexing_defender = false;
        duelhook::t_orchard_tap = false;
        duelhook::t_gift_pin = duelhook::GiftPin{};
        t_lookahead = LookaheadCfg{};
        x.cpu_us = ThisThreadCpuUs() - x.thread.cpu_base + x.mull_cpu_us + x.dev_cpu_us + x.pitch_cpu_us
                 + x.xc_cpu_us + x.gd_cpu_us + x.fov_cpu_us + x.sw_cpu_us;
    });
}

void SplitTrace(Side& x, bool won, int round, const DuelConfig& cfg)
{
    if (cfg.trace_dir.empty()) { return; }
    x.log.EndGame(won ? round : -1);
    const std::string stem = std::string(cfg.job) + "_gi" + std::to_string(cfg.game_index) + "_" + x.cfg->name;
    const std::filesystem::path dir(cfg.trace_dir);
    x.log.WriteToFile(dir / (stem + ".json"));
    std::ofstream o(dir / (stem + ".txt"));
    for (const std::string& l : x.log.ActionLines()) { o << l << "\n"; }
}

void SplitCost(const Side& x, DuelResult::SideCost& c)
{
    c.fresh_n = x.fresh.n; c.fresh_units = x.fresh.units; c.fresh_cpu_us = x.fresh.cpu_us;
    c.live_n = x.live.n; c.live_units = x.live.units; c.live_cpu_us = x.live.cpu_us;
    c.skip_n = x.skippable.n; c.skip_units = x.skippable.units; c.skip_cpu_us = x.skippable.cpu_us;
    c.setup_cpu_us = x.setup_cpu_us;
    c.hand = x.hand;
    c.mull = x.mull;
    c.la_calls = x.la_calls;
    c.la_cands = x.la_cands;
    c.blk_calls = x.block.calls; c.blk_cands = x.block.cands; c.blk_cpu_us = x.block.cpu_us;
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
    c.fov_cpu_x_us = x.fov_cpu_x_us; c.fov_cpu_y_us = x.fov_cpu_y_us; c.fov_cpu_pitch_us = x.fov_cpu_pitch_us;
    c.gw_windows = x.gw_windows; c.gw_taken = x.gw_taken; c.gw_scored = x.gw_scored; c.gw_cpu_us = x.gw_cpu_us;
}

// RunDuel's [duel-fov] (cfg.log) and [duel-gw] lines, same formats, from the per-side costs: on the split path side B's
// counters live in the server and come back in `finish`'s cost. Instrumentation only.
void SplitSummaryLines(const DuelConfig& cfg, const DuelResult& res)
{
    const std::pair<const SideConfig*, const DuelResult::SideCost*> sides[2] = { { &cfg.a, &res.a_cost },
                                                                                 { &cfg.b, &res.b_cost } };
    if (cfg.log)
    {
        for (const auto& [sc, c] : sides)
        {
            if (c->fov_windows == 0) { continue; }
            std::fprintf(stderr, "[duel-fov] job=%s gi=%d side=%s windows=%d scored=%lld casts=%d/%d/%d cpu_ms=%lld"
                         " x_ms=%lld y_ms=%lld pitch_ms=%lld\n",
                         cfg.job, cfg.game_index, sc->name.c_str(), c->fov_windows, c->fov_scored, c->fov_w[0],
                         c->fov_w[1], c->fov_w[2], c->fov_cpu_us / 1000, c->fov_cpu_x_us / 1000, c->fov_cpu_y_us / 1000,
                         c->fov_cpu_pitch_us / 1000);
        }
    }
    for (const auto& [sc, c] : sides)
    {
        if (c->gw_windows == 0) { continue; }
        std::fprintf(stderr, "[duel-gw] job=%s gi=%d side=%s windows=%d taken=%d scored=%lld cpu_ms=%lld\n", cfg.job,
                     cfg.game_index, sc->name.c_str(), c->gw_windows, c->gw_taken, c->gw_scored, c->gw_cpu_us / 1000);
    }
}

json CostToJson(const DuelResult::SideCost& c)
{
    return json{ { "fresh", { c.fresh_n, c.fresh_units, c.fresh_cpu_us } },
                 { "live", { c.live_n, c.live_units, c.live_cpu_us } },
                 { "skip", { c.skip_n, c.skip_units, c.skip_cpu_us } },
                 { "setup_cpu_us", c.setup_cpu_us }, { "hand", c.hand }, { "mull", c.mull },
                 { "la", { c.la_calls, c.la_cands, c.la_pruned, c.la_wave } },
                 { "blk", { c.blk_calls, c.blk_cands, c.blk_cpu_us, c.blk_pruned } },
                 { "rsp", { c.rsp_wave, c.rsp_fov } },
                 { "dev", { c.dev_n, c.dev_cpu_us, c.dev_added, c.dev_alt_used } },
                 { "pitch", { c.pitch_n, c.pitch_ties } }, { "lands", c.lands },
                 { "xc", { c.xc, c.xc_hold, c.xc_cpu_us } },
                 { "gd", { c.gd_searched, c.gd_pruned, c.gd_orch_held, c.gd_cu_sac, c.gd_cpu_us } },
                 { "e", { c.extra_turns, c.gifts, c.returns, c.milled } },
                 { "fov", { c.fov_windows, c.fov_scored, c.fov_cpu_us, c.fov_w[0], c.fov_w[1], c.fov_w[2],
                           c.fov_cpu_x_us, c.fov_cpu_y_us, c.fov_cpu_pitch_us } },
                 { "gw", { c.gw_windows, c.gw_taken, c.gw_scored, c.gw_cpu_us } } };
}

DuelResult::SideCost CostFromJson(const json& j)
{
    DuelResult::SideCost c;
    auto at = [&](const char* k, std::size_t i) { return j.at(k).at(i).get<long long>(); };
    c.fresh_n = static_cast<int>(at("fresh", 0)); c.fresh_units = at("fresh", 1); c.fresh_cpu_us = at("fresh", 2);
    c.live_n = static_cast<int>(at("live", 0)); c.live_units = at("live", 1); c.live_cpu_us = at("live", 2);
    c.skip_n = static_cast<int>(at("skip", 0)); c.skip_units = at("skip", 1); c.skip_cpu_us = at("skip", 2);
    c.setup_cpu_us = j.at("setup_cpu_us").get<long long>();
    c.hand = j.at("hand").get<std::string>();
    c.mull = j.at("mull").get<int>();
    c.la_calls = at("la", 0); c.la_cands = at("la", 1); c.la_pruned = at("la", 2); c.la_wave = at("la", 3);
    c.blk_calls = static_cast<int>(at("blk", 0)); c.blk_cands = at("blk", 1); c.blk_cpu_us = at("blk", 2);
    c.blk_pruned = at("blk", 3);
    c.rsp_wave = static_cast<int>(at("rsp", 0)); c.rsp_fov = static_cast<int>(at("rsp", 1));
    c.dev_n = static_cast<int>(at("dev", 0)); c.dev_cpu_us = at("dev", 1); c.dev_added = at("dev", 2);
    c.dev_alt_used = at("dev", 3);
    c.pitch_n = static_cast<int>(at("pitch", 0)); c.pitch_ties = static_cast<int>(at("pitch", 1));
    c.lands = j.at("lands").get<std::string>();
    c.xc = static_cast<int>(at("xc", 0)); c.xc_hold = static_cast<int>(at("xc", 1)); c.xc_cpu_us = at("xc", 2);
    c.gd_searched = static_cast<int>(at("gd", 0)); c.gd_pruned = static_cast<int>(at("gd", 1));
    c.gd_orch_held = static_cast<int>(at("gd", 2)); c.gd_cu_sac = static_cast<int>(at("gd", 3)); c.gd_cpu_us = at("gd", 4);
    c.extra_turns = static_cast<int>(at("e", 0)); c.gifts = static_cast<int>(at("e", 1));
    c.returns = static_cast<int>(at("e", 2)); c.milled = static_cast<int>(at("e", 3));
    c.fov_windows = static_cast<int>(at("fov", 0)); c.fov_scored = at("fov", 1); c.fov_cpu_us = at("fov", 2);
    for (int w = 0; w < 3; ++w) { c.fov_w[w] = static_cast<int>(at("fov", 3 + static_cast<std::size_t>(w))); }
    c.fov_cpu_x_us = at("fov", 6); c.fov_cpu_y_us = at("fov", 7); c.fov_cpu_pitch_us = at("fov", 8);
    c.gw_windows = static_cast<int>(at("gw", 0)); c.gw_taken = static_cast<int>(at("gw", 1));
    c.gw_scored = at("gw", 2); c.gw_cpu_us = at("gw", 3);
    return c;
}

// ---- the active side as the responder sees it -------------------------------------------------------------------------
// X's identity for Y's hook setup: the real side when both are local, else Y's process's MODEL of X (built from the
// `open` OtherSpec: its open list, profile, seed and settings -- never its hidden state).
struct XInfo
{
    const SideConfig* cfg = nullptr;
    const TrickList* tricks = nullptr;
    const Given* given = nullptr;      // X's projection of Y (the Force scorer's input; local only)
    bool reads_lib = false;
    const char* name = "";
    int view_life = 20;                // ViewLife(X) before its turn (WP10c: GameOverCheck's one-way-life X)
    // X's OWN windows (opresp::ActiveWindows on X's state, RunDuel's x_own_windows): the after-blockers bit while X holds
    // a lord Vial or a fade-exile source with a counter (ActiveAfterBlockersPut runs inside the responder's window, as
    // in-process). Set by the driver on X's thread before Brief.
    unsigned x_own_windows = 0;
    // STAGE-2 MILL M-C2: X's search_count at the pre-turn read (RespCtx::x_search_base; set on X's thread before Brief).
    std::uint64_t search_count = RespCtx::kNoSearchBase;
};
XInfo InfoOf(const Side& X) { return XInfo{ X.cfg, &X.tricks, &X.given, X.reads_lib, X.cfg->name.c_str(), ViewLife(X) }; }

// What X's process learns of Y before X's turn (the `view` reply).
struct YBrief
{
    PublicView pv;           // life NOT yet replaced (the forecast reads Y's state, then life = view_life)
    int view_life = 20;
    int life = 20;           // Y's real life (a bounce's from_life)
    bool lost = false;
    Blocks blocks = Blocks::Searched;
    bool respond = false;
    bool inert = true;       // no Force in hand, no Wave counters, no window: every response hook declines
    bool fov = false;        // a Force of Vigor in hand: the response requests carry X's Given (the scorer's input)
    bool window = false;     // a WP10 window is named (win_mask != 0): t_priority is installed
    unsigned win_mask = 0;   // ...which windows (RespCtx::win_mask): the others decline without a request
    unsigned trig_mask = 0;  // W3-TRIG: RespCtx::trig_mask (the S1 trigger points Y may answer; 0 on the base)
    int devil_removal = 0;
    bool devil_soon = false;
    bool human = false;      // Y is a human side (DuelHuman.h): its Vexing Devil choice is asked (human_choice)
    // W3-LDF: Y's REAL hand at X's turn start (projection numbers), for X's executor only (RealHandScope through
    // t_opp_real_hand): sent only when X's list reads Y's hand (Y.st.duel_send_zones & kZoneHand). Both routes take it in
    // the brief, so they agree; nothing but the executor's hand effects reads it.
    bool real_hand_on = false;
    std::vector<Card> real_hand;
};
// W3-LDF: Y's real hand for X's executor (YBrief::real_hand), taken on Y's thread at the brief.
void ZoneRealHand(const GameState& y, YBrief& b)
{
    if ((y.duel_send_zones & kZoneHand) == 0) { return; }
    b.real_hand_on = true;
    for (Card c : y.players[0].hand) { c.m_number = kProjBase + c.m_number; b.real_hand.push_back(std::move(c)); }
}

bool RespInert(const RespCtx& r)
{
    int wave_left = 0;
    for (const auto& w : r.waves) { wave_left += w.second; }
    // The ChainCopy window opens only inside a Chain Lightning's resolution (through the window hook, which reads the bit
    // itself): it changes nothing about the combat / cycle / end-step responses this flag gates.
    return r.fov.empty() && wave_left <= 0
        && (r.win_mask & ~duelhook::WindowBit(duelhook::Window::ChainCopy)) == 0;
}

#include "FcDiagMembers.inc"
// DIAGNOSTIC (fc_diag 16): the GameState / Player members on which two states differ (names, comma-separated).
std::string FcStateDiff(const GameState& a, const GameState& b)
{
    std::string out;
#define MTG_X(m) if (!(a.m == b.m)) { out += #m ","; }
    MTG_FCD_GS(MTG_X)
#undef MTG_X
    for (int i = 0; i < 2; ++i)
    {
        const Player& x = a.players[static_cast<std::size_t>(i)];
        const Player& y = b.players[static_cast<std::size_t>(i)];
#define MTG_X(m) if (!(x.m == y.m)) { out += "p" + std::to_string(i) + "." #m ","; }
        MTG_FCD_PL(MTG_X)
#undef MTG_X
    }
    return out;
}

// ---- THE STATE PATCH (the window split; docs/design/duel-proc-split-plan.md "The window split under NC") --------------
// A window's choice (Y's option, X's answer, Y's action resolving, the creature SBA, the countered spell's move) and a
// Force's counter-answer are closures that live in the responder's process, so the responder applies them to its
// SCRATCH import of the active side and sends the difference as a patch, which the active side applies to its REAL
// state. Carried: every GameState / Player member of scalar type (by name, MTG_FCD_GS / MTG_FCD_PL), the battlefield
// (in order: an unchanged permanent by card number, every other one as a whole record), the exile, the stack, both
// graveyards, and the active side's hand when it is its REAL hand (fetched with `window_hand`). Anything else the
// closures changed -- the active side's library above all, which the scratch only samples -- is named in "gap": the
// responder checks the patch by applying it to its own copy of the state before and comparing every member with the
// state after (FcStateDiff), so a change the patch misses is never silent.
template <class T> constexpr bool kPatchScalar = std::is_arithmetic_v<T> || std::is_enum_v<T>;
template <class T> json PatchScalarToJson(const T& v)
{
    if constexpr (std::is_enum_v<T>) { return PatchScalarToJson(static_cast<std::underlying_type_t<T>>(v)); }
    else if constexpr (std::is_same_v<T, bool>) { return v; }
    else if constexpr (std::is_integral_v<T> && sizeof(T) == 8) { return wire::Hex64(static_cast<std::uint64_t>(v)); }
    else { return v; }
}
template <class T> T PatchScalarFromJson(const json& j)
{
    if constexpr (std::is_enum_v<T>) { return static_cast<T>(PatchScalarFromJson<std::underlying_type_t<T>>(j)); }
    else if constexpr (std::is_same_v<T, bool>) { return j.get<bool>(); }
    else if constexpr (std::is_integral_v<T> && sizeof(T) == 8) { return static_cast<T>(wire::FromHex64(j.get<std::string>())); }
    else { return j.get<T>(); }
}
// Plain-data members that are not scalars travel as their raw bytes (hex): arrays of scalars, and the POD structs listed
// here (no pointers inside, so the bytes mean the same in the other process). ManaPool is needed even on an import
// before a patch: an after-cast tax window must see the active side's floating mana to offer its pay answer.
template <class T> constexpr bool kPatchRaw =
    (std::is_array_v<T> && std::is_arithmetic_v<std::remove_all_extents_t<T>>)
    || std::is_same_v<T, GameState::PrepayWildTrue> || std::is_same_v<T, ManaPool>;
static_assert(std::is_trivially_copyable_v<ManaPool>);
std::string RawHex(const void* p, std::size_t n)
{
    static const char* const kHex = "0123456789abcdef";
    std::string out;
    const unsigned char* b = static_cast<const unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i) { out += kHex[b[i] >> 4]; out += kHex[b[i] & 15]; }
    return out;
}
void RawFromHex(const std::string& h, void* p, std::size_t n)
{
    if (h.size() != 2 * n) { throw wire::ProtocolGap("patch: a raw member of " + std::to_string(n) + " bytes has " + std::to_string(h.size() / 2)); }
    unsigned char* b = static_cast<unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i) { b[i] = static_cast<unsigned char>(std::stoi(h.substr(2 * i, 2), nullptr, 16)); }
}
template <class T> bool RawEqual(const T& a, const T& b)
{
    if constexpr (std::is_array_v<T>) { return std::memcmp(&a, &b, sizeof(T)) == 0; }
    else { return a == b; }
}
// Per member (templates, so a member's other branches are discarded rather than compiled): put b's value when it differs
// from a's (or always, `all`); get the value into `set` (a scalar) or through `ptr(state)` (a raw member) when the patch
// names it. `ptr` is a generic lambda so taking a member's address is only compiled for the raw ones (bit-fields).
template <class T> void PatchPut(json& j, const char* name, const T& a, const T& b, bool all = false)
{
    if constexpr (kPatchScalar<T>) { if (all || !(a == b)) { j[name] = PatchScalarToJson<T>(b); } }
    else if constexpr (kPatchRaw<T>) { if (all || !RawEqual(a, b)) { j[name] = RawHex(&b, sizeof(T)); } }
}
template <class T, class Set, class Ptr, class G> void PatchGet(const json& j, const char* name, Set&& set, Ptr&& ptr, G& g)
{
    if constexpr (kPatchScalar<T>) { if (const auto it = j.find(name); it != j.end()) { set(PatchScalarFromJson<T>(*it)); } }
    else if constexpr (kPatchRaw<T>)
    { if (const auto it = j.find(name); it != j.end()) { RawFromHex(it->get<std::string>(), ptr(g), sizeof(T)); } }
}
json CardsToJson(const std::vector<Card>& cs)
{
    json a = json::array();
    for (const Card& c : cs) { a.push_back(wire::CardToJson(c)); }
    return a;
}
std::vector<Card> CardsFromJson(const json& a)
{
    std::vector<Card> out;
    for (const json& c : a) { out.push_back(wire::CardFromJson(c)); }
    return out;
}
// Card::m_def is a lazily resolved memo inside the defaulted operator==: resolve it everywhere before comparing.
void ResolveDefs(GameState& g)
{
    CardDatabase& db = CardDatabase::Instance();
    for (Permanent& q : g.battlefield) { (void)db.LookupCached(q.card); }
    for (Card& c : g.exile) { (void)db.LookupCached(c); }
    for (StackEntry& e : g.stack) { (void)db.LookupCached(e.source); }
    for (Player& pl : g.players)
    {
        for (Card& c : pl.graveyard) { (void)db.LookupCached(c); }
        for (Card& c : pl.hand) { (void)db.LookupCached(c); }
        for (Card& c : pl.casting) { (void)db.LookupCached(c); }   // W3-R45 / R4
        for (std::size_t i = 0; i < pl.library.size(); ++i) { (void)db.LookupCached(pl.library.RawAt(i)); }
        for (StagedCard& c : pl.staged_cards) { (void)db.LookupCached(c.card); }
    }
}
void ApplyStatePatch(GameState& s, const json& p)
{
    if (p.contains("gs"))
    {
        const json& gs = p["gs"];
#define MTG_X(m) PatchGet<std::remove_cv_t<decltype(s.m)>>(gs, #m, [&](auto v) { s.m = v; }, [](auto& g) { return &g.m; }, s);
        MTG_FCD_GS(MTG_X)
#undef MTG_X
        // These two public damage counters are std::array, which PatchGet's
        // scalar/C-array dispatch skips. Keep the private combat_hand array
        // on the separate hand-stamp summary path.
        if (const auto it = gs.find("player_dealt_damage_this_turn"); it != gs.end())
        {
            if (!it->is_array() || it->size() != 2) { throw wire::ProtocolGap("patch: dealt-damage pair shape"); }
            for (int i = 0; i < 2; ++i)
            {
                const int n = it->at(i).get<int>();
                if (n < 0 || n > 255) { throw wire::ProtocolGap("patch: dealt-damage bits out of range"); }
                s.player_dealt_damage_this_turn[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(n);
            }
        }
        if (const auto it = gs.find("noncombat_damage_received_this_turn"); it != gs.end())
        {
            if (!it->is_array() || it->size() != 2) { throw wire::ProtocolGap("patch: noncombat-damage pair shape"); }
            for (int i = 0; i < 2; ++i)
            { s.noncombat_damage_received_this_turn[static_cast<std::size_t>(i)] = it->at(i).get<int>(); }
        }
    }
    for (int i = 0; i < 2; ++i)
    {
        const std::string key = "p" + std::to_string(i);
        if (!p.contains(key)) { continue; }
        const json& pj = p[key];
        Player& x = s.players[static_cast<std::size_t>(i)];
#define MTG_X(m) PatchGet<std::remove_cv_t<decltype(x.m)>>(pj, #m, [&](auto v) { x.m = v; }, [](auto& g) { return &g.m; }, x);
        MTG_FCD_PL(MTG_X)
#undef MTG_X
    }
    if (p.contains("bf"))
    {
        std::vector<Permanent> bf;
        for (const json& e : p["bf"])
        {
            if (e.is_object()) { bf.push_back(wire::PermFromJson(e.at("perm"))); continue; }
            const int n = e.get<int>();
            const auto it = std::find_if(s.battlefield.begin(), s.battlefield.end(),
                                         [n](const Permanent& q) { return q.card.m_number == n; });
            if (it == s.battlefield.end())
            { throw wire::ProtocolGap("patch: permanent " + std::to_string(n) + " is not on the battlefield"); }
            bf.push_back(*it);
        }
        s.battlefield = std::move(bf);
    }
    if (p.contains("exile")) { s.exile = CardsFromJson(p["exile"]); }
    if (p.contains("p0.gy")) { s.players[0].graveyard = CardsFromJson(p["p0.gy"]); }
    if (p.contains("p1.gy")) { s.players[1].graveyard = CardsFromJson(p["p1.gy"]); }
    if (p.contains("p0.hand")) { s.players[0].hand = CardsFromJson(p["p0.hand"]); }
    // W3-R45 / R4: the exchange's stack zone (Player::casting, W3-R3). Empty after every real exchange (asserted), so
    // these keys appear only if a window ever ended with a card in passing -- carried rather than lost.
    if (p.contains("p0.casting")) { s.players[0].casting = CardsFromJson(p["p0.casting"]); }
    if (p.contains("p1.casting")) { s.players[1].casting = CardsFromJson(p["p1.casting"]); }
    if (p.contains("duel_leaves_add"))
    {
        for (const json& e : p["duel_leaves_add"])
        { s.duel_leaves.emplace_back(e.at(0).get<int>(), static_cast<GameState::DuelLeave>(e.at(1).get<int>())); }
    }
    if (p.contains("duel_life_add"))
    {
        for (const json& e : p["duel_life_add"])
        {
            DuelLifeEv ev;
            ev.kind = static_cast<std::uint8_t>(e.at(0).get<int>());
            ev.flags = static_cast<std::uint8_t>(e.at(1).get<int>());
            ev.amount = e.at(2).get<std::int32_t>();
            s.duel_life.push_back(ev);
        }
    }
    if (p.contains("stack"))
    {
        std::vector<StackEntry> st;
        for (const json& e : p["stack"]) { st.push_back(wire::StackEntryFromJson(s, e)); }
        s.stack = std::move(st);
    }
}
json StatePatchOf(const GameState& a, const GameState& b, bool hand_known)
{
    json p = json::object();
    json gs = json::object();
#define MTG_X(m) PatchPut<std::remove_cv_t<decltype(a.m)>>(gs, #m, a.m, b.m);
    MTG_FCD_GS(MTG_X)
#undef MTG_X
    if (a.player_dealt_damage_this_turn != b.player_dealt_damage_this_turn)
    { gs["player_dealt_damage_this_turn"] = json::array({ b.player_dealt_damage_this_turn[0], b.player_dealt_damage_this_turn[1] }); }
    if (a.noncombat_damage_received_this_turn != b.noncombat_damage_received_this_turn)
    { gs["noncombat_damage_received_this_turn"] = json::array({ b.noncombat_damage_received_this_turn[0], b.noncombat_damage_received_this_turn[1] }); }
    if (!gs.empty()) { p["gs"] = std::move(gs); }
    for (int i = 0; i < 2; ++i)
    {
        const Player& x = a.players[static_cast<std::size_t>(i)];
        const Player& y = b.players[static_cast<std::size_t>(i)];
        json pj = json::object();
#define MTG_X(m) PatchPut<std::remove_cv_t<decltype(x.m)>>(pj, #m, x.m, y.m);
        MTG_FCD_PL(MTG_X)
#undef MTG_X
        if (!pj.empty()) { p["p" + std::to_string(i)] = std::move(pj); }
    }
    GameState ra = a, rb = b;
    ResolveDefs(ra);
    ResolveDefs(rb);
    if (!(ra.battlefield == rb.battlefield))
    {
        json bf = json::array();
        for (const Permanent& q : rb.battlefield)
        {
            const auto it = std::find_if(ra.battlefield.begin(), ra.battlefield.end(),
                                         [&q](const Permanent& o) { return o.card.m_number == q.card.m_number; });
            if (it != ra.battlefield.end() && *it == q) { bf.push_back(q.card.m_number); }
            else { bf.push_back(json{ { "perm", wire::PermToJson(q) } }); }
        }
        p["bf"] = std::move(bf);
    }
    if (!(ra.exile == rb.exile)) { p["exile"] = CardsToJson(rb.exile); }
    if (!(ra.players[0].graveyard == rb.players[0].graveyard)) { p["p0.gy"] = CardsToJson(rb.players[0].graveyard); }
    if (!(ra.players[1].graveyard == rb.players[1].graveyard)) { p["p1.gy"] = CardsToJson(rb.players[1].graveyard); }
    if (hand_known && !(ra.players[0].hand == rb.players[0].hand)) { p["p0.hand"] = CardsToJson(rb.players[0].hand); }
    // W3-R45 / R4: Player::casting (always empty here; FcDiagMembers names it, so a leftover would also be a gap).
    if (!(ra.players[0].casting == rb.players[0].casting)) { p["p0.casting"] = CardsToJson(rb.players[0].casting); }
    if (!(ra.players[1].casting == rb.players[1].casting)) { p["p1.casting"] = CardsToJson(rb.players[1].casting); }
    std::string gap;
    // The duel's per-turn logs (the projections' departures, the life events): APPENDED to, so the patch carries the new
    // tail (the real state holds this turn's earlier entries, the scratch import starts empty).
    auto is_prefix = [](const auto& x, const auto& y)
    { return x.size() <= y.size() && std::equal(x.begin(), x.end(), y.begin()); };
    if (!(ra.duel_leaves == rb.duel_leaves))
    {
        if (!is_prefix(ra.duel_leaves, rb.duel_leaves)) { gap += "duel_leaves(not appended),"; }
        else
        {
            json t = json::array();
            for (std::size_t i = ra.duel_leaves.size(); i < rb.duel_leaves.size(); ++i)
            { t.push_back(json::array({ rb.duel_leaves[i].first, static_cast<int>(rb.duel_leaves[i].second) })); }
            p["duel_leaves_add"] = std::move(t);
        }
    }
    if (!(ra.duel_life == rb.duel_life))
    {
        if (!is_prefix(ra.duel_life, rb.duel_life)) { gap += "duel_life(not appended),"; }
        else
        {
            json t = json::array();
            for (std::size_t i = ra.duel_life.size(); i < rb.duel_life.size(); ++i)
            {
                const DuelLifeEv& e = rb.duel_life[i];
                t.push_back(json::array({ static_cast<int>(e.kind), static_cast<int>(e.flags), e.amount }));
            }
            p["duel_life_add"] = std::move(t);
        }
    }
    if (!(ra.stack == rb.stack))
    {
        try
        {
            json st = json::array();
            for (const StackEntry& e : rb.stack) { st.push_back(wire::StackEntryToJson(rb, e)); }
            p["stack"] = std::move(st);
        }
        catch (const wire::ProtocolGap& e) { gap += std::string("stack(") + e.what() + "),"; }
    }
    // The check: the patch applied to the state before must be the state after, member for member.
    try
    {
        GameState chk = ra;
        ApplyStatePatch(chk, p);
        ResolveDefs(chk);
        gap += FcStateDiff(chk, rb);
    }
    catch (const wire::ProtocolGap& e) { gap += std::string("apply(") + e.what() + "),"; }
    if (!gap.empty()) { p["gap"] = gap; }
    return p;
}
// EVERY scalar and plain-data member of `g` and both its players (the patch's "gs" / "p0" / "p1" form): the turn state the
// public export does not otherwise carry (this turn's casts, a land entered, the revolt flag, the prepaid mana...). The
// split's scratch imports apply it (LocalPeer::ScratchX), so the responder decides on X's state as in-process.
json AllScalarsOf(const GameState& g)
{
    json p = json::object(), gs = json::object();
#define MTG_X(m) PatchPut<std::remove_cv_t<decltype(g.m)>>(gs, #m, g.m, g.m, true);
    MTG_FCD_GS(MTG_X)
#undef MTG_X
    gs["player_dealt_damage_this_turn"] = json::array({ g.player_dealt_damage_this_turn[0], g.player_dealt_damage_this_turn[1] });
    gs["noncombat_damage_received_this_turn"] = json::array({ g.noncombat_damage_received_this_turn[0], g.noncombat_damage_received_this_turn[1] });
    // Determinise clears the owner's private stacked-top identity for an NC
    // responder. The exporter cannot assume the responder has the same NC
    // setting, so never send that identity as a scalar.
    gs["top_stacked_turn"] = -1;
    gs["top_stacked_card_number"] = -1;
    p["gs"] = std::move(gs);
    for (int i = 0; i < 2; ++i)
    {
        const Player& x = g.players[static_cast<std::size_t>(i)];
        json pj = json::object();
#define MTG_X(m) PatchPut<std::remove_cv_t<decltype(x.m)>>(pj, #m, x.m, x.m, true);
        MTG_FCD_PL(MTG_X)
#undef MTG_X
        // Only the fact that a first draw happened affects play. Its card number
        // is private until that card is revealed; do not send it to the peer.
        pj["first_draw_card_number_this_turn"] = x.first_draw_card_number_this_turn != 0 ? 1 : 0;
        p["p" + std::to_string(i)] = std::move(pj);
    }
    return p;
}
// The in-process NC model drops the active side's private plan pins before the
// responder searches it. A public export must do the same before serialising
// scalars: copying those pins to the other process leaks choices made from the
// hidden hand and gives the split responder a different state from NcModelOf.
json PublicScalarsOfInternal(const GameState& g)
{
    GameState public_state = g;
    ClearPrivatePins(public_state);
    return AllScalarsOf(public_state);
}
// The active side's hand stamps contain private card numbers. Send only the
// identities already public and the number of hidden entries. This is the same
// partition used by NcPublicHandStamps when an in-process model is sampled.
json PublicHandStampsOfInternal(const GameState& s, bool known, bool reveal_hand)
{
    json out = json::object();
    if (s.active_player_index != 0) { return out; }
    const Player& p = s.players[0];
    // A viewer's Telepathy can reveal this hand even when its permanent is
    // absent from the exporter's battlefield. Match ExportOf's knowledge rule.
    const bool hand_revealed = known && (reveal_hand || HandRevealed(s, 0));
    std::set<int> hidden;
    for (const Card& c : p.hand)
    { if (!known || !(hand_revealed || c.m_public_known || c.m_is_staged)) { hidden.insert(c.m_number); } }
    const bool top_known = known && !p.library.empty() && p.library.KnownTopRun() >= 1
                        && p.library.RawAt(0).m_public_known;
    for (std::size_t i = top_known ? 1 : 0; i < p.library.size(); ++i)
    { hidden.insert(p.library.RawAt(i).m_number); }
    const int seq = s.TurnSeq();
    if (s.m1start_hand_turn == seq)
    {
        json pub = json::array();
        int held_hidden = 0;
        for (int n = 0; n < 128; ++n)
        {
            if (((s.m1start_hand_mask[n >> 6] >> (n & 63)) & 1ULL) == 0) { continue; }
            if (hidden.count(n) != 0) { ++held_hidden; }
            else { pub.push_back(n); }
        }
        out["held_public"] = std::move(pub);
        out["held_hidden_n"] = held_hidden;
    }
    if (s.m2_stage_turn == seq)
    {
        json pub = json::array();
        int held_hidden = 0;
        for (int n = 0; n < 128; ++n)
        {
            if (((s.m2_prestaged_mask[n >> 6] >> (n & 63)) & 1ULL) == 0) { continue; }
            if (hidden.count(n) != 0) { ++held_hidden; }
            else { pub.push_back(n); }
        }
        out["m2_public"] = std::move(pub);
        out["m2_hidden_n"] = held_hidden;
    }
    if (s.m1_hand_turn == seq)
    {
        json pub = json::array();
        for (std::uint8_t i = 0; i < s.m1_hand_n && i < GameState::kM1HandCap; ++i)
        { if (s.m1_hand[i] <= 0 || hidden.count(s.m1_hand[i]) == 0) { pub.push_back(s.m1_hand[i]); } }
        out["m1_public"] = std::move(pub);
    }
    if (s.combat_hand_turn == static_cast<std::int16_t>(seq))
    {
        json slots = json::array();
        for (std::uint8_t n : s.combat_hand)
        { slots.push_back(n > 0 && hidden.count(n) != 0 ? -1 : static_cast<int>(n)); }
        out["combat_slots"] = std::move(slots);
    }
    return out;
}
void ApplyPublicHandStampsInternal(GameState& s, const json& j, bool hand_revealed)
{
    if (j.empty()) { return; }
    const int seq = s.TurnSeq();
    const std::vector<Card>& hand = s.players[0].hand;
    std::size_t first_sampled = 0;
    if (t_nc_known && hand_revealed) { first_sampled = hand.size(); }
    else if (t_nc_known)
    { while (first_sampled < hand.size() && (hand[first_sampled].m_public_known || hand[first_sampled].m_is_staged)) { ++first_sampled; } }
    if (j.contains("held_public"))
    {
        if (s.m1start_hand_turn != seq) { throw wire::ProtocolGap("hand stamps: main-1 turn differs"); }
        s.m1start_hand_mask[0] = s.m1start_hand_mask[1] = 0;
        for (const json& v : j.at("held_public"))
        {
            const int n = v.get<int>();
            if (n < 0 || n >= 128) { throw wire::ProtocolGap("hand stamps: public card number out of range"); }
            s.m1start_hand_mask[n >> 6] |= 1ULL << (n & 63);
        }
        const int held = j.at("held_hidden_n").get<int>();
        if (held < 0 || held > 128) { throw wire::ProtocolGap("hand stamps: hidden count out of range"); }
        for (std::size_t i = first_sampled; i < hand.size() && i < first_sampled + static_cast<std::size_t>(held); ++i)
        {
            const int n = hand[i].m_number;
            if (n >= 0 && n < 128) { s.m1start_hand_mask[n >> 6] |= 1ULL << (n & 63); }
        }
    }
    if (j.contains("m2_public"))
    {
        if (s.m2_stage_turn != seq) { throw wire::ProtocolGap("hand stamps: main-2 turn differs"); }
        s.m2_prestaged_mask[0] = s.m2_prestaged_mask[1] = 0;
        for (const json& v : j.at("m2_public"))
        {
            const int n = v.get<int>();
            if (n < 0 || n >= 128) { throw wire::ProtocolGap("hand stamps: main-2 public card number out of range"); }
            s.m2_prestaged_mask[n >> 6] |= 1ULL << (n & 63);
        }
        const int held = j.at("m2_hidden_n").get<int>();
        if (held < 0 || held > 128) { throw wire::ProtocolGap("hand stamps: main-2 hidden count out of range"); }
        for (std::size_t i = first_sampled; i < hand.size() && i < first_sampled + static_cast<std::size_t>(held); ++i)
        {
            const int n = hand[i].m_number;
            if (n >= 0 && n < 128) { s.m2_prestaged_mask[n >> 6] |= 1ULL << (n & 63); }
        }
    }
    if (j.contains("m1_public"))
    {
        if (s.m1_hand_turn != seq) { throw wire::ProtocolGap("hand stamps: condemnation turn differs"); }
        s.m1_hand.fill(0);
        s.m1_hand_n = 0;
        for (const json& v : j.at("m1_public"))
        {
            if (s.m1_hand_n >= GameState::kM1HandCap) { throw wire::ProtocolGap("hand stamps: condemnation overflow"); }
            s.m1_hand[s.m1_hand_n++] = v.get<int>();
        }
    }
    if (j.contains("combat_slots"))
    {
        if (s.combat_hand_turn != static_cast<std::int16_t>(seq))
        { throw wire::ProtocolGap("hand stamps: combat turn differs"); }
        const json& slots = j.at("combat_slots");
        if (slots.size() != s.combat_hand.size()) { throw wire::ProtocolGap("hand stamps: combat slot count differs"); }
        std::size_t from = hand.size();
        for (std::size_t i = 0; i < s.combat_hand.size(); ++i)
        {
            const int n = slots.at(i).get<int>();
            if (n < -1 || n > 255) { throw wire::ProtocolGap("hand stamps: combat card number out of range"); }
            if (n >= 0) { s.combat_hand[i] = static_cast<std::uint8_t>(n); continue; }
            s.combat_hand[i] = 0;
            while (from > 0)
            {
                const int sampled = hand[--from].m_number;
                if (sampled > 0 && sampled < 256) { s.combat_hand[i] = static_cast<std::uint8_t>(sampled); break; }
            }
        }
    }
}
std::string StatePatchText(const GameState& pre, const GameState& post, bool hand_known)
{
    return StatePatchOf(pre, post, hand_known).dump();
}
// THE ACTIVE SIDE'S REAL HAND in the responder's scratch (RespCtx::x_hand): the hand is the real one and the library
// is the rest of the scratch's hidden pool (library then hand, in order, less the real hand's cards by number). Returns
// how many real cards the pool lacked (an import fidelity gap: the pool must hold the hand).
int HandSwap(GameState& g, const std::vector<Card>& real)
{
    Player& p = g.players[0];
    std::vector<Card> pool;
    for (std::size_t i = 0; i < p.library.size(); ++i) { pool.push_back(p.library.RawAt(i)); }
    for (const Card& c : p.hand) { pool.push_back(c); }
    int miss = 0;
    for (const Card& c : real)
    {
        const auto it = std::find_if(pool.begin(), pool.end(), [&c](const Card& o) { return o.m_number == c.m_number; });
        if (it == pool.end()) { ++miss; continue; }
        pool.erase(it);
    }
    p.hand = real;
    p.library.assign(pool.begin(), pool.end());
    return miss;
}
// The active side's process answers `window_hand` (the responder's nested request, sent only once the responder's
// choice is fixed) from the state its window stub is waiting in; null outside one.
thread_local const GameState* t_window_hand_src = nullptr;
// W3-R45 / R4: the same state, writable, for `window_x_op` (DuelXOp.h): the active side's REAL state, which the op moves
// (one raw library operation of the exchange's real path). Set and cleared with t_window_hand_src.
thread_local GameState* t_window_xop_dst = nullptr;

// W3-R45 / R4 (declared in DuelRunner.cpp): one step of an exchange's real path changed the scratch's library from
// (lib0, hand0): each classified operation goes to the active side's process (RespCtx::x_xop -> window_x_op), and a
// draw's real cards replace the sampled ones in the scratch -- or, when the active side's hand was never fetched in this
// window, the reply's real hand replaces the scratch's whole hand (HandSwap). An unclassified change counts in
// x_xop_unsupported (the reply names it; the active side notes the gap window_xop_unsupported). Returns true when the
// library is unchanged or every change was mirrored (the caller may then exempt the library from the patch check).
bool WindowXLibSync(RespCtx& r, GameState& s, const std::vector<int>& lib0, const std::vector<int>& hand0)
{
    if (!r.x_xop) { return true; }
    std::vector<xop::Op> ops;
    std::vector<int> sampled;
    if (!xop::Classify(lib0, hand0, s, ops, sampled))
    {
        ++r.x_xop_unsupported;
        return false;
    }
    for (const xop::Op& o : ops)
    {
        const bool known_before = r.x_hand_known;
        const json rep = r.x_xop(xop::OpToJson(o));
        r.x_xop_used = true;
        if (o.kind == xop::Op::Kind::Mill)   // W3-X: the real milled cards replace the sampled ones in the graveyard
        { r.x_xop_miss += xop::ApplyMillToScratch(s, sampled, CardsFromJson(rep.at("drawn"))); continue; }
        if (o.kind != xop::Op::Kind::Draw) { continue; }
        if (!known_before) { r.x_xop_miss += HandSwap(s, CardsFromJson(rep.at("hand"))); }
        else { r.x_xop_miss += xop::ApplyDrawToScratch(s, sampled, CardsFromJson(rep.at("drawn"))); }
        r.x_hand_known = true;
    }
    return true;
}

// The forecaster's model of Y on a scratch state rebuilt from Y's export (Y's hidden hand and library determinised with
// the forecast seed), never Y's real state or engine (design 3.2 item 4a). `model`: the forecaster's SideConfig of Y.
void ScratchForecast(std::optional<Forecast>& fc, const json& exp, const SideConfig& model, const Side& X,
                     const PublicView& pv, const PublicView& xv, int base_turn, int turns, std::uint64_t fseed,
                     const DuelConfig& cfg, long long& fcpu, long long* dev_cpu, const Side* real_y = nullptr,
                     int fc_diag = 0, std::vector<Forecast>* fck = nullptr, int nk = 1)
{
    const wire::PublicExport e = wire::ExportFromJson(exp);
    Side tmp;
    tmp.cfg = &model;
    // DIAGNOSTIC (the batch job's "fc_diag", a bit mask; the emulating peer arms only, `real_y` = Y's real side; play unchanged
    // when unset): which input of the in-process forecast the scratch one lacks. 1 = Y's REAL hand + library (real
    // order) in place of the determinised import; 2 = a copy of Y's live engine in place of a fresh one; 4 = Y's whole
    // real state in place of the import (with 2: the in-process forecast exactly, a harness check); 8 = log the import's
    // fidelity notes.
    const int diag = real_y != nullptr ? fc_diag : 0;
    tmp.thread.Run([&]
    {
        InstallThreadSettings(model);
        const int sgi = model.game_index >= 0 ? model.game_index : cfg.game_index;
        std::vector<std::string> fid;
        tmp.st = proc::ImportScratch(e, *model.deck, model.seed, sgi, fseed ^ 0x464353ull, X.cfg->deck->mainboard,
                                     (diag & 8) ? &fid : nullptr);
        // Forecasts use the same public turn-state reconstruction as response
        // scratch imports. Without this, the imported hand was sampled but its
        // current-turn stamps and other scalar state came from SetupGame.
        if (exp.contains("scalars")) { ApplyStatePatch(tmp.st, exp["scalars"]); }
        if (exp.contains("hand_stamps"))
        { ApplyPublicHandStampsInternal(tmp.st, exp["hand_stamps"].at(t_nc_known ? "known_on" : "known_off"),
                                e.seat[0].hand_revealed); }
        for (const std::string& f : fid)
        { std::fprintf(stderr, "[fc-diag] job=%s gi=%d fidelity %s\n", cfg.job, cfg.game_index, f.c_str()); }
        if ((diag & 8) && !fid.empty())
        {
            // Which card numbers the import's hidden pool and Y's real hidden zones disagree on, and where Y holds them.
            std::multiset<int> imp, real;
            for (const Card& c : tmp.st.players[0].hand) { imp.insert(c.m_number); }
            for (std::size_t i = 0; i < tmp.st.players[0].library.size(); ++i)
            { imp.insert(tmp.st.players[0].library.RawAt(i).m_number); }
            for (const Card& c : real_y->st.players[0].hand) { real.insert(c.m_number); }
            for (std::size_t i = 0; i < real_y->st.players[0].library.size(); ++i)
            { real.insert(real_y->st.players[0].library.RawAt(i).m_number); }
            std::string only_imp, only_real;
            for (int n : imp) { if (imp.count(n) > real.count(n)) { only_imp += std::to_string(n) + ","; } }
            for (int n : real)
            {
                if (real.count(n) <= imp.count(n)) { continue; }
                std::string nm = "?";
                for (const Card& c : real_y->st.players[0].hand) { if (c.m_number == n) { nm = c.m_name.str(); } }
                for (std::size_t i = 0; i < real_y->st.players[0].library.size(); ++i)
                { if (real_y->st.players[0].library.RawAt(i).m_number == n) { nm = real_y->st.players[0].library.RawAt(i).m_name.str(); } }
                only_real += std::to_string(n) + ":" + nm + ",";
            }
            std::string where;
            const GameState& r = real_y->st;
            for (int n : std::set<int>(imp.begin(), imp.end()))
            {
                if (imp.count(n) <= real.count(n)) { continue; }
                for (const Permanent& q : r.battlefield)
                {
                    if (q.card.m_number == n)
                    { where += std::to_string(n) + "@bf(own" + std::to_string(q.owner_index) + ",tok" + std::to_string(q.is_token) + ")"; }
                }
                for (const Card& c : r.exile) { if (c.m_number == n) { where += std::to_string(n) + "@exile"; } }
                for (const Card& c : r.players[0].graveyard) { if (c.m_number == n) { where += std::to_string(n) + "@gy"; } }
                for (const StagedCard& c : r.players[0].staged_cards) { if (c.card.m_number == n) { where += std::to_string(n) + "@staged"; } }
                for (const SuspendedCard& c : r.players[0].suspended_cards) { if (c.card.m_number == n) { where += std::to_string(n) + "@susp"; } }
                for (const StackEntry& se : r.stack) { if (se.source.m_number == n) { where += std::to_string(n) + "@stack"; } }
                where += ";";
            }
            std::fprintf(stderr, "[fc-diag] job=%s gi=%d pool only_import=%s only_real=%s where=%s\n", cfg.job,
                         cfg.game_index, only_imp.c_str(), only_real.c_str(), where.c_str());
        }
        if (diag & 16)
        {
            GameState a = tmp.st, b = real_y->st;
            a.players[0].hand = b.players[0].hand;
            a.players[0].library = b.players[0].library;
            a.top_stacked_turn = b.top_stacked_turn;
            a.top_stacked_card_number = b.top_stacked_card_number;
            AttachProfile(a, *model.profile);
            if (model.provider != nullptr) { a.m_provider = model.provider; }
            (void)Project(a, xv);
            (void)Project(b, xv);
            // Card::m_def is a lazily resolved memo inside the defaulted operator==: resolve it everywhere on both sides.
            for (GameState* g : { &a, &b })
            {
                for (Permanent& q : g->battlefield) { (void)CardDatabase::Instance().LookupCached(q.card); }
                for (Card& c : g->exile) { (void)CardDatabase::Instance().LookupCached(c); }
                for (Player& pl : g->players)
                {
                    for (Card& c : pl.graveyard) { (void)CardDatabase::Instance().LookupCached(c); }
                    for (Card& c : pl.hand) { (void)CardDatabase::Instance().LookupCached(c); }
                    for (StagedCard& c : pl.staged_cards) { (void)CardDatabase::Instance().LookupCached(c.card); }
                }
            }
            if (!(a.battlefield == b.battlefield))
            {
                std::string bd;
                if (a.battlefield.size() != b.battlefield.size())
                { bd = "size " + std::to_string(a.battlefield.size()) + "/" + std::to_string(b.battlefield.size()); }
                else
                {
                    for (std::size_t i = 0; i < a.battlefield.size(); ++i)
                    {
                        if (a.battlefield[i] == b.battlefield[i]) { continue; }
                        const json ja = wire::PermToJson(a.battlefield[i]), jb = wire::PermToJson(b.battlefield[i]);
                        bd += "[" + std::to_string(i) + "] " + (ja == jb ? std::string("codec-equal") : ja.dump() + " vs " + jb.dump()) + " ";
                    }
                }
                std::fprintf(stderr, "[fc-diag] job=%s gi=%d battlefield %s\n", cfg.job, cfg.game_index, bd.substr(0, 1500).c_str());
            }
            auto names = [](const GameState& g)
            {
                std::vector<int> v;
                for (const Card& c : g.players[0].hand) { v.push_back(c.m_number); }
                for (const Card& c : g.players[0].library) { v.push_back(c.m_number); }
                std::sort(v.begin(), v.end());
                return v;
            };
            std::fprintf(stderr, "[fc-diag] job=%s gi=%d turn=%d hidden_multiset_equal=%d diff=%s\n", cfg.job,
                         cfg.game_index, real_y->st.turn_number, names(tmp.st) == names(real_y->st) ? 1 : 0,
                         FcStateDiff(a, b).c_str());
        }
        if (diag & 4) { tmp.st = real_y->st; }
        else if (diag & 1)
        {
            // Y's hidden zones AND Y's private knowledge of them (the deliberate top stack).
            tmp.st.players[0].hand = real_y->st.players[0].hand;
            tmp.st.players[0].library = real_y->st.players[0].library;
            tmp.st.top_stacked_turn = real_y->st.top_stacked_turn;
            tmp.st.top_stacked_card_number = real_y->st.top_stacked_card_number;
        }
        if ((diag & 32) && !(diag & 4))
        {
            // DIAGNOSTIC bisect: copy the GameState / Player members named in MTG_FCD_COPY (comma-separated, the
            // FcStateDiff names: "x" for GameState::x, "p0.x" / "p1.x" for Player::x) from Y's real state.
            static const std::string want = [] { const char* v = std::getenv("MTG_FCD_COPY"); return "," + std::string(v != nullptr ? v : "") + ","; }();
            GameState& a = tmp.st;
            const GameState& b = real_y->st;
#define MTG_X(m) if (want.find("," #m ",") != std::string::npos) { a.m = b.m; }
            MTG_FCD_GS(MTG_X)
#undef MTG_X
            for (int i = 0; i < 2; ++i)
            {
                Player& x = a.players[static_cast<std::size_t>(i)];
                const Player& y = b.players[static_cast<std::size_t>(i)];
                const std::string pre = ",p" + std::to_string(i) + ".";
#define MTG_X(m) if (want.find(pre + #m ",") != std::string::npos) { x.m = y.m; }
                MTG_FCD_PL(MTG_X)
#undef MTG_X
            }
        }
        AttachProfile(tmp.st, *model.profile);
        if (model.provider != nullptr) { tmp.st.m_provider = model.provider; }
        if (diag & 2) { tmp.ai.emplace(*real_y->ai); InstallSearchedPlay(*tmp.ai); }   // a copy sets no flag
        else
        {
            tmp.ai.emplace(*model.profile, model.ModelDepth(), model.ModelBudgetMs());
            tmp.ai->SetSearchPostCombat(model.second_main);
            if (model.turn_budget_ms >= 0 && model.model_depth < 0 && model.model_budget_ms < 0)
            { tmp.ai->SetSearchSettings(model.depth, model.turn_budget_ms); }
        }
    });
    const std::shared_ptr<const FcFitR> fitr = FcFitRFor(X);   // s12fix-fitr: X's carried FIT R of this model (THE FIT R CARRY)
    fc.emplace(MakeForecast(tmp, pv, xv, base_turn, turns, fseed, cfg.abandon_units, cfg.game_index,
                            X.cfg->develop_alt, fcpu, dev_cpu, 0, fitr));
    // K JOINT SAMPLES (NcK.h; RunDuel's fck): forecasts 1..nk-1 on the same scratch import, determinisation k.
    for (int k = 1; fck != nullptr && k < nk; ++k)
    {
        long long kcpu = 0;
        fck->push_back(MakeForecast(tmp, pv, xv, base_turn, turns, fseed, cfg.abandon_units, cfg.game_index,
                                    X.cfg->develop_alt, kcpu, dev_cpu, k, fitr));
        fcpu += kcpu;
    }
    tmp.thread.Run([&] { tmp.ai.reset(); tmp.st = GameState{}; });
}

json ExportJsonOf(const Side& s, bool reveal_hand)
{
    // A pending Miracle is normally consumed inside the same engine operation
    // that drew the card. If an export can occur in that interval, stop instead
    // of disclosing the unrevealed card number or importing a false target.
    for (const Player& p : s.st.players)
    { if (p.pending_miracle_card_number != 0) { throw wire::ProtocolGap("public export during a pending Miracle"); } }
    json j = wire::ExportToJson(wire::ExportOf(s.st, s.cfg->deck->mainboard, s.cfg->name, &s.universe, reveal_hand));
    json scalars = PublicScalarsOfInternal(s.st);
    // The responder's NC knowledge setting can differ from the active side's.
    // Both summaries contain only public identities and hidden-entry counts;
    // the responder selects the variant used by its own determinisation.
    json stamps = json::object();
    stamps["known_off"] = PublicHandStampsOfInternal(s.st, false, reveal_hand);
    stamps["known_on"] = PublicHandStampsOfInternal(s.st, true, reveal_hand);
    // The raw condemnation count includes declined hidden cards, while the
    // in-process model retains only entries outside the hidden pool.
    scalars["gs"]["m1_hand_n"] = 0;
    j["scalars"] = std::move(scalars);
    if (!stamps.empty()) { j["hand_stamps"] = std::move(stamps); }
    return j;
}

// THE CLAIRVOYANT ARM OVER THE SPLIT (nc off). `"nc": "off"` is the documented clairvoyant A/B arm
// (docs/design/duel-nc.md section 1; duel-proc-split-plan.md: with nc off the legacy joint search "reads X's hand by
// design"). In-process, the responder's window probes start from the active side's REAL state: Determinise's nc-off arm
// pools X's real hand + library in their real order before its seeded shuffle, and the private pins and hand stamps
// stay real. The split's scratch import samples X's hidden zones instead (ScratchX), so with nc off the two routes scored
// a different determinisation (2026-12-27: Unpredictable Cyclone vs Enchanted Evening, seed 22, a Force of Vigor window
// held in-process and cast over the split). So an active side with nc OFF adds its real hidden state to every "active"
// export, and a responder whose own nc is also off installs it (ScratchX). An nc-on side never sends it and an nc-on
// responder never reads it, so the non-clairvoyant route is unchanged.
json ActiveExportOf(const Side& s)
{
    json j = ExportJsonOf(s);
    if (s.cfg->nc) { return j; }
    const Player& p = s.st.players[0];
    std::vector<Card> lib;
    lib.reserve(p.library.size());
    for (std::size_t i = 0; i < p.library.size(); ++i) { lib.push_back(p.library.RawAt(i)); }
    json sc = AllScalarsOf(s.st);   // the real pins and hand stamps (PublicScalarsOfInternal clears / masks them)
    sc["gs"]["top_stacked_turn"] = s.st.top_stacked_turn;
    sc["gs"]["top_stacked_card_number"] = s.st.top_stacked_card_number;
    j["clairvoyant"] = json{ { "hand", CardsToJson(p.hand) }, { "library", CardsToJson(lib) }, { "scalars", std::move(sc) } };
    return j;
}

// A `blocks` reply's plan: per attacker (atk_idx order) the blockers' card numbers, exactly ctrlblock::Plan's form.
ctrlblock::Plan PlanOfReply(const json& r, const std::vector<int>& atk_idx)
{
    ctrlblock::Plan plan = wire::PlanFromJson(r.at("plan"));
    if (plan.by_atk.size() != atk_idx.size())
    {
        throw wire::ProtocolGap("blocks: the plan has " + std::to_string(plan.by_atk.size()) + " rows for "
                                + std::to_string(atk_idx.size()) + " attackers");
    }
    return plan;
}

// A response's changes to the active side's state (RespCtx::x_ops) on the wire: a Wave exile as [number, wave], a Force
// of Vigor's Destroy as {"op":"destroy","targets":[numbers]}, in the order they were made.
json OpsToJson(const std::vector<RespCtx::XOp>& ops)
{
    json o = json::array();
    for (const RespCtx::XOp& op : ops)
    {
        if (!op.patch.empty()) { o.push_back(json{ { "op", "patch" }, { "patch", json::parse(op.patch) } }); }
        else if (!op.destroy.empty()) { o.push_back(json{ { "op", "destroy" }, { "targets", op.destroy } }); }
        else { o.push_back(json::array({ op.n, op.wave })); }
    }
    return o;
}
// The ops replayed on the active side's REAL state, exactly as the response changed the scratch: each in its order (a
// Destroy; FadeExilePermanent linked to the Wave's projection, or a plain exile), then -- `rebuild` -- the attackers
// re-found by number (RebuildAttackers, from the numbers read before the ops). One rebuild after every op equals the
// in-process rebuild after the Force and again after the Wave exiles (the survivors keep their order, so the declared
// count is the same either way, declared_n < 0 included).
void NoteGap(const char* what);
// A patch applied to the active side's real state; a member it could not carry is a counted gap ("<what>_patch:...").
void ApplyPatchNoting(GameState& s, const json& patch, const char* what)
{
    ApplyStatePatch(s, patch);
    if (patch.contains("gap"))
    { NoteGap((std::string(what) + "_patch:" + patch["gap"].get<std::string>()).c_str()); }
}
void ApplyXOps(GameState& s, const json& ops, bool rebuild, std::vector<int>* atk_idx, int* declared_n)
{
    std::vector<int> nums;
    if (rebuild)
    { for (int i : *atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); } }
    for (const json& o : ops)
    {
        if (o.is_object() && o.at("op").get<std::string>() == "patch")
        {
            // The active side's counter-answer to a Force (CastFov), applied on the responder's scratch.
            ApplyPatchNoting(s, o.at("patch"), "fov_counter");
            continue;
        }
        if (o.is_object())
        {
            if (o.at("op").get<std::string>() != "destroy")
            { throw wire::ProtocolGap("ops: unknown op '" + o.at("op").get<std::string>() + "'"); }
            ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Destroy, o.at("targets").get<std::vector<int>>());
            continue;
        }
        const int n = o.at(0).get<int>();
        const int wave = o.at(1).get<int>();
        if (wave != 0) { FadeExilePermanent(s, 1, kProjBase + wave, "Parallax Wave", n, /*linked=*/true); }
        else { ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Exile, { n }); }
    }
    if (rebuild) { RebuildAttackers(s, nums, *declared_n, *atk_idx, *declared_n); }
}
// UNSPLIT CHANGES (RespCtx::x_unsplit): a response reply whose scratch run made a change to the active state the patch
// record cannot carry (WP10d: X's counter-answer to a Force, whose closures live in the responder's process) is a GAP,
// counted on the peer that asked (the split's RemotePeer, or the emulating LocalPeer: so split and peer_fb agree).
thread_local int* t_gap_count = nullptr;
thread_local const DuelConfig* t_gap_cfg = nullptr;
void NoteGap(const char* what);
void NoteUnsplit(const json& r)
{
    if (r.value("hand_pool_miss", 0) > 0) { NoteGap("window_hand_pool"); }
    if (r.value("xop_unsupported", 0) > 0) { NoteGap("window_xop_unsupported"); }   // W3-R45 / R4 (DuelXOp.h)
    const int u = r.value("unsplit", 0);
    if (u <= 0 || t_gap_count == nullptr) { return; }
    *t_gap_count += u;
    std::fprintf(stderr, "[duel-split] job=%s gi=%d GAP fov_counter x%d (not split yet; this duel is not comparable)\n",
                 t_gap_cfg != nullptr ? t_gap_cfg->job : "", t_gap_cfg != nullptr ? t_gap_cfg->game_index : -1, u);
}
// A gap the emulating LocalPeer counts (peer_b / peer_fb), as RemotePeer::Gap does for the split.
void NoteGap(const char* what)
{
    if (t_gap_count == nullptr) { return; }
    ++*t_gap_count;
    std::fprintf(stderr, "[duel-split] job=%s gi=%d GAP %s (not split yet; this duel is not comparable)\n",
                 t_gap_cfg != nullptr ? t_gap_cfg->job : "", t_gap_cfg != nullptr ? t_gap_cfg->game_index : -1, what);
}
// W3-OFF: THE ACTIVE SIDE'S OWN AFTER-BLOCKERS PRIORITY is in-process only (DuelRunner ActiveAfterBlockersPut): the split's
// Brief leaves RespCtx::x_win_mask 0 and its scratch window runs only the responder's menu. Where the in-process route
// would offer X one of W3-OFF's own-combat options (opresp::OffTurnActiveOptions: Maze of Ith on its own attacker, a
// removal / a tap pinger at a blocker) the split counts the named gap active_combat_split, never a silent divergence.
// Called on X's thread with X's REAL state (RemoteWindow / EmuWindow), where t_gap_count is installed (a no-op
// elsewhere). A HUMAN X is offered nothing in-process either (tools/play/DECISIONS.md deferral): no gap. The Q9 Vial put
// (opresp::ActivePuts) keeps its own stated, uncounted gap.
void NoteActiveCombatSplitGap(bool x_human, const GameState& s, const duelhook::PrioritySite& site)
{
    if (x_human || t_gap_count == nullptr || site.kind != duelhook::PrioritySite::Kind::Window
        || site.window != duelhook::Window::AfterBlockers || site.atk_idx == nullptr || site.atk_idx->empty()
        || duelhook::TurnOver())
    { return; }
    std::vector<duelresp::Option> opts;
    {
        RevealLogPause pause;   // built on the real state but only read
        opresp::OffTurnActiveOptions(s, site, opts);
    }
    if (!opts.empty()) { NoteGap("active_combat_split"); }
}
// The window site on the wire (protocol 5, `window`): the window by name, the attackers by card number (atk_idx order),
// declared_n / exalted_bonus, the blocks (already card numbers) and the AfterCast / EtbTrigger spell (StackEntry codec).
json SiteToJson(const GameState& s, const duelhook::PrioritySite& site)
{
    json j;
    j["window"] = duelhook::WindowName(site.window);
    if (site.atk_idx != nullptr)
    {
        std::vector<int> nums;
        for (int i : *site.atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        j["atk"] = nums;
    }
    j["declared_n"] = site.declared_n;
    j["exalted_bonus"] = site.exalted_bonus;
    if (site.blocks != nullptr) { j["blocks"] = *site.blocks; }
    if (site.spell != nullptr) { j["spell"] = wire::PublicStackEntryToJson(s, *site.spell); }
    if (site.chain_def != nullptr) { j["chain"] = site.chain_def->card.m_name.str(); }   // ChainCopy: the copied card
    return j;
}
// A decoded site on the receiver's state `xs` (the attackers re-found by number); `site` points into this object.
struct SiteHold
{
    std::vector<int> atk;
    std::vector<std::vector<int>> blocks;
    std::optional<StackEntry> spell;
    duelhook::PrioritySite site;
    SiteHold(const json& j, const GameState& xs)
    {
        site.window = wire::WindowFromWire(j.at("window").get<std::string>());
        if (j.contains("atk"))
        {
            const std::vector<int> nums = j["atk"].get<std::vector<int>>();
            atk = wire::IndicesOf(xs, nums);
            if (atk.size() != nums.size())
            { throw wire::ProtocolGap("window: an attacker of the site is not on the imported battlefield"); }
            site.atk_idx = &atk;
        }
        site.declared_n = j.at("declared_n").get<int>();
        site.exalted_bonus = j.at("exalted_bonus").get<int>();
        if (j.contains("blocks"))
        {
            blocks = j["blocks"].get<std::vector<std::vector<int>>>();
            site.blocks = &blocks;
        }
        if (j.contains("spell"))
        {
            spell = wire::StackEntryFromJson(xs, j["spell"]);
            site.spell = &*spell;
        }
        if (j.contains("chain"))
        {
            const std::string name = j["chain"].get<std::string>();
            site.chain_def = CardDatabase::Instance().Lookup(name);
            if (site.chain_def == nullptr) { throw wire::ProtocolGap("window: unknown chain card " + name); }
        }
    }
    SiteHold(const SiteHold&) = delete;
    SiteHold& operator=(const SiteHold&) = delete;
};
// A `combat_response` reply: the Force (if cast) and the Wave exiles, then the attackers re-found (CombatResponse
// re-finds them whenever it changed anything). Returns the hook's result.
bool ApplyCombatReply(GameState& s, const json& r, std::vector<int>& atk_idx, int& declared_n)
{
    NoteUnsplit(r);
    const json& ops = r.at("ops");
    ApplyXOps(s, ops, !ops.empty(), &atk_idx, &declared_n);
    return r.at("changed").get<bool>();
}
// A `cycle_response` / `end_step_response` reply: the Force's Destroy (no combat). Returns the hook's result.
bool ApplyWindowReply(GameState& s, const json& r)
{
    NoteUnsplit(r);
    ApplyXOps(s, r.at("ops"), false, nullptr, nullptr);
    return r.at("changed").get<bool>();
}
// A `window` reply on the active side's REAL state (RemotePeer, and the emulating LocalPeer): the scratch's change as a
// patch, the spell's countered flag and remapped targets, the after-resolve part (`after_fn(id)` builds X's closure for
// it), and a game over -- GameOverCheck's effects on X's thread: the turn stops, every other duel hook is uninstalled,
// and `dead` receives X's state as of now (the spell an after-cast window did not counter back on the stack).
bool ApplyWindowResult(GameState& s, duelhook::PrioritySite& site, const json& r,
                       const std::function<std::function<void(GameState&)>(int)>& after_fn,
                       std::shared_ptr<const GameState>& dead)
{
    if (r.value("hand_pool_miss", 0) > 0) { NoteGap("window_hand_pool"); }
    if (r.value("xop_unsupported", 0) > 0) { NoteGap("window_xop_unsupported"); }   // W3-R45 / R4 (DuelXOp.h)
    ApplyPatchNoting(s, r.at("patch"), "window");
    if (r.at("countered").get<bool>()) { site.countered = true; }
    if (r.contains("spell_targets") && site.spell != nullptr)
    {
        StackEntry& e = *const_cast<StackEntry*>(site.spell);
        const std::vector<int> nums = r["spell_targets"].get<std::vector<int>>();
        for (std::size_t k = 0; k < e.targets.size() && k < nums.size(); ++k)
        {
            if (nums[k] == 0) { continue; }
            for (std::size_t i = 0; i < s.battlefield.size(); ++i)
            {
                if (s.battlefield[i].card.m_number == nums[k]) { e.targets[k].permanent_index = static_cast<int>(i); break; }
            }
        }
    }
    if (r.contains("spell_pin") && site.spell != nullptr)
    { const_cast<StackEntry*>(site.spell)->tutor_target = r["spell_pin"].get<std::string>(); }
    if (r.contains("after")) { site.after_resolve = after_fn(r["after"].get<int>()); }
    site.chain_next = r.value("chain_next", -1);   // ChainCopy: who may continue the chain (absent = nobody)
    if (r.value("turn_over", false))
    {
        duelhook::t_turn_over = true;
        duelhook::t_priority = nullptr;
        duelhook::t_combat_response = nullptr;
        duelhook::t_cycle_response = nullptr;
        duelhook::t_end_step_response = nullptr;
        duelhook::t_annihilator = nullptr;
        duelhook::t_defender_pick = nullptr;   // W3-ZN
        GameState snap = s;
        if (site.window == duelhook::Window::AfterCast && !site.countered && site.spell != nullptr)
        { snap.stack.push_back(*site.spell); }
        dead = std::make_shared<const GameState>(std::move(snap));
    }
    return r.at("taken").get<bool>();
}
// An `annihilator` reply replayed on the active side's REAL state, exactly as AnnihilatorHook changed the scratch: the
// Wave exiles it spent first (R2-8), the attackers re-found when the hook re-found them (`rebuilt`: RebuildAttackers is
// not an identity when declared_n < 0), then the victims (card numbers) for the trigger to sacrifice.
bool ApplyAnnihReply(GameState& s, const json& r, std::vector<int>& atk_idx, int& declared_n, std::vector<int>& victims)
{
    ApplyXOps(s, r.at("ops"), r.at("rebuilt").get<bool>(), &atk_idx, &declared_n);
    if (!r.at("chosen").get<bool>()) { return false; }
    victims = r.at("victims").get<std::vector<int>>();
    return true;
}

class Peer
{
public:
    virtual ~Peer() = default;
    virtual const SideConfig& Cfg() const = 0;
    // end_step_sync's snapshot of the responder (life = ViewLife).
    virtual PublicView EndView() = 0;
    // end_step_sync's apply of the active side's batch: returns Lost(O).
    virtual bool EndApply(const std::vector<Msg>& m2, int s_life, std::vector<Msg>& reply,
                          std::vector<std::string>* applied) = 0;
    // One bounce hop delivered to the responder.
    virtual void Hop(const std::vector<Msg>& in, int from_life, std::vector<Msg>& reply, std::vector<std::string>* lines) = 0;
    // The pre-turn read of Y (RunDuel: Y.resp.Reset() .. the Y.block setup).
    virtual YBrief Brief(const XInfo& x, int round, int oi, const DuelConfig& cfg) = 0;
    // `fck` receives K JOINT SAMPLES' forecasts 1..nk-1 (NcK.h; fc is sample 0); `fcpu` sums all of them.
    virtual void ForecastInto(std::optional<Forecast>& fc, const Side& X, const PublicView& pv, const PublicView& xv,
                              int base_turn, int turns, std::uint64_t fseed, const DuelConfig& cfg, long long& fcpu,
                              long long* dev_cpu, std::vector<Forecast>& fck, int nk) = 0;
    // On X's thread, around X's RunDuelTurn.
    virtual void Install(Side& X) = 0;
    virtual long long BlockCpu() const = 0;
    virtual const GameState* DeadState() const = 0;
    virtual void Uninstall(Side& X) = 0;
    virtual bool Deviated() const = 0;
    virtual bool XDead() const = 0;
    // After X's turn: Y's responses and X's batch, applied in Y's state. Returns y_lost.
    virtual bool AfterTurn(const std::vector<Msg>& msgs, int x_life, std::vector<Msg>& reply,
                           std::vector<std::string>* applied) = 0;
    virtual int Life() const = 0;
    virtual bool IsLost() = 0;
    virtual int ViewLifeOf() = 0;
    // The half's end: Y's response counters, and its response log lines.
    virtual std::vector<std::string> EndHalf() = 0;
    // After X's turn, before its Diff (WP10c): what Y's windows put onto X's battlefield joins X's Given, and the damage
    // they dealt a one-way-life X is booked. Local only (a remote window is a counted gap).
    virtual void AfterXTurn(Side& X) = 0;
    // DuelConfig::on_half_turn's view of Y: Y's real state when Y lives in this process, else a PUBLIC MIRROR rebuilt
    // from Y's export (its hidden zones sized from the open list, never its cards); `digest` = HalfTurnDigest of Y's REAL
    // state, computed where it lives. Only the human route calls it (the engine-only split sends no `mirror`).
    virtual const GameState* Mirror(std::string& digest) = 0;
    int gaps = 0;
};

// ---- W3-CC: the non-active side's exchange choice on the wire (request "exchange_choice") ----------------------------
// The active side's real state is exported whole ("active"); the entrant and the legal targets travel as CARD NUMBERS
// (the receiver's scratch import keeps the numbers, never the battlefield indices). The reply names the chosen card
// ("pick", 0 = none: the active side's provider pick then stands, as with no hook).
json ExchangeReqJson(json active, const GameState& s, int entrant_number, const std::vector<int>& cands)
{
    std::vector<int> nums;
    nums.reserve(cands.size());
    for (const int bi : cands)
    {
        if (bi >= 0 && bi < static_cast<int>(s.battlefield.size()))
        { nums.push_back(s.battlefield[static_cast<std::size_t>(bi)].card.m_number); }
    }
    return json{ { "active", std::move(active) }, { "entrant", entrant_number }, { "cands", nums } };
}
int ExchangeReplyIndex(const GameState& s, const json& r)
{
    const int pick = r.value("pick", 0);
    return pick > 0 ? ExchangeFindByNumber(s, pick) : -1;
}

// ---- LocalPeer -----------------------------------------------------------------------------------------------------
class LocalPeer final : public Peer
{
public:
    LocalPeer(Side& y, const DuelConfig& cfg) : Y(y), cfg_(cfg) {}
    int fc_diag_ = t_fc_diag;   // DIAGNOSTIC (ScratchForecast)
    // DIAGNOSTIC ("proc":"peer_f" / "peer_b" / "peer_fb"; direct mode only): emulate the split's scratch decisions in
    // one process -- the forecast from Y's export (emu_forecast) and the blocks / Devil choice on a scratch import of
    // X's export (emu_blocks) -- so each split-vs-in-process difference is attributed to one of them, and the split
    // must equal peer_fb byte for byte (the wire itself adds nothing).
    bool emu_forecast = false, emu_blocks = false;
    const SideConfig& Cfg() const override { return *Y.cfg; }

    PublicView EndView() override
    {
        PublicView pv2;
        Y.thread.Run([&] { pv2 = Snapshot(Y.st); FillZoneView(Y.st, pv2); });   // W3-LDF: zones as at the turn view
        pv2.life = ViewLife(Y);
        return pv2;
    }
    bool EndApply(const std::vector<Msg>& m2, int s_life, std::vector<Msg>& reply,
                  std::vector<std::string>* applied) override
    {
        bool o_lost = false;
        Y.thread.Run([&]
        {
            const bool ch = Apply(Y.st, m2, applied, &reply, s_life);
            for (const Msg& m : m2) { if (m.kind == MsgKind::Life && m.amount < 0) { Y.dmg_in -= m.amount; } }
            if (!m2.empty() && (ch || !OnlyLifeEvents(m2))) { Y.msgs_since_turn = true; }
            o_lost = Lost(Y);
        });
        return o_lost;
    }
    void Hop(const std::vector<Msg>& in, int from_life, std::vector<Msg>& reply, std::vector<std::string>* lines) override
    {
        Y.thread.Run([&]
        {
            const bool to_changed = Apply(Y.st, in, lines, &reply, from_life);
            for (const Msg& m : in) { if (m.kind == MsgKind::Life && m.amount < 0) { Y.dmg_in -= m.amount; } }
            if (to_changed || !OnlyLifeEvents(in)) { Y.msgs_since_turn = true; }
        });
    }
    YBrief Brief(const XInfo& X, int round, int oi, const DuelConfig& cfg) override
    {
        const int gi = cfg.game_index;
        YBrief b;
        PublicView& pv = b.pv;
        Y.resp.Reset();
        Y.resp.x_search_base = x.search_count;   // STAGE-2 MILL M-C2 (as RunDuel's in-process read)
        Y.thread.Run([&]
        {
            pv = Snapshot(Y.st);
            FillZoneView(Y.st, pv);   // W3-LDF (no-op unless X's list reads Y's zones)
            ZoneRealHand(Y.st, b);
            pv.searched = !opresp::EotArchiveTrapOn() && Y.st.search_count != Y.search_seen;   // STAGE-2 MILL M-C2
            Y.search_seen = Y.st.search_count;
            if (X.reads_lib)
            {
                pv.has_library = true;
                pv.library = HiddenLibrary(Y.st, (Y.cfg->seed * 0xD1B54A32D192ED03ull) ^ (static_cast<std::uint64_t>(round) << 24)
                                                 ^ static_cast<std::uint64_t>(oi) ^ 0x4C49425241525900ull);
            }
            if (Y.cfg->respond) { ReadResources(Y.st, Y.resp); }
            Y.resp.y_menu = dynamic_cast<const duelresp::Responder*>(Y.cfg->provider);
            Y.resp.x_menu = dynamic_cast<const duelresp::Responder*>(X.cfg->provider);
            Y.resp.x_reads_lib = X.reads_lib;   // the scorer's views carry a library as the real ones do (E8)
            Y.resp.y_reads_lib = Y.reads_lib;
            Y.resp.x_life_counts = !X.cfg->life_taken_only;
            Y.resp.y_life_counts = !Y.cfg->life_taken_only;
            Y.resp.x_view_life = X.view_life;   // WP10c: a one-way-life X's loss in a window (GameOverCheck)
            static const bool s_window_probe = EnvOn("MTG_DUEL_WINDOW_PROBE");
            Y.resp.win_mask = Y.resp.y_menu == nullptr ? 0u
                            : (s_window_probe ? duelhook::kProviderWindowMask
                                              : Y.resp.y_menu->DuelResponseWindows(Y.st));
            // The Chain Lightning copy (RunDuel's rule): X's list (the real one, or this process's model of it: its open
            // list) holds one and Y can pay {R}{R}.
            if (X.cfg != nullptr && X.cfg->deck != nullptr)
            { Y.resp.win_mask |= opresp::ChainCopyWindows(Y.st, X.cfg->deck->mainboard); }
            // W3-TRIG: the trigger points Y may answer (RunDuel's rule; OpponentResponses.h TriggerWindowKinds).
            Y.resp.trig_mask = Y.resp.y_menu == nullptr ? 0u : opresp::TriggerWindowKinds(Y.st);
            Y.resp.x_win_mask = X.x_own_windows;   // Wave attack: X's own after-blockers answer on the split
            Y.resp.owner = &Y.st;
            if ((Y.cfg->respond && !Y.resp.fov.empty()) || Y.resp.win_mask != 0 || Y.resp.x_win_mask != 0
                || (X.cfg != nullptr && X.cfg->deck != nullptr && ModalListHasOppChoice(X.cfg->deck->mainboard)))   // W3-MODAL
            {
                Y.resp.y_st = std::make_shared<const GameState>(Y.st);
                Y.resp.y_ai = std::make_shared<const AIEngine>(*Y.ai);
            }
            DevilDefenderReasons(Y.st, Y.devil_removal, Y.devil_soon);
        });
        // RunDuel sets these after X's fetch cracks and forecast, which read neither.
        Y.resp.block = &Y.block;
        Y.resp.real = nullptr;   // Install (direct) / the scratch state (remote X)
        Y.resp.seed = Y.cfg->seed ^ (X.cfg->seed << 1) ^ static_cast<std::uint64_t>(gi);
        Y.resp.log = cfg.log;
        Y.resp.job = cfg.job;
        Y.resp.gi = gi;
        Y.resp.x_cfg = X.cfg;
        Y.resp.y_cfg = Y.cfg;
        Y.resp.x_given = X.given;
        Y.resp.round = round;
        Y.resp.max_turns = cfg.max_turns;
        Y.resp.abandon_units = cfg.abandon_units;
        Y.resp.unlimited = Y.cfg->budget_ms == 0;
        Y.block.unlimited = Y.cfg->PlayBudgetMs() == 0;
        Y.block.budget_ms = Y.cfg->PlayBudgetMs();
        Y.block.mode = Y.cfg->blocks;
        Y.block.human = Y.cfg->human;
        Y.block.log = cfg.log;
        Y.block.job = cfg.job;
        Y.block.gi = gi;
        Y.block.attacker = X.name;
        Y.block.prune = Y.cfg->block_prune ? BlockPrune{ X.tricks, &Y.tricks, Y.cfg->provider }
                                             : BlockPrune{ nullptr, nullptr, Y.cfg->provider };
        // WP9b: Y's Opalescence loop at the end of X's turn (Y's state is idle while X's turn has not started).
        Y.thread.Run([&] { Y.block.prune.wave_loop_need = WaveLoopNeed(Y.st); });
        Y.block.deviated = false;
        Y.block.has_preset = false;
        b.view_life = ViewLife(Y);
        b.life = Y.st.players[0].life;
        b.lost = Lost(Y);
        b.blocks = Y.cfg->blocks;
        b.respond = Y.cfg->respond;
        b.inert = RespInert(Y.resp);
        b.fov = !Y.resp.fov.empty();
        b.window = (Y.resp.win_mask | Y.resp.x_win_mask) != 0;
        b.win_mask = Y.resp.win_mask | Y.resp.x_win_mask;   // X's process sends a window request for either side's
        b.trig_mask = Y.resp.trig_mask;   // W3-TRIG
        b.devil_removal = Y.devil_removal;
        b.devil_soon = Y.devil_soon;
        b.human = Y.cfg->human != nullptr;
        return b;
    }
    void ForecastInto(std::optional<Forecast>& fc, const Side& X, const PublicView& pv, const PublicView& xv, int base_turn,
                      int turns, std::uint64_t fseed, const DuelConfig& cfg, long long& fcpu, long long* dev_cpu,
                      std::vector<Forecast>& fck, int nk) override
    {
        if (emu_forecast)
        {
            json exp;
            Y.thread.Run([&] { exp = ExportJsonOf(Y, ViewRevealsHand(xv)); });
            ScratchForecast(fc, exp, *Y.cfg, X, pv, xv, base_turn, turns, fseed, cfg, fcpu, dev_cpu, &Y, fc_diag_, &fck, nk);
            return;
        }
        const std::shared_ptr<const FcFitR> fitr = FcFitRFor(X);   // s12fix-fitr (THE FIT R CARRY)
        fc.emplace(MakeForecast(Y, pv, xv, base_turn, turns, fseed, cfg.abandon_units, cfg.game_index,
                                X.cfg->develop_alt, fcpu, dev_cpu, 0, fitr));
        for (int k = 1; k < nk; ++k)   // K JOINT SAMPLES (RunDuel's fck)
        {
            long long kcpu = 0;
            fck.push_back(MakeForecast(Y, pv, xv, base_turn, turns, fseed, cfg.abandon_units, cfg.game_index,
                                       X.cfg->develop_alt, kcpu, dev_cpu, k, fitr));
            fcpu += kcpu;
        }
    }
    void Install(Side& X) override
    {
        // RunDuel, inside X's thread, in its order (direct mode: X and Y in this process).
        Y.resp.real = &X.st;
        Y.block.deviated = false;
        Y.block.has_preset = false;
        ctrlblock::SetDuelBlockHook(&X.st, &BlockHook, &Y.block);
        annih_ = AnnihCtx{ &X.st, &Y.st, &Y.block, Y.cfg->respond ? &Y.resp : nullptr };
        if (Y.cfg->blocks == Blocks::Searched)
        {
            t_annih = &annih_;
            duelhook::t_annihilator = &AnnihilatorHook;
        }
        t_zn = &annih_;                               // W3-ZN: the defender's choices outside combat (every blocks mode)
        duelhook::t_defender_pick = &DefenderPickHook;
        if (Y.cfg->respond)
        {
            t_resp = &Y.resp;
            duelhook::t_combat_response = &CombatResponse;
            duelhook::t_cycle_response = &CycleResponse;
            duelhook::t_end_step_response = &EndStepResponse;
            if (!Y.resp.fov.empty()) { Y.resp.x_ai = std::make_shared<const AIEngine>(*X.ai); }
        }
        // S1 priority points open on every real duel turn; only named legacy windows build menus.
        duelhook::t_priority = &GenericWindow;
        duelhook::t_real = &X.st;
        if (Y.resp.win_mask != 0 || Y.resp.x_win_mask != 0)
        {
            t_resp = &Y.resp;
            if (!Y.resp.x_ai) { Y.resp.x_ai = std::make_shared<const AIEngine>(*X.ai); }
        }
        // W3-MODAL (R8): RunDuel's separator (DuelModal.inc), on the same RespCtx. The EMULATING peer (emu_blocks:
        // peer_b / peer_fb, which must equal the split byte for byte) takes the split's behaviour -- the provider default
        // and the counted GAP opp_choice_split (t_gap_count is armed below, before any resolution) -- review fix.
        ModalInstallSeparator(&Y.resp, &X.st, /*remote=*/emu_blocks);
        if (X.cfg->deck != nullptr && ModalListHasOppChoice(X.cfg->deck->mainboard) && !Y.resp.x_ai)
        { Y.resp.x_ai = std::make_shared<const AIEngine>(*X.ai); }
        duelhook::t_devil = duelhook::DevilDefender{ &X.st, Y.devil_removal, Y.devil_soon, &DevilKillChoice, Y.cfg->provider };
        if (Y.cfg->human != nullptr)
        {
            t_human_devil = Y.cfg->human;
            duelhook::t_devil.human_choice = &HumanDevilChoice;
        }
        // W3-CC: Y's own Confusion in the Ranks choice for its entrant inside X's real turn (as RunDuel).
        duelhook::t_exchange_choice = duelhook::ExchangeChooser{ &X.st, &ExchangeChoice, Y.cfg->provider };
        if (Y.cfg->human != nullptr)
        {
            t_human_exchange = Y.cfg->human;
            duelhook::t_exchange_choice.choose = &HumanExchangeChoice;
        }
        if (emu_blocks)
        {
            emu_x_ = &X;
            t_gap_count = &gaps;
            t_gap_cfg = &cfg_;
            t_zone_gap = &NoteGap;   // W3-LDF: zone-wire gaps count like the other emulated gaps
            xmodel_ = X.cfg;
            t_emu = this;
            ctrlblock::SetDuelBlockHook(&X.st, &EmuBlocks, this);
            duelhook::t_devil.kill_choice = &EmuDevil;
            if (Y.cfg->human != nullptr) { duelhook::t_devil.human_choice = &EmuDevil; }
            duelhook::t_exchange_choice.choose = &EmuExchange;   // W3-CC: the split's request, emulated in process
            if (Y.cfg->respond)
            {
                duelhook::t_combat_response = &EmuCombatResponse;
                duelhook::t_cycle_response = &EmuCycleResponse;
                duelhook::t_end_step_response = &EmuEndStepResponse;
            }
            if (Y.cfg->blocks == Blocks::Searched) { duelhook::t_annihilator = &EmuAnnihilator; }
            duelhook::t_defender_pick = &EmuDefenderPick;   // W3-ZN
            duelhook::t_priority = &EmuWindow;
        }
    }
    long long BlockCpu() const override { return Y.block.cpu_us; }
    const GameState* DeadState() const override
    { return (Y.resp.turn_over && Y.resp.dead_state) ? Y.resp.dead_state.get() : nullptr; }
    void Uninstall(Side&) override
    {
        ModalUninstallSeparator();   // W3-MODAL (R8)
        t_emu = nullptr;
        emu_x_ = nullptr;
        t_gap_count = nullptr;
        t_gap_cfg = nullptr;
        t_zone_gap = nullptr;   // W3-LDF
        t_resp = nullptr;
        t_annih = nullptr;
        duelhook::t_annihilator = nullptr;
        t_zn = nullptr;                          // W3-ZN
        duelhook::t_defender_pick = nullptr;
        duelhook::t_combat_response = nullptr;
        duelhook::t_cycle_response = nullptr;
        duelhook::t_end_step_response = nullptr;
        duelhook::t_priority = nullptr;
        duelhook::t_real = nullptr;
        Y.resp.x_ai.reset();
        Y.block.has_preset = false;
        ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
    }
    bool Deviated() const override { return Y.block.deviated; }
    bool XDead() const override { return Y.resp.x_dead; }
    void AfterXTurn(Side& X) override
    {
        X.given.perms.insert(X.given.perms.end(), Y.resp.added_perms.begin(), Y.resp.added_perms.end());
        if (X.cfg->life_taken_only) { X.dmg_in += Y.resp.x_window_dmg; }
    }
    const GameState* Mirror(std::string& digest) override { digest = HalfTurnDigest(Y.st); return &Y.st; }
    bool AfterTurn(const std::vector<Msg>& msgs, int x_life, std::vector<Msg>& reply,
                   std::vector<std::string>* applied) override
    {
        bool y_lost = false;
        const int gi = cfg_.game_index;
        Y.thread.Run([&]
        {
            auto choose_pitch = [&](const GameState& s, const std::vector<int>& cands)
            {
                if (Y.cfg->human != nullptr && !cands.empty())
                {
                    // A human responder pitches the green card of its choice (no pass: the cast is committed). Normally
                    // asked at the cast (CastHumanFov's preset); this is the fallback when that card has left the hand.
                    HumanAsk a;
                    a.type = "duel_fov_pitch";
                    a.prompt = "Force of Vigor: exile which green card from your hand?";
                    for (int n : cands)
                    {
                        std::string nm = std::to_string(n);
                        for (const Card& h : s.players[0].hand) { if (h.m_number == n) { nm = h.m_name.str(); break; } }
                        a.options.push_back(HumanOption{ "Exile " + nm, { n } });
                    }
                    return cands[static_cast<std::size_t>(std::clamp(Y.cfg->human->Ask(a), 0,
                                                                     static_cast<int>(cands.size()) - 1))];
                }
                const std::vector<int> key = PitchKey(s, cands);
                for (const RespCtx::PitchMemo& m : Y.resp.pitch_memo)
                {
                    if (m.key == key) { ++Y.pitch_n; Y.pitch_ties += m.ties; return m.pick; }
                }
                long long pc = 0;
                const int pick = SearchPitch(*Y.cfg, *Y.ai, s, cands, PitchSeed(Y.resp), cfg_.abandon_units, gi,
                                             Y.cfg->pitch_res, Y.pitch_ties, pc);
                ++Y.pitch_n;
                Y.pitch_cpu_us += pc;
                return pick;
            };
            if (ApplyResponses(Y.st, Y.resp, choose_pitch)) { Y.msgs_since_turn = true; }
            Y.resp.y_ai.reset();
            Y.resp.y_st.reset();
            const bool y_changed = Apply(Y.st, msgs, applied, &reply, x_life);
            for (const Msg& m : msgs) { if (m.kind == MsgKind::Life && m.amount < 0) { Y.dmg_in -= m.amount; } }
            if (!msgs.empty() && (y_changed || !OnlyLifeEvents(msgs))) { Y.msgs_since_turn = true; }
            y_lost = Lost(Y);
            for (const Msg& m : msgs)
            {
                if ((m.kind == MsgKind::Mill || m.kind == MsgKind::ExileTop || m.kind == MsgKind::ExileUntilMv
                     || m.kind == MsgKind::ExileName) && Y.st.players[0].library.empty())
                { y_lost = true; break; }
            }
        });
        return y_lost;
    }
    int Life() const override { return Y.st.players[0].life; }
    bool IsLost() override { return Lost(Y); }
    int ViewLifeOf() override { return ViewLife(Y); }
    std::vector<std::string> EndHalf() override
    {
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
        return Y.resp.lines;
    }

    // ---- scratch mode: X is remote; Y's hook code runs on a scratch import of X's export ----
    void SetXModel(const SideConfig* xm) { xmodel_ = xm; }
    json Blocks(const json& req)
    {
        const wire::CombatView cv = wire::CombatFromJson(req.at("combat"));
        ctrlblock::Plan plan;
        json out;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), 0x424C4Bull);
            const std::vector<int> atk = wire::IndicesOf(xs, cv.atk);
            if (atk.size() != cv.atk.size())
            { throw wire::ProtocolGap("blocks: an attacker of the combat view is not on the imported battlefield"); }
            const GameState* const saved_real = Y.resp.real;
            Y.resp.real = &xs;
            RespCtx* const saved = t_resp;
            t_resp = Y.cfg->respond ? &Y.resp : nullptr;
            plan = BlockHook(xs, atk, cv.exalted_bonus, cv.declared_n, &Y.block);
            t_resp = saved;
            Y.resp.real = saved_real;
            // ctrlblock::Plan rows already hold the blockers' CARD NUMBERS (Blocking.h), and the scratch import keeps
            // the active state's numbers, so the plan goes on the wire as it is. (It used to index xs.battlefield by
            // those numbers -- an out-of-range read, the 2026-12-09 cmp SIGSEGV -- and the receivers mapped the rows
            // back through IndicesOf, so a block survived only by accident.)
            out["plan"] = wire::PlanToJson(plan);
        });
        out["deviated"] = Y.block.deviated;
        return out;
    }
    // W3-CC: Y's exchange choice on a scratch import of X's export: `entrant` and `cands` travel as CARD NUMBERS (the
    // import keeps the active state's numbers, never its battlefield indices); the reply names the chosen card (0 = none).
    json ExchangeChoiceReq(const json& req)
    {
        int pick = 0;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), 0x43435843ull);
            std::vector<int> idx;
            for (const int num : req.at("cands").get<std::vector<int>>())
            { const int bi = ExchangeFindByNumber(xs, num); if (bi >= 0) { idx.push_back(bi); } }
            int bi = -1;
            if (Y.cfg->human != nullptr)
            {
                HumanSide* const saved = t_human_exchange;
                t_human_exchange = Y.cfg->human;
                bi = HumanExchangeChoice(xs, 1, req.at("entrant").get<int>(), idx);
                t_human_exchange = saved;
            }
            else { bi = SearchExchangeChoice(xs, 1, req.at("entrant").get<int>(), idx, Y.cfg->provider); }
            if (bi >= 0) { pick = xs.battlefield[static_cast<std::size_t>(bi)].card.m_number; }
        });
        return json{ { "pick", pick } };
    }
    json Devil(const json& req)
    {
        bool through = false;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), 0x444556ull);
            if (Y.cfg->human != nullptr)
            {
                HumanSide* const saved = t_human_devil;
                t_human_devil = Y.cfg->human;
                through = HumanDevilChoice(xs, 1, req.at("amount").get<int>(), req.at("devil").get<int>());
                t_human_devil = saved;
            }
            else
            { through = SearchDevilKillChoice(xs, 1, req.at("amount").get<int>(), req.at("devil").get<int>(), Y.cfg->provider); }
        });
        return json{ { "through", through } };
    }
    // THE RESPONSES (combat_response, cycle_response, end_step_response): Y's UNCHANGED hook on a scratch import of X's
    // export, its changes to that state recorded (RespCtx::x_ops) for X to replay. What Y did stays in Y.resp (wave_ex,
    // wave_spent, fov_cast, pending_pitch) and Y.block (the joint search's preset plan, in card numbers), exactly as
    // in-process, for ApplyResponses and the blocks request that follows.
    // With a Force of Vigor in hand the window scorer (ScorerFor) also needs the active side's engine and its Given:
    // the Given comes in the request ("given", X's projection record of Y), and the engine is a FRESH one for this
    // process's model of X (FreshXAi; in-process it is a copy of X's live engine -- the scorer copies it again and drops
    // its committed line, so only the engine's internal caches differ). A missing input would fall back to the leaf
    // scorer silently, so it is a ProtocolGap here instead.
    template <class F>
    json ScratchResponse(const json& req, std::uint64_t salt, const char* what, F&& hook)
    {
        std::optional<Given> xg;
        std::shared_ptr<const AIEngine> xai;
        if (!Y.resp.fov.empty())
        {
            if (!req.contains("given"))
            { throw wire::ProtocolGap(std::string(what) + ": a Force of Vigor in hand needs the active side's given"); }
            xg = wire::GivenFromJson(req.at("given"));
            xai = FreshXAi();
        }
        json out;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), salt);
            std::vector<RespCtx::XOp> ops;
            const GameState* const saved_real = Y.resp.real;
            const Given* const saved_given = Y.resp.x_given;
            std::shared_ptr<const AIEngine> saved_ai = Y.resp.x_ai;
            RespCtx* const saved = t_resp;
            Y.resp.real = &xs;
            Y.resp.x_ops = &ops;
            if (xg) { Y.resp.x_given = &*xg; Y.resp.x_ai = xai; }
            t_resp = &Y.resp;
            const int u0 = Y.resp.x_unsplit;
            // The Force counter step's real answers (FovCounterStep): X's real hand, fetched once Y's choice is fixed.
            std::function<void(GameState&)> saved_hand = std::move(Y.resp.x_hand);
            const bool saved_known = Y.resp.x_hand_known;
            int miss = 0;
            Y.resp.x_hand_known = false;
            Y.resp.x_hand = [&](GameState& g)
            {
                miss += HandSwap(g, CardsFromJson(FetchXHand().at("hand")));
                Y.resp.x_hand_known = true;
            };
            ArmXOp(nullptr, nullptr);   // W3-R45 / R4: CastFov's counter-answer library ops (window_x_op)
            const DuelLifeScope life_rec(xs);   // the counter-answer patch carries X's life events (CastFov)
            const bool changed = hook(xs);
            miss += Y.resp.x_xop_miss;
            DisarmXOp(out);
            Y.resp.x_hand = std::move(saved_hand);
            Y.resp.x_hand_known = saved_known;
            if (miss > 0) { out["hand_pool_miss"] = miss; }
            if (Y.resp.x_unsplit > u0) { out["unsplit"] = Y.resp.x_unsplit - u0; }
            t_resp = saved;
            Y.resp.x_ai = std::move(saved_ai);
            Y.resp.x_given = saved_given;
            Y.resp.x_ops = nullptr;
            Y.resp.real = saved_real;
            out["ops"] = OpsToJson(ops);
            out["changed"] = changed;
        });
        if (xai) { xai_thread_.Run([&] { xai.reset(); }); }   // destroyed on the thread that built it
        return out;
    }
    json CombatResp(const json& req)
    {
        const wire::CombatView cv = wire::CombatFromJson(req.at("combat"));
        return ScratchResponse(req, 0x435253ull, "combat_response", [&](GameState& xs)
        {
            std::vector<int> atk = wire::IndicesOf(xs, cv.atk);
            if (atk.size() != cv.atk.size())
            { throw wire::ProtocolGap("combat_response: an attacker of the combat view is not on the imported battlefield"); }
            int declared_n = cv.declared_n;
            return CombatResponse(xs, atk, cv.exalted_bonus, declared_n);
        });
    }
    json CycleResp(const json& req)
    {
        const std::string name = req.at("cycled").get<std::string>();
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        if (d == nullptr) { throw wire::ProtocolGap("cycle_response: unknown cycled card '" + name + "'"); }
        return ScratchResponse(req, 0x435943ull, "cycle_response", [&](GameState& xs) { return CycleResponse(xs, *d); });
    }
    json EndStepResp(const json& req)
    {
        return ScratchResponse(req, 0x454E44ull, "end_step_response", [&](GameState& xs) { return EndStepResponse(xs); });
    }
    // THE WINDOW (WP10; docs/design/duel-proc-split-plan.md "The window split under NC"): GenericWindow itself, unchanged,
    // on a scratch import of X's export (X's hidden zones sampled), with X's Given and a fresh engine for this process's
    // model of X (the scorer's inputs, as the Force responses). X's REAL hand reaches the scratch only through
    // RespCtx::x_hand, a nested `window_hand` request that GenericWindow makes once Y's choice is fixed (nc on; with nc
    // off the legacy joint search reads it first). The reply: the scratch's change as a state patch (the Wave sync, Y's
    // option, X's answer, the resolution and SBA, the countered spell), whether the choice was taken, the spell's
    // countered flag and remapped targets, the after-resolve part (kept here, run by `window_after`), the projections
    // put onto X's battlefield and the damage dealt to X (X's Given / dmg_in), and the game-over verdict. What Y did
    // stays in Y.resp (owner_ops, gw counters, log lines) exactly as in-process.
    json Window(const json& req)
    {
        if (!req.contains("given")) { throw wire::ProtocolGap("window: the request needs the active side's given"); }
        const Given xg = wire::GivenFromJson(req.at("given"));
        // An EMPTY menu (the common case) declines at once, as GenericWindow does, without the scorer's engine.
        bool empty = false;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), 0x57494Eull);
            const SiteHold h(req.at("site"), xs);
            const GameState* const saved_real = Y.resp.real;
            RespCtx* const saved = t_resp;
            Y.resp.real = &xs;
            t_resp = &Y.resp;
            GameState own;
            std::vector<duelresp::Option> menu;
            // The responder's menu only for ITS windows (GenericWindowY's gate: a responder with no duel menu, or a
            // window named only for X's own answer, builds none).
            const unsigned bit = duelhook::WindowBit(h.site.window);
            if ((Y.resp.y_menu != nullptr || h.site.window == duelhook::Window::ChainCopy) && Y.resp.owner != nullptr
                && (Y.resp.win_mask & bit) != 0)
            { BuildWindowMenu(Y.resp, xs, h.site, own, menu); }
            t_resp = saved;
            Y.resp.real = saved_real;
            empty = menu.empty() && (Y.resp.x_win_mask & bit) == 0;
        });
        if (empty)
        {
            return json{ { "patch", json::object() }, { "taken", false }, { "countered", false }, { "added", json::array() },
                         { "x_dmg", 0 } };
        }
        std::shared_ptr<const AIEngine> xai = FreshXAi();
        json out;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), 0x57494Eull);
            SiteHold h(req.at("site"), xs);
            duelhook::PrioritySite& site = h.site;
            const GameState pristine = xs;
            std::vector<Target> tg0;
            std::string pin0;   // the spell's fixed-burn pin before the window (Option::drop_spell_targets rewrites it)
            if (site.spell != nullptr) { tg0 = site.spell->targets; pin0 = site.spell->tutor_target; }
            std::vector<Card> real_hand;
            bool fetched = false;
            int miss = 0;
            const GameState* const saved_real = Y.resp.real;
            const Given* const saved_given = Y.resp.x_given;
            std::shared_ptr<const AIEngine> saved_ai = Y.resp.x_ai;
            RespCtx* const saved = t_resp;
            std::function<void(GameState&)> saved_hand = std::move(Y.resp.x_hand);
            const bool saved_known = Y.resp.x_hand_known;
            const bool tt0 = duelhook::t_turn_over;
            const duelhook::PriorityFn w0 = duelhook::t_priority;
            const auto c0 = duelhook::t_combat_response;
            const auto y0 = duelhook::t_cycle_response;
            const auto e0 = duelhook::t_end_step_response;
            const auto a0 = duelhook::t_annihilator;
            const auto zn0 = duelhook::t_defender_pick;   // W3-ZN
            Y.resp.real = &xs;
            Y.resp.x_given = &xg;
            Y.resp.x_ai = xai;
            Y.resp.x_hand_known = false;
            Y.resp.x_hand = [&](GameState& g)
            {
                real_hand = CardsFromJson(FetchXHand().at("hand"));
                miss += HandSwap(g, real_hand);
                fetched = true;
                Y.resp.x_hand_known = true;
            };
            ArmXOp(&real_hand, &fetched);   // W3-R45 / R4: the real path's library ops (window_x_op)
            t_resp = &Y.resp;
            // X's life events (DuelLifeEv) are recorded on X's REAL state only; here the scratch stands in for it.
            const DuelLifeScope life_rec(xs);
            const std::size_t added0 = Y.resp.added_perms.size();
            const int dmg0 = Y.resp.x_window_dmg;
            const bool over0 = Y.resp.turn_over;
            const bool taken = GenericWindow(xs, site);
            t_resp = saved;
            Y.resp.x_hand = std::move(saved_hand);
            Y.resp.x_hand_known = saved_known;
            Y.resp.x_ai = std::move(saved_ai);
            Y.resp.x_given = saved_given;
            Y.resp.real = saved_real;
            duelhook::t_turn_over = tt0;   // GameOverCheck's thread-local effects belong to X's thread (the stub's)
            duelhook::t_priority = w0;
            duelhook::t_combat_response = c0;
            duelhook::t_cycle_response = y0;
            duelhook::t_end_step_response = e0;
            duelhook::t_annihilator = a0;
            duelhook::t_defender_pick = zn0;
            GameState pre = pristine;
            if (fetched) { (void)HandSwap(pre, real_hand); }
            // W3-R45 / R4: the library moves the real path made were mirrored on X's real state by window_x_op as they
            // happened; the patch (which carries no library) must not name them as a gap.
            if (Y.resp.x_xop_used && Y.resp.x_xop_unsupported == 0) { xop::ExemptMirrored(pre, xs); }
            miss += Y.resp.x_xop_miss;
            DisarmXOp(out);
            out["patch"] = StatePatchOf(pre, xs, fetched);
            out["taken"] = taken;
            out["countered"] = site.countered;
            if (site.spell != nullptr && !(site.spell->targets == tg0))
            {
                json nums = json::array();
                for (const Target& t : site.spell->targets)
                {
                    const bool perm = t.type == Target::Type::Permanent && t.permanent_index >= 0
                                   && t.permanent_index < static_cast<int>(xs.battlefield.size());
                    nums.push_back(perm ? xs.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number : 0);
                }
                out["spell_targets"] = std::move(nums);
            }
            if (site.spell != nullptr && site.spell->tutor_target != pin0) { out["spell_pin"] = site.spell->tutor_target; }
            if (site.after_resolve)
            {
                out["after"] = static_cast<int>(after_fns_.size());
                after_fns_.push_back(std::move(site.after_resolve));
            }
            if (site.chain_next >= 0) { out["chain_next"] = site.chain_next; }
            json added = json::array();
            for (std::size_t i = added0; i < Y.resp.added_perms.size(); ++i)
            { added.push_back(json::array({ Y.resp.added_perms[i].first, Y.resp.added_perms[i].second })); }
            out["added"] = std::move(added);
            out["x_dmg"] = Y.resp.x_window_dmg - dmg0;
            if (Y.resp.turn_over && !over0) { out["turn_over"] = true; out["x_dead"] = Y.resp.x_dead; }
            if (miss > 0) { out["hand_pool_miss"] = miss; }
        });
        if (xai) { xai_thread_.Run([&] { xai.reset(); }); }   // destroyed on the thread that built it
        return out;
    }
    // window_after: the after-resolve part of a taken EtbTrigger option (PrioritySite::after_resolve, a closure over Y's
    // choice), run when X's spell has resolved: on a scratch import of X's export then, its change sent as a patch.
    json WindowAfter(const json& req)
    {
        const int id = req.at("after").get<int>();   // ("id" is the wire request number)
        if (id < 0 || id >= static_cast<int>(after_fns_.size()) || !after_fns_[static_cast<std::size_t>(id)])
        { throw wire::ProtocolGap("window_after: no after-resolve part " + std::to_string(id)); }
        json out;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), 0x574146ull);
            const GameState pre = xs;
            const DuelLifeScope life_rec(xs);
            after_fns_[static_cast<std::size_t>(id)](xs);
            out["patch"] = StatePatchOf(pre, xs, false);
        });
        return out;
    }
    // X's real hand for RespCtx::x_hand: from X's own state when X is in this process (the emulating peer), else the
    // nested `window_hand` request to X's process.
    json FetchXHand()
    {
        if (emu_x_ != nullptr) { return json{ { "hand", CardsToJson(emu_x_->st.players[0].hand) } }; }
        if (ws_ == nullptr) { throw wire::ProtocolGap("window_hand: no session to the active side"); }
        return ws_->Call("window_hand", json::object());
    }
    // W3-R45 / R4: one window_x_op (DuelXOp.h) for RespCtx::x_xop -- applied to X's own state when X is in this process
    // (the emulating peer; X's thread is blocked in the request this one is nested in), else sent to X's process.
    json FetchXOp(const json& op)
    {
        if (emu_x_ != nullptr)
        {
            const std::vector<Card> drawn = xop::ApplyReal(emu_x_->st, xop::OpFromJson(op));
            return xop::ReplyToJson(drawn, emu_x_->st.players[0].hand);
        }
        if (ws_ == nullptr) { throw wire::ProtocolGap("window_x_op: no session to the active side"); }
        return ws_->Call("window_x_op", json{ { "xop", op } });
    }
    // W3-R45 / R4: installs RespCtx::x_xop for one scratch run; `real_hand` / `fetched` are the run's record of the
    // active side's real hand BEFORE the window's changes (the patch's `pre`): a draw op that arrives before any
    // window_hand fetch supplies it (the reply's hand less the cards just drawn).
    void ArmXOp(std::vector<Card>* real_hand, bool* fetched)
    {
        Y.resp.x_xop_used = false;
        Y.resp.x_xop_unsupported = 0;
        Y.resp.x_xop_miss = 0;
        Y.resp.x_xop = [this, real_hand, fetched](const json& op) -> json
        {
            json rep = FetchXOp(op);
            if (fetched != nullptr && !*fetched && op.at("op").get<std::string>() == "draw")
            {
                std::vector<Card> hand = CardsFromJson(rep.at("hand"));
                for (const Card& d : CardsFromJson(rep.at("drawn")))
                {
                    const auto it = std::find_if(hand.begin(), hand.end(), [&d](const Card& c) { return c.m_number == d.m_number; });
                    if (it != hand.end()) { hand.erase(it); }
                }
                if (real_hand != nullptr) { *real_hand = std::move(hand); }
                *fetched = true;
            }
            return rep;
        };
    }
    void DisarmXOp(json& out)
    {
        if (Y.resp.x_xop_unsupported > 0) { out["xop_unsupported"] = Y.resp.x_xop_unsupported; }
        Y.resp.x_xop = nullptr;
    }
    proc::WireSession* ws_ = nullptr;   // the session to the active side's process (scratch mode)
    // annihilator (R2-7 / R2-8): Y's UNCHANGED AnnihilatorHook on a scratch import of X's export, with Y's own blocking
    // and response contexts as in-process; the Wave exiles it spends first are recorded (RespCtx::x_ops) for X to replay,
    // what Y did with them stays in Y.resp (wave_ex, wave_spent, the sacrificed Waves' counters).
    json Annih(const json& req)
    {
        const wire::CombatView cv = wire::CombatFromJson(req.at("combat"));
        json out;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), 0x414E4Eull);
            std::vector<int> atk = wire::IndicesOf(xs, cv.atk);
            if (atk.size() != cv.atk.size())
            { throw wire::ProtocolGap("annihilator: an attacker of the combat view is not on the imported battlefield"); }
            int declared_n = cv.declared_n;
            std::vector<RespCtx::XOp> ops;
            AnnihCtx a{ &xs, &Y.st, &Y.block, Y.cfg->respond ? &Y.resp : nullptr, annih_.n };
            AnnihCtx* const saved = t_annih;
            t_annih = &a;
            if (a.resp != nullptr) { a.resp->x_ops = &ops; }
            std::vector<int> victims;
            const bool chosen = AnnihilatorHook(xs, 1, req.at("n").get<int>(), atk, declared_n, victims);
            if (a.resp != nullptr) { a.resp->x_ops = nullptr; }
            t_annih = saved;
            annih_.n = a.n;
            out["ops"] = OpsToJson(ops);
            out["rebuilt"] = a.rebuilt;
            out["chosen"] = chosen;
            out["victims"] = victims;
        });
        return out;
    }
    // defender_pick (W3-ZN): Y's UNCHANGED DefenderPickHook on a scratch import of X's export, with Y's own real state
    // and blocking context (budget, prune, provider, CPU booking; a human Y is asked in this process).
    json DefenderPick(const json& req)
    {
        json out;
        Y.thread.Run([&]
        {
            GameState xs = ScratchX(req.at("active"), 0x5A4E5049ull);   // "ZNPI"
            AnnihCtx a{ &xs, &Y.st, &Y.block, nullptr };
            AnnihCtx* const saved = t_zn;
            t_zn = &a;
            std::vector<int> picks;
            const bool chosen = DefenderPickHook(xs, 1, req.at("kind").get<int>(), req.at("n").get<int>(), picks);
            t_zn = saved;
            out["chosen"] = chosen;
            out["picks"] = picks;
        });
        return out;
    }
    json Export(bool reveal_hand = false)
    {
        json out;
        Y.thread.Run([&] { out["export"] = ExportJsonOf(Y, reveal_hand); });
        return out;
    }
    Side& Y;
    // duel-parworlds (DuelRunner.cpp ParWorldsCapture): a lane copies the emulating peer slot as it copies every
    // thread_local the side's real turn holds.
    static LocalPeer*& EmuSlot() { return t_emu; }

private:
    static thread_local LocalPeer* t_emu;
    static ctrlblock::Plan EmuBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus,
                                     int declared_n, void* ctx)
    {
        LocalPeer& p = *static_cast<LocalPeer*>(ctx);
        const json req{ { "combat", wire::CombatToJson(wire::CombatOf(s, atk_idx, declared_n, exalted_bonus)) },
                        { "active", ActiveExportOf(*p.emu_x_) } };
        const json r = p.Blocks(req);
        return PlanOfReply(r, atk_idx);
    }
    // The active side's request, as RemotePeer builds it: the export, and X's Given while Y holds a Force.
    json EmuReq(json req) const
    {
        req["active"] = ActiveExportOf(*emu_x_);
        if (!Y.resp.fov.empty()) { req["given"] = wire::GivenToJson(emu_x_->given); }
        return req;
    }
    static bool EmuCombatResponse(GameState& s, std::vector<int>& atk_idx, int exalted_bonus, int& declared_n)
    {
        LocalPeer& p = *t_emu;
        // The split asks only for a responder that is not inert (RemoteCombatResponse); an inert one declines either way.
        if (RespInert(p.Y.resp)) { return CombatResponse(s, atk_idx, exalted_bonus, declared_n); }
        const json req = p.EmuReq(json{ { "combat", wire::CombatToJson(wire::CombatOf(s, atk_idx, declared_n, exalted_bonus)) } });
        return ApplyCombatReply(s, p.CombatResp(req), atk_idx, declared_n);
    }
    // The cycle / end-step responses act only through a Force (!FovPayable declines); without one they run direct.
    static bool EmuCycleResponse(GameState& s, const CardDefinition& cycled)
    {
        LocalPeer& p = *t_emu;
        if (p.Y.resp.fov.empty()) { return CycleResponse(s, cycled); }
        return ApplyWindowReply(s, p.CycleResp(p.EmuReq(json{ { "cycled", cycled.card.m_name.str() } })));
    }
    static bool EmuEndStepResponse(GameState& s)
    {
        LocalPeer& p = *t_emu;
        if (p.Y.resp.fov.empty()) { return EndStepResponse(s); }
        return ApplyWindowReply(s, p.EndStepResp(p.EmuReq(json::object())));
    }
    // The split's window request, emulated: GenericWindow on a scratch import of X's export in Y's thread (LocalPeer::
    // Window, X's real hand fetched from X's state once Y's choice is fixed), its reply applied to X's real state, so
    // peer_fb == split on every gap-free duel.
    static bool EmuWindow(GameState& s, duelhook::PrioritySite& site)
    {
        RecordDeclaredAttackers(s, site);   // log only (DuelRunner.cpp, set8 burn item 2)
        if (site.kind != duelhook::PrioritySite::Kind::Window)
        {
            // W3-TRIG: the window request does not carry an S1 trigger site yet. When Y's trigger mask names this point
            // the in-process route may open an exchange here, so the duel is not comparable: a named GAP, never a
            // silent divergence. (0 on the base: no list answers a trigger.)
            if (RespCtx* rp = t_resp; rp != nullptr && &s == rp->real && !duelhook::TurnOver()
                && (rp->trig_mask & duelresp::KindBit(site.kind)) != 0) { NoteGap("trigger_window"); }
            return false;
        }
        LocalPeer& p = *t_emu;
        if (p.emu_x_ != nullptr && &s == &p.emu_x_->st)
        { NoteActiveCombatSplitGap(p.emu_x_->cfg->human != nullptr, s, site); }   // W3-OFF: as RemoteWindow
        RespCtx* rp = t_resp;
        if (!(rp != nullptr && &s == rp->real
              && (rp->y_menu != nullptr || site.window == duelhook::Window::ChainCopy) && rp->owner != nullptr
              && !duelhook::TurnOver() && ((rp->win_mask | rp->x_win_mask) & duelhook::WindowBit(site.window)) != 0))
        { return GenericWindow(s, site); }   // declines, as in-process
        // DIAGNOSTIC (MTG_DUEL_WINDOW_DIAG=1; log only): which members of X's real state the scratch import lacks at this
        // window (the hidden zones set equal first), i.e. what the responder's window search reads differently.
        static const bool s_wdiag = EnvOn("MTG_DUEL_WINDOW_DIAG");
        if (s_wdiag)
        {
            GameState xs = p.ScratchX(ActiveExportOf(*p.emu_x_), 0x57494Eull);
            xs.players[0].hand = s.players[0].hand;
            xs.players[0].library = s.players[0].library;
            GameState rs = s;
            ResolveDefs(xs);
            ResolveDefs(rs);
            std::string bd;
            if (!(xs.battlefield == rs.battlefield) && xs.battlefield.size() == rs.battlefield.size())
            {
                for (std::size_t i = 0; i < xs.battlefield.size(); ++i)
                {
                    if (xs.battlefield[i] == rs.battlefield[i]) { continue; }
                    const json a = wire::PermToJson(xs.battlefield[i]), b = wire::PermToJson(rs.battlefield[i]);
                    bd += " bf[" + std::to_string(i) + "] " + (a == b ? std::string("codec-equal") : a.dump() + " vs " + b.dump());
                }
            }
            std::fprintf(stderr, "[duel-wdiag] job=%s gi=%d window=%s diff=%s%s\n", p.cfg_.job, p.cfg_.game_index,
                         duelhook::WindowName(site.window), FcStateDiff(xs, rs).c_str(), bd.substr(0, 1200).c_str());
        }
        const json r = p.Window(json{ { "active", ActiveExportOf(*p.emu_x_) }, { "site", SiteToJson(s, site) },
                                      { "given", wire::GivenToJson(p.emu_x_->given) } });
        auto after_fn = [&p](int id) -> std::function<void(GameState&)>
        {
            LocalPeer* pp = &p;
            return [pp, id](GameState& g)
            {
                const json a = pp->WindowAfter(json{ { "after", id }, { "active", ActiveExportOf(*pp->emu_x_) } });
                ApplyPatchNoting(g, a.at("patch"), "window_after");
            };
        };
        std::shared_ptr<const GameState> dead;
        const bool taken = ApplyWindowResult(s, site, r, after_fn, dead);
        if (dead) { rp->dead_state = std::move(dead); }   // X's REAL state (GameOverCheck recorded the scratch's)
        return taken;
    }
    static bool EmuAnnihilator(GameState& s, int defender, int n, std::vector<int>& atk_idx, int& declared_n,
                               std::vector<int>& victims)
    {
        LocalPeer& p = *t_emu;
        if (defender != 1) { return false; }   // AnnihilatorHook declines any other defender
        const json req{ { "combat", wire::CombatToJson(wire::CombatOf(s, atk_idx, declared_n, 0)) },
                        { "active", ActiveExportOf(*p.emu_x_) }, { "n", n } };
        return ApplyAnnihReply(s, p.Annih(req), atk_idx, declared_n, victims);
    }
    static int EmuExchange(const GameState& s, int chooser, int entrant_number, const std::vector<int>& cands)
    {
        LocalPeer& p = *t_emu;
        if (chooser != 1) { return -1; }
        return ExchangeReplyIndex(s, p.ExchangeChoiceReq(ExchangeReqJson(ActiveExportOf(*p.emu_x_), s, entrant_number, cands)));
    }
    static bool EmuDefenderPick(GameState& s, int defender, int kind, int n, std::vector<int>& picks)   // W3-ZN
    {
        LocalPeer& p = *t_emu;
        if (defender != 1 || &s != &p.emu_x_->st) { return false; }   // the real state only (DefenderPickHook's guard)
        const json r = p.DefenderPick(json{ { "active", ActiveExportOf(*p.emu_x_) }, { "kind", kind }, { "n", n } });
        if (!r.at("chosen").get<bool>()) { return false; }
        picks = r.at("picks").get<std::vector<int>>();
        return true;
    }
    static bool EmuDevil(const GameState&, int defender, int amount, int devil_number)
    {
        LocalPeer& p = *t_emu;
        if (defender != 1) { return false; }
        const json r = p.Devil(json{ { "active", ActiveExportOf(*p.emu_x_) }, { "amount", amount }, { "devil", devil_number } });
        return r.at("through").get<bool>();
    }
    // A fresh engine for this process's model of X (the Force scorer's X side), built as ScratchForecast builds its
    // model engines, on its own thread (InstallThreadSettings is per thread; Y's thread keeps Y's).
    std::shared_ptr<const AIEngine> FreshXAi()
    {
        // DIAGNOSTIC (MTG_DUEL_LIVE_XAI=1, the emulating peer only, never the split): a copy of X's LIVE engine, as
        // in-process, in place of the fresh one -- attributes a peer_fb != inproc difference to the engine (or not).
        static const bool s_live = EnvOn("MTG_DUEL_LIVE_XAI");
        if (s_live && emu_x_ != nullptr && emu_x_->ai) { return std::make_shared<const AIEngine>(*emu_x_->ai); }
        std::shared_ptr<const AIEngine> out;
        xai_thread_.Run([&]
        {
            const SideConfig& m = *xmodel_;
            InstallThreadSettings(m);
            auto e = std::make_shared<AIEngine>(*m.profile, m.ModelDepth(), m.ModelBudgetMs());
            e->SetSearchPostCombat(m.second_main);
            if (m.turn_budget_ms >= 0 && m.model_depth < 0 && m.model_budget_ms < 0)
            { e->SetSearchSettings(m.depth, m.turn_budget_ms); }
            out = std::move(e);
        });
        return out;
    }
    GameState ScratchX(const json& exp, std::uint64_t salt)
    {
        const wire::PublicExport e = wire::ExportFromJson(exp);
        const int sgi = xmodel_->game_index >= 0 ? xmodel_->game_index : cfg_.game_index;
        std::vector<std::string> fid;
        GameState xs = proc::ImportScratch(e, *xmodel_->deck, xmodel_->seed, sgi,
                                           Y.resp.seed ^ salt ^ (static_cast<std::uint64_t>(e.turn) << 16),
                                           Y.cfg->deck->mainboard, &fid);
        if (exp.contains("scalars")) { ApplyStatePatch(xs, exp["scalars"]); }   // X's turn state (AllScalarsOf)
        if (exp.contains("hand_stamps"))
        { ApplyPublicHandStampsInternal(xs, exp["hand_stamps"].at(t_nc_known ? "known_on" : "known_off"),
                                e.seat[0].hand_revealed); }
        // THE CLAIRVOYANT ARM (ActiveExportOf): both sides nc off -> X's real hand, library (in order) and scalars, as the
        // in-process probes see them. The library's known-position metadata is public and stays as imported.
        if (exp.contains("clairvoyant") && !Y.cfg->nc)
        {
            const json& cv = exp["clairvoyant"];
            std::vector<Card> lib = CardsFromJson(cv.at("library"));
            Library& L = xs.players[0].library;
            if (lib.size() != L.size())
            { throw wire::ProtocolGap("clairvoyant export: the real library's size differs from the public one"); }
            for (std::size_t i = 0; i < lib.size(); ++i) { L.RawAt(i) = std::move(lib[i]); }
            xs.players[0].hand = CardsFromJson(cv.at("hand"));
            ApplyStatePatch(xs, cv.at("scalars"));
        }
        // DIAGNOSTIC (MTG_DUEL_REAL_HIDDEN=1, the emulating peer only, never the split): X's REAL hand and library in
        // the scratch -- attributes a peer_fb != inproc difference to the hidden zones' sampled order (or not).
        static const bool s_real_hidden = EnvOn("MTG_DUEL_REAL_HIDDEN");
        if (s_real_hidden && emu_x_ != nullptr)
        {
            xs.players[0].hand = emu_x_->st.players[0].hand;
            xs.players[0].library = emu_x_->st.players[0].library;
        }
        AttachProfile(xs, *xmodel_->profile);
        if (xmodel_->provider != nullptr) { xs.m_provider = xmodel_->provider; }
        return xs;
    }
    const DuelConfig& cfg_;
    const SideConfig* xmodel_ = nullptr;
    AnnihCtx annih_{};
    Side* emu_x_ = nullptr;
    PooledThread xai_thread_;
    // The taken windows' after-resolve parts, by id, for the whole duel: X's engine keeps an after-resolve part until a
    // spell with that number resolves (duelhook::t_after_resolve), possibly on a later turn, as in-process.
    std::vector<std::function<void(GameState&)>> after_fns_;
};
thread_local LocalPeer* LocalPeer::t_emu = nullptr;

// ---- RemotePeer -------------------------------------------------------------------------------------------------------
class RemotePeer;
thread_local RemotePeer* t_remote = nullptr;

class RemotePeer final : public Peer
{
public:
    // `model`: this process's model of the remote side (its full SideConfig in the driver; built from the OtherSpec in
    // the server), used for the forecast's scratch engine.
    RemotePeer(proc::WireSession& s, const SideConfig& model, const DuelConfig& cfg, const Side* viewer)
        : s_(s), model_(model), cfg_(cfg), viewer_(viewer) {}
    const SideConfig& Cfg() const override { return model_; }
    PublicView EndView() override
    {
        const json r = s_.Call("end_view", json::object());
        Note(r);
        return wire::ViewFromJson(r.at("view"));
    }
    bool EndApply(const std::vector<Msg>& m2, int s_life, std::vector<Msg>& reply, std::vector<std::string>* applied) override
    {
        const json r = s_.Call("end_apply", json{ { "msgs", wire::MsgsToJson(m2) }, { "from_life", s_life }, { "log", applied != nullptr } });
        Note(r);
        reply = wire::MsgsFromJson(r.at("reply"));
        Lines(r, applied);
        Remirror();
        return r.at("o_lost").get<bool>();
    }
    void Hop(const std::vector<Msg>& in, int from_life, std::vector<Msg>& reply, std::vector<std::string>* lines) override
    {
        const json r = s_.Call("hop", json{ { "msgs", wire::MsgsToJson(in) }, { "from_life", from_life }, { "log", lines != nullptr } });
        Note(r);
        reply = wire::MsgsFromJson(r.at("reply"));
        Lines(r, lines);
        Remirror();
    }
    YBrief Brief(const XInfo& x, int round, int oi, const DuelConfig&) override
    {
        const json r = s_.Call("view", json{ { "round", round }, { "oi", oi }, { "reads_lib", x.reads_lib },
                                             { "x_view_life", x.view_life }, { "x_own_windows", x.x_own_windows },
                                             { "x_search", x.search_count } });   // STAGE-2 MILL M-C2
        Note(r);
        YBrief b;
        b.pv = wire::ViewFromJson(r.at("view"));
        b.view_life = r.at("view_life").get<int>();
        b.life = life_;
        b.lost = lost_;
        b.blocks = wire::BlocksFromWire(r.at("blocks").get<std::string>());
        b.respond = r.at("respond").get<bool>();
        b.inert = r.at("inert").get<bool>();
        b.fov = r.at("fov").get<bool>();
        b.window = r.at("window").get<bool>();
        b.win_mask = r.value("win_mask", b.window ? ((1u << duelhook::kWindowCount) - 1u) : 0u);
        b.trig_mask = r.value("trig_mask", 0u);   // W3-TRIG: absent from an older peer = no trigger point
        b.devil_removal = r.at("devil_removal").get<int>();
        b.devil_soon = r.at("devil_soon").get<bool>();
        b.human = r.value("human", false);
        if (r.contains("real_hand"))   // W3-LDF (YBrief::real_hand)
        {
            b.real_hand_on = true;
            for (const json& c : r.at("real_hand")) { b.real_hand.push_back(wire::CardFromJson(c)); }
        }
        brief_ = b;
        return b;
    }
    void ForecastInto(std::optional<Forecast>& fc, const Side& X, const PublicView& pv, const PublicView& xv, int base_turn,
                      int turns, std::uint64_t fseed, const DuelConfig& cfg, long long& fcpu, long long* dev_cpu,
                      std::vector<Forecast>& fck, int nk) override
    {
        // Design 3.2 item 4a: the forecaster's own model of Y on a scratch state rebuilt from Y's export (Y's hidden
        // hand and library determinised with the forecast seed), never Y's real state or engine. One export serves
        // every joint sample (K JOINT SAMPLES: Y's state does not change between them).
        // TELEPATHY (duel-nc.md 7.8): the forecaster's board as it stands (xv) may reveal Y's hand although Y's state does
        // not show it yet (Y holds X as of Y's last turn); in-process, MakeForecast projects xv before it determinises.
        const json r = s_.Call("export", json{ { "reveal_hand", ViewRevealsHand(xv) } });
        ScratchForecast(fc, r.at("export"), model_, X, pv, xv, base_turn, turns, fseed, cfg, fcpu, dev_cpu, nullptr, 0,
                        &fck, nk);
    }
    void Install(Side& X) override
    {
        deviated_ = false;
        x_ = &X;
        t_remote = this;
        t_window_hand_src = &X.st;   // `window_hand` (nested in a window / response request) reads X's real hand
        t_window_xop_dst = &X.st;    // W3-R45 / R4: `window_x_op` moves X's real library
        added_.clear();
        x_dmg_ = 0;
        x_dead_ = false;
        dead_.reset();
        t_gap_count = &gaps;
        t_gap_cfg = &cfg_;
        t_zone_gap = &NoteGap;   // W3-LDF
        ctrlblock::SetDuelBlockHook(&X.st, &RemoteBlocks, this);
        if (brief_.blocks == Blocks::Searched) { duelhook::t_annihilator = &RemoteAnnihilator; }
        duelhook::t_defender_pick = &RemoteDefenderPick;   // W3-ZN (every blocks mode; the defender chooses)
        if (brief_.respond)
        {
            duelhook::t_combat_response = &RemoteCombatResponse;
            duelhook::t_cycle_response = &RemoteCycleResponse;
            duelhook::t_end_step_response = &RemoteEndStepResponse;
        }
        duelhook::t_priority = &RemoteWindow;
        ModalInstallSeparator(nullptr, &X.st, /*remote=*/true);   // W3-MODAL (R8): GAP opp_choice_split (no message yet)
        duelhook::t_real = &X.st;
        duelhook::t_devil = duelhook::DevilDefender{ &X.st, brief_.devil_removal, brief_.devil_soon, &RemoteDevil, nullptr };
        if (brief_.human) { duelhook::t_devil.human_choice = &RemoteDevil; }   // the human is asked in its own process
        duelhook::t_exchange_choice = duelhook::ExchangeChooser{ &X.st, &RemoteExchange, nullptr };   // W3-CC
    }
    long long BlockCpu() const override { return 0; }   // the defender's CPU is the other process's
    const GameState* DeadState() const override { return dead_.get(); }
    void Uninstall(Side&) override
    {
        ModalUninstallSeparator();   // W3-MODAL (R8)
        t_remote = nullptr;
        t_window_hand_src = nullptr;
        t_window_xop_dst = nullptr;   // W3-R45 / R4
        t_gap_count = nullptr;
        t_gap_cfg = nullptr;
        t_zone_gap = nullptr;   // W3-LDF
        x_ = nullptr;
        duelhook::t_annihilator = nullptr;
        duelhook::t_defender_pick = nullptr;   // W3-ZN
        duelhook::t_combat_response = nullptr;
        duelhook::t_cycle_response = nullptr;
        duelhook::t_end_step_response = nullptr;
        duelhook::t_priority = nullptr;
        duelhook::t_real = nullptr;
        ctrlblock::SetDuelBlockHook(nullptr, nullptr, nullptr);
    }
    bool Deviated() const override { return deviated_; }
    bool XDead() const override { return x_dead_; }
    bool AfterTurn(const std::vector<Msg>& msgs, int x_life, std::vector<Msg>& reply, std::vector<std::string>* applied) override
    {
        const json r = s_.Call("apply_turn", json{ { "msgs", wire::MsgsToJson(msgs) }, { "from_life", x_life }, { "log", applied != nullptr } });
        Note(r);
        reply = wire::MsgsFromJson(r.at("reply"));
        Lines(r, applied);
        Remirror();
        return r.at("y_lost").get<bool>();
    }
    int Life() const override { return life_; }
    bool IsLost() override { return lost_; }
    int ViewLifeOf() override { return view_life_; }
    void AfterXTurn(Side& X) override
    {
        X.given.perms.insert(X.given.perms.end(), added_.begin(), added_.end());
        if (X.cfg->life_taken_only) { X.dmg_in += x_dmg_; }
    }
    const GameState* Mirror(std::string& digest) override
    {
        // A's Telepathy can reveal Y's hand before Y has received A's projection, even at the initial human bind.
        // The viewer always owns side A (player 0 in its state); player 1 is the opponent whose hand it sees.
        const bool reveal_hand = viewer_ != nullptr && HandRevealed(viewer_->st, 1);
        const json r = s_.Call("mirror", json{ { "reveal_hand", reveal_hand } });
        const wire::PublicExport e = wire::ExportFromJson(r.at("export"));
        const int sgi = model_.game_index >= 0 ? model_.game_index : cfg_.game_index;
        const SideConfig& own = (&model_ == &cfg_.b) ? cfg_.a : cfg_.b;   // the importing side's list (ArmCrossSide)
        // Mirror runs on the driver thread, outside either side's InstallThreadSettings. Preserve every publicly known
        // card in this display-only import, including a Telepathy-revealed hand and earlier public reveals.
        struct MirrorKnowledge
        {
            bool canon = t_nc_canon, known = t_nc_known;
            MirrorKnowledge() { t_nc_canon = true; t_nc_known = true; }
            ~MirrorKnowledge() { t_nc_canon = canon; t_nc_known = known; }
        } knowledge;
        mirror_ = proc::ImportScratch(e, *model_.deck, model_.seed, sgi, 0x4D4952524F52ull ^ static_cast<std::uint64_t>(e.turn),
                                      own.deck->mainboard, nullptr);
        if (r.at("export").contains("scalars")) { ApplyStatePatch(mirror_, r.at("export")["scalars"]); }
        digest = r.at("digest").get<std::string>();
        mirror_live_ = true;
        return &mirror_;
    }
    std::vector<std::string> EndHalf() override
    {
        const json r = s_.Call("end_half", json::object());
        return r.at("lines").get<std::vector<std::string>>();
    }

private:
    void Note(const json& r)
    {
        life_ = r.at("life").get<int>();
        lost_ = r.at("lost").get<bool>();
        view_life_ = r.at("vlife").get<int>();
    }
    static void Lines(const json& r, std::vector<std::string>* out)
    {
        if (out == nullptr || !r.contains("lines")) { return; }
        for (const json& l : r.at("lines")) { out->push_back(l.get<std::string>()); }
    }
    json ExportX() const { return ActiveExportOf(*x_); }
    void Gap(const char* what)
    {
        ++gaps;
        std::fprintf(stderr, "[duel-split] job=%s gi=%d GAP %s (not split yet; this duel is not comparable)\n", cfg_.job,
                     cfg_.game_index, what);
    }
    static ctrlblock::Plan RemoteBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus,
                                        int declared_n, void* ctx)
    {
        RemotePeer& p = *static_cast<RemotePeer*>(ctx);
        const wire::CombatView cv = wire::CombatOf(s, atk_idx, declared_n, exalted_bonus);
        const json r = p.s_.Call("blocks", json{ { "combat", wire::CombatToJson(cv) }, { "active", p.ExportX() } });
        p.deviated_ = r.at("deviated").get<bool>();
        return PlanOfReply(r, atk_idx);
    }
    static int RemoteExchange(const GameState& s, int chooser, int entrant_number, const std::vector<int>& cands)
    {
        RemotePeer& p = *t_remote;
        if (chooser != 1) { p.Gap("exchange chooser != 1"); return -1; }
        return ExchangeReplyIndex(s, p.s_.Call("exchange_choice", ExchangeReqJson(p.ExportX(), s, entrant_number, cands)));
    }
    static bool RemoteDevil(const GameState& s, int defender, int amount, int devil_number)
    {
        RemotePeer& p = *t_remote;
        if (defender != 1) { p.Gap("devil defender != 1"); return false; }
        (void)s;
        const json r = p.s_.Call("devil", json{ { "active", p.ExportX() }, { "amount", amount }, { "devil", devil_number } });
        return r.at("through").get<bool>();
    }
    static bool RemoteAnnihilator(GameState& s, int defender, int n, std::vector<int>& atk_idx, int& declared_n,
                                  std::vector<int>& victims)
    {
        RemotePeer& p = *t_remote;
        if (defender != 1) { return false; }   // AnnihilatorHook declines any other defender
        if (&s != &p.x_->st) { return false; }   // the real state only (the in-process hook's `&s != real` guard)
        const json r = p.s_.Call("annihilator", json{ { "combat", wire::CombatToJson(wire::CombatOf(s, atk_idx, declared_n, 0)) },
                                                      { "active", p.ExportX() }, { "n", n } });
        return ApplyAnnihReply(s, r, atk_idx, declared_n, victims);
    }
    static bool RemoteDefenderPick(GameState& s, int defender, int kind, int n, std::vector<int>& picks)   // W3-ZN
    {
        RemotePeer& p = *t_remote;
        if (defender != 1) { return false; }   // DefenderPickHook declines any other defender
        if (&s != &p.x_->st) { return false; }   // the real state only
        const json r = p.s_.Call("defender_pick", json{ { "active", p.ExportX() }, { "kind", kind }, { "n", n } });
        if (!r.at("chosen").get<bool>()) { return false; }
        picks = r.at("picks").get<std::vector<int>>();
        return true;
    }
    static bool RemoteCombatResponse(GameState& s, std::vector<int>& atk_idx, int exalted_bonus, int& declared_n)
    {
        RemotePeer& p = *t_remote;
        if (&s != &p.x_->st) { return false; }   // the real state only (the in-process hook's `&s != real` guard)
        if (p.brief_.inert) { return false; }   // every response declines (in-process CombatResponse returns false)
        const json r = p.s_.Call("combat_response", p.Req(json{ { "combat", wire::CombatToJson(wire::CombatOf(s, atk_idx,
                                                                                    declared_n, exalted_bonus)) } }));
        return ApplyCombatReply(s, r, atk_idx, declared_n);
    }
    // Both act only through a Force of Vigor (CycleResponse / EndStepResponse return false at !FovPayable, which needs
    // one in hand), so without one they decline exactly as in-process and are not asked.
    static bool RemoteCycleResponse(GameState& s, const CardDefinition& cycled)
    {
        RemotePeer& p = *t_remote;
        if (&s != &p.x_->st) { return false; }   // the real state only (the in-process hook's `&s != real` guard)
        if (!p.brief_.fov) { return false; }
        return ApplyWindowReply(s, p.s_.Call("cycle_response", p.Req(json{ { "cycled", cycled.card.m_name.str() } })));
    }
    static bool RemoteEndStepResponse(GameState& s)
    {
        RemotePeer& p = *t_remote;
        if (&s != &p.x_->st) { return false; }   // the real state only (the in-process hook's `&s != real` guard)
        if (!p.brief_.fov) { return false; }
        return ApplyWindowReply(s, p.s_.Call("end_step_response", p.Req(json::object())));
    }
    // A response request: X's export, and X's Given while Y holds a Force (the window scorer's input).
    json Req(json req) const
    {
        req["active"] = ExportX();
        if (brief_.fov) { req["given"] = wire::GivenToJson(x_->given); }
        return req;
    }
    // GenericWindow's guards, then the window in Y's process (LocalPeer::Window): its reply applied to X's real state.
    static bool RemoteWindow(GameState& s, duelhook::PrioritySite& site)
    {
        RecordDeclaredAttackers(s, site);   // log only (DuelRunner.cpp, set8 burn item 2)
        RemotePeer& p = *t_remote;
        if (site.kind != duelhook::PrioritySite::Kind::Window)
        {
            // W3-TRIG: as EmuWindow -- an S1 trigger point Y's mask names is a GAP until the wire carries the site.
            if (&s == &p.x_->st && !duelhook::TurnOver() && (p.brief_.trig_mask & duelresp::KindBit(site.kind)) != 0)
            { p.Gap("trigger_window"); }
            return false;
        }
        if (&s != &p.x_->st) { return false; }   // the real state only (the in-process hook's `&s != real` guard)
        NoteActiveCombatSplitGap(p.x_->cfg->human != nullptr, s, site);   // W3-OFF (before the responder's mask test)
        if (duelhook::TurnOver()) { return false; }
        if ((p.brief_.win_mask & duelhook::WindowBit(site.window)) == 0) { return false; }
        const json r = p.s_.Call("window", json{ { "active", p.ExportX() }, { "site", SiteToJson(s, site) },
                                                 { "given", wire::GivenToJson(p.x_->given) } });
        for (const json& a : r.at("added")) { p.added_.emplace_back(a.at(0).get<int>(), a.at(1).get<bool>()); }
        p.x_dmg_ += r.at("x_dmg").get<int>();
        if (r.value("turn_over", false)) { p.x_dead_ = r.at("x_dead").get<bool>(); }
        auto after_fn = [&p](int id) -> std::function<void(GameState&)>
        {
            RemotePeer* pp = &p;
            return [pp, id](GameState& g)
            {
                const json a = pp->s_.Call("window_after", json{ { "after", id }, { "active", pp->ExportX() } });
                ApplyPatchNoting(g, a.at("patch"), "window_after");
            };
        };
        return ApplyWindowResult(s, site, r, after_fn, p.dead_);
    }
    proc::WireSession& s_;
    const SideConfig& model_;
    const DuelConfig& cfg_;
    const Side* viewer_ = nullptr;
    YBrief brief_;
    Side* x_ = nullptr;
    bool deviated_ = false;
    // The windows' effects on X's side this turn (RespCtx::added_perms / x_window_dmg / the game over, in-process).
    std::vector<std::pair<int, bool>> added_;
    int x_dmg_ = 0;
    bool x_dead_ = false;
    std::shared_ptr<const GameState> dead_;
    int life_ = 20, view_life_ = 20;
    bool lost_ = false;
    GameState mirror_;   // Mirror(): the remote side's public mirror (the human route's frames read it; stable address)
    // The mirror follows Y's REAL state wherever the active side's half changes it (the batch after X's turn, an end-step
    // sync, a bounce hop), as the in-process human's live pointer to Y's state does: the human's frames later in the same
    // half (the own-end sweep) read the opponent as it now stands (viewer e2e s11 frame 27, 2026-12-14: the mirror still
    // held the Mountains Opalescence had killed at A's end step). Only once the human route has asked for a mirror.
    bool mirror_live_ = false;
    void Remirror()
    {
        if (!mirror_live_) { return; }
        std::string d;
        (void)Mirror(d);
    }
};

// Y's state facts every Y-op reply carries (RemotePeer::Note).
void Facts(LocalPeer& p, json& out)
{
    out["life"] = p.Life();
    out["lost"] = p.IsLost();
    out["vlife"] = p.ViewLifeOf();
}

// The responder's operations, answered by whichever process holds Y.
json ServeYOp(LocalPeer& p, const XInfo& x, const DuelConfig& cfg, const std::string& t, const json& req)
{
    json out = json::object();
    auto lines_of = [&](bool on, std::vector<std::string>& v) { return on ? &v : nullptr; };
    if (t == "view")
    {
        XInfo xi = x;
        xi.reads_lib = req.at("reads_lib").get<bool>();
        xi.view_life = req.at("x_view_life").get<int>();
        xi.x_own_windows = req.value("x_own_windows", 0u);
        xi.search_count = req.value("x_search", RespCtx::kNoSearchBase);   // STAGE-2 MILL M-C2
        const YBrief b = p.Brief(xi, req.at("round").get<int>(), req.at("oi").get<int>(), cfg);
        out["view"] = wire::ViewToJson(b.pv);
        out["view_life"] = b.view_life;
        out["blocks"] = wire::BlocksWire(b.blocks);
        out["respond"] = b.respond;
        out["inert"] = b.inert;
        out["fov"] = b.fov;
        out["window"] = b.window;
        out["win_mask"] = b.win_mask;
        if (b.trig_mask != 0) { out["trig_mask"] = b.trig_mask; }   // W3-TRIG: only when set (the base never sets it)
        out["devil_removal"] = b.devil_removal;
        out["devil_soon"] = b.devil_soon;
        out["human"] = b.human;
        if (b.real_hand_on)   // W3-LDF: only when the requester's list reads Y's hand
        {
            json h = json::array();
            for (const Card& c : b.real_hand) { h.push_back(wire::CardToJson(c)); }
            out["real_hand"] = std::move(h);
        }
    }
    else if (t == "end_view") { out["view"] = wire::ViewToJson(p.EndView()); }
    else if (t == "end_apply" || t == "hop" || t == "apply_turn")
    {
        const std::vector<Msg> in = wire::MsgsFromJson(req.at("msgs"));
        const int from_life = req.at("from_life").get<int>();
        std::vector<Msg> reply;
        std::vector<std::string> lines;
        std::vector<std::string>* lp = lines_of(req.value("log", false), lines);
        if (t == "end_apply") { out["o_lost"] = p.EndApply(in, from_life, reply, lp); }
        else if (t == "hop") { p.Hop(in, from_life, reply, lp); }
        else { out["y_lost"] = p.AfterTurn(in, from_life, reply, lp); }
        out["reply"] = wire::MsgsToJson(reply);
        out["lines"] = lines;
    }
    else if (t == "end_half") { out["lines"] = p.EndHalf(); }
    else if (t == "export") { return p.Export(req.value("reveal_hand", false)); }
    else if (t == "mirror")
    {
        // The human route's public mirror of Y (RemotePeer::Mirror): the export, and the digest of Y's REAL state.
        json o = p.Export(req.value("reveal_hand", false));
        p.Y.thread.Run([&] { o["digest"] = HalfTurnDigest(p.Y.st); });
        return o;
    }
    else if (t == "blocks") { return p.Blocks(req); }
    else if (t == "combat_response") { return p.CombatResp(req); }
    else if (t == "annihilator") { return p.Annih(req); }
    else if (t == "defender_pick") { return p.DefenderPick(req); }   // W3-ZN
    else if (t == "cycle_response") { return p.CycleResp(req); }
    else if (t == "end_step_response") { return p.EndStepResp(req); }
    else if (t == "window") { return p.Window(req); }
    else if (t == "window_after") { return p.WindowAfter(req); }
    else if (t == "window_hand")
    {
        // Nested in this process's own window / response request: the responder's choice is fixed (GenericWindow /
        // FovCounterStep ask only then), so the active side's real hand may go.
        if (t_window_hand_src == nullptr) { throw wire::ProtocolGap("window_hand outside a window request"); }
        return json{ { "hand", CardsToJson(t_window_hand_src->players[0].hand) } };
    }
    else if (t == "window_x_op")
    {
        // W3-R45 / R4 (DuelXOp.h): one library operation of the exchange's REAL path, nested in this process's own window /
        // response request, applied RAW to X's real state on X's thread; the reply carries the real cards drawn and X's
        // real hand after it.
        if (t_window_xop_dst == nullptr) { throw wire::ProtocolGap("window_x_op outside a window request"); }
        const xop::Op o = xop::OpFromJson(req.at("xop"));
        const std::vector<Card> drawn = xop::ApplyReal(*t_window_xop_dst, o);
        return xop::ReplyToJson(drawn, t_window_xop_dst->players[0].hand);
    }
    else if (t == "devil") { return p.Devil(req); }
    else if (t == "exchange_choice") { return p.ExchangeChoiceReq(req); }   // W3-CC
    else { throw wire::ProtocolGap("unknown request '" + t + "'"); }
    Facts(p, out);
    return out;
}

// ---- one half-turn, in the active side's process ------------------------------------------------------------------------
struct HalfOut
{
    bool over = false;
    bool draw = false;
    int winner = 0;          // 1 = X, 2 = Y
    bool abandoned = false;
    int msgs = 0;
    bool extra_next = false;  // X takes an extra turn next
    bool half_end = false;    // the half reached its DuelConfig::on_half_turn point (the driver calls it for a remote X)
};
json HalfToJson(const HalfOut& h)
{
    return json{ { "over", h.over }, { "draw", h.draw }, { "winner", h.winner }, { "abandoned", h.abandoned },
                 { "msgs", h.msgs }, { "extra_next", h.extra_next }, { "half_end", h.half_end } };
}
HalfOut HalfFromJson(const json& j)
{
    HalfOut h;
    h.over = j.at("over").get<bool>();
    h.draw = j.at("draw").get<bool>();
    h.winner = j.at("winner").get<int>();
    h.abandoned = j.at("abandoned").get<bool>();
    h.msgs = j.at("msgs").get<int>();
    h.extra_next = j.at("extra_next").get<bool>();
    h.half_end = j.value("half_end", false);
    return h;
}

bool BounceP(Side& X, Peer& Y, std::vector<Msg>& reply, std::vector<std::string>& bounced, const DuelConfig& cfg, int& msgs)
{
    bool hopped = false;
    for (int hop = 0; hop < 4 && !reply.empty(); ++hop)
    {
        hopped = true;
        std::vector<Msg> in;
        in.swap(reply);
        std::vector<std::string> lines;
        if (hop % 2 == 0)
        {
            const int from_life = Y.Life();
            X.thread.Run([&]
            {
                const bool to_changed = Apply(X.st, in, cfg.log ? &lines : nullptr, &reply, from_life);
                for (const Msg& m : in) { if (m.kind == MsgKind::Life && m.amount < 0) { X.dmg_in -= m.amount; } }
                if (to_changed || !OnlyLifeEvents(in)) { X.msgs_since_turn = true; }
            });
            for (const std::string& l : lines) { bounced.push_back("reply to " + X.cfg->name + ": " + l); }
        }
        else
        {
            Y.Hop(in, X.st.players[0].life, reply, cfg.log ? &lines : nullptr);
            for (const std::string& l : lines) { bounced.push_back("reply to " + Y.Cfg().name + ": " + l); }
        }
        msgs += static_cast<int>(in.size());
    }
    return hopped;
}

void EndStepSyncP(Side& S, Peer& O, int rnd, const DuelConfig& cfg, int& msgs, const std::function<void()>& body,
                  bool& s_lost, bool& o_lost)
{
    PublicView pv2 = O.EndView();
    std::vector<Msg> m2;
    std::vector<std::string> notes2;
    S.thread.Run([&]
    {
        if (S.reads_lib) { CarryProjectedLibrary(S.st, pv2); }   // E8: a reader keeps its projected library (end_step_sync)
        const Given g2 = Project(S.st, pv2);
        DuelLifeScope life_rec(S.st);
        body();
        m2 = Diff(S.st, g2, S.cfg->channel, &notes2);
    });
    ++S.sw_syncs;
    std::vector<Msg> reply;
    std::vector<std::string> applied, bounced;
    const int s_life = S.st.players[0].life;
    o_lost = O.EndApply(m2, s_life, reply, cfg.log ? &applied : nullptr);
    msgs += static_cast<int>(m2.size());
    const bool hopped = BounceP(S, O, reply, bounced, cfg, msgs);
    s_lost = (hopped || HasLifeEvents(m2)) && Lost(S);
    o_lost = o_lost || ((hopped || HasLifeEvents(m2)) && O.IsLost());
    if (cfg.log)
    {
        const int gi = cfg.game_index;
        const char* nm = S.cfg->name.c_str();
        for (const std::string& m : applied)
        { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s (end step) %s\n", cfg.job, gi, rnd, nm, m.c_str()); }
        for (const std::string& m : bounced)
        { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s (end step) %s\n", cfg.job, gi, rnd, nm, m.c_str()); }
        for (const std::string& n : notes2)
        { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s (end step) %s\n", cfg.job, gi, rnd, nm, n.c_str()); }
    }
}

// RunDuel's loop body for one side's turn, X local, Y behind a Peer.
// TELEPATHY (duel-nc.md 7.8; as RunDuel, where GenericWindow's first lines do it): while X's hand is revealed, every
// priority point of X's turn marks what X holds on X's REAL state, whatever hook the peer installed (direct, emulated,
// remote, or none), so the marks are taken in X's own process at the same points as in-process.
thread_local GameState* t_tp_real = nullptr;
thread_local duelhook::PriorityFn t_tp_inner = nullptr;
bool TelepathyWindow(GameState& s, duelhook::PrioritySite& site)
{
    if (&s == t_tp_real) { MarkRevealedHand(s, s.active_player_index); }
    return t_tp_inner != nullptr ? t_tp_inner(s, site) : false;
}

HalfOut Half(Side& X, Peer& Y, int round, int oi, bool extra_turn, const DuelConfig& cfg)
{
    HalfOut out;
    const int gi = cfg.game_index;
    const char* xname = X.cfg->name.c_str();
    // FCOST O1 (as RunDuel): the active side's CPU at the half-turn's start (log only). The responder may live in the
    // other process, so the split's [duel-turn] carries no opp_cpu_ms.
    const long long cpu0_x = cfg.log ? SideCpuSoFarUs(X) : 0;
    const long long dev0_x = X.dev_cpu_us;
    auto sweep_out = [&] { bool o = false; X.thread.Run([&] { o = SweepEngineOut(X.st); }); return o; };
    int deferred_ends = 0;
    X.thread.Run([&] { deferred_ends = X.engine->TakeDeferredOpponentEndSteps(); });
    if (deferred_ends > 0 && sweep_out())
    {
        bool sx = false, sy = false;
        EndStepSyncP(X, Y, round, cfg, out.msgs, [&]
        {
            for (; deferred_ends > 0; --deferred_ends)
            { X.engine->RunDeferredOpponentEndStep(X.st, SweepWindow(X, /*own_end=*/false, round, cfg, gi, nullptr)); }
        }, sx, sy);
        if (sx || sy)
        {
            out.over = true;
            if (sx && sy) { out.draw = true; }
            else { out.winner = sy ? 1 : 2; }
            return out;
        }
    }
    XInfo xinfo = InfoOf(X);
    // X's own instant-speed windows in its coming turn, read on X's state as RunDuel reads them (x_own_windows).
    X.thread.Run([&]
    {
        xinfo.x_own_windows = opresp::ActiveWindows(X.st) | opresp::ReaperActiveWindows(X.st);   // + Gorgons: Reaper
        xinfo.search_count = X.st.search_count;   // STAGE-2 MILL M-C2
    });
    YBrief yb = Y.Brief(xinfo, round, oi, cfg);
    PublicView& pv = yb.pv;
    if (X.cfg->land_life && round > 1 && !extra_turn) { EndOfTurnFetchCracks(X, round, cfg, gi); }
    std::optional<Forecast> fc;
    std::vector<Forecast> fck;   // K JOINT SAMPLES: forecasts 1..K-1 (fc is sample 0), as RunDuel
    std::function<void()> dev_log;   // S8FIX LAZYFC: the deferred [duel-dev] line (printed before [duel-turn])
    const int nk = (X.cfg->nc && X.cfg->human == nullptr) ? std::max(1, X.cfg->nc_k) : 1;
    if (X.cfg->race && X.cfg->develop)
    {
        const std::uint64_t fseed = (Y.Cfg().seed * 0x9E3779B97F4A7C15ull) ^ (static_cast<std::uint64_t>(round) << 32)
                                  ^ (X.cfg->name == "A" ? 0x51ull : 0xA7ull);
        long long fcpu = 0;
        PublicView xv;
        const bool y_reads_lib = ReadsOpponentLibrary(Y.Cfg().deck->mainboard);   // E8 (ForecastViewLibrary)
        X.thread.Run([&] { xv = Snapshot(X.st); ForecastViewLibrary(xv, X.st, y_reads_lib, fseed); });
        xv.life = ViewLife(X);
        Y.ForecastInto(fc, X, pv, xv, X.st.turn_number + 1, X.cfg->develop_turns, fseed, cfg, fcpu, &X.dev_cpu_us, fck,
                       nck::ForecastCount(nk));   // vote-adaptive: the adaptive vote's ceiling under MTG_NCK_ADAPT_K (as RunDuel)
        X.dev_n += 1 + static_cast<int>(fck.size());
        X.dev_cpu_us += fcpu;
        if (cfg.log)
        {
            // FCOST O1 / S3 / S8FIX LAZYFC (DuelRunner.cpp DevForecastLog, as RunDuel): deferred forecasts print after the turn.
            const int life = xv.life;
            dev_log = [&cfg, gi, round, xname, life, fcpu, &fc, &fck]
            {
                const FcReads rd = CountFcReads(fc, fck);
                std::fprintf(stderr, "[duel-dev] job=%s gi=%d round=%d by=%s life=%d %s cpu_ms=%lld\n", cfg.job, gi, round,
                             xname, life, DevForecastLog(*fc).c_str(), (fcpu + rd.lazy_us) / 1000);
            };
            if (!(fc->lazy && fc->lazy->deferred)) { dev_log(); dev_log = nullptr; }   // up front: printed now
        }
    }
    pv.life = yb.view_life;
    std::vector<Msg> msgs;
    std::vector<std::string> notes;
    bool x_lost = false, x_won = false;
    const Blocks y_blocks = yb.blocks;
    X.thread.Run([&]
    {
        X.given = Project(X.st, pv);
        if (X.cfg->human != nullptr) { X.cfg->human->HalfLive(&X.st, &X.given); }   // duel sweep 8 (as RunDuel)
        // TELEPATHY (duel-nc.md 7.8; as RunDuel): while Y reveals X's hand, every card in it is seen (and stays known).
        if (X.cfg->nc) { MarkRevealedHand(X.st, 0); }
        DuelLifeScope life_rec(X.st);
        X.st.ctrl_block = y_blocks == Blocks::None
                        ? std::uint8_t{ 0 }
                        : static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
        for (; deferred_ends > 0; --deferred_ends) { X.engine->RunDeferredOpponentEndStep(X.st, true); }
        if (X.cfg->gifts && (X.gift_orchard || X.gift_cu)) { EndOfTurnGifts(X, round, cfg, gi); }
        const bool line_live = X.ai->CommittedLineSize() > 0;
        const bool same_view = !X.last_foreign_sig.empty() && ForeignSig(X.st) == X.last_foreign_sig;
        const bool skippable = line_live && same_view && !X.msgs_since_turn && !X.last_block_deviated;
        X.ai->DropCommittedLineForCtrlInject();
        const long long u0 = gamework::Used(), c0 = ThisThreadCpuUs(), b0 = Y.BlockCpu();
        Y.Install(X);
        const bool tp_marks = X.cfg->nc && HandRevealed(X.st, 0);   // TELEPATHY: priority points mark X's hand
        if (tp_marks)
        {
            t_tp_real = &X.st;
            t_tp_inner = duelhook::t_priority;
            duelhook::t_priority = &TelepathyWindow;
        }
        if (fc)
        {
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
        // K JOINT SAMPLES (NcK.h; as RunDuel): this side's K for its real turn and the hook installing sample k's forecast.
        NcKSamples nck_ctx;
        nck_ctx.f.push_back(fc ? &*fc : nullptr);
        for (Forecast& f : fck) { nck_ctx.f.push_back(&f); }
        nck::t_k = nk;
        nck::t_k_avail = static_cast<int>(nck_ctx.f.size());   // the worlds whose forecasts exist (vote-adaptive)
        nck::t_sample = &InstallNcKSample;
        nck::t_sample_ctx = &nck_ctx;
        nck::t_view_sample = &ResampleOpponentHidden;   // W3-LDF: no-op without a zone-view hand
        t_opp_real_hand = yb.real_hand_on ? &yb.real_hand : nullptr;   // W3-LDF (RealHandScope)
        // duel-parworlds (DuelParWorlds.h; MTG_DUEL_PAR_WORLDS, DEFAULT 0 = sequential): as RunDuel.
        if (parworlds::Mode()) { TurnSolver::SetPlanPoolPerThreadShare(parworlds::kPlanShare); }   // first set wins
        parworlds::t_hooks = (nk > 1 && parworlds::Threads() > 1) ? ParWorldsHooks() : nullptr;
        ParWorldsPrefetch pw_prefetch(nck_ctx.f, parworlds::t_hooks != nullptr ? nk : 1);
        // DUEL HIDDEN HAND H2 (logs/duel/duel-hiddenhand.md): joint sample 0's opponent hand is forecast 0's dealt hand.
        (void)AlignOpponentHandToForecast(X.st, fc ? &*fc : nullptr);
        dueldef::t_ah_real = &X.st;   // print-only trace attribution (MTG_DUEL_AH_TRACE)
        X.engine->RunDuelTurn(X.st);
        dueldef::t_ah_real = nullptr;
        nck::t_k_avail = 0;
        t_opp_real_hand = nullptr;
        parworlds::t_hooks = nullptr;
        nck::t_view_sample = nullptr;
        nck::t_k = 1;
        nck::t_sample = nullptr;
        nck::t_sample_ctx = nullptr;
        if (X.cfg->nc) { MarkRevealedHand(X.st, 0); }   // TELEPATHY: what X drew this turn was seen (as RunDuel)
        duelhook::t_devil = duelhook::DevilDefender{};
        t_human_devil = nullptr;
        duelhook::t_exchange_choice = duelhook::ExchangeChooser{};   // W3-CC
        t_human_exchange = nullptr;
        if (const GameState* dead = Y.DeadState()) { X.st = *dead; }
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
        t_lookahead.forecast = nullptr;
        Y.Uninstall(X);
        if (tp_marks)
        {
            t_tp_real = nullptr;
            t_tp_inner = nullptr;
        }
        Side::Bucket& bk = line_live ? X.live : X.fresh;
        const long long du = gamework::Used() - u0, dc = ThisThreadCpuUs() - c0 - (Y.BlockCpu() - b0);
        ++bk.n; bk.units += du; bk.cpu_us += dc;
        if (skippable) { ++X.skippable.n; X.skippable.units += du; X.skippable.cpu_us += dc; }
        X.last_block_deviated = Y.Deviated();
        X.msgs_since_turn = false;
        X.st.proven_no_win = false;
        X.abandoned = X.abandoned || gamework::Abandoned();
        Y.AfterXTurn(X);
        if (X.cfg->human != nullptr) { X.cfg->human->HalfLive(nullptr, nullptr); }
        msgs = Diff(X.st, X.given, X.cfg->channel, &notes);
        X.last_foreign_sig = ForeignSig(X.st);
        x_lost = (X.cfg->life_taken_only ? X.st.player_lost_on_draw : SideLost(X.st)) || Y.XDead();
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
    std::vector<std::string> applied;
    std::vector<Msg> reply;
    const int x_life = X.st.players[0].life;
    bool y_lost = Y.AfterTurn(msgs, x_life, reply, cfg.log ? &applied : nullptr);
    std::vector<std::string> bounced;
    const bool hopped = BounceP(X, Y, reply, bounced, cfg, out.msgs);
    if (hopped || HasLifeEvents(msgs))
    {
        x_lost = x_lost || Lost(X);
        y_lost = y_lost || Y.IsLost();
    }
    if (!(X.abandoned || y_lost || x_won || x_lost) && sweep_out())
    {
        bool sx = false, sy = false;
        const Forecast* fcp = fc ? &*fc : nullptr;
        EndStepSyncP(X, Y, round, cfg, out.msgs, [&]
        { if (SweepWindow(X, /*own_end=*/true, round, cfg, gi, fcp)) { PerformWaveOpalSweep(X.st, "our end step"); } }, sx, sy);
        x_lost = x_lost || sx;
        y_lost = y_lost || sy;
    }
    out.msgs += static_cast<int>(msgs.size());
    for (const Msg& m : msgs)
    {
        if (m.kind == MsgKind::Gift) { ++X.gifts; }
        else if (m.kind == MsgKind::Return) { ++X.returns; }
        else if (m.kind == MsgKind::Mill || m.kind == MsgKind::ExileTop) { X.milled += m.amount; }
    }
    const std::vector<std::string> rlines = Y.EndHalf();
    // s12fix-fitr (THE FIT R CARRY, DuelRunner.cpp): every read of this half-turn's forecasts is done; keep world 0's R.
    if (FcRCarryOn() || FcRCarryVerifyOn()) { X.fitr_carry = FcFitRHarvest(fc, X.fitr_carry); }
    if (cfg.log)
    {
        if (dev_log) { dev_log(); }   // S8FIX LAZYFC: the deferred [duel-dev] line
        const FcReads rd = CountFcReads(fc, fck);   // S8FIX LAZYFC: fc_read / fc_made / fc_k (LOG ONLY)
        std::fprintf(stderr, "[duel-turn] job=%s gi=%d round=%d side=%s life=%d/%d opp_view=%d cpu_ms=%lld dev_ms=%lld "
                     "fc_read=%d fc_made=%d fc_k=%d\n", cfg.job, gi, round, xname, X.st.players[0].life, Y.Life(),
                     X.st.players[1].life, (SideCpuSoFarUs(X) - cpu0_x) / 1000, (X.dev_cpu_us - dev0_x) / 1000,   // FCOST O1
                     rd.read, rd.made, rd.k);
        for (const std::string& m : applied)
        { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, xname, m.c_str()); }
        for (const std::string& m : bounced)
        { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, xname, m.c_str()); }
        for (const std::string& n : notes)
        { std::fprintf(stderr, "[duel-msg] job=%s gi=%d round=%d from=%s %s\n", cfg.job, gi, round, xname, n.c_str()); }
        for (const std::string& n : rlines)
        { std::fprintf(stderr, "[duel-resp] job=%s gi=%d round=%d by=%s %s\n", cfg.job, gi, round, Y.Cfg().name.c_str(), n.c_str()); }
    }
    out.half_end = true;
    if (cfg.on_half_turn)
    {
        const bool x_is_a = X.cfg == &cfg.a;
        std::string yd;
        const GameState& ys = *Y.Mirror(yd);
        const std::string xd = HalfTurnDigest(X.st);
        cfg.on_half_turn(round, x_is_a, x_is_a ? X.st : ys, x_is_a ? ys : X.st, x_is_a ? xd : yd, x_is_a ? yd : xd);
    }
    if (X.abandoned || y_lost || x_won || x_lost)
    {
        out.over = true;
        if (X.abandoned) { out.abandoned = true; }
        else if ((y_lost || x_won) && x_lost) { out.draw = true; }
        else if (y_lost || x_won) { out.winner = 1; }
        else { out.winner = 2; }
        return out;
    }
    if (X.st.NextExtraTurnIsOurs() && !X.st.TurnSeqCapped(cfg.max_turns))
    {
        out.extra_next = true;
        ++X.extra_turns;
        if (cfg.log)
        { std::fprintf(stderr, "[duel-turn] job=%s gi=%d round=%d side=%s takes an extra turn\n", cfg.job, gi, round, xname); }
    }
    return out;
}

// ---- side specs on the wire --------------------------------------------------------------------------------------------
SplitSide SplitSideFromJson(const json& j)
{
    SplitSide p;
    p.deck = j.at("deck").get<std::string>();
    p.profile = j.at("profile").get<std::string>();
    p.exh = j.at("exh").get<std::string>();
    p.exh_bottom = j.at("exh_bottom").get<int>();
    p.value_profile = j.at("value_profile").get<std::string>();
    p.duel_provider = j.at("provider").get<std::string>() == "duel";
    return p;
}
json SideToJson(const SideConfig& c, const SplitSide& p)
{
    json j{ { "name", c.name }, { "deck", p.deck }, { "profile", p.profile }, { "exh", p.exh },
                 { "exh_bottom", p.exh_bottom }, { "value_profile", p.value_profile },
                 { "provider", c.provider != nullptr ? "duel" : "goldfish" }, { "seed", wire::Hex64(c.seed) },
                 { "game_index", c.game_index }, { "depth", c.depth }, { "budget_ms", c.budget_ms },
                 { "model_depth", c.model_depth }, { "model_budget_ms", c.model_budget_ms },
                 { "turn_budget_ms", c.turn_budget_ms }, { "second_main", c.second_main },
                 { "blocks", wire::BlocksWire(c.blocks) }, { "channel", static_cast<int>(c.channel) },
                 { "life_taken_only", c.life_taken_only }, { "starting_life", c.starting_life },
                 { "self_life", c.self_life }, { "other_life", c.other_life },
                 { "share_key", c.share_key }, { "race", c.race }, { "land_life", c.land_life }, { "gifts", c.gifts },
                 { "fetch", c.fetch_mode }, { "ee_tutor", c.ee_tutor }, { "ee_cast", c.ee_cast_draft },
                 { "vexing", c.vexing_defender }, { "block_prune", c.block_prune }, { "respond", c.respond },
                 { "develop", c.develop }, { "develop_turns", c.develop_turns }, { "develop_alt", c.develop_alt },
                 { "pitch_res", c.pitch_res }, { "fov_turns", c.fov_turns }, { "fov_race_ties", c.fov_race_ties },
                 { "fov_close_opp", c.fov_close_opp }, { "fov_k", c.fov_k }, { "nc", c.nc },
                 { "nc_k", c.nc_k }, { "nc_known", c.nc_known }, { "human", c.human != nullptr } };
    if (!c.start_perms.empty()) { j["start_perms"] = c.start_perms; }   // the Telepathy test fixture (duel-nc.md 7.8)
    // The side's per-job heurarm overrides (InstallThreadSettings installs them on the side's thread): without them a
    // split duel's server-side model of a side ran every lever on the env default. Sent only when one is set.
    if (c.flags != heurarm::Unset())
    {
        std::vector<int> f;
        for (const std::int8_t v : c.flags) { f.push_back(static_cast<int>(v)); }
        j["flags"] = f;
    }
    return j;
}
void SideScalarsFromJson(const json& j, SideConfig& c)
{
    c.name = j.at("name").get<std::string>();
    c.seed = wire::FromHex64(j.at("seed").get<std::string>());
    c.game_index = j.at("game_index").get<int>();
    c.depth = j.at("depth").get<int>();
    c.budget_ms = j.at("budget_ms").get<int>();
    c.model_depth = j.value("model_depth", -1);
    c.model_budget_ms = j.value("model_budget_ms", -1);
    c.turn_budget_ms = j.at("turn_budget_ms").get<int>();
    c.second_main = j.at("second_main").get<bool>();
    c.blocks = wire::BlocksFromWire(j.at("blocks").get<std::string>());
    c.channel = static_cast<Channel>(j.at("channel").get<int>());
    c.life_taken_only = j.at("life_taken_only").get<bool>();
    c.starting_life = j.at("starting_life").get<int>();
    c.self_life = j.value("self_life", -1);
    c.other_life = j.value("other_life", -1);
    c.share_key = j.at("share_key").get<std::string>();
    c.race = j.at("race").get<bool>();
    c.land_life = j.at("land_life").get<bool>();
    c.gifts = j.at("gifts").get<bool>();
    c.fetch_mode = j.at("fetch").get<int>();
    c.ee_tutor = j.at("ee_tutor").get<int>();
    c.ee_cast_draft = j.at("ee_cast").get<bool>();
    c.vexing_defender = j.at("vexing").get<bool>();
    c.block_prune = j.at("block_prune").get<bool>();
    c.respond = j.at("respond").get<bool>();
    c.develop = j.at("develop").get<bool>();
    c.develop_turns = j.at("develop_turns").get<int>();
    c.develop_alt = j.at("develop_alt").get<bool>();
    c.pitch_res = j.at("pitch_res").get<bool>();
    c.fov_turns = j.at("fov_turns").get<int>();
    c.fov_race_ties = j.at("fov_race_ties").get<bool>();
    c.fov_close_opp = j.at("fov_close_opp").get<bool>();
    c.fov_k = j.at("fov_k").get<int>();
    c.nc = j.at("nc").get<bool>();   // NON-CLAIRVOYANT DUELS (docs/design/duel-nc.md)
    c.nc_k = j.value("nc_k", kDefaultNcK);              // K joint samples per NC decision (NcK.h; duel-nc.md 7)
    c.nc_known = j.value("nc_known", true);   // public card knowledge (duel-nc.md 7.5)
    if (j.contains("start_perms")) { c.start_perms = j.at("start_perms").get<std::vector<std::string>>(); }
    if (j.contains("flags"))
    {
        const std::vector<int> f = j.at("flags").get<std::vector<int>>();
        if (f.size() != c.flags.size()) { throw wire::ProtocolGap("side flags: slot count differs across the split"); }
        for (std::size_t i = 0; i < f.size(); ++i) { c.flags[i] = static_cast<std::int8_t>(f[i]); }
    }
}
json DuelSpecToJson(const DuelConfig& c)
{
    return json{ { "game_index", c.game_index }, { "max_turns", c.max_turns }, { "abandon_units", c.abandon_units },
                 { "log", c.log }, { "job", std::string(c.job) }, { "trace_dir", c.trace_dir } };
}

// THE HUMAN ACTIVE SIDE OVER THE SPLIT: in the opponent server, the model of a human side A carries this proxy as its
// SideConfig::human, so the responder's windows run exactly as in-process with a human X (HumanActive: Y searched blind,
// USER Q5) and X's answer is ASKED: `human_ask` goes back to the driver, nested in the request that opened the window, and
// the driver's HumanSide answers it on the thread that made that request (X's own thread, as in-process). Only an Ask
// with no `active` state crosses (duel_answer: the frame shows the human's own state); anything else is a protocol gap.
class RemoteHuman final : public HumanSide
{
public:
    explicit RemoteHuman(proc::WireSession& s) : s_(s) {}
    void InstallOnThread(AIEngine&, GameState&) override {}
    void Bind(const GameState*, const GameState*) override {}
    int Ask(const HumanAsk& a) override
    {
        if (a.active != nullptr) { throw wire::ProtocolGap(std::string("human_ask: ") + a.type + " carries the active state"); }
        json opts = json::array();
        for (const HumanOption& o : a.options) { opts.push_back(json{ { "label", o.label }, { "cards", o.cards } }); }
        const json r = s_.Call("human_ask", json{ { "type", a.type }, { "prompt", a.prompt }, { "options", opts },
                                                  { "default_index", a.default_index }, { "extra_json", a.extra_json } });
        return r.at("pick").get<int>();
    }

private:
    proc::WireSession& s_;
};
// The driver's side of `human_ask`: the same HumanAsk rebuilt, asked of the local human.
json AnswerHumanAsk(HumanSide& human, const json& req)
{
    const std::string type = req.at("type").get<std::string>();
    HumanAsk a;
    a.type = type.c_str();
    a.prompt = req.at("prompt").get<std::string>();
    for (const json& o : req.at("options"))
    { a.options.push_back(HumanOption{ o.at("label").get<std::string>(), o.at("cards").get<std::vector<int>>() }); }
    a.default_index = req.at("default_index").get<int>();
    a.extra_json = req.at("extra_json").get<std::string>();
    return json{ { "pick", human.Ask(a) } };
}

// One duel's server side: side B, and B's model of A.
struct ServerDuel
{
    std::unique_ptr<RemoteHuman> a_human;   // A is a human side (the viewer): its answers are asked of the driver
    DuelConfig cfg;
    std::string job;
    BuiltSide b, a_model;
    std::unique_ptr<Side> B;
    TrickList a_tricks;
    std::unique_ptr<LocalPeer> peer;
    std::unique_ptr<RemotePeer> remote;
    int gaps = 0;
};
}  // namespace

// NC tests exercise the split's public export helpers across translation units.
// Keep the implementation local to this file while providing real external
// definitions; an anonymous-namespace declaration cannot satisfy those tests
// on MSVC's linker.
wire::json PublicScalarsOf(const GameState& g) { return PublicScalarsOfInternal(g); }
wire::json PublicHandStampsOf(const GameState& s, bool known, bool reveal_hand)
{ return PublicHandStampsOfInternal(s, known, reveal_hand); }
void ApplyPublicHandStamps(GameState& s, const wire::json& j, bool hand_revealed)
{ ApplyPublicHandStampsInternal(s, j, hand_revealed); }

DuelResult RunDuelPeer(const DuelConfig& cfg, bool emu_forecast, bool emu_blocks)
{
    DuelResult res;
    Side A, B;
    A.cfg = &cfg.a;
    B.cfg = &cfg.b;
    SplitSetup(A, -1, cfg);
    res.a_on_play = A.st.on_the_play;
    res.parity_forced = (cfg.a.seed % 2) == (cfg.b.seed % 2);
    SplitSetup(B, res.a_on_play ? 0 : 1, cfg);
    SplitBegin(A, -1, cfg, B.tricks, cfg.b.deck->mainboard);
    SplitBegin(B, res.a_on_play ? 0 : 1, cfg, A.tricks, cfg.a.deck->mainboard);
    if (cfg.a.human != nullptr) { cfg.a.human->Bind(&A.st, &B.st); }
    if (cfg.b.human != nullptr) { cfg.b.human->Bind(&B.st, &A.st); }
    LocalPeer pa(A, cfg), pb(B, cfg);
    for (LocalPeer* p : { &pa, &pb }) { p->emu_forecast = emu_forecast; p->emu_blocks = emu_blocks; }
    int round = 0;
    bool over = false;
    for (round = 1; round <= cfg.max_turns && !over; ++round)
    {
        std::vector<Side*> order{ res.a_on_play ? &A : &B, res.a_on_play ? &B : &A };
        for (std::size_t oi = 0; oi < order.size(); ++oi)
        {
            Side* const xp = order[oi];
            const bool extra_turn = oi > 0 && order[oi - 1] == xp;
            const HalfOut h = Half(*xp, xp == &A ? static_cast<Peer&>(pb) : static_cast<Peer&>(pa), round,
                                   static_cast<int>(oi), extra_turn, cfg);
            res.msgs += h.msgs;
            if (h.over)
            {
                over = true;
                res.round = round;
                if (h.abandoned) { res.abandoned = true; }
                else if (h.draw) { res.draw = true; }
                else { res.winner = ((xp == &A) == (h.winner == 1)) ? 1 : 2; }
                break;
            }
            if (h.extra_next) { order.insert(order.begin() + static_cast<std::ptrdiff_t>(oi) + 1, xp); }
        }
    }
    if (!over) { res.round = cfg.max_turns; }
    SplitFinish(A);
    SplitFinish(B);
    res.a_life = ViewLife(A);
    res.b_life = ViewLife(B);
    res.a_digest = A.log.Digest();
    res.b_digest = B.log.Digest();
    SplitTrace(A, res.winner == 1, res.round, cfg);
    SplitTrace(B, res.winner == 2, res.round, cfg);
    res.units = A.units + B.units;
    res.a_cpu_us = A.cpu_us;
    res.b_cpu_us = B.cpu_us;
    res.blocks_searched = A.block.searched + B.block.searched;
    SplitCost(A, res.a_cost);
    SplitCost(B, res.b_cost);
    res.abandoned = res.abandoned || A.abandoned || B.abandoned;
    res.proc_gaps = pa.gaps + pb.gaps;   // unsplit changes the emulation met (NoteUnsplit; 0 for "peer")
    SplitSummaryLines(cfg, res);
    for (Side* xp : { &A, &B })
    {
        Side& x = *xp;
        x.thread.Run([&] { x.engine.reset(); x.ai.reset(); x.st = GameState{}; });
    }
    return res;
}

DuelResult RunDuelSplit(const DuelConfig& cfg, const SplitPaths& paths, proc::FrameChannel& server)
{
    static std::atomic<long long> s_seq{ 0 };
    DuelResult res;
    const std::string sid = std::string(cfg.job) + ":" + std::to_string(cfg.game_index) + "#" + std::to_string(++s_seq);
    proc::WireSession ws(server, sid);
    Side A;
    A.cfg = &cfg.a;
    LocalPeer pa(A, cfg);
    pa.SetXModel(&cfg.b);
    pa.ws_ = &ws;
    const TrickList b_tricks = TricksOf(cfg.b.deck->mainboard);
    // The driver's answers to the server's Y operations (A responds while B is active).
    const XInfo bx{ &cfg.b, &b_tricks, nullptr, ReadsOpponentLibrary(cfg.b.deck->mainboard), cfg.b.name.c_str() };
    ws.SetHandler([&](const std::string& t, const json& req)
    {
        if (t == "human_ask")
        {
            if (cfg.a.human == nullptr) { throw wire::ProtocolGap("human_ask: side A is not a human side"); }
            return AnswerHumanAsk(*cfg.a.human, req);
        }
        return ServeYOp(pa, bx, cfg, t, req);
    });

    SplitSetup(A, -1, cfg);
    res.a_on_play = A.st.on_the_play;
    res.parity_forced = (cfg.a.seed % 2) == (cfg.b.seed % 2);
    const int b_force = res.a_on_play ? 0 : 1;
    ws.Call("open", json{ { "side", SideToJson(cfg.b, paths.b) }, { "other", SideToJson(cfg.a, paths.a) },
                          { "spec", DuelSpecToJson(cfg) }, { "force_play", b_force } });
    // A wire failure (ProtocolGap) unwinds this duel only (the batch records it and goes on): close the server's session
    // on the way out, best effort, so its side B does not linger in the opponent server.
    struct CloseOnThrow
    {
        proc::WireSession& ws;
        int pending = std::uncaught_exceptions();
        ~CloseOnThrow()
        {
            if (std::uncaught_exceptions() <= pending) { return; }
            try { ws.Call("close", json::object()); } catch (...) {}
        }
    } close_on_throw{ ws };
    // THE HUMAN ROUTE (DuelHuman.h; side A only, the viewer's): its frames and DuelConfig::on_half_turn read B through
    // RemotePeer::Mirror -- B's PUBLIC zones rebuilt from its export, refreshed at the bind, at every half-turn end, and
    // wherever A's half changes B's real state (the batch after A's turn, an end-step sync, a hop: RemotePeer::Remirror),
    // so it reads what the in-process human's live pointer to B's state reads -- and B's hidden zones
    // only as the digest B's process computes. X's answers to B's windows come back as `human_ask` (RemoteHuman).
    if (cfg.b.human != nullptr) { throw wire::ProtocolGap("a human side B over the split is not wired (the viewer's human is A)"); }
    SplitBegin(A, -1, cfg, b_tricks, cfg.b.deck->mainboard);
    ws.Call("begin", json{ { "force_play", b_force } });

    RemotePeer pb(ws, cfg.b, cfg, &A);
    if (cfg.a.human != nullptr)
    {
        std::string bd;
        cfg.a.human->Bind(&A.st, pb.Mirror(bd));
    }
    const bool a_first = res.a_on_play;
    int round = 0;
    bool over = false;
    int gaps = 0;
    for (round = 1; round <= cfg.max_turns && !over; ++round)
    {
        std::vector<char> order{ a_first ? 'A' : 'B', a_first ? 'B' : 'A' };
        for (std::size_t oi = 0; oi < order.size(); ++oi)
        {
            const char xs = order[oi];
            const bool extra_turn = oi > 0 && order[oi - 1] == xs;
            HalfOut h;
            if (xs == 'A') { h = Half(A, pb, round, static_cast<int>(oi), extra_turn, cfg); }
            else
            {
                const json r = ws.Call("turn", json{ { "round", round }, { "oi", static_cast<int>(oi) }, { "extra_turn", extra_turn } });
                h = HalfFromJson(r.at("half"));
                gaps = r.at("gaps").get<int>();
                if (h.half_end && cfg.on_half_turn)   // B's half reached its on_half_turn point (Half), in B's process
                {
                    std::string bd;
                    const GameState& bm = *pb.Mirror(bd);
                    cfg.on_half_turn(round, false, A.st, bm, HalfTurnDigest(A.st), bd);
                }
            }
            res.msgs += h.msgs;
            if (h.over)
            {
                over = true;
                res.round = round;
                if (h.abandoned) { res.abandoned = true; }
                else if (h.draw) { res.draw = true; }
                else { res.winner = ((xs == 'A') == (h.winner == 1)) ? 1 : 2; }
                break;
            }
            if (h.extra_next) { order.insert(order.begin() + static_cast<std::ptrdiff_t>(oi) + 1, xs); }
        }
    }
    if (!over) { res.round = cfg.max_turns; }
    SplitFinish(A);
    const json fb = ws.Call("finish", json{ { "winner", res.winner }, { "round", res.round } });
    res.a_life = ViewLife(A);
    res.b_life = fb.at("view_life").get<int>();
    res.a_digest = A.log.Digest();
    res.b_digest = wire::FromHex64(fb.at("digest").get<std::string>());
    SplitTrace(A, res.winner == 1, res.round, cfg);
    res.units = A.units + fb.at("units").get<long long>();
    res.a_cpu_us = A.cpu_us;
    res.b_cpu_us = fb.at("cpu_us").get<long long>();
    res.blocks_searched = A.block.searched + fb.at("blocks_searched").get<int>();
    SplitCost(A, res.a_cost);
    res.b_cost = CostFromJson(fb.at("cost"));
    res.abandoned = res.abandoned || A.abandoned || fb.at("abandoned").get<bool>();
    res.proc_gaps = pb.gaps + std::max(gaps, fb.value("gaps", 0));
    SplitSummaryLines(cfg, res);
    ws.Call("close", json::object());
    A.thread.Run([&] { A.engine.reset(); A.ai.reset(); A.st = GameState{}; });
    return res;
}

void ServeOpponent(proc::FrameChannel& ch, const SideBuilder& build)
{
    std::vector<std::thread> threads;
    std::thread hello_thread([&ch, &build]
    {
        proc::WireSession ps(ch, "");
        ps.SetHandler([&](const std::string& t, const json&) -> json
        {
            if (t == "hello") { return json{ { "provenance", json::parse(build.provenance()) }, { "versions", { wire::kVersion } } }; }
            throw wire::ProtocolGap("unknown process request '" + t + "'");
        });
        while (ps.Serve()) {}
    });
    for (;;)
    {
        const std::string sid = ch.AcceptNewSession();
        if (sid.empty()) { break; }   // end of input (the process session "" is served by `hello_thread`)
        threads.emplace_back([&ch, &build, sid]
        {
            proc::WireSession ws(ch, sid);
            ServerDuel d;
            ws.SetHandler([&](const std::string& t, const json& req) -> json
            {
                if (t == "open")
                {
                    const json& dj = req.at("spec");
                    d.job = dj.at("job").get<std::string>();
                    d.cfg.game_index = dj.at("game_index").get<int>();
                    d.cfg.max_turns = dj.at("max_turns").get<int>();
                    d.cfg.abandon_units = dj.at("abandon_units").get<long long>();
                    d.cfg.log = dj.at("log").get<bool>();
                    d.cfg.trace_dir = dj.at("trace_dir").get<std::string>();
                    d.cfg.job = d.job.c_str();
                    const json& sj = req.at("side");
                    const json& oj = req.at("other");
                    d.b = build.side(SplitSideFromJson(sj), oj.at("deck").get<std::string>(), /*is_b=*/true);
                    d.a_model = build.side(SplitSideFromJson(oj), sj.at("deck").get<std::string>(), /*is_b=*/false);
                    SideScalarsFromJson(sj, d.b.cfg);
                    SideScalarsFromJson(oj, d.a_model.cfg);
                    d.b.cfg.deck = d.b.deck.get();
                    d.a_model.cfg.deck = d.a_model.deck.get();
                    d.cfg.b = d.b.cfg;
                    d.cfg.a = d.a_model.cfg;
                    if (sj.value("human", false)) { throw wire::ProtocolGap("a human side B over the split is not wired"); }
                    if (oj.value("human", false))
                    {
                        d.a_human = std::make_unique<RemoteHuman>(ws);
                        d.cfg.a.human = d.a_human.get();
                    }
                    d.B = std::make_unique<Side>();
                    d.B->cfg = &d.cfg.b;
                    d.a_tricks = TricksOf(d.cfg.a.deck->mainboard);
                    d.peer = std::make_unique<LocalPeer>(*d.B, d.cfg);
                    d.peer->ws_ = &ws;
                    d.peer->SetXModel(&d.cfg.a);
                    d.remote = std::make_unique<RemotePeer>(ws, d.cfg.a, d.cfg, nullptr);
                    SplitSetup(*d.B, req.at("force_play").get<int>(), d.cfg);
                    return json{ { "on_the_play", d.B->st.on_the_play } };
                }
                if (t == "begin")
                {
                    SplitBegin(*d.B, req.at("force_play").get<int>(), d.cfg, d.a_tricks, d.cfg.a.deck->mainboard);
                    return json{ { "hand", d.B->hand }, { "mull", d.B->mull }, { "setup_cpu_us", d.B->setup_cpu_us },
                                 { "life", d.B->start_life } };
                }
                if (t == "turn")
                {
                    const HalfOut h = Half(*d.B, *d.remote, req.at("round").get<int>(), req.at("oi").get<int>(),
                                           req.at("extra_turn").get<bool>(), d.cfg);
                    return json{ { "half", HalfToJson(h) }, { "gaps", d.remote->gaps } };
                }
                if (t == "finish")
                {
                    Side& B = *d.B;
                    SplitFinish(B);
                    SplitTrace(B, req.at("winner").get<int>() == 2, req.at("round").get<int>(), d.cfg);
                    DuelResult::SideCost c;
                    SplitCost(B, c);
                    return json{ { "units", B.units }, { "abandoned", B.abandoned }, { "cpu_us", B.cpu_us },
                                 { "digest", wire::Hex64(B.log.Digest()) }, { "view_life", ViewLife(B) },
                                 { "blocks_searched", B.block.searched }, { "cost", CostToJson(c) },
                                 { "gaps", d.remote->gaps } };
                }
                if (t == "close")
                {
                    if (d.B) { Side& B = *d.B; B.thread.Run([&] { B.engine.reset(); B.ai.reset(); B.st = GameState{}; }); }
                    return json::object();
                }
                if (!d.peer) { throw wire::ProtocolGap("'" + t + "' before 'open'"); }
                const XInfo ax{ &d.cfg.a, &d.a_tricks, nullptr, ReadsOpponentLibrary(d.cfg.a.deck->mainboard),
                                d.cfg.a.name.c_str() };
                return ServeYOp(*d.peer, ax, d.cfg, t, req);
            });
            while (ws.Serve()) {}
            if (d.B) { d.peer.reset(); d.remote.reset(); d.B.reset(); }
        });
    }
    for (std::thread& t : threads) { t.join(); }
    hello_thread.join();
}

std::string WindowPatchCheck(const GameState& pre, const GameState& post, bool hand_known)
{
    const json p = json::parse(StatePatchOf(pre, post, hand_known).dump());
    std::string out = p.value("gap", std::string());
    GameState chk = pre, b = post;
    ApplyStatePatch(chk, p);
    ResolveDefs(chk);
    ResolveDefs(b);
    return out + FcStateDiff(chk, b);
}
