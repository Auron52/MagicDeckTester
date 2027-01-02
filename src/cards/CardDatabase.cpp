#include "CardDatabase.h"
#include "LandAbilityClasses.h"
#include "../core/CreatureTypeCatalog.h"
#include "../core/EnvFlags.h"
#include <fstream>
#include <stdexcept>
#include <cctype>
#include <cstring>
#include <functional>
#include <unordered_set>
#include <unordered_map>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// FNV-1a over the canonical (name/oracle-stripped) cards.json entry -- see DefHash() in the
// header. Deterministic across machines (std::hash is not), so two builds on different hosts
// agree on whether a card's behaviourally-relevant data changed. Kept identical in spirit to
// the analyzer's Fnv helper; the value only needs to be self-consistent across runs.
static uint64_t CardDefHash(const json& entry)
{
    json canon = entry;
    canon.erase("name");         // cosmetic: identity, not behaviour
    canon.erase("oracle_text");  // cosmetic: human text, engine never reads it
    // nlohmann::json objects are key-ordered (std::map), so dump() is canonical regardless of
    // source key order or whitespace -- parse-then-dump normalizes both.
    const std::string s = canon.dump();
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

// ---- CardTemplate helpers ----

CardTemplate CardTemplateFromString(const std::string& name)
{
    if (name == "basic_land")       { return CardTemplate::BasicLand; }
    if (name == "vanilla_creature") { return CardTemplate::VanillaCreature; }
    if (name == "mana_dork")        { return CardTemplate::ManaDork; }
    if (name == "direct_damage")    { return CardTemplate::DirectDamage; }
    if (name == "counter_spell")    { return CardTemplate::CounterSpell; }
    if (name == "removal")          { return CardTemplate::Removal; }
    if (name == "draw_spell")       { return CardTemplate::DrawSpell; }
    if (name == "draw_x")           { return CardTemplate::DrawX; }
    if (name == "pump_spell")       { return CardTemplate::PumpSpell; }
    if (name == "lord_effect")        { return CardTemplate::LordEffect; }
    if (name == "haste")              { return CardTemplate::Haste; }
    if (name == "draw_until_nonland") { return CardTemplate::DrawUntilNonland; }
    if (name == "custom")             { return CardTemplate::None; }
    throw std::runtime_error("Unknown card template: " + name);
}

const char* CardTemplateToString(CardTemplate t)
{
    switch (t)
    {
        case CardTemplate::BasicLand:       return "basic_land";
        case CardTemplate::VanillaCreature: return "vanilla_creature";
        case CardTemplate::ManaDork:        return "mana_dork";
        case CardTemplate::DirectDamage:    return "direct_damage";
        case CardTemplate::CounterSpell:    return "counter_spell";
        case CardTemplate::Removal:         return "removal";
        case CardTemplate::DrawSpell:       return "draw_spell";
        case CardTemplate::DrawX:           return "draw_x";
        case CardTemplate::PumpSpell:       return "pump_spell";
        case CardTemplate::LordEffect:      return "lord_effect";
        case CardTemplate::Haste:            return "haste";
        case CardTemplate::DrawUntilNonland: return "draw_until_nonland";
        default:                             return "custom";
    }
}

// ---- CardDatabase ----

// Eager singleton storage. Instance() (inline in the header) just returns this, so the
// hot path pays no per-call init guard. Default-constructed (empty map) at static-init
// time; populated by LoadFromJson from main. See the header for why this is safe.
CardDatabase CardDatabase::s_instance;

static ManaCost ManaCostFromString(const std::string& cost_str);   // defined below (LoadFromJson reads it)

// CardDefinition::blink_noop (the end-step blink's no-op fold). Every enter / leave behaviour in this engine is
// keyed on a CardParams field (an own ETB, an LTB, an as-enters choice or counter, a watcher) or on a creature /
// land / enchantment / snow entrant (the creature-enter watchers, landfall, constellation-shaped and snow-permanent
// watchers); a noncreature plain artifact whose only keys are reviewed statics therefore has nothing that an exile
// and return can re-fire, and no exile watcher counts it (Soulherder counts creatures). FAILS TOWARD FALSE.
// CardDefinition::mana_only_land (Venser's no-value target fold, Flicker perf 6). Reviewed keys: the land's mana
// (produces, produces_amount), how it enters (enters_tapped; a shock's pay-2-life choice; a check land's subtype
// test), a fetch's own sacrifice-search ability (only usable while it is on the battlefield, i.e. its exile only
// removes that option until the end step), and cycling (a hand ability). None re-fires anything on a return.
static bool ManaOnlyLandFromJson(const json& entry, bool* cycling = nullptr)
{
    static const std::unordered_set<std::string> kKeys = {
        "produces", "produces_amount", "enters_tapped", "etb_pay_life_to_untap", "checkland_subtypes", "cycling_cost",
        "fetch_land_types", "land_search_count", "land_search_activation_cost", "land_search_activation_taps",
        "land_search_activation_sacrifice_self", "land_search_activation_life_cost", "fetch_hold_human_only" };
    const std::string tmpl = entry.value("template", std::string("custom"));
    if (tmpl != "custom" && tmpl != "basic_land") { return false; }
    bool land = false;
    for (const auto& t : entry.value("types", json::array()))
    {
        if (!t.is_string()) { return false; }
        if (t.get<std::string>() == "Land") { land = true; }
        else { return false; }
    }
    if (!land) { return false; }
    for (const auto& t : entry.value("supertypes", json::array()))
    { if (!t.is_string() || t.get<std::string>() == "Snow") { return false; } }
    // Keywords: none, or Cycling alone (perf 8: a hand ability, so nothing on the battlefield; `cycling` reports it).
    bool cyc = false;
    for (const auto& k : entry.value("keywords", json::array()))
    {
        if (!k.is_string() || k.get<std::string>() != "Cycling") { return false; }
        cyc = true;
    }
    if (entry.contains("parameters"))
    {
        if (!entry["parameters"].is_object()) { return false; }
        for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
        { if (kKeys.find(it.key()) == kKeys.end()) { return false; } }
    }
    if (cycling != nullptr) { *cycling = cyc; }
    return true;
}
// CardDefinition::venser_twin_inert (Flicker perf 8). Reviewed keys: each one's behaviour reads no OTHER permanent's
// name, colour, mana value, P/T or creature subtypes -- it reads only its own permanent, lands (land subtypes / land
// search), mana, counts, card draw, life, its own tokens, or creature-ness (an ETB doubler reads card types, which
// twins share). devotion_color / creature_requires_devotion read colour and are compared per pair by the fold.
// Keywords: a reviewed list of self-only keywords (no Convoke: tapping a creature for its colour reads the colour).
static bool VenserTwinInertFromJson(const json& entry)
{
    static const std::unordered_set<std::string> kKeys = {
        "produces", "produces_amount", "enters_tapped", "etb_pay_life_to_untap", "checkland_subtypes", "cycling_cost",
        "fetch_land_types", "land_search_count", "land_search_activation_cost", "land_search_activation_taps",
        "land_search_activation_sacrifice_self", "land_search_activation_life_cost", "fetch_hold_human_only",
        "etb_bounce_land", "etb_destroy_artifact_enchantment_land", "land_search_on_enter_or_attack",
        "land_search_optional", "land_search_tapped", "created_token_color", "etb_self_lifegain",
        "ltb_self_creates_tokens", "ltb_token_power", "ltb_token_toughness", "ltb_token_subtypes", "etb_self_draw",
        "etb_bounce_opp_creature", "etb_choose_one", "etb_choose_draw", "etb_choose_token_power",
        "etb_choose_token_toughness", "etb_choose_token_subtypes", "etb_choose_token_keywords", "etb_choose_token_color",
        "etb_choose_bounce_other_nonland", "enter_trigger_doubler_types", "endstep_blink_target", "endstep_blink_other",
        "creature_exiled_self_counters", "loyalty_abilities", "loyalty_start", "creature_requires_devotion",
        "devotion_color" };
    static const std::unordered_set<std::string> kKw = {
        "Flying", "Defender", "Trample", "Deathtouch", "Indestructible", "Cycling", "Vigilance", "Reach", "Haste",
        "Lifelink", "Flash", "First Strike", "Double Strike", "Hexproof", "Shroud", "Menace" };
    const std::string tmpl = entry.value("template", std::string("custom"));
    if (tmpl != "custom" && tmpl != "basic_land" && tmpl != "vanilla_creature" && tmpl != "mana_dork") { return false; }
    for (const auto& k : entry.value("keywords", json::array()))
    { if (!k.is_string() || kKw.find(k.get<std::string>()) == kKw.end()) { return false; } }
    if (entry.contains("parameters"))
    {
        if (!entry["parameters"].is_object()) { return false; }
        for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
        { if (kKeys.find(it.key()) == kKeys.end()) { return false; } }
    }
    return true;
}
static bool NoValueNoncreatureFromJson(const json& entry)
{
    static const std::unordered_set<std::string> kKeys = {
        "endstep_blink_target", "endstep_blink_other", "enter_trigger_doubler_types", "creature_requires_devotion",
        "devotion_color" };
    if (entry.value("template", std::string("custom")) != "custom") { return false; }
    bool any = false;
    for (const auto& t : entry.value("types", json::array()))
    {
        if (!t.is_string()) { return false; }
        const std::string ts = t.get<std::string>();
        if (ts != "Artifact" && ts != "Enchantment" && ts != "Creature") { return false; }
        any = true;
    }
    if (!any) { return false; }
    for (const auto& t : entry.value("supertypes", json::array()))
    { if (!t.is_string() || t.get<std::string>() == "Snow") { return false; } }
    if (!entry.value("keywords", json::array()).empty()) { return false; }
    if (entry.contains("parameters"))
    {
        if (!entry["parameters"].is_object()) { return false; }
        for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
        { if (kKeys.find(it.key()) == kKeys.end()) { return false; } }
    }
    return true;
}
static bool BlinkNoopFromJson(const json& entry)
{
    static const std::unordered_set<std::string> kStatics = { "enter_trigger_doubler_types" };
    if (entry.value("template", std::string("custom")) != "custom") { return false; }
    bool artifact = false;
    for (const auto& t : entry.value("types", json::array()))
    {
        const std::string ts = t.get<std::string>();
        if (ts == "Artifact") { artifact = true; }
        else { return false; }   // Creature / Land / Enchantment / Planeswalker / anything else: not a no-op
    }
    if (!artifact) { return false; }
    for (const auto& t : entry.value("supertypes", json::array()))
    { if (t.get<std::string>() == "Snow") { return false; } }
    if (!entry.value("keywords", json::array()).empty()) { return false; }
    if (entry.contains("parameters") && entry["parameters"].is_object())
    {
        for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
        { if (kStatics.find(it.key()) == kStatics.end()) { return false; } }
    }
    return true;
}
// CardDefinition::enter_doubler_reviewed (see the header and src/cards/data/enter_trigger_doubler_review.json).
// The ENTER-TRIGGER SENTENCE test, mirrored exactly by scripts/analyze_deck.py (EnterTriggerSentence): the oracle
// with every [bracket note] removed, split at '.' and newlines; a sentence counts when it holds the word "when" or
// "whenever" (any case: soulbond's reminder reads "...when either enters") and a word starting with "enter".
// Deliberately coarse -- a false hit only asks for a review, a miss would let a run continue past a gap.
std::string EnterTriggerSentence(const std::string& oracle_in)
{
    std::string oracle;
    int depth = 0;
    for (char ch : oracle_in)
    {
        if (ch == '[') { ++depth; continue; }
        if (ch == ']') { if (depth > 0) { --depth; } continue; }
        if (depth == 0) { oracle.push_back(ch); }
    }
    std::size_t start = 0;
    while (start < oracle.size())
    {
        std::size_t end = oracle.find_first_of(".\n", start);
        if (end == std::string::npos) { end = oracle.size(); }
        const std::string sentence = oracle.substr(start, end - start);
        bool when = false, enter = false;
        std::size_t i = 0;
        while (i < sentence.size())
        {
            while (i < sentence.size() && !std::isalpha(static_cast<unsigned char>(sentence[i]))) { ++i; }
            std::size_t j = i;
            while (j < sentence.size() && std::isalpha(static_cast<unsigned char>(sentence[j]))) { ++j; }
            std::string w = sentence.substr(i, j - i);
            for (char& ch : w) { ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); }
            if (w == "when" || w == "whenever") { when = true; }
            if (w.rfind("enter", 0) == 0) { enter = true; }
            i = j;
        }
        if (when && enter)
        {
            std::size_t a = sentence.find_first_not_of(" \t");
            return a == std::string::npos ? sentence : sentence.substr(a);
        }
        start = end + 1;
    }
    return std::string();
}
static void EnterDoublerReviewFromJson(const json& entry, const std::unordered_set<std::string>& reviewed_cards,
                                       const std::unordered_set<std::string>& reviewed_keywords,
                                       bool& reviewed, std::string& why)
{
    reviewed = false;
    why.clear();
    for (const auto& k : entry.value("keywords", json::array()))
    {
        if (!k.is_string() || reviewed_keywords.find(k.get<std::string>()) == reviewed_keywords.end())
        {
            why = "keyword '" + (k.is_string() ? k.get<std::string>() : std::string("?")) + "' not reviewed";
            return;
        }
    }
    const std::string sentence = EnterTriggerSentence(entry.value("oracle_text", std::string()));
    if (!sentence.empty() && reviewed_cards.find(entry.value("name", std::string())) == reviewed_cards.end())
    {
        why = "enter trigger not reviewed: \"" + sentence + "\"";
        return;
    }
    reviewed = true;
}
// CardDefinition::blink_fungible_sig and blink_value_class (see the header). Reviewed keys: each one's enter / leave
// behaviour reads nothing of the permanent's own colour, cost, P/T or subtypes, and its value class.
// CardDefinition::library_id_bits (see the header).
static std::uint8_t LibraryIdBitsFromJson(const json& entry)
{
    const std::string raw = entry.value("oracle_text", std::string());
    std::string t; t.reserve(raw.size());
    int note = 0;
    for (const char c : raw)
    {
        if (c == '[') { ++note; }
        else if (c == ']' && note > 0) { --note; }
        else if (note == 0) { t += c; }
    }
    const auto has = [&](const char* s) { return t.find(s) != std::string::npos; };
    std::uint8_t bits = 0;
    if (has("huffle") || (has("earch") && has("ibrar"))) { bits |= CardDefinition::kShuffles; }
    if (has("hand on top of") || has("hand into")) { bits |= CardDefinition::kHandReturns; }
    if (has("owner's library") || has("into their library") || has("into your library"))
    { bits |= CardDefinition::kHandReturns | CardDefinition::kBoardReturns; }
    return bits;
}
static void BlinkFungibleFromJson(const json& entry, std::uint64_t& sig, std::uint8_t& value_class)
{
    sig = 0; value_class = 0;
    // key -> value class contribution: 0 = an own-benefit behaviour (normal target), 1 = no own benefit,
    // 2 = a land / artifact / enchantment destroy (low only under the Slime selector), 3 = an exile-payoff watcher.
    static const std::unordered_map<std::string, int> kKeys = {
        { "etb_self_draw", 0 }, { "etb_choose_one", 0 }, { "etb_choose_draw", 0 }, { "etb_choose_token_power", 0 },
        { "etb_choose_token_toughness", 0 }, { "etb_choose_token_subtypes", 0 }, { "etb_choose_token_keywords", 0 },
        { "etb_choose_token_color", 0 }, { "etb_choose_bounce_other_nonland", 0 }, { "etb_self_lifegain", 0 },
        { "ltb_self_creates_tokens", 0 }, { "ltb_token_power", 0 }, { "ltb_token_toughness", 0 },
        { "ltb_token_subtypes", 0 }, { "created_token_color", 0 }, { "enter_trigger_doubler_types", 1 },
        { "endstep_blink_target", 1 }, { "endstep_blink_other", 1 }, { "produces", 1 },
        { "etb_bounce_opp_creature", 1 }, { "creature_requires_devotion", 1 }, { "devotion_color", 1 },
        { "etb_destroy_artifact_enchantment_land", 2 }, { "creature_exiled_self_counters", 3 } };
    const std::string tmpl = entry.value("template", std::string("custom"));
    if (tmpl != "custom" && tmpl != "vanilla_creature" && tmpl != "mana_dork") { return; }
    bool creature = false;
    for (const auto& t : entry.value("types", json::array()))
    { if (t.is_string() && t.get<std::string>() == "Creature") { creature = true; } }
    int own_benefit = 0, low = 0, lde = 0, watcher = 0;
    json params = json::object();
    if (entry.contains("parameters") && entry["parameters"].is_object())
    {
        params = entry["parameters"];
        for (auto it = params.begin(); it != params.end(); ++it)
        {
            const auto k = kKeys.find(it.key());
            if (k == kKeys.end()) { return; }   // an unreviewed key: no fold, a normal target
            if (k->second == 0) { ++own_benefit; }
            else if (k->second == 1) { ++low; }
            else if (k->second == 2) { ++lde; }
            else { ++watcher; }
        }
    }
    json ident = json::object();
    ident["types"] = entry.value("types", json::array());
    ident["supertypes"] = entry.value("supertypes", json::array());
    ident["keywords"] = entry.value("keywords", json::array());
    ident["template"] = tmpl;
    ident["parameters"] = params;
    const std::string s = ident.dump();
    std::uint64_t h = 1469598103934665603ULL;   // FNV-1a 64
    for (char c : s) { h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(c)); h *= 1099511628211ULL; }
    sig = h ? h : 1ULL;
    if (!creature) { return; }
    if (watcher > 0) { value_class = own_benefit == 0 && lde == 0 ? 3 : 0; }
    else if (own_benefit > 0) { value_class = 0; }
    else if (lde > 0) { value_class = 2; }
    else { value_class = 1; }
}
// The bpput whitelist itself (see BpPutLandReaderFromJson below for the review each key passed). Shared with the
// multi-land commute byte (MlCommuteLandFromJson), which accepts every key here plus its own reviewed list.
static const std::unordered_set<std::string>& BpPutSafeKeys()
{
    static const std::unordered_set<std::string> kSafe = {
        // mana / land bodies: their own mana ability and entry, nothing that reads another land
        "produces", "produces_amount", "enters_tapped", "etb_pay_life_to_untap", "mdfc_back_name",
        "mdfc_back_produces", "tap_self_damage", "tap_self_damage_is_trigger", "taps_spawn_opp_token", "etb_lifegain",
        // creature / permanent bodies and their non-land triggers
        "attack_double_team_counters", "enters_with_plus_counters", "enters_with_x_dice_sides",
        "enters_with_x_plus_counters", "upkeep_double_self_counters", "etb_modal_double_self_counters",
        "etb_modal_fight_opp_creature", "reduces_spell_subtype", "reduces_spell_subtype_amount",
        "prevents_minus_counters", "reduces_minus_counters_by_one", "etb_self_lifegain", "persist", "etb_damage_any",
        "etb_damage_equals_power", "etb_destroy_opp_creature", "dies_token_power", "dies_token_subtypes",
        "dies_token_toughness", "dies_trigger_creates_tokens", "dies_watch_includes_self", "dies_watch_subtype",
        "dies_trigger_damage", "opp_creature_enters_life_loss", "own_creature_enters_lifegain",
        "any_creature_enters_lifegain", "etb_opp_creatures_debuff", "opp_dies_life_loss", "etb_created_token_power",
        "etb_created_token_subtypes", "etb_created_token_toughness", "created_token_color", "etb_opp_creates_tokens",
        "ltb_return_creatures", "ltb_return_max_power", "evoke_cost", "etb_choose_color", "chosen_color_pump_power",
        "chosen_color_pump_tough",
        // Iona (Wild Pair, 2026-12-25): reads only the opponent's DECKLIST and hand (the free-turn lock), never our lands;
        // moves no card; no activation (reviewed against FreeTurns.h HeadLocked / OpponentCastBlockedMask).
        "opponents_cant_cast_chosen_color",
        // upkeep-only effects: they resolve before our main phase, never inside it
        "cumulative_upkeep_opp_token", "upkeep_token_power", "upkeep_token_subtypes", "upkeep_token_toughness",
        "upkeep_sac_tutor_creatures", "upkeep_sac_tutor_opp_min",
        // spells that search / tutor: they read the LIBRARY, and each lands its card through a route that arms
        // (to hand, onto the battlefield) or onto the library top (read only by a top-play permission -- a reader)
        "tutor_to_hand", "tutor_types", "tutor_shuffle_after", "tutor_max_mv", "tutor_max_toughness", "tutor_max_power",
        "etb_tutor_hand_count", "tutor_to_top", "tutor_top_count", "land_search_count", "land_search_basic_only", "land_search_subtype",
        "land_search_on_resolve", "land_search_tapped", "land_search_to_hand", "suspend_time_counters",
        "convoke", "tutor_mv_max_is_x", "tutor_to_battlefield_single", "reveal_x_put_permanents",
        // equipment bodies (the equip cost is checked by value below)
        "is_equipment", "equip_grants_haste", "equip_grants_shroud",
        // a walker's starting loyalty (its abilities are checked by effect below)
        "loyalty_start",
    };
    return kSafe;
}

// THE SITE-10 INERT-LAND FOLD's READER BYTE (CardDefinition::bpput_land_reader; the fold and its proof are at
// TurnSolver::PutLandIsInert, docs/design/bpput-inert-land-fold.md). A definition is a NON-reader iff every key
// of its JSON `parameters` object is on the whitelist below (with the two value conditions). Each whitelisted key
// was reviewed against its engine reader for three properties, all of which it must have:
//   (1) it never reads OUR LANDS ON THE BATTLEFIELD in a way that decides what a plan can do -- no land / land-type
//       / basic count, no land as a target, cost, sacrifice, bounce, blink or untap victim, no land-entered-this-turn
//       condition, no landfall trigger, no per-land mana (a land-tap bonus);
//   (2) it never moves a library card into a zone a plan can act from (hand, battlefield, graveyard, exile, the
//       playable top) EXCEPT through a route that arms its own breakpoint (a draw / tutor to hand: the hand half; a
//       put: the battlefield half) or outside our main phase (an upkeep trigger);
//   (3) it is not an activated ability with a MANA cost (the land-put credit is proven for casts only).
// Anything else -- including every key not listed, i.e. every param added later -- makes a reader: this byte FAILS
// TOWARD READER, which only declines a fold. Widening the list needs the same three-way review per key.
static bool BpPutLandReaderFromJson(const json& entry, bool& mana_reader)
{
    mana_reader = false;
    // A TEMPLATE carries behaviour of its own: only the four whose behaviour is their params (custom), a land's
    // mana ability (basic_land), a vanilla body, or a mana dork's {T} are reviewed; any other template is a reader.
    const std::string tmpl = entry.value("template", std::string("custom"));
    if (tmpl != "custom" && tmpl != "basic_land" && tmpl != "vanilla_creature" && tmpl != "mana_dork") { return true; }
    // ...and a landwalk keyword reads lands (the defender's, but stay on the reader side).
    if (entry.contains("keywords") && entry["keywords"].is_array())
    {
        for (const json& kw : entry["keywords"])
        { if (kw.is_string() && kw.get<std::string>().find("walk") != std::string::npos) { return true; } }
    }
    if (!entry.contains("parameters")) { return false; }   // a vanilla definition holds nothing that reads
    const json& p = entry["parameters"];
    if (!p.is_object()) { return true; }
    const std::unordered_set<std::string>& kSafe = BpPutSafeKeys();
    static const std::unordered_set<std::string> kSafeLoyalty = { "beast_token_33", "draw_greatest_power" };
    for (auto it = p.begin(); it != p.end(); ++it)
    {
        const std::string& k = it.key();
        if (kSafe.count(k) != 0) { continue; }
        if (k == "equip_cost_generic" && it.value().is_number_integer() && it.value().get<int>() == 0) { continue; }
        // The MANA SINKS outside the cast funding order (property 3): a suspend (the Suspend action runs in the
        // PRE-CAST pass, ahead of the credited cast), a mana-cost equip or a counter-removal activation. They read
        // an untapped put land's mana and nothing else of it.
        if (k == "suspend_cost" || k == "equip_cost_generic" || k == "remove_counter_destroy_art_ench_cost")
        { mana_reader = true; continue; }
        if (k == "loyalty_abilities" && it.value().is_array())
        {
            bool ok = true;
            for (const json& ab : it.value())
            {
                if (!ab.is_object() || !ab.contains("effect") || !ab["effect"].is_string()
                    || kSafeLoyalty.count(ab["effect"].get<std::string>()) == 0) { ok = false; break; }
            }
            if (ok) { continue; }
        }
        return true;
    }
    return false;
}

// THE MULTI-LAND COMMUTE BYTE (CardDefinition::ml_commute_land; TurnSolver::MultiLandComposable, Grozoth G10). A
// multi-land plan plays "these lands, then Y, then the casts" where the breakpoint route played "these lands, the
// casts, then Y"; the two reach the same board when Y's ENTRY commutes with the casts (which are non-readers: the cover
// refuses any other cast). So the byte asks, per `parameters` key, the narrower question than the bpput review:
//   (1) the land's entry reads nothing a non-land, non-reader cast can change, and changes nothing such a cast reads;
//   (2) the entry moves no card between zones (no sacrifice, bounce, fetch, dig, put from hand) and spends no mana;
//   (3) every other ability is a mana ability (in the composite it only ADDS mana before the casts), an activation
//       (the cover refuses any non-cast action in the plan) or a static that only land readers read.
// Keys reviewed for it beyond the bpput whitelist (2026-12-26, against their engine readers in CardDatabase.h):
//   fastland_max_other_lands (entry reads our LAND count only; a non-land cast cannot change it),
//   etb_choose_color_fixed (the CLB Gates' colour lock: a fanned entry pin, reads nothing),
//   chosen_color_adds_basic_land_type / all_nonbasic_land_types (static land types: land readers only),
//   tap_is_life_payment, is_filter, any_color_filter, mana_colors_of_controlled_subtype,
//   mana_per_other_controlled_subtype, mana_per_creature_feeder_generic (mana abilities),
//   tap_treasure_cost, tap_treasure_tap_other_subtype, tap_target_pump_cost, tap_target_pump_power,
//   tap_target_pump_tough, tap_target_pump_per_subtype_both, tap_target_pump_grants_unblockable, tap_tutor_put_cost,
//   tap_tutor_put_return_self, tutor_required_subtype, alt_win_distinct_named_subtype, alt_win_distinct_named_count
//   (activations and the alternate-win check on Maze's End's activation),
//   gates_enter_untapped (a replacement on LATER Gates' entry; never read by a cast, and both routes keep the lands'
//   relative order).
// NOT on it, on purpose: etb_sacrifice_unless_pay (Gateway Plaza spends mana at entry), etb_bounce_land (a Karoo can tap
// a land for a cast and then bounce it), etb_replace_sacrifice_untapped_lands / etb_sacrifice_lands (Lotus Vale /
// Field: which lands are untapped or sacrificed depends on the casts' payment), hand_put_self_cost, every fetch key.
// Such lands keep the extra-drop breakpoint. Unlike the commute ORDER fold between two lands (bpput non-readers only:
// two fastlands do not commute with each other), this byte never folds two lands: it only lets a land be a prefix or
// a continuation, and both routes play the lands in the same relative order.
static bool MlCommuteLandFromJson(const json& entry)
{
    bool land = false, creature = false;
    if (entry.contains("types") && entry["types"].is_array())
    {
        for (const json& t : entry["types"])
        {
            if (!t.is_string()) { continue; }
            if (t.get<std::string>() == "Land") { land = true; }
            if (t.get<std::string>() == "Creature") { creature = true; }
        }
    }
    if (!land || creature) { return false; }
    const std::string tmpl = entry.value("template", std::string("custom"));
    if (tmpl != "custom" && tmpl != "basic_land") { return false; }
    if (!entry.contains("parameters")) { return true; }
    const json& p = entry["parameters"];
    if (!p.is_object()) { return false; }
    static const std::unordered_set<std::string> kCommute = {
        "fastland_max_other_lands", "etb_choose_color_fixed", "chosen_color_adds_basic_land_type",
        "all_nonbasic_land_types", "tap_is_life_payment", "is_filter", "any_color_filter",
        "mana_colors_of_controlled_subtype", "mana_per_other_controlled_subtype", "mana_per_creature_feeder_generic",
        "tap_treasure_cost", "tap_treasure_tap_other_subtype", "tap_target_pump_cost", "tap_target_pump_power",
        "tap_target_pump_tough", "tap_target_pump_per_subtype_both", "tap_target_pump_grants_unblockable",
        "tap_tutor_put_cost", "tap_tutor_put_return_self", "tutor_required_subtype", "alt_win_distinct_named_subtype",
        "alt_win_distinct_named_count", "gates_enter_untapped",
        // ...and the qualifiers of Maze's End's activated search (what it finds, the shuffle): activation keys.
        "tutor_types", "tutor_shuffle_after",
    };
    const std::unordered_set<std::string>& kSafe = BpPutSafeKeys();
    for (auto it = p.begin(); it != p.end(); ++it)
    {
        const std::string& k = it.key();
        if (kCommute.count(k) != 0) { continue; }   // reviewed for this byte (Maze's End's activation keys included)
        // The bpput list admits library searches that arm their own breakpoint; a LAND whose entry searches or tutors
        // moves a card, so it is not a commuting entry (property 2): declined.
        if (k.rfind("tutor_", 0) == 0 || k.rfind("land_search_", 0) == 0 || k.rfind("etb_tutor", 0) == 0
            || k.rfind("reveal_x", 0) == 0 || k == "suspend_time_counters" || k == "convoke") { return false; }
        if (kSafe.count(k) == 0) { return false; }
    }
    return true;
}

