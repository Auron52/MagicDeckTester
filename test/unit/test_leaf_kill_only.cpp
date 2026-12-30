// Unit tests for MTG_LEAF_KILL_ONLY (Vampires search-cost round 2, agent R; docs/design/vampires-search-cost-2.md):
// on the turn a horizon rollout's cutoff ends, only a THIS-TURN kill can change its answer, so the per-turn
// solves there skip every candidate's next-turn rollout. Each case runs the same rollout with the scope
// armed (default) and with the heurarm slot pinned to 0, and checks the answers agree and the scope armed
// exactly where the rule says.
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
#include <limits>

namespace
{

void EnsureCardsLoaded()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(
            ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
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

// Turn 6, our pre-combat main with the land drop spent; a library of Swamps (every draw is a land, so the
// future is predictable); the Vampires provider.
GameState Fresh(int opp_life)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = opp_life;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Vampires/Vampires.cod")));
    for (int k = 0; k < 20; ++k)
    {
        Card c = Def("Swamp").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

void Put(GameState& s, const std::string& name, int number, bool sick = false)
{
    Permanent p;
    p.card              = Def(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
}

void Hand(GameState& s, const std::string& name, int number)
{
    Card c = Def(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

struct ArmScope   // pin one heurarm slot for the scope
{
    heurarm::Slot s;
    explicit ArmScope(heurarm::Slot slot, int v) : s(slot) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmScope() { heurarm::t_arm[s] = -1; }
};

constexpr int kMaxTurns = 8;

struct Both { int on; int off; TurnSolver::KillOnlyTally t_on; TurnSolver::KillOnlyTally t_off; };

Both Run(const GameState& s, int cutoff, bool second_main = true)
{
    // Each arm is a fresh GAME: the game-persistent caches (E3's rollout map among them) would otherwise answer
    // an arm from an earlier arm's or an earlier test case's rollouts, and the tallies would count no rollout.
    Both b{};
    TurnSolver::ClearPerGameCaches();
    b.on = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, cutoff, second_main, &b.t_on);
    {
        ArmScope off(heurarm::LEAF_KILL_ONLY, 0);
        TurnSolver::ClearPerGameCaches();
        b.off = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, cutoff, second_main, &b.t_off);
    }
    return b;
}

// A board with several castable plans this turn and no way to kill a 20-life opponent today.
GameState NoKillBoard()
{
    GameState s = Fresh(20);
    for (int k = 0; k < 4; ++k) { Put(s, "Swamp", 50 + k); }
    Put(s, "Blackcleave Cliffs", 60);
    Put(s, "Bloodghast", 1);
    Hand(s, "Falkenrath Gorger", 10);
    Hand(s, "Legion Lieutenant", 11);
    Hand(s, "Markov Baron", 12);
    Hand(s, "Stromkirk Condemned", 13);
    return s;
}

// MAZE'S END'S END-STEP WIN (KillOnlyBoundaryEndsGame, TurnSolver.cpp). MTG_LEAF_KILL_ONLY_VERIFY found 6 mismatches
// in 1,581 Maze's End rollouts under MTG_LEAF_KILL_ONLY_NOM2=1 (2026-11-25, seed 48418000 gi0-11 d1 b0), and this is
// their shape: Maze's End in HAND beside Manabond and Amulet of Vigor. Turn 5, land drop spent; nine Gates with
// different names in play; a tenth name in the library. No main phase can win (Maze's End cannot be played). At the
// end step Manabond puts Maze's End onto the battlefield, Amulet untaps it, and its off-main activation fetches the
// tenth Gate -- a win THIS turn (SimulateEndAndStartNextTurn returns before the counter advances). Only three Gates are
// untapped, so a line that casts Sylvan Scrying cannot pay the {3}: the kill-only skip used to drop every candidate as
// "did not kill this turn" and fall back to the solve's first candidate, whose replay did not win.
GameState MazeEndStepWinBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.uses_second_main    = false;
    s.deck_has_crossing_land_put = true;
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Maze's End/Maze's End.cod")));
    int n = 1;
    for (const char* g : { "Azorius Guildgate", "Rakdos Guildgate", "Golgari Guildgate", "Dimir Guildgate",
                           "Orzhov Guildgate", "Boros Guildgate", "Selesnya Guildgate", "Simic Guildgate",
                           "Gruul Guildgate" })
    {
        Put(s, g, n);
        s.battlefield.back().tapped = n <= 6;   // three untapped: exactly Maze's End's {3}
        ++n;
    }
    Put(s, "Manabond", 21);
    Put(s, "Amulet of Vigor", 22);
    Hand(s, "Maze's End", 30);
    Hand(s, "Sylvan Scrying", 31);   // castable, cannot win: spending its {1}{G} leaves the activation short
    Card izzet = Def("Izzet Guildgate").card;
    izzet.m_number = 40;
    s.players[0].library.push_back(izzet);
    for (int k = 0; k < 12; ++k)
    {
        Card c = Def("Forest").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

}   // namespace

TEST_CASE("Leaf kill-only: at a slack-0 leaf with no kill this turn, both arms return no-win and the scope skips rollouts")
{
    EnsureCardsLoaded();
    const GameState s = NoKillBoard();
    const Both b = Run(s, /*cutoff=*/6);
    CHECK(b.on == kMaxTurns + 1);
    CHECK(b.off == kMaxTurns + 1);
    CHECK(b.t_on.armed == 1);       // armed on the one turn the cutoff leaves
    CHECK(b.t_on.skipped > 0);      // ...and it actually skipped candidate rollouts
    CHECK(b.t_off.armed == 0);      // =0: never armed
    CHECK(b.t_off.skipped == 0);
}

TEST_CASE("Leaf kill-only: a this-turn kill is found under the scope exactly as without it")
{
    EnsureCardsLoaded();
    GameState s = NoKillBoard();
    s.players[1].life = 2;          // Bloodghast's attack alone is lethal
    const Both b = Run(s, /*cutoff=*/6);
    CHECK(b.off == 6);
    CHECK(b.on == 6);
    CHECK(b.t_on.armed == 1);
}

TEST_CASE("Leaf kill-only: a kill only NEXT turn is no-win at cutoff 6 and the same win at cutoff 7 (armed on turn 7 only)")
{
    EnsureCardsLoaded();
    GameState s = Fresh(2);
    for (int k = 0; k < 3; ++k) { Put(s, "Swamp", 50 + k); }
    Put(s, "Legion Lieutenant", 1, /*sick=*/true);   // summoning-sick (no haste): lethal next turn only
    Hand(s, "Falkenrath Gorger", 10);          // uncastable (no red), keeps the candidate list honest
    {
        const Both b = Run(s, /*cutoff=*/6);
        CHECK(b.on == kMaxTurns + 1);
        CHECK(b.off == kMaxTurns + 1);
        CHECK(b.t_on.armed == 1);
    }
    {
        const Both b = Run(s, /*cutoff=*/7);
        CHECK(b.off == 7);
        CHECK(b.on == b.off);
        CHECK(b.t_on.armed == 1);   // turn 6 is not the last turn (slack 1); turn 7 is
    }
}

TEST_CASE("Leaf kill-only: a full-horizon rollout and a deck without a searched second main never arm")
{
    EnsureCardsLoaded();
    const GameState s = NoKillBoard();
    {
        // cutoff == max_turns: the natural horizon exit grades the final state, so the pick matters.
        const Both b = Run(s, /*cutoff=*/kMaxTurns);
        CHECK(b.on == b.off);
        CHECK(b.t_on.armed == 0);
    }
    {
        // A deck that does not search its second main: off under MTG_LEAF_KILL_ONLY_NOM2=0 (the old gate)...
        ArmScope nom2(heurarm::LEAF_KILL_ONLY_NOM2, 0);
        const Both b = Run(s, /*cutoff=*/6, /*second_main=*/false);
        CHECK(b.on == b.off);
        CHECK(b.t_on.armed == 0);
    }
}

TEST_CASE("Leaf kill-only NOM2: by DEFAULT a non-Cyclone deck on which no post-combat main can open arms the scope and agrees with the full solve")
{
    EnsureCardsLoaded();
    // No ArmScope: NOM2 is DEFAULT ON for every eligible deck (USER 2026-11-27), and this generic board resolves to a
    // non-Cyclone provider, so the default alone must arm it (it was a Cyclone-only provider opt-in before).
    for (int opp : { 20, 2 })
    {
        CAPTURE(opp);
        GameState s = NoKillBoard();
        s.players[1].life = opp;
        s.uses_second_main = false;
        const Both b = Run(s, /*cutoff=*/6, /*second_main=*/false);
        CHECK(b.on == b.off);
        CHECK(b.t_on.armed == 1);
        if (opp == 20) { CHECK(b.on == kMaxTurns + 1); CHECK(b.t_on.skipped > 0); }
        else           { CHECK(b.on == 6); }
    }
}

// RESTRICTED MAIN 2 (MTG_LEAF_KILL_ONLY_RM2, Recursion I13): Recursion's only post-combat main is the USER's Krovikan
// sacrifice main, opened when the pings are lethal (RecursionProvider::RestrictedSecondMainLive). The kill-only turn arms
// there by default and still finds the main-2 kill; =0 restores the old gate (never armed on such a deck).
GameState RecursionKrovikanBoard(int opp)
{
    GameState s = Fresh(opp);
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Recursion/Recursion.cod")));
    s.uses_second_main = false;
    Put(s, "Mountain", 50);
    Put(s, "Krovikan Horror", 1, /*sick=*/true);   // no attack this turn: the kill can only be the main-2 ping
    Put(s, "Squee, Goblin Nabob", 2, /*sick=*/true);
    Hand(s, "Faithless Looting", 10);
    return s;
}

TEST_CASE("Leaf kill-only RM2: a restricted-main-2 deck arms the scope by default and still finds the main-2 kill")
{
    EnsureCardsLoaded();
    for (int opp : { 1, 20 })
    {
        CAPTURE(opp);
        const GameState s = RecursionKrovikanBoard(opp);
        const Both b = Run(s, /*cutoff=*/6, /*second_main=*/false);
        CHECK(b.on == b.off);
        CHECK(b.t_on.armed == 1);
        if (opp == 1) { CHECK(b.on == 6); }
        else          { CHECK(b.on == kMaxTurns + 1); }
    }
    {
        ArmScope rm2(heurarm::LEAF_KILL_ONLY_RM2, 0);
        const Both b = Run(RecursionKrovikanBoard(1), /*cutoff=*/6, /*second_main=*/false);
        CHECK(b.on == b.off);
        CHECK(b.on == 6);
        CHECK(b.t_on.armed == 0);
    }
}

// EXTRA-TURN DECKS (MTG_LEAF_KILL_ONLY_EXTRA; ledger Q13): Emrakul's cast trigger grants an extra turn of the SAME
// round, where a kill still scores the cutoff. The candidate that leaves the extra turn pending is scored in full;
// every other non-killer is skipped.
TEST_CASE("Leaf kill-only EXTRA: an extra-turn deck arms the scope; an Emrakul cast whose extra turn kills is still found")
{
    EnsureCardsLoaded();
    ArmScope nom2(heurarm::LEAF_KILL_ONLY_NOM2, 1);   // explicit (the default is ON): this case is about EXTRA.
    auto board = [](int opp)
    {
        GameState s = Fresh(opp);
        s.deck_has_extra_turn = true;
        s.uses_second_main = false;
        for (int k = 0; k < 15; ++k) { Put(s, "Swamp", 50 + k); }
        Hand(s, "Emrakul, the Aeons Torn", 10);
        Hand(s, "Legion Lieutenant", 11);
        return s;
    };
    {
        // Emrakul attacks in the extra turn of round 6 for 15: a win AT the cutoff.
        const GameState s = board(15);
        const Both b = Run(s, /*cutoff=*/6, /*second_main=*/false);
        CHECK(b.off == 6);
        CHECK(b.on == 6);
        CHECK(b.t_on.armed >= 1);
    }
    {
        // Out of reach this round: both no-win (the Emrakul candidate is scored through its extra turn).
        const GameState s = board(40);
        const Both b = Run(s, /*cutoff=*/6, /*second_main=*/false);
        CHECK(b.off == kMaxTurns + 1);
        CHECK(b.on == kMaxTurns + 1);
        CHECK(b.t_on.armed >= 1);
    }
    {
        // An extra-turn deck with no extra turn on offer: every non-killer is skipped, as for any deck.
        GameState s = NoKillBoard();
        s.deck_has_extra_turn = true;
        s.uses_second_main = false;
        const Both b = Run(s, /*cutoff=*/6, /*second_main=*/false);
        CHECK(b.on == b.off);
        CHECK(b.on == kMaxTurns + 1);
        CHECK(b.t_on.armed == 1);
        CHECK(b.t_on.skipped > 0);
    }
    {
        // =0: the extra-turn deck never arms (the Q13 default).
        ArmScope ex(heurarm::LEAF_KILL_ONLY_EXTRA, 0);
        const GameState s = board(15);
        TurnSolver::KillOnlyTally t;
        const int w = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, 6, false, &t);
        CHECK(w == 6);
        CHECK(t.armed == 0);
    }
}

TEST_CASE("Leaf kill-only: an own-death deck (Vampires arms it) arms the scope and agrees with the full solve")
{
    EnsureCardsLoaded();
    GameState s = NoKillBoard();
    s.own_death_live = true;
    {
        const Both b = Run(s, /*cutoff=*/6);
        CHECK(b.on == kMaxTurns + 1);
        CHECK(b.off == kMaxTurns + 1);
        CHECK(b.t_on.armed == 1);
        CHECK(b.t_on.skipped > 0);
    }
    s.players[1].life = 2;
    {
        const Both b = Run(s, /*cutoff=*/6);
        CHECK(b.off == 6);
        CHECK(b.on == 6);
    }
}

TEST_CASE("Spent-budget leaf memo: a repeated no-win leaf after the budget is spent costs nothing the second time")
{
    EnsureCardsLoaded();
    GameState s = NoKillBoard();
    s.players[1].life = 60;             // out of reach by the horizon: every cutoff is a no-win
    for (int cutoff : { 6, 7, kMaxTurns })
    {
        CAPTURE(cutoff);
        const TurnSolver::SpentTwice on = TurnSolver::SimulateToEndSpentTwiceForTest(s, 1, kMaxTurns, cutoff, true, 100);
        TurnSolver::SpentTwice off;
        {
            ArmScope o(heurarm::EXH_LEAF_MEMO, 0);
            off = TurnSolver::SimulateToEndSpentTwiceForTest(s, 1, kMaxTurns, cutoff, true, 100);
        }
        CHECK(on.first == kMaxTurns + 1);
        CHECK(on.second == on.first);       // the memo answers exactly what the recompute returns
        CHECK(off.second == off.first);
        CHECK(on.first == off.first);
        CHECK(on.units_first == off.units_first);
        CHECK(off.units_second > 0);        // =0: the spent pass recomputes the leaf
        CHECK(on.units_second == 0);        // on: the second call is the memo's
    }
}

TEST_CASE("Kill-only m2 no-reach: Vampires vouches no post-combat kill, so the kill-only turn skips its m2 search")
{
    EnsureCardsLoaded();
    const long long kBig = 1LL << 40;   // finite (so units are counted), never spent
    for (int opp : { 20, 2 })
    {
        CAPTURE(opp);
        GameState s = NoKillBoard();
        s.players[1].life = opp;        // 2: Bloodghast's attack kills in COMBAT, which the cut leaves alone
        TurnSolver::KillOnlyTally on, off;
        TurnSolver::ClearPerGameCaches();   // each arm a fresh game (see Run)
        const int w_on = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, 6, true, &on, kBig);
        int w_off = 0;
        {
            ArmScope o(heurarm::KO_M2_NO_REACH, 0);
            TurnSolver::ClearPerGameCaches();
            w_off = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, 6, true, &off, kBig);
        }
        CHECK(w_on == w_off);
        CHECK(on.armed == 1);
        if (opp == 20) { CHECK(on.units < off.units); }   // the m2 candidates are not applied
        else           { CHECK(w_on == 6); }
    }
}

TEST_CASE("Edge m2 no-reach: the full-line search skips an edge node's second main and returns the same line")
{
    EnsureCardsLoaded();
    GameState s = NoKillBoard();
    s.players[1].life = 7;              // reachable within the horizon, so the search finds a win and edges appear
    struct R { TurnSolver::SearchLine line; long long edges = 0; long long units = 0; };
    auto run = [&](int arm)
    {
        ArmScope a(heurarm::FSL_EDGE_NO_REACH, arm);
        R r;
        SearchBudget b(1LL << 40);      // finite (so units are counted), never spent
        const long long e0 = TurnSolver::FslEdgeNoReachCountForTest();
        r.line  = TurnSolver::FullSearchLine(s, 3, kMaxTurns, /*second_main=*/true, nullptr, &b);
        r.edges = TurnSolver::FslEdgeNoReachCountForTest() - e0;
        r.units = b.Used();
        return r;
    };
    const R on = run(1), off = run(0);
    CHECK(on.line.win_turn <= kMaxTurns);
    CHECK(on.line.win_turn == off.line.win_turn);
    CHECK(on.line.phases.size() == off.line.phases.size());
    for (std::size_t i = 0; i < on.line.phases.size() && i < off.line.phases.size(); ++i)
    {
        CHECK(on.line.phases[i].is_pre_combat == off.line.phases[i].is_pre_combat);
        CHECK(on.line.phases[i].plan.actions.size() == off.line.phases[i].plan.actions.size());
    }
    CHECK(off.edges == 0);
    CHECK(on.edges > 0);
    CHECK(on.units < off.units);
}

TEST_CASE("Leaf kill-only NOM2: Maze's End's end-step win (Manabond's dump, then the off-main fetch) is found at the cutoff")
{
    EnsureCardsLoaded();
    ArmScope nom2(heurarm::LEAF_KILL_ONLY_NOM2, 1);   // explicit (the default is ON since 2026-11-27)
    const GameState s = MazeEndStepWinBoard();
    const Both b = Run(s, /*cutoff=*/5, /*second_main=*/false);
    CHECK(b.off == 5);          // the full solve: the end step wins this turn
    CHECK(b.on == b.off);       // the kill-only turn finds the same win (it answered kMaxTurns + 1 before the fix)
    CHECK(b.t_on.armed >= 1);   // armed at the cutoff turn (a nested re-solve of the same turn may arm it again)
}

// THE OPPONENT-TURN DECK-OUT (MTG_KO_BOUNDARY_SIM; Mill seed 58077083 gi83). The passive opponent's own turn runs in
// the boundary: it cracks a fetchland, and an Archive Trap we HELD is cast there for {0} and mills 13 -- a deck-out
// credited to this turn that no main phase saw. Hard-casting the Trap now (five Islands pay {3}{U}{U}) leaves one
// card: not a kill, and no Trap for the opponent's fetch. So the full solve's killer is "hold"; the kill-only turn
// must cross the boundary to see it.
namespace
{
GameState MillOpponentTurnTrapBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.uses_second_main    = false;
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Mill/Mill.cod")));
    for (int k = 0; k < 5; ++k) { Put(s, "Island", 50 + k); }
    Hand(s, "Archive Trap", 10);
    for (int k = 0; k < 20; ++k)
    {
        Card c = Def("Swamp").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    s.opponent_library_dealt = true;
    s.opponent_plays_lands   = true;
    Card delta = Def("Polluted Delta").card;
    delta.m_number = 2000;
    s.players[1].hand.push_back(delta);
    for (int k = 0; k < 14; ++k)   // 14: the Trap's 13 now leaves one; the boundary's draw + fetch + free Trap empty it
    {
        Card c = Def(k == 5 ? "Island" : "Counterspell").card;
        c.m_number = 2001 + k;
        s.players[1].library.push_back(c);
    }
    return s;
}
}   // namespace

TEST_CASE("Leaf kill-only NOM2: a deck-out in the opponent's turn (Archive Trap after their fetch) is found at the cutoff")
{
    EnsureCardsLoaded();
    ArmScope nom2(heurarm::LEAF_KILL_ONLY_NOM2, 1);
    ArmScope sim(heurarm::KO_BOUNDARY_SIM, 1);
    const GameState s = MillOpponentTurnTrapBoard();
    const Both b = Run(s, /*cutoff=*/5, /*second_main=*/false);
    CHECK(b.off == 5);          // the full solve: hold the Trap, the opponent's fetch decks them this turn
    CHECK(b.on == b.off);       // the kill-only turn crosses the boundary and finds the same win
    CHECK(b.t_on.armed >= 1);
}

// MTG_LEAF_KILL_ONLY_VERIFY (namespace kov in TurnSolver.cpp): the reference is a forked child that starts at the
// arming point, so the checker (1) catches the opponent-turn deck-out when the boundary sim is OFF, (2) reports it
// clean when the sim is ON, and (3) leaves the parent's answer, units and kill-only tallies exactly as with VERIFY
// off. The old in-process reference failed all three (it spent the parent's budget and fed it its memos).
#if !defined(_WIN32)
namespace
{
struct VerifyScope
{
    VerifyScope() { TurnSolver::SetKillOnlyVerifyForTest(true); }
    ~VerifyScope() { TurnSolver::SetKillOnlyVerifyForTest(false); }
};
}   // namespace

TEST_CASE("Leaf kill-only VERIFY: the forked reference reports a mismatch exactly when the kill-only answer differs")
{
    // The game-level catch (Mill 58077083 gi83, K with the sim off: 2 clean MISMATCHES on the Archive Trap board, KF 0)
    // is in logs/mill-k; this synthetic board happens to be won by the fallback candidate even with the sim off, so
    // here the check is the checker's own contract: mismatches >= 1 iff the kill-only answer != the full solve's.
    EnsureCardsLoaded();
    ArmScope nom2(heurarm::LEAF_KILL_ONLY_NOM2, 1);
    const GameState s = MillOpponentTurnTrapBoard();
    for (int sim : { 0, 1 })
    {
        CAPTURE(sim);
        ArmScope a(heurarm::KO_BOUNDARY_SIM, sim);
        int full = 0;
        {
            ArmScope off(heurarm::LEAF_KILL_ONLY, 0);
            TurnSolver::ClearPerGameCaches();
            full = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, 5, false);
        }
        VerifyScope v;
        TurnSolver::KillOnlyTally t;
        TurnSolver::ClearPerGameCaches();
        const int w = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, 5, false, &t);
        CHECK(full == 5);
        CHECK(t.armed >= 1);
        CHECK(t.verified >= 1);
        CHECK(t.bound == 0);                              // unlimited budget: no pair is cut
        CHECK((t.mismatches > 0) == (w != full));
        if (sim == 1) { CHECK(w == 5); CHECK(t.mismatches == 0); }
    }
}

