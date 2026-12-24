#pragma once
// Madness: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// MadnessProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in MadnessDuel.cpp (control-deck
// project, routing write-ahead 2026-12-24); expected: Jaya Ballard / Squee discard outlets at instant speed, the
// burn's creature targets.
#include "DuelBase.h"

class MadnessDuel final : public DuelBase<MadnessProvider>
{
public:
    using DuelBase<MadnessProvider>::DuelBase;
    const char* DuelName() const override;
};
