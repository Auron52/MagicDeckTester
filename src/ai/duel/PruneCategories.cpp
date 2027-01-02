#include "PruneCategories.h"
#include "PruneGate.h"
#include "OpponentProfile.h"
#include "../../cards/CardDatabase.h"
#include "../../core/GameState.h"
#include "../../core/SpellEffects.h"   // LandWouldEnterTapped, LegendCopiesInterchangeable, CardHasSubtype
#include <algorithm>
#include <bit>   // std::popcount (MSVC has no __builtin_popcount)
#include <map>

namespace duelprune
{
namespace
{
using duelconf::LandClass;

// A per-thread cache of the opt-in answer (the deck / category names are string literals: stable pointers).
bool OptedInCached(const char* deck, const char* cat)
{
    thread_local std::map<std::pair<const void*, const void*>, bool> memo;
    const auto key = std::make_pair(static_cast<const void*>(deck), static_cast<const void*>(cat));
    auto it = memo.find(key);
    if (it != memo.end()) { return it->second; }
    const bool v = OptedIn(deck, cat);
    memo.emplace(key, v);
    return v;
}

std::uint32_t ColourBit(Color c) { return c == Color::Colorless ? 0u : 1u << static_cast<unsigned>(c); }

std::uint32_t Produces(const CardDefinition& d)
{
    std::uint32_t m = 0;
    for (Color c : d.params.produces) { m |= ColourBit(c); }
    return m;
}

// Colours our permanents make now (lands and any permanent with `produces`). Conservative: a chosen-colour source
// (Utopia Sprawl) counts only what its card data lists, so fewer colours are "made" and colour need reopens more.
std::uint32_t OurColours(const GameState& s, int me)
{
    std::uint32_t m = 0;
    const CardDatabase& db = CardDatabase::Instance();
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me) { continue; }
        const CardDefinition* d = db.Lookup(std::string(duelconf::StripOpp(p.card.m_name.str())));
        if (d != nullptr) { m |= Produces(*d); }
    }
    return m;
}

struct Need
{
    std::uint32_t mono = 0;                     // colours a nonland card in hand needs and we do not make
    std::vector<std::uint32_t> either;          // hybrid pips neither of whose colours we make (pair masks)
    std::uint32_t deck = 0;                     // every colour our hand's nonland cards ask for (within-class rule)
};
Need HandNeed(const GameState& s, int me, std::uint32_t made)
{
    Need n;
    const CardDatabase& db = CardDatabase::Instance();
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
    {
        const CardDefinition* d = db.LookupCached(c);
        if (d == nullptr || d->card.IsLand()) { continue; }
        const ManaCost& m = d->card.m_mana_cost;
        int pips[5] = { m.white, m.blue, m.black, m.red, m.green };
        for (int i = 0; i < m.hybrid_count && i < 6; ++i)
        {
            const int a = m.hybrid_pair[i] >> 4, b = m.hybrid_pair[i] & 0xF;
            if (a >= 0 && a < 5) { --pips[a]; }   // the first colour is baked into the flat ints (Card.h)
            std::uint32_t pair = 0;
            if (a >= 0 && a < 5) { pair |= 1u << static_cast<unsigned>(a); }
            if (b >= 0 && b < 5) { pair |= 1u << static_cast<unsigned>(b); }
            n.deck |= pair;
            if (pair != 0 && (pair & made) == 0) { n.either.push_back(pair); }
        }
        for (int k = 0; k < 5; ++k)
        {
            if (pips[k] <= 0) { continue; }
            n.deck |= 1u << static_cast<unsigned>(k);
            if ((made & (1u << static_cast<unsigned>(k))) == 0) { n.mono |= 1u << static_cast<unsigned>(k); }
        }
    }
    return n;
}

struct Opt
{
    std::string name;
    const CardDefinition* def = nullptr;
    const duelconf::CardConf* conf = nullptr;
    LandClass cls = LandClass::None;
    bool untapped_free = false;
    bool basic = false;
    std::uint32_t colours = 0;
    bool narrowable = false;
};

