// MTG_FREE_TURN_PERSTATE (core/FreeTurns.h FreeTurnPerStateOn / PerStateKillOnlyHere; TurnSolver.cpp
// KillOnlyBoundaryKeepsRound; docs/design/freeturn-perstate-gate.md): the kill-only leaf identity arms on a lock-trait
// turn the reachable-lock certificate cannot clear, and each skip site skips a candidate only when its own boundary
// crossing ADVANCED the round. Constructed states:
//   * the round test itself: a crossing that grants a free turn keeps the candidate; one that advances skips it; a
//     deck without the trait, the flag off, and a certified state all keep the old game-end test;
//   * a rollout on the cutoff turn whose only kill is in a free turn (Acidic Slime takes the opponent's only land):
//     armed, and the same answer as the full solve; with no lock reachable the scope skips and agrees;
//   * MTG_LEAF_KILL_ONLY_VERIFY's forked references report no mismatch on either board.
#include <doctest/doctest.h>

#include "ai/EngineFlags.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/FreeTurns.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <cstdint>
#include <string>

namespace {

struct PsFt   // force MTG_FREE_TURNS on (hurdles off: these boards are built by hand)
{
    int saved = freeturn::t_force, saved_h = freeturn::t_force_hurdles;
    PsFt() { freeturn::t_force = 1; freeturn::t_force_hurdles = 0; }
    ~PsFt() { freeturn::t_force = saved; freeturn::t_force_hurdles = saved_h; }
};
struct PsArm  // pin one heurarm slot for the scope
{
    heurarm::Slot s; std::int8_t saved;
    PsArm(heurarm::Slot slot, int v) : s(slot), saved(heurarm::t_arm[slot]) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~PsArm() { heurarm::t_arm[s] = saved; }
};
struct PsVerify
{
    PsVerify() { TurnSolver::SetKillOnlyVerifyForTest(true); }
    ~PsVerify() { TurnSolver::SetKillOnlyVerifyForTest(false); }
};

void PsLoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card PsCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

void PsPerm(GameState& s, const std::string& name, int number, int controller, bool sick = false)
{
    Permanent p;
    p.card = PsCard(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
}

Decklist PsForests()
{
    Decklist deck;
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(forest != nullptr);
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(forest->card); }
    return deck;
}

void PsEmpty(Library& lib) { while (!lib.empty()) { lib.erase(lib.begin()); } }

constexpr std::uint64_t kSeed = 8;   // SetupGame's seed (the deal is overwritten below)
constexpr int kTurn = 5;
constexpr int kMaxTurns = 8;

// Turn 5, our pre-combat main, land drop spent, five untapped Forests and Acidic Slime in hand (it takes a land:
// the default ETB pick prefers an opponent permanent). The opponent (a real dealt-list model) controls ONE Mountain,
// holds a Lightning Bolt and is at `opp_life`; no creature, no spawn schedule. It draws Bolts -- unless
// `opp_draws_land`, then a Mountain first, which it plays (land + nonland: never locked). The deck has the lock trait
// and, like Planeswalkers, no certificate (deck_free_turn_hand_intact false).
GameState PsBoard(bool opp_draws_land, int opp_life = 2)
{
    PsLoadDb();
    GameState s = GoldFishRunner::SetupGame(PsForests(), kSeed, 0);
    REQUIRE(s.opponent_plays_lands);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.opponent2_hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = kTurn;
    s.active_player_index = 0;
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    s.players[1].life = opp_life;
    s.deck_has_free_turn = true;
    s.deck_free_turn_hand_intact = false;
    for (int k = 0; k < 5; ++k) { PsPerm(s, "Forest", 500 + k, 0); }
    PsPerm(s, "Mountain", opponentdeck::kNumberBase + 2, 1);
    s.players[0].hand.push_back(PsCard("Acidic Slime", 510));
    s.players[1].hand.push_back(PsCard("Lightning Bolt", opponentdeck::kNumberBase + 1));
    PsEmpty(s.players[1].library);
    if (opp_draws_land) { s.players[1].library.push_back(PsCard("Mountain", opponentdeck::kNumberBase + 50)); }
    for (int k = 0; k < 6; ++k) { s.players[1].library.push_back(PsCard("Lightning Bolt", opponentdeck::kNumberBase + 60 + k)); }
    return s;
}

// The END of our turn on the Slime line, built directly: the Slime (summoning sick) is in play, the opponent's
// Mountain is gone. Its coming turn draws a Bolt and has no land to play -> locked -> a free turn (unless
// opp_draws_land).
GameState PsAfterSlime(bool opp_draws_land)
{
    GameState s = PsBoard(opp_draws_land);
    s.players[0].hand.clear();
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                       [](const Permanent& p) { return p.controller_index == 1; }),
                        s.battlefield.end());
    PsPerm(s, "Acidic Slime", 510, 0, /*sick=*/true);
    s.phase = Phase::PostCombatMain;
    return s;
}

struct Both { int on; int off; TurnSolver::KillOnlyTally t_on; TurnSolver::KillOnlyTally t_off; };
Both PsRun(const GameState& s, int cutoff)
{
    Both b{};
    TurnSolver::ClearPerGameCaches();
    b.on = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, cutoff, /*second_main=*/true, &b.t_on);
    {
        PsArm off(heurarm::LEAF_KILL_ONLY, 0);
        TurnSolver::ClearPerGameCaches();
        b.off = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, cutoff, /*second_main=*/true, &b.t_off);
    }
    return b;
}

} // namespace

