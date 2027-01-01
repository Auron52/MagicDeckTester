#pragma once
#include "../core/EnvFlags.h"
#include "../core/GameState.h"
#include "../core/GameLogger.h"
#include "../core/GameEngine.h"   // GameEngine::ResumeAt (rollout resume point); fwd-declares AIEngine
#include "../core/ManaPool.h"
#include "../cards/CardDatabase.h"
#include "MulliganProfile.h"
#include "TurnSolver.h"
#include "TranspositionTable.h"
#include "SearchBudget.h"
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <vector>

// The executor's staged-card bookkeeping (definitions + rationale in AIEngine.cpp). An unplayed staged
// card lives in Player::staged_cards between decision passes; every pass that may cast it merges it
// into hand at its head (appended, flagged m_is_staged) and returns the unplayed ones at its tail.
// Shared by TakeTurn and the m2 stranded-kill scan (lockstep #11); the rollout's twin of the merge
// layout is TurnSolver::LayStagedCardsLast (lockstep #5).
void MergeStagedIntoHand(GameState& state);
void ReturnStagedFromHand(GameState& state);

// MTG_LINE_PAY_AUDIT's joint-payment oracle (AIEngine.cpp LineJointPayOracle), for unit tests only: 1 = the whole
// bill of `acts` is jointly payable on `s0` (their {T} sources, `set_aside`, and each other-tap activation's Gate set
// aside), 0 = not, -1 = a cost the sum cannot carry.
int LineJointPayOracleForTest(const GameState& s0, const std::vector<Action>& acts, const std::vector<int>* set_aside);

class AIEngine
{
public:
    // lookahead_depth: 0 = single-turn heuristic (fast, for the runner);
    //                  N = N-turn lookahead via game simulation (for the analyzer).
    // budget_ms:       per-decision deterministic search budget in "virtual ms"
    //                  (maps to rollout work units via SearchBudget; see that
    //                  header). 0 = unlimited. Replaces the old wall-clock timeout
    //                  so results are reproducible and machine-independent.
    // A HELPER engine: built inside a game that is already running, to announce one cast or play out one response
    // window. It must not touch the run's searched-play switch (g_searched_play, "this run plays searched"): the
    // ordinary constructor sets it from its own depth, so a depth-0 helper turned it off for the rest of a searched
    // game and a depth-1 helper turned it on for the rest of a depth-0 game -- and for every later game of the same
    // batch job, whose engine is built once. Cantrips d0 s2002 gi 34 won on T6 fresh and on T7 after gi 33.
    struct Helper { int depth = 0; };
    explicit AIEngine(Helper h) : m_profile(MulliganProfile::DefaultProfile()), m_lookahead_depth(h.depth) {}
    explicit AIEngine(MulliganProfile profile = MulliganProfile::DefaultProfile(),
                      int lookahead_depth = 0,
                      int budget_ms = 0);

    // London mulligan: draw 7, keep or mulligan, bottom N cards on keep after N mulligans.
    // max_turns bounds the rollout horizon used by lookahead bottoming (see below).
    void HandleMulligan(GameState& state, int max_turns = 20);

    // Called once by GameEngine::RunGame after a real game finishes (not for
    // rollouts, which bypass RunGame). Drives the full-depth fidelity oracle
    // (MTG_FD_ORACLE): flags when the realised win turn is worse than the earliest
    // win any committed line predicted this game — a genuine commit-line divergence,
    // compared at game end so it never fires on games that win on time via combat.
    void OnGameEnd(const GameState& state, int win_turn);
    // After TakeTurn's scope drains AND the ordinary trailing stack resolution.
    void OnMainPlanComplete(const GameState& state, bool pre);
    void OnObservedMainPhaseComplete(const GameState& state);
    bool HasObservedPhasePlan(const GameState& state, bool pre) const;

    // Cast a selected instant tutor during upkeep, using the ordinary paid-spell path.
    // The caller supplies the library target selected before the draw step.
    bool CastUpkeepTutor(GameState& state, int hand_number, const std::string& target);
    // Cast one fully selected ordinary instant/flash variant at priority. The
    // caller retains the stack/step boundary and decides when anything resolves.
    bool CastPrioritySpell(GameState& state, const Action& action);
    // Announce an internally selected owned ordinary-main Action through the
    // same physical source, riders and payer as priority casts. Leaves resolution
    // and subsequent priority to the caller; no future main tail is executed.
    bool CastMainSpell(GameState& state, const Action& action, bool is_pre_combat);
    bool CastMiracleFromHand(GameState& state, int hand_number);

    // Echo upkeep resolution (CR 702.29) at TRUE upkeep timing -- called from
    // GameEngine::UpkeepTail BEFORE the draw step, mirroring the rollout's position in
    // SimulateEndAndStartNextTurn. Lives on AIEngine (not GameEngine) because paying the echo
    // taps lands through this class's mana API. Idempotent per permanent (echo_resolved), so
    // the TakeTurn backstop call for upkeep-skipping resume paths is a no-op after this ran.
    // Moved from the top of the pre-combat main (post-draw) 2026-08-15: a declined echo whose
    // death trigger consumes library cards (Mogg -> Rundvelt Hordemaster impulse exile)
    // resolved one card later than the rollout modelled, transposing the draw (goblins gi=149).
    void ResolveEchoUpkeep(GameState& state);
    // Upkeep Call of the Wild window (MTG_UPKEEP_CALL, default OFF) -- see the definition.
    void ResolveUpkeepRevealTop(GameState& state);

    // Returns the card names of the hand kept after the most recent HandleMulligan call.
    const std::vector<std::string>& GetKeptOpeningHand() const { return m_kept_opening_hand; }

    // Mulligan reproducibility (see docs/design/claude-play-mulligan-reproducibility.md).
    // The per-mulligan reshuffle is seeded by game_seed + mulligan_count, so the pre-bottom hand at
    // each depth is fixed by the seed alone -- only the keep count and the bottomed cards are
    // heuristic. Recording those two lets a replay reconstruct the exact opening hand + library on
    // ANY engine version, independent of the keep model / bottoming heuristic.
    //   * After HandleMulligan, these report what THIS game did (for recording into a reference).
    int LastMulliganCount() const { return m_last_mulligan_count; }
    const std::vector<int>& LastBottomedNumbers() const { return m_last_bottomed_numbers; }
    //   * When a forced directive is set, HandleMulligan keeps at exactly `count` mulligans and
    //     bottoms exactly `bottom_numbers` (by card m_number, in order), ignoring both heuristics.
    void SetForcedMulligan(int count, std::vector<int> bottom_numbers)
    { m_forced_mull_active = true; m_forced_mull_count = count; m_forced_bottom_numbers = std::move(bottom_numbers); }
    //   * ...and back to the normal keep/bottom heuristics. Required by any caller that REUSES one
    //     engine across games -- the pooled batch runner keeps a per-thread engine alive across
    //     consecutive games, so without a clear, one game's forced hand would silently be imposed
    //     on every later game that thread happened to pick up (reconstructing a hand from the WRONG
    //     reference, which still looks like a valid result). The single-run CLI path never needs it:
    //     one spec, one game, one process.
    void ClearForcedMulligan()
    { m_forced_mull_active = false; m_forced_mull_count = -1; m_forced_bottom_numbers.clear(); }

