#pragma once
// OPPONENT-LOCKDOWN FREE TURNS (USER proposal + rulings 2026-11-21; docs/design/opponent-lockdown-free-turns.md).
// MTG_FREE_TURNS (DEFAULT ON since 2026-11-22) arms two things, both defined here so the two worlds and the deal read ONE
// definition:
//
//   1. THE LOCK CHECK (LockHolds / NoteOpponentTurnEnd), at the END of each passive-opponent regular turn,
//      in BOTH worlds (GameEngine::RunTurnFrom, TurnSolver's SimulateEndAndStartNextTurn -- lockstep). The
//      opponent is LOCKED when EVERY opposing head (2HG: both, each on its own zones -- USER) has
//      (no land on the battlefield) OR (no nonland card in hand; an MDFC counts as the side the hand has fewer
//      of, CountHandSides; under an Iona we control a nonland of her colour does not count -- Wild Pair, USER
//      2026-12-25, CountHandSidesUnderBlock), AND no creature is on the opposing side (the shared board) -- counting a scheduled
//      spawn due with our next turn ONLY when it passes the spawn land requirement (SpawnMayAppear), since
//      that body is the opponent's for the turn that just ended. The decision reads the board as it stands at
//      the END of the opponent's turn (USER 2026-11-22). A locked turn raises GameState::pending_free_turn and the
//      next AdvanceTurnCounter keeps the ROUND (turn_number) where it is: a FREE TURN, accounted like an
//      extra turn (USER 2026-10-26: rounds are the unit of every win turn and window).
//
//   2. THE OPENING-HAND HURDLES (ApplyOpeningHurdles, called right after opponentdeck::Deal), so mana screw
//      or flood cannot trip the lock by itself (USER: "a real hurdle even with mana screw"). They REPLACE,
//      never add (USER: "it would keep the 1 land a turn rhythm"; hand stays 7, library untouched):
//        * SCREW: n < 2 lands (CountHandSides) -> the 2 - n RIGHTMOST nonlands become BASICS, each
//          in the slot it replaces; the displaced cards leave the game.
//        * FLOOD: m < 2 nonlands -> 2 - m lands (the RIGHTMOST -- USER-confirmed 2026-11-22) leave the game and
//          uncastable placeholders take the RIGHT end of the hand (the leftmost-first cleanup sheds real cards
//          first).
//        * BOUNCELAND EXTENSION (USER): afterwards, if NO land in the hand can stay on an empty battlefield (all
//          Karoos / Lake of the Dead), the RIGHTMOST of them becomes a basic.
//      The basic is the list's most common basic (a real basic card; ties -> the first in list order); a list
//      with none gets the basic of the colour its lands produce most (copies x colours, ties WUBRG).
//      MTG_FREE_TURN_HURDLES=0 measures the credit without them.
//
//   3. THE SPAWN LAND REQUIREMENT (SpawnNeedsLand; USER 2026-11-22): a scheduled opponent creature spawn appears
//      only while the opponent controls a land. Own flag, MTG_OPP_SPAWN_NEEDS_LAND (EngineFlags.h).
//
// EVERYTHING IS GATED ON THE DECK'S LOCK TRAIT (RuleArmed: MTG_FREE_TURNS AND GameState::deck_has_free_turn =
// GoldFishRunner::DeckMayLockOpponent; USER 2026-11-22: "if we do it right, there won't be any change to any of
// our existing decks since none lock the board like this"). For a deck without the trait the credit, the hurdles,
// the cleanup floor and the spawn requirement are all inert, so it plays byte-identically to the flag off. The
// trait list must therefore be COMPLETE: a deck it misses gets no free turn at all.
// With MTG_FREE_TURNS off none of it runs: pending_free_turn is never raised, so every game is byte-identical.
#include "GameState.h"
#include "OpponentDeck.h"
#include "SpellEffects.h"   // LandFaceDefOf / PlayableAsLand: the hand rule for an MDFC's land face
#include "GameLogger.h"
#include "../ai/EngineFlags.h"
#include "../cards/CardDatabase.h"
#include <algorithm>
#include <array>
#include <functional>
#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

namespace freeturn {

// The placeholder nonland the flood hurdle deals (registered by CardDatabase: a Sorcery nobody can cast).
inline constexpr const char* kPlaceholderName = "Opponent Placeholder Spell";
// Numbers for hurdle cards, inside each head's band (HeadOfNumber) and clear of the 60-card library.
inline constexpr int kHurdleBasicOffset       = 9000;
inline constexpr int kHurdlePlaceholderOffset = 9100;

// ---- the gate ---------------------------------------------------------------------------------------------

// The rule acts for THIS game: the flag is on and the deck carries the lock trait (stamped per game by
// GoldFishRunner::StampDeckTraits before the deal, so the hurdles can read it).
inline bool RuleArmed(const GameState& state) { return FreeTurnsOn() && state.deck_has_free_turn; }

// ---- the spawn land requirement --------------------------------------------------------------------------

// Does the requirement act in this game? Only on the real-opponent model (a dealt list that plays lands; a
// legacy-replay board never has a land). MTG_OPP_SPAWN_NEEDS_LAND unset -> exactly where the rule is armed.
inline bool SpawnNeedsLand(const GameState& state)
{
    if (!state.opponent_plays_lands || g_play_legacy_opponent_spawn_any) { return false; }
    const int env = OppSpawnNeedsLandEnv();
    return env >= 0 ? env != 0 : RuleArmed(state);
}
// The opponent side controls a land (either head: the spawns go to the shared opposing board). The spawn point is
// the start of OUR turn, so "a land played this turn" by the opponent is one it still controls from its last
// turn; this test covers both halves of the USER's "no lands played or on board".
inline bool OpponentControlsLand(const GameState& state)
{
    for (const Permanent& p : state.battlefield)
    { if (p.controller_index != 0 && p.card.IsLand()) { return true; } }
    return false;
}
// Would a scheduled spawn appear now? Read by both worlds' spawn sites (GameEngine::UntapStep, TurnSolver's
// SimulateEndAndStartNextTurn; lockstep) and by the lock. Nothing changes the opponent's lands between the end of
// its turn and our untap, so the lock's reading and the spawn site's agree.
// The on-the-draw turn-1 spawn needs no special case: on the draw the opponent's turn 0 precedes ours and plays the
// leftmost land of its hand (GameEngine::RunTurnFrom), so at our first untap it controls a land whenever its
// hand held one it could play. A turn-1 spawn is refused only when the opening hand held none (Burn gi434: a 0-land 7) (fourth pass: the deleted
// MTG_OPP_SPAWN_DRAW_T1 lever measured byte-identical in every block of 6,300 trait-deck games).
inline bool SpawnMayAppear(const GameState& state)
{
    return !SpawnNeedsLand(state) || OpponentControlsLand(state);
}

// ---- the lock --------------------------------------------------------------------------------------------

// One head's half of condition 1: it controls no land (its card-number band; tokens included -- a land is a
// land) OR its hand holds no nonland card (opponentdeck::CountHandSides: an MDFC counts as the side the hand has
// fewer of, so it fills an empty side -- {Mountain, Turntimber Symbiosis} holds a nonland; a lone MDFC is a nonland,
// the tie, so an opponent with a land out and a lone MDFC is NOT locked: it would cast the spell side).
// IONA (Wild Pair, USER 2026-12-25: "If that locks them fully, then it is a true lock."): under an Iona we control, a
// nonland hand card of her colour is not castable, so it does not count (opponentdeck::CountHandSidesUnderBlock; a
// blocked spell//land MDFC counts as its land face). With no Iona the mask is 0 and this is CountHandSides exactly.
inline bool HeadLocked(const GameState& state, int head)
{
    bool land = false;
    for (const Permanent& p : state.battlefield)
    {
        if (opponentdeck::HeadControls(p, head) && p.card.IsLand()) { land = true; break; }
    }
    if (!land) { return true; }
    const std::vector<Card>& hand = head == 2 ? state.opponent2_hand : state.players[1].hand;
    return opponentdeck::CountHandSidesUnderBlock(hand, opponentdeck::OpponentCastBlockedMask(state)).nonlands == 0;
}

// Condition 2, on the shared board: no creature controlled by the opponent side, and no scheduled spawn due with
// our next regular turn that will appear (SpawnMayAppear; the schedule keys on the RAW round, GameState::RawRound).
// Such a spawn is the body the opponent fielded in the turn that just ended; one the land requirement stops never
// exists, so it cannot block the lock.
inline bool NoOpposingCreature(const GameState& state)
{
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != 0 && (p.card.IsCreature() || p.is_animated)) { return false; }
    }
    if (state.opponent_spawns != nullptr && SpawnMayAppear(state))
    {
        const int next_raw = state.RawRound() + 1;
        for (const OpponentSpawn& s : *state.opponent_spawns) { if (s.turn == next_raw) { return false; } }
    }
    return true;
}

