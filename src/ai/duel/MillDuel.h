#pragma once
// Mill: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// MillProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in MillDuel.cpp. Planned: WP18 (R2-52 Surgical ranking, R2-53 Surgical payment, NeverCast -> false).
#include "DuelBase.h"

class MillDuel final : public DuelBase<MillProvider>
{
public:
    using DuelBase<MillProvider>::DuelBase;
    const char* DuelName() const override;
};