    // Called each main phase. Plays lands, casts spells, activates abilities.
    //
    // resolve_stack: if supplied, called after EACH individual cast so the stack
    // resolves before the next spell is cast. We don't model priority, so this is how
    // we reproduce legal sequential play within a main phase: a creature is on the
    // battlefield (lords/prowess see it) and a damage spell has dealt its damage
    // (spectacle is unlocked) before the following spell is cast — matching the
    // lookahead rollout, which resolves each cast immediately. With no callback the
    // casts are batched (legacy behaviour). Returns true if a draw-engine spell
    // (DrawUntilNonland / cascade) was cast, so the caller can give the AI a second
    // pass to play the newly drawn cards.
    bool TakeTurn(GameState& state, bool is_pre_combat_main,
                  const std::function<void(GameState&)>& resolve_stack = {});

    // M2 FIXPOINT executor half (MTG_M2_FIXPOINT; see TurnSolver's M2FixpointEnabled): the
    // search can commit CONSECUTIVE second-main PhasePlans (a plan that fired a draw
    // breakpoint, then the re-solve's plan on the post-draw state). GameEngine::MainPhase
    // loops TakeTurn while this holds so every committed plan of the phase is replayed in
    // order -- realized == scored by the same replay contract as any other committed phase.
    // Without the lever the search never emits consecutive same-phase plans, so this is
    // false at every legacy call point (byte-identical off).
    bool HasCommittedPhasePlan(bool is_pre_combat) const
    {
        return !m_committed_line.empty()
            && m_committed_line.front().is_pre_combat == is_pre_combat;
    }

    // M2 FIXPOINT, non-committed half (MTG_M2_FIXPOINT; EngineFlags.h): true when the LAST
    // TakeTurn call executed a plan that fired a breakpoint (cards may have entered hand
    // mid-plan) and the lever wants a fresh second-main re-solve on the post-draw state.
    // GameEngine::MainPhase runs one kill-only scan on it. Always false with the lever off
    // AND no provider opt-in (byte-identical). Takes the state because the mode is per-deck
    // (M2FixModeFor). Defined in AIEngine.cpp (needs HumanPlayActive + the shared reader).
    bool WantsSecondMainReentry(const GameState& state) const;

    // M2 FIXPOINT kill-only executor pass: enumerate the realized post-draw m2 plans, probe
    // each on a copy, execute ONLY an outright kill (definition comment in AIEngine.cpp).
    // Returns true when a kill was taken. Called by GameEngine::MainPhase's fixpoint loop.
    bool TrySecondMainStrandedKill(GameState& state);

    // Returns pointers to battlefield permanents that will attack this turn.
    std::vector<Permanent*> DeclareAttackers(GameState& state);

    // Firebreathing (Scourge {R}:+1/+0 self, Lathliss {1}{R}: Dragons +1/+0 team): spend the
    // active player's LEFTOVER combat mana on attacker pumps, converting mana into face damage.
    // Called from GameEngine::CombatPhase after attackers are finalized and before combat damage.
    // Builds the leftover pool via the shared AvailableManaPool (ManaPayment.cpp -- the same pool
    // the rollout uses) and applies the shared ApplyFirebreathing so both pump identically.
    // Inert (no attacker carries a firebreathing param) for every non-Dragonstorm deck.
    // attacker_indices is mutable: a pay-sac erase during an MTG_FB_TAP payment shifts battlefield
    // indices, and the shared ApplyFirebreathing repairs the vector in place (see its comment).
    void Firebreathe(GameState& state, std::vector<int>& attacker_indices);

    // Returns a pointer to a card in the active player's hand to discard.
    Card* ChooseDiscard(GameState& state);

    void SetLogger(GameLogger* logger) { m_logger = logger; }

    // Re-point a live engine at new search settings, exactly as the constructor sets them (including
    // the run-level TurnSolver::SetSearchedPlay). For --choices-then-auto: the human's recorded prefix
    // replays at the viewer's depth (the menus its plan indices point into are ordered by it), and the
    // shipped settings take over only at the hand-back. Every reader takes the members fresh.
    void SetSearchSettings(int lookahead_depth, int budget_ms);

    // Discard all lands from hand to each Land's Edge permanent the active player
    // controls, dealing 2 damage per land per Land's Edge.  Called by GameEngine
    // after ResolveStack so Treasure Hunt has already resolved and filled the hand.
    // `is_pre_combat` names WHICH main phase is calling, so the depth>0 fire-count
    // trial rollouts can resume the rest of THIS turn instead of skipping it (see
    // RolloutWinTurnFrom, and docs/design/th-colourless-first-s3003-gi301.md).
    void ActivateLandsEdge(GameState& state, bool is_pre_combat);

    // Lookahead bottoming evaluates each candidate removal with a full clairvoyant
    // game rollout and bottoms the card whose removal preserves the earliest win
    // (heuristic breaks win-turn ties). More accurate, ~2x slower. It is DERIVED
    // FROM DEPTH -- ON exactly when the engine searches (depth > 0), OFF for the
    // depth-0 greedy baseline (whose greedy rollout cannot discriminate on a deep
    // mulligan and would bottom the payoff). There is intentionally no flag: tying
    // it to depth removes the search/executor and single-deck/batch config-mismatch
    // footguns that an independent toggle caused.
    bool LookaheadBottoming() const { return m_lookahead_depth > 0; }
    bool SearchDepthActive() const { return m_lookahead_depth > 0; }
    // Does this engine SEARCH its turns (depth > 0, not a rollout engine, not human play)? Read only by the
    // MTG_DOTH_AXIS_STATS census at the real upkeep (GameEngine::UpkeepTail), which counts a searched game's
    // Defense of the Heart resolutions that no plan's pin covered.
    bool SearchesTurnsForCensus() const { return m_lookahead_depth > 0 && !m_in_rollout && !HumanPlayActive(); }

    // Sets the max-turns horizon used by ActivateLandsEdge rollouts (depth > 0).
    // Called by GameEngine::PlayOut so the value tracks each game's actual limit.
    void SetMaxTurns(int max_turns) { m_max_turns = max_turns; }

    // Marks the second (post-combat) main phase as RELEVANT for this deck. OFF by
    // default, in which case NOTHING happens in the second main: in a clairvoyant
    // goldfish combat reveals nothing and creates no new resources, so everything
    // is castable in the first main, and both the real game and the lookahead
    // rollout skip the second main entirely (kept consistent on purpose).
    //
    // Turn it on only for decks whose COMBAT enables genuine second-main plays:
    //   - lands untapped during combat (e.g. Bear Umbra, Hidden Strings),
    //   - spectacle costs unlocked by combat damage (the finisher is cast after
    //     the attack), and similar combat-damage-gated effects.
    // When on, the second main is SEARCHED at lookahead depths (depth > 0) and
    // played GREEDILY at depth 0 (the fast runner has no search to run).
    //
    // Long-term this should be auto-set by detecting such cards in the deck rather
    // than a manual toggle. NOTE: the SEARCHED (depth > 0) path is not yet fully
    // wired — before relying on it, (a) the lookahead's inline first-turn sim must
    // be made phase-aware (it always simulates a combat step, so a post-combat
    // invocation double-counts combat), and (b) the rollout must model the second
    // main under this same gate so the search actually values those plays.
    void SetSearchPostCombat(bool enabled) { m_search_post_combat = enabled; }

