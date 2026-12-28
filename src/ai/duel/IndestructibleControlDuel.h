#pragma once
// Indestructible Control: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1). It inherits
// IndestructibleControlProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in
// IndestructibleControlDuel.cpp once the USER rules on the drafts in docs/design/control-decks-user-questions.md
// ("Indestructible Control": cast order, discard buckets, Austere Command mode ORDER, the Armageddon timing question).
#include "DuelBase.h"

class IndestructibleControlDuel final : public DuelBase<IndestructibleControlProvider>
{
public:
    using DuelBase<IndestructibleControlProvider>::DuelBase;
    const char* DuelName() const override;
};
