// prunes-ee (logs/duel/prunes-ee.md): the duel card-roles table (task A), the Parallax Wave own-turn windows (task B,
// MTG_EE_WAVE_WINDOWS, DEFAULT OFF) and the Enchanted Evening cast-order V2 draft (task C, MTG_EE_CAST_V2, DEFAULT OFF).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/CardRoles.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
const CardDefinition& PeDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

void PePut(GameState& s, const std::string& name, int number, int controller, bool tapped = false, bool sick = false)
{
    Permanent p;
    p.card = PeDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    p.entered_this_turn = sick;
    if (PeDef(name).params.fading_counters > 0) { p.fade_counters = 4; }
    s.battlefield.push_back(p);
}

struct ArmScope
{
    heurarm::Arm saved = heurarm::t_arm;
    ArmScope(heurarm::Slot slot, int v) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmScope() { heurarm::t_arm = saved; }
};

// The MAIN-zone card names of a deck's .cod (the sideboard is not played).
std::vector<std::string> MainZone(const std::string& deck)
{
    std::ifstream f(ResolveHeuristicDefaultsPath("decks/" + deck + "/" + deck + ".cod"));
    REQUIRE_MESSAGE(f.good(), "deck not found: ", deck);
    std::stringstream ss;
    ss << f.rdbuf();
    std::string t = ss.str();
    const std::size_t side = t.find("<zone name=\"side\">");
    if (side != std::string::npos) { t.resize(side); }
    std::vector<std::string> out;
    const std::regex re("<card [^>]*name=\"([^\"]*)\"");
    for (std::sregex_iterator it(t.begin(), t.end(), re), end; it != end; ++it)
    {
        std::string n = (*it)[1].str();
        for (std::size_t p; (p = n.find("&apos;")) != std::string::npos;) { n.replace(p, 6, "'"); }
        out.push_back(n);
    }
    return out;
}

const char* const kSmallSet[] = { "Enchanted Evening", "Stompy Surprise", "Merfolk", "Unpredictable Cyclone",
                                  "Midrange Burn" };

std::set<int> AsSet(const std::vector<int>& v) { return std::set<int>(v.begin(), v.end()); }
}  // namespace

TEST_CASE("prunes-ee A: the duel card-roles table loads and classifies every small-set card")
{
    const duelroles::LoadInfo& info = duelroles::Info();
    INFO("roles file: " << info.path);
    REQUIRE(info.error.empty());
    CHECK(info.cards > 0);
    for (const char* deck : kSmallSet)
    {
        for (const std::string& n : MainZone(deck))
        {
            INFO(deck << ": " << n);
            CHECK(duelroles::Find(n) != nullptr);
            CHECK(CardDatabase::Instance().Lookup(n) != nullptr);
        }
    }
    CHECK(duelroles::Find("Lord of Atlantis (opp)") == duelroles::Find("Lord of Atlantis"));   // a projection's name
    CHECK(duelroles::Find("No Such Card") == nullptr);                                          // unclassified
}

TEST_CASE("prunes-ee A: the team-benefit class (the USER's Parallax Wave early-removal exception)")
{
    auto benefits = [](const char* n)
    {
        const duelroles::CardRole* r = duelroles::Find(n);
        REQUIRE_MESSAGE(r != nullptr, n);
        return duelroles::BenefitsOtherCreatures(*r);
    };
    // lords, team mana, an others-ETB watcher, a cost reducer / free deployer
    CHECK(benefits("Lord of Atlantis"));
    CHECK(benefits("Master of the Pearl Trident"));
    CHECK(benefits("Merfolk Mistbinder"));
    CHECK(benefits("Vodalian Hexcatcher"));
    CHECK(benefits("Elvish Archdruid"));
    CHECK(benefits("Priest of Titania"));
    CHECK(benefits("Vaultborn Tyrant"));
    CHECK(benefits("Aether Vial"));
    CHECK(benefits("World War Hulk"));
    // a one-shot ETB pump is not (it has resolved; a temporary exile re-triggers it), nor a plain creature
    CHECK_FALSE(benefits("Craterhoof Behemoth"));
    CHECK_FALSE(benefits("Llanowar Elves"));
    CHECK_FALSE(benefits("Silvergill Adept"));
    CHECK_FALSE(benefits("Curator of Mysteries"));
    CHECK_FALSE(benefits("Monastery Swiftspear"));
    // blink facts
    CHECK(duelroles::Find("Silvergill Adept")->etb_retrigger_helps_controller);
    CHECK(duelroles::Find("Terastodon")->etb_retrigger_helps_controller);
    CHECK(duelroles::Find("Oblivion Ring")->etb_retrigger_helps_controller);
    CHECK_FALSE(duelroles::Find("Llanowar Elves")->etb_retrigger_helps_controller);
    // punisher / exposure pairs
    CHECK(duelroles::Find("Spreading Seas")->Punishes(duelroles::kForestHostAura));
    CHECK(duelroles::Find("Utopia Sprawl")->Exposes(duelroles::kForestHostAura));
    CHECK(duelroles::Find("Price of Progress")->Punishes(duelroles::kNonbasicLand));
    CHECK(duelroles::Find("Temple Garden")->Exposes(duelroles::kNonbasicLand));
    CHECK(duelroles::Find("Cosi's Trickster")->Punishes(duelroles::kLibraryShuffle));
    CHECK(duelroles::Find("Wooded Foothills")->Exposes(duelroles::kLibraryShuffle));
    CHECK(duelroles::Find("Sterling Grove")->Punishes(duelroles::kTargetedRemoval));
    CHECK((duelroles::Find("Sterling Grove")->resists & duelroles::Bit(duelroles::kShroudOthers)) != 0);
    // lock pieces match the decks' own declarations (IsLockOrComboPiece: EE's three, Cyclone's one)
    for (const char* n : { "Opalescence", "Enchanted Evening", "Parallax Wave", "Unpredictable Cyclone" })
    { CHECK_MESSAGE(duelroles::Find(n)->lock_piece, n); }
}

