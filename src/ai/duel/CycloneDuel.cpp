#include "CycloneDuel.h"
// Unpredictable Cyclone duel overrides (see CycloneDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* CycloneDuel::DuelName() const { return "CycloneDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool CycloneDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Unpredictable Cyclone";
}
