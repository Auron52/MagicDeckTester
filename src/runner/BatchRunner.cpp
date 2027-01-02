#include "../core/Tier1Ledger.h"
#include "../core/WorkCounters.h"
#include "BatchRunner.h"
#include "BatchPartial.h"
#include "../core/OutputHealth.h"
#include "GoldFishRunner.h"
#include "../core/GameEngine.h"
#include "../ai/GameWorkMeter.h"
#include "../ai/EscStats.h"
#include "../core/GameLogger.h"
#include "../core/SpellEffects.h"   // MTG_PREPAY_WILD_AUDIT per-game counts (t_pwt_game_*)
#include "../core/ControlInject.h"  // ctrl_inject / ctrl_record job fields (default off)
#include "../ai/Blocking.h"        // ctrl_block job field (default off)
#include "../duel/DuelProc.h"
#include "../duel/DuelWire.h"      // duel::wire::ProtocolGap (a split duel's wire failure)      // the two-process duel's opponent server child
#include "../duel/DuelRunner.h"    // the "duel" job block (docs/design/duel-s1-plan.md; absent = no duel)
#include "../ai/duel/DuelProviders.h"   // the duel block's "provider" key (duel-provider.md B.3; WP11)
#include "../ai/duel/LifeDanger.h"      // the duel block's "a_danger" / "b_danger" curves (ColourNeed / life leaf)
#include "../cards/CardDatabase.h"   // duel start_perms: the names are checked against the database
#include "../core/ControlSched.h"   // ctrl_log_cards job field: the [ctrl-sched] schedule log (default off)
#include "../core/EnvFlags.h"
#include "../core/GameSetup.h"
#include "../core/IndexCarry.h"
#include "../core/HardwareConcurrency.h"
#include "../core/MemBudget.h"
#include "../ai/AIEngine.h"
#include "../ai/TurnSolver.h"   // PutBackPriceCharged: the MTG_PUTBACK_PRICE_LOG read-out
#include "../ai/MulliganProfile.h"
#include "../ai/Profiler.h"
#include "../ai/MulliganProfileIO.h"
#include "../deck/DeckLoader.h"
#include "../ai/HeuristicArm.h"
#include "../ai/ValueArm.h"
#include "../ai/DecisionProviders.h"   // SelectDecisionProvider + Name(): report which archetype a job runs under
#include <algorithm>
#include <array>
#if !defined(_WIN32)
#include <ctime>
#endif
#include <climits>
#include <condition_variable>
#include <deque>
#include <iomanip>
#include <atomic>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>
#include <map>
#include <set>
#include <tuple>
#include <unordered_map>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

#if defined(_WIN32)
#define MTG_ENVIRON _environ
#else
extern char** environ;
#define MTG_ENVIRON environ
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace
{
// SHARED CPU TOKENS (MTG_JOBSERVER=<fifo>): a GNU-make-style jobserver, so this batch and OTHER processes
// running beside it (test/regression.sh runs the reference-replay sweep concurrently with the game batch)
// share ONE thread budget instead of each taking all of it. The harness makes a FIFO and writes N one-byte
// tokens into it; every worker reads a token before it takes a game and writes it back when the game is
// done, and the sweep does the same per reference. So at most N games/replays run at once across the
// processes, and whichever side has work left absorbs the tokens the other has stopped using -- no core
// idles on one side while the other still has a queue, and the total never exceeds N (CLAUDE.md: total
// threads <= cores).
//
// SCHEDULING ONLY. A game is seeded by its job + index and its budget is in work units, so which worker
// runs it, and when, cannot change a result (the same property the LPT ordering already relies on). The
// token is taken BEFORE pool.Take so the queue still hands out the most expensive remaining game first.
// Unset (every non-harness run): no token, no change. Not available on Windows (no FIFOs): ignored there.
class JobServer
{
public:
    JobServer()
    {
#if !defined(_WIN32)
        const char* p = std::getenv("MTG_JOBSERVER");
        if (p == nullptr || *p == '\0') { return; }
        // O_RDWR: opening a FIFO read-write never blocks and never sees EOF, so a token read simply
        // waits until one is written back.
        fd_ = ::open(p, O_RDWR | O_CLOEXEC);
        if (fd_ < 0)
        { std::fprintf(stderr, "[batch] WARNING: MTG_JOBSERVER=%s cannot be opened -- running without shared tokens\n", p); }
        else
        { std::fprintf(stderr, "[batch] jobserver %s: workers share CPU tokens with other processes "
                               "(a worker waiting for a token reads as idle in the heartbeat)\n", p); }
#endif
    }
    ~JobServer()
    {
#if !defined(_WIN32)
        if (fd_ >= 0) { ::close(fd_); }
#endif
    }
    JobServer(const JobServer&) = delete;
    JobServer& operator=(const JobServer&) = delete;
    // -> whether a token is held (false = no jobserver, or it failed: run untokened).
    bool Acquire()
    {
#if !defined(_WIN32)
        if (fd_ < 0) { return false; }
        char c;
        for (;;)
        {
            const ssize_t n = ::read(fd_, &c, 1);
            if (n == 1) { return true; }
            if (n < 0 && errno == EINTR) { continue; }
            std::fprintf(stderr, "[batch] WARNING: jobserver read failed -- this worker runs untokened\n");
            return false;
        }
#else
        return false;
#endif
    }
    void Release()
    {
#if !defined(_WIN32)
        const char c = '+';
        for (;;)
        {
            const ssize_t n = ::write(fd_, &c, 1);
            if (n == 1 || !(n < 0 && errno == EINTR)) { return; }
        }
#endif
    }
private:
    int fd_ = -1;
};

// One token for one loop iteration of a worker (released on every exit from the iteration).
struct JobToken
{
    explicit JobToken(JobServer& js) : js_(js), held_(js.Acquire()) {}
    ~JobToken() { if (held_) { js_.Release(); } }
    JobToken(const JobToken&) = delete;
    JobToken& operator=(const JobToken&) = delete;
    JobServer& js_;
    bool       held_;
};
}   // namespace

namespace
{
// One fully-resolved job: deck loaded + run parameters resolved. The (potentially huge -- ~167 MB for a
// big deck's exhaustive keep/bottom sidecar) MulliganProfile is NOT stored here: a manifest can list
// hundreds of jobs, and holding every job's profile by value OOMs. Instead the job keeps the profile's
// PATH; the profile itself is loaded on demand through a small LRU ProfileCache (see below) and copied into each worker's
// AIEngine. Play settings are resolved once at parse (needs the profile transiently) and stored by value.
struct Job
{
    std::string     name;
    Decklist        deck;
    std::string     deck_path;                  // identity for per-seed scheduling across jobs
    std::string     profile_path;               // key into ProfileCache; loaded lazily by the worker
    int             games               = 0;
    uint64_t        seed                = 0;
    // GLOBAL index of this job's first game. A job is normally a whole run (base 0), but it can also
    // be a CHUNK of one -- games [game_index, game_index+games) of a longer sequence -- which is what
    // lets a chunked generator (the value-leaf depth matrix) pool every chunk of every cell into ONE
    // process instead of one subprocess per chunk. Game i of the job is then globally game
    // (game_index + i): that index drives the opponent spawn schedule and the logged game number,
    // while the shuffle seed stays `seed + i` (so a chunk sets "seed" to base_seed + game_index,
    // exactly as the single-run `--seed (base+off) --game-index off` form does). Default 0 keeps
    // every existing manifest byte-identical.
    int             game_index          = 0;
    // Limit simultaneous searches for the same physical game across matrix arms. Different depths
    // can each hold gigabytes of transient state on a hard seed; serialising just those copies
    // leaves the other workers free to take different games from the same pooled queue.
    int             same_seed_inflight  = 0;   // 0 = no limit (all existing manifests)
    // INDEX-CARRY SKIP LIST ("skip_games": [<global gi>, ...]), the consumer half of
    // src/core/IndexCarry.h. GLOBAL indices (i.e. game_index + i), matching every other gi the
    // manifest and the `[win]` lines speak in. A listed game is NEVER ENQUEUED: no work item, no
    // state, no output line -- the driver already knows that game's answer because it proved the
    // game cannot reach any card this arm changed, and it fills the result in from the base arm.
    //
    // THE ENGINE FABRICATES NOTHING. It does not write a win turn it did not compute and it does not
    // claim the game ran; `games_played` and the aggregate simply count fewer games, and the driver
    // is what reconstitutes the full per-game series. That split is deliberate: the soundness
    // argument belongs to the driver (it owns the decklists, the numbering and the preconditions),
    // so the engine must not be able to launder a skipped game into a result.
    //
    // BYTE-IDENTICAL for the games that DO run, which is what makes this safe to leave in the hot
    // path. Game i keeps its own shuffle seed (`seed + i`) and its own opponent-spawn index
    // (`game_index + i`) regardless of which other games are present, and the relative per-game
    // ceiling counts its calibration window by GLOBAL INDEX rather than by position in the work list
    // -- so dropping games does not slide the window. An absent key enqueues everything, so every
    // pre-existing manifest is untouched.
    std::vector<int> skip_games;
    // Hash of the job's manifest entry MINUS the keys that do not decide a game's play: the partial
    // file's job identity (see PersistJobIdentity). A record also carries its own global index and
    // shuffle seed, so the chunk geometry (name, games, game_index, seed) is not part of it, and the
    // per-game ceiling is checked per record instead (Record::limit/rel).
    uint64_t spec_hash = 0;
    // FORCED-MULLIGAN replay ("force_mulligan": "<count>:<n1,n2,...>"), the reference-bench shape:
    // keep at exactly <count> mulligans bottoming exactly those card numbers, reconstructing a
    // hand-played game's recorded opening hand so the replay measures PLAY, not mulligan policy.
    // fm_count < 0 = unset = the normal heuristics, which is every pre-existing manifest.
    //
    // Per JOB rather than per manifest because each reference game has its OWN spec -- which is
    // precisely what lets the whole reference fleet pool into ONE process. Before this existed the
    // bench had to spawn one `mtg` per game, and each of those independently loaded the deck's
    // sidecars: on Mirrorwing that is a 256 MB bincache per process, ~700 MB RSS x N workers, which
    // OOM-killed the box at N=24 for a result identical to loading it once.
    int              fm_count           = -1;
    std::vector<int> fm_bottom;
    bool            legacy_passive_opponent_lands = false; // historical Mill reference replay
    ctrlinject::Spec ctrl_inject;                          // control-effect injection (core/ControlInject.h); none by default
    bool            ctrl_record          = false;          // per-game damage curve + kill kind ([ctrl-game] on stderr)
    std::uint8_t    ctrl_block           = 0;              // blocking in a control replay: GameState::ctrl_block (ai/Blocking.h); 0 = off
    bool            ctrl_block_enum      = false;          // log the block candidate list at every declaration (the sweep)
    std::vector<std::string> ctrl_log_cards;               // [ctrl-sched] schedule log of these cards (core/ControlSched.h); none by default
    // DUEL (docs/design/duel-s1-plan.md 3.7): a "duel" block makes every game of this job a mirrored duel against side B
    // (this job's own deck / profile / depth / budget / seed are side A). Absent for every other job.
    struct DuelSpec
    {
        Decklist         deck;
        std::string      deck_path;
        std::string      profile_path;
        std::string      exh_profile;   // "exh_profile" for side B: "" shipped keep table, "none" = no keep table, else a path
        int              depth       = 0;
        int              budget_ms   = 0;
        uint64_t         seed        = 0;
        int              game_index  = -1;      // side B's own game index (SetupGame); -1 = side A's
        bool             second_main = false;
        duel::Blocks     a_blocks = duel::Blocks::Searched, b_blocks = duel::Blocks::Searched;
        duel::Channel    a_channel = duel::Channel::Full, b_channel = duel::Channel::Full;
        bool             a_life_taken = false, b_life_taken = false;   // "a_life" / "b_life": "real" | "taken"
        bool             log = false;
        bool             a_race = true, b_race = true;   // "race" / "a_race" / "b_race": "on" | "off" (default on)
        bool             share_mulligan = true;   // "share_mulligan": false = the mulligan on each duel's own side thread
        bool             split = false;           // "proc": "split" = side B in the opponent server (DuelSplit.inc)
        int              peer = 0;                // "proc": "peer" / "peer_f" / "peer_b" / "peer_fb" (diagnostic): 1 + f + 2b
        int              fc_diag = 0;             // "fc_diag" (diagnostic, peer arms): DuelSplit.inc ScratchForecast
        bool             scorer_lib_off = false;  // "scorer_lib": "off" (diagnostic A/B old arm, in-process): duel::t_scorer_lib_off
        bool             a_land_life = true, b_land_life = true;   // "land_life" / "a_" / "b_": "searched" | "rule"
        bool             a_gifts = true, b_gifts = true;           // "gifts" / "a_" / "b_": "searched" | "model" (WP20)
        bool             a_vexing = true, b_vexing = true;         // "vexing" / "a_" / "b_": "defender" | "rule"
        bool             a_block_prune = false, b_block_prune = false;   // "block_prune" / "a_" / "b_": "on" | "off"
        bool             a_respond = true, b_respond = true;     // "respond" / "a_" / "b_": "on" | "off" (default on)
        bool             a_nc_known = true, b_nc_known = true;   // "nc_known" / "a_" / "b_": "on" | "off" (default on)
        bool             a_nc = true, b_nc = true;               // "nc" / "a_" / "b_": "on" | "off" (default MTG_DUEL_NC, on)
        bool             a_develop = true, b_develop = true;   // "develop" / "a_" / "b_": "on" | "off" (default on)
        int              develop_turns = 3;                      // "develop_turns"
        // "a_develop_turns" / "b_develop_turns" (-1 = develop_turns): one side's OWN forecast length (the turns of the
        // OTHER side it models), so a symmetric-depth arm can give each side a forecast as long as its own search depth
        // (USER 2026-12-22: "5-6 turns ahead for ourselves is pretty reasonable, but forecasting the opponent 3 turns is
        // almost certainly an issue"; docs/design/duel-horizon-and-win-probability.md section 0).
        int              a_develop_turns = -1, b_develop_turns = -1;
        int              fov_window_turns = duel::kFovTurnsDefault;   // "fov_window_turns" (the FoV window forecast)
        bool             fov_close_opp = false;                  // "fov_window_close": "ee" (default) | "opp"
        int              fov_window_k = duel::kDefaultNcK;       // "fov_window_k" (determinisations per candidate)
        int              nc_k = duel::kDefaultNcK;               // "nc_k": joint samples per NC decision (NcK.h; default MTG_DUEL_NC_K, else kDefaultNcK = 8)
        int              a_nc_k = duel::kDefaultNcK, b_nc_k = duel::kDefaultNcK;   // "a_nc_k" / "b_nc_k": one side's K (default "nc_k"; attribution arms)
        int              a_fov_k = duel::kDefaultNcK, b_fov_k = duel::kDefaultNcK;   // each side's window K: "fov_window_k", else its own nc_k
        std::vector<std::string> a_start_perms, b_start_perms;   // "start_perms" / "a_" / "b_": card names (duel-nc.md 7.8)
        bool             a_develop_alt = true, b_develop_alt = true;   // "develop_alt" / "a_" / "b_" (default on)
        bool             a_pitch_res = false, b_pitch_res = false;     // "pitch_res" / "a_" / "b_" (default off)
        bool             a_fov_race = true, b_fov_race = true;         // "fov_ties" race (default) / full / "a_" / "b_"
        int              a_fetch = 3, b_fetch = 3;   // "ruled" | "searched" | "top1" | "basic"
        int              a_ee_tutor = 0, b_ee_tutor = 0;   // "off" | "after" | "ahead" (WP14a)
        bool             a_ee_cast = true, b_ee_cast = true;     // "draft" (default, USER Q1 2026-12-22) | "generic" (WP14a)
        int              a_turn_budget_ms = -1, b_turn_budget_ms = -1;   // "a_turn_budget_ms" / "b_" (diagnostic; -1 = off)
        // "a_start_life" / "b_start_life": each side's life at setup (core/GameSetup.h self_life / opponent_life; the
        // life-danger curves' duel slice). -1 = unset = the starting life, byte-identical. The rules' starting life total
        // is unchanged (a side at 8 is a side that has lost 12).
        int              a_start_life = -1, b_start_life = -1;
        // "a_force_mulligan" / "b_force_mulligan": the goldfish "force_mulligan" spec for one side (duel::SideConfig::
        // fm_count; docs/design/duel-idea-winprob.md 6.2, the keep counterfactual). "" = unset = the side's own policy.
        std::string      a_force_mull, b_force_mull;
        // "stop_after_round": DIAGNOSTIC, end the duel unfinished after round N (duel::DuelConfig::stop_after_round); 0 = off.
        int              stop_after_round = 0;
        // "b_flags": {"MTG_X": bool, ...} -- per-job lever overrides for SIDE B (the job's "flags" block is side A's).
        // Unset = B's env defaults, as before (WP-L 2026-12-21: an A/B of a both-sides lever needs B's arm too).
        heurarm::Arm     b_flags = heurarm::Unset();
        std::string      b_flags_key;   // canonical "slot=v," list, folded into B's shared-mulligan key
        // "provider" / "a_" / "b_": "duel" (default) | "goldfish" (duel-provider.md B.3; WP11). The side's provider
        // (nullptr = the goldfish one SetupGame stamps), resolved at parse with the opponent profile.
        const DecisionProvider* a_prov = nullptr;
        const DecisionProvider* b_prov = nullptr;
    };
    std::optional<DuelSpec> duel;
    // DPE (duel "dpe" block; src/duel/DuelDpe.h, docs/design/duel-dpe.md; MEASUREMENT ONLY): the divergence-point control,
    // and the other arm's job ("arm": played after this one from the same snapshot with the same re-draw) and the
    // continuation's ("cont": the levers both arms play with after the divergent half-turn; absent = this job's).
    struct Dpe
    {
        duel::DpeCtl ctl;
        std::shared_ptr<const Job> arm, cont;
        bool shortcut = true;   // the arm stops where it reaches this job's position after the half-turn (same rest)
        // VALIDATION ONLY: the arm's own re-draw number (0 = this job's). A different one breaks the common random
        // numbers on purpose (the no-op check's noise floor); the shortcut is then off.
        std::uint64_t arm_redraw = 0;
    };
    std::optional<Dpe> dpe;
    // SHARED MULLIGAN key of side A (duel jobs only): this job's canonical spec minus every key that cannot change
    // how side A plays (the play-identity dump below, plus "duel" and "ctrl_log_cards"). Empty = never shared.
    std::string     duel_mull_key_a;
    bool            legacy_shared_shuffle_ordinal = false; // reference recorded before the opponent's own shuffle ordinal
    int             depth               = 0;
    int             budget_ms           = 0;
    // Per-GAME work ceiling in search units (see ai/GameWorkMeter.h). 0 = disarmed = byte-identical
    // to a manifest that omits it. A game that hits it is VOIDED -- recorded kSkipped, dropped from
    // the job's average, and reported on stderr so the caller can build a skip list.
    long long       abandon_units       = 0;
    // ...or, instead of an absolute number, a ceiling RELATIVE to this cell's own cost: k x the
    // median of the cell's first `abandon_calib` games. An absolute ceiling cannot serve a matrix
    // whose cells span 11 ms to 700 s per game -- measured on burn, six cells alone spanned 150x in
    // median units (V1 50, H3 7,506) -- so one number is either inert at the top of the ladder or
    // shreds the bottom of it.
    //
    // THE CALIBRATION SAMPLE IS A FIXED SET OF GAMES, NOT A RUNNING MEDIAN. A running median depends
    // on which games happen to have finished when the next one starts, i.e. on thread interleave, so
    // the abandoned set would differ run to run and machine to machine -- destroying the one property
    // the unit currency was chosen for (ai/GameWorkMeter.h). Instead the sample is exactly the games
    // with GLOBAL index < abandon_calib; they run with no relative ceiling, everything above that
    // index is HELD BACK until the cell's median is known, and the resulting ceiling is FROZEN and
    // reported on stderr so the driver can store it and hand it straight back on the next resume
    // (where those calibration games no longer appear). A cell with no calibration games in the
    // manifest and no absolute ceiling therefore runs unbounded -- the pre-existing behaviour.
    //
    // abandon_units still applies DURING calibration, so a caller can put a generous absolute safety
    // cap under the calibration window without letting it decide the ceiling.
    double          abandon_k           = 0.0;   // 0 = no relative ceiling
    int             abandon_calib       = 0;     // games forming the sample (by GLOBAL index)
    // ABSOLUTE FLOOR under the relative ceiling: a game is never abandoned for costing less than
    // this, no matter how far above its cell's median it sits. 0 = no floor (pre-2026-08-15).
    //
    // WHY. `k x median` alone has no notion of how expensive the cell is in absolute terms, so on a
    // CHEAP cell it condemns games that cost nothing. Measured on the Mirrorwing matrix: V1 has a
    // 9.6 ms median and was still losing 6.3% of its games, and H1 (611 ms) 6.0% -- pure data loss,
    // since there is no cost explosion to protect against at that scale. Worse, the abandon rate then
    // varies per cell (6% at V1 to 31% at H5), and the whole point of the matrix is COMPARING cells:
    // a per-cell filter is what raises `UNEQUAL GAME SETS` and is the same mechanism that once flipped
    // the sign of FiveColour's V6-H5 comparison.
    //
    // The floor makes the mechanism INERT on cheap cells (where k x median sits under it) and leaves
    // it governing on expensive ones, which is the only place it was ever meant to act.
    long long       abandon_floor_units = 0;
    int             max_turns           = 8;   // goldfish horizon (see main.cpp); per-job overridable
    // Per-job STARTING LIFE (see core/GameSetup.h). -1 => unset => env => 20, so every existing
    // manifest is byte-identical. 30 is the 2HG race; as a job field the 20- and 30-life arms of
    // one comparison share ONE pooled queue instead of one batch each.
    int             starting_life       = -1;
    // Per-job 2HG OPPONENT HEADS (see core/GameSetup.h). -1 => unset => env => 1, so every
    // existing manifest -- including every starting_life:30 arm already in flight -- is
    // byte-identical. A real 2HG job sets BOTH: {"starting_life": 30, "opponent_heads": 2}.
    int             opponent_heads      = -1;
    // Per-job SHUFFLE SALTS (see core/GameSetup.h). -1 => unset => env => 0 => the identity, so
    // every existing manifest is byte-identical. A salt ensemble (or a decoupled search salt) is
    // one job per cell, pooled with every other cell.
    long long       shuffle_salt        = -1;
    long long       shuffle_salt_search = -1;
    long long       blind_salt          = -1;   // manifest "blind_salt" (gamesetup::BlindSearchSalt)
    // Per-job GOLDFISH TARGET LIFE (core/GameSetup.h opponent_life; the life-danger curves' goldfish slice). -1 unset =>
    // the target starts at the starting life, byte-identical. Only the target's CURRENT life moves: the rules'
    // "starting life total" stays StartingLife(). Goldfish jobs only (a duel side sets its seats in the duel block).
    int             target_life         = -1;
    bool            second_main         = false;  // precomputed DeckUsesSecondMain
    int             sched_weight        = 0;   // optional LPT scheduling priority (higher = run first);
                                               // overrides the depth/budget cost proxy for known-slow
                                               // jobs (e.g. Hinata's combo search). 0 => use the proxy.
    // Per-job VALUE-LEAF ARM (see ai/ValueArm.h). These used to be process environment, which is why
    // the depth matrix had to spawn one `mtg --batch` per arm; as job fields, H and V cells share ONE
    // pooled queue and one tail. Sentinels mean "unset" => the env default => byte-identical for every
    // manifest that omits them.
    valuearm::Arm   arm;
    // Per-job KEEP/BOTTOM POLICY, for the keep A/B (test/keepmodel_exhaustive_ab.sh). Both halves used
    // to be process environment only (MTG_EXHAUSTIVE_PROFILE / MTG_EXHAUSTIVE_BOTTOM), so every arm
    // needed its own `mtg --batch` -- one tail per arm, and no way to compare arms until the second one
    // started. As job fields both arms share one pooled queue. Unset (the default) => the env /
    // presence-gated behaviour => byte-identical for every manifest that omits them.
    std::string     exh_profile;               // "" unset; "none" => no keep table; else a profile path
    int             exh_bottom          = -1;  // -1 unset; 0/1 => that table's bottoming_enabled, forced
    // Per-job BOOLEAN HEURISTIC LEVERS (see ai/HeuristicArm.h). Same argument as the value arm one
    // slot up: a lever read into a process-wide static forces one `mtg --batch` per arm, which is
    // the per-arm wave pattern CLAUDE.md forbids. All-unset (the default) => the env default for
    // every lever => byte-identical for any manifest without a "flags" block.
    heurarm::Arm    flags               = heurarm::Unset();
    // Per-job deck numbering (see decknumbering in GoldFishRunner.h). Empty => none => the deck's
    // usual per-deck numbering. Held BY VALUE per job: a comparison's combinations each need their
    // own map, and a pointer into a shared cache would have to outlive the worker's job.
    std::map<std::string, std::vector<int>> numbering;
    // CONDEMNATION grouping key: every job of the same matrix cell (deck+arm+depth+seed) shares one.
    // Empty in the manifest => the job's own name, i.e. each job is its own cell and cross-chunk
    // condemnation is inert. Resolved to a dense index at parse (cell_id) so the hot path touches a
    // vector, not a map.
    std::string     cell;
    int             cell_id             = 0;
    // CONDEMNATION judgment key: every cell of the same matrix ROW (deck+arm+depth, i.e. the cell
    // minus its seed) shares one. Tractability is a property of the DEPTH, and a single seed is only
    // a sample of it: judging each seed's cell separately let one 32-minute game condemn V6/V7/V8 on
    // seed 8008 alone while the other three seeds ran 4-10x under the limit and filled -- which makes
    // rows NON-COMPARABLE, since which seeds a row carries moves its mean further than the effects
    // under study (docs/design/condemnation-row-average.md). The MEDIAN rule therefore accumulates and
    // judges here; max_game_sec stays per-cell (one pathological game should not take 4 seeds' cells
    // with it). Empty in the manifest => the job's cell key, i.e. per-cell judgment exactly as before
    // -- every existing manifest is byte-identical.
    std::string     row;
    int             row_id              = 0;
};

// Tractability guard, evaluated INSIDE the pooled queue rather than between waves.
//
// The old driver could only condemn at a barrier: it ran every cell to a reference sample, stopped
// the world, decided, then ran the survivors. That barrier is why a long run synchronises on its
// single slowest game. Here the rule is applied continuously -- a worker checks it after each game,
// and once a cell is condemned the remaining items of that cell are skipped as they come off the
// queue -- so no cell ever waits for another and there is exactly one tail for the whole matrix.
//
// Absent from the manifest => disabled => byte-identical (nothing is ever skipped).
struct CondemnRule
{
    bool   enabled             = false;
    // Condemn a row whose MEDIAN cost per game exceeds this. The question the matrix actually needs
    // answered is "can we escalate to this depth SOME of the time, at a cost that is not insane?" --
    // because that is the only situation the derived policy is ever applied in. Shipped play is
    // budgeted, so it never processes a pathological position at depth anyway; a cell is therefore
    // usable if a typical game is affordable, however ugly its tail, and unusable only when the
    // majority of its games are impractical (which is precisely "the median exceeds the limit").
    //
    // WHY NOT THE MEAN, which this replaced. Two reasons, and the second one is fatal:
    //   * it answers the wrong question. A mean conflates "many moderately slow games" (condemn --
    //     there is nothing to salvage) with "a few catastrophic ones" (abandon those and keep the
    //     cell), which call for opposite responses. One 32-minute game put V6/V7/V8@8008 1-3% over a
    //     60 s/game limit and condemned three healthy cells whose other 49 games ran ~19.5 s/game.
    //   * with the per-game ceiling armed it is not even well defined. A ceiling'd game contributes
    //     its TRUNCATED cost, so a cell with 10% abandoned games reads 0.9m + 0.1*(k*m) -- at k=25
    //     that is 3.4x the median with 74% of it contributed by games we discard, and at k=10 it is
    //     1.9x. The verdict would follow an arbitrary constant. A median does not move at all.
    double median_sec_per_game = 0.0;
    int    reference_games     = 0;     // ...but only after it has this many games (the sample)
    int    never_condemn_depth = 0;     // ...and never at or below this depth (the d<=5 ladder IS
                                        //    the crossover; condemning there leaves a HOLE, not a saving)
    // SEPARATE limit for a SINGLE game, applied to games still running (see the in-flight hook).
    // Deliberately not sec_per_game: these measure different things, and sharing the number would
    // condemn a cell whose typical game is 5 s because one game took 61 s. The median rule asks "can
    // we escalate to this depth some of the time, affordably?"; this one asks "is this individual
    // game pathological?" -- which a per-row statistic cannot answer at all until the game finishes,
    // and a 21.4-hour game answers far too late.
    //
    // A LIVENESS BACKSTOP ONLY, and it yields: a cell whose per-game WORK ceiling is armed
    // (ai/GameWorkMeter.h) is never condemned by this rule, because that game is already bounded and
    // by something DETERMINISTIC. See the in-flight hook, rule (1).
    // 0 / absent => the in-flight rule is off.
    double max_game_sec        = 0.0;
    // THE TWO-STAGE PER-GAME WALL-CLOCK BACKSTOP (see ai/GameWorkMeter.h for the design and the
    // measurements). Unlike max_game_sec above, these stop the GAME rather than condemn its cell --
    // which is the whole point. max_game_sec cannot stop a running game at all, so its only lever is
    // to throw away a cell's remaining work, and it stands down entirely wherever a unit ceiling is
    // armed. That left the 2.5-4.3 h Fungus games with nothing able to reach them.
    //
    //   max_game_predict_sec  stage 1, the PREDICTIVE cut  (USER 2026-09-20: "1.5-2 hours check")
    //   max_game_wall_sec     stage 2, the HARD cap        (USER 2026-09-20: "3-4 hours hard cap")
    //
    // BATCH-WIDE rather than per job, unlike abandon_units. That is a correctness property, not a
    // convenience: a cap that varied per cell would make the skip list differ per cell BY
    // CONSTRUCTION, which is precisely the UNEQUAL GAME SETS hazard the unit currency was chosen to
    // avoid. One number for the run means a wall-cut game is excluded from every cell alike.
    //
    // Both 0 / absent => off => every existing manifest is byte-identical (no clock is ever read).
    double max_game_predict_sec = 0.0;
    double max_game_wall_sec    = 0.0;
    // (A driver-written CONTROL FILE used to live here, the channel for the one verdict the engine
    // could not reach itself: quality -- "does depth d buy anything over d-1?". Removed with the rule
    // it served, 2026-08-21; see scripts/attic/valueleaf_depth_matrix.py for why the rule went.)
    //
    // How many games of a single NOT-YET-JUDGED condemnable cell may be in flight at once. This is
    // what stops LPT from putting the whole box on work that is about to be thrown away: the cell is
    // metered in at this rate and refilled on each uncondemned completion, while protected cells use
    // the remaining threads. 1 is deliberate -- a cell needs only a trickle to reach its verdict.
    int    drip                = 1;
};

// Bounded LRU cache of loaded (+sidecar-attached) mulligan profiles, keyed by profile path.
//
// A big deck's exhaustive keep/bottom profile is ~167 MB; a recipe/A-B manifest can reference dozens of
// distinct profiles. Loading them all up front (the old Job-holds-profile design) OOMs. This cache loads
// each profile at most once while it stays resident and evicts the least-recently-used beyond a small cap
// (MTG_BATCH_PROFILE_CACHE, default 3). Because the work list is sorted so a profile's games are
// contiguous (see the stable_sort below), the resident set at any instant is ~1 profile (2 briefly at a
// boundary), so a cap of 3 yields essentially one load per distinct profile with no reload thrash.
//
// get() returns a shared_ptr so a worker that grabbed a handle keeps its profile alive even if the cache
// evicts it meanwhile. Loads are serialised under the cache mutex (see get()): the profile's own big
// exhaustive table is a shared_ptr<const>, so the many AIEngine copies already SHARE it (per-worker copies
// cost ~nothing) -- the only real memory pressure is redundant CONCURRENT loads at a profile boundary, which
// serialising eliminates while keeping steady-state play lock-free (it never loads once a profile is warm).
class ProfileCache
{
public:
    explicit ProfileCache(std::size_t cap) : cap_(std::max<std::size_t>(1, cap)) {}

