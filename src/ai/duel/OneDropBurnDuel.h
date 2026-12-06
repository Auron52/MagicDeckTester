#pragma once
// 1 Drop Burn: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// OneDropBurnProvider and overrides only what a real opponent changes. This deck's duel overrides land here and in OneDropBurnDuel.cpp. WP18a: R2-40 (the opposing fixed-burn target axis), below.
#include "DuelBase.h"

class OneDropBurnDuel final : public DuelBase<OneDropBurnProvider>
{
public:
    using DuelBase<OneDropBurnProvider>::DuelBase;
    const char* DuelName() const override;
    // R2-40 (WP18a): the OPPOSING fixed-burn target axis (DuelBase.h, "the fixed-burn target axis").
    bool SearchesFixedBurnTargets() const override { return true; }
    bool PrunesOwnFixedBurnTargets() const override { return true; }
};
