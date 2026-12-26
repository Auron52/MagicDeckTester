#pragma once
#include "Card.h"
#include "IndexCarry.h"
#include "DuelHooks.h"
#include <vector>
#include <random>
#include <cstdint>
#include <stdexcept>
#include <algorithm>

// Draw-from-top library backed by a single vector with a TOP CURSOR.
//
// Draws advance an index (m_top) instead of erasing element 0, so DrawTop is O(1)
// rather than shifting the whole remaining library on every draw. That front-erase
// (erase(begin())) was ~7.6% of a search game -- callgrind, vector<Card>::_M_erase.
//
// The already-drawn prefix [0, m_top) is dead weight; the COPY constructor/assignment
// drop it (they copy only the live window [m_top, end)), so a deep-copied state -- the
// search's hot path -- carries only the live library and pays the SAME copy cost as the
// old erase-shrink form (one backing alloc + n_live Card copies). Net effect: the
// per-draw O(n) shift disappears, the per-node copy cost is unchanged.
//
// Everything observable is identical to the old `: public std::vector<Card>` form --
// the draw ORDER, size(), front()/operator[0]=top, the shuffle order -- so games stay
// BYTE-IDENTICAL (no ground-truth re-baseline). The public surface mirrors exactly the
// std::vector<Card> members the engine used, but every index/iterator is relative to the
// live window [m_top, end).
class Library
{
public:
    using value_type     = Card;
    using iterator       = std::vector<Card>::iterator;
    using const_iterator = std::vector<Card>::const_iterator;

    Library() = default;

    // The NC play instrument observes UNKNOWN real draws only. Search samples copy the library,
    // so their draw calls have a different `this` and cannot request an executor re-decision.
    // A known top (placed by a prior action) was already visible to the policy before the draw.
    //
    // ...UNLESS it became known AFTER the policy decided (SeenAtDecision; MTG_NC_REDRAW_SEEN, default ON). "Known" in
    // the mask means "placed by the owner", and a Ponder places the cards it looks at and then draws the top one inside
    // ONE resolution: the drawn card is mask-known, yet the decision that cast the Ponder searched a SAMPLED library and
    // never saw it. Counting only mask-unknown draws skipped the re-decision there, so the drawn card was never planned
    // with (review set 1 WP-C1, C1ALL__006 R5: a Ponder kept Street Wraith over a Toxic Deluge, the Ponder-order chooser
    // picked that order FOR the line "cycle the Wraith, cast the Deluge", and the phase then ended without acting on
    // it). With a decision snapshot installed, a draw counts unless its card was known WHEN THE POLICY LAST DECIDED.
    // Without one (the snapshot was never taken), the old rule: the mask alone.
    class UnknownDrawScope
    {
    public:
        UnknownDrawScope(const Library& library, int& count)
            : m_old_target(s_unknown_draw_target), m_old_count(s_unknown_draw_count), m_old_seen(s_seen_at_decision)
        { s_unknown_draw_target = &library; s_unknown_draw_count = &count; }
        ~UnknownDrawScope()
        { s_unknown_draw_target = m_old_target; s_unknown_draw_count = m_old_count; s_seen_at_decision = m_old_seen; }
        UnknownDrawScope(const UnknownDrawScope&) = delete;
        UnknownDrawScope& operator=(const UnknownDrawScope&) = delete;
        // THE POLICY'S VIEW AT ITS DECISION: the card numbers of `library`'s known positions now (and of its top, when a
        // continuous reveal shows it). Called right before each decision; replaces the previous snapshot.
        void SeenAtDecision(const Library& library, bool top_visible)
        {
            m_seen.clear();
            const std::size_t n = std::min<std::size_t>(library.size(), 32);
            for (std::size_t i = 0; i < n; ++i)
            {
                if (library.KnownAt(i) || (i == 0 && top_visible)) { m_seen.push_back(library.RawAt(i).m_number); }
            }
            s_seen_at_decision = &m_seen;
        }
    private:
        const Library* m_old_target;
        int* m_old_count;
        const std::vector<std::int32_t>* m_old_seen;
        std::vector<std::int32_t> m_seen;
    };

