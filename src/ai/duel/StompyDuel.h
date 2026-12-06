#pragma once
// Stompy Surprise: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// StompyProvider; every goldfish hook it does not override plays exactly as the goldfish provider.
//   WP16 (R2-63, USER duel ruling 7, 2026-12-06, on Natural Order's Vaultborn Tyrant: "That might make sense, but it is
//        less obvious to me. I suppose if our opponent is known for removal and especially the type that exiles (so
//        that Worldspine Wurm is not so great) it would be quite good because it refills our hand. Otherwise you
//        probably want the immediate threat."): TutorOffersRefillBody vs an exile_removal opponent profile.
// Planned: WP17 (ruling 6: Ghalta OffersPutSubset vs has_sweepers), WP18 (R2-61).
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
    // R2-61 (WP18, widen-only): the search host's board-lethal short-circuit is OFF in a duel. Its premise is that a
    // projected combat kill cannot fail, so the attack-only plan dominates every cast subset. Against a real opponent
    // the defender's searched blocks and its Parallax Wave response can differ from the projection, and an extra
    // attacker or a post-combat board is then a real line, so the full cast-subset walk runs. (The greedy policy
    // beyond the horizon keeps its own verified cut, MTG_GREEDY_LETHAL_STOP, which does not read this hook.)
    bool UseLethalShortCircuit() const override { return false; }
};
