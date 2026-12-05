#pragma once
// DUEL hooks into the turn structure (docs/design/duel-s1-plan.md 6.1, the race-aware objective). The duel driver
// (src/duel/DuelRunner.cpp) installs a hook on a side's own helper thread; GameEngine's rollout opponent turn and
// TurnSolver's SimulateEndAndStartNextTurn call it at the passive opponent's notional combat. Null (one thread-local
// pointer compare) on every goldfish, control and mulligan thread, so nothing outside a duel side can reach it.
struct GameState;

namespace duelhook
{
// The opponent's notional combat inside a LOOKAHEAD (never the real game: the real opponent attacks in its own state
// and its combat crosses the channel). Returns false iff player 0 (the searching side) lost in it.
using OppCombatFn = bool (*)(GameState& s);
inline thread_local OppCombatFn t_opp_combat = nullptr;

// LAND LIFE IS SEARCHED (USER 2026-12-04, ruling 2d: "Burn is a case where the 'always get shockland' heuristic is
// often wrong. In that situation you often fetch basics or have the land enter tapped if you don't need it this
// turn."). Set on a duel side thread after its mulligan (DuelRunner; manifest "land_life": "searched", the default).
// While set: a fetchland's land drop fans EVERY target (NarrowOnPlayFetch skips the provider's top-1 width), a shock
// land's pay vs tapped is a searched land option on the hand drop (LandShockPayPinned) AND on a fetched shock
// (FetchedShockPayPinned + g_fetched_shock_pin). It only ADDS options (completeness), never removes one. False on
// every goldfish, control and mulligan thread: goldfish play is unchanged by construction.
inline thread_local bool t_land_life = false;
// VEXING DEVIL'S CHOICE IS THE DEFENDER'S (USER 2026-12-04, ruling 2c: "we need to let Vexing Devil through as a
// creature in the mid to late game"). Set on a duel side thread after its mulligan (manifest "vexing": "defender",
// the default). While set, VexingDevilOpponentTakesDamage asks DuelDefenderLetsDevilThrough (SpellEffects.h) first:
// the opponent (the duel's other side, seen through its projections and life) declines the damage mid-to-late.
inline thread_local bool t_vexing_defender = false;
// LAND TIE ORDER (manifest "land_free_first", duel agents 10/11 2026-12-05; DEFAULT OFF pending the USER). Read ONLY by
// DecisionProvider::ShockPayPinOrder (a provider ORDER over the two searched shock-pay options): TAPPED before PAY, so a
// line whose value ties keeps the 2 life. Set on a duel side's own thread with t_land_life; false everywhere else.
inline thread_local bool t_land_free_first = false;
}  // namespace duelhook
