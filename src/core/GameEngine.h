#pragma once
#include "GameState.h"
#include "GameLogger.h"
#include <string>
#include <utility>
#include <vector>

class AIEngine;
namespace upkeepwin { struct Option; struct Cursor; }   // P21 (ai/UpkeepWindow.h)
struct DothUpkeepCursor;                                 // P21: the Haze step tail (core/SpellEffects.h)

// MTG_BOTTOM_TRIAL_TRACE (diagnostic only, default off => no behaviour): AIEngine::BottomCards sets
// this to the trial's id right before a bottom trial's playout; PlayOutFrom takes it (resetting it
// to 0, so a rollout NESTED in the trial is not traced) and prints the trial's per-turn work units.
inline thread_local long long t_bottom_trial_trace = 0;

class GameEngine
{
public:
    explicit GameEngine(AIEngine& ai);

    // A game the per-game work meter VOIDED (see ai/GameWorkMeter.h). Distinct from -1, which is a
    // real result meaning "no win within max_turns": an abandoned game has NO result and must be
    // excluded from every average rather than folded in as a loss. Callers that never arm the meter
    // can never see it.
    static constexpr int kAbandoned = -2;

    // Returns the turn number the active player won;
    // -1 if max turns exceeded or player lost on draw;
    // kAbandoned if the per-game work ceiling was hit (only possible when armed).
    int RunGame(GameState& state, int max_turns = 20);

    // Plays turns from the current state to a win or max_turns WITHOUT running a
    // mulligan first. Used both by RunGame (after mulligan) and by lookahead
    // bottoming, which rolls out candidate hands and must not re-enter mulligan.
    int PlayOut(GameState& state, int max_turns = 20);

    // Where in the CURRENT turn a resumed playout picks up. PlayOut always begins a FRESH turn
    // (RunTurn opens with ++turn_number), which is right for a state captured between turns and
    // WRONG for one captured mid-turn: the rest of that turn is silently skipped. Any decision
    // taken part-way through a turn (the upkeep Vial charge, a cleanup discard) that wants to be
    // evaluated by playing the game out must resume at its own step instead, or it scores a state
    // the real game can never reach. See PlayOutFrom / searched-cleanup-discard.md, where exactly
    // that skip made an untrimmed 18-card hand into ~20 points of phantom Land's Edge damage.
    // UpkeepTail is the resume point for the Aether Vial charge: the charge decision is taken
    // part-way through UpkeepStep, so a trial resuming at Draw would silently skip the REST of the
    // upkeep (the upkeep token creation -- slivers' Thrumming Hivepool -- and the closing
    // ResolveStack). Same failure the Cleanup entry exists to prevent, one step earlier.
    enum class ResumeAt { NewTurn = 0, UpkeepTail, Draw, Main1, Combat, Main2, End, Cleanup };

    // PlayOut, but finishing the CURRENT turn from `from` first. `from == NewTurn` is exactly
    // PlayOut. The resumed turn runs the same steps in the same order the real turn would.
    int PlayOutFrom(GameState& state, int max_turns, ResumeAt from);

    // Stop the fresh-turn loop of PlayOutFrom once `turn` has been PLAYED without a win (0 = off),
    // returning -1 as for an unwon game. A loop check only: the AI's max_turns (and so every search
    // inside the game) is untouched, so play up to the stop is exactly the uncapped game's. Used by
    // the bottoming pass (MTG_BOTTOM_TURN_CUT), whose losing candidates need no result past it.
    void SetStopAfterTurn(int turn) { m_stop_after_turn = turn; }
    // DUEL (WP10a): the after-cast window's scorer resolves the probe's stack (the spell it interrupted and the entries
    // below it) before playing out the rest of the turn, as the real ResolveStack would have.
    void ResolveStackForDuelWindow(GameState& state) { ResolveStack(state); }

    void SetLogger(GameLogger* logger);

    // DUEL (docs/design/duel-s1-plan.md): the duel driver plays a game one TURN at a time, because the other side's
    // turn and the channel run between two of ours. BeginDuelGame = RunGame's prologue (mulligan, opening-hand log,
    // the AI's horizon); RunDuelTurn = one RunTurn (our turn plus the passive opponent's notional, inert in a duel).
    // Neither is reached by a goldfish or control game.
    void BeginDuelGame(GameState& state, int max_turns);
    void RunDuelTurn(GameState& state);
    // WP9 (docs/design/duel-audit-round2.md G5, R2-11): on a duel side's REAL engine the passive opponent's notional
    // turn is split. Its upkeep half (their draw-cap boundary, Mogis / Ephara / Asylum Visitor upkeeps, their notional
    // draw and land: inert or deck-gated in a duel) still runs straight after our cleanup, as their turn begins. Its
    // END-STEP half (Maze's End's off-main win, the Parallax Wave + Opalescence sweep, Sire, the end-step sacrifices,
    // the morph / Soulstoke window, day / night) is DEFERRED: the driver runs it with RunDeferredOpponentEndStep at the
    // end of the other side's REAL turn, after that turn has been projected into our state, so it meets what the
    // opponent did (a creature cast in its main is swept at its end step; a Soulstoke put lands after its combat).
    // `wave_sweep` = the driver's searched sweep / hold choice for that end step. Set only by the duel driver on a
    // side's own engine (never a scorer's or forecast's copy); goldfish and control never set it, so they keep the
    // whole notional turn at its old place.
    void SetDuelRealSide(bool on) { m_duel_real_side = on; }
    int  TakeDeferredOpponentEndSteps() { const int n = m_deferred_opp_end_steps; m_deferred_opp_end_steps = 0; return n; }
    void RunDeferredOpponentEndStep(GameState& state, bool wave_sweep);