// THE REDUNDANT-LEGEND FOLD's bytes (CardDefinition::dup_legend_inert / watch_free; the fold and its soundness argument
// are at DuplicateLegendCastDominated, DecisionProviders.cpp). Each whitelisted key was reviewed against its engine
// reader. FAILS CLOSED both ways: a key, template or keyword not listed makes the byte false, which only declines the
// fold. Widening a list needs the same review per key.
//   STATIC (dup_legend_inert): the key is a static ability of the permanent, an attack trigger of it, or a removal-only
//   cast trigger -- nothing on its entry, its leaving or its arrival in a graveyard, nothing a second copy adds while
//   the first is in play (the legend rule leaves exactly one of them, CR 704.5j).
//   WATCH-FREE (watch_free): STATIC plus the keys of a card that acts only through its OWN cast, entry, activation,
//   attack, upkeep / end step or resolution -- never on another object's cast, entry, death or graveyard arrival -- and
//   rewards neither mana spent, lands tapped nor a smaller hand. put_into_graveyard_shuffles_graveyard (Emrakul) is
//   the one key that READS the graveyard: see the coupling argument at DuplicateLegendCastDominated.
static void DupLegendBytesFromJson(const json& entry, bool& dup_legend_inert, bool& watch_free)
{
    dup_legend_inert = false;
    watch_free       = false;
    static const std::unordered_set<std::string> kStatic = {
        "kruphix_banks_mana", "no_max_hand_size", "creature_requires_devotion", "devotion_color",
        "retains_unspent_green_mana", "pump_per_unspent_green_mana", "cant_be_countered",
        "protection_from_colored_spells", "annihilator", "attack_exile_defender_top",
        // removal-only cast triggers (USER 2026-12-05 of Ulamog: "its cast trigger can only cost us" in the goldfish)
        "cast_trigger_exile_target_permanents", "cast_trigger_destroy_target_permanents",
        "inert_abilities_reviewed",   // Sphere of Safety / Tranquil Light: abilities that change nothing in the goldfish
    };
    static const std::unordered_set<std::string> kWatchFree = {
        "produces", "produces_amount", "enters_tapped", "etb_pay_life_to_untap", "etb_bounce_land",
        "fetch_land_types", "fetch_hold_human_only", "land_search_count", "land_search_activation_cost",
        "land_search_activation_taps", "land_search_activation_sacrifice_self", "land_search_activation_life_cost",
        "land_search_basic_only", "land_search_share_land_type", "land_search_tapped", "land_search_allow_partial",
        "land_search_on_resolve", "land_search_subtype", "suspend_time_counters", "suspend_cost",
        "reduces_spell_subtype", "reduces_spell_subtype_amount", "reduces_spell_subtype_colorless_only",
        "tap_tutor_put_cost", "tap_tutor_put_to_hand", "tutor_types", "tutor_color", "tutor_shuffle_after",
        "each_upkeep_untap_all", "end_step_untap_lands", "static_extra_land_drops", "cast_trigger_extra_turns",
        "cast_trigger_draw", "put_into_graveyard_shuffles_graveyard",
    };
    // Evergreen static keywords (plus Suspend for watch_free: a card's own exile-and-cast route). Lowercased.
    static const std::unordered_set<std::string> kKw = {
        "flying", "indestructible", "trample", "vigilance", "reach", "haste", "hexproof", "shroud", "menace",
        "deathtouch", "lifelink", "first strike", "double strike", "defender",
    };
    const std::string tmpl = entry.value("template", std::string("custom"));
    if (tmpl != "custom" && tmpl != "basic_land" && tmpl != "vanilla_creature") { return; }
    const bool has_params = entry.contains("parameters") && entry["parameters"].is_object()
                         && !entry["parameters"].empty();
    if (tmpl == "custom" && !has_params) { return; }   // a custom card with no params acts through code we cannot see
    if (entry.contains("parameters") && !entry["parameters"].is_object()) { return; }
    bool kw_static = true, kw_watch = true;
    if (entry.contains("keywords"))
    {
        if (!entry["keywords"].is_array()) { return; }
        for (const json& kw : entry["keywords"])
        {
            if (!kw.is_string()) { return; }
            std::string k = kw.get<std::string>();
            for (char& c : k) { c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
            if (kKw.count(k) != 0) { continue; }
            kw_static = false;
            if (k != "suspend") { kw_watch = false; }
        }
    }
    bool all_static = true, all_watch = true;
    if (has_params)
    {
        const json& p = entry["parameters"];
        for (auto it = p.begin(); it != p.end(); ++it)
        {
            const bool st = kStatic.count(it.key()) != 0;
            if (!st) { all_static = false; }
            if (!st && kWatchFree.count(it.key()) == 0) { all_watch = false; }
        }
    }
    watch_free = kw_watch && all_watch;
    bool legendary = false, land = false, permanent = false;
    if (entry.contains("supertypes") && entry["supertypes"].is_array())
    { for (const json& t : entry["supertypes"]) { if (t.is_string() && t.get<std::string>() == "Legendary") { legendary = true; } } }
    if (entry.contains("types") && entry["types"].is_array())
    {
        for (const json& t : entry["types"])
        {
            if (!t.is_string()) { continue; }
            const std::string ty = t.get<std::string>();
            if (ty == "Land") { land = true; }
            if (ty == "Creature" || ty == "Artifact" || ty == "Enchantment") { permanent = true; }
        }
    }
    dup_legend_inert = legendary && permanent && !land && kw_static && all_static && watch_free;
}

// THE ETB-COUNTER TWIN's inertness bytes (CardDefinition::etbc_spell_inert / etbc_top_tutor / etbc_board_inert; the
// reader and its soundness argument are at EtbcTwinInert, TurnSolver.cpp). The question each answers: can this card
// make a creature ENTER the battlefield inside a main-phase plan apply -- directly, through a trigger, or through a
// breakpoint continuation (a draw / a card to hand / a newly playable top), whose casts run under the plan's pin?
// Each whitelisted key was reviewed against its engine readers. FAILS CLOSED: a key, template, type or keyword not
// listed makes the byte false, which only keeps a twin. Widening a list needs the same review per key.
//   SPELL keys: what the card does when it is cast or played, when it resolves and when IT enters.
//     mana / land bodies: their own mana ability and entry (a shock's life, a tapped entry). cycling_cost is an
//       activation from hand, which a plan carries as its own Action kind (the reader admits only casts and land
//       plays). The FETCH keys put a LAND from the library: the reader requires every land in the library to be
//       spell-inert itself (no creature land, no land with an entry trigger), and any landfall watcher is a board key.
//     land auras: static mana (Utopia Sprawl's colour choice is a resolution pick, not an entry).
//     tutor to top: the card goes to the library top; it arms a continuation only under the tutor-to-top reset
//       (TopResolveActive, TurnSolver.cpp's tutor_to_top arming) -- etbc_top_tutor makes the reader test that -- or
//       when the new top is castable / playable from there, which needs a top-play permanent (a board key, not
//       whitelisted).
//     upkeep_triad_exile_free_play: Triple Triad's trigger is at the beginning of upkeep, never inside a main apply;
//       the casts it permits are plan Actions, checked one by one.
//   BOARD keys (additionally): a permanent or graveyard card whose keys fire only on its OWN cast or entry, in
//     combat, as a static, or through an activation the plan carries as an Action:
//     Arbor Elf / Voyaging Satyr's land untap (a mana activation: it untaps a land), annihilator and Ulamog's attack
//     exile (combat), cant_be_countered / protection / controller_life_cant_change (static), the cast triggers
//     (fire on the card's own cast only), put_into_graveyard_shuffles_graveyard (Emrakul: a shuffle, no entry, no
//     draw), Terastodon's entry tokens (its own entry only: etb_created_token_* is read off a battlefield watcher
//     only under etb_other_subtype_creates_tokens, which is not listed), Emiel the Blessed's blink (ActivateBlink)
//     and its optional ETB counter (the watcher itself: counters, never an entry).
static void EtbcInertBytesFromJson(const json& entry, bool& spell_inert, bool& top_tutor, bool& board_inert,
                                   bool& top_play, bool& moves_top)
{
    spell_inert = false;
    top_tutor   = false;
    board_inert = false;
    top_play    = false;
    moves_top   = false;
    // TOP-PLAY PERMISSIONS (board only): casting and playing from the library top, looking at it. Each acts through
    // a plan Action (a cast or land play with cast_from_top / land_from_top) or through a breakpoint when the top
    // CHANGES (TopSpellNewlyPlayable / TopLandNewlyPlayable after a cast); the reader admits such a board only for a
    // plan that cannot change the top. The free once-per-turn cast is a cost rule of a plan's own cast.
    static const std::unordered_set<std::string> kTopPlay = {
        "cast_spells_from_library_top", "play_lands_from_library_top", "library_top_look",
        "free_hand_or_top_cast_once_own_turn",
    };
    // Spell keys whose resolution or activation CHANGES the library top: a tutor to the top, a fetch's shuffle.
    static const std::unordered_set<std::string> kMovesTop = {
        "tutor_to_top", "tutor_top_count", "fetch_land_types", "land_search_count", "land_search_activation_cost",
        "land_search_activation_taps", "land_search_activation_sacrifice_self", "land_search_activation_life_cost",
        "land_search_basic_only",
    };
    static const std::unordered_set<std::string> kSpell = {
        "produces", "produces_amount", "enters_tapped", "etb_pay_life_to_untap", "cycling_cost",
        "fetch_land_types", "fetch_hold_human_only", "land_search_count", "land_search_activation_cost",
        "land_search_activation_taps", "land_search_activation_sacrifice_self", "land_search_activation_life_cost",
        "land_search_basic_only",
        "is_aura", "is_land_aura", "land_aura_extra_mana", "land_aura_produces", "land_aura_host_subtype",
        "etb_choose_color",
        "upkeep_triad_exile_free_play",
        // lands' own costs and entries: a painland's self-damage, energy, an optional tapped entry for a rad counter
        "tap_self_damage", "etb_energy", "energy_per_colored_tap", "etb_optional_tapped_rad",
        // ACTIVATED abilities of a land: draw, Clue, damage. Each runs only as a plan Action of its own kind, which the
        // reader does not admit -- a plan that activates one keeps its twin.
        "tap_draw_cost", "tap_draw_cost_less_per_rad", "tap_investigate_cost", "tap_damage_cost",
        "tap_damage_each_opponent",
        // statics: an aura's shroud grant, Training Grounds' activation-cost reduction
        "land_aura_grants_shroud", "reduces_creature_activation",
    };
    static const std::unordered_set<std::string> kTopTutor = { "tutor_to_top", "tutor_top_count", "tutor_types" };
    static const std::unordered_set<std::string> kBoard = {
        "mana_requires_land_subtype", "untap_target_land", "untap_target_land_subtype",
        "annihilator", "attack_exile_defender_top", "cant_be_countered", "protection_from_colored_spells",
        "controller_life_cant_change", "cast_trigger_extra_turns", "cast_trigger_draw",
        "cast_trigger_exile_target_permanents", "put_into_graveyard_shuffles_graveyard",
        "created_token_color", "etb_created_token_power", "etb_created_token_subtypes", "etb_created_token_toughness",
        "etb_destroy_own_noncreature_max",
        "blink_cost", "blink_own_only", "blink_returns_tapped",
        "other_creature_etb_counter_cost", "other_creature_etb_counter_subtype", "other_creature_etb_counters",
        "other_creature_etb_counters_subtype",
        // Cloud of Faeries / Peregrine Drake: their own entry untaps lands
        "etb_untap_lands",
        // a tutor-to-hand sorcery (Living Wish, Eladamri's Call): resolution keys, inert in a graveyard (a permanent
        // carrying one acts on its own entry only)
        "tutor_to_hand", "tutor_shuffle_after", "exiles_self_on_resolve", "wish_from_sideboard",
    };
    // Evergreen static / combat keywords. Lowercased. (No persist / undying / encore / unearth: those return or
    // make creatures.)
    static const std::unordered_set<std::string> kKw = {
        "flying", "indestructible", "trample", "vigilance", "reach", "haste", "hexproof", "shroud", "menace",
        "deathtouch", "lifelink", "first strike", "double strike", "defender", "devoid", "enchant", "investigate",
    };
    // ...of which a NONCREATURE spell may carry only Enchant (an Aura's targeting restriction) and Investigate (the
    // marker of a land's Clue activation, tap_investigate_cost).
    static const std::unordered_set<std::string> kSpellKw = { "enchant", "investigate" };
    const std::string tmpl = entry.value("template", std::string("custom"));
    const bool spell_tmpl = tmpl == "custom" || tmpl == "basic_land";
    const bool board_tmpl = spell_tmpl || tmpl == "mana_dork" || tmpl == "vanilla_creature";
    if (!board_tmpl) { return; }
    const bool has_params = entry.contains("parameters") && entry["parameters"].is_object()
                         && !entry["parameters"].empty();
    if (tmpl == "custom" && !has_params) { return; }   // a custom card with no params acts through code we cannot see
    if (entry.contains("parameters") && !entry["parameters"].is_object()) { return; }
    bool kw_ok = true, kw_none = true;   // kw_none: no keyword outside kSpellKw
    if (entry.contains("keywords"))
    {
        if (!entry["keywords"].is_array()) { return; }
        for (const json& kw : entry["keywords"])
        {
            if (!kw.is_string()) { return; }
            std::string k = kw.get<std::string>();
            for (char& c : k) { c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
            if (kSpellKw.count(k) == 0) { kw_none = false; }
            if (kKw.count(k) == 0) { kw_ok = false; }
        }
    }
    bool creature = false;
    if (!entry.contains("types") || !entry["types"].is_array()) { return; }
    for (const json& t : entry["types"])
    {
        if (!t.is_string()) { return; }
        if (t.get<std::string>() == "Creature") { creature = true; }
    }
    bool all_spell = true, all_board = true, any_top = false, any_top_play = false, any_moves = false;
    if (has_params)
    {
        const json& p = entry["parameters"];
        for (auto it = p.begin(); it != p.end(); ++it)
        {
            const std::string& k = it.key();
            if (kMovesTop.count(k) != 0) { any_moves = true; }
            if (kTopPlay.count(k) != 0) { all_spell = false; any_top_play = true; continue; }
            if (kSpell.count(k) != 0) { continue; }
            if (kTopTutor.count(k) != 0) { any_top = true; continue; }
            all_spell = false;
            if (kBoard.count(k) == 0) { all_board = false; }
        }
    }
    spell_inert = spell_tmpl && !creature && kw_none && all_spell;
    top_tutor   = spell_inert && any_top;
    board_inert = kw_ok && all_board;
    top_play    = board_inert && any_top_play;
    moves_top   = spell_inert && any_moves;
}

void CardDatabase::LoadFromJson(const std::filesystem::path& path)
{
    // Parsing a card interns its subtypes; re-open the registry for this (single-threaded) load.
    // RebuildInternedIndex() re-freezes at the end. See SubtypeRegistry.h.
    SubtypeRegistry::Instance().Thaw();
    std::ifstream file(path);
    if (!file)
    {
        throw std::runtime_error("Cannot open card data file: " + path.string());
    }

    json root = json::parse(file);
    if (!root.contains("cards"))
    {
        throw std::runtime_error("Card data file missing 'cards' array: " + path.string());
    }
    // Blood Sun's mana-only projections to build once every definition is final (see the land block below).
    std::vector<std::pair<std::string, json>> land_twin_params;
    // The enter-trigger doubler review (CardDefinition::enter_doubler_reviewed), the sibling of the card file. A
    // missing file reviews nothing, which fails safe: every enter-trigger card is then unreviewed.
    std::unordered_set<std::string> doubler_reviewed_cards, doubler_reviewed_keywords;
    {
        const std::filesystem::path review_path = path.parent_path() / "enter_trigger_doubler_review.json";
        std::ifstream rf(review_path);
        if (rf)
        {
            const json review = json::parse(rf);
            for (const auto& k : review.value("keywords", json::array()))
            { if (k.is_string()) { doubler_reviewed_keywords.insert(k.get<std::string>()); } }
            if (review.contains("cards") && review["cards"].is_object())
            {
                for (auto it = review["cards"].begin(); it != review["cards"].end(); ++it)
                { doubler_reviewed_cards.insert(it.key()); }
            }
        }
    }

    std::unordered_set<std::string> seen_card_names;
    for (const json& entry : root["cards"])
    {
        const std::string name = entry.at("name").get<std::string>();
        if (!seen_card_names.insert(name).second)
        { throw std::runtime_error("Duplicate card definition: " + name + " in " + path.string()); }
        CardDefinition def;
        def.card   = BuildCardFromJson(entry);
        def.tier   = entry.value("template", std::string("custom")) == "custom"
                     ? CardTier::Custom : CardTier::Template;
        def.tmpl   = CardTemplateFromString(entry.value("template", std::string("custom")));
        if (entry.contains("parameters"))
        {
            def.params = BuildParamsFromJson(entry["parameters"]);
        }
        def.bpput_land_reader = BpPutLandReaderFromJson(entry, def.bpput_mana_reader);
        def.blink_noop = BlinkNoopFromJson(entry);
        def.mana_only_land = ManaOnlyLandFromJson(entry, &def.mana_only_land_cycling);
        def.venser_twin_inert = VenserTwinInertFromJson(entry);
        def.novalue_noncreature = NoValueNoncreatureFromJson(entry);
        EnterDoublerReviewFromJson(entry, doubler_reviewed_cards, doubler_reviewed_keywords,
                                   def.enter_doubler_reviewed, def.enter_doubler_unreviewed_why);
        BlinkFungibleFromJson(entry, def.blink_fungible_sig, def.blink_value_class);
        def.library_id_bits = LibraryIdBitsFromJson(entry);
        def.ml_commute_land = MlCommuteLandFromJson(entry);
        DupLegendBytesFromJson(entry, def.dup_legend_inert, def.watch_free);
        {
            // CardDefinition::ability_less_body (USER Q5). Fails closed on anything unexpected.
            bool body = entry.value("template", std::string()) == "vanilla_creature"
                && (!entry.contains("parameters") || (entry["parameters"].is_object() && entry["parameters"].empty()));
            if (body && entry.contains("supertypes") && entry["supertypes"].is_array())
            { for (const json& st : entry["supertypes"]) { if (st.is_string() && st.get<std::string>() == "Legendary") { body = false; } } }
            if (body && entry.contains("keywords") && entry["keywords"].is_array())
            {
                for (const json& kw : entry["keywords"])
                {
                    const std::string k = kw.is_string() ? kw.get<std::string>() : std::string();
                    if (k != "Flying" && k != "Reach" && k != "Vigilance" && k != "Trample" && k != "Menace") { body = false; }
                }
            }
            def.ability_less_body = body && def.card.IsCreature() && !def.card.HasSupertype(Supertype::Legendary);
        }
        EtbcInertBytesFromJson(entry, def.etbc_spell_inert, def.etbc_top_tutor, def.etbc_board_inert,
                               def.etbc_top_play, def.etbc_moves_top);
        // Planar Nexus: the CDA lives on the card's subtype set, where every subtype reader looks.
        if (def.params.all_nonbasic_land_types) { def.card.m_subtypes.SetAllNonbasicLandTypes(true); }
        // Rhonas the Indomitable: the cheap "can't attack unless" marker CanAttackFull tests before it pays a lookup
        // (Keyword::AttackRestricted -- an engine marker, never a printed keyword). On the definition card, so every
        // battlefield copy carries it exactly as it carries Defender.
        if (def.params.attack_requires_other_power > 0) { def.card.AddKeyword(Keyword::AttackRestricted); }
        // BEHAVIOURAL IDENTITY (see CardDefinition::behaviour_identity). Digest the WHOLE entry
        // minus the two provably non-behavioural keys, rather than digesting a hand-picked list of
        // behavioural ones. That direction is the load-bearing choice: including an irrelevant key
        // only makes two cards look DIFFERENT, which merely declines a fold, whereas omitting a
        // relevant one makes them look the SAME and licenses a wrong collapse. So this fails toward
        // "not interchangeable", and a card param invented tomorrow is covered with no edit here.
        //
        // nlohmann's default `json` stores objects in a std::map, so `dump()` emits keys in sorted
        // order and the digest is canonical regardless of how cards.json happens to be written.
        {
            json ident = entry;
            // A GATE keeps its NAME in its identity: Maze's End counts "Gates with different names"
            // (CardParams::alt_win_distinct_named_subtype), so two Gates differing only in name are
            // NOT interchangeable -- folding them (LandSearchClasses, the hand-cast folds) would drop
            // the line that reaches ten names. Planar Nexus is every nonbasic type, Gate included.
            bool name_matters = entry.contains("parameters")
                && entry["parameters"].value("all_nonbasic_land_types", false);
            if (entry.contains("subtypes") && entry["subtypes"].is_array())
            {
                for (const auto& st : entry["subtypes"])
                { if (st.is_string() && st.get<std::string>() == "Gate") { name_matters = true; } }
            }
            for (const char* k : { "name", "oracle_text" })
            {
                if (name_matters && std::string(k) == "name") { continue; }
                if (ident.contains(k)) { ident.erase(k); }
            }
            const std::string s = ident.dump();
            std::uint64_t h = 1469598103934665603ULL;            // FNV-1a 64
            for (char c : s)
            {
                h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(c));
                h *= 1099511628211ULL;
            }
            // 0 is reserved for "no identity" (Register-built definitions), so never hand it out.
            def.behaviour_identity = h ? h : 1ULL;
        }
        // BLOOD SUN's mana-only projection and self-guard (CardDefinition::land_ability_loss_twin /
        // mana_only_identity / land_ungated_ability; the key classes are cards/LandAbilityClasses.h). Digested the
        // same way as behaviour_identity above, with every GATED key and the land's keywords dropped, so two lands
        // that differ only in what Blood Sun removes (Lotus Vale, Lotus Field) share it. The twin itself is built
        // after the loop (it copies the finished definition); a land with nothing to drop gets none.
        if (def.card.IsLand())
        {
            json ident = entry;
            json stripped = json::object();
            bool drops = false;
            const bool trig_ping = entry.contains("parameters") && entry["parameters"].is_object()
                && entry["parameters"].value("tap_self_damage_is_trigger", false);
            if (entry.contains("parameters") && entry["parameters"].is_object())
            {
                for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
                {
                    const landloss::LandKeyClass c = landloss::ClassifyLandKey(it.key());
                    if (c == landloss::LandKeyClass::Gated || (trig_ping && landloss::StripsTapSelfDamage(it.key())))
                    { drops = true; continue; }
                    if ((c == landloss::LandKeyClass::SelfGuard || c == landloss::LandKeyClass::Unclassified)
                        && def.land_ungated_ability.empty())
                    { def.land_ungated_ability = it.key(); }
                    stripped[it.key()] = it.value();
                }
            }
            ident["parameters"] = stripped;
            if (ident.contains("keywords")) { ident["keywords"] = json::array(); }
            for (const char* k : { "name", "oracle_text" }) { if (ident.contains(k)) { ident.erase(k); } }
            const std::string s = ident.dump();
            std::uint64_t h = 1469598103934665603ULL;            // FNV-1a 64, as behaviour_identity
            for (char c : s)
            {
                h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(c));
                h *= 1099511628211ULL;
            }
            def.mana_only_identity = h ? h : 1ULL;
            if (drops) { land_twin_params.emplace_back(def.card.m_name.str(), std::move(stripped)); }
        }
        // THE OVERLORD VICTIM FOLD's premises (CardDefinition::upkeep_fold_audited / _keeper; the proof
        // and every audited key's reader are at SpellEffects.h UpkeepSacFoldReps). A WHITELIST of raw keys:
        // anything not on it -- including a param invented tomorrow -- disables the fold for every state
        // holding the card.
        {
            static const char* const kAuditedParams[] = {
                // lands / mana (no creature reader)
                "produces", "etb_pay_life_to_untap", "etb_replace_sacrifice_land_subtype", "sac_for_mana_amount",
                "sac_for_mana_color", "sac_for_mana_victim_land_subtype", "suspend_time_counters", "suspend_cost",
                "ritual_floating_mana", "ritual_float_color", "grants_ripple",
                // library tutors (read the LIBRARY only)
                "tutor_to_hand", "tutor_types", "tutor_shuffle_after", "tutor_required_subtype",
                // ...and Grim Tutor's "You lose 3 life" (our life total only; no creature reader)
                "lose_life_on_resolve",
                // ...and Diabolic Revelation's "up to X cards" (the LIBRARY only; X is the cast's own)
                "tutor_up_to_x",
                // a creature as sacrifice FODDER (any creature; the victim is searched)
                "sac_additional_creature", "upkeep_sacrifice_creature",
                // a NAME count (Shadowborn Apostle: creatures named like the source)
                "sac_named_count", "sac_named_activation_cost",
                // devotion-scaled token ETB (reads mana symbols: a token has none)
                "etb_tokens_per_devotion_color", "etb_created_token_power", "etb_created_token_toughness",
                "etb_created_token_subtypes", "etb_created_token_keywords", "created_token_color",
                // end-step drawbacks (a target test by EXCLUDED SUBTYPE; our hand)
                "endstep_morbid_destroy_target_creature", "endstep_destroy_excluded_subtype",
                "endstep_each_player_discards_hand",
                // the creature-COUNT anthem (every creature counts once, every creature is pumped)
                "creature_count_anthem_tiers", "creature_count_anthem_power", "creature_count_anthem_keywords",
            };
            static const char* const kDrawbackParams[] = {
                "upkeep_sacrifice_creature", "endstep_morbid_destroy_target_creature",
                "endstep_destroy_excluded_subtype", "endstep_each_player_discards_hand",
            };
            static const char* const kAuditedTemplates[] = { "custom", "vanilla_creature", "basic_land" };
            // Keywords: combat-only or inert tags (goldfish: nothing blocks; Flying USER-approved inert).
            static const char* const kBenignKeywords[] = {
                "Flying", "Trample", "Vigilance", "Double strike", "First strike", "Haste", "Menace", "Reach",
                "Lifelink", "Deathtouch",
            };
            static const char* const kAuditedTagKeywords[] = { "Suspend", "Morbid" };
            auto in = [](const auto& arr, const std::string& k)
            { for (const char* a : arr) { if (k == a) { return true; } } return false; };
            bool audited = in(kAuditedTemplates, entry.value("template", std::string("custom")));
            bool drawback = false, benign_kw = true;
            if (audited && entry.contains("parameters") && entry["parameters"].is_object())
            {
                for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
                {
                    if (!in(kAuditedParams, it.key())) { audited = false; break; }
                    if (in(kDrawbackParams, it.key())) { drawback = true; }
                }
            }
            if (audited && entry.contains("keywords") && entry["keywords"].is_array())
            {
                for (const json& kw : entry["keywords"])
                {
                    const std::string k = kw.is_string() ? kw.get<std::string>() : std::string{};
                    if (in(kBenignKeywords, k)) { continue; }
                    if (in(kAuditedTagKeywords, k)) { benign_kw = false; continue; }
                    audited = false; break;
                }
            }
            def.upkeep_fold_audited = audited;
            def.upkeep_fold_keeper  = audited && !drawback && benign_kw && def.card.IsCreature();
        }
        // HERALD'S HORN TAKE FOLD's premise (CardDefinition::hand_gain_audited; the fold and its proof are at
        // SpellEffects.h HornTakeFoldHolds). Audited 2026-11-13 card by card for the Boars list: none of these
        // keys can put a card into its controller's hand mid-turn, net of the card's own play --
        //   * mana / land keys: produce mana, enter tapped, pay life; a fetch SEARCHES onto the battlefield;
        //   * etb_bounce_land (Gruul Turf): the Karoo returns a land, but it left the hand to be played, so the
        //     hand is not larger than before it was played (net 0). A Karoo put from the LIBRARY needs a
        //     non-land-typed land search, which is no audited card's;
        //   * Lightning Greaves' equip keys, Flinthoof Boar's static pump and self haste;
        //   * Zhur-Taa Druid's tap_mana_damage_each_opponent (Boars I2a): its ping deals damage, it never moves a card;
        //   * Herald of Ilharg's cast trigger (Boars I2b): +1/+1 counters and damage, it never moves a card;
        //   * End-Raze Forerunners' ETB (Boars I3a): until-EOT +2/+2 and vigilance on the team, it never moves a card;
        //   * Herald's Horn's own keys: its upkeep take is COUNTED explicitly by the fold (one card per trigger).
        // Anything else -- including every param a later Boars card adds -- is unaudited until someone audits it.
        {
            static const char* const kHandAuditedParams[] = {
                "produces", "produces_amount", "produces_one_color", "creature_mana_only", "enters_tapped",
                "etb_pay_life_to_untap", "checkland_subtypes", "etb_bounce_land",
                "fetch_land_types", "land_search_count", "land_search_activation_cost", "land_search_activation_taps",
                "land_search_activation_sacrifice_self", "land_search_activation_life_cost", "fetch_hold_human_only",
                "is_equipment", "equip_cost_generic", "equip_grants_haste", "equip_grants_shroud",
                "self_pump_if_land_subtype", "self_haste_cost",
                "chooses_creature_type", "reduces_spell_subtype_amount", "reduces_spell_subtype_creature_only",
                "upkeep_look_top_chosen_type_to_hand",
                "tap_mana_damage_each_opponent",   // Zhur-Taa Druid: damage only, never a card
                "creature_cast_trigger_plus_counters", "creature_cast_counter_damage_min_mv",   // Herald of Ilharg: counters + damage
                "etb_other_creatures_pump_power", "etb_other_creatures_pump_tough",              // End-Raze Forerunners (I3a):
                "etb_other_creatures_grant_vigilance",                                           //   a temp pump + vigilance, never a card
                // Raggadragga (I3b): an anthem, an attack untap and a cast-trigger untap + pump -- never a card.
                "lord_affects_mana_ability_creatures", "power_bonus", "tough_bonus",
                "attack_untap_mana_ability_attackers", "cast_trigger_untap_pump_target_min_spent",
                "cast_trigger_untap_pump_power", "cast_trigger_untap_pump_tough", "cast_trigger_untap_pump_grants_trample",
                // Decimator of the Provinces (I4): an alternative cost and a cast-trigger team pump -- never a card.
                "emerge_cost", "cast_trigger_team_pump_power", "cast_trigger_team_pump_tough", "cast_trigger_team_pump_trample",
                // Ilharg, the Raze-Boar (I5a): the put moves a card hand -> battlefield (the hand only shrinks); the
                // end-step RETURN is a hand gain, so it is audited ONLY together with HornTakeFoldHolds' explicit
                // bounded term (+1 per attack-put source that could attack this turn) -- never on its own.
                "attack_put_creature_from_hand", "attack_put_return_at_end_step",
                // Ilharg's death clause (I5b): graveyard -> LIBRARY (third from the top), never the hand.
                "dies_to_library_position",
            };
            static const char* const kHandAuditedTemplates[] = { "custom", "vanilla_creature", "basic_land", "mana_dork" };
            static const char* const kHandBenignKeywords[] = {
                "Flying", "Exalted", "Equip", "Trample", "Haste", "Vigilance", "Reach", "First strike",
                "Double strike", "Menace", "Lifelink", "Deathtouch", "Defender",
            };
            auto in = [](const auto& arr, const std::string& k)
            { for (const char* a : arr) { if (k == a) { return true; } } return false; };
            bool ok = in(kHandAuditedTemplates, entry.value("template", std::string("custom")));
            if (ok && entry.contains("parameters") && entry["parameters"].is_object())
            {
                for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
                { if (!in(kHandAuditedParams, it.key())) { ok = false; break; } }
            }
            if (ok && entry.contains("keywords") && entry["keywords"].is_array())
            {
                for (const json& kw : entry["keywords"])
                {
                    const std::string k = kw.is_string() ? kw.get<std::string>() : std::string{};
                    if (!in(kHandBenignKeywords, k)) { ok = false; break; }
                }
            }
            def.hand_gain_audited = ok;
        }
        // FORGOTTEN ANCIENT's S4 gate premise (CardDefinition::library_reach_audited; the gate and its proof are at
        // SpellEffects.h FaGreatestPowerReaderReachable). Audited 2026-12-20 card by card for the Green Stompy list:
        // none of these keys moves a LIBRARY card into the hand, into exile-to-play or onto the battlefield mid-turn
        // (the draw step is counted by the gate itself). Mana keys produce mana; Arbor Elf untaps a land; Kitchen
        // Finks gains life and persists (graveyard -> battlefield, itself); Primordial Hydra / Forgotten Ancient /
        // Overwhelming Stampede / Primalcrux move counters or power; Rancor returns from the GRAVEYARD; Indrik destroys
        // an artifact or enchantment; Greaves equips; Exploration grants land drops; Thrun cannot be countered.
        {
            static const char* const kReachAuditedParams[] = {
                "produces", "produces_amount", "produces_one_color", "creature_mana_only", "enters_tapped",
                "mana_requires_land_subtype", "untap_target_land", "untap_target_land_subtype",
                "etb_self_lifegain", "persist", "enters_with_x_plus_counters", "upkeep_double_self_counters",
                "aura_power_bonus", "aura_tough_bonus", "is_aura", "to_graveyard_from_battlefield_return_to_hand",
                "static_extra_land_drops", "is_equipment", "equip_cost_generic", "equip_grants_haste",
                "equip_grants_shroud", "etb_choose_color", "is_land_aura", "land_aura_extra_mana", "land_aura_produces",
                "land_aura_host_subtype", "etb_destroy_artifact_enchantment", "pt_equals_devotion_color",
                "cant_be_countered", "resolve_team_pump_greatest_power", "resolve_team_pump_trample",
                "any_spell_cast_self_plus_counters", "upkeep_move_self_plus_counters", "loyalty_start",
                // Mosswort Bridge's hideaway DOES move library cards (it exiles one of the next four, then plays it
                // free): audited because the gate counts it itself -- FaGreatestPowerReaderReachable widens its reach
                // by hideaway_count for a hideaway land in hand or drawn this turn (the whole library when a walker
                // could move the top first), and reads the hidden card of a Bridge on the battlefield.
                "hideaway_count", "hideaway_play_cost", "hideaway_play_min_total_power",
            };
            // `loyalty_abilities` is audited PER EFFECT, never as a key (Garruk, Primal Hunter's -3 draws cards: a library
            // card into the hand, exactly what the gate guards). Garruk, Caller of Beasts' three, audited 2026-12-20:
            // the +1 moves only CREATURE cards from the library to the hand (the rest go to the bottom), the -3 puts a
            // card from the HAND, and the emblem puts only a CREATURE card from the library (then shuffles, after the
            // draw step) -- none can bring a noncreature reader (Overwhelming Stampede) into reach, and a creature
            // reader already widens the gate to the whole library (FaGreatestPowerReaderReachable).
            static const char* const kReachAuditedLoyaltyEffects[] = {
                "reveal_top_creatures_to_hand", "put_green_creature_from_hand", "emblem_creature_cast_tutor_put",
            };
            static const char* const kReachAuditedTemplates[] = { "custom", "vanilla_creature", "basic_land", "mana_dork" };
            static const char* const kReachBenignKeywords[] = {
                "Flying", "Trample", "Haste", "Vigilance", "Reach", "First strike", "Double strike", "Menace",
                "Lifelink", "Deathtouch", "Defender", "Hexproof", "Shroud", "Indestructible", "Regenerate", "Persist",
                "Enchant", "Equip",
            };
            auto in = [](const auto& arr, const std::string& k)
            { for (const char* a : arr) { if (k == a) { return true; } } return false; };
            bool ok = in(kReachAuditedTemplates, entry.value("template", std::string("custom")));
            if (ok && entry.contains("parameters") && entry["parameters"].is_object())
            {
                for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
                {
                    if (it.key() == "loyalty_abilities" && it.value().is_array())
                    {
                        for (const json& ab : it.value())
                        {
                            const std::string eff = (ab.is_object() && ab.contains("effect") && ab["effect"].is_string())
                                                  ? ab["effect"].get<std::string>() : std::string{};
                            if (!in(kReachAuditedLoyaltyEffects, eff)) { ok = false; break; }
                        }
                        if (!ok) { break; }
                        continue;
                    }
                    if (!in(kReachAuditedParams, it.key())) { ok = false; break; }
                }
            }
            if (ok && entry.contains("keywords") && entry["keywords"].is_array())
            {
                for (const json& kw : entry["keywords"])
                {
                    const std::string k = kw.is_string() ? kw.get<std::string>() : std::string{};
                    if (!in(kReachBenignKeywords, k)) { ok = false; break; }
                }
            }
            def.library_reach_audited = ok;
        }
        // HELD-DROP CAST FOLD premises (CardDefinition::hold_cast_audited / hold_board_inert / hold_plain_land; the
        // fold and its proof are at DecisionProviders.cpp FlickerProvider::HoldLandFoldArmed). Audited 2026-12-21
        // card by card for the Flicker list:
        //   * produces (Birds of Paradise): a mana ability, never a card;
        //   * etb_bounce_opp_creature (Reflector Mage): an OPPONENT's creature to its owner's hand -- not ours;
        //   * etb_destroy_artifact_enchantment_land (Acidic Slime): destroys, never moves a card to a hand;
        //   * enter_trigger_doubler_types (Panharmonicon): doubles ETB triggers of entering ARTIFACTS / CREATURES --
        //     a land entering is neither, and it only doubles what an audited (card-free) ETB does;
        //   * endstep_blink_target / endstep_blink_other (Teleportation Circle, Soulherder, Thassa): AT THE BEGINNING
        //     OF THE END STEP -- a draw it causes comes after the last main phase, when no land can be played;
        //   * creature_requires_devotion / devotion_color (Thassa): devotion counts mana symbols, lands have none;
        //   * creature_exiled_self_counters (Soulherder): +1/+1 counters;
        //   * Thragtusk's ETB life and LTB token: life and a token, never a card;
        //   * on the BOARD only: etb_self_draw (the Walls) and Aether Channeler's etb_choose_* modes fire when the card
        //     ENTERS -- already on the battlefield, nothing an audited card does makes it enter again before the end
        //     step; and the land keys (mana, entry, fetch, Karoo, Spara's Headquarters' cycling -- which works only
        //     from the HAND).
        // Keywords: Flying, Deathtouch, Defender, Indestructible (and Cycling on the board, see above).
        {
            static const char* const kHoldCastParams[] = {
                "produces", "etb_bounce_opp_creature", "etb_destroy_artifact_enchantment_land",
                "enter_trigger_doubler_types", "endstep_blink_target", "endstep_blink_other",
                "creature_requires_devotion", "devotion_color", "creature_exiled_self_counters",
                "etb_self_lifegain", "ltb_self_creates_tokens", "ltb_token_power", "ltb_token_toughness",
                "ltb_token_subtypes", "created_token_color",
            };
            static const char* const kHoldBoardExtraParams[] = {
                "etb_self_draw", "etb_choose_one", "etb_choose_token_power", "etb_choose_token_toughness",
                "etb_choose_token_subtypes", "etb_choose_token_keywords", "etb_choose_token_color",
                "etb_choose_bounce_other_nonland", "etb_choose_draw",
                "produces_amount", "enters_tapped", "etb_pay_life_to_untap", "checkland_subtypes", "etb_bounce_land",
                "fetch_land_types", "land_search_count", "land_search_activation_cost", "land_search_activation_taps",
                "land_search_activation_sacrifice_self", "land_search_activation_life_cost", "fetch_hold_human_only",
                "cycling_cost",
            };
            static const char* const kHoldPlainLandParams[] = {
                "produces", "produces_amount", "etb_pay_life_to_untap", "checkland_subtypes",
            };
            static const char* const kHoldCastTemplates[]  = { "custom", "vanilla_creature", "mana_dork" };
            static const char* const kHoldBoardTemplates[] = { "custom", "vanilla_creature", "mana_dork", "basic_land" };
            static const char* const kHoldCastKeywords[]   = { "Flying", "Deathtouch", "Defender", "Indestructible" };
            static const char* const kHoldBoardKeywords[]  = { "Flying", "Deathtouch", "Defender", "Indestructible",
                                                               "Cycling" };
            auto in = [](const auto& arr, const std::string& k)
            { for (const char* a : arr) { if (k == a) { return true; } } return false; };
            const std::string tmpl = entry.value("template", std::string("custom"));
            bool cast_ok  = in(kHoldCastTemplates, tmpl) && !def.card.IsLand();
            bool board_ok = in(kHoldBoardTemplates, tmpl);
            bool plain_ok = tmpl == "basic_land" && def.card.IsLand();
            if (entry.contains("parameters") && entry["parameters"].is_object())
            {
                for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
                {
                    const std::string& k = it.key();
                    if (!in(kHoldCastParams, k)) { cast_ok = false; }
                    if (!in(kHoldCastParams, k) && !in(kHoldBoardExtraParams, k)) { board_ok = false; }
                    if (!in(kHoldPlainLandParams, k)) { plain_ok = false; }
                }
            }
            if (entry.contains("keywords") && entry["keywords"].is_array())
            {
                for (const json& kw : entry["keywords"])
                {
                    const std::string k = kw.is_string() ? kw.get<std::string>() : std::string{};
                    if (!in(kHoldCastKeywords, k)) { cast_ok = false; }
                    if (!in(kHoldBoardKeywords, k)) { board_ok = false; }
                    plain_ok = false;
                }
            }
            def.hold_cast_audited = cast_ok;
            def.hold_board_inert  = board_ok;
            def.hold_plain_land   = plain_ok;
        }
        // POST-COMBAT NO-KILL premise (CardDefinition::postcombat_nokill_audited; the deck audit is
        // GoldFishRunner::DeckPostCombatCannotKill). Audited 2026-12-21 card by card against cards.json for the Flicker
        // list. Nothing below can make an opponent lose, whenever it is cast, activated or triggered (an end-step blink
        // re-fires every ENTER trigger, so ETBs count as post-combat):
        //   mana / land keys (produces, entry, check / pay-life / bounce lands, fetch activation, Spara's cycling): mana,
        //     a land, a card for us;
        //   etb_self_draw (the Walls), etb_choose_* (Aether Channeler: a 1/1 Bird token, bounce a nonland, draw): a card
        //     for us, a token, a bounce;
        //   etb_bounce_opp_creature (Reflector Mage): to its owner's hand; etb_destroy_artifact_enchantment_land (Acidic
        //     Slime): a destroy (a land destroy is the FREE-TURN axis, gated separately, never a loss);
        //   enter_trigger_doubler_types (Panharmonicon): doubles audited ETBs only;
        //   endstep_blink_* (Teleportation Circle, Soulherder, Thassa): a blink re-entry; creature_exiled_self_counters
        //     (Soulherder): +1/+1 counters, after combat no damage; creature_requires_devotion / devotion_color (Thassa);
        //   etb_self_lifegain / ltb_self_creates_tokens / ltb_token_* / created_token_color (Thragtusk): our life, a token;
        //   loyalty_start + loyalty_abilities whose effects are blink_own_permanent_until_end_step (Venser +2: a blink),
        //     creatures_unblockable_this_turn (Venser -1: no combat after the post-combat main), and
        //     emblem_spell_cast_exile_target (Venser -8: exiles a permanent on a cast -- the free-turn axis again).
        // Keywords: Flying, Deathtouch, Defender, Indestructible, Cycling (Cycling only draws). Templates: custom,
        // vanilla_creature, mana_dork, basic_land.
        {
            static const char* const kNoKillParams[] = {
                "produces", "produces_amount", "enters_tapped", "etb_pay_life_to_untap", "checkland_subtypes",
                "etb_bounce_land", "fetch_land_types", "land_search_count", "land_search_activation_cost",
                "land_search_activation_taps", "land_search_activation_sacrifice_self",
                "land_search_activation_life_cost", "fetch_hold_human_only", "cycling_cost",
                "etb_self_draw", "etb_choose_one", "etb_choose_token_power", "etb_choose_token_toughness",
                "etb_choose_token_subtypes", "etb_choose_token_keywords", "etb_choose_token_color",
                "etb_choose_bounce_other_nonland", "etb_choose_draw",
                "etb_bounce_opp_creature", "etb_destroy_artifact_enchantment_land", "enter_trigger_doubler_types",
                "endstep_blink_target", "endstep_blink_other", "creature_requires_devotion", "devotion_color",
                "creature_exiled_self_counters", "etb_self_lifegain", "ltb_self_creates_tokens", "ltb_token_power",
                "ltb_token_toughness", "ltb_token_subtypes", "created_token_color", "loyalty_start",
            };
            static const char* const kNoKillLoyalty[] = {
                "blink_own_permanent_until_end_step", "creatures_unblockable_this_turn", "emblem_spell_cast_exile_target",
            };
            static const char* const kNoKillTemplates[] = { "custom", "vanilla_creature", "mana_dork", "basic_land" };
            static const char* const kNoKillKeywords[]  = { "Flying", "Deathtouch", "Defender", "Indestructible",
                                                            "Cycling" };
            auto in = [](const auto& arr, const std::string& k)
            { for (const char* a : arr) { if (k == a) { return true; } } return false; };
            bool ok = in(kNoKillTemplates, entry.value("template", std::string("custom")));
            if (ok && entry.contains("parameters") && entry["parameters"].is_object())
            {
                for (auto it = entry["parameters"].begin(); ok && it != entry["parameters"].end(); ++it)
                {
                    const std::string& k = it.key();
                    if (k == "loyalty_abilities")
                    {
                        if (!it.value().is_array()) { ok = false; break; }
                        for (const json& ab : it.value())
                        {
                            if (!ab.is_object() || !ab.contains("effect") || !ab["effect"].is_string()
                                || !in(kNoKillLoyalty, ab["effect"].get<std::string>())) { ok = false; break; }
                        }
                        continue;
                    }
                    if (!in(kNoKillParams, k)) { ok = false; }
                    // A token's keywords are audited like the card's own (a hasty token could swing the turn it is made).
                    if (k == "etb_choose_token_keywords")
                    {
                        if (!it.value().is_array()) { ok = false; break; }
                        for (const json& kw : it.value())
                        { if (!kw.is_string() || !in(kNoKillKeywords, kw.get<std::string>())) { ok = false; break; } }
                    }
                }
            }
            if (ok && entry.contains("keywords") && entry["keywords"].is_array())
            {
                for (const json& kw : entry["keywords"])
                {
                    if (!kw.is_string() || !in(kNoKillKeywords, kw.get<std::string>())) { ok = false; break; }
                }
            }
            def.postcombat_nokill_audited = ok;
        }
        // THE BOUNCE-LAND CYCLE RULE's premise (CardDefinition::land_return_inert; the reader is TurnSolver.h
        // KarooCycleReadersAbsent, the rule MTG_BP_KAROO_CYCLE). Audited 2026-12-26 card by card for the Grozoth list
        // (and the Karoo / Oboro lands): none of these keys can make a LAND CARD IN HAND matter other than as a land
        // drop. A returned land that can be played again is the extra-drop half's business (LandDropNewlyOpen arms on
        // it), so the land-drop keys are audited; anything that discards, counts or reveals the hand, puts a card
        // from it, or activates from it is not.
        //   * mana / land bodies: their own mana ability and entry; a Karoo's return; Oboro's self-return (the
        //     returner, not a reader); a fetch searches the LIBRARY onto the battlefield; Gemstone Mine's counters;
        //   * land-drop count (Exploration, Azusa, Fastbond): more drops, read by the extra-drop half;
        //   * library tutors to hand / battlefield (Grozoth's ETB, Trinket Mage, Tooth and Nail), Ancient Stirrings'
        //     look-and-take and plain draws: the LIBRARY only;
        //   * Myojin of Life's Web: puts CREATURE cards from hand (PutCreatureCardsFromHand tests IsCreature); the
        //     reader never keeps a land that is a creature, so a returned land is never one it can put;
        //   * Terastodon's destroy-own-noncreature and its tokens, Amulet's untap, Mana Reflection's doubler, Sol
        //     Ring, Nullstone Gargoyle's counter, Grozoth's lose-defender: the battlefield / the stack only;
        //   * transmute_cost (Grozoth): an activation from hand that discards THIS card -- audited on a NONLAND card
        //     only, since a land with transmute (Tolaria West) returned to hand could transmute.
        // Templates: draw_spell is param-driven (ResolveDrawSpell: every discard / put-back is its own key).
        {
            static const char* const kLandRetAuditedParams[] = {
                "produces", "produces_amount", "enters_tapped", "etb_pay_life_to_untap", "etb_bounce_land",
                "self_bounce_cost", "enters_with_mana_counters", "mana_counters_are_mining",
                "sacrifice_when_mana_counters_empty", "fetch_land_types", "land_search_count",
                "land_search_activation_cost", "land_search_activation_taps", "land_search_activation_sacrifice_self",
                "land_search_activation_life_cost", "mana_rock", "tap_mana_doubler",
                "static_extra_land_drops", "unlimited_land_plays", "land_play_damage_after_first",
                "tutor_to_hand", "tutor_types", "tutor_shuffle_after", "tutor_exact_mv", "tutor_max_mv", "tutor_optional",
                "etb_tutor_hand_count", "tooth_and_nail", "dig_look", "dig_take", "dig_take_colorless",
                "dig_take_optional", "draw",
                "cast_from_hand_enters_with_divinity_counters", "divinity_counter_cost_put_creature_cards_from_hand",
                "indestructible_with_divinity_counter",
                "etb_destroy_own_noncreature_max", "created_token_color", "etb_created_token_power",
                "etb_created_token_toughness", "etb_created_token_subtypes",
                "untap_own_permanent_entering_tapped", "counter_first_noncreature_spell_each_turn",
                "opponents_cant_cast_chosen_color", "self_lose_defender_cost",
            };
            // G16 (MTG_LAND_RET_WIDE, CardDefinition::land_return_inert_wide): the Blood Sun and Maze's End lists, audited
            // card by card 2026-12-27 against the same question. Battlefield / library / stack only: Blood Sun's
            // ability loss and ETB draw; fastland and colour-Gate entry (tapped-ness, a colour choice, a basic type);
            // City of Brass / Thran Portal tap pings; filters and any-colour taps; Lotus Field / Lotus Vale / Scorched
            // Ruins' sacrifice of lands ON THE BATTLEFIELD; Gateway Plaza's pay-or-sacrifice; Gond / Baldur's / Basilisk /
            // Black / Heap Gate (battlefield counts, pumps, Treasure taps); Guild Summit (draws from the LIBRARY when a
            // Gate enters -- a replayed Gate is a land drop); Gates Ablaze (Gates on the battlefield); Maze's End (its
            // activation fetches from the library and returns ITSELF -- the returner, not a reader; the alt win counts the
            // battlefield); Archdruid's Charm / Diabolic Revelation / Grim Tutor / Dimir Machinations (library);
            // Time Warp, Emrakul and Ulamog (turns, the stack, the opponent's permanents and library). And two that do
            // read a land in hand but never inside OUR main phase, where a breakpoint's re-solve lives: Burgeoning
            // (an OPPONENT's land play) and Manabond (our END STEP; the line's own rollout plays it on the real hand).
            // NOT audited: Talon Gates of Madara's hand_put_self_cost -- a returned Talon Gates can be put again from
            // hand without a land drop, a new option.
            static const char* const kLandRetWideParams[] = {
                "lands_lose_nonmana_abilities", "etb_self_draw", "fastland_max_other_lands",
                "opponent_land_play_put_land_from_hand", "tap_self_damage", "tap_self_damage_is_trigger",
                "tutor_up_to_x", "look_top_target_player_exile_reorder", "targeting", "cant_be_countered",
                "cast_trigger_extra_turns", "annihilator", "put_into_graveyard_shuffles_graveyard",
                "protection_from_colored_spells", "is_filter", "lose_life_on_resolve", "produces_one_color",
                "etb_sacrifice_lands", "etb_replace_sacrifice_untapped_lands", "extra_turns_on_resolve",
                "cast_trigger_exile_target_permanents", "attack_exile_defender_top",
                "tutor_land_to_battlefield", "tutor_land_enters_tapped", "tutor_nonland_to_hand",
                "modal_exile_target_artifact_enchantment", "mana_per_creature_feeder_generic",
                "mana_per_other_controlled_subtype", "tap_target_pump_cost", "tap_target_pump_power",
                "tap_target_pump_tough", "tap_target_pump_per_subtype_both", "tap_target_pump_grants_unblockable",
                "etb_choose_color", "etb_choose_color_fixed", "damage_all_creatures_x_per_subtype",
                "etb_sacrifice_unless_pay", "gates_enter_untapped", "mana_colors_of_controlled_subtype",
                "etb_tap_subtype_draw", "draw_on_other_subtype_enter", "any_color_filter", "tap_treasure_cost",
                "tap_treasure_tap_other_subtype", "endstep_may_dump_hand_lands_discard_hand", "tap_tutor_put_cost",
                "tap_tutor_put_return_self", "tutor_required_subtype", "alt_win_distinct_named_subtype",
                "alt_win_distinct_named_count", "all_nonbasic_land_types", "chosen_color_adds_basic_land_type",
                "tap_is_life_payment",
            };
            static const char* const kLandRetNonlandOnlyParams[] = { "transmute_cost" };
            static const char* const kLandRetTemplates[] = { "custom", "vanilla_creature", "basic_land", "draw_spell" };
            static const char* const kLandRetBenignKeywords[] = {
                "Flying", "Trample", "Haste", "Vigilance", "Reach", "First strike", "Double strike", "Menace",
                "Lifelink", "Deathtouch", "Defender", "Hexproof", "Shroud", "Indestructible",
            };
            static const char* const kLandRetNonlandOnlyKeywords[] = { "Transmute" };
            auto in = [](const auto& arr, const std::string& k)
            { for (const char* a : arr) { if (k == a) { return true; } } return false; };
            const bool is_land = def.card.IsLand();
            const std::string tmpl = entry.value("template", std::string("custom"));
            const bool has_params = entry.contains("parameters") && entry["parameters"].is_object()
                                 && !entry["parameters"].empty();
            // a custom card with no params acts through code we cannot see (DupLegendBytesFromJson's reading)
            bool ok = in(kLandRetTemplates, tmpl) && !(tmpl == "custom" && !has_params);
            if (ok && entry.contains("parameters") && !entry["parameters"].is_object()) { ok = false; }
            bool wide_key = false;   // a param only the G16 list audits
            if (ok && has_params)
            {
                for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
                {
                    if (in(kLandRetAuditedParams, it.key())) { continue; }
                    if (!is_land && in(kLandRetNonlandOnlyParams, it.key())) { continue; }
                    if (in(kLandRetWideParams, it.key())) { wide_key = true; continue; }
                    ok = false; break;
                }
            }
            if (ok && entry.contains("keywords"))
            {
                if (!entry["keywords"].is_array()) { ok = false; }
                else
                {
                    for (const json& kw : entry["keywords"])
                    {
                        const std::string k = kw.is_string() ? kw.get<std::string>() : std::string{};
                        if (in(kLandRetBenignKeywords, k)) { continue; }
                        if (!is_land && in(kLandRetNonlandOnlyKeywords, k)) { continue; }
                        ok = false; break;
                    }
                }
            }
            def.land_return_inert      = ok && !wide_key;
            def.land_return_inert_wide = ok;
        }
        // CardDefinition::param_mana_costs -- see the header. Recursive over nested objects / arrays, so a cost
        // inside a structured param is found too. A string qualifies only when it is ENTIRELY mana symbols, so a
        // name, a colour list ("W") or a subtype never does.
        if (entry.contains("parameters") && entry["parameters"].is_object())
        {
            auto is_mana_string = [](const std::string& s) -> bool
            {
                if (s.size() < 3 || s.front() != '{' || s.back() != '}') { return false; }
                bool in = false;
                for (char c : s)
                {
                    if (c == '{') { if (in) { return false; } in = true; continue; }
                    if (c == '}') { if (!in) { return false; } in = false; continue; }
                    if (!in) { return false; }
                    if (!((c >= '0' && c <= '9') || c == 'W' || c == 'U' || c == 'B' || c == 'R' || c == 'G'
                          || c == 'C' || c == 'X' || c == 'S' || c == 'P' || c == '/')) { return false; }
                }
                return !in;
            };
            std::function<void(const std::string&, const json&)> walk = [&](const std::string& key, const json& v)
            {
                if (v.is_object()) { for (auto it = v.begin(); it != v.end(); ++it) { walk(it.key(), it.value()); } }
                else if (v.is_array()) { for (const json& e : v) { walk(key, e); } }
                else if (v.is_string() && key.find("reduc") == std::string::npos
                         && is_mana_string(v.get<std::string>()))
                { def.param_mana_costs.emplace_back(key, ManaCostFromString(v.get<std::string>())); }
            };
            walk(std::string{}, entry["parameters"]);
            const json& prm = entry["parameters"];
            if (prm.contains("equip_cost_generic") && prm["equip_cost_generic"].is_number_integer()
                && prm["equip_cost_generic"].get<int>() > 0)
            {
                ManaCost eq;
                eq.generic = prm["equip_cost_generic"].get<int>();
                def.param_mana_costs.emplace_back("equip_cost_generic", eq);
            }
        }
        // THE SEQUENTIAL-WALK SUPPLY BOUND's premises (CardDefinition::walk_bound_audited; the bound and its
        // proof are at TurnSolver.cpp SeqWalkProvablyShort). A WHITELIST of raw keys, like the upkeep fold's:
        // a param invented tomorrow is NOT audited, and an unaudited card anywhere the bound looks (a walk
        // member, any permanent, a land in the library a member can fetch) sends the subset to the real walk.
        // Audited 2026-11-12 card by card against cards.json for the Hydras list; every key below was
        // grep-checked to have no reader in the payer (ManaPayment.cpp), the live-cost recompute
        // (EffectiveSpellCostImpl) or the walk (SeqWalkFixedOrder) other than the three MECHANISMS the bound
        // prices explicitly.
        {
            // The mechanisms the bound PRICES: a land's own tap, a global land-tap bonus (Vernal Bloom / Nissa /
            // Gauntlet of Power), a Warchief-style subtype reducer (Gargos), a land search that puts a land.
            static const char* const kWalkMechanismParams[] = {
                "produces",
                "land_tap_bonus", "land_tap_bonus_subtype", "land_tap_bonus_produces", "land_tap_bonus_you_only",
                "land_tap_bonus_basic", "land_tap_bonus_same_color", "land_tap_bonus_same_as_land", "etb_choose_color",
                "reduces_spell_subtype", "reduces_spell_subtype_amount", "reduces_spell_subtype_creature_only",
                "land_search_on_resolve", "land_search_count", "land_search_basic_only", "land_search_subtype",
            };
            // INERT for mana sequencing: counters, combat, ETB/attack/upkeep riders, non-mana activations
            // (the walk never activates; a loyalty ability is never a mana source to the payer), Equipment
            // (only an Equip ACTION reaches the walk, and an unlocking one is refused before the bound),
            // suspend (a different action kind; the hard cast pays the printed cost).
            static const char* const kWalkInertParams[] = {
                "enters_with_plus_counters", "attack_double_team_counters", "enters_with_x_plus_counters",
                "enters_with_x_dice_sides", "upkeep_double_self_counters", "remove_counter_destroy_art_ench_cost",
                "etb_modal_double_self_counters", "etb_modal_fight_opp_creature",
                "chosen_color_pump_power", "chosen_color_pump_tough",
                "loyalty_start", "loyalty_abilities",
                "suspend_time_counters", "suspend_cost",
                "is_equipment", "equip_cost_generic", "equip_grants_haste", "equip_grants_shroud",
                // Audited 2026-12-26 for Panglacial Ramp. An anthem's P/T; land drops (the walk plays no land) and a
                // put on the opponent's turn; an X drain; a library cast (its count only ADDS to a search's bill, and
                // LB leaves it out); how a land ENTERS (tapped, or life for untapped: a put land is already priced as
                // an untapped one, and so is a card a search puts into the hand); a land's cycling and its own search
                // activation (other action kinds, never a cast).
                "affects_all_creatures", "power_bonus", "tough_bonus",
                "static_extra_land_drops", "opponent_land_play_put_land_from_hand",
                "x_drain_each_opponent", "x_drain_multiplier", "cast_from_library_while_searching",
                "enters_tapped", "etb_pay_life_to_untap", "land_search_tapped", "land_search_to_hand", "cycling_cost",
                "land_search_activation_cost", "land_search_activation_taps", "land_search_activation_sacrifice_self",
                "land_search_pair_distinct_subtypes", "land_search_subtype_alt",
            };
            static const char* const kWalkTemplates[] = { "custom", "vanilla_creature", "basic_land", "lord_effect" };
            static const char* const kWalkKeywords[] = {
                "Flying", "Trample", "Vigilance", "Double strike", "First strike", "Haste", "Menace", "Reach",
                "Lifelink", "Deathtouch", "Ward", "Shroud", "Hexproof", "Indestructible", "Suspend", "Equip", "Cycling",
            };
            auto in = [](const auto& arr, const std::string& k)
            { for (const char* a : arr) { if (k == a) { return true; } } return false; };
            const std::string tmpl = entry.value("template", std::string("custom"));
            bool ok = in(kWalkTemplates, tmpl);
            // A land is a source only through AvailableManaPool's BasicLand-template test, so every audited land
            // must carry that template (a custom-template land could be tapped by a path the bound never saw).
            if (ok && def.card.IsLand() && tmpl != "basic_land") { ok = false; }
            if (ok && entry.contains("parameters") && entry["parameters"].is_object())
            {
                for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
                {
                    if (!in(kWalkMechanismParams, it.key()) && !in(kWalkInertParams, it.key())) { ok = false; break; }
                    // `produces` is priced only as a LAND's own tap.
                    if (it.key() == "produces" && !def.card.IsLand()) { ok = false; break; }
                }
            }
            if (ok && entry.contains("keywords") && entry["keywords"].is_array())
            {
                for (const json& kw : entry["keywords"])
                {
                    if (!kw.is_string() || !in(kWalkKeywords, kw.get<std::string>())) { ok = false; break; }
                }
            }
            def.walk_bound_audited = ok;
        }
        // THE INERT-FODDER DOMINANCE PRUNE's premises (CardDefinition::fodder_inert / _inert_outlet / _board_audited /
        // _deck_audited; the prune and its proof are at TurnSolver.cpp BuildSacFodderMenuCtx). WHITELISTS of raw keys,
        // audited 2026-11-19 card by card for the Goblins list (the only single-colour sac-for-mana outlet deck):
        //   * INERT: what a creature cast and eaten in the SAME main phase never uses -- a combat trigger (Lackey's
        //     put, Piledriver's / Muxus' attack pump), a static P/T lord (read only by combat and P/T displays: no
        //     audited board card reads power in a main phase), an echo (paid next upkeep, never by a dead body);
        //   * BOARD: + mana production with no spend restriction, tutors (read the library), its OWN entry / cast
        //     riders (damage, tokens, a reveal-put), a sac outlet's eat-for-mana / eat-for-damage (a body eaten
        //     there is not eaten for mana), haste grants, Aether Vial's counters. None watches another creature
        //     enter, die, be cast or be counted, and none makes mana another spend could not use;
        //   * DECK: + the watchers that act only FROM THE BATTLEFIELD (a death trigger, Krenko's count, Three Tree
        //     City's count, Cavern's creature-only mana, Warchief's reducer, Pashalik's outlet tokens): a body dead
        //     in this main is invisible to them anywhere else. Anything reading the turn's history (spells cast,
        //     creatures died / entered) or the graveyard is unaudited, so it disables the prune from any zone.
        {
            static const char* const kInertParams[] = {
                "combat_damage_puts_subtype_from_hand", "attack_pump_power_per_other_matching",
                "attack_self_pump_per_other_subtype", "attack_self_pump_power", "attack_self_pump_tough",
                "subtypes_affected", "power_bonus", "tough_bonus", "lord_excludes_self", "echo_cost",
            };
            static const char* const kOutletManaParams[] = {
                "sac_creature_outlet", "sac_creature_requires_subtype", "sac_outlet_add_mana_color",
                "sac_outlet_add_mana_amount",
            };
            static const char* const kBoardParams[] = {
                "produces", "produces_amount", "enters_tapped", "enters_tapped_with_depletion", "tap_self_damage",
                "tap_self_damage_any_mode", "mana_rock", "upkeep_adds_charge",
                "tutor_to_hand", "tutor_types", "tutor_shuffle_after",
                "damage", "targeting", "etb_damage_each_opponent", "etb_damage_any", "channel_cost", "channel_damage",
                "etb_self_creates_tokens", "etb_created_token_power", "etb_created_token_toughness",
                "etb_created_token_subtypes", "created_token_color",
                "etb_reveal_count", "etb_reveal_put_subtypes", "etb_reveal_put_creatures_only", "etb_reveal_put_max_mv",
                "sac_creature_cost", "sac_outlet_damage", "grants_haste",
            };
            static const char* const kDeckParams[] = {
                "dies_watch_subtype", "dies_watch_includes_self", "dies_trigger_damage", "dies_trigger_impulse_exile",
                "dies_impulse_requires_subtype", "dies_impulse_expiry_next_turn", "dies_trigger_creates_tokens",
                "dies_token_power", "dies_token_toughness", "dies_token_subtypes",
                "tap_creates_tokens_per_controlled_subtype", "tap_created_token_power", "tap_created_token_toughness",
                "tap_created_token_subtypes",
                "mana_per_creature_subtype", "mana_per_creature_feeder_generic", "choose_type_on_enter",
                "colored_creature_only", "colored_creature_chosen_type", "reduces_spell_subtype",
                "sac_outlet_creates_tokens", "sac_outlet_token_power", "sac_outlet_token_toughness",
                "sac_outlet_token_subtypes",
            };
            static const char* const kInertTemplates[] = { "custom", "vanilla_creature", "lord_effect" };
            static const char* const kBoardTemplates[] = {
                "custom", "vanilla_creature", "lord_effect", "basic_land", "direct_damage", "mana_dork" };
            static const char* const kFodderKeywords[] = {
                "Flying", "Trample", "Vigilance", "Double strike", "First strike", "First Strike", "Haste", "Menace",
                "Reach", "Lifelink", "Deathtouch", "Defender", "Shroud", "Hexproof", "Indestructible", "Ward",
            };
            auto in = [](const auto& arr, const std::string& k)
            { for (const char* a : arr) { if (k == a) { return true; } } return false; };
            const std::string tmpl = entry.value("template", std::string("custom"));
            bool inert = in(kInertTemplates, tmpl) && def.card.IsCreature();
            bool inert_outlet = inert;
            bool board = in(kBoardTemplates, tmpl);
            bool deck  = board;
            // A custom-template card with NO parameters is either vanilla or modelled somewhere this audit cannot
            // see (by name): not audited. Only the vanilla templates may carry nothing.
            const bool has_params = entry.contains("parameters") && entry["parameters"].is_object()
                                 && !entry["parameters"].empty();
            if (!has_params && tmpl != "vanilla_creature" && tmpl != "basic_land")
            { inert = inert_outlet = board = deck = false; }
            if (has_params)
            {
                for (auto it = entry["parameters"].begin(); it != entry["parameters"].end(); ++it)
                {
                    const std::string& k = it.key();
                    const bool ki = in(kInertParams, k), ko = in(kOutletManaParams, k);
                    const bool kb = ki || ko || in(kBoardParams, k);
                    if (!ki) { inert = false; }
                    if (!ki && !ko) { inert_outlet = false; }
                    if (!kb) { board = false; }
                    if (!kb && !in(kDeckParams, k)) { deck = false; }
                }
            }
            if (entry.contains("keywords") && entry["keywords"].is_array())
            {
                for (const json& kw : entry["keywords"])
                {
                    if (!kw.is_string() || !in(kFodderKeywords, kw.get<std::string>()))
                    { inert = inert_outlet = board = deck = false; break; }
                }
            }
            def.fodder_inert         = inert;
            def.fodder_inert_outlet  = inert_outlet;
            def.fodder_board_audited = board;
            def.fodder_deck_audited  = deck;
        }
        // Pre-intern the subtype names used to build TOKEN subtypes at runtime, so the worker
        // threads only ever do read-only id lookups (SubtypeSet::operator=) and never insert into
        // the shared SubtypeRegistry mid-search -- an insert there reallocates the registry's name
        // vector under every other worker's concurrent Name() read (real UB; see SubtypeRegistry.h).
        // (A card's own subtypes are already interned in BuildCardFromJson via SubtypeSet::push_back.)
        //
        // Read straight off the RAW JSON: every string under any key containing "subtype", at any
        // depth. Mechanical and complete, which naming the param fields one at a time was not -- the
        // previous hand-written list covered 4 of the ~15 token-subtype params and no nested spec.
        SubtypeRegistry& reg = SubtypeRegistry::Instance();
        std::function<void(const json&, bool)> intern_subtypes =
            [&](const json& node, bool under_subtype_key)
        {
            if (node.is_object())
            {
                for (auto it = node.begin(); it != node.end(); ++it)
                {
                    const std::string k = it.key();
                    const bool hit = k.find("subtype") != std::string::npos
                                  || k.find("Subtype") != std::string::npos;
                    intern_subtypes(it.value(), under_subtype_key || hit);
                }
            }
            else if (node.is_array())
            {
                for (const json& v : node) { intern_subtypes(v, under_subtype_key); }
            }
            else if (under_subtype_key && node.is_string())
            {
                const std::string s = node.get<std::string>();
                if (!s.empty()) { reg.Intern(s); }
            }
        };
        intern_subtypes(entry, /*under_subtype_key=*/false);
        m_def_hash[def.card.m_name] = CardDefHash(entry);
        // Synthesize the BACK face of a modal double-faced LAND (Pathway) as its own DB entry: a
        // single-colour land the player may choose to play instead of the front. Derived entirely
        // from the front's mdfc_back_* params, so no second JSON entry is hand-authored, and its
        // colour is read live off the played permanent's name like any other land (see PlayLandByName).
        if (!def.params.mdfc_back_name.empty())
        {
            const std::string bn = def.params.mdfc_back_name;
            CardDefinition back = def;                      // Land type/subtypes copied from the front
            back.mana_only_identity = 0;                    // Blood Sun's projection is the front's: none here
            back.land_ungated_ability.clear();
            back.card.m_name = bn;                          // InternedName assign
            back.card.m_def  = nullptr;                     // name-derived def cache must reset
            back.card.RehashName();
            back.params.produces = def.params.mdfc_back_produces;
            back.params.mdfc_back_name.clear();             // the back face has no further face
            back.params.mdfc_front_name = def.card.m_name.str();   // ...but it remembers its front
            back.params.mdfc_back_produces.clear();
            // Spell//land MDFC (Turntimber Symbiosis // Turntimber, Serpentine Wood): the front is
            // a NONLAND card, so the back cannot inherit its types/cost/params -- synthesize a clean
            // Land face instead: {T}: Add <back_produces>, entering tapped unless mdfc_back_pay_life
            // is paid (shock-land semantics via etb_pay_life_to_untap). A land front (Pathway) keeps
            // the legacy copy above, byte-identical.
            if (!def.card.IsLand())
            {
                Card land;
                land.m_name = bn;
                land.RehashName();
                land.AddType(CardType::Land);
                back.card = std::move(land);
                back.tmpl = CardTemplate::BasicLand;
                CardParams bp;
                bp.produces             = def.params.mdfc_back_produces;
                bp.etb_pay_life_to_untap = def.params.mdfc_back_pay_life;
                // Legion Stronghold: "This land enters tapped." -- always, no life alternative.
                if (def.params.mdfc_back_enters_tapped) { bp.enters_tapped = true; }
                // The clean face must still remember its front (CR 712.8a): off the battlefield the
                // card is Legion Leadership, not a land-only Legion Stronghold. Every battlefield ->
                // zone push reads this through RevealedCard (SpellEffects.h). It was dropped here
                // when bp replaced the copied params (Morph sweep g10: a Gruul Turf bounce returned
                // a land-only Stronghold to hand).
                bp.mdfc_front_name = def.card.m_name.str();
                back.params = std::move(bp);
            }
            m_def_hash[bn] = CardDefHash(entry) ^ std::hash<std::string>{}(bn);
            m_cards[bn] = std::move(back);
        }
        // BESTOW (Gnarled Scarhide, CR 702.103): the same card may be cast for its printed cost as
        // a CREATURE, or for its bestow cost as an AURA. Synthesize the aura face as a separate,
        // separately-named CardDefinition -- exactly the MDFC-back trick above, and for the same
        // reason: every downstream reader (AuraBonusFor, the lord scans, the ETB token cascade,
        // combat) resolves a permanent's params through LookupCached on its NAME, so an aura face
        // that is genuinely a different DB entry needs zero special-casing anywhere else. A
        // bestowed Scarhide is therefore not a creature, is not a Minotaur on the battlefield, does
        // not trigger Sethron and is not buffed by lords -- all of which is correct.
        //
        // The aura face keeps the card's aura_* grant and its bestow cost, drops the creature P/T
        // and types, and clears bestow_cost so it can never re-bestow.
        if (def.params.bestow_cost.has_value())
        {
            const std::string bname = def.card.m_name.str() + " (Bestowed)";
            CardDefinition aura;
            Card ac;
            ac.m_name = bname;
            ac.RehashName();
            ac.AddType(CardType::Enchantment);
            for (const std::string& st : def.card.m_subtypes) { ac.m_subtypes.push_back(st); }
            ac.m_subtypes.push_back("Aura");
            for (int ci = 0; ci < 5; ++ci)
            { if (def.card.HasColor(static_cast<Color>(ci))) { ac.AddColor(static_cast<Color>(ci)); } }
            ac.m_mana_cost = def.params.bestow_cost.value();
            aura.card  = std::move(ac);
            aura.tier  = def.tier;
            aura.tmpl  = CardTemplate::None;   // resolves through the generic permanent-enter path
            CardParams ap2;
            ap2.is_aura           = true;
            ap2.aura_power_bonus  = def.params.aura_power_bonus;
            ap2.aura_tough_bonus  = def.params.aura_tough_bonus;
            ap2.aura_grants_lifelink = def.params.aura_grants_lifelink;
            ap2.aura_damage_life_gain = def.params.aura_damage_life_gain;
            ap2.aura_grants_first_strike = def.params.aura_grants_first_strike;
            ap2.aura_grants_vigilance    = def.params.aura_grants_vigilance;
            ap2.aura_color_bonuses   = def.params.aura_color_bonuses;
            ap2.aura_enchant_requires = def.params.aura_enchant_requires;
            ap2.aura_set_base_power     = def.params.aura_set_base_power;
            ap2.aura_set_base_toughness = def.params.aura_set_base_toughness;
            ap2.aura_etb_tap_host       = def.params.aura_etb_tap_host;
            // CR 702.103e: an unattached bestowed Aura becomes a creature again rather than going
            // to the graveyard, so the orphaned-Aura SBA (SweepOrphanedAuras) must skip this face.
            ap2.aura_is_bestow_face     = true;
            aura.params = std::move(ap2);
            m_def_hash[bname] = CardDefHash(entry) ^ std::hash<std::string>{}(bname);
            m_cards[bname] = std::move(aura);
        }
        // KICKER (CR 702.33 -- Saproling Migration "Kicker {4}"): synthesize a "<name> (Kicked)"
        // face, the bestow trick directly above and the MDFC-back trick above that, and for the
        // identical reason -- every downstream reader resolves a spell's cost and params through a
        // name lookup, so a kicked mode that is genuinely its own DB entry needs ZERO kicker
        // awareness in SpellEffects, EffectHandler, the resolution paths or the token cascade. The
        // ONLY sites that learn a kicker exists are action enumeration (which emits the extra
        // variant) and the two one-line def swaps that mirror bestow's.
        //
        // IT DIFFERS FROM BESTOW AND THE MDFC BACK IN ONE WAY, AND IT IS THE RULES-CRITICAL ONE: a
        // kicker is an ADDITIONAL cost, ADDED INTO the total (CR 601.2b), where bestow and evoke are
        // ALTERNATIVE costs that REPLACE it. Hence PlusAdditionalCost rather than an assignment.
        // Assign and the kicked mode would come out CHEAPER than the unkicked one ({4} < {1}{G} is
        // false here, but {4} vs {5}{G} is the comparison that matters) -- the search would take it
        // unconditionally and the measurement would be nonsense in the flattering direction.
        //
        // THE FACE IS A FULL COPY with only the cost and the kicked clause overridden -- not the
        // selective field copy the aura face above uses -- because a kicked spell IS the same spell
        // with one clause changed. Anything not named here must behave identically by construction,
        // which a field list cannot promise once a param is added next month.
        if (def.params.kicker_cost.has_value())
        {
            // A hybrid/phyrexian/twobrid/snow/{X} kicker cannot be combined field-wise (those pips
            // are side tables indexed against the flat ints the parser baked them into). No printed
            // kicker is one. THROWN, not asserted: an assert is compiled out under NDEBUG, which is
            // every build that measures anything, and the failure mode it would let through is a
            // kicked cost that pays wrong -- silently, in the direction that flatters the card.
            if (!def.params.kicker_cost->IsFlat())
            {
                throw std::runtime_error(
                    "kicker_cost must be a flat generic/coloured cost (no hybrid, phyrexian, "
                    "twobrid, snow or {X} pip): " + def.card.m_name.str());
            }
            const std::string kname = def.card.m_name.str() + " (Kicked)";
            CardDefinition kicked = def;
            kicked.card.m_name = kname;
            kicked.card.m_def  = nullptr;   // name-derived def cache must reset (MDFC-back precedent)
            kicked.card.RehashName();
            kicked.card.m_mana_cost =
                def.card.m_mana_cost.PlusAdditionalCost(*def.params.kicker_cost);
            kicked.params.kicker_cost.reset();        // CR 601.2b: a kicked spell cannot re-kick
            // Silvergill Adept uses this summed-cost face for its {3} OR-reveal branch.
            // The dearer face pays the surcharge and therefore needs no reveal.
            if (!def.params.reveal_subtype_or_pay.empty())
            { kicked.params.reveal_subtype_or_pay.clear(); }
            // ...and remember which printed card this face came from, so the resolution tail can
            // file the PRINTED card in the graveyard rather than this face (see UnkickedSpellCard).
            kicked.params.kicked_base_name = def.card.m_name.str();
            // "...create four of those tokens INSTEAD" -- a replacement of the count, not an
            // addition to it. Left alone when the kicked mode makes no tokens, so an effect-only
            // kicker keeps whatever the unkicked mode made.
            if (def.params.kicked_creates_tokens > 0)
            { kicked.params.cast_creates_tokens = def.params.kicked_creates_tokens; }
            kicked.params.kicked_creates_tokens = 0;
            // Vines of Vastwood: "If this spell was kicked, that creature gets +4/+4" -- the kicked
            // face's trick payload. Unkicked Vines has no pump (its only goldfish effect is TARGETING).
            if (def.params.kicked_power_bonus != 0 || def.params.kicked_tough_bonus != 0)
            {
                kicked.params.power_bonus = def.params.kicked_power_bonus;
                kicked.params.tough_bonus = def.params.kicked_tough_bonus;
            }
            kicked.params.kicked_power_bonus = 0;
            kicked.params.kicked_tough_bonus = 0;
            // Bloodchief's Thirst: "If this spell was kicked, INSTEAD destroy target creature or planeswalker" --
            // the kicked face is the uncapped targeted destroy (same filters, no mana-value cap).
            if (def.params.kicked_destroy_target_uncapped)
            {
                kicked.params.destroy_target                 = true;
                kicked.params.destroy_target_creature_max_mv = 0;
                kicked.params.revolt_destroy_max_mv          = 0;
            }
            kicked.params.kicked_destroy_target_uncapped = false;
            // 0 is the documented "no behavioural identity, fall back to the NAME" value. The
            // kicked face must never fold with its own unkicked entry: they come from one cards.json
            // entry, so they would digest identically, yet they differ in cost and in token count.
            // Unreachable today (no fold site can see a name that is never a hand card) -- set
            // because inheriting an identity that asserts interchangeability would be false.
            kicked.behaviour_identity = 0;
            m_def_hash[kname] = CardDefHash(entry) ^ std::hash<std::string>{}(kname);
            m_cards[kname] = std::move(kicked);
        }
        // MULTIKICKER / SQUAD (CR 702.33c / 702.157 -- Joraga Warcaller, Galadhrim Brigade): the kicker face
        // trick above, ONCE PER KICK COUNT. "<name> (Kicked xK)" costs printed + K x the repeat cost (an
        // ADDITIONAL cost, CR 601.2b) and carries kick_times = K; everything else is a full copy, exactly as
        // for the single kicker. The faces bound the axis at kMaxMultikick kicks (the largest starting life of any
        // format); CollectActions caps the offered count lower, at the opponent's starting life (a lethal count:
        // Warcaller at 20 kicks costs 41 mana, at 30 61).
        {
            const std::optional<ManaCost>& rep = def.params.multikicker_cost.has_value()
                ? def.params.multikicker_cost : def.params.squad_cost;
            if (rep.has_value())
            {
                if ((def.params.multikicker_cost.has_value() && def.params.squad_cost.has_value())
                    || def.params.kicker_cost.has_value())
                {
                    throw std::runtime_error("a card carries at most one of kicker_cost / multikicker_cost / "
                                             "squad_cost: " + def.card.m_name.str());
                }
                if (!rep->IsFlat())
                {
                    throw std::runtime_error("multikicker_cost / squad_cost must be a flat generic/coloured "
                                             "cost: " + def.card.m_name.str());
                }
                ManaCost total = def.card.m_mana_cost;
                for (int k = 1; k <= kMaxMultikick; ++k)
                {
                    total = total.PlusAdditionalCost(*rep);
                    const std::string kname = MultikickFaceName(def.card.m_name.str(), k);
                    CardDefinition kicked = def;
                    kicked.card.m_name = kname;
                    kicked.card.m_def  = nullptr;
                    kicked.card.RehashName();
                    kicked.card.m_mana_cost = total;
                    kicked.params.multikicker_cost.reset();   // CR 601.2b: the face is already kicked
                    kicked.params.squad_cost.reset();
                    kicked.params.kick_times       = k;
                    if (def.params.multikick_extra_damage_targets)
                    { kicked.params.x_damage_max_targets = k + 1; }
                    kicked.params.kicked_base_name = def.card.m_name.str();
                    kicked.behaviour_identity      = 0;      // never folds with the printed entry
                    m_def_hash[kname] = CardDefHash(entry) ^ std::hash<std::string>{}(kname);
                    m_cards[kname] = std::move(kicked);
                }
            }
        }
        // MORPH / MEGAMORPH (CR 702.37): synthesize the FACE-DOWN FORM "<name> (Face-down)" -- the
        // kicker/bestow trick above, for the same reason: every downstream reader resolves a permanent
        // through its name, so a face-down permanent whose Card IS this entry reads as exactly what CR
        // 708.2 says it is -- a 2/2 creature with no name, text, subtypes, colour or mana cost (MV 0) --
        // with ZERO morph awareness in SpellEffects, combat, triggers, lords or exalted. Unlike the
        // kicked face this is NOT a copy of the real entry: it is built from nothing, so no param of the
        // real card (a trigger, an end-step sacrifice, haste) can leak onto the face. The ONE param it
        // carries is the internal back-pointer face_down_real_name (RevealedCard / turn face up).
        if (def.params.morph_cost.has_value() || def.params.megamorph_cost.has_value())
        {
            if (def.params.morph_cost.has_value() && def.params.megamorph_cost.has_value())
            {
                throw std::runtime_error("a card carries at most one of morph_cost / megamorph_cost: "
                                         + def.card.m_name.str());
            }
            const ManaCost& mc = def.params.morph_cost ? *def.params.morph_cost : *def.params.megamorph_cost;
            if (!mc.IsFlat())
            {
                throw std::runtime_error(
                    "morph_cost / megamorph_cost must be a flat generic/coloured cost (no hybrid, "
                    "phyrexian, twobrid, snow or {X} pip): " + def.card.m_name.str());
            }
            const std::string fname = def.card.m_name.str() + " (Face-down)";
            CardDefinition fd;
            Card c;
            c.m_name = fname;
            c.RehashName();
            c.AddType(CardType::Creature);
            c.m_power = 2;
            c.m_toughness = 2;
            fd.card = c;
            fd.tier = def.tier;
            fd.tmpl = CardTemplate::VanillaCreature;
            fd.params.face_down_real_name = def.card.m_name.str();
            // Never folds with any other entry (the kicker reason): a face-down Firecat and a face-down
            // Hystrodon are both vanilla 2/2s, but they turn face up into different cards.
            fd.behaviour_identity = 0;
            m_def_hash[fname] = CardDefHash(entry) ^ std::hash<std::string>{}(fname);
            m_cards[fname] = std::move(fd);
        }
        // Alternate-printing names (Rick, Steadfast Leader = Greymond, Avacyn's Stalwart): the entry
        // is keyed on the deck's PRINTED name; `scryfall_name` is the oracle name Scryfall knows, and
        // `scryfall_image` ("<set>/<collector number>") pins the printing whose art the viewer shows.
        // Display / import metadata only -- nothing the engine plays reads either.
        {
            const std::string nm = def.card.m_name.str();
            if (entry.contains("scryfall_name") && entry["scryfall_name"].is_string())
            { m_alias_to_name[entry["scryfall_name"].get<std::string>()] = nm; }
            if (entry.contains("scryfall_image") && entry["scryfall_image"].is_string())
            { m_image_refs[nm] = entry["scryfall_image"].get<std::string>(); }
        }
        m_cards[def.card.m_name] = std::move(def);
    }
    // The goldfish opponent's basic-land marker can be gained with Expropriate.
    // Its subtype is deliberately unknown, so give a controller the conservative
    // mana ability of Wastes: one colorless mana. Keep the marker's name and
    // numbering intact for opponent-target and regression fixtures.
    {
        const json marker = {
            {"name", "Opponent Basic Land"}, {"mana_cost", ""},
            {"types", json::array({"Land"})},
            {"supertypes", json::array({"Basic"})},
            {"subtypes", json::array()}, {"keywords", json::array()},
            {"oracle_text", "{T}: Add {C}."},
            {"template", "basic_land"},
            {"parameters", {{"produces", json::array({"C"})}}}
        };
        CardDefinition def;
        def.card = BuildCardFromJson(marker);
        def.tier = CardTier::Template;
        def.tmpl = CardTemplate::BasicLand;
        def.params = BuildParamsFromJson(marker["parameters"]);
        m_cards[def.card.m_name] = std::move(def);
    }
    // The flood hurdle's placeholder (core/FreeTurns.h, MTG_FREE_TURNS): a NONLAND card for the passive
    // opponent's opening hand that nobody can cast (no mana value a goldfish game can reach) and that no
    // effect reads by name. Dealt only under MTG_FREE_TURNS; registering it is inert for every other game.
    {
        const json ph = {
            {"name", "Opponent Placeholder Spell"}, {"mana_cost", "{20}"},
            {"types", json::array({"Sorcery"})},
            {"supertypes", json::array()},
            {"subtypes", json::array()}, {"keywords", json::array()},
            {"oracle_text", "(Free-turn flood hurdle placeholder: an uncastable nonland card.)"},
            {"template", "custom"},
            {"parameters", json::object()}
        };
        CardDefinition def;
        def.card = BuildCardFromJson(ph);
        def.tier = CardTier::Custom;
        def.tmpl = CardTemplate::None;
        def.params = BuildParamsFromJson(ph["parameters"]);
        m_cards[def.card.m_name] = std::move(def);
    }
    // SANCTUM OF FRUITFUL HARVEST's mana (PerformFirstMainShrines, SpellEffects.h): "Shrine Mana (N)" is X mana of any
    // ONE colour as a one-shot payment source -- the Lotus Vale shape (produces_one_color + produces_amount) on a
    // typeless rock, so the existing payers keep the one-colour constraint and the search never branches on the
    // colour. Never in a deck, hand or library. X cannot pass ten in a legal board of distinct legendary Shrines;
    // kMaxShrineManaUnits leaves room, and a larger X aborts rather than clamping.
    for (int n = 1; n <= kMaxShrineManaUnits; ++n)
    {
        const json sm = {
            {"name", ShrineManaName(n)}, {"mana_cost", ""},
            {"types", json::array()}, {"supertypes", json::array()},
            {"subtypes", json::array()}, {"keywords", json::array()},
            {"oracle_text", "(X mana of any one color, until the end of the main phase.)"},
            {"template", "custom"},
            {"parameters", {{"mana_rock", true}, {"produces", json::array({"W", "U", "B", "R", "G"})},
                            {"produces_amount", n}, {"produces_one_color", true}, {"phase_mana_source", true}}}
        };
        CardDefinition def;
        def.card = BuildCardFromJson(sm);
        def.tier = CardTier::Custom;
        def.tmpl = CardTemplate::None;
        def.params = BuildParamsFromJson(sm["parameters"]);
        m_cards[def.card.m_name] = std::move(def);
    }
    // BLOOD SUN's twins: a copy of the finished definition with the mana-only params (stable: m_land_twins' nodes
    // never move, and a twin has no twin of its own, so EffectiveLandDef is idempotent).
    for (auto& [name, stripped] : land_twin_params)
    {
        auto it = m_cards.find(name);
        if (it == m_cards.end()) { continue; }
        CardDefinition twin = it->second;
        twin.params                 = BuildParamsFromJson(stripped);
        twin.behaviour_identity     = it->second.mana_only_identity;
        twin.land_ability_loss_twin = nullptr;
        CardDefinition& slot = m_land_twins[name];
        slot = std::move(twin);
        it->second.land_ability_loss_twin = &slot;
    }
    RebuildInternedIndex();
}

