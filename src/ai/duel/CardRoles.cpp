#include "CardRoles.h"
#include "../../core/EnvFlags.h"
#include "../../core/HeuristicDefaults.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace duelroles
{
namespace
{
using json = nlohmann::json;

// The JSON vocabulary, in each enum's order (CardRoles.h). The unit test checks these against the file's own
// "vocabulary" block, so the documentation in the data file cannot drift from the reader.
const char* const kRoles[] = { "threat", "finisher", "lord", "mana", "draw_engine", "card_draw", "selection", "tutor",
    "removal", "counter", "sweeper", "bounce", "protection", "lock", "combo", "burn", "land", "fetch", "ritual",
    "value_etb", "blocker", "land_disruption", "cost_reducer", "planeswalker" };
const char* const kBenefits[] = { "static_pt", "static_evasion", "etb_team_pump", "cost_reduction", "team_mana",
    "shroud_grant", "type_grant", "animate_others", "free_deploy", "extra_land_drop", "others_etb" };
const char* const kCostRed[] = { "none", "self", "others" };
const char* const kEtb[] = { "none", "draw", "tokens", "team_pump", "destroy", "exile", "fight", "copy", "life_floor",
    "land_type", "put_creatures", "choose_color", "free_cast" };
const char* const kDies[] = { "none", "tokens", "copy_token", "shuffle_into_library", "shuffle_graveyard" };
const char* const kEvasion[] = { "flying", "trample", "haste", "deathtouch", "islandwalk", "swampwalk",
    "grants_islandwalk", "indestructible", "protection_colored" };
const char* const kBlockerNames[] = { "none", "chump", "fair", "good", "deathtouch" };
const char* const kPump[] = { "none", "self", "self_conditional", "team", "target" };
const char* const kManaKind[] = { "none", "dork", "rock", "aura", "land", "fetch", "ritual", "planeswalker",
    "scaling_dork" };
const char* const kIKind[] = { "destroy", "exile", "bounce", "damage", "fight", "minus", "counter", "edict",
    "land_type", "mill" };
const char* const kITypes[] = { "creature", "artifact", "enchantment", "land", "planeswalker", "player",
    "noncreature_permanent", "nonland_permanent", "permanent", "spell", "noncreature_spell" };
const char* const kITiming[] = { "instant", "sorcery", "etb", "cast_trigger", "activated", "attack_trigger", "static",
    "trigger" };
const char* const kPatterns[] = { "nonbasic_land", "controls_island", "forest_host_aura", "land_aura_host",
    "library_shuffle", "noncreature_spell_tapped_out", "expensive_spell", "enchantments", "artifacts",
    "noncreature_permanents", "creatures", "small_creatures", "attacks_into_deathtouch", "life_payment", "low_life",
    "library_size", "dies_when_targeted", "targeted_removal" };
const char* const kResists[] = { "shroud_others", "indestructible", "protection_colored", "uncounterable" };

template <std::size_t N> constexpr int Count(const char* const (&)[N]) { return static_cast<int>(N); }
static_assert(Count(kRoles) == kRoleCount, "CardRoles: kRoles out of sync with Role");
static_assert(Count(kBenefits) == kBenefitCount, "CardRoles: kBenefits out of sync with Benefit");
static_assert(Count(kEvasion) == kEvasionCount, "CardRoles: kEvasion out of sync with Evasion");
static_assert(Count(kITypes) == kITypeCount, "CardRoles: kITypes out of sync with IType");
static_assert(Count(kPatterns) == kPatternCount, "CardRoles: kPatterns out of sync with Pattern");
static_assert(Count(kResists) == kResistCount, "CardRoles: kResists out of sync with Resist");
static_assert(Count(kEtb) == static_cast<int>(Etb::FreeCast) + 1, "CardRoles: kEtb out of sync with Etb");
static_assert(Count(kDies) == static_cast<int>(Dies::ShuffleGraveyard) + 1, "CardRoles: kDies out of sync");
static_assert(Count(kManaKind) == static_cast<int>(ManaKind::ScalingDork) + 1, "CardRoles: kManaKind out of sync");
static_assert(Count(kIKind) == static_cast<int>(IKind::Mill) + 1, "CardRoles: kIKind out of sync");
static_assert(Count(kITiming) == static_cast<int>(ITiming::Trigger) + 1, "CardRoles: kITiming out of sync");

struct BadToken { std::string what; };

template <std::size_t N> int Index(const char* const (&names)[N], const std::string& tok, const char* field)
{
    for (std::size_t i = 0; i < N; ++i) { if (tok == names[i]) { return static_cast<int>(i); } }
    throw BadToken{ std::string(field) + ": unknown token \"" + tok + "\"" };
}
template <std::size_t N> std::uint32_t Bits(const char* const (&names)[N], const json& e, const char* field)
{
    std::uint32_t b = 0;
    if (!e.contains(field)) { return 0; }
    if (!e[field].is_array()) { throw BadToken{ std::string(field) + ": not an array" }; }
    for (const json& t : e[field])
    {
        if (!t.is_string()) { throw BadToken{ std::string(field) + ": not a string" }; }
        b |= Bit(Index(names, t.get<std::string>(), field));
    }
    return b;
}
template <class E, std::size_t N> E One(const char* const (&names)[N], const json& e, const char* field)
{
    if (!e.contains(field)) { return static_cast<E>(0); }
    if (!e[field].is_string()) { throw BadToken{ std::string(field) + ": not a string" }; }
    return static_cast<E>(Index(names, e[field].get<std::string>(), field));
}

const std::vector<CardRole>& Table();

LoadInfo& MutableInfo() { static LoadInfo info; return info; }

std::vector<CardRole> Load()
{
    LoadInfo& info = MutableInfo();
    const char* over = EnvPath("MTG_DUEL_CARD_ROLES_FILE");
    info.path = (over != nullptr && *over != '\0')
              ? std::string(over)
              : ResolveHeuristicDefaultsPath("src/cards/data/duel_card_roles.json").string();
    std::vector<CardRole> out;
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
        std::fprintf(stderr, "[duel-roles] %s: %s -- every card reads as UNCLASSIFIED (prunes fail safe)\n",
                     info.path.c_str(), info.error.c_str());
    }
    return out;
}

const std::vector<CardRole>& Table()
{
    static const std::vector<CardRole> t = Load();
    return t;
}
}  // namespace

