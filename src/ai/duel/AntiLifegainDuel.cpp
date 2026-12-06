#include "AntiLifegainDuel.h"
// Anti-Lifegain duel overrides (see AntiLifegainDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* AntiLifegainDuel::DuelName() const { return "AntiLifegainDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool AntiLifegainDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Tainted Remedy";
}

// R2-46 (duel-audit-round2.md, HIGH). Reverent Silence: "If you control a Forest, rather than pay this spell's mana cost,
// you may have each other player gain 6 life. Destroy all enchantments." The goldfish rule offers the free mode only with
// a Tainted Remedy backing it (the 6 becomes damage) because against a passive opponent the wipe hits only our own
// Aria / Remedy. In a duel the opponent's enchantments are real (Enchanted Evening: every permanent is one), so the free
// wipe is REMOVAL in its own right. Offered whenever the opponent controls an enchantment; with none it would only feed
// the opponent 6 life and destroy our own enchantments, so it stays out (the ruling-2 shape: "If they have no creatures,
// though, it can remain pruned"). A widening only: the backed (Remedy) route is unchanged, and the search judges the
// trade (the opponent's +6, our own enchantments) against the board it buys.
bool AntiLifegainDuel::OffersUnbackedAltWipe(const GameState& s, int controller, const CardDefinition& def) const
{
    if (!def.params.destroy_all_enchantments) { return false; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller && p.card.IsEnchantment()) { return true; }
    }
    return false;
}

// The cast-time guard (AIEngine cast_by_name, the rollout's apply) re-checks this on the realized board: a removal wipe
// the search committed still goes through while an opposing enchantment remains. EMISSION (at_cast_time == false) is
// unchanged, so the greedy / playout consumer keeps the goldfish gate exactly (the search-node route is
// OffersUnbackedAltWipe, read by the engine).
bool AntiLifegainDuel::ShouldEmitRiskyAltPayload(const GameState& s, int controller, const CardDefinition& def,
                                                 bool at_cast_time) const
{
    if (AntiLifegainProvider::ShouldEmitRiskyAltPayload(s, controller, def, at_cast_time)) { return true; }
    return at_cast_time && OffersUnbackedAltWipe(s, controller, def);
}
