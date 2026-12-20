#pragma once
// FiveColour: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// FiveColourProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in FiveColourDuel.cpp.
// Planned: the deck's row in duel-deck-onboarding.md 3.1 and its batch in 4.2.
#include "DuelBase.h"

class FiveColourDuel final : public DuelBase<FiveColourProvider>
{
public:
    using DuelBase<FiveColourProvider>::DuelBase;
    const char* DuelName() const override;
    // DUEL-FETCH (MTG_DUEL_FETCH_DEFER, default off; DuelProviders.h DuelFetchDeferFront). Five Colour's goldfish fetch
    // doctrine (FiveColourProvider::FetchCandidates: enables_now, untapped, accel_new, spell_new, breadth, soft_new,
    // depth, colours) has no life term -- "A shock pays 2 life for the privilege, which the engine's own entry choice
    // already weighs" -- and its search width is the top pick only, so the ruled duel prune never sees a second
    // target. USER 2026-12-20: "goldfish should maintain the existing one and five colour should occasionally grab
    // basics to minimize life loss." So on a duel side, lever on, our own turn's crack: when the doctrine's top pick is
    // a shock and a basic target passes the deferral test (the colours the shock adds are covered elsewhere and the
    // remaining sources pay the hand's spell sets as well, turn by turn), that basic moves to the front. Every
    // other case -- and the goldfish provider, which this class is not -- keeps the doctrine's list unchanged.
    std::vector<std::string> FetchCandidates(const GameState& s, int controller, const CardParams& fetch_pp) const override;
};
