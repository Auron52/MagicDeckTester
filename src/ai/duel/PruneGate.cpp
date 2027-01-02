#include "PruneGate.h"
#include "../DecisionProviders.h"      // DecisionUnpruned
#include "../HeuristicArm.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameLogger.h"     // HumanPlayActive
#include "../../core/GameState.h"
#include "../../core/HeuristicDefaults.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>

namespace duelprune
{
namespace
{
const char* const kReasons[] = { "human", "unpruned", "incomplete_list", "colour_need", "own_land_matters", "opp_reopen",
    "opp_promote", "opp_demote", "counter_empties_hand", "punisher", "unclassified_option", "category" };
static_assert(sizeof(kReasons) / sizeof(kReasons[0]) == static_cast<std::size_t>(kReasonCount),
              "PruneGate: kReasons out of sync with Reason");

// ---- census root registry ---------------------------------------------------------------------------------------------
struct Rec
{
    std::string cat;
    std::uint64_t sig = 0;
    int n = 0;
    std::string keep, all;
    std::uint32_t reopen = 0;
    bool narrowed = false;
};
}  // namespace

struct CensusRoot::Impl
{
    const GameState* real = nullptr;
    std::string job, side;
    int gi = 0, round = 0;
    int turn0 = 0;
    std::vector<int> hand0;                 // our hand's card numbers at the half-turn's start
    std::map<std::string, int> lands0;      // our land names on the battlefield at the start
    std::mutex mu;
    std::vector<Rec> recs;
    std::map<std::string, std::array<long long, 3>> counts;   // cat -> evals / would-narrow / reopened (this thread)
};

namespace
{
thread_local CensusRoot::Impl* t_root = nullptr;
std::mutex& RegMu() { static std::mutex m; return m; }
std::vector<CensusRoot::Impl*>& Registry() { static std::vector<CensusRoot::Impl*> r; return r; }

// int13k-g: the process-wide per-category totals (every route: Decide and NoteCount), one line per category at exit.
struct Totals
{
    std::mutex mu;
    std::map<std::string, std::array<long long, 3>> c;   // cat -> evals / would-narrow / reopened
    ~Totals()
    {
        for (const auto& [cat, v] : c)
        {
            std::fprintf(stderr, "[prune-census-total] cat=%s evals=%lld would_narrow=%lld reopened=%lld\n", cat.c_str(),
                         v[0], v[1], v[2]);
        }
    }
};
Totals& ProcTotals() { static Totals t; return t; }
void AddTotals(const std::string& cat, long long evals, long long narrowed, long long reopened)
{
    Totals& t = ProcTotals();
    std::lock_guard<std::mutex> g(t.mu);
    auto& v = t.c[cat];
    v[0] += evals; v[1] += narrowed; v[2] += reopened;
}

std::string Join(const std::vector<int>& idx, const std::vector<std::string>* labels)
{
    std::string out;
    for (int i : idx)
    {
        if (!out.empty()) { out += '|'; }
        if (labels != nullptr && i >= 0 && i < static_cast<int>(labels->size())) { out += (*labels)[static_cast<std::size_t>(i)]; }
        else { out += std::to_string(i); }
    }
    return out;
}

void Record(const GameState& s, const Proposal& p, const Result& r, const std::vector<std::string>* labels)
{
    const std::uint64_t sig = RootSig(s);
    AddTotals(p.cat, 1, (p.keep.size() < static_cast<std::size_t>(p.n) && !p.reorder_only) ? 1 : 0,
              (p.reopen & ~kInfoBits) != 0 ? 1 : 0);   // int13k-g: the process totals
    CensusRoot::Impl* root = nullptr;
    if (t_root != nullptr)
    {
        auto& c = t_root->counts[p.cat];
        ++c[0];
        if (p.keep.size() < static_cast<std::size_t>(p.n) && !p.reorder_only) { ++c[1]; }
        if ((p.reopen & ~kInfoBits) != 0) { ++c[2]; }
        if (t_root->real != nullptr && RootSig(*t_root->real) == sig) { root = t_root; }
    }
    if (root == nullptr)
    {
        // A lane thread (duel-parworlds) has no thread-local root: match against every registered root of the same turn.
        std::lock_guard<std::mutex> g(RegMu());
        for (CensusRoot::Impl* q : Registry())
        {
            if (q->real == nullptr || q->real->turn_number != s.turn_number) { continue; }
            if (RootSig(*q->real) == sig) { root = q; break; }
        }
    }
    if (root == nullptr) { return; }
    std::lock_guard<std::mutex> g(root->mu);
    for (const Rec& x : root->recs) { if (x.cat == p.cat && x.sig == sig) { return; } }
    if (root->recs.size() >= 32) { return; }
    Rec x;
    x.cat = p.cat;
    x.sig = sig;
    x.n = p.n;
    std::vector<int> all(static_cast<std::size_t>(std::max(0, p.n)));
    for (int i = 0; i < p.n; ++i) { all[static_cast<std::size_t>(i)] = i; }
    x.all = Join(all, labels);
    // The keep set the category PROPOSED (what it would offer with its lever on and no reopen), not r.keep (which in
    // census mode is the full menu).
    x.keep = Join(p.reorder_only ? (p.order.empty() ? all : p.order) : p.keep, labels);
    x.reopen = p.reopen;
    x.narrowed = !p.reorder_only && static_cast<int>(p.keep.size()) < p.n;
    (void)r;
    root->recs.push_back(std::move(x));
}

// ---- deck opt-in --------------------------------------------------------------------------------------------------------
using json = nlohmann::json;
std::mutex& OptMu() { static std::mutex m; return m; }
std::string& OptOverride() { static std::string s; return s; }
bool& OptOverrideSet() { static bool b = false; return b; }
json LoadOptIn()
{
    std::string text;
    if (OptOverrideSet()) { text = OptOverride(); }
    else
    {
        const char* over = EnvPath("MTG_DUEL_PRUNE_OPTIN_FILE");
        const std::string path = (over != nullptr && *over != '\0')
                               ? std::string(over)
                               : ResolveHeuristicDefaultsPath("src/cards/data/duel_prune_optin.json").string();
        std::ifstream f(path);
        if (!f)
        {
            std::fprintf(stderr, "[duel-prune] %s: cannot open -- no deck opts into any category\n", path.c_str());
            return json::object();
        }
        std::stringstream ss;
        ss << f.rdbuf();
        text = ss.str();
    }
    try
    {
        json j = json::parse(text);
        if (!j.contains("decks") || !j["decks"].is_object())
        {
            std::fprintf(stderr, "[duel-prune] opt-in: no \"decks\" object -- no deck opts in\n");
            return json::object();
        }
        return j["decks"];
    }
    catch (const json::exception& x)
    {
        std::fprintf(stderr, "[duel-prune] opt-in parse: %s -- no deck opts in\n", x.what());
        return json::object();
    }
}
json*& OptCache() { static json* c = nullptr; return c; }
const json& OptTable()
{
    std::lock_guard<std::mutex> g(OptMu());
    if (OptCache() == nullptr) { OptCache() = new json(LoadOptIn()); }
    return *OptCache();
}
}  // namespace

const char* ReasonName(int r) { return (r >= 0 && r < kReasonCount) ? kReasons[r] : "?"; }
std::string ReasonText(std::uint32_t bits)
{
    std::string out;
    for (int i = 0; i < kReasonCount; ++i)
    {
        if ((bits & (1u << static_cast<unsigned>(i))) == 0) { continue; }
        if (!out.empty()) { out += ','; }
        out += kReasons[i];
    }
    return out.empty() ? std::string("-") : out;
}

bool CensusOn()
{
    static const bool on = EnvOn("MTG_DUEL_PRUNE_CENSUS");
    return on;
}
void NoteCount(const char* cat, long long evals, long long narrowed, long long reopened)
{
    if (!CensusOn() || cat == nullptr) { return; }
    AddTotals(cat, evals, narrowed, reopened);
    if (t_root != nullptr)   // the half-turn's [prune-census-sum] (this thread's root only, as Decide's counts)
    {
        auto& c = t_root->counts[cat];
        c[0] += evals; c[1] += narrowed; c[2] += reopened;
    }
}
bool LandCanonOn()
{
    static const bool env = EnvOn("MTG_DUEL_PC_LAND_CANON", false);
    return heurarm::Flag(heurarm::DUEL_PC_LAND_CANON, env);
}
bool TargetTwinOn()
{
    static const bool env = EnvOn("MTG_DUEL_PC_TARGET_TWIN", false);
    return heurarm::Flag(heurarm::DUEL_PC_TARGET_TWIN, env);
}
bool EarlyLandTagsOn()
{
    static const bool env = EnvOn("MTG_DUEL_PC_EARLY_LAND_TAGS", false);
    return heurarm::Flag(heurarm::DUEL_PC_EARLY_LAND_TAGS, env);
}

bool OptedIn(const char* deck, const char* cat)
{
    if (deck == nullptr || cat == nullptr) { return false; }
    const json& t = OptTable();
    auto d = t.find(deck);
    if (d == t.end() || !d->is_object()) { return false; }
    auto c = d->find(cat);
    if (c == d->end()) { return false; }
    if (c->is_boolean()) { return c->get<bool>(); }
    return c->is_object() && c->value("enabled", true);
}
int OptParam(const char* deck, const char* cat, const char* key, int dflt)
{
    if (!OptedIn(deck, cat)) { return dflt; }
    const json& c = OptTable()[deck][cat];
    if (!c.is_object() || !c.contains(key)) { return dflt; }
    const json& v = c[key];
    if (v.is_boolean()) { return v.get<bool>() ? 1 : 0; }
    return v.is_number_integer() ? v.get<int>() : dflt;
}
void SetOptInForTest(const std::string& json_text)
{
    std::lock_guard<std::mutex> g(OptMu());
    OptOverride() = json_text;
    OptOverrideSet() = !json_text.empty();
    delete OptCache();
    OptCache() = nullptr;
}

Result Decide(const GameState& s, const Proposal& p, bool enabled, const std::vector<std::string>* labels)
{
    Result r;
    const int n = std::max(0, p.n);
    auto identity = [&]
    {
        r.keep.resize(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) { r.keep[static_cast<std::size_t>(i)] = i; }
    };
    Proposal q = p;   // the census records the proposal with the structural reopen reasons added
    if (HumanPlayActive()) { q.reopen |= Bit(kHuman); }
    else if (DecisionUnpruned()) { q.reopen |= Bit(kUnpruned); }
    const bool census = CensusOn();
    const bool reopened = (q.reopen & ~kInfoBits) != 0;
    if (!enabled || reopened || n == 0)
    {
        identity();
        r.reopened = reopened;
        if (census && n > 0) { Record(s, q, r, labels); }
        return r;
    }
    // Enabled and not reopened: the category's keep set, validated.
    std::vector<char> in(static_cast<std::size_t>(n), 0);
    std::vector<int> order = p.order;
    if (order.empty()) { order.resize(static_cast<std::size_t>(n)); for (int i = 0; i < n; ++i) { order[static_cast<std::size_t>(i)] = i; } }
    if (p.reorder_only)
    {
        for (int i : order) { if (i >= 0 && i < n && !in[static_cast<std::size_t>(i)]) { in[static_cast<std::size_t>(i)] = 1; r.keep.push_back(i); } }
        for (int i = 0; i < n; ++i) { if (!in[static_cast<std::size_t>(i)]) { r.keep.push_back(i); } }   // never drop one
    }
    else
    {
        for (int i : p.keep) { if (i >= 0 && i < n && !in[static_cast<std::size_t>(i)]) { in[static_cast<std::size_t>(i)] = 1; r.keep.push_back(i); } }
        if (p.idle >= 0 && p.idle < n && !in[static_cast<std::size_t>(p.idle)])
        { in[static_cast<std::size_t>(p.idle)] = 1; r.keep.push_back(p.idle); }   // "do nothing more" is never pruned
        // NO GREEDY: at least two searched options unless the one-option shape is declared.
        const std::size_t floor = (p.single_ok || n < 2) ? 1u : 2u;
        for (int i : order)
        {
            if (r.keep.size() >= floor) { break; }
            if (i >= 0 && i < n && !in[static_cast<std::size_t>(i)]) { in[static_cast<std::size_t>(i)] = 1; r.keep.push_back(i); }
        }
        if (r.keep.empty()) { identity(); }
    }
    r.narrowed = static_cast<int>(r.keep.size()) < n;
    for (int i = 0; i < static_cast<int>(r.keep.size()); ++i) { if (r.keep[static_cast<std::size_t>(i)] != i) { r.reordered = true; break; } }
    if (census) { Record(s, q, r, labels); }
    return r;
}

std::uint64_t RootSig(const GameState& s)
{
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&](std::uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); };
    mix(static_cast<std::uint64_t>(s.turn_number));
    mix(static_cast<std::uint64_t>(s.active_player_index));
    const Player& me = s.players[0];
    mix(static_cast<std::uint64_t>(me.lands_played_this_turn));
    std::vector<int> nums;
    nums.reserve(me.hand.size() + 16);
    for (const Card& c : me.hand) { nums.push_back(c.m_number); }
    std::sort(nums.begin(), nums.end());
    mix(nums.size());
    for (int v : nums) { mix(static_cast<std::uint64_t>(v)); }
    nums.clear();
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0) { nums.push_back(p.card.m_number); } }
    std::sort(nums.begin(), nums.end());
    mix(0xB0A5Dull + nums.size());
    for (int v : nums) { mix(static_cast<std::uint64_t>(v)); }
    return h;
}

