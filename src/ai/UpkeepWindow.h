#pragma once
// P21: THE OWN-UPKEEP INSTANT WINDOW (docs/design/control-decks-integration-plan-batch5.md, the P21 row; the Braid of
// Fire draft calls it SC2). At each of the active player's upkeep steps, after that step's triggers and before its
// mana pool empties (CR 500.4), the player holds priority and may act at instant speed. The engine models that
// priority point as ONE WINDOW per step: a sequence of decisions, each a pick from a menu built at the LIVE state,
// "do nothing more" (Hold) always entry 0, until Hold is picked or the menu offers nothing but Hold.
//
// It generalises the upkeep TUTOR-TO-TOP window (docs/design/upkeep-instant-tutor-window.md: the tutor half of the
// menu is GameEngine::UpkeepTutorOptions, unchanged). Both worlds run it through ONE body,
// GameEngine::RunUpkeepWindowStep: the executor (GameEngine::UpkeepTail, the real engine) and the rollout
// (TurnSolver's SimulateUpkeepAfterArrivals, a fresh engine -- the tutor window's precedent), so executor and rollout
// are in lockstep by construction.
//
// THE PIN. The window's decisions are ORDINALS of one stream across the upkeep's steps (Paradox Haze adds steps): a
// decision whose menu holds only Hold takes no ordinal. Ordinal 0 is GameState::scripted_upkeep_tutor (the tutor
// window's digit, unchanged); ordinals 1.. are GameState::scripted_upkeep_plan (element k-1 = ordinal k). Both are
// written by the previous turn's plan apply or the BoundaryFan's crossing stamp, and consumed by the upkeep.
//
// WAVE 1 (commit 5; Q-B5-3 default (c)): a step's window is WIDENED -- instants from hand and cycling join the tutor
// half, and it takes decisions until Hold -- only when that step's cumulative upkeep floated mana (Braid of Fire). Every
// other step keeps the tutor window exactly (one decision, ordinal 0, the first step only), so every existing deck is
// byte-identical. A widened frame is PRICED through TurnSolver::ChargeDecisionUnits (its width; inert at an unlimited
// budget), never capped.
//
// AN UNCOVERED ORDINAL (no pin rank for it): with the fan's width probe open, Hold (the probe's discovery is the
// searched hold branch); beyond the horizon (a horizon playout, the d0 runner), the provider's playout pick
// (DecisionProvider::UpkeepWindowPlayoutScore -- the permitted playout policy); at the executor's REAL upkeep, the live
// resolution node (t_real_node: AIEngine::DecideUpkeepWindowPick -> TurnSolver::ChooseRealUpkeepWindowPick, the
// RealStutNode pattern: each option searched with what is known now); anywhere else (a constant-leaf edge inside a
// search) Hold, counted in the census. Never a provider pick inside the search window.
#include "TurnSolver.h"          // Action (a Cast option carries the main-phase enumeration's action)
#include "../core/GameState.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class GameEngine;
struct DothUpkeepCursor;

namespace upkeepwin
{
// One menu entry. Index 0 of every menu is Hold.
struct Option
{
    enum class Kind : std::uint8_t { Hold, Tutor, Cast, Cycle };
    Kind        kind   = Kind::Hold;
    int         number = -1;     // Tutor: UpkeepTutorOptions' .first (a hand card number or a battlefield source number)
    std::string target;          // Tutor: the tutored card's name
    Action      action;          // Cast: the main-phase enumeration's CastFromHand action (TurnSolver::UpkeepWindowCastActions)
    std::string name;            // Cycle: the cycled card's name
};

// The upkeep's live view of the window's pin, carried across its steps (the DothUpkeepCursor shape).
struct Cursor
{
    int  first = -1;                         // ordinal 0's rank (scripted_upkeep_tutor; -1 = uncovered)
    int* width0_probe = nullptr;             // the BoundaryFan tutor digit's probe: ordinal 0's menu width
    bool resolve_first = false;              // the executor resolves its stack before the first priority window
    int  floated = 0;                        // E34: mana THIS step's cumulative upkeep floated (Braid of Fire); while
                                             // > 0 no cast in the window empties the pool (the step's end does)
    std::vector<std::uint16_t> ext;          // ordinals 1.. (scripted_upkeep_plan, swapped in at the upkeep's start)
    int  ord = 0;                            // the next ordinal of the stream (a Hold-only menu takes none)
    std::vector<int>* ext_probe = nullptr;   // the BoundaryFan uw_ digit's probe: the width of each ordinal >= 1 met
    bool first_done = false;                 // the first step's window has run (a non-widened later step has none)
    bool spent = false;                      // this STEP's widened window cast something (its end-of-step clear is owed)
    // The executor's live node context (meaningful only at the real upkeep): the additional Paradox Haze steps still to
    // come after this one and the upkeep axis's cursor, so the node's copies can finish the upkeep.
    int  haze_remaining = 0;
    const DothUpkeepCursor* p17 = nullptr;
    // The engine the window casts through: the executor's own; the rollout builds one on first use (the tutor window
    // built it only for a cast, so a probe-only crossing never constructs one).
    std::function<GameEngine&()> engine;
};

// The BoundaryFan's probe for ordinals 1.. (the uw_ odometer); null outside a fan crossing.
inline thread_local std::vector<int>* t_ext_probe = nullptr;

// THE EXECUTOR'S LIVE NODE for an uncovered ordinal at the REAL upkeep (the RealStutNode pattern, SpellEffects.h):
// installed by GameEngine::UpkeepTail for the real state only (every copy a search makes has another address). Returns
// the searched rank, or -1 when no search runs (a depth-0 engine, a rollout engine, human play): the playout policy.
using RealNodeFn = int (*)(void* owner, GameState& state, const Cursor& cur, const std::vector<Option>& menu);
inline thread_local RealNodeFn       t_real_node  = nullptr;
inline thread_local void*            t_real_owner = nullptr;
inline thread_local const GameState* t_real_state = nullptr;

// Census (counters only, test 6): widened frames, their summed width, and the uncovered ordinals by where they fell.
inline std::atomic<long long> g_frames{0}, g_frame_width{0}, g_uncovered_in_window{0}, g_uncovered_real{0};

// Is a step's window WIDENED (instants and cycling beside the tutor half, decisions until Hold)? Wave 1: only when that
// step's cumulative upkeep floated mana. Wave 2 (EngineFlags.h UpkeepWindowWave2Enabled, default OFF): every step.
bool Widened(int floated);

// The menu at the live state. Entry 0 = Hold; then the tutor-to-top half (GameEngine::UpkeepTutorOptions' entries
// 1.., same order); when widened, the instant casts (TurnSolver::UpkeepWindowCastActions, enumeration order) and then
// the cycling options (hand order, one per name).
std::vector<Option> Options(const GameState& state, bool widened = false);

// Beyond the horizon only: the provider's playout pick (the max positive UpkeepWindowPlayoutScore, the first on a tie;
// 0 = Hold when none is positive).
int PlayoutPick(const GameState& state, const std::vector<Option>& menu);

// A human-readable label for the viewer's prompt.
std::string Label(const GameState& state, const Option& option);
}   // namespace upkeepwin
