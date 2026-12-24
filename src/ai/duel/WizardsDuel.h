#pragma once
// Wizards: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// WizardsProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider (bar the deck-independent DuelBase hooks). This deck's duel overrides (Patron Wizard's tax counters,
// Azami's end-step draws) land here and in WizardsDuel.cpp.
#include "DuelBase.h"

class WizardsDuel final : public DuelBase<WizardsProvider>
{
public:
    using DuelBase<WizardsProvider>::DuelBase;
    const char* DuelName() const override;
};
