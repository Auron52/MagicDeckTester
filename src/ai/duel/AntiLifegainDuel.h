#pragma once
// Anti-Lifegain: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// AntiLifegainProvider and overrides only what a real opponent changes. WP18a: R2-46 (Reverent Silence's free mode is
// offered as REMOVAL without a Tainted Remedy). Planned: the exalted attack rule (duel-provider.md A.3).
#include "DuelBase.h"

class AntiLifegainDuel final : public DuelBase<AntiLifegainProvider>
{
public:
    using DuelBase<AntiLifegainProvider>::DuelBase;
    const char* DuelName() const override;
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    bool OffersUnbackedAltWipe(const GameState& s, int controller, const CardDefinition& def) const override;
    bool ShouldEmitRiskyAltPayload(const GameState& s, int controller, const CardDefinition& def,
                                   bool at_cast_time) const override;
};
