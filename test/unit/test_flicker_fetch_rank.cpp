// FlickerProvider's OWN fetch ranking (USER ruling 2026-12-21, docs/design/analysis-Flicker.md "Flicker fetch ranking
// (USER)"): "prioritize fetching shocks (or Spara's Headquarters if no mana is needed this turn) and getting the first
// Green White Blue in that priority order and then the second green white blue. Naturally what you fetch should depend
// on need for this turn and lands you have in hand." Definition: DecisionProviders.cpp FlickerFetchOrder.

#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{

void EnsureCardsFf()
{
    static const bool loaded = []
    {
        const auto path = ResolveHeuristicDefaultsPath("src/cards/data/cards.json");
        CardDatabase::Instance().LoadFromJson(path);
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefFf(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardFf(const std::string& name, int number)
{
    Card c     = DefFf(name).card;
    c.m_number = number;
    return c;
}

const FlickerProvider& ProvFf()
{
    static const FlickerProvider p;
    return p;
}

GameState BaseFf(int turn, const std::vector<std::string>& board, const std::vector<std::string>& hand,
                 const std::vector<std::string>& library)
{
    GameState s;
    s.m_provider          = &ProvFf();
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    int n = 50;
    for (const std::string& nm : board)
    {
        Permanent p;
        p.card             = CardFf(nm, n++);
        p.controller_index = 0;
        p.owner_index      = 0;
        s.battlefield.push_back(p);
    }
    n = 100;
    for (const std::string& nm : hand) { s.players[0].hand.push_back(CardFf(nm, n++)); }
    n = 200;
    for (const std::string& nm : library) { s.players[0].library.push_back(CardFf(nm, n++)); }
    return s;
}

const std::vector<std::string> kMistyLib = { "Forest", "Island", "Breeding Pool", "Temple Garden",
                                             "Spara's Headquarters", "Plains", "Wall of Omens" };

std::vector<std::string> Ranked(const GameState& s, const std::string& fetch)
{
    return ProvFf().FetchCandidates(s, 0, DefFf(fetch).params);
}

}  // namespace

TEST_CASE("flicker fetch: no mana needed this turn -> Spara's Headquarters, one target")
{
    EnsureCardsFf();
    // T1, nothing castable for 1 (Soulherder 3, Panharmonicon 4; neither draws).
    const GameState s = BaseFf(1, {}, { "Misty Rainforest", "Soulherder", "Panharmonicon" }, kMistyLib);
    CHECK_FALSE(FlickerFetchNeedForTest(s, 0));
    const std::vector<std::string> r = Ranked(s, "Misty Rainforest");
    REQUIRE(r.size() == 5);   // Forest, Island, Breeding Pool, Temple Garden, Spara's (Plains is not a Misty target)
    CHECK(r.front() == "Spara's Headquarters");
    CHECK(r[1] == "Temple Garden");   // then the shock filling G1 + W1
    CHECK(ProvFf().FetchSearchCandidates(s, 0, DefFf("Misty Rainforest").params, r).size() == 1);
}

TEST_CASE("flicker fetch: a one-drop in hand -> untapped shock by G, W, U; Spara last")
{
    EnsureCardsFf();
    const GameState s = BaseFf(1, {}, { "Misty Rainforest", "Birds of Paradise", "Soulherder" }, kMistyLib);
    CHECK(FlickerFetchNeedForTest(s, 0));   // (N1): Birds fits in 0+1
    const std::vector<std::string> r = Ranked(s, "Misty Rainforest");
    REQUIRE(r.size() == 5);
    CHECK(r[0] == "Temple Garden");    // G1 + W1
    CHECK(r[1] == "Breeding Pool");    // G1 + U1
    CHECK(r[2] == "Forest");           // G1
    CHECK(r[3] == "Island");           // U1
    CHECK(r[4] == "Spara's Headquarters");
}

TEST_CASE("flicker fetch: lands in hand count as sources (the second G W U)")
{
    EnsureCardsFf();
    // T2, Temple Garden out (G1 W1); Wall of Omens castable and draws (N3) -> needed.
    {
        const GameState s = BaseFf(2, { "Temple Garden" }, { "Windswept Heath", "Wall of Omens", "Thragtusk" },
                                   { "Forest", "Plains", "Breeding Pool", "Temple Garden", "Spara's Headquarters" });
        CHECK(FlickerFetchNeedForTest(s, 0));
        const std::vector<std::string> r = Ranked(s, "Windswept Heath");
        REQUIRE_FALSE(r.empty());
        CHECK(r.front() == "Breeding Pool");   // U1 is the first open slot
        CHECK(r.back() == "Spara's Headquarters");
    }
    // ...the same with an Island in hand: U1 is covered by the drop to come, so G2 + W2 -> Temple Garden.
    {
        const GameState s = BaseFf(2, { "Temple Garden" },
                                   { "Windswept Heath", "Wall of Omens", "Thragtusk", "Island" },
                                   { "Forest", "Plains", "Breeding Pool", "Temple Garden", "Spara's Headquarters" });
        const std::vector<std::string> r = Ranked(s, "Windswept Heath");
        REQUIRE_FALSE(r.empty());
        CHECK(r.front() == "Temple Garden");
    }
}

TEST_CASE("flicker fetch: a shock over a basic once the colour slots tie; Spara gone -> shocks when not needed")
{
    EnsureCardsFf();
    // Board Forest, Plains, Island + Temple Garden, Breeding Pool: every slot filled; nothing castable for 6.
    const GameState s = BaseFf(6, { "Forest", "Plains", "Island", "Temple Garden", "Breeding Pool" },
                               { "Misty Rainforest", "Thragtusk", "Thragtusk", "Thragtusk" },
                               { "Island", "Forest", "Breeding Pool" });
    CHECK_FALSE(FlickerFetchNeedForTest(s, 0));
    const std::vector<std::string> r = Ranked(s, "Misty Rainforest");
    REQUIRE(r.size() == 3);
    CHECK(r[0] == "Breeding Pool");
    CHECK(r[1] == "Forest");   // then the name
    CHECK(r[2] == "Island");
}

TEST_CASE("flicker fetch: need this turn -- mana count (N1), colour (N2), a card that draws (N3)")
{
    EnsureCardsFf();
    // (N1): two lands, a 3-drop that draws nothing: one more mana casts it.
    CHECK(FlickerFetchNeedForTest(BaseFf(3, { "Forest", "Plains" }, { "Reflector Mage" }, {}), 0));
    // Nothing fits in 3+1: not needed.
    CHECK_FALSE(FlickerFetchNeedForTest(BaseFf(4, { "Forest", "Plains", "Island" }, { "Thragtusk" }, {}), 0));
    // (N2): three lands pay Reflector Mage's mana value but not its W; a G/W/U source would.
    CHECK(FlickerFetchNeedForTest(BaseFf(4, { "Forest", "Forest", "Island" }, { "Reflector Mage" }, {}), 0));
    // ...and with neither W nor U on the board one more source cannot pay it either: not needed.
    CHECK_FALSE(FlickerFetchNeedForTest(BaseFf(4, { "Forest", "Forest", "Forest" }, { "Reflector Mage" }, {}), 0));
    // (N3): Wall of Blossoms is castable from two lands and draws -- the card it draws may want the mana.
    CHECK(FlickerFetchNeedForTest(BaseFf(3, { "Forest", "Island" }, { "Wall of Blossoms", "Thragtusk" }, {}), 0));
    // A tapped land is not mana this turn: Birds fits in an untapped Forest (not needed), not in a tapped one.
    CHECK_FALSE(FlickerFetchNeedForTest(BaseFf(2, { "Forest" }, { "Birds of Paradise" }, {}), 0));
    {
        GameState s = BaseFf(2, { "Forest" }, { "Birds of Paradise" }, {});
        s.battlefield[0].tapped = true;
        CHECK(FlickerFetchNeedForTest(s, 0));
    }
}

TEST_CASE("flicker fetch: the land-drop route (OnPlayFetchCandidates + NarrowOnPlayFetch) reads the same top")
{
    EnsureCardsFf();
    const GameState s = BaseFf(1, {}, { "Windswept Heath", "Birds of Paradise" },
                               { "Forest", "Plains", "Breeding Pool", "Temple Garden", "Spara's Headquarters" });
    std::vector<std::string> c = OnPlayFetchCandidates(s, 0, DefFf("Windswept Heath"));
    REQUIRE_FALSE(c.empty());
    CHECK(c.front() == "Temple Garden");
    NarrowOnPlayFetch(s, 0, DefFf("Windswept Heath"), c);
    REQUIRE(c.size() == 1);
    CHECK(c.front() == "Temple Garden");
}

TEST_CASE("flicker fetch: MTG_FLICKER_FETCH_RANK=0 per job restores the DeckProvider order")
{
    EnsureCardsFf();
    const GameState s = BaseFf(1, {}, { "Misty Rainforest", "Soulherder" }, kMistyLib);
    const std::int8_t prev = heurarm::t_arm[heurarm::FLICKER_FETCH_RANK];
    heurarm::t_arm[heurarm::FLICKER_FETCH_RANK] = 0;
    const std::vector<std::string> off = Ranked(s, "Misty Rainforest");
    const std::vector<std::string> base = static_cast<const DeckProvider&>(ProvFf()).DeckProvider::FetchCandidates(
        s, 0, DefFf("Misty Rainforest").params);
    heurarm::t_arm[heurarm::FLICKER_FETCH_RANK] = prev;
    CHECK(off == base);
}
