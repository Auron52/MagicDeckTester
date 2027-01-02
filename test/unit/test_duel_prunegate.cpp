// spd-prunefw (docs/design/duel-spd-prunefw.md): the shared duel prune layer.
//   * the card confounder table loads, matches its reader's vocabulary and classifies every card of the 10 decks;
//   * the gate (duelprune::Decide): lever off / reopen = identity; the idle option is never removed; no single pick unless
//     the one-option shape is declared; reorder-only keeps every option;
//   * LAND_CANON: the canonical picks, the colour-need and own-side reopens, the fail-safe on an unclassified opposing
//     card, and the class-boundary rules (Price of Progress demotes nonbasics, Blood Sun promotes fetches, Archive Trap
//     demotes searching lands);
//   * TARGET_TWIN: field-identical permanents fold, a tapped twin does not;
//   * EARLY_LAND_TAGS: the tagged punisher test;
//   * the deck opt-in reader.
#include <doctest/doctest.h>

#include "ai/duel/Confounders.h"
#include "ai/duel/PruneCategories.h"
#include "ai/duel/PruneGate.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace
{
void PgLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card PgCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void PgPut(GameState& s, const std::string& name, int number, int ctrl = 0)
{
    Permanent p;
    p.card = PgCard(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
}
GameState PgBase()
{
    PgLoad();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.players[0].life = 20;
    s.players[1].life = 20;
    return s;
}
std::string Slurp(const std::string& rel)
{
    std::ifstream f(ResolveHeuristicDefaultsPath(rel));
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}
using List = std::vector<std::pair<std::string, int>>;
duelprune::LandCanonVerdict Canon(const GameState& s, const List& opp_list, bool keep_fetch = true)
{
    const duelconf::Ctx ctx = duelconf::BuildFromList(s, 0, opp_list);
    duelprune::LandCanonParams prm;
    prm.keep_fetch = keep_fetch;
    return duelprune::LandCanon(s, 0, ctx, prm);
}
bool Has(const std::vector<std::string>& v, const std::string& n) { return std::find(v.begin(), v.end(), n) != v.end(); }
const List kStompyList{ { "Forest", 13 }, { "Llanowar Elves", 4 }, { "Natural Order", 4 } };
}  // namespace

TEST_CASE("spd-prunefw: the confounder table loads, matches its vocabulary and covers the ten decks")
{
    PgLoad();
    const duelconf::LoadInfo& info = duelconf::Info();
    CHECK_MESSAGE(info.error.empty(), info.path, ": ", info.error);
    CHECK(info.cards >= 160);
    const nlohmann::json root = nlohmann::json::parse(Slurp("src/cards/data/duel_card_confounders.json"));
    const auto& tags = root["vocabulary"]["tags"];
    REQUIRE(static_cast<int>(tags.size()) == duelconf::kTagCount);
    for (int t = 0; t < duelconf::kTagCount; ++t) { CHECK(tags[static_cast<std::size_t>(t)].get<std::string>() == duelconf::TagName(t)); }
    const auto& lands = root["vocabulary"]["land"];
    REQUIRE(static_cast<int>(lands.size()) == static_cast<int>(duelconf::LandClass::kCount));
    for (int c = 0; c < static_cast<int>(duelconf::LandClass::kCount); ++c)
    { CHECK(lands[static_cast<std::size_t>(c)].get<std::string>() == duelconf::LandClassName(static_cast<duelconf::LandClass>(c))); }
    const char* const kDecks[] = { "Enchanted Evening", "Stompy Surprise", "Merfolk", "Unpredictable Cyclone", "Midrange Burn",
        "Delver Counterspell", "8 Rack", "Dragonstorm", "Mill", "White Knights" };
    const std::regex card_re("name=\"([^\"]+)\"");
    for (const char* d : kDecks)
    {
        const std::string text = Slurp(std::string("decks/") + d + "/" + d + ".cod");
        const std::size_t a = text.find("<zone name=\"main\">");
        REQUIRE_MESSAGE(a != std::string::npos, d);
        const std::string main = text.substr(a, text.find("</zone>", a) - a);
        for (std::sregex_iterator it(main.begin(), main.end(), card_re), end; it != end; ++it)
        {
            const std::string n = (*it)[1].str();
            if (n == "main") { continue; }
            CHECK_MESSAGE(duelconf::Find(n) != nullptr, d, ": unclassified ", n);
            CHECK_MESSAGE(CardDatabase::Instance().Lookup(n) != nullptr, d, ": not in cards.json ", n);
        }
    }
    // A land in the table is a land in cards.json, and the other way round.
    for (auto it = root["cards"].begin(); it != root["cards"].end(); ++it)
    {
        const CardDefinition* cd = CardDatabase::Instance().Lookup(it.key());
        REQUIRE_MESSAGE(cd != nullptr, "not in cards.json: ", it.key());
        CHECK_MESSAGE((it.value().value("speed", std::string()) == "land") == cd->card.IsLand(), it.key());
    }
}

TEST_CASE("spd-prunefw: Parse rejects an unknown token and a land class without speed land")
{
    std::vector<duelconf::CardConf> out;
    CHECK(duelconf::Parse(R"({"cards":{"X":{"speed":"instant","tags":["nope"]}}})", out).find("unknown token") != std::string::npos);
    CHECK(out.empty());
    CHECK(!duelconf::Parse(R"({"cards":{"X":{"speed":"instant","land":"basic"}}})", out).empty());
    CHECK(duelconf::Parse(R"({"cards":{"X":{"speed":"instant","counter":"tax","tax":2}}})", out).empty());
    REQUIRE(out.size() == 1);
    CHECK(out[0].Has(duelconf::kCounter));   // a counter kind implies the counter tag
}

TEST_CASE("spd-prunefw: the gate keeps its invariants")
{
    const GameState s = PgBase();
    duelprune::Proposal p;
    p.cat = "test";
    p.n = 5;
    p.keep = { 3 };
    p.order = { 3, 1, 0, 2, 4 };
    p.idle = 4;
    SUBCASE("lever off: identity")
    {
        const duelprune::Result r = duelprune::Decide(s, p, false);
        CHECK(r.keep == std::vector<int>{ 0, 1, 2, 3, 4 });
        CHECK(!r.narrowed);
    }
    SUBCASE("a reopen reason: identity")
    {
        p.reopen = duelprune::Bit(duelprune::kColourNeed);
        const duelprune::Result r = duelprune::Decide(s, p, true);
        CHECK(r.keep.size() == 5);
        CHECK(r.reopened);
    }
    SUBCASE("information bits do not reopen")
    {
        p.reopen = duelprune::Bit(duelprune::kOppDemote);
        const duelprune::Result r = duelprune::Decide(s, p, true);
        CHECK(r.narrowed);
    }
    SUBCASE("the idle option is always kept")
    {
        const duelprune::Result r = duelprune::Decide(s, p, true);
        CHECK(std::find(r.keep.begin(), r.keep.end(), 4) != r.keep.end());
        CHECK(r.keep.front() == 3);
    }
    SUBCASE("no single pick without the one-option shape: refilled in canonical order")
    {
        p.idle = -1;
        const duelprune::Result r = duelprune::Decide(s, p, true);
        CHECK(r.keep == std::vector<int>{ 3, 1 });
        p.single_ok = true;
        CHECK(duelprune::Decide(s, p, true).keep == std::vector<int>{ 3 });
    }
    SUBCASE("reorder only keeps every option")
    {
        p.reorder_only = true;
        const duelprune::Result r = duelprune::Decide(s, p, true);
        CHECK(r.keep == std::vector<int>{ 3, 1, 0, 2, 4 });
        CHECK(!r.narrowed);
        CHECK(r.reordered);
    }
}

TEST_CASE("spd-prunefw: LAND_CANON picks the fast land untapped and the shock tapped, drops the redundant basic")
{
    GameState s = PgBase();
    PgPut(s, "Island", 1);
    s.players[0].hand = { PgCard("Island", 2), PgCard("Botanical Sanctum", 3), PgCard("Steam Vents", 4), PgCard("Brainstorm", 5) };
    const duelprune::LandCanonVerdict v = Canon(s, kStompyList);
    REQUIRE(v.applies);
    CHECK(v.reopen == 0);
    CHECK(Has(v.keep, "Botanical Sanctum"));   // USER: "playing fast lands first" (it enters untapped with one other land)
    CHECK(Has(v.keep, "Steam Vents"));         // the tapped-is-free pick
    CHECK(!Has(v.keep, "Island"));
    CHECK(v.all.size() == 3);
}

TEST_CASE("spd-prunefw: LAND_CANON reopens on a colour need the lands differ on")
{
    GameState s = PgBase();
    PgPut(s, "Island", 1);
    s.players[0].hand = { PgCard("Island", 2), PgCard("Botanical Sanctum", 3), PgCard("Steam Vents", 4),
                          PgCard("Lightning Bolt", 5) };
    const duelprune::LandCanonVerdict v = Canon(s, kStompyList);
    CHECK((v.reopen & duelprune::Bit(duelprune::kColourNeed)) != 0);
    CHECK(v.keep.size() == v.all.size());
}

TEST_CASE("spd-prunefw: LAND_CANON fails safe on an unclassified opposing card")
{
    GameState s = PgBase();
    PgPut(s, "Island", 1);
    s.players[0].hand = { PgCard("Island", 2), PgCard("Botanical Sanctum", 3), PgCard("Steam Vents", 4) };
    const duelprune::LandCanonVerdict v = Canon(s, { { "Forest", 10 }, { "No Such Card For Sure", 4 } });
    CHECK((v.reopen & duelprune::Bit(duelprune::kIncompleteList)) != 0);
    CHECK(v.keep.size() == 3);
}

TEST_CASE("spd-prunefw: LAND_CANON class-boundary rules")
{
    SUBCASE("Price of Progress demotes the nonbasics while a basic remains")
    {
        GameState s = PgBase();
        PgPut(s, "Mountain", 1);
        s.players[0].hand = { PgCard("Mountain", 2), PgCard("Steam Vents", 3), PgCard("Fiery Islet", 4) };
        const duelprune::LandCanonVerdict v = Canon(s, { { "Mountain", 18 }, { "Price of Progress", 2 } });
        CHECK((v.reopen & duelprune::Bit(duelprune::kOppDemote)) != 0);
        CHECK(v.keep == std::vector<std::string>{ "Mountain" });
    }
    SUBCASE("Blood Sun promotes the fetch class (play it early, crack it in response)")
    {
        GameState s = PgBase();
        PgPut(s, "Forest", 1);
        s.players[0].hand = { PgCard("Forest", 2), PgCard("Windswept Heath", 3), PgCard("Temple Garden", 4) };
        const duelprune::LandCanonVerdict v = Canon(s, { { "Mountain", 18 }, { "Blood Sun", 4 } });
        CHECK((v.reopen & duelprune::Bit(duelprune::kOppPromote)) != 0);
        CHECK(v.keep == std::vector<std::string>{ "Windswept Heath" });
    }
    SUBCASE("Archive Trap demotes the searching lands; gone copies do not")
    {
        GameState s = PgBase();
        PgPut(s, "Island", 1);
        s.players[0].hand = { PgCard("Island", 2), PgCard("Scalding Tarn", 3), PgCard("Watery Grave", 4) };
        const List mill{ { "Island", 3 }, { "Archive Trap", 1 } };
        duelprune::LandCanonVerdict v = Canon(s, mill);
        CHECK(!Has(v.keep, "Scalding Tarn"));
        CHECK(Has(v.keep, "Island"));
        CHECK(Has(v.keep, "Watery Grave"));
        s.players[1].graveyard.push_back(PgCard("Archive Trap", 90));   // the only copy is public: the rule is gone
        v = Canon(s, mill);
        CHECK(Has(v.keep, "Scalding Tarn"));
    }
    SUBCASE("without a rule the fetch keeps its own slot")
    {
        GameState s = PgBase();
        PgPut(s, "Forest", 1);
        s.players[0].hand = { PgCard("Forest", 2), PgCard("Windswept Heath", 3), PgCard("Temple Garden", 4) };
        const duelprune::LandCanonVerdict v = Canon(s, kStompyList);
        CHECK(v.keep.size() == 3);
        const duelprune::LandCanonVerdict w = Canon(s, kStompyList, /*keep_fetch=*/false);
        CHECK(!Has(w.keep, "Windswept Heath"));
    }
}

TEST_CASE("int13k-g: LAND_CANON keep_fetch keeps ONE fetch (which fetch canonicalised) beside the normal-land picks; Cyclone opts in")
{
    // USER 2027-01-02 (verbatim): "To be fair fetch lands are also quite a bit different for decks like Cyclone that modify
    // the topdeck. However, which fetch land doesn't matter again. It is more that it is a fetch land or a normal land."
    GameState s = PgBase();
    PgPut(s, "Island", 1);
    s.players[0].hand = { PgCard("Island", 2), PgCard("Scalding Tarn", 3), PgCard("Polluted Delta", 4),
                          PgCard("Steam Vents", 5), PgCard("Brainstorm", 6) };
    const auto fetches = [](const std::vector<std::string>& keep)
    { return static_cast<int>(Has(keep, "Scalding Tarn")) + static_cast<int>(Has(keep, "Polluted Delta")); };
    const duelprune::LandCanonVerdict v = Canon(s, kStompyList, /*keep_fetch=*/true);
    REQUIRE(v.applies);
    CHECK((v.reopen & ~duelprune::kInfoBits) == 0);
    CHECK(v.all.size() == 4);
    CHECK(fetches(v.keep) == 1);              // the fetch-vs-normal class choice stays searched ...
    CHECK(Has(v.keep, "Island"));             // ... beside the normal-land picks (untapped basic,
    CHECK(Has(v.keep, "Steam Vents"));        //     the shock played tapped)
    CHECK(v.keep.size() == 3);                // ... and WHICH fetch is not branched on
    // Deterministic: the same hand in the other order canonicalises to the same fetch.
    GameState t = s;
    std::reverse(t.players[0].hand.begin(), t.players[0].hand.end());
    const duelprune::LandCanonVerdict w = Canon(t, kStompyList, /*keep_fetch=*/true);
    CHECK(fetches(w.keep) == 1);
    CHECK(Has(w.keep, "Scalding Tarn") == Has(v.keep, "Scalding Tarn"));
    // keep_fetch off: no fetch slot (a fetch survives only when no other slot picked anything).
    const duelprune::LandCanonVerdict x = Canon(s, kStompyList, /*keep_fetch=*/false);
    CHECK(fetches(x.keep) == 0);
    // The shipped opt-in file: Cyclone (Brainstorm / Ponder / Long-Term Plans) opts in with keep_fetch = 1.
    duelprune::SetOptInForTest("");
    CHECK(duelprune::OptedIn("CycloneDuel", "land_canon"));
    CHECK(duelprune::OptParam("CycloneDuel", "land_canon", "keep_fetch", 0) == 1);
}

TEST_CASE("spd-prunefw: LAND_CANON reopens when our Utopia Sprawl has no Forest host")
{
    GameState s = PgBase();
    PgPut(s, "Plains", 1);
    s.players[0].hand = { PgCard("Forest", 2), PgCard("Plains", 3), PgCard("Utopia Sprawl", 4) };
    duelprune::LandCanonVerdict v = Canon(s, kStompyList);
    CHECK((v.reopen & duelprune::Bit(duelprune::kOwnLandMatters)) != 0);
    PgPut(s, "Forest", 5);   // an unenchanted Forest host: the choice no longer matters to Sprawl
    v = Canon(s, kStompyList);
    CHECK((v.reopen & duelprune::Bit(duelprune::kOwnLandMatters)) == 0);
}

TEST_CASE("spd-prunefw: TARGET_TWIN folds field-identical permanents only")
{
    GameState s = PgBase();
    PgPut(s, "Llanowar Elves", 101, 1);
    PgPut(s, "Llanowar Elves", 102, 1);
    PgPut(s, "Llanowar Elves", 103, 1);
    s.battlefield[2].tapped = true;
    PgPut(s, "Elvish Mystic", 104, 1);
    const std::vector<int> reps = duelprune::TwinTargetReps(s, { 0, 1, 2, 3 });
    CHECK(reps == std::vector<int>{ 0, 2, 3 });
}

TEST_CASE("spd-prunefw: EARLY_LAND_TAGS reads the punishers from tags")
{
    GameState s = PgBase();
    s.players[0].hand = { PgCard("Island", 2), PgCard("Brainstorm", 3) };
    std::uint32_t why = 0;
    CHECK(duelprune::EarlyLandPunisherByTags(s, 0, duelconf::BuildFromList(s, 0, { { "Swamp", 15 }, { "The Rack", 4 } }), &why));
    CHECK((why & duelprune::Bit(duelprune::kPunisher)) != 0);
    CHECK(!duelprune::EarlyLandPunisherByTags(s, 0, duelconf::BuildFromList(s, 0, kStompyList), &why));
    const List mill{ { "Island", 3 }, { "Archive Trap", 4 }, { "Counterspell", 4 } };
    CHECK(!duelprune::EarlyLandPunisherByTags(s, 0, duelconf::BuildFromList(s, 0, mill), &why));   // no searching land
    s.players[0].hand.push_back(PgCard("Scalding Tarn", 4));
    CHECK(duelprune::EarlyLandPunisherByTags(s, 0, duelconf::BuildFromList(s, 0, mill), &why));
    s.players[0].hand = { PgCard("Island", 2) };   // the land is our last card, against counters
    CHECK(duelprune::EarlyLandPunisherByTags(s, 0, duelconf::BuildFromList(s, 0, { { "Island", 20 }, { "Counterspell", 4 } }), &why));
    CHECK((why & duelprune::Bit(duelprune::kCounterEmptiesHand)) != 0);
}

TEST_CASE("spd-prunefw: the confounder context reads public zones only")
{
    GameState s = PgBase();
    const List burn{ { "Mountain", 18 }, { "Lightning Bolt", 4 } };
    s.players[1].hand = { PgCard("Lightning Bolt", 201), PgCard("Mountain", 202) };   // determinised: never read
    duelconf::Ctx c = duelconf::BuildFromList(s, 0, burn);
    CHECK(c.tag[duelconf::kRemovalInstant].unseen == 4);
    CHECK(c.tag[duelconf::kRemovalInstant].known == 0);
    CHECK(!c.CanRespondNow(duelconf::kRemovalInstant));   // no untapped mana, no free card
    s.players[1].hand[0].m_public_known = true;
    PgPut(s, "Mountain", 203, 1);
    c = duelconf::BuildFromList(s, 0, burn);
    CHECK(c.tag[duelconf::kRemovalInstant].known == 1);
    CHECK(c.tag[duelconf::kRemovalInstant].unseen == 3);
    CHECK(c.opp_untapped_mana == 1);
    CHECK(c.CanRespondNow(duelconf::kRemovalInstant));
}

TEST_CASE("spd-prunefw: the deck opt-in reader")
{
    duelprune::SetOptInForTest(R"({"decks":{"ADuel":{"land_canon":{"keep_fetch":0},"target_twin":true},
                                             "BDuel":{"land_canon":{"enabled":false}}}})");
    CHECK(duelprune::OptedIn("ADuel", "land_canon"));
    CHECK(duelprune::OptParam("ADuel", "land_canon", "keep_fetch", 1) == 0);
    CHECK(duelprune::OptedIn("ADuel", "target_twin"));
    CHECK(!duelprune::OptedIn("ADuel", "early_land_tags"));
    CHECK(!duelprune::OptedIn("BDuel", "land_canon"));
    CHECK(!duelprune::OptedIn("CDuel", "land_canon"));
    duelprune::SetOptInForTest("");
    CHECK(duelprune::OptedIn("EnchantedEveningDuel", "land_canon"));   // the shipped file
}
