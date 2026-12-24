#pragma once
// Reduce Cost Sorceries: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It
// inherits ReduceCostSorceriesProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under
// the goldfish provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in
// ReduceCostSorceriesDuel.cpp (control-deck project, routing write-ahead 2026-12-24); expected: Mind Twist /
// Thoughtseize targets, Timely Reinforcements against an aggressive opponent.
#include "DuelBase.h"

class ReduceCostSorceriesDuel final : public DuelBase<ReduceCostSorceriesProvider>
{
public:
    using DuelBase<ReduceCostSorceriesProvider>::DuelBase;
    const char* DuelName() const override;
};
