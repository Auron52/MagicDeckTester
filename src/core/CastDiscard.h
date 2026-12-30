#pragma once
// THE SHARED CAST-TIME DISCARD AXIS (Recursion I2, 2026-12-25) -- "As an additional cost to cast this spell, discard N
// (or X) cards": Cathartic Reunion (spell_discard_cost 2), Firestorm (cast_discard_x), Conflagrate's flashback
// (flashback_discard_x). Plus Firestorm's exact-X target set and Fateful Showdown's discard-hand-then-draw.
//
// THE PIN. A discard cost is paid at the CAST (CR 601.2b/601.2h): the cards leave the hand before any cast trigger and
// before the spell resolves, so they lie BELOW it in the graveyard (CR 608.2n). The search pins WHICH cards -- and, when
// gyorder::BatchOrderObservable says the graveyard order of the batch can ever matter (Krovikan Horror), in which ORDER
// -- as an ordered NAME package on Action::pitch_name (the field already carries a cast-cost hand card -- Fury's pitch
// -- through CastRiders into both worlds' cast paths, and is folded into every plan signature / fold key; a package is
// told apart from a pitch name by its leading kMarker byte). Bottom card first. Names, not hand slots: an earlier cast
// of the same plan shifts slots, never names, and copies of one name are interchangeable in hand.
//
// THE FAN (Packages). Every distinct MULTISET of n names over the non-staged hand minus the cast card (the identity
// fold: copies are interchangeable -- a sound collapse), times, only when the batch order is observable, every
// class-distinct arrangement (gyorder::Arrangements: same name or two pure separators are interchangeable -- sound).
// The provider only ORDERS: multisets by summed DecisionProvider::PutBackRanking position (most expendable first, the
// Last Stand DiscardSetCandidates rule), arrangements with the provider's GraveyardArrangement first. No prune.
//
// UNPINNED (empty package): human play asks the `discard` chooser card by card (then the gy_order panel orders the
// batch, GyShuffleBatch); an autonomous unpinned apply happens only beyond the horizon (rollout-leaf enumeration
// keeps the unpinned base -- the permitted playout policy) and takes candidate 0.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "SpellEffects.h"
#include "GraveyardOrder.h"
#include "CastDiscardPackage.h"

namespace castdiscard
{
// (kMarker / kSep / Encode / IsPackage / Decode live in CastDiscardPackage.h: SpellEffects.h reads them too.)
inline bool IsPackage(const InternedName& n) { return !n.empty() && IsPackage(n.str()); }
// How many copies of `name` the package on `pitch` uses (0 for a plain pitch name, counted by the caller).
inline int PackageUses(const InternedName& pitch, const InternedName& name)
{
    if (!IsPackage(pitch)) { return 0; }
    int n = 0;
    for (const std::string& s : Decode(pitch.str())) { if (s == name.str()) { ++n; } }
    return n;
}

// Does this cast carry a cast-time discard, and how many cards (chosen_x = X for the X forms)?
inline bool HasCastDiscard(const CardParams& p, bool from_graveyard)
{
    if (from_graveyard) { return p.flashback_discard_x; }
    return p.spell_discard_cost > 0 || p.cast_discard_x;
}
inline int RequiredDiscards(const CardParams& p, bool from_graveyard, int chosen_x)
{
    if (from_graveyard) { return p.flashback_discard_x ? std::max(0, chosen_x) : 0; }
    if (p.cast_discard_x) { return std::max(0, chosen_x); }
    return std::max(0, p.spell_discard_cost);
}

// Non-staged hand cards other than the card being cast (`cast_number`; 0 = none excluded).
inline int OtherHandCards(const Player& pl, int cast_number)
{
    int n = 0;
    for (const Card& c : pl.hand) { if (PutBackEligible(c) && c.m_number != cast_number) { ++n; } }
    return n;
}
inline int NonStagedHandCount(const GameState& s, int me)
{
    int n = 0;
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand) { if (PutBackEligible(c)) { ++n; } }
    return n;
}

// Hand index of a copy of `name` to discard (never the cast card, never a staged card); the LAST such copy. -1 none.
inline int FindDiscardHandIndex(const Player& pl, const std::string& name, int cast_number,
                                const std::vector<int>& taken = {})
{
    for (int h = static_cast<int>(pl.hand.size()) - 1; h >= 0; --h)
    {
        const Card& c = pl.hand[static_cast<std::size_t>(h)];
        if (c.m_number == cast_number || c.m_name != name || !PutBackEligible(c)) { continue; }
        if (std::find(taken.begin(), taken.end(), h) != taken.end()) { continue; }
        return h;
    }
    return -1;
}
// Does the hand hold every card of the package now (multiplicity included)?
inline bool PackageAvailable(const Player& pl, const std::vector<std::string>& names, int cast_number)
{
    std::vector<int> taken;
    for (const std::string& nm : names)
    {
        const int h = FindDiscardHandIndex(pl, nm, cast_number, taken);
        if (h < 0) { return false; }
        taken.push_back(h);
    }
    return true;
}