bool Selects(duelconf::Sel sel, const Opt& o)
{
    switch (sel)
    {
    case duelconf::Sel::Fetch: return o.cls == LandClass::Fetch;
    case duelconf::Sel::Nonbasic: return !o.basic;
    case duelconf::Sel::Basic: return o.basic;
    case duelconf::Sel::IslandTyped: return CardHasSubtype(o.def->card, "Island");
    case duelconf::Sel::SwampTyped: return CardHasSubtype(o.def->card, "Swamp");
    case duelconf::Sel::SearchesLibrary: return o.cls == LandClass::Fetch || (o.conf != nullptr && o.conf->searches);
    case duelconf::Sel::NonmanaAbility: return o.conf != nullptr && o.conf->nonmana;
    case duelconf::Sel::Utility: return !o.narrowable;
    }
    return false;
}

int UntappedRank(LandClass c)
{
    switch (c)
    {
    case LandClass::Fast: return 0;      // USER: "playing fast lands first" (while they enter untapped)
    case LandClass::Check: return 1;     // a check land that enters untapped now (its condition is met)
    case LandClass::Basic: return 2;
    case LandClass::Filter: return 3;
    case LandClass::Horizon: return 4;   // USER 12-31 item 11: a basic over a Fiery Islet-type land
    default: return 5;
    }
}
int TappedRank(const Opt& o)
{
    if (o.cls == LandClass::Triome) { return 0; }   // USER: "shocks or preferably triomes when we can play them tapped"
    if (o.cls == LandClass::Tapland) { return 1; }
    if (!o.untapped_free && o.cls != LandClass::Shock && o.cls != LandClass::Fetch) { return 2; }   // tapped now anyway
    if (o.cls == LandClass::Shock) { return 3; }
    return 9;   // an untapped-free land is not a tapped-slot candidate
}
int ColourScore(const Opt& o, std::uint32_t deck)
{
    const int in_deck = std::popcount(static_cast<unsigned>(o.colours & deck));
    const int total = std::popcount(static_cast<unsigned>(o.colours));
    return in_deck * 10 + total;
}
}  // namespace

