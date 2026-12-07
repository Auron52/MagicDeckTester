#pragma once
// Enchanted Evening: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// EnchantedEveningProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in EnchantedEveningDuel.cpp. Planned: WP14 (DefenderPermanentValue, lock-piece valuation), WP10b (response menu), duel-provider.md B.2 items 2/4/5 (tutor list, answer-first order, bottoming).
#include "DuelBase.h"

class EnchantedEveningDuel final : public DuelBase<EnchantedEveningProvider>
{
public:
    using DuelBase<EnchantedEveningProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    int DefenderPermanentValue(const GameState& s, int owner, int perm_index) const override;
};
