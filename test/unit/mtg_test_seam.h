// Friend of AIEngine (see AIEngine.h): the only sanctioned way for tests to reach the executor's
// private paths. ONE definition, shared by every test TU that needs it (a per-file copy with
// different members would be an ODR violation).
#pragma once

#include "ai/AIEngine.h"
#include "core/GameEngine.h"

#include <string>
#include <tuple>
#include <utility>

struct MtgTestSeam
{
    static int BlindChooseDrawSpell(AIEngine& e, const GameState& s, const StackEntry& entry,
                                    const CardDefinition& def)
    { return e.BlindChooseDrawSpell(s, entry, def, true); }

    // Begin the real upkeep without also advancing draw/main/combat in a fixture.
    static void UpkeepStep(GameEngine& game, GameState& state) { game.UpkeepStep(state); }

    // The executor's greedy land drop (Blood Sun step 4: Fastbond's every-open-drop loop and its no-suicide stop).
    static bool TryPlayLand(AIEngine& e, GameState& s) { return e.TryPlayLand(s); }

    static bool TapForCost(AIEngine& e, GameState& s, const ManaCost& c, ManaPool& avail,
                           bool for_creature)
    { return e.TapForCost(s, c, avail, for_creature); }

    // The executor's hand cast (pays, removes the card, pushes the StackEntry) -- exposed so a test
    // can read what the real executor carries on the stack entry for a given searched axis. Like
    // cast_by_name it TAKES whatever cast riders are armed (SetPendingLandPut below; nothing else
    // arms them here), so a test sees exactly what the real cast entry would.
    static void CastSpellFromHand(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail,
                                  int chosen_x)
    {
        const CastRiders riders = e.m_cast_riders.Take();
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), chosen_x, 0, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, false, false, false, riders);
    }

    // The executor's hand cast carrying Browbeat's PRE-PING sub-decision (CastRiders::browbeat_flip = 1) --
    // exactly what cast_by_name passes for an Action::browbeat_flip variant. Pushes the StackEntry; the caller
    // resolves it (EffectHandler::Resolve -> ResolveDrawSpell -> ResolveDamageInsteadOfDraw's flip).
    static void CastBrowbeatFlipFromHand(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail)
    {
        CastRiders riders = e.m_cast_riders.Take();
        riders.browbeat_flip = 1;
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), 0, 0, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, false, false, false, riders);
    }

    // The executor's hand cast in MORPH FACE-DOWN mode (CastRiders::face_down: 1 = face down, 2 = face down
    // and turned face up at once) -- exactly what cast_by_name passes for a face-down Action. Pushes the
    // StackEntry; the caller resolves it.
    static void CastFaceDownFromHand(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail, int mode)
    {
        CastRiders riders = e.m_cast_riders.Take();
        riders.face_down = static_cast<std::int8_t>(mode);
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), 0, 0, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, false, false, false, riders);
    }

    // The executor's hand cast in EVOKE mode carrying a PITCH rider (Fury's "Evoke--Exile a red card
    // from your hand"): exactly what cast_by_name passes for an evoke Action with pitch_name set (the
    // rider rides CastRiders, evoke rides the positional flag). Pushes the StackEntry; the caller
    // resolves it (EffectHandler::Resolve) to see the enter + evoke sacrifice.
    static void CastEvokeFromHand(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail,
                                  const std::string& pitch_name)
    {
        CastRiders riders = e.m_cast_riders.Take();
        riders.pitch_name = pitch_name;
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), 0, 0, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, /*evoke=*/true, false, false, riders);
    }

    // The executor's hand cast in EMERGE mode (Decimator of the Provinces, Boars I4): CastRiders::emerge with the
    // victim's card m_number in own_targets -- exactly what cast_by_name passes for an Action::emerge variant.
    static void CastEmergeFromHand(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail, int victim)
    {
        CastRiders riders = e.m_cast_riders.Take();
        riders.emerge = true;
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), 0, victim, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, false, false, false, riders);
    }

    // The executor's hand cast with Ilharg's death "may" rider (CastRiders::dies_tuck, Boars I5b item 3), optionally
    // in EMERGE mode off `victim`. Pushes the StackEntry (carrying dies_tuck); the caller resolves it.
    static void CastWithDiesTuck(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail, int dies_tuck,
                                 bool emerge = false, int victim = 0, int legend_keep = 0)
    {
        CastRiders riders = e.m_cast_riders.Take();
        riders.emerge    = emerge;
        riders.dies_tuck = static_cast<std::int8_t>(dies_tuck);
        riders.legend_keep = static_cast<std::int8_t>(legend_keep);   // CR 704.5j keep (Boars I5b item 4)
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), 0, victim, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, false, false, false, riders);
    }

    // The executor's hand cast with the searched draw-target rider (CastRiders::draw_target: Stroke's
    // target player, Unite the Coalition's opponent pick count). Pushes the StackEntry; the caller resolves it.
    static void CastWithDrawTarget(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail, int chosen_x,
                                   int draw_target)
    {
        CastRiders riders = e.m_cast_riders.Take();
        riders.draw_target = draw_target;
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), chosen_x, 0, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, false, false, false, riders);
    }

    // Commit ONE phase plan, so the engine's next TakeTurn for that phase EXECUTES it (the
    // committed-line pop) instead of searching -- the only way a test can hand the real executor a
    // specific plan, e.g. to check it realises a plan exactly as the rollout's ApplyPlan does.
    static void CommitPhasePlan(AIEngine& e, const TurnSolver::Plan& p, bool is_pre_combat)
    {
        TurnSolver::PhasePlan pp;
        pp.is_pre_combat = is_pre_combat;
        pp.plan          = p;
        e.m_committed_line.push_back(pp);
    }

    // Install one native phase independently of the production suffix owner.
    // A copied phase keeps event payload alive through real MainPhase.
    static void CommitObservedNativePhase(AIEngine& e, const TurnSolver::ObservedPhase& phase)
    {
        e.m_observed_native_phase = phase;
        CommitPhasePlan(e, *phase.original_plan, phase.phase.is_pre_combat);
    }
    static long long ObservedNativeNodes(const AIEngine& e) { return e.m_observed_native_nodes; }
    static long long ObservedNativeRejections(const AIEngine& e) { return e.m_observed_native_rejections; }
    static bool HasObservedNativePhase(const AIEngine& e) { return e.m_observed_native_phase.has_value(); }
    static void GeMainPhase(GameEngine& g, GameState& s, bool pre) { g.MainPhase(s, pre); }
    static void GeBeginMainPhase(GameEngine& g, GameState& s, bool pre) { g.BeginMainPhase(s, pre); }

    static void SetPendingObserved(AIEngine& e, TurnSolver::ObservedContinuation observed)
    { e.ClearObservedContinuation(); e.m_pending_observed = std::move(observed); }
    static const TurnSolver::ObservedContinuation& PendingObserved(const AIEngine& e)
    { return e.m_pending_observed; }
    static std::size_t ObservedNext(const AIEngine& e) { return e.m_pending_observed_next; }
    static void SetObservedNext(AIEngine& e, std::size_t next) { e.m_pending_observed_next = next; }
    static long long ObservedNativePhases(const AIEngine& e) { return e.m_observed_native_phases; }
    static bool ObservedTerminalEqual(const AIEngine& e) { return e.m_observed_terminal_equal; }
    static std::size_t CommittedPhases(const AIEngine& e) { return e.m_committed_line.size(); }
    using MainOraclePoint = AIEngine::MainOraclePoint;
    using MainOracleObserver = AIEngine::MainOracleObserver;
    static void SetMainOracle(AIEngine& e, int mode, MainOracleObserver observer = {})
    { e.m_main_singleton_test_mode=mode; e.m_main_oracle_observer=std::move(observer); }
    static auto MainOracleOwners(const AIEngine& e)
    {
        // Full pending cast riders, all future scalar/vector pins, complete
        // committed/observed containers and owner/cursor fields. No keys/menu.
        return std::tuple{e.m_discard_choice_pin,e.m_vial_choice_pin,e.m_atk_release_pin,
            e.m_le_fire_pin,e.m_script_atk_pin,e.m_cast_riders,e.m_last_cast_remanded,
            e.m_exec_post_combat,e.m_tutor_deferred_drop,e.m_draw_deferred_drop,
            e.m_real_drop_this_pass,e.m_committed_line,e.m_pending_observed,
            e.m_pending_observed_next,e.m_observed_native_phase,e.m_observed_awaiting_completion,
            e.m_observed_completion_owner,e.m_observed_terminal_equal};
    }
    static void SeedMainOraclePins(AIEngine& e)
    { e.m_discard_choice_pin=2;e.m_vial_choice_pin=1;e.m_atk_release_pin=0; }
    static UpkeepResponseScriptRef CurrentMainSingleton(const AIEngine& e, const GameState& s, bool pre)
    { return e.CurrentMainSingleton(s, pre); }
    static int RolloutFrom(AIEngine& e, GameState trial, int max_turns, GameEngine::ResumeAt from)
    { return e.RolloutWinTurnFrom(std::move(trial), max_turns, from); }

    // What every plan-execution site does before cast_by_name: arm the land-put credit the cast's
    // variant carries (Action::rock_mana -- Search for Tomorrow hard-cast), a cast rider taken by the
    // next cast entry onto StackEntry::land_put_credit.
    static void SetPendingLandPut(AIEngine& e, const ManaPool& credit) { e.m_cast_riders.land_put = credit; }

    // How many breakpoint continuations TakeTurn's resolve_draw_breakpoint has run on this engine.
    static long long BpResolves(const AIEngine& e) { return e.m_bp_resolves; }

    // The executor's realised dig (cycle from hand / sacrifice-to-draw): the lockstep twin of the
    // rollout dig loop and the human-play DigDraw action. Returns PerformDig's drew-a-land flag.
    static bool PerformDig(AIEngine& e, GameState& s, const std::string& source, bool is_sacrifice)
    { return e.PerformDig(s, source, is_sacrifice); }
    // ...its full form (Unpredictable Cyclone phase 3): the searched pins (Curator's scry j, Cyclone's
    // free-cast choice) and the resolver for what a replaced draw put on the stack. Returns the tri-state.
    static AIEngine::DigOutcome PerformDigFull(AIEngine& e, GameState& s, const std::string& source,
                                               bool is_sacrifice, int scry_pin, int fc_pin,
                                               const std::function<void(GameState&)>& resolve)
    { return e.PerformDigFull(s, source, is_sacrifice, scry_pin, fc_pin, resolve); }
    // The reactive (uncommitted / d0) dig, with an optional cycle seed.
    static bool UseSurplusLandAbilities(AIEngine& e, GameState& s, const std::function<void(GameState&)>& resolve,
                                        int dig_choice, const Action* seed)
    { return e.UseSurplusLandAbilities(s, resolve, dig_choice, seed); }
    // GameEngine's private executor steps (Boars LK: the legend-rule SBA checkpoints).
    static void GeResolveStack(GameEngine& g, GameState& s) { g.ResolveStack(s); }
    static void GeEndStep(GameEngine& g, GameState& s) { g.EndStep(s); }
    static void GeDrawStep(GameEngine& g, GameState& s) { g.DrawStep(s); }
    static bool GeRunQueuedExtraCombats(GameEngine& g, GameState& s) { return g.RunQueuedExtraCombats(s); }
    static void GeCombatPhase(GameEngine& g, GameState& s) { g.CombatPhase(s); }   // EE lock step 2: the float empties
    static void GeCheckSba(GameEngine& g, GameState& s) { g.CheckStateBasedActions(s); }
    // ...and the untap + upkeep (Boars LK3: the next-upkeep legend keep opens at the untap, closes at the upkeep's end).
    static void GeUntapStep(GameEngine& g, GameState& s) { g.UntapStep(s); }
    static void GeUpkeepStep(GameEngine& g, GameState& s) { g.UpkeepStep(s); }
    // EE lock step 4: our end step, cleanup and the opponent's turn (its end-step window), stopping before our untap.
    static void GeRunTurnFromEnd(GameEngine& g, GameState& s) { g.RunTurnFrom(s, GameEngine::ResumeAt::End); }
    static void GeUpkeepStepInTrial(GameEngine& game, AIEngine& ai, GameState& state)
    {
        struct Restore { bool& flag; bool old; ~Restore() { flag = old; } } restore{ai.m_in_rollout,ai.m_in_rollout};
        ai.m_in_rollout = true;
        game.UpkeepStep(state);
    }
    static bool AiDecideUpkeepInTrial(AIEngine& ai, GameState& state)
    {
        struct Restore { bool& flag; bool old; ~Restore() { flag = old; } } restore{ai.m_in_rollout,ai.m_in_rollout};
        ai.m_in_rollout = true;
        return ai.DecideUpkeepResponses(state);
    }
    static int AiRolloutFromCleanup(AIEngine& ai, GameState state, int max_turns)
    { return ai.RolloutWinTurnFrom(std::move(state), max_turns, GameEngine::ResumeAt::Cleanup); }
};
