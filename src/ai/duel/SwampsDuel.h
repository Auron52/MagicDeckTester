#pragma once
// Swamps: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// SwampsProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in SwampsDuel.cpp (control-deck
// project, routing write-ahead 2026-12-24); expected: the discard suite (Hymn to Tourach, Inquisition, Thoughtseize,
// Mind Twist) and the removal targets.
#include "DuelBase.h"

class SwampsDuel final : public DuelBase<SwampsProvider>
{
public:
    using DuelBase<SwampsProvider>::DuelBase;
    const char* DuelName() const override;
};