TEST_CASE("free-turn per-state: MTG_FREE_TURN_PERSTATE default ON, =0 via the per-job arm")
{
    REQUIRE(heurarm::t_arm[heurarm::FREE_TURN_PERSTATE] == -1);
    CHECK(freeturn::FreeTurnPerStateOn());
    PsArm off(heurarm::FREE_TURN_PERSTATE, 0);
    CHECK_FALSE(freeturn::FreeTurnPerStateOn());
}

TEST_CASE("free-turn per-state: PerStateKillOnlyHere -- only where the deck-level gate used to stand down")
{
    PsFt ft;
    GameState s = PsAfterSlime(false);
    CHECK(freeturn::PerStateKillOnlyHere(s));
    {   // no lock trait: the rule does not act, nothing to replace
        GameState t = s; t.deck_has_free_turn = false;
        CHECK_FALSE(freeturn::PerStateKillOnlyHere(t));
    }
    {   // the certificate holds (hand-intact deck, a sure land + a plain nonland in hand): the old gate never stood down
        GameState t = s; t.deck_free_turn_hand_intact = true;
        t.players[1].hand = { PsCard("Lightning Bolt", opponentdeck::kNumberBase + 1),
                              PsCard("Forest", opponentdeck::kNumberBase + 3) };
        REQUIRE_FALSE(freeturn::FreeTurnMayFollow(t));
        CHECK_FALSE(freeturn::PerStateKillOnlyHere(t));
    }
    {   // the flag off
        PsArm off(heurarm::FREE_TURN_PERSTATE, 0);
        CHECK_FALSE(freeturn::PerStateKillOnlyHere(s));
    }
}

TEST_CASE("free-turn per-state: the round test -- a free turn keeps the candidate, an advancing round skips it")
{
    PsFt ft;
    {   // locked at the end of its turn -> a free turn: the round stays -> keep
        const GameState s = PsAfterSlime(false);
        GameState roll = s;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
        REQUIRE(roll.in_free_turn);   // the board really does lock
        CHECK(TurnSolver::KillOnlyBoundaryKeepsRoundForTest(s));
        CHECK(TurnSolver::KillOnlyBoundaryKeepsRoundForTest(s, /*cl_only=*/true));
    }
    {   // it draws and plays a Mountain and holds a Bolt -> not locked -> the round advances -> skip
        const GameState s = PsAfterSlime(true);
        GameState roll = s;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
        REQUIRE_FALSE(roll.in_free_turn);
        CHECK_FALSE(TurnSolver::KillOnlyBoundaryKeepsRoundForTest(s));
        CHECK_FALSE(TurnSolver::KillOnlyBoundaryKeepsRoundForTest(s, /*cl_only=*/true));
    }
    {   // the flag off: the old question only (does the game END in the boundary?) -> no
        PsArm off(heurarm::FREE_TURN_PERSTATE, 0);
        CHECK_FALSE(TurnSolver::KillOnlyBoundaryKeepsRoundForTest(PsAfterSlime(false)));
    }
    {   // a deck without the trait: no free turn is granted, the old question -> no
        GameState s = PsAfterSlime(false);
        s.deck_has_free_turn = false;
        CHECK_FALSE(TurnSolver::KillOnlyBoundaryKeepsRoundForTest(s));
    }
}

TEST_CASE("free-turn per-state: a kill only in the FREE turn is found under the armed scope, as by the full solve")
{
    PsFt ft;
    const GameState s = PsBoard(/*opp_draws_land=*/false, /*opp_life=*/2);
    // The Slime takes the Mountain, the opponent draws a Bolt and has no land -> locked -> a free turn of round 5,
    // where the Slime (no longer sick) attacks for 2: a win AT the cutoff.
    const Both b = PsRun(s, /*cutoff=*/kTurn);
    CHECK(b.off == kTurn);
    CHECK(b.on == kTurn);
    CHECK(b.t_on.armed >= 1);   // armed on the cutoff turn (the per-deck gate would have stood down)
    {   // =0: the per-deck stand-down -- never armed on this deck, same answer
        PsArm off(heurarm::FREE_TURN_PERSTATE, 0);
        TurnSolver::KillOnlyTally t;
        TurnSolver::ClearPerGameCaches();
        const int w = TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, kTurn, true, &t);
        CHECK(w == kTurn);
        CHECK(t.armed == 0);
    }
}

TEST_CASE("free-turn per-state: no lock reachable -> the armed scope skips every non-killer and agrees")
{
    PsFt ft;
    const GameState s = PsBoard(/*opp_draws_land=*/true, /*opp_life=*/2);
    const Both b = PsRun(s, /*cutoff=*/kTurn);
    CHECK(b.off == kMaxTurns + 1);
    CHECK(b.on == kMaxTurns + 1);
    CHECK(b.t_on.armed >= 1);
    CHECK(b.t_on.skipped > 0);
    CHECK(b.t_off.armed == 0);
}

TEST_CASE("free-turn per-state: MTG_LEAF_KILL_ONLY_VERIFY -- no mismatch on either board")
{
    PsFt ft;
    PsVerify v;
    for (bool draws_land : { false, true })
    {
        CAPTURE(draws_land);
        const GameState s = PsBoard(draws_land, 2);
        TurnSolver::KillOnlyTally t;
        TurnSolver::ClearPerGameCaches();
        (void)TurnSolver::SimulateToEndForTest(s, 1, kMaxTurns, kTurn, true, &t);
        CHECK(t.mismatches == 0);
        CHECK(t.later == 0);
    }
}
