#pragma once
// Critter Lifegain: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CritterLifegainProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in CritterLifegainDuel.cpp. Planned: WP19d (R2-64 Heliod targets), WP12a (Ajani 0: OffersOpponentWipeAbility), Q3 (TuckRemovalX).
#include "DuelBase.h"

class CritterLifegainDuel final : public DuelBase<CritterLifegainProvider>
{
public:
    using DuelBase<CritterLifegainProvider>::DuelBase;
    const char* DuelName() const override;
};