    // External main-phase decision provider (Claude-play / human-play prototype).
    // Signature: (state, legal_plans, is_pre_combat_main) -> chosen plan index, or -1
    // to pass (cast nothing). When set, TakeTurn offers the SAME candidate plans the
    // solver would search and executes the chosen one instead of searching -- so an
    // external player drives the main phases while combat/discard stay on the engine
    // heuristics. Inert when unset (normal AI path). See TurnSolver::EnumerateMainPlans.
    // `plans` is handed over by NON-CONST reference so the chooser may REPLACE the menu before it
    // answers. The one caller that does is the play viewer's "my line was not enumerated -- play it
    // anyway" override (viewerplancap::PinScope): the valve must drop something on a frame over its
    // bound, and whatever it drops blocks some rules-legal line, so the player can ask for the frame
    // to be re-enumerated with their own cards pinned into the keep set. Replacing IN PLACE is what
    // keeps the index honest -- TakeTurn applies `plans[idx]` from this same vector, so there is no
    // second list for the index to mean something different in.
    using ExternalChooser =
        std::function<int(const GameState&, std::vector<TurnSolver::Plan>&, bool)>;
    void SetExternalChooser(ExternalChooser chooser) { m_external_chooser = std::move(chooser); }
    // HAND-BACK sentinel (--choices-then-auto): the external chooser returns this instead of a plan
    // index to say "the scripted picks are exhausted -- the SEARCH plays from here". TakeTurn then
    // uninstalls the chooser and falls through to its ordinary autonomous path for THIS main phase
    // and every later decision, so a reference's recorded prefix can hand the shipped search the
    // human's exact mid-game board (real shuffle, real pool, real exile) and ask what it does.
    static constexpr int kHandBackToSearch = -2;

    // Aether Vial upkeep charge decision (Vial-as-a-choice). The DEFAULT is the current
    // heuristic (charge up to the deck's dominant creature MV, vial_target_mv), so the
    // normal AI and its ground truth are unchanged. When an external vial chooser is set
    // (claude-play / human-play), it decides instead -- so a different controller can
    // hold the Vial at a chosen count. Its bool arg is the heuristic's default choice.
    using ExternalVialChooser =
        std::function<bool(const GameState&, const Permanent&, bool)>;
    void SetExternalVialChooser(ExternalVialChooser c) { m_external_vial_chooser = std::move(c); }

    // Echo pay-or-sacrifice decision (claude-play / human-play). At upkeep, an echo creature is
    // sacrificed unless its echo cost is paid. The DEFAULT is the engine's heuristic (so autonomous
    // play + ground truth are unchanged); when set (and paying is affordable) the external controller
    // decides. The bool arg is the heuristic default; return true to PAY (keep), false to SACRIFICE.
    using ExternalEchoChooser =
        std::function<bool(const GameState&, const Permanent&, bool)>;
    void SetExternalEchoChooser(ExternalEchoChooser c) { m_external_echo_chooser = std::move(c); }

    // Mulligan keep/mulligan decision (claude-play / human-play). The DEFAULT is the engine's own
    // KeepHand (so autonomous play and its ground truth are unchanged). When set, the external
    // controller decides instead, per London-mulligan attempt. Args: (current 7-card hand,
    // mulligan_count so far, on_the_play, ai_keep) where ai_keep is what the engine would do;
    // returns true to KEEP this hand, false to mulligan again. Never consulted during --force-mulligan
    // replay (that reconstructs an exact recorded hand). Inert when unset.
    using ExternalMulliganChooser =
        std::function<bool(const std::vector<Card>&, int, bool, bool)>;
    void SetExternalMulliganChooser(ExternalMulliganChooser c) { m_external_mulligan_chooser = std::move(c); }

    // London bottoming decision (claude-play / human-play). The DEFAULT is the engine's own bottom
    // pick (HeuristicBottomPick over the lookahead-win-optimal removals). When set, the external
    // controller picks which card to put on the bottom, one card per step. Args: (current hand,
    // ai_pick = the hand index the engine would bottom, win_optimal = per-index flags marking the
    // removals that preserve the earliest clairvoyant win — all-1 at depth 0, step = 0-based bottom
    // step, total = cards to bottom this mulligan); returns the chosen hand index. Never consulted
    // during --force-mulligan replay. Inert when unset.
    using ExternalBottomChooser =
        std::function<int(const std::vector<Card>&, int, const std::vector<char>&, int, int)>;
    void SetExternalBottomChooser(ExternalBottomChooser c) { m_external_bottom_chooser = std::move(c); }

    // True if a charge counter should be added to `vial` this upkeep (called by GameEngine): the
    // executing plan's searched pin (Plan::vial_charge_choice, when MTG_VIAL_AXIS opts in), else the
    // provider's WantVialCharge. Consults the external vial chooser if set.
    bool DecideVialCharge(const GameState& state, const Permanent& vial);
    // The executor's crossing node for an unpinned Profane Tutor fetch: searched at the end
    // of the real turn and pinned on `state` for the next upkeep. No-op in rollouts, at depth 0 and in human play.
    void DecideCrossingFetch(GameState& state);
    // ...and the resolution node for an uncovered one met by the real upkeep (a ripple free copy); the thunk is what
    // GameEngine::UpkeepStep installs (SpellEffects.h t_real_stut_node).
    bool DecideUpkeepResponses(GameState& state);
    bool DecideCleanupResponses(GameState& state);
    bool DecideDeclaredAttackResponse(GameState& state, CombatContinuationPosition position,
                                      UpkeepResponseChoice& choice);
    int DecideResolutionFetch(GameState& state, int controller, const CardParams& pp, const Card& card,
                              const SuspendArrivalCtx& ctx);
    static int RealStutNodeThunk(void* owner, GameState& state, int controller, const CardParams& pp, const Card& card,
                                 const SuspendArrivalCtx& ctx);
    int DecideResolutionLand(GameState& state, int controller, const CardParams& pp, const Card& card,
                             const SuspendArrivalCtx& ctx);
    AttackDefenderDeclarations DecideAttackDefenders(GameState& state, const std::vector<int>& attackers,
                                                     CombatContinuationPosition position);
    void DecideAttackLand(GameState& state, const std::vector<int>& attackers, bool additional,
        std::optional<CombatContinuationPosition> position = std::nullopt,
        const DeclaredAttackTriggers* captured = nullptr);
    static int RealLandNodeThunk(void* owner, GameState& state, int controller, const CardParams& pp,
                                 const Card& card, const SuspendArrivalCtx& ctx);

