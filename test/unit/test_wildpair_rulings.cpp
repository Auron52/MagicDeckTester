// Unit tests for the WILD PAIR USER rulings of 2026-12-25 (docs/design/analysis-Wild Pair.md, "USER rulings of
// 2026-12-25"). Written under the CPU-free phase rule (no build, no run): syntax-checked only.
//  (c) "Dreadnoughts should only sacrifice other Dreadnoughts off Wild Pair. It should be pruned in casting because it is
//      literally strictly worse in Goldfish." -- WildPairProvider::PruneSacPowerMenu / CollectedActionAllowed
//      (MTG_WILDPAIR_DREADNOUGHT_PRUNE, default ON).
//  (d) "We should actually prune Ashen Rider's trigger to one of the opponent's permanents as long as they have some. I
//      suppose we should prioritize creatures, largest first, and then lands." -- WildPairProvider::CastTriggerTargetOrder
//      / ExileTargetTriggerOneOpponentPick (MTG_WILDPAIR_RIDER_PRUNE, default ON).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
void LoadWpR()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DwR(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
int PutWR(GameState& s, const std::string& name, int number, bool fresh, int controller = 0)
{
    Permanent p;
    p.card              = DwR(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = fresh;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
template <typename Zone>
void ZoneWR(Zone& zone, const std::string& name, int number)
{
    Card c = DwR(name).card;
    c.m_number = number;
    zone.push_back(c);
}
Action CastWR(const std::string& name)
{
    Action a;
    a.kind       = Action::Kind::CastFromHand;
    a.card_name  = name;
    a.def        = &DwR(name);
    a.hand_index = -1;
    a.cost       = DwR(name).card.m_mana_cost;
    return a;
}
GameState FreshWR()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}
const char* const kDread = "Phyrexian Dreadnought";
const char* const kRiderR = "Ashen Rider";

bool OnBoardWR(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}
// The ranks the last champion-stream event offered (the probe-and-fan's view of the Rider's trigger).
thread_local int g_wr_last_ranks = -1;
void RecordRanksWR(int, int ranks, bool, int) { g_wr_last_ranks = ranks; }

// Enter a Rider (ours) and drain its exile trigger under `pins`, with the champion-stream probe recording the rank count.
void EnterRiderWR(GameState& s, int number, std::vector<int> pins)
{
    const int r = PutWR(s, kRiderR, number, /*fresh=*/true);
    g_prophets_champion_pins = &pins;
    g_prophets_champion_cursor = 0;
    g_champion_stream_probe = &RecordRanksWR;
    g_wr_last_ranks = -1;
    FireOwnEtbTriggers(s, 0, r, std::string(), -1);
    DrainPendingEtbBounces(s);
    g_champion_stream_probe = nullptr;
    g_prophets_champion_pins = nullptr;
    g_prophets_champion_cursor = 0;
}
}   // namespace

TEST_CASE("Wild Pair (c): the Dreadnought menu is the one fresh partner Dreadnought, with no decline")
{
    LoadWpR();
    GameState s = FreshWR();
    const int old_horror = PutWR(s, "Hunted Horror", 10, /*fresh=*/false);
    const int rhonas     = PutWR(s, "Rhonas the Indomitable", 11, false);
    const int a          = PutWR(s, kDread, 20, /*fresh=*/true);    // the cast one
    const int b          = PutWR(s, kDread, 21, /*fresh=*/true);    // fetched by Wild Pair; its trigger resolves first
    WildPairProvider wp;
    std::vector<std::vector<int>> menu{ { old_horror, rhonas }, { a }, { b }, { a, old_horror } };
    // B's trigger (entrant 21): only "sacrifice A"; the decline is dropped.
    CHECK(wp.PruneSacPowerMenu(s, 0, 21, menu));
    REQUIRE(menu.size() == 1u);
    CHECK(menu.front() == std::vector<int>{ a });
}

TEST_CASE("Wild Pair (c): with no fresh partner the Dreadnought sacrifices itself (empty menu)")
{
    LoadWpR();
    GameState s = FreshWR();
    const int old_horror = PutWR(s, "Hunted Horror", 10, false);
    const int old_dread  = PutWR(s, kDread, 12, /*fresh=*/false);   // attack-ready: never traded for a sick one
    PutWR(s, kDread, 20, true);                                     // the entrant
    WildPairProvider wp;
    std::vector<std::vector<int>> menu{ { old_horror, old_dread }, { old_dread } };
    CHECK_FALSE(wp.PruneSacPowerMenu(s, 0, 20, menu));
    CHECK(menu.empty());
}

TEST_CASE("Wild Pair (c): a Dreadnought cast is offered only when its Wild Pair trigger can fetch another")
{
    LoadWpR();
    WildPairProvider wp;
    REQUIRE(wp.RestrictsCollectedActions());
    const Action dread = CastWR(kDread);
    const Action horror = CastWR("Hunted Horror");
    {
        GameState s = FreshWR();
        ZoneWR(s.players[0].library, kDread, 30);
        CHECK_FALSE(wp.CollectedActionAllowed(s, dread, true));      // no Wild Pair anywhere
        CHECK(wp.CollectedActionAllowed(s, horror, true));           // other casts untouched
    }
    {
        GameState s = FreshWR();
        ZoneWR(s.players[0].library, kDread, 30);
        ZoneWR(s.players[0].hand, "Wild Pair", 31);
        CHECK(wp.CollectedActionAllowed(s, dread, true));            // Wild Pair castable first in the same plan
    }
    {
        GameState s = FreshWR();
        PutWR(s, "Wild Pair", 31, false);
        CHECK_FALSE(wp.CollectedActionAllowed(s, dread, false));     // no Dreadnought left to fetch
        ZoneWR(s.players[0].library, kDread, 30);
        CHECK(wp.CollectedActionAllowed(s, dread, false));
    }
}

TEST_CASE("Wild Pair (d): the Rider's target order is the opponent's creatures largest first, then its lands, then ours")
{
    LoadWpR();
    GameState s = FreshWR();
    const int our_forest = PutWR(s, "Forest", 10, false);
    const int opp_forest = PutWR(s, "Forest", 201, false, /*controller=*/1);
    const int opp_rhonas = PutWR(s, "Rhonas the Indomitable", 202, false, 1);   // 5/5
    const int opp_horror = PutWR(s, "Hunted Horror", 203, false, 1);            // 7/7 (the card itself is not protected)
    const int our_horror = PutWR(s, "Hunted Horror", 11, false);
    WildPairProvider wp;
    std::vector<int> reps{ our_forest, opp_forest, opp_rhonas, opp_horror, our_horror };
    wp.CastTriggerTargetOrder(s, 0, /*destroy=*/false, reps);
    REQUIRE(reps.size() == 5u);
    CHECK(reps[0] == opp_horror);   // largest opposing creature first
    CHECK(reps[1] == opp_rhonas);
    CHECK(reps[2] == opp_forest);   // then its land
    CHECK(reps[3] == our_forest);   // our side keeps the base order (lands before creatures)
    CHECK(reps[4] == our_horror);
    CHECK(wp.ExileTargetTriggerOneOpponentPick(s, 0));
}

TEST_CASE("Wild Pair (d): with an opposing target the Rider's trigger is ONE option -- the front -- even under a pin")
{
    LoadWpR();
    WildPairProvider wp;
    GameState s = FreshWR();
    s.m_provider = &wp;
    PutWR(s, "Forest", 201, false, 1);
    PutWR(s, "Rhonas the Indomitable", 202, false, 1);
    PutWR(s, "Forest", 10, false);
    EnterRiderWR(s, 4, { 2 });           // a stale pin for rank 2 is ignored
    CHECK(g_wr_last_ranks == 1);          // the probe-and-fan sees one option: no fan
    CHECK_FALSE(OnBoardWR(s, 202));       // the opposing creature is exiled
    CHECK(OnBoardWR(s, 201));
    CHECK(OnBoardWR(s, 10));
    CHECK(OnBoardWR(s, 4));
}

TEST_CASE("Wild Pair (d): only an opposing land -> it is the one option; no opposing target -> our side stays searched")
{
    LoadWpR();
    WildPairProvider wp;
    {
        GameState s = FreshWR();
        s.m_provider = &wp;
        PutWR(s, "Forest", 201, false, 1);
        PutWR(s, "Forest", 10, false);
        EnterRiderWR(s, 4, { 1 });
        CHECK(g_wr_last_ranks == 1);
        CHECK_FALSE(OnBoardWR(s, 201));
        CHECK(OnBoardWR(s, 10));
    }
    {
        GameState s = FreshWR();
        s.m_provider = &wp;
        PutWR(s, "Forest", 10, false);    // ours only: the Rider itself and the Forest are both searched
        EnterRiderWR(s, 4, { 1 });
        CHECK(g_wr_last_ranks == 2);
        CHECK(OnBoardWR(s, 10));          // base order: our untapped land (tier 3) before our creature (tier 4) ...
        CHECK_FALSE(OnBoardWR(s, 4));     // ... so rank 1 is the Rider itself
    }
}