    // Called only by AttemptDrawIntoHand, before it removes the top card. Library removal for
    // milling, exile, or playing the top card is not a draw and must not re-enter the NC policy.
    bool WatchingActualDraw() const { return this == s_unknown_draw_target; }
    void NoteActualDraw(bool top_visible = false)
    {
        if (!WatchingActualDraw() || s_unknown_draw_count == nullptr || size() == 0) { return; }
        bool known = KnownAt(0) || top_visible;
        if (known && s_seen_at_decision != nullptr)   // known now -- but was it known when the policy decided?
        {
            const std::int32_t n = RawAt(0).m_number;
            known = std::find(s_seen_at_decision->begin(), s_seen_at_decision->end(), n) != s_seen_at_decision->end();
        }
        if (!known) { ++*s_unknown_draw_count; }
    }

    // Copy drops the drawn prefix: a deep-copied state only needs the live library, and
    // dropping keeps the per-node copy cost equal to the old (erase-shrunk) vector form.
    Library(const Library& o)
        : m_cards(o.m_cards.begin() + static_cast<std::ptrdiff_t>(o.m_top), o.m_cards.end()),
          m_bottom_known(o.m_bottom_known), m_bottom_placed(o.m_bottom_placed), m_known_top(o.m_known_top)
    {
    }
    Library& operator=(const Library& o)
    {
        if (this != &o)
        {
            m_cards.assign(o.m_cards.begin() + static_cast<std::ptrdiff_t>(o.m_top), o.m_cards.end());
            m_top = 0;
            m_bottom_known = o.m_bottom_known;
            m_bottom_placed = o.m_bottom_placed;
            m_known_top = o.m_known_top;
        }
        return *this;
    }
    Library(Library&&) noexcept            = default;
    // COMPLETE LOGICAL EQUALITY (the mana oracle shares identical boards; BoardsEqual in ai/ManaOracle.cpp): the
    // live window [m_top, end) and every piece of known-library information. The drawn prefix below m_top is not
    // part of the library (no reader reaches it; a copy drops it), so two libraries that differ only there are equal.
    bool operator==(const Library& o) const
    {
        return size() == o.size() && m_bottom_known == o.m_bottom_known && m_bottom_placed == o.m_bottom_placed
            && m_known_top == o.m_known_top
            && std::equal(m_cards.begin() + static_cast<std::ptrdiff_t>(m_top), m_cards.end(),
                          o.m_cards.begin() + static_cast<std::ptrdiff_t>(o.m_top));
    }
    Library& operator=(Library&&) noexcept = default;

    // --- size / access over the live window [m_top, end) ---
    bool        empty() const { return m_top >= m_cards.size(); }

    // THE KNOWN BOTTOM PILE: how many of the library's LAST cards this player put there himself (a
    // scry's bottom, a London mulligan's bottom) since the last shuffle -- public information, so a
    // provider may read those cards (RawAt(size() - KnownBottom() + i)). Drawing into the pile
    // shrinks it with the library (the min). Sites that bottom without noting (a dig's "rest to the
    // bottom") only make the count conservative. Read by GaladrielProvider's Crackle rule.
    void        NoteBottomed()      { if (m_bottom_known < 0xFF) { ++m_bottom_known; } }
    std::size_t KnownBottom() const { return std::min<std::size_t>(m_bottom_known, size()); }
    std::size_t size()  const { return m_cards.size() - m_top; }