    // Mulligan keep-model GENERATOR hook (analyzer-only): clairvoyant "keep value" of an
    // opening hand. Bottoms `mulligan_count` cards using the SAME lookahead bottoming that
    // real play uses (depth > 0), then rolls the game out and returns the win turn
    // (max_turns + 1 = no win within the horizon). `trial` must be a freshly set-up state
    // with a 7-card hand and on_the_play / required_pieces already set on it. Used by
    // BuildKeepModel to label hands keep-vs-mulligan against the rollout oracle, so the
    // label uses exactly the same bottoming + rollout the deck is actually played with.
    // out_hit (execution-trace): if non-null AND a touch index has been set (SetTouchIndex), each
    // index whose card's effect ran during this rollout is set to 1 (caller sizes+zeroes it). Default
    // null => no instrumentation, byte-identical.
    // lands_out (diagnostic): if non-null, receives the number of lands player 0 controls at the moment
    // the rollout ends (win or horizon). Default null => no effect, byte-identical.
    int RolloutKeepWinTurn(GameState trial, int mulligan_count, int max_turns,
                           std::vector<char>* out_hit = nullptr, int* lands_out = nullptr);

    // Execution-trace instrumentation: point at a card-name -> compact-index map (non-owning). When set
    // and RolloutKeepWinTurn is given an out_hit vector, the rollout records which cards' effects ran.
    void SetTouchIndex(const std::map<std::string, int>* idx) { m_touch_index = idx; }

    // Analyzer-only: the reference (static-profile) keep decision, exposed so BuildKeepModel can
    // BOOTSTRAP its policy-simulated mulligan baseline from the current static policy. Routes through
    // the same KeepHand the runtime uses; with an empty keep_model in the profile (as the rollout
    // profile is) this is exactly the legacy static keep path -- a blind (outcome-independent)
    // function of the hand, which is what the unbiased policy simulation requires.
    bool ReferenceKeep(const std::vector<Card>& hand, int mulligan_count, bool on_the_play) const
    { return KeepHand(hand, mulligan_count, on_the_play); }

    // MTG_LANDDRAW_CENSUS (DIAGNOSTIC ONLY, default off; never read by play). Called by GameEngine
    // at the start of every END STEP: if this REAL turn's dig chain drew a land while the land drop
    // was open, print one `[ldcensus]` line -- the job, seed, turn, whether the drop went UNUSED,
    // and whether a drawn land would have paid for a held card at some dig of the turn
    // (TurnSolver::DropOpenLandEnablesCast). Per-cell totals come from summing the lines by job.
    static void LandDrawCensusEndTurn(const GameState& state);
    static void LandDrawCensusBeginTurn();   // ...and its reset at every new turn

    // VAMPIRES A1: the executor's madness payer (a creature-SPELL payment through TapForCost with a
    // fresh accounting pool) -- installed with MadnessHostScope by the trailing pass's outlet applies and
    // by GameEngine::CleanupStep. Lockstep twin of the rollout's RolloutMadnessPayer (TurnSolver.cpp).
    // Rebuilt on every call (the lambda captures `this`, and an AIEngine may be copied).
    const std::function<bool(GameState&, const ManaCost&)>& MadnessPayer();

private:
    std::function<bool(GameState&, const ManaCost&)> m_madness_payer;
    // Unit-test seam (backlog C2): test/unit drives the private payment path (TapForCost)
    // directly against the rollout's TapForCostDirect in the twin-equivalence tests. Friend
    // keeps the members private for all src/ callers.
    friend struct MtgTestSeam;
    MulliganProfile          m_profile;
    int                      m_lookahead_depth   = 0;
    int                      m_budget_ms         = 0;   // virtual-ms search budget (see SearchBudget)
    long long                m_budget_units_override = -1;   // >0: per-decision budget in raw units (bottoming eval only; see BottomCards)
    SearchBudget DecisionBudget() const
    { return m_budget_units_override > 0 ? SearchBudget(m_budget_units_override) : SearchBudget::FromVirtualMs(m_budget_ms); }
    // Depth-0 "Sylvan Scrying before the land drop" defer (LandDropAfterHandLandTutor): set when
    // the pre-combat land block holds the drop for a hand-land tutor, consumed (and cleared) by
    // the post-cast play in the same TakeTurn -- never carried across turns.
    bool                     m_tutor_deferred_drop = false;
    // Its draw-engine twin (LandDropAfterDrawEngine, treasure_hunt's "Treasure Hunt before the land
    // drop"): set when the pre-combat land block holds the drop for a draw engine, consumed (and
    // cleared) by the post-cast replay of the same TakeTurn pass -- never carried across turns.
    bool                     m_draw_deferred_drop  = false;
    bool                     m_watcher_deferred_drop = false; // depth-zero Galadriel -> land -> Crackle
    // Breakpoint continuations TakeTurn's resolve_draw_breakpoint has run on this engine (counted past
    // its depth / call caps). Read only by the unit seam (MTG_EXEC_FAILED_CAST_NO_RESOLVE's test: an
    // unpaid draw-engine cast must open none); never read by play.
    long long                m_bp_resolves         = 0;
    int                      m_max_turns         = 20;  // rollout horizon; kept in sync by SetMaxTurns
    bool                     m_search_post_combat  = false;
    bool                     m_in_rollout          = false; // rollout engine (no committed plan)
    // Plan::le_fire_choice of the plan this main phase executed (-1 = the provider's count).
    // Set in TakeTurn next to the sweep pin, consumed and cleared by ActivateLandsEdge, which
    // GameEngine::MainPhase calls after TakeTurn returns. Reset at TakeTurn entry.
    int                      m_le_fire_pin         = -1;
    // MTG_EXEC_DROP_REPLAN: a REAL-play cast of this TakeTurn pass could not be paid and was
    // dropped (CastSpellFromHand's !paid_ok branch). Read once at the end of TakeTurn.
    bool                     m_real_drop_this_pass = false;
    const std::map<std::string, int>* m_touch_index = nullptr;  // execution-trace card index (non-owning)
    std::vector<std::string> m_kept_opening_hand;
    // Mulligan reproducibility (see the public accessors above).
    int                      m_last_mulligan_count = 0;
    std::vector<int>         m_last_bottomed_numbers;
    bool                     m_forced_mull_active  = false;
    int                      m_forced_mull_count   = 0;
    std::vector<int>         m_forced_bottom_numbers;
    GameLogger*              m_logger            = nullptr;
    ExternalChooser          m_external_chooser;          // unset => normal AI path
    int                      m_ext_main_ordinal   = 0;    // #10: cumulative main-phase-decision
                                                          // ordinal for the cast-order side-channel
                                                          // (increments once per external-chooser call)
    ExternalVialChooser      m_external_vial_chooser;     // unset => heuristic charge
    ExternalEchoChooser      m_external_echo_chooser;     // unset => heuristic pay-or-sacrifice
    ExternalMulliganChooser  m_external_mulligan_chooser; // unset => engine KeepHand
    ExternalBottomChooser    m_external_bottom_chooser;   // unset => engine bottom pick

