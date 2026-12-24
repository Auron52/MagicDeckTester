#pragma once
// THE CAST LOCK (control-deck package P11; docs/design/control-decks-integration-plan.md section 5, the Boros
// Control / orims-chant design). ONE predicate, CastLocked, answers "may player P cast this spell now?" for every
// turn-scoped casting restriction, and every cast route of both worlds asks it:
//   * the enumeration (TurnSolver CollectActions' tail filter: no cast action of a locked player is offered, a sound
//     legality gate, not a prune -- the lands, abilities, the Vial put and "do nothing more" all stay);
//   * the execution-time gates beside the Irencrag "one more spell" budget (casts_remaining_this_turn == 0): the
//     executor's AIEngine::CastSpellFromHand and its graveyard cast, the rollout's apply_one cast;
//   * EVERY "without paying its mana cost" walk, through the shared FreeCastHasLegalTargets (cascade, ripple, the
//     Breaching Dragonstorm / Creative Technique / Unpredictable Cyclone walks, both worlds) and PushFreeCast;
//   * the alternative-timing casts that do not go through a walk: CastOffSuspend (the last time counter: the card
//     stays exiled, CR 702.62), CastFromMadness's offer (declined: the card goes to the graveyard), Garth One-Eye's
//     copy (created, not cast: it ceases to exist, CR 707.12);
//   * the duel windows (DuelRunner BuildWindowMenu / the counter menus / FovPayable): a locked side's SPELL options
//     are dropped (duelresp::DropLockedCasts), its abilities, puts and tax payments stay.
// NOT casts, so never locked: playing a land, mana abilities, activated abilities (equip, loyalty, manlands, Parallax
// Wave), Aether Vial's put, suspending a card from hand (a special action, CR 116.2f), turning a face-down creature
// face up (CR 116.2b), copying a spell (Chain Lightning's copy, CR 707.10).
//
// THE STATE (GameState, end of struct): two per-PLAYER bit masks, bit p = players[p] of THIS state (in a duel side's
// own state the side is player 0; in the active side's state the responder is player 1):
//   all_cast_lock_mask -- "Target player can't cast spells this turn" (Orim's Chant; Oriss, Samite Guardian's
//                         grandeur, P10 calls ApplyCastLock);
//   cant_attack_mask   -- "creatures can't attack this turn" (kicked Orim's Chant: every bit) / "creatures that player
//                         controls can't attack this turn" (Oriss: the target's bit). Read at the declare-attackers
//                         choke point of both worlds (Combat.cpp DeclareAttackerIndices, AIEngine::DeclareAttackers)
//                         and by the attack-damage projections, so a lethal check never counts a combat that cannot
//                         happen.
// Both reset at the untap step of both worlds (GameEngine::UntapStep / TurnSolver's turn advance, lockstep), are
// folded into dominance::Build, BuildSimKeyBase and BuildBreakpointKey when nonzero (they change what is legal), and
// cross the duel's window patch (duel/FcDiagMembers.inc). 0 in every game without a lock card: byte-identical.
// E18: Ranger-Captain of Eos's noncreature lock (GameState::noncreature_cast_lock, WP10d) is a clause of the SAME
// predicate (NoncreatureCastLocked). It used to be only a 99-mana price (ManaPayment CtrlInjectSpellTax), which every
// "without paying its mana cost" route bypassed; the price stays as a mirror for the affordability readers.
//
// DESIGNED FOR THE TIMING LOCK TO COME (W3: Teferi, Time Raveler -- "Each opponent can cast spells only any time they
// could cast a sorcery"): CastWhen says WHEN the cast is being made. Every P11 lock ignores it; W3 adds a per-player
// sorcery-timing mask read here. The free-cast routes already pass CastWhen::DuringResolution (a cast made while a
// spell or ability resolves is never at sorcery timing, so Teferi stops cascade and suspend); the hand-cast sites pass
// the default, which W3 refines to MainPhaseEmptyStack / InstantSpeed at its call sites.
#include "GameState.h"
#include "../cards/CardDatabase.h"

#include <cstdint>

