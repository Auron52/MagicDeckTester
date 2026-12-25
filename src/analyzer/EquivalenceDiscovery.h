#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>
#include "../deck/DeckLoader.h"
#include "../ai/MulliganProfile.h"
#include "../cards/CardDatabase.h"

// Objective-relative card equivalence, discovered by CRN substitution in the goldfish engine.
//
// Two cards are "equivalent" iff swapping one for the other, in a battery of probe hands that
// share a FIXED library (common random numbers), never changes the clairvoyant win-turn. Because
// the library is fixed per probe the rollout is deterministic, so behaviourally-identical cards
// yield byte-identical signatures. This measures equivalence UNDER THE OBJECTIVE (goldfish, no
// opponent) rather than by matching card parameters -- so the three Sliver lords and Leeching
// Sliver merge (each ~"+1 to the clock per attacking Sliver"), even though their params differ,
// while a real-game distinction the goldfish doesn't model (toughness surviving burn/combat) does
// not separate them. The output is the review artifact: the merged classes plus the pairwise
// distance that exposes near-equivalents at the strict/loose boundary.

struct EquivClass
{
    std::vector<std::string> members;    // card names in this class (sorted)
    std::vector<int>         signature;  // per-probe clairvoyant win-turn (length == probes)
};

struct EquivReport
{
    int                     probes = 0;
    int                     distinct_cards = 0;
    std::vector<EquivClass> classes;     // largest class first
};

// The by-construction inert merge's predicate: a goldfish_inert card that is provably a dead draw (the engine never
// casts it and it has no other live mode). False for a live land face (an MDFC, W1-5) and a live transmute (E38).
// Inline (header-only) so the unit tests can pin it without linking the analyzer.
inline bool InertByConstruction(const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (!p.goldfish_inert) { return false; }
    // W1-5: NOT a goldfish-inert SPELL with a live LAND face (Jwari Disruption // Jwari Ruins, an MDFC): its land
    // face is played, so it is no dead draw. No such card existed before W1-5 (byte-identical for every deck).
    if (!p.mdfc_back_name.empty()) { return false; }
    // E38 (W1-10, Q-B5-10 default: the transmute case only): NOT a goldfish-inert card with a live TRANSMUTE (a
    // from-hand activation the engine does play: a tutor for an exact mana value). Merging it with a truly dead card
    // puts a keep-critical tutor and a dead draw in one bucket. No goldfish-inert card had transmute before W1-10
    // (byte-identical for every deck). The same flaw for goldfish_inert + cycling_cost (Miscalculation, Forsake the
    // Worldly) is NOT changed here (a USER question).
    if (p.transmute_cost.has_value()) { return false; }
    return true;
}

// Discover equivalence classes for `deck`. `profile` supplies rollout fidelity (
// required_pieces / play style) exactly as the keep-model labels use it. probes = number of CRN
// contexts; depth/budget_ms = rollout search strength (match the keep-model: depth 5, budget 20).
//
// Cards are clustered by SINGLE-LINKAGE at `threshold` = the max mean |Δ win-turn| per probe two
// cards may differ and still merge. threshold 0 == exact-match, which fragments as probes grow (a
// rare probe eventually separates near-identical cards); a small threshold in the empirical gap
// between merge-worthy (~0.005) and distinct (~0.05) pairs is the stable criterion.
// `policy` (may be null) is the deck's human bucket ruling -- see BucketPolicy.h. Its keep_apart
// groups are a CONSTRAINT ON THE CLUSTERING, not a post-pass: single-linkage can chain two cards
// together through a third, and there is no well-defined way to undo that afterwards. Any keep_apart
// pair that still ends up in one class (via chaining, or via a by-construction merge that claims
// they are provably identical) is a genuine conflict between the ruling and the engine, and throws
// rather than silently picking one.
struct BucketPolicy;
EquivReport DiscoverEquivalence(const Decklist& deck, const MulliganProfile& profile,
                                int probes, int depth, int budget_ms, double threshold,
                                uint64_t seed, int max_turns,
                                const BucketPolicy* policy = nullptr);

// Human-readable dump for review: the classes, then a near-miss list (closest other class + the
// mean |Δ win-turn| per probe) so the strict-vs-loose merge boundary is visible.
void PrintEquivReport(std::ostream& os, const EquivReport& rep);
