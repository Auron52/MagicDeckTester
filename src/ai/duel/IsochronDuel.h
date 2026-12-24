#pragma once
// Isochron: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// IsochronProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in IsochronDuel.cpp
// (control-deck project, routing write-ahead 2026-12-24); expected: Orim's Chant / Memory Lapse off Isochron Scepter
// on the opponent's turn.
#include "DuelBase.h"

class IsochronDuel final : public DuelBase<IsochronProvider>
{
public:
    using DuelBase<IsochronProvider>::DuelBase;
    const char* DuelName() const override;
};
