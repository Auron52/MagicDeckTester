#pragma once
// COLOUR NEED vs LIFE DANGER at a duel fetch (docs/design/duel-colour-need-life-danger.md; replaces
// MTG_DUEL_FETCH_DEFER). USER rulings, verbatim:
//   Q2 (2026-12-22): "That option could be better than what we have, but it isn't necessarily correct. What about cards
//   that aren't in hand yet? For example in Cyclone we might not have Unpredictable Cyclone in hand, but still want to
//   ensure we get 2 Red for Cyclone so that when we successfully dig into it we are able to cast it. The opponent is also
//   important for this decision. ... On the other side, the "need" side we should be a bit more aggressive about
//   defining how helpful it is to have that extra colour. Once you can cast and activate everything in the deck more
//   colours are probably only a nice to have and would only be worth it when life truly does not matter."
//   2b (2026-12-22): "A good chunk of the time getting shocks is about castability and that is usually the top priority,
//   but we do need to move toward a goal of casting future spells and sometimes this means getting 1-3 shocks that we
//   don't need immediately."
//   2b amended (2026-12-22): "Well for point 1, if it is that dangerous then the lookahead will see that casting the
//   spell itself is dangerous and not do so. Also, we should typically take advantage of cases where we don't need the
//   mana this turn to get Triomes and tapped shocks."
//
// A PROVIDER heuristic (ORDER / RESTRICT only, never a pick inside the search window: every kept target is searched,
// and a kept shock is searched both paid and tapped -- DuelLandTimingFold keeps the payment only where the line uses
// the mana this turn). Duel sides only, behind MTG_DUEL_COLOUR_NEED (heurarm DUEL_COLOUR_NEED, DEFAULT OFF).
//
// Per fetch target t (one library land), in this order of priority:
//   NOW   -- the weighted hand spells whose coloured pips our sources pay THIS turn with t (t counts only if it can enter
//            untapped: a basic, a paid shock; a Triome cannot). Held fetches are cracked as needed.
//   NEXT  -- the same by NEXT turn: t (tapped or not) + one more land drop from hand (a hand fetch to any target).
//   PLAN  -- the deck-wide demand covered by the best plan over the remaining land drops (H-1 turns after this one):
//            every nonland card still to come (hand = 1; library = P(drawn within H draws)) x its importance
//            (NeedHooks::ColourNeedImportance), plus coloured activations (cycling, Call of the Wild's reveal) at half
//            importance; sources = our mana permanents + t + the best choice of future drops among the hand's lands
//            and kNeedDrawSamples sampled draws (library COMPOSITION only, never its order), every fetch assigned the
//            best distinct library land. The plan also counts the shocks it FETCHES LATER (future_shocks), so deferring
//            a shock the plan needs anyway saves no life (2b point 3) beyond kFutureShockPaidShare of it.
//   VALUE -- kNeedWinPerUnit x PLAN - DANGER, DANGER = LifeDanger::Cost(L, L - life paid): the untapped entry's life
//            now (on our turn) + 2 x kFutureShockPaidShare x future_shocks.
// Kept (restrict mode): the NOW leaders and the NEXT leaders (when a free target -- a basic, a Triome, a shock that
// would enter tapped -- leads, only the free ones of that set), plus every VALUE leader. Order: VALUE, then (ties)
// more colours first where life does not matter (DANGER of 2 life < kNeedEps), else the free entry first, then the
// caller's order. Off our turn (the end-of-turn crack: the land enters tapped, every option is free) ONE target: the
// VALUE leader, then more colours, then the caller's order. Order-only mode (Enchanted Evening: its fetch targets stay
// searched) reorders, never removes. Every constant here is an agent default; the weights are the USER's call.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct GameState;
struct CardDefinition;

