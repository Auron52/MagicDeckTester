// s11fix-lethal (logs/duel/s11fix-lethal.md): the lookahead reads survival where the opponent's forecast holds lethal.
//   item 1: the notional combat's mirror renumbers our side but not the links that name our lands, so a kicked Tide
//           Shaper's (or a Spreading Seas') Island on our land lapsed there and islandwalk with it.
//   item 3: Terastodon's own victims rank a land that lets an opposing landwalker through FIRST, and the menu prune
//           admits that own count.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/DecisionProviders.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace
{
const CardDefinition& LDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card LCard(const std::string& name, int number)
{
    Card c = LDef(name).card;
    c.m_number = number;
    return c;
}
int LPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = LCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
const Decklist& LDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    LDef("Forest");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const DecisionProvider& StompyVsMerfolkL()
{
    const Decklist& st = LDeck("decks/Stompy Surprise/Stompy Surprise.cod");
    const Decklist& mer = LDeck("decks/Merfolk/Merfolk.cod");
    return duelprov::SelectDuelProvider(DetectDecisionProvider(st), mer, DetectDecisionProvider(mer));
}
}   // namespace

TEST_CASE("s11fix-lethal item 1: the notional combat honours islandwalk through a land the opponent made an Island")
{
    // S11__Merfolk__Stompy__01 seq 39-40 in miniature. The forecast side (Merfolk, its own numbering): two Silvergill
    // Adepts and a Lord of Atlantis (islandwalk + 1/+1 to other Merfolk), and a kicked Tide Shaper whose ETB made OUR
    // land #50 an Island (kProjBase + 50 in its numbering). Our state: that land (a Forest), a 9/9 Terastodon, 7 life.
    (void)LDef("Lord of Atlantis");
    (void)LDef("Silvergill Adept");
    (void)LDef("Tide Shaper");
    GameState ys;
    ys.active_player_index = 0;
    LPut(ys, "Silvergill Adept", 41);
    LPut(ys, "Silvergill Adept", 42);
    LPut(ys, "Lord of Atlantis", 43);
    const int shaper = LPut(ys, "Tide Shaper", 44);
    ys.battlefield[static_cast<std::size_t>(shaper)].islandize_target = duel::kProjBase + 50;
    const duel::PublicView start = duel::Snapshot(ys);
    duel::ForecastTurn t;
    t.had_combat = true;
    t.combat = duel::Snapshot(ys);
    t.attackers = { duel::kProjBase + 41, duel::kProjBase + 42 };
    t.end = duel::Snapshot(ys);
    duel::Forecast fc;
    fc.base_turn = 5;
    for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.turns.push_back(t);

    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 7;
    s.players[1].life = 20;
    duel::PrepareDuelState(s);
    LPut(s, "Forest", 50);
    LPut(s, "Terastodon", 60);
    duel::Project(s, start);
    // On our own board the rule already holds: the Forest is an Island, so the Terastodon cannot block an Adept.
    {
        const int land = [&] { for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
                               { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == 50) { return i; } } return -1; }();
        REQUIRE(land >= 0);
        CHECK(LandTypeChangedToIsland(s, s.battlefield[static_cast<std::size_t>(land)]));
        const Permanent* tera = nullptr;
        const Permanent* adept = nullptr;
        for (const Permanent& p : s.battlefield)
        {
            if (p.card.m_number == 60) { tera = &p; }
            if (p.card.m_number == duel::kProjBase + 41) { adept = &p; }
        }
        REQUIRE(tera != nullptr);
        REQUIRE(adept != nullptr);
        CHECK_FALSE(ctrlblock::CanBlock(s, *tera, *adept));
    }
    duel::LookaheadCfg saved = duel::t_lookahead;
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::Rule;   // our blocks are the rule's: Terastodon blocks what it can
    duel::t_lookahead.forecast = &fc;
    const bool alive = duel::LookaheadOpponentCombat(s);
    duel::t_lookahead = saved;
    // Both 3/2 islandwalkers connect: 7 - 6 = 1. Before the fix the mirror's Forest was no Island, the Terastodon
    // blocked (or the hold-back kept the Adepts home), and we stood at 4 or 7.
    CHECK(alive);
    CHECK(s.players[0].life == 1);
}

TEST_CASE("s11fix-lethal item 3: Terastodon eats an own land that lets the opponent landwalk first, and the menu searches it")
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 6;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.m_provider = &StompyVsMerfolkL();
    LPut(s, "Forest", 101);
    LPut(s, "Forest", 102);
    LPut(s, "Forest", 103);
    LPut(s, "Mountain", 150);
    LPut(s, "Silvergill Adept", 100041, 1);
    LPut(s, "Lord of Atlantis", 100043, 1);
    const int shaper = LPut(s, "Tide Shaper", 100044, 1);
    s.battlefield[static_cast<std::size_t>(shaper)].islandize_target = 150;   // our Mountain is an Island
    s.players[0].hand.push_back(LCard("Craterhoof Behemoth", 51));            // an 8-mana follow-up: no land is spare
    auto at = [&](int num) -> const Permanent&
    {
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return p; } }
        FAIL("missing permanent");
        return s.battlefield.front();
    };
    CHECK(duelprov::TeraLandwalkEnabler(s, 0, at(150)));
    CHECK_FALSE(duelprov::TeraLandwalkEnabler(s, 0, at(101)));
    CHECK(duelprov::TeraOwnVictimClass(s, 0, at(150)) == 0);
    CHECK(duelprov::TeraOwnVictimClass(s, 0, at(101)) == 1);   // Forests move one class back
    {
        const std::vector<int> v = TeraOwnVictims(s, 0, 1);
        REQUIRE(v.size() == 1);
        CHECK(v.front() == 150);
    }
    const duelprov::OpponentProfile* opp = StompyVsMerfolkL().DuelOpponent();
    REQUIRE(opp != nullptr);
    std::vector<int> reps;
    std::vector<int> verdict;
    int kmin = -1, kmax = -1;
    REQUIRE(duelprov::TeraMenuPrune(s, 0, LDef("Terastodon"), *opp, reps, verdict, kmin, kmax));
    CHECK(kmin == 0);   // destroying nothing stays a searched choice
    CHECK(kmax >= 1);   // ...and so does the walk-breaking land

    // No walker any more (the Lord is gone): the default order and prune come back exactly.
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                       [](const Permanent& p) { return p.card.m_number == 100043; }),
                        s.battlefield.end());
    CHECK_FALSE(duelprov::TeraLandwalkEnabler(s, 0, at(150)));
    CHECK(duelprov::TeraOwnVictimClass(s, 0, at(150)) == 1);
    CHECK(duelprov::TeraOwnVictimClass(s, 0, at(101)) == 0);
    REQUIRE(duelprov::TeraMenuPrune(s, 0, LDef("Terastodon"), *opp, reps, verdict, kmin, kmax));
    CHECK(kmax == 0);
}
