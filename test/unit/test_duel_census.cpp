// DUEL WP-S0 (docs/design/duel-stack-priority.md section 4): the priority-point CENSUS. LOGGING ONLY.
//   * The oracle classifier (CardDefinition::census): activated abilities (mana abilities, loyalty, sorcery-speed and
//     hand abilities apart), flash, alternative costs, and the trigger families the stack plan lists.
//   * The holder's precheck: an instant it can pay for from sources still untapped in the active state; a usable
//     ability ({T}: untapped there, not summoning sick); a fetch crack reported apart.
//   * The census hook: only the installed REAL state counts (a search / scorer copy is another object); a step event is
//     one point, a trigger event one point per source (foreign when the source is the other side's projection).
//   * The engine reports its events through the hook (FireEtbWatchers, OnCreatureDies), and nothing with it null.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/DuelCensus.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelCensus.h"
#include "duel/DuelChannel.h"

#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace
{
using CT = CardDefinition::CensusTraits;
constexpr int kP = duel::kProjBase;

const CardDefinition& D(const std::string& name)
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
Card C(const std::string& name, int number)
{
    Card c = D(name).card;
    c.m_number = number;
    return c;
}
void Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = C(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
}
GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}
Permanent* Proj(GameState& act, int own_number)
{
    for (Permanent& p : act.battlefield) { if (p.card.m_number == kP + own_number) { return &p; } }
    return nullptr;
}

// A recorder for the engine hook.
std::vector<duelcensus::Ev> g_seen;
void Record(const GameState&, duelcensus::Ev ev, const duelcensus::EvArgs&) { g_seen.push_back(ev); }
}  // namespace

TEST_CASE("census oracle classifier: abilities, flash, alternative costs")
{
    const CT& lav = D("Grim Lavamancer").census;
    CHECK(lav.Has(CT::Ability));
    CHECK(lav.ability_taps);
    CHECK(lav.ability_cost.red == 1);
    const CT& wave = D("Parallax Wave").census;
    CHECK(wave.Has(CT::Ability));           // "Remove a fade counter from this enchantment: Exile target creature."
    CHECK_FALSE(wave.ability_taps);
    CHECK(wave.Has(CT::UpkeepOwn));         // fading, printed only in its text
    const CT& vial = D("Aether Vial").census;
    CHECK(vial.Has(CT::Ability));           // the {T} put, after the upkeep sentence on the same line
    CHECK(vial.ability_taps);
    CHECK(vial.Has(CT::UpkeepOwn));
    CHECK(D("Force of Vigor").census.Has(CT::AltCost));
    CHECK(D("Ice-Fang Coatl").census.Has(CT::Flash));
    const CT& cyc = D("Unpredictable Cyclone").census;
    CHECK(cyc.Has(CT::HandAbility));
    CHECK(cyc.hand_cost.generic == 2);
    CHECK_FALSE(cyc.Has(CT::Ability));
    CHECK_FALSE(D("Lightning Bolt").census.Has(CT::Ability));
    CHECK_FALSE(D("Mountain").census.Has(CT::Ability));   // a mana ability (and only reminder text) is no point
}

TEST_CASE("census traits: the structured params win over the oracle text where they encode the trait")
{
    // Cycling {2}: the hand ability's cost comes from cycling_cost.
    const CardDefinition& cyc = D("Unpredictable Cyclone");
    REQUIRE(cyc.params.cycling_cost.has_value());
    CHECK(cyc.census.hand_cost.generic == cyc.params.cycling_cost->generic);
    // An overlay on an empty trait set: flash from the parsed keyword, cycling and firebreathing from the params.
    CardDefinition def;
    def.params.cycling_cost = ManaCost{};
    def.params.cycling_cost->generic = 1;
    def.params.firebreathing_cost = ManaCost{};
    def.params.firebreathing_cost->red = 1;
    CT t;
    ApplyCensusParams(t, def);
    CHECK(t.Has(CT::HandAbility));
    CHECK(t.hand_cost.generic == 1);
    CHECK(t.Has(CT::Ability));
    CHECK(t.ability_cost.red == 1);
    CHECK_FALSE(t.ability_taps);
    CHECK_FALSE(t.Has(CT::Flash));
}

