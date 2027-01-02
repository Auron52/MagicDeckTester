#include "Confounders.h"
#include "OpponentProfile.h"
#include "../../cards/CardDatabase.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameState.h"
#include "../../core/HeuristicDefaults.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

namespace duelconf
{
namespace
{
using json = nlohmann::json;

// The JSON vocabulary, in each enum's order (Confounders.h). The unit test checks the file's own "vocabulary" block
// against these, so the data file's documentation cannot drift from the reader.
const char* const kTags[] = { "counter", "free", "removal_instant", "removal_noncreature", "burn_face", "flash_blocker",
    "trick", "sweeper_creature", "sweeper_noncreature", "discard", "hand_punish", "land_drop_punish", "search_punish",
    "nonbasic_punish", "land_ability_punish", "island_punish", "swamp_punish", "land_hate", "graveyard_hate", "mill",
    "attack_lock" };
const char* const kSelf[] = { "land_subtype", "landfall", "land_count" };
const char* const kSpeed[] = { "sorcery", "instant", "flash", "permanent", "land" };
const char* const kCounterKind[] = { "none", "hard", "tax", "tempo", "conditional" };
const char* const kLandClass[] = { "none", "basic", "fast", "check", "shock", "triome", "tapland", "horizon", "filter",
    "fetch", "bounce", "depletion", "storage", "utility", "manland", "mdfc" };
const char* const kAct[] = { "reopen", "promote", "demote" };
const char* const kSev[] = { "tempo", "value", "game" };
const char* const kSel[] = { "fetch", "nonbasic", "basic", "island_typed", "swamp_typed", "searches_library",
    "nonmana_ability", "utility" };

template <std::size_t N> constexpr int Count(const char* const (&)[N]) { return static_cast<int>(N); }
static_assert(Count(kTags) == kTagCount, "Confounders: kTags out of sync with Tag");
static_assert(Count(kSelf) == kSelfTagCount, "Confounders: kSelf out of sync with SelfTag");
static_assert(Count(kLandClass) == static_cast<int>(LandClass::kCount), "Confounders: kLandClass out of sync");
static_assert(Count(kSel) == static_cast<int>(Sel::Utility) + 1, "Confounders: kSel out of sync");

struct Bad { std::string what; };

template <std::size_t N> int Index(const char* const (&names)[N], const std::string& tok, const char* field)
{
    for (std::size_t i = 0; i < N; ++i) { if (tok == names[i]) { return static_cast<int>(i); } }
    throw Bad{ std::string(field) + ": unknown token \"" + tok + "\"" };
}
template <std::size_t N> std::uint32_t Bits(const char* const (&names)[N], const json& e, const char* field)
{
    std::uint32_t b = 0;
    if (!e.contains(field)) { return 0; }
    if (!e[field].is_array()) { throw Bad{ std::string(field) + ": not an array" }; }
    for (const json& t : e[field])
    {
        if (!t.is_string()) { throw Bad{ std::string(field) + ": not a string" }; }
        b |= 1u << static_cast<unsigned>(Index(names, t.get<std::string>(), field));
    }
    return b;
}
template <class E, std::size_t N> E One(const char* const (&names)[N], const json& e, const char* field, E dflt)
{
    if (!e.contains(field)) { return dflt; }
    if (!e[field].is_string()) { throw Bad{ std::string(field) + ": not a string" }; }
    return static_cast<E>(Index(names, e[field].get<std::string>(), field));
}

LoadInfo& MutableInfo() { static LoadInfo info; return info; }

std::vector<CardConf> Load()
{
    LoadInfo& info = MutableInfo();
    const char* over = EnvPath("MTG_DUEL_CONFOUNDERS_FILE");
    info.path = (over != nullptr && *over != '\0')
              ? std::string(over)
              : ResolveHeuristicDefaultsPath("src/cards/data/duel_card_confounders.json").string();
    std::vector<CardConf> out;
    std::ifstream f(info.path);
    if (!f) { info.error = "cannot open"; }
    else
    {
        std::stringstream ss;
        ss << f.rdbuf();
        info.error = Parse(ss.str(), out);
    }
    info.cards = out.size();
    if (!info.error.empty())
    {
        std::fprintf(stderr, "[duel-confounders] %s: %s -- every card reads as UNKNOWN (prune categories fail safe)\n",
                     info.path.c_str(), info.error.c_str());
    }
    return out;
}

const std::vector<CardConf>& FileTable()
{
    static const std::vector<CardConf> t = Load();
    return t;
}
const std::vector<CardConf>*& TestSlot()
{
    static const std::vector<CardConf>* slot = nullptr;
    return slot;
}
const std::vector<CardConf>& Table()
{
    const std::vector<CardConf>* t = TestSlot();
    return t != nullptr ? *t : FileTable();
}
}  // namespace

std::string_view StripOpp(std::string_view n)
{
    if (n.size() > 6 && n.substr(n.size() - 6) == " (opp)") { n.remove_suffix(6); }
    return n;
}

std::string Parse(const std::string& text, std::vector<CardConf>& out)
{
    out.clear();
    try
    {
        const json root = json::parse(text);
        if (!root.contains("cards") || !root["cards"].is_object()) { return "no \"cards\" object"; }
        for (auto it = root["cards"].begin(); it != root["cards"].end(); ++it)
        {
            const json& e = it.value();
            CardConf c;
            c.name = it.key();
            try
            {
                if (!e.is_object()) { throw Bad{ "entry is not an object" }; }
                c.speed = One<Speed>(kSpeed, e, "speed", Speed::Sorcery);
                c.tags = Bits(kTags, e, "tags");
                c.self = Bits(kSelf, e, "self");
                c.self_subtype = e.value("self_subtype", std::string());
                c.counter = One<CounterKind>(kCounterKind, e, "counter", CounterKind::None);
                c.tax = e.value("tax", 0);
                c.land = One<LandClass>(kLandClass, e, "land", LandClass::None);
                c.searches = e.value("searches", false);
                c.nonmana = e.value("nonmana", false);
                if (c.counter != CounterKind::None) { c.tags |= TagBit(kCounter); }
                if ((c.land == LandClass::None) != (c.speed != Speed::Land))
                { throw Bad{ "speed \"land\" and a land class go together" }; }
                if (c.HasSelf(kSelfLandSubtype) && c.self_subtype.empty()) { throw Bad{ "land_subtype needs self_subtype" }; }
                if (e.contains("land_rules"))
                {
                    if (!e["land_rules"].is_array()) { throw Bad{ "land_rules: not an array" }; }
                    for (const json& r : e["land_rules"])
                    {
                        LandRule lr;
                        lr.affects = One<Sel>(kSel, r, "affects", Sel::Nonbasic);
                        lr.act = One<Act>(kAct, r, "act", Act::Reopen);
                        lr.sev = One<Severity>(kSev, r, "sev", Severity::Value);
                        if (!r.contains("affects")) { throw Bad{ "land_rules: no \"affects\"" }; }
                        c.rules.push_back(lr);
                    }
                }
            }
            catch (const Bad& b) { out.clear(); return c.name + ": " + b.what; }
            catch (const json::exception& x) { out.clear(); return c.name + ": " + x.what(); }
            out.push_back(std::move(c));
        }
    }
    catch (const json::exception& x) { out.clear(); return std::string("parse: ") + x.what(); }
    std::sort(out.begin(), out.end(), [](const CardConf& a, const CardConf& b) { return a.name < b.name; });
    return std::string();
}

const CardConf* Find(std::string_view name)
{
    name = StripOpp(name);
    const std::vector<CardConf>& t = Table();
    auto it = std::lower_bound(t.begin(), t.end(), name,
                               [](const CardConf& r, std::string_view n) { return std::string_view(r.name) < n; });
    return (it != t.end() && it->name == name) ? &*it : nullptr;
}

const LoadInfo& Info()
{
    (void)FileTable();
    return MutableInfo();
}

void SetTableForTest(const std::vector<CardConf>* t) { TestSlot() = t; }

const char* TagName(int t) { return (t >= 0 && t < kTagCount) ? kTags[t] : "?"; }
const char* LandClassName(LandClass c)
{
    const int i = static_cast<int>(c);
    return (i >= 0 && i < static_cast<int>(LandClass::kCount)) ? kLandClass[i] : "?";
}
bool Narrowable(LandClass c) { return c >= LandClass::Basic && c <= LandClass::Fetch; }

bool Ctx::CanRespondNow(Tag t) const
{
    const TagCount& c = tag[static_cast<std::size_t>(t)];
    if (c.board > 0) { return true; }   // an on-board source (an activated ability, a Vial): conservative
    const bool in_hand = c.known > 0 || (c.unseen > 0 && opp_hand > 0);
    if (!in_hand) { return false; }
    if (opp_untapped_mana > 0) { return true; }
    // Tapped out: only a free card with this tag can answer. The table marks free cards with kFree; a likely free card
    // is counted without matching it to `t` (conservative: any likely free card keeps the window open).
    const TagCount& f = tag[static_cast<std::size_t>(kFree)];
    return f.known > 0 || (f.unseen > 0 && opp_hand > 0);
}

Ctx BuildFromList(const GameState& s, int me, const std::vector<std::pair<std::string, int>>& list)
{
    Ctx c;
    const int opp = 1 - me;
    const Player& op = s.players[static_cast<std::size_t>(opp)];
    c.has_list = !list.empty();
    c.opp_hand = static_cast<int>(op.hand.size());
    // Public copies per printed name: battlefield (owner = opp), graveyard, exile (a projection's " (opp)" name), known
    // hand cards.
    std::map<std::string, int, std::less<>> pub, board, known;
    const CardDatabase& db = CardDatabase::Instance();
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != opp && p.owner_index != opp) { continue; }
        const std::string n(StripOpp(p.card.m_name.str()));
        if (p.controller_index == opp)
        {
            ++board[n];
            if (p.card.IsLand()) { ++c.opp_lands; }
            if (!p.tapped)
            {
                if (p.card.IsLand()) { ++c.opp_untapped_mana; }
                else if (!p.entered_this_turn)
                {
                    const CardDefinition* d = db.Lookup(n);
                    if (d != nullptr && (d->tmpl == CardTemplate::ManaDork || d->params.mana_rock)) { ++c.opp_untapped_mana; }
                }
            }
        }
        if (p.owner_index == opp) { ++pub[n]; }
    }
    for (const Card& k : op.graveyard) { ++pub[std::string(StripOpp(k.m_name.str()))]; }
    for (const Card& k : s.exile)
    {
        const std::string_view full = k.m_name.str();
        if (StripOpp(full).size() != full.size()) { ++pub[std::string(StripOpp(full))]; }
    }
    for (const Card& k : op.hand)
    {
        if (!k.m_public_known) { continue; }
        const std::string n(StripOpp(k.m_name.str()));
        ++known[n];
        ++pub[n];
    }
    auto count_of = [](const std::map<std::string, int, std::less<>>& m, const std::string& n)
    {
        auto it = m.find(n);
        return it == m.end() ? 0 : it->second;
    };
    for (const auto& [name, copies] : list)
    {
        if (copies <= 0) { continue; }
        const CardConf* cc = Find(name);
        if (cc == nullptr)
        {
            if (c.complete) { c.first_unknown = name; }
            c.complete = false;
            continue;
        }
        const int on_board = count_of(board, name);
        const int in_known = count_of(known, name);
        const int unseen = std::max(0, copies - count_of(pub, name));
        for (int t = 0; t < kTagCount; ++t)
        {
            if (!cc->Has(static_cast<Tag>(t))) { continue; }
            TagCount& tc = c.tag[static_cast<std::size_t>(t)];
            tc.board += on_board;
            tc.known += in_known;
            tc.unseen += unseen;
        }
        Grade g = on_board > 0 ? Grade::Board : in_known > 0 ? Grade::Known : unseen > 0 ? Grade::Likely : Grade::Gone;
        if (g == Grade::Gone) { continue; }
        for (const LandRule& r : cc->rules) { c.land_rules.push_back({ r, g, name }); }
        if (cc->counter == CounterKind::Tax) { c.max_tax = std::max(c.max_tax, cc->tax); }
    }
    return c;
}

Ctx Build(const GameState& s, int me, const duelprov::OpponentProfile& opp)
{
    Ctx c = BuildFromList(s, me, opp.decklist);
    if (!c.has_list) { c.complete = false; c.first_unknown = "<no opponent list>"; }
    return c;
}

std::string Describe(const Ctx& c)
{
    std::string out;
    if (!c.complete) { out += "incomplete(" + c.first_unknown + ")"; }
    for (int t = 0; t < kTagCount; ++t)
    {
        const TagCount& tc = c.tag[static_cast<std::size_t>(t)];
        if (tc.board + tc.known + tc.unseen == 0) { continue; }
        if (!out.empty()) { out += ' '; }
        out += kTags[t];
        out += '=' + std::to_string(tc.board) + '/' + std::to_string(tc.known) + '/' + std::to_string(tc.unseen);
    }
    for (const Ctx::ActiveRule& r : c.land_rules)
    {
        out += " rule[" + r.card + ":" + kSel[static_cast<int>(r.rule.affects)] + ":" + kAct[static_cast<int>(r.rule.act)]
             + ":" + kSev[static_cast<int>(r.rule.sev)] + "]";
    }
    return out;
}
}  // namespace duelconf
