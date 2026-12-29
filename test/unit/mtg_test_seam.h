// Friend of AIEngine (see AIEngine.h): the only sanctioned way for tests to reach the executor's
// private paths. ONE definition, shared by every test TU that needs it (a per-file copy with
// different members would be an ODR violation).
#pragma once

#include "ai/AIEngine.h"
#include "core/GameEngine.h"

#include <string>

struct MtgTestSeam
{
    // The executor's greedy land drop (Blood Sun step 4: Fastbond's every-open-drop loop and its no-suicide stop).
    static bool TryPlayLand(AIEngine& e, GameState& s) { return e.TryPlayLand(s); }
    // P6: the executor's NAMED land drop (lockstep twin of the rollout's PlayLandByName), with its source zone.
    static bool TryPlaySpecificLand(AIEngine& e, GameState& s, const std::string& name, bool from_top, bool from_gy)
    { return e.TryPlaySpecificLand(s, name, std::string(), std::string(), -1, from_top, from_gy); }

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

    // P12: the executor's hand cast with a PINNED spell-replicate count and its target pin (Shattering Spree) --
    // exactly what cast_by_name passes for an Action with replicate_count k and tutor_target "FV<a>,<b>,...". Pushes
    // the original and its k copies (PushSpellCopies); the caller resolves them.
    static void CastReplicatedFromHand(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail,
                                       const std::string& pin, int replicate_count)
    {
        const CastRiders riders = e.m_cast_riders.Take();
        e.CastSpellFromHand(s, hand_card, avail, 0, pin, 0, 0, -1, -1, 0, std::string(), 0,
                            false, false, replicate_count, 0, 0, 0, false, false, false, riders);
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

    // P4: the executor's hand cast carrying a modal card's searched PLAN (CastRiders::modal) -- exactly what
    // cast_by_name passes for an Action::modal variant. Pushes the StackEntry; the caller resolves it
    // (EffectHandler::Resolve -> ResolveModalSpell, the rollout's apply_one twin).
    static void CastModalFromHand(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail, const ModalPlan& plan)
    {
        CastRiders riders = e.m_cast_riders.Take();
        riders.modal = plan;
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), 0, 0, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, false, false, false, riders);
    }

    // P23: the executor's KICKED hand cast -- exactly what cast_by_name passes for an Action with kicked = true: the
    // cast swaps in KickedFaceFor's face (Cyclonic Rift's "(Overloaded)" face, a kicker card's "(Kicked)" face) for
    // its cost and resolution. Pushes the StackEntry; the caller resolves it.
    static void CastKickedFromHand(AIEngine& e, GameState& s, Card& hand_card, ManaPool& avail, int enchant_target = 0)
    {
        const CastRiders riders = e.m_cast_riders.Take();
        e.CastSpellFromHand(s, hand_card, avail, 0, std::string(), 0, 0, -1, -1, 0, std::string(), enchant_target,
                            false, false, -1, 0, 0, 0, false, false, /*kicked=*/true, riders);
    }

    // P5: the executor's cast carrying an explicit CastRiders set (a graveyard cast's gy_cast_source_id /
    // gy_card_number, a delve count + pick) and a tutor_target (Gearhulk's recast pin, a Snapcaster grant target) --
    // exactly what cast_by_name passes. `card` is the zone copy (hand or graveyard). Pushes the StackEntry.
    static void CastWithRidersForTest(AIEngine& e, GameState& s, Card& card, ManaPool& avail, const CastRiders& r,
                                      const std::string& tutor_target = std::string())
    {
        (void)e.m_cast_riders.Take();
        e.CastSpellFromHand(s, card, avail, 0, tutor_target, 0, 0, -1, -1, 0, std::string(), 0,
                            false, false, -1, 0, 0, 0, false, false, false, r);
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
    // ...with the typecycling find pin (W1-1 C: the seed's tutor_target, the searched find name).
    static AIEngine::DigOutcome PerformDigFull(AIEngine& e, GameState& s, const std::string& source,
                                               bool is_sacrifice, int scry_pin, int fc_pin,
                                               const std::function<void(GameState&)>& resolve,
                                               const std::string& find_pin)
    { return e.PerformDigFull(s, source, is_sacrifice, scry_pin, fc_pin, resolve, /*pay_split=*/0, find_pin); }
    // The reactive (uncommitted / d0) dig, with an optional cycle seed.
    static bool UseSurplusLandAbilities(AIEngine& e, GameState& s, const std::function<void(GameState&)>& resolve,
                                        int dig_choice, const Action* seed)
    { return e.UseSurplusLandAbilities(s, resolve, dig_choice, seed); }
    // GameEngine's private executor steps (Boars LK: the legend-rule SBA checkpoints).
    static void GeResolveStack(GameEngine& g, GameState& s) { g.ResolveStack(s); }
    static void GeEndStep(GameEngine& g, GameState& s) { g.EndStep(s); }
    static void GeCleanupStep(GameEngine& g, GameState& s) { g.CleanupStep(s); }   // P18: the cleanup discard's Monument pin
    // The executor's searched cleanup-discard pin (Plan::discard_choice's executor twin; multi-digit since 2026-12-25).
    static void SetDiscardPin(AIEngine& e, int pin) { e.m_discard_choice_pin = pin; }
    static int  DiscardPin(const AIEngine& e) { return e.m_discard_choice_pin; }
    static void GeCombatPhase(GameEngine& g, GameState& s) { g.CombatPhase(s); }   // EE lock step 2: the float empties
    static void GeCheckSba(GameEngine& g, GameState& s) { g.CheckStateBasedActions(s); }
    // ...and the untap + upkeep (Boars LK3: the next-upkeep legend keep opens at the untap, closes at the upkeep's end).
    static void GeUntapStep(GameEngine& g, GameState& s) { g.UntapStep(s); }
    static void GeUpkeepStep(GameEngine& g, GameState& s) { g.UpkeepStep(s); }
    // EE lock step 4: our end step, cleanup and the opponent's turn (its end-step window), stopping before our untap.
    static void GeRunTurnFromEnd(GameEngine& g, GameState& s) { g.RunTurnFrom(s, GameEngine::ResumeAt::End); }
    // A whole real turn (control-effect injection: a `skip` round and the per-round hooks).
    static void GeRunTurn(GameEngine& g, GameState& s) { g.RunTurn(s); }
    // s9fix-cycgap (MTG_DUEL_GAINED_EXTRA_ROUND): the engine as a lookahead rollout runs it (the duel hook's gate).
    static void AiSetInRollout(AIEngine& e, bool on) { e.m_in_rollout = on; }
};