// SIRE OF INSANITY, the fairness check (MTG_FREE_TURN_SIRE_FAIR, DEFAULT ON; USER 2026-11-22: "The reality is,
// though, that it can lock out some decks and cannot for others."). Sire empties the opponent's hand at EVERY end
// step, ours included, so the hand it meets at the opponent's end step is exactly what the opponent drew or kept
// that turn. If that hand holds a NONLAND PERMANENT card the opponent could have cast with the lands on its battlefield --
// mana value <= its land count and each coloured pip covered by that many lands producing the colour (an X is 0;
// hybrid pips count their first colour, as ManaCost stores them) -- a real opponent could have deployed it:
// that turn's lock does not hold. This intentionally underestimates Sire's
// lockdown of the card and the board (USER 2026-11-22). A CHECK only; the game state is unchanged.
// Head 1 only: Sire's discard reaches the dealt hand of head 1 (PerformEndStepDiscardHands), not head 2's.
inline bool SireDeployablePermanent(const GameState& state)
{
    bool sire = false;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != 0 || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.endstep_each_player_discards_hand) { sire = true; break; }
    }
    if (!sire) { return false; }
    const opponentdeck::HeadMana m = opponentdeck::HeadManaOf(state, 1);
    const std::uint32_t block = opponentdeck::OpponentCastBlockedMask(state);   // Iona: a blocked colour is not castable
    for (const Card& c : state.players[1].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && !d->card.IsLand() && d->card.IsPermanentCard()
            && opponentdeck::CastableWith(d, m) && !opponentdeck::CastBlockedBy(d, block)) { return true; }
    }
    return false;
}
// Both worlds, in the opponent's turn right BEFORE Sire's end-step discard (GameEngine::RunTurnFrom, TurnSolver's
// SimulateEndAndStartNextTurn; lockstep). Assigned every opponent turn, so an opponent extra turn's value never
// reaches the regular turn's check.
inline void NoteSireBeforeDiscard(GameState& state)
{
    if (!RuleArmed(state) || !FreeTurnSireFairOn() || !state.deck_has_demon_triggers) { return; }
    state.sire_lock_veto = SireDeployablePermanent(state);
}

// The whole rule. Only the real-opponent model qualifies (a dealt list that plays lands); a legacy replay's
// three-placeholder board never locks.
inline bool LockHolds(const GameState& state)
{
    if (!state.opponent_plays_lands || state.opponent_decked || OpponentHasLost(state)) { return false; }
    if (state.sire_lock_veto) { return false; }   // MTG_FREE_TURN_SIRE_FAIR: it could have deployed a nonland permanent
    if (state.annihilator_lock_veto && state.opponent_played_land_this_turn)
    { return false; }   // MTG_FREE_TURN_ANNIHILATOR_FAIR: land-play turns only (USER 2026-11-22)
    if (!HeadLocked(state, 1)) { return false; }
    if (opponentdeck::HasSecondHead(state) && !HeadLocked(state, 2)) { return false; }
    return NoOpposingCreature(state);
}

// Called by both worlds right after the opponent's REGULAR turn (the one before our next regular turn; not one
// before our extra turn, which the opponent does not get). Raises pending_free_turn when the lock holds.
inline void NoteOpponentTurnEnd(GameState& state)
{
    if (!RuleArmed(state)) { return; }
    state.pending_free_turn = LockHolds(state);
    state.sire_lock_veto = false;
    state.annihilator_lock_veto = false;
}

// ---- the hurdles -----------------------------------------------------------------------------------------

// A land card whose land face can stay on an empty battlefield: not a Karoo (it would return itself) and not
// Lake of the Dead (no Swamp to sacrifice, so it goes to the graveyard).
inline bool LandStaysAlone(const CardDefinition* def)
{
    const CardDefinition* face = LandFaceDefOf(def);
    if (face == nullptr) { return false; }
    return !face->params.etb_bounce_land && face->params.etb_replace_sacrifice_land_subtype.empty();
}

