#pragma once
// W3-EOT (duel control-response architecture, section 6): "may cast at instant speed" for a CREATURE card, in one
// predicate every reader shares. Teferi, Mage of Zhalfir: "Creature cards you own that aren't on the battlefield have
// flash." (CardParams::creature_cards_you_own_have_flash.)
//
// Owner == controller in every route this engine has (no control-change of a Teferi crosses the duel channel yet: C8),
// so "creature cards YOU OWN" is read as "creature cards of the player who CONTROLS the Teferi". A projection of the
// other side's Teferi keeps its card name, so the predicate also reads true for player 1 of a duel active state when
// the responder controls one (DuelChannel TricksOf / the census read that).
//
// The grant is inert in goldfish (no priority window on the other side's turn; an end-step cast against a passive
// opponent is weakly dominated by the same cycle's main-phase cast -- the Snapcaster / Cathar Commando precedent), so
// only the duel's responder menus read it.
#include "GameState.h"
#include "../cards/CardDatabase.h"

// Does `player` control a permanent that gives its creature cards flash?
inline bool ControlsCreatureFlashGrant(const GameState& s, int player)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != player) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.creature_cards_you_own_have_flash) { return true; }
    }
    return false;
}

// May `player` cast the creature card `d` (not on the battlefield) at instant speed in `s`? Printed Flash, or a creature
// card under a grant. False for every non-creature (an instant is instant-speed by type; the callers test that).
inline bool CreatureHasFlashNow(const GameState& s, int player, const CardDefinition& d)
{
    if (!d.card.IsCreature()) { return false; }
    return d.card.HasKeyword(Keyword::Flash) || ControlsCreatureFlashGrant(s, player);
}

// A list-level read (no state): does this mainboard hold a creature-flash grant? (DuelChannel TricksOf: with one in the
// list, every creature card is a potential flash blocker.)
template <class CardRange>
inline bool ListHasCreatureFlashGrant(const CardRange& cards)
{
    for (const auto& c : cards)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && d->params.creature_cards_you_own_have_flash) { return true; }
    }
    return false;
}
