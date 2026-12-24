#pragma once
// Humility: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// HumilityProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in HumilityDuel.cpp
// (control-deck project, routing write-ahead 2026-12-24); expected: the Curses' enchanted player (the opponent),
// Humility against the opponent's creatures, Living Plane.
#include "DuelBase.h"

class HumilityDuel final : public DuelBase<HumilityProvider>
{
public:
    using DuelBase<HumilityProvider>::DuelBase;
    const char* DuelName() const override;
};
