// MULLIGAN-KEEP CONDITIONING (duel NC): see NcKeepCond.h and docs/design/duel-nc.md 7.9.
#include "NcKeepCond.h"

#include "../ai/AIEngine.h"
#include "../ai/DecisionProviders.h"
#include "../ai/ExhaustiveKeepPolicy.h"
#include "../ai/HeuristicArm.h"
#include "../ai/MulliganProfile.h"
#include "../cards/CardDatabase.h"
#include "../core/DuelHooks.h"
#include "../core/EnvFlags.h"
#include "../core/GameState.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <random>
#include <string>

namespace nckeep
{
bool KeepCondFlag()
{
    // DEFAULT ON (int11 parent decision (b), USER ruling 2026-12-28, verbatim: "Mulligans must be taken into account when
    // modelling the opponent's hand; revealed cards must be tracked."). A modelling requirement, not a lever to earn:
    // =0 is a defect-check arm only (duel-nc.md 7.9).
    static const bool env = EnvOn("MTG_DUEL_NC_KEEPCOND", true);
    return heurarm::Flag(heurarm::DUEL_NC_KEEPCOND, env);
}
bool LandMissFlag()
{
    static const bool env = EnvOn("MTG_DUEL_NC_LANDMISS", false);   // DEFAULT OFF until its A/B (duel-nc.md 7.9.6)
    return heurarm::Flag(heurarm::DUEL_NC_LANDMISS, env);
}
bool RevealFixFlag()
{
    static const bool env = EnvOn("MTG_DUEL_NC_REVEALFIX", true);   // DEFAULT ON: a modelling fix (duel-nc.md 7.9.1)
    return heurarm::Flag(heurarm::DUEL_NC_REVEALFIX, env);
}

bool UnspentFlag()
{
    static const bool env = EnvOn("MTG_DUEL_NC_UNSPENT", false);   // DEFAULT OFF until its A/B (idea-worlds A)
    return heurarm::Flag(heurarm::DUEL_NC_UNSPENT, env);
}

double UnspentFactorFor(const char* duel_name)
{
    // MTG_DUEL_NC_UNSPENT_EPS_PCT: one strength for every deck (the A/B of the factor's strength); unset = the table.
    static const int s_pct = EnvInt("MTG_DUEL_NC_UNSPENT_EPS_PCT", -1);
    double f = kUnspentEpsDefault;
    if (s_pct >= 0) { f = s_pct / 100.0; }
    else if (duel_name != nullptr)
    {
        // The self-play calibration (NcKeepCond.h; logs/duel/ideas/worlds/implausible.py, set10 + set11 traces).
        static const struct { const char* name; double f; } kTable[] = {
            { "MidrangeBurnDuel", 0.04 }, { "StompyDuel", 0.16 }, { "EnchantedEveningDuel", 0.27 },
            { "CycloneDuel", 0.61 }, { "MerfolkDuel", 0.70 },
        };
        for (const auto& e : kTable) { if (std::strcmp(e.name, duel_name) == 0) { f = e.f; break; } }
    }
    return std::max(kUnspentEpsFloor, std::min(1.0, f));
}

void Install(bool nc, bool nc_known)
{
    const bool kc = nc && nc_known && KeepCondFlag();
    const bool lm = nc && nc_known && LandMissFlag();
    const bool un = nc && nc_known && UnspentFlag();
    t_keepcond = kc;
    t_landmiss = lm;
    t_unspent = un;
    duelhook::t_track_keep = kc || lm || un;
    duelhook::t_track_unspent = un;
    duelhook::t_reveal_fix = nc && RevealFixFlag();
}

namespace
{
std::mutex g_census_mx;
Census g_census;
bool TraceOn() { static const bool v = EnvOn("MTG_DUEL_NC_KEEPCOND_TRACE", false); return v; }   // DIAGNOSTIC
struct CensusPrinter
{
    ~CensusPrinter()
    {
        if (!TraceOn() || g_census.calls == 0) { return; }
        const Census& c = g_census;
        std::fprintf(stderr,
                     "[nckeep-census] calls=%lld conditioned=%lld cache_hits=%lld trials=%lld mean_ess=%.1f "
                     "mean_keep_rate=%.3f fallback: flags=%lld noevidence=%lld player=%lld unstamped=%lld negative=%lld "
                     "infeasible=%lld zero=%lld\n",
                     c.calls, c.conditioned, c.cache_hits, c.trials,
                     c.conditioned ? c.ess_sum / static_cast<double>(c.conditioned) : 0.0,
                     c.conditioned ? c.keep_rate_sum / static_cast<double>(c.conditioned) : 0.0,
                     c.fb_flags, c.fb_noevidence, c.fb_player, c.fb_unstamped, c.fb_negative, c.fb_infeasible, c.fb_zero);
    }
};
CensusPrinter g_census_printer;

template <class F> void Count(F&& f) { const std::lock_guard<std::mutex> lk(g_census_mx); f(g_census); }

double LogChoose(int n, int k)
{
    if (k < 0 || n < 0 || k > n) { return -INFINITY; }
    return std::lgamma(n + 1.0) - std::lgamma(k + 1.0) - std::lgamma(n - k + 1.0);
}

std::uint64_t Mix(std::uint64_t h, std::uint64_t v)
{
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    h *= 0x100000001b3ull;
    return h ^ (h >> 29);
}

bool IsLandCard(const Card& c)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr ? d->card.IsLand() : c.IsLand();
}
// idea-worlds A: a card p could have cast with `unspent` mana at sorcery speed (NcKeepCond.h UnspentImplausible).
bool UnspentCard(const Card& c, int unspent)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    const Card& k = d != nullptr ? d->card : c;
    return UnspentImplausible(k.IsLand(), k.IsInstant() || k.HasKeyword(Keyword::Flash), k.m_mana_cost.ManaValue(), unspent);
}