TEST_CASE("Leaf kill-only VERIFY: inert -- the same answer, units and tallies as with VERIFY off")
{
    EnsureCardsLoaded();
    const long long kBig = 1LL << 40;   // finite (so units are counted), never spent
    struct Case { GameState s; int cutoff; bool m2; };
    ArmScope nom2(heurarm::LEAF_KILL_ONLY_NOM2, 1);
    const Case cases[] = { { NoKillBoard(), 6, true }, { MillOpponentTurnTrapBoard(), 5, false } };
    for (const Case& c : cases)
    {
        TurnSolver::KillOnlyTally off, on;
        TurnSolver::ClearPerGameCaches();
        const int w_off = TurnSolver::SimulateToEndForTest(c.s, 1, kMaxTurns, c.cutoff, c.m2, &off, kBig);
        int w_on = 0;
        {
            VerifyScope v;
            TurnSolver::ClearPerGameCaches();
            w_on = TurnSolver::SimulateToEndForTest(c.s, 1, kMaxTurns, c.cutoff, c.m2, &on, kBig);
        }
        CHECK(w_on == w_off);
        CHECK(on.units == off.units);
        CHECK(on.armed == off.armed);
        CHECK(on.skipped == off.skipped);
        CHECK(on.verified >= 1);
        CHECK(on.mismatches == 0);
    }
}
#endif

