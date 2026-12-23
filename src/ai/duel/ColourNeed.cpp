#include "ColourNeed.h"
#include "LifeDanger.h"

#include "../../cards/CardDatabase.h"
#include "../../core/DuelHooks.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameState.h"
#include "../HeuristicArm.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <optional>
#include <unordered_map>

namespace duelprov
{
bool ColourNeedOn()
{
    static const bool on = EnvOn("MTG_DUEL_COLOUR_NEED", false);   // DEFAULT OFF; =1 enables (per job: "flags")
    return heurarm::Flag(heurarm::DUEL_COLOUR_NEED, on);
}
bool LifeLeafOn()
{
    static const bool on = EnvOn("MTG_DUEL_LIFE_LEAF", false);     // DEFAULT OFF; =1 enables (per job: "flags")
    return heurarm::Flag(heurarm::DUEL_LIFE_LEAF, on);
}
bool ColourNeedLive() { return duelhook::t_land_life && duelhook::t_fetch_mode == 3 && ColourNeedOn(); }

namespace
{
int Bit(Color c) { return c == Color::Colorless ? 0 : (1 << static_cast<int>(c)); }
int Produced(const CardDefinition& d)
{
    int m = 0;
    for (Color c : d.params.produces) { m |= Bit(c); }
    return m;
}
int Pop(int m) { int n = 0; for (; m != 0; m &= m - 1) { ++n; } return n; }
std::uint64_t Mix(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}
std::uint64_t PtrKey(const void* p) { return Mix(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(p))); }
std::uint64_t StrKey(const std::string& s)
{
    std::uint64_t h = 1469598103934665603ull;
    for (unsigned char c : s) { h = (h ^ c) * 1099511628211ull; }
    return h;
}
bool IsFetch(const CardDefinition& d) { return d.card.IsLand() && !d.params.fetch_land_types.empty(); }
bool HasAnySubtype(const Card& c, const std::vector<std::string>& types)
{
    for (const std::string& want : types)
    { for (const std::string& cs : c.m_subtypes) { if (cs == want) { return true; } } }
    return false;
}
bool SameTypes(const CardDefinition& d, const std::vector<std::string>& types)
{
    const std::vector<std::string>& t = d.params.fetch_land_types;
    if (t.empty() || t.size() != types.size()) { return false; }
    for (const std::string& x : types) { if (std::find(t.begin(), t.end(), x) == t.end()) { return false; } }
    return true;
}
// Coloured pips of a cost (one mask each; a hybrid pip is one mask of its two colours), each colour capped at 7.
std::vector<int> PipsOf(const ManaCost& m)
{
    int flat[5] = { m.white, m.blue, m.black, m.red, m.green };
    std::vector<int> pips;
    for (int h = 0; h < m.hybrid_count && h < 6; ++h)
    {
        const int a = m.hybrid_pair[h] >> 4, b = m.hybrid_pair[h] & 15;
        if (a < 0 || a > 4 || b < 0 || b > 4) { continue; }
        if (flat[a] > 0) { --flat[a]; }
        pips.push_back((1 << a) | (1 << b));
    }
    for (int k = 0; k < 5; ++k) { for (int n = 0; n < std::min(flat[k], 7); ++n) { pips.push_back(1 << k); } }
    std::sort(pips.begin(), pips.end());
    return pips;
}

// Do `src` pay every pip of `pips` (one pip per source)? Kuhn's augmenting paths over at most 32 sources.
bool Augment(int p, const std::vector<int>& pips, const std::vector<int>& src, int* owner, std::uint32_t& seen)
{
    for (std::size_t s = 0; s < src.size() && s < 32; ++s)
    {
        if ((pips[static_cast<std::size_t>(p)] & src[s]) == 0 || ((seen >> s) & 1u) != 0) { continue; }
        seen |= 1u << s;
        if (owner[s] < 0 || Augment(owner[s], pips, src, owner, seen)) { owner[s] = p; return true; }
    }
    return false;
}
bool Covers(const std::vector<int>& pips, const std::vector<int>& src)
{
    if (pips.empty()) { return true; }
    if (pips.size() > src.size()) { return false; }
    int owner[32];
    for (int& o : owner) { o = -1; }
    for (std::size_t p = 0; p < pips.size(); ++p)
    {
        std::uint32_t seen = 0;
        if (!Augment(static_cast<int>(p), pips, src, owner, seen)) { return false; }
    }
    return true;
}

// How many pips of `pips` can `src` pay at once (the maximum matching)? The opponent's view scores partial payment:
// one red source toward a {R}{R} spell is half of its colours, and taking it sets the spell back.
int Matched(const std::vector<int>& pips, const std::vector<int>& src)
{
    int owner[32];
    for (int& o : owner) { o = -1; }
    int n = 0;
    for (std::size_t p = 0; p < pips.size(); ++p)
    {
        std::uint32_t seen = 0;
        if (Augment(static_cast<int>(p), pips, src, owner, seen)) { ++n; }
    }
    return n;
}

struct Demand
{
    std::vector<int> pips;
    double w = 0.0;
};
struct LibClass
{
    std::string name;
    const CardDefinition* def = nullptr;
    int mask = 0;
    int count = 0;
    bool shock = false;
    int fetch = -1;   // index into Ctx::reach when this class is itself a fetchland
};
// A future land drop: a land (mask) or a fetch (reach index).
struct Unit
{
    int mask = 0;
    int fetch = -1;
};
struct Ctx
{
    std::vector<int> fixed;                 // our mana permanents' colour masks (one source each)
    std::vector<std::vector<int>> reach;    // per fetch definition: the library classes it can find
    std::vector<int> held;                  // fetches on our battlefield (reach indices): free, no land drop
    std::vector<Unit> hand_units;           // lands in hand (the cracking fetch removed)
    std::vector<LibClass> lib;              // the library's land classes
    std::vector<int> lib_seq;               // the library as class indices (-1 = nonland), composition only
    std::vector<Demand> hand_demand;        // hand spells (now / next)
    std::vector<Demand> all_demand;         // hand + library + activations, merged by pips (plan)
    double all_total = 0.0;
};

struct Best
{
    double cov = -1.0;
    int shocks = 0;
};
double Coverage(const std::vector<Demand>& dem, const std::vector<int>& src)
{
    double c = 0.0;
    for (const Demand& d : dem) { if (Covers(d.pips, src)) { c += d.w; } }
    return c;
}

// The best plan: base sources + `held` fetches + at most `drops` of `units`, every fetch assigned a distinct library
// land (copies in `left`), maximising the covered demand, then fewest fetched shocks. `work` caps the leaves.
struct Planner
{
    const Ctx& c;
    const std::vector<Demand>& dem;
    double total = 0.0;
    std::vector<int> left;
    std::vector<int> src;
    Best best;
    long work = 0;

