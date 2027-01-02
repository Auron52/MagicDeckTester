// The duel wire protocol v1 codecs (DuelWire.h; docs/design/duel-protocol-v1.md).
#include "DuelWire.h"

#include "../cards/CardDatabase.h"
#include "../core/GameState.h"
#include "../core/HandEntry.h"   // NcLibraryTopRevealed, duelhook (duel-nc.md 7.9.1)
#include "../core/SubtypeRegistry.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <map>
#include <set>

namespace duel::wire
{
namespace
{
const char* const kTypeNames[] = { "Land", "Creature", "Instant", "Sorcery", "Enchantment", "Artifact",
                                   "Planeswalker", "Battle", "Kindred" };
const char* const kSuperNames[] = { "Legendary", "Basic", "Snow", "World" };
const char* const kColorNames[] = { "White", "Blue", "Black", "Red", "Green", "Colorless" };
const char* const kKeywordNames[] = {
    "Haste", "Flying", "Trample", "Deathtouch", "Lifelink", "FirstStrike", "DoubleStrike", "Vigilance", "Reach",
    "Defender", "Indestructible", "Flash", "Menace", "Prowess", "Exalted", "Suspend", "Splice", "Storm", "Hexproof",
    "Enchant", "Equip", "UmbraArmor", "Rampage", "CumulativeUpkeep", "Strive", "Treasure", "Metalcraft", "Regenerate",
    "Bestow", "Cycling", "Devoid", "Investigate", "Persist", "Evoke", "Convoke", "Ward", "Fear", "Transmute",
    "Eternalize", "Jump", "AuraSwap", "Landfall", "Reconfigure", "Madness", "Landwalk", "Swampwalk", "Morbid",
    "Companion", "Islandwalk", "Unearth", "Champion", "Multikicker", "Squad",
    "ProtectionFromColoredSpells", "Rebound" };
static_assert(sizeof(kKeywordNames) / sizeof(kKeywordNames[0]) == static_cast<std::size_t>(Keyword::KeywordCount_),
              "a Keyword was added: name it on the duel wire (kKeywordNames, in enum order)");
static_assert(sizeof(kTypeNames) / sizeof(kTypeNames[0]) == static_cast<std::size_t>(CardType::Kindred) + 1,
              "a CardType was added: name it on the duel wire");
static_assert(sizeof(kSuperNames) / sizeof(kSuperNames[0]) == static_cast<std::size_t>(Supertype::World) + 1,
              "a Supertype was added: name it on the duel wire");
static_assert(sizeof(kColorNames) / sizeof(kColorNames[0]) == static_cast<std::size_t>(Color::Colorless) + 1,
              "a Color was added: name it on the duel wire");
const char* const kCounterNames[] = { "PlusOnePlusOne", "MinusOneMinusOne", "Loyalty", "Poison", "Depletion", "Coin" };
static_assert(sizeof(kCounterNames) / sizeof(kCounterNames[0]) == static_cast<std::size_t>(Counter::Type::Coin) + 1,
              "a Counter::Type was added: name it on the duel wire");

template <std::size_t N>
json MaskToNames(std::uint64_t mask, const char* const (&names)[N])
{
    json a = json::array();
    for (std::size_t i = 0; i < 64; ++i)
    {
        if ((mask & (std::uint64_t{ 1 } << i)) == 0) { continue; }
        if (i >= N) { throw ProtocolGap("mask bit " + std::to_string(i) + " has no wire name"); }
        a.push_back(names[i]);
    }
    return a;
}
template <std::size_t N>
int IndexOfName(const std::string& s, const char* const (&names)[N], const char* what)
{
    for (std::size_t i = 0; i < N; ++i) { if (s == names[i]) { return static_cast<int>(i); } }
    throw ProtocolGap(std::string("unknown ") + what + " name '" + s + "'");
}
template <std::size_t N>
std::uint64_t NamesToMask(const json& a, const char* const (&names)[N], const char* what)
{
    std::uint64_t m = 0;
    for (const json& x : a) { m |= std::uint64_t{ 1 } << IndexOfName(x.get<std::string>(), names, what); }
    return m;
}

json CostToJson(const ManaCost& c)
{
    json j = json::object();
    const ManaCost d{};
#define MW_INT(f) if (c.f != d.f) { j[#f] = static_cast<int>(c.f); }
    MW_INT(generic) MW_INT(white) MW_INT(blue) MW_INT(black) MW_INT(red) MW_INT(green) MW_INT(colorless)
    MW_INT(x_pips) MW_INT(hybrid_count) MW_INT(phyrexian_count) MW_INT(twobrid_count) MW_INT(snow_pips)
#undef MW_INT
    if (c.has_x) { j["has_x"] = true; }
    auto arr = [&](const char* k, const std::uint8_t* a, std::size_t n)
    {
        bool any = false;
        for (std::size_t i = 0; i < n; ++i) { any = any || a[i] != 0; }
        if (!any) { return; }
        json v = json::array();
        for (std::size_t i = 0; i < n; ++i) { v.push_back(static_cast<int>(a[i])); }
        j[k] = v;
    };
    arr("hybrid_pair", c.hybrid_pair, sizeof(c.hybrid_pair));
    arr("phyrexian_color", c.phyrexian_color, sizeof(c.phyrexian_color));
    arr("twobrid_color", c.twobrid_color, sizeof(c.twobrid_color));
    return j;
}
ManaCost CostFromJson(const json& j)
{
    ManaCost c{};
#define MR_INT(f) if (j.contains(#f)) { c.f = static_cast<decltype(c.f)>(j.at(#f).get<int>()); }
    MR_INT(generic) MR_INT(white) MR_INT(blue) MR_INT(black) MR_INT(red) MR_INT(green) MR_INT(colorless)
    MR_INT(x_pips) MR_INT(hybrid_count) MR_INT(phyrexian_count) MR_INT(twobrid_count) MR_INT(snow_pips)
#undef MR_INT
    c.has_x = j.value("has_x", false);
    auto arr = [&](const char* k, std::uint8_t* a, std::size_t n)
    {
        if (!j.contains(k)) { return; }
        const json& v = j.at(k);
        if (v.size() != n) { throw ProtocolGap(std::string("cost array ") + k + " has the wrong length"); }
        for (std::size_t i = 0; i < n; ++i) { a[i] = static_cast<std::uint8_t>(v.at(i).get<int>()); }
    };
    arr("hybrid_pair", c.hybrid_pair, sizeof(c.hybrid_pair));
    arr("phyrexian_color", c.phyrexian_color, sizeof(c.phyrexian_color));
    arr("twobrid_color", c.twobrid_color, sizeof(c.twobrid_color));
    return c;
}

std::string SubtypeName(std::uint16_t id)
{
    SubtypeSet one;
    one.push_back_id(id);
    return *one.begin();
}
}  // namespace

void HideFaceDownCardIdentity(Card& c)
{
    const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
    if (def == nullptr || def->params.face_down_real_name.empty() || c.m_public_known) { return; }
    c.Rename("Face-down creature");
}

std::string Hex64(std::uint64_t v)
{
    char b[24];
    std::snprintf(b, sizeof b, "%016" PRIx64, v);
    return b;
}
std::uint64_t FromHex64(const std::string& s) { return std::stoull(s, nullptr, 16); }

json CardToJson(const Card& c)
{
    json j;
    j["name"] = c.m_name.str();
    j["n"] = c.m_number;
    if (c.m_type_mask != 0) { j["types"] = MaskToNames(c.m_type_mask, kTypeNames); }
    if (c.m_supertype_mask != 0) { j["super"] = MaskToNames(c.m_supertype_mask, kSuperNames); }
    if (c.m_color_mask != 0) { j["colors"] = MaskToNames(c.m_color_mask, kColorNames); }
    if (c.m_keyword_mask != 0) { j["kw"] = MaskToNames(c.m_keyword_mask, kKeywordNames); }
    if (c.m_power) { j["p"] = *c.m_power; }
    if (c.m_toughness) { j["t"] = *c.m_toughness; }
    json cost = CostToJson(c.m_mana_cost);
    if (!cost.empty()) { j["cost"] = std::move(cost); }
    if (!c.m_subtypes.empty() || c.m_subtypes.AllNonbasicLandTypes())
    {
        json s = json::array();
        for (const auto& nm : c.m_subtypes) { s.push_back(std::string(nm)); }
        j["sub"] = s;
        if (c.m_subtypes.AllNonbasicLandTypes()) { j["sub_all_nonbasic_land"] = true; }
    }
    if (c.m_is_staged) { j["staged"] = true; }
    if (c.m_public_known) { j["public_known"] = true; }   // duel NC (duel-nc.md 7.5): the other side knows it
    if (c.m_priv_hand) { j["priv_hand"] = true; }         // duel NC keep evidence (duel-nc.md 7.9): came out of the hand
    if (c.m_impulse_no_land) { j["impulse_no_land"] = true; }
    if (c.m_staged_expiry != 0) { j["staged_expiry"] = c.m_staged_expiry; }
    if (c.m_ts_mask != 0 || c.m_ts_saved_power != 0 || c.m_ts_saved_tough != 0)
    { j["ts"] = { { "mask", c.m_ts_mask }, { "p", c.m_ts_saved_power }, { "t", c.m_ts_saved_tough } }; }
    return j;
}

Card CardFromJson(const json& j)
{
    Card c;
    c.m_name = j.at("name").get<std::string>();
    // A default Card (empty name) keeps m_name_hash 0, so a default round-trips (RehashName("") is not 0).
    if (!c.m_name.str().empty()) { c.RehashName(); }
    c.m_number = j.at("n").get<int>();
    if (j.contains("types")) { c.m_type_mask = static_cast<std::uint32_t>(NamesToMask(j["types"], kTypeNames, "type")); }
    if (j.contains("super"))
    { c.m_supertype_mask = static_cast<std::uint32_t>(NamesToMask(j["super"], kSuperNames, "supertype")); }
    if (j.contains("colors"))
    { c.m_color_mask = static_cast<std::uint32_t>(NamesToMask(j["colors"], kColorNames, "colour")); }
    if (j.contains("kw")) { c.m_keyword_mask = NamesToMask(j["kw"], kKeywordNames, "keyword"); }
    if (j.contains("p")) { c.m_power = j["p"].get<int>(); }
    if (j.contains("t")) { c.m_toughness = j["t"].get<int>(); }
    if (j.contains("cost")) { c.m_mana_cost = CostFromJson(j["cost"]); }
    if (j.contains("sub"))
    {
        for (const json& s : j["sub"])
        {
            const std::string nm = s.get<std::string>();
            const std::uint16_t id = SubtypeRegistry::Instance().Id(nm);
            if (id == 0) { throw ProtocolGap("unknown subtype '" + nm + "'"); }
            c.m_subtypes.push_back_id(id);
        }
        if (j.value("sub_all_nonbasic_land", false)) { c.m_subtypes.SetAllNonbasicLandTypes(true); }
    }
    c.m_is_staged = j.value("staged", false);
    c.m_public_known = j.value("public_known", false);
    c.m_priv_hand = j.value("priv_hand", false);
    c.m_impulse_no_land = j.value("impulse_no_land", false);
    c.m_staged_expiry = j.value("staged_expiry", 0);
    if (j.contains("ts"))
    {
        const json& t = j["ts"];
        c.m_ts_mask = static_cast<std::uint8_t>(t.at("mask").get<int>());
        c.m_ts_saved_power = static_cast<std::int8_t>(t.at("p").get<int>());
        c.m_ts_saved_tough = static_cast<std::int8_t>(t.at("t").get<int>());
    }
    return c;
}

// Every Permanent data member except `card`, `counters` and the two interned names: (wire name, member, json type).
// (chosen_color / chosen_player sat in pad bytes, so the size guard missed them until 2026-12-10: a public "as this
// enters, choose" choice the scratch lost -- fc_diag 16's "battlefield ... codec-equal" diffs.)
// Adding a member to Permanent or Card fails these guards: list it here (Permanent) or in CardToJson / CardFromJson
// (Card), then update the size. (Dominance.h guards Permanent's size for its own reasons as well.)
// 344 measured at the control-deck pre-merge's first compile (GCC 13; P9 / P15 / P18 bits share one run).
// PREMERGE-W3-SIZE: computed 344 (unchanged): W3-OFF's maze_shield_eot is one more bit in the P9 regen / P15 / P18 Monument
// bit-field run (26 bits, still inside the run's 4th byte). MEASURE at first compile.
// WK-D1 (2027-01-02): guard_chosen (Dauntless Bodyguard) -> 352 (no pad was left; see the Dominance.h note). MEASURED.
static_assert(sizeof(Permanent) == 352, "Permanent changed: put the new member on the duel wire (MTG_PERM_FIELDS)");
#if !defined(_MSC_VER)   // measured on GCC; a new member trips it on the Linux builds (MSVC's layout is not measured)
static_assert(sizeof(Card) == 136, "Card changed: put the new member on the duel wire (CardToJson / CardFromJson)");
#endif
#define MTG_PERM_FIELDS(X)                                                                                             \
    X("ctl", controller_index, int) X("own", owner_index, int) X("tapped", tapped, bool)                              \
    X("def_absent", def_absent, bool) X("token", is_token, bool) X("entered_this_turn", entered_this_turn, bool)      \
    X("fresh_hold_exempt", fresh_hold_exempt, bool) X("gained_control_this_turn", gained_control_this_turn, bool)     \
    X("marked_for_destruction", marked_for_destruction, bool) X("is_animated", is_animated, bool)                     \
    X("animated_printed_types", animated_printed_types, bool) X("temp_haste", temp_haste, bool)                       \
    X("temp_lifelink", temp_lifelink, bool) X("temp_double_strike", temp_double_strike, bool)                         \
    X("temp_vigilance", temp_vigilance, bool) X("temp_evasion", temp_evasion, int)                                    \
    X("temp_indestructible", temp_indestructible, bool) X("skip_next_untap", skip_next_untap, bool)                   \
    X("temp_hexproof", temp_hexproof, bool)                                                                           \
    X("etb_tap_pending", etb_tap_pending, bool) X("exile_at_end", exile_at_end, bool)                                 \
    X("pay_sac_eaten", pay_sac_eaten, bool) X("mana_tap_mark", mana_tap_mark, int) X("mana_flex", mana_flex, int)     \
    X("echo_resolved", echo_resolved, bool) X("storage_hold_this_turn", storage_hold_this_turn, bool)                 \
    X("loyalty_activated_this_turn", loyalty_activated_this_turn, bool)                                               \
    X("colored_cast_lifegain_used_this_turn", colored_cast_lifegain_used_this_turn, bool)                             \
    X("storied_draw_used_this_turn", storied_draw_used_this_turn, bool) X("once_per_turn_used", once_per_turn_used, bool) \
    X("landfall_resolved_once", landfall_resolved_once, bool)                                                         \
    X("landfall_resolved_twice", landfall_resolved_twice, bool) X("attacks_b0", attacks_b0, bool)                     \
    X("attacks_b1", attacks_b1, bool) X("attacks_b2", attacks_b2, bool)                                               \
    X("enduring_noncreature", enduring_noncreature, bool) X("cond_haste", cond_haste, bool)                           \
    X("sac_at_end_step", sac_at_end_step, bool)                                                                       \
    X("lifegain_counters_used_this_turn", lifegain_counters_used_this_turn, bool)                                     \
    X("destroy_at_end_if_attacked", destroy_at_end_if_attacked, bool) X("return_at_end_step", return_at_end_step, bool) \
    X("unearthed", unearthed, bool) X("temp_base_set", temp_base_set, bool)                                           \
    X("regen_shield_b0", regen_shield_b0, bool) X("regen_shield_b1", regen_shield_b1, bool)                           \
    X("coated_artifact_eot", coated_artifact_eot, bool) X("mv_animated_p0", mv_animated_p0, bool)  /* P15 */          \
    X("mv_animated_p1", mv_animated_p1, bool) X("ts_stamp", ts_stamp, int) X("ts_anim_stamp", ts_anim_stamp, int)    \
    X("monument_b0", monument_b0, bool) X("monument_b1", monument_b1, bool) X("monument_b2", monument_b2, bool)       \
    X("maze_shield_eot", maze_shield_eot, bool)                                                                       \
    X("temp_deathtouch", temp_deathtouch, bool)   /* Gorgons: Reaper of the Wilds */                                \
    X("must_block_source", must_block_source, int)   /* Gorgons (Sisters of Stone Death): the forced block crosses the split */ \
    X("cant_regen_this_turn", cant_regen_this_turn, bool)   /* P9 (Jaya) */                                         \
    X("tez_animated_44", tez_animated_44, bool)   /* Tezzeret, Betrayer of Flesh -2 */                              \
    X("hexfrom_w", hexfrom_w, bool) X("hexfrom_u", hexfrom_u, bool) X("hexfrom_b", hexfrom_b, bool)  /* P24 */        \
    X("hexfrom_r", hexfrom_r, bool) X("hexfrom_g", hexfrom_g, bool)                                                   \
    X("monstrous", monstrous, bool)   /* Gorgons (Keepsake Gorgon / Hythonia the Cruel) */                            \
    X("walker_dmg_destroys", walker_dmg_destroys, bool)   /* Gorgons (Vraska the Unseen +1) */                     \
    X("petrified", petrified, bool) X("petrification_counters", petrification_counters, int)   /* Gorgons (Xathrid) */  \
    X("garth_chosen_mask", garth_chosen_mask, int) X("chosen_keyword_mask", chosen_keyword_mask, int)                 \
    X("oil_counters", oil_counters, int) X("paired_with", paired_with, int) X("damage", damage, int)                  \
    X("guard_chosen", guard_chosen, int)   /* WK-D1 Dauntless Bodyguard's chosen creature (a card number) */              \
    X("temp_power_bonus", temp_power_bonus, int) X("temp_tough_bonus", temp_tough_bonus, int)                         \
    X("equipped_to", equipped_to, int) X("aura_attached_to", aura_attached_to, int)                                   \
    X("islandize_target", islandize_target, int) X("pending_death_trigger", pending_death_trigger, int)               \
    X("charge_counters", charge_counters, int) X("verse_counters", verse_counters, int)                               \
    X("lore_counters", lore_counters, int) X("storage_counters", storage_counters, int) X("loyalty", loyalty, int)    \
    X("ice_counters", ice_counters, int) X("age_counters", age_counters, int) X("spore_counters", spore_counters, int) \
    X("fade_counters", fade_counters, int) X("created_by_number", created_by_number, int)                             \
    X("quest_counters", quest_counters, int) X("hone_counters", hone_counters, int)                                   \
    X("linked_exile_number", linked_exile_number, int) X("time_counters", time_counters, int)                     \
    X("chosen_color", chosen_color, int) X("chosen_player", chosen_player, int)

json PermToJson(const Permanent& p)
{
    static const Permanent d{};
    json j;
    j["card"] = CardToJson(p.card);
#define PW(name, f, ty) if (p.f != d.f) { j[name] = static_cast<ty>(p.f); }
    MTG_PERM_FIELDS(PW)
#undef PW
    if (p.chosen_subtype_id != 0) { j["chosen_subtype"] = SubtypeName(p.chosen_subtype_id); }
    if (!p.counters.empty())
    {
        json a = json::array();
        for (const Counter& c : p.counters)
        { a.push_back(json::array({ kCounterNames[static_cast<int>(c.type)], c.count })); }
        j["counters"] = a;
    }
    if (!p.lens_imprinted_land.str().empty()) { j["lens_imprinted_land"] = p.lens_imprinted_land.str(); }
    if (!p.copy_printed_name.str().empty()) { j["copy_printed_name"] = p.copy_printed_name.str(); }
    return j;
}

namespace
{
json PublicPermToJson(const Permanent& p)
{
    Permanent public_perm = p;
    HideFaceDownCardIdentity(public_perm.card);
    if (public_perm.card.m_name.str() != p.card.m_name.str())
    { public_perm.copy_printed_name = ""; }
    return PermToJson(public_perm);
}
}  // namespace

Permanent PermFromJson(const json& j)
{
    Permanent p{};
    p.card = CardFromJson(j.at("card"));
#define PR(name, f, ty) if (j.contains(name)) { p.f = static_cast<decltype(p.f)>(j[name].get<ty>()); }
    MTG_PERM_FIELDS(PR)
#undef PR
    if (j.contains("chosen_subtype"))
    {
        const std::string nm = j["chosen_subtype"].get<std::string>();
        p.chosen_subtype_id = SubtypeRegistry::Instance().Id(nm);
        if (p.chosen_subtype_id == 0) { throw ProtocolGap("unknown subtype '" + nm + "'"); }
    }
    if (j.contains("counters"))
    {
        for (const json& c : j["counters"])
        {
            const int t = IndexOfName(c.at(0).get<std::string>(), kCounterNames, "counter");
            p.counters.Add(static_cast<Counter::Type>(t), c.at(1).get<int>());
        }
    }
    if (j.contains("lens_imprinted_land")) { p.lens_imprinted_land = j["lens_imprinted_land"].get<std::string>(); }
    if (j.contains("copy_printed_name")) { p.copy_printed_name = j["copy_printed_name"].get<std::string>(); }
    return p;
}

json ViewToJson(const PublicView& v)
{
    json j;
    j["life"] = v.life;
    j["poison"] = v.poison;
    json perms = json::array();
    for (const PubPerm& pp : v.perms) { perms.push_back(PublicPermToJson(pp.perm)); }
    j["perms"] = std::move(perms);
    if (v.has_library)
    {
        json lib = json::array();
        for (const Card& c : v.library) { lib.push_back(CardToJson(c)); }
        j["library"] = std::move(lib);
    }
    j["searched"] = v.searched;
    // W3-LDF zone view (optional keys: absent = no zone view, every older message)
    auto cards = [](const std::vector<Card>& z) { json a = json::array(); for (const Card& c : z) { a.push_back(CardToJson(c)); } return a; };
    if (v.has_zones)
    {
        json z;
        z["graveyard"] = cards(v.graveyard);
        z["hand_n"] = v.hand_n;
        z["hand"] = cards(v.hand);
        z["unseen"] = cards(v.unseen);
        j["zones"] = std::move(z);
    }
    if (!v.emblems.empty())
    {
        json e = json::array();
        for (const auto& [n, k] : v.emblems) { e.push_back(json::array({ n, k })); }
        j["emblems"] = std::move(e);
    }
    return j;
}

PublicView ViewFromJson(const json& j)
{
    PublicView v;
    v.life = j.at("life").get<int>();
    v.poison = j.at("poison").get<int>();
    for (const json& p : j.at("perms")) { v.perms.push_back(PubPerm{ PermFromJson(p) }); }
    if (j.contains("library"))
    {
        v.has_library = true;
        for (const json& c : j["library"]) { v.library.push_back(CardFromJson(c)); }
    }
    v.searched = j.value("searched", false);
    if (j.contains("zones"))   // W3-LDF
    {
        const json& z = j["zones"];
        v.has_zones = true;
        for (const json& c : z.at("graveyard")) { v.graveyard.push_back(CardFromJson(c)); }
        v.hand_n = z.at("hand_n").get<int>();
        for (const json& c : z.at("hand")) { v.hand.push_back(CardFromJson(c)); }
        for (const json& c : z.at("unseen")) { v.unseen.push_back(CardFromJson(c)); }
    }
    if (j.contains("emblems"))
    { for (const json& e : j["emblems"]) { v.emblems.emplace_back(e.at(0).get<std::string>(), e.at(1).get<int>()); } }
    return v;
}

namespace
{
const char* const kMsgNames[] = { "Life", "Poison", "Destroy", "Exile", "Bounce", "Tap", "Gift", "Return", "Mill",
                                  "ExileTop", "ExileUntilMv", "ExileName", "Sacrifice", "Dies", "Tuck", "Counters",
                                  "SearchBasic", "Island", "RevealTopLand", "Loyalty",
                                  // W3-LDF (wire version 2; reserved in W3-MODAL's tree, LDF's own names)
                                  "Discard", "DiscardOwner", "RevealHand", "GraveExile", "Emblem",
                                  // W3-MODAL (wire version 3, C8)
                                  "Steal",
                                  // W3-ZN (wire version 5)
                                  "HandExile", "LibExile", "ShuffleDraw",
                                  // Gorgons (Xathrid Gorgon)
                                  "Petrify",
                                  // Gorgons (Reaper of the Wilds, wire version 9)
                                  "DeathScry" };
static_assert(sizeof(kMsgNames) / sizeof(kMsgNames[0]) == static_cast<std::size_t>(MsgKind::DeathScry) + 1,
              "a MsgKind was added: name it on the duel wire (and in docs/design/duel-protocol-v1.md 3.3)");
const char* const kLifeEvNames[] = { "?", "Damage", "Gain", "SourceDealt" };
const char* const kBlocksNames[] = { "Searched", "Rule", "None" };
const char* const kWindowNames[] = { "begin-combat", "after-attackers", "after-blockers", "end-step", "after-cast",
                                     "draw-step", "etb-trigger", "chain-copy" };
static_assert(sizeof(kWindowNames) / sizeof(kWindowNames[0]) == static_cast<std::size_t>(duelhook::kWindowCount),
              "a response Window was added: name it on the duel wire");
const char* const kEditNames[] = { "fade_exile", "destroy", "exile", "bounce", "sacrifice", "tap", "untap", "damage",
                                   "pump", "counters", "life", "perm" };
static_assert(sizeof(kEditNames) / sizeof(kEditNames[0]) == static_cast<std::size_t>(Edit::Op::Perm) + 1,
              "an Edit::Op was added: name it on the duel wire");
}  // namespace

const char* MsgKindWire(MsgKind k) { return kMsgNames[static_cast<int>(k)]; }
MsgKind MsgKindFromWire(const std::string& s) { return static_cast<MsgKind>(IndexOfName(s, kMsgNames, "message kind")); }
const char* BlocksWire(Blocks b) { return kBlocksNames[static_cast<int>(b)]; }
Blocks BlocksFromWire(const std::string& s) { return static_cast<Blocks>(IndexOfName(s, kBlocksNames, "blocks mode")); }
duelhook::Window WindowFromWire(const std::string& s)
{
    return static_cast<duelhook::Window>(IndexOfName(s, kWindowNames, "window"));
}

json MsgToJson(const Msg& m)
{
    json j;
    j["kind"] = MsgKindWire(m.kind);
    j["number"] = m.number;
    j["amount"] = m.amount;
    const CardDefinition* named = CardDatabase::Instance().Lookup(m.name);
    j["name"] = named != nullptr && !named->params.face_down_real_name.empty()
        ? "Face-down creature" : m.name;
    if (m.link != 0) { j["link"] = m.link; }
    if (m.src_life != 0) { j["src_life"] = m.src_life; }
    // Sweep 2 Merfolk G1-F3 (display only): a Return's source that left in the sender's state.
    if (!m.left_name.empty())
    {
        const CardDefinition* src = CardDatabase::Instance().Lookup(m.left_name);
        const std::string shown = src != nullptr && !src->params.face_down_real_name.empty() ? "Face-down creature"
                                                                                               : m.left_name;
        j["left"] = { { "src", m.left_src }, { "name", shown }, { "back", m.left_back } };
    }
    // W3-MODAL: a Steal carries the permanent too (the real card: the taker controls it, so its identity is public).
    if (m.kind == MsgKind::Gift || m.kind == MsgKind::Steal) { j["gift"] = PublicPermToJson(m.gift); }
    if (!m.life_ev.empty())
    {
        json a = json::array();
        for (const DuelLifeEv& e : m.life_ev)
        {
            if (e.kind >= sizeof(kLifeEvNames) / sizeof(kLifeEvNames[0]) || e.kind == 0)
            { throw ProtocolGap("life event kind " + std::to_string(e.kind) + " has no wire name"); }
            a.push_back({ { "kind", kLifeEvNames[e.kind] }, { "flags", e.flags }, { "amount", e.amount } });
        }
        j["life_ev"] = std::move(a);
    }
    return j;
}

Msg MsgFromJson(const json& j)
{
    Msg m;
    m.kind = MsgKindFromWire(j.at("kind").get<std::string>());
    m.number = j.at("number").get<int>();
    m.amount = j.at("amount").get<int>();
    m.name = j.at("name").get<std::string>();
    m.link = j.value("link", 0);
    m.src_life = j.value("src_life", 0);
    if (j.contains("left"))
    {
        const json& l = j["left"];
        m.left_src = l.at("src").get<int>();
        m.left_name = l.at("name").get<std::string>();
        m.left_back = l.at("back").get<bool>();
    }
    if (j.contains("gift")) { m.gift = PermFromJson(j["gift"]); }
    if (j.contains("life_ev"))
    {
        for (const json& e : j["life_ev"])
        {
            DuelLifeEv ev;
            ev.kind = static_cast<std::uint8_t>(IndexOfName(e.at("kind").get<std::string>(), kLifeEvNames, "life event"));
            ev.flags = static_cast<std::uint8_t>(e.at("flags").get<int>());
            ev.amount = e.at("amount").get<std::int32_t>();
            m.life_ev.push_back(ev);
        }
    }
    return m;
}

json MsgsToJson(const std::vector<Msg>& ms)
{
    json a = json::array();
    for (const Msg& m : ms) { a.push_back(MsgToJson(m)); }
    return a;
}
std::vector<Msg> MsgsFromJson(const json& j)
{
    std::vector<Msg> out;
    for (const json& m : j) { out.push_back(MsgFromJson(m)); }
    return out;
}

json GivenToJson(const Given& g)
{
    json j;
    j["life"] = g.life;
    j["poison"] = g.poison;
    json perms = json::array();
    for (const auto& [n, t] : g.perms) { perms.push_back(json::array({ n, t })); }
    j["perms"] = std::move(perms);
    json linked = json::array();
    for (const auto& [n, s] : g.linked) { linked.push_back(json::array({ n, s })); }
    j["linked"] = std::move(linked);
    j["library"] = g.library;
    j["island"] = g.island;
    if (!g.stolen.empty()) { j["stolen"] = g.stolen; }   // W3-MODAL (optional: absent = no steal)
    if (!g.exiled_with.empty()) { j["exiled_with"] = g.exiled_with; }   // Gorgons (Sisters; optional, absent = none)
    if (!g.petrified.empty())   // Gorgons (Xathrid; optional: absent = no petrified projection, every older message)
    {
        json pt = json::array();
        for (const auto& [n, c] : g.petrified) { pt.push_back(json::array({ n, c })); }
        j["petrified"] = std::move(pt);
    }
    if (!g.loyalty.empty())   // R2-33 (optional: absent = no projected walker, every older message)
    {
        json loy = json::array();
        for (const auto& [n, l] : g.loyalty) { loy.push_back(json::array({ n, l })); }
        j["loyalty"] = std::move(loy);
    }
    if (!g.graveyard.empty()) { j["graveyard"] = g.graveyard; }   // W3-LDF (optional: absent = no zone view)
    if (!g.zone_hand.empty()) { j["zone_hand"] = g.zone_hand; }
    if (!g.emblems.empty())
    {
        json e = json::array();
        for (const auto& [n, k] : g.emblems) { e.push_back(json::array({ n, k })); }
        j["emblems"] = std::move(e);
    }
    return j;
}

Given GivenFromJson(const json& j)
{
    Given g;
    g.life = j.at("life").get<int>();
    g.poison = j.at("poison").get<int>();
    for (const json& p : j.at("perms")) { g.perms.emplace_back(p.at(0).get<int>(), p.at(1).get<bool>()); }
    for (const json& p : j.at("linked")) { g.linked.emplace_back(p.at(0).get<int>(), p.at(1).get<int>()); }
    g.library = j.at("library").get<std::vector<int>>();
    g.island = j.at("island").get<std::vector<int>>();
    if (j.contains("loyalty"))
    { for (const json& p : j.at("loyalty")) { g.loyalty.emplace_back(p.at(0).get<int>(), p.at(1).get<int>()); } }
    if (j.contains("graveyard")) { g.graveyard = j.at("graveyard").get<std::vector<int>>(); }   // W3-LDF
    if (j.contains("zone_hand")) { g.zone_hand = j.at("zone_hand").get<std::vector<int>>(); }
    if (j.contains("emblems"))
    { for (const json& e : j.at("emblems")) { g.emblems.emplace_back(e.at(0).get<std::string>(), e.at(1).get<int>()); } }
    if (j.contains("stolen")) { g.stolen = j.at("stolen").get<std::vector<int>>(); }   // W3-MODAL
    if (j.contains("exiled_with")) { g.exiled_with = j.at("exiled_with").get<std::vector<int>>(); }   // Gorgons (Sisters)
    if (j.contains("petrified"))   // Gorgons (Xathrid)
    { for (const json& p : j.at("petrified")) { g.petrified.emplace_back(p.at(0).get<int>(), p.at(1).get<int>()); } }
    return g;
}

json PlanToJson(const ctrlblock::Plan& p) { return p.by_atk; }
ctrlblock::Plan PlanFromJson(const json& j)
{
    ctrlblock::Plan p;
    p.by_atk = j.get<std::vector<std::vector<int>>>();
    return p;
}

PublicExport ExportOf(const GameState& s, const std::vector<Card>& mainboard, const std::string& deck_path,
                      const std::vector<int>* universe, bool reveal_hand)
{
    PublicExport e;
    e.deck = deck_path;
    e.turn = s.turn_number;
    e.active = s.active_player_index;
    e.on_the_play = s.on_the_play;
    e.phase = static_cast<int>(s.phase);
    e.step = static_cast<int>(s.step);
    e.spells_cast = s.spells_cast_this_turn;
    e.exch_casts = s.duel_exch_casts_this_turn;   // S1 (duel-stage2-dragonstorm.md): the storm count's exchange part
    e.lib_search = s.lib_searches[0];   // XDECK-2: the window menu's true search mark (Mill M-C2) in the responder's scratch
    e.search_count = s.search_count;
    for (int i = 0; i < 2; ++i)
    {
        const Player& pl = s.players[static_cast<std::size_t>(i)];
        ExportSeat& st = e.seat[i];
        st.life = pl.life;
        st.poison = pl.poison_counters;
        st.hand_n = static_cast<int>(pl.hand.size());
        st.library_n = static_cast<int>(pl.library.size());
        st.graveyard = pl.graveyard;
        st.lands_played = pl.lands_played_this_turn;
        st.cards_drawn = pl.cards_drawn_this_turn;
        st.life_gained = pl.life_gained_this_turn;
        st.energy = pl.energy_counters;
        st.named_recast_casts = pl.named_recast_casts;   // W1-3
        if (i == 0) { st.nc_keep_info = pl.nc_keep_info; st.nc_priv_draws = pl.nc_priv_draws; st.nc_landmiss = pl.nc_landmiss; st.nc_unspent = pl.nc_unspent; }
        st.staged = pl.staged_cards;
        st.suspended = pl.suspended_cards;
        if (i == 1) { for (std::size_t k = 0; k < pl.library.size(); ++k) { st.library.push_back(pl.library.RawAt(k)); } }
        // W3-LDF: the other side's zone-view hand as this state holds it (a scratch rebuilt from this export must hold
        // the same sample, or a model of this side would act on a different opposing hand in the split).
        if (i == 1 && (s.duel_send_zones & kZoneRecvHand) != 0) { st.zone_hand = pl.hand; st.zone_hand_on = true; }
        if (i == 0)
        {
            // Public knowledge (DeterminiseSample's `keep` and `top_known`, exactly): exported always, used under t_nc_known.
            // A hand the other side sees (HandRevealed: Telepathy, duel-nc.md 7.8) is known whole, in order.
            const bool revealed = reveal_hand || HandRevealed(s, 0);
            st.hand_revealed = revealed;
            for (const Card& c : pl.hand)
            { if (revealed || c.m_public_known || c.m_is_staged) { st.known_hand.push_back(c); } }
            if (!pl.library.empty()
                && ((pl.library.KnownTopRun() >= 1 && pl.library.RawAt(0).m_public_known)
                    || (duelhook::t_reveal_fix && NcLibraryTopRevealed(s, 0))))   // + Courser (duel-nc.md 7.9.1)
            { st.known_top.push_back(pl.library.RawAt(0)); }
        }
    }
    e.next_token_number = s.next_token_number;
    e.boundary_dredge_active = s.boundary_dredge_active;
    e.opponent_library_dealt = s.opponent_library_dealt;
    e.duel_opp_searched = s.duel_opp_searched;
    for (const Card& c : s.players[0].sideboard) { e.sideboard.push_back(c.m_number); }
    e.pending_extra_turns = s.pending_extra_turns;
    e.extra_turns_taken = s.extra_turns_taken;
    e.in_extra_turn = s.in_extra_turn;
    e.islandize_seen = s.deck_has_islandize;
    e.exile = s.exile;
    e.perms = s.battlefield;
    e.lent = s.duel_lent;   // W3-MODAL review (C8)
    // The unseen pool: the open list minus the exporter's own public cards (by name: a projection or a token never
    // came from the list). An unseen face-down card stays in the pool: subtracting its real name would reveal its
    // identity through the remaining counts. A previously revealed face is already known and is subtracted.
    std::map<std::string, int> pool;
    for (const Card& c : mainboard) { ++pool[c.m_name.str()]; }
    std::set<int> taken;
    auto take = [&](const Card& c)
    {
        if (c.m_number >= kProjBase) { return; }
        if (taken.count(c.m_number) != 0) { return; }
        const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
        if (def != nullptr && !def->params.face_down_real_name.empty() && !c.m_public_known) { return; }
        const std::string name = def != nullptr && !def->params.face_down_real_name.empty()
                               ? def->params.face_down_real_name : c.m_name.str();
        auto it = pool.find(name);
        if (it != pool.end() && it->second > 0) { --it->second; taken.insert(c.m_number); }
    };
    for (const Permanent& p : s.battlefield) { if (p.owner_index == 0 && !p.is_token) { take(p.card); } }
    for (const StackEntry& se : s.stack)
    { if (se.type == StackEntry::EntryType::Spell && se.controller_index == 0) { take(se.source); } }
    for (const Card& c : s.players[0].graveyard) { take(c); }
    for (const Card& c : s.exile) { take(c); }
    for (const Permanent& p : s.duel_lent) { if (!p.is_token) { take(p.card); } }   // W3-MODAL review (C8): public
    for (const StagedCard& c : s.players[0].staged_cards) { take(c.card); }
    for (const SuspendedCard& c : s.players[0].suspended_cards) { take(c.card); }
    for (const auto& [n, k] : pool) { for (int i = 0; i < k; ++i) { e.unseen.push_back(n); } }
    for (const StackEntry& se : s.stack) { e.stack.push_back(PublicStackEntryToJson(s, se)); }
    if (universe != nullptr)
    {
        // Every zone the importer rebuilds (the hand and library only by their SIZES: membership is read here to find
        // the complement, and only the complement -- public cards -- leaves this process).
        std::set<int> present;
        const Player& me = s.players[0];
        for (const Card& c : me.hand) { present.insert(c.m_number); }
        for (std::size_t i = 0; i < me.library.size(); ++i) { present.insert(me.library.RawAt(i).m_number); }
        for (const Card& c : me.sideboard) { present.insert(c.m_number); }
        for (const Card& c : me.graveyard) { present.insert(c.m_number); }
        for (const Card& c : s.exile) { present.insert(c.m_number); }
        for (const StagedCard& c : me.staged_cards) { present.insert(c.card.m_number); }
        for (const SuspendedCard& c : me.suspended_cards) { present.insert(c.card.m_number); }
        for (const Permanent& p : s.battlefield) { if (p.owner_index == 0 && !p.is_token) { present.insert(p.card.m_number); } }
        for (int n : *universe) { if (present.count(n) == 0) { e.limbo.push_back(n); } }
    }
    return e;
}

json ExportToJson(const PublicExport& e)
{
    json j;
    j["deck"] = e.deck;
    j["seat"] = 0;
    j["turn"] = e.turn;
    j["active"] = e.active;
    j["on_the_play"] = e.on_the_play;
    j["phase"] = e.phase;
    j["step"] = e.step;
    j["spells_cast"] = e.spells_cast;
    if (e.exch_casts != 0) { j["exch_casts"] = e.exch_casts; }
    if (e.lib_search != 0) { j["lib_search"] = e.lib_search; }
    j["search_count"] = Hex64(e.search_count);
    json players = json::array();
    for (const ExportSeat& st : e.seat)
    {
        json p;
        p["life"] = st.life;
        p["poison"] = st.poison;
        p["hand_n"] = st.hand_n;
        p["library_n"] = st.library_n;
        if (!st.library.empty())
        {
            json lib = json::array();
            for (const Card& c : st.library) { lib.push_back(CardToJson(c)); }
            p["library"] = std::move(lib);
        }
        json gy = json::array();
        for (const Card& c : st.graveyard) { gy.push_back(CardToJson(c)); }
        p["graveyard"] = std::move(gy);
        if (!st.known_hand.empty())
        {
            json a = json::array();
            for (const Card& c : st.known_hand) { a.push_back(CardToJson(c)); }
            p["known_hand"] = std::move(a);
        }
        if (!st.known_top.empty())
        {
            json a = json::array();
            for (const Card& c : st.known_top) { a.push_back(CardToJson(c)); }
            p["known_top"] = std::move(a);
        }
        if (st.hand_revealed) { p["hand_revealed"] = true; }
        if (st.zone_hand_on)   // W3-LDF
        {
            json a = json::array();
            for (const Card& c : st.zone_hand) { a.push_back(CardToJson(c)); }
            p["zone_hand"] = std::move(a);
        }
        p["lands_played"] = st.lands_played;
        p["cards_drawn"] = st.cards_drawn;
        p["life_gained"] = st.life_gained;
        p["energy"] = st.energy;
        if (st.named_recast_casts != 0) { p["named_recast_casts"] = st.named_recast_casts; }   // W1-3
        // nckeep (duel-nc.md 7.9): the keep evidence, omitted when 0 (every arm without the flags sends the prior message).
        if (st.nc_keep_info != 0) { p["nc_keep_info"] = st.nc_keep_info; }
        if (st.nc_priv_draws != 0) { p["nc_priv_draws"] = st.nc_priv_draws; }
        if (st.nc_landmiss != 0) { p["nc_landmiss"] = st.nc_landmiss; }
        if (st.nc_unspent != 0) { p["nc_unspent"] = st.nc_unspent; }   // idea-worlds A
        if (!st.staged.empty())
        {
            json a = json::array();
            for (const StagedCard& c : st.staged) { a.push_back({ { "card", CardToJson(c.card) }, { "expiry", c.expiry_turn } }); }
            p["staged"] = std::move(a);
        }
        if (!st.suspended.empty())
        {
            json a = json::array();
            for (const SuspendedCard& c : st.suspended)
            {
                json e = { { "card", CardToJson(c.card) }, { "arrive", c.arrive_turn } };
                if (c.rebound) { e["rebound"] = true; }   // REBOUND (Consuming Vapors); absent = a suspended card
                a.push_back(std::move(e));
            }
            p["suspended"] = std::move(a);
        }
        players.push_back(std::move(p));
    }
    j["players"] = std::move(players);
    json ex = json::array();
    for (const Card& c : e.exile) { ex.push_back(CardToJson(c)); }
    j["exile"] = std::move(ex);
    json perms = json::array();
    for (const Permanent& p : e.perms) { perms.push_back(PublicPermToJson(p)); }
    j["perms"] = std::move(perms);
    j["unseen"] = e.unseen;
    j["next_token"] = e.next_token_number;
    if (e.boundary_dredge_active) { j["boundary_dredge_active"] = true; }
    if (e.opponent_library_dealt) { j["opponent_library_dealt"] = true; }
    if (e.duel_opp_searched) { j["opp_searched"] = true; }
    j["sideboard"] = e.sideboard;
    if (e.pending_extra_turns != 0 || e.extra_turns_taken != 0 || e.in_extra_turn)
    { j["extra_turns"] = { e.pending_extra_turns, e.extra_turns_taken, e.in_extra_turn ? 1 : 0 }; }
    if (e.islandize_seen) { j["islandize_seen"] = true; }
    if (!e.limbo.empty()) { j["limbo"] = e.limbo; }
    if (!e.lent.empty())   // W3-MODAL review (C8; optional: absent = nothing lent, every older export)
    {
        json lent = json::array();
        for (const Permanent& p : e.lent) { lent.push_back(PublicPermToJson(p)); }
        j["lent"] = std::move(lent);
    }
    if (!e.stack.empty()) { j["stack"] = e.stack; }
    return j;
}

PublicExport ExportFromJson(const json& j)
{
    PublicExport e;
    e.deck = j.at("deck").get<std::string>();
    if (j.value("seat", 0) != 0) { throw ProtocolGap("export seat other than 0"); }
    e.turn = j.at("turn").get<int>();
    e.active = j.at("active").get<int>();
    e.on_the_play = j.at("on_the_play").get<bool>();
    e.phase = j.value("phase", 0);
    e.step = j.value("step", 0);
    e.spells_cast = j.value("spells_cast", 0);
    e.exch_casts = j.value("exch_casts", 0);
    e.lib_search = j.value("lib_search", 0);
    e.search_count = FromHex64(j.value("search_count", std::string("0")));
    const json& players = j.at("players");
    if (players.size() != 2) { throw ProtocolGap("export must carry two seats"); }
    for (int i = 0; i < 2; ++i)
    {
        const json& p = players.at(static_cast<std::size_t>(i));
        ExportSeat& st = e.seat[i];
        st.life = p.at("life").get<int>();
        st.poison = p.at("poison").get<int>();
        st.hand_n = p.value("hand_n", 0);
        st.library_n = p.value("library_n", 0);
        if (p.contains("library")) { for (const json& c : p["library"]) { st.library.push_back(CardFromJson(c)); } }
        if (p.contains("graveyard")) { for (const json& c : p["graveyard"]) { st.graveyard.push_back(CardFromJson(c)); } }
        if (p.contains("known_hand")) { for (const json& c : p["known_hand"]) { st.known_hand.push_back(CardFromJson(c)); } }
        if (p.contains("zone_hand"))   // W3-LDF
        {
            st.zone_hand_on = true;
            for (const json& c : p["zone_hand"]) { st.zone_hand.push_back(CardFromJson(c)); }
        }
        if (p.contains("known_top")) { for (const json& c : p["known_top"]) { st.known_top.push_back(CardFromJson(c)); } }
        st.hand_revealed = p.value("hand_revealed", false);
        st.lands_played = p.value("lands_played", 0);
        st.cards_drawn = p.value("cards_drawn", 0);
        st.life_gained = p.value("life_gained", 0);
        st.energy = p.value("energy", 0);
        st.named_recast_casts = p.value("named_recast_casts", 0);   // W1-3
        st.nc_keep_info = p.value("nc_keep_info", 0);
        st.nc_priv_draws = p.value("nc_priv_draws", 0);
        st.nc_landmiss = p.value("nc_landmiss", 0);
        st.nc_unspent = p.value("nc_unspent", 0);   // idea-worlds A
        if (p.contains("staged"))
        {
            for (const json& c : p["staged"])
            { st.staged.push_back(StagedCard{ CardFromJson(c.at("card")), c.at("expiry").get<int>() }); }
        }
        if (p.contains("suspended"))
        {
            for (const json& c : p["suspended"])
            {
                // REBOUND (Consuming Vapors): the flag crosses with the card (public, an exiled card); absent = false.
                st.suspended.push_back(SuspendedCard{ CardFromJson(c.at("card")), c.at("arrive").get<int>(),
                                                      c.value("rebound", false) });
            }
        }
    }
    for (const json& c : j.at("exile")) { e.exile.push_back(CardFromJson(c)); }
    for (const json& p : j.at("perms")) { e.perms.push_back(PermFromJson(p)); }
    e.unseen = j.at("unseen").get<std::vector<std::string>>();
    e.next_token_number = j.value("next_token", GameState::kFirstTokenNumber);
    e.boundary_dredge_active = j.value("boundary_dredge_active", false);
    e.opponent_library_dealt = j.value("opponent_library_dealt", false);
    e.duel_opp_searched = j.value("opp_searched", false);
    if (j.contains("sideboard")) { e.sideboard = j["sideboard"].get<std::vector<int>>(); }
    if (j.contains("extra_turns"))
    {
        const json& x = j["extra_turns"];
        e.pending_extra_turns = x.at(0).get<int>();
        e.extra_turns_taken = x.at(1).get<int>();
        e.in_extra_turn = x.at(2).get<int>() != 0;
    }
    e.islandize_seen = j.value("islandize_seen", false);
    if (j.contains("limbo")) { e.limbo = j["limbo"].get<std::vector<int>>(); }
    if (j.contains("lent")) { for (const json& p : j["lent"]) { e.lent.push_back(PermFromJson(p)); } }   // W3-MODAL review
    if (j.contains("stack")) { e.stack = j["stack"]; }
    return e;
}

CombatView CombatOf(const GameState& s, const std::vector<int>& atk_idx, int declared_n, int exalted_bonus)
{
    CombatView c;
    for (int i : atk_idx) { c.atk.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    c.declared_n = declared_n;
    c.exalted_bonus = exalted_bonus;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == s.active_player_index && p.card.IsLand() && !p.tapped) { ++c.untapped_lands; }
    }
    return c;
}

