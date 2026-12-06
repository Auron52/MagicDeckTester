#pragma once
// 1 Drop Burn: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// OneDropBurnProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in OneDropBurnDuel.cpp. Planned: WP18 (R2-40 burn axis).
#include "DuelBase.h"

class OneDropBurnDuel final : public DuelBase<OneDropBurnProvider>
{
public:
    using DuelBase<OneDropBurnProvider>::DuelBase;
    const char* DuelName() const override;
};
