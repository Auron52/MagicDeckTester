#include "DuelDpe.h"
#include "DuelChannel.h"   // HandRevealed
#include "../core/GameState.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <vector>

namespace duel::dpe
{
namespace
{
std::uint64_t Mix(std::uint64_t h, std::uint64_t v)
{
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    h *= 0x100000001b3ull;
    return h ^ (h >> 29);
}

// Fisher-Yates over the cards in card-number order, so the result depends only on the multiset and the seed.
void CanonicalShuffle(std::vector<Card>& cards, std::uint64_t seed)
{
    std::stable_sort(cards.begin(), cards.end(), [](const Card& a, const Card& b)
    {
        if (a.m_number != b.m_number) { return a.m_number < b.m_number; }
        return a.m_name.str() < b.m_name.str();
    });
    std::mt19937_64 rng(seed);
    for (std::size_t i = cards.size(); i > 1; --i)
    {
        const std::size_t j = static_cast<std::size_t>(rng() % i);
        if (j != i - 1) { std::swap(cards[i - 1], cards[j]); }
    }
}
}  // namespace

std::uint64_t RedrawSeed(std::uint64_t m, int side)
{
    return Mix(Mix(0x445045ull /* "DPE" */, m), static_cast<std::uint64_t>(side) + 1);
}

void RedrawDecider(GameState& s, std::uint64_t seed, int keep_top)
{
    Library& lib = s.players[0].library;
    const std::size_t n = lib.size();
    // The same knowledge Library::ShuffleUnseen keeps: known positions, the known bottom, and the placed bottom block
    // permuted only among itself.
    const std::size_t fixed_bottom = lib.KnownBottom();
    const std::size_t block = std::max(fixed_bottom, lib.BottomPlaced());
    const std::size_t keep = static_cast<std::size_t>(std::max(0, keep_top));
    auto refill = [&](const std::vector<std::size_t>& pos, std::uint64_t sd)
    {
        if (pos.size() < 2) { return; }
        std::vector<Card> cards;
        cards.reserve(pos.size());
        for (std::size_t p : pos) { cards.push_back(lib.RawAt(p)); }
        CanonicalShuffle(cards, sd);
        for (std::size_t i = 0; i < pos.size(); ++i) { lib.RawAt(pos[i]) = std::move(cards[i]); }
    };
    std::vector<std::size_t> upper, bottom;
    for (std::size_t i = 0; i + block < n; ++i) { if (i >= keep && !lib.KnownAt(i)) { upper.push_back(i); } }
    for (std::size_t i = n - block; i + fixed_bottom < n; ++i) { if (i >= keep && !lib.KnownAt(i)) { bottom.push_back(i); } }
    refill(upper, seed);
    refill(bottom, Mix(seed, 0xB0770Bull));
}

void RedrawOther(GameState& s, std::uint64_t seed)
{
    Player& p = s.players[0];
    const bool revealed = HandRevealed(s, 0);
    std::vector<Card*> slots;
    for (Card& c : p.hand)
    {
        if (revealed || c.m_public_known || c.m_is_staged) { continue; }
        slots.push_back(&c);
    }
    for (std::size_t i = 0; i < p.library.size(); ++i)
    {
        Card& c = p.library.RawAt(i);
        if (c.m_public_known) { continue; }
        slots.push_back(&c);
    }
    if (slots.size() < 2) { return; }
    std::vector<Card> pool;
    pool.reserve(slots.size());
    for (Card* c : slots) { pool.push_back(*c); }
    CanonicalShuffle(pool, seed);
    for (std::size_t i = 0; i < slots.size(); ++i) { *slots[i] = std::move(pool[i]); }
}

std::string PositionDigest(const GameState& a, const GameState& b, std::uint64_t a_log, std::uint64_t b_log)
{
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&h](long long v) { h ^= static_cast<std::uint64_t>(v); h *= 1099511628211ull; };
    auto mixs = [&mix](const std::string& t) { for (char ch : t) { mix(static_cast<unsigned char>(ch)); } mix(-9); };
    for (const GameState* sp : { &a, &b })
    {
        const GameState& s = *sp;
        mix(s.players[0].life); mix(s.players[0].poison_counters); mix(s.players[1].life); mix(s.turn_number);
        for (const Card& c : s.players[0].hand) { mix(c.m_number); }
        mix(-1);
        for (std::size_t i = 0; i < s.players[0].library.size(); ++i) { mix(s.players[0].library.RawAt(i).m_number); }
        mix(-2);
        for (const Card& c : s.players[0].graveyard) { mix(c.m_number); }
        mix(-3);
        for (const Card& c : s.exile) { mix(c.m_number); }
        mix(-4);
        for (const Permanent& pm : s.battlefield)
        {
            mix(pm.card.m_number); mix(pm.controller_index); mix(pm.tapped ? 1 : 0); mix(pm.damage);
            mix(pm.fade_counters);
            mixs(pm.counters.KeyFragment());
        }
        mix(-5);
    }
    mix(static_cast<long long>(a_log));
    mix(static_cast<long long>(b_log));
    char buf[17];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(h));
    return buf;
}
}  // namespace duel::dpe