json CombatToJson(const CombatView& c)
{
    json j;
    j["atk"] = c.atk;
    j["declared_n"] = c.declared_n;
    j["exalted_bonus"] = c.exalted_bonus;
    if (!c.blocks.empty()) { j["blocks"] = c.blocks; }
    j["untapped_lands"] = c.untapped_lands;
    return j;
}

CombatView CombatFromJson(const json& j)
{
    CombatView c;
    c.atk = j.at("atk").get<std::vector<int>>();
    c.declared_n = j.at("declared_n").get<int>();
    c.exalted_bonus = j.value("exalted_bonus", 0);
    if (j.contains("blocks")) { c.blocks = j["blocks"].get<std::vector<std::vector<int>>>(); }
    c.untapped_lands = j.value("untapped_lands", 0);
    return c;
}

std::vector<int> IndicesOf(const GameState& s, const std::vector<int>& nums)
{
    std::vector<int> out;
    for (int n : nums)
    {
        for (std::size_t i = 0; i < s.battlefield.size(); ++i)
        {
            if (s.battlefield[i].card.m_number == n) { out.push_back(static_cast<int>(i)); break; }
        }
    }
    return out;
}

// ---- StackEntry ------------------------------------------------------------------------------------------------------
#if !defined(_MSC_VER)   // measured on GCC (as Card's guard above)
// 424 measured at the control-deck pre-merge's first compile (GCC 13): P19 splice_pack, P4 `modal` (ModalPlan), P5
// exile_if_to_graveyard, P13 cast_copy and W1-1's int16 scry_pin -- every one on the wire below.
static_assert(sizeof(StackEntry) == 424, "StackEntry changed: put the new member on the duel wire (StackEntryToJson)");
static_assert(sizeof(ManaPool) == 44, "ManaPool changed: put the new member on the duel wire (StackEntryToJson)");
#endif
namespace
{
const char* const kEntryTypeNames[] = { "Spell", "Triggered", "Activated" };
const char* const kTriggerKindNames[] = { "None", "Cascade", "EtbExileFreeCast", "Demonstrate", "ExtraTurn",
                                          "CastExileTargets", "CastDestroyTarget", "Ripple", "CastTeamPump",
                                          "EtbGyFreeCast" };   // P5
static_assert(sizeof(kTriggerKindNames) / sizeof(kTriggerKindNames[0])
                  == static_cast<std::size_t>(StackEntry::TriggerKind::EtbGyFreeCast) + 1,
              "a StackEntry::TriggerKind was added: name it on the duel wire");
const char* const kTargetTypeNames[] = { "Player", "Permanent", "Spell" };
bool RawPermTargets(const StackEntry& e)
{
    return e.trigger_kind == StackEntry::TriggerKind::CastExileTargets
        || e.trigger_kind == StackEntry::TriggerKind::CastDestroyTarget;
}
#define MTG_POOL_FIELDS(X) X(white) X(blue) X(black) X(red) X(green) X(colorless) X(wild) X(wild_c) X(wild_phantom) \
    X(wild_conv) X(snow_units)
json PoolToJson(const ManaPool& p)
{
    json j = json::object();
#define MTG_X(f) if (p.f != 0) { j[#f] = p.f; }
    MTG_POOL_FIELDS(MTG_X)
#undef MTG_X
    return j;
}
ManaPool PoolFromJson(const json& j)
{
    ManaPool p;
#define MTG_X(f) p.f = j.value(#f, 0);
    MTG_POOL_FIELDS(MTG_X)
#undef MTG_X
    return p;
}
#undef MTG_POOL_FIELDS
}  // namespace