// ---- the flicker-target LOCK CARVE-OUT (USER 2026-12-19, Flicker perf 3) ---------------------------------------
//
// USER, verbatim: "If the slime can get the extra turn that might be an actual use case for flickering Reflector Mage
// to remove any tokens from the opponent." and "And similarily that would be an exception to the bounce from Aether
// Channeler. However, I don't think we should enable this often." So a removal that the flicker-target tier prune
// (DecisionProvider::FlickerTargetTier) or Aether Channeler's bounce restriction would drop is admitted ONLY when,
// after it, the lock would hold at the next check given the state NOW -- not when it merely makes progress:
//   * the removal is needed and enough: 1 <= the opponent side's creatures <= `remove_creatures` when it removes
//     creatures, 1 <= its lands <= `remove_lands` when it removes lands, and the other kind is already 0;
//   * the "no land" half then holds through its coming turn as far as the state shows: no land (or MDFC) in any
//     opposing head's hand to drop (only its unknown draw can still break it); the "no nonland" half is not used;
//   * no scheduled spawn will appear before the check (with no land left, SpawnNeedsLand stops every one).
// Armed only for a lock-trait deck (RuleArmed).
inline bool LockCompletedByRemoval(const GameState& state, int remove_creatures, int remove_lands)
{
    if (!RuleArmed(state) || !state.opponent_plays_lands || state.opponent_decked) { return false; }
    int lands = 0, creatures = 0;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index == 0) { continue; }
        if (p.card.IsLand()) { ++lands; }
        if (p.card.IsCreature() || p.is_animated) { ++creatures; }
    }
    if (lands > remove_lands || creatures > remove_creatures) { return false; }
    if (!((remove_creatures > 0 && creatures > 0) || (remove_lands > 0 && lands > 0))) { return false; }
    auto hand_has_land = [](const std::vector<Card>& hand)
    {
        for (const Card& c : hand)
        {
            if (opponentdeck::HandCardIsLandFront(c)) { return true; }
            if (opponentdeck::IsSpellLandMdfc(CardDatabase::Instance().LookupCached(c))) { return true; }
        }
        return false;
    };
    if (hand_has_land(state.players[1].hand)) { return false; }
    if (opponentdeck::HasSecondHead(state) && hand_has_land(state.opponent2_hand)) { return false; }
    if (state.opponent_spawns != nullptr && !SpawnNeedsLand(state))
    {
        const int next_raw = state.RawRound() + 1;
        for (const OpponentSpawn& sp : *state.opponent_spawns) { if (sp.turn == next_raw) { return false; } }
    }
    return true;
}
// ---- the round + 1 stand-down, narrowed to a REACHABLE lock (MTG_FREE_TURN_REACH) -------------------------------
//
// A lock-trait deck's next turn may share this round (a free turn), so the turn-edge prunes that assume "the next turn
// is round + 1" stand down for it (NextTurnMayShareRound below; TurnSolver's edge folds, edge tail elision, winless
// certificate, FSL edge no-reach, go-off dominance). Standing down where NO free turn can follow is wasted search:
// with the one-land removals in the trait (USER 2b) Sea Creatures paid +26% search units, Prevent Damage and Landfall
// Elementals more, for zero free turns. MTG_FREE_TURN_REACH (DEFAULT ON; =0 stands down for every node of a trait
// deck, as before) stands down only where the lock is REACHABLE from the node.
//
// THE CERTIFICATE (sound under the engine's opponent model; checked by MTG_FREE_TURN_REACH_AUDIT, below). It applies
// only to a deck whose cards cannot touch the opponent's hand or library (GameState::deck_free_turn_hand_intact,
// GoldFishRunner::DeckLockNeedsLandStrip: no Worldfire, no Sire of Insanity, no annihilator, no opponent-target loot,
// no mill / forced draw), i.e. the decks whose only lock cards are single-target land removals. For those the
// opponent's hand changes only by its own draws (appended at the RIGHT end), its land drop and its cleanup. A head
// holding, in hand,
//   (a) a "sure land": a real land (front face) that stays alone (not a Karoo, not Lake of the Dead) and is not a
//       fetchland, with no fetchland to its LEFT -- the drop policy (opponentdeck::OpponentLandDropIndex) takes the
//       leftmost non-wasted real land, and every real non-fetch land it could take instead leaves a land behind
//       (a Karoo is taken only with another land in play and keeps itself; a Lake only with a Swamp, which it
//       replaces; a legendary copy is "wasted" only while its twin is in play) -- and
//   (b) a plain nonland (not an MDFC; the flood hurdle's placeholder counts, as in CountHandSides),
// ends its coming turn controlling a land AND holding a nonland, whatever the rest of OUR turn does: our removals
// act on the battlefield, which its land drop refills, and its cleanup never sheds the last nonland while it holds
// lands (CleanupShedIndex sheds the MORE COMMON kind). Such a head is not locked (HeadLocked), and the lock needs
// EVERY head, so no free turn can follow this turn. A board with no real opponent never locks (LockHolds).
// The narrowing removes no line at any budget: it skips exactly the stand-downs a free turn cannot use.
inline bool FreeTurnReachOn()
{
    static const bool on = EnvOn("MTG_FREE_TURN_REACH", true);   // DEFAULT ON; =0 -> stand down for every node
    return heurarm::Flag(heurarm::FREE_TURN_REACH, on);           // per-job arm (one pooled A/B batch)
}
inline bool OpponentFetchLand(const CardDefinition* def)
{
    return def != nullptr && (!def->params.fetch_land_types.empty() || def->params.land_search_activation_sacrifice_self);
}
// Condition (a) AND (b) for one head's hand. `block` (IONA, Wild Pair): a nonland of a colour the deck may block this
// game (opponentdeck::OpponentCastMayBlockMask -- the pick whenever the deck HOLDS an Iona, on the battlefield or not:
// one cast later this turn blocks it by the end of the opponent's turn) is no evidence for (b): HeadLocked would not
// count it. A blocked card is still not a land, so it never supplies (a). 0 = every plain nonland counts, as before.
inline bool HeadHoldsSureLandAndNonland(const std::vector<Card>& hand, std::uint32_t block = 0)
{
    bool fetch_left = false, sure_land = false, nonland = false;
    for (const Card& c : hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (opponentdeck::IsSpellLandMdfc(d)) { continue; }   // either side: no claim from it
        if (!opponentdeck::HandCardIsLandFront(c))
        {
            if (!opponentdeck::CastBlockedBy(d, block)) { nonland = true; }
            continue;
        }
        if (d == nullptr) { return false; }   // an unknown land: no claim
        if (OpponentFetchLand(d)) { fetch_left = true; continue; }
        if (!fetch_left && LandStaysAlone(d)) { sure_land = true; }
    }
    return sure_land && nonland;
}
// May a free turn follow the turn being searched at this node? TRUE (stand down) unless the certificate holds.
inline bool FreeTurnMayFollow(const GameState& state)
{
    if (!FreeTurnReachOn()) { return true; }
    // A deck whose cards reach the opponent's hand (Mind Sludge, Hymn, ...) cannot use the hand-reading certificate
    // below. Its provider may PROVE the lock unreachable from this node instead (DecisionProvider::
    // OpponentLockUnreachableThisTurn; generic = false = stand down, as before). Last Stand, 2026-12-24: without it
    // every turn-edge prune stood down at every node, and 74% of a slow game's units sat on slack-0 rollout turns
    // whose kill-only identity was off for that reason alone.
    if (!state.deck_free_turn_hand_intact) { return !ResolveProvider(state).OpponentLockUnreachableThisTurn(state); }
    if (!state.opponent_plays_lands || state.opponent_decked) { return false; }   // LockHolds is false for good
    const std::uint32_t block = opponentdeck::OpponentCastMayBlockMask(state);    // Iona (0 for every other deck)
    if (HeadHoldsSureLandAndNonland(state.players[1].hand, block)) { return false; }
    if (opponentdeck::HasSecondHead(state) && HeadHoldsSureLandAndNonland(state.opponent2_hand, block)) { return false; }
    return true;
}
// THE AFTER-TURN LAND-COUNT CERTIFICATE (MTG_FREE_TURN_ENDSTEP_CERT, DEFAULT ON; Flicker perf 15, 2026-12-21). Read on
// the state that has finished our main phases and combat -- a kill-only candidate's skip site, the rollout's cutoff-turn
// crossing -- where only our END STEP is left before the opponent's turn. For a deck whose every lock card strips lands
// through an ENTER trigger (deck_free_turn_etb_strip_only: Acidic Slime; Venser's emblem refused below) and cannot touch
// the opponent's hand (deck_free_turn_hand_intact), the opponent can lose a land before its lock check only when an
// object of ours ENTERS in that end step: an end-step blink returns one object per trigger (SnapshotEndStepBlinks: one
// trigger per blinker we control), Venser's delayed returns put back one card each (exiled_until_end_step). Each entry
// of a land destroyer destroys at most EnterTriggerCount targets (1 + the creature-ETB doublers -- those we control
// plus any among the returning cards, which can enter first). So the end step destroys at most
//     D = (1 + doublers) x (blinkers + returns)   when a land destroyer is on our side or returning, else 0.
// A head that ends our turn holding MORE than D lands that cannot leave it on its own turn (any land but a fetch; a
// Karoo or Lake of the Dead replaces what it takes), and holding a nonland in hand (our end step cannot touch the hand,
// its draw only appends, its cleanup never sheds the last nonland while lands are held -- the hand certificate's
// argument), ends its coming turn controlling a land and holding a nonland: not locked (HeadLocked), and the lock needs
// EVERY head. No free turn can follow. Removes no line at any budget: it only lets the kill-only identity and the
// cutoff-turn crossing run where a free turn provably cannot share the round. MTG_FREE_TURN_REACH_AUDIT checks the
// claim in play (after_turn UNSOUND must read 0).
inline bool FreeTurnEndStepCertOn()
{
    static const bool on = EnvOn("MTG_FREE_TURN_ENDSTEP_CERT", true);
    return heurarm::Flag(heurarm::FREE_TURN_ENDSTEP_CERT, on);
}
// True when the certificate can be read for this deck (a turn-start gate may then defer to the after-turn read).
inline bool AfterTurnCertArmed(const GameState& state)
{
    return state.deck_free_turn_etb_strip_only && FreeTurnReachOn() && FreeTurnEndStepCertOn();
}
// D above: an upper bound on the lands our coming end step can destroy.
inline int EndStepLandStripBound(const GameState& state)
{
    const int me = state.active_player_index;
    int blinkers = 0, doublers = 0;
    bool destroyer = false;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (d->params.endstep_blink_target != 0) { ++blinkers; }
        if (d->params.enter_trigger_doubler_mask != 0) { ++doublers; }
        if (d->params.etb_destroy_artifact_enchantment_land) { destroyer = true; }
    }
    const int returns = static_cast<int>(state.exiled_until_end_step.size());
    for (const GameState::EndStepReturn& r : state.exiled_until_end_step)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(r.card);
        if (d == nullptr) { return 1 << 20; }   // an unknown card: no claim
        if (d->params.enter_trigger_doubler_mask != 0) { ++doublers; }
        if (d->params.etb_destroy_artifact_enchantment_land) { destroyer = true; }
    }
    return destroyer ? (1 + doublers) * (blinkers + returns) : 0;
}
// May a free turn follow, read AFTER our main phases and combat? TRUE (stand down) unless the hand certificate or the
// land-count certificate holds.
inline bool FreeTurnMayFollowAfterTurn(const GameState& state)
{
    if (!FreeTurnMayFollow(state)) { return false; }
    if (!AfterTurnCertArmed(state)) { return true; }
    if (state.players[0].emblem_spell_cast_exile != 0) { return true; }   // a cast can exile at any time
    const int bound = EndStepLandStripBound(state);
    auto head_holds = [&](int head) {
        const std::vector<Card>& hand = head == 2 ? state.opponent2_hand : state.players[1].hand;
        if (opponentdeck::CountHandSides(hand).nonlands == 0) { return false; }
        int lands = 0;
        for (const Permanent& p : state.battlefield)
        {
            if (!opponentdeck::HeadControls(p, head) || !p.card.IsLand()) { continue; }
            if (OpponentFetchLand(CardDatabase::Instance().LookupCached(p.card))) { continue; }
            if (++lands > bound) { return true; }
        }
        return false;
    };
    if (head_holds(1)) { return false; }
    if (opponentdeck::HasSecondHead(state) && head_holds(2)) { return false; }
    return true;
}