    // Keyed on (profile path, value-sidecar override) because the override CHANGES the loaded object:
    // an H job asks for "none" (no sidecar) and a V job for a model path, off the same deck profile.
    // Keying on the path alone would hand the first arm's profile to the other -- silently measuring
    // one arm twice, which is exactly the class of bug this whole change exists to remove.
    // The per-job keep/bottom policy (Job::exh_profile / exh_bottom) changes the loaded object too, so it
    // is part of the key for the same reason.
    std::shared_ptr<const MulliganProfile> get(const std::string& path,
                                               const std::string& value_profile = std::string(),
                                               const std::string& exh_profile = std::string(),
                                               int exh_bottom = -1)
    {
        std::string key = value_profile.empty() ? path : (path + '\x1f' + value_profile);
        if (!exh_profile.empty() || exh_bottom >= 0)
        { key += '\x1e' + exh_profile + '\x1e' + std::to_string(exh_bottom); }
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = map_.find(key);
        if (it != map_.end())
        {
            lru_.splice(lru_.begin(), lru_, it->second.pos);   // mark most-recently-used
            return it->second.ptr;
        }
        // Miss: load UNDER the lock so at most one profile parses at a time. Loading outside the lock is a
        // thundering-herd trap: work is grouped by profile, so a profile boundary makes ~all workers miss on
        // the SAME next profile at once, each redundantly parsing the same 150 MB JSON (~0.6 GB transient
        // apiece) before one wins the insert -- that spiked RSS to 14 GB+. Serialising loads costs only a
        // brief stall per boundary (a load is ~1 s; steady-state play does no loads at all, and the second
        // worker to want a profile now gets the cache hit instead of re-parsing) and bounds resident memory
        // to ~cap profiles + the one in-flight load.
        std::shared_ptr<const MulliganProfile> loaded = load(path, value_profile, exh_profile, exh_bottom);
        lru_.push_front(key);
        map_[key] = Entry{loaded, lru_.begin()};
        while (map_.size() > cap_)
        {
            map_.erase(lru_.back());   // evict LRU (its profile survives while any worker holds a handle)
            lru_.pop_back();
        }
        return loaded;
    }

private:
    static std::shared_ptr<const MulliganProfile> load(const std::string& path,
                                                       const std::string& value_profile,
                                                       const std::string& exh_profile,
                                                       int exh_bottom)
    {
        // AttachValueSidecar reads the override off the thread's arm (see ai/ValueArm.h). Set it for
        // the duration of THIS load only: the loading thread is a worker that will go on to run other
        // jobs, and the arm it runs under is set separately per job.
        const std::string saved = valuearm::t_arm.value_profile;
        valuearm::t_arm.value_profile = value_profile;
        struct Restore {
            const std::string& s; ~Restore() { valuearm::t_arm.value_profile = s; }
        } restore{saved};
        // Mirror ParseJob's original load exactly: base profile (or the built-in default when the file is
        // absent -- the auto-detect case), then attach the exhaustive keep/bottom, eval, and value sidecars
        // (each a no-op when its sidecar file is missing).
        auto prof = std::filesystem::exists(path)
                        ? std::make_shared<MulliganProfile>(LoadDeckProfile(path))
                        : std::make_shared<MulliganProfile>(MulliganProfile::DefaultProfile());
        // A per-job keep table replaces the env / presence-gated attach entirely (same meanings as
        // MTG_EXHAUSTIVE_PROFILE, except that a path with no table throws instead of running the
        // static arm by accident).
        if (exh_profile.empty()) { AttachExhaustiveSidecar(*prof, path); }
        else if (exh_profile != "none" && exh_profile != "off" && exh_profile != "0")
        {
            auto cached = CachedExhaustiveKeep(exh_profile);
            if (!cached || cached->empty())
            { throw std::runtime_error("manifest job \"exhaustive_profile\": no keep table in " + exh_profile); }
            prof->exhaustive_keep = WithKeepTableAlias(std::move(cached), prof->keep_table_alias);
        }
        // Forced bottoming: play follows the table's own flag when MTG_EXHAUSTIVE_BOTTOM is unset
        // (AIEngine), so a copy with the flag set is exactly the env override, per job. The copy is cheap
        // (the entries live in the shared on-disk table) and is made once per cache entry.
        if (exh_bottom >= 0 && prof->exhaustive_keep
            && prof->exhaustive_keep->bottoming_enabled != (exh_bottom == 1))
        {
            auto copy = std::make_shared<ExhaustiveKeepPolicy>(*prof->exhaustive_keep);
            copy->bottoming_enabled = (exh_bottom == 1);
            prof->exhaustive_keep = std::move(copy);
        }
        AttachEvalSidecar(*prof, path);
        AttachValueSidecar(*prof, path);
        return prof;
    }

    struct Entry { std::shared_ptr<const MulliganProfile> ptr; std::list<std::string>::iterator pos; };
    std::size_t                              cap_;
    std::mutex                               mtx_;
    std::list<std::string>                   lru_;   // front = MRU, back = LRU
    std::unordered_map<std::string, Entry>   map_;
};

std::size_t ProfileCacheCap()
{
    if (const char* e = std::getenv("MTG_BATCH_PROFILE_CACHE"))
    {
        long v = std::atol(e);
        if (v > 0) { return static_cast<std::size_t>(v); }
    }
    return 3;   // small: a big profile is ~167 MB, and the sort keeps the resident set ~1-2 anyway
}

// HEARTBEAT: periodically write the slowest games to disk, RUNNING ones included.
//
// SLOW-GAME lines only appear when a game FINISHES, so the pathological games -- the ones that
// actually matter -- are invisible for exactly as long as they are a problem. A run measured
// 2026-08-10 had a single game at 21.4 hours and nothing on disk said so until it ended. This writes
// a ranked snapshot every MTG_BATCH_HEARTBEAT_MS (default 60s) to MTG_BATCH_HEARTBEAT, merging games
// still in flight (elapsed so far) with the slowest completed ones, so a run can be diagnosed while
// it is running instead of afterwards.
//
// DEFAULT ON. It was opt-in (unset path => no thread), which meant a bare `mtg --batch` had no
// heartbeat, no slow-game lines AND no in-flight condemnation -- all three mid-run protections are
// gated on this object being alive. `MTG_BATCH_HEARTBEAT=0` (or `off`/`none`) disables; a path
// overrides where the ranked file goes.
//
// Every beat also prints ONE line to stderr, and that line leads with worker UTILISATION, because
// that is the number the whole 2026-08-10 saga turned on: the run was diagnosed as an engine
// regression, then as condemnation, when it was 3 of 20 cores busy the entire time. A run cannot
// hide that from a 10-minute heartbeat.
class Heartbeat
{
public:
    Heartbeat(std::size_t slots, std::size_t keep)
        : running_(slots), keep_(keep)
    {
        const char* p = std::getenv("MTG_BATCH_HEARTBEAT");
        const std::string want = p ? std::string(p) : std::string();
        if (p && (want == "0" || want == "off" || want == "none")) { enabled_ = false; }
        else if (p && !want.empty()) { path_ = want; }
        else
        {
            // Default file, under logs/ per the repo convention. If the directory cannot be made
            // (read-only cwd, sandbox), keep the stderr line and simply skip the file -- the
            // instrument must never be the reason a run fails to start.
            std::error_code ec;
            std::filesystem::create_directories("logs/batch", ec);
            if (!ec) { path_ = "logs/batch/heartbeat.txt"; }
        }
        if (const char* m = std::getenv("MTG_BATCH_HEARTBEAT_MS"))
        { const long v = std::atol(m); if (v > 0) { period_ms_ = v; } }
        if (const char* f = std::getenv("MTG_BATCH_HEARTBEAT_MIN_MS"))
        { const long v = std::atol(f); if (v >= 0) { min_ms_ = v; } }
        for (Slot& s : running_) { s.active.store(0); s.start_ms.store(0); }
    }

    bool on() const { return enabled_; }

    // Called once per period with EVERY in-flight game as (cell_id, elapsed ms). One call with the
    // whole set, not one per game, because the row rule needs to aggregate per cell before judging.
    using InFlight = std::vector<std::pair<int, long long>>;
    void SetInFlightHook(std::function<void(const InFlight&)> f) { on_inflight_ = std::move(f); }

    void SetRunning(std::size_t slot, const std::string& job, int gi, int cell_id)
    {
        if (!enabled_ || slot >= running_.size()) { return; }
        Slot& s = running_[slot];
        {
            std::lock_guard<std::mutex> lk(s.mtx);
            s.job = job; s.gi = gi; s.cell_id = cell_id;
        }
        s.start_ms.store(NowMs(), std::memory_order_relaxed);
        s.active.store(1, std::memory_order_release);
    }

    void ClearRunning(std::size_t slot)
    {
        if (!enabled_ || slot >= running_.size()) { return; }
        running_[slot].active.store(0, std::memory_order_release);
    }

    // Keep only the slowest `keep_` finished games: a full matrix is >100k games and we want a
    // ranked tail, not a log of everything.
    void Finished(const std::string& job, int gi, long long ms)
    {
        // Floor-checked BEFORE the lock. The interesting games are hours long, so recording every
        // finished game would take a mutex on the hot path (20 workers x ~9 ms V-cell games) to
        // retain rows that could never make the top 100 anyway. Below the floor: two loads, no lock.
        if (!enabled_ || ms < min_ms_) { return; }
        std::lock_guard<std::mutex> lk(fin_mtx_);
        if (finished_.size() < keep_) { finished_.push_back({ms, job, gi}); }
        else
        {
            auto worst = std::min_element(finished_.begin(), finished_.end(),
                [](const Entry& a, const Entry& b) { return a.ms < b.ms; });
            if (worst != finished_.end() && worst->ms < ms) { *worst = Entry{ms, job, gi}; }
        }
    }

    // The in-flight games, one per line, for the rss-cap abort report: when the watchdog kills the
    // process for memory, THESE are the suspects (the OOM incident of 2026-09-14 never said which).
    std::string InFlightReport()
    {
        std::string out;
        const long long now = NowMs();
        for (Slot& s : running_)
        {
            if (s.active.load(std::memory_order_acquire) == 0) { continue; }
            const long long st = s.start_ms.load(std::memory_order_relaxed);
            std::lock_guard<std::mutex> lk(s.mtx);
            out += "[rss-cap]   in flight: " + s.job + " gi=" + std::to_string(s.gi) + " "
                 + std::to_string((now - st) / 1000) + "s\n";
        }
        return out;
    }

    void Start()
    {
        if (!enabled_) { return; }
        membudget::SetCapContext([this] { return InFlightReport(); });
        stop_ = false;
        thread_ = std::thread([this] {
            // A condition_variable, not a poll loop: the thread sleeps for the WHOLE period and is
            // woken only by Stop(). Zero wakeups in between, so it takes nothing from the workers --
            // which matters because it exists to watch a run that is already starved for cores.
            for (;;)
            {
                std::unique_lock<std::mutex> lk(wake_mtx_);
                if (wake_cv_.wait_for(lk, std::chrono::milliseconds(period_ms_),
                                      [this] { return stop_; }))
                { break; }               // Stop() woke us
                lk.unlock();
                Write();
            }
            Write();   // final snapshot, so the file reflects the end state
        });
    }

    void Stop()
    {
        if (!enabled_) { return; }
        { std::lock_guard<std::mutex> lk(wake_mtx_); stop_ = true; }
        wake_cv_.notify_all();
        if (thread_.joinable()) { thread_.join(); }
        membudget::SetCapContext(std::function<std::string()>());
    }

private:
    struct Entry { long long ms; std::string job; int gi; };
    struct Slot
    {
        std::atomic<int>       active{0};
        std::atomic<long long> start_ms{0};
        std::mutex             mtx;
        std::string            job;
        int                    gi = 0;
        int                    cell_id = 0;
    };

    static long long NowMs()
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    void Write()
    {
        std::vector<Entry> rows;
        {
            std::lock_guard<std::mutex> lk(fin_mtx_);
            rows = finished_;
        }
        const std::size_t n_done = rows.size();
        const long long now = NowMs();
        std::size_t n_running = 0;
        InFlight live;
        for (Slot& s : running_)
        {
            if (s.active.load(std::memory_order_acquire) == 0) { continue; }
            const long long st = s.start_ms.load(std::memory_order_relaxed);
            std::lock_guard<std::mutex> lk(s.mtx);
            const long long elapsed = now - st;
            rows.push_back({elapsed, s.job + "  [RUNNING]", s.gi});
            ++n_running;
            // A cell's cost only counts FINISHED games, so a cell whose reference sample contains
            // one catastrophic game looks free while the pool keeps dispatching more of it (a run
            // measured 2026-08-10 had a single game at 21.4 h). This is the only thread that sees
            // in-flight elapsed time, so it is where that gap closes.
            if (on_inflight_) { live.emplace_back(s.cell_id, elapsed); }
        }
        if (on_inflight_ && !live.empty()) { on_inflight_(live); }
        std::sort(rows.begin(), rows.end(),
                  [](const Entry& a, const Entry& b) { return a.ms > b.ms; });
        if (rows.size() > keep_) { rows.resize(keep_); }

        // ONE stderr line per beat, utilisation FIRST. A ranked file nobody thought to open is not
        // observability: this is the line that makes "23 hours at 3 of 20 cores" impossible to miss,
        // and it costs one write every 10 minutes.
        //
        // BUILT AS ONE STRING AND WRITTEN ONCE, for the same reason the [cards] line below is: this
        // monitor thread runs CONCURRENTLY with every worker, and workers emit [win]/[cards]/
        // SLOW-GAME records on the same stderr. Emitting the beat as six separate fprintf calls --
        // with the newline only on the LAST -- left a window in which a worker's record could be
        // appended to the half-written beat, producing
        //     [batch] heartbeat: 32/32 workers busy (100%)[win] job=long::g2_yv4 gi=12077 wt=5
        // The [win] record is still there and still correct, but it is no longer at the start of a
        // line, so deck_compare's anchored parser cannot see it -- and the driver then refuses to
        // report the whole screen because one arm is 39,999 of 40,000. That is exactly the right
        // refusal and it cost a 70-minute 32-core run to a formatting race. One write, no window.
        {
            const double busy = running_.empty() ? 0.0
                              : 100.0 * static_cast<double>(n_running) / static_cast<double>(running_.size());
            char buf[256];
            std::snprintf(buf, sizeof buf, "[batch] heartbeat: %zu/%zu workers busy (%.0f%%)",
                          n_running, running_.size(), busy);
            std::string ln = buf;
            if (!rows.empty() && rows.front().ms >= min_ms_)
            {
                std::snprintf(buf, sizeof buf, "  slowest %.2fh ",
                              static_cast<double>(rows.front().ms) / 3600000.0);
                ln += buf;
                ln += rows.front().job;
                ln += " gi=" + std::to_string(rows.front().gi);
            }
            // Resident set + the pools' used/hiwater (src/core/MemBudget.h): the memory driver on the
            // same line as utilisation, so a run growing toward the cap is visible before it trips.
            if (const long long rss = membudget::CurrentRssBytes(); rss > 0)
            {
                std::snprintf(buf, sizeof buf, "  rss=%.1fG",
                              static_cast<double>(rss) / (1024.0 * 1024.0 * 1024.0));
                ln += buf;
                const std::string pools = membudget::MemReport();
                if (!pools.empty()) { ln += " " + pools; }
            }
            if (!path_.empty()) { ln += "  -> " + path_; }
            ln += "\n";
            std::fwrite(ln.data(), 1, ln.size(), stderr);
            std::fflush(stderr);
        }
        if (path_.empty()) { return; }

        // Write-then-rename so a reader never sees a half-written file.
        const std::string tmp = path_ + ".tmp";
        std::ofstream out(tmp, std::ios::trunc);
        if (!out) { return; }
        out << "# batch heartbeat -- slowest games (running games included, marked [RUNNING])\n"
            << "# " << n_running << " in flight, " << n_done << " finished games retained (top "
            << keep_ << " by duration)\n";
        for (const Entry& e : rows)
        {
            out << std::fixed << std::setprecision(2) << (static_cast<double>(e.ms) / 3600000.0)
                << " h  gi=" << e.gi << "  " << e.job << "\n";
        }
        out.close();
        std::error_code ec;
        std::filesystem::rename(tmp, path_, ec);
    }

