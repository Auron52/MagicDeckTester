#pragma once
// BUCKET-FILL KEEP -- a STOPGAP keep / mulligan decision for a duel deck whose DISCARD heuristic is bucket-shaped
// (docs/design/duel-keep-policy-proposal.md). USER 2026-12-26: "we use the discard heuristic to help us decide on
// mulligans", "Determine what to keep based on how well our buckets are filled", and on its status: "I don't think this
// is what we want to do in general necessarily, but it could be used as a stopgap in the meantime." The eventual keep is
// a learned opening-hand win% model / duel keep table (the proposal's section 9); this file is deliberately small.
//
// A deck opts in by implementing Model over its own card pool (ids 0..pool-1):
//   * Kept(hand, k)      -- the deck's SHED applied to the hand: the cards left after bottoming k (the London bottom);
//   * Fill(cards, turn)  -- how well the cards seen by the end of `turn` fill the deck's buckets (its marginal-value
//                           curves; a spell counts only when castable that turn) and how many of them are usable
//                           (castable or a land, and inside a bucket: overflow beyond every quota is not counted).
// The driver turns that into a keep decision with no free threshold:
//   value(hand) = mean over draws to kHorizonTurn of [ the fill of every opening turn 1..kHorizonTurn, averaged (tempo) ]
//               + r * (usable cards at the horizon),
//   r = the deck's mean horizon fill per usable card over fresh 7s (what a card in play-able shape is worth beyond the
//       horizon; it prices the card a mulligan loses, from the same machinery),
//   keep after m mulligans iff value(Kept(dealt7, m)) >= W[m+1], W[m] = E over fresh 7s of max(value(Kept(7, m)),
//   W[m+1]), a forced keep at kKeepFloorCards. Play/draw aware: kHorizonTurn - 1 draws on the play, kHorizonTurn on
//   the draw. Monte Carlo with fixed seeds, so every decision is a pure function of its inputs.
// Only Enchanted Evening implements it today (ai/duel/EeHandEval.h).
#include "../KeepModel.h"   // KeepGuard
#include <cstdint>
#include <string>
#include <vector>

namespace bucketkeep
{
inline constexpr int kHorizonTurn = 4;     // the opening: turns 1..4
inline constexpr int kKeepFloorCards = 4;  // forced keep at 4 cards (the profiles' stop_at)
inline constexpr int kTableHands = 4000;   // fresh 7s per mulligan table
inline constexpr int kTableDraws = 8;      // draw samples per fresh 7 in the table
inline constexpr int kDecideDraws = 256;   // draw samples for the hand being decided

struct FillResult { double fill = 0.0; int usable = 0; };

class Model
{
public:
    virtual ~Model() = default;
    // The cards kept from `hand` after bottoming `k` of them by the deck's shed order (ids, any order).
    virtual std::vector<int> Kept(const std::vector<int>& hand, int k) const = 0;
    // The fill of `cards` (all cards seen by the end of `turn`, no battlefield) on `turn`.
    virtual FillResult Fill(const std::vector<int>& cards, int turn) const = 0;
    // Identifies the model's valuation (composition-independent part: e.g. the opponent terms) for the table cache.
    virtual std::string CacheKey() const = 0;
};

struct Opening { double fill = 0.0, horizon_fill = 0.0, usable = 0.0; };
// Mean over `samples` draws from `library` (deterministic in `seed`).
Opening OpeningFill(const Model& m, const std::vector<int>& hand, const std::vector<int>& library, bool on_play,
                    int samples, std::uint64_t seed);

struct Table { double W[kKeepFloorCards] = { 0, 0, 0, 0 }; double r = 0.0; };
// The mulligan table for a deck (multiset of ids), cached process-wide by (CacheKey, deck composition, on_play).
const Table& TableFor(const Model& m, const std::vector<int>& deck, bool on_play);
// value(hand) as above with the table's r.
double KeepValue(const Model& m, const std::vector<int>& hand, const std::vector<int>& library, bool on_play, double r,
                 std::uint64_t seed);
// The keep decision for the 7 dealt after `mulligans` mulligans (ids into the model's pool; `deck` = all 60).
KeepGuard Decide(const Model& m, const std::vector<int>& deck, const std::vector<int>& dealt7, int mulligans,
                 bool on_play, double* value = nullptr, double* threshold = nullptr);
}  // namespace bucketkeep
