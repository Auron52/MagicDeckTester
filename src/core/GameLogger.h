#pragma once
#include "EnvFlags.h"
#include "../ai/HeuristicArm.h"   // per-job lever overrides (EdfExactExecutorOn's arm slot)
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <atomic>
#include <map>
#include <tuple>
#include <string>
#include <utility>
#include <vector>

// Records a single game's events in the structured format defined by the AI skill.
// One GameLogger instance per game; GoldFishRunner owns the lifecycle.
//
// Call sequence per game:
//   StartGame(...)
//   for each main phase / combat phase:
//     StartPhase(turn, "MAIN_1" | "COMBAT" | "MAIN_2")
//     Log*(...) for each action
//     CommitPhase(board state)
//   EndGame(win_turn)
//   WriteToFile(path)
class GameLogger
{
public:
    void StartGame(const std::string& run_id, int game_number,
                   const std::string& deck_id, uint64_t seed,
                   const std::map<std::string, std::vector<int>>& card_numbering);

    void StartPhase(int turn, const std::string& phase);
    // EXTRA TURNS (Emrakul): `extra` = k when this phase is in the k-th extra turn taken (0 = a regular
    // turn). Folded into the play digest and written as "extraTurn" ONLY when nonzero, so every game
    // without an extra turn keeps its exact digest and log.
    void StartPhase(int turn, const std::string& phase, int extra);

    // Called once per hand drawn during the mulligan process.
    // attempt=0 is the initial 7-card hand; each mulligan increments by 1.
    void LogMulliganAttempt(int attempt,
                            const std::vector<int>& hand_nums,
                            const std::vector<std::string>& hand_names,
                            bool kept);

    // Called once per card bottomed after a keep. Appends to the last attempt.
    void LogBottomed(int card_num, const std::string& card_name);

    void LogOpeningHand(const std::vector<int>& card_nums,
                        const std::vector<std::string>& card_names);

    // A resolved spell/ability target, captured at cast time (permanent indices shift as the
    // battlefield changes, so we record stable card identity + controller instead of an index).
    struct TargetDesc
    {
        std::string kind;        // "player" | "permanent"
        std::string who;         // "you" | "opponent"  (the player, or the permanent's controller)
        int         card_num = 0;     // permanent only
        std::string card_name;        // permanent only
    };

    // A counter (or counter-like badge) on a permanent, surfaced for the viewer: depletion on
    // Saprazzan Skerry, charge on Aether Vial, verse on Aria of Flame, +1/+1, etc. kind is a short
    // human label; count is the number shown.
    struct CounterInfo
    {
        std::string kind;
        int         count = 0;
    };

    // One battlefield permanent. card_name is carried explicitly so TOKENS (Forbidden Orchard
    // spirits, scheduled opponent spawns, Magma/replicate tokens) -- which have no deck card
    // number -- are still nameable in the viewer; deck cards also resolve via cardNumbering.
    // is_land is the REAL card type (from the permanent's card), so the viewer no longer guesses
    // land-ness from the name (which mis-zoned nonbasic lands and creatures like Monastery Swiftspear).
    struct PermSnapshot
    {
        int                      card_num = 0;
        std::string              card_name;
        bool                     tapped   = false;
        bool                     is_land  = false;
        // Host m_number for an attached Equipment/Aura (0 = unattached) so the viewer can
        // render attachments (2026-08-14 -- equipment was previously drawn free-floating).
        // Snapshot-only: not folded into the play digest.
        int                      attached_to = 0;
        std::vector<CounterInfo> counters;
    };

    // from_library_top: the land was played from the library TOP (Courser of Kruphix) rather than
    // the hand. Folds a "T" into the digest ONLY when true and adds `"from": "library_top"` to the
    // JSON action, so every hand land -- every land of every other deck -- logs byte-identically.
    // from_graveyard (P6, Crucible of Worlds): the land was played from the GRAVEYARD -- folds a "G" and adds
    // `"from": "graveyard"`, again only when true (never both: a land has one source).
    void LogPlayLand(int card_num, const std::string& card_name, bool from_library_top = false,
                     bool from_graveyard = false);
    // chosen_x: the resolved X for {X} spells (Crackle / Reality Spasm); -1 if the
    // spell has no {X} in its cost (so the viewer only shows "X=N" when meaningful).
    // targets: who/what the spell points at (Crackle -> opponent face, removal -> a creature).
    // set7 fix (burn group item 5): `log_targets` / `display_paid` are LOG ONLY (the duel replay's viewer data), never
    // folded into the play digest: `log_targets` are appended to the record's targets (a fixed burn's searched pin, which
    // rides tutor_target, not entry.targets), and `display_paid` replaces the recorded manaPaid TEXT (Fireblast's
    // "sacrifice two Mountains") while `mana_paid` is still what the digest folds. Null / empty = as before.
    void LogCastSpell(int card_num, const std::string& card_name,
                      const std::string& mana_paid, int chosen_x = -1,
                      const std::vector<TargetDesc>& targets = {},
                      const std::vector<TargetDesc>* log_targets = nullptr,
                      const std::string* display_paid = nullptr);
    void LogDraw(int card_num, const std::string& card_name);
    // THE PUT-BACK RECORD (Brainstorm / Brainsurge; cantrip item 1, 2026-10-28). The hand-diff DRAW lines of a
    // draw spell (GameEngine::ResolveStack) cannot see a card that was drawn AND put back by the same
    // resolution, and nothing logged which cards went back, in what order -- so a 3-card Brainstorm read as two
    // DRAWs and the card put back appeared as the next turn's draw. ResolvePutBackFromHand NOTES the put-back
    // (real resolution only); ResolveStack then FLUSHES it right after its DRAW lines: a DRAW for every put-back
    // card that was not in hand before the spell resolved, then a REVEAL "<card> (put back)" listing the cards,
    // top first, all "kept" (on top). LOG ONLY -- deliberately NOT folded into the play digest, so every recorded
    // fingerprint and GT digest stays byte-identical (the put-back's effect on play is already in the digest
    // through the later draws). A note never flushed by ResolveStack is written at CommitPhase (REVEAL only).
    void NotePutBack(const std::string& source, const std::vector<int>& nums, const std::vector<std::string>& names);
    // One line per recorded action, in order: "T<turn> <PHASE> <TYPE> <card>[: <cards looked at / put back>]".
    // The scenario harness's `expect_log_sequence` assertion reads these (a statement about the PLAY, which a
    // win-turn assertion cannot make).
    std::vector<std::string> ActionLines() const;
    void FlushPutBack(const std::vector<int>& hand_before_nums);
    // `sac_ability` (DUEL REPLAY DETAIL only, see SetReplayDetail): the card left the BATTLEFIELD as an activation's
    // cost (Waterlogged Grove's "{1}, {T}, Sacrifice: Draw a card"), not the hand -- recorded as an ABILITY with that
    // text instead of a DISCARD. The digest fold is the DISCARD's either way ("X" + number), so every fingerprint stays.
    void LogDiscard(int card_num, const std::string& card_name, const std::string* sac_ability = nullptr);
    void LogAttack(int damage, int opp_life_after);
    // A resolution's hand-diff DRAW line (GameEngine::ResolveStack): `mark` = ActionMark() taken before the resolution.
    // A card the resolution ALREADY recorded as a DRAW (a triggered "draw a card" -- Silvergill Adept / Spreading Seas's
    // enter draw, TriggeredDraw's own LogDraw) is folded exactly as LogDraw folds it but not recorded a second time: the
    // log showed one draw twice while the digest folded both, so the fold is kept and only the duplicate line goes.
    void LogDrawUnlessLogged(std::size_t mark, int card_num, const std::string& card_name);
    // S10FIX-RULES item 6: ALL of one resolution's DRAW lines, recorded in DRAW ORDER. The hand diff alone listed the
    // cards still in hand (hand order) and then the cards drawn and put straight back (FlushPutBack), so a Brainstorm
    // whose FIRST draw went back logged it LAST (set10 R14__EE__Cyclone__02 seq 30-32: Ponder, Brainstorm, Remand for a
    // library whose top was Remand). `new_in_hand` = the hand-diff cards (hand order), `library_before` = the drawing
    // player's library before the resolution (top first). The digest fold and the seen-card summary are made exactly as
    // the per-card LogDrawUnlessLogged calls made them (hand order, every fingerprint byte-identical); only the RECORDS
    // (the trace / viewer lines, the observer's stream) are reordered, by each card's position in `library_before`, and
    // only when every recorded card has one (else the old order). Then the put-back REVEAL (FlushPutBack).
    void LogResolutionDraws(std::size_t mark, const std::vector<int>& hand_before_nums,
                            const std::vector<std::pair<int, std::string>>& new_in_hand,
                            const std::vector<int>& library_before);
    // The open phase's action count (the mark for LogDrawUnlessLogged); 0 when no phase is open or digest-only.
    std::size_t ActionMark() const { return (m_in_phase && !m_digest_only) ? m_current.actions.size() : 0; }

    // ---- DUEL REPLAY DETAIL (tools/replay/duel.html; LOG ONLY) -----------------------------------------------------
    // Set by the duel runner on a side's FULL logger when the merged replay is recorded (--game-trace-dir). It adds
    // records the replay needs and nothing else reads: the upkeep (GameEngine::UpkeepStep) and the responder's end-of-
    // turn application of its own responses (DuelRunner, ApplyResponses at the sync) open an OFF-PHASE ("UPKEEP" /
    // "RESPONSE") that records whatever is logged there -- an upkeep Worldly Tutor's cast, a Sterling Grove activation, a
    // suspended spell cast as its last counter is removed, a response Brainstorm's draws -- and the suspend itself and a
    // sacrifice-to-draw land get their own records. NOTHING recorded under it is folded into the play digest (an
    // off-phase and every LogOnly scope suppress FoldByte), so the digest of a traced duel equals the untraced one's and
    // every goldfish / untraced game logs exactly as before (the flag is never set there).
    void SetReplayDetail(bool on) { m_detail = on; }
    bool ReplayDetail() const { return m_detail && !m_digest_only; }
    // Opens an off-phase when detail is on and no phase is open; returns whether it did (pass it to EndOffPhase).
    bool BeginOffPhase(int turn, const std::string& phase);
    // Closes the off-phase BeginOffPhase opened: kept in the log only when it recorded something.
    void EndOffPhase(int player_life = 0, int opp_life = 0,
                     const std::vector<PermSnapshot>& battlefield = {},
                     const std::vector<int>& hand = {},
                     const std::vector<PermSnapshot>& opp_battlefield = {},
                     const std::vector<int>& graveyard = {},
                     const std::vector<int>& staged = {});
    bool InOffPhase() const { return m_in_phase && m_offphase; }
    // RAII: while it lives nothing is folded into `g`'s digest (a record made only for the replay). Null-safe.
    struct LogOnly
    {
        GameLogger* g;
        bool prev;
        explicit LogOnly(GameLogger* l) : g(l), prev(l != nullptr && l->m_nofold) { if (g != nullptr) { g->m_nofold = true; } }
        ~LogOnly() { if (g != nullptr) { g->m_nofold = prev; } }
        LogOnly(const LogOnly&) = delete;
        LogOnly& operator=(const LogOnly&) = delete;
    };

    // A scry/dig/look-at-top reveal (Ponder, Preordain, Scry, etc.): the cards seen
    // at the top of the library and what happened to each. kept/bottomed are subsets
    // of looked_at by card number.
    // dispositions (optional): a human label per looked_at card describing where it went / what it
    // did -- used by Soulfire Eruption to show which exiled card hit which target ("-> opponent face
    // (9)"). Parallel to looked_at_*; empty => no per-card disposition shown.
    void LogReveal(const std::string& source_name,
                   const std::vector<int>& looked_at_nums,
                   const std::vector<std::string>& looked_at_names,
                   const std::vector<int>& kept_nums,
                   const std::vector<int>& bottomed_nums,
                   const std::vector<std::string>& dispositions = {});

    // An untap ritual's LITERAL resolution (MTG_SPASM_UNTAP_LITERAL): exactly which mana sources
    // Reality Spasm untapped. The per-main tapped-delta cannot see a mid-main untap+retap (the
    // source reads "tapped" on both edges while it produced TWICE), so without this event the
    // prepay ledger can only credit the cast generously off chosenX; with it the ledger prices
    // the turn EXACTLY (each named source's own colours, once more per untap). Fires only when
    // the literal model actually untaps something -> zero digest/log movement flag-off.
    void LogUntapSources(const std::vector<int>& nums, const std::vector<std::string>& names);

    // An activated ability firing (mana tap, sac, pay-life, discard-cost, etc.).
    // For mana abilities the board `tapped` rotation already conveys the visible
    // result; this records the activation event for non-tap abilities and audit.
    // fold_digest=false records the entry for the log reader only: the play digest stays put. For an
    // activation the engine always performed but used to leave unlogged (the positioned land-search
    // cracks, TurnSolver::ApplyLandSearchActs), so making it visible does not move any fingerprint.
    // `digest_ability`, when set, is the text FOLDED in place of `ability`: a display-only relabel (Elvish
    // Clancaller's named find, Immaculate Magistrate's counter count) keeps every play digest byte-identical.
    void LogAbility(int source_card_num, const std::string& source_card_name,
                    const std::string& ability, bool fold_digest = true,
                    const std::string* digest_ability = nullptr);
    // F9 (ee-census-losses): an activation made while NO phase is open -- the upkeep window's Sterling Grove tutor /
    // instant tutor-to-top (GameEngine::CastUpkeepTutor), which LogAbility drops (it records only inside a phase). LOG
    // ONLY, never folded into the digest: it is held and written as an ABILITY action at the start of the next phase
    // (the DRAW step that follows the upkeep), so the per-side trace and the duel replay show it as a step.
    void NoteOffPhaseAbility(int source_card_num, const std::string& source_card_name, const std::string& ability);

    // Captures board state snapshot at the end of the current phase. `opp_battlefield` is the
    // OPPONENT's side (Forbidden Orchard tokens, scheduled spawns) so targets are visible.
    void CommitPhase(int player_life, int opp_life,
                     const std::vector<PermSnapshot>& battlefield,
                     const std::vector<int>& hand,
                     const std::vector<PermSnapshot>& opp_battlefield = {},
                     const std::vector<int>& graveyard = {},
                     const std::vector<int>& staged = {},
                     // The library TOP's card number while it is revealed (Courser of Kruphix --
                     // LibraryTopVisible), else 0. A per-phase snapshot for the replay viewer, NOT
                     // folded into the digest (like every board snapshot) and emitted only when
                     // non-zero, so every other deck's log is byte-identical. USER-question Q5's
                     // default (2026-10-15): the top-play source + this snapshot, no per-change REVEAL.
                     int library_top = 0);

    // Returns true if a phase was started but not yet committed.
    bool InPhase() const { return m_in_phase; }

    // win_turn: turn the opponent reached 0 life; -1 if the game was not won.
    void EndGame(int win_turn);

    void WriteToFile(const std::filesystem::path& path) const;

    // Construct a DIGEST-ONLY logger: records nothing structurally (no WriteToFile output),
    // it only folds each decision into a running play digest. Cheap enough to attach to every
    // batch game so the regression suite can fingerprint a deck's exact play (see Digest()).
    explicit GameLogger(bool digest_only) : m_digest_only(digest_only) {}
    GameLogger() = default;

    // FNV-1a 64-bit fingerprint of the ordered REAL decision stream (mulligan keeps/bottoms,
    // opening hand, lands, casts + targets/mana/X, draws, discards, attacks, per-turn phase
    // markers) -- the fields the search rollout does NOT touch (m_logger is nulled in rollouts),
    // so it captures the actual game line. Excludes non-reproducible metadata (run id, wall
    // clock, board snapshots) so it is byte-stable across runs/threads for a given (seed, gi).
    // Two lines that reach the same win-turn via different plays get DIFFERENT digests -- the
    // sensitivity the coarse won/avg fingerprint lacks. Valid after EndGame.
    uint64_t Digest() const { return m_digest; }

    // MTG_DUMP_CARDS -- a COMPACT per-game card summary, as an alternative to writing a full trace.
    //
    // Why it exists: the tournament's second reported number is "% change over the games where the
    // swapped card was actually AVAILABLE", and its case logs must be games where the card was cast
    // (or played, for a land). Both questions are per-game facts about a handful of card numbers.
    // Answering them from traces means ~20 KB of JSON per game -- 24 GB and 1.2M files for a 60-arm
    // two-life-total run, which is minutes of I/O per analysis pass and a directory no tool enjoys.
    // These two vectors answer the same questions in ~120 bytes, so the measurement run stays cheap
    // and traces are re-generated only for the few hundred games a report actually shows.
    //
    // Recorded even in digest_only mode (that is the batch path, where this is needed) but ONLY when
    // the flag is on, so the default batch allocates nothing. Nothing here is folded into the digest
    // -- it is a read of decisions already made, so play stays byte-identical either way.
    static bool CardSummaryOn()
    {
        static const bool s_on = EnvOn("MTG_DUMP_CARDS");
        return s_on;
    }
    // Card numbers that reached hand: the kept opening hand, then every draw. Bottomed cards are
    // NOT here (LogOpeningHand runs post-bottom), which is what "available" should mean.
    const std::vector<int>& SeenNums() const { return m_seen_nums; }
    // Card numbers actually CAST, plus lands PLAYED -- the user's rule for a case log, verbatim:
    // "It should be the case that the card was cast in these cases. (cast or played if it is a land)"
    const std::vector<int>& CastNums() const { return m_cast_nums; }

    // DUEL REPLAY OBSERVER (tools/replay/duel.html; docs/design/duel-references.md "Duel replay viewer"). LOG ONLY:
    // a full (non-digest) logger with an observer calls it after every recorded action and at each phase start /
    // commit, so the duel runner can stamp one merged, globally ordered timeline across BOTH sides' loggers with a
    // board snapshot per action. The observer only READS (the logger and the game states); nothing here is folded
    // into the digest, and with no observer set (every non-duel game, every untraced duel) nothing is called at all.
    enum ObserverEvent { kObsAction = 1, kObsStartPhase = 2, kObsCommitPhase = 3 };
    using Observer = void (*)(void* ctx, const GameLogger& log, int event);
    void SetObserver(Observer fn, void* ctx) { m_obs = fn; m_obs_ctx = ctx; }
    // The newest action of the open phase, serialised exactly as WriteToFile writes it ("" = none).
    std::string LastActionJson() const;
    const std::string& CurrentPhaseName() const { return m_current.phase; }
    int CurrentPhaseTurn() const { return m_current.turn; }
    // The whole WriteToFile document as a string (indent < 0 = compact; WriteToFile uses 2).
    std::string ToJsonString(int indent = -1) const;

private:
    static constexpr uint64_t FNV_OFFSET = 1469598103934665603ULL;
    static constexpr uint64_t FNV_PRIME  = 1099511628211ULL;
    void FoldByte(uint8_t b)            { if (m_nofold) { return; } m_digest ^= b; m_digest *= FNV_PRIME; }
    void FoldStr(const std::string& s)  { for (char c : s) { FoldByte(static_cast<uint8_t>(c)); } FoldByte(0); }
    void FoldInt(int64_t v)             { for (int i = 0; i < 8; ++i) { FoldByte(static_cast<uint8_t>(v & 0xff)); v >>= 8; } }

