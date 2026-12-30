#pragma once
#include "GameState.h"
#include "GameLogger.h"
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

class AIEngine;
struct Action;
struct UpkeepLandSearchChoice
{
    int search_pin = -1;
    int entry_pin = -1;
    int shock_choice = -1;
    bool operator==(const UpkeepLandSearchChoice&) const = default;
};

// MTG_BOTTOM_TRIAL_TRACE (diagnostic only, default off => no behaviour): AIEngine::BottomCards sets
// this to the trial's id right before a bottom trial's playout; PlayOutFrom takes it (resetting it
// to 0, so a rollout NESTED in the trial is not traced) and prints the trial's per-turn work units.
inline thread_local long long t_bottom_trial_trace = 0;
// Set while a mulligan BOTTOM TRIAL plays out (AIEngine), read by diagnostics only (MTG_FLICKER_EXEC_LOG).
inline thread_local bool t_in_bottom_trial = false;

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

    void SetLogger(GameLogger* logger);

    // Index 0 holds the tutor. Later entries are payable (hand card number, library target)
    // choices at the current upkeep, ordered by the deck provider.
    static std::vector<std::pair<int, std::string>> UpkeepTutorOptions(const GameState& state);
    // One shared paid-cast and stack-resolution path for the real game and search rollout.
    bool CastUpkeepTutor(GameState& state, int hand_number, const std::string& target);
    // Response host: resolve only entries above the pending upkeep object and
    // return priority without crossing the upkeep mana boundary.
    bool CastUpkeepTutorResponse(GameState& state, int hand_number, const std::string& target);
    // The owned response machinery is also the pre-cast main-phase preparation
    // host. Historical Upkeep* API names are retained for existing callers.
    // Only explicitly opened declaration and native cleanup segments join it;
    // other combat/end-step priority windows remain outside this host.
    static bool OwnedResponseWindow(const GameState& state)
    {
        return (state.phase == Phase::Beginning && state.step == Step::Upkeep)
            || state.phase == Phase::PreCombatMain || state.phase == Phase::PostCombatMain
            || (state.triad_rules_observable && state.phase == Phase::Ending && state.step == Step::Cleanup)
            || (state.HasOwnedStackRules() && state.phase == Phase::Combat && state.step == Step::DeclareAttackers
                && !state.declared_attack_priority_numbers.empty());
    }
    static std::vector<Action> UpkeepSpellOptions(const GameState& state);
    bool CastUpkeepSpellResponse(GameState& state, const Action& action);
    // Full priority hosts announce without resolving, so another action may be
    // taken above this spell before the next explicit pass.
    bool AnnounceUpkeepSpell(GameState& state, const Action& action);
    bool AnnounceUpkeepMiracle(GameState& state, int card_number);
    static int UpkeepMiracleCard(const GameState& state);
    static bool CanAnnounceUpkeepMiracle(const GameState& state, int card_number);
    // Passive opponents pass too; resolve exactly one stack object, leaving new
    // triggers and all lower objects pending for the next explicit response.
    bool PassUpkeepPriority(GameState& state);
    static std::vector<Action> UpkeepActivationOptions(const GameState& state);
    static std::vector<int> UpkeepFirebreathOptions(const GameState& state);
    bool ActivateUpkeepFirebreath(GameState& state, int source_number);
    bool ActivateUpkeepResponse(GameState& state, const Action& action);
    // Selection is made on the actual resolution state, after intervening responses.
    static std::vector<std::pair<int, std::vector<std::string>>> UpkeepLandSearchOptions(const GameState& state);
    static std::vector<UpkeepLandSearchChoice> UpkeepLandSearchChoices(const GameState& state);
    // Non-targeted top tutors choose cards/order only as this object resolves.
    static std::vector<std::string> UpkeepTutorResolutionOptions(const GameState& state);
    bool ResolveUpkeepTutor(GameState& state, int source_number, const std::string& pin);
    bool ResolveUpkeepLandSearch(GameState& state, int search_pin, int entry_pin = -1,
                                int shock_choice = -1);
    // Consume this exact outstanding miracle offer; acceptance resolves only
    // objects above the saved upkeep stack, while decline leaves it untouched.
    bool ChooseUpkeepMiracle(GameState& state, int card_number, bool cast);
    bool CastMiracleFromHand(GameState& state, int hand_number);
    // Focused lockstep hook: run the real phase primitives through the next
    // first-main trigger, stopping before the AI chooses a spell to cast.
    bool AdvanceToFirstMainForTest(GameState& state);
    // The beginning of the end step alone (EndStepBody): the fixed resolver, or the human one when a person plays.
    void EndStepForTest(GameState& state) { EndStepBody(state); }

    // The same current-engine SBA checkpoint used after resolution, without
    // resolving any stack object. Native casting uses it before priority returns.
    void CheckPriorityStateBasedActions(GameState& state);

    friend struct MtgTestSeam;   // tests reach ResolveStack / EndStep (test/unit/mtg_test_seam.h)
private:
    AIEngine&    m_ai;
    GameLogger*  m_logger = nullptr;
    int          m_stop_after_turn = 0;   // SetStopAfterTurn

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
    void CombatPhase(GameState& state, bool additional = false, bool after_second_main = false);
    // Moraug: run the additional combats the just-finished main phase queued (GameState::pending_extra_combats).
    // Returns true if one of them won the game.
    bool RunQueuedExtraCombats(GameState& state, bool after_second_main = false);
    void EndStep(GameState& state);
    void EndStepBody(GameState& state);   // EndStep = this, plus the saved log's log-only END phase (Flicker 12c)
    void CleanupStep(GameState& state);

    void ResolveStack(GameState& state, std::size_t floor = 0, bool single_object = false, bool priority_window = false);
    void CheckStateBasedActions(GameState& state);

    bool CheckWinCondition(const GameState& state) const;
};