// The graveyard ORDERS of a simultaneous batch arriving on `me`'s graveyard (bottom first; index permutations into
// `batch`): the code order alone when the order can never matter (no order reader in the deck, fewer than two cards,
// or gyorder::BatchOrderObservable says no); otherwise every class-distinct arrangement (gyorder::Arrangements) folded
// to ONE per gyorder::ObservableKey of the graveyard the event leaves -- the batch, then `spell` (may be null) on top
// (CR 608.2n). SOUND (see ObservableKey). The provider's GraveyardArrangement is ORDERED first, never pruned to.
//
// LAZY AND EXACT (Recursion I4, 2026-12-25): ArrangementStream yields the SAME list in the SAME order without
// enumerating every class permutation. I3 measured the old shape (gyorder::Arrangements, then one KeyScanner pass per
// permutation) at 663 s for 0.79M units on seed 9103 gi 2: a whole-hand discard of 8 distinct cards is 40,320
// permutations per CollectActions call, nearly all folded away or never admitted (the package wave admits ranks 0-1
// once the budget is spent), and none of that work was billed. The stream walks the permutations as a DFS in the same
// lexicographic class order with two exact cuts: (1) a node (scanner state, classes left) already visited reaches only
// keys already met at an earlier, lexicographically smaller leaf -- the completions' keys depend on nothing else -- so
// its subtree is skipped (the first occurrence of every key is still the one emitted); (2) the caller pulls options
// one at a time (Has / Perm), so a site walked only to rank 1 never builds rank 2. The provider's canonical arrangement
// and the code order are seeded first, exactly as before (canon, then the code order, then lexicographic order).
class ArrangementStream
{
public:
    ArrangementStream() = default;
    // The batch's order is unobservable (or the batch is too small): one option, the code order.
    static ArrangementStream Single(std::size_t m)
    {
        ArrangementStream a;
        std::vector<int> code(m);
        for (std::size_t i = 0; i < m; ++i) { code[i] = static_cast<int>(i); }
        a.out_.push_back(std::move(code));
        a.done_ = true;
        return a;
    }
    ArrangementStream(const std::vector<Card>& batch, const std::vector<Card>& old_gy, const Card* spell,
                      const std::vector<int>& canon)
    {
        m_ = static_cast<int>(batch.size());
        info_.resize(batch.size());
        std::vector<std::uint64_t> cls(batch.size());
        for (std::size_t i = 0; i < batch.size(); ++i)
        { info_[i] = gyorder::KeyScanner::Of(batch[i]); cls[i] = gyorder::ArrangementClass(batch[i]); }
        has_spell_ = spell != nullptr;
        if (has_spell_) { spell_info_ = gyorder::KeyScanner::Of(*spell); }
        // Classes in ascending value (next_permutation's lexicographic order); members in code order (gyorder::
        // Arrangements' to_perm: a class's k-th placement takes its k-th card).
        std::vector<std::uint64_t> vals = cls;
        std::sort(vals.begin(), vals.end());
        vals.erase(std::unique(vals.begin(), vals.end()), vals.end());
        members_.assign(vals.size(), {});
        cls_of_.resize(batch.size());
        for (std::size_t i = 0; i < batch.size(); ++i)
        {
            const std::size_t j = static_cast<std::size_t>(std::lower_bound(vals.begin(), vals.end(), cls[i]) - vals.begin());
            members_[j].push_back(static_cast<int>(i));
            cls_of_[i] = static_cast<int>(j);
        }
        used_.assign(vals.size(), 0);
        base_ = gyorder::KeyScanner{};
        for (const Card& c : old_gy) { base_.Feed(c); }
        // Seeds: the canonical arrangement when it is a class-canonical permutation (same-class cards in code order
        // -- gyorder::Arrangements lists only those; anything else was never found there and is not emitted), then
        // the code order.
        std::vector<int> code(batch.size());
        for (std::size_t i = 0; i < batch.size(); ++i) { code[i] = static_cast<int>(i); }
        if (canon != code && IsClassCanonical(canon)) { Seed(canon); }
        Seed(code);
        sc_.assign(batch.size() + 1, gyorder::KeyScanner{});
        sc_[0] = base_;
        frames_.push_back(0);
    }
    // Is option `i` there (generating up to it)?
    bool Has(std::size_t i)
    {
        while (out_.size() <= i && !done_) { Advance(); }
        return out_.size() > i;
    }
    const std::vector<int>& Perm(std::size_t i) const { return out_[i]; }
    // Every option (drains the stream).
    const std::vector<std::vector<int>>& All()
    {
        while (!done_) { Advance(); }
        return out_;
    }

private:
    bool IsClassCanonical(const std::vector<int>& p) const
    {
        if (p.size() != static_cast<std::size_t>(m_)) { return false; }
        std::vector<int> seen(members_.size(), 0);
        std::vector<char> hit(static_cast<std::size_t>(m_), 0);
        for (int i : p)
        {
            if (i < 0 || i >= m_ || hit[static_cast<std::size_t>(i)]) { return false; }
            hit[static_cast<std::size_t>(i)] = 1;
            const int j = cls_of_[static_cast<std::size_t>(i)];
            if (members_[static_cast<std::size_t>(j)][static_cast<std::size_t>(seen[static_cast<std::size_t>(j)]++)] != i) { return false; }
        }
        return true;
    }
    std::vector<std::uint64_t> LeafKey(const gyorder::KeyScanner& at) const
    {
        gyorder::KeyScanner k = at;
        if (has_spell_) { k.Feed(spell_info_); }
        return k.Finish();
    }
    void Seed(const std::vector<int>& p)
    {
        gyorder::KeyScanner k = base_;
        for (int i : p) { k.Feed(info_[static_cast<std::size_t>(i)]); }
        if (keys_.insert(LeafKey(k)).second) { out_.push_back(p); }
    }
    std::vector<std::uint64_t> NodeKey(const gyorder::KeyScanner& k) const
    {
        std::vector<std::uint64_t> n;
        n.reserve(k.key.size() + k.seg.size() + used_.size() + 3);
        n.insert(n.end(), k.key.begin(), k.key.end());
        n.push_back(0xFFFFFFFFFFFFFFF1ull);
        n.insert(n.end(), k.seg.begin(), k.seg.end());
        n.push_back(k.have_reader ? 0xFFFFFFFFFFFFFFF2ull : 0xFFFFFFFFFFFFFFF3ull);
        for (int u : used_) { n.push_back(static_cast<std::uint64_t>(u)); }
        return n;
    }
    void Undo()
    {
        if (perm_.empty()) { return; }
        --used_[static_cast<std::size_t>(cls_of_[static_cast<std::size_t>(perm_.back())])];
        perm_.pop_back();
    }
    // One DFS step batch: returns after emitting one new option or finishing.
    void Advance()
    {
        const std::size_t C = members_.size();
        for (;;)
        {
            if (frames_.empty()) { done_ = true; return; }
            const std::size_t d = frames_.size() - 1;   // cards placed
            if (d == static_cast<std::size_t>(m_))
            {
                frames_.pop_back();
                const bool fresh = keys_.insert(LeafKey(sc_[d])).second;
                if (fresh) { out_.push_back(perm_); }
                Undo();
                if (fresh) { return; }
                continue;
            }
            std::size_t& j = frames_.back();
            while (j < C && used_[j] >= static_cast<int>(members_[j].size())) { ++j; }
            if (j == C) { frames_.pop_back(); Undo(); continue; }
            const std::size_t cj = j++;
            const int idx = members_[cj][static_cast<std::size_t>(used_[cj])];
            ++used_[cj];
            perm_.push_back(idx);
            sc_[d + 1] = sc_[d];
            sc_[d + 1].Feed(info_[static_cast<std::size_t>(idx)]);
            if (d + 1 < static_cast<std::size_t>(m_) && !visited_.insert(NodeKey(sc_[d + 1])).second) { Undo(); continue; }
            frames_.push_back(0);
        }
    }

    int m_ = 0;
    bool done_ = false;
    bool has_spell_ = false;
    gyorder::KeyScanner::Info spell_info_{};
    std::vector<gyorder::KeyScanner::Info> info_;
    std::vector<std::vector<int>> members_;
    std::vector<int> cls_of_, used_, perm_;
    std::vector<std::size_t> frames_;
    gyorder::KeyScanner base_;
    std::vector<gyorder::KeyScanner> sc_;
    std::set<std::vector<std::uint64_t>> keys_, visited_;
    std::vector<std::vector<int>> out_;
};

// GRAVEYARD ORDER BY RULE (DecisionProvider::GraveyardOrderByRule; Recursion, the USER's Q24 ruling): the batch takes
// the provider's arrangement when it closes (ArrangeGraveyardEvent), whatever order it arrived in, so ONE option.
inline ArrangementStream ObservableArrangementStream(const GameState& s, int me, const std::vector<Card>& batch,
                                                     const Card* spell)
{
    const std::vector<Card>& gy = s.players[static_cast<std::size_t>(me)].graveyard;
    if (!s.deck_reads_gy_order || batch.size() < 2) { return ArrangementStream::Single(batch.size()); }
    if (ResolveProvider(s).GraveyardOrderByRule(s)) { return ArrangementStream::Single(batch.size()); }
    std::vector<Card> g2 = gy;
    for (const Card& c : batch) { g2.push_back(c); }
    if (!gyorder::BatchOrderObservable(g2, gy.size())) { return ArrangementStream::Single(batch.size()); }
    const std::vector<int> canon = ResolveProvider(s).GraveyardArrangement(s, g2, gy.size());
    return ArrangementStream(batch, gy, spell, canon);
}

