#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>
#include <utility>
#include <vector>
#include "../deck/DeckLoader.h"
#include "../ai/MulliganProfile.h"

// Objective-relative card equivalence, discovered by CRN substitution in the goldfish engine.
//
// Two cards are "equivalent" iff swapping one for the other, in a battery of probe hands that
// share a FIXED library (common random numbers), never changes the clairvoyant win-turn. Because
// the library is fixed per probe the rollout is deterministic, so behaviourally-identical cards
// yield byte-identical signatures. Every probe game is a LEGAL deal of the decklist: the candidate's
// copy leaves the library and the test slot's card takes its place, and a hand no deal can produce
// (every copy already in the other six) is N/A rather than a win turn -- see EquivProbe.h. This measures equivalence UNDER THE OBJECTIVE (goldfish, no
// opponent) rather than by matching card parameters -- so the three Sliver lords and Leeching
// Sliver merge (each ~"+1 to the clock per attacking Sliver"), even though their params differ,
// while a real-game distinction the goldfish doesn't model (toughness surviving burn/combat) does
// not separate them. The output is the review artifact: the merged classes plus the pairwise
// distance that exposes near-equivalents at the strict/loose boundary.

struct EquivClass
{
    std::vector<std::string> members;    // card names in this class (sorted)
    std::vector<int>         signature;  // per-probe clairvoyant win-turn (length == probes);
                                         // equivprobe::kSigNA (-1) where no member has a legal game
};

struct EquivReport
{
    int                     probes = 0;
    int                     distinct_cards = 0;
    std::vector<EquivClass> classes;     // largest class first
    // Per distinct card (name order), its own signature -- for review dumps only (the review mode's
    // MTG_EQUIV_SIG_OUT); not cached, so empty on a discovery-cache hit.
    std::vector<std::pair<std::string, std::vector<int>>> card_signatures;
};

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
