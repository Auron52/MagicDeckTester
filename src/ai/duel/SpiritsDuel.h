#pragma once
// Spirits: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits SpiritsProvider
// and overrides only what assumes a passive opponent (WP18, widen-only):
//   * R2-60  the post-combat main. The goldfish phase opens only for Usher of the Fallen's boast and admits only boast
//            activations, sound only because combat changes nothing a goldfish main 1 could not see. Against a real
//            opponent combat changes the board (blocks, Parallax Wave exiles), so the phase opens on every turn of a
//            real duel with the FULL menu.
#include "DuelBase.h"

class SpiritsDuel final : public DuelBase<SpiritsProvider>
{
public:
    using DuelBase<SpiritsProvider>::DuelBase;
    const char* DuelName() const override;
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const override;
};