    bool                     enabled_ = true;   // MTG_BATCH_HEARTBEAT=0/off/none turns it off
    std::string              path_;             // may be empty (unwritable cwd) -- stderr line still runs
    // 10 minutes. The games this exists to surface run for HOURS, so a coarse snapshot loses
    // nothing, and a rare wake is the point: never compete with the workers it is watching.
    long                     period_ms_ = 600000;
    long long                min_ms_    = 60000;   // ignore anything under a minute (see Finished)
    std::vector<Slot>        running_;
    std::size_t              keep_;
    std::mutex               fin_mtx_;
    std::vector<Entry>       finished_;
    std::function<void(const InFlight&)> on_inflight_;
    std::mutex               wake_mtx_;
    std::condition_variable  wake_cv_;
    bool                     stop_ = false;
    std::thread              thread_;
};

// Sentinel written into a job's win-turn slot for a game the pool SKIPPED because its cell was
// condemned mid-run. Distinct from -1 ("played, did not win"): a skipped game must be dropped from
// the aggregate, not scored as a loss.
constexpr int kSkipped = INT_MIN;

// A single unit of pooled work: game `game` of job `job`.
struct WorkItem
{
    int job;
    int game;
};

// Report any game at or over this many ms (see the SLOW-GAME emission in the worker). A MILLISECOND
// value, not a boolean, so it is getenv+parse rather than EnvOn -- same convention and same variable
// as GoldFishRunner's, INCLUDING its default: ON at 30 s, `=0` disables.
//
// It used to default OFF here while GoldFishRunner defaulted ON, which is exactly backwards: the
// single-game path defaults to reporting on runs that are short and watched, and `--batch` -- the
// route every long pooled run is REQUIRED to take -- defaulted to silence. That inversion is why a
// 23-hour matrix run at 3 of 20 cores, containing one 21.4-hour game, produced no signal at all.
// The shared-mulligan key's seat-life suffix (duel "a_start_life" / "b_start_life"): a side's mulligan trial games
// start at these lives, so two jobs that differ in them must not share a mulligan. Both unset: "" (keys unchanged).
static std::string LifeKey(int self_life, int other_life)
{
    if (self_life <= 0 && other_life <= 0) { return std::string(); }
    return "|sl0=" + std::to_string(self_life) + "|sl1=" + std::to_string(other_life);
}
// This thread's CPU time in microseconds (0 where the POSIX clock is unavailable): BatchJobResult::cpu_ms.
static long long ThreadCpuUs()
{
#if defined(_WIN32)
    return 0;
#else
    timespec ts{}; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<long long>(ts.tv_sec) * 1000000LL + ts.tv_nsec / 1000;
#endif
}
static long long SlowGameMs()
{
    const char* e = std::getenv("MTG_SLOW_GAME_MS");
    if (!e || !*e) { return 30000LL; }
    char* end = nullptr;
    const long long v = std::strtoll(e, &end, 10);
    return (end && *end == '\0' && v > 0) ? v : 0;
}

Job ParseJob(const json& jspec, ProfileCache& cache)
{
    Job j;
    j.name = jspec.value("name", std::string("<unnamed>"));

    if (!jspec.contains("deck"))  { throw std::runtime_error("manifest job missing \"deck\""); }
    if (!jspec.contains("games")) { throw std::runtime_error("manifest job missing \"games\""); }
    if (!jspec.contains("seed"))  { throw std::runtime_error("manifest job missing \"seed\""); }

    std::filesystem::path deck_path = jspec["deck"].get<std::string>();
    j.deck = DeckLoader::LoadFromFile(deck_path);
    j.deck_path = deck_path.lexically_normal().string();

    j.games               = jspec["games"].get<int>();
    j.seed                = jspec["seed"].get<uint64_t>();
    j.game_index          = jspec.value("game_index", 0);   // chunk offset; see Job::game_index
    j.same_seed_inflight  = jspec.value("same_seed_inflight", 0);
    if (j.same_seed_inflight < 0) { throw std::runtime_error("same_seed_inflight must be nonnegative"); }
    // Index-carry skip list (see Job::skip_games). VALIDATED HERE, loudly, because a silently
    // ignored or out-of-range entry would read as "the carry skipped that game" while the game
    // actually ran -- or worse, as a game the driver then fills in from base having never checked
    // the engine agreed. Same posture ParseJob already takes toward an unknown heurarm flag name.
    if (jspec.contains("skip_games"))
    {
        const json& sg = jspec["skip_games"];
        if (!sg.is_array())
        { throw std::runtime_error("manifest job \"skip_games\" must be an array of global game indices"); }
        for (const json& e : sg)
        {
            const int gi = e.get<int>();
            const int local = gi - j.game_index;
            if (local < 0 || local >= j.games)
            {
                throw std::runtime_error("manifest job \"" + j.name + "\": skip_games "
                                         + std::to_string(gi) + " is outside this job's games ["
                                         + std::to_string(j.game_index) + ", "
                                         + std::to_string(j.game_index + j.games) + ")");
            }
            j.skip_games.push_back(local);
        }
        std::sort(j.skip_games.begin(), j.skip_games.end());
        if (std::adjacent_find(j.skip_games.begin(), j.skip_games.end()) != j.skip_games.end())
        { throw std::runtime_error("manifest job \"" + j.name + "\": duplicate entry in skip_games"); }
    }
    // Same spec string the CLI's --force-mulligan takes, through the SAME parser (see Job::fm_count).
    {
        const std::string fm = jspec.value("force_mulligan", std::string());
        if (!fm.empty()) { ParseForcedMulliganSpec(fm, j.fm_count, j.fm_bottom); }
    }
    j.legacy_passive_opponent_lands = jspec.value("legacy_passive_opponent_lands", false);
    // CONTROL-EFFECT INJECTION (docs/design/control-inject-harness.md). Both absent for every suite job.
    j.ctrl_inject = ctrlinject::Parse(jspec.value("ctrl_inject", std::string()));
    j.ctrl_record = jspec.value("ctrl_record", false);
    // BLOCKING (design 5.6.1): "ctrl_block": "none" | "rule" (+ "ctrl_attack": "hold" | "all") arms the declare-blockers step for the passive opponent's
    // creatures (the control deck's, in a control replay). Absent = off: no game of any other job ever blocks (Q11).
    {
        const std::string cb = jspec.value("ctrl_block", std::string());
        if (cb == "none") { j.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None); }
        else if (cb == "rule") { j.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::Rule); }
        else if (!cb.empty())
        { throw std::runtime_error("manifest job \"" + j.name + "\": ctrl_block must be \"none\" or \"rule\", not \"" + cb + "\""); }
        // The attacker's policy (Q10; design 5.6.1 step 4 revised): "hold" (the default: the clock rule) or "all"
        // (attack with everything: the upper bound), or "hold_old" (the superseded 2:1 rule: a measurement arm only).
        // Only with ctrl_block.
        const std::string ca = jspec.value("ctrl_attack", std::string());
        if (!ca.empty() && cb.empty())
        { throw std::runtime_error("manifest job \"" + j.name + "\": ctrl_attack needs ctrl_block"); }
        if (ca == "all") { j.ctrl_block |= ctrlblock::kAttackAll; }
        else if (ca == "hold_old") { j.ctrl_block |= ctrlblock::kAttackOld; }
        else if (!ca.empty() && ca != "hold")
        { throw std::runtime_error("manifest job \"" + j.name + "\": ctrl_attack must be \"hold\", \"all\" or \"hold_old\", not \"" + ca + "\""); }
        // "ctrl_block_enum": true -- the clairvoyant block sweep's jobs: the real game enumerates the candidate
        // declarations at every combat and logs their count (pure: the game played is the same without it).
        j.ctrl_block_enum = jspec.value("ctrl_block_enum", false);
        if (j.ctrl_block_enum && cb.empty())
        { throw std::runtime_error("manifest job \"" + j.name + "\": ctrl_block_enum needs ctrl_block"); }
    }
    // CONTROL-SCORING STAGE 2 (docs/design/control-inject-harness.md section 11): {"<card name>": ["<kind>", ...]}.
    // Only the names reach the engine (it does no classification); the kinds are the driver's record.
    if (jspec.contains("ctrl_log_cards"))
    {
        const auto& lc = jspec.at("ctrl_log_cards");
        if (!lc.is_object())
        { throw std::runtime_error("manifest job \"" + j.name + "\": ctrl_log_cards must be an object {\"<card>\": [kinds]}"); }
        for (auto it = lc.begin(); it != lc.end(); ++it)
        {
            if (!it.value().is_array())
            { throw std::runtime_error("manifest job \"" + j.name + "\": ctrl_log_cards \"" + it.key() + "\": kinds must be an array"); }
            j.ctrl_log_cards.push_back(it.key());
        }
    }
    j.legacy_shared_shuffle_ordinal = jspec.value("legacy_shared_shuffle_ordinal", false);
    j.depth               = jspec.value("depth", 0);
    j.budget_ms           = jspec.value("budget_ms", 0);
    j.sched_weight        = jspec.value("weight", 0);      // LPT priority override (see Job::sched_weight)
    j.max_turns           = jspec.value("max_turns", 8);   // global goldfish horizon; per-job override
    j.starting_life       = jspec.value("starting_life", -1);  // -1 => env => 20 (2HG uses 30)
    j.opponent_heads      = jspec.value("opponent_heads", -1); // -1 => env => 1  (2HG uses 2)
    // Shuffle salts (see core/GameSetup.h): -1 => env => 0. A salt ENSEMBLE -- the instrument that
    // separates a real effect from draw-order luck on any fetch/tutor-class lever -- is one cell per
    // (arm, salt), so carrying the salt per job is what keeps the ensemble in ONE pooled batch.
    j.shuffle_salt        = jspec.value("shuffle_salt", -1LL);
    j.shuffle_salt_search = jspec.value("shuffle_salt_search", -1LL);
    j.blind_salt          = jspec.value("blind_salt", -1LL);
    j.target_life         = jspec.value("target_life", -1);   // -1 => the starting life (gamesetup opponent_life)
    j.abandon_units       = jspec.value("abandon_units", 0LL);   // per-game ceiling; see Job::abandon_units
    j.abandon_k           = jspec.value("abandon_k", 0.0);       // ...or k x the cell's own median
    j.abandon_calib       = jspec.value("abandon_calib", 0);     //    over its first N games
    j.abandon_floor_units = jspec.value("abandon_floor_units", 0LL);  // ...never below this (absolute)

    // Per-job VALUE-LEAF ARM (see ai/ValueArm.h). Every key is optional and every default is the
    // "unset" sentinel, so a manifest that omits them all runs exactly as before.
    if (jspec.contains("value_model"))
    { j.arm.value_model = jspec["value_model"].get<bool>() ? 1 : 0; }
    if (jspec.contains("value_min_depth"))
    { j.arm.value_min_depth = jspec["value_min_depth"].get<int>(); }
    if (jspec.contains("ladder_value_leaf"))
    { j.arm.ladder_value_leaf = jspec["ladder_value_leaf"].get<bool>() ? 1 : 0; }
    if (jspec.contains("value_startgate_alpha"))
    { j.arm.startgate_alpha = jspec["value_startgate_alpha"].get<double>(); }
    // PATH-TO-TRUST arm (see ValueArm.h): both are process-wide statics, so carrying them per job is
    // what lets ONE pooled batch run the A/B instead of one invocation per arm.
    if (jspec.contains("esc_to_trust")) { j.arm.esc_to_trust = jspec["esc_to_trust"].get<bool>() ? 1 : 0; }
    if (jspec.contains("esc_single"))   { j.arm.esc_single   = jspec["esc_single"].get<bool>() ? 1 : 0; }
    if (jspec.contains("constant_alpha_relaxed")) { j.arm.constant_alpha_relaxed = jspec["constant_alpha_relaxed"].get<bool>() ? 1 : 0; }
    if (jspec.contains("constant_exhaust_mult")) { j.arm.constant_exhaust_mult = jspec["constant_exhaust_mult"].get<double>(); }
    if (jspec.contains("esc_single_reserve")) { const json& v = jspec["esc_single_reserve"]; j.arm.esc_single_reserve = v.is_number() ? v.get<int>() : (v.get<bool>() ? 1 : 0); }
    if (jspec.contains("esc_deck_r"))   { j.arm.esc_deck_r   = jspec["esc_deck_r"].get<double>(); }
    if (jspec.contains("esc_skip"))     { j.arm.esc_skip     = jspec["esc_skip"].get<bool>() ? 1 : 0; }
    if (jspec.contains("esc_skip_r"))   { j.arm.esc_skip_r   = jspec["esc_skip_r"].get<double>(); }
    if (jspec.contains("esc_skip_rv"))
    {
        for (const auto& v : jspec["esc_skip_rv"])
        {
            if (j.arm.esc_skip_rv_n >= static_cast<int>(j.arm.esc_skip_rv.size()))
            { throw std::runtime_error("manifest esc_skip_rv: more than 8 depths"); }
            j.arm.esc_skip_rv[static_cast<std::size_t>(j.arm.esc_skip_rv_n++)] = v.get<double>();
        }
    }
    if (jspec.contains("esc_skip_single")) { j.arm.esc_skip_single = jspec["esc_skip_single"].get<bool>() ? 1 : 0; }
    if (jspec.contains("esc_fresh_frac"))  { j.arm.esc_fresh_frac  = jspec["esc_fresh_frac"].get<double>(); }
    if (jspec.contains("esc_fresh_floor")) { j.arm.esc_fresh_floor = jspec["esc_fresh_floor"].get<bool>() ? 1 : 0; }
    if (jspec.contains("esc_fit_depth_cap")) { j.arm.esc_fit_depth_cap = jspec["esc_fit_depth_cap"].get<int>(); }
    if (jspec.contains("esc_depth_cap"))     { j.arm.esc_depth_cap     = jspec["esc_depth_cap"].get<int>(); }
    if (jspec.contains("esc_fit_lazy_r"))    { j.arm.esc_fit_lazy_r    = jspec["esc_fit_lazy_r"].get<bool>() ? 1 : 0; }
    if (jspec.contains("esc_fit_alpha"))     { j.arm.esc_fit_alpha     = jspec["esc_fit_alpha"].get<double>(); }
    if (jspec.contains("ladder_emulated")) { j.arm.ladder_emulated = jspec["ladder_emulated"].get<bool>() ? 1 : 0; }
    if (jspec.contains("ladder_emul_direct")) { j.arm.ladder_emul_direct = jspec["ladder_emul_direct"].get<bool>() ? 1 : 0; }
    if (jspec.contains("ladder_emul_commit_model")) { j.arm.ladder_emul_commit = jspec["ladder_emul_commit_model"].get<bool>() ? 1 : 0; }
    if (jspec.contains("ladder_emul_warm_none")) { j.arm.ladder_emul_warm_none = jspec["ladder_emul_warm_none"].get<bool>() ? 1 : 0; }
    if (jspec.contains("ladder_emul_margin")) { j.arm.ladder_emul_margin = jspec["ladder_emul_margin"].get<double>(); }
    if (jspec.contains("ladder_emul_hfirst")) { j.arm.ladder_emul_hfirst = jspec["ladder_emul_hfirst"].get<int>(); }
    if (jspec.contains("memo_win_orderfree")) { j.arm.memo_win_orderfree = jspec["memo_win_orderfree"].get<bool>() ? 1 : 0; }
    if (jspec.contains("of_wave"))            { j.arm.of_wave            = jspec["of_wave"].get<bool>() ? 1 : 0; }
    if (jspec.contains("of_wave_share"))      { j.arm.of_wave_share      = jspec["of_wave_share"].get<double>(); }
    if (jspec.contains("fs_horizon_exit"))    { j.arm.fs_horizon_exit    = jspec["fs_horizon_exit"].get<bool>() ? 1 : 0; }
    if (jspec.contains("memo_orderfree_verified_only")) { j.arm.memo_orderfree_verified_only = jspec["memo_orderfree_verified_only"].get<bool>() ? 1 : 0; }
    if (jspec.contains("fsl_split_keys"))     { j.arm.fsl_split_keys     = jspec["fsl_split_keys"].get<bool>() ? 1 : 0; }
    if (jspec.contains("trust_slack"))  { j.arm.trust_slack  = jspec["trust_slack"].get<double>(); }
    // Visits per charged unit for the greedy-walk charge (see ValueArm.h / GreedyChargeGuard). Paired
    // with "flags": {"MTG_SOLVE_CHARGE": true} -- the flag says WHETHER to charge, this says HOW MUCH,
    // and the sweep needs both varying inside one pool.
    if (jspec.contains("solve_charge_w")) { j.arm.solve_charge_w = jspec["solve_charge_w"].get<int>(); }
    if (jspec.contains("enum_charge_w"))  { j.arm.enum_charge_w  = jspec["enum_charge_w"].get<int>(); }
    if (jspec.contains("decision_priced_x")) { j.arm.decision_priced_x = jspec["decision_priced_x"].get<int>(); }
    if (jspec.contains("plan_priced_ledger_max_emits"))
    { j.arm.plan_priced_ledger_max_emits = jspec["plan_priced_ledger_max_emits"].get<int>(); }
    if (jspec.contains("priced_unit_ns")) { j.arm.priced_unit_ns = jspec["priced_unit_ns"].get<int>(); }
    if (jspec.contains("decision_priced_gate")) { j.arm.decision_priced_gate = jspec["decision_priced_gate"].get<bool>() ? 1 : 0; }
    if (jspec.contains("bp_priced_stop")) { j.arm.bp_priced_stop = jspec["bp_priced_stop"].get<bool>() ? 1 : 0; }
    if (jspec.contains("read_guard_kind")) { j.arm.read_guard_kind = jspec["read_guard_kind"].get<bool>() ? 1 : 0; }
    if (jspec.contains("sac_dup_fold")) { j.arm.sac_dup_fold = jspec["sac_dup_fold"].get<bool>() ? 1 : 0; }
    if (jspec.contains("dup_action_fold")) { j.arm.dup_action_fold = jspec["dup_action_fold"].get<bool>() ? 1 : 0; }
    if (jspec.contains("two_stage_fold_prefix"))
    { j.arm.two_stage_fold_prefix = jspec["two_stage_fold_prefix"].get<bool>() ? 1 : 0; }
    if (jspec.contains("aa_route_units")) { j.arm.aa_route_units = jspec["aa_route_units"].get<int>(); }
    if (jspec.contains("bp_chain_slot")) { j.arm.bp_chain_slot = jspec["bp_chain_slot"].get<int>(); }
    if (jspec.contains("cyclone_remand_max_mv"))
    { j.arm.cyclone_remand_max_mv = jspec["cyclone_remand_max_mv"].get<int>(); }
    if (jspec.contains("cyclone_remand_inert"))
    { j.arm.cyclone_remand_inert = jspec["cyclone_remand_inert"].get<int>(); }
    if (jspec.contains("leaf_greedy_from_depth")) { j.arm.leaf_greedy_from = jspec["leaf_greedy_from_depth"].get<int>(); }
    j.arm.value_profile   = jspec.value("value_profile", std::string());
    // "exhaustive_profile": "none" | <path>, "exhaustive_bottom": bool -- the per-job keep/bottom policy
    // (see Job::exh_profile). The env form of either would override or be overridden silently, and an
    // arm that is not what it claims to be is the one failure an A/B cannot show, so mixing them throws.
    j.exh_profile = jspec.value("exhaustive_profile", std::string());
    if (jspec.contains("exhaustive_bottom")) { j.exh_bottom = jspec["exhaustive_bottom"].get<bool>() ? 1 : 0; }
    {
        const char* ep = std::getenv("MTG_EXHAUSTIVE_PROFILE");
        const char* eb = std::getenv("MTG_EXHAUSTIVE_BOTTOM");
        if (!j.exh_profile.empty() && ep)
        { throw std::runtime_error("manifest job \"exhaustive_profile\" with MTG_EXHAUSTIVE_PROFILE also set -- use one"); }
        if (j.exh_bottom >= 0 && eb && *eb)
        { throw std::runtime_error("manifest job \"exhaustive_bottom\" with MTG_EXHAUSTIVE_BOTTOM also set -- use one"); }
    }
    // "flags": {"MTG_KE_ORDER": true, ...} -- per-job boolean lever overrides (see ai/HeuristicArm.h).
    // An UNKNOWN name throws rather than being ignored: a silently-dropped flag reads as "this arm was
    // measured" while the job actually ran the baseline, which is exactly how an A/B gets corrupted.
    // A side-B lever block belongs INSIDE the duel block ("duel": {"b_flags": ...}); at the job's top level it was silently
    // ignored, so a manifest's treatment arm ran as the control (found 2026-12-26). "a_flags" is no key at all: side A's
    // levers are the job's "flags". Refuse both rather than run the wrong arm.
    if (jspec.contains("b_flags") || jspec.contains("a_flags"))
    {
        throw std::runtime_error("manifest job \"" + j.name + "\": \"b_flags\" / \"a_flags\" are not job keys -- side A's "
                                 "levers are the job's \"flags\", side B's are \"duel\": {\"b_flags\": ...}");
    }
    if (jspec.contains("flags"))
    {
        if (!jspec["flags"].is_object())
        { throw std::runtime_error("manifest job \"flags\": must be an object of ENV_NAME -> bool"); }
        for (auto it = jspec["flags"].begin(); it != jspec["flags"].end(); ++it)
        {
            const int slot = heurarm::SlotOf(it.key().c_str());
            if (slot >= heurarm::COUNT)
            {
                throw std::runtime_error("manifest job \"flags\": \"" + it.key() +
                                         "\" is not a per-job overridable lever (see ai/HeuristicArm.h)");
            }
            j.flags[static_cast<std::size_t>(slot)] =
                static_cast<std::int8_t>(it.value().get<bool>() ? 1 : 0);
        }
    }
    // "deck_numbering": path to {"Card Name": [n1, n2, ...]}. Throws on a bad path/parse -- a
    // mis-specified numbering must fail loudly, never silently fall back to per-deck numbering
    // (that would read as "comparison mode on" while measuring unpaired arms).
    if (jspec.contains("deck_numbering"))
    {
        const std::string np = jspec["deck_numbering"].get<std::string>();
        std::ifstream nf(np);
        if (!nf) { throw std::runtime_error("manifest job \"deck_numbering\": cannot open " + np); }
        nlohmann::json nj; nf >> nj;
        for (auto it = nj.begin(); it != nj.end(); ++it)
        { j.numbering[it.key()] = it.value().get<std::vector<int>>(); }
        if (j.numbering.empty())
        { throw std::runtime_error("manifest job \"deck_numbering\": empty map in " + np); }
    }
    j.cell                = jspec.value("cell", std::string());
    j.row                 = jspec.value("row", std::string());   // mean-rule judgment key; see Job::row
    // Note: lookahead bottoming is no longer a manifest field -- the engine derives it
    // from depth (on iff depth>0). A stale "lookahead_bottoming" key is simply ignored.

    // Profile: explicit "profile" path, else auto-detect deckname.profile.json
    // (mirrors the single-run mtg.exe behaviour exactly). The full profile is NOT stored on the job --
    // only its path (the worker loads it lazily via the shared LRU cache). We load it once here, through
    // the same cache, to resolve play settings; that resident copy is
    // released at the end of this function (or evicted later) rather than retained per job.
    std::filesystem::path profile_path;
    if (jspec.contains("profile"))
    {
        profile_path = jspec["profile"].get<std::string>();
    }
    else
    {
        profile_path = deck_path.parent_path()
                     / (deck_path.stem().string() + ".profile.json");
    }
    j.profile_path = profile_path.string();
    std::shared_ptr<const MulliganProfile> prof = cache.get(j.profile_path, j.arm.value_profile, j.exh_profile, j.exh_bottom);

    // Resolve the effective play settings from the manifest's explicit depth/budget + the deck's value_play.
    // A case that OMITS depth falls to value_play, or -- with no enabled model -- the built-in default depth
    // (d5), NEVER greedy depth 0 (so a model-less "d5" case that pins only budget_ms actually searches at 5,
    // not 0). A case that pins depth uses it verbatim (byte-identical). ParseJob throwing aborts loudly.
    {
        const bool depth_given  = jspec.contains("depth");
        const bool budget_given = jspec.contains("budget_ms");
        const bool ignore_play  = jspec.value("ignore_play_profile", false);
        PlaySettings ps = ResolvePlaySettings(*prof,
                                              depth_given  ? j.depth     : -1,
                                              budget_given ? j.budget_ms : -1,
                                              ignore_play);
        j.depth     = ps.depth;
        j.budget_ms = ps.budget_ms;
        std::cerr << "[play] " << j.name << " depth=" << ps.depth << " budget=" << ps.budget_ms
                  << "ms source=" << ps.source
                  // Which archetype's heuristics this job runs under. Detection is by card params, so
                  // an edited decklist can cross a signature and silently change provider between two
                  // arms of a comparison -- the one asymmetry a shared apparatus cannot absorb.
                  // Under MTG_PROVIDER_DECK the effective provider is pinned to the base deck's;
                  // detection still runs on THIS job's list so a crossing is reported, not routed.
                  << " provider=" << SelectDecisionProvider(j.deck).Name();
        const DecisionProvider& det = DetectDecisionProvider(j.deck);
        if (&det != &SelectDecisionProvider(j.deck))
        {
            std::cerr << " provider_detected=" << det.Name() << " (pinned via MTG_PROVIDER_DECK)";
        }
        std::cerr << "\n";
        // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h, USER 2026-11-20): a job whose deck holds a
        // registered card its provider has no policy for runs the engine's searched default, and gets ONE RED-FLAG
        // stderr line per job here (after the [play] line, so the provider in force is on record).
        // Under the JOB'S ARM (a per-job policy lever such as MTG_KN_ETBDIG_RANK decides the provider's answer).
        const heurarm::Arm saved_arm = heurarm::t_arm;
        heurarm::t_arm = j.flags;
        WarnRequiredHeuristics(j.deck, SelectDecisionProvider(j.deck), j.name);
        heurarm::t_arm = saved_arm;
    }

    // Evaluated UNDER THE JOB'S ARM: DeckUsesSecondMain reads heurarm levers (EDF_M2), and this
    // parse-time precompute runs before the worker installs t_arm -- without the swap an m2 lever
    // set per-job in the manifest is silently OFF for the whole job (found 2026-09-08, the first
    // EDF_M2 A/B measured off-vs-off).
    {
        const heurarm::Arm saved = heurarm::t_arm;
        heurarm::t_arm = j.flags;
        j.second_main = GoldFishRunner::DeckUsesSecondMain(j.deck);
        heurarm::t_arm = saved;
    }
    // DUEL block (side B). Its depth / budget resolve from SIDE B's OWN profile exactly as side A's do (an omitted
    // depth / budget_ms falls to B's value_play), so B plays at its shipped setting, the one its control-mode baseline
    // game was played at.
    if (jspec.contains("duel"))
    {
        const json& dj = jspec["duel"];
        if (!dj.is_object() || !dj.contains("deck") || !dj.contains("seed"))
        { throw std::runtime_error("manifest job \"" + j.name + "\": duel needs an object with \"deck\" and \"seed\""); }
        Job::DuelSpec ds;
        const std::filesystem::path bdeck = dj["deck"].get<std::string>();
        ds.deck = DeckLoader::LoadFromFile(bdeck);
        ds.deck_path = bdeck.lexically_normal().string();
        std::filesystem::path bprof = dj.value("profile", std::string());
        if (bprof.empty()) { bprof = bdeck.parent_path() / (bdeck.stem().string() + ".profile.json"); }
        ds.profile_path = bprof.string();
        ds.exh_profile = dj.value("exh_profile", std::string());
        {
            const std::shared_ptr<const MulliganProfile> bp = cache.get(ds.profile_path, std::string(), ds.exh_profile);   // load + validate at parse
            const PlaySettings bps = ResolvePlaySettings(*bp, dj.contains("depth") ? dj["depth"].get<int>() : -1,
                                                         dj.contains("budget_ms") ? dj["budget_ms"].get<int>() : -1,
                                                         dj.value("ignore_play_profile",
                                                                  jspec.value("ignore_play_profile", false)));
            ds.depth     = bps.depth;
            ds.budget_ms = bps.budget_ms;
            std::cerr << "[play] " << j.name << ":B depth=" << bps.depth << " budget=" << bps.budget_ms
                      << "ms source=" << bps.source << " provider=" << SelectDecisionProvider(ds.deck).Name() << "\n";
        }
        ds.seed      = dj["seed"].get<uint64_t>();
        ds.game_index = dj.value("game_index", -1);
        auto blocks = [&](const std::string& v)
        {
            if (v == "searched") { return duel::Blocks::Searched; }
            if (v == "rule")     { return duel::Blocks::Rule; }
            if (v == "none")     { return duel::Blocks::None; }
            throw std::runtime_error("manifest job \"" + j.name + "\": duel blocks must be searched / rule / none, not \"" + v + "\"");
        };
        auto channel = [&](const std::string& v)
        {
            if (v == "full")   { return duel::Channel::Full; }
            if (v == "damage") { return duel::Channel::Damage; }
            throw std::runtime_error("manifest job \"" + j.name + "\": duel channel must be full / damage, not \"" + v + "\"");
        };
        const std::string bl = dj.value("blocks", std::string("searched"));
        const std::string ch = dj.value("channel", std::string("full"));
        ds.a_blocks  = blocks(dj.value("a_blocks", bl));
        ds.b_blocks  = blocks(dj.value("b_blocks", bl));
        ds.a_channel = channel(dj.value("a_channel", ch));
        ds.b_channel = channel(dj.value("b_channel", ch));
        auto life = [&](const std::string& v)
        {
            if (v == "real")  { return false; }
            if (v == "taken") { return true; }
            throw std::runtime_error("manifest job \"" + j.name + "\": duel life must be real / taken, not \"" + v + "\"");
        };
        ds.a_life_taken = life(dj.value("a_life", std::string("real")));
        ds.b_life_taken = life(dj.value("b_life", std::string("real")));
        ds.log = dj.value("log", false);
        ds.share_mulligan = dj.value("share_mulligan", true);
        {
            const std::string pr = dj.value("proc", std::string("inproc"));
            if (pr != "inproc" && pr != "split" && pr != "peer" && pr != "peer_f" && pr != "peer_b" && pr != "peer_fb")
            {
                throw std::runtime_error("manifest job \"" + j.name
                                         + "\": duel proc must be inproc / split / peer / peer_f / peer_b / peer_fb, not \"" + pr + "\"");
            }
            ds.split = pr == "split";
            ds.fc_diag = dj.value("fc_diag", 0);
            ds.scorer_lib_off = dj.value("scorer_lib", std::string("on")) == "off";
            if (pr.rfind("peer", 0) == 0)
            { ds.peer = 1 + (pr.find('f', 5) != std::string::npos ? 1 : 0) + (pr.find('b', 5) != std::string::npos ? 2 : 0); }
        }
        auto race = [&](const std::string& v)
        {
            if (v == "on")  { return true; }
            if (v == "off") { return false; }
            throw std::runtime_error("manifest job \"" + j.name + "\": duel race must be on / off, not \"" + v + "\"");
        };
        const std::string rc = dj.value("race", std::string("on"));
        ds.a_race = race(dj.value("a_race", rc));
        ds.b_race = race(dj.value("b_race", rc));
        auto two = [&](const char* key, const char* on, const char* off, const char* def, bool& a, bool& b)
        {
            auto parse = [&](const std::string& v)
            {
                if (v == on)  { return true; }
                if (v == off) { return false; }
                throw std::runtime_error("manifest job \"" + j.name + "\": duel " + key + " must be " + on + " / " + off
                                         + ", not \"" + v + "\"");
            };
            const std::string all = dj.value(key, std::string(def));
            a = parse(dj.value(std::string("a_") + key, all));
            b = parse(dj.value(std::string("b_") + key, all));
        };
        two("land_life", "searched", "rule", "searched", ds.a_land_life, ds.b_land_life);
        two("vexing", "defender", "rule", "defender", ds.a_vexing, ds.b_vexing);
        two("gifts", "searched", "model", "searched", ds.a_gifts, ds.b_gifts);
        two("block_prune", "on", "off", "off", ds.a_block_prune, ds.b_block_prune);
        two("respond", "on", "off", "on", ds.a_respond, ds.b_respond);
        // NON-CLAIRVOYANT DUELS (USER 2026-12-10, docs/design/duel-nc.md): each side's decisions never read its own
        // library order. Default ON; MTG_DUEL_NC=0 flips the default (the clairvoyant A/B arm is "nc": "off").
        two("nc", "on", "off", EnvOn("MTG_DUEL_NC", true) ? "on" : "off", ds.a_nc, ds.b_nc);
        two("nc_known", "on", "off", "on", ds.a_nc_known, ds.b_nc_known);   // duel-nc.md 7.5 (the A/B control arm: "off")
        two("develop", "on", "off", "on", ds.a_develop, ds.b_develop);
        two("develop_alt", "on", "off", "on", ds.a_develop_alt, ds.b_develop_alt);
        two("pitch_res", "on", "off", "off", ds.a_pitch_res, ds.b_pitch_res);
        two("fov_ties", "race", "full", "race", ds.a_fov_race, ds.b_fov_race);
        {
            // DUEL PROVIDER (duel-provider.md B.1 / B.3; WP11): each side's duel class, constructed with the OPPONENT
            // PROFILE derived from the other side's decklist. Side A's goldfish provider honours MTG_PROVIDER_DECK (the
            // job's own deck, as for every solo job); side B's is DETECTED from its own list, never the pin.
            bool a_duel = true, b_duel = true;
            two("provider", "duel", "goldfish", "duel", a_duel, b_duel);
            const DecisionProvider& a_gold = SelectDecisionProvider(j.deck);
            const DecisionProvider& b_gold = DetectDecisionProvider(ds.deck);
            duelprov::OpponentProfile a_opp, b_opp;   // A's view of B, B's view of A
            // LIFE DANGER (ai/duel/LifeDanger.h): A's curve describes B's deck and B's describes A's. "a_danger" /
            // "b_danger" name a file ("none" = the built-in default); unset = `<stem>.lifedanger.json` beside the
            // OPPONENT's profile when it exists. Read only behind MTG_DUEL_COLOUR_NEED / MTG_DUEL_LIFE_LEAF (default off).
            auto danger = [&](const char* key, const std::string& opp_profile) -> const duelprov::LifeDanger*
            {
                const std::string v = dj.value(key, std::string());
                if (v == "none") { return nullptr; }
                if (!v.empty())
                {
                    const duelprov::LifeDanger* d = duelprov::LoadLifeDanger(v);
                    if (d == nullptr) { throw std::runtime_error("manifest job \"" + j.name + "\": duel " + key + " file not found: " + v); }
                    return d;
                }
                return duelprov::LoadLifeDanger(duelprov::LifeDangerPathBeside(opp_profile));
            };
            const duelprov::LifeDanger* a_danger = danger("a_danger", ds.profile_path);
            const duelprov::LifeDanger* b_danger = danger("b_danger", j.profile_path);
            const DecisionProvider& a_sel = duelprov::SelectDuelProvider(a_gold, ds.deck, b_gold, &a_opp, a_danger);
            const DecisionProvider& b_sel = duelprov::SelectDuelProvider(b_gold, j.deck, a_gold, &b_opp, b_danger);
            if (a_duel) { ds.a_prov = &a_sel; }
            if (b_duel) { ds.b_prov = &b_sel; }
            auto nm = [](const DecisionProvider* p) { return p == nullptr ? "goldfish" : p->DuelName() ? p->DuelName() : p->Name(); };
            std::cerr << "[duel-prov] " << j.name << " A=" << nm(ds.a_prov) << " sees_B{" << a_opp.Describe() << "} B="
                      << nm(ds.b_prov) << " sees_A{" << b_opp.Describe() << "}\n";
        }
        {
            auto fetch_mode = [&](const std::string& v)
            {
                if (v == "searched") { return 0; }
                if (v == "top1")     { return 1; }
                if (v == "basic")    { return 2; }
                if (v == "ruled")    { return 3; }   // WP21: the USER's fetch ruling (2026-12-06), the default
                throw std::runtime_error("manifest job \"" + j.name + "\": duel fetch must be ruled / searched / top1 / basic, not \""
                                         + v + "\"");
            };
            const std::string all = dj.value("fetch", std::string("ruled"));
            ds.a_fetch = fetch_mode(dj.value("a_fetch", all));
            ds.b_fetch = fetch_mode(dj.value("b_fetch", all));
        }
        {
            auto ee_tutor = [&](const std::string& v)
            {
                if (v == "off")   { return 0; }
                if (v == "after") { return 1; }
                if (v == "ahead") { return 2; }
                throw std::runtime_error("manifest job \"" + j.name + "\": duel ee_tutor must be off / after / ahead, not \""
                                         + v + "\"");
            };
            const std::string all = dj.value("ee_tutor", std::string("off"));
            ds.a_ee_tutor = ee_tutor(dj.value("a_ee_tutor", all));
            ds.b_ee_tutor = ee_tutor(dj.value("b_ee_tutor", all));
        }
        // The USER's EE cast order is ADOPTED for EE duels (USER 2026-12-22, Q1): "draft" is the default, "generic" the A/B
        // control arm. Inert for every other deck (only EnchantedEveningProvider reads it).
        two("ee_cast", "draft", "generic", "draft", ds.a_ee_cast, ds.b_ee_cast);
        ds.a_turn_budget_ms = dj.value("a_turn_budget_ms", -1);
        ds.b_turn_budget_ms = dj.value("b_turn_budget_ms", -1);
        ds.a_start_life = dj.value("a_start_life", -1);
        ds.stop_after_round = dj.value("stop_after_round", 0);
        ds.b_start_life = dj.value("b_start_life", -1);
        if (ds.a_start_life == 0 || ds.b_start_life == 0 || ds.a_start_life < -1 || ds.b_start_life < -1)
        { throw std::runtime_error("manifest job \"" + j.name + "\": duel a_start_life / b_start_life must be > 0 (or omitted)"); }
        ds.a_force_mull = dj.value("a_force_mulligan", std::string());
        ds.b_force_mull = dj.value("b_force_mulligan", std::string());
        for (const std::string* fm : { &ds.a_force_mull, &ds.b_force_mull })
        {
            if (fm->empty()) { continue; }
            int cnt = -1;
            std::vector<int> bot;
            try { ParseForcedMulliganSpec(*fm, cnt, bot); } catch (const std::exception&) { cnt = -1; }
            if (cnt < 0 || cnt > 7 || static_cast<int>(bot.size()) != cnt)
            { throw std::runtime_error("manifest job \"" + j.name + "\": duel a_force_mulligan / b_force_mulligan must be \"<count>:<count card numbers>\" (got \"" + *fm + "\")"); }
        }
        // "b_flags" is the ONE side-B lever key. An older WP-A build (ac2f001ea, never landed) spelled it
        // "duel": {"flags"}; a manifest written for it would otherwise run side B on its env defaults without a word,
        // i.e. the control arm silently played as the treatment. Refuse it.
        if (dj.contains("flags"))
        {
            throw std::runtime_error("manifest job \"" + j.name
                                     + "\": duel \"flags\" is not a key; side B's lever overrides are duel \"b_flags\"");
        }
        if (dj.contains("b_flags"))
        {
            if (!dj["b_flags"].is_object())
            { throw std::runtime_error("manifest job \"" + j.name + "\": duel \"b_flags\" must be an object of ENV_NAME -> bool"); }
            for (auto it = dj["b_flags"].begin(); it != dj["b_flags"].end(); ++it)
            {
                const int slot = heurarm::SlotOf(it.key().c_str());
                if (slot >= heurarm::COUNT)
                {
                    throw std::runtime_error("manifest job \"" + j.name + "\": duel \"b_flags\": \"" + it.key()
                                             + "\" is not a per-job overridable lever (see ai/HeuristicArm.h)");
                }
                ds.b_flags[static_cast<std::size_t>(slot)] = static_cast<std::int8_t>(it.value().get<bool>() ? 1 : 0);
            }
            for (int k = 0; k < heurarm::COUNT; ++k)
            {
                if (ds.b_flags[static_cast<std::size_t>(k)] >= 0)
                { ds.b_flags_key += std::to_string(k) + "=" + std::to_string(ds.b_flags[static_cast<std::size_t>(k)]) + ","; }
            }
        }
        // Side B's goldfish main-2 answer, evaluated UNDER B's ARM (its "b_flags"), as side A's is under the job's (above):
        // DeckUsesSecondMain reads heurarm levers (MTG_FORCE_USES_M2, ...). It used to be computed before "b_flags" was
        // parsed and under no arm, so a B-side m2 lever was silently ignored while SetupGame (on B's thread, B's arm)
        // stamped the other answer on B's state (found 2026-12-26 with the duel main-2 work). Unset b_flags: unchanged.
        {
            const heurarm::Arm saved = heurarm::t_arm;
            heurarm::t_arm = ds.b_flags;
            ds.second_main = GoldFishRunner::DeckUsesSecondMain(ds.deck);
            heurarm::t_arm = saved;
        }
        ds.develop_turns = dj.value("develop_turns", 3);
        if (ds.develop_turns < 1 || ds.develop_turns > 10)
        { throw std::runtime_error("manifest job \"" + j.name + "\": duel develop_turns must be 1..10"); }
        ds.a_develop_turns = dj.value("a_develop_turns", -1);
        ds.b_develop_turns = dj.value("b_develop_turns", -1);
        for (const int dt : { ds.a_develop_turns, ds.b_develop_turns })
        {
            if (dt != -1 && (dt < 1 || dt > 10))
            { throw std::runtime_error("manifest job \"" + j.name + "\": duel a_/b_develop_turns must be 1..10"); }
        }
        ds.fov_window_turns = dj.value("fov_window_turns", duel::kFovTurnsDefault);
        if (ds.fov_window_turns < 1 || ds.fov_window_turns > 10)
        { throw std::runtime_error("manifest job \"" + j.name + "\": duel fov_window_turns must be 1..10"); }
        {
            const std::string close = dj.value("fov_window_close", std::string("ee"));
            if (close != "ee" && close != "opp")
            { throw std::runtime_error("manifest job \"" + j.name + "\": duel fov_window_close must be ee / opp, not \"" + close + "\""); }
            ds.fov_close_opp = close == "opp";
        }
        // K JOINT SAMPLES PER NC DECISION (src/ai/NcK.h, docs/design/duel-nc.md section 7): both sides decide their
        // main-phase root plan on the expected outcome over K joint samples of everything hidden. Default duel::kDefaultNcK
        // = 8 (the USER's choice, 2026-12-16; K = 1 is the single-sample engine); MTG_DUEL_NC_K sets the default. A response window's determinisations follow it unless the
        // manifest names "fov_window_k": both sides' engines use the same K everywhere they sample.
        ds.nc_k = dj.value("nc_k", std::max(1, EnvInt("MTG_DUEL_NC_K", duel::kDefaultNcK)));
        if (ds.nc_k < 1 || ds.nc_k > 16)
        { throw std::runtime_error("manifest job \"" + j.name + "\": duel nc_k must be 1..16"); }
        ds.fov_window_k = dj.value("fov_window_k", std::min(ds.nc_k, duel::kFovKMax));
        if (ds.fov_window_k < 1 || ds.fov_window_k > duel::kFovKMax)
        { throw std::runtime_error("manifest job \"" + j.name + "\": duel fov_window_k must be 1.." + std::to_string(duel::kFovKMax)); }
        // One side's K ("a_nc_k" / "b_nc_k"; an attribution arm: K for Enchanted Evening only vs the opponent only). Unset =
        // "nc_k". A side's window K then follows its own K unless "fov_window_k" is named.
        ds.a_nc_k = dj.value("a_nc_k", ds.nc_k);
        ds.b_nc_k = dj.value("b_nc_k", ds.nc_k);
        if (ds.a_nc_k < 1 || ds.a_nc_k > 16 || ds.b_nc_k < 1 || ds.b_nc_k > 16)
        { throw std::runtime_error("manifest job \"" + j.name + "\": duel a_nc_k / b_nc_k must be 1..16"); }
        ds.a_fov_k = dj.contains("fov_window_k") ? ds.fov_window_k : std::min(ds.a_nc_k, duel::kFovKMax);
        ds.b_fov_k = dj.contains("fov_window_k") ? ds.fov_window_k : std::min(ds.b_nc_k, duel::kFovKMax);
        // START PERMANENTS (duel-nc.md 7.8, the Telepathy information test): card names each side controls from its
        // first turn, outside its deck ("start_perms" for both sides, "a_start_perms" / "b_start_perms" per side).
        auto perms = [&](const char* key, std::vector<std::string>& out)
        {
            if (!dj.contains(key)) { return; }
            if (!dj[key].is_array())
            { throw std::runtime_error("manifest job \"" + j.name + "\": duel " + key + " must be an array of card names"); }
            out.clear();
            for (const json& n : dj[key])
            {
                const std::string nm = n.get<std::string>();
                if (CardDatabase::Instance().Lookup(nm) == nullptr)
                { throw std::runtime_error("manifest job \"" + j.name + "\": duel " + key + ": no card named \"" + nm + "\""); }
                out.push_back(nm);
            }
        };
        perms("start_perms", ds.a_start_perms);
        perms("start_perms", ds.b_start_perms);
        perms("a_start_perms", ds.a_start_perms);
        perms("b_start_perms", ds.b_start_perms);
        if (j.max_turns == 8 && !jspec.contains("max_turns")) { j.max_turns = 15; }   // the duel's horizon (plan 3.7)
        // DPE (Job::Dpe; measurement only). "trace": the [dpe-ht] position line per half-turn (the locate run);
        // "half" + "redraw" (+ "decider", "keep_top", "arm", "cont", "shortcut", "dec_depth", "dec_budget_ms"): one
        // re-drawn continuation of both arms from the start of that half-turn (the [dpe] line).
        if (dj.contains("dpe"))
        {
            const json& pj = dj["dpe"];
            if (!pj.is_object()) { throw std::runtime_error("manifest job \"" + j.name + "\": duel dpe must be an object"); }
            if (ds.split || ds.peer > 0)
            { throw std::runtime_error("manifest job \"" + j.name + "\": duel dpe runs in-process only (proc inproc)"); }
            Job::Dpe d;
            d.ctl.trace = pj.value("trace", false);
            d.ctl.half = pj.value("half", -1);
            d.ctl.redraw = pj.value("redraw", static_cast<std::uint64_t>(0));
            d.ctl.redraw_other = pj.value("redraw_other", static_cast<std::uint64_t>(0));
            const std::string dec = pj.value("decider", std::string("a"));
            if (dec != "a" && dec != "b") { throw std::runtime_error("manifest job \"" + j.name + "\": duel dpe decider must be a / b"); }
            d.ctl.decider = dec == "b" ? 1 : 0;
            d.ctl.keep_top = pj.value("keep_top", 0);
            d.ctl.dec_depth = pj.value("dec_depth", -1);
            d.ctl.dec_budget_ms = pj.value("dec_budget_ms", -1);
            d.shortcut = pj.value("shortcut", true);
            d.arm_redraw = pj.value("arm_redraw", static_cast<std::uint64_t>(0));
            auto sub = [&](const char* key) -> std::shared_ptr<const Job>
            {
                if (!pj.contains(key)) { return nullptr; }
                const json& sj = pj[key];
                if (!sj.is_object() || !sj.contains("duel") || (sj["duel"].is_object() && sj["duel"].contains("dpe")))
                { throw std::runtime_error("manifest job \"" + j.name + "\": duel dpe " + key + " must be a duel job without dpe"); }
                return std::make_shared<const Job>(ParseJob(sj, cache));
            };
            d.arm = sub("arm");
            d.cont = sub("cont");
            if ((d.arm || d.cont) && d.ctl.half < 0)
            { throw std::runtime_error("manifest job \"" + j.name + "\": duel dpe arm / cont need a half"); }
            j.dpe = std::move(d);
        }
        j.duel = std::move(ds);
    }
    {
        // Keys that do not change how any single game plays: the chunk geometry (a record carries
        // its own gi and seed), scheduling, condemnation grouping, and the per-game ceiling (checked
        // per record). Everything else -- depth, budget, profile, flags, arms -- stays in. nlohmann's
        // default object is key-sorted, so dump() is canonical.
        static const char* const kNonPlay[] = {
            "name", "games", "game_index", "seed", "skip_games", "weight", "cell", "row",
            "same_seed_inflight", "abandon_units", "abandon_k", "abandon_calib", "abandon_floor_units"};
        json spec = jspec;
        if (spec.is_object()) { for (const char* k : kNonPlay) { spec.erase(k); } }
        uint64_t h = batchpartial::Fnv1a(spec.dump());
        if (j.duel && j.duel->share_mulligan && spec.is_object())
        {
            json a = spec;
            a.erase("duel");
            a.erase("ctrl_log_cards");
            // The provider is outside the dump ("duel" is erased), so it is appended (duel-provider.md B.3 trap).
            j.duel_mull_key_a = "A|" + a.dump() + "|prov="
                              + (j.duel->a_prov != nullptr ? j.duel->a_prov->DuelMulliganKey() : std::string("goldfish"));
        }
        // Every FILE the entry names (deck, profile, value_profile, ...) by size + mtime as well as by
        // path, so a model regenerated in place between a kill and its resume cannot lend the old
        // games to the new one. Conservative by design: a touched file only costs a replay.
        std::vector<std::string> paths;
        std::function<void(const json&)> walk = [&](const json& v)
        {
            if (v.is_string())
            {
                const std::string& sv = v.get_ref<const std::string&>();
                std::error_code fec;
                if (!sv.empty() && sv.size() < 4096 && std::filesystem::is_regular_file(sv, fec)) { paths.push_back(sv); }
            }
            else if (v.is_structured()) { for (const json& c : v) { walk(c); } }
        };
        walk(spec);
        for (const std::string& fp : paths)
        {
            std::error_code e1, e2;
            const auto sz = std::filesystem::file_size(fp, e1);
            const auto mt = std::filesystem::last_write_time(fp, e2).time_since_epoch().count();
            h = batchpartial::Fnv1a(fp + "|" + std::to_string(e1 ? 0 : sz) + "|"
                                    + std::to_string(e2 ? 0LL : static_cast<long long>(mt)) + "\n", h);
        }
        j.spec_hash = h;
    }
    return j;
}

