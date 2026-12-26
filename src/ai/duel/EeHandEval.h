#pragma once
// ENCHANTED EVENING DUEL HAND EVALUATOR (docs/design/duel-keep-policy-proposal.md; USER 2026-12-26: "To start I would
// fix the discard heuristic for EE and have it take over from the default keep and bottoming", and "we use the discard
// heuristic to help us decide on mulligans ... Having rules just for mulligans is not [useful]").
//
// ONE heuristic, three uses (all duel only, behind MTG_DUEL_EE_HANDEVAL, default ON per the USER's decision; the ladder
// content is PENDING USER REVIEW):
//   * CLEANUP DISCARD (hand over its limit): the shed order is ShedOrder() -- repeatedly remove the card whose removal
//     costs the hand the least value (ties by the static ladder kTieLadder), so the order is context-aware (excess land,
//     a redundant copy, a dead answer) and covers the whole hand;
//   * LONDON BOTTOM: keep the subset of the dealt 7 with the highest value (BestKeep, all C(7,k) subsets);
//   * KEEP / MULLIGAN: keep after m mulligans iff value(best (7-m) of the 7) - kMullCost*m >= W[m+1], where W[m] is the
//     expected value of mulliganing again (Monte Carlo over fresh 7s from the same deck, the SAME evaluator picking the
//     bottom, recursively, a forced keep at 4 cards). No hand-written keep rule and no threshold: the comparison is
//     "this hand against what a mulligan would give". kMullCost is the one calibration constant (USER question).
//
// THE VALUE SCALE: "effective cards". Every hand card gets a utility in [0, ~1.1] (1 = a card doing its full job in
// this hand, 0 = dead), the hand's value is their sum plus the Opalescence + Parallax Wave pair bonus. Card units make
// a 7 comparable with a 6 (a mulligan loses one card), which is what the keep comparison needs; a pure ordering cannot
// compare hands of different composition.
//
// OPPONENT-AWARE (USER 2026-12-26: "it should keep removal when removal is really good and toss it when it is bad"):
// each answer's utility is base + span * T, with T in [0,1] the opponent term of AnswerTerm() (GENERAL, card data only:
// what the answer can legally hit x how much of that the opponent's DECKLIST holds, threat-weighted; in game an opposing
// permanent the answer can hit right now makes T = 1). Reusable by the other decks' ladders.
//
// The offline mirror is scripts/duel_ee_handeval_offline.py (keep rates, disagreement with the old profile rule).
#include "../../core/Card.h"
#include "../KeepModel.h"   // KeepGuard
#include <string>
#include <vector>

struct GameState;
struct Permanent;
struct CardParams;
namespace duelprov { struct OpponentProfile; }

namespace eehand
{
// ---- the GENERAL opponent term (any deck's answers) -------------------------------------------------------------
enum AnswerHits : unsigned { kHitCreature = 1u, kHitArtifact = 2u, kHitEnchantment = 4u, kHitPlaneswalker = 8u };
// What an answer card can hit, from its params (0 = not a modelled answer). Covers the answer params of the five
// small-set decks' EE pieces today; another deck's ladder extends this table.
unsigned AnswerHitsOf(const CardParams& p);
// T in [0,1]: the threat-weighted count of opposing DECKLIST cards `hits` can hit, over kDensitySat. Weights: a lock /
// combo piece of the opponent (OpponentProfile::lock_piece_names) 4, a creature 1, a planeswalker 1.5, any other
// artifact / enchantment 0.75. Lands never count.
double AnswerDensity(const duelprov::OpponentProfile& opp, unsigned hits);
// In game: does the opponent of `me` control a permanent `hits` can hit right now (animated permanents are creatures)?
bool OpposingTargetNow(const GameState& s, int me, unsigned hits);
inline constexpr double kDensitySat = 20.0;

// The four EE answers' opponent terms.
struct OppTerms
{
    double oring = 0.0, wave = 0.0, fov = 0.0, verse = 0.0;
    std::string Key() const;   // the shared-mulligan key component (2 decimals each)
};
OppTerms TermsFor(const duelprov::OpponentProfile& opp);
// In game: TermsFor raised to 1 for each answer with an opposing target on the battlefield now.
OppTerms TermsNow(const duelprov::OpponentProfile& opp, const GameState& s, int me);

// ---- the evaluator ----------------------------------------------------------------------------------------------
inline constexpr double kMullCost = 0.6;   // card-disadvantage cost of one mulligan beyond what value() sees
inline constexpr int kKeepFloorCards = 4;  // forced keep at 4 cards (the profile's stop_at)

// Value of `hand` given the own permanents already on the battlefield (`board`: empty for an opening hand). `u`, when
// non-null, receives each hand card's utility. Board cards count toward land / copy positions and contribute nothing.
double HandValue(const std::vector<Card>& hand, const std::vector<Card>& board, bool on_play, const OppTerms& t,
                 std::vector<double>* u = nullptr);
// The full shed order (hand indices, most expendable first). Staged cards are skipped (never shed by this rule).
std::vector<int> ShedOrder(const std::vector<Card>& hand, const std::vector<Card>& board, bool on_play,
                           const OppTerms& t);
// The best k-subset of `hand` (hand indices, ascending) and its value; ties keep the first subset in lexicographic order.
std::vector<int> BestKeep(const std::vector<Card>& hand, int k, bool on_play, const OppTerms& t, double* value = nullptr);
// W[m] for m = 1..3 (index m; W[0] unused): the expected value of the position "about to draw a fresh 7 after m
// mulligans", in units of value - kMullCost * m. Computed once per (deck composition, on_play, terms) and cached
// (process-wide, mutex-guarded, deterministic seed).
struct MullTable { double W[kKeepFloorCards] = {0, 0, 0, 0}; };
const MullTable& TableFor(const std::vector<Card>& deck, bool on_play, const OppTerms& t);
// The keep decision for the 7 cards dealt after `mulligans` mulligans (`deck` = the whole 60).
KeepGuard Decide(const std::vector<Card>& deck, const std::vector<Card>& dealt7, int mulligans, bool on_play,
                 const OppTerms& t);
// The static tie-break ladder, shed FIRST -> LAST (one name per position).
const std::vector<std::string>& TieLadder();
}  // namespace eehand