inline std::vector<std::vector<int>> ObservableArrangements(const GameState& s, int me, const std::vector<Card>& batch,
                                                            const Card* spell)
{
    ArrangementStream st = ObservableArrangementStream(s, me, batch, spell);
    return st.All();
}

// The I3 reference implementation (every class permutation, then the key fold), kept for the unit test that proves
// the stream emits the same list in the same order.
inline std::vector<std::vector<int>> ObservableArrangementsReference(const GameState& s, int me,
                                                                     const std::vector<Card>& batch, const Card* spell)
{
    std::vector<std::vector<int>> out;
    std::vector<int> code(batch.size());
    for (std::size_t i = 0; i < batch.size(); ++i) { code[i] = static_cast<int>(i); }
    const std::vector<Card>& gy = s.players[static_cast<std::size_t>(me)].graveyard;
    if (!s.deck_reads_gy_order || batch.size() < 2) { out.push_back(code); return out; }
    std::vector<Card> g2 = gy;
    for (const Card& c : batch) { g2.push_back(c); }
    if (!gyorder::BatchOrderObservable(g2, gy.size())) { out.push_back(code); return out; }
    std::vector<std::vector<int>> perms = gyorder::Arrangements(batch);
    const std::vector<int> canon = ResolveProvider(s).GraveyardArrangement(s, g2, gy.size());
    auto it = std::find(perms.begin(), perms.end(), canon);
    if (it != perms.end() && it != perms.begin()) { std::rotate(perms.begin(), it, it + 1); }
    gyorder::KeyScanner base;
    for (const Card& c : gy) { base.Feed(c); }
    std::vector<gyorder::KeyScanner::Info> info(batch.size());
    for (std::size_t i = 0; i < batch.size(); ++i) { info[i] = gyorder::KeyScanner::Of(batch[i]); }
    const gyorder::KeyScanner::Info spell_info = spell != nullptr ? gyorder::KeyScanner::Of(*spell)
                                                                  : gyorder::KeyScanner::Info{};
    std::set<std::vector<std::uint64_t>> keys;
    for (std::vector<int>& perm : perms)
    {
        gyorder::KeyScanner k = base;
        for (int i : perm) { k.Feed(info[static_cast<std::size_t>(i)]); }
        if (spell != nullptr) { k.Feed(spell_info); }
        if (!keys.insert(k.Finish()).second) { continue; }
        out.push_back(std::move(perm));
    }
    return out;
}

// Every ordered name package of exactly `n` cards (see the header note). `cap` 0 = no cap.
// spell_on_top = false: the cast card does not land on the discards (an ETB rummage creature: it is on the battlefield).
inline std::vector<std::string> Packages(const GameState& s, int me, int cast_number, int n, std::size_t cap = 0,
                                         bool spell_on_top = true)
{
    std::vector<std::string> out;
    if (n < 0) { return out; }
    if (n == 0) { out.push_back(Encode({})); return out; }
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    struct Cls { std::string name; std::vector<int> members; int rank; };
    std::vector<Cls> classes;
    for (int i = 0; i < static_cast<int>(pl.hand.size()); ++i)
    {
        const Card& c = pl.hand[static_cast<std::size_t>(i)];
        if (!PutBackEligible(c) || c.m_number == cast_number) { continue; }
        auto it = std::find_if(classes.begin(), classes.end(), [&](const Cls& x) { return x.name == c.m_name.str(); });
        if (it == classes.end()) { classes.push_back(Cls{ c.m_name.str(), { i }, 1 << 20 }); }
        else                     { it->members.push_back(i); }
    }
    int elig = 0;
    for (const Cls& c : classes) { elig += static_cast<int>(c.members.size()); }
    if (elig < n) { return out; }
    const std::vector<int> ranking = ResolveProvider(s).PutBackRanking(s, me);
    for (std::size_t r = 0; r < ranking.size(); ++r)
    {
        for (Cls& cl : classes)
        {
            if (std::find(cl.members.begin(), cl.members.end(), ranking[r]) != cl.members.end())
            { cl.rank = std::min(cl.rank, static_cast<int>(r)); }
        }
    }
    std::stable_sort(classes.begin(), classes.end(), [](const Cls& a, const Cls& b) { return a.rank < b.rank; });
    struct Sel { std::vector<int> cls; int score; };
    std::vector<Sel> sels;
    std::vector<int> cur;
    const auto rec = [&](const auto& self, std::size_t from, int used_here) -> void
    {
        if (static_cast<int>(cur.size()) == n)
        {
            int score = 0;
            for (int ci : cur) { score += ci; }
            sels.push_back(Sel{ cur, score });
            return;
        }
        for (std::size_t ci = from; ci < classes.size(); ++ci)
        {
            const int used = ci == from ? used_here : 0;
            if (used >= static_cast<int>(classes[ci].members.size())) { continue; }
            cur.push_back(static_cast<int>(ci));
            self(self, ci, used + 1);
            cur.pop_back();
        }
    };
    rec(rec, 0, 0);
    std::stable_sort(sels.begin(), sels.end(), [](const Sel& a, const Sel& b)
    {
        if (a.score != b.score) { return a.score < b.score; }
        return a.cls < b.cls;
    });
    const Card* spell = nullptr;   // the cast card lands on top of its discards (a flashback cast passes 0: exiled)
    for (const Card& hc : pl.hand) { if (spell_on_top && cast_number > 0 && hc.m_number == cast_number) { spell = &hc; break; } }
    for (const Sel& sel : sels)
    {
        // The multiset in provider order (most expendable first = the bottom of the code order).
        std::vector<Card> batch;
        std::vector<std::size_t> used(classes.size(), 0);
        for (int ci : sel.cls)
        {
            const Cls& cl = classes[static_cast<std::size_t>(ci)];
            batch.push_back(pl.hand[static_cast<std::size_t>(cl.members[used[static_cast<std::size_t>(ci)]++])]);
        }
        for (const std::vector<int>& perm : ObservableArrangements(s, me, batch, spell))
        {
            std::vector<std::string> names;
            for (int k : perm) { names.push_back(batch[static_cast<std::size_t>(k)].m_name.str()); }
            out.push_back(Encode(names));
            if (cap != 0 && out.size() >= cap) { return out; }
        }
    }
    return out;
}

