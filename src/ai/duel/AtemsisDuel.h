#pragma once
// Atemsis: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// AtemsisProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider
// (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in AtemsisDuel.cpp (control-deck
// project, routing write-ahead 2026-12-24); expected: flash threats at the end of the opponent's turn, the counter
// suite, Narset's draw lock.
#include "DuelBase.h"

class AtemsisDuel final : public DuelBase<AtemsisProvider>
{
public:
    using DuelBase<AtemsisProvider>::DuelBase;
    const char* DuelName() const override;
};
