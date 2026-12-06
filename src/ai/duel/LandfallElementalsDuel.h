#pragma once
// Landfall Elementals: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// LandfallElementalsProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in LandfallElementalsDuel.cpp. Planned: WP16 (ruling 10: Harbinger offers Fury vs small_creatures, Foundation Breaker vs relies_on_art_ench), WP12a (Fulminator).
#include "DuelBase.h"

class LandfallElementalsDuel final : public DuelBase<LandfallElementalsProvider>
{
public:
    using DuelBase<LandfallElementalsProvider>::DuelBase;
    const char* DuelName() const override;
};
