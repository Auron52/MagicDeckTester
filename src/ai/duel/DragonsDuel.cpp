#include "DragonsDuel.h"
// Dragons duel overrides (see DragonsDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* DragonsDuel::DuelName() const { return "DragonsDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool DragonsDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Dragon Tempest" || n == "Urza's Incubator";
}