namespace duelprov
{
struct LifeDanger;

// Per-deck inputs (DuelBase inherits this; the defaults are the agent's, the USER owns any hand-set importance).
class NeedHooks
{
public:
    virtual ~NeedHooks() = default;
    // How much one copy of `d` reaching the battlefield is worth to this deck, relative to a filler card (1.0).
    virtual double ColourNeedImportance(const CardDefinition& d) const { (void)d; return 1.0; }
    // Order only, never restrict (a deck whose fetch targets the search already branches over).
    virtual bool ColourNeedOrderOnly() const { return false; }
    // Extra cards the deck SEES over the NEED horizon beyond its draws (cantrips, dig): a library card's weight is
    // P(seen within H + this). Raises the weight of cards not yet seen (USER Q2: "cards that aren't in hand yet"), e.g.
    // Cyclone's Toxic Deluge: with life unimportant against this opponent and no other colour short, the black source
    // then leads with no Deluge known (USER 2026-12-22). Default 0.
    virtual int ColourNeedExtraDraws() const { return 0; }
};

bool ColourNeedOn();   // MTG_DUEL_COLOUR_NEED (heurarm DUEL_COLOUR_NEED), default off
bool LifeLeafOn();     // MTG_DUEL_LIFE_LEAF   (heurarm DUEL_LIFE_LEAF), default off
// The lever is on AND this thread is a duel side's real decision (land life on, fetch mode "ruled").
bool ColourNeedLive();

inline constexpr int kNeedHorizonTurns = 4;          // H: demand within H draws, plans over H-1 more land drops
inline constexpr double kNeedWinPerUnit = 0.05;      // win probability per unit of weighted demand made castable
inline constexpr double kFutureShockPaidShare = 0.5; // a later shock is paid this share of the time (else enters tapped)
inline constexpr double kNeedEps = 0.002;            // value ties (win probability)
inline constexpr int kNeedDrawSamples = 4;           // sampled future draws per evaluation (common to all targets)
inline constexpr double kActivationImportance = 0.5; // a coloured activation's share of its card's importance
inline constexpr double kLifeLeafThreshold = 0.01;   // MTG_DUEL_LIFE_LEAF: a 1 pp danger difference decides

struct TargetEval
{
    std::string name;
    int mask = 0;              // colours it makes
    int colours = 0;           // their count
    bool free_entry = false;   // costs no life to enter (basic, Triome, tapland, or a shock off our turn)
    int life_now = 0;          // life the untapped entry costs on our turn (a shock's 2)
    bool untapped = false;     // can make mana this turn
    double now = 0, next = 0, plan = 0;   // weighted demand covered
    double future_shocks = 0;  // shocks the plan fetches later (mean over the samples)
    double danger = 0;         // win probability the life costs
    double value = 0;          // kNeedWinPerUnit x plan - danger
};

struct NeedResult
{
    bool ok = false;               // false: an input we cannot read (unknown target): the caller leaves the list alone
    std::vector<int> order;        // indices into the caller's list, best first
    int keep = 0;                  // the leading `keep` entries of `order` are kept (== order.size() in order-only mode)
    std::vector<TargetEval> evals; // per caller index (diagnostics, unit tests)
};

// The evaluation + decision for `cands` (fetch targets, the caller's order) cracked by `controller` at `state`.
// `fetch_types` (optional): the cracking fetch's land types, so that copy is not counted as a remaining fetch.
// Memoized per thread on everything it reads.
NeedResult ColourNeedRank(const GameState& state, int controller, const std::vector<std::string>& cands, bool off_turn,
                          const LifeDanger& danger, const NeedHooks* hooks,
                          const std::vector<std::string>* fetch_types, bool order_only);
// Applies ColourNeedRank to `cands` in place (kept entries, best first; order-only: all, reordered).
void ColourNeedFetch(const GameState& state, int controller, std::vector<std::string>& cands, bool off_turn,
                     const LifeDanger& danger, const NeedHooks* hooks, const std::vector<std::string>* fetch_types,
                     bool order_only);
// Diagnostics (MTG_DUEL_COLOUR_NEED_TRACE=1): one stderr line per uncached decision.

// ---- NEED AS A RULE VISIBLE TO THE OPPONENT (USER Q5, 2026-12-22; design doc section 2c) ------------------------------
// USER, verbatim: "Q5. That sounds good to me. Beyond that, you should aim to mess up their colours. Taking away a
// single source for example or removing an extra colour they need for a key spell. Colour needs is another thing that
// should be a defined rule visible to the opponent."
//
// ColourNeedView(state, s, viewer, ...) = side S's colour coverage AS SIDE V SEES IT, and how much each of S's lands
// contributes to it. `s` and `viewer` are controller indices in `state` (in a duel side's own state the side is 0 and
// the other side 1). Pure: no lever, no memo, never called by play unless a caller's own lever is on.
//   * viewer == s: S's own knowledge (hand + library COMPOSITION, never its order).
//   * viewer != s: PUBLIC information only -- S's battlefield and graveyard, S's hand cards marked publicly known
//     (Card::m_public_known), S's hand SIZE, and S's printed mainboard `s_decklist` (OpponentProfile::decklist) as the
//     prior over every card V has not seen; a card is then weighted by P(it is in S's hand or drawn within H draws).
// DEMAND: every nonland card still to come (as above) x its importance (`s_hooks`, S's own duel class as a NeedHooks --
// the opponent may read it: it is a defined rule; nullptr = 1.0 each) + coloured activations at half importance.
// COVERAGE: each demand's weight x the FRACTION of its coloured pips S's CURRENT mana sources pay at once (one pip per
// source, a maximum matching; a held fetch is assigned its best reachable land of S's remaining library / prior). The
// fraction, not all-or-nothing, so the lone Mountain under a {3}{R}{R} Cyclone counts: taking it sets the spell back. A land's LOSS: coverage now minus coverage with
// that land removed (LandHate::Remove: land destruction, bounce) or with its colours replaced by blue
// (LandHate::Islandize: Spreading Seas, a kicked Tide Shaper). Auras on the land (Utopia Sprawl, Wild Growth) are NOT
// modelled here: a caller that cares (MER4's Sprawl rule) adds them. Loss > 0 = the land is a lone source of a colour
// some likely spell needs; the larger, the more weighted demand it strands.
enum class LandHate { Remove, Islandize };
struct LandLoss
{
    int perm = -1;        // index into state.battlefield
    int number = 0;       // the permanent's card number (m_number)
    double loss = 0.0;    // weighted demand stranded (same unit as NeedViewResult::coverage)
};
struct NeedViewResult
{
    double coverage = 0.0;   // weighted demand S's current sources pay
    double total = 0.0;      // all weighted demand (coverage / total = the fraction castable on colours)
    std::vector<LandLoss> lands;   // every land S controls, in battlefield order
};
NeedViewResult ColourNeedView(const GameState& state, int s, int viewer,
                              const std::vector<std::pair<std::string, int>>* s_decklist, const NeedHooks* s_hooks,
                              LandHate kind);
}  // namespace duelprov
