#pragma once
// Discard Land Destruction: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It
// inherits DiscardLandDestructionProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under
// the goldfish provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in
// DiscardLandDestructionDuel.cpp; expected (USER-owned drafts, docs/design/analysis-Discard Land Destruction.md): the
// per-opponent LD target ORDER, the discard order (random before chosen), Liliana Vess's +1 target and -2 pick ORDER.
#include "DuelBase.h"

class DiscardLandDestructionDuel final : public DuelBase<DiscardLandDestructionProvider>
{
public:
    using DuelBase<DiscardLandDestructionProvider>::DuelBase;
    const char* DuelName() const override;
};
