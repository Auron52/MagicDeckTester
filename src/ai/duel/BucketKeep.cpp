#include "BucketKeep.h"
#include <algorithm>
#include <map>
#include <memory>
#include <mutex>
#include <random>

// Bucket-fill keep driver (STOPGAP): see BucketKeep.h. KEEP IN STEP with scripts/duel_ee_handeval_offline.py (fill_T,
// value_T, mc_W): the same averaging, the same r, the same recursion.

namespace bucketkeep
{
namespace
{
std::vector<int> Minus(const std::vector<int>& deck, const std::vector<int>& hand)
{
    std::vector<int> lib = deck;
    for (int id : hand)
    {
        auto it = std::find(lib.begin(), lib.end(), id);
        if (it != lib.end()) { lib.erase(it); }
    }
    return lib;
}

std::uint64_t Mix(std::uint64_t h, std::uint64_t x)
{
    h ^= x + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2);
    return h;
}
}  // namespace

Opening OpeningFill(const Model& m, const std::vector<int>& hand, const std::vector<int>& library, bool on_play,
                    int samples, std::uint64_t seed)
{
    Opening o;
    const int d = on_play ? kHorizonTurn - 1 : kHorizonTurn;
    const int n = static_cast<int>(library.size());
    if (samples <= 0) { return o; }
    std::mt19937_64 rng(seed);
    std::vector<int> lib = library, cards;
    const int dd = std::min(d, n);
    for (int s = 0; s < samples; ++s)
    {
        for (int i = 0; i < dd; ++i)   // partial Fisher-Yates: lib[0..dd) is the sample
        {
            std::uniform_int_distribution<int> pick(i, n - 1);
            std::swap(lib[static_cast<std::size_t>(i)], lib[static_cast<std::size_t>(pick(rng))]);
        }
        FillResult f;
        for (int t = 1; t <= kHorizonTurn; ++t)
        {
            cards = hand;
            const int seen = std::min(dd, on_play ? t - 1 : t);
            cards.insert(cards.end(), lib.begin(), lib.begin() + seen);
            f = m.Fill(cards, t);
            o.fill += f.fill / kHorizonTurn;
        }
        o.horizon_fill += f.fill;
        o.usable += f.usable;
    }
    o.fill /= samples; o.horizon_fill /= samples; o.usable /= samples;
    return o;
}

double KeepValue(const Model& m, const std::vector<int>& hand, const std::vector<int>& library, bool on_play, double r,
                 std::uint64_t seed)
{
    const Opening o = OpeningFill(m, hand, library, on_play, kDecideDraws, seed);
    return o.fill + r * o.usable;
}

const Table& TableFor(const Model& m, const std::vector<int>& deck_in, bool on_play)
{
    std::vector<int> deck = deck_in;
    std::sort(deck.begin(), deck.end());   // the table is a function of the composition only
    std::string key = m.CacheKey() + (on_play ? "|P|" : "|D|");
    for (int id : deck) { key += std::to_string(id); key += ','; }
    struct Entry { std::once_flag once; Table t; };
    static std::mutex mx;
    static std::map<std::string, std::shared_ptr<Entry>> cache;
    std::shared_ptr<Entry> e;
    {
        std::lock_guard<std::mutex> lk(mx);
        std::shared_ptr<Entry>& slot = cache[key];
        if (!slot) { slot = std::make_shared<Entry>(); }
        e = slot;
    }
    std::call_once(e->once, [&] {
        Table& tab = e->t;
        const int N = static_cast<int>(deck.size());
        if (N < 7) { return; }
        std::mt19937_64 rng(0xEEB0C4E7ULL + (on_play ? 1ULL : 0ULL));
        std::vector<std::vector<int>> hands(kTableHands), libs(kTableHands);
        std::vector<int> idx(static_cast<std::size_t>(N));
        for (int s = 0; s < kTableHands; ++s)
        {
            for (int i = 0; i < N; ++i) { idx[static_cast<std::size_t>(i)] = i; }
            for (int i = 0; i < 7; ++i)
            {
                std::uniform_int_distribution<int> pick(i, N - 1);
                std::swap(idx[static_cast<std::size_t>(i)], idx[static_cast<std::size_t>(pick(rng))]);
            }
            for (int i = 0; i < N; ++i)
            {
                const int id = deck[static_cast<std::size_t>(idx[static_cast<std::size_t>(i)])];
                (i < 7 ? hands : libs)[static_cast<std::size_t>(s)].push_back(id);
            }
        }
        double hz = 0.0, us = 0.0;
        for (int s = 0; s < kTableHands; ++s)
        {
            const Opening o = OpeningFill(m, hands[static_cast<std::size_t>(s)], libs[static_cast<std::size_t>(s)],
                                          on_play, kTableDraws, rng());
            hz += o.horizon_fill; us += o.usable;
        }
        tab.r = us > 0.0 ? hz / us : 0.0;
        const int floor_m = 7 - kKeepFloorCards;   // 3
        for (int mm = floor_m; mm >= 1; --mm)
        {
            double tot = 0.0;
            for (int s = 0; s < kTableHands; ++s)
            {
                const std::vector<int> kept = m.Kept(hands[static_cast<std::size_t>(s)], mm);
                const Opening o = OpeningFill(m, kept, libs[static_cast<std::size_t>(s)], on_play, kTableDraws, rng());
                double v = o.fill + tab.r * o.usable;
                if (mm < floor_m) { v = std::max(v, tab.W[mm + 1]); }
                tot += v;
            }
            tab.W[mm] = tot / kTableHands;
        }
    });
    return e->t;
}

KeepGuard Decide(const Model& m, const std::vector<int>& deck, const std::vector<int>& dealt7, int mulligans,
                 bool on_play, double* value, double* threshold)
{
    const int kept_n = static_cast<int>(dealt7.size()) - mulligans;
    if (kept_n <= kKeepFloorCards || mulligans + 1 > 7 - kKeepFloorCards) { return KeepGuard::ForceKeep; }
    const Table& tab = TableFor(m, deck, on_play);
    const std::vector<int> kept = m.Kept(dealt7, mulligans);
    std::vector<int> key = dealt7;
    std::sort(key.begin(), key.end());
    std::uint64_t seed = 0xD3C1DEULL + static_cast<std::uint64_t>(mulligans) * 131 + (on_play ? 7 : 0);
    for (int id : key) { seed = Mix(seed, static_cast<std::uint64_t>(id)); }
    const double v = KeepValue(m, kept, Minus(deck, dealt7), on_play, tab.r, seed);
    if (value != nullptr) { *value = v; }
    if (threshold != nullptr) { *threshold = tab.W[mulligans + 1]; }
    return v >= tab.W[mulligans + 1] - 1e-12 ? KeepGuard::ForceKeep : KeepGuard::ForceMulligan;
}
}  // namespace bucketkeep