    struct MulliganAttempt
    {
        int                      attempt = 0;
        std::vector<int>         hand_nums;
        std::vector<std::string> hand_names;
        bool                     kept    = false;
        std::vector<int>         bottomed_nums;
        std::vector<std::string> bottomed_names;
    };

    struct Action
    {
        std::string type;
        int         card_num  = 0;
        std::string card_name;
        std::string mana_paid;
        int         chosen_x  = -1;
        std::vector<TargetDesc> targets;
        int         damage    = 0;
        int         opp_life  = 0;
        // REVEAL: cards looked at and their disposition.
        std::vector<int>         looked_at;
        std::vector<std::string> looked_at_names;
        std::vector<int>         kept;
        std::vector<int>         bottomed;
        std::vector<std::string> dispositions;   // REVEAL: per-card destination label (optional)
        // ABILITY: the ability description (source recorded in card_num/card_name).
        std::string ability;
        // PLAY_LAND: played from the library top (Courser of Kruphix), not the hand.
        bool        from_library_top = false;
        // PLAY_LAND: played from the graveyard (P6, Crucible of Worlds / Icetill Explorer), not the hand.
        bool        from_graveyard   = false;
    };

    struct PhaseEntry
    {
        int                 turn = 0;
        int                 extra_turn = 0;   // k = the k-th extra turn taken (0 = regular); see StartPhase
        std::string         phase;
        std::vector<Action> actions;
        int                 player_life = 0;
        int                 opp_life    = 0;
        std::vector<PermSnapshot> battlefield;
        std::vector<PermSnapshot> opp_battlefield;
        std::vector<int>          hand;
        std::vector<int>          graveyard;
        std::vector<int>          staged;   // hand cards exiled-but-playable (Light Up / Soulfire dig)
        int                       library_top = 0;   // revealed library top (Courser), 0 = hidden
    };

    std::string                             m_run_id;
    int                                     m_game_number = 0;
    std::string                             m_deck_id;
    uint64_t                                m_seed        = 0;
    std::map<std::string, std::vector<int>> m_numbering;
    std::vector<MulliganAttempt>            m_mulligan_sequence;
    std::vector<int>                        m_opening_hand_nums;
    std::vector<std::string>                m_opening_hand_names;
    std::vector<PhaseEntry>                 m_phases;
    PhaseEntry                              m_current;
    // NotePutBack / FlushPutBack: the pending put-back of the resolving spell (empty source = none).
    std::vector<std::tuple<int, std::string, std::string>> m_off_phase;   // F9: NoteOffPhaseAbility, flushed at StartPhase
    std::string                             m_pb_source;
    std::vector<int>                        m_pb_nums;
    std::vector<std::string>                m_pb_names;
    bool                                    m_in_phase    = false;
    int                                     m_win_turn    = -1;
    bool                                    m_digest_only = false;
    uint64_t                                m_digest      = FNV_OFFSET;
    std::vector<int>                        m_seen_nums;   // MTG_DUMP_CARDS only; see CardSummaryOn
    std::vector<int>                        m_cast_nums;   // MTG_DUMP_CARDS only
    bool                                    m_detail   = false;    // DUEL REPLAY DETAIL (SetReplayDetail; log only)
    bool                                    m_nofold   = false;    // fold nothing (an off-phase / a LogOnly scope)
    bool                                    m_offphase = false;    // the open phase is an off-phase (BeginOffPhase)
    Observer                                m_obs     = nullptr;   // DUEL REPLAY observer (log only)
    void*                                   m_obs_ctx = nullptr;
    void PushAction(Action&& a);   // append to the open phase, then tell the observer
    friend struct GameLoggerJson;
};

// Thread-local logger that captures scry/dig reveals during REAL resolution. It is set
// for the duration of a logged game and PAUSED (nulled) while the search/rollout runs on
// copied states (see RevealLogPause), so only the actual game's reveals are recorded.
// Logging never mutates GameState, so this cannot affect the simulation in any way.
extern thread_local GameLogger* g_reveal_logger;

// Is this the REAL game, or a hypothetical the search is scoring? Defaults to TRUE and is cleared by
// RevealLogPause, which already wraps every search/rollout/enumeration scope -- so top-level play is
// "real" and everything the search does underneath is not, with no runner plumbing. Exists because
// g_reveal_logger only answers this when a logger happens to be attached. DIAGNOSTIC USE ONLY: no
// game logic may branch on it, or the search and the real game would stop being the same function.
extern thread_local bool g_real_resolution;

// THE BLIND OUTCOME CHOOSER (SpellEffects.h BlindOutcomeChooser; non-clairvoyant play only, null otherwise). Declared
// here so RevealLogPause nulls it in every search / rollout scope, like the human-play choosers: only a REAL
// resolution consults it.
struct BlindOutcomeChooser;
inline thread_local BlindOutcomeChooser* g_blind_outcome_chooser = nullptr;
// DUEL HIDDEN HAND (logs/duel/duel-hiddenhand.md H5; MTG_DUEL_DISCARD_RESOLVE, DEFAULT ON): the real resolution's searched
// pick of a reveal-and-choose discard (Thoughtseize, Inquisition) on the opponent's REAL revealed hand in a duel side's
// executor. Installed by GameEngine::RunDuelTurn for an engine side (AIEngine::BlindRealTurnScope), blinded only under
// nc; null everywhere else (goldfish, every search / rollout scope: RevealLogPause nulls it).
inline thread_local BlindOutcomeChooser* g_duel_resolution_chooser = nullptr;
// THE BLIND DRAW-SPELL CHOOSER (SpellEffects.h BlindDrawSpellChooser: the real resolution's put-back / Ponder rank in
// non-clairvoyant play, null otherwise). Declared here, like the outcome chooser, so RevealLogPause nulls it in every
// search / rollout scope: only a REAL resolution consults it (EffectHandler::ResolveDrawSpell). It used to live in
// SpellEffects.h, outside the pause, which held only while no trial game resolved a draw spell through
// EffectHandler::Resolve. W3-HOLD's reaction walk does (hold::Walk -> opresp::CastOwnInstant, a reaction Brainstorm on
// the notional opponent turn): with the real turn's chooser still installed, every trial Brainstorm ran one blind
// search per put-back candidate and then overwrote the walk's searched put-back digit with its own pick (integrator #7,
// 2026-12-26: Unpredictable Cyclone duels 2-14x the pre-W3 wall; Cyclone__Stompy__00's T1 decision 6.06 M units
// against the stage-3 tree's 1.16 M, the extra all in nested SolveWithLookahead calls under the walk).
struct BlindDrawSpellChooser;
inline thread_local BlindDrawSpellChooser* g_blind_draw_chooser = nullptr;

// True only while Land's Edge is asking the provider WHICH lands to burn. The pitch reuses the
// cleanup-discard ranking hook, so without this the MTG_TRACE=discard instrument counts every
// pitch as a cleanup discard -- a doubled, tower-heavy distribution no cleanup ever produced.
// DIAGNOSTIC USE ONLY, same contract as g_real_resolution: no game logic may branch on it.
extern thread_local bool g_le_pitch_ranking;

// ---- Human-play "look at the top N" resolution chooser ---------------------------------
// Scry / Surveil / Ponder-style reorder all resolve a "look at the top N, decide their
// disposition" sub-decision. Autonomously the provider heuristic (ScryKeepOnTop / KeepReorderTop)
// decides; under --claude-play the human does. This optional chooser is the hook: when set,
// ScryTop/SurveilTop/ReorderTopOrShuffle ask it instead of the heuristic. RevealLogPause nulls it
// for the duration of every search/rollout "thinking" scope, so it fires ONLY during REAL
// resolution (which is never paused) -- making the search byte-identical by construction.
struct GameState;
struct Permanent;
struct Card;
enum class LookKind { Scry, Reorder, Surveil, ReorderNoShuffle,  // ReorderNoShuffle: Mirri's Guile (arrange top N, no shuffle option)
                      ExileThenReorder };  // Dimir Machinations: exile any number, the rest back on top in any order

// The player's chosen disposition of the looked-at top cards. `top_order` lists indices into
// the looked-at vector (look order) to place back on top, FIRST = nearest the top (drawn
// first). Indices NOT listed go elsewhere: bottom of library (Scry), graveyard (Surveil), or
// are shuffled into the library (Reorder, when `shuffle` is set -- then top_order is ignored).
struct TopDisposition
{
    std::vector<int> top_order;
    bool             shuffle = false;
};

using TopChooser = std::function<TopDisposition(const GameState& state, const std::string& source,
                                                const std::vector<Card>& looked, LookKind kind)>;

// Set for the duration of a --claude-play game; nullptr (and so inert) otherwise.
extern thread_local TopChooser* g_play_top_chooser;

// ---- Human-play target chooser (board-click target selection) --------------------------
// Damage spells (burn, Crackle, ...) target the opponent face by the heuristic. Under
// --claude-play the human may instead pick targets off the board (face / a creature). A
// ChosenTarget is an int-encoded Target (kind 0 = player at `index`, 1 = permanent at `index`)
// so this header needn't see the Target struct. CastSpellFromHand asks the chooser AFTER it has
// built the heuristic targets (those are passed as the prepopulated default); the chooser returns
// the player's set. RevealLogPause nulls it for search/rollout scopes, so it fires only for real
// casts. Inert (heuristic) unless set.
struct CardDefinition;
// kind 0 -> player_index, 1 -> permanent_index. `amount` is the damage assigned to THIS target for
// a divided-damage spell (Fiery Justice); ignored (0) for uniform-damage spells, which deal the
// spell's flat per-target damage to every chosen target.
struct ChosenTarget { int kind = 0; int index = 0; int amount = 0; };
using TargetChooser = std::function<std::vector<ChosenTarget>(
    const GameState& state, const CardDefinition& def, int controller,
    int max_targets, int per_target_damage, const std::vector<ChosenTarget>& heuristic_default)>;
extern thread_local TargetChooser* g_play_target_chooser;

// ---- Human-play Karoo bounce-land chooser (which land to return to hand) ----------------
// A Karoo bounce land (Izzet Boilerworks) ETB returns one of the controller's lands to hand.
// Autonomously BounceKarooLand picks deterministically; under --claude-play the human picks off
// the board. The chooser receives the battlefield indices of the legal lands to return and the
// heuristic's pick (an index INTO that list); it returns the chosen index into the list. Nulled
// by RevealLogPause for every search/rollout/enumeration scope, so it fires only for real ETBs.
using BounceChooser = std::function<int(const GameState& state, int controller, const std::string& source,
                                        const std::vector<int>& legal_indices, int heuristic_pick)>;
extern thread_local BounceChooser* g_play_bounce_chooser;

// ---- Human-play sacrifice-a-land chooser (Shard Volley's additional cost) -------------------
// "As an additional cost to cast this spell, sacrifice a land." Same signature/shape as the bounce
// chooser (pick a battlefield land by option index); differs only in that the land goes to the
// graveyard and the viewer says "sacrifice" not "return". Nulled by RevealLogPause for search.
extern thread_local BounceChooser* g_play_sacrifice_chooser;

// ---- MULTI-VICTIM DISCLOSURE for a sac-outlet BURST -----------------------------------------
// How many bodies THIS activation eats in total, and which of them this prompt is for. Published
// on the `sacrifice` decision JSON (pick_index / pick_total) so the viewer can show the whole cost
// in ONE dialog -- "pick 2" -- instead of a sequence of prompts that never states the total.
//
// USER-REPORTED (candidate-B Fungus seed 11 gi 10 T4, 2026-09-25). A 2-sac Utopia Mycon burst had
// exactly two legal Saprolings: a token and Shroofus Sproutsire, which is itself a Saproling. The
// burst asks once per body, so sac 1 of 2 prompted (two candidates) and the human picked the token
// -- then sac 2 of 2 had one candidate left, hit ChooseSacOutletVictimIndex's "forced, do not
// prompt for a non-choice" short-circuit, and Shroofus died in silence. "I chose the saproling, but
// the Shroofus was also drawn in." Every prompt was honest and the forced pick was genuinely
// forced; the defect is that a one-at-a-time shape CANNOT disclose the total cost before the first
// irrevocable answer. USER: "The right way to handle it is a multi-choice. (i.e. pick 2)"
//
// WHY A CONTEXT AND NOT A SIGNATURE CHANGE. The answer must stay ONE int per frame: --choices is a
// flat positional stream and every saved reference records `chosen` as a single integer per
// decision, so a chooser returning N picks would change the reference format and a frame COUNT
// change would misalign every stream recorded before it. So the frames are unchanged and only the
// DISCLOSURE is added -- the viewer reads pick_total, renders one multi-select over the candidates,
// answers this frame with the first pick and holds the rest for the frames that follow. The forced
// last victim still never gets a frame, but it is now VISIBLE in the dialog before the human
// commits, which is the whole of the bug.
//
// Default {0,1} means "an ordinary single sacrifice" and publishes nothing new.
struct SacBurstDisclosure
{
    int index = 0;   // 0-based: which victim of this activation this prompt decides
    int total = 1;   // how many bodies the activation eats in all
    // The engine's WHOLE default for the victims still owed (battlefield indices, default order), when the
    // site knows it up front (Shadowborn's six). Null = only this frame's default is known (the outlet
    // bursts pick each victim from the board left by the last). Disclosure only: the viewer seeds its
    // multi-select from it instead of filling picks 2..N in board order, which put the attack-ready
    // Apostles in the AI's suggestion (USER 2026-11-04).
    const std::vector<int>* preferred = nullptr;
};
extern thread_local SacBurstDisclosure g_sac_burst_disclosure;

// RAII: set the disclosure for one burst iteration and restore it after, so a nested sacrifice
// (a death trigger that sacrifices something else mid-burst) cannot inherit the outer burst's
// numbers and mislabel its own prompt.
struct SacBurstScope
{
    SacBurstDisclosure saved;
    SacBurstScope(int index, int total, const std::vector<int>* preferred = nullptr) : saved(g_sac_burst_disclosure)
    {
        g_sac_burst_disclosure.index = index; g_sac_burst_disclosure.total = total;
        g_sac_burst_disclosure.preferred = preferred;
    }
    ~SacBurstScope() { g_sac_burst_disclosure = saved; }
};

// ---- Human-play FLING chooser (Surtland Flinger's attack-trigger sacrifice) -----------------
// Same BounceChooser shape as the sacrifice chooser above, but a SEPARATE pointer because this
// one is OPTIONAL: "you MAY sacrifice another creature" (CR 603.2c). Its main.cpp lambda clamps
// with `chosen < -1` (the flicker chooser's precedent) so a reply of -1 survives as a DECLINE,
// whereas g_play_sacrifice_chooser must keep clamping `chosen < 0` because its consumers --
// Shard Volley's land-sac ADDITIONAL COST, Natural Order, Mycoloth devour -- are MANDATORY and
// declining them is illegal. Reusing the mandatory chooser here made the engine's own decline
// branch dead code on the human path (found by the Stage-5d sweep, 2026-09-22).
extern thread_local BounceChooser* g_play_fling_chooser;

// ---- Human-play Felidar flicker chooser (which own permanent to exile-and-return) -----------
// Felidar Guardian's ETB on a PUT path (Pod / Chord / a Reveillark return) has no cast variant
// to carry the searched target, so the provider's FlickerTarget resolves it autonomously; under
// --claude-play the human picks off the board (or declines -- "you may"). Same signature as the
// bounce chooser (legal battlefield indices + a heuristic option pick), with reply -1 = decline
// the flicker outright. Nulled by RevealLogPause for every search scope -> rollouts identical.
extern thread_local BounceChooser* g_play_flicker_chooser;

// ---- Human-play Kitesail Larcenist chooser (which permanent becomes a Treasure) ------------------
// "For each player, choose up to one other target artifact or creature that player controls ...
// become Treasure artifacts". The OWN-side pick on a CAST rides the searched chosen_x plan variants
// (bucket A); this chooser covers what no cast variant carries: the OWN side on a PUT (Aether Vial)
// or on the human-only "choose on resolution" variant, and the OPPONENT side always (autonomous play
// declines it -- provably inert). Same shape as the flicker chooser (legal battlefield indices + a
// heuristic option pick), reply -1 = choose none ("up to one"). Nulled by RevealLogPause for every
// search scope -> autonomous play and every rollout are byte-identical.
extern thread_local BounceChooser* g_play_treasurify_chooser;

// ---- Human-play attach-host chooser (Armored Skyhunter's attack-dig attach) -----------------
// The Skyhunter attack trigger may put an Equipment onto the battlefield and attach it to a
// creature you control. WHICH card to put reuses the DIG chooser (examined cards + legal
// indices, -1 declines); WHICH host it attaches to is this chooser -- same shape as the bounce
// chooser (legal battlefield indices of candidate hosts + the heuristic's pick; returns the
// chosen index into the list, or -1 to leave the equipment unattached). Nulled by
// RevealLogPause for every search/rollout scope, so autonomous play is byte-identical.
extern thread_local BounceChooser* g_play_attach_host_chooser;
// ...and WHICH STAGE of a two-stage attach_host consumer is asking. nullptr (the default) = the single-
// stage consumers (the Skyhunter put, soulbond, Sigarda's Aid, Ardenn's target), whose JSON is
// unchanged. Raubahn, Bull of Ala Mhigo's attack attach (FireAttackAttachEquipment) asks TWICE through
// the same chooser and sets this around each call: "equipment" (the options are the Equipment you
// control that have a legal attacking host; -1 = attach nothing -- the printed "up to one") and then
// "attacker" (the attacking creatures that Equipment may attach to; -1 = attach nothing). The emitter
// writes it as the decision's `pick` field, which the viewer keys its wording and its one-option
// auto-take exemption on.
extern thread_local const char* g_attach_host_pick;

// ---- Human-play planeswalker LOYALTY-ABILITY TARGET chooser --------------------------------
// A loyalty ability that says "target ..." (Oko's +1 "target artifact or creature", Bolas's +3
// "target noncreature permanent" and -2 "target creature") picks its target inside
// ApplyLoyaltyAbility. Autonomously that is a deterministic disclosed rule (the plan's searched
// `elk_target`, or the fallback pick); under --claude-play the HUMAN picks it off the board, from
// the full RULES-legal set -- not the enumerator's search-pruned candidate set, which is a
// search-breadth policy and must not bind a human (the same rule the Zada solo-target trick
// follows: the searched target is only the preselected DEFAULT).
// Shape = the bounce/sacrifice/attach-host chooser: legal battlefield indices + the heuristic's
// pick (an index INTO that list); returns the chosen index into the list, or -1 to keep the
// heuristic. `source` names the ability ("Oko, Thief of Crowns +1") and `prompt` says what happens
// to the target, so the viewer can word the board prompt without knowing the card.
// Nulled by RevealLogPause for every search/rollout/enumeration scope, so autonomous play and every
// enumeration are byte-identical. Inert (heuristic) unless set.
using LoyaltyTargetChooser = std::function<int(const GameState& state, int controller,
                                               const std::string& source, const std::string& prompt,
                                               const std::vector<int>& legal_indices,
                                               int heuristic_pick)>;
extern thread_local LoyaltyTargetChooser* g_play_loyalty_chooser;