TEST_CASE("prunes-ee A: the reader rejects an unknown vocabulary token (fail safe: the whole table is empty)")
{
    std::vector<duelroles::CardRole> out;
    CHECK(duelroles::Parse(R"({"cards": {"X": {"roles": ["threat"], "value": 2}}})", out).empty());
    REQUIRE(out.size() == 1);
    CHECK(out[0].Has(duelroles::kThreat));
    CHECK_FALSE(duelroles::Parse(R"({"cards": {"X": {"roles": ["thret"]}}})", out).empty());
    CHECK(out.empty());
    CHECK_FALSE(duelroles::Parse(R"({"cards": {"X": {"value": 7}}})", out).empty());
    CHECK_FALSE(duelroles::Parse(R"({"cards": {"X": {"interaction": [{"kind": "zap", "timing": "instant"}]}}})", out).empty());
    // the data file's own "vocabulary" block is exactly what the reader accepts (no drift between doc and reader)
    std::ifstream f(duelroles::Info().path);
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string text = ss.str();
    const std::size_t v0 = text.find("\"vocabulary\"");
    REQUIRE(v0 != std::string::npos);
    for (const char* list : { "roles", "benefits_others", "evasion", "patterns", "resists" })
    {
        const std::size_t a = text.find(std::string("\"") + list + "\": [", v0);
        REQUIRE_MESSAGE(a != std::string::npos, list);
        const std::size_t b = text.find(']', a);
        const std::string arr = text.substr(text.find('[', a), b - text.find('[', a) + 1);
        const char* field = std::string(list) == "patterns" ? "punishes" : list;
        const std::string doc = std::string(R"({"cards": {"X": {")") + field + "\": " + arr + "}}}";
        INFO(doc);
        CHECK(duelroles::Parse(doc, out).empty());
    }
}

