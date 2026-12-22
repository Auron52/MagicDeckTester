#include "FiveColourDuel.h"
// FiveColour duel overrides (see FiveColourDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* FiveColourDuel::DuelName() const { return "FiveColourDuel"; }

std::vector<std::string> FiveColourDuel::FetchCandidates(const GameState& s, int controller,
                                                         const CardParams& fetch_pp) const
{
    std::vector<std::string> out = DuelBase<FiveColourProvider>::FetchCandidates(s, controller, fetch_pp);
    duelprov::DuelFetchDeferFront(s, controller, fetch_pp.fetch_land_types, out);
    return out;
}