    // Shared transposition table for the clairvoyant bottoming loop (BottomCards).
    // Non-null only for the duration of that loop; nullptr during the real game and
    // the in-search rollout, so every other SolveWithLookahead keeps its own
    // per-decision local table (behaviour byte-identical to before). Bottoming runs
    // a full lookahead PlayOut per candidate removal over a FIXED library, and each
    // of those playouts re-rolls the same overlapping late-game turns; pointing every
    // TakeTurn at one shared table lets later turns/candidates reuse memoised exact
    // win turns instead of rebuilding a table from scratch ~(count*hand_size) times.
    // Lossless: the TT stores only exact real win turns keyed by SimulateToEnd's
    // inputs. The key folds library size+front but not the tail, so two candidate
    // states that bury a DIFFERENT card share a key — benign here because the bottomed
    // card sits at the library bottom, far below the max_turns (=20) draw horizon, so
    // no rollout can ever draw the differing card. Validated by a byte-identical
    // regression check. See project-cross-turn-reuse / project-search-optimizations.
    TranspositionTable*      m_shared_tt           = nullptr;

    // MTG_BOTTOM_TURN_CUT: the NEXT RolloutWinTurn's stop turn (0 = play it out), set by BottomCards
    // around one candidate's trial and consumed (zeroed) by RolloutWinTurnFrom, so a trial nested
    // inside that game (a searched cleanup discard, a Vial charge) is never capped.
    int                      m_bottom_turn_cap     = 0;

    // Game-persistent LEAF cache (MTG_LEAF_CACHE, opt-in; default off => byte-identical).
    // Shares SimulateToEnd rollout results across a game's decisions (not just per-call).
    // Cleared per game in HandleMulligan; used only on the real top-level path (not the
    // bottoming loop / rollout). A prior build produced stale cross-decision hits (hinata
    // work rose) -- the MTG_LEAF_VERIFY harness recomputes each hit to find/confirm the
    // key-completeness bug. See docs/design/escalation-interior-reuse.md.
    TranspositionTable       m_leaf_cache;
    const bool               m_leaf_cache_enabled  = EnvOn("MTG_LEAF_CACHE");

    // --- Full-depth commit-the-line (env-gated by MTG_FULL_DEPTH) ---
    // The remaining phases of the optimal line found by the last FullSearchLine, in
    // execution order (pre-combat, then second main when used, across the searched
    // turns). When set, TakeTurn REPLAYS the front phase instead of re-searching, so
    // the realised win matches the searched win (no per-turn re-deciding drift).
    // Recomputed at a pre-combat main once exhausted; reset per game in HandleMulligan
    // and saved/restored around rollouts in RolloutWinTurn (the rollout PlayOut shares
    // this AIEngine by reference, so its play must not consume the real game's line).
    std::deque<TurnSolver::PhasePlan> m_committed_line;

    // Conditional simulated suffix, guarded at each phase and native decision node.
    // It never populates or certifies the searched-horizon committed line.
    TurnSolver::ObservedContinuation m_pending_observed;
    std::size_t m_pending_observed_next = 0;
    std::optional<TurnSolver::ObservedPhase> m_observed_native_phase;
    std::optional<TurnSolver::ObservedPhase> m_observed_awaiting_completion;
    std::shared_ptr<const GameState> m_observed_completion_owner;
    long long m_observed_native_nodes = 0;
    long long m_observed_native_rejections = 0;
    long long m_observed_native_phases = 0;
    bool m_observed_terminal_equal = false;
    void ClearObservedContinuation()
    {
        m_pending_observed = {};
        m_pending_observed_next = 0;
        m_observed_native_phase.reset();
        m_observed_awaiting_completion.reset();
        m_observed_completion_owner.reset();
        m_observed_terminal_equal = false;
    }
    void ClearCommittedContinuation()
    {
        m_committed_line.clear();
        ClearObservedContinuation();
    }

    // M2 FIXPOINT execution stamp: did the LAST TakeTurn call's execution draw cards in a
    // second main? Stamped by an exit guard in TakeTurn (cards_drawn_this_turn delta); read by
    // WantsSecondMainReentry after the call returns.
    bool m_m2_exec_drew = false;
    // Mode 2 only (M2FixpointMode >= 2): the NAMES drawn by that execution (hand multiset
    // delta across the call), for the executor's new-information condemnation gate -- a
    // re-solve is condemned unless some enumerated post-draw plan uses one of these.
    std::vector<InternedName> m_m2_drawn;


    // Cleanup-discard LOCKSTEP (Plan::discard_choice, the searched axis): the choice pinned by
    // the plan this turn is EXECUTING, consumed by the first shed of the real cleanup
    // (ChooseDiscard) exactly as the rollout consumes GameState::scripted_discard_choice in
    // SimulateEndAndStartNextTurn -- so the realised shed is the one the scored line assumed.
    // An ENGINE member, not a GameState ride, so trial-state copies (probes, keep rollouts)
    // can never inherit the real game's pin; write-when->=0 / consume-and-clear-on-first-shed
    // mirrors the rollout semantics byte-for-byte. -1 = no pin (heuristic / probe as before).
    // Saved/restored around shared-engine rollouts alongside m_committed_line.
    // See docs/design/searched-discard-as-search-node.md (stage 1).
    // Mycoloth's devour count, Beseech's twobrid pips, Magnetic Theft's Equipment target and Search
    // for Tomorrow's land-put credit riding a CAST action: the CAST RIDERS (TurnSolver.h), ONE
    // consume-once slot (a member rather than a 20th positional parameter on cast_by_name). Every
    // plan-execution site arms it with CastRiders::Of(action) immediately before cast_by_name /
    // cast_alt, which TAKE it as their first statement (before any early return) and hand it to
    // CastSpellFromHand -- so a skipped cast never leaves a value for the next one. Rollout twin:
    // ApplyPlanDirect's cast_riders, taken at apply_one's head.
    CastRiders m_cast_riders{};
    // Did the last CastSpellFromHand REMAND the spell it cast (the remand rider ran)? A countered
    // spell is back in hand under its own card number, so cast_by_name's "paid <=> the card left the
    // hand" test would read a paid remand cast as unpaid; this is that test's other half.
    bool m_last_cast_remanded = false;
    // The main phase TakeTurn is playing (scoped there, restored on exit): true in the POST-combat main.
    // Read by CastSpellFromHand's main-2 stager stamp (NoteMain2StagerCast), the executor twin of
    // TurnSolver's apply_one, which knows its phase from ApplyPlanDirect's is_pre_combat.
    bool m_exec_post_combat = false;
    int m_discard_choice_pin = -1;

    // Searched AETHER VIAL CHARGE (Plan::vial_charge_choice, MTG_VIAL_AXIS): 0 = hold, 1 = charge,
    // -1 = no pin (heuristic / probe as before). Same shape and lifetime rules as
    // m_discard_choice_pin, with one difference that matters: the cleanup shed happens LATER THIS
    // TURN, whereas the vial charge happens at the START OF NEXT TURN. So this pin deliberately
    // survives the turn boundary -- it is written when the plan commits and consumed by the first
    // vial of the following upkeep (DecideVialCharge). Saved/restored around shared-engine rollouts
    // alongside m_committed_line so a probe/keep playout cannot eat the real game's pin.
    int m_vial_choice_pin = -1;

