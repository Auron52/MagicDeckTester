#pragma once
// CROSS-DECK DUEL RULES FIXES (docs/design/duel-idea-xdeck-rules.md). Header-only so the in-process driver
// (DuelRunner.cpp), the split driver (DuelSplit.inc, included by DuelRunner.cpp) and the unit tests share ONE reader.
//
//   XDECK-1 DECKING AT THE DRAW (CR 704.5b, 121.4). A player whose library is emptied by the OTHER side (a mill, an
//     exile-from-top: Ulamog's attack, Archive Trap, Glimpse the Unthinkable) does not lose then. It loses at the next
//     state-based check after it is asked to DRAW from the empty library -- normally its own next draw step -- and until
//     then it may still act (an instant in the other side's end step, its upkeep). The duel used to set the owner's loss
//     as soon as such a message emptied its real library (E8), so a Midrange Burn holding lethal burn at Mill's end step
//     lost a game it wins. The draw itself already ends the game: the owner's real engine turn marks the loss at its draw
//     (GameEngine::DrawStep -> MarkLostOnDraw; every draw site does) and returns, and the driver reads it (Lost / SideLost).
//     MTG_DUEL_DECK_AT_DRAW: DEFAULT ON (a rules fix); =0 restores the immediate loss.
//
//   XDECK-2 "SEARCHED THEIR LIBRARY" (Archive Trap). The duel's per-turn bit (PublicView::searched -> GameState::
//     duel_opp_searched -> opponent_searched_library_this_turn) compared GameState::search_count, the SHUFFLE ordinal,
//     which also moves on shuffles that are not searches (Ponder, an Eldrazi's graveyard reshuffle, Worldspine Wurm,
//     Unpredictable Cyclone's random-order bottom, the owner's shuffle after another player's Surgical). It now compares
//     GameState::lib_searches[0] -- this side's real library searches only (ShuffleAfterSearch vs ShuffleNotSearch).
//     MTG_DUEL_TRUE_SEARCH: DEFAULT ON (a rules fix); =0 restores the search_count read.
#include "DuelChannel.h"
#include "../core/EnvFlags.h"
#include "../core/GameState.h"

#include <cstdint>
#include <vector>

namespace duel
{
// XDECK-1 (DEFAULT ON; =0 = the old immediate deck-out loss).
inline bool DeckAtDrawOn()
{
    static const bool on = EnvOn("MTG_DUEL_DECK_AT_DRAW", true);
    return on;
}

// Did the other side's batch `msgs` (applied in `owner`, the owner's REAL state, player 0 there) make the owner LOSE NOW?
// Under XDECK-1 never: an emptied library loses at the owner's next draw, which its own turn performs. The legacy rule
// (flag off): a library message that left the real library empty.
inline bool DeckOutLosesNow(const GameState& owner, const std::vector<Msg>& msgs, bool deck_at_draw)
{
    if (deck_at_draw || !owner.players[0].library.empty()) { return false; }
    for (const Msg& m : msgs)
    {
        if (m.kind == MsgKind::Mill || m.kind == MsgKind::ExileTop || m.kind == MsgKind::ExileUntilMv
            || m.kind == MsgKind::ExileName)
        { return true; }
    }
    return false;
}
inline bool DeckOutLosesNow(const GameState& owner, const std::vector<Msg>& msgs)
{ return DeckOutLosesNow(owner, msgs, DeckAtDrawOn()); }

// XDECK-2 (DEFAULT ON; =0 = the old search_count read).
inline bool TrueSearchOn()
{
    static const bool on = EnvOn("MTG_DUEL_TRUE_SEARCH", true);
    return on;
}

// The mark the pre-turn read compares with the value it saw last time (a Side's search_seen): a change = this side
// searched its library since then. `true_search` selects the counter.
inline std::uint64_t LibrarySearchMark(const GameState& s, bool true_search)
{ return true_search ? static_cast<std::uint64_t>(s.lib_searches[0]) : s.search_count; }
inline std::uint64_t LibrarySearchMark(const GameState& s) { return LibrarySearchMark(s, TrueSearchOn()); }
}  // namespace duel
