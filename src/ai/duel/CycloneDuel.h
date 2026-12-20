#pragma once
// Unpredictable Cyclone: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CycloneProvider; its duel overrides land here and in CycloneDuel.cpp.
//   * WP13 (USER ruling 2, 2026-12-06): Toxic Deluge is CAST in the duel (CastsModelledInertCard; the goldfish provider
//     still never casts it, USER ruling 2026-10-27), pruned while the opponent controls no creature (OffersCastNow),
//     and its X menu restricted to {kill every opposing creature, plus a lower opposing breakpoint that spares our own
//     creatures that X kills} (SweepXCandidates). The search branches over what is left.
// Planned: fetch width (duel-provider.md B.0).
#include "DuelBase.h"

class CycloneDuel final : public DuelBase<CycloneProvider>
{
public:
    using DuelBase<CycloneProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    bool CastsModelledInertCard(const CardDefinition& def) const override;
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    void SweepXCandidates(const GameState& s, int controller, const CardDefinition& def,
                          std::vector<int>& xs) const override;
};
