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

// R2-54. The goldfish table declares AgeCounters MORE-dominates ("more age is more fuel": every counter gifts one
// more Survivor per upkeep and the gift is pure upside vs a passive opponent). In a duel each gifted Survivor is a
// real attacker / blocker for the opponent, so the axis is no longer monotone: fail closed to exact equality, the
// generic default. Every other axis keeps the deck's goldfish direction. A WIDENING only (fewer states dominated).
DomDir CreatureGivingDuel::DominanceAxisDirection(DomAxis a) const
{
    if (a == DomAxis::AgeCounters) { return DomDir::EqualRequired; }
    return CreatureGivingProvider::DominanceAxisDirection(a);
}

// R2-55. The searched Defense of the Heart menu's DOMINANCE fold drops a list with a free slot while a free-gain card
// still has a spare copy. Its proof for Varchild's War-Riders was "every opposing creature only feeds our drains",
// false once the gifted Survivors cross to a real opponent: a War-Riders put is no longer weakly dominant, so it is
// not free-gain here. Suture Priest, the Wardens and Birds keep their goldfish proof (an extra one of them on our
// side gives the opponent nothing). A WIDENING only (the fold drops fewer lists).
bool CreatureGivingDuel::SacTutorFreeGainPut(const CardDefinition& d) const
{
    if (d.card.m_name.str() == "Varchild's War-Riders") { return false; }
    return CreatureGivingProvider::SacTutorFreeGainPut(d);
}

// R2-56 (round-2 Q4 default, USER-owned). The goldfish rule pins a land tutor to Forbidden Orchard while one is in the
// library ("the gift is pure upside"). In a duel the gift arms the opponent, so the full generic list returns with the
// Orchard ORDERED FIRST: the USER's pick stays the first branch, and the search may now take a land that gifts
// nothing. Non-land tutors are the goldfish provider's. A WIDENING only.
std::vector<std::string> CreatureGivingDuel::TutorCandidates(const GameState& s, int controller,
                                                             const CardParams& pp) const
{
    std::vector<std::string> pinned = CreatureGivingProvider::TutorCandidates(s, controller, pp);
    if (pinned.size() != 1 || pinned.front() != "Forbidden Orchard") { return pinned; }
    std::vector<std::string> full = GenericProvider::TutorCandidates(s, controller, pp);
    std::vector<std::string> out{ "Forbidden Orchard" };
    for (std::string& n : full)
    {
        if (n != "Forbidden Orchard") { out.push_back(std::move(n)); }
    }
    return out;
}

// WP20 (round-2 Q4 (iii), USER 2026-12-06: "If you are gaining life it is probably safe to always gift."). A PRUNE of
// the driver's gift-vs-hold search: while `controller` controls a watcher that pays us for an OPPOSING creature
// entering, every gift is taken. Param-keyed: Soul Warden / Essence Warden (any_creature_enters_lifegain: "Whenever
// another creature enters, you gain 1 life" -- either side's creature) and Suture Priest (opp_creature_enters_life_loss:
// "Whenever a creature an opponent controls enters, you may have that player lose 1 life"). Note Suture Priest's GAIN
// half (own_creature_enters_lifegain) watches only OUR creatures, so a gift never triggers it; its drain half does, and
// a drain favours gifting at least as much as a gain (the oracle text, read from cards.json, corrects the brief's
// "gain half" reading).
bool CreatureGivingDuel::DuelGiftAlwaysTaken(const GameState& s, int controller) const
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && (d->params.any_creature_enters_lifegain > 0 || d->params.opp_creature_enters_life_loss > 0))
        { return true; }
    }
    return false;
}
