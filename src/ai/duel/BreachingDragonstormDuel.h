#pragma once
// Breaching Dragonstorm: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// BreachingDragonstormProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in BreachingDragonstormDuel.cpp. Planned: none planned yet.
#include "DuelBase.h"

class BreachingDragonstormDuel final : public DuelBase<BreachingDragonstormProvider>
{
public:
    using DuelBase<BreachingDragonstormProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
};
