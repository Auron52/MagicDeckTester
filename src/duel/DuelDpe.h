#pragma once
// DIVERGENCE-POINT EVALUATION (DPE; docs/design/duel-dpe.md). MEASUREMENT TOOLING, never play: nothing here runs unless a
// batch duel job carries a "dpe" block (BatchRunner) or a unit test calls it, so every game without one is byte-identical.
//
// A paired duel A/B's two arms play the same deal. DPE finds the first half-turn whose end differs between the arms,
// replays each arm's game up to the START of that half-turn (the games are deterministic, so the replayed prefix is the
// recorded one: the [dpe] line's `pre` digest proves it), re-draws there what the DECIDING side cannot know with a seed
// shared by both arms (common random numbers), lets each arm play that half-turn with its own levers, and from the next
// half-turn on plays both sides on one continuation config. M re-draws per divergence give that decision's value.
#include <cstdint>
#include <string>

struct GameState;

namespace duel::dpe
{
// THE DECIDER'S RE-DRAW (player 0 of the decider's own state). Its hand stays (it knows it). Its library keeps every
// position it knows (Library::KnownAt, the known bottom and the placed bottom block's membership, exactly as
// Library::ShuffleUnseen keeps them) plus the top `keep_top` cards (the draw it will see before the divergent decision;
// the driver passes 1 for a half-turn the decider takes with a draw step, else 0). Every other library position is
// refilled from those same cards in a seeded order that depends only on WHICH cards they are and the seed (the cards are
// put in card-number order first), so two arms holding the same state get the same sample.
void RedrawDecider(GameState& s, std::uint64_t seed, int keep_top);

// THE OTHER SIDE'S RE-DRAW (player 0 of the other side's own state): what the decider cannot know of it. The hand cards
// the decider does not know (not publicly known, not staged face up, and the hand not revealed) and every library
// position whose card is not publicly known are pooled, put in card-number order, shuffled with the seed and dealt back
// into the same slots (hand slots first, in hand order, then library positions top-down). Hand size, public cards and
// a publicly known library card's position are kept. The owner's own knowledge mask is left on its positions (in the
// sampled world it saw the card that is now there). Face-down morph identities are NOT re-sampled (none of the 1v1
// small set plays morphs); docs/design/duel-dpe.md lists that limit.
void RedrawOther(GameState& s, std::uint64_t seed);

// The DPE fingerprint of a duel position at a half-turn boundary: both sides' HalfTurnDigest-style zones (life,
// poison, hand, library order, graveyard, exile, battlefield with counters) plus each side's action-log digest (the
// GameLogger digest the A/B compares to call two games identical). 16 hex digits.
std::string PositionDigest(const GameState& a, const GameState& b, std::uint64_t a_log, std::uint64_t b_log);

// Seed derivation: the re-draw seed of side `side` (0 decider, 1 other) for the driver's re-draw number `m`.
std::uint64_t RedrawSeed(std::uint64_t m, int side);
}  // namespace duel::dpe