// ------------------------------------------------------------------ PER-GAME PARTIAL RESULTS
// See runner/BatchPartial.h for the why and the file format. This is the BatchRunner half: the job
// identity, the per-game append, and the resume-time read / re-persist / cleanup.

// MTG_* variables that cannot change how a game plays: reporting, memory guards, build plumbing and
// this feature's own switch. Every OTHER MTG_* variable is part of the identity, so an A/B arm that
// differs only by environment can never resume from the other arm's games. Deliberately short: an
// entry missing here costs a replay, a wrong entry here would cost a wrong result.
bool PartialEnvIgnored(const std::string& name)
{
    static const char* const kIgnore[] = {
        "MTG_BATCH_HEARTBEAT", "MTG_SLOW_GAME_MS", "MTG_SLOW_GAME_LOG", "MTG_RSS_CAP_GB",
        "MTG_DUMP_UNITS", "MTG_BATCH_PARTIAL", "MTG_PGO", "MTG_BUILD_JOBS", "MTG_JOURNAL_BACKUP_S",
        "MTG_JOBSERVER"};
    for (const char* k : kIgnore) { if (name == k) { return true; } }
    return false;
}

uint64_t HashFileContent(const std::filesystem::path& p, uint64_t h, bool& ok)
{
    std::ifstream in(p, std::ios::binary);
    if (!in) { ok = false; return batchpartial::Fnv1a("unreadable:" + p.string(), h); }
    std::vector<char> buf(1 << 20);
    while (in)
    {
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        const std::streamsize n = in.gcount();
        if (n > 0) { h = batchpartial::Fnv1a(buf.data(), static_cast<std::size_t>(n), h); }
    }
    return h;
}

// size + mtime of a file, or of every regular file directly inside a directory. A deck's profile
// directory holds every sibling model the engine resolves off the profile (value sidecar, keep table),
// and their PRESENCE alone changes play, so an adoption between the kill and the resume must not let
// the old games through. mtime makes this conservative (a checkout that rewrites identical bytes
// forces a replay), which is the safe direction.
uint64_t HashStat(const std::filesystem::path& p, uint64_t h)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    auto one = [](const fs::path& f, uint64_t hh)
    {
        std::error_code e2, e3;
        const auto sz = fs::file_size(f, e2);
        const auto mt = fs::last_write_time(f, e3).time_since_epoch().count();
        const std::string s = f.filename().string() + "|" + std::to_string(e2 ? 0 : sz) + "|"
                            + std::to_string(e3 ? 0LL : static_cast<long long>(mt)) + "\n";
        return batchpartial::Fnv1a(s, hh);
    };
    if (fs::is_directory(p, ec))
    {
        std::vector<fs::path> files;
        for (fs::directory_iterator it(p, ec), end; !ec && it != end; it.increment(ec))
        {
            std::error_code e4;
            if (it->is_regular_file(e4)) { files.push_back(it->path()); }
        }
        std::sort(files.begin(), files.end());
        for (const fs::path& f : files) { h = one(f, h); }
        return h;
    }
    return one(p, h);
}

// (job identity, global gi, game seed, ceiling limit, ceiling rel): one recorded game under one ceiling.
using PartialKey = std::tuple<uint64_t, int, uint64_t, long long, std::string>;

class PartialStore
{
public:
    PartialStore(const BatchRunner::PersistOptions& opt, const std::vector<Job>& jobs, bool streaming)
        : dir_(opt.dir), jobs_(jobs)
    {
        // OPT-IN by --resume: only a caller that declares itself RESUMABLE (it passes --resume on
        // every run, the first included) reads and writes partials. Every other caller -- the
        // regression harness, deck_compare, mullgen, an ad-hoc batch -- is left exactly as before:
        // no per-game write, no stale-file sweep. Their game-log dirs often sit on the 9p host mount,
        // where a flush per game is new steady write traffic (docs/design/repo-mount-failures.md) for
        // a run that can never be resumed anyway. MTG_BATCH_PARTIAL=0 disables the WRITING of a
        // resumable run too (DEFAULT ON); its --resume still reads what is there.
        static const bool s_write = EnvOn("MTG_BATCH_PARTIAL", true);
        active_ = !dir_.empty() && streaming && opt.resume;
        write_  = active_ && s_write;
        resume_ = active_;
        if (!active_) { return; }
        std::error_code ec;
        std::filesystem::create_directories(dir_, ec);
        // BASE IDENTITY: the identity files' content (the binary, cards.json) and the environment.
        uint64_t base = batchpartial::Fnv1a("mtg-batch-partial-id v1");
        bool identity_ok = true;
        for (const std::filesystem::path& f : opt.identity_files) { base = HashFileContent(f, base, identity_ok); }
        if (resume_ && !identity_ok)
        {
            // Without the binary's (or cards.json's) bytes the identity cannot tell two engines apart,
            // so nothing may be reused. The run still writes its own partials.
            std::fprintf(stderr, "[batch-partial] WARNING: an identity file is unreadable -- --resume reuses "
                                 "NOTHING this run (every game is played)\n");
            resume_ = false;
        }
        std::vector<std::string> env;
        for (char** e = MTG_ENVIRON; e != nullptr && *e != nullptr; ++e)
        {
            const std::string kv(*e);
            if (kv.rfind("MTG_", 0) != 0) { continue; }
            if (PartialEnvIgnored(kv.substr(0, kv.find('=')))) { continue; }
            env.push_back(kv);
        }
        std::sort(env.begin(), env.end());
        for (const std::string& kv : env) { base = batchpartial::Fnv1a(kv + "\n", base); }
        // PER JOB: the play-relevant manifest entry, the deck file and the profile's directory.
        std::unordered_map<std::string, uint64_t> stat_cache;
        auto stat_of = [&](const std::filesystem::path& p)
        {
            const std::string key = p.lexically_normal().string();
            auto it = stat_cache.find(key);
            if (it != stat_cache.end()) { return it->second; }
            const uint64_t v = HashStat(p, batchpartial::kFnvBasis);
            stat_cache.emplace(key, v);
            return v;
        };
        id_.resize(jobs.size());
        rel_.resize(jobs.size());
        files_ = std::vector<JobFile>(jobs.size());
        for (std::size_t j = 0; j < jobs.size(); ++j)
        {
            const Job& jb = jobs[j];
            uint64_t h = batchpartial::Fnv1a(&jb.spec_hash, sizeof(jb.spec_hash), base);
            const uint64_t ds = stat_of(jb.deck_path);
            h = batchpartial::Fnv1a(&ds, sizeof(ds), h);
            if (!jb.profile_path.empty())
            {
                std::filesystem::path pd = std::filesystem::path(jb.profile_path).parent_path();
                if (pd.empty()) { pd = "."; }
                const uint64_t ps = stat_of(pd);
                h = batchpartial::Fnv1a(&ps, sizeof(ps), h);
            }
            id_[j]  = h;
            rel_[j] = batchpartial::RelSignature(jb.abandon_k, jb.abandon_calib, jb.abandon_floor_units);
            by_name_.emplace(jb.name, j);
        }
        Load();
    }

    bool Writing() const { return write_; }
    const std::string& Rel(std::size_t j) const { return rel_[j]; }
    template <typename Pred>
    const batchpartial::Record* Find(std::size_t j, int gi, uint64_t seed, Pred accept) const
    { return resume_ ? index_.Find(id_[j], gi, seed, accept) : nullptr; }
    void Claim(std::size_t j, const batchpartial::Record& r)
    {
        claimed_.insert(PartialKey(id_[j], r.gi, r.seed, r.limit, r.rel));
        reused_[j].push_back(r);
    }

    // After the prefill: put every reused game into its NEW job's file (temp + rename, so the file is
    // either the old one or the complete new one), and only then remove the old files whose games all
    // found a home. A file named after a job of this manifest that reused nothing is stale (its games
    // failed this job's identity or ceiling) and goes too.
    void Repersist()
    {
        if (!resume_ || !write_) { return; }
        std::error_code ec;
        std::set<std::string> rewritten;
        for (auto& [j, recs] : reused_)
        {
            std::sort(recs.begin(), recs.end(),
                      [](const batchpartial::Record& a, const batchpartial::Record& b) { return a.gi < b.gi; });
            std::string bytes = batchpartial::FormatHeader(id_[j], jobs_[j].name);
            for (const batchpartial::Record& r : recs) { bytes += batchpartial::FormatRecord(r); }
            const std::filesystem::path p   = PathOf(jobs_[j].name);
            const std::filesystem::path tmp = p.string() + ".tmp";
            bool ok = false;
            {
                std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
                out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
                out.flush();
                ok = static_cast<bool>(out);
            }
            if (ok) { std::filesystem::rename(tmp, p, ec); ok = !ec; }
            if (!ok)
            {
                // Keep every old file: the reused games are in memory for this run, and the old files
                // still hold them for the next one.
                std::fprintf(stderr, "[batch-partial] WARNING: could not re-persist %s (%s); old partial "
                                     "files are kept\n", p.string().c_str(), ec.message().c_str());
                return;
            }
            files_[j].header = 1;
            rewritten.insert(p.lexically_normal().string());
        }
        for (const auto& [path, keys] : loaded_)
        {
            if (rewritten.count(path.lexically_normal().string()) != 0) { continue; }
            const std::string job = JobNameOf(path);
            const bool own_job = by_name_.count(job) != 0;
            // A job that is not in this manifest and whose .wins exists COMPLETED in the killed run:
            // the driver has its result and will not ask for it again (the matrix driver re-queues
            // only chunks it has no .wins for).
            const bool completed = !own_job && std::filesystem::exists(dir_ / (job + ".wins"), ec);
            bool all_claimed = true;
            for (const PartialKey& k : keys) { if (claimed_.count(k) == 0) { all_claimed = false; break; } }
            if (own_job || completed || all_claimed) { std::filesystem::remove(path, ec); }
        }
    }

    // One finished game. Written and flushed (to the OS, so a process kill cannot lose it) before the
    // caller counts the game as finished. Serialized PER JOB, never globally: on the 9p host mount one
    // append costs ~4.6 ms, and a global lock made every worker queue behind it (+25% wall on smoke-sized
    // games). The job's file stays open for the job's life (one write per game instead of an
    // open/write/close round trip); CloseJob() closes it when the job's last game lands. A failed open
    // (e.g. out of descriptors) falls back to open-append-close for that one record.
    void Append(std::size_t j, const batchpartial::Record& r)
    {
        if (!write_) { return; }
        const std::string line = batchpartial::FormatRecord(r);
        JobFile& jf = files_[j];
        std::lock_guard<std::mutex> lk(jf.m);
        const std::filesystem::path p = PathOf(jobs_[j].name);
        std::string bytes;
        if (!jf.header) { bytes = batchpartial::FormatHeader(id_[j], jobs_[j].name); }
        bytes += line;
        bool ok = false;
        if (jf.fp == nullptr && !jf.closed) { jf.fp = OpenFile(p, jf.header ? "ab" : "wb"); }
        if (jf.fp != nullptr)
        {
            ok = std::fwrite(bytes.data(), 1, bytes.size(), jf.fp) == bytes.size() && std::fflush(jf.fp) == 0;
        }
        else
        {
            // No handle to keep: one open-append-close for this record.
            if (std::FILE* f = OpenFile(p, jf.header ? "ab" : "wb"))
            {
                ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size() && std::fflush(f) == 0;
                ok = (std::fclose(f) == 0) && ok;
            }
        }
        if (ok) { jf.header = 1; return; }
        if (!jf.warned)
        {
            jf.warned = 1;
            std::fprintf(stderr, "[batch-partial] WARNING: could not append to %s -- a kill now loses "
                                 "this job's finished games\n", p.string().c_str());
        }
    }

    // The job's last game has landed: release its handle (a pooled manifest can hold thousands of jobs).
    // A later Append for this job (none is expected) uses open-append-close.
    void CloseJob(std::size_t j)
    {
        if (!write_) { return; }
        JobFile& jf = files_[j];
        std::lock_guard<std::mutex> lk(jf.m);
        if (jf.fp != nullptr) { std::fclose(jf.fp); jf.fp = nullptr; }
        jf.closed = 1;
    }

    ~PartialStore()
    {
        for (JobFile& jf : files_) { if (jf.fp != nullptr) { std::fclose(jf.fp); jf.fp = nullptr; } }
    }

    // The whole batch finished and every output write succeeded: the partials have served, and the
    // directory is left exactly as a run without them would leave it. NOT done per job as each one
    // completes, because a driver that re-runs a WHOLE manifest after a kill (valueleaf.sh phase E)
    // needs the games of the jobs that had already completed too -- they are reported at startup.
    void FinishRun()
    {
        if (!write_) { return; }
        std::error_code ec;
        for (std::size_t j = 0; j < jobs_.size(); ++j)
        {
            JobFile& jf = files_[j];
            std::lock_guard<std::mutex> lk(jf.m);
            if (jf.fp != nullptr) { std::fclose(jf.fp); jf.fp = nullptr; }   // close before remove (Windows)
            jf.closed = 1;
            std::filesystem::remove(PathOf(jobs_[j].name), ec);
        }
    }

private:
    // One job's partial file: its own lock, and its handle kept open while the job runs.
    struct JobFile
    {
        std::mutex m;
        std::FILE* fp     = nullptr;
        char       header = 0;   // the header is on disk (written by an Append or by Repersist)
        char       warned = 0;
        char       closed = 0;   // the job finished: no handle is kept any more
    };
    static std::FILE* OpenFile(const std::filesystem::path& p, const char* mode)
    {
#ifdef _WIN32
        const std::wstring wm(mode, mode + std::char_traits<char>::length(mode));
        return ::_wfopen(p.c_str(), wm.c_str());
#else
        return std::fopen(p.c_str(), mode);
#endif
    }
    std::filesystem::path PathOf(const std::string& name) const { return dir_ / (name + ".partial"); }
    static std::string JobNameOf(const std::filesystem::path& p)
    {
        const std::string f = p.filename().string();
        return f.substr(0, f.size() - std::string(".partial").size());
    }

    void Load()
    {
        std::error_code ec;
        std::vector<std::filesystem::path> files;
        for (std::filesystem::directory_iterator it(dir_, ec), end; !ec && it != end; it.increment(ec))
        {
            const std::string f = it->path().filename().string();
            if (f.size() > 8 && f.compare(f.size() - 8, 8, ".partial") == 0) { files.push_back(it->path()); }
        }
        std::sort(files.begin(), files.end());
        int n_rec = 0, n_drop = 0, n_bad = 0;
        for (std::size_t fi = 0; fi < files.size(); ++fi)
        {
            std::ifstream in(files[fi], std::ios::binary);
            const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const std::optional<batchpartial::FileContents> fc = batchpartial::ParseFile(bytes);
            std::vector<PartialKey> keys;
            if (!fc) { ++n_bad; loaded_.emplace_back(files[fi], std::move(keys)); continue; }
            for (const batchpartial::Record& r : fc->records)
            {
                index_.Add(fc->id, r, static_cast<int>(fi));
                keys.emplace_back(fc->id, r.gi, r.seed, r.limit, r.rel);
            }
            n_rec  += static_cast<int>(fc->records.size());
            n_drop += fc->dropped;
            loaded_.emplace_back(files[fi], std::move(keys));
        }
        std::fprintf(stderr, "[batch-partial] resume: %zu partial file(s), %d game record(s), %d torn/invalid "
                             "line(s) dropped, %d unreadable file(s), %d conflicting game(s) (replayed)\n",
                     files.size(), n_rec, n_drop, n_bad, index_.Conflicts());
    }

    std::filesystem::path                                          dir_;
    const std::vector<Job>&                                        jobs_;
    bool                                                           active_ = false, write_ = false, resume_ = false;
    std::vector<uint64_t>                                          id_;
    std::vector<std::string>                                       rel_;
    std::vector<JobFile>                                           files_;
    std::unordered_map<std::string, std::size_t>                   by_name_;
    batchpartial::Index                                            index_;
    std::vector<std::pair<std::filesystem::path, std::vector<PartialKey>>> loaded_;
    std::set<PartialKey>                                           claimed_;
    std::map<std::size_t, std::vector<batchpartial::Record>>       reused_;
};
} // namespace

// THE OPPONENT SERVER of the two-process duel ("proc":"split"; DuelSplit.inc): one child per batch process, spawned on
// first use, each duel a session on it. The child inherits the working directory and gets the same cards.json.
namespace
{
std::filesystem::path g_split_cards_json = "src/cards/data/cards.json";
}
duel::proc::FrameChannel& OpponentServer()
{
    static std::mutex mx;
    static std::unique_ptr<duel::proc::ServerChild> child;
    std::lock_guard<std::mutex> lk(mx);
    if (!child)
    {
        child = std::make_unique<duel::proc::ServerChild>(duel::proc::SpawnOpponentServer(
            "/proc/self/exe", { "--cards-json", std::filesystem::absolute(g_split_cards_json).string() }));
    }
    return *child->ch;
}

