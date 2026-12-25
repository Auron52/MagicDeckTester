// W3-LDF: LAND COUNTERFACTUALS for the development forecast (DuelChannel.h ForecastRemovalAlt, the "LD-F" item of the
// control-decks W3 table). The hook side (which forecast a lookahead line reads) and the state edit the counterfactual
// is played from; MakeForecast (DuelRunner.cpp) builds the lazy maker. Reached only by the duel's race lookahead and
// the unit tests: goldfish and control games never call in here.
#include "DuelChannel.h"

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

const std::vector<ForecastTurn>* RemovalCounterfactual(const GameState& s, const Forecast& fc,
                                                       std::vector<int>* removed_nums)
{
    if (!fc.removal || !fc.removal->make || fc.start_lands.empty()) { return nullptr; }
    bool land_gone = false;
    for (const int n : fc.start_lands) { if (FindOnBf(s, n) < 0) { land_gone = true; break; } }
    if (!land_gone) { return nullptr; }   // exactly the pre-LDF read (the caller's ForecastAlt / forecast)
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
    std::sort(removed.begin(), removed.end(),
              [](const ForecastRemoval& a, const ForecastRemoval& b) { return a.num < b.num; });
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
}  // namespace duel
