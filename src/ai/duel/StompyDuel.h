#pragma once
// Stompy Surprise: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// StompyProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in StompyDuel.cpp. Planned: WP16 (ruling 7: Vaultborn vs exile_removal), WP17 (ruling 6: Ghalta OffersPutSubset vs has_sweepers), WP18 (R2-61), Q9 (Natural Order contenders).
#include "DuelBase.h"

class StompyDuel final : public DuelBase<StompyProvider>
{
public:
    using DuelBase<StompyProvider>::DuelBase;
    const char* DuelName() const override;
};