// ---- Human-play ETB-dig chooser (which examined card to put into hand) ------------------
// An ETB "look at the top N, you may reveal a <type> and put it into your hand" (Acclaimed
// Contender) digs for a matching card. Autonomously PerformEtbDig takes the FIRST match; under
// --claude-play the human picks WHICH match (or declines). The chooser receives the examined
// cards, the indices (into `examined`) of the legal candidates, and the heuristic's pick (an
// index into `examined`); it returns the chosen index into `examined`, or -1 to take nothing.
// Nulled by RevealLogPause for every search/rollout/enumeration scope, so it fires only for real
// ETBs -- and only when there is at least one legal candidate. Inert (heuristic) unless set.
using DigChooser = std::function<int(const GameState& state, int controller, const std::string& source,
                                     const std::vector<Card>& examined,
                                     const std::vector<int>& legal_indices, int heuristic_pick)>;
extern thread_local DigChooser* g_play_dig_chooser;
// WHAT a dig-chooser frame asks, for the sites whose `source` is a bare card name (USER 2026-11-19: the
// viewer showed the generic "look at the top N ... the rest go to the bottom" text for prompts that are not
// digs). The chooser is shared by ~30 different questions and its `source` string is the frame's IDENTITY
// in reference replay (test/viewer_protocol_check.py frame_ident), so a bare-name site cannot just grow a
// tag without re-identifying every recorded frame of that kind. A site instead sets this ROLE for the one
// call (DigRoleScope); WriteDigDecisionJson emits it as `"role"` beside the unchanged source. Viewer /
// claude-play JSON only: read nowhere in play, so it moves no game.
inline thread_local const char* g_play_dig_role = nullptr;
struct DigRoleScope
{
    const char* saved;
    explicit DigRoleScope(const char* role) : saved(g_play_dig_role) { g_play_dig_role = role; }
    ~DigRoleScope() { g_play_dig_role = saved; }
    DigRoleScope(const DigRoleScope&) = delete;
    DigRoleScope& operator=(const DigRoleScope&) = delete;
};

// ---- Human-play "as this enters, choose a color" chooser (Coldsteel Heart) -----------------
// CardParams::etb_choose_color. The chooser receives the entering card's name, the colours it may
// choose from (its `produces` menu) and the provider heuristic's pick, and returns the chosen Color
// ordinal -- or anything not in the menu to keep the heuristic's pick. Nulled by RevealLogPause for
// every search/rollout/enumeration scope (and skipped under g_tap_speculating), so it fires only on
// a REAL entry: autonomous play, the rollouts and the executor all take the provider's pick and stay
// in lockstep. Inert (heuristic) unless set.
//
// `menu` carries Color ORDINALS, not Color: this header is deliberately include-light (it only
// forward-declares Permanent) and pulling in Card.h for an enum would invert the dependency.
using EtbColorChooser = std::function<int(const GameState& state, int controller,
                                          const std::string& source,
                                          const std::vector<int>& menu, int heuristic_pick)>;
extern thread_local EtbColorChooser* g_play_etb_color_chooser;

// As-enters creature-type choices use catalog indices, so the reply is an
// option index rather than a subtype id. The hook is paused during search.
using EtbTypeChooser = std::function<int(const GameState& state, int controller,
                                         const std::string& source,
                                         const std::vector<std::string>& menu,
                                         int heuristic_index)>;
extern thread_local EtbTypeChooser* g_play_etb_type_chooser;
// P16 Pithing Needle: "As this artifact enters, choose a card name." Same reply contract as the creature-type choice (an
// option index into `menu`; `heuristic_index` = the autonomous front), decision type `choose_card_name`. Asked at the
// universal enter cascade (FireOwnEtbTriggers -> ResolveNeedleName); paused in every search scope like the others.
extern thread_local EtbTypeChooser* g_play_card_name_chooser;

// ---- Human-play "as this enters, choose two abilities" chooser (Rick, Steadfast Leader) --------
// CardParams::etb_choose_keyword_count/_menu. The chooser receives the entering card's name, the
// enumerated legal OPTIONS (each a kChosenKw* bitmask with exactly `count` bits -- C(3,2) = 3 for
// Rick) and the provider pick's index, and returns an option index (anything out of range keeps the
// provider's pick). Same lifetime and gating as the colour chooser above: set only by RunClaudePlay,
// skipped under g_tap_speculating, so autonomous play / rollouts take the provider's pick in lockstep.
using EtbKeywordsChooser = std::function<int(const GameState& state, int controller,
                                             const std::string& source,
                                             const std::vector<int>& option_masks,
                                             int heuristic_index)>;
extern thread_local EtbKeywordsChooser* g_play_etb_keywords_chooser;

// ---- Human-play "as this enters, choose a creature type" chooser (Boars I1, 2026-11-13) ------------
// Herald's Horn / Urza's Incubator (chooses_creature_type) and Metallic Mimic / Adaptive Automaton (the
// ChoosesCreatureTypeOnEnter family). Asked at the universal enter cascade (FireEtbWatchers) with the
// entering card's name, the MENU (every creature subtype the controller's deck carries, most common
// first -- DeckCreatureSubtypeMenu) and the provider pick's index; returns a menu index, anything out of
// range keeps the provider's pick. Same lifetime and gating as the colour chooser above: set only by
// RunClaudePlay, nulled by RevealLogPause and skipped under g_tap_speculating, so autonomous play and
// the rollouts take the provider's pick in lockstep. Names (not interned ids) keep this header light.
using CreatureTypeChooser = std::function<int(const GameState& state, int controller,
                                              const std::string& source,
                                              const std::vector<std::string>& menu,
                                              int heuristic_index)>;
extern thread_local CreatureTypeChooser* g_play_creature_type_chooser;

// ---- Human-play Light-Paws tutor-attach chooser (which Aura Light-Paws fetches) -----------
// Light-Paws, Emperor's Voice: whenever an Aura you CAST resolves, search your library for an Aura
// (mana value <= the cast Aura's, a name different from every Aura you control, and whose own enchant
// restriction Light-Paws itself satisfies) and put it onto the battlefield attached to Light-Paws.
// Autonomously PerformLightPawsAttach picks the highest static-power eligible Aura; under --claude-play
// the human picks WHICH Aura (or -1 to decline -- it is a "may search"). The chooser receives the
// library Auras (library order, so the human sees the searchable pool like a real tutor), the indices
// (into `aura_pool`) that are legal fetches, and the heuristic's pick (an index into `aura_pool`); it
// returns the chosen index into `aura_pool`, or -1 to fetch nothing. Nulled by RevealLogPause for every
// search/rollout/enumeration scope -> autonomous byte-identical. Inert (heuristic) unless set.
using LightPawsChooser = std::function<int(const GameState& state, int controller, const std::string& source,
                                           const std::vector<Card>& aura_pool,
                                           const std::vector<int>& legal_indices, int heuristic_pick)>;
extern thread_local LightPawsChooser* g_play_lightpaws_chooser;

// ---- Human-play cleanup-discard chooser (which card to discard to hand size) ------------
// The cleanup step discards down to maximum hand size. Autonomously AIEngine::ChooseDiscard
// picks; under --claude-play the human picks WHICH hand card to discard (one per over-limit
// card). The chooser receives the current hand indices and the heuristic's pick (an index into
// the hand); it returns the chosen hand index. Consulted only in the REAL cleanup step (the
// search rollouts never run GameEngine::CleanupStep), so autonomous play is byte-identical.
// Inert (heuristic) unless set.
using DiscardChooser = std::function<int(const GameState& state, int controller,
                                         const std::vector<int>& hand_indices, int heuristic_pick)>;
extern thread_local DiscardChooser* g_play_discard_chooser;

// ---- Human-play Expressive Iteration chooser (top-3 split: hand / exile / bottom) ----------
// Expressive Iteration looks at the top 3 of the library: one goes to HAND (banked), one is
// EXILED and playable THIS TURN ONLY, the third goes to the BOTTOM. Autonomously the provider's
// SituationalCardRank picks the split; under --claude-play the human chooses WHICH looked card
// goes to hand and WHICH to exile (the remaining one -> bottom). The chooser receives the looked
// cards (top-first) and the heuristic's default (hand_idx, exile_idx into `looked`); it returns
// the chosen {hand_idx, exile_idx}. Nulled by RevealLogPause for every search/rollout/enumeration
// scope, so it fires only for the REAL cast and the search stays byte-identical. Inert unless set.
using EIChooser = std::function<std::pair<int,int>(const GameState& state,
                                                   const std::vector<Card>& looked,
                                                   int heur_hand_idx, int heur_exile_idx)>;
extern thread_local EIChooser* g_play_ei_chooser;

// ---- Human-play Retrace discard chooser (which land to discard as the additional cost) --------
// Retrace (Throes of Chaos) casts a spell from the graveyard by discarding a land card as an
// additional cost. Autonomously cast_from_graveyard discards the FIRST land in hand order; under
// --claude-play the human picks WHICH land to discard. The chooser receives the hand indices of the
// discardable lands and the heuristic's pick (a hand index); it returns the chosen hand index (one
// of the offered indices). Called once per land the cast must discard (retrace = 1). Nulled by
// RevealLogPause for every search/rollout/enumeration scope, so it fires only for the REAL cast and
// the autonomous heuristic (first land) stands there. Inert (heuristic) unless set.
using RetraceDiscardChooser = std::function<int(const GameState& state, int controller,
                                                const std::string& source,
                                                const std::vector<int>& hand_land_indices,
                                                int heuristic_pick)>;
extern thread_local RetraceDiscardChooser* g_play_retrace_chooser;

// ---- Human-play Replicate chooser (how many times to replicate a Sliver spell on cast) --------
// Hatchery Sliver has Replicate {1}{G} and grants replicate to every Sliver spell you cast (see
// CanReplicate). On cast you may pay the replicate cost any number of additional times, each making
// a token copy. Autonomously (and in every search rollout) the engine replicates GREEDILY -- as many
// times as leftover mana allows -- which is the heuristic default. Under --claude-play the human picks
// how many copies to make (0..max_count, default = max_count). The chooser receives the spell's name
// and the max affordable count; it returns the chosen count. Nulled by RevealLogPause for every
// search/rollout/enumeration scope, so it fires only for the REAL cast and the greedy heuristic stands
// there -> autonomous play and the search stay byte-identical. Inert (greedy) unless set.
using ReplicateChooser = std::function<int(const GameState& state, int controller,
                                           const std::string& source, int max_count)>;
extern thread_local ReplicateChooser* g_play_replicate_chooser;

// ---- Human-play X-value chooser ("target player draws X": Stroke of Genius) --------------------
// Under human play X is NOT a plan axis: the menu carries ONE representative cast per target player
// (DecisionProvider::DrawXCandidates' human branch), and the X itself is picked HERE, at the cast's
// payment in the shared TurnSolver apply_one, from every legal value 0..max_x (max_x = what the live
// pool can pay right now). Why: a big untap loop floats 50+ mana, and one plan per (target, X) made the
// Stroke group ~110 digits wide -- the viewer plan-space valve then dropped Stroke entirely (seed 80016,
// AccomplishedAlchemist) and the human could not win. Reply = the X value itself; -1 / out of range =
// `default_x`. `target` 0 = you draw, 1 = the opponent draws; `lethal_x` = the minimal decking X at the
// opponent (0 = unknown / not dealt). Shares the positional --choices stream. Nulled by RevealLogPause
// (and ComboOffApplyPause), so every search / rollout / trial apply keeps the plan's X -> autonomous play
// is byte-identical (the autonomous menu never takes the human branch either).
using XValueChooser = std::function<int(const GameState& state, int controller, const std::string& source,
                                        int target, int max_x, int default_x, int lethal_x)>;
extern thread_local XValueChooser* g_play_x_value_chooser;

// ---- Human-play firebreathing-amount chooser (#4) ----------------------------------------------
// At combat, LEFTOVER mana is spent greedily on attacker pumps (Scourge {R}:+1/+0, Lathliss {1}{R}:
// team +1/+0) by ApplyFirebreathing. Under --claude-play the human instead chooses how many pump
// ACTIVATIONS to make (0..max, default = the greedy max), so they can hold mana back. Fires at most
// once per combat (once per turn), so it rides a TURN-keyed side-channel (--firebreathe), NOT the
// positional --choices stream -> existing references (no --firebreathe) replay byte-identically as
// greedy. Returns the chosen count, or -1 for the greedy default. Nulled by RevealLogPause so every
// search/rollout pumps greedily -> autonomous byte-identical. Inert (greedy) unless set.
using FirebreatheChooser = std::function<int(const GameState& state, int controller,
    const std::vector<int>& attacker_indices, int max_activations)>;
extern thread_local FirebreatheChooser* g_play_firebreathe_chooser;

// ---- Human-play Jitte counter-spend chooser -----------------------------------------------------
// Umezawa's Jitte: how many charge counters to spend on "+2/+2 until end of turn" for this
// attacker's combat damage. Same shape as the firebreathe chooser (attacker indices + the greedy
// max = the counters available); returns the chosen spend, or -1 for the greedy default. Fires at
// most once per equipped attacker per combat, so like firebreathing it rides a TURN-keyed
// side-channel, not the positional --choices stream -- existing references replay byte-identically
// as greedy. Nulled by RevealLogPause so every search/rollout spends greedily.
extern thread_local FirebreatheChooser* g_play_jitte_chooser;

// ---- Reference-replay forced-ATTACKERS chooser -------------------------------------------------
// A saved reference records the human's CHOICES, but the attack declaration is engine-automatic --
// and its heuristic consults the spare-mana pools, so mana-model work legitimately changes WHO
// attacks. That divergence taps a creature the recorded post-combat line needed as a mana source
// and kills the replay (FiveColour s9_gi8: the bundle sent Deathrite Shaman in on T4, the recorded
// Cannons+Faeburrow+Oko line became unpayable). The recording DOES pin the attack -- every combat
// emits a play-viewer event naming the attackers -- so the replay passes them back on a TURN-keyed
// side-channel (--force-attackers), NOT the positional --choices stream. Given the turn, returns
// the recorded attacker names (declare exactly the CanAttackFull-eligible among them, bypassing
// the willingness heuristic) or nullptr for the natural declaration (turns the recording does not
// cover). Nulled by RevealLogPause so every search/rollout combat declares naturally. Inert unless
// set.
using AttackersChooser = std::function<const std::vector<std::string>*(int turn)>;
extern thread_local AttackersChooser* g_play_attackers_chooser;

// ---- Reference-replay payment-tap PREFERENCE chooser -------------------------------------------
// The companion to the attackers pin, for the other engine-automatic sub-decision a recording
// witnesses: WHICH sources paid. Two references proved no static tap order can reproduce both --
// FiveColour s13_gi12's T4 pre-main spent Deathrite and KEPT Bloom Tender (its multi-yield paid
// the post-combat casts) while s9_gi8's T3 needed Deathrite SPARED (its fuel paid T4) -- so where
// the recording brackets a payment between two same-(turn, phase) frames, the tapped-delta is
// passed back on a side-channel (--tap-pref) and preferred. Returns true when the recording
// tapped this permanent in the current (turn, phase); the scarcity greedy then ranks it ahead of
// every unpinned source. ORDER BIAS ONLY, never legality: an unpinned source still pays when the
// pinned set cannot, and enumeration/search run with the chooser nulled (RevealLogPause), so what
// is offered never changes -- only which copies pay it. Inert unless set.
using TapPrefChooser = std::function<bool(const GameState& state, const Permanent& p)>;
extern thread_local TapPrefChooser* g_play_tap_pref_chooser;
// The MAIN ORDINAL of the decision whose committed line is currently being applied (external-
// chooser play only; -1 outside a main-phase apply / for an added no-ordinal frame). Set by
// AIEngine's external-chooser loop right before it asks for the choice, so the payment taps of
// the chosen plan see the ordinal of the decision that chose them. Exists for the ORDINAL-KEYED
// --tap-pref form: a turn-aggregated preference applied to every payment tapped a land the
// recording spent only LATER that turn (Fluctuator s10_gi9: the {B} source went to the
// Fluctuator's {2}, stranding the recorded Unearth), so the pref must be scoped to the payment
// pair that witnessed it.
extern thread_local int g_play_cur_main_ordinal;

// ---- Human-play cast-ORDER chooser (#10) -------------------------------------------------------
// After the human commits a main-phase plan, they may pin the ORDER its non-sacrifice hand casts
// resolve in (e.g. cast payoff before enabler, or a specific Dragonstorm go-off sequence the
// canonical CastOrderRank batches wrong). Rather than enumerate permutations (O(k!), capped, and
// index-churning the positional --choices stream), the committed order rides a MAIN-PHASE-ORDINAL-
// keyed side-channel (--cast-order): given the ordinal of the just-chosen main-phase decision, the
// chooser returns the human's card-name order (empty => keep canonical). The executor reorders the
// chosen plan's non-sac casts to match and flags searched_order so ApplyPlanDirect honours vector
// order. Absent --cast-order => empty => canonical => existing references replay byte-identically.
// Consulted ONLY at the top-level external-chooser site (never in a rollout), so no RevealLogPause
// gating is strictly required; nulled there anyway for consistency. Inert unless set.
using CastOrderChooser = std::function<std::vector<std::string>(int main_ordinal)>;
extern thread_local CastOrderChooser* g_play_cast_order_chooser;

// Is the main-phase frame being offered RIGHT NOW one the engine is showing purely so the human can
// look at the board -- i.e. one the pre-2026-09-04 rule would have ended the phase on instead
// (nothing enumerated, or nothing enumerated that carries an action)? Set immediately before the
// external chooser is called and cleared straight after, so the harness writing the decision JSON
// sees it.
//
// It exists to keep `main_ordinal` STABLE, and that is the whole reason it is a flag rather than a
// local. The ordinal is the KEY a human's cast-order pin is recorded under (--cast-order
// "<ordinal>:A|B"), so inserting a frame renumbers every decision after it and a saved reference
// replays its pin against the wrong one. That is not hypothetical: it silently turned
// StompySurprise/claude_s1_gi0's recorded turn-4 win into a turn-5 one, with nothing else changed.
// A frame like this can never carry a cast order -- every plan in it is empty, so there is nothing
// to order -- so the honest fix is for it to consume no ordinal at all rather than for the pin to
// have to chase it.
extern thread_local bool g_play_frame_no_ordinal;

// ---- Human-play storage-land TAP-vs-CHARGE chooser (#6, Dwarven Hold / Mercadian Bazaar) -------
// A charged storage land either BURSTS this turn (tap it, spend counters as {R}) or CHARGES (leave it
// untapped -> +1 counter at end of turn). The clairvoyant search decides this from foresight (burst =
// payment shortfall, reserve when unneeded), but the NON-clairvoyant human -- who can't see their next
// draws -- must be able to explicitly HOLD the battery to build toward a future big burst. Fires once
// per (turn, charged storage land) at the START of the pre-combat main, BEFORE plan enumeration, so the
// offered plans reflect the hold. Returns true => hold (reserve untapped this turn); false => allow the
// normal tap/burst (the current heuristic). Keyed by (turn, land BATTLEFIELD INDEX) on a side-channel
// (--storage-hold), NOT the positional --choices stream -> existing references (no --storage-hold)
// replay byte-identically as the heuristic. Nulled by RevealLogPause; inert unless set.
using StorageHoldChooser = std::function<bool(const GameState& state, const Permanent& land, int counters)>;
extern thread_local StorageHoldChooser* g_play_storage_hold_chooser;
// MORPH -- turn face up at the OPPONENT'S END STEP (the `face_up` decision; SpellEffects.h
// PerformOpponentEndStepFaceUp). Offered the battlefield indices of our face-down permanents whose
// turn-face-up cost is payable now, with those costs; returns an index into `face_down_idx` to flip
// one (re-asked after each flip), or -1 = done. Human play only; nulled during search (RevealLogPause).
using FaceUpChooser = std::function<int(const GameState& state, const std::vector<int>& face_down_idx,
                                        const std::vector<std::string>& costs)>;