// THE GRADED NO-WIN LINE (MTG_NOWIN_LINE, Grozoth G13/G14; heurarm NOWIN_LINE, default OFF after the landing quality audit). A decision with no win in
// the window used to return an EMPTY line, and the executor then paid a fresh SolveWithLookahead on the same position
// (USER 2026-12-26: "I consider it a bug if we have to open main 2 just to reconsider options."). The search now ranks
// its own no-win lines by the graded horizon leaf and returns the best one, with this turn's second main when enabled.
TEST_CASE("No-win line: a no-win decision returns its graded line (main 1 + main 2); =0 returns the old empty line")
{
    EnsureCardsLoaded();
    // NoKillBoard has no kill THIS turn, but at 20 life the depth-2 search from turn 6 reaches a turn-8 kill (both arms
    // return win_turn 8; G16 found this case had never been run). 60 life: no kill inside the window at all.
    GameState s = NoKillBoard();
    s.players[1].life = 60;
    auto run = [&](int arm)
    {
        ArmScope a(heurarm::NOWIN_LINE, arm);
        TurnSolver::ClearPerGameCaches();
        SearchBudget b(1LL << 40);
        return TurnSolver::FullSearchLine(s, 2, kMaxTurns, /*second_main=*/true, nullptr, &b);
    };
    const TurnSolver::SearchLine on = run(1), off = run(0);
    CHECK(off.win_turn > kMaxTurns);
    CHECK(off.phases.empty());
    CHECK(on.win_turn > kMaxTurns);
    REQUIRE(on.phases.size() >= 2);
    CHECK(on.phases[0].is_pre_combat);
    CHECK_FALSE(on.phases[1].is_pre_combat);   // the executor commits this turn's main 2 too: no fallback there
    CHECK(on.nowin_tb != (std::numeric_limits<long long>::max)());
}

