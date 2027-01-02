#pragma once
// STAGE-2 MILL (docs/design/duel-stage2-mill.md, items M-C1 and M-C2): milling a player's REAL library in a duel.
//
// M-C1 THE GRAVEYARD TRIGGERS OF A MILLED CARD (MTG_DUEL_MILL_GY_TRIGGERS, DEFAULT ON: a rules-correctness fix; =0 = the
// raw library -> graveyard move as before). A duel mill crosses to the owner as MsgKind::Mill, and the owner applied it
// with MillPlayerLibrary, a raw move: "When <this> is put into a graveyard from anywhere, its owner shuffles their
// graveyard into their library" (Emrakul, the Aeons Torn; Ulamog, the Infinite Gyre:
// put_into_graveyard_shuffles_graveyard) never fired, and neither did the shuffle-into-library of
// graveyard_replace_shuffle_library (Worldspine Wurm's trigger, Progenitus / Purity / Nexus of Fate's replacement: the net
// result is the same, the card ends in the shuffled library). The goldfish hooks these only at discards and deaths
// (SpellEffects.h, "NOT hooked ... library -> graveyard mills ... (no carrier deck mills itself)"), which stopped being
// true once Mill met Unpredictable Cyclone (4 Emrakul + Ulamog, the Infinite Gyre) and Stompy Surprise (Worldspine Wurm)
// in a duel. So: the cards go to the graveyard together (one mill is one event, CR 701.13), then the replacement-family
// cards go into the library (one shuffle each), then each graveyard-shuffle trigger shuffles the whole graveyard in.
// The ORDER among the triggers is the owner's choice (CR 603.3b); every order ends with the same cards in the library,
// only the shuffle ordinal count differs, so the fixed order here is a sound identity fold.
// Applied ONLY to a real library: player 0 of the owner's own state (MsgKind::Mill in Apply) or of the active side's real
// state (a responder's off-turn mill, OpponentResponses.cpp). A projection (player 1) keeps the raw move: the milling
// side's search walks a determinised library, and the crossing (Diff) counts the milled projection cards, so firing the
// triggers there would change the count it sends -- a GAP stated in the design doc (the milling side does not foresee the
// reshuffle; its next turn's Project shows the real library size).
// Stated deviation: the shuffles go through ShuffleAfterSearch, which bumps search_count, and Archive Trap's "an opponent
// searched their library this turn" reads search_count (M-C2) -- so a reshuffle counts as a search there. It is the same
// over-count Ponder's shuffle and Green Sun's Zenith's self-shuffle already have (a cross-deck item: a counter of real
// searches only).
#include "../cards/CardDatabase.h"
#include "../core/EnvFlags.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"

#include <cstddef>
#include <vector>

namespace duel
{
inline bool MillGyTriggersOn()
{
    static const bool env = EnvOn("MTG_DUEL_MILL_GY_TRIGGERS", true);   // DEFAULT ON (correctness); =0 = raw move
    return env;
}

// Mill `count` cards of player `player`'s library in `s` (a REAL library: player 0), then the milled cards' graveyard
// triggers (above). Returns the number of cards milled (as MillPlayerLibrary). `triggers` = false keeps the raw move.
inline int MillRealLibrary(GameState& s, int player, int count, bool triggers = true)
{
    if (player != 0 || !triggers || !MillGyTriggersOn()) { return MillPlayerLibrary(s, player, count); }
    Player& p = s.players[0];
    const std::size_t before = p.graveyard.size();
    const int milled = MillPlayerLibrary(s, 0, count);
    if (milled <= 0) { return milled; }
    int gy_shuffles = 0;
    std::vector<Card> back;
    for (std::size_t i = before; i < p.graveyard.size();)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.graveyard[i]);
        if (d != nullptr && d->params.put_into_graveyard_shuffles_graveyard) { ++gy_shuffles; }
        if (d != nullptr && d->params.graveyard_replace_shuffle_library)
        {
            back.push_back(p.graveyard[i]);
            p.graveyard.erase(p.graveyard.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }
    for (Card& c : back)
    {
        p.library.push_back(std::move(c));
        ShuffleAfterSearch(s, 0);
    }
    for (int k = 0; k < gy_shuffles; ++k) { PerformGraveyardShuffle(s, 0); }
    return milled;
}
}  // namespace duel