extern thread_local FaceUpChooser* g_play_face_up_chooser;
// INCANDESCENT SOULSTOKE at the OPPONENT'S END STEP (the `eot_put` decision; SpellEffects.h
// PerformOpponentEndStepEotPutsHuman, agent F 2026-11-14): offered the source (its battlefield index) and the
// distinct Elemental creature card names in hand that source can put now with the mana left untapped; returns
// an index into `names` to activate it (re-asked while another untapped source remains), or -1 = done.
// Human play only; nulled during search (RevealLogPause).
using EotPutChooser = std::function<int(const GameState& state, int source_idx, const std::vector<std::string>& names)>;
extern thread_local EotPutChooser* g_play_eot_put_chooser;
// The play viewer opts into a pre-draw Magus of the Bazaar activation choice. Saved
// reference replays without the flag keep their original positional choices.
extern thread_local bool g_play_magus_upkeep_prompt;

// ---- Human-play land-entry chooser (enter a "pay a cost, or the land enters tapped" land) ------
// Two lands present this choice as they enter: a shock land (etb_pay_life_to_untap -> pay N life to
// enter untapped) and a reveal land like Frostboil Snarl (etb_untap_reveal_subtypes -> reveal a
// matching land in hand to enter untapped). Both collapse to one binary decision: enter UNTAPPED by
// paying the cost, or enter tapped. Autonomously (and in every search rollout) the engine takes the
// heuristic (shock: pay iff mana is needed this turn; reveal: reveal iff able) -- `heuristic_untapped`
// carries that default. `pay_life` is the shock life cost (0 for a reveal land); `reveal_types` names
// the subtypes a reveal land wants (empty for a shock land, e.g. {"Island","Mountain"} for a Snarl).
// The chooser returns true to enter untapped (pay the cost), false to enter tapped. Fires only when
// there is a REAL choice (shock: affordable; reveal: a matching card is in hand) -- see
// LandEntryHasChoice. Nulled by RevealLogPause for every search/rollout/enumeration scope, so it fires
// only on the REAL land drop and the heuristic stands there -> autonomous play and the search stay
// byte-identical. Inert (heuristic) unless set.
using LandEntryChooser = std::function<bool(const GameState& state, int controller,
                                            const std::string& source, int pay_life,
                                            const std::vector<std::string>& reveal_types,
                                            bool heuristic_untapped)>;
extern thread_local LandEntryChooser* g_play_land_entry_chooser;

// ---- Human-play RAD-COUNTER mode chooser (Mariposa Military Base) -------------------------------
// "You may have this land enter tapped. If you do, you get N rad counters." A separate chooser from
// LandEntryChooser because it is the opposite question: that one asks whether to PAY to enter
// untapped, this one asks whether to accept entering tapped to GAIN something. Folding them would
// make `heuristic_untapped` mean two different things.
// Returns true to take the counters (and enter tapped). Nulled by RevealLogPause for every
// search/rollout/enumeration scope, so it fires only on the REAL land drop and the searched
// Plan::rad_mode stands there -> autonomous play and the search stay byte-identical.
using LandRadChooser = std::function<bool(const GameState& state, int controller,
                                          const std::string& source, int rad_counters)>;
extern thread_local LandRadChooser* g_play_land_rad_chooser;

// ---- Human-play Soulfire own-target chooser (WHICH of your creatures the dig also targets) ------
// Soulfire Eruption targets the face + opponent creatures + (optionally) you + a SEARCHED COUNT of
// your OWN creatures (each = a deeper dig + a bigger Hinata discount, but takes a random exiled
// card's damage). The count is chosen by the search; autonomously SoulfireDig picks WHICH creatures
// Under --claude-play the human picks the FULL Soulfire target set (like Crackle): the chooser
// receives `legal` = the whole canonical target order (SoulfireTargetOrder: opponent face
// [TARGET_OPP_FACE], self [TARGET_SELF_FACE], opponent creatures, own creatures, each a sentinel or a
// battlefield index), `min_targets` = the affordability floor (the count the cast already paid the
// Hinata discount for), and the heuristic default subset. It returns the chosen subset (size in
// [min_targets, legal.size()], each an entry of `legal`); SoulfireDig re-canonicalises it and assigns
// the exiled cards positionally. Nulled by RevealLogPause for every search/rollout/enumeration scope
// (SoulfireDig runs in both the executor and the rollout), so it fires only for the REAL resolution
// and the search stays byte-identical. Inert unless set.
using SoulfireTargetChooser = std::function<std::vector<int>(const GameState& state, int controller,
                                                             const std::string& source,
                                                             const std::vector<int>& legal,
                                                             int min_targets,
                                                             const std::vector<int>& heuristic_subset)>;
extern thread_local SoulfireTargetChooser* g_play_soulfire_chooser;

// ---- Human-play Dragonstorm put chooser (WHICH library Dragons enter -- override the rule) --------
// Dragonstorm puts up to `max_puts` (the storm count, capped by Dragons left in library) Dragons from
// the library onto the battlefield. Autonomously DragonstormProvider::TutorToBattlefieldPutOrder
// SELECTS which Dragons by role (Lathliss = token engine, Scourge = pinger, Utvara = attack tokens,
// Karrthus/Kolaghan = haste) and PerformTutorToBattlefield ORDERS them by a fixed play order (Lathliss
// -> Scourges -> Utvara -> Karrthus -> Kolaghan; Lathliss/Scourge stay front, order-dependent). Under
// --claude-play the human OVERRIDES only the SELECTION: `candidates` = the library Dragon copies in
// that play order (one Card per copy, so multiplicity + the cap read naturally), `max_puts` = the cap,
// `heuristic_subset` = the indices (into `candidates`) the rule picked (the default). The chooser
// returns the chosen indices into `candidates` (size 0..max_puts); the engine keeps candidate order --
// already the rule's play order -- so the human picks WHICH, never the order. Nulled by RevealLogPause
// for every search/rollout/enumeration scope, so it fires only on the REAL resolution and the rule
// stands as the autonomous/search default -> byte-identical. Inert (rule) unless set.
using DragonChooser = std::function<std::vector<int>(const GameState& state, int controller,
                                                     const std::string& source,
                                                     const std::vector<Card>& candidates,
                                                     int max_puts,
                                                     const std::vector<int>& heuristic_subset)>;
extern thread_local DragonChooser* g_play_dragon_chooser;

// Defense of the Heart upkeep sac-tutor chooser (--claude-play / viewer). "Sacrifice this
// enchantment, search your library for up to two creature cards, put those cards onto the
// battlefield." WHICH creature cards (up to max_puts, possibly fewer or none -- "up to") is a real
// human choice. `candidates` = the distinct-by-copy creature cards in the library (one Card per
// library slot, pre-sorted into the engine's enter order), `heuristic_subset` = the indices (into
// candidates) the provider's SacTutorPutList default would put. The chooser returns the chosen
// indices into `candidates` (taken in ascending order = enter order). Nulled by RevealLogPause for
// every search/rollout/enumeration scope, so it fires only on the REAL upkeep resolution and
// autonomous/search play is byte-identical (chooser null -> the provider heuristic is untouched).
using SacTutorChooser = std::function<std::vector<int>(const GameState& state, int controller,
                                                       const std::string& source,
                                                       const std::vector<Card>& candidates,
                                                       int max_puts,
                                                       const std::vector<int>& heuristic_subset)>;
extern thread_local SacTutorChooser* g_play_sac_tutor_chooser;

// ---- Human-play Reveillark revive chooser (--claude-play / viewer) --------------------------
// Reveillark's LTB: "return up to two target creature cards with power 2 or less from your
// graveyard to the battlefield." WHICH (up to max_returns, possibly fewer -- "up to") is a real
// human choice the engine resolves via MeliraPodProvider::ReviveCandidates autonomously. Same
// contract as SacTutorChooser: `candidates` = the qualifying graveyard cards (one per copy, in
// graveyard order), `heuristic_subset` = candidate indices the provider default would return;
// the chooser returns chosen indices (returned in the provider's order semantics -- see
// PerformReturnFromGraveyardToBattlefield). Nulled by RevealLogPause for every search scope, so
// it fires only on the REAL resolution and autonomous play is byte-identical.
using ReviveChooser = SacTutorChooser;
extern thread_local ReviveChooser* g_play_revive_chooser;

// ---- Human-play single graveyard-return chooser (`gy_return_one`; --claude-play / viewer) -----------
// One "return target creature card from your graveyard to the battlefield" choice with ONE alternative:
// Abiding Grace's end-step "choose one" (alt_text "Gain 1 life" -- the other mode) and Emeria, the Sky
// Ruin's upkeep "you may return" (alt_text "Return nothing"). `candidates` = the legal graveyard cards,
// one per copy, graveyard order. Returns 0 = the alternative, i >= 1 = return candidates[i-1]; any
// other value keeps `heuristic_default` (same encoding). Asked only when at least one candidate exists
// (with none, the alternative is the only legal choice). Nulled by RevealLogPause for every
// search/rollout scope, so autonomous play keeps the searched/provider pick and stays byte-identical.
using GyReturnOneChooser = std::function<int(const GameState& state, int controller,
                                             const std::string& source, const std::string& alt_text,
                                             const std::vector<Card>& candidates,
                                             int heuristic_default)>;
extern thread_local GyReturnOneChooser* g_play_gy_return_one_chooser;

// ---- Human-play Celes rummage chooser (--claude-play / viewer) ------------------------------
// Celes, Rune Knight's ETB: "discard any number of cards, then draw that many cards plus one."
// WHICH cards (any number, zero is fine -- the bonus draw still happens) is a real human choice
// the engine resolves with an excess-lands heuristic autonomously. Same contract as
// SacTutorChooser: `candidates` = the whole hand (one entry per card, hand order),
// `heuristic_subset` = the indices the excess-lands default would discard, max_puts = hand size
// (no cap -- "any number"). Nulled by RevealLogPause for every search scope.
using RummageChooser = SacTutorChooser;
extern thread_local RummageChooser* g_play_rummage_chooser;

// Goblin Lackey combat-cheat chooser (--claude-play / viewer). "Whenever Goblin Lackey deals combat
// damage to a player, you MAY put a Goblin permanent card from your hand onto the battlefield." WHICH
// card (or decline -- it is a "may") is a real human choice. `candidates` = the matching Goblin
// permanent cards in hand (one Card per hand slot), `heuristic_index` = the index (into candidates) the
// engine's heuristic (highest-MV) would put. The chooser returns the chosen index into `candidates`, or
// -1 to decline. Nulled by RevealLogPause for every search/rollout/enumeration scope, so it fires only
// on the REAL combat-damage resolution and autonomous/search play is byte-identical (chooser null ->
// the heuristic path is untouched). Inert unless set.
using LackeyChooser = std::function<int(const GameState& state, int controller, const std::string& source,
                                        const std::vector<Card>& candidates, int heuristic_index)>;
extern thread_local LackeyChooser* g_play_lackey_chooser;

// Maelstrom Archangel free-cast chooser (--claude-play / viewer). "Whenever this creature deals combat
// damage to a player, you MAY cast a spell from your hand without paying its mana cost." Modeled as a
// banked charge spent in the post-combat main (GameState::free_casts_available, user-approved), but it
// is a ONE-TIME triggered choice, not a standing menu option: offering a "#FREE" variant of every hand
// card inside the ordinary main-phase plan list let the player cast anything at any point in that
// phase, and -- worse -- silently collapsed to the PAID variant when they simply queued the card, so
// the charge evaporated unused. This chooser asks once, exactly like the Lackey put above: WHICH spell
// (or decline, it is a "may"). `candidates` = the castable-for-free cards in hand, one per hand slot;
// the chooser returns an index into it, or -1 to decline. Nulled by RevealLogPause for every
// search/rollout scope, so autonomous play keeps the plan-variant path and stays byte-identical.
// `source` names the trigger that offers the free cast ("Maelstrom Archangel", or the
// cascade / Breaching Dragonstorm / Creative Technique card at its resolution site), so the
// viewer labels the decision correctly now that four mechanics share this chooser.
// `walked` = the NON-HIT cards the trigger's library walk skipped past, in walk order (empty
// for Archangel's from-hand charge). Purely informational: the dialog shows what the walk
// revealed alongside the hit, so the player can judge the free cast with the same knowledge
// the walk just made public (USER request 2026-09-03). The same list reaches the history via
// each walk site's EmitReveal.
using FreeCastChooser = std::function<int(const GameState& state, int controller,
                                          const std::string& source,
                                          const std::vector<Card>& candidates, int heuristic_index,
                                          const std::vector<std::string>& walked)>;
extern thread_local FreeCastChooser* g_play_free_cast_chooser;
// A PAID follow-up asked through the free_cast decision (PRESENTATION ONLY). Unpredictable Cyclone's walk
// reuses free_cast for "Remand the free-cast hit?" (and "...then Remand that Remand?"), but those spells
// are NOT free -- each Remand pays its own cost (USER 2026-10-28: *"it isn't really a free cast"*). The
// site installs this (FreeCastPaidScope) around the chooser call and the decision JSON then carries
// `paid_cost` / `paid_target` / `paid_outcome`, which the viewer words as a paid cast. The decision's
// type, source, candidates and answer encoding are unchanged, so every recorded game replays as before.
struct FreeCastPaidInfo
{
    std::string cost;      // the total mana paid, e.g. "{1}{U}" (two Remands: both costs)
    std::string target;    // what the paid spell targets (the walk's hit, or the first Remand)
    std::string outcome;   // what happens if accepted, in words
};
extern thread_local const FreeCastPaidInfo* g_play_free_cast_paid;
class FreeCastPaidScope
{
public:
    explicit FreeCastPaidScope(const FreeCastPaidInfo* info) : m_prev(g_play_free_cast_paid)
    { g_play_free_cast_paid = info; }
    ~FreeCastPaidScope() { g_play_free_cast_paid = m_prev; }
    FreeCastPaidScope(const FreeCastPaidScope&)            = delete;
    FreeCastPaidScope& operator=(const FreeCastPaidScope&) = delete;
private:
    const FreeCastPaidInfo* m_prev;
};

// ---- Human-play MADNESS chooser (Vampires A1, 2026-10-18; CR 702.35) -------------------------
// "If you discard a card with madness, discard it into exile. When you do, cast it for its madness
// cost or put it into your graveyard." Asked at EVERY madness trigger in a REAL resolution (an
// outlet's discard cost -- Falkenrath Pit Fighter, Stromkirk Condemned, the Blood token -- the
// cleanup discard, or any resolving discard effect), from the shared ResolvePendingMadness
// (SpellEffects.h). `source` = what discarded the card ("Stromkirk Condemned", "cleanup", ...),
// `card` = the exiled card, `options` = the payable casts (one per distinct madness cost x convoke
// arm; label is human-readable, cost_text the mana actually paid after convoke). Returns an index
// into `options`, or -1 = decline (the card goes to the graveyard). `heuristic_index` = the
// provider's pick (-1 = its default is to decline). The card is in EXILE, so the GUI asks in a
// modal with the card image (the cascade free_cast precedent). Nulled by RevealLogPause for every
// search/rollout scope -> autonomous play keeps the searched pin / provider rule, byte-identical.
struct MadnessChoice
{
    std::string cost_text;       // the mana paid, e.g. "{2}{B}" or "{B}" after convoke
    int         convoke_taps = 0;   // creatures tapped for convoke
    std::string label;           // "Cast for {2}{B}, tapping 2 creatures (convoke)"
};
using MadnessChooser = std::function<int(const GameState& state, int controller, const std::string& source,
                                         const Card& card, const std::vector<MadnessChoice>& options,
                                         int heuristic_index)>;
extern thread_local MadnessChooser* g_play_madness_chooser;

// ---- Human-play demonstrate chooser (Creative Technique, CR 702.145) ------------------------
// "You may copy this spell" -- a yes/no asked as the demonstrate trigger resolves. `spell` is
// the demonstrating spell; `heuristic_default` is the provider's call (true = copy, the
// near-dominant line). Nulled by RevealLogPause for every search/rollout scope, so autonomous
// play keeps the provider decision and stays byte-identical.
using DemonstrateChooser = std::function<bool(const GameState& state, int controller,
                                              const Card& spell, bool heuristic_default)>;
extern thread_local DemonstrateChooser* g_play_demonstrate_chooser;

// ---- Human-play modal attack-trigger chooser (Tectonic Giant's "choose one") ----------------
// "Whenever this creature attacks ... choose one -- * 3 damage to each opponent; * exile the top
// two cards, play one of them." `source` names the triggering creature; `heuristic_default` is
// the branch's default (ResolveAttackModalMode), which is also what the searched pin resolves to
// when the axis picked it. Returns 0 (damage) or 1 (impulse); any other value keeps the default.
// Nulled by RevealLogPause for every search/rollout scope, so the autonomous engine keeps the
// searched/provider mode and stays byte-identical.
using AttackModeChooser = std::function<int(const GameState& state, int controller,
                                            const std::string& source, int heuristic_default)>;
extern thread_local AttackModeChooser* g_play_attack_mode_chooser;

// ---- Human-play "spend the once-each-turn team wave?" chooser (Nykthos Paragon) --------------
// "Whenever you gain life, you MAY put that many +1/+1 counters on each creature you control. Do
// this only once each turn." Asked ONCE per life-gain EVENT (not once per copy -- which copies are
// spent is unobservable, only the count is a decision), only while at least one unused copy is out.
// `source` names the triggering card, `amount` is the life this event gained, `copies_unused` is how
// many uses are available, and `heuristic_count` is what the provider would spend (greedy = all).
// Returns 0..copies_unused; anything outside that range keeps the heuristic. DECLINING (0) does not
// consume a use, so banking it for a bigger gain later in the turn is expressible.
// Nulled by RevealLogPause for every search/rollout scope, so the autonomous engine keeps the
// provider's count and stays byte-identical.
using LifegainCountersChooser = std::function<int(const GameState& state, int controller,
                                                 const std::string& source, int amount,
                                                 int copies_unused, int heuristic_count)>;
extern thread_local LifegainCountersChooser* g_play_lifegain_counters_chooser;

// ---- Human-play ETB tutor chooser (Goblin Matron entering OFF a cast) ----------------------
// A tutor resolved from a CAST already has its target decided: the search enumerates one plan
// variant per candidate, so the human picks it in the viewer's variant dialog and PerformTutor
// receives a non-empty target_name. But the SAME ETB fires when the creature is PUT onto the
// battlefield -- a Goblin Lackey combat cheat, an Aether Vial deploy, a Muxus reveal -- and that
// path has no plan and no variant, so PerformTutor fell through to `cands.front()` and searched up
// a card the human never chose (the reported bug: a Lackey-dropped Matron silently fetched Goblin
// Chieftain). This chooser closes that asymmetry: `candidates` = the provider's tutor candidates
// (unpruned in human play, so every legal Goblin card), `heuristic_index` = what the engine would
// have taken. Returns the chosen index, or -1 to DECLINE -- Matron reads "you MAY search", so
// declining is a legal line the engine could not previously express. Nulled by RevealLogPause for
// every search/rollout/enumeration scope, so autonomous + batch play is byte-identical. Inert unless set.
// `suggested` = indices into `candidates` the provider's NARROWED set holds (DecisionProvider::
// TutorMarksSuggested -- Bruna's Glittering Wish); the viewer badges them, the order is untouched.
// Empty for every other tutor.
using TutorChooser = std::function<int(const GameState& state, int controller, const std::string& source,
                                       const std::vector<std::string>& candidates, int heuristic_index,
                                       const std::vector<int>& suggested)>;