LandCanonVerdict LandCanon(const GameState& s, int me, const duelconf::Ctx& ctx, const LandCanonParams& prm)
{
    LandCanonVerdict v;
    if (s.active_player_index != me) { return v; }
    const Player& ap = s.players[static_cast<std::size_t>(me)];
    if (ap.lands_played_this_turn > 0) { return v; }
    const CardDatabase& db = CardDatabase::Instance();
    std::vector<Opt> opts;
    for (const Card& c : ap.hand)
    {
        const CardDefinition* d = db.LookupCached(c);
        if (d == nullptr || !d->card.IsLand()) { continue; }   // an MDFC's land face is not in the verdict: always offered
        const std::string nm = d->card.m_name.str();
        if (std::any_of(opts.begin(), opts.end(), [&](const Opt& o) { return o.name == nm; })) { continue; }
        Opt o;
        o.name = nm;
        o.def = d;
        o.conf = duelconf::Find(nm);
        o.cls = o.conf != nullptr ? o.conf->land : LandClass::None;
        o.narrowable = o.conf != nullptr && duelconf::Narrowable(o.cls);
        o.basic = d->card.HasSupertype(Supertype::Basic);
        o.colours = Produces(*d);
        o.untapped_free = !LandWouldEnterTapped(s, *d, /*allow_pay_life=*/false, me);
        if (o.conf == nullptr) { v.note += "unclassified:" + nm + " "; }   // kept (never narrowed), not a reopen
        opts.push_back(o);
    }
    if (opts.size() < 2) { return v; }
    v.applies = true;
    for (const Opt& o : opts) { v.all.push_back(o.name); }

    auto differ = [&](auto pred)
    {
        bool yes = false, no = false;
        for (const Opt& o : opts) { (pred(o) ? yes : no) = true; }
        return yes && no;
    };
    // ---- reopen: the opponent's list is not fully classified (fail safe) ----
    if (!ctx.complete) { v.reopen |= Bit(kIncompleteList); }
    // ---- reopen: a colour we need and do not make, where the options differ in making it (USER: "where we aren't
    // missing any colours") ----
    const std::uint32_t made = OurColours(s, me);
    const Need need = HandNeed(s, me, made);
    for (int k = 0; k < 5; ++k)
    {
        const std::uint32_t b = 1u << static_cast<unsigned>(k);
        if ((need.mono & b) != 0 && differ([&](const Opt& o) { return (o.colours & b) != 0; })) { v.reopen |= Bit(kColourNeed); }
    }
    for (std::uint32_t pair : need.either)
    { if (differ([&](const Opt& o) { return (o.colours & pair) != 0; })) { v.reopen |= Bit(kColourNeed); } }
    // ---- reopen: a card of ours cares WHICH land (own-side confounders from the table's "self" tags) ----
    auto own_cares = [&](const duelconf::CardConf* cc)
    {
        if (cc == nullptr) { return; }
        if (cc->HasSelf(duelconf::kSelfLandSubtype))
        {
            const std::string& sub = cc->self_subtype;
            // Already satisfied: we control a land of that subtype carrying no Aura (Utopia Sprawl has a host).
            bool host = false;
            for (const Permanent& p : s.battlefield)
            {
                if (p.controller_index != me || !p.card.IsLand() || !LandHasSubtypeNow(s, p, sub)) { continue; }
                bool enchanted = false;
                for (const Permanent& q : s.battlefield) { if (q.aura_attached_to == p.card.m_number) { enchanted = true; break; } }
                if (!enchanted) { host = true; break; }
            }
            if (!host && differ([&](const Opt& o) { return CardHasSubtype(o.def->card, sub); })) { v.reopen |= Bit(kOwnLandMatters); }
        }
        if (cc->HasSelf(duelconf::kSelfLandfall)
            && differ([&](const Opt& o) { return o.cls == LandClass::Fetch; }))
        { v.reopen |= Bit(kOwnLandMatters); }   // a fetch is two landfall events
    };
    for (const Card& c : ap.hand)
    {
        const CardDefinition* d = db.LookupCached(c);
        if (d != nullptr && !d->card.IsLand()) { own_cares(duelconf::Find(d->card.m_name.str())); }
    }
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == me) { own_cares(duelconf::Find(p.card.m_name.str())); } }

    // ---- the narrowable set, then the opponent's class-boundary rules ----
    std::vector<char> live(opts.size(), 0);
    for (std::size_t i = 0; i < opts.size(); ++i) { live[i] = opts[i].narrowable ? 1 : 0; }
    auto any_live = [&] { return std::any_of(live.begin(), live.end(), [](char x) { return x != 0; }); };
    std::vector<char> promoted(opts.size(), 0), demoted(opts.size(), 0);
    for (const duelconf::Ctx::ActiveRule& r : ctx.land_rules)
    {
        std::vector<char> hit(opts.size(), 0);
        bool some = false, all_live = true;
        for (std::size_t i = 0; i < opts.size(); ++i)
        {
            hit[i] = Selects(r.rule.affects, opts[i]) ? 1 : 0;
            if (!live[i]) { continue; }
            some = some || hit[i];
            all_live = all_live && hit[i];
        }
        if (!some || all_live) { continue; }   // the rule cannot change the choice among the live options
        v.note += "rule:" + r.card + " ";
        if (r.rule.act == duelconf::Act::Reopen) { v.reopen |= Bit(kOppReopen); continue; }
        for (std::size_t i = 0; i < opts.size(); ++i)
        {
            if (!live[i] || !hit[i]) { continue; }
            (r.rule.act == duelconf::Act::Promote ? promoted : demoted)[i] = 1;
        }
    }
    for (std::size_t i = 0; i < opts.size(); ++i)
    { if (promoted[i] && demoted[i]) { v.reopen |= Bit(kOppReopen); v.note += "promote+demote:" + opts[i].name + " "; } }
    if (std::any_of(promoted.begin(), promoted.end(), [](char x) { return x != 0; }))
    {
        // PROMOTE (Blood Sun -> fetches): the promoted class is played first; the other narrowable lands wait.
        v.reopen |= Bit(kOppPromote);
        for (std::size_t i = 0; i < opts.size(); ++i) { if (live[i] && !promoted[i]) { live[i] = 0; } }
    }
    if (std::any_of(demoted.begin(), demoted.end(), [](char x) { return x != 0; }))
    {
        // DEMOTE (Archive Trap -> fetches; Price of Progress -> nonbasics): the demoted class waits while another
        // narrowable land remains. Never a stall: the drop still happens.
        std::vector<char> after = live;
        for (std::size_t i = 0; i < opts.size(); ++i) { if (demoted[i]) { after[i] = 0; } }
        if (std::any_of(after.begin(), after.end(), [](char x) { return x != 0; })) { live = after; v.reopen |= Bit(kOppDemote); }
    }

    // ---- the canonical slots over the live narrowable lands ----
    auto best = [&](auto rank) -> int
    {
        int bi = -1;
        for (std::size_t i = 0; i < opts.size(); ++i)
        {
            if (!live[i]) { continue; }
            const int rk = rank(opts[i]);
            if (rk >= 9) { continue; }
            if (bi < 0) { bi = static_cast<int>(i); continue; }
            const Opt& a = opts[i];
            const Opt& b = opts[static_cast<std::size_t>(bi)];
            const int rb = rank(b);
            if (rk != rb) { if (rk < rb) { bi = static_cast<int>(i); } continue; }
            const int ca = ColourScore(a, need.deck), cb = ColourScore(b, need.deck);
            if (ca != cb) { if (ca > cb) { bi = static_cast<int>(i); } continue; }
            if (a.name < b.name) { bi = static_cast<int>(i); }
        }
        return bi;
    };
    const int u = best([](const Opt& o) { return o.untapped_free && o.cls != LandClass::Fetch ? UntappedRank(o.cls) : 9; });
    const int t = best([](const Opt& o) { return TappedRank(o); });
    // With no land that enters untapped for free, a shock (paying 2 life) is the untapped choice.
    const int us = u >= 0 ? u : best([](const Opt& o) { return o.cls == LandClass::Shock ? 0 : 9; });
    const int f = prm.keep_fetch ? best([](const Opt& o) {
        if (o.cls != LandClass::Fetch) { return 9; }
        return 8 - std::min(8, static_cast<int>(o.def->params.fetch_land_types.size()));
    }) : -1;
    std::vector<char> keep(opts.size(), 0);
    for (int i : { us, t, f }) { if (i >= 0) { keep[static_cast<std::size_t>(i)] = 1; } }
    if (!prm.keep_fetch && !std::any_of(keep.begin(), keep.end(), [](char x) { return x != 0; }))
    { const int f2 = best([](const Opt& o) { return o.cls == LandClass::Fetch ? 0 : 9; }); if (f2 >= 0) { keep[static_cast<std::size_t>(f2)] = 1; } }
    for (std::size_t i = 0; i < opts.size(); ++i) { if (!opts[i].narrowable) { keep[i] = 1; } }   // always kept
    // A promote that left only promoted lands keeps them all if no slot picked one (e.g. two fetches, keep_fetch off).
    if (!any_live()) { for (std::size_t i = 0; i < opts.size(); ++i) { if (opts[i].narrowable) { keep[i] = 1; } } }
    if (us >= 0) { v.note += "u=" + opts[static_cast<std::size_t>(us)].name + " "; }
    if (t >= 0) { v.note += "t=" + opts[static_cast<std::size_t>(t)].name + " "; }
    if (f >= 0) { v.note += "f=" + opts[static_cast<std::size_t>(f)].name + " "; }

    // Canonical order: kept first (untapped pick, tapped pick, fetch pick, always-kept), then the rest by hand order.
    std::vector<char> placed(opts.size(), 0);
    auto place = [&](int i)
    {
        if (i < 0 || placed[static_cast<std::size_t>(i)]) { return; }
        placed[static_cast<std::size_t>(i)] = 1;
        v.order.push_back(opts[static_cast<std::size_t>(i)].name);
    };
    for (int i : { us, t, f }) { place(i); }
    for (std::size_t i = 0; i < opts.size(); ++i) { if (keep[i]) { place(static_cast<int>(i)); } }
    for (std::size_t i = 0; i < opts.size(); ++i) { place(static_cast<int>(i)); }
    if ((v.reopen & ~kInfoBits) != 0) { v.keep = v.all; return v; }
    for (const std::string& n : v.order)
    {
        for (std::size_t i = 0; i < opts.size(); ++i) { if (opts[i].name == n && keep[i]) { v.keep.push_back(n); } }
    }
    return v;
}

