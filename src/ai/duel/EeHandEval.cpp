#include "EeHandEval.h"
#include "BucketKeep.h"
#include "OpponentProfile.h"
#include "../../cards/CardDatabase.h"
#include "../../core/GameState.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>

// Enchanted Evening duel bucket hand policy: see EeHandEval.h. KEEP THIS IN STEP with scripts/duel_ee_handeval_offline.py
// (Model.assign / fill: the same constants, the same order of rules); test/unit/test_duel_ee_handeval.cpp pins fixed
// hands against it.

namespace eehand
{
namespace
{
enum class Kind { Land, WildGrowth, Sprawl, Evening, Opal, Wave, Idyllic, Grove, Presence, Exploration, ORing, FoV,
                  Verse, Other };
struct Feat
{
    std::string name;
    Kind kind = Kind::Other;
    bool land = false, wland = false, gland = false, host = false;
    int mv = 0, w = 0, g = 0;   // mana value; white pips (hybrid W/x counted, capped at 2); green pips
    int tie = -1;               // TieLadder position (-1 = not named: sheds first among equals)
};

int TieRank(const std::string& name)
{
    const std::vector<std::string>& lad = TieLadder();
    for (std::size_t i = 0; i < lad.size(); ++i) { if (lad[i] == name) { return static_cast<int>(i); } }
    return -1;
}

Feat MakeFeat(const Card& c)
{
    Feat f;
    f.name = c.m_name.str();
    f.tie = TieRank(f.name);
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    const Card& cc = d != nullptr ? d->card : c;
    f.land = cc.IsLand();
    if (f.land)
    {
        f.kind = Kind::Land;
        if (d != nullptr)
        {
            const auto& pr = d->params.produces;
            f.wland = std::find(pr.begin(), pr.end(), Color::White) != pr.end();
            f.gland = std::find(pr.begin(), pr.end(), Color::Green) != pr.end();
            for (const std::string& sub : d->card.m_subtypes) { if (sub == "Forest") { f.host = true; } }
            for (const std::string& ft : d->params.fetch_land_types) { if (ft == "Forest") { f.host = true; } }
        }
        return f;
    }
    f.mv = cc.m_mana_cost.ManaValue();
    f.w = std::min(2, cc.m_mana_cost.white);
    f.g = cc.m_mana_cost.green;
    static const std::map<std::string, Kind> kOwn = {
        { "Wild Growth", Kind::WildGrowth },   { "Utopia Sprawl", Kind::Sprawl },
        { "Enchanted Evening", Kind::Evening }, { "Opalescence", Kind::Opal },
        { "Parallax Wave", Kind::Wave },        { "Idyllic Tutor", Kind::Idyllic },
        { "Sterling Grove", Kind::Grove },      { "Enchantress's Presence", Kind::Presence },
        { "Exploration", Kind::Exploration },   { "Oblivion Ring", Kind::ORing },
        { "Force of Vigor", Kind::FoV },        { "Calming Verse", Kind::Verse },
    };
    auto it = kOwn.find(f.name);
    if (it != kOwn.end()) { f.kind = it->second; }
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

std::vector<const Feat*> Feats(const std::vector<Card>& cs)
{
    std::vector<const Feat*> out;
    out.reserve(cs.size());
    for (const Card& c : cs) { out.push_back(&FeatOf(c)); }
    return out;
}

using FV = std::vector<const Feat*>;
enum class Stand : unsigned char { Real, Tutor, Presence };
struct Slot { double v = kOffBucketValue; Stand kind = Stand::Real; };

int LockIdx(Kind k) { return k == Kind::Evening ? 0 : k == Kind::Opal ? 1 : k == Kind::Wave ? 2 : -1; }
constexpr Kind kLockKinds[3] = { Kind::Evening, Kind::Opal, Kind::Wave };   // tutor / Presence fill order (ruling 16)

bool IsInteraction(Kind k) { return k == Kind::ORing || k == Kind::Wave || k == Kind::FoV || k == Kind::Verse; }
InteractionClass ClassOfKind(Kind k)
{
    return (k == Kind::FoV || k == Kind::Verse) ? InteractionClass::TypeHate : InteractionClass::Removal;
}

// LOCKED (Evening + Opalescence ours): lands first, then non-green dead cards, then green cards beyond the pitch need,
// then spare Force of Vigor; one Force of Vigor plus its pitch card last. Values are ranks (shed only).
std::vector<Slot> AssignLocked(const FV& F)
{
    const int n = static_cast<int>(F.size());
    std::vector<Slot> out(static_cast<std::size_t>(n));
    std::vector<int> fov, green;
    for (int i = 0; i < n; ++i)
    {
        const Feat& f = *F[static_cast<std::size_t>(i)];
        out[static_cast<std::size_t>(i)].v = f.land ? 0.0 : 1.0;
        if (f.kind == Kind::FoV) { fov.push_back(i); }
        else if (!f.land && f.g > 0) { green.push_back(i); }
    }
    for (int i : green) { out[static_cast<std::size_t>(i)].v = 2.0; }
    if (!fov.empty())
    {
        out[static_cast<std::size_t>(fov[0])].v = 5.0;
        if (fov.size() > 1) { out[static_cast<std::size_t>(fov[1])].v = 4.0; }
        else if (!green.empty()) { out[static_cast<std::size_t>(green[0])].v = 4.0; }
        for (std::size_t j = 2; j < fov.size(); ++j) { out[static_cast<std::size_t>(fov[j])].v = 3.0; }
    }
    return out;
}

// THE ASSIGNMENT: each hand card's slot and value; board cards fill slots and get nothing. Mirrors Model.assign.
std::vector<Slot> Assign(const FV& F, const FV& B, const OppTerms& t)
{
    const int n = static_cast<int>(F.size());
    bool b_ee = false, b_opal = false, b_pres = false;
    int b_grove = 0;
    for (const Feat* b : B)
    {
        b_ee |= b->kind == Kind::Evening; b_opal |= b->kind == Kind::Opal; b_pres |= b->kind == Kind::Presence;
        b_grove += b->kind == Kind::Grove;
    }
    if (b_ee && b_opal) { return AssignLocked(F); }
    std::vector<Slot> out(static_cast<std::size_t>(n));
    std::vector<char> done(static_cast<std::size_t>(n), 0);
    auto held = [&](Kind k) {
        for (const Feat* b : B) { if (b->kind == k) { return true; } }
        for (const Feat* f : F) { if (f->kind == k) { return true; } }
        return false;
    };
    // LOCK: copy #1 fills the slot (board first); duplicates drop down the curve.
    bool lock_filled[3] = { false, false, false };
    int copies[3] = { 0, 0, 0 };
    for (const Feat* b : B) { const int li = LockIdx(b->kind); if (li >= 0) { lock_filled[li] = true; ++copies[li]; } }
    std::vector<char> spare_wave(static_cast<std::size_t>(n), 0);
    for (int i = 0; i < n; ++i)
    {
        const int li = LockIdx(F[static_cast<std::size_t>(i)]->kind);
        if (li < 0) { continue; }
        const int k = copies[li]++;
        out[static_cast<std::size_t>(i)].v = kLockCurve[li][std::min(k, 2)];
        done[static_cast<std::size_t>(i)] = 1;
        if (k == 0) { lock_filled[li] = true; }
        else if (li == 2) { spare_wave[static_cast<std::size_t>(i)] = 1; }
    }
    // MANA: board mana first, then hand mana by preference (white sources while white < 2, a Forest host, lands up to the
    // land floor, then the usable Auras, then the other lands), down the curve; beyond the quota: overflow.
    int bl = 0, b_aura = 0, st_w = 0;
    bool st_host = false;
    for (const Feat* b : B)
    {
        if (b->land) { ++bl; st_w += b->wland ? 1 : 0; st_host |= b->host; }
        else if (b->kind == Kind::WildGrowth || b->kind == Kind::Sprawl) { ++b_aura; st_w += b->kind == Kind::Sprawl ? 1 : 0; }
    }
    int filled = bl + b_aura, lands_kept = bl;
    std::vector<int> pool, ha, order;
    for (int i = 0; i < n; ++i)
    {
        const Kind k = F[static_cast<std::size_t>(i)]->kind;
        if (k == Kind::Land) { pool.push_back(i); }
        else if (k == Kind::WildGrowth || k == Kind::Sprawl) { ha.push_back(i); }
    }
    const bool pres_held = held(Kind::Presence);
    auto take_best_land = [&]() {
        // min over (-(4 white-needed) - (2 host-needed) - (1 dual), -tie); first minimal in pool order
        std::size_t best = 0;
        auto key = [&](int i) {
            const Feat& f = *F[static_cast<std::size_t>(i)];
            const int a = -((f.wland && st_w < kWhiteQuota) ? 4 : 0) - ((f.host && !st_host) ? 2 : 0)
                        - ((f.wland && f.gland) ? 1 : 0);
            return std::make_pair(a, -f.tie);
        };
        for (std::size_t j = 1; j < pool.size(); ++j) { if (key(pool[j]) < key(pool[best])) { best = j; } }
        const int i = pool[best];
        pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(best));
        order.push_back(i);
        st_w += F[static_cast<std::size_t>(i)]->wland ? 1 : 0;
        st_host |= F[static_cast<std::size_t>(i)]->host;
    };
    while (!pool.empty() && bl + static_cast<int>(order.size()) < kLandFloor) { take_best_land(); }
    const bool any_land = bl > 0 || !order.empty() || !pool.empty();
    bool host_any = st_host;
    for (int i : pool) { host_any |= F[static_cast<std::size_t>(i)]->host; }
    std::vector<int> usable, unusable;
    for (int i : ha)
    {
        const bool ok = any_land && (F[static_cast<std::size_t>(i)]->kind == Kind::WildGrowth || host_any);
        (ok ? usable : unusable).push_back(i);
    }
    std::stable_sort(usable.begin(), usable.end(), [&](int a, int b) {
        return (F[static_cast<std::size_t>(a)]->kind == Kind::Sprawl ? 0 : 1)
             < (F[static_cast<std::size_t>(b)]->kind == Kind::Sprawl ? 0 : 1);
    });
    order.insert(order.end(), usable.begin(), usable.end());
    while (!pool.empty()) { take_best_land(); }
    order.insert(order.end(), unusable.begin(), unusable.end());
    for (int i : order)
    {
        Slot& s = out[static_cast<std::size_t>(i)];
        const bool land = F[static_cast<std::size_t>(i)]->land;
        if (filled < kManaQuota) { s.v = kManaCurve[filled++]; lands_kept += land ? 1 : 0; }
        else if (land) { s.v = kManaOver; }
        else { s.v = pres_held ? kAuraOverPresence : kManaOver; }
        done[static_cast<std::size_t>(i)] = 1;
    }
    // TUTORS stand in for empty slots: a Grove on the battlefield first, then Idyllic Tutor, then a Grove in hand;
    // LOCK slots (Evening, Opalescence, Wave), then one mana Aura while mana is short, then Presence.
    std::vector<int> tut(static_cast<std::size_t>(b_grove), -1);
    for (int i = 0; i < n; ++i) { if (F[static_cast<std::size_t>(i)]->kind == Kind::Idyllic) { tut.push_back(i); } }
    for (int i = 0; i < n; ++i) { if (F[static_cast<std::size_t>(i)]->kind == Kind::Grove) { tut.push_back(i); } }
    std::size_t k = 0;
    auto stand = [&](int i, double v) {
        if (i < 0) { return; }
        Slot& s = out[static_cast<std::size_t>(i)];
        s.v = std::max(v * kTutorStandIn, kOffBucketValue); s.kind = Stand::Tutor; done[static_cast<std::size_t>(i)] = 1;
    };
    for (int li = 0; li < 3; ++li)
    {
        if (!lock_filled[li] && k < tut.size()) { stand(tut[k++], kLockCurve[li][0]); lock_filled[li] = true; }
    }
    if (filled < kManaQuota && k < tut.size()) { stand(tut[k++], kManaCurve[filled]); ++filled; }
    if (!pres_held && k < tut.size()) { stand(tut[k++], kDrawValue); }
    bool beat_grove = !held(Kind::Evening) && held(Kind::Opal);
    for (; k < tut.size(); ++k)
    {
        const int i = tut[k];
        if (i < 0) { continue; }
        Slot& s = out[static_cast<std::size_t>(i)];
        if (F[static_cast<std::size_t>(i)]->kind == Kind::Grove && beat_grove) { s.v = kBeatGroveValue; beat_grove = false; }
        else { s.v = kOffBucketValue; }
        done[static_cast<std::size_t>(i)] = 1;
    }
    // PRESENCE: one fills one empty slot (LOCK, then MANA) or is the card engine; more copies are overflow.
    bool first = !b_pres;
    for (int i = 0; i < n; ++i)
    {
        if (F[static_cast<std::size_t>(i)]->kind != Kind::Presence) { continue; }
        Slot& s = out[static_cast<std::size_t>(i)];
        done[static_cast<std::size_t>(i)] = 1;
        if (!first) { s.v = kPresence2Value; continue; }
        first = false;
        int empty = -1;
        for (int li = 0; li < 3 && empty < 0; ++li) { if (!lock_filled[li]) { empty = li; } }
        if (empty >= 0)
        {
            lock_filled[empty] = true;
            s.v = std::max(kLockCurve[empty][0] * kPresenceStandIn, kDrawValue); s.kind = Stand::Presence;
        }
        else if (filled < kManaQuota && kManaCurve[filled] * kPresenceStandIn > kDrawValue)
        {
            s.v = kManaCurve[filled++] * kPresenceStandIn; s.kind = Stand::Presence;
        }
        else { s.v = kDrawValue; }
    }
    // EXPLORATION: worth keeping only when land-heavy (3+ kept lands).
    for (int i = 0; i < n; ++i)
    {
        if (F[static_cast<std::size_t>(i)]->kind != Kind::Exploration) { continue; }
        out[static_cast<std::size_t>(i)].v = lands_kept >= 3 ? kExplorationLandsValue : kExplorationValue;
        done[static_cast<std::size_t>(i)] = 1;
    }
    // INTERACTION (duel): one bucket, best card first down kInteractionCurve; each card's value is its class base x the
    // opponent factor. A 2nd type-hate card (Verse / FoV) takes kTypeHateDup (11-26: keep only one). A spare Parallax
    // Wave is removal here, never below its lock-duplicate value.
    double tv = t.verse;
    if (held(Kind::Evening) && filled >= 4) { tv = 1.0; }   // under Evening, Verse destroys every opposing permanent
    auto term = [&](Kind kd) {
        return kd == Kind::Verse ? tv : kd == Kind::FoV ? t.fov : kd == Kind::ORing ? t.oring : t.wave;
    };
    auto ival = [&](int i) { const Kind kd = F[static_cast<std::size_t>(i)]->kind; return InteractionValue(ClassOfKind(kd), term(kd)); };
    std::vector<int> cand;
    for (int i = 0; i < n; ++i)
    {
        if (IsInteraction(F[static_cast<std::size_t>(i)]->kind)
            && (!done[static_cast<std::size_t>(i)] || spare_wave[static_cast<std::size_t>(i)]))
        { cand.push_back(i); }
    }
    std::stable_sort(cand.begin(), cand.end(), [&](int a, int b) {
        const double va = ival(a), vb = ival(b);
        if (va != vb) { return va > vb; }
        return F[static_cast<std::size_t>(a)]->tie < F[static_cast<std::size_t>(b)]->tie;
    });
    // A 2nd+ type-hate card takes kTypeHateDup and does not use up a place on the curve (keeps the shed monotone).
    std::vector<int> ranked, dups;
    bool th_seen = false;
    for (int i : cand)
    {
        if (ClassOfKind(F[static_cast<std::size_t>(i)]->kind) == InteractionClass::TypeHate)
        {
            if (th_seen) { dups.push_back(i); continue; }
            th_seen = true;
        }
        ranked.push_back(i);
    }
    for (std::size_t j = 0; j < ranked.size(); ++j)
    {
        const int i = ranked[j];
        const double v = ival(i) * kInteractionCurve[std::min<std::size_t>(j, 2)];
        Slot& s = out[static_cast<std::size_t>(i)];
        s.v = spare_wave[static_cast<std::size_t>(i)] ? std::max(s.v, v) : v;
        done[static_cast<std::size_t>(i)] = 1;
    }
    for (int i : dups) { out[static_cast<std::size_t>(i)].v = ival(i) * kTypeHateDup; done[static_cast<std::size_t>(i)] = 1; }
    return out;
}

double StaticSum(const FV& F, const FV& B, const OppTerms& t)
{
    double v = 0.0;
    for (const Slot& s : Assign(F, B, t)) { v += s.v; }
    return v;
}

// Shed order over feature vectors (indices into F), most expendable first.
std::vector<int> ShedF(const FV& F, const FV& B, const OppTerms& t, std::vector<int> live)
{
    std::vector<int> out;
    FV cur, rest;
    while (!live.empty())
    {
        cur.clear();
        for (int i : live) { cur.push_back(F[static_cast<std::size_t>(i)]); }
        const double v0 = StaticSum(cur, B, t);
        std::size_t best = 0;
        double best_loss = 0.0;
        int best_tie = 0;
        for (std::size_t q = 0; q < live.size(); ++q)
        {
            rest.clear();
            for (std::size_t j = 0; j < cur.size(); ++j) { if (j != q) { rest.push_back(cur[j]); } }
            const double loss = v0 - StaticSum(rest, B, t);
            const int tie = cur[q]->tie;
            if (q == 0 || loss < best_loss - 1e-9 || (loss <= best_loss + 1e-9 && tie < best_tie))
            { best = q; best_loss = loss; best_tie = tie; }
        }
        out.push_back(live[best]);
        live.erase(live.begin() + static_cast<std::ptrdiff_t>(best));
    }
    return out;
}

// Fill of `F` (no battlefield) on `turn`: a land counts at its slot value; a spell when castable on that turn.
std::pair<double, int> FillF(const FV& F, int turn, const OppTerms& t)
{
    const std::vector<Slot> a = Assign(F, {}, t);
    int L = 0, gsrc = 0, wl = 0, greens = 0;
    bool host = false, wg = false, sprawl = false;
    for (const Feat* f : F)
    {
        if (f->land) { ++L; host |= f->host; gsrc += f->gland ? 1 : 0; wl += f->wland ? 1 : 0; }
        else if (f->g > 0) { ++greens; }
        wg |= f->kind == Kind::WildGrowth; sprawl |= f->kind == Kind::Sprawl;
    }
    int A = 0;
    for (const Feat* f : F)
    {
        if ((f->kind == Kind::WildGrowth && L > 0 && gsrc > 0) || (f->kind == Kind::Sprawl && host)) { ++A; }
    }
    const int mana = std::min(L, turn) + std::min(A, std::max(0, turn - 1));
    // an Aura names / copies W: Utopia Sprawl on a Forest host (chosen colour), Wild Growth on a white land
    const int wsrc = wl + ((host && sprawl) ? 1 : 0) + ((wl > 0 && wg) ? 1 : 0);
    double tot = 0.0;
    int usable = 0;
    for (std::size_t i = 0; i < F.size(); ++i)
    {
        const Feat& f = *F[i];
        bool ok;
        if (f.land) { ok = true; }
        else if (f.kind == Kind::Sprawl) { ok = host; }
        else if (f.kind == Kind::WildGrowth) { ok = L > 0 && gsrc > 0; }
        else
        {
            ok = f.mv <= mana && wsrc >= f.w && (f.g == 0 || gsrc >= 1);
            if (f.kind == Kind::FoV && !ok) { ok = greens >= 2; }   // pitch another green card
        }
        if (ok)
        {
            tot += a[i].v;
            if (a[i].v > kManaOver + 1e-9) { ++usable; }   // overflow (beyond every quota) carries no residual
        }
    }
    return { tot, usable };
}

// The bucketkeep model over a deck's pool (unique names, sorted, so ids are a function of the composition).
class EeModel final : public bucketkeep::Model
{
public:
    EeModel(const std::vector<Card>& deck, const OppTerms& t) : m_t(t)
    {
        std::map<std::string, const Feat*> byname;
        for (const Card& c : deck) { byname.emplace(c.m_name.str(), &FeatOf(c)); }
        for (const auto& [n, f] : byname) { m_ids.emplace(n, static_cast<int>(m_pool.size())); m_pool.push_back(f); }
    }
    std::vector<int> Ids(const std::vector<Card>& cs) const
    {
        std::vector<int> out;
        for (const Card& c : cs)
        {
            auto it = m_ids.find(c.m_name.str());
            if (it != m_ids.end()) { out.push_back(it->second); }
        }
        return out;
    }
    FV Fv(const std::vector<int>& ids) const
    {
        FV f;
        f.reserve(ids.size());
        for (int id : ids) { f.push_back(m_pool[static_cast<std::size_t>(id)]); }
        return f;
    }
    std::vector<int> Kept(const std::vector<int>& hand, int k) const override
    {
        if (k <= 0) { return hand; }
        const FV F = Fv(hand);
        std::vector<int> live(hand.size());
        for (std::size_t i = 0; i < live.size(); ++i) { live[i] = static_cast<int>(i); }
        const std::vector<int> order = ShedF(F, {}, m_t, live);
        std::vector<char> drop(hand.size(), 0);
        for (int j = 0; j < k && j < static_cast<int>(order.size()); ++j) { drop[static_cast<std::size_t>(order[static_cast<std::size_t>(j)])] = 1; }
        std::vector<int> out;
        for (std::size_t i = 0; i < hand.size(); ++i) { if (!drop[i]) { out.push_back(hand[i]); } }
        return out;
    }
    bucketkeep::FillResult Fill(const std::vector<int>& cards, int turn) const override
    {
        const auto r = FillF(Fv(cards), turn, m_t);
        return { r.first, r.second };
    }
    std::string CacheKey() const override
    {
        std::string k = "ee|" + m_t.Key() + "|";
        for (const Feat* f : m_pool) { k += f->name; k += ';'; }
        return k;
    }

private:
    OppTerms m_t;
    std::vector<const Feat*> m_pool;
    std::map<std::string, int> m_ids;
};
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

InteractionClass InteractionClassOf(const CardParams& p)
{
    const unsigned h = AnswerHitsOf(p);
    if (h == 0) { return InteractionClass::None; }   // counters / discard: not mapped yet (no EE card needs them)
    return (h & (kHitCreature | kHitPlaneswalker)) ? InteractionClass::Removal : InteractionClass::TypeHate;
}

double InteractionValue(InteractionClass c, double t)
{
    double base = 0.0, lo = 1.0, hi = 1.0;
    switch (c)
    {
        case InteractionClass::Removal: base = 0.4; lo = 0.1; hi = 2.0; break;
        case InteractionClass::TypeHate: base = 0.4; lo = 0.1; hi = 2.0; break;
        case InteractionClass::Counter: base = 0.4; lo = 0.8; hi = 1.2; break;
        case InteractionClass::Discard: base = 0.35; lo = 0.8; hi = 1.2; break;
        case InteractionClass::None: return 0.0;
    }
    return base * std::min(hi, std::max(lo, t / kTRef));
}

double CardAnswerTerm(const CardParams& p, const duelprov::OpponentProfile& opp)
{
    return AnswerDensity(opp, AnswerHitsOf(p));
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

// ---- the policy -------------------------------------------------------------------------------------------------
const std::vector<std::string>& TieLadder()
{
    static const std::vector<std::string> k = {
        "Idyllic Tutor", "Exploration", "Force of Vigor", "Calming Verse", "Oblivion Ring", "Enchanted Evening",
        "Sterling Grove", "Wild Growth", "Utopia Sprawl", "Enchantress's Presence", "Parallax Wave", "Opalescence",
        "Sunpetal Grove", "Plains", "Forest", "Wooded Foothills", "Windswept Heath", "Temple Garden" };
    return k;
}

std::vector<double> StaticValues(const std::vector<Card>& hand, const std::vector<Card>& board, const OppTerms& t)
{
    std::vector<double> out;
    for (const Slot& s : Assign(Feats(hand), Feats(board), t)) { out.push_back(s.v); }
    return out;
}

std::vector<int> ShedOrder(const std::vector<Card>& hand, const std::vector<Card>& board, const OppTerms& t)
{
    std::vector<int> live;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    { if (!hand[static_cast<std::size_t>(i)].m_is_staged) { live.push_back(i); } }
    // Staged cards stay out of the valuation too (they are committed elsewhere).
    const FV all = Feats(hand);
    return ShedF(all, Feats(board), t, live);
}

std::vector<double> RemovalLoss(const std::vector<Card>& hand, const std::vector<Card>& board, const OppTerms& t)
{
    const FV F = Feats(hand), B = Feats(board);
    const double v0 = StaticSum(F, B, t);
    std::vector<double> out;
    out.reserve(F.size());
    FV rest;
    for (std::size_t q = 0; q < F.size(); ++q)
    {
        rest.clear();
        for (std::size_t j = 0; j < F.size(); ++j) { if (j != q) { rest.push_back(F[j]); } }
        out.push_back(v0 - StaticSum(rest, B, t));
    }
    return out;
}

std::vector<int> BottomKeep(const std::vector<Card>& hand, int count, const OppTerms& t)
{
    std::vector<int> live(hand.size());
    for (std::size_t i = 0; i < live.size(); ++i) { live[i] = static_cast<int>(i); }
    const std::vector<int> order = ShedF(Feats(hand), {}, t, live);
    std::vector<char> drop(hand.size(), 0);
    for (int j = 0; j < count && j < static_cast<int>(order.size()); ++j) { drop[static_cast<std::size_t>(order[static_cast<std::size_t>(j)])] = 1; }
    std::vector<int> kept;
    for (std::size_t i = 0; i < hand.size(); ++i) { if (!drop[i]) { kept.push_back(static_cast<int>(i)); } }
    return kept;
}

KeepGuard Decide(const std::vector<Card>& deck, const std::vector<Card>& dealt7, int mulligans, bool on_play,
                 const OppTerms& t, double* value, double* threshold)
{
    const EeModel m(deck, t);
    return bucketkeep::Decide(m, m.Ids(deck), m.Ids(dealt7), mulligans, on_play, value, threshold);
}

TableView TableFor(const std::vector<Card>& deck, bool on_play, const OppTerms& t)
{
    const EeModel m(deck, t);
    const bucketkeep::Table& tab = bucketkeep::TableFor(m, m.Ids(deck), on_play);
    TableView v;
    for (int i = 0; i < 4; ++i) { v.W[i] = tab.W[i]; }
    v.r = tab.r;
    return v;
}

std::pair<double, int> Fill(const std::vector<Card>& cards, int turn, const OppTerms& t)
{
    return FillF(Feats(cards), turn, t);
}
}  // namespace eehand
