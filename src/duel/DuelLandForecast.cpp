// W3-LDF: LAND COUNTERFACTUALS for the development forecast (DuelChannel.h ForecastRemovalAlt, the "LD-F" item of the
// control-decks W3 table). The hook side (which forecast a lookahead line reads) and the state edit the counterfactual
// is played from; MakeForecast (DuelRunner.cpp) builds the lazy maker. Reached only by the duel's race lookahead and
// the unit tests: goldfish and control games never call in here.
#include "DuelChannel.h"
#include "../core/EnvFlags.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

namespace duel
{
namespace
{
int FindOnBf(const GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}
bool InCards(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; });
}
}  // namespace

bool HandCfOn() { static const bool v = EnvOn("MTG_DUEL_HAND_CF", true); return v; }   // DEFAULT ON; =0 disables

const std::vector<ForecastTurn>* RemovalCounterfactual(const GameState& s, const Forecast& fc,
                                                       std::vector<int>* removed_nums)
{
    if (!fc.removal || !fc.removal->make) { return nullptr; }
    bool land_gone = false;
    for (const int n : fc.start_lands) { if (FindOnBf(s, n) < 0) { land_gone = true; break; } }
    // DUEL HIDDEN HAND H3 (FC-DISCARD; MTG_DUEL_HAND_CF, DEFAULT ON): the line's opponent hand against the hand this
    // forecast dealt (det_hand; the receiver's hand was aligned to it, AlignOpponentHandToForecast). A hidden card that
    // left for its graveyard / our exile was discarded / exiled by the line; a card in the hand the forecast did not deal
    // is a revealed real card (the executor's real-hand scope); a dealt card neither in the hand nor gone public went back
    // to the hidden pool (a re-deal). Any of them: the forecast is replayed with the hand edited (common random numbers).
    // A starting-board permanent the line bounced into the hand is a board removal (dest 1), never a hand entry.
    std::vector<ForecastRemoval> hand;
    if (fc.det_hand_on && HandCfOn() && (s.duel_send_zones & kZoneRecvHand) != 0)
    {
        const Player& opp = s.players[1];
        auto hidden = [&](int num) { return std::binary_search(fc.det_hidden.begin(), fc.det_hidden.end(), num); };
        auto dealt = [&](int num)
        {
            return std::any_of(fc.det_hand.begin(), fc.det_hand.end(),
                               [&](const Card& c) { return kProjBase + c.m_number == num; });
        };
        auto start = [&](int num) { return std::find(fc.start.begin(), fc.start.end(), num) != fc.start.end(); };
        for (const Card& c : opp.graveyard)
        { if (hidden(c.m_number)) { hand.push_back(ForecastRemoval{ c.m_number, 4, 0 }); } }
        for (const Card& c : s.exile)
        { if (hidden(c.m_number)) { hand.push_back(ForecastRemoval{ c.m_number, 5, 0 }); } }
        for (const Card& c : opp.hand)
        { if (!dealt(c.m_number) && !start(c.m_number)) { hand.push_back(ForecastRemoval{ c.m_number, 6, 0 }); } }
        for (const Card& d : fc.det_hand)
        {
            const int num = kProjBase + d.m_number;
            if (InCards(opp.hand, num) || InCards(opp.graveyard, num) || InCards(s.exile, num)) { continue; }
            hand.push_back(ForecastRemoval{ num, 7, 0 });
        }
    }
    if (!land_gone && hand.empty()) { return nullptr; }   // exactly the pre-LDF read (the caller's ForecastAlt / forecast)
    // The eligible starting permanents the line removed: its lands, and every permanent ForecastAlt covers (its `alt`
    // numbers are exactly that set: noncreature nonland, creatures when the forecast burns, never tokens). Where each
    // went is read from the line's state as Diff reads it (the projected hand = a bounce, our exile, the projected
    // library and its position; otherwise the graveyard).
    std::vector<ForecastRemoval> removed;
    auto consider = [&](int num)
    {
        if (FindOnBf(s, num) >= 0) { return; }
        for (const ForecastRemoval& r : removed) { if (r.num == num) { return; } }
        ForecastRemoval r;
        r.num = num;
        const Player& opp = s.players[1];
        if (InCards(opp.hand, num)) { r.dest = 1; }
        else if (InCards(s.exile, num)) { r.dest = 2; }
        else
        {
            for (std::size_t i = 0; i < opp.library.size(); ++i)
            {
                if (opp.library.RawAt(i).m_number != num) { continue; }
                r.dest = 3;
                r.pos = static_cast<int>(i);
                break;
            }
        }
        removed.push_back(r);
    };
    for (const int n : fc.start_lands) { consider(n); }
    for (const ForecastAlt& fa : fc.alt) { consider(fa.num); }
    removed.insert(removed.end(), hand.begin(), hand.end());
    std::sort(removed.begin(), removed.end(), [](const ForecastRemoval& a, const ForecastRemoval& b)
              { return a.num != b.num ? a.num < b.num : a.dest < b.dest; });
    std::vector<std::array<int, 3>> key;
    key.reserve(removed.size());
    for (const ForecastRemoval& r : removed) { key.push_back({ r.num, static_cast<int>(r.dest), r.pos }); }
    if (removed_nums != nullptr)
    {
        removed_nums->clear();
        for (const ForecastRemoval& r : removed) { removed_nums->push_back(r.num); }
    }
    const ForecastRemovalAlt& ra = *fc.removal;
    std::shared_ptr<ForecastRemovalAlt::Entry> entry;
    {
        std::lock_guard<std::mutex> lock(ra.mu);
        std::shared_ptr<ForecastRemovalAlt::Entry>& slot = ra.cache[key];
        if (!slot) { slot = std::make_shared<ForecastRemovalAlt::Entry>(); }
        entry = slot;
    }
    // A pure function of the forecast's frozen inputs and `removed` (MakeForecast's maker plays it on a fresh scratch
    // thread prepared as the forecast's own), so when -- and on which thread -- it is first read cannot change what it
    // returns. Built once, outside the map lock (a build plays a forecast game).
    std::call_once(entry->once, [&]
    {
        entry->turns = ra.make(removed);
        ra.made.fetch_add(1, std::memory_order_relaxed);
    });
    return &entry->turns;   // the entry lives in the cache as long as the forecast does
}

