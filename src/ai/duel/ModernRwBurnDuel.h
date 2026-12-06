#pragma once
// Modern RW Burn: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// ModernRwBurnProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in ModernRwBurnDuel.cpp. Planned: WP18 (R2-40 burn axis), the exalted attack rule it inherits from AntiLifegain.
#include "DuelBase.h"

class ModernRwBurnDuel final : public DuelBase<ModernRwBurnProvider>
{
public:
    using DuelBase<ModernRwBurnProvider>::DuelBase;
    const char* DuelName() const override;
};