bool LandCanonOffered(const GameState& s, int me, const CardDefinition& land, const duelprov::OpponentProfile& opp,
                      const char* deck)
{
    static constexpr const char* kCat = "land_canon";
    const bool on = LandCanonOn();
    if (!on && !CensusOn()) { return true; }
    if (!OptedInCached(deck, kCat)) { return true; }
    if (s.active_player_index != me || s.players[static_cast<std::size_t>(me)].lands_played_this_turn > 0) { return true; }
    // One verdict per decision point: memo on the root key + the opponent's public zones.
    struct Memo { std::uint64_t key = 0; const void* opp = nullptr; std::vector<std::string> offer; bool valid = false; };
    thread_local Memo memo;
    std::uint64_t key = RootSig(s);
    const Player& op = s.players[static_cast<std::size_t>(1 - me)];
    key ^= (static_cast<std::uint64_t>(op.graveyard.size()) << 40) ^ (static_cast<std::uint64_t>(op.hand.size()) << 48)
         ^ (static_cast<std::uint64_t>(s.battlefield.size()) << 56) ^ static_cast<std::uint64_t>(s.exile.size() * 7919u);
    if (!(memo.valid && memo.key == key && memo.opp == &opp))
    {
        const duelconf::Ctx ctx = duelconf::Build(s, me, opp);
        LandCanonParams prm;
        prm.keep_fetch = OptParam(deck, kCat, "keep_fetch", 1) != 0;
        const LandCanonVerdict v = LandCanon(s, me, ctx, prm);
        memo.key = key;
        memo.opp = &opp;
        memo.valid = true;
        memo.offer.clear();
        if (!v.applies) { memo.offer = {}; memo.valid = true; }
        else
        {
            Proposal p;
            p.cat = kCat;
            p.n = static_cast<int>(v.all.size());
            // WHICH land collapses to the canonical pick(s): the one-option shape the USER asked for ("fix a simple human
            // rule"). The land / no-land choice, the idle pass and the tapped / untapped entry (DuelLandTimingFold) stay
            // searched: they are not options of this sub-menu.
            p.single_ok = true;
            p.reopen = v.reopen;
            for (const std::string& n : v.keep)
            { for (int i = 0; i < p.n; ++i) { if (v.all[static_cast<std::size_t>(i)] == n) { p.keep.push_back(i); } } }
            for (const std::string& n : v.order)
            { for (int i = 0; i < p.n; ++i) { if (v.all[static_cast<std::size_t>(i)] == n) { p.order.push_back(i); } } }
            if (p.keep.empty()) { for (int i = 0; i < p.n; ++i) { p.keep.push_back(i); } }
            const Result r = Decide(s, p, on, &v.all);
            for (int i : r.keep) { memo.offer.push_back(v.all[static_cast<std::size_t>(i)]); }
            // Names not in the verdict (none here) are offered below; an empty offer means "offer everything".
            if (static_cast<int>(r.keep.size()) == p.n) { memo.offer.clear(); }
        }
    }
    if (memo.offer.empty()) { return true; }
    const std::string nm = land.card.m_name.str();
    if (std::find(memo.offer.begin(), memo.offer.end(), nm) != memo.offer.end()) { return true; }
    // Offered unless it is one of the verdict's narrowed-away names: a land face the verdict never saw stays offered.
    // memo.offer holds the kept names; a name in hand that is not kept is exactly a narrowed-away one.
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && d->card.IsLand() && d->card.m_name.str() == nm) { return false; }
    }
    return true;
}

