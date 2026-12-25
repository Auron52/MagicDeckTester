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
#include "TurnSolver.h"          // Action (a Cast option carries the main-phase enumeration's action)
#include "../core/GameState.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class GameEngine;

namespace upkeepwin
{
// One menu entry. Index 0 of every menu is Hold.
struct Option
{
    enum class Kind : std::uint8_t { Hold, Tutor };
    Kind        kind   = Kind::Hold;
    int         number = -1;     // Tutor: UpkeepTutorOptions' .first (a hand card number or a battlefield source number)
    std::string target;          // Tutor: the tutored card's name
};

// The upkeep's live view of the window's pin, carried across its steps (the DothUpkeepCursor shape).
struct Cursor
{
    int  first = -1;                         // ordinal 0's rank (scripted_upkeep_tutor; -1 = uncovered)
    int* width0_probe = nullptr;             // the BoundaryFan tutor digit's probe: ordinal 0's menu width
    bool resolve_first = false;              // the executor resolves its stack before the first priority window
    int  floated = 0;                        // E34: mana THIS step's cumulative upkeep floated (Braid of Fire); while
                                             // > 0 no cast in the window empties the pool (the step's end does)
    // The engine the window casts through: the executor's own; the rollout builds one on first use (the tutor window
    // built it only for a cast, so a probe-only crossing never constructs one).
    std::function<GameEngine&()> engine;
};

// The menu at the live state. Entry 0 = Hold; then the tutor-to-top half (GameEngine::UpkeepTutorOptions' entries
// 1.., same order).
std::vector<Option> Options(const GameState& state);
}   // namespace upkeepwin
