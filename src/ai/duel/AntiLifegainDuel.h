#pragma once
// Anti-Lifegain: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// AntiLifegainProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in AntiLifegainDuel.cpp. Planned: WP18 (R2-46 Reverent Silence free cast), the exalted attack rule (duel-provider.md A.3).
#include "DuelBase.h"

class AntiLifegainDuel final : public DuelBase<AntiLifegainProvider>
{
public:
    using DuelBase<AntiLifegainProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
};
