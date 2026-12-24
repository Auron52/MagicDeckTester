#pragma once
// Blue Lifegain: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// BlueLifegainProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in BlueLifegainDuel.cpp
// (control-deck project, routing write-ahead 2026-12-24); expected: Foil and the counters, Porphyry Nodes against the
// opponent's creatures.
#include "DuelBase.h"

class BlueLifegainDuel final : public DuelBase<BlueLifegainProvider>
{
public:
    using DuelBase<BlueLifegainProvider>::DuelBase;
    const char* DuelName() const override;
};