// PAY the discard (both worlds' cast paths, after the mana, before cast triggers). `pkg` = the pinned package
// (Action::pitch_name; empty = unpinned). Returns false -- and discards NOTHING -- when the pinned cards are not all in
// hand (the cast sites check PackageAvailable before paying, so this is a backstop). The discards are ONE simultaneous
// event (a GyShuffleBatch: the human orders it on the gy_order panel; autonomous play keeps the pinned order).
inline bool PayCastDiscard(GameState& s, int me, int n, const InternedName& pkg, int cast_number,
                           const std::string& source)
{
    if (n <= 0) { return true; }
    Player& pl = s.players[static_cast<std::size_t>(me)];
    std::vector<int> order;   // hand indices, bottom first
    if (IsPackage(pkg))
    {
        const std::vector<std::string> names = Decode(pkg.str());
        if (static_cast<int>(names.size()) != n) { return false; }
        for (const std::string& nm : names)
        {
            const int h = FindDiscardHandIndex(pl, nm, cast_number, order);
            if (h < 0) { return false; }
            order.push_back(h);
        }
    }
    else
    {
        // Unpinned: candidate 0 (the playout policy beyond the horizon); the human picks card by card. A provider
        // bucket rule (DecisionProvider::DiscardBucketPick; never in human play) names the one package directly.
        std::vector<int> bucket;
        std::vector<int> excl;
        for (int h = 0; h < static_cast<int>(pl.hand.size()); ++h) { if (cast_number > 0 && pl.hand[static_cast<std::size_t>(h)].m_number == cast_number) { excl.push_back(h); } }
        if (g_play_discard_chooser == nullptr && ResolveProvider(s).DiscardBucketPick(s, me, n, excl, {}, bucket)
            && static_cast<int>(bucket.size()) == n)
        {
            order = bucket;
        }
        else
        {
            const std::vector<std::string> c0 = Packages(s, me, cast_number, n, 1);
            if (c0.empty()) { return false; }
            for (const std::string& nm : Decode(c0.front()))
            {
                const int h = FindDiscardHandIndex(pl, nm, cast_number, order);
                if (h < 0) { return false; }
                order.push_back(h);
            }
        }
        if (g_play_discard_chooser != nullptr)
        {
            std::vector<int> chosen;
            for (int slot = 0; slot < n; ++slot)
            {
                std::vector<int> legal;
                for (int i = 0; i < static_cast<int>(pl.hand.size()); ++i)
                {
                    const Card& c = pl.hand[static_cast<std::size_t>(i)];
                    if (!PutBackEligible(c) || c.m_number == cast_number) { continue; }
                    if (std::find(chosen.begin(), chosen.end(), i) == chosen.end()) { legal.push_back(i); }
                }
                if (legal.empty()) { break; }
                int def = legal.front();
                NonCleanupDiscardAiSet().clear();
                for (int c : order)
                {
                    if (std::find(chosen.begin(), chosen.end(), c) != chosen.end()) { continue; }
                    NonCleanupDiscardAiSet().push_back(c);
                    if (def == legal.front() && std::find(legal.begin(), legal.end(), c) != legal.end()) { def = c; }
                }
                NonCleanupDiscardContext() = source;
                NonCleanupDiscardIsEffect() = false;   // a COST
                NonCleanupDiscardRemaining() = n - slot;
                const int r = (*g_play_discard_chooser)(s, me, legal, def);
                NonCleanupDiscardContext().clear();
                NonCleanupDiscardIsEffect() = false;
                NonCleanupDiscardRemaining() = 1;
                NonCleanupDiscardAiSet().clear();
                chosen.push_back(std::find(legal.begin(), legal.end(), r) != legal.end() ? r : def);
            }
            if (static_cast<int>(chosen.size()) == n) { order = chosen; }
        }
    }
    // Discard bottom first. Removing a hand card shifts the later indices: discard by card NUMBER.
    std::vector<int> numbers;
    for (int h : order) { numbers.push_back(pl.hand[static_cast<std::size_t>(h)].m_number); }
    if (g_play_event_sink && !g_tap_speculating)
    {
        std::string names;
        for (int h : order) { names += (names.empty() ? "" : ", ") + pl.hand[static_cast<std::size_t>(h)].m_name.str(); }
        EmitPlayEvent(s.turn_number, "cost", source + ": discarded " + names + " as an additional cost");
    }
    GyShuffleBatch gyb(s);
    std::vector<MadnessPending> pending;
    for (int num : numbers)
    {
        for (int h = 0; h < static_cast<int>(pl.hand.size()); ++h)
        {
            if (pl.hand[static_cast<std::size_t>(h)].m_number != num) { continue; }
            DiscardCardFromHand(s, me, h, &pending, source);
            break;
        }
    }
    ResolvePendingMadness(s, pending, MadnessWindowNow(s), MadnessPin{}, source);
    return true;
}

// ---- FIRESTORM's EXACT-X TARGET SET ("X damage to each of X targets"; x_damage_exact_x_targets via cast_discard_x) --
// Ids: 0 the opponent, -4 the 2HG second head, -1 you, > 0 a permanent's (or a pending own creature card's) number.
// Encoded "@xt/<id>/<id>..." on Action::tutor_target (folded into every signature). An empty set is "@xt/".
inline std::string EncodeTargets(const std::vector<int>& t)
{
    std::string s = "@xt/";
    for (std::size_t i = 0; i < t.size(); ++i) { if (i) { s.push_back('/'); } s += std::to_string(t[i]); }
    return s;
}
inline bool DecodeTargets(const std::string& s, std::vector<int>& out)
{
    const auto at = s.find("@xt/");
    if (at == std::string::npos) { return false; }
    out.clear();
    std::size_t p = at + 4;
    while (p < s.size() && s[p] != '|')
    {
        std::size_t e = p;
        while (e < s.size() && s[e] != '/' && s[e] != '|') { ++e; }
        if (e > p) { out.push_back(std::stoi(s.substr(p, e - p))); }
        p = (e < s.size() && s[e] == '/') ? e + 1 : e;
    }
    return true;
}
inline bool IsFirestorm(const CardDefinition& d) { return d.params.cast_discard_x; }

