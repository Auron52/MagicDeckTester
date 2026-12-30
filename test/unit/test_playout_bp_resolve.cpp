// Unit tests for MTG_PLAYOUT_BP_RESOLVE (Recursion I16, Q28; TurnSolver playoutbp): beyond the horizon the greedy
// playout's main 1 applies the breakpoint rule -- a plan that brought NEW options (a drawn card, a castable flashback)
// is followed by one greedy re-solve, applied only if it uses a new option. The USER (2026-12-26): "I consider it a bug
// if we have to open main 2 just to reconsider options."
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <string>
#include <vector>

namespace
{

void EnsureCardsLoaded()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

struct ArmScope
{
    heurarm::Slot s;
    explicit ArmScope(heurarm::Slot slot, int v) : s(slot) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmScope() { heurarm::t_arm[s] = -1; }
};

constexpr int kMaxTurns = 8;

// Turn 5, Recursion's pre-combat main, land drop spent, seven untapped Mountains (Looting, its flashback, and a
// three-mana spell); hand: Faithless Looting and two
// Mountains; the library top is `top` then Mountains. No creatures, no post-combat main (the USER's restricted main 2).
GameState LootingBoard(int opp_life, const std::vector<std::string>& top)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = opp_life;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Recursion/Recursion.cod")));
    s.uses_second_main = false;
    int n = 900;
    for (const std::string& t : top) { Card c = Def(t).card; c.m_number = n++; s.players[0].library.push_back(c); }
    for (int k = 0; k < 20; ++k) { Card c = Def("Mountain").card; c.m_number = n++; s.players[0].library.push_back(c); }
    for (int k = 0; k < 7; ++k)
    {
        Permanent p;
        p.card = Def("Mountain").card; p.card.m_number = 50 + k;
        p.controller_index = 0; p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    for (const char* h : { "Faithless Looting", "Mountain", "Mountain" })
    { Card c = Def(h).card; c.m_number = 10 + static_cast<int>(s.players[0].hand.size()); s.players[0].hand.push_back(c); }
    return s;
}

int Playout(const GameState& s, int arm)
{
    ArmScope a(heurarm::PLAYOUT_BP_RESOLVE, arm);
    TurnSolver::ClearPerGameCaches();
    // depth 0: every turn of this rollout is beyond the horizon (the greedy playout).
    return TurnSolver::SimulateToEndForTest(s, /*depth=*/0, kMaxTurns, /*cutoff=*/kMaxTurns, /*second_main=*/false);
}

}   // namespace

TEST_CASE("Playout breakpoint rule: a card the playout's main-1 plan draws is cast in the same main")
{
    EnsureCardsLoaded();
    // Looting draws Collective Defiance (3 to the opponent, who is at 3): castable with the Mountains left. Without the
    // rule the greedy main 1 ends after its Looting plan and the Defiance waits for turn 6 (no post-combat main).
    const GameState s = LootingBoard(3, { "Collective Defiance", "Mountain" });
    const int off = Playout(s, 0);
    const int on  = Playout(s, 1);
    CAPTURE(off);
    CHECK(off == 6);          // the defect: the drawn Defiance waits for the next turn
    CHECK(on == 5);           // the drawn Defiance kills in this main
}

TEST_CASE("Playout breakpoint rule: nothing new, nothing re-solved -- the playout is unchanged")
{
    EnsureCardsLoaded();
    // Looting draws two Mountains with the land drop spent: no new option, so both arms play the same rollout.
    const GameState s = LootingBoard(20, { "Mountain", "Mountain" });
    CHECK(Playout(s, 1) == Playout(s, 0));
}

TEST_CASE("Playout breakpoint rule: a land the main-1 plan draws, with the drop still open, is played in the same main")
{
    EnsureCardsLoaded();
    // I17: three Mountains, the land drop OPEN, no land in hand (Faithless Looting, Krovikan Horror, Squee). Looting
    // (R) draws a Mountain and Collective Defiance and discards the two creatures; Defiance (1RR) then needs the drawn
    // Mountain's mana. A depth-0 plan leaves its land to the executor's greedy land fallback, so before the fix the
    // re-solve read as old-only / empty and the drawn Mountain waited a turn with the drop unused.
    GameState s = LootingBoard(3, { "Mountain", "Collective Defiance" });
    s.players[0].lands_played_this_turn = 0;
    s.battlefield.resize(3);
    s.players[0].hand.clear();
    for (const char* h : { "Faithless Looting", "Krovikan Horror", "Squee, Goblin Nabob" })
    { Card c = Def(h).card; c.m_number = 10 + static_cast<int>(s.players[0].hand.size()); s.players[0].hand.push_back(c); }
    const int off = Playout(s, 0);
    const int on  = Playout(s, 1);
    CAPTURE(off);
    CHECK(off == 6);          // the drawn Mountain waits for turn 6, and Defiance with it
    CHECK(on == 5);           // the drawn Mountain is played as the turn's drop and Defiance kills in this main
}
// A real game's zone card: name only, empty type mask (what DeckLoader::MakePlaceholder builds).
Card Placeholder(const std::string& name, int number)
{
    Card c;
    c.m_name = CardDatabase::Instance().CanonicalName(name);
    c.RehashName();
    c.m_number = number;
    return c;
}

