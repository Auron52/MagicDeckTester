#pragma once
// Giants: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// GiantsProvider; every goldfish hook it does not override plays exactly as the goldfish provider.
//   WP16 (R2-62, USER duel ruling 5, 2026-12-06, on the Pyroclasm-first cleanup discard: "Not if the opponent has small
//        creatures."): SweeperLive. Q6 default: "small creatures" = an opposing creature with toughness <= 2 on the
//        battlefield now (Opalescence-animated enchantments count) OR the opponent profile's small_creatures bit.
//   WP16 (USER on Q6, 2026-12-06: "I suppose so, but you shouldn't cast it unless it opens a way to kill the creatures. I
//        suppose double Pyroclasm is one such option for 3-4 toughness."): OffersCastNow, a provider PRUNE on the
//        symmetric sweeper's cast -- offered only when it can kill at least one opposing creature, counting every
//        sweeper copy in hand (two Pyroclasms = 4 to each) and the largest targeted burn spell in hand.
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
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;

protected:
    bool SweeperLive(const GameState& s) const override;
};
