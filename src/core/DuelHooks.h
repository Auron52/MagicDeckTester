#pragma once
// DUEL hooks into the turn structure (docs/design/duel-s1-plan.md 6.1, the race-aware objective). The duel driver
// (src/duel/DuelRunner.cpp) installs a hook on a side's own helper thread; GameEngine's rollout opponent turn and
// TurnSolver's SimulateEndAndStartNextTurn call it at the passive opponent's notional combat. Null (one thread-local
// pointer compare) on every goldfish, control and mulligan thread, so nothing outside a duel side can reach it.
#include <vector>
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
// of the current line."; the TIMING ruling: "The only issue is that you cannot make clairvoyant decisions like that.
// Better would be to play the land or crack the fetch at the earliest legal time prior to when we need it."). Set on a
// duel side thread after its mulligan (DuelRunner; manifest "land_life": "searched", the default). While set, the
// TIMING MODEL (DuelLandTimingFold, TurnSolver.cpp; the end-of-opponent's-turn crack, DuelRunner.cpp): a shock enters
// untapped (2 life) only for a line whose actions need it now, else tapped, as late as legal (the last main); a fetch is
// played and HELD, cracked in the line only where its land is needed now, else at the end of the opponent's turn
// (into a tapped land); its targets follow t_fetch_mode. False on every goldfish, control and mulligan thread.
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
// THE DEFENDER'S OWN DEVIL REASONS (USER 2026-12-05; SpellEffects.h DuelDefenderLetsDevilThrough). Set on the Devil
// controller's thread for its REAL turn by DuelRunner, from the defender's state read on the defender's thread before
// that turn: `real` = the Devil controller's real state (copies -- its lookahead, its forecasts -- never match it, so
// they see the public part of the rule only), `removal` = Parallax Wave fade counters + castable exile-removal in hand,
// `soon` = the lock pieces are in place or castable next turn.
struct DevilDefender { const GameState* real = nullptr; int removal = 0; bool soon = false; };
inline thread_local DevilDefender t_devil{};
// ANNIHILATOR IS THE DEFENDER'S EDICT (duel-audit-round2.md R2-7 / R2-8, WP4; USER ruling 3: "Right, the opponent must
// choose for Annihilator."; CR 702.86a). Installed by DuelRunner on the ATTACKING side's thread for its real turn only;
// ApplyAnnihilator calls it with the trigger's total N already fixed (the trigger is on the stack, so exiling its source
// in response does not stop it). The hook first opens the defender's instant-speed window with the trigger on the stack
// (R2-8: its Parallax Wave may exile attackers before it sacrifices; atk_idx / declared_n are rewritten), then runs the
// defender's SEARCHED choice of the N permanents, and returns their card numbers in `victims` (true = chosen; false =
// not this state / not handled: the oldest-first rule applies, as in every lookahead and goldfish game, which is the
// attacker's prediction of the choice).
using AnnihilatorFn = bool (*)(GameState& s, int defender, int n, std::vector<int>& atk_idx, int& declared_n,
                               std::vector<int>& victims);
inline thread_local AnnihilatorFn t_annihilator = nullptr;
}  // namespace duelhook
