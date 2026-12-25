// Unit tests for the WILD PAIR USER rulings of 2026-12-25 (docs/design/analysis-Wild Pair.md, "USER rulings of
// 2026-12-25"). Written under the CPU-free phase rule (no build, no run): syntax-checked only.
//  (c) "Dreadnoughts should only sacrifice other Dreadnoughts off Wild Pair. It should be pruned in casting because it is
//      literally strictly worse in Goldfish." -- WildPairProvider::PruneSacPowerMenu / CollectedActionAllowed
//      (MTG_WILDPAIR_DREADNOUGHT_PRUNE, default ON).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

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
int PutWR(GameState& s, const std::string& name, int number, bool fresh)
{
    Permanent p;
    p.card              = DwR(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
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
