#pragma once
// P24 / E42 (control decks batch 5): THE ONE "can't be countered" PREDICATE.
//
// Every counter-LEGALITY read in the engine asks this, never `params.cant_be_countered` directly: a counter is offered
// against a spell, a self-target counter rider counters its X, a duel model predicts a counter, only when this says
// the spell CAN be countered now. Two sources make a spell uncounterable (CR 101.2: the "can't" wins):
//   * the card's own text ("This spell can't be countered": Niv-Mizzet, Parun; Abrupt Decay; Supreme Verdict) --
//     CardParams::cant_be_countered;
//   * a rule-modifying effect on its CONTROLLER this turn ("Spells you control can't be countered this turn": Veil of
//     Summer) -- added by the Veil commit as a per-player turn lock. It covers spells already on the stack AND spells
//     cast later in the turn (the Veil ruling), so it is read at the moment the counter would apply, never stamped at
//     cast time.
//
// `caster` is the spell's controller IN `s`'s FRAME (players[] index of `s`; a 2HG second head is the team, index 1).
//
// WHY ONE PLACE: before E42 there were ~30 raw reads (the duel's FactsOf, the goldfish self-target rider's emission
// and its ~15 resolution-shape readers, apply_one, the executor, the viewer labels, the control injector). A rule that
// is read in thirty places drifts: one missed site leaves a counter that ignores Veil's lock, a silent mis-model.
//
// A counter that does something ELSE besides countering (Remand's / Dismiss's draw, Rewind's untap, Arcane Denial's
// delayed draws) still TARGETS an uncounterable spell and still RESOLVES for its extras -- it counters nothing (C3, the
// duel menus; the goldfish rider's "X resolves" shape). A counter that ONLY counters is dominated by passing there.
#include "GameState.h"
#include "../cards/CardDatabase.h"

// The PRINTED half alone ("This spell can't be countered"), for the readers that distinguish a rider variant's SHAPE
// (the printed shape vs the turn lock's stamped one, CastRiders::remand_lock_resolves) -- never a legality read: a
// counter's legality is SpellUncounterableNow. Named here so no raw member read lives outside this file.
inline bool SpellUncounterablePrinted(const CardDefinition& d) { return d.params.cant_be_countered; }

inline bool SpellUncounterableNow(const GameState& s, const CardDefinition& d, int caster)
{
    return SpellUncounterablePrinted(d)
        || (s.turn_player_locks2 != 0 && SpellsUncounterableLockNow(s, caster));   // P24: Veil of Summer's lock
}