// THE WHOLE-TURN LAND-STRIP BOUND (Flicker perf 16; the kill-only turn's winless certificate, TurnSolver KoWinlessCert).
// The after-turn certificate above read at the START of a turn, before main 1: an upper bound on the lands the REST of
// our turn (main phases, combat, end step) can strip, for a deck the after-turn certificate serves (AfterTurnCertArmed:
// every land strip is an etb_destroy_artifact_enchantment_land ENTRY, Venser's emblem refused by the caller). Every
// destroyer entry destroys at most (1 + doublers) lands, and an entry is
//   * a destroyer CAST (one mana value each, from the hand, the battlefield -- a bounce puts one back in hand -- or the
//     library when the hand holds a card that can draw: an ETB draw or cycling),
//   * a destroyer RETURN at the end step (exiled_until_end_step), or
//   * a destroyer BLINK RE-ENTRY: one per end-step blinker trigger and one per blink loyalty activation (Venser's +2
//     returns at the end step), each needing a destroyer on the battlefield to target.
// The doublers on the battlefield, returning, or cast. Casts share `mana` (an upper bound on what the turn can spend);
// the blinker/doubler count is bounded by copies accessible, while destroyers and walkers may be bounced and recast.
// Enumerating the destroyer / doubler / walker cast counts and
// spending the rest on the cheapest blinker gives the bound; every term over-counts (a cast's mana is the cheapest
// copy's, a blinker trigger is counted whether or not it targets a destroyer), so it is an upper bound.
inline int TurnLandStripBound(const GameState& state, int mana)
{
    const int me = state.active_player_index;
    constexpr int kInf = 1 << 20;
    int d_bf = 0, p_bf = 0, b_bf = 0, v_bf = 0, r0 = 0;
    auto is_walker_blink = [](const CardDefinition* d) {
        for (const CardParams::LoyaltyAbilityParam& a : d->params.loyalty_abilities)
        { if (a.effect == "blink_own_permanent_until_end_step") { return true; } }
        return false;
    };
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (d->params.etb_destroy_artifact_enchantment_land) { ++d_bf; }
        if (d->params.enter_trigger_doubler_mask != 0) { ++p_bf; }
        if (d->params.endstep_blink_target != 0) { ++b_bf; }
        if (is_walker_blink(d)) { ++v_bf; }
    }
    for (const GameState::EndStepReturn& r : state.exiled_until_end_step)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(r.card);
        if (d == nullptr) { return kInf; }
        if (d->params.etb_destroy_artifact_enchantment_land) { ++r0; }
        if (d->params.enter_trigger_doubler_mask != 0) { ++p_bf; }
        if (d->params.endstep_blink_target != 0) { ++b_bf; }
    }
    // Castable copies and their cheapest mana value: the hand, plus the library when the hand can draw.
    const std::vector<Card>& hand = state.players[me].hand;
    bool draws = false;
    for (const Card& c : hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { return kInf; }
        if (d->params.etb_self_draw > 0 || d->params.etb_choose_draw > 0 || d->params.cycling_cost.has_value())
        { draws = true; break; }
    }
    int n_d = d_bf, n_p = 0, n_b = 0, n_v = 0;
    int mv_d = kInf, mv_p = kInf, mv_b = kInf, mv_v = kInf;
    auto scan = [&](const std::vector<Card>& zone) {
        for (const Card& c : zone)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || d->card.IsLand()) { continue; }
            const int mv = d->card.m_mana_cost.ManaValue();
            if (d->params.etb_destroy_artifact_enchantment_land) { ++n_d; mv_d = std::min(mv_d, mv); }
            if (d->params.enter_trigger_doubler_mask != 0) { ++n_p; mv_p = std::min(mv_p, mv); }
            if (d->params.endstep_blink_target != 0) { ++n_b; mv_b = std::min(mv_b, mv); }
            if (is_walker_blink(d)) { ++n_v; mv_v = std::min(mv_v, mv); }
        }
    };
    scan(hand);
    if (draws)   // a drawn copy: unbounded count, priced at the deck's cheapest of its class (never reads the library)
    {
        auto lib = [&](int i, int& n, int& mv) {
            if (state.deck_strip_mv[i] == 255) { return; }
            n = kInf; mv = std::min(mv, static_cast<int>(state.deck_strip_mv[i]));
        };
        lib(0, n_d, mv_d); lib(1, n_p, mv_p); lib(2, n_b, mv_b); lib(3, n_v, mv_v);
    }
    if (d_bf > 0)   // a destroyer on the battlefield can be bounced and cast again: its own mana value
    {
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != me || p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d != nullptr && d->params.etb_destroy_artifact_enchantment_land)
            { mv_d = std::min(mv_d, d->card.m_mana_cost.ManaValue()); }
        }
    }
    if (v_bf > 0)
    {
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != me || p.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d != nullptr && is_walker_blink(d))
            { mv_v = std::min(mv_v, d->card.m_mana_cost.ManaValue()); }
        }
    }
    // An ETB bounce can return and recast the same destroyer or walker repeatedly. Physical-copy
    // counts are not a cast bound; the mana price is the bound for these two classes.
    if (n_d > 0) { n_d = kInf; }
    if (n_v > 0 || v_bf > 0) { n_v = kInf; }
    // A zero-cost copy of a class could be cast without limit: no bound (the caller stands down).
    if ((n_d > d_bf && mv_d <= 0) || (n_p > 0 && mv_p <= 0) || (n_b > 0 && mv_b <= 0) || (n_v > 0 && mv_v <= 0))
    { return kInf; }
    auto cap = [](int n, int m, int mv) { return mv >= kInf ? 0 : std::min(n, m / std::max(1, mv)); };
    mana = std::max(0, mana);
    int best = 0;
    for (int d = 0; d <= cap(n_d, mana, mv_d); ++d)
    {
        const int m1 = mana - (d > 0 ? d * mv_d : 0);
        for (int p = 0; p <= cap(n_p, m1, mv_p); ++p)
        {
            const int m2 = m1 - (p > 0 ? p * mv_p : 0);
            for (int v = 0; v <= cap(n_v, m2, mv_v); ++v)
            {
                const int m3 = m2 - (v > 0 ? v * mv_v : 0);
                const int b = cap(n_b, m3, mv_b);
                const int entries = r0 + d + ((d_bf + d + r0 > 0) ? (b_bf + b + v_bf + v) : 0);
                best = std::max(best, (1 + p_bf + p) * entries);
            }
        }
    }
    return best;
}
// May a free turn follow the turn that STARTS at `state` (read before main 1)? TRUE (stand down) unless the hand
// certificate holds, or the after-turn certificate's argument holds with the whole-turn bound: every opposing head that
// controls more non-fetch lands than TurnLandStripBound and holds a nonland ends its coming turn unlocked (see the
// after-turn certificate). `mana` = an upper bound on the mana the turn can spend.
inline bool FreeTurnMayFollowThisTurn(const GameState& state, int mana)
{
    if (!FreeTurnMayFollow(state)) { return false; }
    if (!AfterTurnCertArmed(state)) { return true; }
    // The bound counts only the entry routes of the AUDITED pool (casts, end-step blinkers, blink walkers, returns): a
    // deck holding any other blink (an instant flicker, an activated blink) is not audited, so it stands down.
    if (!state.deck_postcombat_cannot_kill) { return true; }
    if (state.players[state.active_player_index].emblem_spell_cast_exile != 0) { return true; }
    const int bound = TurnLandStripBound(state, mana);
    auto head_holds = [&](int head) {
        const std::vector<Card>& hand = head == 2 ? state.opponent2_hand : state.players[1].hand;
        if (opponentdeck::CountHandSides(hand).nonlands == 0) { return false; }
        int lands = 0;
        for (const Permanent& p : state.battlefield)
        {
            if (!opponentdeck::HeadControls(p, head) || !p.card.IsLand()) { continue; }
            if (OpponentFetchLand(CardDatabase::Instance().LookupCached(p.card))) { continue; }
            if (++lands > bound) { return true; }
        }
        return false;
    };
    if (head_holds(1)) { return false; }
    if (opponentdeck::HasSecondHead(state) && head_holds(2)) { return false; }
    return true;
}

// The turn-edge prunes' gate: a following turn may share this turn's ROUND -- an extra turn, or a free turn that is
// reachable from here. Identical to deck_has_extra_turn for every deck without the lock trait.
inline bool NextTurnMayShareRound(const GameState& state)
{
    return state.deck_has_extra_turn || (state.deck_has_free_turn && FreeTurnMayFollow(state));
}

