#pragma once
// Stompy Surprise: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// StompyProvider; every goldfish hook it does not override plays exactly as the goldfish provider.
//   WP16 (R2-63, USER duel ruling 7, 2026-12-06, on Natural Order's Vaultborn Tyrant: "That might make sense, but it is
//        less obvious to me. I suppose if our opponent is known for removal and especially the type that exiles (so
//        that Worldspine Wurm is not so great) it would be quite good because it refills our hand. Otherwise you
//        probably want the immediate threat."): TutorOffersRefillBody vs an exile_removal opponent profile.
// Planned: WP17 (ruling 6: Ghalta OffersPutSubset vs has_sweepers).
#include "DuelBase.h"

class StompyDuel final : public DuelBase<StompyProvider>
{
public:
    using DuelBase<StompyProvider>::DuelBase;
    const char* DuelName() const override;
    // The tutor contenders read the opponent profile, and a mulligan's bottoming plays them out.
    std::string DuelMulliganKey() const override;

protected:
    bool TutorOffersRefillBody() const override;
    // ST3 (TEMPORARY A/B lever MTG_DUEL_STOMPY_ST3, default OFF; docs/design/duel-threat-tiers-draft.md section 7):
    // the opponent holds an untapped creature or a Parallax Wave with a fade counter.
    bool TutorKillContested(const GameState& s, int controller) const override;
};