// The distinct-target identity classes (sound: two creatures with the same controller, name, power, toughness, marked
// damage and token-ness are interchangeable targets). own: the class is ours (pending own creature cards in hand too).
// `legend` (Recursion I22, sweep flag J, seed 71011): the LEGEND-RULE group of an own legendary class (-1 otherwise).
// Firestorm is cast after the same plan's pending casts have resolved, and the legend rule (CR 704.5j) has by then left
// at most ONE permanent of each legendary name we control, so a set naming a battlefield Squee AND the hand Squee the
// plan casts (or two pending Squees) cannot have x legal targets: FirestormTargetsLegal refused it at apply and the
// "X=4" plan silently became the plan without the Firestorm. A set takes at most one target per group -- an IMPOSSIBLE
// set removed, so an identity fold (never a narrowing); inert for every deck without an own legendary creature.
struct TargetClass { std::vector<int> ids; int kind; int legend = -1; };   // kind 0 face, 1 head2, 2 self, 3 opp creature, 4 own creature
// `castable` (pending only; nullptr = every hand creature): the names of the hand creatures a same-plan cast can land,
// i.e. the names of the node's collected CastFromHand actions. A hand creature with no collected cast never reaches
// the battlefield in any plan built from that collection, so a set naming it fails FirestormTargetsLegal at apply
// (the cast is skipped) -- a DEAD variant. Recursion I5b, seed 9103 gi 2: the cast prune keeps Squee / Master /
// Krovikan uncast, and their pending classes x death orders fanned 511,164 plans at one T7 node (the 4 GB abort).
inline std::vector<TargetClass> FirestormTargetClasses(const GameState& s, int me, const CardDefinition& d, bool pending,
                                                       const std::vector<InternedName>* castable = nullptr)
{
    std::vector<TargetClass> out;
    out.push_back({ { 0 }, 0 });
    if (gamesetup::OpponentHeads() >= 2) { out.push_back({ { kXBurnHead2 }, 1 }); }
    out.push_back({ { -1 }, 2 });
    struct Key { int ctl; std::string nm; int pw; int tg; int dmg; bool tok; bool pend; };
    std::vector<std::pair<Key, std::size_t>> keys;
    std::vector<std::string> legends;   // the legend-rule groups (own legendary names)
    auto legend_of = [&](const std::string& nm, bool legendary) -> int
    {
        if (!legendary) { return -1; }
        for (std::size_t g = 0; g < legends.size(); ++g) { if (legends[g] == nm) { return static_cast<int>(g); } }
        legends.push_back(nm);
        return static_cast<int>(legends.size()) - 1;
    };
    auto add = [&](const Key& k, int id, int kind, bool legendary)
    {
        for (auto& e : keys)
        {
            const Key& o = e.first;
            if (o.ctl == k.ctl && o.nm == k.nm && o.pw == k.pw && o.tg == k.tg && o.dmg == k.dmg && o.tok == k.tok
                && o.pend == k.pend)
            { out[e.second].ids.push_back(id); return; }
        }
        out.push_back({ { id }, kind, k.ctl == me ? legend_of(k.nm, legendary) : -1 });
        keys.emplace_back(k, out.size() - 1);
    };
    for (const Permanent& p : s.battlefield)
    {
        if (!BurnPermanentTargetLegal(s, me, p) || SpellTargetBlockedByProtection(p, d)) { continue; }
        add(Key{ p.controller_index, p.card.m_name.str(), p.EffectivePower(), p.EffectiveToughness(), p.damage,
                 p.card.IsTokenCard(), false },
            p.card.m_number, p.controller_index == me ? 4 : 3, p.card.HasSupertype(Supertype::Legendary));
    }
    if (pending)
    {
        for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
        {
            const CardDefinition* hd = CardDatabase::Instance().LookupCached(c);
            if (hd == nullptr || c.m_is_staged || (!hd->card.IsCreature() && !hd->card.HasType(CardType::Planeswalker)))
            { continue; }
            if (hd->params.protection_from_colored_spells && d.card.ColorCount() > 0) { continue; }
            if (castable != nullptr && std::find(castable->begin(), castable->end(), c.m_name) == castable->end()) { continue; }
            add(Key{ me, c.m_name.str(), 0, 0, 0, false, true }, c.m_number, 4, hd->card.HasSupertype(Supertype::Legendary));
        }
    }
    return out;
}
// GOLDFISH SCOPE (Recursion I7): every opponent creature / planeswalker is a PASSIVE goldfish spawn (the token bodies
// GameState::opponent_spawns puts out: numbered >= 500000, named "<P/T> Creature"; they never attack, block or carry an
// ability) -- or there are none. The Firestorm folds that treat the opponent's board as inert stand down otherwise
// (the future 1v1 mode, where Firestorm is a board wipe: USER 2026-12-25, deferred 1v1 item in the Recursion ledger).
inline bool OpponentBoardPassive(const GameState& s, int me)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == me) { continue; }
        if (!p.card.IsCreature() && !p.is_animated && !p.card.HasType(CardType::Planeswalker)) { continue; }
        if (p.card.m_number < 500000 || !p.card.m_name.str().ends_with(" Creature")) { return false; }
    }
    return true;
}
// How many distinct targets exist (the X ceiling's target half).
inline int FirestormTargetCount(const std::vector<TargetClass>& cls, int my_life, int x_hint)
{
    int n = 0;
    std::vector<int> seen;   // legend-rule groups already counted (one target per group)
    for (const TargetClass& c : cls)
    {
        if (c.kind == 2 && x_hint >= my_life) { continue; }
        if (c.legend >= 0)
        {
            if (std::find(seen.begin(), seen.end(), c.legend) != seen.end()) { continue; }
            seen.push_back(c.legend);
            ++n;
            continue;
        }
        n += static_cast<int>(c.ids.size());
    }
    return n;
}
// Every target set of exactly x distinct targets, after two SOUND folds: identity classes (above), and FACE-SWAP
// dominance -- a set without the opponent's face that holds you, the second head or an opponent creature is dominated
// by swapping that target for the face (X more damage to the opponent, and either X life saved or a creature left
// alive; the second head shares the team life, so it is the face itself). Sets of OUR creatures only stay (killing a
// recursive creature is a real line). You are a target only while x < your life (a self-lethal line is at best a
// draw, CR 104.4a).
// `opp_free` (DecisionProvider::OpponentCreatureTargetsInert, Recursion I7): the deck vouches an opponent creature is a
// free target slot, so (a) every opponent creature is ONE class and (b) a set holding YOU while an opponent creature is
// left untargeted is dominated by swapping the two (the same X and discards, X life kept) and is not emitted. SOUND:
// the dominating set is always emitted beside it.
inline std::vector<std::vector<int>> FirestormTargetSets(const GameState& s, int me, const CardDefinition& d, int x,
                                                         bool pending, const std::vector<InternedName>* castable = nullptr,
                                                         bool opp_free = false)
{
    std::vector<std::vector<int>> out;
    if (x <= 0) { out.push_back({}); return out; }
    std::vector<TargetClass> cls = FirestormTargetClasses(s, me, d, pending, castable);
    std::size_t self_c = cls.size(), opp_c = cls.size();
    if (opp_free)
    {
        std::vector<TargetClass> merged;
        for (TargetClass& c : cls)
        {
            if (c.kind != 3) { merged.push_back(std::move(c)); continue; }
            if (opp_c == cls.size()) { opp_c = merged.size(); merged.push_back(std::move(c)); continue; }
            for (int id : c.ids) { merged[opp_c].ids.push_back(id); }
        }
        cls.swap(merged);
        for (std::size_t c = 0; c < cls.size(); ++c) { if (cls[c].kind == 2) { self_c = c; } }
        if (opp_c > cls.size()) { opp_c = cls.size(); }
    }
    const int life = s.players[static_cast<std::size_t>(me)].life;
    std::vector<int> cur;
    std::vector<std::size_t> use(cls.size(), 0);
    int ngroups = 0;
    for (const TargetClass& c : cls) { ngroups = std::max(ngroups, c.legend + 1); }
    std::vector<int> lused(static_cast<std::size_t>(ngroups), 0);   // one target per legend-rule group
    const auto rec = [&](const auto& self, std::size_t from, int left, bool own_only) -> void
    {
        if (left == 0)
        {
            if (self_c < cls.size() && opp_c < cls.size() && use[self_c] > 0 && use[opp_c] < cls[opp_c].ids.size())
            { return; }   // opp_free: dominated by the swap (you -> an untargeted opponent creature)
            std::vector<int> ids;
            for (std::size_t c = 0; c < cls.size(); ++c)
            { for (std::size_t u = 0; u < use[c]; ++u) { ids.push_back(cls[c].ids[u]); } }
            out.push_back(std::move(ids));
            return;
        }
        for (std::size_t c = from; c < cls.size(); ++c)
        {
            if (use[c] >= cls[c].ids.size()) { continue; }
            if (own_only && cls[c].kind != 4) { continue; }
            if (cls[c].kind == 0) { continue; }                       // the face is placed by the caller
            if (cls[c].kind == 2 && x >= life) { continue; }
            const int lg = cls[c].legend;
            if (lg >= 0 && lused[static_cast<std::size_t>(lg)] > 0) { continue; }
            if (lg >= 0) { ++lused[static_cast<std::size_t>(lg)]; }
            ++use[c];
            self(self, c, left - 1, own_only);
            --use[c];
            if (lg >= 0) { --lused[static_cast<std::size_t>(lg)]; }
        }
    };
    use[0] = 1;                                                       // face + (x-1) others
    rec(rec, 1, x - 1, false);
    use[0] = 0;
    rec(rec, 1, x, true);                                             // our creatures only
    return out;
}
// THE ORDER OF SIMULTANEOUS DEATHS (Recursion I4, 2026-12-25). X damage that kills two or more of OUR creatures
// kills them in one state-based-action event after Firestorm is in the graveyard (DeferSpellDeaths), and their owner
// orders them: the pin's own-creature ids, read in list order, ARE that order (bottom first). Each target set is
// followed by its other observable death orders (ArrangementStream over the dying cards with Firestorm, then the old
// graveyard, below them -- the same exact key fold as a discard batch); a set that kills fewer than two, or whose
// deaths' order cannot matter, keeps its one order. Lethal is predicted on the enumeration board (marked damage,
// LethalToughness, indestructible) and, for a creature cast earlier in the plan (`pending`), its printed toughness;
// a misprediction only leaves an order variant that lands on its base's state.
inline std::vector<std::vector<int>> FirestormWithDeathOrders(const GameState& s, int me, const CardDefinition& d, int x,
                                                              const std::vector<std::vector<int>>& sets)
{
    std::vector<std::vector<int>> out;
    if (!s.deck_reads_gy_order || x <= 0) { return sets; }
    if (ResolveProvider(s).GraveyardOrderByRule(s)) { return sets; }   // the deaths take the rule's order (one option)
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    for (const std::vector<int>& ts : sets)
    {
        out.push_back(ts);
        std::vector<std::size_t> pos;
        std::vector<Card> dying;
        for (std::size_t i = 0; i < ts.size(); ++i)
        {
            const int id = ts[i];
            if (id <= 0 || id == kXBurnHead2) { continue; }
            bool found = false;
            for (const Permanent& p : s.battlefield)
            {
                if (p.card.m_number != id) { continue; }
                found = true;
                if (p.owner_index == me && (p.card.IsCreature() || p.is_animated)
                    && p.damage + x >= LethalToughness(p, s) && !p.HasKeyword(Keyword::Indestructible))
                { pos.push_back(i); dying.push_back(p.card); }
                break;
            }
            if (found) { continue; }
            for (const Card& c : pl.hand)   // a creature cast earlier in the plan (the pending target class)
            {
                if (c.m_number != id) { continue; }
                const CardDefinition* hd = CardDatabase::Instance().LookupCached(c);
                if (hd != nullptr && hd->card.IsCreature() && x >= hd->card.m_toughness.value_or(0)
                    && !hd->card.HasKeyword(Keyword::Indestructible))
                { pos.push_back(i); dying.push_back(c); }
                break;
            }
        }
        if (dying.size() < 2) { continue; }
        std::vector<Card> below = pl.graveyard;
        below.push_back(d.card);
        std::vector<Card> g2 = below;
        for (const Card& c : dying) { g2.push_back(c); }
        if (!gyorder::BatchOrderObservable(g2, below.size())) { continue; }
        std::vector<int> code(dying.size());
        for (std::size_t i = 0; i < code.size(); ++i) { code[i] = static_cast<int>(i); }
        ArrangementStream st(dying, below, nullptr, code);
        for (std::size_t k = 1; st.Has(k); ++k)
        {
            std::vector<int> v = ts;
            const std::vector<int>& perm = st.Perm(k);
            for (std::size_t j = 0; j < pos.size(); ++j) { v[pos[j]] = dying[static_cast<std::size_t>(perm[j])].m_number; }
            out.push_back(std::move(v));
        }
    }
    return out;
}
// Cast-time legality (CR 601.2c): exactly x distinct targets, each legal now.
inline bool FirestormTargetsLegal(const GameState& s, int me, const CardDefinition& d, const std::vector<int>& t, int x)
{
    if (static_cast<int>(t.size()) != x) { return false; }
    for (std::size_t i = 0; i < t.size(); ++i)
    {
        for (std::size_t j = i + 1; j < t.size(); ++j) { if (t[i] == t[j]) { return false; } }
        const int id = t[i];
        if (id == 0 || id == -1) { continue; }
        if (id == kXBurnHead2) { if (gamesetup::OpponentHeads() < 2) { return false; } continue; }
        bool ok = false;
        for (const Permanent& p : s.battlefield)
        {
            if (p.card.m_number != id) { continue; }
            ok = BurnPermanentTargetLegal(s, me, p) && !SpellTargetBlockedByProtection(p, d);
            break;
        }
        if (!ok) { return false; }
    }
    return true;
}
// Resolution (both worlds): x damage to each target still legal (CR 608.2b). Players first in the list order.
inline void ResolveFirestormTargets(GameState& s, int me, const CardDefinition& d, const std::vector<int>& t, int dmg)
{
    if (dmg <= 0) { return; }
    // Our creatures it kills die AFTER the resolution, together, in the pin's order (DeferSpellDeaths, Recursion I4).
    std::vector<int> death_order;
    for (int id : t) { if (id > 0 && id != kXBurnHead2) { death_order.push_back(id); } }
    DeferSpellDeaths defer(std::move(death_order));
    for (int id : t)
    {
        if (id == 0 || id == kXBurnHead2) { DealPermanentAbilityDamage(s, me, d, dmg, 0, false); continue; }
        if (id == -1) { DealPermanentAbilityDamage(s, me, d, dmg, kAbilitySelfTarget, false); continue; }
        for (const Permanent& q : s.battlefield)
        {
            if (q.card.m_number != id) { continue; }
            if (BurnPermanentTargetLegal(s, me, q) && !SpellTargetBlockedByProtection(q, d))
            { DealPermanentAbilityDamage(s, me, d, dmg, id, false); }
            break;
        }
    }
}
// Human play: pick exactly x targets through the target chooser (min = max = x), default = the face + you.
inline std::vector<int> HumanFirestormTargets(const GameState& s, int me, const CardDefinition& d, int x)
{
    std::vector<int> out;
    if (x <= 0) { return out; }
    std::vector<std::vector<int>> sets = FirestormTargetSets(s, me, d, x, false);
    if (!sets.empty()) { out = sets.front(); }
    if (g_play_target_chooser == nullptr) { return out; }
    std::vector<ChosenTarget> heur;
    for (int id : out)
    {
        if (id == 0) { heur.push_back(ChosenTarget{ 0, 1 - me, 0 }); continue; }
        if (id == -1) { heur.push_back(ChosenTarget{ 0, me, 0 }); continue; }
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == id) { heur.push_back(ChosenTarget{ 1, i, 0 }); } }
    }
    const std::vector<ChosenTarget> got = (*g_play_target_chooser)(s, d, me, x, x, heur);
    std::vector<int> picked;
    for (const ChosenTarget& c : got)
    {
        if (c.kind == 0) { picked.push_back(c.index == me ? -1 : 0); continue; }
        if (c.index >= 0 && c.index < static_cast<int>(s.battlefield.size()))
        { picked.push_back(s.battlefield[static_cast<std::size_t>(c.index)].card.m_number); }
    }
    if (FirestormTargetsLegal(s, me, d, picked, x)) { return picked; }
    return out;
}

