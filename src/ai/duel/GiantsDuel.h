#pragma once
// Giants: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// GiantsProvider; every goldfish hook it does not override plays exactly as the goldfish provider.
//   WP16 (R2-62, USER duel ruling 5, 2026-12-06, on the Pyroclasm-first cleanup discard: "Not if the opponent has small
//        creatures."): SweeperLive. Q6 default: "small creatures" = an opposing creature with toughness <= 2 on the
//        battlefield now (Opalescence-animated enchantments count) OR the opponent profile's small_creatures bit.
// Planned: WP18 (R2-40 burn axis).
#include "DuelBase.h"

class GiantsDuel final : public DuelBase<GiantsProvider>
{
public:
    using DuelBase<GiantsProvider>::DuelBase;
    const char* DuelName() const override;
    // R2-40 (WP18a): offer opposing fixed-burn targets.
    bool SearchesFixedBurnTargets() const override { return true; }
    bool PrunesOwnFixedBurnTargets() const override { return true; }
    // The cleanup-discard buckets read the opponent profile during duel mulligans.
    std::string DuelMulliganKey() const override;

protected:
    bool SweeperLive(const GameState& s) const override;
};
