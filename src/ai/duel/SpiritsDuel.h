#pragma once
// Spirits: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// SpiritsProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in SpiritsDuel.cpp. Planned: WP18 (R2-60 Usher post-combat main), fetch width (duel-provider.md B.0).
#include "DuelBase.h"

class SpiritsDuel final : public DuelBase<SpiritsProvider>
{
public:
    using DuelBase<SpiritsProvider>::DuelBase;
    const char* DuelName() const override;
};
