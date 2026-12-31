#include "MidrangeBurnDuel.h"
#include "DeckPrunes.h"
// MidrangeBurn duel overrides (see MidrangeBurnDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* MidrangeBurnDuel::DuelName() const { return "MidrangeBurnDuel"; }

namespace
{
bool GenericDiscardOn()
{
    static const bool env = EnvOn("MTG_MIDBURN_DUEL_GENERIC_DISCARD");
    return heurarm::Flag(heurarm::MIDBURN_DUEL_GENERIC_DISCARD, env);
}
}  // namespace

std::vector<int> MidrangeBurnDuel::CleanupDiscardCandidates(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (GenericDiscardOn()) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return MidrangeBurnProvider::CleanupDiscardCandidates(s, required_pieces);
}

std::vector<int> MidrangeBurnDuel::CleanupDiscardShedOrder(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (GenericDiscardOn()) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return MidrangeBurnProvider::CleanupDiscardShedOrder(s, required_pieces);
}

bool MidrangeBurnDuel::CleanupDiscardShedStable() const
{
    if (GenericDiscardOn()) { return true; }
    return MidrangeBurnProvider::CleanupDiscardShedStable();
}

// ---- prunes-deck items 10 and 11 (duel/DeckPrunes.h) -------------------------------------------------------------------
bool MidrangeBurnDuel::RestrictsFixedBurnCreatureTargets() const
{
    return deckprune::MBurnMustKillOn() || DuelBase<MidrangeBurnProvider>::RestrictsFixedBurnCreatureTargets();
}

bool MidrangeBurnDuel::FixedBurnCreatureTargetAdmitted(const GameState& s, int caster, const CardDefinition& d,
                                                       const Permanent& target) const
{
    if (!DuelBase<MidrangeBurnProvider>::FixedBurnCreatureTargetAdmitted(s, caster, d, target)) { return false; }
    return !deckprune::MBurnMustKillOn() || deckprune::BurnCreatureTargetAdmitted(s, caster, target);
}

bool MidrangeBurnDuel::LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const
{
    if (!DuelBase<MidrangeBurnProvider>::LandPlayOffered(s, controller, def)) { return false; }
    return !deckprune::MBurnT1MountainOn() || deckprune::FirstLandOffered(s, controller, def);
}

bool MidrangeBurnDuel::GreedyLandHonoursOffer() const
{
    return deckprune::MBurnT1MountainOn() || DuelBase<MidrangeBurnProvider>::GreedyLandHonoursOffer();
}
