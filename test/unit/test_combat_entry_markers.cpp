// Combat entry markers are functional state: main-2 productivity, held-Kraken filtering,
// and lifegain target ranking read them. Exercise the real phase and the rollout from
// the same board, without a solve or a fabricated replay guard.
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/HeuristicDefaults.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

std::vector<int> RolloutCombatDeclaration(GameState& state);   // independent ManaOracle declaration preview

namespace {
Card MarkerCard(const std::string& name, int number)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not found: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void MarkerPut(GameState& s, const std::string& name, int number, bool sick = false)
{
    Permanent p;
    p.card = MarkerCard(name, number);
    p.owner_index = p.controller_index = s.active_player_index;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
}
GameState MarkerBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 1000;
    s.players[0].hand.push_back(MarkerCard("Island", 10));
    for (int i = 0; i < 12; ++i) { s.players[0].library.push_back(MarkerCard("Island", 30 + i)); }
    MarkerPut(s, "Svyelun of Sea and Sky", 1);  // an actual combat draw
    MarkerPut(s, "Mavren Fein, Dusk Apostle", 2);  // an actual combat token
    return s;
}
void CheckMarkers(const GameState& s, int hand, int battlefield)
{
    CHECK(s.hand_size_at_combat == hand);
    CHECK(s.battlefield_at_combat == battlefield);
}
void CheckCombatCreatedResources(const GameState& s, int hand, int battlefield)
{
    CheckMarkers(s, hand, battlefield);
    CHECK(static_cast<int>(s.ActivePlayer().hand.size()) == hand + 1);
    CHECK(static_cast<int>(s.battlefield.size()) == battlefield + 1);
}
} // namespace

TEST_CASE("Combat entry markers: actual combat draw and token do not enter the snapshot")
{
    GameState exec = MarkerBoard();
    GameState roll = exec;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 20);
    GameEngine ge(ai);
    MtgTestSeam::GeCombatPhase(ge, exec);
    RolloutSimulateCombat(roll);
    for (const GameState* s : { &exec, &roll }) { CheckCombatCreatedResources(*s, 1, 2); }
}

TEST_CASE("Combat entry markers: main-1 additional combat precedes regular combat and keeps the first snapshot")
{
    GameState exec = MarkerBoard();
    exec.deck_has_extra_combat = true;
    MarkerPut(exec, "Moraug, Fury of Akoum", 3, true);
    exec.pending_extra_combats = 1;
    GameState roll = exec;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 20);
    GameEngine ge(ai);
    REQUIRE_FALSE(MtgTestSeam::GeRunQueuedExtraCombats(ge, exec));
    CheckCombatCreatedResources(exec, 1, 3); // first additional combat already changed both sizes
    MtgTestSeam::GeCombatPhase(ge, exec);    // regular combat must not overwrite with 2 / 4
    RolloutSimulateCombat(roll);
    for (const GameState* s : { &exec, &roll })
    {
        CheckCombatCreatedResources(*s, 1, 3);
        CHECK(s->pending_extra_combats == 0);
    }
    CHECK(exec.players[1].life == roll.players[1].life);

    // Main 2 changes both sizes, then queues two more combats. Neither can replace the first snapshot.
    for (GameState* s : { &exec, &roll })
    {
        s->phase = Phase::PostCombatMain;
        s->ActivePlayer().hand.push_back(MarkerCard("Island", 12));
        MarkerPut(*s, "Island", 13);
        s->pending_extra_combats = 2;
    }
    CHECK_FALSE(MtgTestSeam::GeRunQueuedExtraCombats(ge, exec));
    CHECK_FALSE(RolloutRunPostMain2ExtraCombats(roll));
    for (const GameState* s : { &exec, &roll })
    {
        CheckMarkers(*s, 1, 3);
        CHECK(s->pending_extra_combats == 0);
    }
    CHECK(exec.ActivePlayer().hand.size() == roll.ActivePlayer().hand.size());
    CHECK(exec.battlefield.size() == roll.battlefield.size());
    CHECK(exec.players[1].life == roll.players[1].life);
}

TEST_CASE("Combat entry markers: a resumed main-2 extra combat stamps when it is the first combat entered")
{
    GameState exec = MarkerBoard();
    exec.phase = Phase::PostCombatMain;
    exec.deck_has_extra_combat = true;
    exec.pending_extra_combats = 1;
    GameState roll = exec;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 20);
    GameEngine ge(ai);
    CHECK_FALSE(MtgTestSeam::GeRunQueuedExtraCombats(ge, exec));
    CHECK_FALSE(RolloutRunPostMain2ExtraCombats(roll));
    for (const GameState* s : { &exec, &roll }) { CheckCombatCreatedResources(*s, 1, 2); }
}