std::vector<int> TwinTargetReps(const GameState& s, const std::vector<int>& targets)
{
    std::vector<int> reps;
    for (int idx : targets)
    {
        if (idx < 0 || idx >= static_cast<int>(s.battlefield.size())) { reps.push_back(idx); continue; }
        const Permanent& p = s.battlefield[static_cast<std::size_t>(idx)];
        bool folded = false;
        for (std::size_t g = 0; g < reps.size(); ++g)
        {
            const int r = reps[g];
            if (r < 0 || r >= static_cast<int>(s.battlefield.size())) { continue; }
            const Permanent& q = s.battlefield[static_cast<std::size_t>(r)];
            if (q.controller_index != p.controller_index || q.owner_index != p.owner_index
                || q.card.m_name.str() != p.card.m_name.str())
            { continue; }
            if (!LegendCopiesInterchangeable(s, { r, idx })) { continue; }
            folded = true;
            break;
        }
        if (!folded) { reps.push_back(idx); }
    }
    return reps;
}

std::vector<int> TargetTwinFilter(const GameState& s, const std::vector<int>& targets, const char* deck)
{
    static constexpr const char* kCat = "target_twin";
    const bool on = TargetTwinOn();
    if ((!on && !CensusOn()) || targets.size() < 2 || !OptedInCached(deck, kCat)) { return targets; }
    const std::vector<int> reps = TwinTargetReps(s, targets);
    if (reps.size() == targets.size()) { return targets; }
    Proposal p;
    p.cat = kCat;
    p.n = static_cast<int>(targets.size());
    p.single_ok = true;   // an identity fold: the one kept option IS every folded option
    for (int r : reps)
    { for (int i = 0; i < p.n; ++i) { if (targets[static_cast<std::size_t>(i)] == r) { p.keep.push_back(i); break; } } }
    std::vector<std::string> labels;
    for (int t : targets)
    {
        labels.push_back(t >= 0 && t < static_cast<int>(s.battlefield.size())
                         ? s.battlefield[static_cast<std::size_t>(t)].card.m_name.str() + "#"
                               + std::to_string(s.battlefield[static_cast<std::size_t>(t)].card.m_number)
                         : std::to_string(t));
    }
    const Result r = Decide(s, p, on, &labels);
    std::vector<int> out;
    for (int i : r.keep) { out.push_back(targets[static_cast<std::size_t>(i)]); }
    return out;
}