    // ---- KNOWN LIBRARY INFORMATION (the owner's legitimate knowledge; 2026-10-28) ----------------
    // WHAT THE PLAYER KNOWS about his own library, maintained by the mutation primitives below so no
    // effect site has to remember to note it:
    //   * KNOWN POSITIONS from the top (bit i of m_known_top = live position i, i < 32): a card the
    //     owner PLACED there himself -- every insert() is a placement by a game action whose card the
    //     owner saw (a Brainstorm put-back, Ponder's / a scry's keep-on-top, Long-Term Plans' third
    //     from the top, a tuck). A draw shifts the mask (DrawTop / erase at 0), an erase deeper in the
    //     library closes its gap, an insert opens one.
    //   * THE PLACED BOTTOM BLOCK (m_bottom_placed): how many of the library's LAST cards were put
    //     there by a game action since the last shuffle (every push_back: a scry / mulligan bottom,
    //     the Cyclone walk's random-order bottom). The owner knows WHICH cards they are; their ORDER
    //     may be random (the walk), so a blind reader treats the block as a known set.
    //   * Any SHUFFLE forgets both (Shuffle / ShuffleByKey / assign).
    // READ ONLY BY THE BLIND SEARCH (BlindUnknownOrder below, MTG_SEARCH_BLIND_UNKNOWN): nothing else
    // in the engine reads these fields, no key folds them, so play with the blind mode off is byte-
    // identical by construction. They share the 8 bytes the old 32-bit m_top + m_bottom_known held,
    // so sizeof(Library) stays 32 (Player 200 / GameState 1160, Dominance.h's tripwires).
    std::uint32_t KnownTopMask()   const { return m_known_top; }
    std::size_t   BottomPlaced()   const { return std::min<std::size_t>(m_bottom_placed, size()); }
    bool          KnownAt(std::size_t i) const { return i < 32 && ((m_known_top >> i) & 1u) != 0; }
    // The leading run of known positions (0 when the top card is unknown).
    int           KnownTopRun()    const { int n = 0; while (n < 32 && ((m_known_top >> n) & 1u) != 0) { ++n; } return std::min<int>(n, static_cast<int>(size())); }
    // Explicit notes, for a site that reveals cards without moving them (none in the engine today).
    void          NoteKnownAt(std::size_t i) { if (i < 32) { m_known_top |= (1u << i); } }

    // THE BLIND RESHUFFLE (the known-respecting clairvoyance test; MTG_SEARCH_BLIND_UNKNOWN). Re-randomise
    // ONLY what the owner does not know: every live position that is neither a known position nor in the
    // placed bottom block is refilled from those same cards in a keyed order (splitmix64(salt, m_number),
    // the ShuffleByKey key), and the bottom block is permuted among itself (a set the owner knows, in an
    // order he may not). Known positions keep their card. The knowledge fields are unchanged (the result
    // is still "these positions known"). Never called by play unless the blind mode is on.
    void BlindUnknownOrder(std::uint64_t salt)
    {
        const std::size_t n = size();
        if (n < 2) { return; }
        const std::size_t bottom = std::min<std::size_t>(m_bottom_placed, n);
        const std::size_t upper  = n - bottom;
        auto key = [salt](std::int32_t number) -> std::uint64_t
        {
            std::uint64_t x = salt * 0x9E3779B97F4A7C15ull
                            + (static_cast<std::uint64_t>(number) + 1) * 0xD1B54A32D192ED03ull;
            x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull;
            x ^= x >> 27; x *= 0x94D049BB133111EBull;
            x ^= x >> 31;
            return x;
        };
        auto refill = [&](const std::vector<std::size_t>& pos, std::uint64_t s2)
        {
            if (pos.size() < 2) { return; }
            std::vector<Card> cards;
            cards.reserve(pos.size());
            for (std::size_t p : pos) { cards.push_back(std::move(m_cards[m_top + p])); }
            std::vector<std::pair<std::uint64_t, std::size_t>> ord;
            ord.reserve(cards.size());
            for (std::size_t i = 0; i < cards.size(); ++i)
            { ord.push_back({ key(cards[i].m_number) ^ s2, i }); }
            std::sort(ord.begin(), ord.end(), [&](const auto& a, const auto& b)
            { return a.first != b.first ? a.first < b.first : cards[a.second].m_number < cards[b.second].m_number; });
            for (std::size_t i = 0; i < pos.size(); ++i) { m_cards[m_top + pos[i]] = std::move(cards[ord[i].second]); }
        };
        std::vector<std::size_t> unknown;
        unknown.reserve(upper);
        for (std::size_t i = 0; i < upper; ++i) { if (!KnownAt(i)) { unknown.push_back(i); } }
        refill(unknown, 0);
        // The KNOWN bottom (KnownBottom: scry-bottomed cards in the order the player put them) stays fixed; only the rest
        // of the placed block (an order he may not know) is permuted among itself (USER 2026-12-10: "known cards put on
        // the bottom are known on the bottom").
        const std::size_t fixed_bottom = std::min<std::size_t>(KnownBottom(), bottom);
        std::vector<std::size_t> bot;
        for (std::size_t i = upper; i < n - fixed_bottom; ++i) { if (!KnownAt(i)) { bot.push_back(i); } }
        refill(bot, 0x5bd1e9955bd1e995ull);
    }

