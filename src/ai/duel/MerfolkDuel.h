#pragma once
// Merfolk: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// MerfolkProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in MerfolkDuel.cpp. Planned: WP18 (R2-59 Tide Shaper kicker prune).
#include "DuelBase.h"

class MerfolkDuel final : public DuelBase<MerfolkProvider>
{
public:
    using DuelBase<MerfolkProvider>::DuelBase;
    const char* DuelName() const override;
};
