#pragma once
// Arcane: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// ArcaneProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in ArcaneDuel.cpp (control-deck
// project, routing write-ahead 2026-12-24); expected: splice targets (Glacial Ray's creature or face), Eerie
// Procession timing.
#include "DuelBase.h"

class ArcaneDuel final : public DuelBase<ArcaneProvider>
{
public:
    using DuelBase<ArcaneProvider>::DuelBase;
    const char* DuelName() const override;
};
