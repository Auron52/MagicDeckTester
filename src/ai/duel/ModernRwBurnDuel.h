#pragma once
// Modern RW Burn: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// ModernRwBurnProvider and overrides only what a real opponent changes. This deck's duel overrides land here and in ModernRwBurnDuel.cpp. WP18a: R2-40 (the opposing fixed-burn target axis), below. Planned: the exalted attack rule it inherits from AntiLifegain.
#include "DuelBase.h"

class ModernRwBurnDuel final : public DuelBase<ModernRwBurnProvider>
{
public:
    using DuelBase<ModernRwBurnProvider>::DuelBase;
    const char* DuelName() const override;
    // R2-40 (WP18a): the OPPOSING fixed-burn target axis (DuelBase.h, "the fixed-burn target axis").
    bool SearchesFixedBurnTargets() const override { return true; }
    bool PrunesOwnFixedBurnTargets() const override { return true; }
};