bool EarlyLandPunisherByTags(const GameState& s, int me, const duelconf::Ctx& ctx, std::uint32_t* why)
{
    std::uint32_t w = 0;
    if (!ctx.complete) { w |= Bit(kIncompleteList); }
    using duelconf::Tag;
    // USER 2026-12-30: land-drop punishers (Burgeoning, Land Tax), hand-size punishers (The Rack, Shrieking Affliction) and
    // discard all open the hold choice between the deck's thresholds (the premise's punisher branch); severity and the
    // stall test decide inside the search, not here.
    if (ctx.Likely(duelconf::kLandDropPunish) || ctx.Likely(duelconf::kHandPunish) || ctx.Likely(duelconf::kDiscard))
    { w |= Bit(kPunisher); }
    // Archive Trap-type: only when a land of ours in hand would search (the M-C5 logic, from tags).
    if (ctx.Likely(duelconf::kSearchPunish))
    {
        const CardDatabase& db = CardDatabase::Instance();
        for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
        {
            const CardDefinition* d = db.LookupCached(c);
            if (d == nullptr || !d->card.IsLand()) { continue; }
            const duelconf::CardConf* cc = duelconf::Find(d->card.m_name.str());
            if (!d->params.fetch_land_types.empty() || d->params.land_search_count > 0 || (cc != nullptr && cc->searches))
            { w |= Bit(kPunisher); break; }
        }
    }
    // USER 2026-12-30 counter ruling: holding a land against counters is open only when the land would empty our hand
    // (N = 1; the N = 2 extreme and the mana-past-need-plus-tax test are the search's to weigh once it is open).
    if (ctx.Likely(duelconf::kCounter) && s.players[static_cast<std::size_t>(me)].hand.size() <= 1)
    { w |= Bit(kCounterEmptiesHand); }
    if (why != nullptr) { *why = w; }
    return w != 0;
}

bool EarlyLandPunisherByTags(const GameState& s, int me, const duelprov::OpponentProfile& opp, std::uint32_t* why)
{
    return EarlyLandPunisherByTags(s, me, duelconf::Build(s, me, opp), why);
}

void NoteEarlyLand(const GameState& s, int premise, std::uint32_t why)
{
    if (!CensusOn() || premise == 0) { return; }
    Proposal p;
    p.cat = "early_land";
    p.n = 2;                 // 0 = a land-drop plan, 1 = a plan that ends the phase without the drop
    p.single_ok = true;      // the ruled shape: the no-land plans go, "play the land, do nothing more" stays
    p.keep = premise == 1 ? std::vector<int>{ 0 } : std::vector<int>{ 0, 1 };
    p.reopen = premise == 2 ? (why != 0 ? why : Bit(kPunisher)) : 0;
    static const std::vector<std::string> kLabels{ "land", "no_land" };
    (void)Decide(s, p, /*enabled=*/false, &kLabels);
}
}  // namespace duelprune