// ---- WHOLE-HAND DISCARD ORDER (Fateful Showdown, Collective Defiance's wheel; Recursion I3) ----------------------
// The pin rides the cast's tutor_target (Showdown: the prefix before its fixed-burn pin "|@burn/..."): an Encode'd name
// order, bottom first. Empty / not a package = unpinned (the code order: highest hand index first).
inline std::string WholeHandOrderPin(const std::string& tutor_target)
{
    std::string pk = tutor_target.substr(0, tutor_target.find("|@burn/"));
    return IsPackage(pk) ? pk : std::string();
}
// The candidate orders of a whole-hand discard of `batch` (the predicted hand at resolution, in the unpinned code order)
// with `spell` landing on top (CR 608.2n): ObservableArrangements, encoded. One entry = the order cannot matter.
inline std::vector<std::string> WholeHandOrders(const GameState& s, int me, const std::vector<Card>& batch, const Card* spell)
{
    std::vector<std::string> out;
    for (const std::vector<int>& perm : ObservableArrangements(s, me, batch, spell))
    {
        std::vector<std::string> names;
        for (int k : perm) { names.push_back(batch[static_cast<std::size_t>(k)].m_name.str()); }
        out.push_back(Encode(names));
    }
    return out;
}

// ---- FATEFUL SHOWDOWN: "Discard all the cards in your hand, then draw that many cards." --------------------------
// Every non-staged hand card, ONE simultaneous event (GyShuffleBatch; the human orders it on the gy_order panel), then
// exactly that many CR-121 draws (a short library loses on the draw, as every draw does). `order_pin` (a cast's
// tutor_target, WholeHandOrderPin): the SEARCHED graveyard order -- hand cards the pin does not name (drift) go first
// in the code order, then the named cards in the pinned order; the pin is final (no provider arrangement over it).
inline int ResolveDiscardHandDrawThatMany(GameState& s, int me, const std::string& source, const std::string& order_pin = {})
{
    Player& pl = s.players[static_cast<std::size_t>(me)];
    int shed = 0;
    const std::string pk = WholeHandOrderPin(order_pin);
    const int saved_arrange = g_gy_arrange_by_provider;
    if (!pk.empty()) { g_gy_arrange_by_provider = 0; }
    {
        GyShuffleBatch gyb(s);
        std::vector<MadnessPending> pending;
        if (pk.empty())
        {
            for (int i = static_cast<int>(pl.hand.size()) - 1; i >= 0; --i)
            {
                if (!PutBackEligible(pl.hand[static_cast<std::size_t>(i)])) { continue; }
                DiscardCardFromHand(s, me, i, &pending, source);
                ++shed;
            }
        }
        else
        {
            std::vector<char> named(pl.hand.size(), 0);
            std::vector<int> pinned_nums;
            for (const std::string& nm : Decode(pk))
            {
                for (int i = static_cast<int>(pl.hand.size()) - 1; i >= 0; --i)
                {
                    const Card& c = pl.hand[static_cast<std::size_t>(i)];
                    if (named[static_cast<std::size_t>(i)] || !PutBackEligible(c) || c.m_name.str() != nm) { continue; }
                    named[static_cast<std::size_t>(i)] = 1;
                    pinned_nums.push_back(c.m_number);
                    break;
                }
            }
            std::vector<int> nums;
            for (int i = static_cast<int>(pl.hand.size()) - 1; i >= 0; --i)
            {
                const Card& c = pl.hand[static_cast<std::size_t>(i)];
                if (PutBackEligible(c) && !named[static_cast<std::size_t>(i)]) { nums.push_back(c.m_number); }
            }
            nums.insert(nums.end(), pinned_nums.begin(), pinned_nums.end());
            for (int num : nums)
            {
                for (int i = 0; i < static_cast<int>(pl.hand.size()); ++i)
                {
                    if (pl.hand[static_cast<std::size_t>(i)].m_number != num) { continue; }
                    DiscardCardFromHand(s, me, i, &pending, source);
                    ++shed;
                    break;
                }
            }
        }
        ResolvePendingMadness(s, pending, MadnessWindowNow(s), MadnessPin{}, source);
    }
    g_gy_arrange_by_provider = saved_arrange;
    if (g_play_event_sink && !g_tap_speculating)
    {
        EmitPlayEvent(s.turn_number, "discard", source + ": discarded " + std::to_string(shed)
                      + (shed == 1 ? " card" : " cards") + ", drawing that many");
    }
    if (shed > 0)
    {
        const DrawBatchResult draws = DrawIntoHandDetailed(s, me, shed, HandEntryReason::Draw, nullptr);
        pl.cards_drawn_this_turn += draws.drawn;
        if (draws.satisfied < shed) { s.player_lost_on_draw = true; }
    }
    return shed;
}

