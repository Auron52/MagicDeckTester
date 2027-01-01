#pragma once
// ENCHANTED EVENING DUEL BUCKET HAND POLICY (docs/design/duel-keep-policy-proposal.md; the buckets are
// docs/design/enchanted-evening-discard-buckets.md with its USER rulings of 2026-11-26, plus a duel INTERACTION bucket).
// USER 2026-12-26: "To start I would fix the discard heuristic for EE and have it take over from the default keep and
// bottoming", "we would come up with a value system that allows us to: 1. Determine what to bottom ... 2. Determine
// what to keep based on how well our buckets are filled", and on scoring: "there are diminishing returns as you add more
// in any one bucket. Certain cards would drop off quickly like combo pieces where duplicates are not all that important
// (although they are redundancy in 1v1), but for lands it would be more gradual. Other cards that don't fit in our
// buckets are useful, but score lower."
//
// ONE bucket assignment, three uses (duel only, behind MTG_DUEL_EE_HANDEVAL, default ON per the USER; the curves and
// quotas are PENDING USER REVIEW):
//   * every hand card is assigned to a slot of a bucket (quota-first, NET OF BOARD: a land or enchantment already out
//     fills its slot) and takes that slot's place on the bucket's MARGINAL-VALUE CURVE (StaticValues);
//   * CLEANUP DISCARD: ShedOrder -- repeatedly remove the card whose removal costs the least value (ties: TieLadder);
//     under the LOCK (Evening + Opalescence ours) the 11-26 LOCKED order instead;
//   * LONDON BOTTOM: the shed applied to the dealt 7 (BottomKeep);
//   * KEEP (a STOPGAP until the learned duel keep model, BucketKeep.h): the same curves, a spell counting only when
//     castable on the turn, averaged over the opening turns and the draws to them, against the expected value of a
//     mulligan computed by the same machinery.
//
// OPPONENT-AWARE (USER 2026-12-26: "it should keep removal when removal is really good and toss it when it is bad";
// "removal is easy to distinguish where it is good and bad, but counterspells and discard are almost generically
// useful"): an interaction card's value is its class BASE x a clamped opponent FACTOR from the GENERAL card-data term
// (what it can legally hit x how much of that the opponent's DECKLIST holds, threat-weighted; in game, an opposing
// permanent it can hit right now makes T = 1). The term is callable on any card, independent of EE's buckets
// (CardAnswerTerm / InteractionValue), so other decks and a later opponent-adjustment layer can reuse it.
//
// The offline mirror is scripts/duel_ee_handeval_offline.py (keep rates, disagreement with the old profile rule).
#include "../../core/Card.h"
#include "../KeepModel.h"   // KeepGuard
#include <string>
#include <utility>
#include <vector>

struct GameState;
struct Permanent;
struct CardParams;
namespace duelprov { struct OpponentProfile; }

