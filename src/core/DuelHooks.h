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

// LAND LIFE (USER 2026-12-04, ruling 2d: "Burn is a case where the 'always get shockland' heuristic is often wrong. In
// that situation you often fetch basics or have the land enter tapped if you don't need it this turn."; USER 2026-12-05,
// Q2: "No, we should not search that choice. Instead we should leave it untapped if we can afford to within the context
// of the current line."). Set on a duel side thread after its mulligan (DuelRunner; manifest "land_life": "searched",
// the default). While set: a fetchland's land drop takes its targets by t_fetch_mode (below), and a shock land's pay is
// DECIDED BY THE LINE, not searched: it enters paid and untapped, and is refunded and tapped at its turn's end step if
// the line never tapped it (MarkShockRefundPending / PerformEndStepShockRefunds, SpellEffects.h). False on every
// goldfish, control and mulligan thread: goldfish play is unchanged by construction.
inline thread_local bool t_land_life = false;
// FETCH TARGETS ON A DUEL SIDE (USER 2026-12-05, Q2: "The bigger question is whether we should get a basic instead when we
// use a fetchland."; the default is the USER's call). Read by NarrowOnPlayFetch only while t_land_life is set:
// 0 = SEARCHED, every target fanned (the default so far); 1 = TOP1, the goldfish's provider width (OnPlayFetchWidth);
// 2 = BASIC, a lossy provider prune to the basics that supply every colour the hand still lacks (DuelBasicFetchPrune,
// DecisionProviders.cpp), the full fan when no basic does. Manifest duel "fetch" / "a_fetch" / "b_fetch".
inline thread_local int t_fetch_mode = 0;
// VEXING DEVIL'S CHOICE IS THE DEFENDER'S (USER 2026-12-04, ruling 2c: "we need to let Vexing Devil through as a
// creature in the mid to late game"). Set on a duel side thread after its mulligan (manifest "vexing": "defender",
// the default). While set, VexingDevilOpponentTakesDamage asks DuelDefenderLetsDevilThrough (SpellEffects.h) first:
// the opponent (the duel's other side, seen through its projections and life) declines the damage mid-to-late.
inline thread_local bool t_vexing_defender = false;
}  // namespace duelhook
