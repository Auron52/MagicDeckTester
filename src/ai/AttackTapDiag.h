#pragma once
// ATTACK-TAP MEASUREMENT (wip/partial-line-measure-20261225 only; logs/partial-line/attack-tap-report.md).
// Question: does the AUTONOMOUS payer tap a creature for mana before combat when that creature would otherwise have
// attacked for more than the tap gains, while non-attacking sources could have paid the same bill?
//
// MTG_ATTACK_TAP_DIAG (DEFAULT OFF; count-only, play byte-identical). On the REAL board (linepay::IsRealBoard, never a
// search or rollout copy), every outermost pre-combat payment (TapForCostShared) and joint main-phase prepay
// (TurnSolver::BatchPrepayMainCasts) that tapped an attack-capable creature (CanAttackFull, power > 0 with lords) is
// re-tried on a scratch copy of the board as it was, with that creature AND every attack-capable creature the payment
// left untapped held out. A success that also leaves the rest of the applying line payable (when the engine's own
// payment did) marks the tap SUBSTITUTABLE. At the real DeclareAttackers the recorded creatures are read again on the
// post-main board, so a pump the paid spell brought (Raggadragga's +2/+2) is in the power: LOST = still tapped, would be
// able to attack untapped, and power > its tap's own damage (Zhur-Taa Druid's ping). Per-game counts go to stderr as
// one `[atk-tap-game] job=.. gi=.. ...` line in --batch, and per event as `[atk-tap] ...` lines.
//
// MTG_ATTACK_TAP_PROBE (heurarm slot ATTACK_TAP_PROBE, DEFAULT OFF; a MEASUREMENT ARM, never a play setting). The same
// detection in EVERY world (search, rollouts, real; never human play), and when the hold-out pays, the payment is
// re-made on the real board with the substitutable attackers held. Shared payer, so the search scores what is played.
#include <functional>
#include <string>

#include "../core/EnvFlags.h"
#include "HeuristicArm.h"

struct GameState;
struct ManaPool;

namespace atktap
{
inline bool DiagOn() { static const bool v = EnvOn("MTG_ATTACK_TAP_DIAG"); return v; }   // DEFAULT OFF; =1 counts
inline bool ProbeOn()
{
    static const bool env = EnvOn("MTG_ATTACK_TAP_PROBE");   // DEFAULT OFF; measurement arm only
    return heurarm::Flag(heurarm::ATTACK_TAP_PROBE, env);
}
inline bool AnyOn() { return DiagOn() || ProbeOn(); }

// Re-entrancy: the wrapper's own trial payments (and every payment nested inside an outermost one) skip the hook.
inline thread_local int t_depth = 0;

// Per-game counts (reset by the batch worker per game; printed with the game's [win]-style line).
struct GameCounts
{
    long long pays        = 0;   // real pre-combat payments that tapped >= 1 attack-capable creature
    long long taps        = 0;   // attack-capable creatures so tapped (per payment)
    long long subst       = 0;   // ...of which a hold-out of non-attackers paid the same bill (line kept)
    long long prepay_taps = 0;   // taps made by the joint main-phase prepay (subset of taps)
    long long lost        = 0;   // at combat: still tapped, could attack untapped, power > tap gain
    long long lost_subst  = 0;   // ...of which SUBSTITUTABLE
    long long lost_dmg    = 0;   // sum of (power - tap gain) over lost_subst
    long long turns_lost  = 0;   // turns with >= 1 lost_subst
    long long unattrib    = 0;   // at combat: tapped mana creatures that could attack, tapped by no hooked payment
    long long swaps       = 0;   // PROBE: real payments re-made with attackers held
};
inline thread_local GameCounts t_game;
void ResetGame();
std::string GameLine();   // " pays=.. taps=.. ..." (empty when nothing counted)

// The hook. `pay` makes the payment on the board it is given; `rest_ok` (may be null) says whether the rest of the
// applying line is still payable on a paid board. kind 0 = a TapForCostShared payment, 1 = the joint prepay.
using PayFn  = std::function<bool(GameState&, ManaPool*)>;
using RestFn = std::function<bool(const GameState&)>;
bool Pay(GameState& state, ManaPool* available, int kind, const PayFn& pay, const RestFn* rest_ok);
// Eligible board/time for the hook (pre-combat main of the active player's turn, autonomous, outermost).
bool Eligible(const GameState& state);
// AIEngine::DeclareAttackers on the real board.
void OnDeclareAttackers(const GameState& state);
}  // namespace atktap
