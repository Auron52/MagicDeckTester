#pragma once
// Artifact Destruction: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It
// inherits ArtifactDestructionProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under
// the goldfish provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in
// ArtifactDestructionDuel.cpp (control-deck project, routing write-ahead 2026-12-24); expected: Liquimetal Coating /
// Torque on the opponent's permanents for the artifact removal.
#include "DuelBase.h"

class ArtifactDestructionDuel final : public DuelBase<ArtifactDestructionProvider>
{
public:
    using DuelBase<ArtifactDestructionProvider>::DuelBase;
    const char* DuelName() const override;
};