    // --- INDEX-CARRY (src/core/IndexCarry.h): every PUBLIC read of a card's identity records that
    // the game could have seen that index. Null sink => one predicted-not-taken branch, byte-
    // identical. Shuffle()/ShuffleByKey() deliberately reach m_cards[m_top + k] DIRECTLY and so are
    // NOT recorded: a shuffle permutes identities it never reveals to the player.
    Card&       front()       { indexcarry::NoteNumber(m_cards[m_top].m_number); return m_cards[m_top]; }
    const Card& front() const { indexcarry::NoteNumber(m_cards[m_top].m_number); return m_cards[m_top]; }

    Card&       operator[](std::size_t i)
    { indexcarry::NoteNumber(m_cards[m_top + i].m_number); return m_cards[m_top + i]; }
    const Card& operator[](std::size_t i) const
    { indexcarry::NoteNumber(m_cards[m_top + i].m_number); return m_cards[m_top + i]; }

    // ITERATION IS A WHOLE-LIBRARY READ and is recorded as such -- it makes every card's identity
    // relevant even though none was drawn, so the carry must answer conservatively (MarkAll). That
    // is deliberately blunt: a provider that sums library composition (pips, outlets, counts) makes
    // an UNDRAWN card outcome-relevant, which is precisely the "inaccessible != irrelevant" trap.
    // Two call sites are exempt via RawAt() below, each for a stated reason.
    iterator       begin()       { indexcarry::NoteWholeLibraryRead(); return m_cards.begin() + static_cast<std::ptrdiff_t>(m_top); }
    iterator       end()         { return m_cards.end(); }
    const_iterator begin() const { indexcarry::NoteWholeLibraryRead(); return m_cards.begin() + static_cast<std::ptrdiff_t>(m_top); }
    const_iterator end()   const { return m_cards.end(); }

    // NON-RECORDING positional access, for the sites whose use of a card's identity provably cannot
    // make an undrawn card outcome-relevant. Returns exactly what operator[] returns, so every game
    // stays byte-identical; the ONLY difference is that the access is not recorded. Each caller owes
    // its own written argument -- see IndexCarry.h; the exemptions are NOT interchangeable, because
    // a memo-key digest is safe BY CONSTRUCTION while a loop feeding a decision VALUE is only safe
    // under a precondition the consumer has to check.
    //
    // THE MUTABLE OVERLOAD IS SETUP-ONLY. It exists for GoldFishRunner::AssignCardNumbers, which
    // STAMPS m_number onto a library that is still in decklist order, before the opening shuffle --
    // so there is no information to leak: the numbering is what the carry's bit assignment is
    // DERIVED from, and the walk happens before the game has a state to decide anything in. Do not
    // reach for it from anywhere a game is in progress.
    const Card& RawAt(std::size_t i) const { return m_cards[m_top + i]; }
    Card&       RawAt(std::size_t i)       { return m_cards[m_top + i]; }

    // --- mutation (forwarded; the passed iterators already point into the live window) ---
    // A push_back is a BOTTOM placement by a game action (see KNOWN LIBRARY INFORMATION above).
    // REVEAL FIX G5 (duel NC, duel-nc.md 7.9.1; duelhook::t_reveal_fix only): a shuffle hides where every card went, so
    // a card's public mark (Card::m_public_known: revealed onto the top, revealed then cast and shuffled back) is gone.
    void ForgetPublicMarks()
    {
        if (!duelhook::t_reveal_fix) { return; }
        for (std::size_t k = m_top; k < m_cards.size(); ++k) { m_cards[k].m_public_known = false; }
    }

    void push_back(const Card& c) { m_cards.push_back(c); NotePlacedBottom(); }
    void push_back(Card&& c)      { m_cards.push_back(std::move(c)); NotePlacedBottom(); }

