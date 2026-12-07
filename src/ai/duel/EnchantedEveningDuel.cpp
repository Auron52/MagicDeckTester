#include "EnchantedEveningDuel.h"
#include <algorithm>
// Enchanted Evening duel overrides (see EnchantedEveningDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* EnchantedEveningDuel::DuelName() const { return "EnchantedEveningDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool EnchantedEveningDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Opalescence" || n == "Enchanted Evening" || n == "Parallax Wave";
}

// R2-47: a block or sacrifice that trades an enchantment creature away also loses its engine effect.
// These are board points, below the leaf's survival and race clocks. The projected names carry " (opp)";
// prefix matching works on both the real and projected board. Fade counters are public in Snapshot.
int EnchantedEveningDuel::DefenderPermanentValue(const GameState& s, int owner, int perm_index) const
{
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    if (p.controller_index != owner) { return 0; }
    const std::string n = p.card.m_name.str();
    auto is = [&](const char* name) { return n == name || n == std::string(name) + " (opp)"; };
    if (is("Opalescence") || is("Enchanted Evening")) { return 30; }
    if (is("Enchantress's Presence")) { return 18; }
    if (is("Sterling Grove")) { return 18; }
    if (is("Parallax Wave")) { return 8 + 4 * std::max(0, p.fade_counters); }
    return 0;
}
