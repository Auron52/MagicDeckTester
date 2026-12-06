#pragma once
// Prevent Damage: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// PreventDamageProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in PreventDamageDuel.cpp. Planned: WP15 (rulings 8, 9: Living Wish list, Quake / Pyrohemia SweepXCandidates).
#include "DuelBase.h"

class PreventDamageDuel final : public DuelBase<PreventDamageProvider>
{
public:
    using DuelBase<PreventDamageProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
};
