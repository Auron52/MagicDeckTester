// Passive capture only. No executor replay/proof policy is enabled by these tests.
#include <doctest/doctest.h>

#include "ai/BoardIdentity.h"
#include "ai/DecisionProviders.h"
#include "ai/GameWorkMeter.h"
#include "ai/TranspositionTable.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/WorkCounters.h"
#include "mtg_test_seam.h"

#include <array>
#include <string>
#include <utility>

namespace
{
Card ObservedCard(const std::string& name, int number)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
GameState ObservedBoard()
{
    GameState s;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.phase = Phase::PreCombatMain;
    s.game_seed = 424242;
    s.players[0].life = 20;
    s.players[1].life = 3;
    s.players[0].lands_played_this_turn = 1;
    Permanent land;
    land.card = ObservedCard("Mountain", 100);
    land.controller_index = land.owner_index = 0;
    s.battlefield.push_back(land);
    s.players[0].hand.push_back(ObservedCard("Lightning Bolt", 1));
    for (int i = 0; i < 12; ++i) { s.players[0].library.push_back(ObservedCard("Island", 200 + i)); }
    return s;
}
TurnSolver::Plan ObservedBolt()
{
    const CardDefinition* d = CardDatabase::Instance().Lookup("Lightning Bolt");
    REQUIRE(d != nullptr);
    TurnSolver::Plan p;
    p.land_decided = true;
    p.searched_order = true;
    p.dig_choice = 0;
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = d->card.m_name;
    a.def = d;
    a.cost = d->card.m_mana_cost;
    p.actions.push_back(a);
    return p;
}
struct ObservedRun
{
    GameState board;
    TurnSolver::ObservedContinuation trail;
    std::array<long long, workctr::kKinds> counts{};
    long long priced = 0;
    long long units = 0;
};
ObservedRun ApplyObserved(const GameState& source, const TurnSolver::Plan& plan, bool capture)
{
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    ObservedRun out;
    out.board = source;
    if (capture) { TurnSolver::ObserveAppliedPlanForTest(out.board, plan, true, &out.trail); }
    else { TurnSolver::ApplyPlan(out.board, plan, true); }
    for (int k = 0; k < workctr::kKinds; ++k) { out.counts[k] = workctr::t_n[k]; }
    out.priced = workctr::t_priced;
    out.units = gamework::Used();
    gamework::End();
    return out;
}
}  // namespace

TEST_CASE("observed suffix: actual terminal apply captures passively without searched verification")
{
    const GameState s = ObservedBoard();
    const auto plan = ObservedBolt();
    const ObservedRun plain = ApplyObserved(s, plan, false);
    const ObservedRun captured = ApplyObserved(s, plan, true);
    CHECK(boardid::BoardsEqual(plain.board, captured.board));
    CHECK(plain.counts == captured.counts);
    CHECK(plain.priced == captured.priced);
    CHECK(plain.units == captured.units);
    REQUIRE(captured.trail.Complete());
    CHECK(captured.trail.provenance == TurnSolver::ObservedContinuation::Provenance::SimulatedSuffix);
    CHECK(captured.trail.win_turn == 4);
    REQUIRE(captured.trail.phases.size() == 1);
    CHECK_FALSE(captured.trail.phases[0].phase.verified);
    CHECK(boardid::BoardsEqual(*captured.trail.terminal, captured.board));
    CHECK(TurnSolver::ObservedPhaseMatches(captured.trail.phases[0], s, true, 0));
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(captured.trail.phases[0], s, false, 0));
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(captured.trail.phases[0], s, true, 1));
}

TEST_CASE("observed suffix: exact entry guard rejects physical state and phase changes")
{
    const GameState s = ObservedBoard();
    const ObservedRun captured = ApplyObserved(s, ObservedBolt(), true);
    REQUIRE(captured.trail.Complete());
    const auto& phase = captured.trail.phases.front();
    GameState other = s;
    other.battlefield[0].card.m_number += 1;
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, other, true, 0));
    other = s;
    std::swap(other.players[0].library.RawAt(0), other.players[0].library.RawAt(1));
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, other, true, 0));
    other = s;
    other.pending_extra_turns += 1;
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, other, true, 0));
    other = s;
    other.extra_turns_taken += 1;   // same round, distinct raw TurnSeq
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, other, true, 0));
    other = s;
    other.coin_flip_events_by_card.push_back({100, 1});
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, other, true, 0));
    other = s;
    other.coin_flip_salt += 1;
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, other, true, 0));
    other = s;
    other.phase = Phase::PostCombatMain;
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, other, true, 0));
    auto other_provider = phase;
    other_provider.provider = nullptr;
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(other_provider, s, true, 0));
}

