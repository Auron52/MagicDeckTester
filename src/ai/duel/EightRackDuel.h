#pragma once
// 8 Rack: the DUEL provider (docs/design/analysis-8 Rack.md section 2; stage 2: docs/design/duel-stage2-8rack.md
// section 4). It inherits EightRackProvider and overrides only what a real opponent changes. Every hook here ORDERS or
// classifies; none removes a line, and "do nothing more" is never touched.
//   * OrderHandDiscardPicks (8R-1, USER-owned ORDER; MTG_8RACK_PICK_ORDER, DEFAULT OFF): the per-opponent order of the
//     SEARCHED Thoughtseize / Inquisition pick (every eligible name stays a branch; the order decides what a binding budget
//     and the beyond-horizon playout reach first, and the H5 real-resolution chooser's exact ties).
//   * IsLockOrComboPiece (MTG_8RACK_LOCK_PIECES, DEFAULT OFF, recommended ON): Ensnaring Bridge, The Rack and Shrieking
//     Affliction are this deck's lock / clock pieces -- read once at duel setup into the OPPONENT's profile
//     (lock_piece_names: Terastodon's target preference, EE's Force of Vigor density, the key-noncreature read).
//   * EarlyLandThresholds (inert while the shared early-land prune MTG_DUEL_EARLY_LAND is off; USER question 8R-S4).
#include "DuelBase.h"

#include <string>
#include <utility>
#include <vector>

namespace eightrack
{
// The pure part of OrderHandDiscardPicks (unit-testable, no flag read): reorder `names` by the pick table of the opponent
// list that `opp_decklist` (the opponent's PUBLIC decklist: matchup knowledge) overlaps most, with the state exceptions
// E2 (Aether Vial first while the target controls <= 1 land), E3 (Price of Progress third while the caster controls >= 2
// nonbasic lands) and E4 (Delver of Secrets first while the target controls <= 1 land). Names the table does not hold keep
// their incoming order after the table's names. Never adds or removes a name. Returns the table index used (-1: none).
int OrderPicksByTable(const GameState& s, int target, const std::vector<std::pair<std::string, int>>& opp_decklist,
                      std::vector<std::string>& names);
// The table names (for the unit test's coverage check): table `t`'s full list, most wanted first; empty past the last.
const std::vector<std::string>& PickTable(int t);
bool IsEightRackLockPiece(const std::string& name);
}  // namespace eightrack

class EightRackDuel final : public DuelBase<EightRackProvider>
{
public:
    using DuelBase<EightRackProvider>::DuelBase;
    const char* DuelName() const override;
    void OrderHandDiscardPicks(const GameState& s, int target, const CardDefinition& def,
                               std::vector<std::string>& names) const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    // 8R-S4 (USER question; inert while MTG_DUEL_EARLY_LAND is off): always make the drop below 3 (Liliana, Bridge and a
    // full-mana Dismember are 3), below 4 unless a land-drop punisher, hold freely from 4 (a held land is Raven's Crime
    // retrace fuel). Counted as the shared prune counts (MANA once s12fix-manaland lands, per the USER's 01-02 ruling).
    duelland::Thresholds EarlyLandThresholds(const GameState&) const override { return { 3, 4 }; }
};