// One trial: a complete hidden hand (indices into the pool) and its importance weight.
struct Trial { double w = 0.0; bool kept = true; std::vector<std::size_t> hand; };
struct Cache
{
    std::uint64_t key = 0;
    bool valid = false;
    std::vector<Trial> trials;
    double total = 0.0;
    double u0 = 0.0;
};
thread_local Cache t_cache;
}   // namespace

Census CensusSnapshot() { const std::lock_guard<std::mutex> lk(g_census_mx); return g_census; }

const MulliganProfile* ProfileOf(const GameState& s)
{
    if (s.m_required_pieces == nullptr) { return nullptr; }
    // m_required_pieces is always &profile.required_pieces (AIEngine::HandleMulligan, the duel's AttachProfile, the
    // analyzer harnesses): step back by the member's offset, measured on a static instance (offsetof is not portable on a
    // non-standard-layout type).
    static const MulliganProfile probe{};
    static const std::ptrdiff_t off = reinterpret_cast<const char*>(&probe.required_pieces)
                                    - reinterpret_cast<const char*>(&probe);
    return reinterpret_cast<const MulliganProfile*>(reinterpret_cast<const char*>(s.m_required_pieces) - off);
}

bool ModelKeeps(const GameState& s, const MulliganProfile* prof, const std::vector<Card>& hand, int mulls, bool on_play)
{
    if (mulls >= 7) { return true; }
    const KeepGuard floor = ResolveProvider(s).KeepFloor(hand, mulls, on_play);
    if (floor == KeepGuard::ForceKeep) { return true; }
    if (floor == KeepGuard::ForceMulligan) { return false; }
    if (prof == nullptr) { return true; }
    if (static_cast<int>(hand.size()) <= prof->stop_at) { return true; }
    return AIEngine::KeepHandWith(*prof, hand, mulls, on_play);
}

