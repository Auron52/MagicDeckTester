#pragma once
// Critter Lifegain: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CritterLifegainProvider and overrides only what assumes a passive opponent (WP19d, widen-only):
//   * R2-64  Heliod, Sun-Crowned's lifelink grant: the TARGET is searched (one variant per identity class of the useful
//            targets, the ranked pick first) in a real duel, instead of the resolver's highest-power single pick --
//            against blockers, which creature carries lifelink (its toughness, whether it connects) matters.
// NOT covered (owed; needs an engine plan-level axis, see duel-audit-round2.md R2-64): Heliod's per-life-gain-event
// +1/+1 counter target is still the provider / default single pick (LifegainCounterTarget).
// NOT covered: round-2 Q3 (Unexpectedly Absent in this class) -- see duel-audit-round2.md R2-37.
#include "DuelBase.h"

class CritterLifegainDuel final : public DuelBase<CritterLifegainProvider>
{
public:
    using DuelBase<CritterLifegainProvider>::DuelBase;
    const char* DuelName() const override;
    bool SearchesLifelinkGrantTarget(const GameState& s) const override;
};
