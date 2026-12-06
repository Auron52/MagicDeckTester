#include "GiantsDuel.h"
// Giants duel overrides (see GiantsDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.
#include "../../core/GameState.h"

const char* GiantsDuel::DuelName() const { return "GiantsDuel"; }

std::string GiantsDuel::DuelMulliganKey() const
{
    return DuelBase<GiantsProvider>::DuelMulliganKey() + "|" + Opp().Key();
}

// R2-62 / USER ruling 5: Pyroclasm is not a blank "if the opponent has small creatures". Q6 default (board OR deck):
// the profile bit (the opponent's DECK plays them: a cleanup discard is about future turns), or an opposing creature
// with toughness <= 2 on the battlefield now (an Opalescence body is retyped with P/T = its mana value, so it counts).
bool GiantsDuel::SweeperLive(const GameState& s) const
{
    if (Opp().small_creatures) { return true; }
    const int me = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == me || p.def_absent) { continue; }
        if (!(p.card.IsCreature() || p.is_animated)) { continue; }
        if (p.EffectiveToughness() <= 2) { return true; }
    }
    return false;
}