// ---- COLLECTIVE DEFIANCE (Recursion I3): the chosen modes in PRINTED order (both worlds' resolution). `mask` = the
// cast's chosen_x (bit0 we discard our hand and draw that many -- the spell itself is on the stack, so it is not
// counted; bit1 4 damage to the creature numbered `creature`; bit2 3 damage to the opponent). A mode whose target is
// gone does nothing; the others still resolve. The spell goes to the graveyard after this (the caller's zone move), on
// top of the refresh's discards (CR 608.2n).
inline void ApplyCollectiveDefiance(GameState& s, int me, const CardDefinition& d, int mask, int creature,
                                   const std::string& order_pin = {})
{
    if ((mask & 1) != 0) { ResolveDiscardHandDrawThatMany(s, me, d.card.m_name.str(), order_pin); }
    DeferSpellDeaths defer(std::vector<int>{});   // the creature dies after the resolution, ON TOP of the spell (I4)
    if ((mask & 2) != 0 && creature > 0)
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.card.m_number != creature) { continue; }
            if ((p.card.IsCreature() || p.is_animated) && SpellCanTargetPermanent(s, me, p))
            { DealPermanentAbilityDamage(s, me, d, 4, creature, false); }
            break;
        }
    }
    if ((mask & 4) != 0) { DealPermanentAbilityDamage(s, me, d, 3, 0, false); }
}