    // erase / insert keep the known-position mask aligned with the live positions (an insert is a
    // placement the owner knows; an insert at the very bottom is a bottom placement).
    iterator erase(const_iterator pos)
    {
        const std::size_t n0  = size();
        const std::size_t idx = static_cast<std::size_t>(pos - (m_cards.cbegin() + static_cast<std::ptrdiff_t>(m_top)));
        KnownErase(idx);
        if (m_bottom_placed > 0 && idx < n0 && idx >= n0 - std::min<std::size_t>(m_bottom_placed, n0)) { --m_bottom_placed; }
        return m_cards.erase(pos);
    }
    iterator insert(const_iterator pos, const Card& c)
    {
        const std::size_t n0  = size();
        const std::size_t idx = static_cast<std::size_t>(pos - (m_cards.cbegin() + static_cast<std::ptrdiff_t>(m_top)));
        KnownInsert(idx, n0);
        return m_cards.insert(pos, c);
    }
    iterator insert(const_iterator pos, Card&& c)
    {
        const std::size_t n0  = size();
        const std::size_t idx = static_cast<std::size_t>(pos - (m_cards.cbegin() + static_cast<std::ptrdiff_t>(m_top)));
        KnownInsert(idx, n0);
        return m_cards.insert(pos, std::move(c));
    }

    template <class InputIt>
    void assign(InputIt first, InputIt last)
    {
        m_cards.assign(first, last);
        m_top = 0;
        m_bottom_known = 0;
        m_bottom_placed = 0;
        m_known_top = 0;
    }

    // --- draws ---
    // Throws if the library is empty -- drawing from an empty library is a loss condition.
    Card DrawTop()
    {
        if (empty())
        {
            // TODO: store an m_owner_index on Library at construction time, then throw a
            // DrawLossException carrying that index. GameEngine catches it and sets the loss
            // on the correct player (CR 704.5b). Required for mill win conditions where the
            // opponent is forced to draw from an empty library.
            throw std::runtime_error("DrawTop called on empty library");
        }
        // Move the top card out and advance the cursor (O(1), no shift). The vacated slot
        // joins the dead prefix and is never read again (dropped on the next copy).
        indexcarry::NoteNumber(m_cards[m_top].m_number);
        m_known_top >>= 1;   // the known positions move up one (KNOWN LIBRARY INFORMATION)
        return std::move(m_cards[m_top++]);
    }

    // Draws up to n cards from the top and appends them to destination, stopping if the library
    // runs out (deck-out safe -- never throws). Returns the number actually drawn, so a caller can
    // detect a short draw (fewer than n) and apply the draw-from-empty loss (CR 104.3c). Byte-
    // identical for every game that does not deck out (the suite never empties its library).
    int DrawN(int n, std::vector<Card>& destination)
    {
        int drawn = 0;
        for (; drawn < n && !empty(); ++drawn)
        {
            destination.push_back(DrawTop());
        }
        return drawn;
    }

    // Cross-platform deterministic shuffle of the LIVE window [m_top, end).
    //
    // std::mt19937_64 is bit-portable, but std::shuffle is implementation-defined:
    // libstdc++ and MSVC consume the engine differently, so the SAME seed yields a
    // DIFFERENT order per STL. That made the regression ground truth (generated on
    // MSVC) unreproducible on the Linux/GCC build -- proven to be the sole cause of
    // the divergence (every other engine path, incl. the eval, search, and TT hash,
    // is platform-portable). To guarantee identical games for a seed on every
    // platform, we open-code MSVC STL's std::shuffle (_Shuffle_unchecked +
    // _Rng_from_urng) rather than calling std::shuffle. This keeps the existing
    // MSVC-generated ground truth valid on Linux. std::shuffle uses the original
    // _Rng_from_urng (stable across VS versions; only uniform_int_distribution got
    // the _v2 rewrite), so this reproduction is version-stable.
    //
    // A simpler hand-rolled Fisher-Yates would also be portable but would change the
    // order and require a one-time ground-truth re-baseline; deferred intentionally.
    //
    // Shuffling the live window [m_top, end) (n = size()) reproduces the old whole-vector
    // shuffle byte-for-byte: at game setup m_top == 0, and on a mulligan the live window
    // holds exactly the same cards in the same order as the old (erase-shrunk) vector, so
    // the same algorithm over n cards yields the same permutation.
    void Shuffle(uint64_t seed)
    {
        m_bottom_known = 0;   // a shuffle forgets the known bottom pile
        m_bottom_placed = 0;  // ...and every known position (KNOWN LIBRARY INFORMATION)
        m_known_top = 0;
        ForgetPublicMarks();
        std::mt19937_64   rng(seed);
        const std::size_t n = size();
        if (n < 2) { return; }
        auto at = [&](std::size_t k) -> Card& { return m_cards[m_top + k]; };

        // _Rng_from_urng<ptrdiff_t, mt19937_64>::operator()(index): produce an
        // unbiased value in [0, index). For mt19937_64 (min=0, max=2^64-1) the
        // adapter's _Bits=64 and _Bmask=~0ull, so _Get_bits() is a single raw draw
        // and after one iteration _Ret is that draw with _Mask all-ones. Then it
        // rejection-samples to remove modulo bias, redrawing on the rejected slice.
        auto rng_index = [&](std::uint64_t index) -> std::uint64_t
        {
            const std::uint64_t mask = ~std::uint64_t(0);
            for (;;)
            {
                std::uint64_t ret = rng();
                if (ret / index < mask / index || mask % index == index - 1)
                {
                    return ret % index;
                }
            }
        };

        // _Shuffle_unchecked: forward Durstenfeld. For i = 1..n-1, draw _Off in
        // [0, i] via _Rng_from_urng(i + 1) and swap element i with element _Off.
        for (std::size_t i = 1; i < n; ++i)
        {
            std::uint64_t off = rng_index(static_cast<std::uint64_t>(i + 1)); // [0, i]
            if (off != i) { std::swap(at(i), at(static_cast<std::size_t>(off))); }
        }
    }

