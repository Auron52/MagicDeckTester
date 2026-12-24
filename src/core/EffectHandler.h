#pragma once
#include "GameState.h"
#include "../cards/CardDatabase.h"

// Dispatches resolved stack entries to their template-specific effect handlers.
// Called by GameEngine::ResolveStack after popping each entry.
class EffectHandler
{
public:
    // Execute the effect of a resolved stack entry.
    // Returns false if the spell fizzled (all targets became illegal).
    static bool Resolve(GameState& state, const StackEntry& entry, const CardDefinition& def);

private:
    // The per-template dispatch. Resolve() wraps it so the legend rule -- a STATE-BASED action --
    // runs as soon as the permanent has entered and its ETB effects have run, for EVERY template,
    // rather than being repeated in each resolver (and forgotten in one). See Resolve().
    static bool ResolveImpl(GameState& state, const StackEntry& entry, const CardDefinition& def);

    static void EnterBattlefield(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void MoveToGraveyard(GameState& state, const StackEntry& entry);

    static void ResolveVanillaCreature(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveManaDork(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveDirectDamage(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveCounterSpell(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveRemoval(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveDrawSpell(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveDrawX(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolvePumpSpell(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveDrawUntilNonland(GameState& state, const StackEntry& entry, const CardDefinition& def);

public:
    // ---- Real-stack trigger machinery (BreachingDragonstorm onboarding, 2026-09-03) ----
    // Push a spell's CAST triggers (cascade instances, demonstrate) onto the stack ABOVE the
    // just-pushed spell entry, so they resolve first (CR 601.2i / 603.3b). Called by
    // AIEngine::CastSpellFromHand and by PushFreeCast, so nested free-cast chains fire their
    // own triggers. No-op for every card without a cast-trigger param -> byte-identical.
    // `number` = the cast copy's card number (the spell entry's), stamped on the RIPPLE entries so
    // ResolveRippleTrigger's "directly above its own spell" test can match it; -1 = def.card's.
    static void PushCastTriggers(GameState& state, const CardDefinition& def, int controller, int number = -1);

    // A free cast is a REAL cast (CR 601.2): it increments spells_cast_this_turn, spends the
    // Irencrag budget, fires on-cast triggers/prowess, and pushes the spell's own cast
    // triggers. Returns false if a cast restriction forbids it (caller decides the card's
    // fallback zone). Used by cascade / Breaching Dragonstorm / Creative Technique resolution.
    // `push_triggers` = false defers the free spell's OWN cast triggers to the caller (a ripple reveal casts
    // every taken card first, then pushes their triggers -- CR 603.3: triggers wait for priority).
    // `sac_victim_id` pays a "sacrifice a creature" ADDITIONAL cost (readiness route; 0 = the front class)
    // and `tutor_target` is carried on the spell entry (a ripple free tutor's searched pick).
    // P5: `modal` = the cast's searched modal plan (empty = ResolveModalSpell's unpinned default) and
    // `exile_if_to_graveyard` = Torrential Gearhulk's replacement (StackEntry::exile_if_to_graveyard).
    // E10 (P13): a free targeted burn's TARGET rides `tutor_target` as the hand cast's own "@burn/" pin
    // (EncodeFixedBurnPin) when the caller's plan variant searched it -- the Isochron Scepter copy -- and
    // `scry_pin` carries a burn's own searched scry (Magma Jet; StackEntry::scry_pin). An empty / non-burn
    // token keeps the old front-of-the-menu target (PrepareFixedBurnPin's unpinned default), which the unknown-
    // hit routes (cascade, Breaching Dragonstorm, Creative Technique, ripple, the Cyclone walk) still use: no
    // suite deck's free-cast route can reach a fixed targeted burn spell (P13 audit), so they are inert.
    static bool PushFreeCast(GameState& state, const Card& card, int controller, bool push_triggers = true,
                             int sac_victim_id = 0, const std::string& tutor_target = std::string{},
                             const ModalPlan& modal = ModalPlan{}, bool exile_if_to_graveyard = false,
                             int scry_pin = -1,   // PREMERGE: P5's modal/exile params, then P13 E10's scry_pin
                             bool cast_copy = false);   // P13 Isochron Scepter cast copy

private:
    // Triggered-entry resolution (dispatched from Resolve() on EntryType::Triggered).
    static bool ResolveTriggered(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveCascadeTrigger(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveRippleTrigger(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveEtbExileFreeCast(GameState& state, const StackEntry& entry, const CardDefinition& def);
    // P5 Torrential Gearhulk's recast (TriggerKind::EtbGyFreeCast; pin = entry.tutor_target).
    static void ResolveEtbGyFreeCast(GameState& state, const StackEntry& entry, const CardDefinition& def);
    static void ResolveDemonstrate(GameState& state, const StackEntry& entry, const CardDefinition& def);
    // Creative Technique's payload (shuffle -> reveal until nonland -> exile it -> bottom the
    // rest -> may free-cast). Runs for the original spell AND its demonstrate copy.
    static void ResolveShuffleRevealFreecast(GameState& state, const StackEntry& entry, const CardDefinition& def);
};