std::string Parse(const std::string& text, std::vector<CardRole>& out)
{
    out.clear();
    try
    {
        const json root = json::parse(text);
        if (!root.contains("cards") || !root["cards"].is_object()) { return "no \"cards\" object"; }
        for (auto it = root["cards"].begin(); it != root["cards"].end(); ++it)
        {
            const json& e = it.value();
            CardRole r;
            r.name = it.key();
            try
            {
                if (!e.is_object()) { throw BadToken{ "entry is not an object" }; }
                r.roles = Bits(kRoles, e, "roles");
                r.benefits_others = Bits(kBenefits, e, "benefits_others");
                r.cost_reduction = One<CostReduction>(kCostRed, e, "cost_reduction");
                r.etb = One<Etb>(kEtb, e, "etb");
                r.etb_retrigger_helps_controller = e.value("etb_retrigger_helps_controller", false);
                r.dies = One<Dies>(kDies, e, "dies");
                r.evasion = Bits(kEvasion, e, "evasion");
                r.blocker = One<Blocker>(kBlockerNames, e, "blocker");
                r.pump = One<Pump>(kPump, e, "pump");
                r.mana = e.value("mana", 0);
                r.mana_kind = One<ManaKind>(kManaKind, e, "mana_kind");
                if (e.contains("combo_with"))
                {
                    for (const json& c : e["combo_with"]) { r.combo_with.push_back(c.get<std::string>()); }
                }
                r.lock_piece = e.value("lock_piece", false);
                if (e.contains("interaction"))
                {
                    for (const json& i : e["interaction"])
                    {
                        Interaction x;
                        x.kind = One<IKind>(kIKind, i, "kind");
                        x.targeted = i.value("targeted", false);
                        x.mass = i.value("mass", false);
                        x.types = Bits(kITypes, i, "types");
                        x.max = i.value("max", 0);
                        x.amount = i.value("amount", 0);
                        x.timing = One<ITiming>(kITiming, i, "timing");
                        x.temporary = i.value("temporary", false);
                        r.interaction.push_back(x);
                    }
                }
                r.punishes = Bits(kPatterns, e, "punishes");
                r.exposes = Bits(kPatterns, e, "exposes");
                r.resists = Bits(kResists, e, "resists");
                r.value = e.value("value", 0);
                if (r.value < 0 || r.value > 3) { throw BadToken{ "value outside 0..3" }; }
            }
            catch (const BadToken& b) { out.clear(); return r.name + ": " + b.what; }
            catch (const json::exception& x) { out.clear(); return r.name + ": " + x.what(); }
            out.push_back(std::move(r));
        }
    }
    catch (const json::exception& x) { out.clear(); return std::string("parse: ") + x.what(); }
    std::sort(out.begin(), out.end(), [](const CardRole& a, const CardRole& b) { return a.name < b.name; });
    return std::string();
}

const CardRole* Find(std::string_view name)
{
    if (name.size() > 6 && name.substr(name.size() - 6) == " (opp)") { name.remove_suffix(6); }
    const std::vector<CardRole>& t = Table();
    auto it = std::lower_bound(t.begin(), t.end(), name,
                               [](const CardRole& r, std::string_view n) { return std::string_view(r.name) < n; });
    return (it != t.end() && it->name == name) ? &*it : nullptr;
}

const LoadInfo& Info()
{
    (void)Table();
    return MutableInfo();
}

bool BenefitsOtherCreatures(const CardRole& r)
{
    return (r.benefits_others & (Bit(kStaticPt) | Bit(kStaticEvasion) | Bit(kCostReduction) | Bit(kTeamMana)
                                 | Bit(kFreeDeploy) | Bit(kOthersEtb))) != 0
        || r.cost_reduction == CostReduction::Others;
}
}  // namespace duelroles
