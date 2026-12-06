#pragma once
// Merfolk: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits MerfolkProvider
// and overrides only what assumes a passive opponent (WP18, widen-only):
//   * R2-59  kicked Tide Shaper's land target: every land again (identity-folded), not "one opposing land, none once an
//            opposing Island exists" -- a real opponent uses its mana, so WHICH land becomes an Island matters.
#include "DuelBase.h"

class MerfolkDuel final : public DuelBase<MerfolkProvider>
{
public:
    using DuelBase<MerfolkProvider>::DuelBase;
    const char* DuelName() const override;
    std::vector<int> KickedIslandizeTargets(const GameState& s, int controller) const override;
};