    // Searched DORK ATTACK/HOLD (Plan::atk_dork_release, MTG_DORK_ATK_SEARCH): 1 = the
    // committed line chose RELEASE (held dorks attack this combat), 0 = explicit hold
    // (natural behaviour -- pin still consumed for symmetry), -1 = no pin. Same shape and
    // lifetime rules as m_discard_choice_pin: written when the plan commits, consumed by this
    // turn's DeclareAttackers, saved/restored around shared-engine rollouts alongside
    // m_committed_line so a probe/keep playout cannot eat the real game's pin.
    int m_atk_release_pin = -1;
    // MTG_REAL_PAY_ATTACK_PIN: the SCORED combat of a pre-combat main the executor paid with the mana oracle's
    // script (ManaOracle PlanPaymentScript's attack_pin): +card number = attacked on the search's apply board,
    // -number = did not. Written by TakeTurn, consumed by this turn's DeclareAttackers, saved/restored around
    // shared-engine rollouts like the release pin. Empty = no pin (the heuristic declares).
    std::vector<int> m_script_atk_pin;

    // Oracle (MTG_FD_ORACLE): earliest searched win predicted this game and the turn
    // it was predicted, to flag when a later recompute degrades below it (divergence).
    int m_fd_best_win  = 21;
    int m_fd_best_turn = 0;
    // The value leaf's best win-claiming GUESS during the decision that set m_fd_best_win
    // (LLONG_MAX = the leaf claimed no win). Equal to m_fd_best_win => the "verified" win was a leaf
    // estimate, not a simulated one. Diagnostic; only written under MTG_FD_ORACLE.
    long long m_fd_best_leafest = LLONG_MAX;

    // --- Non-convergence detector (env-gated by MTG_FLAG_NONCONV; read-only) ---
    // Tracks, per game, the EARLIEST exhaustively-verified win turn the search has
    // proved so far (m_nonconv_best_win) and the real turn it was proved on
    // (m_nonconv_best_turn). Reset each game in HandleMulligan. A win is
    // "exhaustively verified" iff the committing pass ran at full depth
    // (sub_depth == m_lookahead_depth - 1), the win is within the horizon, and the
    // win sits inside that pass's branched lookahead (win - turn <= sub_depth). When
    // a later turn verifies a win that EXCEEDS an earlier verified win, the search
    // failed to converge to the earlier proof — a bug we want to surface, not paper
    // over. See project-cross-turn-reuse.
    int                      m_nonconv_best_win    = 0;
    int                      m_nonconv_best_turn   = 0;

    // Reports a non-convergence (later verified win > earlier verified win) for the
    // committed decision to stderr. No-op unless MTG_FLAG_NONCONV is set.
    void FlagNonConvergence(const GameState& state, const TurnSolver::Plan& plan,
                            int committed_win, int committed_sub_depth);

    // --- Mulligan helpers ---
    // on_the_play: true if the active player is on the play (skips the turn-1 draw). Fed to the
    // analyzer-generated keep model (KeepModel) as a feature; ignored by the legacy keep path.
    bool KeepHand(const std::vector<Card>& hand, int mulligan_count, bool on_the_play) const;
    void BottomCards(GameState& state, int count, int max_turns);
    std::function<void(const GameState&)> m_bottom_trial_observer;   // test seam (SetBottomTrialObserver)

public:
    // PerformDigFull's tri-state (Unpredictable Cyclone hazard R1: a REPLACED cycle draws nothing). Public
    // so the test seam's callers can name it.
    enum class DigOutcome : std::uint8_t { Failed, DrewLand, DrewNonland, Replaced };
    // Picks the index of the card the curve/castability heuristic would bottom,
    // considering only cards whose allowed[i] is non-zero. Returns -1 if none.
    // (Public for test_bottom_pref_order.cpp; const, reads the hand + profile only.)
    int HeuristicBottomPick(const std::vector<Card>& hand,
                            const std::vector<char>& allowed) const;
    // BOTTOM PREFERENCE ORDER (MTG_BOTTOM_PREF_ORDER, see BottomCards). Peels HeuristicBottomPick
    // into a total order -- order[0] = its pick from the whole hand, order[1] = its pick once order[0]
    // is excluded, ... -- and then VERIFIES, over every non-empty allowed set of the hand, that the
    // pick IS the first allowed card of that order (i.e. HeuristicBottomPick is a priority choice on
    // this hand). Returns false -- and BottomCards keeps its plain trial order and stops -- when the
    // hand is empty or larger than kBottomPrefMaxHand, or when any allowed set breaks the property.
    // Public for the unit tests (test_bottom_pref_order.cpp); reads nothing but the hand + profile.
    static constexpr int kBottomPrefMaxHand = 10;
    bool BottomPreferenceOrder(const std::vector<Card>& hand, std::vector<int>& order) const;
    // Test seam: -1 = follow MTG_BOTTOM_PREF_ORDER (default ON), 0 = force off, 1 = force on.
    static void TestForceBottomPrefOrder(int v);
    // BUCKET BOTTOMING (MTG_BOTTOM_VIA_DISCARD, see BottomCards): the hand index the deck provider's
    // cleanup-discard policy sheds first on BottomPreGameState(state), or -1 when the provider has no
    // authored policy (DecisionProvider::HasCleanupDiscardPolicy) -- the caller then falls back to
    // HeuristicBottomPick. Public for test_bottom_via_discard.cpp.
    int DiscardPolicyBottomPick(const GameState& state) const;
    // The state a bucket bottom is asked on: the hand and the rest of the library as they are, an
    // empty battlefield, turn 1, the cleanup step, no land played yet.
    static GameState BottomPreGameState(const GameState& state);
    // BLIND ROLLOUTS (MTG_BOTTOM_BLIND_ROLLOUTS, see BottomCards): the seed of the one re-shuffled
    // library every candidate of a bottoming decision is played against -- a mix of the game seed and
    // the hand's card numbers, never the real order, and a pure function of both (thread-invariant).
    static std::uint64_t BlindBottomSeed(const GameState& state);
    // Test seams: run BottomCards directly, and observe the state of every bottoming trial game just
    // before it is played (per-candidate, legal-subset and refine trials; not the NC blind-K bottomer).
    void TestBottomCards(GameState& state, int count, int max_turns) { BottomCards(state, count, max_turns); }
    void SetBottomTrialObserver(std::function<void(const GameState&)> f) { m_bottom_trial_observer = std::move(f); }
private:

    // Per-card "keep value" derived from the deck analysis (card_scores): the
    // empirical marginal win-turn improvement of the (copy_index+1)-th copy in
    // the opening hand, clamped to >= 0. copy_index is 0-based: index 0 is the
    // first copy's marginal, index 1 the second copy's (typically smaller —
    // diminishing returns), and so on. Indices past the recorded vector clamp to
    // its last entry. Lords and other payload cards score high on the first copy;
    // lands and support cards ~0. Used purely as a bottoming tiebreak — among
    // removals the lookahead judged win-equal, prefer to bottom the copy with the
    // lowest marginal (keep the payload; bottom a redundant 2nd copy before a
    // unique card). Returns 0.0 when the profile carries no scores, so the
    // tiebreak is inert (bottoming byte-identical) for decks analysed without it.
    double CardScore(const std::string& name, int copy_index) const;