extern thread_local TutorChooser* g_play_tutor_chooser;

// ---- Human-play draw sink (accurate per-draw reporting for the viewer history) -------------
// Under --claude-play the viewer wants to show exactly what was drawn and on which turn, rather
// than guessing from a hand diff (which can't tell duplicate copies apart or split a cantrip
// draw from the turn draw). When set, the REAL draw sites append (turn_number, card_name) here
// at the moment each card is drawn: the per-turn draw (GameEngine::DrawStep) and the cantrip
// draws executed in TurnSolver::ApplyPlanDirect (Ponder/Preordain DrawN, Treasure Hunt
// DrawUntilNonland, Light Up staged draws). Expressive Iteration is NOT recorded here -- it has
// its own decision panel that already shows the hand/exile/bottom split. Nulled by RevealLogPause
// for every search/rollout/enumeration scope, so it fires ONLY for real draws and autonomous play
// is byte-identical (appending to an external vector never touches GameState). Inert unless set.
extern thread_local std::vector<std::pair<int, std::string>>* g_play_draw_sink;

// ---- Human-play REVEAL sink (what was revealed, and what happened to each card) -------------
// Every reveal already funnels through GameLogger::LogReveal, but that only reaches the SAVED game
// log -- the play viewer's history never saw it, so a Muxus reveal, a searched-up tutor target or a
// scry looked like nothing happened and the player had to infer it from a board diff. When set, the
// single LogReveal chokepoint appends one entry per reveal here, and the next main-phase decision
// emits them so the viewer can print them as history lines. Mirrors g_play_draw_sink exactly: real
// sites append, the decision consumer clears. Null in search/rollout (LogReveal is gated on
// g_reveal_logger, which RevealLogPause nulls), so play is byte-identical.
//
// `disposition` is per-card and parallel to `cards`: "-> battlefield", "-> bottom of library",
// "-> hand", "" when the source did not say. The rule this encodes (user, 2026-08-03): a player must
// never have to guess WHAT was revealed or WHAT WE DID with it.
struct PlayReveal
{
    int                      turn = 0;
    std::string              source;
    std::vector<std::string> cards;
    std::vector<std::string> disposition;
};
extern thread_local std::vector<PlayReveal>* g_play_reveal_sink;

// Is ANYONE listening for a reveal? True when the saved game log is being written OR the play viewer
// is attached. Every reveal site guards on this rather than on g_reveal_logger alone -- --claude-play
// attaches no GameLogger, so a g_reveal_logger-only guard silently dropped every reveal in the very
// mode a human is watching (the bug: a Muxus put-split showed as nothing at all).
inline bool RevealVisible() { return g_reveal_logger != nullptr || g_play_reveal_sink != nullptr; }

// Route ONE reveal to whichever sinks are live: the saved game log and/or the viewer history. `turn`
// stamps the viewer entry (the game log takes it from the open phase).
//
// THE INVARIANT (user, 2026-08-03): **whatever the viewer history shows, the log records.** One
// reveal, one `dispositions` channel, both sinks. There used to be two channels and a `viewer_only`
// escape hatch, added to dodge the fact that GameLogger::LogReveal folds into the PLAY DIGEST -- so a
// pure reporting change forced a ground-truth rebaseline. That trade is the wrong way round: it made
// the saved log strictly less informative than the screen, and a Lackey deck's cheat-into-play
// choices had to be reverse-engineered from per-phase board deltas during an A/B. Pay the rebaseline.
//
// Where a site gives no explicit disposition the label is DERIVED from the kept / bottomed sets --
// identically for both sinks (see EmitReveal), so the log stays information-complete without
// materialising a redundant string into the digest at every scry.
void EmitReveal(int turn, const std::string& source,
                const std::vector<int>& looked_at_nums,
                const std::vector<std::string>& looked_at_names,
                const std::vector<int>& kept_nums,
                const std::vector<int>& bottomed_nums,
                const std::vector<std::string>& dispositions = {});

// The one derivation of a per-card reveal label, shared by the log renderer and the viewer so the
// two can never drift. Explicit disposition wins; otherwise kept / bottomed decide.
std::string RevealDisposition(int card_num,
                              const std::vector<int>& kept_nums,
                              const std::vector<int>& bottomed_nums);

// Life-affecting-event sink for the play viewer's history (damage / lifegain enumeration). Mirrors
// g_play_draw_sink: when set, the REAL resolution sites append a PlayEvent as each combat / burn /
// lifegain-loss event happens, so the NEXT emitted decision reports exactly the events since the
// last one (the viewer renders them in the history so the user needn't recompute life by hand).
// `kind` is one of "combat" / "damage" / "lifegain" / "lifeloss" (drives the viewer icon+colour);
// `text` is the human-readable line. Nulled by RevealLogPause during every search/rollout scope, so
// only real play appends -> autonomous play is byte-identical (an external vector never touches
// GameState). Inert unless set.
// `extra` (EXTRA TURNS, Emrakul): the extra turns taken so far in the real game when the event fired
// (g_play_extra_turns_taken, stamped by GameEngine::RunTurnFrom at each turn start), so a serializer can
// write turn_seq = turn + extra -- two turns can share a round (`turn`), and the per-turn replay specs
// (--force-attackers off the combat events) key on turns TAKEN. 0 for every game without an extra turn,
// whose JSON then carries no turn_seq (byte-identical).
struct PlayEvent { int turn; std::string kind; std::string text; int extra = 0; };
extern thread_local std::vector<PlayEvent>* g_play_event_sink;
extern thread_local int g_play_extra_turns_taken;
// Append a play event if the sink is live (real play only). Safe no-op otherwise.
inline void EmitPlayEvent(int turn, const char* kind, std::string text)
{
    if (g_play_event_sink) { g_play_event_sink->push_back({ turn, kind, std::move(text), g_play_extra_turns_taken }); }
}

// Server-truth "dropped cast" sink for the play viewer (SERVER-TRUTH RESOLUTION). When a committed
// main-phase plan is applied through TurnSolver::ApplyPlanDirect::apply_one and a declared hand cast
// CANNOT be paid, that cast is silently left in hand; the apply site appends its name here. The next
// emitted decision reports "dropped_casts" so the browser knows AUTHORITATIVELY which casts failed --
// replacing the client-side detectDropped board-diff heuristic that false-positived on working lines
// (e.g. a self-sacrificing/redrawn cast, or a mid-plan pause). Nulled by RevealLogPause during every
// search/rollout/enumeration scope (incl. CheckLine's plan_pays trial-apply), so autonomous play is
// byte-identical (appending to an external vector never touches GameState). Inert unless set.
extern thread_local std::vector<std::string>* g_play_dropped_cast_sink;
// ...and WHY each one dropped (Q37, USER 2026-10-29: "Seething Song plans should error properly if cast with 1
// mana"). One human-readable reason per entry of the cast sink above, read off the board AT the failed payment
// ("Seething Song costs {2}{R}; only 1 mana available"), so the viewer's rollback and the line validation can say
// what the line was short of instead of a generic "not enough mana". PAIRED: written only while
// g_play_dropped_reason_pair == g_play_dropped_cast_sink, so a scope that swaps the cast sink for a local one
// (a trial apply) without swapping this pair never lands its reasons in the outer log -- and RevealLogPause,
// which nulls the cast sink, silences both. Index-aligned with the cast sink: a drop recorded by a site that
// gives no reason gets "" (PlayReportDrop pads). Viewer-only, like the cast sink: GameState is never touched.
extern thread_local std::vector<std::string>*       g_play_dropped_reason_sink;
extern thread_local const std::vector<std::string>* g_play_dropped_reason_pair;
// Is a reason wanted for the next drop? (Callers build the reason -- a board scan -- only when this is true.)
inline bool PlayDropReasonWanted()
{
    return g_play_dropped_cast_sink != nullptr && g_play_dropped_reason_sink != nullptr
        && g_play_dropped_reason_pair == g_play_dropped_cast_sink;
}
// Record one drop in the cast sink (the caller has checked it is non-null) and, when wanted, its reason.
inline void PlayReportDrop(const std::string& name, const std::string& reason)
{
    g_play_dropped_cast_sink->push_back(name);
    if (PlayDropReasonWanted())
    {
        g_play_dropped_reason_sink->resize(g_play_dropped_cast_sink->size() - 1);   // pad any unreasoned drop
        g_play_dropped_reason_sink->push_back(reason);
    }
}
// Install a (casts, reasons) pair for a scope -- the harness's logs, or a trial apply's locals -- and restore
// the previous pair on exit.
struct PlayDropSinkScope
{
    std::vector<std::string>*       prev_casts;
    std::vector<std::string>*       prev_reasons;
    const std::vector<std::string>* prev_pair;
    PlayDropSinkScope(std::vector<std::string>* casts, std::vector<std::string>* reasons)
        : prev_casts(g_play_dropped_cast_sink), prev_reasons(g_play_dropped_reason_sink),
          prev_pair(g_play_dropped_reason_pair)
    { g_play_dropped_cast_sink = casts; g_play_dropped_reason_sink = reasons; g_play_dropped_reason_pair = casts; }
    ~PlayDropSinkScope()
    { g_play_dropped_cast_sink = prev_casts; g_play_dropped_reason_sink = prev_reasons; g_play_dropped_reason_pair = prev_pair; }
    PlayDropSinkScope(const PlayDropSinkScope&) = delete;
    PlayDropSinkScope& operator=(const PlayDropSinkScope&) = delete;
};

// ---- RevealLogPause fast-path flag (PURE PERF; docs/design/engine-cost-profile-2026-08-16.md #2) --
// RevealLogPause proves "nothing is installed" by loading 26 chooser/sink pointers, and it is
// constructed millions of times per search game. This flag replaces those 26 loads with one.
//
// CONTRACT: the flag may be stale TRUE -- that is SAFE, it just takes today's full save/null/restore
// path, which is exactly correct and only slower. It must NEVER be stale FALSE, which would let a
// human chooser fire inside the search. So: SET IT AT EVERY SITE THAT INSTALLS A g_play_* HOOK, and
// never clear it. Today that is one place, ClaudePlayHarness::Install (src/main.cpp), plus a
// belt-and-braces set at the top of RunClaudePlay.
//
// g_reveal_logger and g_real_resolution are deliberately NOT covered and stay live reads:
// g_reveal_logger is set per-game by GameEngine::RunGame's RevealScope, so folding it into a sticky
// flag would permanently kill the fast path on every logged/digest run -- strictly worse than today,
// where the outer pause nulls it and the nested pauses (the hot case) still hit the fast path.
extern thread_local bool g_play_hooks_installed;
struct DredgeChooser;
extern thread_local DredgeChooser* g_dredge_chooser;
void PauseHookAuditFail();

// The pre-flag predicate, kept as the hatch + audit reference implementation.
inline bool AllPlayHooksNull()
{
    return g_play_top_chooser == nullptr && g_play_target_chooser == nullptr
        && g_dredge_chooser == nullptr
        && g_play_bounce_chooser == nullptr && g_play_dig_chooser == nullptr
        && g_play_discard_chooser == nullptr && g_play_ei_chooser == nullptr
        && g_play_retrace_chooser == nullptr && g_play_soulfire_chooser == nullptr
        && g_play_draw_sink == nullptr && g_play_reveal_sink == nullptr
        && g_play_event_sink == nullptr && g_play_dropped_cast_sink == nullptr
        && g_play_sacrifice_chooser == nullptr && g_play_replicate_chooser == nullptr
        && g_play_x_value_chooser == nullptr
        && g_play_land_entry_chooser == nullptr && g_play_land_rad_chooser == nullptr
        && g_play_dragon_chooser == nullptr
        && g_play_sac_tutor_chooser == nullptr && g_play_lackey_chooser == nullptr
        && g_play_revive_chooser == nullptr && g_play_flicker_chooser == nullptr
        && g_play_treasurify_chooser == nullptr
        && g_play_rummage_chooser == nullptr
        && g_play_free_cast_chooser == nullptr && g_play_lightpaws_chooser == nullptr
        && g_play_demonstrate_chooser == nullptr
        && g_play_firebreathe_chooser == nullptr && g_play_cast_order_chooser == nullptr
        && g_play_storage_hold_chooser == nullptr && g_play_tutor_chooser == nullptr
        && g_play_face_up_chooser == nullptr && g_play_eot_put_chooser == nullptr
        && g_play_attach_host_chooser == nullptr && g_play_jitte_chooser == nullptr
        && g_play_attackers_chooser == nullptr && g_play_tap_pref_chooser == nullptr
        && g_play_loyalty_chooser == nullptr
        && g_play_attack_mode_chooser == nullptr
        && g_play_lifegain_counters_chooser == nullptr
        && g_play_fling_chooser == nullptr
        && g_play_etb_color_chooser == nullptr && g_play_etb_type_chooser == nullptr
        && g_play_card_name_chooser == nullptr   // P16
        && g_play_etb_keywords_chooser == nullptr && g_play_creature_type_chooser == nullptr
        && g_play_madness_chooser == nullptr
        && g_play_gy_return_one_chooser == nullptr;
}

// 0 = flag fast path (DEFAULT). 1 = MTG_PAUSE_HOOK_FLAG=0, the original 26-pointer scan (identical
// answer, slower) -- the revert hatch. 2 = MTG_PAUSE_HOOK_AUDIT=1, behave as mode 1 AND abort if the
// flag disagrees in the UNSAFE direction. Mode 2 is what empirically proves install-site
// exhaustiveness: run it over a claude-play replay, the only path where a hook is ever non-null.
inline int PauseHookMode()
{
    static const int m = EnvOn("MTG_PAUSE_HOOK_AUDIT") ? 2
                       : (EnvOn("MTG_PAUSE_HOOK_FLAG", true) ? 0 : 1);
    return m;
}

