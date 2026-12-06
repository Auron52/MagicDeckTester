#pragma once
// RedElementals: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// RedElementalsProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in RedElementalsDuel.cpp.
// Planned: the deck's row in duel-deck-onboarding.md 3.1 and its batch in 4.2.
#include "DuelBase.h"

class RedElementalsDuel final : public DuelBase<RedElementalsProvider>
{
public:
    using DuelBase<RedElementalsProvider>::DuelBase;
    const char* DuelName() const override;
};