bool ConditionedHand(const GameState& s, int player, const std::vector<Card>& pool, const std::vector<Card>& known_hand,
                     int unstamped, std::size_t hu, std::uint64_t seed, int sample, std::vector<std::size_t>& hand_idx)
{
    const bool trace = TraceOn();
    if (trace) { Count([](Census& c) { ++c.calls; }); }
    if (!t_keepcond && !t_landmiss && !t_unspent) { if (trace) { Count([](Census& c) { ++c.fb_flags; }); } return false; }
    if (player != 0) { if (trace) { Count([](Census& c) { ++c.fb_player; }); } return false; }
    const Player& p = s.players[static_cast<std::size_t>(player)];
    if ((p.nc_keep_info & 0x80u) == 0) { if (trace) { Count([](Census& c) { ++c.fb_noevidence; }); } return false; }
    if (unstamped > 0) { if (trace) { Count([](Census& c) { ++c.fb_unstamped; }); } return false; }
    if (hu == 0) { return false; }
    const int mulls = p.nc_keep_info & 0x0F;
    const bool on_play = (p.nc_keep_info & 0x40u) != 0;
    const int n_open = std::max(0, 7 - mulls);
    const int d = p.nc_priv_draws;
    if (n_open == 0 || p.nc_priv_draws >= 255) { if (trace) { Count([](Census& c) { ++c.fb_infeasible; }); } return false; }

    // M: the cards that came out of p's hand into a public zone (Card::m_priv_hand) and the known hand cards that entered
    // it privately; f: those whose identity is hidden (a face-down cast), counted as private exits.
    std::vector<const Card*> M;
    int f = 0;
    auto add = [&](const Card& c)
    {
        if (!c.m_priv_hand || c.m_number >= GameState::kDuelProjectionBase) { return; }
        const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
        if (def != nullptr && !def->params.face_down_real_name.empty() && !c.m_public_known) { ++f; return; }
        if (c.m_name.str() == "Face-down creature") { ++f; return; }
        M.push_back(&c);
    };
    for (const Permanent& pm : s.battlefield) { if (pm.owner_index == player && !pm.is_token) { add(pm.card); } }
    for (const Card& c : p.graveyard) { add(c); }
    for (const Card& c : s.exile) { add(c); }
    for (const StackEntry& e : s.stack)
    { if (e.controller_index == player && e.type == StackEntry::EntryType::Spell) { add(e.source); } }
    for (const Card& c : known_hand) { add(c); }
    // M IS A SET: ITS ORDER IS THE CARD NUMBER, NOT THE ZONE SCAN (s8fix-eefov item 1; MTG_DUEL_NC_KEEPCOND_SORTED, DEFAULT
    // ON, =0 restores the zone-scan order). The posterior reads M only as a set, but the cache key and the trials' draws
    // (`mi`) read it in order, and the scan order follows the ZONE each card is in. So a window candidate that moves a
    // stamped card between public zones (Force of Vigor destroying a land played from hand: battlefield -> graveyard) drew
    // a DIFFERENT hidden hand on the same determinisation seed as pass. Common random numbers broke exactly between the
    // candidates being compared. S8__EE__Cyclone__01 r5 seq 72 (MTG_FOV_DUMP): in every determinisation the leaves that
    // destroyed Cascade Bluffs or a Mountain (stamped) carried another hand than pass, the one that destroyed the fetched
    // Steam Vents (unstamped) the same hand. The window picked FoV-on-two-lands by ONE determinisation's outcome
    // (6 -> 7), a det in which pass's hand walked into Emrakul and the lands lines' hands did not. Sorting makes the trial
    // set a function of the evidence set alone: the same distribution, now paired across candidates (sound).
    static const bool s_sorted = EnvOn("MTG_DUEL_NC_KEEPCOND_SORTED", true);
    if (s_sorted)
    {
        std::sort(M.begin(), M.end(), [](const Card* a, const Card* b) { return a->m_number < b->m_number; });
    }
    const int m = static_cast<int>(M.size());
    const int P = static_cast<int>(pool.size());
    const int H = static_cast<int>(hu);
    const int extra = n_open + d - m - H;   // f face-down exits + put-backs; < 0 = bookkeeping inconsistent
    if (extra < f || extra < 0) { if (trace) { Count([](Census& c) { ++c.fb_negative; }); } return false; }

    // THE CACHE: the trial set depends on everything above but not on `sample` (every joint sample of one decision, and
    // every candidate of a window scored on the same determinisation seed, reuse it).
    std::uint64_t key = Mix(seed, 0x4E434B45ull);
    key = Mix(key, static_cast<std::uint64_t>(p.nc_keep_info) | (static_cast<std::uint64_t>(d) << 8)
                   | (static_cast<std::uint64_t>(p.nc_landmiss) << 16) | (static_cast<std::uint64_t>(H) << 24)
                   | (static_cast<std::uint64_t>(t_keepcond) << 40) | (static_cast<std::uint64_t>(t_landmiss) << 41));
    if (t_unspent) { key = Mix(key, 0x554E5350ull ^ (static_cast<std::uint64_t>(p.nc_unspent) << 32)); }   // idea-worlds A
    key = Mix(key, reinterpret_cast<std::uintptr_t>(s.m_required_pieces));
    key = Mix(key, reinterpret_cast<std::uintptr_t>(s.m_provider));
    for (const Card& c : pool) { key = Mix(key, static_cast<std::uint64_t>(c.m_number)); }
    key = Mix(key, 0xFFFFull);
    for (const Card* c : M) { key = Mix(key, static_cast<std::uint64_t>(c->m_number)); }
    Cache& cache = t_cache;
    if (!(cache.valid && cache.key == key))
    {
        cache.valid = false;
        cache.trials.clear();
        cache.total = 0.0;
        // The proposal over j = |S intersect M| (S = the opening 7): the exact keep-free posterior of the count,
        // C(m,j) C(P,7-j) L(j), with L(j) = C(P - n_open + j, d - m + j) the probability that the d private draws hold the
        // m - j cards of M outside the kept hand and nothing else public (the kept hand = S when n_open = 7; for a
        // mulligan the trial's weight corrects L at j_S to L at the kept part's j_O).
        const int j_lo = std::max(0, m - d);
        const int j_hi = std::min(m, 7);
        std::vector<double> lq;
        double lmax = -INFINITY;
        for (int j = j_lo; j <= j_hi; ++j)
        {
            const double v = LogChoose(m, j) + LogChoose(P, 7 - j) + LogChoose(P - n_open + j, d - m + j);
            lq.push_back(v);
            lmax = std::max(lmax, v);
        }
        if (!(lmax > -INFINITY)) { if (trace) { Count([](Census& c) { ++c.fb_infeasible; }); } return false; }
        std::vector<double> qcdf;
        double qsum = 0.0;
        for (double v : lq) { qsum += std::exp(v - lmax); qcdf.push_back(qsum); }

        const MulliganProfile* prof = ProfileOf(s);
        const bool table_bottom = prof != nullptr && prof->HasExhaustiveKeep() && prof->exhaustive_keep->bottoming_enabled;
        const int T = std::max(16, EnvInt("MTG_DUEL_NC_KEEPCOND_TRIALS", kDefaultTrials));
        const int land_dt = (t_landmiss && p.nc_landmiss > 0) ? p.nc_landmiss - 1 : -1;
        // idea-worlds A: the unspent-mana evidence (Player::nc_unspent) -- the draw count then, the mana then, the factor.
        int un_dt = -1, un_u = 0;
        if (t_unspent) { UnpackUnspent(p.nc_unspent, un_dt, un_u); }
        const double un_f = un_dt >= 0 ? UnspentFactorFor(ResolveProvider(s).DuelName()) : 1.0;
        std::mt19937_64 rng(Mix(seed, 0x4B454550434F4E44ull));
        std::uniform_real_distribution<double> U(0.0, 1.0);
        cache.u0 = U(rng);
        std::vector<int> mi(static_cast<std::size_t>(m)), pi(static_cast<std::size_t>(P));
        for (int i = 0; i < m; ++i) { mi[static_cast<std::size_t>(i)] = i; }
        for (int i = 0; i < P; ++i) { pi[static_cast<std::size_t>(i)] = i; }
        std::vector<Card> hand7;
        std::vector<std::string> names;
        std::vector<char> in_o(static_cast<std::size_t>(P), 0), in_c(static_cast<std::size_t>(P), 0);
        int kept_n = 0;
        cache.trials.reserve(static_cast<std::size_t>(T));
        for (int t = 0; t < T; ++t)
        {
            // 1. j, then S: j cards of M and 7 - j of the pool (partial Fisher-Yates on persistent index arrays).
            const double uq = U(rng) * qsum;
            int jj = 0;
            while (jj + 1 < static_cast<int>(qcdf.size()) && qcdf[static_cast<std::size_t>(jj)] < uq) { ++jj; }
            const int j = j_lo + jj;
            for (int a = 0; a < j; ++a)
            {
                const int b = a + static_cast<int>(rng() % static_cast<std::uint64_t>(m - a));
                std::swap(mi[static_cast<std::size_t>(a)], mi[static_cast<std::size_t>(b)]);
            }
            for (int a = 0; a < 7 - j; ++a)
            {
                const int b = a + static_cast<int>(rng() % static_cast<std::uint64_t>(P - a));
                std::swap(pi[static_cast<std::size_t>(a)], pi[static_cast<std::size_t>(b)]);
            }
            // S in a random order (the real hand order is the draw order): -1 - i = M[i], i >= 0 = pool[i].
            std::vector<int> S;
            for (int a = 0; a < j; ++a) { S.push_back(-1 - mi[static_cast<std::size_t>(a)]); }
            for (int a = 0; a < 7 - j; ++a) { S.push_back(pi[static_cast<std::size_t>(a)]); }
            for (std::size_t a = S.size(); a > 1; --a) { std::swap(S[a - 1], S[static_cast<std::size_t>(rng() % a)]); }
            auto card_of = [&](int e) -> const Card& { return e < 0 ? *M[static_cast<std::size_t>(-1 - e)] : pool[static_cast<std::size_t>(e)]; };
            double w = 1.0;
            // 2. The keep: p's own policy on the 7 (soft).
            bool kept = true;
            if (t_keepcond)
            {
                hand7.clear();
                for (int e : S) { hand7.push_back(card_of(e)); }
                kept = ModelKeeps(s, prof, hand7, mulls, on_play);
                if (!kept) { w *= kKeepEps; }
            }
            if (kept) { ++kept_n; }
            // 3. The bottom (mulligans only): p's bottoming table's kept sub-composition, else a uniform kept subset.
            std::vector<int> O;
            if (mulls > 0)
            {
                std::vector<int> target;
                bool tabled = false;
                if (table_bottom && t_keepcond)
                {
                    names.clear();
                    for (int e : S) { names.push_back(card_of(e).m_name.str()); }
                    tabled = prof->exhaustive_keep->DecideBottom(names, mulls, on_play, target);
                }
                if (tabled)
                {
                    const auto& n2b = prof->exhaustive_keep->name_to_bucket;
                    std::vector<int> have(target.size(), 0);
                    // AIEngine::BottomCards bottoms the FIRST hand card of an over-target bucket: the kept ones are the last.
                    for (std::size_t a = S.size(); a-- > 0;)
                    {
                        const auto it = n2b.find(card_of(S[a]).m_name.str());
                        if (it == n2b.end()) { continue; }
                        const std::size_t bkt = static_cast<std::size_t>(it->second);
                        if (bkt < target.size() && have[bkt] < target[bkt]) { ++have[bkt]; O.push_back(S[a]); }
                    }
                    if (static_cast<int>(O.size()) != n_open) { O.clear(); tabled = false; }
                }
                if (!tabled) { O.assign(S.begin(), S.begin() + n_open); }
                for (int e : S)
                {
                    if (e >= 0 || std::find(O.begin(), O.end(), e) != O.end()) { continue; }
                    w *= kBottomEps;   // a bottomed card that p has since played: possible only after a shuffle
                    break;
                }
            }
            else { O = S; }
            int j_o = 0;
            for (int e : O) { if (e < 0) { ++j_o; } }
            if (mulls > 0)
            {
                const double lo = LogChoose(P - n_open + j_o, d - m + j_o);
                const double ls = LogChoose(P - n_open + j, d - m + j);
                if (!(lo > -INFINITY)) { continue; }
                w *= std::exp(lo - ls);
            }
            // 4. The hidden draws: d - (m - j_o) of the pool outside O, uniformly; C = (O in the pool) + those draws.
            std::fill(in_o.begin(), in_o.end(), 0);
            std::fill(in_c.begin(), in_c.end(), 0);
            std::vector<std::size_t> C;
            for (int e : O) { if (e >= 0) { in_o[static_cast<std::size_t>(e)] = 1; C.push_back(static_cast<std::size_t>(e)); } }
            const std::size_t n_old = C.size();
            const int dh = d - (m - j_o);
            int free_n = 0;
            for (int i = 0; i < P; ++i) { if (!in_o[static_cast<std::size_t>(i)]) { ++free_n; } }
            if (dh < 0 || dh > free_n) { continue; }
            for (int a = 0; a < dh; ++a)
            {
                std::size_t r;
                do { r = static_cast<std::size_t>(rng() % static_cast<std::uint64_t>(P)); } while (in_o[r] || in_c[r]);
                in_c[r] = 1;
                C.push_back(r);
            }
            // The draw order (LANDMISS): the d draws are the m - j_o public ones and the dh hidden ones in a random order;
            // a hidden draw is OLD (in hand at the latest missed drop) when its slot is below that turn's draw count.
            std::vector<char> old(C.size(), 0);
            std::vector<char> old_u;   // idea-worlds A: in hand at the latest unspent-mana turn end (same draw order)
            for (std::size_t a = 0; a < n_old; ++a) { old[a] = 1; }
            if (un_dt >= 0) { old_u.assign(C.size(), 0); for (std::size_t a = 0; a < n_old; ++a) { old_u[a] = 1; } }
            if ((land_dt >= 0 || un_dt >= 0) && d > 0)
            {
                // ONE draw order serves both evidence kinds. With LANDMISS alone this is the same rng sequence as before
                // (the draw order is consumed only when an evidence threshold exists), so the flag-off trial set is unchanged.
                std::vector<int> slots(static_cast<std::size_t>(d));
                for (int a = 0; a < d; ++a) { slots[static_cast<std::size_t>(a)] = a; }
                for (int a = 0; a < dh; ++a)
                {
                    const int b = a + static_cast<int>(rng() % static_cast<std::uint64_t>(d - a));
                    std::swap(slots[static_cast<std::size_t>(a)], slots[static_cast<std::size_t>(b)]);
                    const int sl = slots[static_cast<std::size_t>(a)];
                    old[n_old + static_cast<std::size_t>(a)] = (land_dt >= 0 && sl < land_dt) ? 1 : 0;
                    if (un_dt >= 0) { old_u[n_old + static_cast<std::size_t>(a)] = sl < un_dt ? 1 : 0; }
                }
            }
            // 5. The hidden hand: hu of C (the rest were put back or cast face down).
            std::vector<std::size_t> order(C.size());
            for (std::size_t a = 0; a < C.size(); ++a) { order[a] = a; }
            for (std::size_t a = 0; a < static_cast<std::size_t>(H) && a < order.size(); ++a)
            {
                const std::size_t b = a + static_cast<std::size_t>(rng() % static_cast<std::uint64_t>(order.size() - a));
                std::swap(order[a], order[b]);
            }
            if (order.size() < static_cast<std::size_t>(H)) { continue; }
            Trial tr;
            tr.kept = kept;
            bool old_land = false, old_castable = false;
            for (std::size_t a = 0; a < static_cast<std::size_t>(H); ++a)
            {
                const std::size_t ci = order[a];
                tr.hand.push_back(C[ci]);
                if (land_dt >= 0 && old[ci] && IsLandCard(pool[C[ci]])) { old_land = true; }
                if (un_dt >= 0 && old_u[ci] && UnspentCard(pool[C[ci]], un_u)) { old_castable = true; }
            }
            if (old_land) { w *= kLandMissEps; }
            if (old_castable) { w *= un_f; }   // idea-worlds A: once per hand (the calibration is per hand)
            tr.w = w;
            cache.total += w;
            cache.trials.push_back(std::move(tr));
        }
        if (!(cache.total > 0.0)) { if (trace) { Count([](Census& c) { ++c.fb_zero; }); } return false; }
        cache.key = key;
        cache.valid = true;
        if (trace)
        {
            double w2 = 0.0;
            for (const Trial& tr : cache.trials) { w2 += tr.w * tr.w; }
            const double ess = cache.total * cache.total / std::max(w2, 1e-300);
            const double kr = static_cast<double>(kept_n) / static_cast<double>(T);
            Count([&](Census& c) { c.trials += T; c.ess_sum += ess; c.keep_rate_sum += kr; });
        }
    }
    else if (trace) { Count([](Census& c) { ++c.cache_hits; }); }

    // Sample k: the trial at low-discrepancy point k of the weight CDF (golden-ratio sequence from a seeded start), so the
    // K joint samples spread over the posterior for any K.
    double u = cache.u0 + 0.6180339887498949 * static_cast<double>(sample);
    u -= std::floor(u);
    const double target = u * cache.total;
    double acc = 0.0;
    std::size_t pick = cache.trials.size() - 1;
    for (std::size_t t = 0; t < cache.trials.size(); ++t)
    {
        acc += cache.trials[t].w;
        if (acc > target) { pick = t; break; }
    }
    hand_idx = cache.trials[pick].hand;
    if (trace)
    {
        Count([](Census& c) { ++c.conditioned; });
        std::string hn;
        for (std::size_t i : hand_idx) { hn += (hn.empty() ? "" : ", ") + pool[i].m_name.str(); }
        std::fprintf(stderr, "[nckeep] job=%s turn=%d seed=%llu sample=%d mulls=%d play=%d d=%d m=%d extra=%d hu=%d kept=%d hand=[%s]\n",
                     heurarm::t_job_name != nullptr ? heurarm::t_job_name : "-", s.turn_number, static_cast<unsigned long long>(seed), sample, mulls, on_play ? 1 : 0, d, m, extra, H,
                     cache.trials[pick].kept ? 1 : 0, hn.c_str());
    }
    return true;
}
}   // namespace nckeep