std::string CardDatabase::CanonicalName(const std::string& name) const
{
    if (m_cards.find(name) != m_cards.end()) { return name; }
    auto it = m_alias_to_name.find(name);
    return it == m_alias_to_name.end() ? name : it->second;
}

// See the header: canonical-interned-pointer -> def index over m_cards. Interning here also
// guarantees every DB name is already in the registry before any worker thread runs, so the
// hot-path read (InternedName ctor on an existing name / the find below) never inserts.
void CardDatabase::RebuildInternedIndex()
{
    m_by_name_ptr.clear();
    m_by_name_ptr.reserve(m_cards.size());
    for (const auto& kv : m_cards)
    { m_by_name_ptr[InternedName::Intern(kv.first)] = &kv.second; }

    // SUBTYPE registry: intern the code-only subtype literals (Oko's Elk/Food, the Kavu token --
    // names that exist in effect code and NOT in cards.json), then freeze. Without this the first
    // worker thread to create one of those tokens interned it MID-SEARCH, reallocating the
    // registry's name vector under every other worker's concurrent read. See SubtypeRegistry.h.
    // Load runs single-threaded before the worker pool exists, so this is the right place, and it
    // is idempotent -- a second LoadFromJson re-interns the same names and re-freezes.
    for (const std::string& lit : SubtypeRegistry::RuntimeLiterals())
    { SubtypeRegistry::Instance().Intern(lit); }
    for (std::string_view type : kCreatureTypeCatalog)
    { SubtypeRegistry::Instance().Intern(std::string(type)); }
    SubtypeRegistry::Instance().Freeze();

    // RESOLVE EVERY PROTOTYPE'S m_def NOW, so no worker thread ever writes one (2026-08-30).
    // The DB's own `def.card` objects are process-wide shared and are read from worker threads two
    // different ways at once:
    //   * LookupCached(def.card) lazily FILLS m_def -- EvalCard hands the prototype straight to
    //     ComputeLordBonus; and
    //   * `perm.card = def.card` COPIES the whole prototype (TurnSolver's cast path,
    //     PerformTutorToBattlefield). Card is trivially copyable, so that copy is a memcpy that
    //     reads the m_def bytes too.
    // A lazy fill on one thread therefore races a struct copy on another. Making the fill atomic
    // (std::atomic_ref, see LookupCached) fixes fill-vs-fill but NOT fill-vs-copy, because the copy
    // is a plain memcpy of the struct and cannot be made atomic without giving up Card's triviality
    // -- which is exactly the property the memcpy exists to exploit. Pre-resolving here removes the
    // write instead of trying to synchronise it: load is single-threaded, and afterwards every
    // prototype's m_def is already final, so LookupCached returns on its first branch and stores
    // nothing. Mirrors LookupCached's own resolution exactly (NotInDb() for an absent name) so the
    // cached value is identical to what the lazy path would have produced.
    for (auto& kv : m_cards)
    {
        const CardDefinition* d = LookupInterned(kv.second.card.m_name);
        kv.second.card.m_def = d ? d : NotInDb();
    }
    // Sterling Grove's derived activated-tutor spec (CardDefinition::activated_tutor).
    for (auto& kv : m_cards)
    {
        CardDefinition& def = kv.second;
        def.activated_tutor.reset();
        if (!def.params.sac_tutor_top_cost.has_value()) { continue; }
        auto tp = std::make_shared<CardParams>();
        tp->tutor_to_top = true;
        tp->tutor_types  = def.params.sac_tutor_top_types;
        def.activated_tutor = std::move(tp);
    }
    // Eye of Ugin's derived to-hand search spec (CardDefinition::tap_tutor_hand_spec).
    for (auto& kv : m_cards)
    {
        CardDefinition& def = kv.second;
        def.tap_tutor_hand_spec.reset();
        if (!def.params.tap_tutor_put_cost.has_value() || !def.params.tap_tutor_put_to_hand) { continue; }
        auto tp = std::make_shared<CardParams>();
        tp->tutor_to_hand          = true;
        tp->tutor_types            = def.params.tutor_types;
        tp->tutor_color            = def.params.tutor_color;
        tp->tutor_required_subtype = def.params.tutor_required_subtype;
        def.tap_tutor_hand_spec = std::move(tp);
    }

    // Largest hand_size_anthem_max over every loaded definition; -1 when no card has one.
    // ComputeLordBonus's conditional-anthem scan can only ever fire for a controller whose hand
    // is at or below SOME card's threshold, so this is the exact bound that lets it skip the
    // whole battlefield walk. See MaxHandSizeAnthemMax().
    m_max_hand_anthem = -1;
    for (const auto& kv : m_cards)
    {
        if (kv.second.params.hand_size_anthem_max > m_max_hand_anthem)
        { m_max_hand_anthem = kv.second.params.hand_size_anthem_max; }
    }

    // SMALLEST life_above_start_anthem_life over every loaded definition; INT_MAX when no card
    // has one. The mirror of the bound above, for the life-keyed conditional anthem (Righteous
    // Valkyrie). See MinLifeAboveStartAnthem().
    m_min_life_above_start_anthem = std::numeric_limits<int>::max();
    for (const auto& kv : m_cards)
    {
        const int n = kv.second.params.life_above_start_anthem_life;
        if (n > 0 && n < m_min_life_above_start_anthem) { m_min_life_above_start_anthem = n; }
    }

    // Does any loaded card restrict its mana to a creature SUBTYPE (Giada)? Gates the mana-cache
    // subtype fold. See HasSubtypeRestrictedMana().
    m_has_subtype_restricted_mana = false;
    for (const auto& kv : m_cards)
    {
        if (!kv.second.params.mana_only_subtype.empty())
        { m_has_subtype_restricted_mana = true; break; }
    }

    // Same shape, same purpose: does the loaded pool contain a quest anthem / a token doubler / a
    // counter doubler at all? Each gates an O(battlefield) scan at a hot site, so a deck without
    // the card pays one bool test instead. See HasQuestAnthem / HasTokenDoubler / HasCounterDoubler.
    m_has_quest_anthem = false;
    m_has_token_doubler = false;
    m_has_counter_doubler = false;
    for (const auto& kv : m_cards)
    {
        const CardParams& cp = kv.second.params;
        if (cp.quest_anthem_threshold > 0) { m_has_quest_anthem = true; }
        if (cp.doubles_tokens)             { m_has_token_doubler = true; }
        if (cp.doubles_counters)           { m_has_counter_doubler = true; }
    }

    // PER-DEFINITION creature-enter-watcher flag. Unlike the whole-DB bools above this one is NOT a
    // gate -- cards.json holds every deck's cards at once, so a DB-wide "does any card watch
    // enters?" is ALWAYS TRUE and buys nothing (the trap the ETB-cascade note records). What earns
    // its keep is the PER-CARD answer: FireCreatureEnterWatchers walks the whole battlefield on
    // every creature that enters, and on a Saproling board that walk is ~220 permanents x 14M
    // enters, of which at most one or two are ever watchers. See CardDefinition::enter_watcher.
    for (auto& kv : m_cards)
    {
        kv.second.enter_watcher    = DefHasCreatureEnterWatcher(kv.second.params);
        kv.second.landfall_watcher = DefHasLandfallTrigger(kv.second.params);   // same contract
        kv.second.gy_landfall_watcher = kv.second.params.landfall_return_self_from_gy;   // Bloodghast
        // The fetchland hand hint's bytes (CardDefinition::fh_*; FetchReachColourMask, SpellEffects.h).
        CardDefinition& d = kv.second;
        d.fh_land_types = 0; d.fh_colours = 0; d.fh_tapped = false; d.fh_seek_types = 0; d.fh_seek_exotic = false;
        for (const std::string& t : d.params.fetch_land_types)
        {
            const int b = FetchHintBasicTypeBit(t);
            if (b < 0) { d.fh_seek_exotic = true; } else { d.fh_seek_types |= static_cast<uint8_t>(1u << b); }
        }
        if (d.card.IsLand() && d.params.fetch_land_types.empty())
        {
            for (const std::string& sub : d.card.m_subtypes)
            {
                const int b = FetchHintBasicTypeBit(sub);
                if (b >= 0) { d.fh_land_types |= static_cast<uint8_t>(1u << b); }
            }
            for (Color col : d.params.produces)
            { if (col != Color::Colorless) { d.fh_colours |= static_cast<uint8_t>(1u << static_cast<unsigned>(col)); } }
            d.fh_tapped = d.params.enters_tapped;
        }
    }
}