TEST_CASE("Playout breakpoint rule: real games hold NAME-ONLY placeholder cards -- a drawn land is still a land")
{
    EnsureCardsLoaded();
    // I18: hand / library cards in a real game are name-only placeholders (empty type mask), so a raw Card::IsLand()
    // reads false for every land in hand. Before the ZoneCard fix the drawn-land path (land_ev) never fired in real
    // play, and a drawn land counted as a zero-cost castable spell. The drawn-land case above, rebuilt with placeholder
    // library and hand cards: the drawn Mountain must still be played as the drop and Defiance kill.
    GameState s = LootingBoard(3, { "Mountain", "Collective Defiance" });
    s.players[0].lands_played_this_turn = 0;
    s.battlefield.resize(3);
    for (Card& c : s.players[0].library) { c = Placeholder(c.m_name.str(), c.m_number); }
    s.players[0].hand.clear();
    for (const char* h : { "Faithless Looting", "Krovikan Horror", "Squee, Goblin Nabob" })
    { s.players[0].hand.push_back(Placeholder(h, 10 + static_cast<int>(s.players[0].hand.size()))); }
    REQUIRE_FALSE(s.players[0].hand.front().IsLand());
    REQUIRE_FALSE(Placeholder("Mountain", 1).IsLand());   // the placeholder premise
    const int off = Playout(s, 0);
    const int on  = Playout(s, 1);
    CAPTURE(off);
    CHECK(off == 6);
    CHECK(on == 5);
}

// I18: Niv gi 85's T5 rollout board (OFF's win=5 playout start at seed 52085: Curiosity on Tandem Lookout, hand Spirebluff
// Canal / Remand / Ponder). OFF casts Ponder in main 1 and kills in main 2 (Niv-Mizzet drawn in combat by Curiosity, then
// Ponder starts the loop). The I17 lead -- the rule's main-1 re-solve loses that kill -- is REFUTED here: under the I17
// scope (every deck) both arms read 5 for three library orders. Niv has a full playout main 2, so since I18 the rule
// does not run there at all (scope: no full post-combat main); both arms must read 5 either way.
TEST_CASE("Playout breakpoint rule: Niv gi 85 T5 board -- a full-main-2 deck kills T5 under both arms")
{
    EnsureCardsLoaded();
    for (const auto& top : std::vector<std::vector<std::string>>{
             { "Ponder", "Niv-Mizzet, the Firemind", "Brainstorm" },
             { "Niv-Mizzet, the Firemind", "Ponder", "Island" },
             { "Island", "Ponder", "Niv-Mizzet, the Firemind" } })
    {
        GameState s;
        s.active_player_index = 0;
        s.turn_number         = 5;
        s.phase               = Phase::PreCombatMain;
        s.players[0].life     = gamesetup::StartingLife();
        s.players[1].life     = 18;
        s.players[0].lands_played_this_turn = 0;
        s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
            ResolveHeuristicDefaultsPath("decks/NivMizzetCombo/NivMizzetCombo.cod")));
        s.uses_second_main = true;
        int n = 900;
        for (const std::string& t : top) { Card c = Def(t).card; c.m_number = n++; s.players[0].library.push_back(c); }
        for (int k = 0; k < 20; ++k) { Card c = Def("Island").card; c.m_number = n++; s.players[0].library.push_back(c); }
        for (int k = 0; k < 10; ++k) { Card c = Def("Island").card; c.m_number = 700 + k; s.players[1].library.push_back(c); }
        int num = 50;
        int lookout = 0;
        for (const char* b : { "Island", "Cascade Bluffs", "Izzet Signet", "Saprazzan Skerry", "Tandem Lookout",
                               "Saprazzan Skerry", "Curiosity", "Izzet Signet" })
        {
            Permanent p;
            p.card = Def(b).card; p.card.m_number = num++;
            p.controller_index = 0; p.owner_index = 0;
            if (std::string(b) == "Saprazzan Skerry") { p.counters.Add(Counter::Type::Depletion, 2); }
            if (std::string(b) == "Tandem Lookout") { lookout = p.card.m_number; }
            if (std::string(b) == "Curiosity") { p.aura_attached_to = lookout; }
            s.battlefield.push_back(p);
        }
        for (const char* h : { "Spirebluff Canal", "Remand", "Ponder" })
        { Card c = Def(h).card; c.m_number = 10 + static_cast<int>(s.players[0].hand.size()); s.players[0].hand.push_back(c); }
        auto run = [&](int arm)
        {
            ArmScope a(heurarm::PLAYOUT_BP_RESOLVE, arm);
            TurnSolver::ClearPerGameCaches();
            return TurnSolver::SimulateToEndForTest(s, 0, kMaxTurns, kMaxTurns, /*second_main=*/true);
        };
        const int off = run(0), on = run(1);
        CAPTURE(top[0]);
        CHECK(off == 5);
        CHECK(on == 5);
    }
}
