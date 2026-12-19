#include "GiantsDuel.h"
// Giants duel overrides (see GiantsDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.
#include "../../cards/CardDatabase.h"
#include "../../core/GameState.h"
#include "../Blocking.h"   // ctrlblock::IsIndestructible (PermanentIndestructible: printed or a lord's grant)

#include <algorithm>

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

// USER on Q6 (2026-12-06): "you shouldn't cast it unless it opens a way to kill the creatures. I suppose double
// Pyroclasm is one such option for 3-4 toughness." A RESTRICTION at the CollectActions choke point (search,
// breakpoint continuations, rollouts and d0 re-solves inherit it; the idle pass is untouched): the symmetric sweeper
// (damage_all_creatures) is offered only when some opposing creature (not indestructible) has toughness, net of the
// damage already marked on it, within reach of ALL the sweeper damage in hand (each copy adds its damage to every
// creature) plus the largest targeted noncreature burn spell in hand ("other damage in hand that completes a kill").
// Mana to cast the whole kill is NOT required here: the search prices that. Any other card: the goldfish answer.
bool GiantsDuel::OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const
{
    if (!DuelBase<GiantsProvider>::OffersCastNow(s, controller, def)) { return false; }
    if (def.params.damage_all_creatures <= 0) { return true; }
    int sweep = 0, burn = 0;
    for (const Card& hc : s.players[static_cast<std::size_t>(controller)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(hc);
        if (d == nullptr) { continue; }
        if (d->params.damage_all_creatures > 0) { sweep += d->params.damage_all_creatures; continue; }
        if (d->params.damage > 0 && !d->card.IsCreature()
            && (d->params.targeting == Targeting::Any || d->params.targeting == Targeting::Creature))
        { burn = std::max(burn, d->params.damage); }
    }
    sweep = std::max(sweep, def.params.damage_all_creatures);   // the cast copy, wherever it is cast from
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == controller || p.def_absent) { continue; }
        if (!(p.card.IsCreature() || p.is_animated)) { continue; }
        if (ctrlblock::IsIndestructible(s, p)) { continue; }
        if (p.EffectiveToughness() - p.damage <= sweep + burn) { return true; }
    }
    return false;
}
