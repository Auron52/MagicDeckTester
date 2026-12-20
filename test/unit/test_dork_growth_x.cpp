// {X} sizing with SAME-PLAN scaled-dork growth + the Wirewood Lodge burst. USER 2026-10-06,
// references/suboptimal/Selesnya_Lifegain/v1-avatar-alchemist/claude_s4_gi3.json T6: "I was only able to do X=8 on T6 when
// I had enough on board for up to X=10." Board: Blossoming Sands, Brushland, Wirewood Lodge, Llanowar
// Elves, two Elvish Archdruids; hand Llanowar Elves + Genesis Wave. Cast the Elf first (4 Elves):
// Sands 1 + Brushland 1 + Llanowar 1 + Archdruids 4 + 4 + the Lodge burst re-tapping an Archdruid
// (4, less its {G}) = 14, minus the Elf's {G} = 13 = {X}{G}{G}{G} at X = 10. The X range used to be
// sized on the un-grown board (X <= 8) and the burst's growth was credited nowhere.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/GameSetup.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

const CardDefinition& DefDG(const std::string& name)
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

void PutDG(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = DefDG(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}

GameState LodgeBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 6;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    PutDG(s, "Blossoming Sands", 1);
    PutDG(s, "Brushland", 2);
    PutDG(s, "Wirewood Lodge", 3);
    PutDG(s, "Llanowar Elves", 4);
    PutDG(s, "Elvish Archdruid", 5);
    PutDG(s, "Elvish Archdruid", 6);
    for (const char* n : {"Llanowar Elves", "Genesis Wave"})
    {
        Card c = DefDG(n).card; c.m_number = 10 + static_cast<int>(s.players[0].hand.size());
        s.players[0].hand.push_back(c);
    }
    for (int k = 0; k < 30; ++k)
    { Card c = DefDG("Forest").card; c.m_number = 900 + k; s.players[0].library.push_back(c); }
    return s;
}

int WaveX(const TurnSolver::Plan& p, bool& with_elf)
{
    int x = -1; with_elf = false;
    for (const Action& a : p.actions)
    {
        if (a.kind != Action::Kind::CastFromHand) { continue; }
        if (a.card_name.str() == "Genesis Wave") { x = a.chosen_x; }
        if (a.card_name.str() == "Llanowar Elves") { with_elf = true; }
    }
    return x;
}

}   // namespace

TEST_CASE("Genesis Wave X counts same-plan Elf growth and the Lodge burst: X=10 offered and paid")
{
    GameState s = LodgeBoard();
    int best_with_elf = -1, best_alone = -1;
    const TurnSolver::Plan* pick = nullptr;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    for (const TurnSolver::Plan& p : plans)
    {
        bool elf = false;
        const int x = WaveX(p, elf);
        if (x < 0) { continue; }
        if (elf && x > best_with_elf) { best_with_elf = x; pick = &p; }
        if (!elf && x > best_alone) { best_alone = x; }
    }
    CHECK(best_with_elf == 10);   // was 8
    CHECK(best_alone == 8);       // the Wave alone keeps its own un-grown max: 11 = lands 2 + Elf 1 + Archdruids 3+3 + burst (3-1)
    REQUIRE(pick != nullptr);
    GameState after = s;
    TurnSolver::ApplyPlan(after, *pick, true);
    // X = 10 reveals ten Forests: all ten land on the battlefield (MV 0 <= X).
    int forests = 0;
    for (const Permanent& p : after.battlefield) { if (p.card.m_name.str() == "Forest") { ++forests; } }
    CHECK(forests == 10);
}

// THE SIGNATURE KEYS EVERY {X} (2026-11-26, CastKeysX in TurnSolver.cpp). The Wave branch offers the un-grown max
// (8) and the grown max (10) for the same cast set {Llanowar Elves, Genesis Wave}; both are payable once the Elf
// grows the Archdruids. The autonomous plan-dedup signature used to key the Wave's X only behind an Elves-only
// opt-in, so for every other provider the two plans shared one signature and the dedup kept ONE of them -- the
// other X was unfindable at any depth or budget. Both must survive now, under the default (generic) provider.
TEST_CASE("Plan dedup keeps two plans that differ only in Genesis Wave's X (every provider)")
{
    GameState s = LodgeBoard();
    std::vector<int> xs_with_elf;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool elf = false;
        const int x = WaveX(p, elf);
        if (x < 0 || !elf) { continue; }
        int casts = 0;
        for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { ++casts; } }
        if (casts == 2) { xs_with_elf.push_back(x); }
    }
    CHECK(std::find(xs_with_elf.begin(), xs_with_elf.end(), 8) != xs_with_elf.end());
    CHECK(std::find(xs_with_elf.begin(), xs_with_elf.end(), 10) != xs_with_elf.end());
}

// THE FLOAT IS COUNTED ONCE (MTG_NO_FLOAT_LEFTOVER aside). AvailableManaPool already credits the floating reserve, and
// the Wave branch used to add it again: three Forests + two banked {G} (5 mana) sized the max-only X at 4, an X the
// real payer cannot fund, instead of the payable X = 2.
TEST_CASE("Genesis Wave X counts the floating reserve once")
{
    REQUIRE(FloatLeftoverManaEnabled());
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 3; ++k) { PutDG(s, "Forest", 1 + k); }
    s.floating_mana.green = 2;
    { Card c = DefDG("Genesis Wave").card; c.m_number = 10; s.players[0].hand.push_back(c); }
    for (int k = 0; k < 30; ++k)
    { Card c = DefDG("Forest").card; c.m_number = 900 + k; s.players[0].library.push_back(c); }
    REQUIRE(AvailableManaPool(s).Total() == 5);
    int best = -1;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool elf = false;
        best = std::max(best, WaveX(p, elf));
    }
    CHECK(best == 2);
}