// Optional / defaulted members: (wire name, member). Each sent only when set / non-default.
#define MTG_SE_OPTS(X) X("x", chosen_x) X("devour", devour_count) X("soulfire", soulfire_own_targets)               \
    X("crackle", crackle_targets) X("ponder_keep", ponder_keep) X("splice", splice_count)
#define MTG_SE_INTS(X) X("enchant_target", enchant_target, 0) X("attach_equip_id", attach_equip_id, 0)               \
    X("trick_redirect", trick_redirect, 0) X("dies_tuck", dies_tuck, 0) X("legend_keep", legend_keep, 0)                \
    X("scry_pin", scry_pin, -1) X("browbeat_flip", browbeat_flip, 0) X("modal_opp_draw_picks", modal_opp_draw_picks, 0) \
    X("player_target", player_target, 0) X("untap_pin", untap_pin, 0)   /* P22 */                                    \
    X("storm", storm_count, -1)   /* S1 (duel-stage2-dragonstorm.md): the storm count fixed at the cast */
#define MTG_SE_BOOLS(X) X("flashback", cast_with_flashback, false) X("from_hand", cast_from_hand, true)                \
    X("awaken", awaken, false) X("bestow", bestow, false) X("evoke", evoke, false)                                   \
    X("face_up", face_up_on_resolve, false) X("haste_from_mana", haste_from_mana, false) X("copy", is_copy, false)   \
    X("exile_if_gy", exile_if_to_graveyard, false)   /* P5 Torrential Gearhulk's recast */                          \
    X("cast_copy", cast_copy, false)