    // Sample an unknown future without forgetting cards this player placed. The known-position
    // mask may have holes (Long-Term Plans puts a card third from the top), so only unknown
    // positions are shuffled. The placed bottom block stays at the bottom; its unknown order is
    // sampled within that block, while explicitly known bottom cards stay fixed. A real game
    // shuffle still calls Shuffle and clears all knowledge. With nothing known this is exactly
    // Shuffle, including its cross-platform permutation.
    void ShuffleUnseen(uint64_t seed)
    {
        const std::size_t n = size();
        const std::size_t fixed_bottom = KnownBottom();
        const std::size_t placed_bottom = BottomPlaced();
        if (m_known_top == 0 && fixed_bottom == 0 && placed_bottom == 0)
        { Shuffle(seed); return; }
        const std::size_t block = std::max(fixed_bottom, placed_bottom);
        std::vector<std::size_t> upper, bottom;
        upper.reserve(n - block);
        bottom.reserve(block - fixed_bottom);
        for (std::size_t i = 0; i < n - block; ++i)
        { if (!KnownAt(i)) { upper.push_back(i); } }
        for (std::size_t i = n - block; i < n - fixed_bottom; ++i)
        { if (!KnownAt(i)) { bottom.push_back(i); } }
        std::mt19937_64 rng(seed);
        auto permute = [&](const std::vector<std::size_t>& positions)
        {
            for (std::size_t i = 1; i < positions.size(); ++i)
            {
                const std::uint64_t index = static_cast<std::uint64_t>(i + 1);
                std::uint64_t off;
                for (;;)
                {
                    const std::uint64_t ret = rng();
                    if (ret / index < UINT64_MAX / index || UINT64_MAX % index == index - 1)
                    { off = ret % index; break; }
                }
                if (off != i)
                { std::swap(m_cards[m_top + positions[i]], m_cards[m_top + positions[static_cast<std::size_t>(off)]]); }
            }
        };
        permute(upper);
        permute(bottom);
    }

