#pragma once
// DUEL RUNNER (docs/design/duel-s1-plan.md): one sorcery-speed mirrored duel between two decks, each playing its own
// GameState on its own helper thread (3.1), the channel (DuelChannel.h) between their turns. Reached only by a batch
// job with a "duel" block (BatchRunner) and the unit tests.
#include "DuelChannel.h"
#include "DuelHuman.h"
#include "../ai/HeuristicArm.h"
#include "../ai/MulliganProfile.h"
#include "../ai/ValueArm.h"
#include "../deck/DeckLoader.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class DecisionProvider;

namespace duel
{
// THE DEFAULT K (joint samples of the unknown cards per NC decision, src/ai/NcK.h; docs/design/duel-nc.md 6.9 / 7.7).
// K8 chosen for review and the default (USER 2026-12-16); higher K remains a measured cost/strength comparison.
// ONE constant for every route: the batch manifest default (BatchRunner, MTG_DUEL_NC_K overrides), the
// SideConfig default, the split viewer's JSON fallback and the human-duel viewer's AI side ("We do need the duel-viewer
// to act the same as normal play"). A human side always decides with one sample (it is not searched).
constexpr int kDefaultNcK = 8;
struct SideConfig
{
    std::string name;                                  // "A" / "B" in the log
    const Decklist* deck = nullptr;
    std::shared_ptr<const MulliganProfile> profile;    // the deck's shipped profile (keep table, sidecars)
    int depth = 3;
    int budget_ms = 10;
    // A human's real engine stays at depth 0 so only the human chooses its plays. The other side's models of that
    // human use the deck's shipped play settings; -1 keeps the ordinary side's depth and budget.
    int model_depth = -1;
    int model_budget_ms = -1;
    int ModelDepth() const { return model_depth >= 0 ? model_depth : depth; }
    int ModelBudgetMs() const { return model_budget_ms >= 0 ? model_budget_ms : budget_ms; }
    // TURN BUDGET (diagnostic, manifest duel "a_turn_budget_ms" / "b_turn_budget_ms"; -1 = budget_ms): this side's
    // search budget from the end of its mulligan on (its own turns and its response searches). The mulligan and the
    // OTHER side's forecast of this side keep budget_ms, so two jobs that differ only here keep the same hand (the duel
    // block is outside the shared-mulligan key) and the pair isolates what this side's own in-duel budget changes.
    int turn_budget_ms = -1;
    int PlayBudgetMs() const { return turn_budget_ms >= 0 ? turn_budget_ms : budget_ms; }
    bool second_main = false;
    std::uint64_t seed = 0;                            // this side's shuffle seed (seed + i for game i)
    Blocks blocks = Blocks::Searched;                  // how this side declares blocks when it DEFENDS
    Channel channel = Channel::Full;                   // what this side's effects may do to the other
    // ONE-WAY LIFE (the spec's arm A): the other side sees this side's life as its starting life minus the damage it
    // was dealt across the channel, and this side loses only to that (or to drawing from an empty library). Its own
    // life gain and life payments then never reach the race: control mode's passive opponent, made explicit.
    bool life_taken_only = false;
    valuearm::Arm arm;                                 // the per-job thread-local arms, set on the side's thread
    heurarm::Arm flags = heurarm::Unset();
    const char* job_name = nullptr;                    // DIAGNOSTIC: the batch job (heurarm::t_job_name on every side thread)
    int starting_life = -1;
    // LIFE AT SETUP (manifest duel "a_start_life" / "b_start_life"; core/GameSetup.h self_life / opponent_life): this
    // side's own life and the other side's, right after SetupGame on this side's threads. -1 = unset (the starting
    // life, byte-identical). The rules' starting life total stays `starting_life`.
    int self_life = -1;
    int other_life = -1;
    int game_index = -1;                               // this side's game index for SetupGame (-1 = the duel's)
    // SHARED MULLIGAN (L1, docs/design/duel-s1-results.md 4.2). Non-empty = this side's mulligan is a pure function of
    // this key (deck, profile, settings, arms, seed, game index, max_turns, work ceiling; RunDuel appends the forced
    // play/draw) and is computed ONCE per process, on a fresh helper thread, then copied into every duel that names
    // the same key. Empty = the mulligan runs on the side's own thread (the first slice's route).
    std::string share_key;
    // RACE-AWARE LOOKAHEAD (plan 6.1; DuelChannel.h LookaheadOpponentCombat): the projected opponent attacks inside this
    // side's lookahead. Default on for duels (USER 2026-12-06 A3).
    bool race = true;
    // LAND LIFE (USER 2026-12-04 ruling 2d, 2026-12-05 timing model; core/DuelHooks.h t_land_life): fetch targets per
    // fetch_mode, shock entry and fetch crack timing by the line (DuelLandTimingFold), unneeded fetches cracked at the end
    // of the opponent's turn. Default ON; "land_life": "rule" restores the goldfish's top-1 fetch and always-pay.
    bool land_life = true;
    // GIFTS (WP20): Orchard gifts on tap; gift-only taps and War-Riders upkeep are searched at turn boundaries.
    bool gifts = true;
    // FETCH TARGETS (WP21; manifest default is "ruled" = 3): "searched" = 0 (this struct's default),
    // "top1" = 1, "basic" = 2. The ruled mode prunes by current mana and opposing life pressure.
    int fetch_mode = 0;
    // ENCHANTED EVENING ARMS (WP14a; core/DuelHooks.h t_ee_tutor / t_ee_cast_draft): manifest "ee_tutor": "off" (DEFAULT) |
    // "after" | "ahead" (USER A5, measurement only) and "ee_cast": "draft" (DEFAULT) | "generic" (USER A6). The draft
    // is the USER's EE cast order, ADOPTED for EE duels (USER 2026-12-22, Q1: "My order is probably good, but we do have a
    // bit of an issue right now evaluating such changes in 1v1."); "generic" stays only as the A/B control arm.
    int ee_tutor = 0;
    bool ee_cast_draft = true;
    // VEXING DEVIL (USER 2026-12-04 ruling 2c; t_vexing_defender): the Devil's ETB choice is the OTHER side's, by the
    // defender default (SpellEffects.h DuelDefenderLetsDevilThrough). Default ON; "vexing": "rule" = the passive rule.
    bool vexing_defender = true;
    // BLOCK PRUNE (USER 2026-12-04 ruling 1b; DuelChannel.h BlockPrune): this side, as the DEFENDER (its real blocks and
    // its own lookahead's), drops "no block" for an attacker with a safe block when no trick is possible. LOSSY:
    // default OFF; manifest "block_prune": "on".
    bool block_prune = false;
    // RESPONSE WINDOW (plan section 6 item 7; DuelChannel.h SearchWaveBlocks / SearchFov): this side answers at instant
    // speed on the OTHER side's turn -- its Parallax Wave's fade counters exile attackers (searched jointly with its
    // blocks, at its real combats and, with `race`, in its own lookahead), and Force of Vigor answers a cycling ability
    // whose draw Unpredictable Cyclone would replace. "Pass" is always a candidate: it only ADDS options. DEFAULT ON;
    // manifest "respond": "off" restores the sorcery-speed S1.
    bool respond = true;
    // DEVELOPMENT FORECAST (spec 2.4; DuelChannel.h Forecast): with `race`, before each of this side's turns the OTHER
    // side's next `develop_turns` turns are played by its own engine on ONE seeded determinisation of its hidden zones,
    // and this side's lookahead adds what it developed. Default on for duels (USER 2026-12-06 A3).
    bool develop = true;
    int develop_turns = 3;
    // COUNTERFACTUAL FORECASTS (DuelChannel.h ForecastAlt): with `develop`, also forecast the other side without each
    // of its noncreature nonland permanents, so removing an engine piece changes the lookahead's burn and development.
    // A FIX to the forecast model (it was blind to our removal of engines), so it goes with `develop`: DEFAULT ON;
    // manifest "develop_alt": "off" restores the exp5 forecast.
    bool develop_alt = true;
    // FORCE OF VIGOR PITCH, RESOURCES KEY (SearchPitch): among candidates tied on alive / won / DefenderLeaf, prefer the
    // continuation with more nonland mana value on Y's battlefield plus cards in Y's hand. An order over the searched
    // candidates, never a removal. DEFAULT OFF until measured; manifest "pitch_res": "on".
    bool pitch_res = false;
    // DUEL PROVIDER (docs/design/duel-provider.md B.1 / B.3; duel-audit-round2.md WP11): the provider stamped on this
    // side's state right after its goldfish setup and BEFORE the mulligan, so the mulligan, bottoming, search, rollouts,
    // forecasts and response searches all see it (every copy inherits the pointer). nullptr = the goldfish provider
    // SetupGame stamps (manifest duel "provider": "goldfish"). Must outlive the duel (duelprov interns them).
    const DecisionProvider* provider = nullptr;
    // FORCE OF VIGOR WINDOW FORECAST LENGTH (DuelChannel.h kFovTurnsDefault; duel-fov-audit.md section 8): the window
    // scorer plays the responder's next `fov_turns` turns (the active side's turns between them). A longer forecast
    // only lets the scorer see further; it removes no candidate (not lossy). Manifest "fov_window_turns" (1..10).
    int fov_turns = kFovTurnsDefault;
    // FORCE OF VIGOR RACE TIES (DuelChannel.h SearchFovTargets; duel-fov-audit.md section 8): a window's cast beats
    // pass only when it improves the race keys (FovScore::RaceLess); equal there is a tie and keeps pass. A correction
    // of the comparison (the keys below the race do not price the cards pass keeps): DEFAULT ON; manifest
    // "fov_ties": "full" restores the full order against pass (section 7's scorer).
    bool fov_race_ties = true;
    // FORCE OF VIGOR WINDOW CLOSE (DuelChannel.h FovForecastSchedule; duel-fov-audit.md section 10): with `fov_close_opp`
    // the window forecast also plays the active side's turn after the responder's last forecast turn, and the score is
    // read after it, so a threat left on the board is seen being used. Sees further; removes no candidate. Manifest
    // "fov_window_close": "ee" (default, off) | "opp".
    bool fov_close_opp = false;
    // FORCE OF VIGOR WINDOW DETERMINISATIONS (DuelChannel.h SearchFovTargets k_dets; audit section 10): every
    // candidate, pass included, is scored over `fov_k` shuffles of the hidden zones (the same K seeds for every
    // candidate) and compared on the per-key sums. Removes no candidate. Manifest "fov_window_k" (1..kFovKMax, default 1).
    int fov_k = 1;
    // K JOINT SAMPLES PER NC DECISION (src/ai/NcK.h; manifest "nc_k", default kDefaultNcK = 8): with `nc`, this side's main-phase root plan
    // is chosen on the expected outcome over K joint samples of its unseen library and the other side's hidden hand +
    // library (one development forecast per sample). Only on the side's real turns; a human side decides by itself.
    int nc_k = kDefaultNcK;
    // START PERMANENTS (manifest duel "start_perms" / "a_start_perms" / "b_start_perms"; docs/design/duel-nc.md 7.8): card
    // names this side controls from its first turn, outside its deck (the Telepathy information test). Empty = none.
    std::vector<std::string> start_perms;
    // NON-CLAIRVOYANT ABOUT ITS OWN LIBRARY (USER 2026-12-10, docs/design/duel-nc.md): this side's real decisions run
    // the known-respecting blind search (gamesetup::t_setup.blind_salt on its own thread: every search, rollout, trial
    // game and resolution choice reads a copy whose unknown library positions are re-randomised and whose shuffle salts
    // are re-keyed), and its duel scratch scorers (window forecasts, pitch, end-of-turn boundary searches, the
    // development forecast) sample the hidden order instead of reading it. Known positions (scry / Ponder keeps,
    // put-backs, a revealed top, the known bottom) stay known until a shuffle. The struct default is OFF (unit tests,
    // control mode); the batch manifest's duel "nc" defaults ON (MTG_DUEL_NC=0 flips that default; "nc": "off" is the
    // clairvoyant A/B arm).
    bool nc = false;
    // PUBLIC CARD KNOWLEDGE (docs/design/duel-nc.md 7.5; manifest "nc_known", default on): with `nc`, a model of this
    // side's hidden zones keeps the cards the other side knows (publicly entered hand cards, staged cards, a revealed
    // top). "off" = the 996f4817c determinisation, the A/B control arm only.
    bool nc_known = true;
    // HUMAN SIDE (DuelHuman.h; duel-references.md stage 1c): non-null = this side's decisions come from a person through
    // the claude-play protocol, its own turns AND its decisions on the other side's turn. Null on every engine side.
    HumanSide* human = nullptr;
};

// ONE SIDE'S PER-JOB LEVERS for a scope on THIS thread (SideConfig::flags -> heurarm::t_arm), restoring the previous
// ones on exit. A null config changes nothing. Used where code DECIDING FOR a side runs on the OTHER side's thread:
// the in-process window menu (BuildWindowMenu) is built on the active side's thread for the responder, while the
// split builds it in the responder's own process; without the swap a per-side lever (an arm's "b_flags") read the
// ACTIVE side's value there (logs/duel/threat-tiers/e1-merfolk-flips.md section 0, place 3; fix 3).
struct ScopedSideFlags
{
    heurarm::Arm saved;
    explicit ScopedSideFlags(const SideConfig* c) : saved(heurarm::t_arm)
    { if (c != nullptr) { heurarm::t_arm = c->flags; } }
    ~ScopedSideFlags() { heurarm::t_arm = saved; }
    ScopedSideFlags(const ScopedSideFlags&) = delete;
    ScopedSideFlags& operator=(const ScopedSideFlags&) = delete;
};

struct DuelConfig;
// DIVERGENCE-POINT EVALUATION (DuelDpe.h, docs/design/duel-dpe.md; MEASUREMENT ONLY): set by a batch job's duel "dpe"
// block. Null everywhere else, and then RunDuel is byte-identical to a build without it.
struct DpeCtl
{
    bool trace = false;            // one [dpe-ht] line per half-turn start (the position digest) and a final ht=END line
    int half = -1;                 // the snapshot: the START of half-turn `half` (0-based, in play order; -1 = none)
    std::uint64_t redraw = 0;      // re-draw number m (0 = no re-draw: the recorded game's hidden information)
    std::uint64_t redraw_other = 0;   // the other side's re-draw number (validation only; 0 = `redraw`)
    int decider = 0;               // the side whose hidden information is NOT re-drawn: 0 = A, 1 = B
    int keep_top = 0;              // the decider's top library cards kept (its draw before the divergent decision)
    // From half-turn `half` + 1 on, each side plays with these sides' LEVERS (DpeLevers in DuelRunner.cpp: the per-job
    // flags and the duel switches read during play); null = keep its own. Structural settings (deck, seed, nc, race,
    // blocks, channel, depth, budget) must match: RunDuel throws when they do not.
    const DuelConfig* cont = nullptr;
    // Non-empty: stop at the start of half-turn `half` + 1 when the position digest equals this (the other arm reached
    // the same position, so the rest of the game is the other arm's; DuelResult::dpe_stopped).
    std::string stop_digest;
    // THE RECOVERY REPLAY (the adoption bar's d8 b0 check from the snapshot): the decider's search depth / own-turn
    // budget for half-turn `half` only (-1 = unchanged).
    int dec_depth = -1, dec_budget_ms = -1;
};

struct DuelConfig
{
    SideConfig a, b;
    const DpeCtl* dpe = nullptr;   // DPE (above); null = none
    int game_index = 0;        // global game index (log, setup)
    int max_turns = 15;        // rounds; unresolved after this many = not won
    long long abandon_units = 0;   // per-side work ceiling (0 = none)
    // DIAGNOSTIC (batch duel "stop_after_round"; measurement only, never a play setting): end the duel after this round,
    // unfinished, as MTG_DUEL_STOP_AFTER_ROUND does process-wide (that env value applies when this is 0). Per job so cut-early
    // repros (the cost-gate panel, fix repros) pool with full games in one batch.
    int stop_after_round = 0;
    bool log = false;          // print [duel-msg] / [duel-block] / [duel-turn] lines
    // DIAGNOSTIC (mtg --batch --game-trace-dir D): each side keeps a FULL GameLogger and writes
    // <D>/<job>_gi<gi>_<side>.json + .txt (its ActionLines) at the end. The digest is folded identically in a full
    // logger, so play is unchanged; the mulligan is not shared in this mode (a shared entry carries a digest-only log).
    std::string trace_dir;
    const char* job = "";
    // OBSERVER (the human duel route's per-half-turn record; null everywhere else): called on the driver's thread after
    // each half-turn's channel exchange, with both side threads idle. `a_moved` = side A took that half-turn. `a` / `b`
    // are the sides' states for their PUBLIC zones: over the split the remote side's is a public MIRROR rebuilt from its
    // export (hidden zones sized, never its real cards), so its hidden zones are read only through `b_digest` /
    // `a_digest` (HalfTurnDigest of the REAL state, computed in the process that holds it).
    std::function<void(int round, bool a_moved, const GameState& a, const GameState& b, const std::string& a_digest,
                       const std::string& b_digest)> on_half_turn;
};

struct DuelResult
{
    int winner = 0;            // 0 none (unresolved or a draw), 1 A, 2 B
    int round = 0;             // the round the game ended in (max_turns when unresolved)
    bool draw = false;         // both sides lost at once
    int a_life = 0, b_life = 0;
    bool a_on_play = false;
    bool parity_forced = false;   // the seeds had the same parity, so B's play/draw was forced
    std::uint64_t a_digest = 0, b_digest = 0;
    int msgs = 0;              // channel messages applied
    int blocks_searched = 0;   // searched declarations made
    long long units = 0;       // both sides' search work units
    bool abandoned = false;    // a side hit the work ceiling
    long long a_cpu_us = 0, b_cpu_us = 0;   // each side's helper-thread CPU time for the whole duel
    // Where the cost goes (the [duel-cost] line). Turns: FRESH (no plan queued: a goldfish game searches it too),
    // LIVE (a queued line dropped because the other side acted: the duel's extra re-solve), SKIPPABLE (LIVE, and
    // provably nothing the line assumed changed). setup = mulligan + opening hand. blk_* = this side's searched
    // block declarations as DEFENDER (CPU spent on the attacker's thread, excluded from the attacker's turn CPU).
    struct SideCost
    {
        int fresh_n = 0, live_n = 0, skip_n = 0;
        long long fresh_units = 0, live_units = 0, skip_units = 0;
        long long fresh_cpu_us = 0, live_cpu_us = 0, skip_cpu_us = 0;
        long long setup_cpu_us = 0;
        int blk_calls = 0;
        long long blk_cands = 0, blk_cpu_us = 0;
        std::string hand;   // the kept opening hand's card numbers (the pairing check against the solo game)
        long long la_calls = 0, la_cands = 0;   // race lookahead: opponent combats resolved / our declarations scored
        long long blk_pruned = 0, la_pruned = 0;   // block prune: declarations removed (real / lookahead)
        int mull = 0;       // 0 own thread (no share key), 1 computed here and published, 2 copied from the shared cache
        // Responses made by this side on the other's turns (real game): Wave exiles, Force of Vigor casts; and in its
        // own lookahead: Wave exiles chosen. Forecasts of the other side made for this side: count, CPU, permanents
        // added in the lookahead.
        int rsp_wave = 0, rsp_fov = 0;
        long long la_wave = 0;
        int dev_n = 0;
        long long dev_cpu_us = 0, dev_added = 0, dev_alt_used = 0;
        int pitch_n = 0, pitch_ties = 0;
        std::string lands;              // diagnostic: own turns' land entries (Side::lands in DuelRunner.cpp)
        int xc = 0, xc_hold = 0;        // end-of-opponent's-turn fetch cracks / searches that held on
        long long xc_cpu_us = 0;        // their search CPU (SearchFetchCrack)
        // WP20 end-of-turn gift decisions (EndOfTurnGifts): searched / pruned to gift (watcher) / Orchard gift-only taps
        // held / War-Riders upkeeps declined / search CPU. The [duel-cost] line's gd=.
        int gd_searched = 0, gd_pruned = 0, gd_orch_held = 0, gd_cu_sac = 0;
        long long gd_cpu_us = 0;
        int extra_turns = 0, gifts = 0, returns = 0;   // extra turns taken (E11); gift / return messages sent (E1, E10)
        int milled = 0;                                 // cards milled / exiled from the top of the other's library (E8)
        // Force of Vigor windows (duel-fov-audit.md section 7): windows searched, candidates scored, casts per window
        // (0 a cycle, 1 declare attackers, 2 the end step), the forecasts' CPU.
        int fov_windows = 0;
        long long fov_scored = 0, fov_cpu_us = 0;
        int fov_w[3] = { 0, 0, 0 };
        long long fov_cpu_x_us = 0, fov_cpu_y_us = 0, fov_cpu_pitch_us = 0;   // the scorer's CPU by part (the [duel-fov] line)
        int gw_windows = 0, gw_taken = 0;   // WP10c: generalised windows searched / taken as the responder (the [duel-gw] line)
        long long gw_scored = 0, gw_cpu_us = 0;
    };
    SideCost a_cost, b_cost;
    int proc_gaps = 0;         // the two-process duel: decisions not split yet (DuelSplit.inc); > 0 = not comparable
    // DPE (DpeCtl): whether half-turn `half` was reached, its round and mover (1 A, 2 B), the position digest at its
    // start before the re-draw (`dpe_pre`: equals the locate run's), after it (`dpe_drawn`), at the start of the next
    // half-turn (`dpe_after`, the stop comparison), and whether the run stopped there on `stop_digest`.
    bool dpe_reached = false, dpe_stopped = false;
    int dpe_round = 0, dpe_mover = 0;
    std::string dpe_pre, dpe_drawn, dpe_after;
};

DuelResult RunDuel(const DuelConfig& cfg);
// A per-half-turn fingerprint of a side's REAL state, hidden zones included (DuelConfig::on_half_turn; the viewer's save
// audit compares it, it is never shown in a frame). Over the split the process that holds the state computes it.
std::string HalfTurnDigest(const GameState& s);

// THE TWO-PROCESS DUEL (stage 1b; docs/design/duel-proc-split-plan.md, wire docs/design/duel-protocol-v1.md). Side B
// lives in an opponent server process (`mtg --duel-opponent-server`) reached through `server`; side A in this one.
namespace proc { class FrameChannel; }
struct SplitSide   // what the server needs to build a side (its own, or its model of the other)
{
    std::string deck, profile, exh;
    int exh_bottom = -1;
    std::string value_profile;
    bool duel_provider = true;
};
struct SplitPaths { SplitSide a, b; };
struct BuiltSide
{
    SideConfig cfg;                          // deck / profile / provider (the scalars come from the wire)
    std::shared_ptr<const Decklist> deck;
};
struct SideBuilder
{
    // `self` against the open list at `opp_deck`; `is_b`: side B (its goldfish provider is DETECTED from its list).
    std::function<BuiltSide(const SplitSide& self, const std::string& opp_deck, bool is_b)> side;
    std::function<std::string()> provenance;   // the `mtg --version` object, as JSON text
};
DuelResult RunDuelSplit(const DuelConfig& cfg, const SplitPaths& paths, proc::FrameChannel& server);
// DIAGNOSTIC: both sides in this process through the split's half-turn code (LocalPeer, direct hooks): must be
// byte-identical to RunDuel. emu_forecast / emu_blocks emulate the split's scratch-state decisions in one process.
DuelResult RunDuelPeer(const DuelConfig& cfg, bool emu_forecast, bool emu_blocks);
extern thread_local int t_fc_diag;   // DIAGNOSTIC: the next RunDuelPeer's "fc_diag" (DuelSplit.inc ScratchForecast)
// DIAGNOSTIC (A/B old arm, in-process RunDuel only): the next RunDuel's window scorer sends its views WITHOUT the other
// side's library ("scorer_lib": "off"), as before the E8 scorer fix (RespCtx::x_reads_lib).
extern thread_local bool t_scorer_lib_off;
// The server's loop: one thread per duel session until the input closes.
void ServeOpponent(proc::FrameChannel& ch, const SideBuilder& build);

// WP9 (G5, R2-11): the sweep windows' gates (DuelRunner.cpp). SweepEngineOut: our Parallax Wave and Opalescence are both
// on the battlefield under a deck that adopts the sweep rule (the end-step sync runs only then). SweepChanges: a copy's
// sweep runs at least one loop cycle -- otherwise sweep and hold leave the same state, so no window is searched.
bool SweepEngineOut(const GameState& st);
bool SweepChanges(const GameState& st);

// NON-CLAIRVOYANT WINDOWS (docs/design/duel-proc-split-plan.md "The window split under NC"): what the other side may know
// of player `p` of `g` -- a copy whose `p` hidden zones (hand + library) are the canonical-order sample for `seed` (only
// WHICH cards are hidden matter, never their real arrangement), with the shuffle salts re-keyed and every private plan
// pin cleared. A response window's responder searches its choice on this model of the active side.
GameState NcModelOfPlayer(const GameState& g, int p, std::uint64_t seed);

// THE WINDOW SPLIT's state patch (DuelSplit.inc), for the unit tests: `post` encoded as a patch over `pre`, through JSON
// text, applied to a copy of `pre` and compared member for member with `post`. Returns "" when they match, else the
// members the patch did not carry (the "gap" a split reply would report). `hand_known`: player 0's hand is real.
std::string WindowPatchCheck(const GameState& pre, const GameState& post, bool hand_known);

// TEST INSTRUMENTATION (unit tests only; play never reads it). While armed, every scratch-thread model scope
// (DuelRunner.cpp ScratchModelScope: a copy of a side's engine playing that side's turns on a scratch thread) leaves one
// record as it closes: the site, whether the modelled side races, whether the opponent-combat hook was armed, how often
// it ran and killed the modelled side inside the copy's searches, the development forecast it held, and the side
// switches the copy searched with.
struct ScratchModelRec
{
    std::string site;   // "forecast", "fov_x", "fov_y", "variants", "boundary"
    bool race = false, hook = false;
    long long hook_calls = 0, kills = 0;
    const Forecast* forecast = nullptr;   // the development forecast the copy's lookahead read (null = none)
    long long dev_alt_used = 0;           // lookahead turns in the copy that read a counterfactual of it
    bool unlimited = false;
    Blocks blocks = Blocks::Searched;
    bool respond = false;
    bool land_life = false;
    int fetch_mode = 0, ee_tutor = 0;
    bool ee_cast = false, vexing = false, orchard = false;
};
void ScratchModelRecordForTest(bool on);   // arms (clearing the record) / disarms (keeping it)
std::vector<ScratchModelRec> ScratchModelRecsForTest();

// Join every pooled side thread the CALLING thread keeps (MTG_DUEL_THREAD_POOL). A thread that ran duels calls this
// before it exits: otherwise its thread_local pool joins them during thread exit, which on Windows runs under the loader
// lock and deadlocks (the joined thread cannot exit without the lock). The main thread's pool is released by exit()
// outside the loader lock, so a single-duel run needs no call. Idempotent; the next RunDuel simply starts new threads.
void ReleaseThreadSidePool();

// THE END-OF-TURN BOUNDARY SEARCH's comparison (SearchBoundary, DuelRunner.cpp: the end-of-turn fetch crack, the gifts,
// the own-end-step sweep): one candidate's keys after its playout -- alive, then won (earlier better), then the
// DefenderLeaf score, then the nonland mana value we put onto the battlefield. BoundaryBetter: `c` is STRICTLY better
// than `best`; BoundaryBest: the first index no later candidate is strictly better than (ties keep the earlier).
struct BoundaryKey
{
    int alive = 1;
    int won = 0;
    LeafScore leaf;
    long long res = 0;
};
bool BoundaryBetter(const BoundaryKey& c, const BoundaryKey& best);
int BoundaryBest(const std::vector<BoundaryKey>& keys);
// THE END-OF-TURN CRACK OVER SEVERAL LIBRARY SAMPLES (s10fix-cyclone item 1; MTG_DUEL_EOT_KNOWN_SAMPLES). `ks[s][c]` =
// candidate c's keys on library sample s (every sample holds the same candidates in the same order). The best candidate:
// the most samples alive, then the largest summed `won`, then the candidate strictly better than the incumbent on MORE
// samples than the incumbent is strictly better than it (common random numbers: the two are compared sample by sample,
// BoundaryBetter). Ties keep the earlier candidate (hold first). With one sample it is exactly BoundaryBest.
int BoundaryBestOverSamples(const std::vector<std::vector<BoundaryKey>>& ks);
// Does a shuffle of this library destroy what its owner knows about its order (a known top position: a Brainstorm
// put-back, Ponder's keep, a Grove / Long-Term Plans placement; or a placed bottom block)? Read by the end-of-turn crack.
bool LibraryOrderKnown(const Library& lib);
// The end-of-turn fetch crack's candidate order (duel-fetchhold, MTG_DUEL_EOT_HOLD_TIES): scored candidate `ci` of
// n_targets + 1 -> the crack target index it applies, or -1 = hold on. hold_first: hold is candidate 0, so an exact tie
// holds (the crack must be strictly better); else hold is the last candidate and a tie cracks. EotCrackPickOf maps the
// scored best back to the caller's encoding (n_targets = hold on).
int EotCrackTargetOf(std::size_t ci, std::size_t n_targets, bool hold_first);
int EotCrackPickOf(int best, std::size_t n_targets, bool hold_first);
}  // namespace duel