json StackEntryToJson(const GameState& s, const StackEntry& e)
{
    json j;
    j["type"] = kEntryTypeNames[static_cast<int>(e.type)];
    j["source"] = CardToJson(e.source);
    j["controller"] = e.controller_index;
    if (e.trigger_kind != StackEntry::TriggerKind::None) { j["trigger"] = kTriggerKindNames[static_cast<int>(e.trigger_kind)]; }
    json tg = json::array();
    const bool raw = RawPermTargets(e);
    for (const Target& t : e.targets)
    {
        json x;
        x["type"] = kTargetTypeNames[static_cast<int>(t.type)];
        if (t.player_index != -1) { x["player"] = t.player_index; }
        if (t.stack_index != -1) { x["stack"] = t.stack_index; }
        if (t.type == Target::Type::Permanent && !raw && t.permanent_index >= 0
            && t.permanent_index < static_cast<int>(s.battlefield.size()))
        { x["perm"] = s.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number; }
        else if (t.permanent_index != -1) { x["pi"] = t.permanent_index; }
        tg.push_back(std::move(x));
    }
    if (!tg.empty()) { j["targets"] = std::move(tg); }
#define MTG_X(name, m) if (e.m) { j[name] = *e.m; }
    MTG_SE_OPTS(MTG_X)
#undef MTG_X
#define MTG_X(name, m, d) if (e.m != d) { j[name] = static_cast<int>(e.m); }
    MTG_SE_INTS(MTG_X)
#undef MTG_X
#define MTG_X(name, m, d) if (e.m != d) { j[name] = e.m; }
    MTG_SE_BOOLS(MTG_X)
#undef MTG_X
    if (!e.tutor_target.empty()) { j["tutor_target"] = e.tutor_target; }
    if (!e.chosen_float_color.empty()) { j["float_color"] = e.chosen_float_color; }
    if (!e.splice_pack.empty()) { j["splice_pack"] = e.splice_pack.str(); }   // P19: the revealed splice pack (public)
    // P4: a modal spell's chosen modes and per-mode targets (announced on casting, CR 700.2 / 601.2b-c: public). tgt[i]
    // is a card number (the wire's permanent identity) or a relative player / window code -- the same in both states.
    if (!e.modal.Empty())
    {
        json m = json::array();
        m.push_back(static_cast<int>(e.modal.mask));
        for (int t : e.modal.tgt) { m.push_back(t); }
        j["modal"] = std::move(m);
    }
    if (!(e.land_put_credit == ManaPool{})) { j["land_put_credit"] = PoolToJson(e.land_put_credit); }
    return j;
}