int BatchRunner::RunDuelOpponentServer(const std::string& provenance_json)
{
#if defined(_WIN32)
    // The split transport is POSIX-only for now (duel-proc-split-plan.md: the viewer and bench run on Linux).
    (void)provenance_json;
    std::fprintf(stderr, "--duel-opponent-server: not supported on Windows yet (POSIX-only split transport)\n");
    return 2;
#else
    // The viewer's --claude-play sets MTG_HUMAN_PLAY before spawning this process. execv inherits it, but this
    // opponent server has no human side: every server and forecast thread must use autonomous play, as the
    // corresponding non-human threads do in the in-process viewer.
    g_human_play_one_thread = true;
    // The frames go to the ORIGINAL stdout; anything else this process writes to stdout lands on stderr instead.
    const int out_fd = ::dup(1);
    ::dup2(2, 1);
    duel::proc::FrameChannel ch(0, out_fd);
    ch.Start();
    ProfileCache cache(ProfileCacheCap());
    std::mutex deck_mx;
    std::map<std::string, std::shared_ptr<const Decklist>> decks;
    auto deck_of = [&](const std::string& path)
    {
        std::lock_guard<std::mutex> lk(deck_mx);
        auto it = decks.find(path);
        if (it == decks.end()) { it = decks.emplace(path, std::make_shared<const Decklist>(DeckLoader::LoadFromFile(path))).first; }
        return it->second;
    };
    duel::SideBuilder b;
    b.provenance = [provenance_json] { return provenance_json; };
    b.side = [&](const duel::SplitSide& self, const std::string& opp_deck, bool is_b)
    {
        duel::BuiltSide out;
        out.deck = deck_of(self.deck);
        const std::shared_ptr<const Decklist> opp = deck_of(opp_deck);
        out.cfg.deck = out.deck.get();
        out.cfg.profile = cache.get(self.profile, self.value_profile, self.exh, self.exh_bottom);
        if (self.duel_provider)
        {
            // As ParseJob: A's goldfish provider honours MTG_PROVIDER_DECK, B's is detected from its own list.
            const DecisionProvider& self_gold = is_b ? DetectDecisionProvider(*out.deck) : SelectDecisionProvider(*out.deck);
            const DecisionProvider& opp_gold = is_b ? SelectDecisionProvider(*opp) : DetectDecisionProvider(*opp);
            out.cfg.provider = &duelprov::SelectDuelProvider(self_gold, *opp, opp_gold);
        }
        return out;
    };
    duel::ServeOpponent(ch, b);
    ::close(out_fd);
    return 0;
#endif
}

void BatchRunner::SetSplitCardsJson(const std::string& path) { g_split_cards_json = path; }
duel::proc::FrameChannel& BatchRunner::SplitOpponentServer() { return OpponentServer(); }

