#pragma once
// Delver Counterspell: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It
// inherits DelverCounterspellProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the
// goldfish provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in
// DelverCounterspellDuel.cpp (added 2026-12-28; drafts in docs/design/analysis-Delver Counterspell.md, USER-owned and
// NOT adopted): the cast order, main-1 vs main-2, the discard buckets, counter targeting per opponent.
#include "DuelBase.h"

class DelverCounterspellDuel final : public DuelBase<DelverCounterspellProvider>
{
public:
    using DuelBase<DelverCounterspellProvider>::DuelBase;
    const char* DuelName() const override;
};
