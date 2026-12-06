#pragma once
// Dragons: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// DragonsProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in DragonsDuel.cpp. Planned: WP18 (R2-40 burn axis).
#include "DuelBase.h"

class DragonsDuel final : public DuelBase<DragonsProvider>
{
public:
    using DuelBase<DragonsProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
};
