// Treasure Hunt's depth-0 "Treasure Hunt or Throes before the land drop" rule
// (DecisionProvider::LandDropAfterDrawEngine) and its held-drop replay.
//
// The board is the cast-order probe A2 as the T4 pre-combat main sees it: four lands (Island, Steam Vents
// x2, Thundering Falls), hand Land's Edge + Treasure Hunt + four Islands (one just drawn), the opponent on
// 18. Treasure Hunt is castable without the drop and no outlet is out, so the rule holds the drop. The d0
// greedy casts Land's Edge first. The one applier's depth-zero second pass can
// use the held land to cast Treasure Hunt in that main.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace
{

void EnsureCardsThd()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefThd(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

void PutThd(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card              = DefThd(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.tapped            = false;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

Card CardThd(const std::string& name, int number)
{
    Card c     = DefThd(name).card;
    c.m_number = number;
    return c;
}

int InHandThd(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

bool OnBattlefieldThd(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return true; } }
    return false;
}

const TreasureHuntProvider& ThProv()
{
    static const TreasureHuntProvider p;
    return p;
}

const char* kTH = "Treasure Hunt";
const char* kLE = "Land's Edge";

// Probe A2, pre-combat main of T4 with the drop open. `library_top` goes on top (index 0 = next draw),
// then Gideon filler (a nonland that stops Treasure Hunt). `extra_battlefield` adds permanents.
GameState BoardA2(int opp_life, const std::vector<std::string>& library_top,
                  const std::vector<std::string>& extra_battlefield = {})
{
    EnsureCardsThd();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = opp_life;
    s.players[0].lands_played_this_turn = 0;
    s.m_provider = &ThProv();
    int num = 1;
    for (const char* n : { "Island", "Steam Vents", "Steam Vents", "Thundering Falls" }) { PutThd(s, n, num++); }
    for (const std::string& n : extra_battlefield) { PutThd(s, n, num++); }
    for (const char* n : { kLE, kTH, "Island", "Island", "Island", "Island" }) { s.players[0].hand.push_back(CardThd(n, num++)); }
    for (const std::string& n : library_top) { s.players[0].library.push_back(CardThd(n, num++)); }
    for (int k = 0; k < 12; ++k) { s.players[0].library.push_back(CardThd("Gideon, Ally of Zendikar", num++)); }
    s.deck_feeds_combat = false;   // GoldFishRunner::StampDeckTraits for this list (no creatures)
    s.uses_second_main  = false;
    s.phase = Phase::PreCombatMain;
    s.step  = Step::MainPhase;
    s.StampMain1Hand();
    return s;
}

// GameEngine::MainPhase's pre-combat shape at depth 0: one TakeTurn, then the second pass if requested.
// Returns pass 1's request.
bool PlayMain1(AIEngine& eng, GameState& s)
{
    auto resolver = [](GameState& st)
    {
        while (!st.stack.empty())
        {
            const StackEntry e = st.stack.back();
            st.stack.pop_back();
            const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
            if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
        }
    };
    const bool second_pass = eng.TakeTurn(s, /*is_pre_combat_main=*/true, resolver);
    if (second_pass) { eng.TakeTurn(s, true, resolver); }
    return second_pass;
}

const std::vector<std::string> kSixIslands(6, "Island");

}   // namespace

TEST_CASE("LandDropAfterDrawEngine: TreasureHuntProvider holds the drop for a castable Treasure Hunt with no outlet out")
{
    {
        const GameState s = BoardA2(18, kSixIslands);
        CHECK(ThProv().LandDropAfterDrawEngine(s, 0));
        static const GenericProvider generic;
        CHECK_FALSE(generic.LandDropAfterDrawEngine(s, 0));   // base: every other deck plays its drop first
    }
    {   // a Land's Edge already out: the draw is safe, the drop goes first
        const GameState s = BoardA2(18, kSixIslands, { kLE });
        CHECK_FALSE(ThProv().LandDropAfterDrawEngine(s, 0));
    }
    {   // a Reliquary Tower already out: likewise
        const GameState s = BoardA2(18, kSixIslands, { "Reliquary Tower" });
        CHECK_FALSE(ThProv().LandDropAfterDrawEngine(s, 0));
    }
    {   // Treasure Hunt not castable without the drop (every source tapped)
        GameState s = BoardA2(18, kSixIslands);
        for (Permanent& p : s.battlefield) { p.tapped = true; }
        CHECK_FALSE(ThProv().LandDropAfterDrawEngine(s, 0));
    }
}

TEST_CASE("LandDropAfterDrawEngine: a payable Throes also holds the land drop")
{
    const std::int8_t old = heurarm::t_arm[heurarm::TH_HOLD_THROES];
    struct Restore { std::int8_t old; ~Restore() { heurarm::t_arm[heurarm::TH_HOLD_THROES] = old; } } restore{old};
    GameState s = BoardA2(18, kSixIslands);
    auto& hand = s.players[0].hand;
    hand.erase(std::remove_if(hand.begin(), hand.end(), [](const Card& c)
        { return c.m_name == kTH; }), hand.end());
    hand.push_back(CardThd("Throes of Chaos", 100));
    heurarm::t_arm[heurarm::TH_HOLD_THROES] = 0;
    CHECK_FALSE(ThProv().LandDropAfterDrawEngine(s, 0));
    heurarm::t_arm[heurarm::TH_HOLD_THROES] = 1;
    CHECK(ThProv().LandDropAfterDrawEngine(s, 0));

    // A blue-starved Treasure Hunt must not mask a payable red Throes.
    hand.push_back(CardThd(kTH, 101));
    for (Permanent& p : s.battlefield)
    { if (p.card.IsLand()) { p.card = CardThd("Mountain", p.card.m_number); } }
    CHECK(ThProv().LandDropAfterDrawEngine(s, 0));

    s.battlefield[0].tapped = true;
    CHECK_FALSE(ThProv().LandDropAfterDrawEngine(s, 0));
}

TEST_CASE("Treasure Hunt reviewed cast arm orders opaque hand casts after Land's Edge")
{
    EnsureCardsThd();
    GameState s = BoardA2(18, kSixIslands);
    TurnSolver::Plan p;
    for (const char* name : { "Throes of Chaos", kTH, kLE })
    {
        const CardDefinition& d = DefThd(name);
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = name;
        a.def = &d;
        a.cost = d.card.m_mana_cost;
        p.actions.push_back(a);
    }
    const std::int8_t old = heurarm::t_arm[heurarm::TH_CAST_ORDER];
    struct Restore { std::int8_t old; ~Restore() { heurarm::t_arm[heurarm::TH_CAST_ORDER] = old; } } restore{old};
    heurarm::t_arm[heurarm::TH_CAST_ORDER] = 0;
    CHECK_FALSE(ThProv().OrderOpaqueCastsByRank());
    heurarm::t_arm[heurarm::TH_CAST_ORDER] = 1;
    CHECK(ThProv().OrderOpaqueCastsByRank());
    const std::vector<std::string> expected = { kLE, kTH, "Throes of Chaos" };
    CHECK(TurnSolver::PlanCastOrderNames(s, p) == expected);
}

TEST_CASE("d0 one applier: the drop held for Treasure Hunt is played that main when Treasure Hunt is not cast")
{
    GameState s = BoardA2(18, kSixIslands);
    AIEngine  eng;
    CHECK(PlayMain1(eng, s));
    CHECK(OnBattlefieldThd(s, kLE));
    CHECK(s.players[0].lands_played_this_turn == 1);
    CHECK(InHandThd(s, kTH) == 0);
}

TEST_CASE("d0 one applier: a held drop that is marginal Land's Edge ammo for lethal stays held")
{
    // Opponent on 8: four lands are exactly lethal, so the drop stays open and
    // Land's Edge spends the lands as damage in this main.
    GameState s = BoardA2(8, { "Gideon, Ally of Zendikar" });
    AIEngine  eng;
    PlayMain1(eng, s);
    REQUIRE(OnBattlefieldThd(s, kLE));   // the shape under test: Land's Edge cast, Treasure Hunt not
    REQUIRE(InHandThd(s, kTH) == 1);
    CHECK(s.players[0].lands_played_this_turn == 0);
    CHECK(s.players[1].life <= 0);
}
