#pragma once
// Boros Control: the DUEL provider (docs/design/duel-provider.md B.1; duel-deck-onboarding.md X1, WP22). It inherits
// BorosControlProvider unchanged: it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider (bar the deck-independent DuelBase hooks). This deck's duel overrides land here and in BorosControlDuel.cpp
// (control-deck project, routing write-ahead 2026-12-24); expected: Orim's Chant / Isochron Scepter on the opponent's
// turn, sweeper timing against a board.
#include "DuelBase.h"

class BorosControlDuel final : public DuelBase<BorosControlProvider>
{
public:
    using DuelBase<BorosControlProvider>::DuelBase;
    const char* DuelName() const override;
};