    // THE SAMPLED COPY'S SHUFFLE (the blind search / duel NC only: ShuffleAfterSearch's blind branch; never the real
    // game). In a copy whose unknown order was SAMPLED (BlindUnknownOrder), that order is already one draw of a uniformly
    // random permutation, and a uniformly random permutation shuffled is uniformly random again. So the shuffle has to
    // re-randomise only what the owner KNOWS -- the known top positions and the placed bottom block (a Ponder look, a
    // Brainstorm put-back, a scry bottom): those cards go to uniformly random positions (sequential uniform insertion =
    // a uniform interleaving), the unseen cards keep their sampled relative order, and every knowledge field is cleared.
    // Every line's future has the same distribution as under a full reshuffle; what changes is that two candidate lines
    // that shuffle at different moments (a fetch cracked on turn 1 or turn 2, or held) keep ONE imagined future -- common
    // random numbers -- instead of each re-rolling its own, which let the search's min pick whichever line rolled the
    // luckiest future (EE's turn-1 land skip, docs/design/duel-nc.md 6.7). With nothing known it moves no card.
    void ShuffleKnownIntoUnseen(uint64_t seed)
    {
        const std::size_t n = size();
        const std::size_t placed = std::min<std::size_t>(std::max<std::size_t>(m_bottom_placed, m_bottom_known), n);
        std::vector<Card> unseen;
        std::vector<Card> known;
        unseen.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            Card& c = m_cards[m_top + i];
            if (KnownAt(i) || i >= n - placed) { known.push_back(std::move(c)); }
            else                               { unseen.push_back(std::move(c)); }
        }
        std::mt19937_64 rng(seed);
        for (Card& c : known)
        {
            const std::uint64_t slots = static_cast<std::uint64_t>(unseen.size()) + 1;
            std::uint64_t off;
            for (;;)
            {
                const std::uint64_t ret = rng();
                if (ret / slots < UINT64_MAX / slots || UINT64_MAX % slots == slots - 1) { off = ret % slots; break; }
            }
            unseen.insert(unseen.begin() + static_cast<std::ptrdiff_t>(off), std::move(c));
        }
        m_cards = std::move(unseen);
        m_top = 0;
        m_bottom_known = 0;
        m_bottom_placed = 0;
        m_known_top = 0;
    }

    // COMMON-RANDOM-NUMBERS reshuffle: order the live library by a per-copy priority
    // key = splitmix64(seed, m_number). Unlike Shuffle() (a Fisher-Yates whose output
    // depends on the exact multiset + draw history), each card's rank here depends ONLY
    // on its own stable m_number (assigned at deck setup, identical across two same-seed
    // games). So removing a card -- e.g. a fetchland pulling one land out -- leaves every
    // OTHER card's relative order UNCHANGED. Two games (two policies) that reach this
    // reshuffle with nearly the same library therefore draw nearly the same cards: they
    // diverge ONLY by the specifically-different cards each removed, not by a full
    // re-permutation. That holds the realized future consistent across an A/B while still
    // being a genuine (non-game-start, non-clairvoyant) reshuffle. m_number is unique per
    // live card, so the key is a total order (tie-break on m_number for hash collisions).
    // ShuffleByKey's per-card priority (the order is ascending (ShuffleKey, m_number)). Public so a reader that
    // must PREDICT a future keyed reshuffle exactly (MazesEndProvider's library-order winless bound) shares the
    // one definition instead of a copy.
    static std::uint64_t ShuffleKey(std::uint64_t seed, std::int32_t number)
    {
        std::uint64_t x = seed * 0x9E3779B97F4A7C15ull
                        + (static_cast<std::uint64_t>(number) + 1) * 0xD1B54A32D192ED03ull;
        x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull;
        x ^= x >> 27; x *= 0x94D049BB133111EBull;
        x ^= x >> 31;
        return x;
    }
    void ShuffleByKey(uint64_t seed)
    {
        m_bottom_known = 0;   // a shuffle forgets the known bottom pile
        m_bottom_placed = 0;  // ...and every known position (KNOWN LIBRARY INFORMATION)
        m_known_top = 0;
        ForgetPublicMarks();
        const std::size_t n = size();
        if (n < 2) { return; }
        auto key = [seed](std::int32_t number) -> std::uint64_t { return ShuffleKey(seed, number); };
        // Decorate-sort-undecorate. The sort key is a PURE function of (seed, m_number), so it was
        // wastefully recomputed inside every comparison -- O(n log n) splitmix64 evaluations -- while
        // stable_sort also shuffled heavy Card objects through its merge buffer. Instead compute each
        // key ONCE (O(n)), sort lightweight (key, number, offset) records, then permute the cards a
        // single time. The comparator is (key asc, m_number asc); m_number is unique per live card, so
        // the order is a strict TOTAL order and the resulting permutation is uniquely determined --
        // BYTE-IDENTICAL to the old whole-Card sort. Because the tie-break m_number is itself UNIQUE,
        // no two records can compare equal on the full comparator, so std::sort (in-place introsort)
        // yields the same order as stable_sort would -- and avoids stable_sort's per-call merge-buffer
        // heap allocation (that temp buffer was the dominant shuffle cost in the rollout profile).
        // thread_local scratch avoids a per-call heap alloc (ShuffleByKey is hot in rollouts); no nested
        // ShuffleByKey exists, so the buffer is never clobbered mid-use.
        struct Deco { std::uint64_t key; std::int32_t number; std::uint32_t off; };
        static thread_local std::vector<Deco> deco;
        deco.clear(); deco.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            const Card& c = m_cards[m_top + i];
            deco.push_back(Deco{ key(c.m_number), c.m_number, static_cast<std::uint32_t>(i) });
        }
        std::sort(deco.begin(), deco.end(), [](const Deco& a, const Deco& b)
        { return a.key != b.key ? a.key < b.key : a.number < b.number; });
        // Apply the permutation IN PLACE by following its cycles: destination j takes the card that sat
        // at deco[j].off. One Card move per element plus one per cycle, against two per element through
        // a scratch vector before (perf, Landfall 2026-10-15: every land search shuffles, and the Card
        // traffic was most of this function's self time). Same permutation -> byte-identical order.
        // A visited destination is marked by overwriting its `off` with kDone once its source is read.
        constexpr std::uint32_t kDone = 0xFFFFFFFFu;
        Card* const base = m_cards.data() + m_top;
        for (std::size_t j = 0; j < n; ++j)
        {
            const std::uint32_t first = deco[j].off;
            if (first == kDone) { continue; }                       // already placed by an earlier cycle
            if (first == j) { deco[j].off = kDone; continue; }      // fixed point: the card stays
            Card hold = std::move(base[j]);
            std::size_t k = j;
            for (;;)
            {
                const std::uint32_t src = deco[k].off;
                deco[k].off = kDone;
                if (src == j) { base[k] = std::move(hold); break; }
                base[k] = std::move(base[src]);
                k = src;
            }
        }
    }

