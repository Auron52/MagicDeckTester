#include "PreventDamageDuel.h"
// Prevent Damage duel overrides (see PreventDamageDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* PreventDamageDuel::DuelName() const { return "PreventDamageDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool PreventDamageDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Manabarbs";
}