// ---- "IS THE LOCK REACHABLE THIS TURN?" (Planeswalkers batch E, USER rulings 15 / 16, 2026-12-26) ---------------------
//
// The USER, on the opponent-side creature removal of Chandra Nalaar -X, Sorin, Grim Nemesis -X and Vraska the Unseen -3
// and on Jace, the Mind Sculptor +2 at the opponent: "I would normally prune those because they are insignificant compared
// to using the ultimate, but I guess we can detect if we are getting close and use them on that turn." / "it seems better to
// prune, though I agree that keeping them locked out is worth trying if they are locked or getting locked this turn." So a
// PROVIDER prune (PlaneswalkersProvider) drops them on every turn where this predicate is FALSE.
//
// CONTRACT (the direction that matters): FALSE only when NO line of the rest of the current turn can end the opponent's
// coming regular turn with the lock holding (LockHolds). TRUE whenever that cannot be proven -- it is an UPPER BOUND on what
// our turn can strip, so the prune only ever fires where the USER called the abilities insignificant (no lock this turn).
// It says nothing about LATER turns: the USER's ruling prunes the setup value of these abilities for a lock on a later turn.
//
// THE BOUND. The lock needs, at the end of the opponent's turn, every head (2HG: both) with (no land on the battlefield OR
// no nonland card in hand) AND no creature on the opposing side. FALSE is returned when ANY of these is certain:
//   (0) the rule cannot credit a lock at all: not armed (RuleArmed), no real opponent, the opponent decked or lost.
//   (1) some head stays unlocked: it holds, after any k of our hand-stripping activations (k = the bound below; each
//       counted as taking ANY one card, an over-count), a "sure land" and a plain nonland (the reachable-lock certificate's
//       FreeTurnMayFollow argument, counted: a removal never adds a fetch to the left of a sure land), so it drops the land
//       and keeps the nonland whatever else our turn does; OR it can be stripped neither of every battlefield land (the
//       land-strip capacity < its lands; its land drop and draw are IGNORED -- an over-count of the lock) nor of every
//       nonland card in hand (the hand-strip capacity < its nonlands; its draw ignored).
//   (2) the creature condition cannot be met: the creature-removal capacity < the creatures on the opposing side now (a
//       spawn due later is IGNORED -- an over-count of the lock).
// CAPACITIES, summed over every loyalty activation still available this turn -- each of our walkers on the battlefield that
// has not activated (its abilities payable at its loyalty), plus walkers CAST this turn from hand or library (the library
// counted as fully reachable: digs and draws), at most n_cast of them, n_cast = the most castable within the turn's mana
// bound M (cheapest first), each at the largest entry loyalty Doubling Season could give it (every Season on the battlefield
// or in hand / library). Oath of Liliana's ETB edict counts as one creature removal per copy in ANY zone (Teferi -3 can
// re-buy one). Every activation is counted in all three capacities at once (one activation does one of them -- an over-count).
// Per effect (LockStripCaps): one land (Karn -3, Bolas +3, Bolas Dragon-God +1), every land (Ajani -7), seven permanents
// (Bolas -9, also seven hand cards), all lands but one (Liliana -6: the opponent keeps a mixed pile or the pile with more
// lands, ruling 13, so a kept pile always holds a land); one hand card (Karn +4, Liliana +1, Dragon-God +1), the whole hand
// (Jace -12); one creature (every single-target removal, steal, bounce or edict; Ajani / Ral -2 counted although never
// enumerated at a creature), every creature (Chandra -8, Elspeth -3, Liliana -6).
// M = LooseManaCeiling (floating + every untapped mana permanent) + 2 for a land drop + 2 per Ral Zarek +1 that could act.
// CLOSED WORLD, FAIL-CLOSED: TRUE whenever the reachable cards hold anything this bound does not model -- an unclassified
// loyalty effect, an ability-borrowing walker (Dragon-God: it may copy any lender), a nonland non-walker card that is not
// Doubling Season / Oath of Nissa / Oath of Liliana / a haste-free mana creature (anything that could add mana, haste or a
// strip effect this turn), a card with one of the lock-trait strip params, an extra turn queued, or an extra-turn ability
// that could act this turn (another of OUR turns before the opponent's would multiply every capacity).
// Unit tests: test/unit/test_planeswalkers_batch_e.cpp.
struct LockStripCaps { int land = 0; bool land_all_but_one = false; int hand = 0; int creature = 0; bool wild = false; };
inline constexpr int kLockStripAll = 1000;
inline LockStripCaps LockStripCapsOf(const std::string& e, int amount)
{
    LockStripCaps c;
    if (e == "exile_target_permanent")                       { c.land = 1; c.creature = 1; }
    else if (e == "destroy_target_noncreature_permanent")    { c.land = 1; }
    else if (e == "draw_then_opponents_exile_hand_or_permanent") { c.land = 1; c.hand = 1; c.creature = 1; }
    else if (e == "destroy_all_lands_target_player")         { c.land = kLockStripAll; }
    else if (e == "damage_target_player_discard_sacrifice")
    { const int n = std::max(1, amount); c.land = n; c.hand = n; c.creature = n; }
    else if (e == "separate_piles_target_player_sacrifices") { c.land_all_but_one = true; c.creature = kLockStripAll; }
    else if (e == "target_player_exiles_hand_card" || e == "each_player_discards_one") { c.hand = 1; }
    else if (e == "exile_library_shuffle_hand_in")           { c.hand = kLockStripAll; }
    else if (e == "damage_x_target_creature" || e == "damage_x_creature_or_walker_gain_life"
             || e == "destroy_target_nonland_permanent" || e == "bounce_target_creature"
             || e == "exile_target_nonland_permanent_mv_le" || e == "target_player_sacrifices_creature"
             || e == "gain_control_target_creature" || e == "bounce_up_to_one_art_cre_ench_draw"
             || e == "destroy_target_creature_or_planeswalker" || e == "damage_any_target_gain_life"
             || e == "damage_any_target")                    { c.creature = 1; }
    else if (e == "destroy_creatures_power_ge" || e == "damage_target_player_and_creatures") { c.creature = kLockStripAll; }
    else if (e == "loyalty_only" || e == "plant_token_01" || e == "counter_each_own_creature" || e == "gain_draw_per_land"
             || e == "soldier_tokens_11" || e == "emblem_team_pump" || e == "reveal_top_to_hand_opp_loses_mv"
             || e == "vampire_knight_tokens_highest_life" || e == "assassin_tokens"
             || e == "exile_from_single_graveyard_gain_if_creature" || e == "damage_target_player_owned_exile_gain"
             || e == "look_top_target_player_may_bottom" || e == "draw_put_back_from_hand" || e == "damage_target_player"
             || e == "dig_noncreature_nonland_bottom_random" || e == "untap_own_mana_permanent"
             || e == "restart_game_unmodelled" || e == "opponents_without_legend_creature_or_walker_lose"
             || e == "food_token" || e == "elk_transform" || e == "animate_self_typed" || e == "knight_ally_token_22"
             || e == "beast_token_33" || e == "draw_greatest_power" || e == "wurm_tokens_per_land") {}
    else { c.wild = true; }   // extra_turns_coin_flips and anything unclassified: no claim
    return c;
}
// One walker activation's capacities at loyalty `loyalty` (the max over its payable abilities, per capacity).
inline LockStripCaps LockStripCapsOfWalker(const CardDefinition& d, int loyalty)
{
    LockStripCaps out;
    if (BorrowsLoyaltyAbilities(&d)) { out.wild = true; return out; }
    for (const CardParams::LoyaltyAbilityParam& ab : d.params.loyalty_abilities)
    {
        if (LoyaltyEffectHasXCost(ab.effect) ? loyalty < 1 : (ab.delta < 0 && loyalty < -ab.delta)) { continue; }
        const LockStripCaps c = LockStripCapsOf(ab.effect, ab.amount);
        out.wild = out.wild || c.wild;
        out.land = std::max(out.land, c.land);
        out.land_all_but_one = out.land_all_but_one || c.land_all_but_one;
        out.hand = std::max(out.hand, c.hand);
        out.creature = std::max(out.creature, c.creature);
    }
    return out;
}
// The lock-trait strip params of a non-loyalty card (GoldFishRunner::DeckMayLockOpponent's param list, plus Sire of
// Insanity whatever MTG_FREE_TURN_SIRE says): the bound does not model them.
inline bool LockStripParamCard(const CardParams& p)
{
    return p.exile_all_permanents_hands_graveyards || p.annihilator > 0 || p.endstep_each_player_discards_hand
        || p.etb_destroy_artifact_enchantment_land || p.sac_outlet_destroy_nonbasic_land
        || p.saga_ch3_gain_control_opp_permanent || p.cast_trigger_destroy_target_permanents > 0;
}
// Condition (1)'s counted certificate for one head's hand: the sure lands and plain nonlands HeadHoldsSureLandAndNonland
// reads (same rules); false when the hand holds a land the database does not know (no claim).
inline bool CountSureLandsAndNonlands(const std::vector<Card>& hand, int& sure, int& plain)
{
    sure = plain = 0;
    bool fetch_left = false;
    for (const Card& c : hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (opponentdeck::IsSpellLandMdfc(d)) { continue; }
        if (!opponentdeck::HandCardIsLandFront(c)) { ++plain; continue; }
        if (d == nullptr) { return false; }
        if (OpponentFetchLand(d)) { fetch_left = true; continue; }
        if (!fetch_left && LandStaysAlone(d)) { ++sure; }
    }
    return true;
}
// `turns` = how many of OUR turns the bound covers before the opponent's turn whose end it asks about: 1 = the rest of
// this turn (LockReachableThisTurn), 2 = the rest of this turn PLUS our next turn (LockReachableByNextTurn's second
// half). turns == 1 is the batch E bound, unchanged; every turns == 2 term is written so it is >= its turns == 1 value.
inline bool LockReachableUncached(const GameState& s, int turns)
{
    const bool two = turns >= 2;
    if (!RuleArmed(s)) { return false; }                                                        // (0)
    if (!s.opponent_plays_lands || s.opponent_decked || OpponentHasLost(s)) { return false; }  // (0)
    if (s.pending_extra_turns > 0 || !s.extra_turn_order.empty()) { return true; }
    const int me = 0;
    const CardDatabase& db = CardDatabase::Instance();
    // Battlefield: our unactivated walkers' capacities, Seasons, Ral +1 untaps; every card must be classified.
    LockStripCaps bf;
    int seasons = 0, untaps = 0, dorks_off = 0, untaps_next_only = 0;
    auto add = [](LockStripCaps& acc, const LockStripCaps& c) {
        acc.land = std::min(kLockStripAll, acc.land + c.land);
        acc.land_all_but_one = acc.land_all_but_one || c.land_all_but_one;
        acc.hand = std::min(kLockStripAll, acc.hand + c.hand);
        acc.creature = std::min(kLockStripAll, acc.creature + c.creature);
        acc.wild = acc.wild || c.wild;
    };
    // The largest + delta a walker can add before its next-turn activation (two-turn bound). Doubling Season never
    // doubles a + loyalty COST (SpellEffects.h ApplyLoyaltyAbility's borrowed-cost note; CR 606.4 -- a cost, not an
    // effect putting counters), so no shift here.
    auto max_plus = [](const CardDefinition& d) {
        int m = 0;
        for (const CardParams::LoyaltyAbilityParam& ab : d.params.loyalty_abilities) { m = std::max(m, static_cast<int>(ab.delta)); }
        return m;
    };
    // A nonland non-walker card the bound understands: -1 = no (fail closed), else its creature capacity (Oath of Liliana 1).
    auto nonwalker_ok = [](const CardDefinition& d) -> int {
        const CardParams& p = d.params;
        if (LockStripParamCard(p)) { return -1; }
        if (p.doubles_counters || p.walker_spells_any_color_mana) { return 0; }
        if (p.etb_each_opponent_sacrifices_creature) { return 1; }
        if (d.tmpl == CardTemplate::ManaDork && !d.card.HasKeyword(Keyword::Haste)) { return 0; }
        return -1;
    };
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me) { continue; }
        const CardDefinition* d = p.def_absent ? nullptr : db.LookupCached(p.card);
        if (d == nullptr) { if (p.is_token) { continue; } return true; }
        if (p.is_token && !d->card.HasType(CardType::Planeswalker)) { continue; }   // our tokens strip nothing
        if (d->card.IsLand()) { if (LockStripParamCard(d->params)) { return true; } continue; }
        if (!d->params.loyalty_abilities.empty())
        {
            // Two-turn bound: next turn's activation at the loyalty after this turn's best + (an activated walker's
            // loyalty already holds this turn's change).
            if (two)
            {
                const int next_loyalty = p.loyalty + (p.loyalty_activated_this_turn ? 0 : max_plus(*d));
                const LockStripCaps n = LockStripCapsOfWalker(*d, next_loyalty);
                if (n.wild) { return true; }
                add(bf, n);
                if (p.loyalty_activated_this_turn)   // its Ral +1 is spent this turn, available next turn
                {
                    for (const CardParams::LoyaltyAbilityParam& ab : d->params.loyalty_abilities)
                    { if (ab.effect == "untap_own_mana_permanent") { ++untaps_next_only; } }
                }
            }
            if (p.loyalty_activated_this_turn) { continue; }
            const LockStripCaps c = LockStripCapsOfWalker(*d, p.loyalty);
            if (c.wild) { return true; }
            add(bf, c);
            for (const CardParams::LoyaltyAbilityParam& ab : d->params.loyalty_abilities)
            { if (ab.effect == "untap_own_mana_permanent") { ++untaps; } }
            continue;
        }
        const int k = nonwalker_ok(*d);
        if (k < 0) { return true; }
        if (d->params.doubles_counters) { ++seasons; }
    }
    // Hand + library: the castable items, classified; every Season off the battlefield may join the entry shift.
    struct Item { int mv; LockStripCaps caps; };
    std::vector<Item> items;
    std::vector<const CardDefinition*> walkers;
    int seasons_off = 0, season_mv = 1 << 20;
    const int heads = opponentdeck::HasSecondHead(s) ? 2 : 1;   // Oath of Liliana edicts EACH opponent head
    const int per_turn = two ? 2 : 1;                           // a re-buy (Teferi -3) + recast per turn
    // Returns true to fail closed (an unknown or unclassified card).
    auto scan_zone = [&](const auto& zone) -> bool {
        for (const Card& c : zone)
        {
            const CardDefinition* d = db.LookupCached(c);
            if (d == nullptr) { return true; }
            if (d->card.IsLand()) { if (LockStripParamCard(d->params)) { return true; } continue; }
            if (!d->params.loyalty_abilities.empty())
            {
                walkers.push_back(d);
                for (const CardParams::LoyaltyAbilityParam& ab : d->params.loyalty_abilities)
                { if (ab.effect == "untap_own_mana_permanent") { ++untaps; } }
                continue;
            }
            const int k = nonwalker_ok(*d);
            if (k < 0) { return true; }
            if (d->params.doubles_counters) { ++seasons_off; season_mv = std::min(season_mv, std::max(1, d->card.m_mana_cost.ManaValue())); }
            if (d->tmpl == CardTemplate::ManaDork) { ++dorks_off; }
            if (k > 0) { LockStripCaps oc; oc.creature = k * heads * per_turn; items.push_back({ d->card.m_mana_cost.ManaValue(), oc }); }
        }
        return false;
    };
    if (scan_zone(s.players[me].hand) || scan_zone(s.players[me].library)) { return true; }
    // Oath of Liliana copies already on the battlefield can be re-bought (Teferi -3) and recast: one more edict each.
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        const CardDefinition* d = db.LookupCached(p.card);
        if (d != nullptr && !p.is_token && d->params.etb_each_opponent_sacrifices_creature)
        { LockStripCaps oc; oc.creature = heads * per_turn; items.push_back({ d->card.m_mana_cost.ManaValue(), oc }); }
    }
    const int mana = LooseManaCeiling(s, me) + 2 + 2 * untaps;
    // Two-turn bound: next turn's mana = every mana permanent of ours, TAPPED ones included (they untap), + 2 for this
    // turn's land drop + 2 for next turn's + 2 per Ral +1 + 2 per haste-free mana creature in hand / library (cast this
    // turn, it taps next turn). A walker must be cast within ONE turn's mana (elig = the larger turn); the number cast
    // over both turns is bounded by the two turns' mana together (pool).
    int mana_next = 0;
    if (two)
    {
        const ManaGrant grant = LiveManaGrant(s, me);
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != me) { continue; }
            const CardDefinition* d = ManaDefOf(s, p, grant);
            if (d == nullptr) { continue; }
            if (!p.card.IsLand() && d->tmpl != CardTemplate::ManaDork && !d->params.mana_rock) { continue; }
            if (d->params.produces.empty()) { continue; }
            mana_next += PermanentManaYield(s, p, *d);
        }
        mana_next += 4 + 2 * (untaps + untaps_next_only) + 2 * dorks_off;
    }
    const int elig = two ? std::max(mana, mana_next) : mana;
    const int pool = two ? mana + mana_next : mana;
    for (const CardDefinition* d : walkers)
    {
        const int mv = d->card.m_mana_cost.ManaValue();
        if (mv > elig) { continue; }
        // The largest entry loyalty: every Season on the battlefield, plus the off-battlefield Seasons the rest of the
        // mana bound could also cast before it.
        const int extra = seasons_off > 0 ? std::min(seasons_off, (pool - mv) / season_mv) : 0;
        const int shift = std::min(4, seasons + extra);
        const int entry = d->params.loyalty_start > 0 ? (d->params.loyalty_start << shift) : 0;
        LockStripCaps c = LockStripCapsOfWalker(*d, entry);
        if (c.wild) { return true; }
        // Two-turn bound: cast this turn, it activates again next turn at entry + its best + (counted beside the first).
        if (two)
        {
            const LockStripCaps n = LockStripCapsOfWalker(*d, entry + max_plus(*d));
            if (n.wild) { return true; }
            add(c, n);
        }
        items.push_back({ mv, c });
    }
    // n_cast: the most items castable within the mana bound (cheapest first).
    std::vector<int> mvs;
    for (const Item& it : items) { if (it.mv <= elig) { mvs.push_back(it.mv); } }
    std::sort(mvs.begin(), mvs.end());
    int n_cast = 0, spent = 0;
    for (int mv : mvs) { if (spent + mv > pool) { break; } spent += mv; ++n_cast; }
    // Each capacity: the battlefield's plus the n_cast largest castable ones.
    auto top_sum = [&](auto field) {
        std::vector<int> v;
        for (const Item& it : items) { if (it.mv <= elig) { v.push_back(field(it.caps)); } }
        std::sort(v.begin(), v.end(), std::greater<int>());
        int sum = 0;
        for (int i = 0; i < n_cast && i < static_cast<int>(v.size()); ++i) { sum = std::min(kLockStripAll, sum + v[i]); }
        return sum;
    };
    LockStripCaps cap = bf;
    cap.land = std::min(kLockStripAll, cap.land + top_sum([](const LockStripCaps& c) { return c.land; }));
    cap.hand = std::min(kLockStripAll, cap.hand + top_sum([](const LockStripCaps& c) { return c.hand; }));
    cap.creature = std::min(kLockStripAll, cap.creature + top_sum([](const LockStripCaps& c) { return c.creature; }));
    if (n_cast > 0)
    {
        for (const Item& it : items) { if (it.mv <= elig && it.caps.land_all_but_one) { cap.land_all_but_one = true; } }
    }
    // (2) the creature condition.
    int creatures = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index != me && (p.card.IsCreature() || p.is_animated)) { ++creatures; } }
    if (cap.creature < creatures) { return false; }
    // (1) every head.
    for (int head = 1; head <= 2; ++head)
    {
        if (head == 2 && !opponentdeck::HasSecondHead(s)) { break; }
        const std::vector<Card>& hand = head == 2 ? s.opponent2_hand : s.players[1].hand;
        int sure = 0, plain = 0;
        if (!two)
        {
            if (CountSureLandsAndNonlands(hand, sure, plain) && cap.hand < sure && cap.hand < plain) { return false; }
        }
        else
        {
            // Two-turn certificate. The lock is read at the end of the opponent's SECOND turn, after its cleanup
            // (GameEngine: EndOfTurnCleanup, then NoteOpponentTurnEnd). Cards leave its hand only by our strips (at most
            // cap.hand over both turns), its cleanup discards (at most max(0, hand + 2 draws - 7) over both turns) and
            // its first turn's land drop (one card); it never casts a nonland. So with k = strips + discards, more than
            // k plain nonlands leaves one in hand, and more than k + 1 sure lands leaves a sure land in hand at the start
            // of its second turn, which it plays there -- after our next turn, so nothing of ours removes it.
            const int k = std::min(kLockStripAll, cap.hand + std::max(0, static_cast<int>(hand.size()) + 2 - 7));
            if (CountSureLandsAndNonlands(hand, sure, plain) && k < plain && k + 1 < sure) { return false; }
        }
        int lands = 0;
        for (const Permanent& p : s.battlefield) { if (opponentdeck::HeadControls(p, head) && p.card.IsLand()) { ++lands; } }
        const int land_cap = std::min(kLockStripAll, cap.land + (cap.land_all_but_one ? std::max(0, lands - 1) : 0));
        const bool land_route = lands == 0 || land_cap >= lands;
        const int nonlands = opponentdeck::CountHandSides(hand).nonlands;
        // Two-turn: the cleanup discards may also take nonlands (generous: every discard counted as a nonland).
        const int hand_cap = two ? std::min(kLockStripAll, cap.hand + std::max(0, static_cast<int>(hand.size()) + 2 - 7))
                                 : cap.hand;
        const bool hand_route = nonlands == 0 || hand_cap >= nonlands;
        if (!land_route && !hand_route) { return false; }
    }
    return true;
}
inline bool LockReachableThisTurnUncached(const GameState& s) { return LockReachableUncached(s, 1); }
// Not memoised: card numbers are deck-local, so no cheap fingerprint is safe across games; the bound is a few hundred
// cached lookups and the provider asks it only for the gated options.
inline bool LockReachableThisTurn(const GameState& s) { return LockReachableThisTurnUncached(s); }

