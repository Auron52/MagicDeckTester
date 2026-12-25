#pragma once
// W3-R45 / R4: `window_x_op` -- THE ACTIVE SIDE'S LIBRARY OPERATIONS INSIDE A SPLIT EXCHANGE
// (docs/design/duel-control-response-architecture.md section 4, defect D3; U1 default (a): the exchange stays in the
// responder's process).
//
// THE PROBLEM. In the two-process duel a response window runs in the RESPONDER's process, on a scratch import of the
// active side X whose library is SAMPLED (DuelSplit.inc ScratchX). Whatever the exchange's real path does to X's library
// there -- X's Dismiss / Cryptic answer drawing a card, the responder's Memory Lapse putting X's spell on top of X's
// library -- happened to a sample, and the state patch cannot carry a library (it names it as a GAP). So until R4 every
// such duel was "not comparable".
//
// THE FIX (one nested request per real library operation). The real path of the exchange is applied ONE STEP AT A TIME
// on the scratch (GenericWindowY's real loop, CastFov). After each step the responder's process compares the scratch's
// library and hand with their state before the step (Classify) and turns the difference into operations:
//   { "op": "draw", "n": k }          -- k cards left the library top for the hand (a draw);
//   { "op": "lib_top", "card": C }    -- a card (C, the whole public card record) was put on the library top;
//   { "op": "lib_bottom", "card": C } -- a card was put on the library bottom.
//   { "op": "mill", "n": k }          -- W3-X: k cards left the library top for the GRAVEYARD (Drown in Dreams' mill
//                                        mode at the active side); the reply's "drawn" carries the real milled cards.
// Each is sent to X's process (`window_x_op`, nested inside the `window` / response request that is being served),
// which applies it to X's REAL state on its own thread (ApplyReal: a RAW zone move -- the draw's other effects, its
// counters and triggers, already ran on the scratch and travel in the state patch as absolute values) and replies with
// the real cards drawn and X's real hand after the op. The scratch then takes the real cards in place of the sampled ones
// (ApplyDrawToScratch), so X's later REAL decisions in the same exchange see X's real hand (no `window_hand` re-fetch),
// and the patch's library check exempts what the ops already mirrored.
//
// Any other library change on one step (a draw and a put-back in the same resolution, a card removed from inside the
// library, ...) is NOT classified: the caller records the named gap `window_xop_unsupported` (the duel is reported as not
// comparable, never silently approximated). No builder reachable in R4/R5 produces one: X's exchange objects draw
// (Dismiss) and the responder's counters put X's spell on top (Memory Lapse).
//
// ORDERING. An op is applied when the REAL path resolves the object -- never during the search: search copies draw from
// the scratch's sampled library, which is the decider's information set (X's real decision searched in Y's process sees
// X's real hand plus a sampled library, as X would).
#include "../core/Card.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

struct GameState;

namespace duel
{
namespace xop
{
using json = nlohmann::json;

struct Op
{
    enum class Kind : int { Draw = 0, LibTop = 1, LibBottom = 2, Mill = 3 /*W3-X*/ };
    Kind kind = Kind::Draw;
    int n = 0;      // Draw / Mill: how many cards
    Card card;      // LibTop / LibBottom: the card put there (a card that was public: it was on the stack or in hand)
};

// The wire form (the `window_x_op` request body, without the request's "t").
json OpToJson(const Op& o);
Op OpFromJson(const json& j);   // throws wire::ProtocolGap on an unknown op
const char* KindName(Op::Kind k);

// The library of player 0 as card numbers, top first; and the hand's numbers (the Classify inputs).
std::vector<int> LibNums(const GameState& g);
std::vector<int> HandNums(const GameState& g);

// THE CLASSIFIER: the change on X's scratch from (lib0, hand0) to its state now, as operations in order. Returns false
// when the change is not one of the shapes above (the caller notes `window_xop_unsupported`). An unchanged library gives
// true and no op. `sampled_draw` receives, for a Draw, the scratch's sampled card numbers that went to the hand (in draw
// order), which ApplyDrawToScratch replaces with the real ones. A Mill fills it the same way (the sampled cards that went
// to the graveyard, in mill order: ApplyMillToScratch).
bool Classify(const std::vector<int>& lib0, const std::vector<int>& hand0, const GameState& now, std::vector<Op>& out,
              std::vector<int>& sampled_draw);

// X's process: the op applied RAW to X's real state (player 0). Draw: the top n cards to the hand, in order (fewer when
// the library runs out: the scratch, whose library has the real size, already recorded the failed draw in its scalars);
// returns the cards drawn. LibTop / LibBottom: the card inserted there (public knowledge: m_public_known when the duel
// tracks it, as LeaveCasting does); returns nothing.
std::vector<Card> ApplyReal(GameState& g, const Op& o);
// The reply: { "drawn": [...], "hand": [...] } (X's real hand after the op).
json ReplyToJson(const std::vector<Card>& drawn, const std::vector<Card>& hand);

// W3 review: what a mirrored op already put on X's REAL state, copied from the scratch's post state into the patch's
// `pre` so the state patch neither names it as a gap nor carries it twice: the library and the draw bookkeeping a
// draw op's TrickDraw made on both sides (cards_drawn_this_turn, the first-draw / miracle card, player_lost_on_draw).
void ExemptMirrored(GameState& pre, const GameState& post);

// The responder's scratch after a real draw: the sampled cards `sampled` (numbers, draw order) are replaced in the hand
// by the real `drawn` cards, position for position; a real card that was still in the scratch's sampled library is taken
// out of it (it is no longer there), and the sampled card that stood in for it goes back into the library in its place,
// so the scratch's pool stays a permutation of X's hidden pool. The draw scalars that name a drawn card
// (first_draw_card_number_this_turn, pending_miracle_card_number) are renumbered to the real card. Returns the number of
// real cards that were in neither the hand nor the library (a pool miss: the caller notes it as `window_hand_pool`).
int ApplyDrawToScratch(GameState& g, const std::vector<int>& sampled, const std::vector<Card>& drawn);
// W3-X: the same after a real MILL -- the sampled cards in the scratch's GRAVEYARD replaced by the real milled ones (the
// graveyard is public, so the patch's absolute p0.gy then matches the real state); the pool stays a permutation as above.
int ApplyMillToScratch(GameState& g, const std::vector<int>& sampled, const std::vector<Card>& milled);
}  // namespace xop
}  // namespace duel
