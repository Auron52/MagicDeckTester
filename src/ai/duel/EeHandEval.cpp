#include "EeHandEval.h"
#include "OpponentProfile.h"
#include "../../cards/CardDatabase.h"
#include "../../core/GameState.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <random>

// Enchanted Evening duel hand evaluator: see EeHandEval.h. KEEP THIS IN STEP with scripts/duel_ee_handeval_offline.py
// (the same constants, the same order of rules); test/unit/test_duel_ee_handeval.cpp pins fixed hands.

namespace eehand
{
namespace
{
// One hand card's static features (looked up once per name).
enum class Kind { Land, Accel, Presence, Grove, Opal, Exploration, Evening, Wave, Tutor, ORing, FoV, Verse, Other };
struct Feat
{
    std::string name;
    Kind kind = Kind::Other;
    int wpips = 0;          // white pips, hybrid W/x counted (Enchanted Evening {W/U}{W/U} = 2)
    bool wland = false;     // a land that makes W (a fetch that can find one counts: produces lists W)
    bool host = false;      // a land that is, or fetches, a Forest (Utopia Sprawl's host)
    int land_rank = 6;      // land preference, best first (kLandRank)
    bool sprawl = false;    // Utopia Sprawl (needs a Forest host; may make W)
};

const char* const kLandRank[] = { "Temple Garden", "Windswept Heath", "Wooded Foothills", "Forest", "Plains",
                                  "Sunpetal Grove" };

Feat MakeFeat(const Card& c)
{
    Feat f;
    f.name = c.m_name.str();
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    const bool land = d != nullptr ? d->card.IsLand() : c.IsLand();
    if (land)
    {
        f.kind = Kind::Land;
        if (d != nullptr)
        {
            f.wland = std::find(d->params.produces.begin(), d->params.produces.end(), Color::White) != d->params.produces.end();
            for (const std::string& sub : d->card.m_subtypes) { if (sub == "Forest") { f.host = true; } }
            for (const std::string& ft : d->params.fetch_land_types) { if (ft == "Forest") { f.host = true; } }
        }
        for (int r = 0; r < 6; ++r) { if (f.name == kLandRank[r]) { f.land_rank = r; } }
        return f;
    }
    static const std::map<std::string, std::pair<Kind, int>> kOwn = {
        { "Utopia Sprawl", { Kind::Accel, 0 } },        { "Wild Growth", { Kind::Accel, 0 } },
        { "Enchantress's Presence", { Kind::Presence, 0 } }, { "Sterling Grove", { Kind::Grove, 1 } },
        { "Opalescence", { Kind::Opal, 2 } },            { "Exploration", { Kind::Exploration, 0 } },
        { "Enchanted Evening", { Kind::Evening, 2 } },   { "Parallax Wave", { Kind::Wave, 2 } },
        { "Idyllic Tutor", { Kind::Tutor, 1 } },         { "Oblivion Ring", { Kind::ORing, 1 } },
        { "Force of Vigor", { Kind::FoV, 0 } },          { "Calming Verse", { Kind::Verse, 0 } },
    };
    auto it = kOwn.find(f.name);
    if (it != kOwn.end()) { f.kind = it->second.first; f.wpips = it->second.second; }
    else if (d != nullptr) { f.wpips = d->card.m_mana_cost.white; }
    f.sprawl = f.name == "Utopia Sprawl";
    return f;
}

const Feat& FeatOf(const Card& c)
{
    // Process-wide, append-only (names are a closed set per run); a mutex guards the insert.
    static std::mutex mx;
    static std::map<std::string, std::unique_ptr<Feat>> cache;
    const std::string n = c.m_name.str();
    std::lock_guard<std::mutex> lk(mx);
    auto it = cache.find(n);
    if (it == cache.end()) { it = cache.emplace(n, std::make_unique<Feat>(MakeFeat(c))).first; }
    return *it->second;
}

constexpr double kLandU[] = { 1.0, 1.0, 1.0, 0.75, 0.35 };   // land #1..#5, then 0.1
constexpr double kAccelU[] = { 0.9, 0.55 };                  // accel #1, #2, then 0.2
double CopyU(Kind k, int copy)
{
    static const double kPresence[] = { 0.85, 0.45, 0.2 }, kGrove[] = { 0.7, 0.35, 0.15 }, kOpal[] = { 1.0, 0.5, 0.15 },
                        kExpl[] = { 0.25, 0.1, 0.1 }, kEve[] = { 0.45, 0.1, 0.1 };
    const int i = std::min(copy, 2);
    switch (k)
    {
        case Kind::Presence: return kPresence[i];
        case Kind::Grove: return kGrove[i];
        case Kind::Opal: return kOpal[i];
        case Kind::Exploration: return kExpl[i];
        case Kind::Evening: return kEve[i];
        default: return 0.3;
    }
}

// The evaluator on features: `hand` are the hand cards, `board` the own permanents already in play.
double ValueOf(const std::vector<const Feat*>& hand, const std::vector<const Feat*>& board, bool on_play,
               const OppTerms& t, std::vector<double>* uo)
{
    const int n = static_cast<int>(hand.size());
    std::vector<double> u(static_cast<std::size_t>(n), 0.0);
    int board_lands = 0, board_accel = 0, wsrc = 0;
    bool host = false, board_sprawl = false;
    std::map<Kind, int> cnt;
    int opal = 0, wave = 0;
    bool evening = false, verse_in_hand = false;
    for (const Feat* f : board)
    {
        if (f->kind == Kind::Land) { ++board_lands; host |= f->host; wsrc += f->wland ? 1 : 0; continue; }
        if (f->kind == Kind::Accel) { ++board_accel; board_sprawl |= f->sprawl; continue; }
        ++cnt[f->kind];
        opal += f->kind == Kind::Opal; wave += f->kind == Kind::Wave; evening |= f->kind == Kind::Evening;
    }
    std::vector<int> lands, acc;
    for (int i = 0; i < n; ++i)
    {
        const Feat* f = hand[static_cast<std::size_t>(i)];
        if (f->kind == Kind::Land) { lands.push_back(i); host |= f->host; wsrc += f->wland ? 1 : 0; }
        else if (f->kind == Kind::Accel) { acc.push_back(i); }
        else
        {
            opal += f->kind == Kind::Opal; wave += f->kind == Kind::Wave; evening |= f->kind == Kind::Evening;
            verse_in_hand |= f->kind == Kind::Verse;
        }
    }
    std::stable_sort(lands.begin(), lands.end(), [&](int a, int b)
    { return hand[static_cast<std::size_t>(a)]->land_rank < hand[static_cast<std::size_t>(b)]->land_rank; });
    for (std::size_t k = 0; k < lands.size(); ++k)
    {
        const std::size_t pos = k + static_cast<std::size_t>(board_lands);
        u[static_cast<std::size_t>(lands[k])] = pos < 5 ? kLandU[pos] : 0.1;
    }
    const int L = board_lands + static_cast<int>(lands.size());
    std::stable_sort(acc.begin(), acc.end(), [&](int a, int b)
    {
        auto key = [&](int i) { return (hand[static_cast<std::size_t>(i)]->sprawl && host) ? 0 : 1; };
        return key(a) < key(b);
    });
    bool hand_sprawl_hosted = false;
    for (std::size_t k = 0; k < acc.size(); ++k)
    {
        const std::size_t pos = k + static_cast<std::size_t>(board_accel);
        double base = pos < 2 ? kAccelU[pos] : 0.2;
        const Feat* f = hand[static_cast<std::size_t>(acc[k])];
        if (f->sprawl && !host) { base -= 0.3; }
        if (f->sprawl && host) { hand_sprawl_hosted = true; }
        u[static_cast<std::size_t>(acc[k])] = base;
    }
    const int A = board_accel + static_cast<int>(acc.size());
    if (hand_sprawl_hosted || board_sprawl) { ++wsrc; }   // Sprawl names W
    // The Evening + Calming Verse wipe needs 5 mana: its bonus counts only with a realistic route there (set6
    // EE-Stompy seq 3: a two-fetch hand is far from 5 mana, so the pair is two slow cards).
    const bool reach5 = L + A >= 4;

    int tut_k = 0;
    for (int i = 0; i < n; ++i)
    {
        const Feat* f = hand[static_cast<std::size_t>(i)];
        if (f->kind == Kind::Land || f->kind == Kind::Accel) { continue; }
        const int k = cnt[f->kind]++;
        double x = 0.3;
        switch (f->kind)
        {
            case Kind::Presence: case Kind::Grove: case Kind::Opal: case Kind::Exploration: case Kind::Evening:
                x = CopyU(f->kind, k); break;
            case Kind::Wave: { const double w[] = { 0.85 + 0.25 * t.wave, 0.45, 0.15 }; x = w[std::min(k, 2)]; break; }
            case Kind::Tutor:
                x = tut_k == 0 ? ((opal > 0) != (wave > 0) ? 0.85 : (opal == 0 ? 0.7 : 0.5)) : 0.4;
                ++tut_k;
                break;
            case Kind::ORing: x = (0.3 + 0.6 * t.oring) * (k == 0 ? 1.0 : 0.5); break;
            case Kind::FoV: x = (0.25 + 0.6 * t.fov) * (k == 0 ? 1.0 : 0.5); break;
            case Kind::Verse: x = (0.15 + 0.6 * t.verse + (evening && reach5 ? 0.25 : 0.0)) * (k == 0 ? 1.0 : 0.3); break;
            default: x = 0.3; break;
        }
        if (f->kind == Kind::Evening && k == 0 && verse_in_hand && reach5) { x += 0.2; }
        if (f->wpips > 0 && wsrc == 0) { x *= 0.5; }
        else if (f->wpips >= 2 && wsrc == 1) { x *= 0.85; }
        u[static_cast<std::size_t>(i)] = x;
    }
    if (L < 3)
    {
        const double a = A > 0 ? 1.0 : 0.0;
        double fct = L == 0 ? 0.05 : L == 1 ? 0.35 + 0.15 * a + (on_play ? 0.0 : 0.1)
                                            : 0.85 + 0.15 * a + (on_play ? 0.0 : 0.05);
        fct = std::min(1.0, fct);
        for (int i = 0; i < n; ++i)
        { if (hand[static_cast<std::size_t>(i)]->kind != Kind::Land) { u[static_cast<std::size_t>(i)] *= fct; } }
    }
    double v = 0.0;
    for (double x : u) { v += x; }
    if (opal > 0 && wave > 0) { v += 0.4 * (L >= 2 ? 1.0 : 0.5); }
    if (uo != nullptr) { *uo = std::move(u); }
    return v;
}

std::vector<const Feat*> Feats(const std::vector<Card>& cs)
{
    std::vector<const Feat*> out;
    out.reserve(cs.size());
    for (const Card& c : cs) { out.push_back(&FeatOf(c)); }
    return out;
}

// Best k-subset over features (lexicographic combinations, strict improvement), as hand indices.
std::vector<int> BestKeepF(const std::vector<const Feat*>& hand, int k, bool on_play, const OppTerms& t, double* value)
{
    const int n = static_cast<int>(hand.size());
    std::vector<int> best, idx(static_cast<std::size_t>(std::max(0, k)));
    double best_v = -1e300;
    if (k <= 0 || k > n)
    {
        if (k > n) { best.resize(static_cast<std::size_t>(n)); for (int i = 0; i < n; ++i) { best[static_cast<std::size_t>(i)] = i; } }
        if (value != nullptr) { *value = ValueOf(k > n ? hand : std::vector<const Feat*>{}, {}, on_play, t, nullptr); }
        return best;
    }
    for (int i = 0; i < k; ++i) { idx[static_cast<std::size_t>(i)] = i; }
    std::vector<const Feat*> sub(static_cast<std::size_t>(k));
    while (true)
    {
        for (int i = 0; i < k; ++i) { sub[static_cast<std::size_t>(i)] = hand[static_cast<std::size_t>(idx[static_cast<std::size_t>(i)])]; }
        const double v = ValueOf(sub, {}, on_play, t, nullptr);
        if (v > best_v + 1e-9) { best_v = v; best = idx; }
        int i = k - 1;
        while (i >= 0 && idx[static_cast<std::size_t>(i)] == n - k + i) { --i; }
        if (i < 0) { break; }
        ++idx[static_cast<std::size_t>(i)];
        for (int j = i + 1; j < k; ++j) { idx[static_cast<std::size_t>(j)] = idx[static_cast<std::size_t>(j - 1)] + 1; }
    }
    if (value != nullptr) { *value = best_v; }
    return best;
}

int TieRank(const std::string& name)
{
    const std::vector<std::string>& lad = TieLadder();
    for (std::size_t i = 0; i < lad.size(); ++i) { if (lad[i] == name) { return static_cast<int>(i); } }
    return -1;   // a card the ladder does not name sheds first among equals
}
}  // namespace

// ---- the general opponent term ----------------------------------------------------------------------------------
unsigned AnswerHitsOf(const CardParams& p)
{
    unsigned h = 0;
    if (p.etb_exile_nonland_until_leaves) { h |= kHitCreature | kHitArtifact | kHitEnchantment | kHitPlaneswalker; }
    if (p.fade_exile_target_creature) { h |= kHitCreature; }
    if (p.destroy_up_to_artifacts_enchantments > 0) { h |= kHitArtifact | kHitEnchantment; }
    if (p.destroy_opp_enchantments_then_own_if_untapped_land) { h |= kHitEnchantment; }
    return h;
}

double AnswerDensity(const duelprov::OpponentProfile& opp, unsigned hits)
{
    if (hits == 0) { return 0.0; }
    double d = 0.0;
    for (const auto& [name, copies] : opp.decklist)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        if (def == nullptr || def->card.IsLand()) { continue; }
        const bool cr = def->card.IsCreature(), ar = def->card.HasType(CardType::Artifact),
                   en = def->card.IsEnchantment(), pw = def->card.HasType(CardType::Planeswalker);
        const bool hit = (cr && (hits & kHitCreature)) || (ar && (hits & kHitArtifact))
                      || (en && (hits & kHitEnchantment)) || (pw && (hits & kHitPlaneswalker));
        if (!hit) { continue; }
        const bool lock = std::find(opp.lock_piece_names.begin(), opp.lock_piece_names.end(), name)
                       != opp.lock_piece_names.end();
        const double w = lock ? 4.0 : (cr && (hits & kHitCreature)) ? 1.0 : pw ? 1.5 : 0.75;
        d += w * copies;
    }
    return std::min(1.0, d / kDensitySat);
}