TEST_CASE("observed suffix: external choice context and unsupported entry scopes reject safely")
{
    const GameState s = ObservedBoard();
    const auto plan = ObservedBolt();
    const ObservedRun captured = ApplyObserved(s, plan, true);
    REQUIRE(captured.trail.Complete());
    const auto& phase = captured.trail.phases.front();
    {
        const ScriptedTutor pin(1);
        CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, s, true, 0));
    }
    {
        const ScriptedCastTriggerTarget pin(0, s.TurnSeq());
        CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, s, true, 0));
        const ObservedRun rejected = ApplyObserved(s, plan, true);
        CHECK_FALSE(rejected.trail.Complete());
        CHECK(boardid::BoardsEqual(captured.board, rejected.board));
    }
    {
        const LandEntryPinScope pin(1);
        CHECK_FALSE(TurnSolver::ObservedPhaseMatches(phase, s, true, 0));
    }
    CHECK(TurnSolver::ObservedPhaseMatches(phase, s, true, 0));
}

TEST_CASE("observed suffix: nonterminal and implicit root land applies do not certify a trail")
{
    GameState s = ObservedBoard();
    s.players[1].life = 4;
    const ObservedRun no_win = ApplyObserved(s, ObservedBolt(), true);
    CHECK(no_win.board.players[1].life == 1);
    CHECK_FALSE(no_win.trail.Complete());
    CHECK(no_win.trail.phases.empty());
    s = ObservedBoard();
    s.players[0].lands_played_this_turn = 0;
    s.players[0].hand.push_back(ObservedCard("Mountain", 500));
    auto implicit = ObservedBolt();
    implicit.land_decided = false;
    const ObservedRun with_land = ApplyObserved(s, implicit, true);
    CHECK(with_land.board.players[1].life == 0);
    CHECK(with_land.board.players[0].lands_played_this_turn == 1);
    CHECK_FALSE(with_land.trail.Complete());
}

TEST_CASE("observed suffix: scalar positive cache hit cannot inherit a previous payload")
{
    const GameState s = ObservedBoard();
    TurnSolver::ClearPerGameCaches();
    TranspositionTable tt;
    TurnSolver::ObservedContinuation fresh;
    const int first = TurnSolver::SimulateObservedForTest(s, 0, 5, false, &tt, &fresh);
    CHECK(first == 4);
    REQUIRE(fresh.Complete());
    REQUIRE(tt.Size() > 0);
    // Deliberately dirty the caller's out-value. The memo wrapper must clear it on
    // a scalar hit even though the same positive scalar and input state return.
    TurnSolver::ObservedContinuation cached = fresh;
    const int second = TurnSolver::SimulateObservedForTest(s, 0, 5, false, &tt, &cached);
    CHECK(second == first);
    CHECK_FALSE(cached.Complete());
    CHECK(cached.phases.empty());
    CHECK_FALSE(cached.terminal);
}

TEST_CASE("observed suffix: repeated same-round main phases keep ordered conditional entries")
{
    GameState s = ObservedBoard();
    s.phase = Phase::PostCombatMain;
    s.players[1].life = 6;
    Permanent land = s.battlefield.front();
    land.card = ObservedCard("Mountain", 101);
    s.battlefield.push_back(land);
    s.players[0].hand.push_back(ObservedCard("Lightning Bolt", 2));
    const GameState first_entry = s;
    const auto bolt = ObservedBolt();
    TurnSolver::ObservedContinuation trail;
    TurnSolver::ClearPerGameCaches();
    TurnSolver::ObserveAppliedPhasesForTest(s, {{false, bolt, false}, {false, bolt, false}}, &trail);
    REQUIRE(trail.Complete());
    REQUIRE(trail.phases.size() == 2);
    CHECK(trail.phases[0].entry->TurnSeq() == trail.phases[1].entry->TurnSeq());
    CHECK(trail.phases[0].index == 0);
    CHECK(trail.phases[1].index == 1);
    CHECK(TurnSolver::ObservedPhaseMatches(trail.phases[0], first_entry, false, 0));
    CHECK(TurnSolver::ObservedPhaseMatches(trail.phases[1], *trail.phases[1].entry, false, 1));
    CHECK_FALSE(TurnSolver::ObservedPhaseMatches(trail.phases[1], *trail.phases[1].entry, false, 0));
    CHECK_FALSE(trail.phases[0].phase.verified);
    CHECK_FALSE(trail.phases[1].phase.verified);
}

TEST_CASE("observed suffix: opt-in rollout capture preserves scalar and every work counter")
{
    const GameState s = ObservedBoard();
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    const int plain = TurnSolver::SimulateObservedForTest(s, 0, 5, false, nullptr, nullptr);
    std::array<long long, workctr::kKinds> counts{};
    for (int k = 0; k < workctr::kKinds; ++k) { counts[k] = workctr::t_n[k]; }
    const long long priced = workctr::t_priced;
    const long long units = gamework::Used();
    gamework::End();
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    TurnSolver::ObservedContinuation observed;
    const int captured = TurnSolver::SimulateObservedForTest(s, 0, 5, false, nullptr, &observed);
    CHECK(captured == plain);
    REQUIRE(observed.Complete());
    for (int k = 0; k < workctr::kKinds; ++k) { CHECK(workctr::t_n[k] == counts[k]); }
    CHECK(workctr::t_priced == priced);
    CHECK(gamework::Used() == units);
    gamework::End();
}