    bool partial = false;   // ColourNeedView: credit each demand by the fraction of its pips paid

    void Leaf(int shocks)
    {
        --work;
        double cov = 0.0;
        if (!partial) { cov = Coverage(dem, src); }
        else
        {
            for (const Demand& d : dem)
            { cov += d.w * static_cast<double>(Matched(d.pips, src)) / static_cast<double>(d.pips.size()); }
        }
        if (cov > best.cov + 1e-12 || (cov > best.cov - 1e-12 && shocks < best.shocks)) { best.cov = cov; best.shocks = shocks; }
    }
    bool Done() const { return work < 0 || (best.cov >= total - 1e-12 && best.shocks == 0); }
    void Assign(const std::vector<int>& fetches, std::size_t i, int shocks)
    {
        if (Done()) { return; }
        if (i == fetches.size()) { Leaf(shocks); return; }
        // One try per distinct (mask, shock) class at each fetch: same-key classes differ only in which later fetch
        // they leave a copy for, and the first with copies left is taken.
        std::vector<int> tried;
        bool any = false;
        for (int k : c.reach[static_cast<std::size_t>(fetches[i])])
        {
            const LibClass& lc = c.lib[static_cast<std::size_t>(k)];
            if (left[static_cast<std::size_t>(k)] <= 0 || lc.fetch >= 0) { continue; }   // a fetch never finds a fetch
            const int key = lc.mask * 2 + (lc.shock ? 1 : 0);
            if (std::find(tried.begin(), tried.end(), key) != tried.end()) { continue; }
            tried.push_back(key);
            any = true;
            --left[static_cast<std::size_t>(k)];
            src.push_back(lc.mask);
            Assign(fetches, i + 1, shocks + (lc.shock ? 1 : 0));
            src.pop_back();
            ++left[static_cast<std::size_t>(k)];
            if (Done()) { return; }
        }
        if (!any) { Assign(fetches, i + 1, shocks); }   // nothing left to find: the fetch whiffs
    }
    void Run(const std::vector<int>& base, const std::vector<Unit>& units, int drops)
    {
        const int n = static_cast<int>(std::min<std::size_t>(units.size(), 12));
        const int take = std::max(0, std::min(drops, n));
        for (unsigned sub = 0; sub < (1u << n); ++sub)
        {
            if (Pop(static_cast<int>(sub)) != take) { continue; }
            src = base;
            std::vector<int> fetches = c.held;
            for (int u = 0; u < n; ++u)
            {
                if (((sub >> u) & 1u) == 0) { continue; }
                const Unit& un = units[static_cast<std::size_t>(u)];
                if (un.fetch >= 0) { fetches.push_back(un.fetch); }
                else if (un.mask != 0) { src.push_back(un.mask); }
            }
            Assign(fetches, 0, 0);
            if (Done()) { return; }
        }
    }
};
Best PlanBest(const Ctx& c, const std::vector<Demand>& dem, double total, const std::vector<int>& left,
              const std::vector<int>& base, const std::vector<Unit>& units, int drops, long work, bool partial = false)
{
    Planner p{ c, dem, total, left, {}, {}, work, partial };
    p.Run(base, units, drops);
    if (p.best.cov < 0) { p.best.cov = 0; }
    return p.best;
}

struct MemoVal
{
    NeedResult r;
};
thread_local std::unordered_map<std::uint64_t, MemoVal> t_memo;
}  // namespace