bool OpposingTargetNow(const GameState& s, int me, unsigned hits)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == me) { continue; }
        const bool cr = p.card.IsCreature() || p.is_animated;
        if ((cr && (hits & kHitCreature)) || (p.card.HasType(CardType::Artifact) && (hits & kHitArtifact))
            || (p.card.IsEnchantment() && (hits & kHitEnchantment))
            || (p.card.HasType(CardType::Planeswalker) && (hits & kHitPlaneswalker)))
        { return true; }
    }
    return false;
}

namespace
{
unsigned HitsOfName(const char* name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    return d != nullptr ? AnswerHitsOf(d->params) : 0u;
}
}  // namespace

std::string OppTerms::Key() const
{
    char b[96];
    std::snprintf(b, sizeof b, "%.2f/%.2f/%.2f/%.2f", oring, wave, fov, verse);
    return b;
}

OppTerms TermsFor(const duelprov::OpponentProfile& opp)
{
    OppTerms t;
    t.oring = AnswerDensity(opp, HitsOfName("Oblivion Ring"));
    t.wave = AnswerDensity(opp, HitsOfName("Parallax Wave"));
    t.fov = AnswerDensity(opp, HitsOfName("Force of Vigor"));
    t.verse = AnswerDensity(opp, HitsOfName("Calming Verse"));
    return t;
}