    // Index 0 holds the tutor. Later entries are payable (hand card number, library target)
    // choices at the current upkeep, ordered by the deck provider.
    static std::vector<std::pair<int, std::string>> UpkeepTutorOptions(const GameState& state);
    // One shared paid-cast and stack-resolution path for the real game and search rollout.
    // `clear_pool` (E34, P21): false while Braid of Fire's upkeep mana floats -- the step's pool then empties at the
    // step's end, after the whole window, not after this cast. True (the old behaviour) for every other caller.
    bool CastUpkeepTutor(GameState& state, int hand_number, const std::string& target, bool clear_pool = true);
    // P21: the own-upkeep instant window (ai/UpkeepWindow.h). ONE body for both worlds: the real engine's UpkeepTail and
    // the rollout's upkeep (a fresh engine) each run one upkeep STEP's window through it, so they stay in lockstep.
    // Apply one menu entry (Hold does nothing and returns false).
    bool CastUpkeepWindowOption(GameState& state, const upkeepwin::Option& option, bool defer_float_clear = false);
    static void RunUpkeepWindowStep(GameState& state, upkeepwin::Cursor& cursor);   // casts through cursor.engine()
    // ...and the same window in a Paradox Haze additional upkeep step (SpellEffects.h P17StepTail; ctx = the upkeep's
    // upkeepwin::Cursor). Both worlds pass it to PerformP17AdditionalUpkeepSteps. A non-widened step has no window.
    static bool UpkeepWindowStepTail(GameState& state, void* ctx, int floated, int steps_left,
                                     const DothUpkeepCursor& p17);
    bool CastMiracleFromHand(GameState& state, int hand_number);
    // Focused lockstep hook: run the real phase primitives through the next
    // first-main trigger, stopping before the AI chooses a spell to cast.
    bool AdvanceToFirstMainForTest(GameState& state);

    friend struct MtgTestSeam;   // tests reach ResolveStack / EndStep (test/unit/mtg_test_seam.h)
private:
    AIEngine&    m_ai;
    GameLogger*  m_logger = nullptr;
    int          m_stop_after_turn = 0;   // SetStopAfterTurn
    bool         m_duel_real_side = false;      // SetDuelRealSide (WP9)
    int          m_deferred_opp_end_steps = 0;  // end-step halves owed to the duel driver (WP9)
    // MTG_DUEL_GAINED_EXTRA_ROUND (ai/EngineFlags.h): the state whose just-ended opponent turn (a duel lookahead rollout)
    // gained it an extra turn, so its next RunTurnFrom(NewTurn) is an ordinary new round with the extra turn after it
    // (GameState::AdvanceTurnCounter regular_first; solver twin SimulateEndAndStartNextTurn). Consumed (cleared) there.
    const GameState* m_regular_first_state = nullptr;

    void RunTurn(GameState& state);
    void RunTurnFrom(GameState& state, ResumeAt from);
    void UntapStep(GameState& state);
    void UpkeepStep(GameState& state);
    // The part of the upkeep AFTER the Aether Vial charge loop (storage hold, upkeep tokens,
    // ResolveStack). Split out so a trial launched from inside the charge decision can finish the
    // step it interrupted -- see ResumeAt::UpkeepTail.
    void UpkeepTail(GameState& state);
    void DrawStep(GameState& state);
    void MainPhase(GameState& state, bool is_pre_combat);
    void BeginMainPhase(GameState& state, bool is_pre_combat);
    // `additional`: an ADDITIONAL combat phase (Moraug, Fury of Akoum) -- untaps our creatures at its beginning.
    void CombatPhase(GameState& state, bool additional = false);
    // Moraug: run the additional combats the just-finished main phase queued (GameState::pending_extra_combats).
    // Returns true if one of them won the game.
    bool RunQueuedExtraCombats(GameState& state);
    void EndStep(GameState& state);
    void CleanupStep(GameState& state);

    void ResolveStack(GameState& state);
    void CheckStateBasedActions(GameState& state);

    bool CheckWinCondition(const GameState& state) const;
};
