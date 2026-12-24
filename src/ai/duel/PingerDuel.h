#pragma once
// Pinger: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// PingerProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in PingerDuel.cpp (control-deck
// project, routing write-ahead 2026-12-24); expected: holding the pings for the opponent's creatures (deathtouch via
// Basilisk Collar / Gorgon's Head) instead of the goldfish face.
#include "DuelBase.h"

class PingerDuel final : public DuelBase<PingerProvider>
{
public:
    using DuelBase<PingerProvider>::DuelBase;
    const char* DuelName() const override;
};
