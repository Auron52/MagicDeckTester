#pragma once
// Red Land Destruction: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It
// inherits RedLandDestructionProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the
// goldfish provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in
// RedLandDestructionDuel.cpp (control-deck project, routing write-ahead 2026-12-24); expected: which opposing land to
// destroy, Pillage's artifact mode, Ruination against nonbasics.
#include "DuelBase.h"

class RedLandDestructionDuel final : public DuelBase<RedLandDestructionProvider>
{
public:
    using DuelBase<RedLandDestructionProvider>::DuelBase;
    const char* DuelName() const override;
};
