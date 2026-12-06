#include "CreatureGivingDuel.h"
// Creature Giving duel overrides (see CreatureGivingDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* CreatureGivingDuel::DuelName() const { return "CreatureGivingDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool CreatureGivingDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Defense of the Heart";
}