// RAII: null g_reveal_logger AND g_play_top_chooser for the current scope. Placed at the top of
// every search / rollout "thinking" function so planning-time scry/dig calls are neither logged
// nor handed to the human chooser; restores the previous values on exit (so nested scopes compose).
struct RevealLogPause
{
    GameLogger* saved;
    TopChooser* saved_chooser;
    TargetChooser* saved_tchooser;
    BounceChooser* saved_bchooser;
    DigChooser* saved_dchooser;
    DiscardChooser* saved_dischooser;
    DredgeChooser* saved_dredgechooser;
    EIChooser* saved_eichooser;
    RetraceDiscardChooser* saved_rtchooser;
    SoulfireTargetChooser* saved_sfchooser;
    std::vector<std::pair<int, std::string>>* saved_drawsink;
    std::vector<PlayEvent>* saved_evsink;
    std::vector<std::string>* saved_dropsink;
    BounceChooser* saved_sacchooser;
    ReplicateChooser* saved_repchooser;
    XValueChooser* saved_xvchooser = nullptr;
    LandEntryChooser* saved_lechooser;
    LandRadChooser*   saved_lradchooser = nullptr;
    DragonChooser* saved_dragchooser;
    SacTutorChooser* saved_sacttchooser;
    ReviveChooser* saved_revchooser;
    GyReturnOneChooser* saved_gyretchooser = nullptr;
    BounceChooser* saved_flickchooser;
    BounceChooser* saved_treasurifychooser;
    RummageChooser* saved_rumchooser;
    LackeyChooser* saved_lackeychooser;
    FreeCastChooser* saved_freecastchooser;
    DemonstrateChooser* saved_demochooser = nullptr;
    AttackModeChooser* saved_atkmodechooser = nullptr;
    LifegainCountersChooser* saved_lgcchooser = nullptr;
    BounceChooser* saved_flingchooser = nullptr;
    LightPawsChooser* saved_lpchooser;
    FirebreatheChooser* saved_fbchooser;
    CastOrderChooser* saved_cochooser;
    StorageHoldChooser* saved_shchooser;
    FaceUpChooser*      saved_fuchooser;
    EotPutChooser*      saved_eotputchooser;
    TutorChooser*       saved_tutorchooser;
    BounceChooser*      saved_ahchooser;
    FirebreatheChooser* saved_jitchooser;
    AttackersChooser*   saved_atkchooser;
    TapPrefChooser*     saved_tpchooser;
    LoyaltyTargetChooser* saved_loychooser;
    // The "as this enters" choosers (Coldsteel Heart's colour, Rick's ability pair). They fire from the
    // universal enter cascade, so without a pause every SIMULATED entry in the search (a Vial put of
    // Rick tried by plan enumeration) asked the human -- 16 phantom Rick prompts on Soldiers seed 7 T5
    // (USER 2026-10-06: "I hadn't even cast him yet").
    EtbColorChooser*    saved_etbcolchooser = nullptr;
    EtbTypeChooser*     saved_etbtypechooser = nullptr;
    EtbTypeChooser*     saved_cardnamechooser = nullptr;   // P16 Pithing Needle
    EtbKeywordsChooser* saved_etbkwchooser = nullptr;
    CreatureTypeChooser* saved_ctchooser = nullptr;
    MadnessChooser*     saved_madchooser = nullptr;   // Vampires A1 madness (fires from ResolvePendingMadness)
    std::vector<PlayReveal>* saved_revealsink;
    BlindOutcomeChooser* saved_blind_outcome = nullptr;
    BlindOutcomeChooser* saved_duel_resolution = nullptr;
    BlindDrawSpellChooser* saved_blind_draw = nullptr;
    bool saved_real;
    bool noop;   // fast path: nothing installed -> nothing to save/null/restore (see ctor)
    RevealLogPause()
    {
        // NESTED-pause fast path. The overwhelmingly common instance is a pause constructed
        // INSIDE an outer pause (per-EnumeratePlans / per-plan-scoring, millions per search game)
        // whose outer already nulled every hook -- or an autonomous batch run where no hook was
        // ever installed. In both cases every pointer below is already null and g_real_resolution
        // is false, so the full save+null (ctor) and restore (dtor) are no-ops by inspection.
        // One pass of null-checks replaces ~52 loads + ~52 stores across ctor+dtor (~5.6% of a
        // search game's Ir, gdb/callgrind 2026-08-12). Byte-identical: the skipped work writes
        // back exactly the values already present.
        // The 26 chooser/sink loads collapse to ONE sticky-flag load (g_play_hooks_installed, see
        // above). g_real_resolution and g_reveal_logger stay live reads -- both legitimately vary
        // per scope, and the first is what short-circuits this whole test at top-level real play.
        const int  mode     = PauseHookMode();
        const bool no_hooks = (mode == 0) ? !g_play_hooks_installed : AllPlayHooksNull();
        if (mode == 2 && !g_play_hooks_installed && !no_hooks) { PauseHookAuditFail(); }
        noop = !g_real_resolution && g_reveal_logger == nullptr && no_hooks;
        if (noop) { return; }
        saved = g_reveal_logger; saved_real = g_real_resolution; saved_chooser = g_play_top_chooser;
        saved_tchooser = g_play_target_chooser; saved_bchooser = g_play_bounce_chooser;
        saved_dchooser = g_play_dig_chooser; saved_dischooser = g_play_discard_chooser;
        saved_dredgechooser = g_dredge_chooser;
        saved_eichooser = g_play_ei_chooser; saved_rtchooser = g_play_retrace_chooser;
        saved_sfchooser = g_play_soulfire_chooser; saved_drawsink = g_play_draw_sink;
        saved_revealsink = g_play_reveal_sink;
        saved_evsink = g_play_event_sink; saved_dropsink = g_play_dropped_cast_sink;
        saved_sacchooser = g_play_sacrifice_chooser;
        saved_repchooser = g_play_replicate_chooser; saved_lechooser = g_play_land_entry_chooser;
        saved_xvchooser = g_play_x_value_chooser;
        saved_lradchooser = g_play_land_rad_chooser;
        saved_dragchooser = g_play_dragon_chooser; saved_sacttchooser = g_play_sac_tutor_chooser;
        saved_revchooser = g_play_revive_chooser;
        saved_gyretchooser = g_play_gy_return_one_chooser;
        saved_flickchooser = g_play_flicker_chooser;
        saved_treasurifychooser = g_play_treasurify_chooser;
        saved_rumchooser = g_play_rummage_chooser;
        saved_lackeychooser = g_play_lackey_chooser;
        saved_freecastchooser = g_play_free_cast_chooser;
        saved_demochooser = g_play_demonstrate_chooser;
        saved_atkmodechooser = g_play_attack_mode_chooser;
        saved_lgcchooser = g_play_lifegain_counters_chooser;
        saved_flingchooser = g_play_fling_chooser;
        saved_lpchooser = g_play_lightpaws_chooser;
        saved_fbchooser = g_play_firebreathe_chooser;
        saved_cochooser = g_play_cast_order_chooser;
        saved_shchooser = g_play_storage_hold_chooser;
        saved_fuchooser = g_play_face_up_chooser;
        saved_eotputchooser = g_play_eot_put_chooser;
        saved_tutorchooser = g_play_tutor_chooser;
        saved_ahchooser = g_play_attach_host_chooser;
        saved_jitchooser = g_play_jitte_chooser;
        saved_atkchooser = g_play_attackers_chooser;
        saved_tpchooser = g_play_tap_pref_chooser;
        saved_loychooser = g_play_loyalty_chooser;
        saved_etbcolchooser = g_play_etb_color_chooser;
        saved_etbtypechooser = g_play_etb_type_chooser;
        saved_cardnamechooser = g_play_card_name_chooser;   // P16
        saved_etbkwchooser = g_play_etb_keywords_chooser;
        saved_ctchooser = g_play_creature_type_chooser;
        saved_madchooser = g_play_madness_chooser;
        saved_blind_outcome = g_blind_outcome_chooser;
        g_blind_outcome_chooser = nullptr;
        saved_duel_resolution = g_duel_resolution_chooser;
        g_duel_resolution_chooser = nullptr;
        saved_blind_draw = g_blind_draw_chooser;
        g_blind_draw_chooser = nullptr;
        g_real_resolution = false; g_reveal_logger = nullptr; g_play_top_chooser = nullptr; g_play_target_chooser = nullptr;
        g_play_bounce_chooser = nullptr; g_play_dig_chooser = nullptr; g_play_discard_chooser = nullptr;
        g_dredge_chooser = nullptr;
        g_play_ei_chooser = nullptr; g_play_retrace_chooser = nullptr; g_play_soulfire_chooser = nullptr;
        g_play_draw_sink = nullptr; g_play_reveal_sink = nullptr; g_play_event_sink = nullptr; g_play_dropped_cast_sink = nullptr;
        g_play_sacrifice_chooser = nullptr;
        g_play_replicate_chooser = nullptr; g_play_land_entry_chooser = nullptr;
        g_play_x_value_chooser = nullptr;
        g_play_land_rad_chooser = nullptr; g_play_dragon_chooser = nullptr;
        g_play_sac_tutor_chooser = nullptr; g_play_revive_chooser = nullptr;
        g_play_gy_return_one_chooser = nullptr;
        g_play_flicker_chooser = nullptr; g_play_rummage_chooser = nullptr;
        g_play_treasurify_chooser = nullptr;
        g_play_lackey_chooser = nullptr; g_play_free_cast_chooser = nullptr;
        g_play_demonstrate_chooser = nullptr;
        g_play_attack_mode_chooser = nullptr;
        g_play_lifegain_counters_chooser = nullptr;
        g_play_fling_chooser = nullptr;
        g_play_lightpaws_chooser = nullptr; g_play_firebreathe_chooser = nullptr;
        g_play_cast_order_chooser = nullptr; g_play_storage_hold_chooser = nullptr;
        g_play_face_up_chooser = nullptr;
        g_play_eot_put_chooser = nullptr;
        g_play_tutor_chooser = nullptr;
        g_play_attach_host_chooser = nullptr; g_play_jitte_chooser = nullptr;
        g_play_attackers_chooser = nullptr; g_play_tap_pref_chooser = nullptr;
        g_play_loyalty_chooser = nullptr;
        g_play_etb_color_chooser = nullptr; g_play_etb_type_chooser = nullptr;
        g_play_card_name_chooser = nullptr;   // P16
        g_play_etb_keywords_chooser = nullptr; g_play_creature_type_chooser = nullptr;
        g_play_madness_chooser = nullptr;
    }
    ~RevealLogPause() { if (noop) { return; }
                        g_blind_outcome_chooser = saved_blind_outcome;
                        g_duel_resolution_chooser = saved_duel_resolution;
                        g_blind_draw_chooser = saved_blind_draw;
                        g_real_resolution = saved_real; g_reveal_logger = saved; g_play_top_chooser = saved_chooser;
                        g_play_target_chooser = saved_tchooser; g_play_bounce_chooser = saved_bchooser;
                        g_play_dig_chooser = saved_dchooser; g_play_discard_chooser = saved_dischooser;
                        g_dredge_chooser = saved_dredgechooser;
                        g_play_ei_chooser = saved_eichooser; g_play_retrace_chooser = saved_rtchooser;
                        g_play_soulfire_chooser = saved_sfchooser; g_play_draw_sink = saved_drawsink;
                        g_play_reveal_sink = saved_revealsink;
                        g_play_event_sink = saved_evsink; g_play_dropped_cast_sink = saved_dropsink;
                        g_play_sacrifice_chooser = saved_sacchooser;
                        g_play_replicate_chooser = saved_repchooser; g_play_land_entry_chooser = saved_lechooser;
                        g_play_x_value_chooser = saved_xvchooser;
                        g_play_land_rad_chooser = saved_lradchooser;
                        g_play_dragon_chooser = saved_dragchooser; g_play_sac_tutor_chooser = saved_sacttchooser;
                        g_play_revive_chooser = saved_revchooser;
                        g_play_gy_return_one_chooser = saved_gyretchooser;
                        g_play_flicker_chooser = saved_flickchooser;
                        g_play_treasurify_chooser = saved_treasurifychooser;
                        g_play_rummage_chooser = saved_rumchooser;
                        g_play_lackey_chooser = saved_lackeychooser;
                        g_play_free_cast_chooser = saved_freecastchooser;
                        g_play_demonstrate_chooser = saved_demochooser;
                        g_play_attack_mode_chooser = saved_atkmodechooser;
                        g_play_lifegain_counters_chooser = saved_lgcchooser;
                        g_play_fling_chooser = saved_flingchooser;
                        g_play_lightpaws_chooser = saved_lpchooser;
                        g_play_firebreathe_chooser = saved_fbchooser;
                        g_play_cast_order_chooser = saved_cochooser;
                        g_play_storage_hold_chooser = saved_shchooser;
                        g_play_face_up_chooser = saved_fuchooser;
                        g_play_eot_put_chooser = saved_eotputchooser;
                        g_play_tutor_chooser = saved_tutorchooser;
                        g_play_attach_host_chooser = saved_ahchooser;
                        g_play_jitte_chooser = saved_jitchooser;
                        g_play_attackers_chooser = saved_atkchooser;
                        g_play_tap_pref_chooser = saved_tpchooser;
                        g_play_loyalty_chooser = saved_loychooser;
                        g_play_etb_color_chooser = saved_etbcolchooser;
                        g_play_etb_type_chooser = saved_etbtypechooser;
                        g_play_card_name_chooser = saved_cardnamechooser;   // P16
                        g_play_etb_keywords_chooser = saved_etbkwchooser;
                        g_play_creature_type_chooser = saved_ctchooser;
                        g_play_madness_chooser = saved_madchooser; }
    RevealLogPause(const RevealLogPause&)            = delete;
    RevealLogPause& operator=(const RevealLogPause&) = delete;
};

// ---- COMBO OFF: make the REAL apply resolve exactly what the TRIAL apply resolved -------------
//
// The verify/apply pair was asymmetric in one specific, load-bearing way, and it is what forced the
// COMBO OFF gate to accept only STANDALONE go-off plans. The trial runs under RevealLogPause, which
// nulls all 26 CHOOSERS; the real apply (AIEngine's combo_off branch) ran with them LIVE. So any
// sub-decision inside the plan -- a wish target, a dig, an aura host -- resolved by ENGINE RANKING
// in the trial and by whatever the human answered in the real apply, and the two could disagree.
// That is EDF seed 7 exactly: "Combo off failed to actually do the right thing here" -- the trial's
// nulled chooser re-ranked two Living Wishes onto the sink and won, the real apply asked and did not.
// The 2026-09-07 fix removed the whole class of plan rather than the asymmetry.
//
// This removes the ASYMMETRY instead, which is both safer and much less restrictive: the button's
// apply nulls the same choosers the trial nulled, so the line the human is promised is the line that
// runs, whatever shape the plan has. It also happens to be the user's own specification of the
// button -- *"You either win or let the user do each required action"* (2026-09-07). A verified
// COMBO OFF is the "you win" branch: it asks nothing, because everything it would ask was already
// answered, identically, in the run that proved it wins.
//
// Deliberately NOT a RevealLogPause: the reveal logger, the event sink, the draw sink and
// g_real_resolution all stay LIVE, so the viewer's history shows every blink, exile and draw the
// go-off performed. Those are pure OUTPUT -- they cannot change a resolution -- so keeping them on
// costs nothing in fidelity to the trial.
//
// Constructed only on the `combo_off_verified` branch, which only the human-play gate can set.
struct ComboOffApplyPause
{
    TopChooser* c0; TargetChooser* c1; BounceChooser* c2; DigChooser* c3;
    DiscardChooser* c4; EIChooser* c5; RetraceDiscardChooser* c6; SoulfireTargetChooser* c7;
    BounceChooser* c8; ReplicateChooser* c9; LandEntryChooser* c10; LandRadChooser* c11;
    DragonChooser* c12; SacTutorChooser* c13; ReviveChooser* c14; BounceChooser* c15;
    RummageChooser* c16; LackeyChooser* c17; FreeCastChooser* c18; DemonstrateChooser* c19;
    LightPawsChooser* c20; FirebreatheChooser* c21; StorageHoldChooser* c22; TutorChooser* c23;
    BounceChooser* c24; FirebreatheChooser* c25; TapPrefChooser* c26; LoyaltyTargetChooser* c27;
    AttackModeChooser* c28; BounceChooser* c29; BounceChooser* c30;
    LifegainCountersChooser* c31;
    EtbColorChooser* c32; EtbKeywordsChooser* c33;
    EtbTypeChooser* c37; CreatureTypeChooser* c_ct;
    EtbTypeChooser* c_cn;   // P16 Pithing Needle's card-name chooser
    MadnessChooser* c34;
    XValueChooser* c35;
    GyReturnOneChooser* c36;
    ComboOffApplyPause()
    {
        c0 = g_play_top_chooser;        c1 = g_play_target_chooser;
        c2 = g_play_bounce_chooser;     c3 = g_play_dig_chooser;
        c4 = g_play_discard_chooser;    c5 = g_play_ei_chooser;
        c6 = g_play_retrace_chooser;    c7 = g_play_soulfire_chooser;
        c8 = g_play_sacrifice_chooser;  c9 = g_play_replicate_chooser;
        c10 = g_play_land_entry_chooser; c11 = g_play_land_rad_chooser;
        c12 = g_play_dragon_chooser;    c13 = g_play_sac_tutor_chooser;
        c14 = g_play_revive_chooser;    c15 = g_play_flicker_chooser;
        c16 = g_play_rummage_chooser;   c17 = g_play_lackey_chooser;
        c18 = g_play_free_cast_chooser; c19 = g_play_demonstrate_chooser;
        c20 = g_play_lightpaws_chooser; c21 = g_play_firebreathe_chooser;
        c22 = g_play_storage_hold_chooser; c23 = g_play_tutor_chooser;
        c24 = g_play_attach_host_chooser;  c25 = g_play_jitte_chooser;
        c26 = g_play_tap_pref_chooser;  c27 = g_play_loyalty_chooser;
        c28 = g_play_attack_mode_chooser;
        c29 = g_play_fling_chooser;
        c30 = g_play_treasurify_chooser;
        c31 = g_play_lifegain_counters_chooser;
        c32 = g_play_etb_color_chooser; c33 = g_play_etb_keywords_chooser;
        c37 = g_play_etb_type_chooser; c_ct = g_play_creature_type_chooser;
        c_cn = g_play_card_name_chooser;   // P16
        c34 = g_play_madness_chooser;
        c35 = g_play_x_value_chooser;
        c36 = g_play_gy_return_one_chooser;
        g_play_top_chooser = nullptr;        g_play_target_chooser = nullptr;
        g_play_bounce_chooser = nullptr;     g_play_dig_chooser = nullptr;
        g_play_discard_chooser = nullptr;    g_play_ei_chooser = nullptr;
        g_play_retrace_chooser = nullptr;    g_play_soulfire_chooser = nullptr;
        g_play_sacrifice_chooser = nullptr;  g_play_replicate_chooser = nullptr;
        g_play_land_entry_chooser = nullptr; g_play_land_rad_chooser = nullptr;
        g_play_dragon_chooser = nullptr;     g_play_sac_tutor_chooser = nullptr;
        g_play_revive_chooser = nullptr;     g_play_flicker_chooser = nullptr;
        g_play_rummage_chooser = nullptr;    g_play_lackey_chooser = nullptr;
        g_play_free_cast_chooser = nullptr;  g_play_demonstrate_chooser = nullptr;
        g_play_lightpaws_chooser = nullptr;  g_play_firebreathe_chooser = nullptr;
        g_play_storage_hold_chooser = nullptr; g_play_tutor_chooser = nullptr;
        g_play_attach_host_chooser = nullptr;  g_play_jitte_chooser = nullptr;
        g_play_tap_pref_chooser = nullptr;   g_play_loyalty_chooser = nullptr;
        g_play_attack_mode_chooser = nullptr;
        g_play_fling_chooser = nullptr;
        g_play_treasurify_chooser = nullptr;
        g_play_lifegain_counters_chooser = nullptr;
        g_play_etb_color_chooser = nullptr; g_play_etb_type_chooser = nullptr;
        g_play_card_name_chooser = nullptr;   // P16
        g_play_etb_keywords_chooser = nullptr; g_play_creature_type_chooser = nullptr;
        g_play_madness_chooser = nullptr;
        g_play_x_value_chooser = nullptr;
        g_play_gy_return_one_chooser = nullptr;
    }
    ~ComboOffApplyPause()
    {
        g_play_top_chooser = c0;        g_play_target_chooser = c1;
        g_play_bounce_chooser = c2;     g_play_dig_chooser = c3;
        g_play_discard_chooser = c4;    g_play_ei_chooser = c5;
        g_play_retrace_chooser = c6;    g_play_soulfire_chooser = c7;
        g_play_sacrifice_chooser = c8;  g_play_replicate_chooser = c9;
        g_play_land_entry_chooser = c10; g_play_land_rad_chooser = c11;
        g_play_dragon_chooser = c12;    g_play_sac_tutor_chooser = c13;
        g_play_revive_chooser = c14;    g_play_flicker_chooser = c15;
        g_play_rummage_chooser = c16;   g_play_lackey_chooser = c17;
        g_play_free_cast_chooser = c18; g_play_demonstrate_chooser = c19;
        g_play_lightpaws_chooser = c20; g_play_firebreathe_chooser = c21;
        g_play_storage_hold_chooser = c22; g_play_tutor_chooser = c23;
        g_play_attach_host_chooser = c24;  g_play_jitte_chooser = c25;
        g_play_tap_pref_chooser = c26;  g_play_loyalty_chooser = c27;
        g_play_attack_mode_chooser = c28;
        g_play_fling_chooser = c29;
        g_play_treasurify_chooser = c30;
        g_play_lifegain_counters_chooser = c31;
        g_play_etb_color_chooser = c32; g_play_etb_keywords_chooser = c33;
        g_play_etb_type_chooser = c37; g_play_creature_type_chooser = c_ct;
        g_play_card_name_chooser = c_cn;   // P16
        g_play_madness_chooser = c34;
        g_play_x_value_chooser = c35;
        g_play_gy_return_one_chooser = c36;
    }
    ComboOffApplyPause(const ComboOffApplyPause&)            = delete;
    ComboOffApplyPause& operator=(const ComboOffApplyPause&) = delete;
};

// ---- Human-play suppression inside the engine's clairvoyant rollouts -----------------------
// --claude-play sets MTG_HUMAN_PLAY (and MTG_UNPRUNED) for the whole process, so every place that
// reads those env vars diverges from an autonomous run. That is correct for the REAL turn (the
// human is driving, the search offers extra human-only lines), but WRONG inside the engine's own
// clairvoyant rollouts (mulligan bottoming / keep evaluation): bottoming is an ENGINE decision the
// human never makes, so it must reproduce exactly what the autonomous d5 game would keep. Without
// this the human-play apply-semantics leaked into the bottoming rollout and it kept a different
// hand than the real search -- so the "same game" wasn't the same game.
//
// HumanPlayActive() replaces the scattered `getenv("MTG_HUMAN_PLAY")` statics: it returns the env
// value EXCEPT while a HumanPlaySuppress guard is live (set only at the top of RolloutWinTurn),
// where it returns false so the rollout plays autonomously. Non-human-play runs are byte-identical
// (env is false either way). thread_local so parallel keep-model rollouts don't race.
extern thread_local bool g_human_play_suppressed;
// THE HAND-BACK'S PRUNING SWITCH (--choices-then-auto). The claude-play harness sets MTG_UNPRUNED
// so the human's recorded picks resolve against the viewer's full menu; that static stays true
// for the rest of the process, so the search that took over after the hand-back was UNPRUNED --
// wider than the shipped autonomous search every reference is benched against. Measured
// 2026-09-15 (Session 30): claude_s6_gi5 T4 frame 2 read 4 handed off and 5 as an autonomous
// fixture of the same board, and the shipped-pruning arm of the hand-off read 5. Set true at the
// hand-back (AIEngine::TakeTurn) and read by DecisionUnpruned, so the prefix replays unpruned and
// the search plays shipped. thread_local like the flag above.
extern thread_local bool g_unpruned_suppressed;
// DUEL HUMAN SIDE (docs/design/duel-references.md 5.1, stage 1c): in a duel with a human side (mtg --claude-play
// --duel-opponent), MTG_HUMAN_PLAY is set for the whole process but only the HUMAN side's own thread plays human. Every
// other thread -- the engine opponent's side thread, the forecasts and window scorers on scratch threads -- must play
// exactly as in an engine-vs-engine duel, so it reads human play as off. Set once before the duel and never cleared;
// false in every other run, where HumanPlayThreadOff() is one load of a false global behind the env test.
inline bool g_human_play_one_thread = false;
extern thread_local bool g_human_play_thread;   // true only on the human side's thread
inline bool HumanPlayThreadOff() { return g_human_play_one_thread && !g_human_play_thread; }

