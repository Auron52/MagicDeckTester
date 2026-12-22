#pragma once
// MidrangeBurn: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// MidrangeBurnProvider and overrides only what a real opponent changes (logs/duel/midburn/audit.md).
// The goldfish provider already searches the opposing fixed-burn targets (SearchesFixedBurnTargets true) and prunes
// only OUR OWN single-target burn targets, so BurnDuel's R2-40 overrides are inherited as they are.
#include "DuelBase.h"

class MidrangeBurnDuel final : public DuelBase<MidrangeBurnProvider>
{
public:
    using DuelBase<MidrangeBurnProvider>::DuelBase;
    const char* DuelName() const override;
    // MTG_MIDBURN_DUEL_GENERIC_DISCARD (ai/HeuristicArm.h, DEFAULT OFF, USER-owned): the goldfish cleanup bucket assumes
    // burn is only face damage, our creatures are never blocked and our life never matters. Lever on: the duel uses the
    // generic searched discard ranking instead (every candidate kept: the shed order is not collapsed to one).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
};