enum class CastWhen : std::uint8_t
{
    Unspecified,           // a hand / graveyard cast (P11 locks do not read the timing; W3 classifies these sites)
    MainPhaseEmptyStack,   // sorcery timing (CR 307.1)
    InstantSpeed,          // any other priority
    DuringResolution,      // a cast instructed by a resolving spell or ability (cascade, suspend, Garth, madness)
};

// Fast path: is any cast lock live in this state? (Every caller tests this first; false in every other game.)
inline bool AnyCastLock(const GameState& s) { return s.all_cast_lock_mask != 0 || s.noncreature_cast_lock; }

// E18 RANGER-CAPTAIN OF EOS's sacrifice ("Your opponents can't cast noncreature spells this turn"; GameState::
// noncreature_cast_lock, duel only): set in the ACTIVE side's state by the other side's response (ai/duel
// OpponentResponses RangerOptions), so the locked player is the active one. `def` is the spell as cast (a face-down
// morph is a creature spell; an adventure half is not). Shared by CastLocked and ManaPayment's pricing mirror
// (CtrlInjectSpellTax), so the two can never disagree.
inline bool NoncreatureCastLocked(const GameState& s, int caster, const CardDefinition& def)
{
    return s.noncreature_cast_lock && caster == s.active_player_index && !def.card.IsCreature();
}

// Is EVERY spell of `caster` locked ("can't cast spells this turn")?
inline bool AllSpellsCastLocked(const GameState& s, int caster)
{
    return caster >= 0 && caster < 2 && ((s.all_cast_lock_mask >> caster) & 1u) != 0;
}

// THE predicate. `def` is the spell as cast (a kicked / face-down / adventure face is fine: the locks read types only).
inline bool CastLocked(const GameState& s, int caster, const CardDefinition& def,
                       CastWhen when = CastWhen::Unspecified)
{
    (void)when;   // W3 (Teferi's sorcery-timing lock) reads it
    return AllSpellsCastLocked(s, caster) || NoncreatureCastLocked(s, caster, def);
}

// The Card form, for a walk that holds the card (a cascade hit): resolves the definition only when a lock is live.
inline bool CastLocked(const GameState& s, int caster, const Card& c, CastWhen when = CastWhen::Unspecified)
{
    if (!AnyCastLock(s)) { return false; }
    if (AllSpellsCastLocked(s, caster)) { return true; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr && CastLocked(s, caster, *d, when);
}

// May `player`'s creatures be declared as attackers this turn?
inline bool CantAttackThisTurn(const GameState& s, int player)
{
    return player >= 0 && player < 2 && ((s.cant_attack_mask >> player) & 1u) != 0;
}

// THE LOCK EFFECT, shared by every source (both worlds, the duel responder's resolve closure, P10's Oriss grandeur):
// `target` can't cast spells for the rest of the turn; `all_no_attack` = "creatures can't attack this turn" (kicked
// Orim's Chant: every player's creatures); `target_no_attack` = "creatures that player controls can't attack this
// turn" (Oriss). Idempotent (a second lock on a locked player changes nothing).
inline void ApplyCastLock(GameState& s, int target, bool all_no_attack, bool target_no_attack)
{
    if (target < 0 || target > 1) { return; }
    s.all_cast_lock_mask = static_cast<std::uint8_t>(s.all_cast_lock_mask | (1u << target));
    if (all_no_attack) { s.cant_attack_mask = static_cast<std::uint8_t>(s.cant_attack_mask | 0x3u); }
    if (target_no_attack) { s.cant_attack_mask = static_cast<std::uint8_t>(s.cant_attack_mask | (1u << target)); }
}

// ORIM'S CHANT'S resolution (CardParams::target_player_cant_cast_spells_this_turn), both worlds: the target is the
// cast's player rider (Action::player_target / StackEntry::player_target / CastRiders::player_target: 0 = the caster
// itself, 1 = its opponent); the kicked face (kicked_base_name set) adds the global no-attack rider.
inline void ResolveTargetPlayerCastLock(GameState& s, int caster, int player_target, const CardDefinition& def)
{
    if (!def.params.target_player_cant_cast_spells_this_turn) { return; }
    const int target = player_target != 0 ? 1 - caster : caster;
    const bool kicked_rider = def.params.kicked_creatures_cant_attack_this_turn && !def.params.kicked_base_name.empty();
    ApplyCastLock(s, target, kicked_rider, false);
}