// ---- BURIED ALIVE: "Search your library for up to N creature cards, put them into your graveyard, then shuffle." ---
// The cast's ordered NAME package (Encode; bottom first) rides Action::tutor_target. Packages: every name multiset of
// 0..N library creature cards (copies fold by name; LARGER first -- an ORDER, nothing is pruned; the empty package is
// a legal fail-to-find, 2004-10-04), times ObservableArrangements with Buried Alive itself on top (it is a separator).
inline bool EntombMatches(const Card& c)
{
    if (c.IsTokenCard()) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr ? d->card.IsCreature() : c.IsCreature();
}
inline std::vector<std::string> EntombPackages(const GameState& s, int me, const CardDefinition& d, int cast_number,
                                               std::size_t cap = 0)
{
    std::vector<std::string> out;
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    const int nmax = std::max(0, d.params.search_creatures_to_graveyard);
    // A provider-owned ONE-OPTION pick (DecisionProvider::EntombPick; Recursion I5, USER 2026-12-25 -- never in human
    // play): the searched list, the playout's candidate 0 and the human suggestion all read the same single package.
    {
        std::vector<std::string> pick;
        if (ResolveProvider(s).EntombPick(s, me, nmax, pick)) { out.push_back(Encode(pick)); return out; }
    }
    struct Cls { std::string name; std::vector<int> lib; };
    std::vector<Cls> classes;
    for (int i = 0; i < static_cast<int>(pl.library.size()); ++i)
    {
        const Card& c = pl.library[static_cast<std::size_t>(i)];
        if (!EntombMatches(c)) { continue; }
        auto it = std::find_if(classes.begin(), classes.end(), [&](const Cls& x) { return x.name == c.m_name.str(); });
        if (it == classes.end()) { classes.push_back(Cls{ c.m_name.str(), { i } }); }
        else                     { it->lib.push_back(i); }
    }
    std::stable_sort(classes.begin(), classes.end(), [](const Cls& a, const Cls& b) { return a.name < b.name; });
    const Card* spell = nullptr;
    for (const Card& hc : pl.hand) { if (cast_number > 0 && hc.m_number == cast_number) { spell = &hc; break; } }
    std::vector<int> cur;
    for (int n = nmax; n >= 0; --n)
    {
        const auto rec = [&](const auto& self, std::size_t from, int used_here) -> bool
        {
            if (static_cast<int>(cur.size()) == n)
            {
                std::vector<Card> batch;
                std::vector<std::size_t> used(classes.size(), 0);
                for (int ci : cur)
                {
                    const Cls& cl = classes[static_cast<std::size_t>(ci)];
                    batch.push_back(pl.library[static_cast<std::size_t>(cl.lib[used[static_cast<std::size_t>(ci)]++])]);
                }
                for (const std::vector<int>& perm : ObservableArrangements(s, me, batch, spell))
                {
                    std::vector<std::string> names;
                    for (int k : perm) { names.push_back(batch[static_cast<std::size_t>(k)].m_name.str()); }
                    out.push_back(Encode(names));
                    if (cap != 0 && out.size() >= cap) { return false; }
                }
                return true;
            }
            for (std::size_t ci = from; ci < classes.size(); ++ci)
            {
                const int used = ci == from ? used_here : 0;
                if (used >= static_cast<int>(classes[ci].lib.size())) { continue; }
                cur.push_back(static_cast<int>(ci));
                const bool more = self(self, ci, used + 1);
                cur.pop_back();
                if (!more) { return false; }
            }
            return true;
        };
        if (!rec(rec, 0, 0)) { break; }
    }
    return out;
}
// RESOLVE (both worlds, before the spell's own zone move so it lands on top). `pin` = the cast's package (empty =
// unpinned: candidate 0, the playout policy beyond the horizon). human_repick: the viewer re-picks the set on the
// multi-pick (the plan's package suggested); the ORDER is asked on the gy_order panel through the GyShuffleBatch.
// Pinned names no longer in the library are simply not found (a legal fail-to-find). The shuffle always happens.
inline void ResolveEntomb(GameState& s, int me, const CardDefinition& d, const std::string& pin, bool human_repick)
{
    Player& pl = s.players[static_cast<std::size_t>(me)];
    const int nmax = std::max(0, d.params.search_creatures_to_graveyard);
    std::vector<std::string> names;
    if (IsPackage(pin)) { names = Decode(pin); }
    else
    {
        const std::vector<std::string> c0 = EntombPackages(s, me, d, 0, 1);
        if (!c0.empty()) { names = Decode(c0.front()); }
    }
    if (static_cast<int>(names.size()) > nmax) { names.resize(static_cast<std::size_t>(nmax)); }
    if (human_repick && g_play_sac_tutor_chooser)
    {
        std::vector<Card> candidates;
        for (const Card& c : pl.library) { if (EntombMatches(c)) { candidates.push_back(c); } }
        std::stable_sort(candidates.begin(), candidates.end(), [](const Card& a, const Card& b)
        { return a.m_name.str() < b.m_name.str(); });
        std::vector<int> suggested;
        std::vector<bool> used(candidates.size(), false);
        for (const std::string& nm : names)
        {
            for (std::size_t i = 0; i < candidates.size(); ++i)
            { if (!used[i] && candidates[i].m_name.str() == nm) { used[i] = true; suggested.push_back(static_cast<int>(i)); break; } }
        }
        const std::vector<int> picked = (*g_play_sac_tutor_chooser)(
            s, me, d.card.m_name.str() + " (put into GRAVEYARD)", candidates, nmax, suggested);
        names.clear();
        std::fill(used.begin(), used.end(), false);
        for (int i : picked)
        {
            if (i < 0 || i >= static_cast<int>(candidates.size()) || used[static_cast<std::size_t>(i)]
                || static_cast<int>(names.size()) >= nmax) { continue; }
            used[static_cast<std::size_t>(i)] = true;
            names.push_back(candidates[static_cast<std::size_t>(i)].m_name.str());
        }
    }
    std::vector<Card> selected;
    for (const std::string& nm : names)
    {
        for (std::size_t i = 0; i < pl.library.size(); ++i)
        {
            if (pl.library[i].m_name.str() != nm || !EntombMatches(pl.library[i])) { continue; }
            selected.push_back(pl.library[i]);
            pl.library.erase(pl.library.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }
    if (g_play_event_sink && !g_tap_speculating)
    {
        std::string list;
        for (const Card& c : selected) { list += (list.empty() ? "" : ", ") + c.m_name.str(); }
        EmitPlayEvent(s.turn_number, "move", d.card.m_name.str() + ": put " + (list.empty() ? std::string("nothing") : list)
                      + " into the graveyard from the library");
    }
    {
        GyShuffleBatch gyb(s);   // ONE simultaneous event (the order is arranged / asked at the batch's end)
        for (const Card& c : selected)
        {
            pl.graveyard.push_back(c);
            FireGraveyardEntryTriggers(s, me, pl.graveyard.back());
        }
    }
    ShuffleAfterSearch(s, me);   // unconditional, a fail-to-find included
}
}   // namespace castdiscard