void ClearPrivateStackRiders(StackEntry& e)
{
    // These values are selected by the search for a future resolution. The cast's
    // announced X, modes, targets, alternative costs and splice count remain public.
    e.devour_count.reset();
    e.ponder_keep.reset();
    e.face_up_on_resolve = false;
    // tutor_target is overloaded: most values select a card or outcome at
    // resolution, but these encodings record announced cast targets/costs.
    // Fixed burn may append its public target to a private prefix.
    const std::string source = e.source.m_name.str();
    // A non-X creature's chosen_x is an enter/own-ETB choice, not an announced
    // X cost (Felidar, Kitesail, Terastodon, Galvanic Alchemist, and the other
    // FireOwnEtbTriggers consumers). Its target slot is likewise an enter
    // choice, except for a bestow cast whose Aura target is announced.
    const bool pending_creature = e.type == StackEntry::EntryType::Spell && e.source.IsCreature()
                               && !e.source.m_mana_cost.has_x;
    if (pending_creature || source == "Expropriate") { e.chosen_x.reset(); }
    if ((pending_creature && !e.bestow) || source == "Expropriate") { e.enchant_target = 0; }
    if (const std::size_t at = e.tutor_target.find("@burn/"); at != std::string::npos)
    { e.tutor_target.erase(0, at); }
    else if (source != "Surgical Extraction" && source != "Life from the Loam"
             && source != "Force of Vigor" && source != "Walk the Aeons")
    { e.tutor_target.clear(); }
    e.chosen_float_color.clear();
    e.land_put_credit = ManaPool{};
    e.dies_tuck = 0;
    e.legend_keep = 0;
    e.scry_pin = -1;
    e.browbeat_flip = 0;
    e.untap_pin = 0;   // P22: the caster's private untap pick (its search's pin), like the other riders above
}