private:
    static inline thread_local const Library* s_unknown_draw_target = nullptr;
    static inline thread_local int* s_unknown_draw_count = nullptr;
    static inline thread_local const std::vector<std::int32_t>* s_seen_at_decision = nullptr;   // UnknownDrawScope
    void NotePlacedBottom() { if (m_bottom_placed < 0xFF) { ++m_bottom_placed; } }
    // Remove live position idx from the known mask (positions below it move up one).
    void KnownErase(std::size_t idx)
    {
        if (idx >= 32) { return; }
        const std::uint32_t low  = idx == 0 ? 0u : (m_known_top & ((1u << idx) - 1u));
        const std::uint32_t high = idx >= 31 ? 0u : ((m_known_top >> (idx + 1)) << idx);
        m_known_top = low | high;
    }
    // Open live position idx as a KNOWN position (positions at and below it move down one). An insert
    // at the very bottom of a non-empty library is a bottom placement instead.
    void KnownInsert(std::size_t idx, std::size_t n0)
    {
        if (idx >= n0 && n0 > 0) { NotePlacedBottom(); return; }
        if (idx >= 32) { return; }
        const std::uint32_t lowmask = idx == 0 ? 0u : ((1u << idx) - 1u);
        const std::uint32_t low  = m_known_top & lowmask;
        const std::uint32_t high = (m_known_top & ~lowmask) << 1;
        m_known_top = low | (1u << idx) | high;
    }

    std::vector<Card> m_cards;
    // 16-bit index + two 8-bit counts + the 32-bit known-position mask share the 8 bytes the old
    // 32-bit m_top / m_bottom_known held: sizeof(Library) stays 32, and the search deep-copies two of
    // them at every node. (No library approaches 65,535 cards; the counts saturate at 255.)
    std::uint16_t     m_top = 0;   // index of the current top; live library is [m_top, size())
    std::uint8_t      m_bottom_known = 0;    // see NoteBottomed
    std::uint8_t      m_bottom_placed = 0;   // see KNOWN LIBRARY INFORMATION
    std::uint32_t     m_known_top = 0;       // see KNOWN LIBRARY INFORMATION
};
static_assert(sizeof(Library) == 32, "Library grew -- see the packing note above its fields");