    // Plays a full clairvoyant game from a (post-mulligan) trial state and returns
    // the win turn, or max_turns + 1 if no win. Suppresses logging during the rollout.
    // Starts a FRESH turn -- correct only for a state captured between turns.
    int RolloutWinTurn(GameState trial, int max_turns, int* lands_out = nullptr);

    // RolloutWinTurn resuming part-way through the current turn (GameEngine::ResumeAt). Use this
    // for any trial state captured MID-turn; the plain form would skip the rest of that turn.
    int RolloutWinTurnFrom(GameState trial, int max_turns, GameEngine::ResumeAt from,
                           int* lands_out = nullptr);

public:
    // THE BLIND RESOLUTION CHOOSER's evaluation (blind mode only; see blindsearch in AIEngine.cpp and
    // BlindDrawSpellChooser): the rank of this put-back / Ponder resolution a blind search from each
    // candidate's resulting state values best (ties to the lower rank), or -1 to keep the plan's pin.
    int BlindChooseDrawSpell(const GameState& state, const StackEntry& entry, const CardDefinition& def,
                             bool is_pre_combat);
    // THE VIEWER'S SEARCH-BACKED RESOLUTION DEFAULT (claude-play --search-defaults; never called by autonomous play).
    // Values ONE answer to a human resolution decision of a draw spell -- a Ponder order or shuffle, a Preordain
    // scry, a Brainstorm put-back pair -- on ONE blind sample: `pre` is the state the spell began resolving from
    // (HumanDrawSpellSnapshot), `known_top` the library positions the player has SEEN when he answers (the look, or
    // the draws). The copy's library keeps those (and every position the player already knew) and re-randomises the
    // rest by `sample_key` (Library::BlindUnknownOrder, the known-respecting blind search), its shuffles salted
    // apart from the real ones -- so a shuffle's result and every undrawn card stay unknown. The spell then resolves
    // with the answer scripted through `top` / `dig` (installed as this thread's play choosers for the resolution
    // only), and the SHIPPED engine (this engine's depth and budget, the executor's menu: human-play widening and
    // MTG_UNPRUNED closed) PLAYS the game on from the state it leaves (RolloutWinTurnFrom, resuming this main phase).
    // Returns the realised win turn (m_max_turns + 1 = none in the horizon); `tie_out` is reserved (always the
    // "ungraded" max). Run it on a thread of its own: it leaves this thread's search state (memos, searched-play
    // flag) as the play left it.
    int ValueHumanResolutionSample(const GameState& pre, const StackEntry& entry, const CardDefinition& def,
                                   int known_top, bool is_pre_combat, std::uint64_t sample_key,
                                   TopChooser* top, DigChooser* dig, long long* tie_out);
private:

    // Discards up to `count` lands from hand to Land's Edge at `rate` damage each.
    // Used by ActivateLandsEdge for both the real game path and rollout comparisons.
    // `log` is false for throwaway trial copies so their projected pings do not leak
    // phantom ATTACK entries into the real game log.
    void DoActivateLandsEdge(GameState& state, int count, int rate, bool log = true);

    // --- Turn helpers ---

    // Test-only same-binary oracle: -1/1 = candidate, 0 = original forecast,
    // 2 = full preflight followed by original forecast. No environment reader.
    int m_main_singleton_test_mode = -1;
    enum class MainOraclePoint { Entry, Ready, Preflight, Selected, Unwound, Applied, Invalidated, Reentry };
    using MainOracleObserver = std::function<void(const AIEngine&, const GameState&, MainOraclePoint,
        const TurnSolver::Plan*, const UpkeepResponseScript*)>;
    MainOracleObserver m_main_oracle_observer;
    void ObserveMainOracle(const GameState& state, MainOraclePoint point,
        const TurnSolver::Plan* plan = nullptr, const UpkeepResponseScript* script = nullptr) const
    {
        // Ordinary whole-game trials share this AI. Keep their instrumentation
        // out of the actual-root trace; this never controls gameplay.
        if (m_main_oracle_observer && !m_in_rollout && m_shared_tt == nullptr)
        { m_main_oracle_observer(*this, state, point, plan, script); }
    }

    // One actual known-view main response; never a forecast endpoint or suffix.
    UpkeepResponseScriptRef CurrentMainSingleton(const GameState& state, bool pre) const;

    // Play a land from hand -- or from the library top under a play-from-top permanent (Courser of
    // Kruphix; GreedyLandChoice) -- if a land drop is available.
    bool TryPlayLand(GameState& state);
    // ...leaving `hold` open drops (Maze's End P5d, DecisionProvider::GreedyLandDropsHeld); one land per drop.
    bool TryPlayLandKeeping(GameState& state, int hold);

    // Play a specific land (by name) from hand. Used by the land search in TakeTurn
    // to apply a chosen candidate to the real state or a search copy. fetch_target names
    // the searched fetchland target (Plan::fetch_target); empty -> heuristic top pick.
    // from_top (Plan::land_from_top / Action::land_from_top): play the library TOP instead, which
    // must be a playable land named `name` -- never a hand copy in its place (lockstep twin of the
    // rollout's PlayLandByName).
    bool TryPlaySpecificLand(GameState& state, const std::string& name,
                             const std::string& fetch_target = "",
                             const std::string& land_face = "", int rad_mode = -1,
                             bool from_top = false, int exile_number = 0);

    // "Dig when stuck" land abilities: cycling (e.g. Lonely Sandbar) and sacrifice-to-draw
    // (e.g. Fiery Islet) to draw toward Treasure Hunt. Gated by ShouldConsiderDig (no draw
    // engine in hand, no retrace in yard, >=2 lands, Land's Edge not already lethal). Used
    // on the depth-0 / develop-when-stuck paths; full-depth committed turns instead replay
    // the search's recorded dig (PerformDig). Pre-combat only. `dig_choice` is the executing plan's
    // Plan::dig_choice: under MTG_DIG_SEARCHED_CHOICE the reactive dig realises the SEARCHED choice the
    // plan was scored with (0 = none, 1 = dig while affordable, 2 = the gate without the main-2
    // deferral) instead of re-deciding by heuristic; -1 (the d0 runner's greedy plan) keeps the gate.
    // Returns true iff it then PLAYED a land drawn by the dig as the turn's drop (depth 0 only, under
    // DecisionProvider::DigUsesDrawnLandDrop) -- the caller requests the second pass so the main
    // re-solves with that land's mana.
    bool UseSurplusLandAbilities(GameState& state,
                                 const std::function<void(GameState&)>& resolve_stack = {},
                                 int dig_choice = -1,
                                 const Action* cycle_seed = nullptr);

