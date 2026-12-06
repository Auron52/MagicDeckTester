#pragma once
// Unpredictable Cyclone: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CycloneProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in CycloneDuel.cpp. Planned: WP13 (Toxic Deluge: pruned iff no opposing creature; SweepXCandidates), fetch width (duel-provider.md B.0).
#include "DuelBase.h"

class CycloneDuel final : public DuelBase<CycloneProvider>
{
public:
    using DuelBase<CycloneProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
};
