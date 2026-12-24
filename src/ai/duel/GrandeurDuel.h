#pragma once
// Grandeur: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// GrandeurProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in GrandeurDuel.cpp
// (control-deck project, routing write-ahead 2026-12-24); expected: Linessa's Grandeur bounce and Oriss's Grandeur tap
// of the opponent's creatures, the reanimation targets.
#include "DuelBase.h"

class GrandeurDuel final : public DuelBase<GrandeurProvider>
{
public:
    using DuelBase<GrandeurProvider>::DuelBase;
    const char* DuelName() const override;
};
