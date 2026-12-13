#pragma once
#include "GameState.h"
#include "../cards/CardDatabase.h"

// Information permission, not casting/land-drop timing. Kept below SpellEffects
// so the actual-draw observer and every search visibility reader share it.
inline bool LibraryTopLookableFor(const GameState& s, int controller)
{
    if (controller < 0 || controller > 1) { return false; }
    if (s.players[controller].library.CastingNewTopHidden()) { return false; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller || p.def_absent || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d && (d->params.library_top_revealed || d->params.library_top_look
            || d->params.play_lands_from_library_top || d->params.cast_merfolk_from_library_top
            || d->params.cast_spells_from_library_top))
        { return true; }
    }
    return false;
}
inline bool LibraryTopLookable(const GameState& s)
{ return LibraryTopLookableFor(s, s.active_player_index); }
