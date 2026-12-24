#pragma once
// Counterspells: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// CounterspellsProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in
// CounterspellsDuel.cpp (control-deck project, routing write-ahead 2026-12-24); expected: counter-on-the-stack
// responses (the WP10 instant-speed window), Mystic Sanctuary rebuys.
#include "DuelBase.h"

class CounterspellsDuel final : public DuelBase<CounterspellsProvider>
{
public:
    using DuelBase<CounterspellsProvider>::DuelBase;
    const char* DuelName() const override;
};