// FORCED INLINE (2026-10-17, docs/design/edf-round3-2026-10-17.md): the payer and the mana-source
// rankers call this hundreds of millions of times per generation run and GCC kept it out of line
// (the function-local static's guard), so the CALL was 0.6-0.8% of the EDF generation probe -- for
// a body that is a guard test and a load. Codegen only: same statics, same answer.
#if defined(_MSC_VER)
__forceinline bool HumanPlayActive()
#else
inline __attribute__((always_inline)) bool HumanPlayActive()
#endif
{
    static const bool s_env = EnvSet("MTG_HUMAN_PLAY");
    return s_env && !g_human_play_suppressed && !HumanPlayThreadOff();
}

// HUMAN-PLAY AURA-SWAP TIMING -- NOW A REPLAY-ONLY RULE. From 2026-10-06 to 2026-10-22 a main-phase
// Arcanum Wings swap the human committed that brought a host-tapping Aura (Colossification) onto a
// creature that could attack was MOVED to the combat swap window after attackers were declared
// (TurnSolver::HumanSwapDefersToCombat). USER 2026-10-22: "Essentially, it shouldn't lose any options
// for the user" -- the inferred move took away the main-phase swap onto a would-be attacker. Human play
// now applies a main-phase swap AT ITS QUEUED POSITION, and the combat swap is the human's own choice in
// the combat window (ApplyCombatAuraSwap's prompt after attackers are declared): both reachable.
// The old rule survives ONLY to replay references recorded under it -- they carry the
// `"combat_swap_timing": 1` stamp, and test/viewer_protocol_check.py passes `--legacy-combat-swap-defer`
// for them. Nothing else sets it; human play only either way.
inline bool g_play_legacy_combat_swap_defer = false;
inline bool HumanCombatSwapOn() { return g_play_legacy_combat_swap_defer; }

// HUMAN-PLAY KAROO TAP-IN-RESPONSE (USER 2026-10-08, Bruna seed 18 T3: "The engine is rejecting this
// even though this is a perfectly valid way to play the line. You just need to float the Green.").
// A Karoo's "return a land you control to its owner's hand" is a triggered ability, so the land about
// to be returned can be tapped for mana in response (CR 605.3a) and that mana floats until the phase
// ends (CR 106.4). The model is BUILT (FloatKarooBouncedLand, SpellEffects.h) and the USER decided it
// is the right one on 2026-10-06 ("Yes, this is the correct way to handle it"); for AUTONOMOUS play it
// rides MTG_BOUNCE_UNTAPPED_FIRST (KarooTapInResponseOn, EngineFlags.h; DEFAULT ON since 2026-10-08)
// together with the provider's bounce ORDER. A human may always do it, so in human play the FLOAT is
// on regardless of that lever (the order only sets the prompt's default; the human picks the land). HumanPlayActive() is false inside the engine's clairvoyant
// rollouts and after a --choices-then-auto hand-back, so autonomous play is byte-identical.
// `--legacy-karoo-float` turns it off for REPLAY: a reference recorded before this rule carries no
// `karoo_float` key, and its replayers (test/viewer_protocol_check.py) pass the flag so the recording
// replays exactly as played (the combat-swap pattern above): no float, AND -- since the autonomous
// lever went DEFAULT ON the same day -- the old bounce order as the prompt's default
// (KarooTapInResponseOn reads this gate in human play). MTG_HUMAN_KAROO_FLOAT=0 is its env twin
// (scenario controls); DEFAULT ON.
inline bool g_play_legacy_karoo_float = false;

// Saved references made before fetchlands gained a held battlefield activation used the
// immediate-fetch land drop. Replay only: live games keep the real enter/activate timing.
inline bool g_play_legacy_fetch_immediate = false;
inline bool LegacyFetchImmediateOn() { return g_play_legacy_fetch_immediate; }

// HUMAN-PLAY FETCH: RESOLVE ON PLAY, OR HOLD -- the human's pick (USER 2026-11-14: "Human play doesn't need to
// keep the hold, at least by default", then "maybe the right way to do this is to allow deferring the fetch in
// the choice dialog?" and "I would be okay with it being on all of the time"). In human play a zero-mana
// one-life fetchland's land drop is one plan per legal target PLUS one hold plan (kFetchHoldTarget,
// SpellEffects.h): a target resolves the fetch at the drop, the hold keeps the fetchland on the battlefield
// with its normal activation. No lever. `--legacy-human-fetch-hold` is the REPLAY flag for a reference
// recorded under the earlier forced hold (stamped `fetch_activation` but not `fetch_on_play`;
// test/viewer_protocol_check.py recording_rule_args): it restores that rule -- no on-play drop, no hold
// plan -- so an old recording is never invalidated. Read ONLY under HumanPlayActive() (FetchResolvesOnPlay,
// HumanFetchHoldVariant), so autonomous play never consults it.
inline bool g_play_legacy_human_fetch_hold = false;
inline bool LegacyHumanFetchHoldOn() { return g_play_legacy_human_fetch_hold; }

inline bool HumanKarooFloatRuleOn()   // the rule the run plays under (the recording stamp reads this)
{
    static const bool s_env = EnvOn("MTG_HUMAN_KAROO_FLOAT", true);
    return s_env && !g_play_legacy_karoo_float;
}
inline bool HumanKarooFloatOn()       // ...and whether it applies HERE (human play, not a rollout)
{
    return HumanKarooFloatRuleOn() && HumanPlayActive();
}

// PREVENT DAMAGE PAIN DEFERRAL -- the replay half of its recording stamp (the payment rule itself is
// dmgev::PainDeferEnabled, DamageEvents.h). `--legacy-pain-pay` turns the deferral off for a replay:
// a reference recorded before the rule carries no `pain_defer` key, and its replayer
// (test/viewer_protocol_check.py) passes the flag so an auto-tapped payment replays exactly as it was
// played -- an OLD recording must never be invalidated by a NEW payment rule. Process-global like
// the flag above (a replay is one game in one process).
inline bool g_play_legacy_pain_pay = false;

// GREEN SUN'S ZENITH SELF-SHUFFLE -- the CAST COPY goes into the library on the APPLY path (search
// lookahead AND human play), not the definition's template (m_number 0). Library::ShuffleByKey ranks
// cards by m_number, so the template sat at a different depth than the executor's real copy and every
// later draw differed between the two worlds (claude-play sweep s61005, 2026-10-08). The rule the run
// plays under -- the recording stamp `gsz_copy_id` reads this. `--legacy-gsz-shuffle` restores the
// template for REPLAY: a reference recorded before carries no key, and its replayer
// (test/viewer_protocol_check.py) passes the flag so its draws replay exactly as played.
// MTG_GSZ_SHUFFLE_COPY_ID (heurarm slot GSZ_SHUFFLE_COPY_ID), DEFAULT ON; inert without a
// shuffles_self_into_library_on_resolve card (only Green Sun's Zenith).
inline bool g_play_legacy_gsz_shuffle = false;
inline bool GszShuffleCopyIdOn()
{
    static const bool s_env = EnvOn("MTG_GSZ_SHUFFLE_COPY_ID", true);
    return heurarm::Flag(heurarm::GSZ_SHUFFLE_COPY_ID, s_env) && !g_play_legacy_gsz_shuffle;
}

// RESOLVED-SPELL COPY ID (Cyclone ledger Q53, 2026-10-29) -- GszShuffleCopyIdOn's general case. The APPLY path
// (search lookahead AND human play) files a resolved instant / sorcery into the graveyard -- or a self-exiling one
// into exile -- as its CAST COPY (its m_number), as the executor always did, not the definition's template (m_number
// 0). Every card in a zone then carries its own deck number, which three readers rely on: Library::ShuffleByKey
// (a total order only over DISTINCT numbers), apply_one's re-find of the cast copy by number after its payment, and
// every by-number identity (aura hosts, the m1 snapshot). With the template, an Eldrazi's graveyard shuffle
// (put_into_graveyard_shuffles_graveyard) dealt several number-0 cards back: casting a number-0 Brainstorm erased a
// number-0 Ponder and the shuffled order was not the CRN order. The recording stamp `spell_copy_id` reads this;
// `--legacy-spell-copy` restores the template for REPLAY of a reference recorded before (its replayer,
// test/viewer_protocol_check.py, passes it). MTG_SPELL_COPY_ID (heurarm slot SPELL_COPY_ID), DEFAULT ON.
inline bool g_play_legacy_spell_copy = false;
inline bool SpellCopyIdOn()
{
    static const bool s_env = EnvOn("MTG_SPELL_COPY_ID", true);
    return heurarm::Flag(heurarm::SPELL_COPY_ID, s_env) && !g_play_legacy_spell_copy;
}

// CR 510.4 TWO-STEP COMBAT DAMAGE (2026-10-18, Combat.cpp ResolveCombatDamageTwoStep): with a first or
// double striker attacking, damage is dealt in a first-strike step and then a regular step, so first-step
// lifelink reaches a life watcher (Archangel of Thune, Ajani's Pridemate, Serra Ascendant's 30-life
// threshold) before the regular step. Applied wherever valid; there is no lever. `--legacy-single-damage-
// step` restores the single-step loop for REPLAY only: a reference recorded before the rule carries no
// `combat_damage_steps` key, and its replayer (test/viewer_protocol_check.py) passes the flag so the
// recording replays exactly as played -- an OLD recording must never be invalidated by a NEW rule.
// CritterLifegain/claude_s6_gi5 is the case: two Ocelot Prides' first-step lifelink take life past 30,
// so Serra Ascendant connects as a 6/6 and the recorded line wins T4 under the rule, T5 as recorded.
// Process-global like the flags above (a replay is one game in one process).
inline bool g_play_legacy_single_damage_step = false;
inline bool CombatDamageStepsOn() { return !g_play_legacy_single_damage_step; }

// THE PASSIVE OPPONENT'S LAND ENTRY RULES (ce5866171, 2026-11-21, opponentdeck::PlayLeftmostLandFrom in
// SpellEffects.h): from then on the opponent's land drop follows each land's own entry rules (an MDFC's land
// face, a Karoo's bounce, Lake of the Dead's sacrifice, enters-tapped conditions per head, ETB life gain, the
// legend rule per 2HG head). A reference recorded before carries no `opponent_land_entry` key and was played
// against the old drop (the leftmost FRONT-face land, no entry triggers, tapped only when printed so, the legend
// rule across both 2HG heads), so its replayer (test/viewer_protocol_check.py) passes
// `--legacy-opponent-land-entry` and the opponent develops exactly as it did when the game was played -- an OLD
// recording must never be invalidated by a NEW rule. Creature_Burn/claude_s9_gi8 is the case: its opponent's
// Gruul Turf now returns a land, so the recorded Price of Progress line deals less and no longer wins T4.
// REPLAY ONLY; process-global like the flags above.
inline bool g_play_legacy_opponent_land_entry = false;
inline bool OpponentLandEntryRulesOn() { return !g_play_legacy_opponent_land_entry; }

// THE FREE-TURN RULE AT RECORDING TIME (MTG_FREE_TURNS, core/FreeTurns.h). A game recorded with the rule on
// carries `free_turns: 1` (its opponent was dealt the opening-hand hurdles, and its rounds were credited). A
// reference WITHOUT the key was played with the rule off, so its replayer passes `--legacy-no-free-turns`,
// which turns the rule off for that one process (FreeTurnsOn, EngineFlags.h) whatever the environment says:
// the opponent is dealt the hand the game was played against. REPLAY ONLY; process-global.
inline bool g_play_legacy_no_free_turns = false;

// THE OPPONENT-SPAWN LAND REQUIREMENT AT RECORDING TIME (MTG_OPP_SPAWN_NEEDS_LAND, EngineFlags.h). A game recorded
// while the requirement could act (MTG_OPP_SPAWN_NEEDS_LAND=1, or MTG_FREE_TURNS with the env unset) carries
// `opponent_spawn_land: 1`. A reference without it was played with every scheduled spawn appearing, so its
// replayer passes `--legacy-opponent-spawn-any`, which turns the requirement off for that process. REPLAY ONLY.
inline bool g_play_legacy_opponent_spawn_any = false;

// THE BOUNCELAND OPENING RULE AT RECORDING TIME (MTG_OPP_BOUNCE_OPENING, EngineFlags.h; USER 2026-11-22). A game
// recorded while the rule applied to every game carries `opponent_bounce_opening: 1`: an opponent opening hand
// whose every land needs another land in play had its rightmost such land dealt as a basic. A reference without
// it was dealt the hand unchanged, so its replayer passes `--legacy-opponent-bounce-opening`, which turns the
// every-game rule off for that process (the free-turn hurdles' own third step follows `free_turns`). REPLAY ONLY.
inline bool g_play_legacy_opponent_bounce_opening = false;

// ---- Affordability audit (MEASUREMENT ONLY; MTG_AFFORD_AUDIT) --------------------------------
// Counts plan-cast payment FAILURES: a cast in an enumeration-approved plan that the payment routine
// cannot pay in its plan.actions order, so it is silently dropped (a mis-order / aggregate over-credit
// symptom). Split by path: `rollout` = search scoring (ApplyPlanDirect::apply_one, TurnSolver.cpp);
// `real` = the actually-executed move (AIEngine::CastSpellFromHand). Purely additive counters -- game
// logic and every digest are byte-identical whether or not the audit is on. Dumped to stderr at exit.
// ---- WILD-pays-a-COLOUR-pip audit (MEASUREMENT ONLY; MTG_WILD_PIP_AUDIT) ---------------------
// Counts mana put INTO `ManaPool::wild` that was never colour-flexible -- the actual defect behind
// reports #6 and #7. Deliberately NOT counted at the consumer (SpendFloatingTowardCost step 2):
// spending wild on a colour is legitimate, being what a dual land's tap looks like, and that meter
// reads ~1M per 200 healthy Hinata games. The two producers are checkable, and both must read ZERO
// with the fixes on:
//   ritual_uncolored_float  a ritual floating mana with no declared colour (Irencrag's seven "red")
//   prepay_excess           BatchPrepayMainCasts wild beyond the batch's GENERIC requirement (a Sol
//                           Ring's {C}{C} laundered into "any pip")
// Purely additive -- game logic and every digest are byte-identical whether or not it is on.
bool WildPipAuditOn();
extern std::atomic<long> g_ritual_uncolored_float;   // rituals floating mana with no colour
extern std::atomic<long> g_wild_prepay_excess;       // prepaid wild beyond the batch's generic pips