void ApplyForecastRemovals(GameState& st, const std::vector<ForecastRemoval>& removed)
{
    // Every other removal first, then the library ones top-down in increasing position, so each lands where the line's
    // library had it.
    std::vector<ForecastRemoval> order = removed;
    auto rank = [](const ForecastRemoval& r) { return r.dest == 3 ? r.pos : -1; };
    std::stable_sort(order.begin(), order.end(), [&](const ForecastRemoval& a, const ForecastRemoval& b)
                     { return rank(a) < rank(b); });
    for (const ForecastRemoval& r : order)
    {
        if (r.dest >= 4) { continue; }   // a hand entry (H3): ApplyForecastHandEdits, after the determinisation
        const int own = OwnerNumber(r.num);
        std::size_t i = 0;
        for (; i < st.battlefield.size(); ++i)
        {
            const Permanent& p = st.battlefield[i];
            if (p.controller_index == 0 && p.card.m_number == own) { break; }
        }
        if (i == st.battlefield.size()) { continue; }   // not on its board (a race of numbering: nothing to remove)
        const bool token = st.battlefield[i].is_token;
        Card gone = st.battlefield[i].card;
        st.battlefield.erase(st.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
        if (token) { continue; }   // CR 111.7 / 704.5d: a token that left the battlefield ceases to exist
        Player& me = st.players[0];
        switch (r.dest)
        {
            case 1:
                // Bounced: back in its owner's hand, and PUBLIC there (everyone saw it return), so a non-clairvoyant
                // determinisation of that hand keeps it (t_nc_known).
                gone.m_public_known = true;
                me.hand.push_back(std::move(gone));
                break;
            case 2:
                st.exile.push_back(std::move(gone));
                break;
            case 3:
            {
                const std::size_t at = std::min<std::size_t>(static_cast<std::size_t>(std::max(0, r.pos)), me.library.size());
                me.library.insert(me.library.begin() + static_cast<std::ptrdiff_t>(at), std::move(gone));
                break;
            }
            default:
                me.graveyard.push_back(std::move(gone));
                break;
        }
    }
}
void ApplyForecastHandEdits(GameState& st, const std::vector<ForecastRemoval>& removed)
{
    Player& me = st.players[0];
    // The card the entry names: by number, else (the line's card is a sample's copy) a card of the same name.
    auto find = [](std::vector<Card>& z, int own, const std::string& name) -> int
    {
        for (std::size_t i = 0; i < z.size(); ++i) { if (z[i].m_number == own) { return static_cast<int>(i); } }
        if (!name.empty())
        { for (std::size_t i = 0; i < z.size(); ++i) { if (z[i].m_name.str() == name) { return static_cast<int>(i); } } }
        return -1;
    };
    auto lib_find = [&](int own, const std::string& name) -> int
    {
        for (std::size_t i = 0; i < me.library.size(); ++i) { if (me.library.RawAt(i).m_number == own) { return static_cast<int>(i); } }
        if (!name.empty())
        {
            for (std::size_t i = 0; i < me.library.size(); ++i)
            { if (me.library.RawAt(i).m_name.str() == name) { return static_cast<int>(i); } }
        }
        return -1;
    };
    // The names are not on the entries (the key is numbers only); a number the forecast state does not hold is skipped.
    // Order: back to the library first (7), then out of the hidden zones (4, 5), then into the hand (6), so a pulled
    // card can never be the one just put back and the hand size is the line's.
    for (const int pass : { 7, 4, 6 })
    {
        for (const ForecastRemoval& r : removed)
        {
            const int d = r.dest == 5 ? 4 : r.dest;
            if (d != pass) { continue; }
            const int own = OwnerNumber(r.num);
            if (r.dest == 7)
            {
                const int i = find(me.hand, own, std::string());
                if (i < 0) { continue; }
                me.library.push_back(me.hand[static_cast<std::size_t>(i)]);
                me.hand.erase(me.hand.begin() + i);
            }
            else if (r.dest == 4 || r.dest == 5)
            {
                Card gone;
                const int i = find(me.hand, own, std::string());
                if (i >= 0) { gone = me.hand[static_cast<std::size_t>(i)]; me.hand.erase(me.hand.begin() + i); }
                else
                {
                    const int li = lib_find(own, std::string());
                    if (li < 0) { continue; }
                    auto it = me.library.begin() + li;
                    gone = *it;
                    me.library.erase(it);
                }
                gone.m_public_known = true;
                if (r.dest == 4) { me.graveyard.push_back(std::move(gone)); } else { st.exile.push_back(std::move(gone)); }
            }
            else   // 6: a card the line's hand holds that this deal left in the library
            {
                if (find(me.hand, own, std::string()) >= 0) { continue; }
                const int li = lib_find(own, std::string());
                if (li < 0) { continue; }
                auto it = me.library.begin() + li;
                Card c = *it;
                me.library.erase(it);
                c.m_public_known = true;   // seen in the reveal
                me.hand.push_back(std::move(c));
            }
        }
    }
}
}  // namespace duel