CensusRoot::CensusRoot(const GameState* real, const char* job, int gi, int round, const char* side)
{
    if (!CensusOn() || real == nullptr) { return; }
    m_impl = new Impl;
    m_impl->real = real;
    m_impl->job = job != nullptr ? job : "-";
    m_impl->side = side != nullptr ? side : "?";
    m_impl->gi = gi;
    m_impl->round = round;
    m_impl->turn0 = real->turn_number;
    for (const Card& c : real->players[0].hand) { m_impl->hand0.push_back(c.m_number); }
    for (const Permanent& p : real->battlefield)
    { if (p.controller_index == 0 && p.card.IsLand()) { ++m_impl->lands0[p.card.m_name.str()]; } }
    t_root = m_impl;
    std::lock_guard<std::mutex> g(RegMu());
    Registry().push_back(m_impl);
}

CensusRoot::~CensusRoot()
{
    if (m_impl == nullptr) { return; }
    {
        std::lock_guard<std::mutex> g(RegMu());
        auto& r = Registry();
        r.erase(std::remove(r.begin(), r.end(), m_impl), r.end());
    }
    if (t_root == m_impl) { t_root = nullptr; }
    // What actually happened this half-turn: our cards that left the hand (by name) and the lands that entered.
    const GameState& s = *m_impl->real;
    std::string left, lands;
    {
        std::vector<int> now;
        for (const Card& c : s.players[0].hand) { now.push_back(c.m_number); }
        std::sort(now.begin(), now.end());
        // A card's name is read from wherever it went (battlefield / graveyard / exile); unknown -> its number.
        for (int num : m_impl->hand0)
        {
            if (std::binary_search(now.begin(), now.end(), num)) { continue; }
            std::string nm = std::to_string(num);
            for (const Permanent& p : s.battlefield) { if (p.card.m_number == num && p.owner_index == 0) { nm = p.card.m_name.str(); break; } }
            if (nm == std::to_string(num))
            { for (const Card& c : s.players[0].graveyard) { if (c.m_number == num) { nm = c.m_name.str(); break; } } }
            if (!left.empty()) { left += '|'; }
            left += nm;
        }
        std::map<std::string, int> lands1;
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index == 0 && p.card.IsLand()) { ++lands1[p.card.m_name.str()]; } }
        for (const auto& [nm, k] : lands1)
        {
            const auto it = m_impl->lands0.find(nm);
            const int before = it == m_impl->lands0.end() ? 0 : it->second;
            for (int i = before; i < k; ++i) { if (!lands.empty()) { lands += '|'; } lands += nm; }
        }
    }
    // Every value is one whitespace-free token (card names have spaces: ' ' -> '_'), so the line parses as key=value.
    const auto tok = [](std::string v) {
        if (v.empty()) { return std::string("-"); }
        std::replace(v.begin(), v.end(), ' ', '_');
        return v;
    };
    const std::string job = tok(m_impl->job), side = tok(m_impl->side);
    for (const Rec& x : m_impl->recs)
    {
        std::fprintf(stderr, "[prune-census] job=%s gi=%d round=%d side=%s cat=%s n=%d narrowed=%d reopen=%s keep=%s all=%s "
                     "left_hand=%s lands_in=%s\n", job.c_str(), m_impl->gi, m_impl->round, side.c_str(),
                     x.cat.c_str(), x.n, x.narrowed ? 1 : 0, tok(ReasonText(x.reopen)).c_str(), tok(x.keep).c_str(),
                     tok(x.all).c_str(), tok(left).c_str(), tok(lands).c_str());
    }
    for (const auto& [cat, c] : m_impl->counts)
    {
        std::fprintf(stderr, "[prune-census-sum] job=%s gi=%d round=%d side=%s cat=%s evals=%lld would_narrow=%lld reopened=%lld\n",
                     job.c_str(), m_impl->gi, m_impl->round, side.c_str(), cat.c_str(), c[0], c[1], c[2]);
    }
    delete m_impl;
    m_impl = nullptr;
}
}  // namespace duelprune
