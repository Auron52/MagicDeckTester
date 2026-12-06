#pragma once
// Burn: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// BurnProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in BurnDuel.cpp. Planned: WP18 (R2-40 fixed-burn target axis, R2-51 Shard Volley hold).
#include "DuelBase.h"

class BurnDuel final : public DuelBase<BurnProvider>
{
public:
    using DuelBase<BurnProvider>::DuelBase;
    const char* DuelName() const override;
};
