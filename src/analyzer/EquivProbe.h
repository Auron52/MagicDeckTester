#pragma once
// LEGAL probe games for equivalence discovery (EquivalenceDiscovery.cpp). Header-only so the unit
// suite (which does not compile the analyzer's .cpp files) exercises exactly the production code.
//
// THE DEFECT THIS FIXES (USER 2026-12-08: "There should be no games where you draw a second copy. If
// one is in our hand there must be none in the deck."). Discovery draws a natural 7, drops slot 0 (the
// test slot), and plays base6 + candidate against the fixed remaining 53-card library. It used to put
// the candidate into the hand WITHOUT touching the library, so every probe game was a 61-card deck
// with the slot's original card deleted and one EXTRA copy of the candidate: a 1-of legend (Boseiju,
// Who Endures) got a second copy in the library and the legend rule cost a land drop whenever it was
// drawn, every 4-of became a 5-of, and a candidate whose every copy already sat in base6 was played as
// a hand no deck can deal. On Keep Mana that split Forest from Boseiju (Boseiju slower on 28/400
// probes) although in goldfish the two are the same land.
//
// THE FIX: each (probe, candidate) cell is a legal 60-card game.
//   * candidate == the slot's original card: the natural hand, library untouched.
//   * else a copy of the candidate is in the library: that copy (its own identity / m_number) moves to
//     the hand and the slot's original card takes its library POSITION, so every other library card
//     keeps its place (common random numbers, as far as legality allows). The DEEPEST copy is taken:
//     draws come off the top, so the swap then lands where the goldfish horizon is least likely to
//     reach it, and the candidates' games stay matched over the most draws.
//   * else every copy is already in base6: no legal game deals this hand. The cell is N/A
//     (kSigNA), never a win turn, and every signature comparison skips it.
#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

#include "../core/Card.h"
#include "../core/Library.h"

namespace equivprobe
{
// Signature value for a (probe, candidate) cell with no legal game. Win turns are >= 1 (max_turns + 1
// = no win), so a negative sentinel can never collide with a measured value.
constexpr int kSigNA = -1;

// Build the probe's legal hand for `candidate` into `hand` and adjust `library` in place (see the file
// comment). Returns false, with `hand` and `library` untouched, when no legal game holds the hand.
// `library` is a setup-time copy of the probe template (no game in progress), hence RawAt.
inline bool PlaceCandidate(const std::vector<Card>& base6, const Card& slot_card,
                           const std::string& candidate, std::vector<Card>& hand, Library& library)
{
    if (slot_card.m_name.str() == candidate)
    {
        hand = base6;
        hand.push_back(slot_card);
        return true;
    }
    for (std::size_t j = library.size(); j-- > 0; )
    {
        if (library.RawAt(j).m_name.str() != candidate) { continue; }
        hand = base6;
        hand.push_back(library.RawAt(j));
        library.RawAt(j) = slot_card;
        return true;
    }
    return false;
}

// Mean |Δ win-turn| over the probes where BOTH signatures are defined (an N/A cell compares nothing).
// No common defined probe -> 1e9: no evidence is never evidence of equivalence.
inline double SigDistance(const std::vector<int>& a, const std::vector<int>& b)
{
    if (a.size() != b.size()) { return 1e9; }
    long sum = 0;
    long n   = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        if (a[i] == kSigNA || b[i] == kSigNA) { continue; }
        sum += std::abs(a[i] - b[i]);
        ++n;
    }
    return n == 0 ? 1e9 : static_cast<double>(sum) / static_cast<double>(n);
}

// A class's signature for the reviewer-facing near-miss list: the representative member's, with each
// N/A probe filled from the first member defined there (members of one class agree within the merge
// threshold, so this only widens the probes a class can be compared over). Still N/A where no member
// has a legal game.
inline std::vector<int> ClassSignature(const std::vector<const std::vector<int>*>& member_sigs)
{
    if (member_sigs.empty()) { return {}; }
    std::vector<int> out = *member_sigs.front();
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        for (std::size_t m = 1; m < member_sigs.size() && out[i] == kSigNA; ++m)
        {
            if (i < member_sigs[m]->size()) { out[i] = (*member_sigs[m])[i]; }
        }
    }
    return out;
}
}  // namespace equivprobe