// ---- DROPPED trailing-ACTIVATION audit (MEASUREMENT ONLY; MTG_ACT_DROP_AUDIT) -----------------
// The activation twin of the affordability audit above. An enumerated plan can carry a trailing
// activation the trailing pass then silently declines to make, and unlike a dropped CAST there is no
// `drops` disclosure and no log line for it (Plan::would_drop is populated only in the cast-ORDERING
// expansion, so an unaffordable ACTIVATION is structurally unlabelled). It is therefore invisible --
// which is how a 2-of land's entire payoff clause went unreachable on SelesnyaLifegain for a whole
// onboarding. FOUR reasons, and only TWO are defects -- splitting them is what makes the number
// honest, because the first cut read 28% on Snow and most of that was legitimate:
//   tapped  (DEFECT) PermAbilitySourceLive failed because a cast payment had already tapped the
//           source for MANA, nullifying the {T} half of its own cost. Source ends TAPPED.
//   unpaid  (DEFECT) the {T} half was paid, then the mana half failed and rolled back -- a pip
//           (usually coloured) the casts spent and the activation still needed. Ends UNTAPPED.
//   gone    the source left the battlefield before the trailing pass (sacrificed to an earlier cost,
//           bounced, blinked). It was never activatable here. NOT a defect.
//   noTap   summoning-sick (CR 302.6) or activation-restricted (Bilbo's life gate). NOT a defect.
// The two defects are enumeration-vs-execution divergences, not mana shortages: in every
// SelesnyaLifegain case the turn was jointly payable and the engine simply could not find the
// allocation. Level 2 adds one line per drop (turn, card, cost, reason). Purely additive -- every
// digest is byte-identical whether or not the audit is on, which is what lets it run over a tier.
//     MTG_ACT_DROP_AUDIT=1 ./build/Release/mtg <deck> ... 2>&1 | grep ACT_DROP
bool ActDropAuditOn();
int  ActDropAuditLevel();
extern std::atomic<long> g_act_drop_tapped;      // DEFECT: source already tapped for mana
extern std::atomic<long> g_act_drop_unpaid;      // DEFECT: {T} paid, mana half failed, rolled back
extern std::atomic<long> g_act_drop_gone;        // source had left the battlefield
extern std::atomic<long> g_act_drop_notap;       // summoning-sick / activation-restricted
extern std::atomic<long> g_act_fired;            // activations that DID resolve (the denominator)
// reason: 0 = gone, 1 = tapped, 2 = noTap (PermAbilityDeadReason's own encoding), 3 = unpaid -- the
// mana-half failure, which that classifier never sees. `cost_mv` / `turn` feed the level-2 line.
void NoteActDrop(int reason, const char* card, int turn, int cost_mv);
// PER-DROP SINK, the twin of g_play_dropped_cast_sink (which captures dropped CASTS). When non-null
// NoteActDrop appends "<card> <reason>" to it, so a caller that applies one plan on a copy of the
// state can report exactly WHICH activations that plan silently loses -- the question the aggregate
// counters above cannot answer. Null everywhere by default; armed only by the decision dump
// (MTG_PLAN_DUMP, src/ai/TurnSolver.cpp). thread_local because games play concurrently.
extern thread_local std::vector<std::string>* g_act_drop_sink;
// COST side of the same audit. Closing the hole is not free: a non-zero reserve mask buys a HELD
// payment attempt, and when that attempt fails the contract re-solves unrestricted -- two DFS solves
// plus two snapshot/restores where there was one. On a deck whose cost IS payment call volume (Snow)
// that doubling is the whole price, so the diagnosis needs the rate, not a guess.
//   pay_calls  payments reaching the reserve-mask rung of TapForCostSharedImpl (the denominator)
//   hold_mask  ActLineHoldMask returned non-zero (the lever actually held something)
//   hold_solo  ...and it was the ONLY contributor to rmask, so the held attempt exists because of it
//   hold_retry a held attempt failed while the lever was holding -> one extra solve
//   solo_retry ...and the lever was rmask's sole contributor: an extra solve it is wholly answerable
//              for. solo_retry / pay_calls is the lever's added-solve rate.
// ---- PLAN-WIDE PAYMENT SHORTFALL audit (MEASUREMENT ONLY; MTG_LINE_PAY_AUDIT, Morph INT-14) ---------------
// A committed main-phase plan is paid PIECEWISE: lead flips first, the casts' joint prepay, then each queued
// activation / cast at its step. A step can come up short because an EARLIER step's payment tapped the source
// it needed, although one joint payment pays the whole line. This audit names those: the executor arms a
// frame per REAL plan apply (g_real_resolution, never a rollout), every payment-short step of that plan
// (a cast whose own cost the board no longer pays at its turn; an activation dropped `tapped` / `unpaid`; a lead
// flip whose cost failed) is recorded, and at the end of the apply the plan's WHOLE bill is priced jointly on
// the plan-start board (AIEngine.cpp LineJointPayOracle). Counters print at exit (LINE_PAY_AUDIT ...); level 2
// adds one line per short plan. Implies MTG_ACT_DROP_AUDIT's hooks. Purely additive.
bool LinePayAuditOn();
int  LinePayAuditLevel();
struct LinePayAuditFrame
{
    bool rollout = false;                   // a rollout engine's apply (MTG_LINE_PAY_AUDIT_ROLLOUT=1), else REAL
    std::vector<std::string> short_steps;   // "<kind> <card>"
    // What a breakpoint continuation (AIEngine resolve_draw_breakpoint) applied inside this plan's apply, one
    // entry per continuation: "<route>:<action>,<action>" (route = carried / resolve). Classification only:
    // the oracle prices the TOP-LEVEL plan's bill, so a short step after a continuation that spent mana on a
    // card the plan never named is a mid-line change of plan, not a payment-order defect.
    std::vector<std::string> cont_acts;
    bool cont_spent = false;                // a continuation applied >= 1 action (the line changed mid-apply)
    // Maze's End F5: permanents THE LINE ITSELF tapped other than for mana -- Guild Summit's searched ETB count
    // (tap N Gates, draw N) and Heap Gate's "tap an untapped Gate" cost (PayActivationOtherTap). Those taps are
    // the line's own searched choices, so (a) the oracle sets them aside as it does a {T} source, and (b) an
    // activation dropped `tapped` whose source was tapped THIS way (class SELFTAP) is the plan's own choice
    // played out in both worlds, never a payment that stole its {T}.
    std::vector<int> nonmana_tap_nums;          // Guild Summit's ETB taps only (the oracle sets these aside)
    std::vector<std::string> nonmana_tap_names; // both kinds (the SELFTAP classification)
};
extern thread_local LinePayAuditFrame* g_line_pay_frame;
void NoteLinePayShort(const char* kind, const char* card);
// See LinePayAuditFrame::nonmana_tap_nums. Inert (one pointer test) unless a REAL audited apply is live.
// `cost` = an activation's "tap an untapped Gate" cost (the oracle prices that per activation, so its pick is not
// set aside again); otherwise an effect's tap (Guild Summit's ETB).
inline void NoteLinePayNonManaTap(int number, const std::string& name, bool cost = false)
{
    if (g_line_pay_frame == nullptr || (!g_line_pay_frame->rollout && !g_real_resolution)) { return; }
    if (!cost) { g_line_pay_frame->nonmana_tap_nums.push_back(number); }
    g_line_pay_frame->nonmana_tap_names.push_back(name);
}
bool LinePayAuditRolloutOn();
// [0] = REAL plan applies, [1] = rollout applies. Indices: plans audited, plans paying >= 2 steps, plans with
// >= 1 payment-short step, short steps, short plans jointly payable (THE DEFECT), not jointly payable
// (rules-correct), not priceable by the oracle, and short plans whose line a breakpoint continuation changed
// mid-apply (LPA_CONT: the continuation's own spend is a re-plan, not a payment-order defect; these are NOT
// priced and NOT in YES/NO/UNKNOWN). The oracle bills a {T}-less sink's K repeats K times (as the apply pays them).
// LPA_REC (Maze's End F3, V1 fd-diverge s121065 gi64): REAL plans whose RECORDED breakpoint continuation
// (Plan::breakpoint_actions, replayed verbatim by AIEngine replay_recorded) lost a step to payment -- an activation
// dropped `tapped` / `unpaid`, or a cast short. The rollout PAID every recorded step when it scored the line, so each
// is a rollout-vs-executor payment divergence by construction (a DEFECT, no oracle needed). The top-level classes
// above deliberately ignore those steps ("a breakpoint continuation's own drops are its own plan's"), which is how
// the fd-diverge's Maze's End activation stayed invisible.
// LPA_CANON_HOLD (Maze's End F4, verify_deck mismatch s7009 gi8): unbranched-canon cast sections (Plan::cont_canon)
// whose FULL list would have held a {T} source for a board activation the canon never applies
// (TurnSolver::PlanReserveSources). No step is short in either world, so every class above reads zero on such a
// game: the divergence surfaces only LATER (an end-step activation found its {T} source tapped in one world and
// free in the other). Counted with the hold already DROPPED (the fix); under MTG_CANON_CONT_TRAITS=0 the same count
// is the live hazard. World = g_real_resolution (REAL) / anything else (ROLLOUT, printed only with
// MTG_LINE_PAY_AUDIT_ROLLOUT=1). Level 2 prints LINE_PAY_CANON_HOLD per section.
// LPA_SELFTAP (Maze's End F5): short plans whose every short step is an activation dropped `tapped` whose source the
// LINE ITSELF tapped other than for mana (Guild Summit's searched ETB count, Heap Gate's other-Gate cost --
// LinePayAuditFrame::nonmana_tap_names): the plan's own searched choice, played identically in both worlds. Not
// priced, and not in YES/NO/UNKNOWN.
enum { LPA_PLANS, LPA_PAYING, LPA_SHORT_PLANS, LPA_SHORT_STEPS, LPA_YES, LPA_NO, LPA_UNKNOWN, LPA_CONT, LPA_REC,
       LPA_CANON_HOLD, LPA_SELFTAP, LPA_REC_NO, LPA_N };
// LPA_REC_NO (Maze's End F5): LPA_REC's rules-correct half -- the recorded steps were NOT jointly payable on the board
// at the replay's entry (LineJointPayOracle), so the rollout dropped the same step: not a divergence. LPA_REC now
// counts only the jointly payable ones.
extern std::atomic<long> g_lpa[2][LPA_N];
extern std::atomic<long> g_act_pay_calls;
extern std::atomic<long> g_act_hold_mask;
extern std::atomic<long> g_act_hold_solo;
extern std::atomic<long> g_act_hold_retry;
extern std::atomic<long> g_act_solo_retry;

bool AffordAuditOn();
extern std::atomic<long> g_afford_rollout_fails;
extern std::atomic<long> g_afford_rollout_attempts;
extern std::atomic<long> g_afford_real_fails;
extern std::atomic<long> g_afford_real_attempts;

// STRANDED-ACCELERANT DETECTOR (part of the same audit). A dropped cast is normally BENIGN --
// enumeration is deliberately optimistic (see SameTurnReducerGenericCredit: over-crediting is safe
// *because the search discards unpayable lines*), so a suite run drops thousands. What is NOT benign
// is dropping a same-turn MANA ACCELERANT: the plan committed to a ritual/rock precisely to fund a
// later spell, so losing it strands the payoff, and unlike a normal drop the search cannot filter it
// at depth 0. That is exactly the Dragonstorm defect (Seething Song attempted before the cheap
// rituals). This records each dropped cast by name and flags the accelerant ones, so ANY deck can be
// checked for a live instance with one env var instead of re-deriving the diagnosis:
//     MTG_AFFORD_AUDIT=1 ./build/Release/mtg <deck> ... 2>&1 | grep STRANDED
// A nonzero STRANDED count is a red flag to investigate (a cast order that funds itself would have
// paid it); zero means this defect class is not live for the deck. Recorded only when the audit is
// on, so game logic and every digest stay byte-identical.
// `colour_short` splits WHY it could not be paid, which decides whether a cast ORDER can fix it:
//   COLOUR shortfall  -- enough total mana was available, the wrong colours. Ordering cannot help;
//                        this is the flat `wild`-pool enumeration approximation (a "have red" gate
//                        passes a {R}{R}{R} cost off one red source). See exact-mana-enumeration.md.
//   TOTAL shortfall   -- not enough mana at all at this point in the turn. THIS is the class a cast
//                        order can strand or save (the Dragonstorm defect).
int  AffordAuditLevel();   // 0 = off, 1 = counters only, 2 = one line per drop

// ---- LEGACY-KAROO FORENSICS (MTG_LEGACY_KAROO) ------------------------------------------------
// A Karoo ("{T}: Add {W}{U}") adds one of EACH colour. TapForCostBacktrackWorker used to branch over
// each colour and add the source's whole per-tap yield of THAT colour, so a lone Azorius Chancery
// "paid" {U}{U}. MTG_LEGACY_KAROO=1 restores that behaviour so a game can be replayed on the old
// rules, and NoteIllegalBundleTap records every accepted payment that actually CONTAINED such a tap.
// That is what turns "this game got slower" into "this game's old line was illegal" -- per game,
// rather than by deck-level inference. Never fires in the fixed build.
bool LegacyKarooPay();
void NoteIllegalBundleTap(const std::string& source, int chosen_color, int amount);
extern std::atomic<long> g_illegal_bundle_taps;
void NoteDroppedCast(const std::string& name, bool is_accelerant, bool colour_short);

// STRANDED-EQUIP extension of the same detector (2026-08-20). The note above names ONE drop as
// "not benign" -- a same-turn accelerant, whose loss strands the payoff it was cast to fund. A
// dropped CREATURE cast is the same kind of exception whenever a later Equip in the SAME plan was
// co-selected against it as its host: the equip still runs, TapForCost still PAYS, and ApplyEquip
// then finds no host and returns, so the cost buys nothing and the game log claims an attach the
// board does not show. Measured on KittyEquipment: 2 of 1,270 equips, 2 games in 600 -- invisible
// to the accelerant counter, which correctly reports 0 for that deck.
//
// Recorded the same way and for the same reason as the accelerant flag: so ANY deck can be checked
// with one env var instead of sweeping 600 game logs for `equip -> #<number>`.
//     MTG_AFFORD_AUDIT=1 ./build/Release/mtg <deck> ... 2>&1 | grep STRANDED
// Card NUMBERS (not names) because that is what an Equip action carries in sac_victim_id, and a
// deck holds several copies of a card. Reset per plan application; all three are no-ops unless the
// audit is on, so game logic and every digest are byte-identical either way.
void ResetDroppedCastNumbers();
void NoteDroppedCastNumber(int card_number);
bool WasCastDroppedThisPlan(int card_number);
void NoteStrandedEquip(const std::string& equipment, const std::string& host);

// RAII: suppress human-play (and, in a claude-play session, unpruned) semantics for the current
// scope. Placed at the top of RolloutWinTurn so the engine's clairvoyant playouts match the
// autonomous game. Restores on exit so nested scopes compose.
struct HumanPlaySuppress
{
    bool saved;
    HumanPlaySuppress() : saved(g_human_play_suppressed) { g_human_play_suppressed = true; }
    ~HumanPlaySuppress() { g_human_play_suppressed = saved; }
    HumanPlaySuppress(const HumanPlaySuppress&)            = delete;
    HumanPlaySuppress& operator=(const HumanPlaySuppress&) = delete;
};

// RAII: enumerate as the SHIPPED EXECUTOR would -- human-play widenings off AND the unprune gates
// closed. Both are needed and neither is sufficient: `open_all` (TurnSolver's equip host width) is
// `HumanPlayActive() || DecisionUnpruned(EquipHost)`, so suppressing only human play leaves the
// menu wide in a claude-play session, which always sets MTG_UNPRUNED.
//
// USER, 2026-10-02, on the viewer's plan-space valve rank-dropping whole actions off a wide
// KittyEquipment v2 board: *"Is there a way with the viewer to just let it go into executor-only
// mode or perhaps just do this when we go over the limit? We shouldn't be counting on the unpruned
// search to fit."* That is the right shape. An unpruned enumeration is unbounded in the board's
// width, so on a wide board SOMETHING has to give -- and a rank-ordered prefix of a 1e15-position
// space is an arbitrary slice that silently deletes whole kinds of play, whereas the executor's own
// menu is a COHERENT one the engine is designed to fit (it carries the auto-equip collapse, the
// host-width caps and MTG_PLAN_SPACE_CAP, none of which human play arms).
//
// Restores on exit so nested scopes compose, exactly like HumanPlaySuppress.
struct ExecutorMenuScope
{
    bool saved_human;
    bool saved_unpruned;
    ExecutorMenuScope()
        : saved_human(g_human_play_suppressed), saved_unpruned(g_unpruned_suppressed)
    { g_human_play_suppressed = true; g_unpruned_suppressed = true; }
    ~ExecutorMenuScope()
    { g_human_play_suppressed = saved_human; g_unpruned_suppressed = saved_unpruned; }
    ExecutorMenuScope(const ExecutorMenuScope&)            = delete;
    ExecutorMenuScope& operator=(const ExecutorMenuScope&) = delete;
};

// ---- COMBO OFF finish scope (human play only) -------------------------------------------------
// Live only while the COMBO OFF plan is being VERIFIED or APPLIED. Inside it, the two "the engine
// must not cast out of a human's hand" gates stand down, because pressing COMBO OFF is precisely the
// human saying "spend what you must and win this turn" (USER 2026-09-07: "You either win or let the
// user do each required action").
//
// WHY IT IS NEEDED AT ALL. The finish route is human-play-gated in BOTH the verify and the apply, so
// on a sink-less board the projection cannot see the in-hand Living Wish -> Essence Depleter line the
// blink COUNT was sized on. `plausible` is therefore false, the trial apply is skipped, and the plan
// survives only as a BANK -- which then wore a "wins this turn" label and ran nine blinks for nothing
// (EDF seed 10 T4, user-reported 2026-09-09). Opening the gate on BOTH sides restores the gate's own
// stated discipline: the verify must simulate exactly what the apply will do, or the promise is a lie.
// Installing it on only one side is worse than not installing it at all.
//
// SCOPE IS THE WHOLE POINT. It never widens ordinary human play: it is entered only from code already
// inside `HumanPlayActive() && s_combo_off`, or on a plan carrying combo_off_verified, which only that
// same block sets. A plain cast or a hand-driven activation never enters it, so the engine still does
// not reach into the player's hand uninvited. And because every gate it relaxes reads
// `HumanPlayActive() && !ComboOffFinishActive()`, and HumanPlayActive() is already false in every
// autonomous run and every rollout, the added conjunct cannot change a search decision: budgeted play,
// GT and rollouts stay byte-identical. thread_local for the same reason HumanPlaySuppress is.
extern thread_local bool g_combo_off_finish;

inline bool ComboOffFinishActive() { return g_combo_off_finish; }

struct ComboOffFinishScope
{
    bool saved;
    ComboOffFinishScope() : saved(g_combo_off_finish) { g_combo_off_finish = true; }
    ~ComboOffFinishScope() { g_combo_off_finish = saved; }
    ComboOffFinishScope(const ComboOffFinishScope&)            = delete;
    ComboOffFinishScope& operator=(const ComboOffFinishScope&) = delete;
};

// ---- THE EXACT EXECUTOR (MTG_EDF_EXACT_EXECUTOR) ----------------------------------------------
// ONE lever. It makes the AUTONOMOUS go-off apply run the same machinery the COMBO OFF button's
// apply runs, so "the rule says this board wins" and "the executor can walk it" stop being two
// different questions.
//
// WHY IT EXISTS -- the measurement, not a hunch. Session 25 wired the search to `ComboOffPossible`
// and then counted how often the rule's promise survived the search's own trial apply, on 100
// autonomous games:
//
//     committed ROOT : rule accepts   131, trial verifies    18  -> 86.3% false positive
//     LOOKAHEAD  ply : rule accepts 17337, trial verifies   252  -> 98.6% false positive
//
// against the SAME rule table scoring a perfect oracle in the viewer (FALSE FIRE 0 on 1074 + 939
// states). Same function, same arithmetic, opposite verdict -- so the gap is not the rule. It is
// that five of Session 20's executor repairs, plus Session 24's two mid-loop casts and the exact
// iteration ceiling, are `ComboOffFinishActive()`-gated, and that flag is FALSE in every autonomous
// run and every rollout. `MTG_EDF_CO_SCOPE_PROBE` re-ran each refuted trial inside the scope and
// measured the size of the executor's share directly: 15 of 113 at root, 2442 of 17085 in
// lookahead -- roughly one in seven of the rule's "false" fires is not a rule error at all.
//
// SCOPE. `ComboOffFinishActive()` stays exactly what it was; this widens the predicate the in-loop
// repairs read, and only OUTSIDE human play. Ordinary human turns keep the "the engine must not
// spend out of a human's hand uninvited" discipline (`HumanPlayActive() && !...` reads identically
// under this predicate), and the button's own apply is unchanged because the scope is already true
// there -- so the viewer path is byte-identical by construction.
//
// INERT FOR EVERY OTHER DECK, also by construction: every gate it opens sits inside `ApplyBlinkLoop`
// or `RecogniseFlickerLoop`, which need `blink_cost` / `etb_untap_lands` / `is_land_aura`, and no
// decklist in `test/regression_cases.sh` carries any of the three.
// Carries a heurarm slot so ONE pooled `mtg --batch` can run the executor-off and executor-on arms
// together -- the alternative is a per-arm batch, which is the barrier the repo's pooling rule
// forbids.
inline bool EdfExactExecutorOn()
{
    static const bool env_on = EnvOn("MTG_EDF_EXACT_EXECUTOR", true);   // DEFAULT ON; =0 disables
    return heurarm::Flag(heurarm::EDF_EXACT_EXECUTOR, env_on);
}

// TWO PREDICATES, AND THEY ARE NOT THE SAME ONE. Conflating them is not a style slip -- it silently
// WITHDRAWS every widening the button already had, and it cost nine viewer fixtures before the
// gate caught it (10, 14, 24, 26, 27, 29, 30, 31, 32).
//
//  * the APPLY half was gated on `ComboOffFinishActive()`, a scope entered only while the button's
//    plan is being verified or applied;
//  * the SIZING half -- the iteration ceiling, the outlet-swap sizing, the dig-for-a-colour walk --
//    was gated on `HumanPlayActive()`, deliberately, because it runs during ENUMERATION, which is
//    OUTSIDE that scope. `PipFreeOutletFromHandLive` says so in its own comment: *"HUMAN PLAY, not
//    ComboOffFinishActive(), and the difference is load-bearing."*
//
// So the lever widens each of them in its own shape, and in AUTONOMOUS play the two collapse to the
// same answer (both are just `EdfExactExecutorOn()` there), which is why the measured arms are
// unaffected by the distinction and human play is entirely what it protects.

// THE APPLY: the button's apply, OR -- under the lever -- autonomous play and every rollout.
// Human play outside the button is deliberately excluded, so the "do not spend out of a human's
// hand uninvited" gates (`HumanPlayActive() && !...`) read exactly as they did.
inline bool ComboOffExactApplyActive()
{
    return g_combo_off_finish || (EdfExactExecutorOn() && !HumanPlayActive());
}

// THE SIZING: every human frame (as before, scope or no scope), OR -- under the lever -- the
// autonomous arm. Same shape as `GoffExactHere()`, which is the sizing lever this one joins.
inline bool ComboOffExactSizingActive()
{
    return HumanPlayActive() || EdfExactExecutorOn();
}
