#pragma once
// Gorgons: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1). It inherits GorgonsProvider
// unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish provider (bar the
// deck-independent DuelBase hooks). This deck's duel overrides land here and in GorgonsDuel.cpp (control-deck project,
// 2026-12-28; docs/design/analysis-Gorgons.md); expected: monstrosity / Visara / Vraska removal targets, deathtouch
// blockers held back against an aggressive opponent.
#include "DuelBase.h"

class GorgonsDuel final : public DuelBase<GorgonsProvider>
{
public:
    using DuelBase<GorgonsProvider>::DuelBase;
    const char* DuelName() const override;
};