json PublicStackEntryToJson(const GameState& s, const StackEntry& e)
{
    StackEntry public_entry = e;
    ClearPrivateStackRiders(public_entry);
    HideFaceDownCardIdentity(public_entry.source);
    return StackEntryToJson(s, public_entry);
}

StackEntry StackEntryFromJson(const GameState& s, const json& j)
{
    StackEntry e{};
    e.type = static_cast<StackEntry::EntryType>(IndexOfName(j.at("type").get<std::string>(), kEntryTypeNames, "stack entry type"));
    e.source = CardFromJson(j.at("source"));
    e.controller_index = j.at("controller").get<int>();
    if (j.contains("trigger"))
    {
        e.trigger_kind = static_cast<StackEntry::TriggerKind>(
            IndexOfName(j["trigger"].get<std::string>(), kTriggerKindNames, "trigger kind"));
    }
    if (j.contains("targets"))
    {
        for (const json& x : j["targets"])
        {
            Target t{};
            t.type = static_cast<Target::Type>(IndexOfName(x.at("type").get<std::string>(), kTargetTypeNames, "target type"));
            t.player_index = x.value("player", -1);
            t.stack_index = x.value("stack", -1);
            t.permanent_index = x.value("pi", -1);
            if (x.contains("perm"))
            {
                const int n = x["perm"].get<int>();
                const std::vector<int> at = IndicesOf(s, { n });
                if (at.empty())
                { throw ProtocolGap("stack entry: target card #" + std::to_string(n) + " is not on the receiver's battlefield"); }
                t.permanent_index = at[0];
            }
            e.targets.push_back(t);
        }
    }
#define MTG_X(name, m) if (j.contains(name)) { e.m = j[name].get<int>(); }
    MTG_SE_OPTS(MTG_X)
#undef MTG_X
#define MTG_X(name, m, d) e.m = static_cast<decltype(e.m)>(j.value(name, static_cast<int>(d)));
    MTG_SE_INTS(MTG_X)
#undef MTG_X
#define MTG_X(name, m, d) e.m = j.value(name, d);
    MTG_SE_BOOLS(MTG_X)
#undef MTG_X
    e.tutor_target = j.value("tutor_target", std::string());
    e.chosen_float_color = j.value("float_color", std::string());
    e.splice_pack = j.value("splice_pack", std::string());   // P19
    if (j.contains("modal"))   // P4
    {
        const json& m = j["modal"];
        if (!m.is_array() || m.size() != static_cast<std::size_t>(kMaxModalModes) + 1)
        { throw ProtocolGap("stack entry: modal plan shape"); }
        e.modal.mask = static_cast<std::uint8_t>(m[0].get<int>());
        for (int i = 0; i < kMaxModalModes; ++i) { e.modal.tgt[static_cast<std::size_t>(i)] = m[static_cast<std::size_t>(i) + 1].get<int>(); }
    }
    if (j.contains("land_put_credit")) { e.land_put_credit = PoolFromJson(j["land_put_credit"]); }
    return e;
}
#undef MTG_SE_OPTS
#undef MTG_SE_INTS
#undef MTG_SE_BOOLS