// The oracle classifier is CENSUS-ONLY: no play path may read CardDefinition::census. Pinned statically -- the only
// source files that touch a `.census` / `->census` member are the census itself and the card database that fills it.
TEST_CASE("census traits: no play path reads CardDefinition::census")
{
    const std::filesystem::path src = ResolveHeuristicDefaultsPath("src");
    REQUIRE(std::filesystem::is_directory(src));
    const std::regex r_read("(\\.|->)census\\b");
    const std::vector<std::string> allowed = { "duel/DuelCensus.cpp", "cards/CardDatabase.cpp", "cards/CardDatabase.h" };
    int scanned = 0;
    for (const auto& e : std::filesystem::recursive_directory_iterator(src))
    {
        if (!e.is_regular_file()) { continue; }
        const std::string ext = e.path().extension().string();
        if (ext != ".cpp" && ext != ".h" && ext != ".inc" && ext != ".hpp") { continue; }
        ++scanned;
        const std::string rel = std::filesystem::relative(e.path(), src).generic_string();
        bool ok = false;
        for (const std::string& a : allowed) { ok = ok || rel == a; }
        if (ok) { continue; }
        std::ifstream in(e.path(), std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        const std::string body = ss.str();
        CHECK_MESSAGE(!std::regex_search(body, r_read), "CardDefinition::census read outside the census: ", rel);
    }
    CHECK(scanned > 50);
}

TEST_CASE("census oracle classifier: trigger families")
{
    CHECK(D("Monastery Swiftspear").census.Has(CT::CastWatch));   // prowess
    CHECK(D("Young Pyromancer").census.Has(CT::CastWatch));       // "Whenever you cast"
    CHECK_FALSE(D("Young Pyromancer").census.Has(CT::Ability));
    CHECK_FALSE(D("Grim Lavamancer").census.Has(CT::CastWatch));
    // A synthetic text checks each family's template.
    const auto c = ClassifyCensusOracle("Test Card",
        "When this creature dies, draw a card.\nWhenever another creature you control dies, scry 1.\n"
        "Whenever a creature you control attacks, it gets +1/+0.\nWhenever this creature attacks, draw a card.\n"
        "At the beginning of each opponent's upkeep, it loses 1 life.\nWhenever another creature enters, gain 1 life.\n"
        "Whenever an opponent casts a spell, ping them.\nWhen you cast this spell, copy it.\n"
        "{2}, Sacrifice a creature: Draw a card. Activate only as a sorcery.\n+1: Draw a card.",
        {});
    CHECK(c.Has(CT::DiesSelf));
    CHECK(c.Has(CT::DiesWatch));
    CHECK(c.Has(CT::AttackWatch));
    CHECK(c.Has(CT::AttackSelf));
    CHECK(c.Has(CT::UpkeepEach));
    CHECK_FALSE(c.Has(CT::UpkeepOwn));
    CHECK(c.Has(CT::EtbWatch));
    CHECK(c.Has(CT::CastWatchOpp));
    CHECK(c.Has(CT::CastSelf));
    CHECK_FALSE(c.Has(CT::Ability));   // the sorcery-speed ability and the loyalty ability are not instant-speed points
    // A land watcher is landfall (the engine's own walk counts it), not an enters watcher.
    CHECK_FALSE(ClassifyCensusOracle("X", "Whenever a land you control enters, gain 1 life.", {}).Has(CT::EtbWatch));
    // An older template that names the card.
    CHECK(ClassifyCensusOracle("Ragavan, Nimble Pilferer", "Whenever Ragavan attacks, draw.", {}).Has(CT::AttackSelf));
}

TEST_CASE("census precheck of the non-active side: payable instant, usable ability, fetch apart")
{
    GameState own = Fresh();
    Put(own, "Mountain", 1);
    own.players[0].hand.push_back(C("Lightning Bolt", 2));
    GameState act = Fresh();
    duel::Project(act, duel::Snapshot(own));
    REQUIRE(Proj(act, 1) != nullptr);
    duelcensus::Pre p = duelcensus::PrecheckOther(act, own);
    CHECK(p.spell);
    CHECK(p.Any());
    // The Mountain's projection tapped in the active state (an earlier response paid with it): no mana, no Bolt.
    Proj(act, 1)->tapped = true;
    p = duelcensus::PrecheckOther(act, own);
    CHECK_FALSE(p.spell);
    CHECK_FALSE(p.Any());
    // A fetchland alone is reported apart.
    GameState own2 = Fresh();
    Put(own2, "Scalding Tarn", 3);
    GameState act2 = Fresh();
    duel::Project(act2, duel::Snapshot(own2));
    p = duelcensus::PrecheckOther(act2, own2);
    CHECK(p.fetch);
    CHECK_FALSE(p.Any());
    // Grim Lavamancer: usable with {R} open, not when it entered on its controller's last turn (summoning sick).
    GameState own3 = Fresh();
    Put(own3, "Mountain", 4);
    Put(own3, "Grim Lavamancer", 5);
    GameState act3 = Fresh();
    duel::Project(act3, duel::Snapshot(own3));
    CHECK(duelcensus::PrecheckOther(act3, own3).perm);
    own3.battlefield.back().entered_this_turn = true;
    CHECK_FALSE(duelcensus::PrecheckOther(act3, own3).perm);
    // Mind Stone's draw costs {1}, {T}, sacrifice: it cannot tap itself for {1} and for the draw. A separate land
    // makes the draw payable. Check both the holder's copied board and the active side's direct board.
    GameState own4 = Fresh();
    Put(own4, "Mind Stone", 6);
    GameState act4 = Fresh();
    duel::Project(act4, duel::Snapshot(own4));
    CHECK_FALSE(duelcensus::PrecheckOther(act4, own4).perm);
    CHECK_FALSE(duelcensus::PrecheckActive(own4).perm);
    Put(own4, "Mountain", 7);
    duel::Project(act4, duel::Snapshot(own4));
    CHECK(duelcensus::PrecheckOther(act4, own4).perm);
    CHECK(duelcensus::PrecheckActive(own4).perm);
}

TEST_CASE("census tally: only the real state counts; steps one point, triggers one per source")
{
    GameState own = Fresh();
    GameState act = Fresh();
    Put(act, "Monastery Swiftspear", 10);
    duelcensus::Tally t;
    duelcensus::Ctx ctx{ &act, &own, &t };
    duelcensus::t_ctx = &ctx;
    t.BeginTurn();
    duelcensus::OnEvent(act, duelcensus::Ev::Draw, {});
    GameState copy = act;   // a search / scorer copy: another object, never counted
    duelcensus::OnEvent(copy, duelcensus::Ev::Draw, {});
    CHECK(t.k[duelcensus::KDraw].open == 1);
    duelcensus::OnEvent(act, duelcensus::Ev::Landfall, duelcensus::EvArgs{ nullptr, 0, 2, nullptr });
    CHECK(t.k[duelcensus::KTrigLandfall].open == 2);
    const Card bolt = C("Lightning Bolt", 11);
    duelcensus::OnEvent(act, duelcensus::Ev::Cast, duelcensus::EvArgs{ &bolt, 0, 1, nullptr });
    CHECK(t.k[duelcensus::KCast].open == 1);
    CHECK(t.k[duelcensus::KCastTrig].open == 1);   // Swiftspear's prowess
    duelcensus::OnEvent(act, duelcensus::Ev::Activated, duelcensus::EvArgs{ nullptr, 1, 1, nullptr });
    CHECK(t.k[duelcensus::KActivated].foreign == 1);
    duelcensus::OnWindow(static_cast<int>(duelhook::Window::AfterCast), true);
    CHECK(t.k[duelcensus::KCast].named == 1);
    CHECK(t.k[duelcensus::KCast].menu == 1);
    t.EndTurn();
    CHECK(t.turns == 1);
    CHECK(t.yturns == 0);   // the holder has nothing
    duelcensus::t_ctx = nullptr;
    CHECK(t.Format().find("cast=1,0,0,0,0,0,0,0,1,1") != std::string::npos);
}

TEST_CASE("census engine hook: enters and dies events reach it; nothing with it null")
{
    GameState s = Fresh();
    Put(s, "Grim Lavamancer", 20);
    g_seen.clear();
    FireEtbWatchers(s, 0, 0);
    CHECK(g_seen.empty());
    duelcensus::t_census = &Record;
    FireEtbWatchers(s, 0, 0);
    duelcensus::t_census = nullptr;
    REQUIRE(g_seen.size() >= 1);
    CHECK(g_seen.front() == duelcensus::Ev::Enters);
    g_seen.clear();
    GameState d = Fresh();
    duelcensus::t_census = &Record;
    OnCreatureDies(d, 0, C("Grim Lavamancer", 21), false, 0, nullptr, 0);
    duelcensus::t_census = nullptr;
    REQUIRE(g_seen.size() >= 1);
    CHECK(g_seen.front() == duelcensus::Ev::Dies);
}
