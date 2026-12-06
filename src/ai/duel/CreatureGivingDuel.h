#pragma once
// Creature Giving: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CreatureGivingProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in CreatureGivingDuel.cpp. Planned: WP18 (R2-54 / R2-55 War-Riders folds, DominanceOpponentBoard), WP12a (Orchard, cumulative upkeep).
#include "DuelBase.h"

class CreatureGivingDuel final : public DuelBase<CreatureGivingProvider>
{
public:
    using DuelBase<CreatureGivingProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
};