OppTerms TermsNow(const duelprov::OpponentProfile& opp, const GameState& s, int me)
{
    OppTerms t = TermsFor(opp);
    if (OpposingTargetNow(s, me, HitsOfName("Oblivion Ring"))) { t.oring = 1.0; }
    if (OpposingTargetNow(s, me, HitsOfName("Parallax Wave"))) { t.wave = 1.0; }
    if (OpposingTargetNow(s, me, HitsOfName("Force of Vigor"))) { t.fov = 1.0; }
    if (OpposingTargetNow(s, me, HitsOfName("Calming Verse"))) { t.verse = 1.0; }
    return t;
}

// ---- the evaluator ----------------------------------------------------------------------------------------------
const std::vector<std::string>& TieLadder()
{
    static const std::vector<std::string> k = {
        "Exploration", "Calming Verse", "Enchanted Evening", "Force of Vigor", "Oblivion Ring", "Idyllic Tutor",
        "Wild Growth", "Utopia Sprawl", "Sterling Grove", "Enchantress's Presence", "Parallax Wave", "Opalescence",
        "Sunpetal Grove", "Plains", "Forest", "Wooded Foothills", "Windswept Heath", "Temple Garden" };
    return k;
}

double HandValue(const std::vector<Card>& hand, const std::vector<Card>& board, bool on_play, const OppTerms& t,
                 std::vector<double>* u)
{
    return ValueOf(Feats(hand), Feats(board), on_play, t, u);
}