std::vector<std::string> CardDatabase::MdfcBackFaceNames() const
{
    std::vector<std::string> out;
    for (const auto& [name, def] : m_cards)
    {
        if (!def.params.mdfc_back_name.empty()) { out.push_back(def.params.mdfc_back_name); }
        // A transforming DFC's back face (Moonrage Brute, the night face of Brutal Cathar) is the
        // same image problem: Scryfall's default image for the name is the FRONT.
        if (!def.params.daybound_back_name.empty()) { out.push_back(def.params.daybound_back_name); }
        // ...and an ACTIVATED transform's back face (Lord of Lineage, Bloodline Keeper's; Vampires B).
        if (!def.params.transform_back_name.empty()) { out.push_back(def.params.transform_back_name); }
        // ...and Westvale Abbey's sacrifice transform (Ormendahl, Profane Prince; Clerics E).
        if (!def.params.tap_sac_transform_back_name.empty()) { out.push_back(def.params.tap_sac_transform_back_name); }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void CardDatabase::Register(const std::string& name, CardFactory factory)
{
    SubtypeRegistry::Instance().Thaw();   // the factory's card may carry an unseen subtype
    CardDefinition def = factory();
    def.tier = CardTier::Custom;
    def.tmpl = CardTemplate::None;
    m_cards[name] = std::move(def);
    RebuildInternedIndex();
}

const CardDefinition* CardDatabase::Lookup(const std::string& name) const
{
    auto it = m_cards.find(name);
    if (it == m_cards.end())
    {
        return nullptr;
    }
    // The database is a lifetime singleton (Instance()) whose entries are never
    // erased or relocated after load, so handing out a pointer into the map is
    // safe. Returning a pointer (vs. the old by-value std::optional<CardDefinition>)
    // avoids deep-copying the whole definition -- including its many vector<string>
    // members -- on every one of the 150+ hot-path call sites. (callgrind 2026-06-19:
    // that by-value copy was ~38% of a search-heavy game.)
    return &it->second;
}

bool CardDatabase::IsImplemented(const std::string& name) const
{
    return m_cards.count(name) > 0;
}

std::vector<std::string> CardDatabase::AllNames() const
{
    std::vector<std::string> names;
    names.reserve(m_cards.size());
    for (const auto& pair : m_cards)
    {
        names.push_back(pair.first);
    }
    return names;
}

// ---- JSON helpers ----

static CardType CardTypeFromString(const std::string& s)
{
    if (s == "Land")        { return CardType::Land; }
    if (s == "Creature")    { return CardType::Creature; }
    if (s == "Instant")     { return CardType::Instant; }
    if (s == "Sorcery")     { return CardType::Sorcery; }
    if (s == "Enchantment") { return CardType::Enchantment; }
    if (s == "Artifact")    { return CardType::Artifact; }
    if (s == "Planeswalker"){ return CardType::Planeswalker; }
    if (s == "Battle")      { return CardType::Battle; }
    if (s == "Kindred")     { return CardType::Kindred; }   // CR 308 (Eldrazi Conscription)
    throw std::runtime_error("Unknown card type: " + s);
}

static Keyword KeywordFromString(const std::string& s)
{
    if (s == "Haste")         { return Keyword::Haste; }
    if (s == "Flying")        { return Keyword::Flying; }
    if (s == "Trample")       { return Keyword::Trample; }
    if (s == "Deathtouch")    { return Keyword::Deathtouch; }
    if (s == "Lifelink")      { return Keyword::Lifelink; }
    if (s == "First Strike")  { return Keyword::FirstStrike; }
    if (s == "Double Strike") { return Keyword::DoubleStrike; }
    if (s == "Vigilance")     { return Keyword::Vigilance; }
    if (s == "Reach")         { return Keyword::Reach; }
    if (s == "Defender")      { return Keyword::Defender; }
    if (s == "Indestructible"){ return Keyword::Indestructible; }
    if (s == "Flash")         { return Keyword::Flash; }
    if (s == "Menace")        { return Keyword::Menace; }
    if (s == "Prowess")       { return Keyword::Prowess; }
    if (s == "Exalted")       { return Keyword::Exalted; }
    if (s == "Suspend")       { return Keyword::Suspend; }   // inert tag; mechanic is param-modelled
    if (s == "Splice")        { return Keyword::Splice;  }   // inert tag; mechanic is param-modelled
    if (s == "Storm")         { return Keyword::Storm;   }   // inert tag; mechanic is param-modelled
    if (s == "Hexproof")      { return Keyword::Hexproof; } // inert tag; provably inert vs passive opp
    if (s == "Enchant")       { return Keyword::Enchant; }   // inert tag; aura attach is param-modelled
    if (s == "Equip")         { return Keyword::Equip; }     // inert tag; equip is param-modelled
    if (s == "Umbra armor")   { return Keyword::UmbraArmor; } // inert tag; provably inert vs passive opp
    if (s == "Rampage")       { return Keyword::Rampage; }    // inert tag; provably inert vs passive opp
    if (s == "Cumulative upkeep") { return Keyword::CumulativeUpkeep; } // inert tag; param-modelled
    if (s == "Strive")        { return Keyword::Strive; }    // inert tag; mechanic is param-modelled
    if (s == "Treasure")      { return Keyword::Treasure; }  // inert tag; mechanic is param-modelled
    if (s == "Metalcraft")    { return Keyword::Metalcraft; } // inert tag; param-modelled (equip {0})
    if (s == "First strike")  { return Keyword::FirstStrike; } // Scryfall lowercase variant
    if (s == "Double strike") { return Keyword::DoubleStrike; }
    if (s == "Regenerate")    { return Keyword::Regenerate; } // inert tag; nothing destroys our creatures
    if (s == "Bestow")        { return Keyword::Bestow; }     // inert tag; mechanic is param-modelled
    if (s == "Cycling")       { return Keyword::Cycling; }    // inert tag; mechanic is param-modelled
    if (s == "Devoid")        { return Keyword::Devoid; }     // inert tag; no colour reader exists
    if (s == "Investigate")   { return Keyword::Investigate; } // inert tag; mechanic is param-modelled
    if (s == "Persist")       { return Keyword::Persist; }    // inert tag; mechanic is param-modelled
    if (s == "Undying")       { return Keyword::Undying; }    // inert tag; mechanic is param-modelled
    if (s == "Evoke")         { return Keyword::Evoke; }      // inert tag; mechanic is param-modelled
    if (s == "Convoke")       { return Keyword::Convoke; }    // inert tag; mechanic is param-modelled
    if (s == "Ward")          { return Keyword::Ward; }       // inert tag; provably inert vs passive opp
    if (s == "Fear")          { return Keyword::Fear; }       // inert tag; provably inert vs passive opp
    if (s == "Transmute")     { return Keyword::Transmute; }  // inert tag; mechanic is param-modelled
    if (s == "Eternalize")    { return Keyword::Eternalize; } // inert tag; mechanic is param-modelled
    if (s == "Jump")          { return Keyword::Jump; }       // inert tag; see Keyword::Jump
    if (s == "Aura Swap")     { return Keyword::AuraSwap; }   // inert tag; param-modelled (aura_swap_cost)
    if (s == "Landfall")      { return Keyword::Landfall; }   // inert ability-word tag; landfall_* params
    if (s == "Reconfigure")   { return Keyword::Reconfigure; } // tag; mechanic is param-modelled (reconfigure_cost)
    if (s == "Madness")       { return Keyword::Madness; }    // inert tag; param-modelled (madness_cost)
    if (s == "Landwalk")      { return Keyword::Landwalk; }   // inert evasion tag; nothing blocks
    if (s == "Swampwalk")     { return Keyword::Swampwalk; }  // inert evasion tag; nothing blocks
    if (s == "Islandwalk")    { return Keyword::Islandwalk; } // inert evasion tag; nothing blocks
    if (s == "Morbid")        { return Keyword::Morbid; }     // inert ability-word tag; morbid params
    if (s == "Companion")     { return Keyword::Companion; }
    if (s == "Champion")      { return Keyword::Champion; }   // inert tag; mechanic is param-modelled (champion_subtype)
    if (s == "Unearth")       { return Keyword::Unearth; }    // inert tag; mechanic is param-modelled  // inert tag; main-deck card, no companion zone
    if (s == "Multikicker")   { return Keyword::Multikicker; } // inert tag; param-modelled (multikicker_cost)
    if (s == "Squad")         { return Keyword::Squad; }       // inert tag; param-modelled (squad_cost)
    if (s == "Surge")         { return Keyword::Surge; }       // inert tag; param-modelled (surge_cost)
    if (s == "Shroud")        { return Keyword::Shroud; }      // ENFORCED by CreatureHasShroud (Wall of Denial)
    if (s == "Shadow")        { return Keyword::Shadow; }      // inert evasion tag; nothing blocks
    if (s == "Cipher")        { return Keyword::Cipher; }      // inert tag; param-modelled (cipher)
    // Protection from a colour (CR 702.16): ENFORCED for targeting (PermanentProtectedFromSource). Accepts the
    // printed capitalisation ("Protection from black") and Scryfall's title case.
    if (s == "Protection from white" || s == "Protection from White") { return Keyword::ProtectionFromWhite; }
    if (s == "Protection from blue"  || s == "Protection from Blue")  { return Keyword::ProtectionFromBlue; }
    if (s == "Protection from black" || s == "Protection from Black") { return Keyword::ProtectionFromBlack; }
    if (s == "Protection from red"   || s == "Protection from Red")   { return Keyword::ProtectionFromRed; }
    if (s == "Protection from green" || s == "Protection from Green") { return Keyword::ProtectionFromGreen; }
    throw std::runtime_error("Unknown keyword: " + s);
}

static Supertype SupertypeFromString(const std::string& s)
{
    if (s == "Legendary") { return Supertype::Legendary; }
    if (s == "Basic")     { return Supertype::Basic; }
    if (s == "Snow")      { return Supertype::Snow; }
    if (s == "World")     { return Supertype::World; }
    throw std::runtime_error("Unknown supertype: " + s);
}

static Color ColorFromString(const std::string& s)
{
    if (s == "W") { return Color::White; }
    if (s == "U") { return Color::Blue; }
    if (s == "B") { return Color::Black; }
    if (s == "R") { return Color::Red; }
    if (s == "G") { return Color::Green; }
    if (s == "C") { return Color::Colorless; }
    throw std::runtime_error("Unknown color: " + s);
}

static ManaCost ManaCostFromString(const std::string& cost_str)
{
    // Minimal parser: counts {W}, {U}, {B}, {R}, {G}, {C}, {X}, and generic {N}.
    // TODO: extend for hybrid and Phyrexian mana in Phase 1.2.
    ManaCost cost;
    std::string s = cost_str;
    std::string::size_type pos = 0;
    while ((pos = s.find('{')) != std::string::npos)
    {
        std::string::size_type end = s.find('}', pos);
        if (end == std::string::npos) { break; }
        std::string sym = s.substr(pos + 1, end - pos - 1);
        if (sym == "W")      { ++cost.white; }
        else if (sym == "U") { ++cost.blue; }
        else if (sym == "B") { ++cost.black; }
        else if (sym == "R") { ++cost.red; }
        else if (sym == "G") { ++cost.green; }
        else if (sym == "C") { ++cost.colorless; }
        else if (sym == "X") { cost.has_x = true; ++cost.x_pips; }
        // SNOW pip ({S}: one mana from a snow source, any type -- CR 106.4b). Baked into
        // `generic` (every flat reader byte-identical to the old collapse); the metadata makes
        // the payer settle it from an actual snow source (see ManaCost::snow_pips). Before this
        // parse existed {S} silently counted as NOTHING -- the trap that forced the Snow deck's
        // costs to be transcribed as generic totals.
        else if (sym == "S") { ++cost.generic; if (cost.snow_pips < 255) { ++cost.snow_pips; } }
        else if (sym.find('/') != std::string::npos)
        {
            // Two-colour hybrid pip ({B/G}, {G/U}, ...): REAL either-colour representation
            // (ManaCost::hybrid_pair; user-directed 2026-08-06 for Deathrite Shaman). Payment /
            // affordability sites expand the concrete assignments; bits==0 keeps the historical
            // first-listed-colour preference (Slippery Bogle stays byte-identical -- its deck has
            // no blue source, so either-colour == green-only there). A number/colour hybrid
            // ({2/W}) is still unsupported (no card uses one): falls back to the first recognised
            // colour side.
            std::string first  = sym.substr(0, sym.find('/'));
            std::string second = sym.substr(sym.find('/') + 1);
            // TWOBRID pip ({2/B}: any two mana OR one {B} -- CR 107.4e; Beseech the Queen). Bake
            // the {2} side into `generic` (so the MV is the printed one, CR 202.3f, and the
            // all-generic payment is always legal) and record the colour so CollectActions'
            // twobrid post-pass can emit the pay-with-colour variants (ManaCost::twobrid_count).
            // Before this branch a {2/B} fell to the hybrid fallback below and parsed as a bare
            // {B} (Beseech read as {B}{B}{B}, MV 3). No other card in cards.json has a {2/X} pip.
            if (first == "2")
            {
                const Color tc = ColorFromString(second);
                cost.generic += 2;
                if (cost.twobrid_count < 3)
                { cost.twobrid_color[cost.twobrid_count++] = static_cast<uint8_t>(tc); }
                s = s.substr(end + 1);
                continue;
            }
            // PHYREXIAN pip ({G/P}: pay {G} OR 2 life -- CR 107.4f; Birthing Pod, user-directed
            // 2026-09-05, replacing the green-only PROVISIONAL collapse). Bake the colour into
            // the flat pips (byte-identical MV + every flat reader) and record the metadata so
            // CollectActions' phyrexian post-pass can emit the pay-2-life cast/activation
            // variants (see ManaCost::phyrexian_count). MTG_NO_PHYREXIAN=1 drops the metadata --
            // the historical colour-only collapse, the A/B lever mirroring MTG_NO_HYBRID.
            static const bool s_no_phyrexian = EnvOn("MTG_NO_PHYREXIAN");
            if (second == "P" && !s_no_phyrexian)
            {
                const Color pc = ColorFromString(first);
                switch (pc)
                {
                    case Color::White:     ++cost.white;     break;
                    case Color::Blue:      ++cost.blue;      break;
                    case Color::Black:     ++cost.black;     break;
                    case Color::Red:       ++cost.red;       break;
                    case Color::Green:     ++cost.green;     break;
                    case Color::Colorless: ++cost.colorless; break;
                }
                if (cost.phyrexian_count < 2)
                { cost.phyrexian_color[cost.phyrexian_count++] = static_cast<uint8_t>(pc); }
                s = s.substr(end + 1);
                continue;
            }
            auto col_of = [](const std::string& t) -> int
            {
                if (t == "W") { return static_cast<int>(Color::White); }
                if (t == "U") { return static_cast<int>(Color::Blue); }
                if (t == "B") { return static_cast<int>(Color::Black); }
                if (t == "R") { return static_cast<int>(Color::Red); }
                if (t == "G") { return static_cast<int>(Color::Green); }
                return -1;
            };
            const int f = col_of(first), sc = col_of(second);
            // MTG_NO_HYBRID=1: drop the hybrid metadata and fall back to the historical
            // first-listed-colour collapse (A/B lever for measuring either-colour payment;
            // also the byte-identity bisect gate that isolated the digest-render issue).
            static const bool s_no_hybrid = EnvOn("MTG_NO_HYBRID");
            if (!s_no_hybrid && f >= 0 && sc >= 0 && cost.hybrid_count < 6)
            {
                // Bake the FIRST colour into the flat pips (byte-identical to the historical
                // collapse for every flat reader) and record the pair so payment sites can
                // move the pip to the second colour (ManaCost::ExpandHybrids).
                switch (static_cast<Color>(f))
                {
                    case Color::White: ++cost.white; break;
                    case Color::Blue:  ++cost.blue;  break;
                    case Color::Black: ++cost.black; break;
                    case Color::Red:   ++cost.red;   break;
                    case Color::Green: ++cost.green; break;
                    default: break;
                }
                cost.hybrid_pair[cost.hybrid_count++] =
                    static_cast<uint8_t>((f << 4) | sc);
            }
            else if      (first == "W") { ++cost.white; }
            else if (first == "U") { ++cost.blue; }
            else if (first == "B") { ++cost.black; }
            else if (first == "R") { ++cost.red; }
            else if (first == "G") { ++cost.green; }
            else if (first == "C") { ++cost.colorless; }
            else { if      (second == "W") { ++cost.white; } else if (second == "U") { ++cost.blue; }
                   else if (second == "B") { ++cost.black; } else if (second == "R") { ++cost.red; }
                   else if (second == "G") { ++cost.green; } else if (second == "C") { ++cost.colorless; } }
        }
        else
        {
            try { cost.generic += std::stoi(sym); }
            catch (...) {}
        }
        pos = end + 1;
        s = s.substr(pos);
        pos = 0;
    }
    return cost;
}
ManaCost ParseManaCostText(const std::string& cost_str) { return ManaCostFromString(cost_str); }

Card CardDatabase::BuildCardFromJson(const json& entry) const
{
    Card card;
    card.m_name = entry.value("name", std::string{});
    card.RehashName();

    std::string cost_str = entry.value("mana_cost", std::string{});
    card.m_mana_cost = ManaCostFromString(cost_str);

    // Card colors (CR 105.2). m_color_mask was dead scaffolding until FiveColour needed real
    // color identity (domain mana, Mana Cannons' per-color damage, Ancient Cornucopia's
    // lifegain, Jared Carthalion's color counts). Prefer an explicit "colors" array (the
    // Scryfall `colors` field -- required for color indicators, all-color tokens, and any
    // card whose color differs from its pips); otherwise derive from the mana cost's colored
    // pips, which matches Scryfall for every ordinary card. Colorless is the absence of bits
    // (CR 105.1: colorless is not a color).
    if (entry.contains("colors"))
    {
        for (const std::string& c : entry["colors"])
        {
            if      (c == "W") { card.AddColor(Color::White); }
            else if (c == "U") { card.AddColor(Color::Blue);  }
            else if (c == "B") { card.AddColor(Color::Black); }
            else if (c == "R") { card.AddColor(Color::Red);   }
            else if (c == "G") { card.AddColor(Color::Green); }
            else { throw std::runtime_error("Unknown color: " + c); }
        }
    }
    else
    {
        if (card.m_mana_cost.white > 0) { card.AddColor(Color::White); }
        if (card.m_mana_cost.blue  > 0) { card.AddColor(Color::Blue);  }
        if (card.m_mana_cost.black > 0) { card.AddColor(Color::Black); }
        if (card.m_mana_cost.red   > 0) { card.AddColor(Color::Red);   }
        if (card.m_mana_cost.green > 0) { card.AddColor(Color::Green); }
        // A hybrid pip makes the card BOTH its colours (CR 202.2b: {B/G} Deathrite is black-green).
        for (int i = 0; i < card.m_mana_cost.hybrid_count; ++i)
        {
            card.AddColor(static_cast<Color>(card.m_mana_cost.hybrid_pair[i] >> 4));
            card.AddColor(static_cast<Color>(card.m_mana_cost.hybrid_pair[i] & 0xF));
        }
        // A twobrid pip's coloured side colours the card (CR 105.2 / 202.2: Beseech is black).
        for (int i = 0; i < card.m_mana_cost.twobrid_count; ++i)
        {
            const Color tc = static_cast<Color>(card.m_mana_cost.twobrid_color[i]);
            if (tc != Color::Colorless) { card.AddColor(tc); }
        }
    }

    for (const std::string& t : entry.value("types", json::array()))
    {
        card.AddType(CardTypeFromString(t));
    }

    for (const std::string& k : entry.value("keywords", json::array()))
    {
        card.AddKeyword(KeywordFromString(k));
    }

    for (const std::string& s : entry.value("supertypes", json::array()))
    {
        card.AddSupertype(SupertypeFromString(s));
    }

    for (const std::string& s : entry.value("subtypes", json::array()))
    {
        card.m_subtypes.push_back(s);
    }

    if (!entry.value("power", json{}).is_null() && entry.contains("power"))
    {
        card.m_power = entry["power"].get<int>();
    }
    if (!entry.value("toughness", json{}).is_null() && entry.contains("toughness"))
    {
        card.m_toughness = entry["toughness"].get<int>();
    }

    return card;
}

static Targeting TargetingFromString(const std::string& s)
{
    if (s == "any")      { return Targeting::Any; }
    if (s == "player")   { return Targeting::Player; }
    if (s == "creature") { return Targeting::Creature; }
    if (s == "multi")    { return Targeting::Multi; }
    if (s == "nonland_permanent") { return Targeting::NonlandPermanent; }
    if (s == "permanent") { return Targeting::Permanent; }
    return Targeting::None;
}

CardParams CardDatabase::BuildParamsFromJson(const json& params) const
{
    CardParams p;
    p.coin_flip_double = params.value("coin_flip_double", false);
    p.coin_win_treasure = params.value("coin_win_treasure", 0);
    p.coin_win_luck = params.value("coin_win_luck", false);
    p.upkeep_win_luck = params.value("upkeep_win_luck", 0);
    p.extra_turn_requires_coin_win = params.value("extra_turn_requires_coin_win", false);
    p.frenetic_coin_ability = params.value("frenetic_coin_ability", false);
    p.fiery_gambit = params.value("fiery_gambit", false);
    if (params.contains("tavern_flip_cost"))
    { p.tavern_flip_cost = ManaCostFromString(params["tavern_flip_cost"].get<std::string>()); }
    p.attack_coin_flips_max = params.value("attack_coin_flips_max", 0);
    p.krark_cast_flip = params.value("krark_cast_flip", false);
    p.damage      = params.value("damage", 0);
    p.draw        = params.value("draw", 0);
    p.spell_mill_opponent = params.value("spell_mill_opponent", 0);
    p.spell_mill_target_player = params.value("spell_mill_target_player", false);
    p.spell_exile_opponent_until_mv = params.value("spell_exile_opponent_until_mv", 0);
    p.draw_if_any_graveyard_at_least = params.value("draw_if_any_graveyard_at_least", 0);
    p.draw_instead_if_threshold = params.value("draw_instead_if_threshold", 0);
    p.cycling_mill_opponent = params.value("cycling_mill_opponent", 0);
    p.surgical_extraction = params.value("surgical_extraction", false);
    p.archive_trap_free_if_opponent_searched = params.value("archive_trap_free_if_opponent_searched", false);
    p.modal_counter_or_destroy_by_controller_graveyard =
        params.value("modal_counter_or_destroy_by_controller_graveyard", false);
    p.destroy_target_creature_max_mv = params.value("destroy_target_creature_max_mv", 0);
    p.destroy_target                   = params.value("destroy_target", false);
    p.destroy_target_nonartifact       = params.value("destroy_target_nonartifact", false);
    p.destroy_target_nonblack          = params.value("destroy_target_nonblack", false);
    p.destroy_target_unenchanted       = params.value("destroy_target_unenchanted", false);
    p.destroy_target_also_planeswalker = params.value("destroy_target_also_planeswalker", false);
    p.kicked_destroy_target_uncapped   = params.value("kicked_destroy_target_uncapped", false);
    p.destroy_target_nonland_permanent = params.value("destroy_target_nonland_permanent", false);
    p.destroy_same_name_too            = params.value("destroy_same_name_too", false);
    p.destroy_target_artifact_creature_enchantment_land
        = params.value("destroy_target_artifact_creature_enchantment_land", false);
    p.modal_exile_all_card_type        = params.value("modal_exile_all_card_type", false);
    p.cast_target_player_sacrifices_creature = params.value("cast_target_player_sacrifices_creature", false);
    p.gain_life_sacrificed_toughness         = params.value("gain_life_sacrificed_toughness", false);
    p.rebound                                = params.value("rebound", false);
    p.revolt_destroy_max_mv = params.value("revolt_destroy_max_mv", 0);
    p.dredge      = params.value("dredge", 0);
    p.power_bonus = params.value("power_bonus", 0);
    p.tough_bonus = params.value("tough_bonus", 0);
    p.targeting      = TargetingFromString(params.value("targeting", std::string("none")));
    p.damage_each_opponent = params.value("damage_each_opponent", false);
    p.boros_charm_modal = params.value("boros_charm_modal", false);
    p.players_cant_gain_life_this_turn = params.value("players_cant_gain_life_this_turn", false);
    p.damage_cant_be_prevented_this_turn = params.value("damage_cant_be_prevented_this_turn", false);
    p.attack_defending_player_reveal_land_to_hand =
        params.value("attack_defending_player_reveal_land_to_hand", false);
    p.sacrifice_land = params.value("sacrifice_land", false);
    p.reveal_subtype_or_pay = params.value("reveal_subtype_or_pay", std::string{});
    p.bounce_opponent_nonland_permanent = params.value("bounce_opponent_nonland_permanent", false);
    p.bounce_target_spell = params.value("bounce_target_spell", false);
    p.cost_less_per_opponent_noncombat_damage = params.value("cost_less_per_opponent_noncombat_damage", false);
    p.incinerator_damage_trigger = params.value("incinerator_damage_trigger", false);
    p.damage_per_nonbasic_land = params.value("damage_per_nonbasic_land", 0);
    p.etb_damage_each_player_per_nonbasic_land = params.value("etb_damage_each_player_per_nonbasic_land", 0);
    p.controller_life_cant_change = params.value("controller_life_cant_change", false);
    p.static_players_cant_gain_life   = params.value("static_players_cant_gain_life", false);
    p.static_damage_cant_be_prevented = params.value("static_damage_cant_be_prevented", false);
    p.chain_lightning_copy = params.value("chain_lightning_copy", false);
    p.sacrifice_mountains_alternative = params.value("sacrifice_mountains_alternative", false);
    if (params.contains("spectacle_cost"))
    {
        p.spectacle_cost = ManaCostFromString(params["spectacle_cost"].get<std::string>());
    }
    if (params.contains("surge_cost"))
    {
        p.surge_cost = ManaCostFromString(params["surge_cost"].get<std::string>());
    }
    // Splice-onto-Arcane per-copy cost. Unset -> EffectiveCost falls back to the card's own printed
    // mana cost (byte-identical for Desperate Ritual, whose splice cost equals its cast cost).
    if (params.contains("splice_cost"))
    {
        p.splice_cost = ManaCostFromString(params["splice_cost"].get<std::string>());
    }

    for (const std::string& c : params.value("produces", json::array()))
    {
        p.produces.push_back(ColorFromString(c));
    }
    if (params.contains("self_bounce_cost"))
        p.self_bounce_cost = ManaCostFromString(params["self_bounce_cost"].get<std::string>());
    p.mdfc_back_name = params.value("mdfc_back_name", std::string{});
    for (const std::string& c : params.value("mdfc_back_produces", json::array()))
    {
        p.mdfc_back_produces.push_back(ColorFromString(c));
    }
    for (const std::string& s : params.value("subtypes_affected", json::array()))
    {
        p.subtypes_affected.push_back(s);
    }

    p.on_cast_trigger_max_mv = params.value("on_cast_trigger_max_mv", 0);
    p.noncreature_cast_opponent_may_draw = params.value("noncreature_cast_opponent_may_draw", false);
    p.on_cast_trigger_damage = params.value("on_cast_trigger_damage", 0);
    // Spellshock: the Eidolon trigger with no mana-value cap. Widened HERE, once, so every reader of
    // the Eidolon pair (FireOnCastTriggers, the subset self-damage bill) sees it without a second
    // branch. Absent for every other card -> byte-identical.
    p.on_cast_trigger_any_mv = params.value("on_cast_trigger_any_mv", false);
    if (p.on_cast_trigger_any_mv) { p.on_cast_trigger_max_mv = CardParams::kOnCastAnyMv; }
    p.multicolor_cast_damage_per_color = params.value("multicolor_cast_damage_per_color", false);
    p.colored_cast_lifegain = params.value("colored_cast_lifegain", false);
    p.attack_draw_cards = params.value("attack_draw_cards", 0);
    p.attack_untap_snow_permanents = params.value("attack_untap_snow_permanents", false);
    p.attack_trigger_lifegain = params.value("attack_trigger_lifegain", 0);
    p.attack_lifegain_per_attacking_subtype = params.value("attack_lifegain_per_attacking_subtype", std::string());
    p.attack_team_pump_per_life_gained =
        params.value("attack_team_pump_per_life_gained", false);
    p.attack_trigger_damage_any = params.value("attack_trigger_damage_any", 0);
    p.attack_trigger_modal = params.value("attack_trigger_modal", false);
    p.attack_trigger_damage_each_opponent =
        params.value("attack_trigger_damage_each_opponent", 0);
    p.attack_trigger_impulse_exile    = params.value("attack_trigger_impulse_exile", 0);
    p.attack_trigger_impulse_playable = params.value("attack_trigger_impulse_playable", 0);
    p.attack_trigger_impulse_expiry_next_turn =
        params.value("attack_trigger_impulse_expiry_next_turn", false);
    // Elder Gargaroth (Beasts C) -- see CardParams::attack_choose_one.
    p.attack_choose_one             = params.value("attack_choose_one", false);
    p.attack_choose_token_power     = params.value("attack_choose_token_power", 0);
    p.attack_choose_token_toughness = params.value("attack_choose_token_toughness", 0);
    if (params.contains("attack_choose_token_subtypes"))
        p.attack_choose_token_subtypes = params["attack_choose_token_subtypes"].get<std::vector<std::string>>();
    p.attack_choose_token_color     = params.value("attack_choose_token_color", std::string());
    p.attack_choose_lifegain        = params.value("attack_choose_lifegain", 0);
    p.attack_choose_draw            = params.value("attack_choose_draw", 0);
    p.attack_sac_fling = params.value("attack_sac_fling", false);
    p.attack_sac_fling_double_subtype =
        params.value("attack_sac_fling_double_subtype", std::string());
    p.graveyard_replace_shuffle_library = params.value("graveyard_replace_shuffle_library", false);
    p.protection_from_everything        = params.value("protection_from_everything", false);
    p.combat_damage_free_cast = params.value("combat_damage_free_cast", false);
    // Vraska the Unseen's Assassin token definition (Planeswalkers batch B2) -- see CardParams.
    p.combat_damage_player_loses_game = params.value("combat_damage_player_loses_game", false);
    // Drana, Liberator of Malakir (Vampires 2026-10-18) -- see CardParams.
    p.combat_damage_counters_each_attacker = params.value("combat_damage_counters_each_attacker", 0);
    p.landfall_damage        = params.value("landfall_damage", 0);
    // Landfall TRIGGERS (CardParams' LANDFALL TRIGGERS block; dispatched by OnLandEntered).
    p.landfall_creates_tokens  = params.value("landfall_creates_tokens", 0);
    p.landfall_token_power     = params.value("landfall_token_power", 0);
    p.landfall_token_toughness = params.value("landfall_token_toughness", 0);
    for (const std::string& s : params.value("landfall_token_subtypes", json::array()))
        p.landfall_token_subtypes.push_back(s);
    p.landfall_token_color     = params.value("landfall_token_color", std::string());
    for (const std::string& s : params.value("landfall_token_keywords", json::array()))
        p.landfall_token_keywords.push_back(s);
    p.landfall_copy_self_at_lands = params.value("landfall_copy_self_at_lands", 0);   // Scute Swarm
    p.landfall_counters_each         = params.value("landfall_counters_each", 0);
    p.landfall_counters_each_subtype = params.value("landfall_counters_each_subtype", std::string());
    p.landfall_target_counters       = params.value("landfall_target_counters", 0);
    p.landfall_target_subtype        = params.value("landfall_target_subtype", std::string());
    p.landfall_target_any_creature   = params.value("landfall_target_any_creature", false);     // Scythecat Cub
    p.landfall_target_second_doubles = params.value("landfall_target_second_doubles", false);   // Scythecat Cub
    p.landfall_lifegain              = params.value("landfall_lifegain", 0);
    p.landfall_mill_opponent = params.value("landfall_mill_opponent", 0);
    p.landfall_mill_target_player = params.value("landfall_mill_target_player", false);
    p.landfall_quest_counters        = params.value("landfall_quest_counters", 0);
    p.landfall_double_self_counters  = params.value("landfall_double_self_counters", false);   // Mossborn Hydra
    p.landfall_self_pump_power       = params.value("landfall_self_pump_power", 0);
    p.landfall_self_pump_toughness   = params.value("landfall_self_pump_toughness", 0);
    p.landfall_additional_combat     = params.value("landfall_additional_combat", false);      // Moraug
    p.etb_tokens_per_land            = params.value("etb_tokens_per_land", 0);
    p.etb_tokens_per_land_basic_only = params.value("etb_tokens_per_land_basic_only", false);
    // Courser of Kruphix's two static clauses (CardParams' LIBRARY TOP block).
    p.library_top_revealed           = params.value("library_top_revealed", false);
    p.library_top_look               = params.value("library_top_look", false);
    p.free_hand_or_top_cast_once_own_turn = params.value("free_hand_or_top_cast_once_own_turn", false);
    p.upkeep_triad_exile_free_play = params.value("upkeep_triad_exile_free_play", false);
    p.play_lands_from_library_top    = params.value("play_lands_from_library_top", false);
    p.cast_merfolk_from_library_top  = params.value("cast_merfolk_from_library_top", false);
    p.cast_spells_from_library_top   = params.value("cast_spells_from_library_top", false);
    p.stages_cards           = params.value("stages_cards", false);
    p.death_trigger_damage   = params.value("death_trigger_damage", 0);
    p.scales_per_matching    = params.value("scales_per_matching", false);
    p.attack_trigger_life_loss  = params.value("attack_trigger_life_loss", 0);
    p.grants_haste           = params.value("grants_haste", false);
    p.grants_double_strike   = params.value("grants_double_strike", false);
    p.grants_lifelink        = params.value("grants_lifelink", false);
    p.grants_vigilance       = params.value("grants_vigilance", false);   // Kaheera (Beasts 2026-11-21)
    p.grants_first_strike    = params.value("grants_first_strike", false);   // Vampires 2026-10-18
    p.grants_deathtouch     = params.value("grants_deathtouch", false);
    p.affinity_for_subtype   = params.value("affinity_for_subtype", false);
    p.cost_less_per_creature_on_battlefield = params.value("cost_less_per_creature_on_battlefield", false);
    p.cost_less_per_life_below_start = params.value("cost_less_per_life_below_start", false);
    p.cost_less_per_basic_land_type = params.value("cost_less_per_basic_land_type", 0);
    p.cost_less_controlled_dragon_mv = params.value("cost_less_controlled_dragon_mv", false);
    p.upkeep_adds_charge     = params.value("upkeep_adds_charge", false);
    p.can_animate            = params.value("can_animate", false);
    p.animate_power          = params.value("animate_power", 0);
    p.animate_toughness      = params.value("animate_toughness", 0);
    if (params.contains("animate_cost"))
    {
        p.animate_cost = ManaCostFromString(params["animate_cost"].get<std::string>());
    }
    p.has_replicate                  = params.value("has_replicate", false);
    p.grants_replicate_to_subtypes   = params.value("grants_replicate_to_subtypes", false);
    p.creature_mana_only             = params.value("creature_mana_only", false);
    p.mana_only_subtype              = params.value("mana_only_subtype", std::string());
    p.mana_only_spell_min_mv         = params.value("mana_only_spell_min_mv", 0);
    p.mana_only_spell_or_x           = params.value("mana_only_spell_or_x", false);
    p.colored_creature_only          = params.value("colored_creature_only", false);
    p.colored_creature_ability_ok    = params.value("colored_creature_ability_ok", false);
    p.colored_creature_chosen_type   = params.value("colored_creature_chosen_type", false);
    if (params.contains("gy_return_cost"))
        p.gy_return_cost = ManaCostFromString(params["gy_return_cost"].get<std::string>());
    if (params.contains("gy_self_return_hand_cost"))
        p.gy_self_return_hand_cost = ManaCostFromString(params["gy_self_return_hand_cost"].get<std::string>());
    p.gy_return_requires_subtype  = params.value("gy_return_requires_subtype", std::string());
    p.gy_return_requires_creature = params.value("gy_return_requires_creature", false);
    p.gy_return_sacrifices_source = params.value("gy_return_sacrifices_source", true);
    p.gy_return_at_random         = params.value("gy_return_at_random", false);   // Haunted Fengraf
    p.upkeep_creates_tokens          = params.value("upkeep_creates_tokens", 0);
    p.upkeep_token_power             = params.value("upkeep_token_power", 0);
    p.upkeep_token_toughness         = params.value("upkeep_token_toughness", 0);
    for (const std::string& s : params.value("upkeep_token_subtypes", json::array()))
        p.upkeep_token_subtypes.push_back(s);
    p.upkeep_token_color             = params.value("upkeep_token_color", std::string());
    p.upkeep_tokens_per_plus_one_counter =
        params.value("upkeep_tokens_per_plus_one_counter", false);
    // Spore counters (the Thallid family) -- see the CardParams block for the shared contract.
    p.spore_upkeep_self       = params.value("spore_upkeep_self", 0);
    p.spore_upkeep_each_fungus = params.value("spore_upkeep_each_fungus", false);
    p.spore_saproling_cost    = params.value("spore_saproling_cost", 0);
    p.spore_creates_tokens    = params.value("spore_creates_tokens", 0);
    p.spore_token_power       = params.value("spore_token_power", 0);
    p.spore_token_toughness   = params.value("spore_token_toughness", 0);
    for (const std::string& s : params.value("spore_token_subtypes", json::array()))
        p.spore_token_subtypes.push_back(s);
    p.spore_token_color       = params.value("spore_token_color", std::string());
    // Quest counters (Beastmaster Ascension).
    p.quest_counter_per_attacker = params.value("quest_counter_per_attacker", 0);
    p.quest_anthem_threshold     = params.value("quest_anthem_threshold", 0);
    p.quest_anthem_power         = params.value("quest_anthem_power", 0);
    p.quest_anthem_tough         = params.value("quest_anthem_tough", 0);
    // Doubling Season's two independent replacement halves, and Mycoloth's devour.
    p.doubles_tokens   = params.value("doubles_tokens", false);
    p.doubles_counters = params.value("doubles_counters", false);
    for (const std::string& t : params.value("enter_trigger_doubler_types", json::array()))
    {
        if (t == "Artifact")      { p.enter_trigger_doubler_mask |= 1; }
        else if (t == "Creature") { p.enter_trigger_doubler_mask |= 2; }
        else { throw std::runtime_error("enter_trigger_doubler_types: unknown type '" + t + "'"); }
    }
    p.devour           = params.value("devour", 0);
    // "This creature enters with N +1/+1 counters on it" (Mossborn Hydra) -- see CardParams.
    p.enters_with_plus_counters = params.value("enters_with_plus_counters", 0);
    p.as_enters_harvest_counters = params.value("as_enters_harvest_counters", 0);
    if (p.as_enters_harvest_counters < 0)
    { throw std::runtime_error("as_enters_harvest_counters must be >= 0"); }
    p.enters_with_plus_counters_per_other_subtype =
        params.value("enters_with_plus_counters_per_other_subtype", std::string{});
    // Walking Ballista -- see CardParams.
    p.enters_with_x_plus_counters = params.value("enters_with_x_plus_counters", false);
    if (params.contains("self_counter_cost"))
        p.self_counter_cost = ManaCostFromString(params["self_counter_cost"].get<std::string>());
    p.remove_counter_ping_damage = params.value("remove_counter_ping_damage", 0);
    // X Hydras (Hydras I2) -- see CardParams.
    p.enters_with_x_dice_sides       = params.value("enters_with_x_dice_sides", 0);
    p.upkeep_double_self_counters    = params.value("upkeep_double_self_counters", false);
    p.attack_double_team_counters    = params.value("attack_double_team_counters", false);   // Kalonian Hydra
    p.etb_modal_double_self_counters = params.value("etb_modal_double_self_counters", false);
    p.etb_modal_fight_opp_creature   = params.value("etb_modal_fight_opp_creature", false);
    if (params.contains("remove_counter_destroy_art_ench_cost"))
        p.remove_counter_destroy_art_ench_cost =
            ManaCostFromString(params["remove_counter_destroy_art_ench_cost"].get<std::string>());
    // Migloz, Maze Crusher (Beasts E) -- see CardParams.
    p.remove_counter_destroy_art_ench_oil = params.value("remove_counter_destroy_art_ench_oil", 0);
    p.remove_counter_destroy_art_ench_minus = params.value("remove_counter_destroy_art_ench_minus", false);
    p.enters_with_minus_counters = params.value("enters_with_minus_counters", 0);
    p.enters_with_oil_counters            = params.value("enters_with_oil_counters", 0);
    if (params.contains("vigilance_menace_cost"))
        p.vigilance_menace_cost = ManaCostFromString(params["vigilance_menace_cost"].get<std::string>());
    p.vigilance_menace_remove_oil         = params.value("vigilance_menace_remove_oil", 0);
    // "Each creature you control gets +1/+0 for each time it has attacked this turn" (Moraug) -- see CardParams.
    p.attack_count_team_power = params.value("attack_count_team_power", false);
    if (params.contains("tap_token_cost"))
        p.tap_token_cost = ManaCostFromString(params["tap_token_cost"].get<std::string>());
    p.tap_token_power     = params.value("tap_token_power", 0);
    p.tap_token_toughness = params.value("tap_token_toughness", 0);
    for (const std::string& s : params.value("tap_token_subtypes", json::array()))
        p.tap_token_subtypes.push_back(s);
    for (const std::string& s : params.value("tap_token_requires_subtypes", json::array()))
        p.tap_token_requires_subtypes.push_back(s);
    p.tap_token_exerts             = params.value("tap_token_exerts", false);
    // Speaker of the Heavens: the token's colour / keywords and the RELATIVE life gate.
    p.tap_token_color              = params.value("tap_token_color", std::string{});
    for (const std::string& s : params.value("tap_token_keywords", json::array()))
        p.tap_token_keywords.push_back(s);
    p.tap_token_min_life_above_start = params.value("tap_token_min_life_above_start", 0);
    p.tap_token_life_cost            = params.value("tap_token_life_cost", 0);   // Westvale Abbey

    // Slimefoot: mana-only, no-{T}, repeatable token maker (PermAbilityMode::PayToken).
    if (params.contains("pay_token_cost"))
        p.pay_token_cost = ManaCostFromString(params["pay_token_cost"].get<std::string>());
    p.pay_token_count     = params.value("pay_token_count", 1);
    p.pay_token_power     = params.value("pay_token_power", 0);
    p.pay_token_toughness = params.value("pay_token_toughness", 0);
    p.pay_token_color     = params.value("pay_token_color", std::string{});
    for (const std::string& s : params.value("pay_token_subtypes", json::array()))
        p.pay_token_subtypes.push_back(s);

    p.enters_tapped       = params.value("enters_tapped",       false);
    p.fastland_max_other_lands = params.value("fastland_max_other_lands", -1);
    p.no_max_hand_size    = params.value("no_max_hand_size",    false);
    p.xenagos_combat_pump = params.value("xenagos_combat_pump", false);
    p.iroas_combat_guard = params.value("iroas_combat_guard", false);
    p.karametra_cast_land_search = params.value("karametra_cast_land_search", false);
    p.athreos_passage = params.value("athreos_passage", false);
    p.athreos_shroud = params.value("athreos_shroud", false);
    {
        const std::string eb = params.value("endstep_blink_target", std::string());
        if (eb.empty())                            { p.endstep_blink_target = 0; }
        else if (eb == "creature")                 { p.endstep_blink_target = 1; }
        else if (eb == "artifact_or_creature")     { p.endstep_blink_target = 2; }
        else { throw std::runtime_error("endstep_blink_target: unknown filter '" + eb + "'"); }
    }
    p.endstep_blink_other = params.value("endstep_blink_other", false);
    p.creature_exiled_self_counters = params.value("creature_exiled_self_counters", 0);
    if (p.creature_exiled_self_counters < 0)
    { throw std::runtime_error("creature_exiled_self_counters must be >= 0"); }
    p.discard_land_damage = params.value("discard_land_damage", 0);
    p.cascade_max_mv      = params.value("cascade_max_mv",      0);
    p.cascade_count       = params.value("cascade_count",       1);
    p.grants_ripple       = params.value("grants_ripple",       0);   // Thrumming Stone (ripple 4)
    p.ripple              = params.value("ripple",              0);   // innate ripple N
    p.etb_exile_until_nonland    = params.value("etb_exile_until_nonland",    false);
    p.etb_exile_free_cast_max_mv = params.value("etb_exile_free_cast_max_mv", 0);
    p.shuffle_reveal_freecast    = params.value("shuffle_reveal_freecast",    false);
    p.demonstrate                = params.value("demonstrate",                false);
    p.enter_as_copy_of_entrant   = params.value("enter_as_copy_of_entrant",   false);
    p.enter_as_copy_of_creature  = params.value("enter_as_copy_of_creature",  false);
    p.damage_opp_creatures_mv_cast = params.value("damage_opp_creatures_mv_cast", false);
    p.damage_all_creatures       = params.value("damage_all_creatures", 0);
    // Whelming Wave (Sea Creatures I2): the mass bounce; a non-empty except list implies the bool.
    p.bounce_all_creatures       = params.value("bounce_all_creatures", false);
    for (const std::string& s : params.value("bounce_all_creatures_except_subtypes", json::array()))
        p.bounce_all_creatures_except_subtypes.push_back(s);
    if (!p.bounce_all_creatures_except_subtypes.empty()) { p.bounce_all_creatures = true; }
    {
        // Damage reflection (core/DamageReflection.h). An unknown string is a cards.json typo, and
        // silently reading it as None would make the card's trigger inert -- so it is fatal.
        using RT = CardParams::ReflectTo;
        auto read_rt = [&](const char* key) -> RT {
            const std::string rf = params.value(key, std::string());
            if      (rf.empty())               { return RT::None; }
            else if (rf == "target_opponent")  { return RT::TargetOpponent; }
            else if (rf == "any_target")       { return RT::AnyTarget; }
            else if (rf == "any_other_target") { return RT::AnyOtherTarget; }
            else if (rf == "target_player")    { return RT::TargetPlayer; }
            else if (rf == "chosen_player")    { return RT::ChosenPlayer; }
            throw std::runtime_error(std::string("cards.json ") + key + " \"" + rf + "\" is not a known recipient");
        };
        p.reflect_dealt_damage      = read_rt("reflect_dealt_damage");
        p.grants_reflect_to_subtype = read_rt("grants_reflect_to_subtype");   // Spiteful Sliver
        // A granted "chosen player" has no as-enters choice to read on the granted creature.
        if (p.grants_reflect_to_subtype == RT::ChosenPlayer)
        { throw std::runtime_error("cards.json grants_reflect_to_subtype \"chosen_player\" is not supported"); }
    }
    p.reflect_player_cant_gain_life        = params.value("reflect_player_cant_gain_life", false);
    p.etb_choose_player = params.value("etb_choose_player", false);   // Stuffy Doll
    p.aura_host_damage_back = params.value("aura_host_damage_back", false);   // Guilty Conscience
    p.self_ping_damage  = params.value("self_ping_damage", 0);         // Stuffy Doll's {T}
    if (p.self_ping_damage > 0) { p.self_ping_cost = ManaCostFromString(std::string{}); }   // {T} is the whole cost
    if (params.contains("redirect_shield_cost"))   // Nomads / Shaman en-Kor's {0} shield (dmgrx shields)
    {
        const std::string c = params["redirect_shield_cost"].get<std::string>();
        if (c != "{0}")
        { throw std::runtime_error("cards.json redirect_shield_cost \"" + c + "\": only {0} is supported (the sweeper rider has no bill)"); }
        p.redirect_shield = true;
    }
    if (params.contains("redirect_pull_cost"))   // Shaman en-Kor's {1}{W} source pull (dmgrx pulls, step 9)
        p.redirect_pull_cost = ManaCostFromString(params["redirect_pull_cost"].get<std::string>());
    p.damage_all_creatures_count_creatures = params.value("damage_all_creatures_count_creatures", false);
    p.self_bounce_on_etb_subtype = params.value("self_bounce_on_etb_subtype", std::string());
    p.retrace             = params.value("retrace",             false);

    p.etb_pay_life_to_untap = params.value("etb_pay_life_to_untap", 0);
    for (const std::string& s : params.value("etb_untap_reveal_subtypes", json::array()))
        p.etb_untap_reveal_subtypes.push_back(s);
    p.etb_scry         = params.value("etb_scry", 0);
    p.etb_surveil      = params.value("etb_surveil", 0);
    p.scry_reveal_land_to_battlefield = params.value("scry_reveal_land_to_battlefield", false);
    p.tap_self_damage  = params.value("tap_self_damage", 0);
    p.tap_is_life_payment = params.value("tap_is_life_payment", false);
    p.tap_self_damage_any_mode = params.value("tap_self_damage_any_mode", false);
    if (params.contains("cycling_cost"))
        p.cycling_cost = ManaCostFromString(params["cycling_cost"].get<std::string>());
    p.cycling_search_subtype = params.value("cycling_search_subtype", std::string{});
    if (!p.cycling_search_subtype.empty() && !p.cycling_cost.has_value())
        throw std::runtime_error("cycling_search_subtype requires cycling_cost");
    // Street Wraith's "Cycling--Pay 2 life": the life part of the cycling cost. The mana part stays in
    // cycling_cost (`""` for a life-only cycle), which every cycle site keys on -- a life cost with no
    // cycling_cost would be read by nothing, so it is a data error, not a silent no-op.
    p.cycling_life_cost = params.value("cycling_life_cost", 0);
    if (p.cycling_life_cost > 0 && !p.cycling_cost.has_value())
        throw std::runtime_error("cycling_life_cost requires cycling_cost (use \"\" for a life-only cycle)");
    if (params.contains("sacrifice_draw_cost"))
        p.sacrifice_draw_cost = ManaCostFromString(params["sacrifice_draw_cost"].get<std::string>());
    p.enters_tapped_with_depletion = params.value("enters_tapped_with_depletion", 0);
    p.enters_with_mana_counters = params.value("enters_with_mana_counters", 0);
    p.mana_counters_are_mining = params.value("mana_counters_are_mining", false);
    p.sacrifice_when_mana_counters_empty = params.value("sacrifice_when_mana_counters_empty", false);
    p.produces_amount = params.value("produces_amount", 1);
    p.storage_land         = params.value("storage_land", false);
    p.storage_charge_mode  = params.value("storage_charge_mode", std::string());
    p.is_filter        = params.value("is_filter", false);
    p.ramp_filter      = params.value("ramp_filter", false);
    p.any_color_filter = params.value("any_color_filter", false);
    p.filter_no_free_colorless = params.value("filter_no_free_colorless", false);

    // --- Knights tribal extensions ---
    p.affects_all_creatures        = params.value("affects_all_creatures", false);
    p.lord_excludes_self           = params.value("lord_excludes_self", false);
    p.self_pump_if_other_subtype_or_land = params.value("self_pump_if_other_subtype_or_land", std::string{});
    p.self_pump_if_land_subtype = params.value("self_pump_if_land_subtype", std::string{});
    if (params.contains("self_haste_cost"))
        p.self_haste_cost = ManaCostFromString(params["self_haste_cost"].get<std::string>());
    p.self_pump_if_opponent_island = params.value("self_pump_if_opponent_island", false);
    p.power_equals_creature_count  = params.value("power_equals_creature_count", false);
    p.toughness_equals_creature_count = params.value("toughness_equals_creature_count", false);
    p.toughness_equals_devotion_color = params.value("toughness_equals_devotion_color", std::string{});
    p.pt_equals_devotion_color = params.value("pt_equals_devotion_color", std::string{});
    // The Mycotyrant's subtype-filtered CDA (see CardParams). Empty = off.
    for (const std::string& s : params.value("pt_equals_creatures_you_control_subtypes", json::array()))
        p.pt_equals_creatures_you_control_subtypes.push_back(s);

    // --- Snow (see the CardParams snow block) ---
    p.pt_equals_snow_permanents_you_control   = params.value("pt_equals_snow_permanents_you_control", false);
    p.pt_equals_snow_permanents_on_battlefield = params.value("pt_equals_snow_permanents_on_battlefield", false);
    p.pt_equals_forests_you_control = params.value("pt_equals_forests_you_control", false);
    p.pt_equals_forests_plus_treefolk_you_control = params.value("pt_equals_forests_plus_treefolk_you_control", false);
    p.damage_equals_snow_permanents = params.value("damage_equals_snow_permanents", false);
    if (params.contains("ice_counter_cost"))
        p.ice_counter_cost = ManaCostFromString(params["ice_counter_cost"].get<std::string>());
    p.ice_counters_are_snow   = params.value("ice_counters_are_snow", false);
    // Heliod, Sun-Crowned (CritterLifegain)
    p.creature_requires_devotion = params.value("creature_requires_devotion", 0);
    p.devotion_color             = params.value("devotion_color", std::string{});
    if (params.contains("lifelink_grant_cost"))
        p.lifelink_grant_cost = ManaCostFromString(params["lifelink_grant_cost"].get<std::string>());
    p.ice_counters_dont_untap = params.value("ice_counters_dont_untap", false);
    p.etb_choose_color        = params.value("etb_choose_color", false);
    p.snow_enter_scry         = params.value("snow_enter_scry", 0);
    p.upkeep_snow_threshold   = params.value("upkeep_snow_threshold", 0);
    p.upkeep_sac_creates_token   = params.value("upkeep_sac_creates_token", false);
    p.upkeep_sac_token_power     = params.value("upkeep_sac_token_power", 0);
    p.upkeep_sac_token_toughness = params.value("upkeep_sac_token_toughness", 0);
    for (const std::string& s : params.value("upkeep_sac_token_subtypes", json::array()))
        p.upkeep_sac_token_subtypes.push_back(s);
    for (const std::string& s : params.value("upkeep_sac_token_keywords", json::array()))
        p.upkeep_sac_token_keywords.push_back(s);
    p.upkeep_sac_token_legendary = params.value("upkeep_sac_token_legendary", false);
    if (params.contains("gy_play_cost"))
        p.gy_play_cost = ManaCostFromString(params["gy_play_cost"].get<std::string>());
    p.gy_play_requires_supertype = params.value("gy_play_requires_supertype", std::string());
    p.gy_play_permanent_only     = params.value("gy_play_permanent_only", false);
    p.gy_play_enters_tapped      = params.value("gy_play_enters_tapped", false);
    p.tap_draw_requires_top_supertype = params.value("tap_draw_requires_top_supertype", std::string());

    p.cast_trigger_subtype         = params.value("cast_trigger_subtype", std::string{});
    p.cast_trigger_creates_tokens  = params.value("cast_trigger_creates_tokens", 0);
    if (params.contains("cast_subtype_pay_token_cost"))
    { p.cast_subtype_pay_token_cost = ManaCostFromString(params["cast_subtype_pay_token_cost"].get<std::string>()); }
    p.cast_token_power             = params.value("cast_token_power", 0);
    p.cast_token_toughness         = params.value("cast_token_toughness", 0);
    for (const std::string& s : params.value("cast_token_subtypes", json::array()))
        p.cast_token_subtypes.push_back(s);
    for (const std::string& s : params.value("cast_token_keywords", json::array()))
        p.cast_token_keywords.push_back(s);
    p.cast_token_name = params.value("cast_token_name", std::string{});
    p.cast_trigger_instant_sorcery_tokens =
        params.value("cast_trigger_instant_sorcery_tokens", 0);

    p.attack_creates_tokens        = params.value("attack_creates_tokens", 0);
    p.attack_token_power           = params.value("attack_token_power", 0);
    p.attack_token_toughness       = params.value("attack_token_toughness", 0);
    for (const std::string& s : params.value("attack_token_subtypes", json::array()))
        p.attack_token_subtypes.push_back(s);
    // Default TRUE preserves the historical unconditional OpponentHeads() multiply, so Adeline and
    // every existing deck stay byte-identical; a FLAT-count card (Hero of Bladehold's "create two")
    // sets it false. See the CardParams comment for why this is not inert in 2HG.
    p.attack_tokens_per_opponent   = params.value("attack_tokens_per_opponent", true);
    // Default FALSE = Adeline's player-scoped "whenever YOU attack"; true = Hero of Bladehold's
    // creature-scoped "whenever THIS CREATURE attacks". See the CardParams comment.
    p.attack_tokens_require_self_attacking =
        params.value("attack_tokens_require_self_attacking", false);
    // Geist of Saint Traft: the token's keywords and the end-of-combat exile -- see CardParams.
    for (const std::string& s : params.value("attack_token_keywords", json::array()))
        p.attack_token_keywords.push_back(s);
    p.attack_token_exile_end_of_combat = params.value("attack_token_exile_end_of_combat", false);
    // Spirit of the Labyrinth's per-turn draw cap -- see CardParams and core/DrawCap.h.
    p.each_player_draw_cap_per_turn    = params.value("each_player_draw_cap_per_turn", 0);
    // Mavren Fein, Dusk Apostle (Vampires 2026-10-18): "whenever one or more <matching> creatures you
    // control attack, create <token>" -- see CardParams.
    p.attack_one_or_more_tokens          = params.value("attack_one_or_more_tokens", 0);
    for (const std::string& s : params.value("attack_one_or_more_subtypes", json::array()))
        p.attack_one_or_more_subtypes.push_back(s);
    p.attack_one_or_more_nontoken        = params.value("attack_one_or_more_nontoken", false);
    p.attack_one_or_more_token_power     = params.value("attack_one_or_more_token_power", 0);
    p.attack_one_or_more_token_toughness = params.value("attack_one_or_more_token_toughness", 0);
    for (const std::string& s : params.value("attack_one_or_more_token_subtypes", json::array()))
        p.attack_one_or_more_token_subtypes.push_back(s);
    p.attack_one_or_more_token_color     = params.value("attack_one_or_more_token_color", std::string());
    for (const std::string& s : params.value("attack_one_or_more_token_keywords", json::array()))
        p.attack_one_or_more_token_keywords.push_back(s);
    p.battle_cry_power             = params.value("battle_cry_power", 0);

    // --- Dragonstorm kill-engine (Scourge / Lathliss / Utvara) ---
    p.dragon_ping_on_enter             = params.value("dragon_ping_on_enter", false);
    p.etb_other_subtype_creates_tokens = params.value("etb_other_subtype_creates_tokens", false);
    p.etb_token_requires_subtype       = params.value("etb_token_requires_subtype", std::string{});
    p.etb_created_token_power           = params.value("etb_created_token_power", 0);
    p.etb_created_token_toughness       = params.value("etb_created_token_toughness", 0);
    for (const std::string& s : params.value("etb_created_token_subtypes", json::array()))
        p.etb_created_token_subtypes.push_back(s);
    for (const std::string& s : params.value("etb_created_token_keywords", json::array()))
        p.etb_created_token_keywords.push_back(s);
    p.attack_per_matching_creates_tokens = params.value("attack_per_matching_creates_tokens", 0);
    p.attack_per_token_power             = params.value("attack_per_token_power", 0);
    p.attack_per_token_toughness         = params.value("attack_per_token_toughness", 0);
    for (const std::string& s : params.value("attack_per_token_subtypes", json::array()))
        p.attack_per_token_subtypes.push_back(s);
    for (const std::string& s : params.value("attack_per_token_keywords", json::array()))
        p.attack_per_token_keywords.push_back(s);
    for (const std::string& s : params.value("attack_token_requires_subtypes", json::array()))
        p.attack_token_requires_subtypes.push_back(s);
    if (params.contains("attack_nontoken_pay_token_cost"))
        p.attack_nontoken_pay_token_cost =
            ManaCostFromString(params["attack_nontoken_pay_token_cost"].get<std::string>());

    // Saproling Burst: fading + the counter-costed token maker + the LTB sweep.
    p.fading_counters      = params.value("fading_counters", 0);
    p.vanishing_counters   = params.value("vanishing_counters", 0);
    p.fade_saproling_cost  = params.value("fade_saproling_cost", 0);
    p.fade_creates_tokens  = params.value("fade_creates_tokens", 0);
    p.fade_token_power     = params.value("fade_token_power", 0);
    p.fade_token_toughness = params.value("fade_token_toughness", 0);
    p.fade_token_color     = params.value("fade_token_color", std::string{});
    p.fade_ltb_destroys_created_tokens =
        params.value("fade_ltb_destroys_created_tokens", false);
    for (const std::string& s : params.value("fade_token_subtypes", json::array()))
        p.fade_token_subtypes.push_back(s);

    // Shroofus Sproutsire: per-connecting-creature tokens, count = damage dealt to the player.
    p.combat_damage_tokens_per_damage = params.value("combat_damage_tokens_per_damage", 0);
    p.combat_damage_token_power       = params.value("combat_damage_token_power", 0);
    p.combat_damage_token_toughness   = params.value("combat_damage_token_toughness", 0);
    p.combat_damage_token_color       = params.value("combat_damage_token_color", std::string{});
    p.combat_damage_tokens_per_trigger = params.value("combat_damage_tokens_per_trigger", 0);   // Millicent
    p.combat_damage_watch_nontoken     = params.value("combat_damage_watch_nontoken", false);
    p.combat_damage_watch_self         = params.value("combat_damage_watch_self", false);       // Koma
    p.combat_damage_token_name         = params.value("combat_damage_token_name", std::string{});
    p.attack_may_pay_tap_permanents    = params.value("attack_may_pay_tap_permanents", 0);     // Lorthos (recorded)
    for (const std::string& s : params.value("combat_damage_watch_subtypes", json::array()))
        p.combat_damage_watch_subtypes.push_back(s);
    for (const std::string& s : params.value("combat_damage_token_subtypes", json::array()))
        p.combat_damage_token_subtypes.push_back(s);
    for (const std::string& s : params.value("combat_damage_token_keywords", json::array()))
        p.combat_damage_token_keywords.push_back(s);
    // Koma's self scope is meaningless beside a subtype / nontoken watch, and inert without a count.
    if (p.combat_damage_watch_self
        && (!p.combat_damage_watch_subtypes.empty() || p.combat_damage_watch_nontoken
            || (p.combat_damage_tokens_per_damage <= 0 && p.combat_damage_tokens_per_trigger <= 0)))
    {
        throw std::runtime_error("combat_damage_watch_self needs a per-damage / per-trigger count and no "
                                 "combat_damage_watch_subtypes / combat_damage_watch_nontoken");
    }

    if (params.contains("firebreathing_cost"))
        p.firebreathing_cost = ManaCostFromString(params["firebreathing_cost"].get<std::string>());
    p.firebreathing_power = params.value("firebreathing_power", 0);
    if (params.contains("team_pump_cost"))
        p.team_pump_cost = ManaCostFromString(params["team_pump_cost"].get<std::string>());
    p.team_pump_power = params.value("team_pump_power", 0);
    p.team_pump_mainphase = params.value("team_pump_mainphase", false);
    for (const std::string& s : params.value("team_pump_subtypes", json::array()))
        p.team_pump_subtypes.push_back(s);
    p.firebreathing_threshold_power  = params.value("firebreathing_threshold_power", 0);
    p.firebreathing_threshold_damage = params.value("firebreathing_threshold_damage", 0);
    p.haste_on_flying_enter          = params.value("haste_on_flying_enter", false);

    p.etb_dig_count                = params.value("etb_dig_count", 0);
    for (const std::string& s : params.value("etb_dig_subtypes", json::array()))
        p.etb_dig_subtypes.push_back(s);
    p.etb_dig_put_land_tapped = params.value("etb_dig_put_land_tapped", false);
    p.etb_dig_bottom_random   = params.value("etb_dig_bottom_random", false);
    if (p.etb_dig_put_land_tapped
        && (p.etb_dig_subtypes.size() != 1 || p.etb_dig_subtypes[0] != "Land"))
    { throw std::runtime_error("etb_dig_put_land_tapped requires etb_dig_subtypes [\"Land\"]"); }
    for (const std::string& s : params.value("etb_dig_requires_subtypes", json::array()))
        p.etb_dig_requires_subtypes.push_back(s);
    p.walker_spells_any_color_mana          = params.value("walker_spells_any_color_mana", false);
    p.etb_each_opponent_sacrifices_creature = params.value("etb_each_opponent_sacrifices_creature", false);
    p.endstep_walker_entered_zombie         = params.value("endstep_walker_entered_zombie", false);
    // Nicol Bolas, Dragon-God (batch D). NOT in kSafe / kReachAuditedParams on purpose: both whitelists fail closed per
    // KEY, and a walker that borrows arbitrary abilities can move any card any lender can, so it is unsafe for both.
    p.has_other_walkers_loyalty_abilities   = params.value("has_other_walkers_loyalty_abilities", false);
    p.cast_planeswalker_gain_life           = params.value("cast_planeswalker_gain_life", 0);
    p.fed_two_colors_walker_only            = params.value("fed_two_colors_walker_only", false);

    // --- Anti-Lifegain (Tainted Remedy / Aria of Flame) ---
    p.lifegain_to_loss          = params.value("lifegain_to_loss", false);
    p.opponent_lifegain         = params.value("opponent_lifegain", 0);
    p.etb_opponent_lifegain     = params.value("etb_opponent_lifegain", 0);
    p.verse_damage              = params.value("verse_damage", false);
    p.pyromancer_ascension      = params.value("pyromancer_ascension", false);
    p.alt_lifegain_cost         = params.value("alt_lifegain_cost", 0);
    p.alt_lifegain_each_player  = params.value("alt_lifegain_each_player", false);
    p.alt_cost_requires_subtype = params.value("alt_cost_requires_subtype", std::string{});
    if (params.contains("figure_two_cost"))
        p.figure_two_cost = ManaCostFromString(params["figure_two_cost"].get<std::string>());
    if (params.contains("figure_four_cost"))
        p.figure_four_cost = ManaCostFromString(params["figure_four_cost"].get<std::string>());
    if (params.contains("figure_eight_cost"))
        p.figure_eight_cost = ManaCostFromString(params["figure_eight_cost"].get<std::string>());
    p.reveal_or_pay_subtype = params.value("reveal_or_pay_subtype", std::string{});
    if (params.contains("reveal_or_pay_cost"))
        p.reveal_or_pay_cost = ManaCostFromString(params["reveal_or_pay_cost"].get<std::string>());
    p.destroy_all_enchantments  = params.value("destroy_all_enchantments", false);
    p.exile_all_permanents_hands_graveyards = params.value("exile_all_permanents_hands_graveyards", false);
    p.each_player_life_becomes  = params.value("each_player_life_becomes", -1);
    p.tutor_to_hand             = params.value("tutor_to_hand", false);
    p.tutor_to_top              = params.value("tutor_to_top", false);
    p.tutor_top_count           = params.value("tutor_top_count", 1);
    if (p.tutor_top_count < 1 || (p.tutor_top_count > 1 && (!p.tutor_to_top || p.tutor_to_hand)))
        throw std::runtime_error("tutor_top_count must be positive; multiple cards require only tutor_to_top");
    p.tutor_library_position    = params.value("tutor_library_position", 0);
    if (p.tutor_library_position != 0
        && (p.tutor_library_position < 2 || p.tutor_to_hand || p.tutor_to_top))
        throw std::runtime_error("tutor_library_position must be >= 2 (1 is tutor_to_top) and cannot "
                                 "combine with tutor_to_hand / tutor_to_top");
    p.tutor_optional            = params.value("tutor_optional", false);
    for (const std::string& s : params.value("tutor_types", json::array()))
        p.tutor_types.push_back(s);
    p.tutor_to_battlefield      = params.value("tutor_to_battlefield", false);
    p.tutor_shuffle_after       = params.value("tutor_shuffle_after", false);
    p.tutor_up_to_x             = params.value("tutor_up_to_x", false);
    p.tutor_max_mv              = params.value("tutor_max_mv", -1);
    p.tutor_max_toughness       = params.value("tutor_max_toughness", -1);
    p.tutor_max_power           = params.value("tutor_max_power", -1);
    p.tutor_nonlegendary        = params.value("tutor_nonlegendary", false);
    p.etb_tutor_hand_count      = params.value("etb_tutor_hand_count", 0);
    p.convoke                   = params.value("convoke", false);
    p.tutor_mv_max_is_x         = params.value("tutor_mv_max_is_x", false);
    p.tooth_and_nail            = params.value("tooth_and_nail", false);
    p.finale_of_devastation     = params.value("finale_of_devastation", false);
    p.wish_from_sideboard       = params.value("wish_from_sideboard", false);
    p.wish_requires_name        = params.value("wish_requires_name", std::string());
    p.wish_requires_multicolored = params.value("wish_requires_multicolored", false);
    p.tutor_from_graveyard       = params.value("tutor_from_graveyard", false);
    p.etb_energy                = params.value("etb_energy", 0);
    p.energy_per_colored_tap    = params.value("energy_per_colored_tap", 0);
    p.exiles_self_on_resolve    = params.value("exiles_self_on_resolve", false);
    p.discard_random_after_tutor = params.value("discard_random_after_tutor", false);
    p.controller_lifegain_equals_power = params.value("controller_lifegain_equals_power", false);
    p.tap_opponent_lifegain     = params.value("tap_opponent_lifegain", 0);
    p.tap_mana_damage_each_opponent = params.value("tap_mana_damage_each_opponent", 0);
    p.tap_ping_damage = params.value("tap_ping_damage", 0);
    if (params.contains("tap_ping_target"))
    {
        const std::string t = params["tap_ping_target"].get<std::string>();
        if (t != "player" && t != "any")
        { throw std::runtime_error("tap_ping_target must be \"player\" or \"any\", got \"" + t + "\""); }
        p.tap_ping_any_target = (t == "any");
    }
    if (params.contains("cast_color_untap_self"))
    {
        const std::string c = params["cast_color_untap_self"].get<std::string>();
        static const char kColours[] = "WUBRG";
        const char* at = c.size() == 1 ? std::strchr(kColours, c[0]) : nullptr;
        if (at == nullptr || *at == '\0')
        { throw std::runtime_error("cast_color_untap_self must be one of W/U/B/R/G, got \"" + c + "\""); }
        p.cast_color_untap_self = static_cast<int>(at - kColours);
    }
    // Teetering Peaks (Creature Burn batch 3): "When this land enters, target creature gets +N/+M until end of turn."
    p.etb_target_creature_pump_power     = params.value("etb_target_creature_pump_power", 0);
    p.etb_target_creature_pump_toughness = params.value("etb_target_creature_pump_toughness", 0);
    p.creature_cast_trigger_plus_counters = params.value("creature_cast_trigger_plus_counters", 0);
    p.creature_cast_counter_damage_min_mv = params.value("creature_cast_counter_damage_min_mv", 0);
    for (const std::string& s : params.value("fetch_land_types", json::array()))
        p.fetch_land_types.push_back(s);
    p.target_own_creature       = params.value("target_own_creature", false);
    p.mana_rock                 = params.value("mana_rock", false);
    p.reflecting                = params.value("reflecting", false);
    p.domain_mana               = params.value("domain_mana", false);
    p.mana_colors_of_graveyard_legends = params.value("mana_colors_of_graveyard_legends", false);
    p.domain_self_pump          = params.value("domain_self_pump", false);
    p.loyalty_start             = params.value("loyalty_start", 0);
    if (params.contains("loyalty_abilities"))
    {
        for (const auto& la : params["loyalty_abilities"])
        {
            CardParams::LoyaltyAbilityParam ab;
            ab.delta  = la.value("delta", 0);
            ab.effect = la.value("effect", std::string{});
            ab.amount = la.value("amount", 0);
            ab.target_player = la.value("target_player", false);
            ab.text          = la.value("text", std::string{});
            p.loyalty_abilities.push_back(std::move(ab));
        }
    }
    p.modal_choose_n            = params.value("modal_choose_n", 0);
    p.modal_damage_per_choice   = params.value("modal_damage_per_choice", 0);
    p.modal_draw_per_choice     = params.value("modal_draw_per_choice", 0);
    p.garth_copy_ability        = params.value("garth_copy_ability", false);
    p.return_target_from_graveyard = params.value("return_target_from_graveyard", false);
    p.destroy_target_creature   = params.value("destroy_target_creature", false);
    p.is_equipment              = params.value("is_equipment", false);
    p.equip_cost_generic        = params.value("equip_cost_generic", 0);
    p.equip_grants_haste        = params.value("equip_grants_haste", false);
    p.equip_grants_shroud       = params.value("equip_grants_shroud", false);
    p.equip_grants_first_strike = params.value("equip_grants_first_strike", false);
    p.equip_power_bonus         = params.value("equip_power_bonus", 0);
    p.equip_tough_bonus         = params.value("equip_tough_bonus", 0);
    p.equip_grants_lifelink     = params.value("equip_grants_lifelink", false);
    p.equip_grants_vigilance    = params.value("equip_grants_vigilance", false);
    p.equip_grants_tap_mana_any = params.value("equip_grants_tap_mana_any", false);
    p.equip_min_power           = params.value("equip_min_power", 0);
    p.equip_sacrifices_prior_host = params.value("equip_sacrifices_prior_host", false);
    p.equip_scale_power_per_equipment = params.value("equip_scale_power_per_equipment", 0);
    p.equip_cost_less_per_target_color =
        params.value("equip_cost_less_per_target_color", 0);
    p.equip_scale_tough_per_equipment = params.value("equip_scale_tough_per_equipment", 0);
    p.equip_scale_power_per_artifact  = params.value("equip_scale_power_per_artifact", 0);
    p.equip_scale_tough_per_artifact  = params.value("equip_scale_tough_per_artifact", 0);
    p.equip_combat_damage_charges = params.value("equip_combat_damage_charges", 0);
    p.charge_pump_power         = params.value("charge_pump_power", 0);
    p.charge_pump_tough         = params.value("charge_pump_tough", 0);
    p.charge_minus_power        = params.value("charge_minus_power", 0);
    p.charge_minus_tough        = params.value("charge_minus_tough", 0);
    p.charge_lifegain           = params.value("charge_lifegain", 0);
    p.double_strike_while_equipped = params.value("double_strike_while_equipped", false);
    p.double_strike_min_equipment  = params.value("double_strike_min_equipment", 0);
    if (params.contains("attach_all_equipment_cost"))
    {
        p.attach_all_equipment_cost =
            ManaCostFromString(params["attach_all_equipment_cost"].get<std::string>());
    }
    p.draw_on_equipment_etb     = params.value("draw_on_equipment_etb", false);
    p.attach_equipment_on_etb   = params.value("attach_equipment_on_etb", false);
    p.hone_counters_on_enter_or_attack =
        params.value("hone_counters_on_enter_or_attack", 0);
    p.begin_combat_attach_all   = params.value("begin_combat_attach_all", false);
    // Colossus Hammer deck (2026-10-17): Raubahn's attack attach, Magnetic Theft's attach spell,
    // Lizard Blades' reconfigure. See the declarations in CardDatabase.h.
    p.attack_attach_equipment   = params.value("attack_attach_equipment", false);
    p.attach_target_equipment   = params.value("attach_target_equipment", false);
    if (params.contains("reconfigure_cost"))
    {
        p.reconfigure_cost = ManaCostFromString(params["reconfigure_cost"].get<std::string>());
        // The attach half rides Action::Kind::Equip, whose payment (EquipActionCostNow) builds a
        // GENERIC-ONLY ManaCost from EquipCostGenericNow. A coloured / hybrid / {X} reconfigure cost
        // would therefore pay WRONG -- silently, and cheaper than printed. THROWN, not asserted (an
        // assert is compiled out under NDEBUG, i.e. every measuring build) -- the kicker precedent.
        if (p.reconfigure_cost->ManaValue() != p.reconfigure_cost->generic
            || !p.reconfigure_cost->IsFlat())
        {
            throw std::runtime_error("reconfigure_cost must be pure generic (the Equip action pays "
                                     "generic mana only): " + params["reconfigure_cost"].get<std::string>());
        }
    }
    p.equip_grants_double_strike = params.value("equip_grants_double_strike", false);
    p.metalcraft_equip_zero_artifacts = params.value("metalcraft_equip_zero_artifacts", 0);
    p.storied_permanents        = params.value("storied_permanents", 0);
    p.storied_first_equip_free  = params.value("storied_first_equip_free", false);
    p.first_equip_free          = params.value("first_equip_free", false);   // Forge Anew
    p.draw_on_other_subtype_enter =
        params.value("draw_on_other_subtype_enter", std::vector<std::string>{});
    p.draw_on_other_subtype_enter_once_each_turn =
        params.value("draw_on_other_subtype_enter_once_each_turn", false);
    p.upkeep_tokens_per_equipment = params.value("upkeep_tokens_per_equipment", false);
    p.attack_dig_attach_count   = params.value("attack_dig_attach_count", 0);
    p.attack_dig_hand_count     = params.value("attack_dig_hand_count", 0);
    p.attack_dig_hand_types     = params.value("attack_dig_hand_types", std::vector<std::string>{});
    if (params.contains("tap_put_from_hand_cost"))
    {
        p.tap_put_from_hand_cost =
            ManaCostFromString(params["tap_put_from_hand_cost"].get<std::string>());
    }
    for (const std::string& s : params.value("tap_put_from_hand_types", json::array()))
        p.tap_put_from_hand_types.push_back(s);
    p.tuck_to_library           = params.value("tuck_to_library", false);
    p.allow_self_target         = params.value("allow_self_target", false);
    p.gy_land_exile_mana        = params.value("gy_land_exile_mana", false);
    p.tap_graveyard_exile_damage = params.value("tap_graveyard_exile_damage", 0);
    p.gy_exile_instant_sorcery_drain = params.value("gy_exile_instant_sorcery_drain", 0);
    p.gy_exile_creature_lifegain     = params.value("gy_exile_creature_lifegain", 0);
    if (params.contains("gy_exile_grow_cost"))
        p.gy_exile_grow_cost = ManaCostFromString(params["gy_exile_grow_cost"].get<std::string>());
    p.gy_exile_grow_counters         = params.value("gy_exile_grow_counters", 0);
    p.gy_exile_grow_lifegain         = params.value("gy_exile_grow_lifegain", 0);
    p.cast_scry                 = params.value("cast_scry", 0);
    p.cast_reorder              = params.value("cast_reorder", 0);
    p.etb_ring_tempts = params.value("etb_ring_tempts", 0);
    p.ring_tempt_other_bearer_scry = params.value("ring_tempt_other_bearer_scry", 0);
    p.cast_reorder_target_player = params.value("cast_reorder_target_player", false);
    p.draw_next_turn_upkeep = params.value("draw_next_turn_upkeep", 0);
    p.cast_trigger_instant_sorcery_damage_each_opponent = params.value("cast_trigger_instant_sorcery_damage_each_opponent", 0);
    p.put_back_from_hand        = params.value("put_back_from_hand", 0);
    p.x_damage_multiplier       = params.value("x_damage_multiplier", 1);
    p.x_damage_max_targets      = params.value("x_damage_max_targets", 0);
    p.multikick_extra_damage_targets = params.value("multikick_extra_damage_targets", false);
    p.damage_divided            = params.value("damage_divided", false);
    p.goldfish_inert            = params.value("goldfish_inert", false);
    p.pay_x_life_all_creatures_minus_x = params.value("pay_x_life_all_creatures_minus_x", false);   // Toxic Deluge
    p.counters_target_spell_to_hand = params.value("counters_target_spell_to_hand", false);   // Remand
    p.counters_target_spell_to_graveyard = params.value("counters_target_spell_to_graveyard", false);
    p.counter_target_instant_sorcery_only = params.value("counter_target_instant_sorcery_only", false);
    p.cant_be_countered         = params.value("cant_be_countered", false);
    p.counter_first_noncreature_spell_each_turn = params.value("counter_first_noncreature_spell_each_turn", false);
    p.protection_from_colored_spells = params.value("protection_from_colored_spells", false);   // Emrakul
    p.hinata_cost_reducer        = params.value("hinata_cost_reducer", false);
    p.discount_max_targets       = params.value("discount_max_targets", 0);
    p.discount_targets_scale_x   = params.value("discount_targets_scale_x", false);
    p.discount_self_safe         = params.value("discount_self_safe", false);
    p.discount_targets_permanents = params.value("discount_targets_permanents", false);
    p.etb_bounce_land           = params.value("etb_bounce_land", false);
    p.damage_equals_top_mv      = params.value("damage_equals_top_mv", false);
    p.damage_reveal_nonland_mv   = params.value("damage_reveal_nonland_mv", false);
    p.damage_reveal_nonland_ordered = params.value("damage_reveal_nonland_ordered", false);
    p.damage_post_draw_discard_mv = params.value("damage_post_draw_discard_mv", false);
    p.untap_x_mana_sources      = params.value("untap_x_mana_sources", false);
    p.ritual_floating_mana      = params.value("ritual_floating_mana", 0);
    p.ritual_float_any_combination = params.value("ritual_float_any_combination", false);
    p.ritual_float_color        = params.value("ritual_float_color", std::string());
    p.ritual_float_gy_self_bonus= params.value("ritual_float_gy_self_bonus", false);
    p.splice_onto_arcane        = params.value("splice_onto_arcane", false);
    p.suspend_time_counters     = params.value("suspend_time_counters", 0);
    if (params.contains("suspend_cost"))   // Search for Tomorrow "Suspend 2--{G}"; absent = {0}
        p.suspend_cost = ManaCostFromString(params["suspend_cost"].get<std::string>());
    p.sac_for_mana_amount       = params.value("sac_for_mana_amount", 0);
    p.sac_for_mana_color        = params.value("sac_for_mana_color", std::string());
    p.sac_for_mana_requires_tap = params.value("sac_for_mana_requires_tap", false);
    p.sac_for_mana_grants_haste = params.value("sac_for_mana_grants_haste", false);
    p.impulse_exile             = params.value("impulse_exile", 0);
    p.impulse_expiry_this_turn  = params.value("impulse_expiry_this_turn", false);
    p.impulse_float_amount      = params.value("impulse_float_amount", 0);
    p.reduces_spell_color       = params.value("reduces_spell_color", std::string());
    p.max_casts_after           = params.value("max_casts_after", -1);
    p.taps_spawn_opp_token      = params.value("taps_spawn_opp_token", false);

    // Creature Giving (gift-the-opponent drain)
    p.etb_opp_creates_tokens        = params.value("etb_opp_creates_tokens", 0);
    p.any_creature_enters_lifegain  = params.value("any_creature_enters_lifegain", 0);
    p.own_creature_enters_lifegain  = params.value("own_creature_enters_lifegain", 0);
    p.opp_creature_enters_life_loss = params.value("opp_creature_enters_life_loss", 0);
    // "Whenever you gain life" watchers (CritterLifegain)
    p.lifegain_self_counters              = params.value("lifegain_self_counters", 0);
    p.lifegain_self_counters_that_many    = params.value("lifegain_self_counters_that_many", false);
    p.counter_threshold_flying_vigilance  = params.value("counter_threshold_flying_vigilance", 0);
    p.counter_threshold_indestructible    = params.value("counter_threshold_indestructible", 0);
    p.counter_threshold_trample           = params.value("counter_threshold_trample", 0);
    p.lifegain_each_own_creature_counters = params.value("lifegain_each_own_creature_counters", 0);
    p.lifegain_each_own_creature_counters_that_many =
        params.value("lifegain_each_own_creature_counters_that_many", false);
    p.lifegain_counters_once_each_turn     = params.value("lifegain_counters_once_each_turn", false);
    p.lifegain_may_pay_draw                = params.value("lifegain_may_pay_draw", false);   // Well of Lost Dreams
    for (const std::string& s : params.value("lifegain_counters_subtypes", json::array()))
        p.lifegain_counters_subtypes.push_back(s);
    p.lifegain_target_own_counter         = params.value("lifegain_target_own_counter", false);
    p.own_creature_dies_lifegain          = params.value("own_creature_dies_lifegain", 0);
    // Prevent Damage damage-event / lifegain-replacement family (see CardParams).
    p.noncreature_damage_lifegain         = params.value("noncreature_damage_lifegain", false);
    p.land_tap_damage_each_player         = params.value("land_tap_damage_each_player", 0);
    p.prevent_noncombat_to_self_gain      = params.value("prevent_noncombat_to_self_gain", false);
    p.lifegain_multiplier                 = params.value("lifegain_multiplier", 1);
    p.lifegain_plus                       = params.value("lifegain_plus", 0);
    p.lifegain_target_opp_loses_that_much = params.value("lifegain_target_opp_loses_that_much", false);
    p.lifegain_each_opp_loses             = params.value("lifegain_each_opp_loses", 0);
    p.opp_loses_life_gain_that_much       = params.value("opp_loses_life_gain_that_much", false);
    // Prevent Damage phase I2 spells (see CardParams).
    if (params.contains("ping_all_cost"))
        p.ping_all_cost = ManaCostFromString(params["ping_all_cost"].get<std::string>());
    p.ping_all_amount                     = params.value("ping_all_amount", 0);
    p.endstep_sac_if_no_creatures         = params.value("endstep_sac_if_no_creatures", false);
    p.endstep_modal_lifegain              = params.value("endstep_modal_lifegain", 0);
    p.endstep_modal_reanimate_mv          = params.value("endstep_modal_reanimate_mv", -1);
    p.upkeep_gy_reanimate                 = params.value("upkeep_gy_reanimate", false);
    p.upkeep_gy_reanimate_land_subtype    = params.value("upkeep_gy_reanimate_land_subtype", std::string());
    p.upkeep_gy_reanimate_land_threshold  = params.value("upkeep_gy_reanimate_land_threshold", 0);
    p.upkeep_gy_reanimate_may             = params.value("upkeep_gy_reanimate_may", false);
    p.upkeep_return_self_gy_to_hand       = params.value("upkeep_return_self_gy_to_hand", false);
    p.upkeep_return_self_gy_life_cost     = params.value("upkeep_return_self_gy_life_cost", 0);
    p.endstep_return_self_gy_if_creature_above = params.value("endstep_return_self_gy_if_creature_above", false);
    p.upkeep_lifegain_hand_minus          = params.value("upkeep_lifegain_hand_minus", -1);
    p.spell_discard_cost                  = params.value("spell_discard_cost", 0);
    p.cast_discard_x                      = params.value("cast_discard_x", false);
    p.flashback_discard_x                 = params.value("flashback_discard_x", false);
    p.damage_equals_hand_size             = params.value("damage_equals_hand_size", false);
    p.discard_hand_draw_that_many         = params.value("discard_hand_draw_that_many", false);
    p.search_creatures_to_graveyard = params.value("search_creatures_to_graveyard", 0);
    p.collective_defiance_modal     = params.value("collective_defiance_modal", false);
    if (params.contains("escalate_cost"))
    { p.escalate_cost = ManaCostFromString(params["escalate_cost"].get<std::string>()); }
    p.x_damage_each_creature_and_player   = params.value("x_damage_each_creature_and_player", false);
    p.damage_each_creature_and_player     = params.value("damage_each_creature_and_player", 0);
    p.tutor_max_mv_is_lands               = params.value("tutor_max_mv_is_lands", false);
    p.shuffles_self_into_library_on_resolve =
        params.value("shuffles_self_into_library_on_resolve", false);
    // Prevent Damage phase I3 creatures + sideboard (see CardParams).
    p.team_pump_grants_lifelink              = params.value("team_pump_grants_lifelink", false);
    p.sac_outlet_self_pump_power_from_victim = params.value("sac_outlet_self_pump_power_from_victim", false);
    p.etb_destroy_nonartifact_nonblack       = params.value("etb_destroy_nonartifact_nonblack", false);
    p.etb_destroy_artifact_enchantment_land  = params.value("etb_destroy_artifact_enchantment_land", false);
    p.etb_destroy_artifact_enchantment_optional =
        params.value("etb_destroy_artifact_enchantment_optional", false);
    p.etb_destroy_artifact_enchantment       = params.value("etb_destroy_artifact_enchantment", false);
    p.etb_destroy_nonbasic_land_optional =
        params.value("etb_destroy_nonbasic_land_optional", false);
    p.etb_return_gy_to_hand                  = params.value("etb_return_gy_to_hand", false);
    p.etb_return_equipment_from_gy           = params.value("etb_return_equipment_from_gy", false);
    if (params.contains("eternalize_cost"))
        p.eternalize_cost = ManaCostFromString(params["eternalize_cost"].get<std::string>());
    if (params.contains("unearth_cost"))
        p.unearth_cost = ManaCostFromString(params["unearth_cost"].get<std::string>());
    if (params.contains("gy_self_return_battlefield_cost"))
        p.gy_self_return_battlefield_cost = ManaCostFromString(
            params["gy_self_return_battlefield_cost"].get<std::string>());
    p.gy_self_return_hand_max = params.value("gy_self_return_hand_max", -1);
    if (params.contains("gy_exile_creature_zombie_cost"))
        p.gy_exile_creature_zombie_cost = ManaCostFromString(
            params["gy_exile_creature_zombie_cost"].get<std::string>());
    p.gy_self_cast_requires_control_subtype = params.value(
        "gy_self_cast_requires_control_subtype", std::string{});
    p.champion_subtype = params.value("champion_subtype", std::string{});
    p.attack_trigger_reanimate         = params.value("attack_trigger_reanimate", false);
    p.attack_trigger_reanimate_subtype = params.value("attack_trigger_reanimate_subtype", std::string{});
    p.attack_trigger_reanimate_toughness_lt_self = params.value("attack_trigger_reanimate_toughness_lt_self", false);
    p.attack_trigger_reanimate_sac_end_step      = params.value("attack_trigger_reanimate_sac_end_step", false);
    if (params.contains("transmute_cost"))
        p.transmute_cost = ManaCostFromString(params["transmute_cost"].get<std::string>());
    p.tutor_exact_mv = params.value("tutor_exact_mv", -1);   // Grozoth's ETB (also set by ApplyTransmute's synth)
    if (params.contains("self_lose_defender_cost"))
        p.self_lose_defender_cost = ManaCostFromString(params["self_lose_defender_cost"].get<std::string>());
    if (params.contains("life_gated_put_creatures_cost"))
        p.life_gated_put_creatures_cost =
            ManaCostFromString(params["life_gated_put_creatures_cost"].get<std::string>());
    p.activate_min_life                      = params.value("activate_min_life", 0);
    // Ocelot Pride's end-step token trigger + ascend (see CardParams for the model).
    p.endstep_lifegain_tokens             = params.value("endstep_lifegain_tokens", 0);
    p.endstep_token_power                 = params.value("endstep_token_power", 0);
    p.endstep_token_toughness             = params.value("endstep_token_toughness", 0);
    p.endstep_token_color                 = params.value("endstep_token_color", std::string());
    for (const std::string& s : params.value("endstep_token_subtypes", json::array()))
        p.endstep_token_subtypes.push_back(s);
    p.endstep_lifegain_threshold          = params.value("endstep_lifegain_threshold", 1);
    p.endstep_tokens_unconditional        = params.value("endstep_tokens_unconditional", false);
    for (const std::string& s : params.value("endstep_token_keywords", json::array()))
        p.endstep_token_keywords.push_back(s);
    p.endstep_token_ascend_copy           = params.value("endstep_token_ascend_copy", false);
    p.endstep_tokens_equal_descend        = params.value("endstep_tokens_equal_descend", false);
    p.ascend                              = params.value("ascend", false);
    p.etb_opp_creatures_debuff      = params.value("etb_opp_creatures_debuff", 0);
    p.opp_dies_life_loss            = params.value("opp_dies_life_loss", 0);
    p.cumulative_upkeep_opp_token   = params.value("cumulative_upkeep_opp_token", false);
    p.upkeep_sac_tutor_creatures    = params.value("upkeep_sac_tutor_creatures", 0);
    p.upkeep_sac_tutor_opp_min      = params.value("upkeep_sac_tutor_opp_min", 0);
    p.tutor_land_to_battlefield     = params.value("tutor_land_to_battlefield", false);
    // LAND SEARCH (src/core/LandSearch.h). An empty "land_search_activation_cost" string parses to an
    // all-zero ManaCost ({T}-only / counters-only abilities), never nullopt -- the activation tables
    // are keyed on has_value() (the Wellwisher precedent).
    p.land_search_count               = params.value("land_search_count", 0);
    p.land_search_basic_only          = params.value("land_search_basic_only", false);
    p.land_search_share_land_type     = params.value("land_search_share_land_type", false);
    p.land_search_pair_distinct_subtypes = params.value("land_search_pair_distinct_subtypes", false);
    p.land_search_to_hand             = params.value("land_search_to_hand", 0);
    p.land_search_tapped              = params.value("land_search_tapped", false);
    p.land_search_optional            = params.value("land_search_optional", false);
    p.land_search_allow_partial       = params.value("land_search_allow_partial", false);
    p.land_search_subtype_id          = SubtypeRegistry::Instance().Intern(
                                            params.value("land_search_subtype", std::string()));
    p.land_search_subtype_alt_id      = SubtypeRegistry::Instance().Intern(
                                            params.value("land_search_subtype_alt", std::string()));
    if (params.contains("land_search_subtypes_any"))
    {
        static const char* const kBasic[5] = { "Plains", "Island", "Swamp", "Mountain", "Forest" };
        for (const auto& t : params["land_search_subtypes_any"])
        {
            const std::string n = t.get<std::string>();
            int bit = -1;
            for (int i = 0; i < 5; ++i) { if (n == kBasic[i]) { bit = i; } }
            if (bit < 0) { throw std::runtime_error("land_search_subtypes_any takes basic land types only: " + n); }
            p.land_search_subtypes_any_mask = static_cast<std::uint8_t>(p.land_search_subtypes_any_mask | (1u << bit));
        }
        if (p.land_search_subtype_id != 0 || p.land_search_subtype_alt_id != 0 || !p.fetch_land_types.empty())
        { throw std::runtime_error("land_search_subtypes_any cannot combine with land_search_subtype(_alt) / fetch_land_types"); }
    }
    p.land_search_on_resolve          = params.value("land_search_on_resolve", false);
    p.cast_from_library_while_searching = params.value("cast_from_library_while_searching", false);
    p.land_search_on_enter_or_attack  = params.value("land_search_on_enter_or_attack", false);
    p.land_search_for_removal_controller = params.value("land_search_for_removal_controller", false);
    p.etb_exile_library_lands_set_base_pt = params.value("etb_exile_library_lands_set_base_pt", false);
    if (p.etb_exile_library_lands_set_base_pt && p.land_search_count > 0)
    { throw std::runtime_error("etb_exile_library_lands_set_base_pt cannot be combined with land_search_count"); }
    if (params.contains("land_search_activation_cost"))
        p.land_search_activation_cost =
            ManaCostFromString(params["land_search_activation_cost"].get<std::string>());
    p.land_search_activation_taps           = params.value("land_search_activation_taps", false);
    p.land_search_activation_remove_quest   = params.value("land_search_activation_remove_quest", 0);
    p.land_search_activation_sacrifice_self = params.value("land_search_activation_sacrifice_self", false);
    p.land_search_activation_life_cost = params.value("land_search_activation_life_cost", 0);
    p.fetch_hold_human_only            = params.value("fetch_hold_human_only", false);

    p.expressive_iteration      = params.value("expressive_iteration", false);
    p.cast_draw                 = params.value("cast_draw", 0);
    p.target_dealt_damage_this_turn = params.value("target_dealt_damage_this_turn", false);
    p.post_draw_discard         = params.value("post_draw_discard", 0);
    p.wheel_discard_hands_then_draw = params.value("wheel_discard_hands_then_draw", false);
    p.enters_with_gy_creature_counters = params.value("enters_with_gy_creature_counters", false);
    p.return_up_to_gy_lands     = params.value("return_up_to_gy_lands", 0);
    if (p.post_draw_discard > 0) { p.put_back_from_hand = p.post_draw_discard; }
    if (params.contains("flashback_cost"))
    { p.flashback_cost = ManaCostFromString(params["flashback_cost"].get<std::string>()); }

    // Auras (attach-to-creature enchantments)
    p.is_aura                   = params.value("is_aura", false);
    p.aura_power_bonus          = params.value("aura_power_bonus", 0);
    p.to_graveyard_from_battlefield_return_to_hand =
        params.value("to_graveyard_from_battlefield_return_to_hand", false);
    p.aura_tough_bonus          = params.value("aura_tough_bonus", 0);
    p.aura_grants_lifelink      = params.value("aura_grants_lifelink", false);
    p.aura_damage_life_gain     = params.value("aura_damage_life_gain", false);
    p.aura_grants_first_strike  = params.value("aura_grants_first_strike", false);   // CR 510.4 split
    p.aura_grants_vigilance     = params.value("aura_grants_vigilance", false);
    p.aura_scale_kind           = params.value("aura_scale_kind", std::string());
    p.aura_scale_power          = params.value("aura_scale_power", 0);
    p.aura_scale_tough          = params.value("aura_scale_tough", 0);
    p.aura_enchant_requires     = params.value("aura_enchant_requires", std::string());
    p.aura_can_target_opponent_creature = params.value("aura_can_target_opponent_creature", false);
    p.aura_set_base_power       = params.value("aura_set_base_power", -1);
    p.aura_set_base_toughness   = params.value("aura_set_base_toughness", -1);
    // Steel of the Godhead's colour-conditional grants: [{"color":"W","power":1,"toughness":1,
    // "lifelink":true}, ...]. Absent => empty (every other card byte-identical).
    if (params.contains("aura_color_bonuses"))
    {
        for (const auto& b : params["aura_color_bonuses"])
        {
            CardParams::AuraColorBonus cb;
            cb.color       = ColorFromString(b.value("color", std::string("C")));
            cb.power       = b.value("power", 0);
            cb.toughness   = b.value("toughness", 0);
            cb.lifelink    = b.value("lifelink", false);
            cb.unblockable = b.value("unblockable", false);
            p.aura_color_bonuses.push_back(cb);
        }
    }
    p.aura_etb_tap_host        = params.value("aura_etb_tap_host", false);
    p.attack_gather_auras       = params.value("attack_gather_auras", false);
    if (params.contains("aura_swap_cost"))
    { p.aura_swap_cost = ManaCostFromString(params["aura_swap_cost"].get<std::string>()); }
    p.aura_self_buff_power      = params.value("aura_self_buff_power", 0);
    p.aura_self_buff_tough      = params.value("aura_self_buff_tough", 0);
    p.draw_on_aura_cast         = params.value("draw_on_aura_cast", false);
    p.draw_on_cast_subtypes     = params.value("draw_on_cast_subtypes",
                                               std::vector<std::string>{});
    p.draw_on_cast_types        = params.value("draw_on_cast_types",
                                               std::vector<std::string>{});
    p.etb_exile_nonland_until_leaves   = params.value("etb_exile_nonland_until_leaves", false);
    for (const std::string& t : params.value("etb_exile_until_leaves_types", std::vector<std::string>{}))
    {
        if      (t == "Creature")    { p.etb_exile_until_leaves_type_mask |= 1; }
        else if (t == "Artifact")    { p.etb_exile_until_leaves_type_mask |= 2; }
        else if (t == "Enchantment") { p.etb_exile_until_leaves_type_mask |= 4; }
        else { throw std::runtime_error("etb_exile_until_leaves_types: unsupported type " + t); }
    }
    p.etb_exile_until_leaves_optional  = params.value("etb_exile_until_leaves_optional", false);
    p.grants_other_enchantments_shroud = params.value("grants_other_enchantments_shroud", false);
    p.static_all_permanents_enchantments = params.value("static_all_permanents_enchantments", false);
    p.static_animate_other_nonaura_enchantments_mv
        = params.value("static_animate_other_nonaura_enchantments_mv", false);
    p.destroy_opp_enchantments_then_own_if_untapped_land
        = params.value("destroy_opp_enchantments_then_own_if_untapped_land", false);
    p.destroy_up_to_artifacts_enchantments = params.value("destroy_up_to_artifacts_enchantments", 0);
    p.fade_exile_target_creature = params.value("fade_exile_target_creature", false);
    if (params.contains("sac_tutor_top_cost"))
        p.sac_tutor_top_cost = ManaCostFromString(params["sac_tutor_top_cost"].get<std::string>());
    p.sac_tutor_top_types       = params.value("sac_tutor_top_types", std::vector<std::string>{});
    if (p.sac_tutor_top_cost.has_value() && p.sac_tutor_top_types.empty())
        throw std::runtime_error("sac_tutor_top_cost needs sac_tutor_top_types (the search spec)");
    p.aura_cast_tutor_attach    = params.value("aura_cast_tutor_attach", false);

    // --- Niv-Mizzet draw/damage loop (see CardParams) ---
    p.draw_trigger_damage                = params.value("draw_trigger_damage", 0);
    p.cast_trigger_instant_sorcery_draw  = params.value("cast_trigger_instant_sorcery_draw", 0);
    p.aura_damage_trigger_draw           = params.value("aura_damage_trigger_draw", false);
    p.soulbond_damage_trigger_draw       = params.value("soulbond_damage_trigger_draw", false);

    // --- Goblins tribal ---
    p.reduces_spell_subtype     = params.value("reduces_spell_subtype", std::string());
    p.reduces_spell_subtype_also = params.value("reduces_spell_subtype_also", std::string());
    p.reduces_spell_subtype_amount = params.value("reduces_spell_subtype_amount", 1);
    p.reduces_spell_subtype_creature_only =
        params.value("reduces_spell_subtype_creature_only", false);
    p.reduces_spell_subtype_colorless_only =
        params.value("reduces_spell_subtype_colorless_only", false);   // Eye of Ugin
    p.reduces_graveyard_cast_generic =
        params.value("reduces_graveyard_cast_generic", 0);   // Patrician Geist
    p.chooses_creature_type     = params.value("chooses_creature_type", false);
    p.choose_type_on_enter      = params.value("choose_type_on_enter", false);
    p.upkeep_look_top_chosen_type_to_hand = params.value("upkeep_look_top_chosen_type_to_hand", false);
    p.upkeep_kinship_free_play = params.value("upkeep_kinship_free_play", false);
    p.chosen_type_added_to_self = params.value("chosen_type_added_to_self", false);
    p.own_creature_enters_opp_life_loss = params.value("own_creature_enters_opp_life_loss", 0);
    p.own_creature_enters_opp_damage = params.value("own_creature_enters_opp_damage", 0);
    // Goblin Tomb Raider: "As long as you control an artifact, this creature gets +1/+0 and has haste."
    p.static_artifact_threshold = params.value("static_artifact_threshold", 0);
    p.static_artifact_power     = params.value("static_artifact_power", 0);
    p.static_artifact_tough     = params.value("static_artifact_tough", 0);
    p.static_artifact_haste     = params.value("static_artifact_haste", false);
    // Malcolm, the Eyes: "Whenever you cast your second spell each turn, investigate."
    p.nth_spell_trigger_n       = params.value("nth_spell_trigger_n", 0);
    p.nth_spell_investigate     = params.value("nth_spell_investigate", 0);
    p.other_chosen_subtype_enters_counters = params.value("other_chosen_subtype_enters_counters", 0);
    p.lord_affects_chosen_subtype = params.value("lord_affects_chosen_subtype", false);
    p.etb_self_creates_tokens   = params.value("etb_self_creates_tokens", 0);
    p.etb_food_tokens = params.value("etb_food_tokens", 0);
    p.etb_damage_any            = params.value("etb_damage_any", 0);
    p.etb_destroy_opp_creature  = params.value("etb_destroy_opp_creature", false);
    p.etb_bounce_opp_creature   = params.value("etb_bounce_opp_creature", false);
    p.etb_tap_opp_creature      = params.value("etb_tap_opp_creature", false);
    p.etb_tap_target_permanent  = params.value("etb_tap_target_permanent", false);
    p.etb_damage_equals_power   = params.value("etb_damage_equals_power", false);
    p.persist                   = params.value("persist", false);
    p.undying                   = params.value("undying", false);
    p.prevents_minus_counters   = params.value("prevents_minus_counters", false);
    p.reduces_minus_counters_by_one = params.value("reduces_minus_counters_by_one", false);
    p.etb_self_lifegain         = params.value("etb_self_lifegain", 0);
    p.etb_self_draw             = params.value("etb_self_draw", 0);
    p.etb_discard_any_number    = params.value("etb_discard_any_number", false);
    p.etb_discard_any_draw_bonus = params.value("etb_discard_any_draw_bonus", 0);
    p.other_creature_gy_enter_team_counters = params.value("other_creature_gy_enter_team_counters", 0);
    p.ltb_return_creatures      = params.value("ltb_return_creatures", 0);
    p.ltb_return_max_power      = params.value("ltb_return_max_power", 0);
    p.ltb_damage_any            = params.value("ltb_damage_any", 0);
    p.ltb_self_creates_tokens   = params.value("ltb_self_creates_tokens", 0);   // Thragtusk
    p.ltb_token_power           = params.value("ltb_token_power", 0);
    p.ltb_token_toughness       = params.value("ltb_token_toughness", 0);
    for (const std::string& s : params.value("ltb_token_subtypes", json::array()))
        p.ltb_token_subtypes.push_back(s);
    if (params.contains("evoke_cost"))
        p.evoke_cost = ManaCostFromString(params["evoke_cost"].get<std::string>());
    // lfe-fury cluster (Fury / Incandescent Soulstoke / Smokebraider) -- see the CardParams block.
    p.evoke_exile_color              = params.value("evoke_exile_color", std::string());
    p.etb_damage_divided_creatures   = params.value("etb_damage_divided_creatures", 0);
    p.tap_put_from_hand_creature_only = params.value("tap_put_from_hand_creature_only", false);
    p.grants_tap_mill_toughness      = params.value("grants_tap_mill_toughness", false);
    if (params.contains("pharika_exile_cost"))
    { p.pharika_exile_cost = ManaCostFromString(params["pharika_exile_cost"].get<std::string>()); }
    if (params.contains("bronze_put_cost"))
    { p.bronze_put_cost = ManaCostFromString(params["bronze_put_cost"].get<std::string>()); }
    p.kruphix_banks_mana = params.value("kruphix_banks_mana", false);
    p.retains_unspent_green_mana  = params.value("retains_unspent_green_mana", false);
    p.pump_per_unspent_green_mana = params.value("pump_per_unspent_green_mana", false);
    p.end_step_untap_lands        = params.value("end_step_untap_lands", false);
    p.each_upkeep_untap_all       = params.value("each_upkeep_untap_all", false);
    p.tap_put_grants_haste           = params.value("tap_put_grants_haste", false);
    p.tap_put_sac_at_end_step        = params.value("tap_put_sac_at_end_step", false);
    p.produces_any_combination       = params.value("produces_any_combination", false);
    p.mana_only_subtype_abilities    = params.value("mana_only_subtype_abilities", false);
    p.adventure_face_name       = params.value("adventure_face_name", std::string());
    p.adventure_parent_name     = params.value("adventure_parent_name", std::string());
    p.cast_creates_tokens       = params.value("cast_creates_tokens", 0);
    if (params.contains("kicker_cost"))
        p.kicker_cost = ManaCostFromString(params["kicker_cost"].get<std::string>());
    // Multikicker / squad / Elves params (2026-11-26) -- see CardParams.
    if (params.contains("multikicker_cost"))
        p.multikicker_cost = ManaCostFromString(params["multikicker_cost"].get<std::string>());
    if (params.contains("squad_cost"))
        p.squad_cost = ManaCostFromString(params["squad_cost"].get<std::string>());
    p.multikick_enter_counters  = params.value("multikick_enter_counters", false);
    p.lord_per_own_plus_counter = params.value("lord_per_own_plus_counter", false);
    p.tap_target_counters_per_subtype = params.value("tap_target_counters_per_subtype", std::string{});
    if (params.contains("team_base_pt_cost"))
        p.team_base_pt_cost = ManaCostFromString(params["team_base_pt_cost"].get<std::string>());
    p.team_base_pt_power   = params.value("team_base_pt_power", 0);
    p.team_base_pt_tough   = params.value("team_base_pt_tough", 0);
    p.team_base_pt_subtype = params.value("team_base_pt_subtype", std::string{});
    if (params.contains("cast_subtype_pay_draw_cost"))
        p.cast_subtype_pay_draw_cost = ManaCostFromString(params["cast_subtype_pay_draw_cost"].get<std::string>());
    p.mana_per_own_power = params.value("mana_per_own_power", false);
    if (params.contains("morph_cost"))
        p.morph_cost = ManaCostFromString(params["morph_cost"].get<std::string>());
    if (params.contains("megamorph_cost"))
        p.megamorph_cost = ManaCostFromString(params["megamorph_cost"].get<std::string>());
    p.endstep_sacrifice_self      = params.value("endstep_sacrifice_self", false);
    p.combat_damage_self_may_draw = params.value("combat_damage_self_may_draw", 0);
    // Garruk's Harbinger (Beasts D) -- see CardParams::combat_damage_dig_per_damage.
    p.combat_damage_dig_per_damage = params.value("combat_damage_dig_per_damage", 0);
    // Bloated Contaminator (Beasts G) -- see CardParams::toxic / combat_damage_self_proliferate.
    p.toxic                          = params.value("toxic", 0);
    p.combat_damage_self_proliferate = params.value("combat_damage_self_proliferate", false);
    if (params.contains("combat_damage_dig_types"))
        p.combat_damage_dig_types = params["combat_damage_dig_types"].get<std::vector<std::string>>();
    p.turned_face_up_return_gy_to_hand = params.value("turned_face_up_return_gy_to_hand", false);
    p.kicked_etb_target_land_island = params.value("kicked_etb_target_land_island", false);
    p.kicked_creates_tokens     = params.value("kicked_creates_tokens", 0);
    p.cast_created_token_power  = params.value("cast_created_token_power", 0);
    p.cast_created_token_toughness = params.value("cast_created_token_toughness", 0);
    p.cast_created_token_color  = params.value("cast_created_token_color", std::string());
    for (const std::string& s : params.value("cast_created_token_subtypes", json::array()))
        p.cast_created_token_subtypes.push_back(s);
    for (const std::string& s : params.value("cast_created_token_keywords", json::array()))
        p.cast_created_token_keywords.push_back(s);
    for (const std::string& s : params.value("granted_tap_mana_subtypes", json::array()))
        p.granted_tap_mana_subtypes.push_back(s);
    p.granted_tap_mana_color    = params.value("granted_tap_mana_color", std::string());
    p.etb_damage_each_opponent  = params.value("etb_damage_each_opponent", 0);
    p.etb_opp_may_take_damage_to_sac = params.value("etb_opp_may_take_damage_to_sac", 0);
    p.opp_may_take_damage_instead_of_draw = params.value("opp_may_take_damage_instead_of_draw", 0);
    p.etb_reveal_count          = params.value("etb_reveal_count", 0);
    for (const std::string& s : params.value("etb_reveal_put_subtypes", json::array()))
        p.etb_reveal_put_subtypes.push_back(s);
    p.etb_reveal_put_creatures_only = params.value("etb_reveal_put_creatures_only", false);
    p.etb_reveal_put_max_mv     = params.value("etb_reveal_put_max_mv", 0);
    p.reveal_x_put_permanents   = params.value("reveal_x_put_permanents", false);
    p.replenish_enchantments    = params.value("replenish_enchantments", false);
    p.attack_pump_power_per_other_matching = params.value("attack_pump_power_per_other_matching", 0);
    p.attack_pump_tough_per_other_matching = params.value("attack_pump_tough_per_other_matching", 0);
    p.attack_self_pump_per_other_subtype   = params.value("attack_self_pump_per_other_subtype", std::string());
    p.attack_self_pump_power    = params.value("attack_self_pump_power", 0);
    p.attack_self_pump_flat_power = params.value("attack_self_pump_flat_power", 0);
    p.attack_self_pump_tough    = params.value("attack_self_pump_tough", 0);
    p.static_self_pump_per_other_subtype   = params.value("static_self_pump_per_other_subtype", std::string());
    p.static_self_pump_power    = params.value("static_self_pump_power", 0);
    p.static_self_pump_tough    = params.value("static_self_pump_tough", 0);
    p.static_self_pump_subtype_is_noncreature =
        params.value("static_self_pump_subtype_is_noncreature", false);
    p.dies_watch_subtype        = params.value("dies_watch_subtype", std::string());
    p.dies_watch_includes_self  = params.value("dies_watch_includes_self", false);
    p.dies_watch_nontoken       = params.value("dies_watch_nontoken", false);   // Millicent
    p.dies_trigger_damage       = params.value("dies_trigger_damage", 0);
    p.dies_trigger_damage_each_opponent = params.value("dies_trigger_damage_each_opponent", false);
    p.dies_trigger_damage_per_gy_land   = params.value("dies_trigger_damage_per_gy_land", false);
    p.dies_trigger_self_gain    = params.value("dies_trigger_self_gain", 0);
    p.dies_trigger_creates_tokens = params.value("dies_trigger_creates_tokens", 0);
    p.dies_trigger_tokens_per_counter = params.value("dies_trigger_tokens_per_counter", false);
    p.dies_token_power          = params.value("dies_token_power", 0);
    p.dies_token_toughness      = params.value("dies_token_toughness", 0);
    for (const std::string& s : params.value("dies_token_subtypes", json::array()))
        p.dies_token_subtypes.push_back(s);
    for (const std::string& s : params.value("dies_token_keywords", json::array()))
        p.dies_token_keywords.push_back(s);
    p.dies_trigger_impulse_exile   = params.value("dies_trigger_impulse_exile", false);
    p.dies_impulse_requires_type    = params.value("dies_impulse_requires_type", std::string());
    p.dies_impulse_requires_subtype = params.value("dies_impulse_requires_subtype", std::string());
    p.dies_impulse_expiry_next_turn = params.value("dies_impulse_expiry_next_turn", false);
    p.sac_creature_outlet       = params.value("sac_creature_outlet", false);
    if (params.contains("sac_creature_cost"))
        p.sac_creature_cost = ManaCostFromString(params["sac_creature_cost"].get<std::string>());
    p.sac_creature_requires_subtype = params.value("sac_creature_requires_subtype", std::string());
    p.sac_outlet_add_mana_color = params.value("sac_outlet_add_mana_color", std::string());
    p.sac_outlet_add_mana_any_color = params.value("sac_outlet_add_mana_any_color", false);
    p.sac_outlet_add_mana_amount = params.value("sac_outlet_add_mana_amount", 0);
    p.sac_outlet_draw           = params.value("sac_outlet_draw", 0);
    p.sac_outlet_grants_haste   = params.value("sac_outlet_grants_haste", false);
    p.sac_outlet_minus_power    = params.value("sac_outlet_minus_power", 0);
    p.sac_outlet_minus_tough    = params.value("sac_outlet_minus_tough", 0);
    p.sac_outlet_damage         = params.value("sac_outlet_damage", 0);
    p.sac_outlet_creates_tokens = params.value("sac_outlet_creates_tokens", 0);
    p.sac_outlet_token_power    = params.value("sac_outlet_token_power", 0);
    p.sac_outlet_token_toughness = params.value("sac_outlet_token_toughness", 0);
    for (const std::string& s : params.value("sac_outlet_token_subtypes", json::array()))
        p.sac_outlet_token_subtypes.push_back(s);
    p.sac_outlet_add_counter_to_self = params.value("sac_outlet_add_counter_to_self", 0);
    p.sac_outlet_self_pump_power     = params.value("sac_outlet_self_pump_power", 0);
    p.sac_outlet_self_pump_toughness = params.value("sac_outlet_self_pump_toughness", 0);
    if (params.contains("pod_activation_cost"))
        p.pod_activation_cost = ManaCostFromString(params["pod_activation_cost"].get<std::string>());
    p.pod_mv_delta              = params.value("pod_mv_delta", 0);
    p.pod_taps                  = params.value("pod_taps", true);
    p.tap_creates_tokens_per_controlled_subtype = params.value("tap_creates_tokens_per_controlled_subtype", std::string());
    p.tap_created_token_power     = params.value("tap_created_token_power", 0);
    p.tap_created_token_toughness = params.value("tap_created_token_toughness", 0);
    for (const std::string& s : params.value("tap_created_token_subtypes", json::array()))
        p.tap_created_token_subtypes.push_back(s);
    if (params.contains("channel_cost"))
        p.channel_cost = ManaCostFromString(params["channel_cost"].get<std::string>());
    p.channel_damage            = params.value("channel_damage", 0);
    if (params.contains("echo_cost"))
        p.echo_cost = ManaCostFromString(params["echo_cost"].get<std::string>());
    p.upkeep_domain_repeat = params.value("upkeep_domain_repeat", false);
    for (const std::string& s : params.value("combat_damage_puts_subtype_from_hand", json::array()))
        p.combat_damage_puts_subtype_from_hand.push_back(s);
    p.mana_per_creature_subtype       = params.value("mana_per_creature_subtype", std::string());
    p.mana_per_creature_feeder_generic = params.value("mana_per_creature_feeder_generic", 0);

    // Zada / Mirrorwing spell-copy swarm (see CardDatabase.h block comment).
    p.copies_solo_targeted_spells = params.value("copies_solo_targeted_spells", false);
    p.solo_target_trick           = params.value("solo_target_trick", false);
    p.trick_up_to_one             = params.value("trick_up_to_one", false);
    p.trick_own_target_only       = params.value("trick_own_target_only", false);
    p.trick_targets_artifact_or_creature = params.value("trick_targets_artifact_or_creature", false);   // Loran's Escape
    p.grants_temp_indestructible  = params.value("grants_temp_indestructible", false);
    p.grants_temp_hexproof        = params.value("grants_temp_hexproof", false);   // recorded, inert (goldfish)
    p.pump_per_cards_drawn_power  = params.value("pump_per_cards_drawn_power", 0);
    p.gy_self_power_bonus         = params.value("gy_self_power_bonus", 0);
    p.pump_per_treasure_power     = params.value("pump_per_treasure_power", 0);
    p.pump_per_treasure_tough     = params.value("pump_per_treasure_tough", 0);
    p.creates_treasures           = params.value("creates_treasures", 0);
    p.etb_creates_treasures       = params.value("etb_creates_treasures", 0);
    p.etb_investigate             = params.value("etb_investigate", 0);
    p.gy_cast_permanent_max_mv    = params.value("gy_cast_permanent_max_mv", 0);
    p.grants_temp_haste           = params.value("grants_temp_haste", false);
    p.spell_target_watch_pump_power = params.value("spell_target_watch_pump_power", 0);
    p.spell_target_watch_pump_tough = params.value("spell_target_watch_pump_tough", 0);
    p.trick_double_power          = params.value("trick_double_power", false);
    p.grants_temp_double_strike   = params.value("grants_temp_double_strike", false);
    p.mainphase_power_bonus       = params.value("mainphase_power_bonus", 0);
    p.mainphase_tough_bonus       = params.value("mainphase_tough_bonus", 0);
    p.kicked_power_bonus          = params.value("kicked_power_bonus", 0);
    p.kicked_tough_bonus          = params.value("kicked_tough_bonus", 0);
    p.kicked_enters_with_plus_counters = params.value("kicked_enters_with_plus_counters", 0);   // Cragplate Baloth
    if (p.kicked_enters_with_plus_counters < 0)
        throw std::runtime_error("kicked_enters_with_plus_counters must be >= 0");
    p.trick_destroy_at_end_if_attacked = params.value("trick_destroy_at_end_if_attacked", false);
    p.cast_only_before_combat_damage   = params.value("cast_only_before_combat_damage", false);
    p.redirects_spell_target_to_self   = params.value("redirects_spell_target_to_self", false);
    p.counters_on_target          = params.value("counters_on_target", 0);
    p.cast_lifegain               = params.value("cast_lifegain", 0);
    p.cast_lifegain_ferocious     = params.value("cast_lifegain_ferocious", 0);
    p.storm                       = params.value("storm", false);
    p.ferocious_min_power         = params.value("ferocious_min_power", 4);   // see CardParams: 4, not 0
    p.cast_lifegain_landfall      = params.value("cast_lifegain_landfall", 0);
    p.cast_lifegain_target_player = params.value("cast_lifegain_target_player", false);
    p.pump_per_life_gained_power  = params.value("pump_per_life_gained_power", 0);
    p.pump_per_life_gained_tough  = params.value("pump_per_life_gained_tough", 0);
    p.pump_per_x_power            = params.value("pump_per_x_power", 0);
    p.pump_per_x_tough            = params.value("pump_per_x_tough", 0);
    p.trick_token_power           = params.value("trick_token_power", 0);
    p.trick_token_toughness       = params.value("trick_token_toughness", 0);
    if (params.contains("trick_token_subtypes"))
        p.trick_token_subtypes = params["trick_token_subtypes"].get<std::vector<std::string>>();
    p.grants_extra_land_drop      = params.value("grants_extra_land_drop", 0);
    p.token_copy_of_target        = params.value("token_copy_of_target", false);
    if (params.contains("strive_cost"))
        p.strive_cost = ManaCostFromString(params["strive_cost"].get<std::string>());
    p.etb_lifegain                = params.value("etb_lifegain", 0);
    for (const std::string& s : params.value("checkland_subtypes", json::array()))
        p.checkland_subtypes.push_back(s);

    // --- StompySurprise (mono-green elf ramp) ---
    p.etb_life_floor               = params.value("etb_life_floor", 0);
    p.etb_each_player_life_becomes_highest = params.value("etb_each_player_life_becomes_highest", false);
    p.opponents_cant_cast_chosen_color = params.value("opponents_cant_cast_chosen_color", false);   // Iona (Wild Pair)
    p.damage_life_floor            = params.value("damage_life_floor", 0);              // Elderscale Wurm (Wild Pair B2)
    p.damage_to_opponents_doubled  = params.value("damage_to_opponents_doubled", false); // Gisela (Wild Pair B2)
    p.damage_to_self_prevent_half  = params.value("damage_to_self_prevent_half", false); // Gisela (Wild Pair B2)
    p.pay_life_draw_life           = params.value("pay_life_draw_life", 0);             // Griselbrand (Wild Pair B2)
    p.pay_life_draw_count          = params.value("pay_life_draw_count", 0);
    p.mana_per_creature_count_all  = params.value("mana_per_creature_count_all", false);
    p.mana_per_life_gained         = params.value("mana_per_life_gained", false);
    p.produces_one_color           = params.value("produces_one_color", false);
    p.mana_requires_land_subtype   = params.value("mana_requires_land_subtype", std::string{});
    p.untap_target_land = params.value("untap_target_land", false);
    p.untap_target_land_subtype = params.value("untap_target_land_subtype", std::string{});
    p.etb_team_pump_per_creature   = params.value("etb_team_pump_per_creature", false);
    p.etb_team_pump_power = params.value("etb_team_pump_power", 0);
    p.etb_team_pump_tough = params.value("etb_team_pump_tough", 0);
    p.etb_team_untap = params.value("etb_team_untap", false);
    p.etb_other_creatures_pump_power = params.value("etb_other_creatures_pump_power", 0);   // End-Raze Forerunners
    p.etb_other_creatures_pump_tough = params.value("etb_other_creatures_pump_tough", 0);
    p.etb_other_creatures_grant_vigilance = params.value("etb_other_creatures_grant_vigilance", false);
    // Raggadragga, Goreguts Boss (Boars I3b)
    p.lord_affects_mana_ability_creatures = params.value("lord_affects_mana_ability_creatures", false);
    p.attack_untap_mana_ability_attackers = params.value("attack_untap_mana_ability_attackers", false);
    p.cast_trigger_untap_pump_target_min_spent = params.value("cast_trigger_untap_pump_target_min_spent", 0);
    p.cast_trigger_untap_pump_power = params.value("cast_trigger_untap_pump_power", 0);
    p.cast_trigger_untap_pump_tough = params.value("cast_trigger_untap_pump_tough", 0);
    p.cast_trigger_untap_pump_grants_trample = params.value("cast_trigger_untap_pump_grants_trample", false);
    // Hullbreaker Horror / Brinelin, the Moon Kraken (Sea Creatures I4): the optional nonland bounce triggers.
    p.cast_trigger_bounce_nonland        = params.value("cast_trigger_bounce_nonland", false);
    p.cast_trigger_bounce_min_mv         = params.value("cast_trigger_bounce_min_mv", 0);
    p.cast_trigger_bounce_spell_opponent = params.value("cast_trigger_bounce_spell_opponent", false);
    p.etb_bounce_nonland                 = params.value("etb_bounce_nonland", false);
    // Aether Channeler (Flicker int#4) -- see CardParams::etb_choose_one.
    p.etb_choose_one                  = params.value("etb_choose_one", false);
    p.etb_choose_token_power          = params.value("etb_choose_token_power", 0);
    p.etb_choose_token_toughness      = params.value("etb_choose_token_toughness", 0);
    if (params.contains("etb_choose_token_subtypes"))
        p.etb_choose_token_subtypes = params["etb_choose_token_subtypes"].get<std::vector<std::string>>();
    if (params.contains("etb_choose_token_keywords"))
        p.etb_choose_token_keywords = params["etb_choose_token_keywords"].get<std::vector<std::string>>();
    p.etb_choose_token_color          = params.value("etb_choose_token_color", std::string());
    p.etb_choose_bounce_other_nonland = params.value("etb_choose_bounce_other_nonland", false);
    p.etb_choose_draw                 = params.value("etb_choose_draw", 0);
    if (p.etb_choose_one && p.etb_choose_token_power <= 0 && p.etb_choose_token_toughness <= 0
        && !p.etb_choose_bounce_other_nonland && p.etb_choose_draw <= 0)
        throw std::runtime_error("etb_choose_one needs at least one mode (token / bounce / draw)");
    if (p.cast_trigger_bounce_min_mv < 0)
        throw std::runtime_error("cast_trigger_bounce_min_mv must be >= 0");
    if (p.cast_trigger_bounce_min_mv > 0 && !p.cast_trigger_bounce_nonland)
        throw std::runtime_error("cast_trigger_bounce_min_mv requires cast_trigger_bounce_nonland");
    if (p.cast_trigger_bounce_spell_opponent && !p.cast_trigger_bounce_nonland)
        throw std::runtime_error("cast_trigger_bounce_spell_opponent requires cast_trigger_bounce_nonland "
                                 "(Hullbreaker Horror's mode 1 rides its mode-2 trigger)");
    // Decimator of the Provinces (Boars I4): emerge + the cast-trigger team pump.
    if (params.contains("emerge_cost"))
        p.emerge_cost = ManaCostFromString(params["emerge_cost"].get<std::string>());
    p.cast_trigger_team_pump_power   = params.value("cast_trigger_team_pump_power", 0);
    p.cast_trigger_team_pump_tough   = params.value("cast_trigger_team_pump_tough", 0);
    p.cast_trigger_team_pump_trample = params.value("cast_trigger_team_pump_trample", false);
    p.resolve_team_pump_greatest_power = params.value("resolve_team_pump_greatest_power", false);   // Overwhelming Stampede
    p.resolve_team_pump_trample        = params.value("resolve_team_pump_trample", false);          // (inert, D2)
    // Forgotten Ancient (Green Stompy): the any-caster cast-trigger counter and the searched upkeep move.
    p.any_spell_cast_self_plus_counters = params.value("any_spell_cast_self_plus_counters", 0);
    p.upkeep_move_self_plus_counters    = params.value("upkeep_move_self_plus_counters", false);
    // Ilharg, the Raze-Boar (Boars I5a): the attack-trigger put and its end-step return.
    p.attack_put_creature_from_hand = params.value("attack_put_creature_from_hand", false);
    p.attack_put_return_at_end_step = params.value("attack_put_return_at_end_step", false);
    if (p.attack_put_return_at_end_step && !p.attack_put_creature_from_hand)
        throw std::runtime_error("attack_put_return_at_end_step requires attack_put_creature_from_hand");
    p.dies_to_library_position = params.value("dies_to_library_position", 0);   // Ilharg's death clause (I5b)
    if (p.dies_to_library_position < 0)
        throw std::runtime_error("dies_to_library_position must be >= 0");
    p.dies_choice_exile_play = params.value("dies_choice_exile_play", 0);   // Atsushi's modal death clause
    p.dies_choice_treasures  = params.value("dies_choice_treasures", 0);
    if (p.dies_choice_exile_play < 0 || p.dies_choice_treasures < 0
        || (p.dies_choice_exile_play > 0) != (p.dies_choice_treasures > 0))
        throw std::runtime_error("dies_choice_exile_play and dies_choice_treasures must both be set (> 0) or both absent");
    if (p.dies_choice_exile_play > 0 && p.dies_to_library_position > 0)
        throw std::runtime_error("dies_choice_* and dies_to_library_position share one searched rider (Action::dies_tuck)");
    p.dies_put_counters_on_own_creature_shuffle_self
        = params.value("dies_put_counters_on_own_creature_shuffle_self", false);   // Sin's death clause
    p.etb_put_creature_cards_from_hand = params.value("etb_put_creature_cards_from_hand", false);
    p.cast_from_hand_enters_with_divinity_counters = params.value("cast_from_hand_enters_with_divinity_counters", 0);
    p.indestructible_with_divinity_counter = params.value("indestructible_with_divinity_counter", false);
    p.divinity_counter_cost_put_creature_cards_from_hand =
        params.value("divinity_counter_cost_put_creature_cards_from_hand", false);
    if (p.divinity_counter_cost_put_creature_cards_from_hand) { p.divinity_put_cost = ManaCost{}; }
    p.upkeep_reorder               = params.value("upkeep_reorder", 0);
    // Saga (CR 714): scheduling + the three chapter effects. All default to inert.
    p.saga_chapters                = params.value("saga_chapters", 0);
    p.saga_ch1_free_cast_creature_colors
        = params.value("saga_ch1_free_cast_creature_colors", std::string{});
    p.saga_ch2_counters_on_target  = params.value("saga_ch2_counters_on_target", 0);
    p.saga_ch3_double_pt_target    = params.value("saga_ch3_double_pt_target", false);
    // Sea Creatures I3: Kiora Bests the Sea God / Summon: Leviathan chapter effects.
    p.saga_ch1_token_power         = params.value("saga_ch1_token_power", 0);
    p.saga_ch1_token_toughness     = params.value("saga_ch1_token_toughness", 0);
    for (const std::string& s : params.value("saga_ch1_token_subtypes", json::array()))
        p.saga_ch1_token_subtypes.push_back(s);
    p.saga_ch1_token_color         = params.value("saga_ch1_token_color", std::string());
    for (const std::string& s : params.value("saga_ch1_token_keywords", json::array()))
        p.saga_ch1_token_keywords.push_back(s);
    for (const std::string& s : params.value("saga_ch1_bounce_creatures_except_subtypes", json::array()))
        p.saga_ch1_bounce_creatures_except_subtypes.push_back(s);
    p.saga_ch2_tap_opp_nonland     = params.value("saga_ch2_tap_opp_nonland", false);
    p.saga_ch3_gain_control_opp_permanent = params.value("saga_ch3_gain_control_opp_permanent", false);
    for (const int ch : params.value("saga_eot_attack_draw_chapters", json::array()))
    {
        if (ch < 1 || ch > p.saga_chapters || ch > 7)
            throw std::runtime_error("saga_eot_attack_draw_chapters: chapter outside 1..saga_chapters");
        p.saga_eot_attack_draw_chapter_mask |= static_cast<std::uint8_t>(1u << ch);
    }
    for (const std::string& s : params.value("saga_eot_attack_draw_subtypes", json::array()))
        p.saga_eot_attack_draw_subtypes.push_back(s);
    {
        const bool any_effect = p.saga_ch1_token_power > 0 || !p.saga_ch1_bounce_creatures_except_subtypes.empty()
            || p.saga_ch2_tap_opp_nonland || p.saga_ch3_gain_control_opp_permanent
            || p.saga_eot_attack_draw_chapter_mask != 0;
        if (any_effect && p.saga_chapters <= 0)
            throw std::runtime_error("a saga_* chapter effect needs saga_chapters > 0");
        if ((p.saga_ch2_tap_opp_nonland && p.saga_chapters < 2)
            || (p.saga_ch3_gain_control_opp_permanent && p.saga_chapters < 3))
            throw std::runtime_error("a saga_chN_* effect names a chapter past saga_chapters");
        if ((p.saga_eot_attack_draw_chapter_mask != 0) != !p.saga_eot_attack_draw_subtypes.empty())
            throw std::runtime_error("saga_eot_attack_draw_chapters and saga_eot_attack_draw_subtypes go together");
        if ((p.saga_ch1_token_power > 0) != (p.saga_ch1_token_toughness > 0))
            throw std::runtime_error("saga_ch1_token_power and saga_ch1_token_toughness go together");
    }
    p.creature_enters_min_power     = params.value("creature_enters_min_power", 0);
    p.own_creature_enters_draw      = params.value("own_creature_enters_draw", 0);
    p.creature_enters_includes_self = params.value("creature_enters_includes_self", false);
    p.creature_enters_max_power     = params.value("creature_enters_max_power", -1);
    p.own_creature_enters_draw_once_each_turn =
        params.value("own_creature_enters_draw_once_each_turn", false);
    p.dies_return_as_noncreature_enchantment =
        params.value("dies_return_as_noncreature_enchantment", false);
    p.enters_look_top_land_or_hand  = params.value("enters_look_top_land_or_hand", false);
    for (const std::string& s : params.value("enters_watch_subtypes", json::array()))
        p.enters_watch_subtypes.push_back(s);
    p.own_creature_enters_lifegain_toughness =
        params.value("own_creature_enters_lifegain_toughness", false);
    p.own_creature_enters_self_counters =
        params.value("own_creature_enters_self_counters", 0);
    p.evolve = params.value("evolve", false);
    p.own_creature_enters_greater_power_self_counters =
        params.value("own_creature_enters_greater_power_self_counters", 0);
    p.counter_put_creates_squirrel = params.value("counter_put_creates_squirrel", false);
    p.own_creature_enters_self_temp_power =
        params.value("own_creature_enters_self_temp_power", 0);   // Mausoleum Wanderer
    p.own_creature_enters_self_temp_tough =
        params.value("own_creature_enters_self_temp_tough", 0);
    p.other_nontoken_enters_counter_haste =
        params.value("other_nontoken_enters_counter_haste", 0);
    p.any_creature_enters_self_counters_power =
        params.value("any_creature_enters_self_counters_power", false);
    p.other_subtype_enters_counters_subtype =
        params.value("other_subtype_enters_counters_subtype", std::string());
    p.other_subtype_enters_counters_per_each =
        params.value("other_subtype_enters_counters_per_each", 0);
    p.dies_trigger_copy_self_token  = params.value("dies_trigger_copy_self_token", false);
    p.tutor_color                   = params.value("tutor_color", std::string{});
    p.sac_additional_creature_color = params.value("sac_additional_creature_color", std::string{});
    p.sac_additional_creature       = params.value("sac_additional_creature", false);
    // Shadowborn INT-2 -- see CardParams.
    p.sac_named_count               = params.value("sac_named_count", 0);
    if (params.contains("sac_named_activation_cost"))
        p.sac_named_activation_cost = ManaCostFromString(params["sac_named_activation_cost"].get<std::string>());
    p.tutor_required_subtype        = params.value("tutor_required_subtype", std::string{});
    p.etb_tokens_per_devotion_color = params.value("etb_tokens_per_devotion_color", std::string{});
    p.upkeep_sacrifice_creature     = params.value("upkeep_sacrifice_creature", 0);
    p.upkeep_destroy_least_power_creature = params.value("upkeep_destroy_least_power_creature", false);
    p.sacrifice_when_no_creatures   = params.value("sacrifice_when_no_creatures", false);
    p.endstep_morbid_destroy_target_creature = params.value("endstep_morbid_destroy_target_creature", false);
    p.endstep_destroy_excluded_subtype = params.value("endstep_destroy_excluded_subtype", std::string{});
    p.endstep_each_player_discards_hand = params.value("endstep_each_player_discards_hand", false);
    for (int t : params.value("creature_count_anthem_tiers", json::array()))
        p.creature_count_anthem_tiers.push_back(t);
    p.creature_count_anthem_power   = params.value("creature_count_anthem_power", 0);
    for (const std::string& s : params.value("creature_count_anthem_keywords", json::array()))
        p.creature_count_anthem_keywords.push_back(s);
    p.etb_replace_sacrifice_land_subtype =
        params.value("etb_replace_sacrifice_land_subtype", std::string{});
    p.etb_replace_sacrifice_untapped_lands = params.value("etb_replace_sacrifice_untapped_lands", 0);
    p.etb_sacrifice_lands                  = params.value("etb_sacrifice_lands", 0);
    p.lands_lose_nonmana_abilities         = params.value("lands_lose_nonmana_abilities", false);
    p.tap_self_damage_is_trigger           = params.value("tap_self_damage_is_trigger", false);
    p.sac_for_mana_victim_land_subtype =
        params.value("sac_for_mana_victim_land_subtype", std::string{});
    p.tutor_to_battlefield_single   = params.value("tutor_to_battlefield_single", false);
    if (params.contains("activated_reveal_top_cost"))
        p.activated_reveal_top_cost = ManaCostFromString(params["activated_reveal_top_cost"].get<std::string>());
    if (params.contains("untap_creature_cost"))
        p.untap_creature_cost = ManaCostFromString(params["untap_creature_cost"].get<std::string>());
    p.untap_creature_subtype        = params.value("untap_creature_subtype", std::string{});
    // Activated untappers (chunk C2a) -- see CardParams.
    if (params.contains("untap_enchanted_cost"))
        p.untap_enchanted_cost = ManaCostFromString(params["untap_enchanted_cost"].get<std::string>());
    if (params.contains("soulbond_grants_untap_self_cost"))
        p.soulbond_grants_untap_self_cost =
            ManaCostFromString(params["soulbond_grants_untap_self_cost"].get<std::string>());
    if (params.contains("untap_target_creature_cost"))
        p.untap_target_creature_cost =
            ManaCostFromString(params["untap_target_creature_cost"].get<std::string>());
    if (params.contains("self_untap_cost"))
        p.self_untap_cost = ManaCostFromString(params["self_untap_cost"].get<std::string>());
    if (params.contains("untap_pump_cost"))
        p.untap_pump_cost = ManaCostFromString(params["untap_pump_cost"].get<std::string>());
    p.untap_pump_power              = params.value("untap_pump_power", 0);
    p.untap_pump_tough              = params.value("untap_pump_tough", 0);
    p.etb_destroy_own_noncreature_max = params.value("etb_destroy_own_noncreature_max", 0);
    p.mdfc_back_pay_life            = params.value("mdfc_back_pay_life", 0);
    p.mdfc_back_enters_tapped       = params.value("mdfc_back_enters_tapped", false);
    p.look_top_put_creature_count   = params.value("look_top_put_creature_count", 0);
    p.look_put_counter_bonus        = params.value("look_put_counter_bonus", 0);
    p.look_put_counter_bonus_max_mv = params.value("look_put_counter_bonus_max_mv", 0);
    p.created_token_color           = params.value("created_token_color", std::string{});
    p.created_token_haste           = params.value("created_token_haste", false);
    p.frontline_copy_tokens         = params.value("frontline_copy_tokens", 0);

    // ---- Minotaur tribal (see CardParams' block comment for each field's semantics) ----
    p.etb_damage_devotion_color       = params.value("etb_damage_devotion_color", std::string{});
    p.etb_drain_devotion_color        = params.value("etb_drain_devotion_color", std::string{});
    p.etb_target_opp_loses_life       = params.value("etb_target_opp_loses_life", 0);
    p.empty_hand_draw_two_lose_one   = params.value("empty_hand_draw_two_lose_one", false);
    p.reduces_subtype_colored_subtype = params.value("reduces_subtype_colored_subtype", std::string{});
    if (params.contains("reduces_subtype_colored_cost"))
        p.reduces_subtype_colored_cost =
            ManaCostFromString(params["reduces_subtype_colored_cost"].get<std::string>());
    p.attack_pump_matching_power    = params.value("attack_pump_matching_power", 0);
    p.must_attack                   = params.value("must_attack", false);
    p.hand_size_anthem_max          = params.value("hand_size_anthem_max", -1);
    p.life_above_start_anthem_life  = params.value("life_above_start_anthem_life", 0);
    p.life_above_start_anthem_power = params.value("life_above_start_anthem_power", 0);
    p.life_above_start_anthem_tough = params.value("life_above_start_anthem_tough", 0);
    p.hand_size_anthem_power        = params.value("hand_size_anthem_power", 0);
    p.hand_size_anthem_tough        = params.value("hand_size_anthem_tough", 0);
    p.life_threshold_pump_life  = params.value("life_threshold_pump_life", 0);
    p.life_threshold_pump_power = params.value("life_threshold_pump_power", 0);
    p.life_threshold_pump_tough = params.value("life_threshold_pump_tough", 0);
    p.combat_damage_each_discards   = params.value("combat_damage_each_discards", 0);
    p.firebreathing_discard         = params.value("firebreathing_discard", false);
    p.firebreathing_remove_oil_counters = params.value("firebreathing_remove_oil_counters", 0);   // Migloz (Beasts E)
    p.firebreathing_tough           = params.value("firebreathing_tough", 0);
    p.firebreathing_grants_lifelink = params.value("firebreathing_grants_lifelink", false);
    p.etb_token_includes_self       = params.value("etb_token_includes_self", false);
    p.team_pump_grants_haste        = params.value("team_pump_grants_haste", false);
    p.team_pump_grants_double_strike = params.value("team_pump_grants_double_strike", false);
    p.soulbond                      = params.value("soulbond", false);
    p.soulbond_grants_double_strike = params.value("soulbond_grants_double_strike", false);
    p.sacrifice_watch_pump_power    = params.value("sacrifice_watch_pump_power", 0);
    p.sac_outlet_allows_enchantment = params.value("sac_outlet_allows_enchantment", false);
    p.sac_outlet_excludes_self      = params.value("sac_outlet_excludes_self", false);
    p.sac_outlet_self_only          = params.value("sac_outlet_self_only", false);
    p.sac_outlet_lifegain           = params.value("sac_outlet_lifegain", 0);
    p.sac_outlet_lifegain_per_revealed_color = params.value("sac_outlet_lifegain_per_revealed_color", std::string());
    p.sac_outlet_destroy_nonbasic_land = params.value("sac_outlet_destroy_nonbasic_land", false);
    p.sac_outlet_destroy_artifact_enchantment_optional =
        params.value("sac_outlet_destroy_artifact_enchantment_optional", false);
    p.sac_outlet_destroy_artifact_enchantment = params.value("sac_outlet_destroy_artifact_enchantment", false);
    p.sac_outlet_prevent_combat_damage = params.value("sac_outlet_prevent_combat_damage", false);
    if (params.contains("bestow_cost"))
        p.bestow_cost = ManaCostFromString(params["bestow_cost"].get<std::string>());

    // ---- Flicker combo (see CardParams' block comment for each field's semantics) ----
    p.etb_untap_lands               = params.value("etb_untap_lands", 0);
    p.is_land_aura                  = params.value("is_land_aura", false);
    p.land_aura_can_target_opponent = params.value("land_aura_can_target_opponent", false);
    p.land_aura_sets_island         = params.value("land_aura_sets_island", false);
    p.land_aura_extra_mana          = params.value("land_aura_extra_mana", 0);
    p.land_aura_grants_shroud       = params.value("land_aura_grants_shroud", false);
    p.land_aura_host_subtype        = params.value("land_aura_host_subtype", std::string());
    p.etb_modal_self_counters       = params.value("etb_modal_self_counters", 0);
    p.etb_modal_lifegain            = params.value("etb_modal_lifegain", 0);
    for (const std::string& c : params.value("land_aura_produces", json::array()))
    {
        p.land_aura_produces.push_back(ColorFromString(c));
    }
    // Global land-tap bonus (Vernal Bloom / Gauntlet of Power / Nissa's static) -- see CardParams.
    p.land_tap_bonus                = params.value("land_tap_bonus", 0);
    p.land_tap_bonus_subtype        = params.value("land_tap_bonus_subtype", std::string());
    p.land_tap_bonus_basic          = params.value("land_tap_bonus_basic", false);
    p.land_tap_bonus_same_color     = params.value("land_tap_bonus_same_color", false);
    p.land_tap_bonus_you_only       = params.value("land_tap_bonus_you_only", false);
    p.land_tap_bonus_same_as_land   = params.value("land_tap_bonus_same_as_land", false);
    for (const std::string& c : params.value("land_tap_bonus_produces", json::array()))
    {
        p.land_tap_bonus_produces.push_back(ColorFromString(c));
    }
    p.chosen_color_pump_power       = params.value("chosen_color_pump_power", 0);
    p.chosen_color_pump_tough       = params.value("chosen_color_pump_tough", 0);
    if (params.contains("blink_cost"))
        p.blink_cost = ManaCostFromString(params["blink_cost"].get<std::string>());
    p.blink_returns_tapped          = params.value("blink_returns_tapped", false);
    p.blink_own_only                = params.value("blink_own_only", false);
    p.etb_blink_permanent           = params.value("etb_blink_permanent", false);
    p.etb_treasurify_each_player    = params.value("etb_treasurify_each_player", false);
    p.etb_each_player_sacrifice_creature = params.value("etb_each_player_sacrifice_creature", false);
    p.reduces_creature_activation   = params.value("reduces_creature_activation", 0);
    p.reduces_cycling_activation    = params.value("reduces_cycling_activation", 0);
    p.cycle_trigger_damage_each_opponent =
        params.value("cycle_trigger_damage_each_opponent", 0);
    // Unpredictable Cyclone onboarding (2026-10-26): parsed for CycloneProvider's routing signature;
    // phase 2 wired cast_trigger_extra_turns; phase 3 wires the replacement + the watcher.
    p.cycle_draw_exile_shared_type_freecast = params.value("cycle_draw_exile_shared_type_freecast", false);
    p.cast_trigger_extra_turns              = params.value("cast_trigger_extra_turns", 0);
    p.cast_trigger_draw                     = params.value("cast_trigger_draw", 0);   // Kozilek, Butcher of Truth
    p.extra_turns_on_resolve                 = params.value("extra_turns_on_resolve", 0);
    p.champion_merfolk = params.value("champion_merfolk", false);
    p.combat_damage_sac_merfolk_extra_turn =
        params.value("combat_damage_sac_merfolk_extra_turn", false);
    if (params.contains("awaken_cost"))
    { p.awaken_cost = ManaCostFromString(params["awaken_cost"].get<std::string>()); }
    p.awaken_counters                        = params.value("awaken_counters", 0);
    p.expropriate_vote                       = params.value("expropriate_vote", false);
    p.buyback_sacrifice_islands              = params.value("buyback_sacrifice_islands", 0);
    if (params.contains("buyback_cost"))
    { p.buyback_cost = ManaCostFromString(params["buyback_cost"].get<std::string>()); }
    p.reduces_buyback_generic = params.value("reduces_buyback_generic", 0);
    p.bounce_target_permanent = params.value("bounce_target_permanent", false);
    p.counter_target_spell_mv_x = params.value("counter_target_spell_mv_x", false);
    p.anvil_imprint_nonland = params.value("anvil_imprint_nonland", false);
    p.anvil_spell_discount = params.value("anvil_spell_discount", 0);
    if (params.contains("miracle_cost"))
    { p.miracle_cost = ManaCostFromString(params["miracle_cost"].get<std::string>()); }
    p.lens_imprint_land = params.value("lens_imprint_land", false);
    p.tap_mana_doubler  = params.value("tap_mana_doubler", false);
    p.scepter_imprint_instant = params.value("scepter_imprint_instant", false);
    if (params.contains("scepter_cast_cost"))
    { p.scepter_cast_cost = ManaCostFromString(params["scepter_cast_cost"].get<std::string>()); }
    p.cipher = params.value("cipher", false);
    p.copy_token_target_artifact_creature = params.value("copy_token_target_artifact_creature", false);
    p.tap_freeze_opponent_creature = params.value("tap_freeze_opponent_creature", false);
    p.instant_sorcery_cast_count_damage = params.value("instant_sorcery_cast_count_damage", false);
    p.cast_lifegain_per_spell_this_turn = params.value("cast_lifegain_per_spell_this_turn", false);
    p.pay_life_damage = params.value("pay_life_damage", 0);
    p.hideaway_count = params.value("hideaway_count", 0);
    if (params.contains("hideaway_play_cost"))
    { p.hideaway_play_cost = ManaCostFromString(params["hideaway_play_cost"].get<std::string>()); }
    p.hideaway_play_min_total_power = params.value("hideaway_play_min_total_power", 0);
    p.horn_draw_on_land_play = params.value("horn_draw_on_land_play", false);
    p.mine_extra_draw = params.value("mine_extra_draw", false);
    p.cycle_or_discard_trigger_scry         = params.value("cycle_or_discard_trigger_scry", 0);
    // Phase 2 (2026-10-27): the Eldrazi.
    p.cast_trigger_exile_target_permanents  = params.value("cast_trigger_exile_target_permanents", 0);
    p.attack_exile_defender_top             = params.value("attack_exile_defender_top", 0);
    p.cast_trigger_destroy_target_permanents = params.value("cast_trigger_destroy_target_permanents", 0);
    p.annihilator                           = params.value("annihilator", 0);
    p.put_into_graveyard_shuffles_graveyard = params.value("put_into_graveyard_shuffles_graveyard", false);
    p.cost_less_per_cycle_or_discard = params.value("cost_less_per_cycle_or_discard", 0);
    p.delve                          = params.value("delve", false);
    p.dig_look                       = params.value("dig_look", 0);
    p.dig_take                       = params.value("dig_take", 0);
    p.dig_take_colorless             = params.value("dig_take_colorless", false);
    p.dig_take_optional              = params.value("dig_take_optional", false);
    p.reanimate_creature_max_mv      = params.value("reanimate_creature_max_mv", 0);
    if (params.contains("other_creature_etb_counter_cost"))
        p.other_creature_etb_counter_cost =
            ManaCostFromString(params["other_creature_etb_counter_cost"].get<std::string>());
    p.other_creature_etb_counters   = params.value("other_creature_etb_counters", 0);
    p.other_creature_etb_counter_subtype =
        params.value("other_creature_etb_counter_subtype", std::string{});
    p.other_creature_etb_counters_subtype =
        params.value("other_creature_etb_counters_subtype", 0);
    if (params.contains("tap_damage_cost"))
        p.tap_damage_cost = ManaCostFromString(params["tap_damage_cost"].get<std::string>());
    p.tap_damage_each_opponent      = params.value("tap_damage_each_opponent", 0);
    if (params.contains("tap_draw_cost"))
        p.tap_draw_cost = ManaCostFromString(params["tap_draw_cost"].get<std::string>());
    if (params.contains("drain_cost"))
        p.drain_cost = ManaCostFromString(params["drain_cost"].get<std::string>());
    p.drain_amount                  = params.value("drain_amount", 0);
    p.drain_self_gain               = params.value("drain_self_gain", 0);
    p.drain_each_opponent           = params.value("drain_each_opponent", false);
    if (params.contains("exile_opponent_top_cost"))
        p.exile_opponent_top_cost = ManaCostFromString(params["exile_opponent_top_cost"].get<std::string>());
    p.exile_opponent_top_may_bounce_on_land =
        params.value("exile_opponent_top_may_bounce_on_land", false);
    p.draw_target_player            = params.value("draw_target_player", false);
    p.tap_draw_cost_less_per_rad    = params.value("tap_draw_cost_less_per_rad", false);
    p.tap_draw_then_discard         = params.value("tap_draw_then_discard", false);
    p.tap_draw_count                = params.value("tap_draw_count", 1);
    p.tap_post_draw_discard         = params.value("tap_post_draw_discard", 0);
    if (params.contains("threshold_loot_cost"))
        p.threshold_loot_cost = ManaCostFromString(params["threshold_loot_cost"].get<std::string>());
    p.etb_optional_tapped_rad       = params.value("etb_optional_tapped_rad", 0);
    if (params.contains("tap_investigate_cost"))
        p.tap_investigate_cost = ManaCostFromString(params["tap_investigate_cost"].get<std::string>());
    if (params.contains("sac_draw_cost"))
        p.sac_draw_cost = ManaCostFromString(params["sac_draw_cost"].get<std::string>());

    // Blighted Steppe: "{3}{W}, {T}, Sacrifice this land: You gain 2 life for each creature you
    // control." The cost's presence arms PermAbilityMode::SacLifePerCreature.
    if (params.contains("sac_lifegain_per_creature_cost"))
        p.sac_lifegain_per_creature_cost =
            ManaCostFromString(params["sac_lifegain_per_creature_cost"].get<std::string>());
    p.sac_lifegain_per_creature = params.value("sac_lifegain_per_creature", 0);

    // Wellwisher: "{T}: You gain 1 life for each Elf on the battlefield." The SUBTYPE arms the mode
    // and the cost is DERIVED, because the enumeration tables are keyed on an optional<ManaCost>:
    // an absent "tap_lifegain_cost" key means "{T} and nothing else", which is an all-zero ManaCost,
    // NOT nullopt. Leaving it nullopt would arm the params and enumerate nothing -- a card that
    // compiles, loads and silently has no ability. Every other card keeps nullopt (byte-identical).
    p.tap_lifegain_per_subtype = params.value("tap_lifegain_per_subtype", std::string{});
    p.tap_lifegain_count_all   = params.value("tap_lifegain_count_all", false);
    p.tap_lifegain_flat        = params.value("tap_lifegain_flat", 0);   // Staff of Domination
    p.tap_lifegain_sacrifice_self = params.value("tap_lifegain_sacrifice_self", false);
    if (!p.tap_lifegain_per_subtype.empty() || p.tap_lifegain_flat > 0)
    {
        p.tap_lifegain_cost =
            ManaCostFromString(params.value("tap_lifegain_cost", std::string{}));
    }

    // ---- Soldiers (2026-10-04) -- see CardParams for each field's oracle clause.
    p.etb_each_other_own_creature_counters = params.value("etb_each_other_own_creature_counters", 0);
    for (const std::string& s : params.value("etb_counters_subtypes", json::array()))
        p.etb_counters_subtypes.push_back(s);
    // Vampire Socialite (Vampires 2026-10-18) -- see CardParams.
    p.etb_each_other_own_creature_counters_if_opp_lost_life =
        params.value("etb_each_other_own_creature_counters_if_opp_lost_life", 0);
    p.opp_lost_life_other_enters_counters = params.value("opp_lost_life_other_enters_counters", 0);
    p.opp_lost_life_other_enters_subtype  =
        params.value("opp_lost_life_other_enters_subtype", std::string());
    p.noncreature_spell_tax = params.value("noncreature_spell_tax", 0);
    for (const std::string& s : params.value("etb_untap_control_subtypes", json::array()))
        p.etb_untap_control_subtypes.push_back(s);
    p.team_pump_taps_source = params.value("team_pump_taps_source", false);
    p.team_pump_tough       = params.value("team_pump_tough", 0);
    // Walls (2026-12-01) -- see CardParams.
    p.own_creatures_toughness_damage = params.value("own_creatures_toughness_damage", false);
    p.own_defenders_toughness_damage = params.value("own_defenders_toughness_damage", false);
    p.defenders_can_attack           = params.value("defenders_can_attack", false);
    p.attack_requires_other_power    = params.value("attack_requires_other_power", 0);
    p.cast_creature_enter_tutor_same_total_pt = params.value("cast_creature_enter_tutor_same_total_pt", false);
    p.etb_sacrifice_unless_sac_total_power    = params.value("etb_sacrifice_unless_sac_total_power", 0);
    p.dies_exile_target_permanent             = params.value("dies_exile_target_permanent", 0);
    p.etb_exile_target_permanent              = params.value("etb_exile_target_permanent", 0);
    p.etb_choose_card_type_protection         = params.value("etb_choose_card_type_protection", false);
    if (params.contains("defender_attack_grant_cost"))
        p.defender_attack_grant_cost = ManaCostFromString(params["defender_attack_grant_cost"].get<std::string>());
    for (const std::string& k : params.value("enters_watch_keywords", json::array()))
        p.enters_watch_keywords.push_back(static_cast<int>(KeywordFromString(k)));
    if (params.contains("mana_per_creature_keyword"))
        p.mana_per_creature_keyword =
            static_cast<int>(KeywordFromString(params["mana_per_creature_keyword"].get<std::string>()));
    p.tap_exchange_life_toughness    = params.value("tap_exchange_life_toughness", false);
    if (p.tap_exchange_life_toughness)
        p.tap_exchange_life_toughness_cost = ManaCostFromString(std::string{});   // {T} is the whole cost
    p.attack_with_n_threshold       = params.value("attack_with_n_threshold", 0);
    p.attack_with_n_subtype         = params.value("attack_with_n_subtype", std::string{});
    p.attack_with_n_team_pump_power = params.value("attack_with_n_team_pump_power", 0);
    p.attack_with_n_team_pump_tough = params.value("attack_with_n_team_pump_tough", 0);
    p.pay_token_self_counters = params.value("pay_token_self_counters", 0);
    if (params.contains("activated_dig_cost"))
        p.activated_dig_cost = ManaCostFromString(params["activated_dig_cost"].get<std::string>());
    p.activated_dig_count  = params.value("activated_dig_count", 0);
    for (const std::string& s : params.value("activated_dig_types", json::array()))
        p.activated_dig_types.push_back(s);
    p.activated_dig_max_mv = params.value("activated_dig_max_mv", -1);
    p.lord_min_controlled_matching = params.value("lord_min_controlled_matching", 0);
    p.etb_choose_keyword_count     = params.value("etb_choose_keyword_count", 0);
    for (const std::string& s : params.value("etb_choose_keyword_menu", json::array()))
        p.etb_choose_keyword_menu.push_back(s);
    for (const std::string& s : params.value("keyword_grant_subtypes", json::array()))
        p.keyword_grant_subtypes.push_back(s);
    p.daybound_back_name    = params.value("daybound_back_name", std::string{});
    p.nightbound_front_name = params.value("nightbound_front_name", std::string{});
    p.etb_or_transform_exile_opp_creature_until_leaves =
        params.value("etb_or_transform_exile_opp_creature_until_leaves", false);
    p.etb_exile_opp_nonland_nontoken_max_mv =
        params.value("etb_exile_opp_nonland_nontoken_max_mv", -1);
    p.ltb_exiled_owner_illusion_token = params.value("ltb_exiled_owner_illusion_token", false);

    // ---- Vampires A2 (2026-10-18) -- see CardParams for each field's oracle clause.
    p.sac_outlet_discard_cost        = params.value("sac_outlet_discard_cost", 0);
    p.activate_only_if_opp_lost_life = params.value("activate_only_if_opp_lost_life", false);
    p.discard_team_pump_power        = params.value("discard_team_pump_power", 0);
    p.discard_team_pump_toughness    = params.value("discard_team_pump_toughness", 0);
    for (const std::string& s : params.value("discard_team_pump_subtypes", json::array()))
        p.discard_team_pump_subtypes.push_back(s);
    p.activate_once_each_turn        = params.value("activate_once_each_turn", false);
    p.activate_only_if_attacked_this_turn = params.value("activate_only_if_attacked_this_turn", false);
    if (params.contains("tap_blood_cost"))
        p.tap_blood_cost = ManaCostFromString(params["tap_blood_cost"].get<std::string>());
    p.tap_blood_cost_less_per_subtype = params.value("tap_blood_cost_less_per_subtype", std::string{});
    if (params.contains("blood_draw_cost"))
        p.blood_draw_cost = ManaCostFromString(params["blood_draw_cost"].get<std::string>());
    // Kessig Wolf Run (2026-10-22) -- see CardParams::tap_target_pump_cost.
    if (params.contains("tap_target_pump_cost"))
        p.tap_target_pump_cost = ManaCostFromString(params["tap_target_pump_cost"].get<std::string>());
    if (params.contains("target_pump_cost"))
        p.target_pump_cost = ManaCostFromString(params["target_pump_cost"].get<std::string>());
    p.target_pump_excludes_self      = params.value("target_pump_excludes_self", false);
    p.tap_target_pump_power          = params.value("tap_target_pump_power", 0);
    p.tap_target_pump_tough          = params.value("tap_target_pump_tough", 0);
    p.tap_target_pump_grants_trample = params.value("tap_target_pump_grants_trample", false);
    p.tap_target_pump_requires_subtype = params.value("tap_target_pump_requires_subtype", std::string());
    p.tap_target_pump_power_per_subtype = params.value("tap_target_pump_power_per_subtype", std::string());
    p.tap_target_pump_grants_unblockable = params.value("tap_target_pump_grants_unblockable", false);
    p.tap_target_pump_targets_land = params.value("tap_target_pump_targets_land", false);
    p.tap_target_pump_taps_target_land = params.value("tap_target_pump_taps_target_land", false);
    p.tap_target_pump_sets_island = params.value("tap_target_pump_sets_island", false);
    // Contested Cliffs (Beasts B) -- see CardParams::tap_fight_cost.
    if (params.contains("tap_fight_cost"))
        p.tap_fight_cost = ManaCostFromString(params["tap_fight_cost"].get<std::string>());
    p.tap_fight_requires_subtype = params.value("tap_fight_requires_subtype", std::string());
    if (params.contains("tap_tutor_put_cost"))
        p.tap_tutor_put_cost = ManaCostFromString(params["tap_tutor_put_cost"].get<std::string>());
    p.tap_tutor_put_return_self      = params.value("tap_tutor_put_return_self", false);
    p.tap_tutor_put_to_hand          = params.value("tap_tutor_put_to_hand", false);   // Eye of Ugin
    p.alt_win_distinct_named_subtype = params.value("alt_win_distinct_named_subtype", std::string{});
    p.alt_win_distinct_named_count   = params.value("alt_win_distinct_named_count", 0);
    p.all_nonbasic_land_types        = params.value("all_nonbasic_land_types", false);
    p.lands_you_control_all_basic_types = params.value("lands_you_control_all_basic_types", false);
    p.each_land_gains_basic_type     = params.value("each_land_gains_basic_type", std::string{});
    if (!p.each_land_gains_basic_type.empty())
    {
        static const char* const kBasic[5] = { "Plains", "Island", "Swamp", "Mountain", "Forest" };
        for (int i = 0; i < 5; ++i)
        { if (p.each_land_gains_basic_type == kBasic[i]) { p.each_land_gains_basic_type_mask = 1 << i; } }
        if (p.each_land_gains_basic_type_mask == 0)
        { throw std::runtime_error("each_land_gains_basic_type must be a basic land type: " + p.each_land_gains_basic_type); }
    }
    p.nonland_permanents_you_control_all_colors = params.value("nonland_permanents_you_control_all_colors", false);
    p.begin_game_on_battlefield_from_opening_hand = params.value("begin_game_on_battlefield_from_opening_hand", false);
    p.per_land_type_opp_loses_life         = params.value("per_land_type_opp_loses_life", 0);
    p.per_land_type_opp_loses_life_subtype = params.value("per_land_type_opp_loses_life_subtype", std::string());
    p.per_land_type_damage_target_creature_subtype =
        params.value("per_land_type_damage_target_creature_subtype", std::string());
    p.per_land_type_tokens_subtype   = params.value("per_land_type_tokens_subtype", std::string());
    p.per_land_type_token_name       = params.value("per_land_type_token_name", std::string());
    p.per_land_type_token_power      = params.value("per_land_type_token_power", 1);
    p.per_land_type_token_toughness  = params.value("per_land_type_token_toughness", 1);
    p.per_land_type_token_color      = params.value("per_land_type_token_color", std::string());
    p.per_land_type_gain_life        = params.value("per_land_type_gain_life", 0);
    p.per_land_type_gain_life_subtype = params.value("per_land_type_gain_life_subtype", std::string());
    p.per_land_type_loot_subtype     = params.value("per_land_type_loot_subtype", std::string());
    p.discard_target_player_per_land_subtype =
        params.value("discard_target_player_per_land_subtype", std::string());
    p.each_player_keeps_one_land_per_basic_type = params.value("each_player_keeps_one_land_per_basic_type", false);
    p.tutor_exile_may_cast_free = params.value("tutor_exile_may_cast_free", false);
    p.tutor_max_mv_is_converge  = params.value("tutor_max_mv_is_converge", false);
    if ((p.per_land_type_opp_loses_life > 0) != !p.per_land_type_opp_loses_life_subtype.empty()
        || (p.per_land_type_gain_life > 0) != !p.per_land_type_gain_life_subtype.empty())
    { throw std::runtime_error("per_land_type_*: an amount needs its _subtype and vice versa"); }
    p.etb_tap_subtype_draw           = params.value("etb_tap_subtype_draw", std::string{});
    p.damage_all_creatures_x_per_subtype = params.value("damage_all_creatures_x_per_subtype", std::string{});
    p.tutor_land_enters_tapped       = params.value("tutor_land_enters_tapped", false);
    // Maze's End I2: the land-entry pipeline (see CardDatabase.h).
    p.gates_enter_untapped              = params.value("gates_enter_untapped", false);
    p.mana_colors_of_controlled_subtype = params.value("mana_colors_of_controlled_subtype", std::string{});
    p.untap_own_permanent_entering_tapped = params.value("untap_own_permanent_entering_tapped", false);
    // Maze's End I3: the land-drop engines (see CardDatabase.h).
    p.static_extra_land_drops                  = params.value("static_extra_land_drops", 0);
    // Blood Sun step 4: Fastbond's unlimited drops ARE kUnlimitedDrops static drops per copy (see CardDatabase.h).
    p.unlimited_land_plays                     = params.value("unlimited_land_plays", false);
    if (p.unlimited_land_plays) { p.static_extra_land_drops += kUnlimitedDrops; }
    p.land_play_damage_after_first             = params.value("land_play_damage_after_first", 0);
    p.lose_life_on_resolve                     = params.value("lose_life_on_resolve", 0);
    p.look_top_target_player_exile_reorder     = params.value("look_top_target_player_exile_reorder", 0);
    p.opponent_land_play_put_land_from_hand    = params.value("opponent_land_play_put_land_from_hand", false);
    p.endstep_may_dump_hand_lands_discard_hand = params.value("endstep_may_dump_hand_lands_discard_hand", false);
    if (params.contains("etb_sacrifice_unless_pay"))
        p.etb_sacrifice_unless_pay = ManaCostFromString(params["etb_sacrifice_unless_pay"].get<std::string>());
    p.chosen_color_adds_basic_land_type = params.value("chosen_color_adds_basic_land_type", false);
    if (params.contains("etb_choose_color_fixed"))
    {
        const Color fixed = ColorFromString(params["etb_choose_color_fixed"].get<std::string>());
        p.etb_choose_color_fixed = static_cast<int>(fixed);
        for (Color c : p.produces) { if (c != fixed) { p.etb_choose_color_menu.push_back(c); } }
    }
    p.tutor_nonland_to_hand          = params.value("tutor_nonland_to_hand", false);
    p.modal_exile_target_artifact_enchantment =
        params.value("modal_exile_target_artifact_enchantment", false);
    p.haste_if_opp_life_at_most      = params.value("haste_if_opp_life_at_most", 0);
    p.landfall_return_self_from_gy   = params.value("landfall_return_self_from_gy", false);
    // Maze's End I4: the utility Gates (see CardDatabase.h).
    if (params.contains("tap_treasure_cost"))
        p.tap_treasure_cost = ManaCostFromString(params["tap_treasure_cost"].get<std::string>());
    p.tap_treasure_tap_other_subtype    = params.value("tap_treasure_tap_other_subtype", std::string{});
    p.mana_per_other_controlled_subtype = params.value("mana_per_other_controlled_subtype", std::string{});
    p.mana_per_devotion                 = params.value("mana_per_devotion", false);
    p.tap_target_pump_per_subtype_both  = params.value("tap_target_pump_per_subtype_both", std::string{});
    if (params.contains("hand_put_self_cost"))
        p.hand_put_self_cost = ManaCostFromString(params["hand_put_self_cost"].get<std::string>());

    // ---- Vampires A1 (2026-10-18): madness + Asylum Visitor -- see CardParams.
    if (params.contains("madness_cost"))
        p.madness_cost = ManaCostFromString(params["madness_cost"].get<std::string>());
    p.grants_madness_creature_subtype = params.value("grants_madness_creature_subtype", std::string{});
    p.hellbent_upkeep_draw        = params.value("hellbent_upkeep_draw", 0);
    p.hellbent_upkeep_life_loss   = params.value("hellbent_upkeep_life_loss", 0);
    p.hellbent_upkeep_each_player = params.value("hellbent_upkeep_each_player", false);
    p.upkeep_draw                 = params.value("upkeep_draw", 0);
    p.upkeep_life_loss            = params.value("upkeep_life_loss", 0);
    p.opponent_discard_plus_counters       = params.value("opponent_discard_plus_counters", 0);
    p.kicked_etb_opponent_discards_random  = params.value("kicked_etb_opponent_discards_random", 0);
    p.discard_target_player_random         = params.value("discard_target_player_random", 0);
    p.discard_target_player_chosen_nonland = params.value("discard_target_player_chosen_nonland", 0);
    p.keranos_first_draw       = params.value("keranos_first_draw", false);
    p.mogis_opponent_upkeep    = params.value("mogis_opponent_upkeep", false);
    p.enchant_player                    = params.value("enchant_player", false);
    p.enchanted_upkeep_damage           = params.value("enchanted_upkeep_damage", 0);
    p.enchanted_upkeep_damage_per_curse = params.value("enchanted_upkeep_damage_per_curse", false);
    p.enchanted_player_damage_multiplier = params.value("enchanted_player_damage_multiplier", 1);
    p.upkeep_curse_tutor                = params.value("upkeep_curse_tutor", false);
    p.enchanted_upkeep_sac_creature_or_lose_life = params.value("enchanted_upkeep_sac_creature_or_lose_life", 0);
    p.enchanted_draw_life_drain         = params.value("enchanted_draw_life_drain", 0);
    if ((p.enchanted_player_damage_multiplier != 1 || p.upkeep_curse_tutor
         || p.enchanted_upkeep_sac_creature_or_lose_life > 0 || p.enchanted_draw_life_drain > 0) && !p.enchant_player)
    { throw std::runtime_error("cards.json: enchanted_player_damage_multiplier / upkeep_curse_tutor / "
                               "enchanted_upkeep_sac_creature_or_lose_life / enchanted_draw_life_drain need enchant_player"); }
    p.enchanted_creatures_power         = params.value("enchanted_creatures_power", 0);
    p.enchanted_creatures_toughness     = params.value("enchanted_creatures_toughness", 0);
    if (p.enchant_player && p.is_aura)
    { throw std::runtime_error("cards.json: enchant_player and is_aura are mutually exclusive (a player Aura has no host)"); }
    p.klothys_first_main      = params.value("klothys_first_main", false);
    p.ephara_upkeep_draw      = params.value("ephara_upkeep_draw", false);

    // ---- Shrines (2026-12-27) -- see CardDatabase.h -------------------------------------------------
    p.upkeep_shrine_damage       = params.value("upkeep_shrine_damage", 0);
    p.upkeep_shrine_discard      = params.value("upkeep_shrine_discard", 0);
    p.upkeep_shrine_tokens       = params.value("upkeep_shrine_tokens", 0);
    p.upkeep_shrine_life         = params.value("upkeep_shrine_life", 0);
    p.upkeep_shrine_tutor        = params.value("upkeep_shrine_tutor", false);
    p.shrine_trigger_doubler_min = params.value("shrine_trigger_doubler_min", 0);
    p.extra_upkeep_after_first   = params.value("extra_upkeep_after_first", false);
    p.first_main_shrine_mana     = params.value("first_main_shrine_mana", false);
    p.first_main_shrine_loot     = params.value("first_main_shrine_loot", false);
    p.first_main_shrine_drain    = params.value("first_main_shrine_drain", false);
    p.phase_mana_source          = params.value("phase_mana_source", false);
    p.mana_per_own_enchantment   = params.value("mana_per_own_enchantment", false);
    if (params.contains("discard_damage_cost"))
    { p.discard_damage_cost = ManaCostFromString(params["discard_damage_cost"].get<std::string>()); }
    for (const std::string& s : params.value("discard_damage_types", json::array()))
    { p.discard_damage_types.push_back(s); }
    for (const std::string& s : params.value("discard_damage_subtypes", json::array()))
    { p.discard_damage_subtypes.push_back(s); }
    p.discard_damage_per_own_subtype = params.value("discard_damage_per_own_subtype", std::string{});
    p.inert_abilities_reviewed       = params.value("inert_abilities_reviewed", false);

    // ---- Vampires B (2026-10-18): Captivating Vampire's steal + Bloodline Keeper's transform -- see
    // CardParams for each field's oracle clause.
    p.steal_tap_count    = params.value("steal_tap_count", 0);
    p.steal_tap_subtype  = params.value("steal_tap_subtype", std::string{});
    p.tap_subtype_cost_count   = params.value("tap_subtype_cost_count", 0);          // Ancestor's Prophet
    p.tap_subtype_cost_subtype = params.value("tap_subtype_cost_subtype", std::string{});
    p.tap_subtype_lifegain     = params.value("tap_subtype_lifegain", 0);
    // Westvale Abbey's transform (Clerics E; PermAbilityMode::TapSacTransform).
    if (params.contains("tap_sac_transform_cost"))
        p.tap_sac_transform_cost = ManaCostFromString(params["tap_sac_transform_cost"].get<std::string>());
    p.tap_sac_transform_count     = params.value("tap_sac_transform_count", 0);
    p.tap_sac_transform_back_name = params.value("tap_sac_transform_back_name", std::string{});
    p.tap_sac_transform_untap     = params.value("tap_sac_transform_untap", false);
    p.steal_adds_subtype = params.value("steal_adds_subtype", std::string{});
    p.transform_back_name  = params.value("transform_back_name", std::string{});
    p.transform_front_name = params.value("transform_front_name", std::string{});
    if (params.contains("transform_cost"))
        p.transform_cost = ManaCostFromString(params["transform_cost"].get<std::string>());
    p.transform_min_controlled_subtype = params.value("transform_min_controlled_subtype", std::string{});
    p.transform_min_controlled_count   = params.value("transform_min_controlled_count", 0);
    // Donate control-exchange cluster (2026-12-09).
    p.cant_win_opponents_cant_lose = params.value("cant_win_opponents_cant_lose", false);
    p.donate_own_permanent         = params.value("donate_own_permanent", false);
    if (params.contains("cumulative_upkeep_cost"))
        p.cumulative_upkeep_cost = ManaCostFromString(params["cumulative_upkeep_cost"].get<std::string>());
    p.cumulative_upkeep_add_red = params.value("cumulative_upkeep_add_red", 0);
    p.ltb_controller_loses_life            = params.value("ltb_controller_loses_life", 0);
    p.upkeep_exchange_control_nonland      = params.value("upkeep_exchange_control_nonland", false);
    p.spell_each_player_sacrifice_creature = params.value("spell_each_player_sacrifice_creature", false);

    // Shades cluster (2026-12-14): extort, Exsanguinate, Increasing Ambition, In Garruk's Wake.
    p.extort                              = params.value("extort", 0);
    p.x_drain_each_opponent               = params.value("x_drain_each_opponent", false);
    p.x_drain_multiplier                  = params.value("x_drain_multiplier", 1);
    for (const std::string& m : params.value("exile_all_modes", std::vector<std::string>{})) { p.exile_all_modes.push_back(m); }
    p.exile_all_modes_min                 = params.value("exile_all_modes_min", 1);
    p.exile_all_modes_max                 = params.value("exile_all_modes_max", 1);
    p.tutor_count_from_graveyard          = params.value("tutor_count_from_graveyard", 0);
    p.destroy_opp_creatures_planeswalkers = params.value("destroy_opp_creatures_planeswalkers", false);

    // Curses land wipes (2026-12-24, int-b): Jokulhaups, Wildfire.
    p.destroy_all_artifacts_creatures_lands = params.value("destroy_all_artifacts_creatures_lands", false);
    p.each_player_sacrifices_lands          = params.value("each_player_sacrifices_lands", 0);
    return p;
}
