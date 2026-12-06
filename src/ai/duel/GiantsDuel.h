#pragma once
// Giants: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// GiantsProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in GiantsDuel.cpp. Planned: WP16 (ruling 5: Pyroclasm kept vs small creatures), WP18 (R2-40 burn axis).
#include "DuelBase.h"

class GiantsDuel final : public DuelBase<GiantsProvider>
{
public:
    using DuelBase<GiantsProvider>::DuelBase;
    const char* DuelName() const override;
    // R2-40 (WP18a): the OPPOSING fixed-burn target axis (DuelBase.h, "the fixed-burn target axis").
    bool SearchesFixedBurnTargets() const override { return true; }
    bool PrunesOwnFixedBurnTargets() const override { return true; }
};