json EditToJson(const Edit& e)
{
    json j;
    j["op"] = kEditNames[static_cast<int>(e.op)];
    switch (e.op)
    {
        case Edit::Op::FadeExile:
            j["wave"] = e.wave; j["target"] = e.n; j["linked"] = e.linked; break;
        case Edit::Op::Exile:
            j["n"] = e.n; if (e.wave != 0) { j["link"] = e.wave; } break;
        case Edit::Op::Damage:
            j["n"] = e.n; j["amount"] = e.amount; break;
        case Edit::Op::Pump:
            j["n"] = e.n; j["p"] = e.p; j["t"] = e.t; break;
        case Edit::Op::Counters:
            j["n"] = e.n; j["type"] = kCounterNames[static_cast<int>(e.counter)]; j["delta"] = e.amount; break;
        case Edit::Op::Life:
            j["seat"] = e.seat; j["delta"] = e.amount; break;
        case Edit::Op::Perm:
            j["perm"] = PublicPermToJson(e.perm); break;
        default:
            j["n"] = e.n; break;
    }
    return j;
}

Edit EditFromJson(const json& j)
{
    Edit e;
    e.op = static_cast<Edit::Op>(IndexOfName(j.at("op").get<std::string>(), kEditNames, "edit op"));
    switch (e.op)
    {
        case Edit::Op::FadeExile:
            e.wave = j.at("wave").get<int>(); e.n = j.at("target").get<int>(); e.linked = j.value("linked", false); break;
        case Edit::Op::Exile:
            e.n = j.at("n").get<int>(); e.wave = j.value("link", 0); break;
        case Edit::Op::Damage:
            e.n = j.at("n").get<int>(); e.amount = j.at("amount").get<int>(); break;
        case Edit::Op::Pump:
            e.n = j.at("n").get<int>(); e.p = j.at("p").get<int>(); e.t = j.at("t").get<int>(); break;
        case Edit::Op::Counters:
            e.n = j.at("n").get<int>();
            e.counter = static_cast<Counter::Type>(IndexOfName(j.at("type").get<std::string>(), kCounterNames, "counter"));
            e.amount = j.at("delta").get<int>();
            break;
        case Edit::Op::Life:
            e.seat = j.at("seat").get<int>(); e.amount = j.at("delta").get<int>(); break;
        case Edit::Op::Perm:
            e.perm = PermFromJson(j.at("perm")); break;
        default:
            e.n = j.at("n").get<int>(); break;
    }
    return e;
}

json PatchToJson(const std::vector<Edit>& es)
{
    json a = json::array();
    for (const Edit& e : es) { a.push_back(EditToJson(e)); }
    return a;
}
std::vector<Edit> PatchFromJson(const json& j)
{
    std::vector<Edit> out;
    for (const json& e : j) { out.push_back(EditFromJson(e)); }
    return out;
}
}  // namespace duel::wire