std::vector<int> ShedOrder(const std::vector<Card>& hand, const std::vector<Card>& board, bool on_play,
                           const OppTerms& t)
{
    const std::vector<const Feat*> hf = Feats(hand), bf = Feats(board);
    std::vector<int> live;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    { if (!hand[static_cast<std::size_t>(i)].m_is_staged) { live.push_back(i); } }
    std::vector<int> out;
    while (!live.empty())
    {
        std::vector<const Feat*> cur;
        for (int i : live) { cur.push_back(hf[static_cast<std::size_t>(i)]); }
        const double v = ValueOf(cur, bf, on_play, t, nullptr);
        int best = -1;
        double best_loss = 0.0;
        int best_rank = 0;
        for (std::size_t j = 0; j < live.size(); ++j)
        {
            std::vector<const Feat*> rest;
            for (std::size_t q = 0; q < live.size(); ++q) { if (q != j) { rest.push_back(cur[q]); } }
            const double loss = v - ValueOf(rest, bf, on_play, t, nullptr);
            const int rank = TieRank(hf[static_cast<std::size_t>(live[j])]->name);
            if (best < 0 || loss < best_loss - 1e-9 || (loss <= best_loss + 1e-9 && rank < best_rank))
            { best = static_cast<int>(j); best_loss = loss; best_rank = rank; }
        }
        out.push_back(live[static_cast<std::size_t>(best)]);
        live.erase(live.begin() + best);
    }
    return out;
}