    // Mechanically perform one dig: cycle the named land from hand (is_sacrifice=false) or
    // {cost},{T},Sacrifice it from the battlefield (is_sacrifice=true), pay the cost, and
    // draw a card. Returns whether the drawn card was a LAND (so the reactive caller may
    // keep digging through lands toward action); false also if the dig could not be
    // performed. The post-draw casts on a committed line are replayed separately by the
    // caller (the DigDraw's nested breakpoint_casts).
    bool PerformDig(GameState& state, const std::string& source, bool is_sacrifice);
    // The full form (Unpredictable Cyclone phase 3). `scry_pin` = Curator of Mysteries' searched disposition
    // for this cycle's triggers (-1 = unpinned: ScryKeepOnTop), `fc_pin` = Unpredictable Cyclone's free-cast
    // choice (kCycFc*; -1 = the provider default) -- a committed line passes its DigDraw record's REALISED
    // values. With a replacer on the battlefield the draw is REPLACED (the walk, the free cast through
    // EffectHandler::PushFreeCast, the random-order bottom, the take-and-Remand), and `resolve_stack`, when
    // given, resolves what it put on the stack. Returns the tri-state (hazard R1: a replaced cycle draws
    // nothing, so a caller must not read "no draw" as "no dig").
    DigOutcome PerformDigFull(GameState& state, const std::string& source, bool is_sacrifice,
                              int scry_pin, int fc_pin,
                              const std::function<void(GameState&)>& resolve_stack,
                              std::int32_t pay_split = 0);   // a seed's payment split (ManaPayment.h, Q61)
    // MTG_LANDDRAW_CENSUS's per-dig half (diagnostic only; see LandDrawCensusEndTurn).
    static void LandDrawCensusAfterDig(const GameState& state, bool drew_land, int drawn_num);

    // Tap permanents to pay the cost, updating the available pool in place.
    // for_creature: if false, skip creature-only mana sources (e.g. Ancient Ziggurat).
    // Returns false if the cost cannot be paid (leaves state unchanged on failure).
    // Delegates to the shared TapForCostShared (ManaPayment.cpp, C1 unit 5).
    bool TapForCost(GameState& state, const ManaCost& cost, ManaPool& available,
                    bool for_creature = true);

    // Remove a spell from hand, tap sources to pay, and push a StackEntry.
    // alt_lifegain > 0 casts via an alternative cost (Invigorate / Skyshroud Cutter / Reverent
    // Silence): pay no mana and instead make the opponent gain alt_lifegain life.
    bool CastOwnedSpell(GameState& state, const Action& action);
    void CastSpellFromHand(GameState& state, Card& hand_card, ManaPool& available,
                           int alt_lifegain = 0, std::string tutor_target = "",
                           int chosen_x = 0, int own_targets = 0, int ponder_keep = -1,
                           int crackle_targets = -1,    // -1 = legacy auto-max discount
                           int splice_count = 0,        // Desperate Ritual splice count k (0 = plain)
                           const std::string& chosen_float_color = "", // Apex of Power: searched float colour
                           int enchant_target = 0,      // Aura: searched creature to enchant (0 = none)
                           bool free_cast = false,      // Maelstrom Archangel: spend a banked free cast
                           bool bestow    = false,      // Gnarled Scarhide: cast the AURA (bestow) mode
                           int replicate_count = -1,
                           int convoke_green = 0,       // Chord of Calling: committed convoke taps
                           int convoke_other = 0,       // (reduce the recomputed cost -- lockstep)
                           int phyrexian_life = 0,      // Phyrexian ({G/P}, Birthing Pod): life paid
                           bool evoke = false,          // Evoke (Reveillark): alternate-cost cast;
                                                        // EnterBattlefield self-sacs -> LTB fires
                                                        // in place of pips -- strip the recomputed
                                                        // cost + deduct after payment (lockstep)   // Replicate: extra token copies the PLAN pinned
                                                        // (-1 = not declared -> the greedy-max sink, the
                                                        // autonomous default; >= 0 = make exactly k, the
                                                        // count already priced into this cast's bill)
                                                        // (GameState::free_casts_available) instead of
                                                        // paying mana; falls back to a paid attempt if
                                                        // the bank is empty (stranded marker).
                           bool adventure = false,      // Adventure (Brightcap Badger // Fungus
                                                        // Frolic, CR 715): cast the SPELL half --
                                                        // swap in the adventure face's def, and on
                                                        // resolution the card goes to staged_cards
                                                        // (this engine's castable exile) so the
                                                        // creature half can be cast from there later
                           bool kicked = false,         // Kicker (Saproling Migration, CR 702.33):
                                                        // PAY the kicker -- swap in the "(Kicked)"
                                                        // face, whose cost is printed + kicker
                                                        // (ADDED, CR 601.2b -- the one way this
                                                        // differs from bestow/evoke above, which
                                                        // REPLACE) and whose payload is the kicked
                                                        // clause (four tokens, not two)
                           const CastRiders& riders = CastRiders{});   // the cast's consume-once
                                                        // riders, already TAKEN by the caller
                                                        // (cast_by_name / cast_alt); empty for every
                                                        // caller that arms none (TurnSolver.h)

    // Returns the battlefield index of the first creature the opponent controls, or -1.
    int FindOpponentCreature(const GameState& state) const;

    // Returns the mana cost to pay for this card this turn (spectacle cost if eligible).
    // copies (default 1) = Desperate Ritual splice multiplier (splice_count+1): scales the RAW cost
    // before the single-floor Medallion/Hinata reductions. 1 for every non-spliced cast.
    ManaCost EffectiveCost(const CardDefinition& def, const GameState& state, int copies = 1) const;
};

// THE HUMAN-PLAY COMMIT OF A CHOSEN PLAN UNDER ITS SIDE-CHANNEL ORDER (--cast-order; "*", a bare cast
// list, taps only, or the "**" whole sequence). One body for the commit (AIEngine::TakeTurn applies
// `plan`, reports `errors`, and reports `fallback_message` when the "your order cannot pay" fallback --
// USER 2026-10-08 -- played the plan's own order instead) and for the line VALIDATION (src/main.cpp),
// which previews the commit with `trial_result` and rejects a line whose queued steps cannot be
// applied where they were queued: `errors` (a step the plan cannot match, or could mean two plays),
// `dropped` (casts the applied plan drops) and `failed` (steps that did not happen).
struct HumanCommitPreview
{
    TurnSolver::Plan         plan;              // what the commit applies
    bool                     sequence = false;  // the pin was a "**" whole sequence
    bool                     fallback = false;  // the fallback replaced the human's order
    std::string              fallback_message;  // its history line (what changed, exactly)
    std::vector<std::string> errors;            // "**" steps not matched / ambiguous / unpayable
    bool                     priority_pending = false; // validated prefix awaits an actual priority decision
    bool                     unpayable = false; // "**": the queued order cannot pay -- the commit
                                                // applies NOTHING of the segment (never reorders it)
    std::vector<std::string> dropped;           // trial_result: casts the applied plan drops
    std::vector<std::string> dropped_reasons;   // ...and why, index-aligned (Q37: "X costs {2}{R}; only 1
                                                // mana available"; "" when the drop site gives none)
    std::vector<std::string> failed;            // trial_result: steps that did not happen
};
HumanCommitPreview PrepareHumanCommit(const GameState& state, const TurnSolver::Plan& chosen,
                                      const std::vector<std::string>& ord, bool is_pre_combat_main,
                                      bool trial_result);
