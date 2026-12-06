#pragma once
// Critter Lifegain: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// CritterLifegainProvider and overrides only what assumes a passive opponent (WP19d / WP19e, widen-only):
//   * R2-64  Heliod, Sun-Crowned's lifelink grant: the TARGET is searched (one variant per identity class of the useful
//            targets, the ranked pick first) in a real duel, instead of the resolver's highest-power single pick --
//            against blockers, which creature carries lifelink (its toughness, whether it connects) matters.
//   * R2-37  Unexpectedly Absent (USER Q3 2026-12-06: "Yes, enable it."): cast in a real duel against every opposing
//            nonland permanent (TurnSolver emits one variant per identity class of the targets), X searched over
//            {0, 1, the owner's library size}. The goldfish doctrine ("Unexpectedly Absent we can just not cast for
//            now", 2026-08-14) stays: the base class's prune answers everywhere else. Main-phase (own-turn) casts only:
//            casting it on the opponent's turn needs the response-window driver hooks (R2-14 / WP10c).
// NOT covered (owed; needs an engine plan-level axis, see duel-audit-round2.md R2-64): Heliod's per-life-gain-event
// +1/+1 counter target is still the provider / default single pick (LifegainCounterTarget).
#include "DuelBase.h"

class CritterLifegainDuel final : public DuelBase<CritterLifegainProvider>
{
public:
    using DuelBase<CritterLifegainProvider>::DuelBase;
    const char* DuelName() const override;
    bool SearchesLifelinkGrantTarget(const GameState& s) const override;
    bool OffersTuckRemovalCast(const GameState& s, const CardDefinition& def, bool self_target) const override;
    void TuckRemovalX(const GameState& s, int controller, const CardDefinition& def, int max_affordable,
                      std::vector<int>& xs) const override;
};
