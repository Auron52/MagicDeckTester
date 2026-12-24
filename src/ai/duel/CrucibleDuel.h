#pragma once
// Crucible: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// CrucibleProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in CrucibleDuel.cpp
// (control-deck project, routing write-ahead 2026-12-24); expected: Wasteland / Strip Mine recursion against the
// opponent's lands, Maze of Ith, the discard spells.
#include "DuelBase.h"

class CrucibleDuel final : public DuelBase<CrucibleProvider>
{
public:
    using DuelBase<CrucibleProvider>::DuelBase;
    const char* DuelName() const override;
};