TEST_CASE("observed suffix: reused engine clears ownership even when the next game repeats its seed")
{
    const GameState entry = ObservedBoard();
    const auto observed = ApplyObserved(entry, ObservedBolt(), true).trail;
    REQUIRE(observed.Complete());
    AIEngine engine;
    engine.SetForcedMulligan(0, {});
    for (int game = 0; game < 2; ++game)
    {
        MtgTestSeam::SetPendingObserved(engine, observed);
        MtgTestSeam::CommitPhasePlan(engine, ObservedBolt(), true);
        GameState next = ObservedBoard();
        next.players[0].hand.clear();
        engine.HandleMulligan(next, 5);
        CHECK(next.game_seed == entry.game_seed);
        CHECK(next.players[0].hand.size() == 7);
        CHECK_FALSE(MtgTestSeam::PendingObserved(engine).Complete());
        CHECK(MtgTestSeam::PendingObserved(engine).phases.empty());
        CHECK(MtgTestSeam::CommittedPhases(engine) == 0);
    }
}

TEST_CASE("observed suffix: decision rollout restores the real game's owned conditional payload")
{
    const GameState entry = ObservedBoard();
    const auto observed = ApplyObserved(entry, ObservedBolt(), true).trail;
    REQUIRE(observed.Complete());
    AIEngine engine;
    MtgTestSeam::SetPendingObserved(engine, observed);
    MtgTestSeam::CommitPhasePlan(engine, ObservedBolt(), true);
    const int trial_win = MtgTestSeam::RolloutFrom(engine, entry, 5, GameEngine::ResumeAt::End);
    CHECK(trial_win == 5);
    const auto& restored = MtgTestSeam::PendingObserved(engine);
    REQUIRE(restored.Complete());
    CHECK(restored.terminal == observed.terminal);
    REQUIRE(restored.phases.size() == observed.phases.size());
    CHECK(restored.phases.front().entry == observed.phases.front().entry);
    CHECK(restored.phases.front().resolution_context == observed.phases.front().resolution_context);
    CHECK(MtgTestSeam::CommittedPhases(engine) == 1);
}

TEST_CASE("observed suffix: outer lookahead preserves selected plan and every work counter")
{
    int depth = 1;
    bool enforce = false;
    SUBCASE("without a scalar table the winning simulation is retained") {}
    SUBCASE("enforcing root may select a scalar-only cached result") { enforce = true; }
    SUBCASE("deeper enforcing root may select a scalar-only cached result") { enforce = true; depth = 2; }
    GameState s = ObservedBoard();
    s.players[1].life = 6;
    s.players[0].library.RawAt(0) = ObservedCard("Lightning Bolt", 3);
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    int plain_win = 0, plain_depth = 0;
    const auto plain = TurnSolver::SolveWithLookahead(s, true, depth, 6, nullptr, enforce,
                                                     false, nullptr, &plain_win, &plain_depth);
    std::array<long long, workctr::kKinds> counts{};
    for (int k = 0; k < workctr::kKinds; ++k) { counts[k] = workctr::t_n[k]; }
    const long long priced = workctr::t_priced;
    const long long units = gamework::Used();
    gamework::End();
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    int captured_win = 0, captured_depth = 0;
    TurnSolver::ObservedContinuation observed;
    const auto captured = TurnSolver::SolveWithLookahead(s, true, depth, 6, nullptr, enforce,
                                                        false, nullptr, &captured_win, &captured_depth,
                                                        &observed);
    CHECK(captured == plain);
    CHECK(captured_win == plain_win);
    CHECK(captured_depth == plain_depth);
    for (int k = 0; k < workctr::kKinds; ++k) { CHECK(workctr::t_n[k] == counts[k]); }
    CHECK(workctr::t_priced == priced);
    CHECK(gamework::Used() == units);
    gamework::End();
    CHECK(captured_win == 5);
    if (!enforce)
    {
        REQUIRE(observed.Complete());
        CHECK(observed.win_turn == 5);
        CHECK(OpponentHasLost(*observed.terminal));
        CHECK_FALSE(observed.terminal->ActivePlayer().HasLost());
        REQUIRE_FALSE(observed.phases.empty());
        // The root candidate itself precedes this suffix; the payload starts at
        // the future phase actually simulated by the selected leaf.
        CHECK(observed.phases.front().entry->TurnSeq() == s.TurnSeq() + 1);
        CHECK_FALSE(observed.phases.front().phase.verified);
    }
    else
    {
        CHECK_FALSE(observed.Complete());
        CHECK(observed.phases.empty());
        CHECK_FALSE(observed.terminal);
    }
}
