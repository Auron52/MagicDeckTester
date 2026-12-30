#pragma once
// GRAVEYARD ORDER (Recursion, 2026-12-25). Krovikan Horror: "At the beginning of the end step, if this card is in your
// graveyard with a creature card DIRECTLY ABOVE it, you may return this card to your hand." The first card in the pool
// that reads the graveyard's ORDER. Rulings (2008-10-01): "directly above" = put there later with no card in between;
// players may not rearrange their graveyards; cards put into a graveyard AT THE SAME TIME are arranged by their OWNER in
// any order; a resolving instant/sorcery goes to the graveyard last, on top of the cards it put there (CR 608.2n).
//
// Everything here is keyed on CardParams::endstep_return_self_gy_if_creature_above (the "order reader"), never on a
// name. A token in the graveyard vector is not a card (CR 111.7) and is skipped by every reader below.
//
// WHY A SUFFIX FOLD IS A SOUND KEY PROJECTION (SuffixFold). Let G be our graveyard, tokens dropped, and i0 the index
// of the LOWEST order reader. Cards only ever arrive on TOP, so a card below i0 can never become "directly above" any
// reader, now or later: the order of G[0, i0) is not future-determining (its multiset is covered by the commutative
// folds). Every card at or above i0 can matter by identity (it can leave -- a flashback, an upkeep return, a reader's
// own return -- and expose a different neighbour), so the ORDERED name sequence of G[i0, end) is folded. Names are
// enough: same-name copies are interchangeable at the same position. With no reader in G nothing is folded at all, so
// a state of a deck that never puts a reader into its graveyard keeps its exact key.
#include "Card.h"
#include "../cards/CardDatabase.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gyorder
{

inline bool IsToken(const Card& c) { return c.IsTokenCard(); }

inline const CardDefinition* Def(const Card& c) { return CardDatabase::Instance().LookupCached(c); }

// The order reader (Krovikan Horror's param).
inline bool IsReader(const Card& c)
{
    if (IsToken(c)) { return false; }
    const CardDefinition* d = Def(c);
    return d != nullptr && d->params.endstep_return_self_gy_if_creature_above;
}

// A creature CARD (the printed card: a zone copy's type masks are empty, so read the definition).
inline bool IsCreatureCard(const Card& c)
{
    if (IsToken(c)) { return false; }
    const CardDefinition* d = Def(c);
    return d != nullptr ? d->card.IsCreature() : c.IsCreature();
}

// Can this card ever LEAVE our graveyard by itself or by an ability the pool models (and so expose the card below it
// to the card above it)? Conservative: an unknown card can. Used only to decide whether a batch's order is OBSERVABLE
// (BatchOrderObservable); saying "can leave" too often only keeps an order searched that could have been folded.
inline bool CanLeave(const Card& c)
{
    if (IsToken(c)) { return true; }   // a token ceases to exist (CR 111.7): it is never a separator
    const CardDefinition* d = Def(c);
    if (d == nullptr) { return true; }
    const CardParams& p = d->params;
    return p.flashback_cost.has_value() || p.retrace || p.upkeep_return_self_gy_to_hand
        || p.endstep_return_self_gy_if_creature_above || p.unearth_cost.has_value()
        || p.landfall_return_self_from_gy || p.gy_self_return_battlefield_cost.has_value()
        || p.upkeep_gy_reanimate || p.dredge > 0;
}

// Index of the LOWEST nontoken order reader in `gy`, or -1.
inline int LowestReaderIndex(const std::vector<Card>& gy)
{
    for (std::size_t i = 0; i < gy.size(); ++i) { if (IsReader(gy[i])) { return static_cast<int>(i); } }
    return -1;
}

// Is the first nontoken card ABOVE gy[i] a creature card? (Krovikan Horror's intervening-if.)
inline bool CreatureCardDirectlyAbove(const std::vector<Card>& gy, std::size_t i)
{
    for (std::size_t j = i + 1; j < gy.size(); ++j)
    {
        if (IsToken(gy[j])) { continue; }
        return IsCreatureCard(gy[j]);
    }
    return false;
}

inline std::uint64_t Mix(std::uint64_t h, std::uint64_t v)
{
    h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    h ^= h >> 31; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 29;
    return h;
}

// The ORDERED name sequence of gy[i0, end), tokens dropped; 0 when no reader is in `gy` (see the header note).
inline std::uint64_t SuffixFold(const std::vector<Card>& gy)
{
    const int i0 = LowestReaderIndex(gy);
    if (i0 < 0) { return 0; }
    std::uint64_t h = 0x6E0AD5E7ull;
    std::uint64_t n = 0;
    for (std::size_t i = static_cast<std::size_t>(i0); i < gy.size(); ++i)
    {
        if (IsToken(gy[i])) { continue; }
        h = Mix(h, gy[i].m_name_hash);
        ++n;
    }
    h = Mix(h, n);
    return h == 0 ? 1 : h;
}

// The ARRANGEMENT CLASS of a batch card. Two cards of one class are interchangeable in any position of a simultaneous
// batch: same name -> identical; a noncreature card that can never leave the graveyard (a land, a spent sorcery with
// no flashback) is a pure SEPARATOR -- the only order reader asks "is the card above me a creature card", so every
// separator answers "no" forever and any two are interchangeable. Everything else keeps its name.
inline std::uint64_t ArrangementClass(const Card& c)
{
    if (IsToken(c)) { return 0; }
    if (!IsCreatureCard(c) && !CanLeave(c)) { return 0; }
    return c.m_name_hash == 0 ? 1 : c.m_name_hash;
}

// Is the ORDER of the simultaneous batch gy[start, end) observable, ever? Not when no reader is in the batch and every
// reader below the batch is SEALED -- some separator (a card that is not a creature and can never leave) lies between
// it and the batch, so nothing can ever expose it to a batch card. Then every order reaches the same future and the
// code order stands (an identity fold). A batch of fewer than two non-separator classes has one order.
inline bool BatchOrderObservable(const std::vector<Card>& gy, std::size_t start)
{
    if (start >= gy.size()) { return false; }
    // Fewer than two distinct classes -> every arrangement is the same sequence of classes.
    {
        std::uint64_t first = 0; bool have = false, two = false;
        for (std::size_t i = start; i < gy.size(); ++i)
        {
            const std::uint64_t k = ArrangementClass(gy[i]);
            if (!have) { first = k; have = true; }
            else if (k != first) { two = true; break; }
        }
        if (!two) { return false; }
    }
    for (std::size_t i = start; i < gy.size(); ++i) { if (IsReader(gy[i])) { return true; } }
    // A reader below the batch: exposed unless a separator seals it.
    for (std::size_t i = start; i-- > 0;)
    {
        const Card& c = gy[i];
        if (IsReader(c)) { return true; }                       // reached a reader with no seal above it
        if (!IsToken(c) && !IsCreatureCard(c) && !CanLeave(c)) { return false; }   // sealed below this point
    }
    return false;
}

// The OBSERVABLE KEY of a graveyard's order (Recursion I2, 2026-12-25): two graveyards with the same multiset and the
// same key reach the same future. Proof sketch (the same model as BatchOrderObservable): cards only arrive on TOP; a
// SEPARATOR (a nontoken noncreature card that can never leave) is never removed and is never a creature, so no card
// below it can ever become "directly above" a reader above it, nor a card above it "directly above" a reader below it
// -- the graveyard splits at separators into independent SEGMENTS. In a segment, cards below its lowest reader can never
// sit directly above any reader (readers below are sealed off), so only the ordered classes from the segment's lowest
// reader to the segment's end matter, plus whether the segment is the TOP one (open to later arrivals) or sealed. A
// segment with no reader matters not at all (two separators with anything between act as one). Everything below the
// lowest reader is the SuffixFold's unordered part. Used to fold a discard package's arrangements to one per key.
// INCREMENTAL form of ObservableKey (Recursion I3, 2026-12-25): feed the graveyard bottom -> top one card at a time,
// then Finish(). Scanning from the bottom is the same as scanning from the lowest reader (before the first reader a
// separator closes an empty segment and a non-separator is not recorded), so a scanner fed the old graveyard ONCE can
// be COPIED per batch arrangement and fed only the batch + the spell -- no graveyard copy per arrangement (the per-node
// cost I2 measured: every class permutation copied the whole graveyard to key it).
struct KeyScanner
{
    struct Info { bool token = false, sep = false, reader = false; std::uint64_t hash = 1; };
    static Info Of(const Card& c)
    {
        Info i;
        i.token = IsToken(c);
        if (i.token) { return i; }
        i.sep    = !IsCreatureCard(c) && !CanLeave(c);
        i.reader = IsReader(c);
        i.hash   = c.m_name_hash == 0 ? 1 : c.m_name_hash;
        return i;
    }
    std::vector<std::uint64_t> key, seg;
    bool have_reader = false;
    void Feed(const Info& i)
    {
        if (i.token) { return; }
        if (i.sep) { Close(2); return; }                    // a separator seals the segment
        if (i.reader) { have_reader = true; }
        if (have_reader) { seg.push_back(i.hash); }
    }
    void Feed(const Card& c) { Feed(Of(c)); }
    void Close(std::uint64_t term)
    {
        if (have_reader) { key.insert(key.end(), seg.begin(), seg.end()); key.push_back(term); }
        seg.clear();
        have_reader = false;
    }
    std::vector<std::uint64_t> Finish() { Close(1); return std::move(key); }   // the top segment is open
};

inline std::vector<std::uint64_t> ObservableKey(const std::vector<Card>& gy)
{
    KeyScanner k;
    for (const Card& c : gy) { k.Feed(c); }
    return k.Finish();
}

// Every class-distinct ARRANGEMENT of `batch` (bottom -> top), as index permutations into `batch`. The CODE ORDER
// (identity) is always first; the rest follow in lexicographic class order. Same-class cards keep their relative code
// order (they are interchangeable). `cap` bounds the list (0 = no cap); the human chooser is sequential and never
// needs the list.
inline std::vector<std::vector<int>> Arrangements(const std::vector<Card>& batch, std::size_t cap = 0)
{
    const int m = static_cast<int>(batch.size());
    std::vector<std::uint64_t> cls(static_cast<std::size_t>(m));
    for (int i = 0; i < m; ++i) { cls[static_cast<std::size_t>(i)] = ArrangementClass(batch[static_cast<std::size_t>(i)]); }
    auto to_perm = [&](const std::vector<std::uint64_t>& seq)
    {
        std::vector<int> perm;
        std::vector<char> used(static_cast<std::size_t>(m), 0);
        for (std::uint64_t k : seq)
        {
            for (int i = 0; i < m; ++i)
            {
                if (!used[static_cast<std::size_t>(i)] && cls[static_cast<std::size_t>(i)] == k)
                { used[static_cast<std::size_t>(i)] = 1; perm.push_back(i); break; }
            }
        }
        return perm;
    };
    std::vector<std::vector<int>> out;
    out.push_back(to_perm(cls));                 // the code order first
    std::vector<std::uint64_t> seq = cls;
    std::sort(seq.begin(), seq.end());
    do
    {
        if (seq == cls) { continue; }
        out.push_back(to_perm(seq));
        if (cap != 0 && out.size() >= cap) { break; }
    } while (std::next_permutation(seq.begin(), seq.end()));
    return out;
}

// Rearrange gy[start, end) by `perm` (bottom -> top indices into that suffix).
inline void ApplyArrangement(std::vector<Card>& gy, std::size_t start, const std::vector<int>& perm)
{
    const std::size_t m = gy.size() - start;
    if (perm.size() != m) { return; }
    std::vector<Card> suffix;
    suffix.reserve(m);
    for (int i : perm) { suffix.push_back(gy[start + static_cast<std::size_t>(i)]); }
    for (std::size_t i = 0; i < m; ++i) { gy[start + i] = std::move(suffix[i]); }
}

// Put the suffix gy[start, end) into the order `numbers` lists (bottom -> top, by card number) when the suffix holds
// exactly those cards; otherwise (a discard replaced, a madness exile) leave it as it is.
inline void OrderSuffixByNumbers(std::vector<Card>& gy, std::size_t start, const std::vector<int>& numbers)
{
    if (start > gy.size() || gy.size() - start != numbers.size()) { return; }
    std::vector<int> perm;
    perm.reserve(numbers.size());
    std::vector<char> used(numbers.size(), 0);
    for (int n : numbers)
    {
        int at = -1;
        for (std::size_t i = 0; i < numbers.size(); ++i)
        { if (!used[i] && gy[start + i].m_number == n) { at = static_cast<int>(i); break; } }
        if (at < 0) { return; }
        used[static_cast<std::size_t>(at)] = 1;
        perm.push_back(at);
    }
    ApplyArrangement(gy, start, perm);
}

// The CANONICAL arrangement (bottom -> top) a provider may ORDER first (never prune to: it is not dominant in every
// case -- see the unit test GraveyardOrderCanonicalIsNotDominant). With an OPEN reader on top of the old graveyard:
// readers, then other creatures, then the rest. Otherwise, when the batch holds a non-reader creature: readers, then
// creatures, then the rest (each reader is capped by a creature); with no such creature: the rest, then the readers
// (the top reader stays open for a later creature this turn).
inline std::vector<int> CanonicalArrangement(const std::vector<Card>& gy, std::size_t start)
{
    const std::size_t m = gy.size() - start;
    bool open_reader_top = false;
    for (std::size_t i = start; i-- > 0;)
    {
        if (IsToken(gy[i])) { continue; }
        open_reader_top = IsReader(gy[i]);
        break;
    }
    bool batch_creature = false;
    for (std::size_t i = start; i < gy.size(); ++i)
    { if (!IsReader(gy[i]) && IsCreatureCard(gy[i])) { batch_creature = true; break; } }
    std::vector<int> readers, creatures, rest;
    for (std::size_t i = 0; i < m; ++i)
    {
        const Card& c = gy[start + i];
        if (IsReader(c)) { readers.push_back(static_cast<int>(i)); }
        else if (IsCreatureCard(c)) { creatures.push_back(static_cast<int>(i)); }
        else { rest.push_back(static_cast<int>(i)); }
    }
    std::vector<int> perm;
    if (open_reader_top || batch_creature)
    {
        perm.insert(perm.end(), readers.begin(), readers.end());
        perm.insert(perm.end(), creatures.begin(), creatures.end());
        perm.insert(perm.end(), rest.begin(), rest.end());
    }
    else
    {
        perm.insert(perm.end(), rest.begin(), rest.end());
        perm.insert(perm.end(), readers.begin(), readers.end());
    }
    return perm;
}

} // namespace gyorder