NeedResult ColourNeedRank(const GameState& state, int controller, const std::vector<std::string>& cands, bool off_turn,
                          const LifeDanger& danger, const NeedHooks* hooks,
                          const std::vector<std::string>* fetch_types, bool order_only)
{
    NeedResult res;
    const CardDatabase& db = CardDatabase::Instance();
    const Player& pl = state.players[static_cast<std::size_t>(controller)];
    const int life = pl.life;

    // ---- the memo key: everything read below ----
    std::uint64_t key = Mix(static_cast<std::uint64_t>(controller) * 31 + static_cast<std::uint64_t>(life + 1000));
    key = Mix(key ^ (off_turn ? 0x11ull : 0x22ull) ^ (order_only ? 0x440ull : 0x880ull));
    key = Mix(key ^ PtrKey(&danger) ^ (PtrKey(hooks) << 1));
    for (const std::string& n : cands) { key = Mix(key ^ StrKey(n)); }
    if (fetch_types != nullptr) { for (const std::string& t : *fetch_types) { key = Mix(key ^ StrKey(t) ^ 0x5555ull); } }
    {
        std::uint64_t bf = 0, bf2 = 0, hd = 0, hd2 = 0, lb = 0, lb2 = 0;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != controller || p.def_absent) { continue; }
            const std::uint64_t k = PtrKey(db.LookupCached(p.card));
            bf += k; bf2 += Mix(k);
        }
        for (const Card& c : pl.hand) { const std::uint64_t k = PtrKey(db.LookupCached(c)); hd += k; hd2 += Mix(k); }
        for (const Card& c : pl.library) { const std::uint64_t k = PtrKey(db.LookupCached(c)); lb += k; lb2 += Mix(k); }
        key = Mix(key ^ bf); key = Mix(key ^ bf2); key = Mix(key ^ hd ^ 0x1234ull); key = Mix(key ^ hd2);
        key = Mix(key ^ lb ^ 0x9876ull); key = Mix(key ^ lb2);
        key = Mix(key ^ static_cast<std::uint64_t>(pl.library.size()));
    }
    {
        auto it = t_memo.find(key);
        if (it != t_memo.end()) { return it->second.r; }
    }

    // ---- read the inputs ----
    Ctx c;
    std::vector<const CardDefinition*> reach_defs;   // one reach list per fetch DEFINITION
    auto reach_of = [&](const CardDefinition& f) -> int
    {
        for (std::size_t i = 0; i < reach_defs.size(); ++i) { if (reach_defs[i] == &f) { return static_cast<int>(i); } }
        reach_defs.push_back(&f);
        c.reach.emplace_back();
        return static_cast<int>(reach_defs.size() - 1);
    };
    // Library classes (by name) and the library as class indices.
    for (const Card& card : pl.library)
    {
        const CardDefinition* d = db.LookupCached(card);
        if (d == nullptr || !d->card.IsLand()) { continue; }
        const std::string& nm = card.m_name.str();
        int idx = -1;
        for (std::size_t i = 0; i < c.lib.size(); ++i) { if (c.lib[i].name == nm) { idx = static_cast<int>(i); break; } }
        if (idx < 0)
        {
            LibClass lc;
            lc.name = nm;
            lc.def = d;
            lc.mask = Produced(*d);
            lc.shock = d->params.etb_pay_life_to_untap > 0;
            if (IsFetch(*d)) { lc.fetch = reach_of(*d); lc.mask = 0; }
            c.lib.push_back(lc);
            idx = static_cast<int>(c.lib.size() - 1);
        }
        ++c.lib[static_cast<std::size_t>(idx)].count;
    }
    // CANONICAL: classes by name and the sampled sequence by class, so nothing below depends on the library ORDER (a
    // non-clairvoyant side never reads it; the memo key holds the composition only).
    std::sort(c.lib.begin(), c.lib.end(), [](const LibClass& a, const LibClass& b) { return a.name < b.name; });
    {
        int nonland = static_cast<int>(pl.library.size());
        for (std::size_t i = 0; i < c.lib.size(); ++i)
        {
            nonland -= c.lib[i].count;
            for (int k = 0; k < c.lib[i].count; ++k) { c.lib_seq.push_back(static_cast<int>(i)); }
        }
        for (int k = 0; k < nonland; ++k) { c.lib_seq.push_back(-1); }
    }
    // The cracking fetch is not a remaining fetch (a held copy first, as DuelFetchDeferBasic).
    bool dropped = fetch_types == nullptr || fetch_types->empty();
    auto importance = [&](const CardDefinition& d) { return hooks != nullptr ? hooks->ColourNeedImportance(d) : 1.0; };
    auto add_activations = [&](std::vector<Demand>& out, const CardDefinition& d, double w)
    {
        const double wi = w * importance(d) * kActivationImportance;
        auto one = [&](const std::optional<ManaCost>& mc)
        {
            if (!mc.has_value()) { return; }
            std::vector<int> p = PipsOf(*mc);
            if (!p.empty()) { out.push_back(Demand{ std::move(p), wi }); }
        };
        one(d.params.cycling_cost);
        one(d.params.activated_reveal_top_cost);
    };
    std::vector<Demand> raw;   // the plan's demand before merging
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != controller || p.def_absent) { continue; }
        const CardDefinition* d = db.LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (IsFetch(*d))
        {
            if (!dropped && SameTypes(*d, *fetch_types)) { dropped = true; continue; }
            c.held.push_back(reach_of(*d));
            continue;
        }
        const int m = Produced(*d);
        if (m != 0) { c.fixed.push_back(m); }
        if (!d->card.IsLand()) { std::vector<Demand> a; add_activations(a, *d, 1.0); for (Demand& x : a) { raw.push_back(x); } }
    }
    for (const Card& card : pl.hand)
    {
        const CardDefinition* d = db.LookupCached(card);
        if (d == nullptr) { continue; }
        if (d->card.IsLand())
        {
            if (IsFetch(*d))
            {
                if (!dropped && SameTypes(*d, *fetch_types)) { dropped = true; continue; }
                c.hand_units.push_back(Unit{ 0, reach_of(*d) });
            }
            else { c.hand_units.push_back(Unit{ Produced(*d), -1 }); }
            continue;
        }
        std::vector<int> p = PipsOf(d->card.m_mana_cost);
        if (!p.empty())
        {
            const double w = importance(*d);
            c.hand_demand.push_back(Demand{ p, w });
            raw.push_back(Demand{ std::move(p), w });
        }
        add_activations(raw, *d, 1.0);
    }
    // Library nonland demand: P(at least one copy drawn within H draws), by name.
    {
        const int N = static_cast<int>(pl.library.size());
        std::vector<std::pair<const CardDefinition*, int>> counts;
        for (const Card& card : pl.library)
        {
            const CardDefinition* d = db.LookupCached(card);
            if (d == nullptr || d->card.IsLand()) { continue; }
            auto it = std::find_if(counts.begin(), counts.end(), [&](const auto& x) { return x.first == d; });
            if (it == counts.end()) { counts.emplace_back(d, 1); } else { ++it->second; }
        }
        const int D = std::min(N, kNeedHorizonTurns);
        for (const auto& [d, n] : counts)
        {
            double miss = 1.0;
            for (int i = 0; i < D; ++i) { miss *= static_cast<double>(N - n - i) / static_cast<double>(N - i); }
            const double pr = 1.0 - std::max(0.0, miss);
            std::vector<int> p = PipsOf(d->card.m_mana_cost);
            if (!p.empty()) { raw.push_back(Demand{ std::move(p), pr * importance(*d) }); }
            add_activations(raw, *d, pr);
        }
    }
    // Merge identical pip lists.
    std::sort(raw.begin(), raw.end(), [](const Demand& a, const Demand& b) { return a.pips < b.pips; });
    for (Demand& d : raw)
    {
        if (!c.all_demand.empty() && c.all_demand.back().pips == d.pips) { c.all_demand.back().w += d.w; }
        else { c.all_demand.push_back(std::move(d)); }
    }
    for (const Demand& d : c.all_demand) { c.all_total += d.w; }
    double hand_total = 0.0;
    for (const Demand& d : c.hand_demand) { hand_total += d.w; }
    // Fetch reach (after every fetch definition is known).
    for (std::size_t r = 0; r < reach_defs.size(); ++r)
    {
        for (std::size_t i = 0; i < c.lib.size(); ++i)
        {
            if (c.lib[i].fetch < 0 && HasAnySubtype(c.lib[i].def->card, reach_defs[r]->params.fetch_land_types))
            { c.reach[r].push_back(static_cast<int>(i)); }
        }
    }

    // ---- the targets ----
    std::vector<int> left_all(c.lib.size());
    for (std::size_t i = 0; i < c.lib.size(); ++i) { left_all[i] = c.lib[i].count; }
    // The sampled future draws (composition only; the same samples for every target: common random numbers).
    const int future_drops = kNeedHorizonTurns - 1;
    std::vector<std::vector<int>> draws(static_cast<std::size_t>(kNeedDrawSamples));
    {
        // Seeded from CONTENT only (the library's class names and counts, its size, the side and its life). The memo
        // `key` mixes in object ADDRESSES (card definitions, the danger curve, the hooks), which move with heap layout
        // and ASLR: seeding from it made the sampled draws -- and so the ranking -- differ between processes and between
        // test selections (Claude 2026-12-23: the full unit run tied Steam Vents with Island at 3.89374 while the test
        // alone passed).
        std::uint64_t seed = Mix(static_cast<std::uint64_t>(controller) * 31 + static_cast<std::uint64_t>(life + 1000));
        for (const LibClass& lc : c.lib) { seed = Mix(seed ^ StrKey(lc.name) ^ static_cast<std::uint64_t>(lc.count)); }
        seed = Mix(seed ^ static_cast<std::uint64_t>(pl.library.size()));
        std::uint64_t rng = Mix(seed ^ 0xD4A3ull);
        for (int s = 0; s < kNeedDrawSamples; ++s)
        {
            std::vector<int> seq = c.lib_seq;
            const int n = static_cast<int>(seq.size());
            for (int i = 0; i < std::min(future_drops, n); ++i)
            {
                rng = Mix(rng);
                const int j = i + static_cast<int>(rng % static_cast<std::uint64_t>(n - i));
                std::swap(seq[static_cast<std::size_t>(i)], seq[static_cast<std::size_t>(j)]);
                draws[static_cast<std::size_t>(s)].push_back(seq[static_cast<std::size_t>(i)]);
            }
        }
    }
    // The castability baselines WITHOUT any target: a target is a NOW / NEXT leader only if it ADDS castability.
    const double now_base = off_turn ? 0.0 : PlanBest(c, c.hand_demand, hand_total, left_all, c.fixed, {}, 0, 400).cov;
    const double next_base = PlanBest(c, c.hand_demand, hand_total, left_all, c.fixed, c.hand_units, 1, 400).cov;
    const double danger2 = danger.Cost(life, life - 2);
    const bool life_free = danger2 < kNeedEps;   // life truly does not matter here (USER: "only a nice to have")
    res.evals.resize(cands.size());
    for (std::size_t i = 0; i < cands.size(); ++i)
    {
        const CardDefinition* d = db.Lookup(cands[i]);
        if (d == nullptr || !d->card.IsLand()) { return res; }   // unknown target: leave the list alone
        TargetEval& e = res.evals[i];
        e.name = cands[i];
        e.mask = Produced(*d);
        e.colours = Pop(e.mask);
        const bool shock = d->params.etb_pay_life_to_untap > 0;
        const bool tapped = d->params.enters_tapped && !shock;
        e.untapped = !off_turn && !tapped;
        e.life_now = (!off_turn && shock) ? d->params.etb_pay_life_to_untap : 0;
        e.free_entry = e.life_now == 0;
        std::vector<int> left = left_all;
        for (std::size_t k = 0; k < c.lib.size(); ++k)
        { if (c.lib[k].name == cands[i]) { if (left[k] > 0) { --left[k]; } break; } }
        std::vector<int> base_now = c.fixed;
        if (e.untapped && e.mask != 0) { base_now.push_back(e.mask); }
        std::vector<int> base = c.fixed;
        if (e.mask != 0) { base.push_back(e.mask); }
        // NOW: this turn's sources (held fetches cracked as needed), hand spells. Off our turn: nothing is cast.
        if (!off_turn) { e.now = PlanBest(c, c.hand_demand, hand_total, left, base_now, {}, 0, 400).cov; }
        // USER 2b: "we should typically take advantage of cases where we don't need the mana this turn to get Triomes
        // and tapped shocks." A shock whose untapped mana casts nothing more this turn is valued in its TAPPED mode
        // (no life; the fetch offers it both ways and DuelLandTimingFold keeps the payment only where the mana is used).
        if (shock && !off_turn && e.now <= now_base + 1e-9)
        {
            e.life_now = 0;
            e.free_entry = true;
            e.untapped = false;
        }
        // NEXT: + one land drop from hand.
        e.next = PlanBest(c, c.hand_demand, hand_total, left, base, c.hand_units, 1, 400).cov;
        // PLAN: the deck-wide demand over the remaining drops, per sampled draw sequence.
        double plan = 0.0, fs = 0.0;
        for (int s = 0; s < kNeedDrawSamples; ++s)
        {
            std::vector<Unit> units = c.hand_units;
            std::vector<int> l2 = left;
            for (int k : draws[static_cast<std::size_t>(s)])
            {
                if (k < 0) { continue; }
                const LibClass& lc = c.lib[static_cast<std::size_t>(k)];
                if (l2[static_cast<std::size_t>(k)] > 0) { --l2[static_cast<std::size_t>(k)]; }
                units.push_back(lc.fetch >= 0 ? Unit{ 0, lc.fetch } : Unit{ lc.mask, -1 });
            }
            const Best b = PlanBest(c, c.all_demand, c.all_total, l2, base, units, future_drops, 600);
            plan += b.cov;
            fs += b.shocks;
        }
        e.plan = plan / kNeedDrawSamples;
        e.future_shocks = fs / kNeedDrawSamples;
        const double paid = e.life_now + 2.0 * kFutureShockPaidShare * e.future_shocks;
        e.danger = danger.Cost(life, life - paid);
        e.value = kNeedWinPerUnit * e.plan - e.danger;
    }

    // ---- the decision ----
    const std::size_t n = cands.size();
    std::vector<int> idx(n);
    std::iota(idx.begin(), idx.end(), 0);
    auto ord = [&](int a, int b)
    {
        const TargetEval& x = res.evals[static_cast<std::size_t>(a)];
        const TargetEval& y = res.evals[static_cast<std::size_t>(b)];
        if (std::fabs(x.value - y.value) > kNeedEps) { return x.value > y.value; }
        if (off_turn || life_free) { if (x.colours != y.colours) { return x.colours > y.colours; } }
        else if (x.free_entry != y.free_entry) { return x.free_entry; }
        if (!off_turn && x.untapped != y.untapped) { return x.untapped; }   // equal value: the tempo
        return a < b;
    };
    std::stable_sort(idx.begin(), idx.end(), ord);
    std::vector<char> keep(n, 0);
    if (order_only) { std::fill(keep.begin(), keep.end(), 1); }
    else if (off_turn) { keep[static_cast<std::size_t>(idx[0])] = 1; }
    else
    {
        const double vbest = res.evals[static_cast<std::size_t>(idx[0])].value;
        for (std::size_t i = 0; i < n; ++i) { if (res.evals[i].value >= vbest - kNeedEps) { keep[i] = 1; } }
        // Dominance among the value leaders: a TAPPED free target whose plan is no better than a kept UNTAPPED free one
        // (and that fetches no fewer future shocks) gives up this turn's mana for nothing.
        for (std::size_t i = 0; i < n; ++i)
        {
            const TargetEval& x = res.evals[i];
            if (!keep[i] || x.untapped || !x.free_entry) { continue; }
            for (std::size_t j = 0; j < n; ++j)
            {
                const TargetEval& y = res.evals[j];
                if (j != i && keep[j] && y.untapped && y.free_entry && y.plan >= x.plan - kNeedEps
                    && y.future_shocks <= x.future_shocks + 1e-9)
                { keep[i] = 0; break; }
            }
        }
        auto leaders = [&](double TargetEval::*f, double base_cov)
        {
            double m = -1.0;
            for (const TargetEval& e : res.evals) { m = std::max(m, e.*f); }
            if (m <= base_cov + 1e-9) { return; }   // no target adds castability: no castability claim
            bool free_leads = false;
            for (const TargetEval& e : res.evals) { free_leads = free_leads || (e.*f >= m - 1e-9 && e.free_entry); }
            for (std::size_t i = 0; i < n; ++i)
            {
                const TargetEval& e = res.evals[i];
                if (e.*f >= m - 1e-9 && (!free_leads || e.free_entry)) { keep[i] = 1; }
            }
        };
        leaders(&TargetEval::now, now_base);
        leaders(&TargetEval::next, next_base);
    }
    for (int i : idx) { if (keep[static_cast<std::size_t>(i)]) { res.order.push_back(i); } }
    res.keep = static_cast<int>(res.order.size());
    for (int i : idx) { if (!keep[static_cast<std::size_t>(i)]) { res.order.push_back(i); } }
    res.ok = true;

    static const bool s_trace = EnvOn("MTG_DUEL_COLOUR_NEED_TRACE");
    if (s_trace)
    {
        std::string s;
        for (std::size_t k = 0; k < res.order.size(); ++k)
        {
            const TargetEval& e = res.evals[static_cast<std::size_t>(res.order[k])];
            char buf[256];
            std::snprintf(buf, sizeof buf, " %s%s[now=%.2f next=%.2f plan=%.2f fs=%.2f dg=%.3f v=%.3f]",
                          static_cast<int>(k) == res.keep ? "| " : "", e.name.c_str(), e.now, e.next, e.plan,
                          e.future_shocks, e.danger, e.value);
            s += buf;
        }
        std::fprintf(stderr, "[colour-need] job=%s life=%d off=%d oo=%d keep=%d/%zu danger=%s%s\n",
                     heurarm::t_job_name != nullptr ? heurarm::t_job_name : "-", life, off_turn ? 1 : 0,
                     order_only ? 1 : 0, res.keep, n, danger.source.c_str(), s.c_str());
    }
    if (t_memo.size() > (1u << 14)) { t_memo.clear(); }
    t_memo.emplace(key, MemoVal{ res });
    return res;
}

