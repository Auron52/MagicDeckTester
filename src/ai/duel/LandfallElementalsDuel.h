#pragma once
// Landfall Elementals: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// LandfallElementalsProvider; every goldfish hook it does not override plays exactly as the goldfish provider.
//   WP16 (R2-58, USER duel ruling 10, 2026-12-06, on Flamekin Harbinger's list: "Yes, they should be searchable in the
//        specific situations where they are good. When your opponent plays small creatures you might want Fury and
//        when they rely on certain Artifacts or Enchantments you might want Foundation Breaker."): TutorCandidates.
// Planned: WP12a (Fulminator).
#include "DuelBase.h"

class LandfallElementalsDuel final : public DuelBase<LandfallElementalsProvider>
{
public:
    using DuelBase<LandfallElementalsProvider>::DuelBase;
    const char* DuelName() const override;
    // The Harbinger list reads the opponent profile, and a mulligan's bottoming plays it out.
    std::string DuelMulliganKey() const override;
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
};
