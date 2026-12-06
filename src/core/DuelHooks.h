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
// ENCHANTED EVENING DUEL TUTOR ARMS (USER 2026-12-06, A5: "If there are no significant threats out I might not do it, but
// we can try both options. It is possible that sometimes preparing for a threat is the right move"; WP14a). The EE
// provider's enchantment-tutor list (Idyllic Tutor, Sterling Grove) never offers Oblivion Ring, and a Parallax Wave only
// while none is held. 0 = OFF (the goldfish list; DEFAULT, measurement only -- adoption is the USER's); 1 = AFTER:
// Oblivion Ring and a second Wave appended after the goldfish list; 2 = AHEAD: the same two ahead of it while a
// significant opposing threat is visible (EnchantedEveningProvider::TutorCandidates), else after. Manifest "ee_tutor":
// "off" | "after" | "ahead" (per side "a_ee_tutor" / "b_ee_tutor"). 0 on every goldfish, control and mulligan thread.
inline thread_local int t_ee_tutor = 0;
// ENCHANTED EVENING DUEL CAST ORDER DRAFT (USER 2026-12-06, A6: "We should make a better cast order for EE when we can
// ... I don't think we need much of a fancy order for EE, but the land enchantments do need to be first."; WP14a). An
// agent DRAFT for USER review, never adopted by an agent: EnchantedEveningProvider::CastOrderRank. Manifest "ee_cast":
// "generic" (DEFAULT) | "draft". False on every goldfish, control and mulligan thread.
inline thread_local bool t_ee_cast_draft = false;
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
}  // namespace duelhook