NeedViewResult ColourNeedView(const GameState& state, int s, int viewer,
                              const std::vector<std::pair<std::string, int>>* s_decklist, const NeedHooks* s_hooks,
                              LandHate kind)
{
    NeedViewResult res;
    const CardDatabase& db = CardDatabase::Instance();
    const Player& pl = state.players[static_cast<std::size_t>(s)];
    const bool own = viewer == s;
    auto importance = [&](const CardDefinition& d) { return s_hooks != nullptr ? s_hooks->ColourNeedImportance(d) : 1.0; };
    // The unseen pool: own view = the library; opponent view = the decklist minus every public card of S.
    std::vector<std::pair<const CardDefinition*, int>> pool;
    auto add_pool = [&](const CardDefinition* d, int n)
    {
        if (d == nullptr || n == 0) { return; }
        auto it = std::find_if(pool.begin(), pool.end(), [&](const auto& x) { return x.first == d; });
        if (it == pool.end()) { if (n > 0) { pool.emplace_back(d, n); } } else { it->second += n; }
    };
    std::vector<Demand> raw;
    int draws_known = 0;   // own view: cards already in hand are certain (weight 1)
    if (own)
    {
        for (const Card& c : pl.library) { add_pool(db.LookupCached(c), 1); }
        for (const Card& c : pl.hand)
        {
            const CardDefinition* d = db.LookupCached(c);
            if (d == nullptr || d->card.IsLand()) { continue; }
            std::vector<int> p = PipsOf(d->card.m_mana_cost);
            if (!p.empty()) { raw.push_back(Demand{ std::move(p), importance(*d) }); }
        }
    }
    else
    {
        if (s_decklist != nullptr)
        { for (const auto& [nm, n] : *s_decklist) { add_pool(db.Lookup(nm), n); } }
        auto seen = [&](const Card& c) { add_pool(db.LookupCached(c), -1); };
        for (const Permanent& p : state.battlefield) { if (p.owner_index == s && !p.is_token) { seen(p.card); } }
        for (const Card& c : pl.graveyard) { seen(c); }
        int public_in_hand = 0;
        for (const Card& c : pl.hand)
        {
            if (!c.m_public_known) { continue; }
            ++public_in_hand;
            seen(c);
            const CardDefinition* d = db.LookupCached(c);
            if (d == nullptr || d->card.IsLand()) { continue; }
            std::vector<int> p = PipsOf(d->card.m_mana_cost);
            if (!p.empty()) { raw.push_back(Demand{ std::move(p), importance(*d) }); }
        }
        draws_known = static_cast<int>(pl.hand.size()) - public_in_hand;   // the hidden hand cards come from the pool
        pool.erase(std::remove_if(pool.begin(), pool.end(), [](const auto& x) { return x.second <= 0; }), pool.end());
    }
    int U = 0;
    for (const auto& x : pool) { U += x.second; }
    const int D = std::min(U, kNeedHorizonTurns + std::max(0, draws_known));
    Ctx c;
    for (const auto& [d, n] : pool)
    {
        if (d->card.IsLand())
        {
            LibClass lc;
            lc.name = d->card.m_name.str();
            lc.def = d;
            lc.count = n;
            lc.shock = d->params.etb_pay_life_to_untap > 0;
            lc.mask = IsFetch(*d) ? 0 : Produced(*d);
            lc.fetch = IsFetch(*d) ? 0 : -1;   // a fetch is never a fetch target (Planner skips it)
            c.lib.push_back(lc);
            continue;
        }
        double miss = 1.0;
        for (int i = 0; i < D; ++i) { miss *= static_cast<double>(U - n - i) / static_cast<double>(U - i); }
        const double pr = 1.0 - std::max(0.0, miss);
        std::vector<int> p = PipsOf(d->card.m_mana_cost);
        if (!p.empty()) { raw.push_back(Demand{ std::move(p), pr * importance(*d) }); }
        const double wi = pr * importance(*d) * kActivationImportance;
        for (const std::optional<ManaCost>* mc : { &d->params.cycling_cost, &d->params.activated_reveal_top_cost })
        {
            if (!mc->has_value()) { continue; }
            std::vector<int> q = PipsOf(**mc);
            if (!q.empty()) { raw.push_back(Demand{ std::move(q), wi }); }
        }
    }
    std::sort(c.lib.begin(), c.lib.end(), [](const LibClass& a, const LibClass& b) { return a.name < b.name; });
    // S's mana sources now: one per mana permanent (lands included), and its held fetches.
    struct Src { int perm; int mask; bool land; const CardDefinition* fetch; };
    std::vector<Src> srcs;
    for (std::size_t i = 0; i < state.battlefield.size(); ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != s || p.def_absent) { continue; }
        const CardDefinition* d = db.LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (IsFetch(*d)) { srcs.push_back(Src{ static_cast<int>(i), 0, true, d }); continue; }
        const int m = Produced(*d);
        if (m != 0 || d->card.IsLand()) { srcs.push_back(Src{ static_cast<int>(i), m, d->card.IsLand(), nullptr }); }
        if (!d->card.IsLand())
        {
            for (const std::optional<ManaCost>* mc : { &d->params.activated_reveal_top_cost })
            {
                if (!mc->has_value()) { continue; }
                std::vector<int> q = PipsOf(**mc);
                if (!q.empty()) { raw.push_back(Demand{ std::move(q), importance(*d) * kActivationImportance }); }
            }
        }
    }
    std::sort(raw.begin(), raw.end(), [](const Demand& a, const Demand& b) { return a.pips < b.pips; });
    for (Demand& d : raw)
    {
        if (!c.all_demand.empty() && c.all_demand.back().pips == d.pips) { c.all_demand.back().w += d.w; }
        else { c.all_demand.push_back(std::move(d)); }
    }
    for (const Demand& d : c.all_demand) { c.all_total += d.w; }
    res.total = c.all_total;
    // Coverage with source `skip` removed (-1 = none) or islandized.
    auto coverage = [&](int skip)
    {
        Ctx cc = c;
        cc.reach.clear();
        cc.held.clear();
        std::vector<int> base;
        for (std::size_t k = 0; k < srcs.size(); ++k)
        {
            const Src& x = srcs[k];
            const bool hit = static_cast<int>(k) == skip;
            if (hit && kind == LandHate::Remove) { continue; }
            if (hit && kind == LandHate::Islandize) { base.push_back(Bit(Color::Blue)); continue; }   // CR 305.7: an Island
            if (x.fetch != nullptr)
            {
                std::vector<int> r;
                for (std::size_t i = 0; i < cc.lib.size(); ++i)
                {
                    if (cc.lib[i].fetch < 0 && HasAnySubtype(cc.lib[i].def->card, x.fetch->params.fetch_land_types))
                    { r.push_back(static_cast<int>(i)); }
                }
                cc.reach.push_back(r);
                cc.held.push_back(static_cast<int>(cc.reach.size() - 1));
                continue;
            }
            if (x.mask != 0) { base.push_back(x.mask); }
        }
        std::vector<int> left(cc.lib.size());
        for (std::size_t i = 0; i < cc.lib.size(); ++i) { left[i] = cc.lib[i].count; }
        return PlanBest(cc, cc.all_demand, cc.all_total, left, base, {}, 0, 2000, true).cov;
    };
    res.coverage = coverage(-1);
    for (std::size_t k = 0; k < srcs.size(); ++k)
    {
        if (!srcs[k].land) { continue; }
        const Permanent& p = state.battlefield[static_cast<std::size_t>(srcs[k].perm)];
        res.lands.push_back(LandLoss{ srcs[k].perm, p.card.m_number, std::max(0.0, res.coverage - coverage(static_cast<int>(k))) });
    }
    return res;
}

void ColourNeedFetch(const GameState& state, int controller, std::vector<std::string>& cands, bool off_turn,
                     const LifeDanger& danger, const NeedHooks* hooks, const std::vector<std::string>* fetch_types,
                     bool order_only)
{
    if (cands.size() <= 1) { return; }
    const NeedResult r = ColourNeedRank(state, controller, cands, off_turn, danger, hooks, fetch_types, order_only);
    if (!r.ok) { return; }
    std::vector<std::string> out;
    for (int k = 0; k < r.keep; ++k) { out.push_back(cands[static_cast<std::size_t>(r.order[static_cast<std::size_t>(k)])]); }
    cands = std::move(out);
}
}  // namespace duelprov