TEST_CASE("prunes-ee B: MTG_EE_WAVE_WINDOWS -- our own main phase admits only team-benefit or pre-attack blockers")
{
    constexpr int kWave = 10, kOwnElf = 11, kLord = 50, kAdept = 51, kSpeaker = 52, kTide = 53;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PostCombatMain;
    s.step = Step::MainPhase;
    PePut(s, "Parallax Wave", kWave, 0);
    PePut(s, "Llanowar Elves", kOwnElf, 0);                 // a creature of ours that can attack (not sick)
    PePut(s, "Lord of Atlantis", kLord, 1);                 // a lord: the early-removal exception
    PePut(s, "Silvergill Adept", kAdept, 1);                // untapped: a blocker in main 1
    PePut(s, "Kumena's Speaker", kSpeaker, 1, /*tapped=*/true);   // tapped: never a blocker
    PePut(s, "Tide Shaper", kTide, 1);
    RefreshTypeStatics(s);
    const Permanent& wave = s.battlefield[0];
    std::vector<int> legal;
    for (int i = 1; i < static_cast<int>(s.battlefield.size()); ++i) { legal.push_back(i); }   // our elf too
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    auto num = [&](int i) { return s.battlefield[static_cast<std::size_t>(i)].card.m_number; };
    auto nums = [&](const std::vector<int>& idx)
    {
        std::set<int> out;
        for (int i : idx) { out.insert(num(i)); }
        return out;
    };
    const std::set<int> all{ kOwnElf, kLord, kAdept, kSpeaker, kTide };
    {
        ArmScope off(heurarm::EE_WAVE_WINDOWS, 0);   // the shipped default: nothing restricted
        CHECK(nums(prov.FadeExileCreatureTargets(s, 0, wave, legal)) == all);
    }
    ArmScope on(heurarm::EE_WAVE_WINDOWS, 1);
    // main 2: the lord, and our own target (untouched)
    CHECK(nums(prov.FadeExileCreatureTargets(s, 0, wave, legal)) == std::set<int>{ kOwnElf, kLord });
    // main 1 with an attacker of ours: every UNTAPPED opposing creature too (a blocker of the attack)
    s.phase = Phase::PreCombatMain;
    CHECK(nums(prov.FadeExileCreatureTargets(s, 0, wave, legal)) == std::set<int>{ kOwnElf, kLord, kAdept, kTide });
    // main 1 with no creature of ours able to attack (summoning sick): the main-2 answer
    s.battlefield[1].entered_this_turn = true;
    CHECK(nums(prov.FadeExileCreatureTargets(s, 0, wave, legal)) == std::set<int>{ kOwnElf, kLord });
    s.battlefield[1].entered_this_turn = false;
    // the opponent's turn: untouched (the WP10b menu owns those windows)
    s.active_player_index = 1;
    CHECK(nums(prov.FadeExileCreatureTargets(s, 0, wave, legal)) == all);
    s.active_player_index = 0;
    // a card the roles table does not classify is admitted (fail safe)
    GameState u = s;
    u.phase = Phase::PostCombatMain;
    PePut(u, "Diregraf Ghoul", 60, 1);
    RefreshTypeStatics(u);
    REQUIRE(duelroles::Find("Diregraf Ghoul") == nullptr);
    CHECK(EnchantedEveningDuel::WaveOwnTurnTargetAdmitted(u, 0, u.battlefield.back()));
    CHECK_FALSE(EnchantedEveningDuel::WaveOwnTurnTargetAdmitted(u, 0, u.battlefield[3]));   // Silvergill, main 2
    // an opposing mana creature is admitted in main 2 (mana denial for their next turn)
    PePut(u, "Elvish Mystic", 61, 1);
    RefreshTypeStatics(u);
    CHECK(EnchantedEveningDuel::WaveOwnTurnTargetAdmitted(u, 0, u.battlefield.back()));
}

TEST_CASE("prunes-ee C: MTG_EE_CAST_V2 -- Enchantress's Presence first, a full list, one item per position")
{
    // Every nonland card of the list has a position in both tables, and no two cards share one.
    auto check_full = []
    {
        std::set<int> used{ eecastorder::kGroveTutor / eecastorder::kStep, eecastorder::kWaveExile / eecastorder::kStep };
        std::set<std::string> seen;
        for (const std::string& n : MainZone("Enchanted Evening"))
        {
            if (PeDef(n).card.IsLand() || !seen.insert(n).second) { continue; }
            const int pos = eecastorder::DraftPosition(n);
            INFO(n);
            CHECK(pos >= 2);
            CHECK(used.insert(pos).second);
        }
        CHECK(seen.size() == 12);
    };
    {
        ArmScope off(heurarm::EE_CAST_V2, 0);   // the shipped (USER-adopted 12-22) draft, unchanged
        CHECK(eecastorder::DraftPosition("Idyllic Tutor") == 2);
        CHECK(eecastorder::DraftPosition("Enchantress's Presence") == 3);
        CHECK(eecastorder::DraftRungs("Enchantress's Presence") == std::vector<int>{ 30, 46, 56, 66 });
        check_full();
    }
    ArmScope on(heurarm::EE_CAST_V2, 1);
    CHECK(eecastorder::DraftPosition("Enchantress's Presence") == 2);
    CHECK(eecastorder::DraftPosition("Idyllic Tutor") == 3);
    CHECK(eecastorder::DraftRungs("Enchantress's Presence") == std::vector<int>{ 20, 44, 54, 64 });
    CHECK(eecastorder::DraftRungs("Idyllic Tutor") == std::vector<int>{ 30, 46, 56, 66 });
    CHECK(eecastorder::DraftPosition("Utopia Sprawl") == 4);
    CHECK(eecastorder::DraftPosition("Opalescence") == 14);
    check_full();
}