namespace eehand
{
// ---- the GENERAL opponent term (any deck's interaction) ---------------------------------------------------------
enum AnswerHits : unsigned { kHitCreature = 1u, kHitArtifact = 2u, kHitEnchantment = 4u, kHitPlaneswalker = 8u };
// What an answer card can hit, from its params (0 = not a modelled answer). Covers the answer params of EE's pieces
// today; another deck extends this table.
unsigned AnswerHitsOf(const CardParams& p);
// T in [0,1]: the threat-weighted count of opposing DECKLIST cards `hits` can hit, over kDensitySat. Weights: a lock /
// combo piece of the opponent (OpponentProfile::lock_piece_names) 4, a creature 1, a planeswalker 1.5, any other
// artifact / enchantment 0.75. Lands never count.
double AnswerDensity(const duelprov::OpponentProfile& opp, unsigned hits);
// In game: does the opponent of `me` control a permanent `hits` can hit right now (animated permanents are creatures)?
bool OpposingTargetNow(const GameState& s, int me, unsigned hits);
inline constexpr double kDensitySat = 20.0;

// Interaction classes and their value = BASE x clamp(T / kTRef, lo, hi). Removal scales strongly with the opponent;
// counters and discard are nearly matchup-independent (the general shape: EE has none, so no card maps to them yet).
enum class InteractionClass { None, Removal, TypeHate, Counter, Discard };
InteractionClass InteractionClassOf(const CardParams& p);
double InteractionValue(InteractionClass c, double t);
inline constexpr double kTRef = 0.5;   // the term of an "average" opponent: factor 1
// The per-card term for any interaction card against an opponent (decklist only).
double CardAnswerTerm(const CardParams& p, const duelprov::OpponentProfile& opp);

// The four EE answers' opponent terms.
struct OppTerms
{
    double oring = 0.0, wave = 0.0, fov = 0.0, verse = 0.0;
    std::string Key() const;   // the shared-mulligan key component (2 decimals each)
};
OppTerms TermsFor(const duelprov::OpponentProfile& opp);
// In game: TermsFor raised to 1 for each answer with an opposing target on the battlefield now.
OppTerms TermsNow(const duelprov::OpponentProfile& opp, const GameState& s, int me);

// ---- the buckets and curves (PENDING USER REVIEW; docs/design/duel-keep-policy-proposal.md section 4) ------------
inline constexpr double kLockCurve[3][3] = { { 1.0, 0.2, 0.05 },    // Enchanted Evening copy #1, #2, #3+
                                             { 1.0, 0.3, 0.05 },    // Opalescence (a 2nd is a beater)
                                             { 1.0, 0.2, 0.05 } };  // Parallax Wave (a 2nd is also removal)
inline constexpr int kManaQuota = 5, kWhiteQuota = 2, kLandFloor = 3;
inline constexpr double kManaCurve[kManaQuota] = { 1.0, 1.0, 0.85, 0.5, 0.3 };   // mana source #1..#5
inline constexpr double kManaOver = 0.1, kAuraOverPresence = 0.15;
inline constexpr double kTutorStandIn = 0.75, kPresenceStandIn = 0.5;
inline constexpr double kDrawValue = 0.35, kPresence2Value = 0.15;
inline constexpr double kExplorationLandsValue = 0.4, kExplorationValue = 0.1;
inline constexpr double kBeatGroveValue = 0.2, kOffBucketValue = 0.15;
inline constexpr double kInteractionCurve[3] = { 1.0, 0.6, 0.25 };   // 1st, 2nd, 3rd+ interaction card (best first)
inline constexpr double kTypeHateDup = 0.25;                         // a 2nd Calming Verse / Force of Vigor (11-26)

// Static value of each hand card (the shed's valuation), given the own permanents already on the battlefield (`board`).
// Returns per-card values; the sum is the hand's static value.
std::vector<double> StaticValues(const std::vector<Card>& hand, const std::vector<Card>& board, const OppTerms& t);
// The full shed order (hand indices, most expendable first). Staged cards are skipped (never shed by this rule).
std::vector<int> ShedOrder(const std::vector<Card>& hand, const std::vector<Card>& board, const OppTerms& t);
// The value each hand card's REMOVAL costs (the shed's own measure, ShedF): StaticSum(hand) - StaticSum(hand without it),
// quotas net of `board`. Smallest = the card the hand can best afford to lose (s12fix-ee item 8: the pitch).
std::vector<double> RemovalLoss(const std::vector<Card>& hand, const std::vector<Card>& board, const OppTerms& t);
// The London bottom: the hand indices KEPT after shedding `count` cards from `hand` (ascending).
std::vector<int> BottomKeep(const std::vector<Card>& hand, int count, const OppTerms& t);
// The keep decision for the 7 cards dealt after `mulligans` mulligans (`deck` = the whole 60). `value` / `threshold`,
// when non-null, receive the hand's keep value and W[mulligans+1] (for a [duel-keep] log line).
KeepGuard Decide(const std::vector<Card>& deck, const std::vector<Card>& dealt7, int mulligans, bool on_play,
                 const OppTerms& t, double* value = nullptr, double* threshold = nullptr);
// The mulligan table's W[1..3] and r for a deck (testing / logging).
struct TableView { double W[4] = { 0, 0, 0, 0 }; double r = 0.0; };
TableView TableFor(const std::vector<Card>& deck, bool on_play, const OppTerms& t);
// Fill of `cards` (no battlefield) on `turn` and the usable count (lands and castable spells inside a bucket) (testing).
std::pair<double, int> Fill(const std::vector<Card>& cards, int turn, const OppTerms& t);
// The static tie-break ladder, shed FIRST -> LAST (one name per position).
const std::vector<std::string>& TieLadder();
}  // namespace eehand