// ---- "IS THE LOCK REACHABLE BY OUR NEXT TURN?" (Planeswalkers batch F, USER ruling 5, 2026-12-26) ---------------------
// The USER: "We might want to make it slightly less aggressive than locking this turn, locking next turn is possibly okay,
// but we could test both options." and, on Karn Liberated -3: "Karn can hit any permanent so we should only bound it if
// we are far off from locking them." TRUE when the lock could hold at the end of the opponent's coming turn
// (LockReachableThisTurn) OR at the end of the opponent's turn after our NEXT turn. Same contract: FALSE only when no line
// of this turn and our next turn can lock; TRUE whenever that cannot be proven (fail closed on the same cards).
// The second half (LockReachableUncached(s, 2)) bounds our NEXT turn by:
//   * every walker on the battlefield activating again next turn at its loyalty after this turn's best + (an activated
//     one at its current loyalty; Doubling Season does not double a + cost);
//   * every walker cast this turn or next (hand or library) counted with BOTH activations (entry, then entry + its best
//     +), each castable within one turn's mana (the larger of this turn's bound and next turn's), the number cast bounded
//     by both turns' mana together; next turn's mana = every mana permanent of ours tapped or not + 2 land drops (this
//     turn's and next) + 2 per Ral +1 + 2 per haste-free mana creature in hand / library;
//   * Oath of Liliana: one edict per copy per turn (re-buy + recast);
//   * the opponent's two draws, its land drops and spawns ignored (an over-count of the lock), except that the counted
//     certificate needs one sure land MORE (its first turn's land drop takes one) and both the certificate and the hand
//     route credit its two cleanups with max(0, hand + 2 - 7) discards (the lock is read after cleanup).
// Every term is >= its this-turn value, and the OR with LockReachableThisTurn makes "window 2 covers window 1" exact.
inline bool LockReachableByNextTurn(const GameState& s)
{
    return LockReachableThisTurnUncached(s) || LockReachableUncached(s, 2);
}