TEST_CASE("Combat entry markers: ResumeAt Combat uses the actual phase before a combat win")
{
    GameState exec = MarkerBoard();
    exec.players[1].life = 5; // Svyelun + Mavren win; return before any main-2 AI decision
    GameState roll = exec;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 20);
    GameEngine ge(ai);
    CHECK(ge.PlayOutFrom(exec, exec.turn_number, GameEngine::ResumeAt::Combat) == exec.turn_number);
    RolloutSimulateCombat(roll);
    for (const GameState* s : { &exec, &roll })
    {
        CheckCombatCreatedResources(*s, 1, 2);
        CHECK(s->players[1].life <= 0);
    }
}

TEST_CASE("Combat entry markers: parked staged cards and rollout hand cards have one snapshot representation")
{
    GameState exec = MarkerBoard();
    StagedCard staged;
    staged.card = MarkerCard("Island", 11);
    staged.expiry_turn = exec.TurnSeq();
    exec.ActivePlayer().staged_cards.push_back(staged);
    // An already expired parked card will be dropped at the main-2 merge and is not a resource.
    StagedCard expired = staged;
    expired.card.m_number = 12;
    expired.expiry_turn = exec.TurnSeq() - 1;
    exec.ActivePlayer().staged_cards.push_back(expired);
    GameState roll = MarkerBoard();
    Card staged_in_hand = staged.card;
    staged_in_hand.m_is_staged = true;
    staged_in_hand.m_staged_expiry = staged.expiry_turn;
    roll.ActivePlayer().hand.push_back(staged_in_hand);
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 20);
    GameEngine ge(ai);
    MtgTestSeam::GeCombatPhase(ge, exec);
    RolloutSimulateCombat(roll);
    CheckMarkers(exec, 2, 2);
    CheckMarkers(roll, 2, 2);
    CHECK(exec.ActivePlayer().hand.size() == 2u); // real combat hand excludes the parked card
    CHECK(roll.ActivePlayer().hand.size() == 3u); // staged restored at main-2 head
}

TEST_CASE("Combat entry markers: both turn-start paths reset and the next combat captures fresh sizes")
{
    GameState exec = MarkerBoard();
    GameState roll = exec;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 20);
    GameEngine ge(ai);
    MtgTestSeam::GeCombatPhase(ge, exec);
    RolloutSimulateCombat(roll);
    CheckMarkers(exec, 1, 2);
    CheckMarkers(roll, 1, 2);

    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    MtgTestSeam::GeRunTurnFromEnd(ge, exec);
    exec.AdvanceTurnCounter();
    MtgTestSeam::GeUntapStep(ge, exec);
    MtgTestSeam::GeUpkeepStep(ge, exec);
    MtgTestSeam::GeDrawStep(ge, exec);
    CheckMarkers(exec, -1, -1);
    CheckMarkers(roll, -1, -1);
    REQUIRE(exec.ActivePlayer().hand.size() == 3u); // previous combat draw, then this turn's draw
    REQUIRE(exec.battlefield.size() == 3u); // previous combat's token remains
    REQUIRE(exec.ActivePlayer().hand.size() == roll.ActivePlayer().hand.size());
    REQUIRE(exec.battlefield.size() == roll.battlefield.size());

    MtgTestSeam::GeCombatPhase(ge, exec);
    RolloutSimulateCombat(roll);
    for (const GameState* s : { &exec, &roll }) { CheckCombatCreatedResources(*s, 3, 3); }
}

TEST_CASE("Combat entry markers: independent declaration preview stamps before its prelude")
{
    GameState exec = MarkerBoard();
    GameState preview = exec;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 20);
    GameEngine ge(ai);
    MtgTestSeam::GeCombatPhase(ge, exec);
    const std::vector<int> attackers = RolloutCombatDeclaration(preview);
    REQUIRE(attackers.size() == 2u);
    CheckMarkers(preview, 1, 2);
    CheckMarkers(exec, 1, 2);
    // The preview does not resolve attack draw or token triggers, but its marker boundary is identical.
    CHECK(preview.ActivePlayer().hand.size() == 1u);
    CHECK(preview.battlefield.size() == 2u);
}
