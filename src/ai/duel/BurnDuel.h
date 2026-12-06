#pragma once
// Burn: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// BurnProvider and overrides only what a real opponent changes. This deck's duel overrides land here and in BurnDuel.cpp. WP18a: R2-40 (the opposing fixed-burn target axis) and R2-51 (a Volley aimed at a creature is never held), below.
#include "DuelBase.h"

class BurnDuel final : public DuelBase<BurnProvider>
{
public:
    using DuelBase<BurnProvider>::DuelBase;
    const char* DuelName() const override;
    // R2-40 (WP18a): the OPPOSING fixed-burn target axis (DuelBase.h, "the fixed-burn target axis").
    bool SearchesFixedBurnTargets() const override { return true; }
    bool PrunesOwnFixedBurnTargets() const override { return true; }
};