// MTG_FREE_TURN_REACH_AUDIT=1 (MEASUREMENT ONLY; no behaviour): both worlds evaluate the certificate on the state
// that ENDS our turn (right before the opponent's regular turn) and, after its lock check, count every turn the
// certificate called unlockable that locked anyway (UNSOUND, must be 0). The executor also checks the certificate's
// other half, that OUR turn left the opponent's hand alone: the hand at the end of our turn must extend the hand at
// its start (only appends; GameEngine::RunTurnFrom). Printed at exit.
struct ReachAudit
{
    std::atomic<long long> checks{0}, certified{0}, unsound{0}, hand_checks{0}, hand_touched{0};
    std::atomic<long long> at_checks{0}, at_certified{0}, at_unsound{0};   // the after-turn certificate
    ~ReachAudit()
    {
        if (checks.load() == 0 && hand_checks.load() == 0) { return; }
        std::fprintf(stderr, "[free-turn-reach] checks=%lld certified=%lld UNSOUND=%lld (must be 0) "
                     "hand_checks=%lld hand_touched=%lld (must be 0)\n", checks.load(), certified.load(),
                     unsound.load(), hand_checks.load(), hand_touched.load());
        if (at_checks.load() > 0)
        {
            std::fprintf(stderr, "[free-turn-reach] after_turn checks=%lld certified=%lld UNSOUND=%lld (must be 0)\n",
                         at_checks.load(), at_certified.load(), at_unsound.load());
        }
    }
};
inline ReachAudit g_reach_audit;
inline bool ReachAuditOn() { static const bool on = EnvOn("MTG_FREE_TURN_REACH_AUDIT"); return on; }
// -1 = not audited; 1 = the certificate holds (no free turn may follow); 0 = it does not.
inline int ReachAuditBefore(const GameState& state)
{
    // A hand-touching deck is audited too: its certificate is the provider's (OpponentLockUnreachableThisTurn).
    if (!ReachAuditOn() || !RuleArmed(state)) { return -1; }
    g_reach_audit.checks.fetch_add(1, std::memory_order_relaxed);
    const bool cert = !FreeTurnMayFollow(state);
    if (cert) { g_reach_audit.certified.fetch_add(1, std::memory_order_relaxed); }
    return cert ? 1 : 0;
}
inline void ReachAuditAfter(const GameState& state, int before)
{
    if (before == 1 && state.pending_free_turn)
    {
        g_reach_audit.unsound.fetch_add(1, std::memory_order_relaxed);
        std::fprintf(stderr, "[free-turn-reach] UNSOUND: seed=%llu round=%d locked after a certified turn\n",
                     static_cast<unsigned long long>(state.game_seed), state.turn_number);
    }
}
// The after-turn certificate's claim, read on the state that has finished our main phases and combat (the top of the
// end-of-turn crossing); judged against the lock check after the opponent's turn (ReachAuditAfter's twin).
inline int AfterTurnAuditBefore(const GameState& state)
{
    if (!ReachAuditOn() || !AfterTurnCertArmed(state) || !RuleArmed(state)) { return -1; }
    g_reach_audit.at_checks.fetch_add(1, std::memory_order_relaxed);
    const bool cert = !FreeTurnMayFollowAfterTurn(state);
    if (cert) { g_reach_audit.at_certified.fetch_add(1, std::memory_order_relaxed); }
    return cert ? 1 : 0;
}
inline void AfterTurnAuditAfter(const GameState& state, int before)
{
    if (before == 1 && state.pending_free_turn)
    {
        g_reach_audit.at_unsound.fetch_add(1, std::memory_order_relaxed);
        std::fprintf(stderr, "[free-turn-reach] after_turn UNSOUND: seed=%llu round=%d locked after a certified turn\n",
                     static_cast<unsigned long long>(state.game_seed), state.turn_number);
    }
}
inline std::vector<int> ReachAuditHandAtTurnStart(const GameState& state)
{
    std::vector<int> v;
    if (!ReachAuditOn() || !state.deck_free_turn_hand_intact) { return v; }
    for (const Card& c : state.players[1].hand) { v.push_back(c.m_number); }
    v.push_back(-1);
    for (const Card& c : state.opponent2_hand) { v.push_back(c.m_number); }
    return v;
}
inline void ReachAuditHandAtTurnEnd(const GameState& state, const std::vector<int>& start)
{
    if (start.empty()) { return; }
    g_reach_audit.hand_checks.fetch_add(1, std::memory_order_relaxed);
    auto extends = [](const std::vector<Card>& hand, const int* first, const int* last) {
        const std::size_t n = static_cast<std::size_t>(last - first);
        if (hand.size() < n) { return false; }
        for (std::size_t i = 0; i < n; ++i) { if (hand[i].m_number != first[i]) { return false; } }
        return true;
    };
    const int* b = start.data();
    const int* mid = b;
    while (*mid != -1) { ++mid; }
    const int* e = b + start.size();
    if (!extends(state.players[1].hand, b, mid) || !extends(state.opponent2_hand, mid + 1, e))
    {
        g_reach_audit.hand_touched.fetch_add(1, std::memory_order_relaxed);
        std::fprintf(stderr, "[free-turn-reach] HAND TOUCHED: seed=%llu round=%d\n",
                     static_cast<unsigned long long>(state.game_seed), state.turn_number);
    }
}