TEST_CASE("No-win line: the memos never change the decision (a warm game cache returns the same graded line)")
{
    EnsureCardsLoaded();
    GameState s = NoKillBoard();
    s.players[1].life = 60;   // a genuine no-win window (see the case above)
    ArmScope a(heurarm::NOWIN_LINE, 1);
    TurnSolver::ClearPerGameCaches();
    SearchBudget b1(1LL << 40);
    const TurnSolver::SearchLine cold = TurnSolver::FullSearchLine(s, 2, kMaxTurns, true, nullptr, &b1);
    SearchBudget b2(1LL << 40);   // same game: the game-persistent memos now hold this position's refutations
    const TurnSolver::SearchLine warm = TurnSolver::FullSearchLine(s, 2, kMaxTurns, true, nullptr, &b2);
    CHECK(cold.nowin_tb == warm.nowin_tb);
    // THE DECISION is what the executor commits from a no-win (unverified) line: this turn's main 1 plus any immediate
    // main 2 (AIEngine keeps phases up to the next pre-combat). Later turns' phases are discarded there, and a memo
    // stores a no-win's refutation without its phases (NowinStoreLine), so a warm hit below the root legitimately
    // returns a shorter TAIL (G16: cold 4 phases, warm 2 at 60 life). Compare the committed prefix.
    auto committed = [](const TurnSolver::SearchLine& l)
    {
        std::size_t keep = l.phases.empty() ? 0 : 1;
        while (keep < l.phases.size() && !l.phases[keep].is_pre_combat) { ++keep; }
        return keep;
    };
    REQUIRE(committed(cold) >= 2);
    REQUIRE(committed(cold) == committed(warm));
    for (std::size_t i = 0; i < committed(cold); ++i)
    {
        CHECK(cold.phases[i].is_pre_combat == warm.phases[i].is_pre_combat);
        REQUIRE(cold.phases[i].plan.actions.size() == warm.phases[i].plan.actions.size());
        for (std::size_t k = 0; k < cold.phases[i].plan.actions.size(); ++k)
        { CHECK(cold.phases[i].plan.actions[k].card_name == warm.phases[i].plan.actions[k].card_name); }
    }
}

TEST_CASE("No-win line: win selection is untouched (a reachable kill returns the same line with the arm on or off)")
{
    EnsureCardsLoaded();
    GameState s = NoKillBoard();
    s.players[1].life = 7;
    auto run = [&](int arm)
    {
        ArmScope a(heurarm::NOWIN_LINE, arm);
        TurnSolver::ClearPerGameCaches();
        SearchBudget b(1LL << 40);
        return TurnSolver::FullSearchLine(s, 3, kMaxTurns, true, nullptr, &b);
    };
    const TurnSolver::SearchLine on = run(1), off = run(0);
    CHECK(on.win_turn <= kMaxTurns);
    CHECK(on.win_turn == off.win_turn);
    REQUIRE(on.phases.size() == off.phases.size());
    for (std::size_t i = 0; i < on.phases.size(); ++i)
    {
        CHECK(on.phases[i].is_pre_combat == off.phases[i].is_pre_combat);
        CHECK(on.phases[i].plan.actions.size() == off.phases[i].plan.actions.size());
    }
}