std::vector<BatchJobResult> BatchRunner::RunManifest(
    const std::filesystem::path& manifest_path, int num_threads,
    const JobDoneCallback& on_job_done, const std::filesystem::path& trace_dir,
    const PersistOptions& persist)
{
    if (!trace_dir.empty()) { std::filesystem::create_directories(trace_dir); }
    std::ifstream in(manifest_path);
    if (!in) { throw std::runtime_error("cannot open manifest: " + manifest_path.string()); }
    json manifest = json::parse(in);
    if (!manifest.contains("jobs") || !manifest["jobs"].is_array())
    {
        throw std::runtime_error("manifest must contain a \"jobs\" array");
    }

    // Shared LRU cache of loaded profiles (see ProfileCache). Used both here at parse (to resolve each
    // job's play settings without retaining the profile) and by the workers below (to build each AIEngine).
    ProfileCache profile_cache(ProfileCacheCap());

    std::vector<Job> jobs;
    jobs.reserve(manifest["jobs"].size());
    for (const json& jspec : manifest["jobs"]) { jobs.push_back(ParseJob(jspec, profile_cache)); }

    // Manifest-level tractability guard (see CondemnRule). Absent => disabled => nothing is skipped.
    CondemnRule condemn;
    if (manifest.contains("condemn") && manifest["condemn"].is_object())
    {
        const json& c = manifest["condemn"];
        // REFUSED, not silently reinterpreted. `sec_per_game` was a MEAN limit; the rule is now a
        // MEDIAN one (see CondemnRule), and the same number means something different under it --
        // the mean carried tail inflation the median does not, so a limit sized for one is wrong for
        // the other. Accepting the old key would hand back a table condemned on a threshold nobody
        // chose. Same convention as valueleaf.sh's RETIRED_KNOBS: a retired setting errors.
        if (c.contains("sec_per_game"))
        {
            throw std::runtime_error(
                "manifest condemn.sec_per_game is RETIRED: the tractability rule now judges the "
                "MEDIAN cost per game, not the mean, so the limit means something different and "
                "must be re-chosen. Use \"median_sec_per_game\".");
        }
        condemn.median_sec_per_game = c.value("median_sec_per_game", 0.0);
        condemn.reference_games     = c.value("reference_games", 0);
        condemn.never_condemn_depth = c.value("never_condemn_depth", 0);
        condemn.max_game_sec        = c.value("max_game_sec", 0.0);
        condemn.max_game_predict_sec = c.value("max_game_predict_sec", 0.0);
        condemn.max_game_wall_sec    = c.value("max_game_wall_sec", 0.0);
        condemn.drip                = std::max(1, c.value("drip", 1));
        condemn.enabled             = (condemn.median_sec_per_game > 0.0 && condemn.reference_games > 0)
                                   || condemn.max_game_sec > 0.0;
        // DELIBERATELY NOT folded into `enabled` above. The backstop abandons a GAME through the
        // work meter; it never condemns a cell and never skips at dequeue, so it needs none of the
        // condemnation machinery that flag gates. Arming it must not switch that machinery on for a
        // manifest that asked only for a wall cap.
    }
    // Env override, for arming the backstop on a manifest that predates it (and for tests). Seconds;
    // set either to 0 to force that stage OFF even where the manifest asks for it. EnvInt's own
    // sentinel is -1 = unset, which is what makes "0 means off" work here rather than "0 means
    // unset" -- the convention in core/EnvFlags.h.
    {
        const int pred = EnvInt("MTG_MAX_GAME_PREDICT_SEC", -1);
        const int hard = EnvInt("MTG_MAX_GAME_WALL_SEC", -1);
        if (pred >= 0) { condemn.max_game_predict_sec = static_cast<double>(pred); }
        if (hard >= 0) { condemn.max_game_wall_sec    = static_cast<double>(hard); }
    }

    // Dense cell indices, so the per-game hot path indexes a vector instead of hashing a string.
    // A job with no "cell" is its own cell -- cross-job condemnation then cannot trigger for it,
    // which is the right default for every manifest that is not a matrix.
    int n_cells = 0;
    std::vector<std::string> cell_name;
    std::vector<int>         cell_depth;   // for the never-condemn floor, off the first job of the cell
    // ROW indices for the median rule (see Job::row). A job with no "row" judges on its cell key, so a
    // manifest that never says "row" behaves exactly as before -- per-cell judgment, or per-job when
    // it says neither.
    int n_rows = 0;
    std::vector<std::string> row_name;
    std::vector<int>         row_depth;    // never-condemn floor for the row rule; min over its jobs,
                                           // so a mixed-depth row is protected by its shallowest member
    std::vector<char>        row_is_cell;  // fallback row (no "row" in the manifest): report it with
                                           // the old cell= wording so pre-row log parsers still match
    std::vector<int>         cell_row;     // cell_id -> row_id, for the in-flight hook's aggregation
    {
        std::unordered_map<std::string, int> cell_ix;
        std::unordered_map<std::string, int> row_ix;
        for (Job& j : jobs)
        {
            const std::string key = j.cell.empty() ? ("\x1f" + j.name) : j.cell;
            auto it = cell_ix.find(key);
            if (it == cell_ix.end())
            {
                it = cell_ix.emplace(key, n_cells++).first;
                cell_name.push_back(j.cell.empty() ? j.name : j.cell);
                cell_depth.push_back(j.depth);
                cell_row.push_back(-1);   // filled below, once the job's row is resolved
            }
            j.cell_id = it->second;

            const std::string rkey = j.row.empty() ? key : j.row;
            auto rt = row_ix.find(rkey);
            if (rt == row_ix.end())
            {
                rt = row_ix.emplace(rkey, n_rows++).first;
                row_name.push_back(j.row.empty() ? cell_name[static_cast<std::size_t>(j.cell_id)]
                                                 : j.row);
                row_depth.push_back(j.depth);
                row_is_cell.push_back(j.row.empty() ? 1 : 0);
            }
            j.row_id = rt->second;
            row_depth[static_cast<std::size_t>(j.row_id)] =
                std::min(row_depth[static_cast<std::size_t>(j.row_id)], j.depth);
            cell_row[static_cast<std::size_t>(j.cell_id)] = j.row_id;
        }
    }
    // Per-game costs accumulate as the pool runs, keyed on the ROW (the rule's judgment unit);
    // `condemned` latches once and is only ever set true. Cells keep their own latch because
    // max_game_sec still condemns per cell, and a skip must honour either verdict.
    //
    // The median needs the SAMPLE, not a running sum, so this is a vector per row behind one mutex
    // rather than an atomic. That is affordable precisely because it is touched once per GAME: a
    // sort of at most a few thousand longs against a game that took seconds to minutes. row_games
    // stays atomic because `classify` reads it on the hot dequeue path to decide when a row is
    // released from metering, and that must not take a lock.
    std::vector<std::atomic<int>>       row_games(static_cast<std::size_t>(n_rows));
    std::vector<std::vector<long long>> row_sample(static_cast<std::size_t>(n_rows));
    std::mutex                          row_sample_mtx;
    std::vector<std::atomic<int>>       row_condemned(static_cast<std::size_t>(n_rows));
    std::vector<std::atomic<int>>       cell_condemned(static_cast<std::size_t>(n_cells));
    for (int i = 0; i < n_rows; ++i) { row_games[i].store(0); row_condemned[i].store(0); }
    for (int i = 0; i < n_cells; ++i) { cell_condemned[i].store(0); }
    // Median of a copy (the caller's vector is shared state and may be a partial sample with
    // in-flight games appended). Lower median on an even count: deterministic, and it errs toward
    // keeping a row rather than condemning it.
    auto median_ms = [](std::vector<long long> v) -> double
    {
        if (v.empty()) { return 0.0; }
        const std::size_t mid = v.size() / 2;
        std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(mid), v.end());
        return static_cast<double>(v[mid]);
    };

    // Per-job, per-game results. Pre-sized so workers write to disjoint slots with
    // no synchronisation. games[j][gi] = win turn (<=0 means no win).
    std::vector<std::vector<int>> win_turns(jobs.size());
    std::vector<std::vector<uint64_t>> digests(jobs.size());
    // Which of the kSkipped slots were ABANDONED at the work ceiling, as opposed to skipped at
    // dequeue with a condemned cell. Both write kSkipped, but they mean opposite things downstream
    // (see BatchJobResult::abandoned), and a short chunk cannot tell them apart on its own.
    std::vector<std::vector<char>> abandoned_at(jobs.size());
    // Per-game search work. ALWAYS recorded now, not just under MTG_DUMP_UNITS: reduce_job uses it
    // to decide, at reduce time, whether a CALIBRATION game exceeded the ceiling its own sample went
    // on to produce (see the calibration rule there). MTG_DUMP_UNITS still controls whether it is
    // written to disk. One long long per game -- 166 KB for a 20,800-game matrix.
    static const bool s_dump_units = EnvOn("MTG_DUMP_UNITS");
    std::vector<std::vector<long long>> units(jobs.size());
    // Per-game free turns (MTG_FREE_TURNS) and extra turns taken: INFORMATIONAL ONLY (USER 2026-11-22: "include the
    // average of the extra turns as a separate number, even if we don't optimize for it"). Summed into
    // BatchJobResult::free_turns_total / extra_turns_total for the per-job line; never part of the digest, the
    // .wins file or the resume partials (a game reused from a partial file counts 0).
    std::vector<std::vector<std::uint8_t>> free_n(jobs.size());
    std::vector<std::vector<std::uint8_t>> extra_n(jobs.size());
    // Per-job escalation tallies (MTG_ESC_JOB_STATS=1; diagnostic, see ai/EscStats.h).
    static const bool s_esc_job_stats = EnvOn("MTG_ESC_JOB_STATS");
    std::vector<std::array<std::atomic<long long>, 9>> esc_job(jobs.size());
    for (auto& a : esc_job) { for (auto& x : a) { x.store(0, std::memory_order_relaxed); } }
    // Per-job core-milliseconds (see BatchJobResult::elapsed_ms). Relaxed adds: the value is read
    // only after the job's last game lands, and that read is already ordered by the acq_rel
    // remaining-counter decrement below.
    std::vector<std::atomic<long long>> job_ms(jobs.size());
    std::vector<std::atomic<long long>> job_cpu_us(jobs.size());   // thread CPU (see BatchJobResult::cpu_ms)
    for (std::atomic<long long>& a : job_ms) { a.store(0, std::memory_order_relaxed); }
    for (std::size_t j = 0; j < jobs.size(); ++j)
    {
        win_turns[j].assign(jobs[j].games, -1);
        digests[j].assign(jobs[j].games, 0);
        free_n[j].assign(static_cast<std::size_t>(std::max(0, jobs[j].games)), 0);
        extra_n[j].assign(static_cast<std::size_t>(std::max(0, jobs[j].games)), 0);
        abandoned_at[j].assign(jobs[j].games, 0);
        units[j].assign(jobs[j].games, 0);
    }

    // PER-GAME PARTIAL RESULTS (runner/BatchPartial.h). On --resume, every game a partial file already
    // holds is PREFILLED into exactly the slots a played game writes, and left out of the work list
    // below. Nothing downstream can tell the difference: reduce_job folds the same per-game values in
    // the same gi order, so the job's .wins, avg, case digest, units and played are byte-identical to
    // an uninterrupted run.
    //
    // THE CEILING RULE. A record is reused only if this run would play the game under the same per-game
    // work ceiling, because an abandoned verdict means nothing under another one:
    //   * a cell with a RELATIVE ceiling in this manifest (its calibration games are present): its
    //     calibration games are never reused (they ARE the sample the ceiling is frozen from, and are
    //     never recorded), and its other games only when recorded under a ceiling frozen from the same
    //     (k, calib, floor) -- which the replayed sample reproduces exactly;
    //   * any other job: only when recorded under the same absolute limit. This covers the matrix
    //     driver's hand-back, where a cell calibrated in the killed run comes back with that run's
    //     frozen ceiling as its `abandon_units`.
    PartialStore partials(persist, jobs, static_cast<bool>(on_job_done));
    std::vector<std::vector<char>> prefilled(jobs.size());
    std::vector<int>               n_prefilled(jobs.size(), 0);
    {
        std::vector<char> cell_relative(static_cast<std::size_t>(std::max(1, n_cells)), 0);
        for (const Job& j : jobs)
        {
            if (j.abandon_k <= 0.0 || j.abandon_calib <= 0) { continue; }
            std::size_t s = 0;
            for (int g = 0; g < j.games && j.game_index + g < j.abandon_calib; ++g)
            {
                while (s < j.skip_games.size() && j.skip_games[s] < g) { ++s; }
                if (s < j.skip_games.size() && j.skip_games[s] == g) { continue; }
                cell_relative[static_cast<std::size_t>(j.cell_id)] = 1;
                break;
            }
        }
        const bool feed_rows = condemn.median_sec_per_game > 0.0 && condemn.reference_games > 0;
        int total_reused = 0, jobs_reused = 0;
        for (std::size_t j = 0; j < jobs.size(); ++j)
        {
            const Job& jb = jobs[j];
            prefilled[j].assign(static_cast<std::size_t>(std::max(0, jb.games)), 0);
            const bool rel = cell_relative[static_cast<std::size_t>(jb.cell_id)] != 0;
            std::size_t s = 0;
            for (int g = 0; g < jb.games; ++g)
            {
                while (s < jb.skip_games.size() && jb.skip_games[s] < g) { ++s; }
                if (s < jb.skip_games.size() && jb.skip_games[s] == g) { continue; }
                const int gi = jb.game_index + g;
                if (rel && gi < jb.abandon_calib) { continue; }   // the calibration sample: always replayed
                const batchpartial::Record* r = partials.Find(j, gi, jb.seed + static_cast<uint64_t>(g),
                    [&](const batchpartial::Record& c)
                    { return rel ? c.rel == partials.Rel(j) : c.limit == jb.abandon_units; });
                if (r == nullptr) { continue; }
                win_turns[j][g]    = r->abandoned ? kSkipped : r->win_turn;
                abandoned_at[j][g] = r->abandoned ? 1 : 0;
                digests[j][g]      = r->digest;
                units[j][g]        = r->units;
                job_ms[j].fetch_add(r->ms, std::memory_order_relaxed);
                prefilled[j][g]    = 1;
                ++n_prefilled[j];
                partials.Claim(j, *r);
                // The median rule counts every finished game of a row, so a resumed row is judged on
                // the same games it would have been without the kill.
                if (feed_rows && jb.depth > condemn.never_condemn_depth)
                {
                    row_games[jb.row_id].fetch_add(1, std::memory_order_relaxed);
                    row_sample[static_cast<std::size_t>(jb.row_id)].push_back(r->ms);
                }
            }
            if (n_prefilled[j] > 0) { total_reused += n_prefilled[j]; ++jobs_reused; }
        }
        if (persist.resume && !persist.dir.empty())
        {
            std::fprintf(stderr, "[batch-partial] resume: REUSED %d finished game(s) across %d job(s); only "
                                 "the rest are played\n", total_reused, jobs_reused);
        }
    }

    // Flatten every game of every job into one work list, minus each job's index-carry skip list
    // (see Job::skip_games). A skipped slot is stamped kSkipped here, which reuses the EXISTING
    // condemned-cell path in reduce_job verbatim: `win_turns == kSkipped` with `abandoned_at == 0`
    // drops the game from games_played and from the aggregate without recording an outcome. That is
    // the right sentinel rather than a new one -- "the pool did not run this game" is precisely what
    // it already means, and -1 ("played, did not win") is the value that must never be used here.
    std::vector<WorkItem> items;
    {
        std::size_t total = 0;
        for (const Job& j : jobs)
        { total += static_cast<std::size_t>(std::max(0, j.games)) - j.skip_games.size(); }
        for (int n : n_prefilled) { total -= static_cast<std::size_t>(n); }
        items.reserve(total);
        for (int j = 0; j < static_cast<int>(jobs.size()); ++j)
        {
            const std::vector<int>& sk = jobs[j].skip_games;
            std::size_t s = 0;
            for (int gi = 0; gi < jobs[j].games; ++gi)
            {
                // sk is sorted and deduped (ParseJob), so one forward cursor matches it in O(games).
                if (s < sk.size() && sk[s] == gi) { ++s; win_turns[j][gi] = kSkipped; continue; }
                if (prefilled[j][gi]) { continue; }   // reused from a partial file (see above)
                items.push_back({j, gi});
            }
        }
    }
    {
        // Say so on stderr, once per job that skips anything. A performance feature that silently
        // runs fewer games than the manifest asked for is indistinguishable from a truncated run,
        // which is the one thing CLAUDE.md's no-timeout rule exists to keep legible -- so the count
        // is printed where every other per-job line goes, and the driver cross-checks it.
        for (const Job& j : jobs)
        {
            if (j.skip_games.empty()) { continue; }
            std::fprintf(stderr, "[icarry-skip] job=%s skipped=%zu of %d (index-carry: no access to "
                                 "any changed card)\n",
                         j.name.c_str(), j.skip_games.size(), j.games);
        }
    }

    // ---------------------------------------------------- RELATIVE PER-GAME CEILING (see Job::abandon_k)
    // One of these per cell, holding the calibration sample and the ceiling frozen from it. The
    // sample is the cell's games with GLOBAL index < abandon_calib, counted HERE from the work list
    // -- so `need` is a property of the manifest, not of completion order, and the freeze happens at
    // the same point on every machine. `frozen` is the only field the hot path reads, so it is the
    // only one that is atomic; the sample is built under the mutex, once per calibration game.
    struct CellCeiling
    {
        // 0 = still calibrating (the cell's non-calibration games are HELD); >0 = the frozen ceiling;
        // -1 = resolved with no ceiling. The -1 state is not cosmetic: a cell condemned partway
        // through its calibration never completes the sample, so without an explicit release its
        // held games would sit in `parked` with nothing left to promote them -- every worker
        // waiting on the condition variable, the run hung. Any non-zero value releases.
        std::atomic<long long> frozen{0};
        // PROVISIONAL ceiling, armed from the first kCalibPrefix calibration games so the window is
        // not unbounded while it waits for the rest (see the arming site). Recorded separately from
        // `late` because reduce_job re-derives the abandoned set from it.
        std::atomic<long long> provis{0};
        // The limit a RUNNING calibration game watches: the provisional one first, overwritten by
        // the frozen one. One channel, so the meter's hot path keeps a single pointer.
        std::atomic<long long> late{0};
        std::mutex             m;
        // (global index, cost) -- the INDEX is load-bearing: the provisional ceiling is the median of
        // a set fixed by index, never of "whichever finished first", which would follow the thread
        // interleave and make the ceiling machine-dependent.
        std::vector<std::pair<int, long long>> sample;
        int                    need  = 0;      // calibration games present in THIS manifest
        int                    calib = 0;
        double                 k     = 0.0;
        long long              floor_units = 0;   // absolute floor; see Job::abandon_floor_units
        // Worker slots currently running one of this cell's calibration games. The freeze needs to
        // know that every unfinished sample game already sits above the middle value, and a running
        // game's progress is only readable through the slot it publishes to (ai/GameWorkMeter.h).
        std::vector<int>       running_slots;
    };
    // THE CALIBRATION WINDOW'S OWN GUARD. A cell using a relative ceiling has none until its sample
    // completes, which left one hole nothing covered: a monster INSIDE the window ran unbounded, and
    // the only thing that could react was `max_game_sec` -- a wall-clock rule whose response is to
    // condemn the whole cell (one seed of the row, on one observation). Freezing as soon as the
    // median is DETERMINED already shortened that window from "all ten" to "until six land"; this
    // closes the rest by starting to use a median EARLIER instead of by adding another wall-clock
    // rule.
    //
    // The prefix is fixed BY INDEX (the cell's first kCalibPrefix games), so the value is a
    // deterministic function of the data exactly like the frozen ceiling -- unlike "the first three
    // to finish", which would follow the interleave. Three is the smallest sample with a real median.
    //
    // DELIBERATELY SLACK. A 3-game median is a noisy estimate of a 10-game one, and this ceiling is
    // not trying to be the real one -- it only has to stop the pathology (measured 100-1000x the
    // median) without touching the natural spread (2.1-7.1x on burn, 11.2x on a FiveColour sample).
    // At slack 4 and k=25 it cuts at ~100x the prefix median, so it is normally LOOSER than the
    // frozen ceiling that follows, which makes this change result-neutral: a game it stops was
    // already going to be dropped by `cost >= frozen` at reduce time, so only the wall-clock cost of
    // running it goes away. (If the prefix median lands more than 4x under the full one, the
    // provisional ceiling can drop a game the frozen one would have kept -- still deterministic, and
    // the rarity is the point of the slack.)
    constexpr int       kCalibPrefix     = 3;
    constexpr long long kProvisionalSlack = 4;
    std::vector<std::unique_ptr<CellCeiling>> cell_ceiling(static_cast<std::size_t>(std::max(1, n_cells)));
    for (std::unique_ptr<CellCeiling>& p : cell_ceiling) { p = std::make_unique<CellCeiling>(); }
    bool any_relative = false;
    for (const WorkItem& wi : items)
    {
        const Job& j = jobs[wi.job];
        if (j.abandon_k <= 0.0 || j.abandon_calib <= 0) { continue; }
        if (j.game_index + wi.game >= j.abandon_calib) { continue; }
        CellCeiling& cc = *cell_ceiling[static_cast<std::size_t>(j.cell_id)];
        ++cc.need;
        cc.calib = j.abandon_calib;
        cc.k     = j.abandon_k;
        cc.floor_units = std::max(cc.floor_units, j.abandon_floor_units);
        any_relative = true;
    }
    if (any_relative)
    {
        std::cerr << "[batch] relative per-game ceiling armed: each cell runs its first "
                  << "abandon_calib games unbounded, then freezes k x their median for the rest\n";
    }
    // ABSOLUTE per-game ceiling per cell (max over its jobs; they agree in every manifest the driver
    // writes). Read by the in-flight max_game_sec rule to tell a cell whose games are already
    // deterministically bounded from one where nothing is guarding them -- see rule (1).
    std::vector<long long> cell_abandon_units(static_cast<std::size_t>(std::max(1, n_cells)), 0);
    for (const Job& j : jobs)
    {
        long long& u = cell_abandon_units[static_cast<std::size_t>(j.cell_id)];
        u = std::max(u, j.abandon_units);
    }
    // One "over max_game_sec but bounded" report per cell. The hook re-fires every heartbeat tick
    // while the game is still running, and the point of the line is that a human should look at k,
    // not that they should read it forty times.
    std::vector<std::atomic<int>> cell_overrun_noted(static_cast<std::size_t>(std::max(1, n_cells)));
    for (int i = 0; i < std::max(1, n_cells); ++i) { cell_overrun_noted[i].store(0); }

    // LPT scheduling: run the most expensive games first so cheap games backfill
    // the tail. An explicit per-job `weight` wins first (for jobs whose true cost the
    // depth/budget proxy misjudges -- e.g. Hinata's combo search measured ~40x the other
    // decks at the SAME depth, with a heavy multi-minute tail, so without a weight its d3
    // games sort behind every deck's d5 and become the long tail); then depth, then budget
    // as the proxy. Then, within a cost tier, group by profile PATH so all games sharing a profile run
    // consecutively -- this keeps the ProfileCache's resident set to ~1 profile at a time (a big profile is
    // ~167 MB) so the small cap loads each distinct profile essentially once with no reload thrash. Job
    // index is the final tiebreak (keeps a single job's games contiguous). Reordering is
    // lossless -- each game is seeded by its job's seed + game index, so order cannot
    // change any result -- and a stable sort keeps a job's games contiguous, which
    // maximises the worker's per-job engine reuse below.
    std::stable_sort(items.begin(), items.end(),
        [&](const WorkItem& a, const WorkItem& b)
        {
            const Job& ja = jobs[a.job];
            const Job& jb = jobs[b.job];
            if (ja.sched_weight != jb.sched_weight) { return ja.sched_weight > jb.sched_weight; }
            if (ja.depth     != jb.depth)     { return ja.depth     > jb.depth; }
            if (ja.budget_ms != jb.budget_ms) { return ja.budget_ms > jb.budget_ms; }
            if (ja.profile_path != jb.profile_path) { return ja.profile_path < jb.profile_path; }
            return a.job < b.job;
        });

    // WORK POOL. Every game -- protected and condemnable alike -- sits in the ONE static list in
    // weight order, and the drip is an in-flight CAP enforced at Take, not a separate queue
    // (docs/design/batch-drip-release.md). An item whose NOT-YET-JUDGED condemnable cell already has
    // `drip` games running is PARKED and retried when one of that cell's games lands; an item whose
    // cell has been judged -- condemned (drains as a cheap skip) or proven tractable (its row reached
    // `reference_games` uncondemned) -- is simply taken in its static-order turn.
    //
    // Why the cap and not a sort: a condemnable cell's whole point is that most of its work may be
    // thrown away, so dispatching it by cost (LPT puts it first -- it is the most expensive thing in
    // the queue) puts every thread on work that is about to be discarded, and the verdict cannot
    // arrive until those games finish. Metering caps how much of the box a not-yet-judged cell can
    // occupy, while the protected cells (H5 and friends, which must run in full regardless) keep the
    // rest of the threads busy.
    //
    // Why not the old front/pending split (a high-priority deque fed `drip` games per cell): two
    // measured defects. Metering NEVER ENDED -- a cell judged tractable stayed metered for its whole
    // 400-game target, and because `front` outranked ALL static work, 16 proven-tractable V6-V8
    // cells held 16 of 24 threads ahead of the protected d<=5 ladder the trust decision actually
    // reads (FiveColour, 2026-08-12). And a run whose static work finished first ended with
    // `threads - cells*drip` workers idle. Under the cap both disappear: a judged cell simply stops
    // being skipped, in the weight order the manifest already carries, and nothing is held back at
    // the end.
    struct Pool
    {
        std::mutex                        mtx;
        std::condition_variable           cv;
        const std::vector<WorkItem>*      items = nullptr;
        std::size_t                       cursor = 0;
        // Deferred condemnable work, keyed by ORIGINAL list index so it re-enters in static (weight)
        // order. Every deferred item was popped from an index below `cursor`, so draining `ready`
        // before `items[cursor]` preserves the global order exactly. A std::map (ordered, begin() =
        // lowest index) is plenty: it only ever holds capped cells' games, and pool operations run
        // once per multi-second game.
        std::map<std::size_t, WorkItem>                          ready;
        std::vector<std::deque<std::pair<std::size_t, WorkItem>>> parked;   // per cell, with index
        std::vector<int>                  inflight;           // games running, per cell
        std::map<std::pair<std::string, uint64_t>, int> seed_inflight;
        std::map<std::pair<std::string, uint64_t>,
                 std::deque<std::pair<std::size_t, WorkItem>>> seed_parked;
        long long                         outstanding = 0;    // items taken but not yet finalised
        long long                         parked_total = 0;   // items sitting in `parked`
        int                               drip = 1;
        // Verdict for a condemnable item, evaluated under the pool lock at Take time (it reads the
        // judgment atomics, which move under the workers and the heartbeat).
        enum class Verdict { kProtected, kCondemnable, kCapped };
        std::function<Verdict(const WorkItem&)> classify;
        std::function<std::pair<std::string, uint64_t>(const WorkItem&)> seed_key;
        std::function<int(const WorkItem&)> seed_limit;

        bool Take(WorkItem& out)
        {
            std::unique_lock<std::mutex> lk(mtx);
            for (;;)
            {
                while (!ready.empty() || cursor < items->size())
                {
                    const bool  from_ready = !ready.empty();
                    std::size_t idx;
                    WorkItem    wi;
                    if (from_ready) { idx = ready.begin()->first; wi = ready.begin()->second; }
                    else            { idx = cursor;               wi = (*items)[cursor]; }
                    const Verdict v = classify(wi);
                    if (from_ready) { ready.erase(ready.begin()); } else { ++cursor; }
                    if (v == Verdict::kCapped)
                    {
                        parked[cell_of(wi)].push_back({idx, wi});
                        ++parked_total;
                        continue;
                    }
                    const int limit = seed_limit(wi);
                    if (limit > 0 && seed_inflight[seed_key(wi)] >= limit)
                    {
                        seed_parked[seed_key(wi)].push_back({idx, wi});
                        ++parked_total;
                        continue;
                    }
                    // Every taken item counts against its cell, not just condemnable ones: a cell
                    // can now also park work behind its CALIBRATION (see CellCeiling), and that
                    // includes protected d<=5 cells -- which is the point, since the protected H
                    // rungs are exactly where the degenerate games live.
                    ++inflight[cell_of(wi)];
                    if (limit > 0) { ++seed_inflight[seed_key(wi)]; }
                    out = wi;
                    return true;
                }
                // Nothing parked and nothing left to hand out: this worker is done, regardless of how
                // many games are still RUNNING elsewhere. Waiting on `outstanding` alone would hold
                // every idle worker on the condition variable until the very last game of the run
                // landed -- correct, but it turns a drained queue into a thread-join that only
                // happens at the end.
                if (parked_total <= 0 || outstanding <= 0) { return false; }
                // Everything left is parked behind a drip cap or a pending calibration: wait for one
                // of those cells' games to land rather than exiting, or the run would end with games
                // unplayed. Liveness holds because a cell only ever parks work while it has >= 1 game
                // in flight, and that game's OnFinished promotes the parked items.
                cv.wait(lk);
            }
        }

        // One game finalised (played or skipped). Frees the cell's in-flight slot and promotes its
        // parked items for re-evaluation -- they may now be under the drip cap, their row may have
        // crossed reference_games (released for good), their cell's ceiling may have just frozen, or
        // a condemnation may have landed (they drain as skips). Promotion is wholesale rather than
        // one-at-a-time: Take re-parks whatever is still capped, and the churn is bounded by the
        // cell's own game count, once per finished game -- microseconds against multi-second games.
        void OnFinished(const WorkItem& wi)
        {
            std::lock_guard<std::mutex> lk(mtx);
            --outstanding;
            const int cell_id = cell_of(wi);
            --inflight[static_cast<std::size_t>(cell_id)];
            if (seed_limit(wi) > 0)
            {
                const auto key = seed_key(wi);
                auto it = seed_inflight.find(key);
                if (--it->second == 0) { seed_inflight.erase(it); }
                auto pq = seed_parked.find(key);
                if (pq != seed_parked.end())
                {
                    while (!pq->second.empty())
                    {
                        ready.emplace(pq->second.front().first, pq->second.front().second);
                        pq->second.pop_front();
                        --parked_total;
                    }
                    seed_parked.erase(pq);
                }
            }
            auto& q = parked[static_cast<std::size_t>(cell_id)];
            while (!q.empty())
            {
                ready.emplace(q.front().first, q.front().second);
                q.pop_front();
                --parked_total;
            }
            cv.notify_all();
        }

        std::function<int(const WorkItem&)> cell_of;   // bound below, once jobs is in scope
    };
    Pool pool;
    pool.items = &items;
    pool.drip  = condemn.drip;
    pool.parked.resize(static_cast<std::size_t>(std::max(1, n_cells)));
    pool.inflight.assign(static_cast<std::size_t>(std::max(1, n_cells)), 0);
    {
        long long n_condemnable = 0;
        for (const WorkItem& wi : items)
        {
            const Job& j = jobs[wi.job];
            if (condemn.enabled && j.depth > condemn.never_condemn_depth) { ++n_condemnable; }
        }
        // EVERY item, not just the condemnable ones. This is the counter Take waits on when all
        // remaining work is parked, and calibration now parks work in PROTECTED cells too -- so
        // counting only condemnable games would let Take return false with a protected cell's games
        // still sitting in `parked`, silently dropping them from the run.
        pool.outstanding = static_cast<long long>(items.size());
        if (n_condemnable > 0)
        {
            std::cerr << "[batch] metering " << n_condemnable << " games of condemnable cells at "
                      << condemn.drip << " in flight per cell until judged; "
                      << (items.size() - static_cast<std::size_t>(n_condemnable))
                      << " protected games run alongside\n";
        }
    }
    // The median rule is active iff both its parameters are set; without it a cell is never "proven
    // tractable" (row_games does not accrue), so metering persists for the whole run -- exactly the
    // old drip-forever semantics, which is right when only max_game_sec is guarding.
    const bool median_rule_on = condemn.median_sec_per_game > 0.0 && condemn.reference_games > 0;
    pool.classify = [&](const WorkItem& wi) -> Pool::Verdict
    {
        const Job& j = jobs[wi.job];
        // CALIBRATION GATE, ahead of everything else -- including the d<=5 protection, which is about
        // never CONDEMNING a cell the crossover is read from, not about letting its individual games
        // run unbounded. A cell whose relative ceiling is not frozen yet runs only its calibration
        // games; the rest wait. Held work is released by the freeze in the worker, which happens
        // before that game's OnFinished promotes the cell's parked items.
        {
            const CellCeiling& cc = *cell_ceiling[static_cast<std::size_t>(j.cell_id)];
            if (cc.need > 0 && cc.frozen.load(std::memory_order_acquire) == 0
                && j.game_index + wi.game >= cc.calib)
            { return Pool::Verdict::kCapped; }
        }
        if (!condemn.enabled || j.depth <= condemn.never_condemn_depth)
        { return Pool::Verdict::kProtected; }
        // Condemned (row by the median rule, cell by max_game_sec): take it -- it drains as a skip.
        if (row_condemned[j.row_id].load(std::memory_order_relaxed) != 0
            || cell_condemned[j.cell_id].load(std::memory_order_relaxed) != 0)
        { return Pool::Verdict::kCondemnable; }
        // Judged tractable: the row reached its reference sample uncondemned. Released from
        // metering -- from here it runs in plain static order.
        if (median_rule_on
            && row_games[j.row_id].load(std::memory_order_relaxed) >= condemn.reference_games)
        { return Pool::Verdict::kCondemnable; }
        // Unjudged: metered at `drip` in flight per cell.
        return pool.inflight[static_cast<std::size_t>(j.cell_id)] < pool.drip
             ? Pool::Verdict::kCondemnable : Pool::Verdict::kCapped;
    };
    pool.cell_of = [&](const WorkItem& wi) { return jobs[wi.job].cell_id; };
    pool.seed_limit = [&](const WorkItem& wi) { return jobs[wi.job].same_seed_inflight; };
    pool.seed_key = [&](const WorkItem& wi)
    {
        const Job& j = jobs[wi.job];
        return std::make_pair(j.deck_path, j.seed + static_cast<uint64_t>(wi.game));
    };

    const long long s_slow_game_ms = SlowGameMs();
    const bool      s_dump_wins    = EnvOn("MTG_DUMP_WINS");   // see the emission in the worker
    const bool      s_index_carry  = EnvOn("MTG_INDEX_CARRY");  // see the [icarry] emission below

    int requested = num_threads;
    num_threads = concurrency_util::ResolveWorkerThreads(num_threads);
    num_threads = std::min<int>(num_threads, std::max<std::size_t>(1, items.size()));
    concurrency_util::LogWorkerThreads(std::cerr, "batch", requested, num_threads);
    // The RAM-derived cache bounds and the RSS cap this run is under (src/core/MemBudget.h), so a
    // log always says what the box was protected by.
    std::cerr << "[batch] " << membudget::Describe() << "\n";

    // Progress of the game each worker slot is running, published by the meter but ONLY while that
    // game belongs to a cell's calibration sample (ai/GameWorkMeter.h). The freeze reads it to prove
    // an unfinished sample game already sits above the sample's middle value.
    std::vector<std::atomic<long long>> slot_units(static_cast<std::size_t>(std::max(1, num_threads)));
    for (std::atomic<long long>& a : slot_units) { a.store(0, std::memory_order_relaxed); }

    // Reduce one job's per-game win turns to its aggregate (average over WINS only --
    // matches GoldFishRunner). Used both for the streamed per-job callback and the
    // final returned vector.
    auto reduce_job = [&](std::size_t j) -> BatchJobResult
    {
        BatchJobResult r;
        r.name         = jobs[j].name;
        // A CONDEMNED cell's remaining games are skipped, so a job can finish short. Skipped slots
        // carry kSkipped and are dropped here rather than folded in: ComputeAvgTurns scores anything
        // <=0 as a LOSS, so leaving them in would report a condemned cell as a pile of losses --
        // a silently wrong number, which is worse than a short one.
        std::vector<int>      wt_played;
        std::vector<uint64_t> dg_played;
        std::vector<int>      gi_played;
        wt_played.reserve(win_turns[j].size());
        dg_played.reserve(digests[j].size());
        gi_played.reserve(win_turns[j].size());
        // THE CALIBRATION RULE, applied here rather than during the run, and this is what makes the
        // abandoned set a function of the DATA instead of the schedule. A calibration game runs
        // without the relative ceiling (it is one of the games that defines it), and once the ceiling
        // freezes the running ones are stopped -- but whether a given sample game was still running
        // at that instant is a race. So the verdict is re-derived here from cost alone: a calibration
        // game is abandoned iff its work reached the ceiling its own sample produced, whether it was
        // stopped mid-flight or finished first. The set is then exactly {g : cost(g) >= ceiling},
        // identical on every machine, and the mid-flight abort is a pure cost saving with no bearing
        // on which games the table keeps.
        //
        // Safe against the reduce racing the freeze: a job holding calibration games also holds the
        // cell's HELD games (the driver's chunk is larger than the calibration window), and those
        // cannot run until the freeze -- so the job cannot complete before the ceiling exists.
        const CellCeiling& jcc = *cell_ceiling[static_cast<std::size_t>(jobs[j].cell_id)];
        const long long    jceil = jcc.frozen.load(std::memory_order_acquire);
        const long long    jprov = jcc.provis.load(std::memory_order_acquire);
        for (std::size_t i = 0; i < win_turns[j].size(); ++i)
        {
            const int gidx = jobs[j].game_index + static_cast<int>(i);
            if (win_turns[j][i] == kSkipped)
            {
                if (abandoned_at[j][i]) { r.abandoned.push_back(gidx); }
                continue;
            }
            // Two limits can apply inside the calibration window and BOTH are re-derived here, so
            // the verdict never depends on which one a thread happened to see first. The frozen
            // ceiling covers the whole window; the provisional one covers the games at or above
            // kCalibPrefix. The OR is what makes it timing-independent: a game cut at the
            // provisional ceiling records a truncated cost that may sit BELOW the frozen ceiling
            // (when the prefix median ran under the full one), and the provisional term catches it
            // regardless -- `recorded >= provisional` is true for every cut game on every machine.
            if (jcc.need > 0 && gidx < jcc.calib
                && ((jceil > 0 && units[j][i] >= jceil)
                    || (jprov > 0 && gidx >= kCalibPrefix && units[j][i] >= jprov)))
            {
                r.abandoned.push_back(gidx);
                continue;
            }
            wt_played.push_back(win_turns[j][i]);
            dg_played.push_back(digests[j][i]);
            gi_played.push_back(gidx);
            r.units_total += units[j][i];
            r.free_turns_total  += free_n[j][i];
            r.extra_turns_total += extra_n[j][i];
            if (s_dump_units) { r.units.push_back(units[j][i]); }
        }
        r.games_played = static_cast<int>(wt_played.size());
        r.win_turns    = wt_played;
        r.digests      = dg_played;
        r.game_indices = gi_played;
        long long sum = 0;
        for (int wt : wt_played) { if (wt > 0) { ++r.games_won; sum += wt; } }
        if (r.games_won > 0) { r.average_win_turn = static_cast<double>(sum) / r.games_won; }
        r.avg_turns = wt_played.empty() ? 0.0 : ComputeAvgTurns(wt_played, jobs[j].max_turns);
        // Case digest: FNV-1a fold of the per-game digests in game (gi) order -- a single
        // fingerprint of the whole case's play. Games in gi order (the vector index), so it is
        // deterministic and order-stable regardless of the pool's execution interleave.
        r.case_digest = batchpartial::FoldCaseDigest(dg_played);
        r.elapsed_ms  = job_ms[j].load(std::memory_order_relaxed);
        r.cpu_ms      = job_cpu_us[j].load(std::memory_order_relaxed) / 1000;
        return r;
    };

    // Per-job remaining-game counters drive the streaming callback: the worker that
    // finishes a job's LAST game reduces it and fires on_job_done. acq_rel on the
    // decrement makes that worker observe every other thread's win_turns writes for
    // the job (disjoint slots + this release/acquire chain). A mutex serialises the
    // callback so streamed output never interleaves. Only armed when streaming.
    std::vector<std::atomic<int>> remaining(jobs.size());
    for (std::size_t j = 0; j < jobs.size(); ++j)
    {
        // MINUS THE INDEX-CARRY SKIPS, or the job never completes. A skipped game produces no work
        // item, so no worker ever decrements for it: counting it here left the counter stuck above
        // zero, on_job_done never fired, and the job's `played=/ms=/units=` summary line was simply
        // ABSENT from the streamed output. That is how the first carried run presented -- correct
        // per-game results, correct deltas, and a `nan` in the ms/game column with no error anywhere.
        remaining[j].store(jobs[j].games - static_cast<int>(jobs[j].skip_games.size()) - n_prefilled[j],
                           std::memory_order_relaxed);
    }
    std::mutex cb_mtx;

    // Re-home the reused games in their new jobs' files BEFORE any game runs, then report every job a
    // resume found already complete: no worker will ever finish a game of it, so nothing else would.
    partials.Repersist();
    if (on_job_done)
    {
        for (std::size_t j = 0; j < jobs.size(); ++j)
        {
            if (n_prefilled[j] == 0 || remaining[j].load(std::memory_order_relaxed) != 0) { continue; }
            BatchJobResult r = reduce_job(j);
            on_job_done(r);
        }
    }

    // Slowest-game heartbeat (see Heartbeat). One running-slot per worker; inert unless
    // MTG_BATCH_HEARTBEAT names a file.
    Heartbeat hb(static_cast<std::size_t>(num_threads), 100);
    // IN-FLIGHT condemnation. A cell's mean cost only sees FINISHED games, so a cell whose sample
    // contains one catastrophic game reads as free and the pool keeps feeding it. A single game
    // already over the per-game limit is proof enough on its own: condemn the cell so its remaining
    // games are skipped. The game in flight still runs to completion (there is no safe way to abort
    // a search mid-node) -- this stops the OTHER nineteen from being dispatched behind it.
    if (condemn.enabled)
    {
        hb.SetInFlightHook([&](const Heartbeat::InFlight& live) {
            auto condemn_cell = [&](int cid, const char* why, double v, double limit) {
                if (cid < 0 || cid >= n_cells) { return; }
                if (cell_depth[cid] <= condemn.never_condemn_depth) { return; }
                if (cell_condemned[cid].exchange(1, std::memory_order_relaxed) != 0) { return; }
                std::fprintf(stderr,
                    "[goldfish] CONDEMNED cell=%s %s %.1f s (limit %.1f); remaining games of this "
                    "cell are skipped\n", cell_name[cid].c_str(), why, v, limit);
            };
            auto condemn_row = [&](int rid, const char* why, double v, double limit) {
                if (rid < 0 || rid >= n_rows) { return; }
                if (row_depth[static_cast<std::size_t>(rid)] <= condemn.never_condemn_depth) { return; }
                if (row_condemned[rid].exchange(1, std::memory_order_relaxed) != 0) { return; }
                const bool fb = row_is_cell[static_cast<std::size_t>(rid)] != 0;
                std::fprintf(stderr,
                    "[goldfish] CONDEMNED %s=%s %s %.1f s/game (limit %.1f); remaining games of "
                    "%s are skipped\n", fb ? "cell" : "row",
                    row_name[static_cast<std::size_t>(rid)].c_str(), why, v, limit,
                    fb ? "this cell" : "every cell of this row");
            };

            // (0) A DRIVER-SUPPLIED verdict channel used to sit here: the driver wrote row names into
            // a control file to condemn a rung its own paired equivalence test had ruled dead, and
            // those verdicts deliberately ignored never_condemn_depth. REMOVED with that rule (user,
            // 2026-08-21). Its stated payoff was capping H4->H5, and with H6 dropped and the ladder
            // capped at H5/V8 there is no expensive top rung left for it to cap -- what remained was
            // a rule that stopped collecting at a sample calibrated to ITS OWN 0.0075-turn threshold
            // while phase D needed 0.0020 from the same games. See the note at the top of
            // scripts/attic/valueleaf_depth_matrix.py for the measured cost of keeping it.

            // (1) Single pathological game, judged while it runs -- a LIVENESS backstop, and only
            // where nothing else is guarding the game.
            //
            // The right response to one pathological game is to abandon THAT GAME, not the cell
            // ("Also worth fixing", docs/design/condemnation-row-average.md). That response now
            // EXISTS and is the per-game work ceiling (ai/GameWorkMeter.h): it stops the game
            // itself, in work units, so the set it drops is a deterministic function of the data and
            // can be shared as a skip list. This rule cannot do the same thing -- it is keyed on
            // WALL CLOCK, so an abort here would drop a different game on a different box, or on the
            // same box under different load, and a wall-clock entry in a table-wide skip list
            // silently makes the matrix unreproducible. So the fix is not to teach this rule to
            // abandon; it is to make it YIELD wherever the deterministic ceiling is already in force.
            //
            // Where it is in force, condemning is not merely disproportionate (one observation
            // against 350 games, and the row loses a whole seed -- which moves a row mean further
            // than the effects the matrix is built to measure) but WRONG ON ITS OWN TERMS: the game
            // is already bounded, so its overrun says the box is loaded or k is too high, neither of
            // which is a property of this depth's tractability. Report and leave the cell alone.
            //
            // Where it is NOT in force -- a legacy manifest with no ceiling at all, or the
            // calibration window of a cell whose ceiling has yet to freeze -- nothing else can stop
            // the game, so the old cell condemnation stands as the backstop it was always meant to
            // be. Deliberately still per CELL and never per row: one game is one observation, and
            // widening the blast radius would take four seeds on it instead of one.
            if (condemn.max_game_sec > 0.0)
            {
                for (const auto& [cid, ms] : live)
                {
                    if (static_cast<double>(ms) <= condemn.max_game_sec * 1000.0) { continue; }
                    if (cid < 0 || cid >= n_cells) { continue; }
                    // A WALL-CLOCK BACKSTOP bounds this game in the rule's OWN currency, which no
                    // unit ceiling can claim -- so where one is armed, `bounded` is not a hopeful
                    // reading of a proxy, it is the thing itself. Both responses below then become
                    // wrong: the game will stop on its own at max_game_wall_sec, so condemning its
                    // cell throws away the REST of the cell's work to solve a problem that is
                    // already solved. This is what lets the backstop REPLACE the cell-condemning
                    // compromise ("losing one cell is bad, a run that cannot terminate is worse")
                    // instead of racing it -- at a 3600 s max_game_sec the hard-overrun branch
                    // below fires at 3 h, which would otherwise condemn the cell just before a
                    // 3.5 h cap abandoned the one game that deserved it.
                    const bool wall_bounded = condemn.max_game_wall_sec > 0.0;
                    const bool bounded =
                        wall_bounded
                        || cell_ceiling[static_cast<std::size_t>(cid)]->frozen.load(
                            std::memory_order_acquire) > 0
                        || cell_abandon_units[static_cast<std::size_t>(cid)] > 0;
                    // A WORK ceiling bounds UNITS, not SECONDS, and the two come apart on exactly
                    // the games this rule exists for. Measured on the Mirrorwing matrix: four games
                    // (one game index, at H1/H2/H3/H4 of one seed) each ran ~6 HOURS without
                    // reaching a 20M-unit ceiling -- under ~900 units/s against the 5k-27k that
                    // typical cells of the same matrix sustain. Pathological games are slow PER
                    // UNIT, not merely long in units. With `bounded` true the wall-clock rule
                    // declined to act, nothing else could, and the pool sat on 4 of 32 cores for
                    // four and a half hours with the run unable to finish.
                    //
                    // So the yield is now BOUNDED itself: past a hard multiple of max_game_sec the
                    // old cell condemnation returns as the backstop. Losing one cell is a bad
                    // outcome; a run that cannot terminate is a worse one, and it takes every cell
                    // with it. The multiple is generous because a legitimately-bounded game should
                    // never reach it -- at the shipped 3600 s limit this fires at 3 hours, and the
                    // games that provoked it were already at six.
                    constexpr double kHardOverrunFactor = 3.0;
                    // ...and for the same reason the hard-overrun backstop stands down under a wall
                    // cap. It exists ONLY because a unit ceiling does not bound time; that premise
                    // is false here.
                    const bool hard_overrun =
                        !wall_bounded
                        && static_cast<double>(ms) > condemn.max_game_sec * kHardOverrunFactor * 1000.0;
                    if (!bounded || hard_overrun)
                    {
                        if (hard_overrun && bounded)
                        {
                            std::fprintf(stderr,
                                "[batch] HARD OVERRUN cell=%s: %.1f s is past %.0fx max_game_sec "
                                "(%.1f s) even though the per-game WORK ceiling is armed -- a unit "
                                "ceiling does not bound wall clock, so condemning as the backstop.\n",
                                cell_name[static_cast<std::size_t>(cid)].c_str(),
                                static_cast<double>(ms) / 1000.0, kHardOverrunFactor,
                                condemn.max_game_sec);
                            std::fflush(stderr);
                        }
                        condemn_cell(cid, "on an IN-FLIGHT game at",
                                     static_cast<double>(ms) / 1000.0, condemn.max_game_sec);
                        continue;
                    }
                    if (cell_overrun_noted[cid].exchange(1, std::memory_order_relaxed) == 0)
                    {
                        std::fprintf(stderr,
                            "[batch] OVER max_game_sec cell=%s: a game has been running %.1f s "
                            "(limit %.1f) but it is bounded by %s, so the cell is NOT condemned. "
                            "If this repeats, the ceiling (abandon_k) is too loose for this cell or "
                            "the box is loaded.\n",
                            cell_name[static_cast<std::size_t>(cid)].c_str(),
                            static_cast<double>(ms) / 1000.0, condemn.max_game_sec,
                            wall_bounded ? "the WALL-CLOCK backstop (max_game_wall_sec)"
                                         : "the cell's per-game WORK ceiling");
                        std::fflush(stderr);
                    }
                }
            }

            // (2) The MEDIAN rule, with in-flight games folded in -- aggregated on the ROW, same
            // unit as the finished-game rule. A running game's elapsed time is a LOWER BOUND on its
            // final cost, and a median is MONOTONE in every element, so raising any of those partial
            // values can only raise the median: this median can therefore only UNDERSTATE the row's
            // final one. If it already exceeds the limit the finished sample must too, so condemning
            // here cannot be a false positive from the partial term -- the same soundness argument
            // the mean version had, and it survives the change of statistic intact. What it catches
            // is the case the finished-only rule is blind to: a row whose expensive games are all
            // still running reads as free until the first one lands, which on an explosive deck is
            // hours.
            if (condemn.median_sec_per_game > 0.0 && condemn.reference_games > 0)
            {
                std::unordered_map<int, std::vector<long long>> agg;   // row -> in-flight elapsed
                for (const auto& [cid, ms] : live)
                {
                    if (cid < 0 || cid >= n_cells) { continue; }
                    agg[cell_row[static_cast<std::size_t>(cid)]].push_back(ms);
                }
                for (const auto& [rid, partial] : agg)
                {
                    if (rid < 0 || rid >= n_rows) { continue; }
                    const int n = row_games[rid].load(std::memory_order_relaxed)
                                + static_cast<int>(partial.size());
                    if (n < condemn.reference_games) { continue; }
                    std::vector<long long> s;
                    {
                        std::lock_guard<std::mutex> lk(row_sample_mtx);
                        s = row_sample[static_cast<std::size_t>(rid)];
                    }
                    s.insert(s.end(), partial.begin(), partial.end());
                    const double med = median_ms(std::move(s));
                    if (med > condemn.median_sec_per_game * 1000.0)
                    { condemn_row(rid, "at a running MEDIAN (in-flight included) of",
                                  med / 1000.0, condemn.median_sec_per_game); }
                }
            }
        });
    }
    hb.Start();

    std::atomic<std::size_t> cursor{0};
    std::vector<std::thread> threads;
    threads.reserve(num_threads);
    JobServer jobserver;   // MTG_JOBSERVER: shared CPU tokens (no-op when unset)

    for (int t = 0; t < num_threads; ++t)
    {
        threads.emplace_back([&, slot = static_cast<std::size_t>(t)]()
        {
            // Reuse one engine across consecutive games of the same job (the common
            // case after the stable sort). Rebuild only on a job change. This is the
            // same per-thread engine lifetime GoldFishRunner uses, so per-game
            // results are byte-identical.
            int                        cached_job = -1;
            std::optional<AIEngine>    ai;
            std::optional<GameEngine>  engine;

            for (;;)
            {
                JobToken token(jobserver);   // held for this game only (see JobServer)
                WorkItem wi;
                if (!pool.Take(wi)) { break; }
                const Job& job = jobs[wi.job];
                const bool condemnable = condemn.enabled && job.depth > condemn.never_condemn_depth;

                // CONDEMNED row or cell: drop this game rather than run it. Checked as the item
                // comes off the queue (not at a barrier), so a cell stops consuming cores the moment
                // it is ruled intractable and every other cell keeps running undisturbed. Either
                // verdict skips: the median rule condemns the ROW, max_game_sec condemns the CELL.
                // `condemnable` (job.depth above the floor) gates the skip so a protected d<=5 job
                // can never be skipped through a shared row/cell key -- the floor is structural, not
                // just a property of who sets the latch.
                if (condemn.enabled && condemnable
                    && (row_condemned[jobs[wi.job].row_id].load(std::memory_order_relaxed) != 0
                        || cell_condemned[jobs[wi.job].cell_id].load(std::memory_order_relaxed) != 0))
                {
                    win_turns[wi.job][wi.game] = kSkipped;
                    // A condemned cell will never finish its calibration sample, so RELEASE the
                    // games it is holding (see CellCeiling::frozen) -- they are about to drain as
                    // skips too. Without this the cell's held games have nothing left that could
                    // promote them and the whole run blocks on the condition variable.
                    {
                        CellCeiling& cc = *cell_ceiling[static_cast<std::size_t>(job.cell_id)];
                        long long expect = 0;
                        if (cc.need > 0)
                        { cc.frozen.compare_exchange_strong(expect, -1, std::memory_order_acq_rel); }
                    }
                    // Finalise in the pool as well: a skipped game is still a game accounted for,
                    // and if `outstanding` never drains the workers wait forever.
                    pool.OnFinished(wi);
                    if (on_job_done && remaining[wi.job].fetch_sub(1, std::memory_order_acq_rel) == 1)
                    {
                        BatchJobResult r = reduce_job(wi.job);
                        std::lock_guard<std::mutex> lk(cb_mtx);
                        on_job_done(r);
                    }
                    continue;
                }

                if (wi.job != cached_job)
                {
                    // The job's VALUE-LEAF ARM must be installed BEFORE the engine is built: the
                    // profile load resolves the sidecar off it, and the search reads it per node.
                    // Set unconditionally (an omitted block resets to "use env"), so a previous
                    // job's arm can never leak into this one through the reused worker thread.
                    valuearm::t_arm = jobs[wi.job].arm;
                    // Same lifetime rule as the arm: set unconditionally so a previous job's
                    // starting life cannot leak into this one through the reused worker thread.
                    gamesetup::t_setup.starting_life       = jobs[wi.job].starting_life;
                    gamesetup::t_setup.opponent_heads      = jobs[wi.job].opponent_heads;
                    gamesetup::t_setup.shuffle_salt        = jobs[wi.job].shuffle_salt;
                    gamesetup::t_setup.shuffle_salt_search = jobs[wi.job].shuffle_salt_search;
                    gamesetup::t_setup.blind_salt          = jobs[wi.job].blind_salt;
                    gamesetup::t_setup.self_life           = -1;
                    gamesetup::t_setup.opponent_life       = jobs[wi.job].target_life;
                    // Same lifetime rule, and it must also precede the engine build: a provider's
                    // cast order is consulted from the first solve onward (see ai/HeuristicArm.h).
                    heurarm::t_arm  = jobs[wi.job].flags;
                    heurarm::t_job_name = jobs[wi.job].name.c_str();   // diagnostic trace attribution only
                    // Same lifetime rule as the arm: set unconditionally (empty => nullptr => the env
                    // default) so a previous job's numbering cannot leak through the reused thread.
                    decknumbering::t_map =
                        jobs[wi.job].numbering.empty() ? nullptr : &jobs[wi.job].numbering;
                    // Load (or hit) the job's profile through the shared cache and hand a copy to the
                    // AIEngine (which owns its own copy). The shared handle is released at the end of this
                    // block; only the AIEngine's copy persists across the job's games.
                    std::shared_ptr<const MulliganProfile> prof =
                        profile_cache.get(job.profile_path, job.arm.value_profile,
                                          job.exh_profile, job.exh_bottom);
                    // MTG_BATCH_STATE_DUMP=<substr>: pool-invariance instrument (default off; the
                    // value is a job-name substring filter, so raw getenv, not EnvOn). At every job
                    // switch whose name matches, print a content fingerprint of the profile handed to
                    // this worker's engine plus the ambient per-thread config. Diffing these lines
                    // between a clean and a poisoned pool localises which engine INPUT differs
                    // (built for the 2026-08-26 batch-pool contamination; kept for the next wild one).
                    {
                        static const char* s_sd = std::getenv("MTG_BATCH_STATE_DUMP");
                        if (s_sd && *s_sd && job.name.find(s_sd) != std::string::npos)
                        {
                            const MulliganProfile& mp = *prof;
                            long long vsum = mp.value_model.intercept;
                            for (long long c : mp.value_model.coefs) { vsum += c; }
                            long long esum = mp.eval_model.intercept;
                            for (long long c : mp.eval_model.coefs) { esum += c; }
                            double csum = 0; std::size_t cn = 0;
                            for (const auto& kv : mp.card_scores)
                            { cn += kv.second.size(); for (double d : kv.second) { csum += d; } }
                            unsigned hflags = 0;
                            for (std::size_t i = 0; i < heurarm::t_arm.size(); ++i)
                            { hflags = hflags * 31u + static_cast<unsigned>(heurarm::t_arm[i] + 1); }
                            std::fprintf(stderr,
                                "[statedump] job=%s prof=%p ek=%p ekB=%zu ekN=%zu bot=%d "
                                "vsum=%lld vtr=%zu esum=%lld etr=%zu vtd=%d vnf=%d vial=%d "
                                "cs=%zu/%.3f lands=%d..%d thr=%.3f vp=%d/%d/%d "
                                "arm=%d/%d/%d/%.3f/%s life=%d heads=%d salt=%lld/%lld num=%p hf=%u depth=%d bud=%d sm=%d\n",
                                job.name.c_str(), (const void*)prof.get(),
                                (const void*)mp.exhaustive_keep.get(),
                                mp.exhaustive_keep ? mp.exhaustive_keep->buckets.size() : 0,
                                mp.exhaustive_keep ? mp.exhaustive_keep->name_to_bucket.size() : 0,
                                mp.exhaustive_keep ? (int)mp.exhaustive_keep->bottoming_enabled : -1,
                                vsum, mp.value_model.trees.size(), esum, mp.eval_model.trees.size(),
                                mp.value_trust_depth, (int)mp.value_no_fallback,
                                GoldFishRunner::DeckVialTargetMv(job.deck),
                                cn, csum, mp.min_lands, mp.max_lands, mp.hand_score_threshold,
                                mp.value_play.target_depth, mp.value_play.budget_ms,
                                (int)mp.value_play.enabled,
                                valuearm::t_arm.value_model, valuearm::t_arm.value_min_depth,
                                valuearm::t_arm.esc_to_trust, valuearm::t_arm.trust_slack,
                                valuearm::t_arm.value_profile.empty() ? "-" : valuearm::t_arm.value_profile.c_str(),
                                gamesetup::t_setup.starting_life,
                                gamesetup::t_setup.opponent_heads,
                                (long long)gamesetup::t_setup.shuffle_salt,
                                (long long)gamesetup::t_setup.shuffle_salt_search,
                                (const void*)decknumbering::t_map, hflags,
                                job.depth, job.budget_ms, (int)job.second_main);
                        }
                    }
                    ai.emplace(*prof, job.depth, job.budget_ms);
                    ai->SetSearchPostCombat(job.second_main);
                    engine.emplace(*ai);
                    cached_job = wi.job;
                }

                // Global game number = the job's chunk offset + the local index. The shuffle seed
                // stays seed+local (a chunk's "seed" already carries the offset), but the spawn
                // schedule and the logged index are GLOBAL, so a chunk reproduces the corresponding
                // `--seed (base+off) --game-index off` single run exactly. game_index is 0 for a
                // whole-run job, which is every pre-existing manifest.
                const int global_gi = job.game_index + wi.game;
                // INDEX-CARRY (MTG_INDEX_CARRY, see core/IndexCarry.h): record which card INDICES
                // this game could ever have seen, so a later screen can SKIP the games that cannot
                // see a changed card and carry the base result instead. Armed BEFORE SetupGame on
                // purpose -- setup shuffles and takes the mulligans, and every mulligan draws, so
                // accessibility starts there and not at RunGame. One Sink per game, cleared below,
                // so a pooled worker can never carry one game's mask into the next.
                indexcarry::Sink icarry;
                if (s_index_carry) { indexcarry::t_sink = &icarry; }
                GameState state = GoldFishRunner::SetupGame(
                    job.deck, job.seed + static_cast<uint64_t>(wi.game), global_gi,
                    job.legacy_passive_opponent_lands, job.legacy_shared_shuffle_ordinal);
                GoldFishRunner::PopulateOpponentSpawns(state, global_gi);

                // Attach a logger for the play fingerprint. Default: DIGEST-ONLY (no structure
                // built, no disk -- cheap). With trace_dir set: a FULL logger that also builds
                // the structural trace and writes it to disk (used to inspect an unpruned run's
                // better line without re-running -- esp. valuable for the pathological deep-tail
                // games you never want to recompute). Fold* runs before the digest_only early-out
                // in every log method, so the digest is identical either way -> win turns and
                // digests are byte-identical whether or not tracing is on. Reset per game via
                // StartGame. Records only the real game's decisions (m_logger is nulled in the
                // search rollouts), so it does not perturb play.
                // Forced-mulligan directive, applied PER GAME and unconditionally (see
                // Job::fm_count). The else-branch is load-bearing, not defensive: the engine is
                // cached across consecutive games and rebuilt only on a job CHANGE, so a job
                // carrying no spec can inherit the previous job's forced hand on the same thread --
                // a wrong-but-plausible result that nothing downstream could detect.
                if (job.fm_count >= 0) { ai->SetForcedMulligan(job.fm_count, job.fm_bottom); }
                else                   { ai->ClearForcedMulligan(); }

                hb.SetRunning(slot, job.name, global_gi, job.cell_id);
                const bool trace = !trace_dir.empty();
                GameLogger dlog(/*digest_only=*/!trace);
                dlog.StartGame(std::string(), global_gi, job.name, job.seed + wi.game, {});
                engine->SetLogger(&dlog);
                const auto g_t0 = std::chrono::steady_clock::now();
                const long long g_cpu0 = ThreadCpuUs();
                t_pwt_game_viol = 0; t_pwt_game_refused = 0; t_pwt_game_single = 0;   // MTG_PREPAY_WILD_AUDIT per-game counts
                // Arm the per-game work ceiling (see ai/GameWorkMeter.h). Paired with End() below so
                // a pooled worker thread can never carry one game's meter into the next; Begin also
                // resets, so the pairing is belt-and-braces rather than load-bearing.
                //
                // The FROZEN relative ceiling wins when the cell has one; the absolute number is the
                // fallback and is also what guards the calibration window itself (Job::abandon_k).
                // A calibration game is identified by GLOBAL index, so which games are exempt does
                // not depend on the order the pool happened to run them in.
                CellCeiling& cc = *cell_ceiling[static_cast<std::size_t>(job.cell_id)];
                const bool is_calib = cc.need > 0 && global_gi < cc.calib;
                const long long frozen = cc.frozen.load(std::memory_order_acquire);
                // A calibration game starting after the PROVISIONAL ceiling exists is bounded by it
                // from its first node, rather than only through the late-limit channel.
                const long long late_now = is_calib ? cc.late.load(std::memory_order_acquire) : 0;
                const long long ceiling =
                    (!is_calib && frozen > 0) ? frozen
                                              : (late_now > 0 ? late_now : job.abandon_units);
                gamework::Begin(ceiling);
                // THE WALL-CLOCK BACKSTOP, after Begin (which disarms it) and before the game runs.
                // Applies to CALIBRATION games too, deliberately: the calibration window is where
                // the worst game on record lived (FiveColour V5 game 6, 82.3% of its cell's total
                // cost, inside the window where no ceiling could reach it), so exempting it would
                // leave the hole open in exactly the place it has already cost the most.
                if (condemn.max_game_predict_sec > 0.0 || condemn.max_game_wall_sec > 0.0)
                {
                    gamework::ArmDeadline(condemn.max_game_predict_sec, condemn.max_game_wall_sec);
                }
                // A calibration game PUBLISHES its progress and watches the cell's ceiling, so the
                // freeze on another thread can (a) prove this game is above the sample's middle
                // value and stop waiting for it, and (b) stop it the moment the ceiling exists.
                // Registered here rather than inside Begin so the slot bookkeeping and the sample
                // stay under the same lock.
                if (is_calib && frozen == 0)
                {
                    {
                        std::lock_guard<std::mutex> lk(cc.m);
                        cc.running_slots.push_back(static_cast<int>(slot));
                    }
                    gamework::PublishTo(&slot_units[slot], &cc.late);
                }
                const long long e0[9] = { escstats::t_take_n, escstats::t_take_u, escstats::t_disc_n, escstats::t_disc_u, escstats::t_disc_ver_n, escstats::t_disc_ver_earlier, escstats::t_disc_ver_equal, escstats::t_disc_rescued_n, escstats::t_disc_rescued_main_n };
                escstats::t_job = job.name.c_str(); escstats::t_gi = wi.game;
                const long long pbp0 = TurnSolver::PutBackPriceCharged();
                state.ctrl_block = job.ctrl_block;   // 0 unless the job set ctrl_block (control replays only)
                ctrlinject::Install(job.ctrl_inject, job.ctrl_record, job.name.c_str(), global_gi, state);
                ctrlinject::SetBlockEnumerate(job.ctrl_block_enum);
                ctrlsched::Install(job.ctrl_log_cards, job.name.c_str(), global_gi,
                                   static_cast<long long>(job.seed) + wi.game, state);   // inert unless ctrl_log_cards
                int wt = 0;
                std::uint64_t duel_digest = 0;
                long long duel_cpu_us = 0;   // a duel's work runs on its two side threads, not this one
                if (job.duel)
                {
                    // DUEL (docs/design/duel-s1-plan.md): the game is a mirrored duel; `state` and this worker's engine
                    // are not used. win turn = A's winning round, else -1 (B won, a draw, or unresolved).
                    const Job::DuelSpec& ds = *job.duel;
                    // One side pair's DuelConfig from a duel job (this job, or a DPE arm / continuation job).
                    auto make_dc = [&](const Job& jb) -> duel::DuelConfig
                    {
                        const Job::DuelSpec& ds = *jb.duel;
                        duel::DuelConfig dc;
                        dc.a.name = "A";
                        dc.a.deck = &jb.deck;
                        dc.a.profile = profile_cache.get(jb.profile_path, jb.arm.value_profile, jb.exh_profile, jb.exh_bottom);
                        dc.a.depth = jb.depth;
                        dc.a.budget_ms = jb.budget_ms;
                        dc.a.second_main = jb.second_main;
                        dc.a.seed = jb.seed + static_cast<uint64_t>(wi.game);
                        dc.a.blocks = ds.a_blocks;
                        dc.a.channel = ds.a_channel;
                        dc.a.life_taken_only = ds.a_life_taken;
                        dc.a.race = ds.a_race;
                        dc.a.land_life = ds.a_land_life;
                        dc.a.gifts = ds.a_gifts;
                        dc.a.fetch_mode = ds.a_fetch;
                        dc.a.ee_tutor = ds.a_ee_tutor;
                        dc.a.ee_cast_draft = ds.a_ee_cast;
                        dc.a.vexing_defender = ds.a_vexing;
                        dc.a.block_prune = ds.a_block_prune;
                        dc.a.respond = ds.a_respond;
                        dc.a.nc = ds.a_nc;
                        dc.a.nc_known = ds.a_nc_known;
                        dc.a.develop = ds.a_develop;
                        dc.a.develop_turns = ds.a_develop_turns > 0 ? ds.a_develop_turns : ds.develop_turns;
                        dc.a.fov_turns = ds.fov_window_turns;
                        dc.a.fov_close_opp = ds.fov_close_opp;
                        dc.a.fov_k = ds.a_fov_k;
                        dc.a.nc_k = ds.a_nc_k;
                        dc.a.start_perms = ds.a_start_perms;
                        dc.a.develop_alt = ds.a_develop_alt;
                        dc.a.pitch_res = ds.a_pitch_res;
                        dc.a.fov_race_ties = ds.a_fov_race;
                        dc.a.turn_budget_ms = ds.a_turn_budget_ms;
                        dc.a.arm = jb.arm;
                        dc.a.flags = jb.flags;
                        dc.a.job_name = jb.name.c_str();
                        dc.a.starting_life = jb.starting_life;
                        dc.a.self_life = ds.a_start_life;
                        dc.a.other_life = ds.b_start_life;
                        if (!ds.a_force_mull.empty()) { ParseForcedMulliganSpec(ds.a_force_mull, dc.a.fm_count, dc.a.fm_bottom); }
                        dc.a.provider = ds.a_prov;
                        if (!jb.duel_mull_key_a.empty())
                        {
                            dc.a.share_key = jb.duel_mull_key_a + "|seed=" + std::to_string(dc.a.seed) + "|gi="
                                           + std::to_string(global_gi) + "|mt=" + std::to_string(jb.max_turns)
                                           + "|ab=" + std::to_string(jb.abandon_units)
                                           + (ds.a_nc ? "|nc=1" : "")
                                           + LifeKey(ds.a_start_life, ds.b_start_life)    // seat lives (unset: no key)
                                           + duel::ForceMullKey(ds.a_force_mull);          // forced keep (unset: no key)
                        }
                        dc.b.name = "B";
                        dc.b.deck = &ds.deck;
                        dc.b.profile = profile_cache.get(ds.profile_path, std::string(), ds.exh_profile);
                        dc.b.depth = ds.depth;
                        dc.b.budget_ms = ds.budget_ms;
                        dc.b.second_main = ds.second_main;
                        dc.b.seed = ds.seed + static_cast<uint64_t>(wi.game);
                        dc.b.job_name = jb.name.c_str();
                        dc.b.game_index = ds.game_index >= 0 ? ds.game_index + wi.game : -1;
                        dc.b.blocks = ds.b_blocks;
                        dc.b.channel = ds.b_channel;
                        dc.b.life_taken_only = ds.b_life_taken;
                        dc.b.race = ds.b_race;
                        dc.b.land_life = ds.b_land_life;
                        dc.b.gifts = ds.b_gifts;
                        dc.b.fetch_mode = ds.b_fetch;
                        dc.b.ee_tutor = ds.b_ee_tutor;
                        dc.b.ee_cast_draft = ds.b_ee_cast;
                        dc.b.vexing_defender = ds.b_vexing;
                        dc.b.block_prune = ds.b_block_prune;
                        dc.b.respond = ds.b_respond;
                        dc.b.nc = ds.b_nc;
                        dc.b.nc_known = ds.b_nc_known;
                        dc.b.develop = ds.b_develop;
                        dc.b.develop_turns = ds.b_develop_turns > 0 ? ds.b_develop_turns : ds.develop_turns;
                        dc.b.fov_turns = ds.fov_window_turns;
                        dc.b.fov_close_opp = ds.fov_close_opp;
                        dc.b.fov_k = ds.b_fov_k;
                        dc.b.nc_k = ds.b_nc_k;
                        dc.b.start_perms = ds.b_start_perms;
                        dc.b.develop_alt = ds.b_develop_alt;
                        dc.b.pitch_res = ds.b_pitch_res;
                        dc.b.fov_race_ties = ds.b_fov_race;
                        dc.b.turn_budget_ms = ds.b_turn_budget_ms;
                        dc.b.starting_life = jb.starting_life;
                        dc.b.self_life = ds.b_start_life;
                        dc.b.other_life = ds.a_start_life;
                        if (!ds.b_force_mull.empty()) { ParseForcedMulliganSpec(ds.b_force_mull, dc.b.fm_count, dc.b.fm_bottom); }
                        dc.b.flags = ds.b_flags;   // "b_flags" (unset = B's env defaults, as before)
                        dc.b.provider = ds.b_prov;
                        if (ds.share_mulligan)
                        {
                            // Side B plays with its "b_flags" arms (default: none), so its mulligan is a function of these.
                            dc.b.share_key = "B|" + ds.deck_path + "|" + ds.profile_path + "|exh=" + ds.exh_profile
                                           + "|d=" + std::to_string(ds.depth)
                                           + "|b=" + std::to_string(ds.budget_ms) + "|sm=" + std::to_string(ds.second_main)
                                           + "|sl=" + std::to_string(jb.starting_life) + "|seed=" + std::to_string(dc.b.seed)
                                           + "|gi=" + std::to_string(dc.b.game_index >= 0 ? dc.b.game_index : global_gi)
                                           + "|mt=" + std::to_string(jb.max_turns) + "|ab=" + std::to_string(jb.abandon_units)
                                           + "|prov=" + (ds.b_prov != nullptr ? ds.b_prov->DuelMulliganKey() : std::string("goldfish"))
                                           + (ds.b_nc ? "|nc=1" : "")
                                           + (ds.b_flags_key.empty() ? std::string() : "|bf=" + ds.b_flags_key)
                                           + LifeKey(ds.b_start_life, ds.a_start_life)
                                           + duel::ForceMullKey(ds.b_force_mull);
                        }
                        dc.game_index = global_gi;
                        dc.max_turns = jb.max_turns;
                        dc.abandon_units = jb.abandon_units;
                        dc.stop_after_round = ds.stop_after_round;
                        dc.log = ds.log;
                        dc.job = jb.name.c_str();
                        if (!trace_dir.empty()) { dc.trace_dir = trace_dir.string(); }
                        return dc;
                    };
                    duel::DuelConfig dc = make_dc(job);
                    duel::DuelResult dr;
                    long long dpe_arm_cpu_us = 0;   // DPE: the other arm's run (Job::Dpe)
                    // A wire failure of the split / peer route (duel::wire::ProtocolGap: an operation the protocol cannot
                    // carry) fails THIS duel only: it is logged, counted as a gap (not comparable) and recorded as
                    // abandoned, and the pooled batch goes on.
                    try {
                    if (job.dpe)
                    {
                        // DPE (Job::Dpe): this job's game with the DPE control (the locate trace, or one re-drawn
                        // continuation), then the other arm's from the same snapshot with the same re-draw. The
                        // arm switches to the continuation's levers (default: this job's) after the divergent half-turn;
                        // with the shortcut it stops where its position equals this job's there, and its result is this
                        // job's (the same position played on with the same levers).
                        const Job::Dpe& dp = *job.dpe;
                        std::optional<duel::DuelConfig> dc_cont;
                        if (dp.cont) { dc_cont.emplace(make_dc(*dp.cont)); }
                        duel::DpeCtl cx = dp.ctl;
                        cx.cont = dc_cont ? &*dc_cont : nullptr;
                        dc.dpe = &cx;
                        duel::t_scorer_lib_off = ds.scorer_lib_off;
                        dr = duel::RunDuel(dc);
                        duel::t_scorer_lib_off = false;
                        if (dp.arm)
                        {
                            if (dp.arm->game_index != job.game_index || dp.arm->seed != job.seed
                                || dp.arm->duel->seed != ds.seed || dp.arm->duel->game_index != ds.game_index)
                            { throw std::runtime_error("dpe: arm job " + dp.arm->name + " is not the same deal as " + job.name); }
                            duel::DuelConfig dcy = make_dc(*dp.arm);
                            duel::DpeCtl cy = dp.ctl;
                            cy.cont = dc_cont ? &*dc_cont : &dc;
                            if (dp.arm_redraw != 0) { cy.redraw = dp.arm_redraw; }
                            else if (dp.shortcut && dr.dpe_reached && !dr.dpe_after.empty()) { cy.stop_digest = dr.dpe_after; }
                            dcy.dpe = &cy;
                            duel::t_scorer_lib_off = dp.arm->duel->scorer_lib_off;
                            const duel::DuelResult dry = duel::RunDuel(dcy);
                            duel::t_scorer_lib_off = false;
                            auto who = [](const duel::DuelResult& r, bool same_as_x, const duel::DuelResult& x) -> const char*
                            {
                                const duel::DuelResult& w = same_as_x ? x : r;
                                return w.abandoned ? "abandoned" : w.draw ? "draw" : w.winner == 1 ? "A" : w.winner == 2 ? "B" : "none";
                            };
                            std::fprintf(stderr,
                                         "[dpe] job=%s arm=%s gi=%d half=%d m=%llu round=%d mover=%s x=%s y=%s same=%d "
                                         "x_round=%d y_round=%d x_cpu_ms=%lld y_cpu_ms=%lld reached=%d/%d pre=%s/%s drawn=%s/%s "
                                         "after=%s/%s\n",
                                         job.name.c_str(), dp.arm->name.c_str(), global_gi, dp.ctl.half,
                                         static_cast<unsigned long long>(dp.ctl.redraw), dr.dpe_round,
                                         dr.dpe_mover == 1 ? "A" : dr.dpe_mover == 2 ? "B" : "-", who(dr, false, dr),
                                         who(dry, dry.dpe_stopped, dr), dry.dpe_stopped ? 1 : 0, dr.round,
                                         dry.dpe_stopped ? dr.round : dry.round, (dr.a_cpu_us + dr.b_cpu_us) / 1000,
                                         (dry.a_cpu_us + dry.b_cpu_us) / 1000, dr.dpe_reached ? 1 : 0,
                                         dry.dpe_reached ? 1 : 0, dr.dpe_pre.c_str(), dry.dpe_pre.c_str(),
                                         dr.dpe_drawn.c_str(), dry.dpe_drawn.c_str(), dr.dpe_after.c_str(),
                                         dry.dpe_after.c_str());
                            dpe_arm_cpu_us = dry.a_cpu_us + dry.b_cpu_us;   // the job's CPU covers both arms
                        }
                        else if (dp.ctl.half >= 0)
                        {
                            // One arm alone (the recovery replay: "cont" names the levers after the half-turn).
                            const char* w = dr.abandoned ? "abandoned" : dr.draw ? "draw" : dr.winner == 1 ? "A"
                                          : dr.winner == 2 ? "B" : "none";
                            std::fprintf(stderr,
                                         "[dpe] job=%s arm=- gi=%d half=%d m=%llu round=%d mover=%s x=%s y=- same=0 "
                                         "x_round=%d y_round=0 x_cpu_ms=%lld y_cpu_ms=0 reached=%d/0 pre=%s/- drawn=%s/- "
                                         "after=%s/-\n",
                                         job.name.c_str(), global_gi, dp.ctl.half,
                                         static_cast<unsigned long long>(dp.ctl.redraw), dr.dpe_round,
                                         dr.dpe_mover == 1 ? "A" : dr.dpe_mover == 2 ? "B" : "-", w, dr.round,
                                         (dr.a_cpu_us + dr.b_cpu_us) / 1000, dr.dpe_reached ? 1 : 0, dr.dpe_pre.c_str(),
                                         dr.dpe_drawn.c_str(), dr.dpe_after.c_str());
                        }
                    }
                    else if (ds.split)
                    {
                        duel::SplitPaths sp;
                        sp.a = duel::SplitSide{ job.deck_path, job.profile_path, job.exh_profile, job.exh_bottom,
                                                job.arm.value_profile, ds.a_prov != nullptr };
                        sp.b = duel::SplitSide{ ds.deck_path, ds.profile_path, ds.exh_profile, -1, std::string(),
                                                ds.b_prov != nullptr };
                        dr = duel::RunDuelSplit(dc, sp, OpponentServer());
                        std::fprintf(stderr, "[duel-split] job=%s gi=%d gaps=%d\n", job.name.c_str(), global_gi, dr.proc_gaps);
                    }
                    else if (ds.peer > 0)
                    {
                        duel::t_fc_diag = ds.fc_diag;
                        dr = duel::RunDuelPeer(dc, ((ds.peer - 1) & 1) != 0, ((ds.peer - 1) & 2) != 0);
                        if (dr.proc_gaps > 0)
                        { std::fprintf(stderr, "[duel-split] job=%s gi=%d gaps=%d\n", job.name.c_str(), global_gi, dr.proc_gaps); }
                    }
                    else { duel::t_scorer_lib_off = ds.scorer_lib_off; dr = duel::RunDuel(dc); duel::t_scorer_lib_off = false; }
                    } catch (const duel::wire::ProtocolGap& e) {
                        dr = duel::DuelResult{};
                        dr.abandoned = true;
                        dr.proc_gaps = 1;
                        std::fprintf(stderr, "[duel-split] job=%s gi=%d FAILED %s\n", job.name.c_str(), global_gi, e.what());
                        std::fprintf(stderr, "[duel-split] job=%s gi=%d gaps=%d\n", job.name.c_str(), global_gi, dr.proc_gaps);
                    }
                    wt = dr.abandoned ? GameEngine::kAbandoned : dr.winner == 1 ? dr.round : -1;
                    duel_digest = dr.a_digest * 1099511628211ull ^ dr.b_digest;
                    duel_cpu_us = dr.a_cpu_us + dr.b_cpu_us + dpe_arm_cpu_us;
                    std::fprintf(stderr,
                                 "[duel] job=%s gi=%d a_seed=%llu b_seed=%llu a_play=%d parity=%s winner=%s round=%d "
                                 "a_life=%d b_life=%d a_digest=%016llx b_digest=%016llx msgs=%d blocks=%d units=%lld "
                                 "a_cpu_ms=%lld b_cpu_ms=%lld\n",
                                 job.name.c_str(), global_gi, static_cast<unsigned long long>(dc.a.seed),
                                 static_cast<unsigned long long>(dc.b.seed), dr.a_on_play ? 1 : 0,
                                 dr.parity_forced ? "forced" : "ok",
                                 dr.abandoned ? "abandoned" : dr.draw ? "draw" : dr.winner == 1 ? "A" : dr.winner == 2 ? "B" : "none",
                                 dr.round, dr.a_life, dr.b_life, static_cast<unsigned long long>(dr.a_digest),
                                 static_cast<unsigned long long>(dr.b_digest), dr.msgs, dr.blocks_searched, dr.units,
                                 dr.a_cpu_us / 1000, dr.b_cpu_us / 1000);
                    for (int sd = 0; sd < 2; ++sd)
                    {
                        const duel::DuelResult::SideCost& c = sd == 0 ? dr.a_cost : dr.b_cost;
                        std::fprintf(stderr,
                                     "[duel-cost] job=%s gi=%d side=%s setup_cpu_ms=%lld fresh=%d/%lld/%lld "
                                     "live=%d/%lld/%lld skippable=%d/%lld/%lld blk=%d/%lld/%lld hand=%s mull=%s la=%lld/%lld prn=%lld/%lld "
                                     "rsp=%d/%d/%lld dev=%d/%lld/%lld dalt=%lld pitch=%d/%d lands=%s xc=%d/%d/%lld ext=%d gift=%d ret=%d mill=%d gd=%d/%d/%d/%d/%lld\n",
                                     job.name.c_str(), global_gi, sd == 0 ? "A" : "B", c.setup_cpu_us / 1000,
                                     c.fresh_n, c.fresh_units, c.fresh_cpu_us / 1000, c.live_n, c.live_units,
                                     c.live_cpu_us / 1000, c.skip_n, c.skip_units, c.skip_cpu_us / 1000,
                                     c.blk_calls, c.blk_cands, c.blk_cpu_us / 1000, c.hand.c_str(),
                                     c.mull == 2 ? "shared" : c.mull == 1 ? "computed" : "own", c.la_calls, c.la_cands,
                                     c.blk_pruned, c.la_pruned, c.rsp_wave, c.rsp_fov, c.la_wave, c.dev_n,
                                     c.dev_cpu_us / 1000, c.dev_added, c.dev_alt_used, c.pitch_n, c.pitch_ties,
                                     c.lands.empty() ? "-" : c.lands.c_str(), c.xc, c.xc_hold, c.xc_cpu_us / 1000,
                                     c.extra_turns, c.gifts, c.returns, c.milled, c.gd_searched, c.gd_pruned,
                                     c.gd_orch_held, c.gd_cu_sac, c.gd_cpu_us / 1000);
                    }
                    std::fflush(stderr);
                }
                else { wt = engine->RunGame(state, job.max_turns); }
                escstats::t_job = nullptr; escstats::t_gi = -1;
                ctrlinject::FinishGame(state, wt);   // no-op unless the job set ctrl_inject / ctrl_record
                ctrlinject::Clear();
                ctrlsched::FinishGame(state);        // closes the presence intervals; no-op unless ctrl_log_cards
                ctrlsched::Clear();
                // FREE TURNS (MTG_FREE_TURNS): one line per game that took any, so a measurement can report the
                // credited win turn (wt) beside the RAW round (wt + free). Never printed with the flag off.
                if (state.free_turns_taken != 0)
                {
                    std::fprintf(stderr, "[free-turn] job=%s gi=%d wt=%d free=%d raw=%d opp_slot=%d trait=%d\n",
                                 job.name.c_str(), global_gi, wt, static_cast<int>(state.free_turns_taken),
                                 wt > 0 ? wt + static_cast<int>(state.free_turns_taken) : wt,
                                 static_cast<int>(state.opponent_slot), state.deck_has_free_turn ? 1 : 0);
                }
                const long long g_units = gamework::Used();
                // MTG_PUTBACK_PRICE_LOG (diagnostic, default off): the units this game's put-back price
                // charged, so a price A/B can report units NET of the price (the work actually done).
                static const bool s_pbp_log = EnvOn("MTG_PUTBACK_PRICE_LOG");
                if (s_pbp_log)
                {
                    std::fprintf(stderr, "[pbprice] job=%s gi=%d units=%lld price=%lld\n", job.name.c_str(),
                                 global_gi, g_units,
                                 TurnSolver::PutBackPriceCharged() - pbp0);
                }
                if (s_esc_job_stats)
                {
                    const long long e1[9] = { escstats::t_take_n, escstats::t_take_u, escstats::t_disc_n, escstats::t_disc_u, escstats::t_disc_ver_n, escstats::t_disc_ver_earlier, escstats::t_disc_ver_equal, escstats::t_disc_rescued_n, escstats::t_disc_rescued_main_n };
                    for (int q = 0; q < 9; ++q) { esc_job[wi.job][q].fetch_add(e1[q] - e0[q], std::memory_order_relaxed); }
                }
                // Read BEFORE End(), which resets both (same rule as Used() above).
                const gamework::Cause g_cause   = gamework::AbandonCause();
                const double          g_elapsed = gamework::Elapsed();
                const double          g_fired   = gamework::FiredAt();   // when the backstop fired
                // MTG_BACKSTOP_GAP_STATS (diagnostic, print-only; see gamework::GapStats): the longest wall
                // gap between deadline reads in this game, now and under the pre-2026-10-21 schedule.
                if (gamework::GapStatsOn() && g_elapsed > 0.0)
                {
                    const gamework::GapStats& gg = gamework::Gaps();
                    std::fprintf(stderr,
                                 "[backstop-gaps] job=%s gi=%d elapsed=%.1fs units=%lld | longest gap between "
                                 "deadline reads %.2fs (ending at %.1fs) | under the old 4096-unit schedule %.2fs "
                                 "(ending at %.1fs)\n",
                                 job.name.c_str(), global_gi, g_elapsed, g_units, gg.max, gg.max_at,
                                 gg.lg_max, gg.lg_max_at);
                }
                gamework::End();
                if (wt == GameEngine::kAbandoned)
                {
                    // VOID, not a loss. kSkipped is dropped by reduce_job, so an abandoned game does
                    // not drag the cell's average toward max_turns+1 -- which is the whole point:
                    // scoring it as a loss would make skipping CHANGE the number we are measuring.
                    wt = kSkipped;
                    abandoned_at[wi.job][wi.game] = 1;
                    // The caller needs to know WHICH game, in the same self-contained form as
                    // SLOW-GAME, because the skip list is per (deck, seed, offset) and is what every
                    // other cell filters on. Units, not ms: the decision was deterministic and the
                    // reader must be able to reproduce it.
                    //
                    // ...UNLESS the WALL-CLOCK BACKSTOP fired, in which case it was NOT deterministic
                    // and the line says so in its own tag. Three things ride on the distinction:
                    // a wall-cut run is not reproducible from the data alone, so an A/B against it
                    // is not a like-for-like comparison; the backstop firing at all means the unit
                    // ceiling (abandon_k / abandon_units) failed to bound this cell, and THAT is the
                    // bug to fix rather than the cap to tighten; and a stage-1 PREDICT cut is the
                    // one that can be wrong about a game (see kPredictSafety), so it has to be
                    // findable afterwards.
                    const char* tag = (g_cause == gamework::Cause::kWall)    ? "ABANDONED-WALL"
                                    : (g_cause == gamework::Cause::kPredict) ? "ABANDONED-PREDICT"
                                                                             : "ABANDONED";
                    // With a deadline armed, WHEN the game was cut too: elapsed minus that is the time it
                    // took to unwind after the cut, and (for a wall cut) that minus the cap is how late
                    // the cap was noticed -- the two ways a cut can land late (docs/design/per-game-wall-
                    // clock-backstop.md, "Uncharged loops").
                    char fired_txt[48] = "";
                    if (g_fired > 0.0)
                    { std::snprintf(fired_txt, sizeof fired_txt, " (fired at %.1fs)", g_fired); }
                    std::fprintf(stderr,
                                 "[goldfish] %s job=%s gi=%d units=%lld limit=%lld cause=%s "
                                 "elapsed=%.1fs%s  repro: --seed %llu --game-index %d --games 1\n",
                                 tag, job.name.c_str(), global_gi, g_units, ceiling,
                                 gamework::CauseName(g_cause), g_elapsed, fired_txt,
                                 static_cast<unsigned long long>(job.seed
                                                                 + static_cast<uint64_t>(wi.game)),
                                 global_gi);
                    if (g_cause == gamework::Cause::kWall || g_cause == gamework::Cause::kPredict)
                    {
                        std::fprintf(stderr,
                            "[batch]    ^ the per-game WORK ceiling did not bound this game: %lld of "
                            "%lld units in %.1f s (%.0f units/s). The backstop is a failsafe, not the "
                            "primary rule -- if this repeats, abandon_k/abandon_units is mis-set for "
                            "this cell.\n",
                            g_units, ceiling, g_elapsed,
                            g_elapsed > 0.0 ? static_cast<double>(g_units) / g_elapsed : 0.0);
                    }
                    std::fflush(stderr);
                }
                // CALIBRATION. Fold this game into its cell's sample and, on the last one, FREEZE the
                // ceiling. Done before OnFinished below, so the games this cell has parked are
                // promoted into a pool that already knows the ceiling. Reported on stderr because the
                // driver has to store it: the calibration games do not appear in the manifest of a
                // later resume, so without the recorded number that resume would run unbounded --
                // and a ceiling recomputed from a different sample would abandon a different set,
                // which is exactly the reproducibility this whole mechanism is built on.
                if (is_calib)
                {
                    std::lock_guard<std::mutex> lk(cc.m);
                    // A game CUT at a ceiling enters the sample as THE CEILING, not as the units it
                    // happened to have when the abort landed. That number is timing-dependent (the
                    // limit is read on another thread, on a publish stride), and feeding it into a
                    // median would make the frozen ceiling machine-dependent -- the one property
                    // this whole mechanism is built on. Substituting the limit is exact rather than
                    // approximate for the median's purposes: a cut game is by definition at or above
                    // the limit and every uncut game is below it, so the ORDER is preserved and the
                    // median is identical to what the true costs would have given (unless half the
                    // sample was cut, which is a cell in far worse trouble than its ceiling).
                    // A game cut by the WALL-CLOCK backstop instead lands here at its own g_units,
                    // because min() below leaves it alone (it is by construction BELOW the ceiling
                    // it never reached). That is the right entry: it is a censored observation
                    // recorded at its censoring point, so it still orders correctly against every
                    // uncut game and the median is unmoved unless half the sample was cut -- a cell
                    // in far worse trouble than its ceiling. The residual is that WHICH games get
                    // cut is load-dependent, so a frozen ceiling calibrated through a wall cut is
                    // not bit-reproducible; that is the known price of stage 2 and the reason the
                    // cap is sized as a non-event rather than as a tuning knob.
                    long long stat = g_units;
                    if (abandoned_at[wi.job][wi.game])
                    {
                        const long long lim_late = cc.late.load(std::memory_order_acquire);
                        long long applied = ceiling > 0 ? ceiling : lim_late;
                        if (ceiling > 0 && lim_late > 0) { applied = std::min(ceiling, lim_late); }
                        if (applied > 0) { stat = std::min(stat, applied); }
                    }
                    cc.sample.emplace_back(global_gi, stat);
                    cc.running_slots.erase(std::remove(cc.running_slots.begin(),
                                                       cc.running_slots.end(),
                                                       static_cast<int>(slot)),
                                           cc.running_slots.end());
                    // PROVISIONAL CEILING (see kCalibPrefix): as soon as the cell's first three
                    // games by INDEX are in, arm a slack multiple of their median so the rest of the
                    // window is bounded instead of open. CAS from 0 so it can never overwrite a
                    // freeze that already happened.
                    if (cc.late.load(std::memory_order_relaxed) == 0 && cc.calib > kCalibPrefix)
                    {
                        std::vector<long long> pre;
                        for (const auto& [pgi, pc] : cc.sample)
                        { if (pgi < kCalibPrefix) { pre.push_back(pc); } }
                        if (static_cast<int>(pre.size()) == kCalibPrefix)
                        {
                            std::sort(pre.begin(), pre.end());
                            const long long pmed = pre[kCalibPrefix / 2];
                            const long long prov = std::max<long long>(
                                std::max<long long>(1, cc.floor_units),
                                static_cast<long long>(kProvisionalSlack * cc.k * pmed));
                            long long expect = 0;
                            if (cc.late.compare_exchange_strong(expect, prov,
                                                                std::memory_order_acq_rel))
                            {
                                cc.provis.store(prov, std::memory_order_release);
                                std::fprintf(stderr,
                                    "[batch] PROVISIONAL ceiling cell=%s from the first %d games "
                                    "(median=%lld) units=%lld -- bounds the rest of the calibration "
                                    "window until the full sample freezes\n",
                                    job.cell.c_str(), kCalibPrefix, pmed, prov);
                                std::fflush(stderr);
                            }
                        }
                    }
                    if (cc.frozen.load(std::memory_order_relaxed) == 0)
                    {
                        // FREEZE AS SOON AS THE MEDIAN IS DETERMINED, not when the last sample game
                        // lands. The median of `need` values only depends on the order statistics up
                        // to index hi = need/2, so it is already pinned once
                        //   (a) every sample game has been dispatched -- completed + running == need,
                        //       or an unstarted one could still come in below and move it;
                        //   (b) hi+1 of them have COMPLETED, giving s[0..hi]; and
                        //   (c) every still-running one has already consumed >= s[hi], so its final
                        //       value can only land at or above hi and cannot displace s[0..hi].
                        // Under (a)-(c) the final sorted sample agrees with `s` on every index the
                        // median reads, so freezing now yields exactly the number that waiting would.
                        //
                        // This is what makes the ceiling reach INTO its own calibration window: the
                        // frozen value is published to the running games (t_late_limit), and they are
                        // provably above the median, so stopping them cannot change it. Measured
                        // motivation: FiveColour V5's game 6 was 82.3% of the cell's total work and
                        // sat inside the window, so waiting for it cost more than every other game
                        // in the cell put together.
                        std::vector<long long> s;
                        s.reserve(cc.sample.size());
                        for (const auto& [sgi, sc] : cc.sample) { (void)sgi; s.push_back(sc); }
                        std::sort(s.begin(), s.end());
                        const std::size_t hi = static_cast<std::size_t>(cc.need) / 2;
                        const bool all_dispatched =
                            static_cast<int>(cc.sample.size() + cc.running_slots.size()) == cc.need;
                        bool determined = all_dispatched && s.size() > hi;
                        if (determined)
                        {
                            for (int rs : cc.running_slots)
                            {
                                if (slot_units[static_cast<std::size_t>(rs)]
                                        .load(std::memory_order_relaxed) < s[hi])
                                { determined = false; break; }
                            }
                        }
                        if (determined)
                        {
                            const std::size_t n = static_cast<std::size_t>(cc.need);
                            const long long med = (n % 2 == 1) ? s[n / 2]
                                                               : (s[n / 2 - 1] + s[n / 2]) / 2;
                            // The floor is applied HERE, not at the comparison site, so the ceiling
                            // that gets reported, stored and handed back on resume is the effective
                            // one -- a floor applied only at the test would make the logged number a
                            // lie and would not survive the driver's resume path.
                            const long long lim = std::max<long long>(
                                std::max<long long>(1, cc.floor_units),
                                static_cast<long long>(cc.k * med));
                            cc.frozen.store(lim, std::memory_order_release);
                            // The running calibration games watch `late`, so the freeze has to land
                            // there too -- that is the channel that reaches INTO the window. Plain
                            // store, not a CAS: the frozen ceiling supersedes the provisional one.
                            cc.late.store(lim, std::memory_order_release);
                            std::fprintf(stderr,
                                         "[batch] CEILING cell=%s calib=%d median=%lld k=%.1f "
                                         "units=%lld  (from %d completed, %d still running above "
                                         "the median)\n",
                                         job.cell.c_str(), cc.need, med, cc.k, lim,
                                         static_cast<int>(cc.sample.size()),
                                         static_cast<int>(cc.running_slots.size()));
                            std::fflush(stderr);
                        }
                    }
                }
                win_turns[wi.job][wi.game] = wt;
                units[wi.job][wi.game] = g_units;
                free_n[wi.job][wi.game]  = state.free_turns_taken;
                extra_n[wi.job][wi.game] = state.extra_turns_taken;
                const long long g_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - g_t0).count();
                job_ms[wi.job].fetch_add(g_ms, std::memory_order_relaxed);
                job_cpu_us[wi.job].fetch_add(ThreadCpuUs() - g_cpu0 + duel_cpu_us, std::memory_order_relaxed);
                hb.Finished(job.name, global_gi, g_ms);
                hb.ClearRunning(slot);

                // Continuous tractability guard. Evaluated after every game rather than at a wave
                // barrier: the point of the pool is that no cell ever waits on another, and a
                // barrier reintroduces exactly the synchronisation the pool exists to remove.
                //
                // The MEDIAN accumulates and judges on the ROW (deck+arm+depth), not the cell:
                // tractability is a property of the depth, and judging each seed's cell separately
                // let one outlier game remove a single seed from a row, making rows non-comparable
                // (docs/design/condemnation-row-average.md). With no "row" in the manifest the row
                // IS the cell and this is the old per-cell rule verbatim.
                if (condemn.median_sec_per_game > 0.0 && condemn.reference_games > 0
                    && job.depth > condemn.never_condemn_depth)
                {
                    const int rid = job.row_id;
                    const int n   = row_games[rid].fetch_add(1, std::memory_order_relaxed) + 1;
                    // An ABANDONED game is folded in at its (truncated) cost rather than dropped.
                    // It is impractical by definition -- that is why it was abandoned -- and
                    // excluding it would let a row where most games are pathological look healthy
                    // from the few that survived, which is exactly the verdict this rule exists to
                    // reach.
                    double med = 0.0;
                    {
                        std::lock_guard<std::mutex> lk(row_sample_mtx);
                        row_sample[static_cast<std::size_t>(rid)].push_back(g_ms);
                        if (n >= condemn.reference_games)
                        { med = median_ms(row_sample[static_cast<std::size_t>(rid)]); }
                    }
                    if (n >= condemn.reference_games
                        && med > condemn.median_sec_per_game * 1000.0
                        && row_condemned[rid].exchange(1, std::memory_order_relaxed) == 0)
                    {
                        const bool fb = row_is_cell[static_cast<std::size_t>(rid)] != 0;
                        std::fprintf(stderr,
                            "[goldfish] CONDEMNED %s=%s after %d games at a MEDIAN of %.1f s/game "
                            "(limit %.1f); remaining games of %s are skipped\n",
                            fb ? "cell" : "row",
                            row_name[static_cast<std::size_t>(rid)].c_str(),
                            n, med / 1000.0, condemn.median_sec_per_game,
                            fb ? "this cell" : "every cell of this row");
                    }
                }

                // SLOW-GAME capture. GoldFishRunner emits this from its own game loop, which the
                // batch path does not use -- so before this, `--batch` reported no slow games at
                // all, however pathological the deck. That matters because an expensive deck's cost
                // is concentrated in a handful of games and the repro list is the whole input to an
                // optimization pass; a chunked generator moving onto `--batch` would have lost it
                // silently. Carries job= (the chunk) so a line is attributable to a matrix cell,
                // which the bare GoldFishRunner form is not once many cells share a process.
                // The replay seed is base_seed + LOCAL index (that is what SetupGame shuffled on)
                // while --game-index is the GLOBAL one (what the spawn schedule used).
                //
                // BOTH CURRENCIES, and units is the one an A/B can be read in. `ms` is wall on a
                // box that is shared with other tenants and with this run's own 24 workers, so two
                // arms measured at different moments are not comparable in it -- which is fatal for
                // the thing this line exists to feed, since an optimization pass IS an A/B over the
                // tail. `units` is the deterministic work meter (one per simulated turn-step,
                // ai/GameWorkMeter.h): identical seed + arm gives an identical number on every
                // machine and every run. The ABANDONED line one block up already reports units for
                // exactly this reason ("the reader must be able to reproduce it"); the slow-game
                // line was the other half of the same need and only ever had the noisy half.
                //
                // Keeping ms too is deliberate: the RATIO ms/units is itself a measurement -- the
                // per-unit wall cost, which the virtual-ms budget assumes is a constant
                // (SearchBudget::NODES_PER_VIRTUAL_MS). A deck whose ratio blows up is one whose
                // budget no longer means what it says, and the pair of numbers is what shows it.
                // MTG_TIER1_STATS=<path>: one line per game of the tier-1 ledger's per-game peak
                // (core/Tier1Ledger.h) -- the total, each cache's own peak, and what the total was
                // made of at its peak. Read on the worker that played the game. Diagnostic only.
                {
                    static const char* s_t1_path = std::getenv("MTG_TIER1_STATS");
                    if (s_t1_path != nullptr && *s_t1_path != '\0')
                    {
                        static std::mutex s_t1_mu;
                        static std::FILE* s_t1_f = std::fopen(s_t1_path, "a");
                        if (s_t1_f != nullptr)
                        {
                            std::string line = job.name + " " + std::to_string(global_gi) + " "
                                             + std::to_string(g_ms) + " " + std::to_string(g_units) + " "
                                             + std::to_string(tier1::t_peak_total);
                            for (int c = 0; c < tier1::kCats; ++c)
                            { line += " " + std::string(tier1::CatName(c)) + "=" + std::to_string(tier1::t_peak[c])
                                    + "/" + std::to_string(tier1::t_at_peak[c]); }
                            for (int k = 0; k < workctr::kKinds; ++k)
                            { line += " " + std::string(workctr::KindName(k)) + "=" + std::to_string(workctr::t_n[k]); }
                            // ...of which REPLAYED (counted for the priced meter, not done; MTG_CACHE_READ_GUARD_KIND).
                            for (int k = 0; k < workctr::kKinds; ++k)
                            { if (workctr::t_replayed[k] != 0) { line += " " + std::string(workctr::KindName(k)) + "_replayed=" + std::to_string(workctr::t_replayed[k]); } }
                            line += "\n";
                            std::lock_guard<std::mutex> lk(s_t1_mu);
                            std::fputs(line.c_str(), s_t1_f);
                            std::fflush(s_t1_f);
                        }
                    }
                }
                if (s_slow_game_ms > 0 && g_ms >= s_slow_game_ms)
                {
                    std::fprintf(stderr,
                        "[goldfish] SLOW-GAME %lldms  job=%s gi=%d wt=%d units=%lld  repro: --seed %llu "
                        "--game-index %d --games 1\n",
                        g_ms, job.name.c_str(), global_gi, win_turns[wi.job][wi.game], g_units,
                        static_cast<unsigned long long>(job.seed + static_cast<uint64_t>(wi.game)),
                        global_gi);
                    std::fflush(stderr);
                }
                // MTG_DUMP_WINS, for the same reason and with the same defect: it lives in
                // GoldFishRunner's game loop, which `--batch` does not use, so the per-game A/B diff
                // its own comment advertises produced NOTHING under the batch path -- an empty diff
                // reads as "no game changed". Same class as the MTG_PROFILE gap (4eb2f04). Carries
                // job= because many chunks share one process, and the repro seed is the LOCAL one
                // (what SetupGame shuffled on), matching the SLOW-GAME line above.
                if (s_dump_wins)
                {
                    std::fprintf(stderr, "[win] job=%s gi=%d wt=%d\n",
                                 job.name.c_str(), global_gi, win_turns[wi.job][wi.game]);
                }
                if (PrepayWildAuditLevel() > 0 && (t_pwt_game_viol != 0 || t_pwt_game_refused != 0 || t_pwt_game_single != 0))
                {
                    std::fprintf(stderr, "[pwt-game] job=%s gi=%d wt=%d viol=%lld refused=%lld single=%lld\n",
                                 job.name.c_str(), global_gi, win_turns[wi.job][wi.game],
                                 t_pwt_game_viol, t_pwt_game_refused, t_pwt_game_single);
                }
                // MTG_DUMP_CARDS -- the compact per-game card summary (see GameLogger::CardSummaryOn).
                // Emitted as CARD NUMBERS, not names: numbers are short, and because every arm of a
                // comparison inherits one numbering, a number identifies the same SLOT across arms,
                // which is exactly what "did both arms see the swapped slot" has to ask. Names are
                // recovered from the arm's numbering.json by the reader.
                // Built as one string and written once: many workers share stderr, and a sub-PIPE_BUF
                // single write is what keeps lines from interleaving into unparseable garbage.
                if (GameLogger::CardSummaryOn())
                {
                    // Deduplicated: `seen` accumulates a hand snapshot per phase, so a card held
                    // for six turns would otherwise appear ~18 times and the line would outgrow
                    // the atomic-write size that keeps workers from interleaving.
                    auto uniq = [](std::vector<int> v)
                    {
                        std::sort(v.begin(), v.end());
                        v.erase(std::unique(v.begin(), v.end()), v.end());
                        return v;
                    };
                    std::string ln = "[cards] job=" + job.name + " gi=" + std::to_string(global_gi)
                                   + " seen=";
                    const char* sep = "";
                    for (int n : uniq(dlog.SeenNums())) { ln += sep; ln += std::to_string(n); sep = ","; }
                    ln += " cast=";
                    sep = "";
                    for (int n : uniq(dlog.CastNums())) { ln += sep; ln += std::to_string(n); sep = ","; }
                    ln += "\n";
                    std::fwrite(ln.data(), 1, ln.size(), stderr);
                }
                // INDEX-CARRY emit. One line per game, built as a single string and written once
                // (many workers share stderr; a sub-PIPE_BUF single write is what keeps lines from
                // interleaving), the same discipline the [cards] line above follows.
                //   acc  = the 64-bit accessibility mask, one bit per maindeck card NUMBER-1
                //   wlr  = whole-library reads; NON-ZERO MEANS THE CARRY IS VOID for this game
                //          (something read the library as a whole, so every card's identity is
                //          relevant even though none was drawn). Emitted rather than folded into
                //          acc so a 0% saving is distinguishable from the feature being off.
                // The win-turn relaxation's inputs (Sink::at_turn_start / touched_this_turn) are
                // NOT emitted yet: BeginTurn() still needs a turn-boundary hook, and publishing a
                // field that is silently always zero is worse than publishing nothing -- it reads
                // as "the relaxation measured no difference".
                if (s_index_carry)
                {
                    indexcarry::t_sink = nullptr;
                    char buf[160];
                    const int k = std::snprintf(buf, sizeof(buf),
                        "[icarry] job=%s gi=%d acc=%016llx wlr=%llu tutor=%d\n",
                        job.name.c_str(), global_gi,
                        static_cast<unsigned long long>(icarry.accessible),
                        static_cast<unsigned long long>(icarry.whole_library_reads),
                        icarry.tutor_seen ? 1 : 0);
                    if (k > 0) { std::fwrite(buf, 1, static_cast<std::size_t>(k), stderr); }
                }
                engine->SetLogger(nullptr);
                digests[wi.job][wi.game] = job.duel ? duel_digest : dlog.Digest();
                // PERSIST THE FINISHED GAME before anything counts it as finished (runner/
                // BatchPartial.h): from here on a kill, crash or abandoned process cannot cost it. A
                // calibration game is not recorded -- a resume always replays a relative cell's sample.
                if (partials.Writing() && !is_calib)
                {
                    batchpartial::Record pr;
                    pr.gi        = global_gi;
                    pr.seed      = job.seed + static_cast<uint64_t>(wi.game);
                    pr.abandoned = abandoned_at[wi.job][wi.game] != 0;
                    pr.win_turn  = pr.abandoned ? 0 : win_turns[wi.job][wi.game];
                    pr.digest    = digests[wi.job][wi.game];
                    pr.units     = units[wi.job][wi.game];
                    pr.ms        = g_ms;
                    pr.limit     = ceiling;
                    pr.rel       = (frozen > 0) ? partials.Rel(wi.job) : std::string("-");
                    partials.Append(wi.job, pr);
                }
                // Per-game play digest + work (escalation-skip prototype; see ai/EscStats.h), so a paired
                // A/B can count the games whose play actually moved, not just the aggregate.
                static const bool s_esk_game = EnvOn("MTG_ESC_SKIP_LOG");
                if (s_esk_game)
                {
                    std::fprintf(stderr, "[gdg] job=%s gi=%d wt=%d dg=%016llx u=%lld\n", job.name.c_str(), global_gi,
                                 win_turns[wi.job][wi.game],
                                 static_cast<unsigned long long>(digests[wi.job][wi.game]), units[wi.job][wi.game]);
                }
                if (trace)
                {
                    dlog.EndGame(win_turns[wi.job][wi.game]);
                    dlog.WriteToFile(trace_dir / (job.name + "_gi" + std::to_string(global_gi) + ".json"));
                }

                // Finalise in the pool: frees this cell's in-flight slot and promotes its parked
                // games, which Take re-classifies -- released outright if the row has now been
                // judged (tractable or condemned) or the cell's ceiling has just frozen, metered
                // back in otherwise. Sibling cells of a condemned row drain the same way as their
                // own in-flight games land and their parked work re-enters as cheap dequeue-time
                // skips. Called for EVERY game, not only condemnable ones: `outstanding` now counts
                // every item (a protected cell can park work behind its calibration), and a
                // protected game that never finalised would leave that counter permanently above
                // zero -- Take would block on the condition variable at the end of the run.
                pool.OnFinished(wi);

                // Stream this job the instant its last game lands.
                if (on_job_done
                    && remaining[wi.job].fetch_sub(1, std::memory_order_acq_rel) == 1)
                {
                    partials.CloseJob(wi.job);
                    BatchJobResult r = reduce_job(wi.job);
                    std::lock_guard<std::mutex> lk(cb_mtx);
                    if (s_esc_job_stats)
                    {
                        const auto& e = esc_job[wi.job];
                        std::cerr << "[esc-job] " << r.name << ": taken=" << e[0].load() << "/" << e[1].load()
                                  << " discarded=" << e[2].load() << "/" << e[3].load()
                                  << " disc_verified_win=" << e[4].load() << " (earlier " << e[5].load()
                                  << ", equal " << e[6].load() << ", partial-pass climb " << e[7].load() << ", partial-pass ladder " << e[8].load() << ")"
                                  << " units_total=" << r.units_total << "\n" << std::flush;
                    }
                    on_job_done(r);
                }
            }
            // Fold this worker's thread_local counters into the global aggregate, exactly as the
            // single-run path does (GoldFishRunner.cpp). The hot path is deliberately lock-free
            // thread_local storage, so a worker that never flushes contributes NOTHING -- and since
            // every game runs on a worker, an unflushed batch reports all-zero counters rather than
            // no counters, which looks like a measured result. No-op unless MTG_PROFILE is defined.
            PROF_FLUSH_THREAD();
            // Join this worker's pooled duel side threads now, not in its thread_local destructor at thread exit
            // (Windows runs that under the loader lock, where joining another thread deadlocks).
            duel::ReleaseThreadSidePool();
        });
    }
    for (std::thread& th : threads) { th.join(); }
    hb.Stop();
    if (outhealth::Failures().load() == 0) { partials.FinishRun(); }

    // Final per-job aggregate, in manifest order (regardless of streaming).
    std::vector<BatchJobResult> results(jobs.size());
    for (std::size_t j = 0; j < jobs.size(); ++j) { results[j] = reduce_job(j); }
    return results;
}