// The hurdle basic for a pool slot (cached per slot; computed once).
inline const std::string& HurdleBasicName(std::size_t slot)
{
    static const std::vector<std::string> kNames = [] {
        std::vector<std::string> out;
        static const char* kByColour[5] = { "Plains", "Island", "Swamp", "Mountain", "Forest" };
        for (const opponentdeck::DeckSpec& spec : opponentdeck::Pool())
        {
            std::string best;
            int best_n = 0;
            std::array<int, 5> colour{};
            for (const std::pair<const char*, int>& e : spec.cards)
            {
                const CardDefinition* d = CardDatabase::Instance().Lookup(std::string(e.first));
                if (d == nullptr || !d->card.IsLand()) { continue; }
                if (d->card.HasSupertype(Supertype::Basic))
                {
                    if (e.second > best_n) { best_n = e.second; best = e.first; }
                    continue;
                }
                for (Color c : d->params.produces)
                {
                    const int k = static_cast<int>(c);
                    if (k >= 0 && k < 5) { colour[static_cast<std::size_t>(k)] += e.second; }
                }
            }
            if (best.empty())
            {
                int k_best = -1;
                for (int k = 0; k < 5; ++k)
                {
                    if (colour[static_cast<std::size_t>(k)] > (k_best < 0 ? 0 : colour[static_cast<std::size_t>(k_best)]))
                    { k_best = k; }
                }
                best = k_best >= 0 ? kByColour[k_best] : "Wastes";
            }
            out.push_back(best);
        }
        return out;
    }();
    static const std::string kNone = "Wastes";
    return slot < kNames.size() ? kNames[slot] : kNone;
}

// THE BOUNCELAND OPENING RULE (the hurdles' third step; also every game under MTG_OPP_BOUNCE_OPENING -- USER
// 2026-11-22: "we shouldn't be playing a bounceland first if we don't have an existing land unless forced by what the
// player does. The basic replacing bounceland rule should apply."). If the hand holds a land and NO land in it can
// stay on an empty battlefield (all Karoos / Lake of the Dead), the RIGHTMOST of them becomes a basic, in its slot,
// numbered `next_basic` (advanced). Returns the number of basics dealt (0 or 1).
inline int ApplyBouncelandOpening(std::vector<Card>& hand, const std::string& basic_name, int& next_basic)
{
    int rightmost_land = -1;
    bool any_stays = false;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(hand[static_cast<std::size_t>(i)]);
        if (!PlayableAsLand(d)) { continue; }
        rightmost_land = i;
        if (LandStaysAlone(d)) { any_stays = true; }
    }
    if (rightmost_land < 0 || any_stays) { return 0; }
    Card c;
    c.m_name = basic_name;
    c.RehashName();
    c.m_number = next_basic++;
    hand[static_cast<std::size_t>(rightmost_land)] = c;
    return 1;
}

// What the hurdles did to one hand (unit tests, the measurement's diagnostics).
struct HurdleResult { int screw_basics = 0; int flood_placeholders = 0; int bounce_basics = 0; };

// Apply the three hurdles to one head's opening hand. `band` is the head's number base (kNumberBase /
// kNumberBase2), so a hurdle card belongs to its head (HeadOfNumber).
// Lands / nonlands are CountHandSides' (an MDFC counts as the side the hand has fewer of; USER 2026-11-22), recounted
// after every swap. A swap takes only a card that is SURELY on its side: the screw replaces the rightmost
// non-MDFC nonland, the flood removes the rightmost non-MDFC land (USER-confirmed: the RIGHTMOST lands).
inline HurdleResult ApplyHurdlesToHand(std::vector<Card>& hand, const std::string& basic_name, int band)
{
    HurdleResult r;
    auto mdfc = [](const Card& c) { return opponentdeck::IsSpellLandMdfc(CardDatabase::Instance().LookupCached(c)); };
    auto plain_land = [&](const Card& c) { return !mdfc(c) && opponentdeck::HandCardIsLandFront(c); };
    auto plain_nonland = [&](const Card& c) { return !mdfc(c) && !opponentdeck::HandCardIsLandFront(c); };
    auto make = [](const std::string& name, int number) {
        Card c;
        c.m_name = name;
        c.RehashName();
        c.m_number = number;
        return c;
    };
    int next_basic = band + kHurdleBasicOffset;
    // SCREW: the rightmost nonlands become basics, in place.
    while (opponentdeck::CountHandSides(hand).lands < 2)
    {
        int at = -1;
        for (int i = static_cast<int>(hand.size()) - 1; i >= 0; --i)
        { if (plain_nonland(hand[static_cast<std::size_t>(i)])) { at = i; break; } }
        if (at < 0) { break; }
        hand[static_cast<std::size_t>(at)] = make(basic_name, next_basic++);
        ++r.screw_basics;
    }
    // FLOOD: the rightmost lands leave; placeholders go to the right end.
    int next_ph = band + kHurdlePlaceholderOffset;
    while (opponentdeck::CountHandSides(hand).nonlands < 2)
    {
        int at = -1;
        for (int i = static_cast<int>(hand.size()) - 1; i >= 0; --i)
        { if (plain_land(hand[static_cast<std::size_t>(i)])) { at = i; break; } }
        if (at < 0) { break; }
        hand.erase(hand.begin() + at);
        hand.push_back(make(kPlaceholderName, next_ph++));
        ++r.flood_placeholders;
    }
    // BOUNCELAND EXTENSION: no land that can stay alone -> the rightmost land becomes a basic.
    r.bounce_basics = ApplyBouncelandOpening(hand, basic_name, next_basic);
    return r;
}

// After opponentdeck::Deal (GoldFishRunner::SetupGame, the scenario loader): both heads' opening hands.
// Without the armed rule, MTG_OPP_BOUNCE_OPENING (DEFAULT ON) applies the bounceland opening rule alone, in every game.
inline void ApplyOpeningHurdles(GameState& state)
{
    if (!state.opponent_plays_lands || !state.opponent_library_dealt) { return; }
    if (!FreeTurnHurdlesOn() || !RuleArmed(state))
    {
        if (!OppOpeningBounceBasicOn()) { return; }
        int b1 = opponentdeck::kNumberBase + kHurdleBasicOffset;
        ApplyBouncelandOpening(state.players[1].hand, HurdleBasicName(state.opponent_slot), b1);
        if (opponentdeck::HasSecondHead(state))
        {
            int b2 = opponentdeck::kNumberBase2 + kHurdleBasicOffset;
            ApplyBouncelandOpening(state.opponent2_hand, HurdleBasicName(state.opponent2_slot), b2);
        }
        return;
    }
    ApplyHurdlesToHand(state.players[1].hand, HurdleBasicName(state.opponent_slot), opponentdeck::kNumberBase);
    if (opponentdeck::HasSecondHead(state))
    {
        ApplyHurdlesToHand(state.opponent2_hand, HurdleBasicName(state.opponent2_slot), opponentdeck::kNumberBase2);
    }
}

// The play event at the start of a free turn (real play only; EmitPlayEvent is a no-op without a sink).
inline void EmitFreeTurnEvent(const GameState& state)
{
    if (!state.in_free_turn) { return; }
    EmitPlayEvent(state.turn_number, "free_turn",
                  "Free turn: the opponent ended its turn locked (turn " + std::to_string(state.turn_number)
                  + " again, free " + std::to_string(static_cast<int>(state.free_turns_taken)) + ")");
}

} // namespace freeturn
