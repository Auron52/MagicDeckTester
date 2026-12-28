#pragma once
// 8 Rack: the DUEL provider (docs/design/analysis-8 Rack.md section 2). It inherits EightRackProvider unchanged: it
// overrides nothing that plays, so a duel plays exactly as under the goldfish provider (bar the deck-independent
// DuelBase hooks). Expected duel overrides (later stages S2-S5): the discard-target order (8R-1), the Rack clock in the
// forecast, Ensnaring Bridge in the projected attack.
#include "DuelBase.h"

class EightRackDuel final : public DuelBase<EightRackProvider>
{
public:
    using DuelBase<EightRackProvider>::DuelBase;
    const char* DuelName() const override;
};