std::vector<int> BestKeep(const std::vector<Card>& hand, int k, bool on_play, const OppTerms& t, double* value)
{
    return BestKeepF(Feats(hand), k, on_play, t, value);
}

const MullTable& TableFor(const std::vector<Card>& deck, bool on_play, const OppTerms& t)
{
    std::vector<std::string> names;
    names.reserve(deck.size());
    for (const Card& c : deck) { names.push_back(c.m_name.str()); }
    std::sort(names.begin(), names.end());
    std::string key = std::string(on_play ? "P|" : "D|") + t.Key() + "|";
    for (const std::string& n : names) { key += n; key += ';'; }
    static std::mutex mx;
    static std::map<std::string, std::unique_ptr<MullTable>> cache;
    {
        std::lock_guard<std::mutex> lk(mx);
        auto it = cache.find(key);
        if (it != cache.end()) { return *it->second; }
    }
    // Deck in name order, so the table is a function of the composition only (never of the library order).
    std::vector<Card> sorted = deck;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Card& a, const Card& b) { return a.m_name.str() < b.m_name.str(); });
    const std::vector<const Feat*> df = Feats(sorted);
    const int N = static_cast<int>(df.size());
    auto tab = std::make_unique<MullTable>();
    if (N >= 7)
    {
        constexpr int kSamples = 4000;
        std::mt19937_64 rng(0xEE5EEDULL + (on_play ? 1ULL : 0ULL));
        std::vector<std::vector<const Feat*>> samples(kSamples);
        std::vector<int> idx(static_cast<std::size_t>(N));
        for (int s = 0; s < kSamples; ++s)
        {
            for (int i = 0; i < N; ++i) { idx[static_cast<std::size_t>(i)] = i; }
            for (int i = 0; i < 7; ++i)
            {
                std::uniform_int_distribution<int> pick(i, N - 1);
                std::swap(idx[static_cast<std::size_t>(i)], idx[static_cast<std::size_t>(pick(rng))]);
                samples[static_cast<std::size_t>(s)].push_back(df[static_cast<std::size_t>(idx[static_cast<std::size_t>(i)])]);
            }
        }
        const int floor_m = 7 - kKeepFloorCards;   // 3
        for (int m = floor_m; m >= 1; --m)
        {
            double tot = 0.0;
            for (const auto& h : samples)
            {
                double v = 0.0;
                BestKeepF(h, 7 - m, on_play, t, &v);
                v -= kMullCost * m;
                if (m < floor_m) { v = std::max(v, tab->W[m + 1]); }
                tot += v;
            }
            tab->W[m] = tot / kSamples;
        }
    }
    std::lock_guard<std::mutex> lk(mx);
    auto it = cache.emplace(key, std::move(tab)).first;   // a concurrent identical entry may exist: keep it
    return *it->second;
}

KeepGuard Decide(const std::vector<Card>& deck, const std::vector<Card>& dealt7, int mulligans, bool on_play,
                 const OppTerms& t)
{
    const int kept = static_cast<int>(dealt7.size()) - mulligans;
    if (kept <= kKeepFloorCards || mulligans + 1 > 7 - kKeepFloorCards) { return KeepGuard::ForceKeep; }
    const MullTable& tab = TableFor(deck, on_play, t);
    double v = 0.0;
    BestKeep(dealt7, kept, on_play, t, &v);
    return v - kMullCost * mulligans >= tab.W[mulligans + 1] - 1e-12 ? KeepGuard::ForceKeep : KeepGuard::ForceMulligan;
}
}  // namespace eehand
