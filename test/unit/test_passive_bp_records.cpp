// Capture-only primitive: replay wiring/provenance are deliberately outside this test.
#include <doctest/doctest.h>

#include "ai/BoardIdentity.h"
#include "ai/GameWorkMeter.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/WorkCounters.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
void EnsurePassiveCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card PassiveCard(const std::string& name, int number)
{
    EnsurePassiveCards();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
GameState PassiveBoard(const std::vector<std::string>& lands)
{
    EnsurePassiveCards();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.game_seed = 424242;
    s.players[0].life = s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (std::size_t i = 0; i < lands.size(); ++i)
    {
        Permanent p;
        p.card = PassiveCard(lands[i], 100 + static_cast<int>(i));
        p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    for (int i = 0; i < 16; ++i) { s.players[0].library.push_back(PassiveCard("Island", 300 + i)); }
    return s;
}
TurnSolver::Plan PassiveCasts(const std::vector<std::string>& names)
{
    EnsurePassiveCards();   // a caller may build its casts before its board: a unit shard can start on this case
    TurnSolver::Plan p;
    p.land_decided = true;
    p.searched_order = true;
    p.dig_choice = 0;
    for (const std::string& name : names)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = name;
        a.def = d;
        a.cost = d->card.m_mana_cost;
        p.actions.push_back(a);
    }
    return p;
}
struct PassiveFlags
{
    std::int8_t partition = heurarm::t_arm[heurarm::BP_PARTITION_CANTRIP];
    std::int8_t node = heurarm::t_arm[heurarm::BP_NODE];
    PassiveFlags()
    {
        heurarm::t_arm[heurarm::BP_PARTITION_CANTRIP] = 0;
        heurarm::t_arm[heurarm::BP_NODE] = 0;
    }
    ~PassiveFlags()
    {
        heurarm::t_arm[heurarm::BP_PARTITION_CANTRIP] = partition;
        heurarm::t_arm[heurarm::BP_NODE] = node;
    }
};
struct PassiveRun
{
    GameState board;
    TurnSolver::PassiveBreakpointRecords records;
    std::array<long long, workctr::kKinds> counts{};
    long long priced = 0;
    long long units = 0;
    bool tape_clean = false;
};
// Supply the SAME already-selected continuation to each world. This exercises the
// live resolution/application and recorder without relying on a provider's ranking.
PassiveRun RunPassive(const GameState& source, const TurnSolver::Plan& root,
                      const TurnSolver::Plan& continuation, bool capture,
                      std::vector<std::string> tutors = {})
{
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    PassiveRun out;
    out.board = source;
    TurnSolver::RouteBpTape tape;
    tape.outs.push_back(continuation);
    tape.by_plan.push_back(1);
    tape.site.push_back(3);
    {
        TurnSolver::RouteTapeScope choices(/*play=*/2, &tape, &tutors);
        if (capture) { out.records = TurnSolver::ApplyPlanWithPassiveRecords(out.board, root, true); }
        else { TurnSolver::ApplyPlan(out.board, root, true); }
        out.tape_clean = choices.Clean();
    }
    for (int k = 0; k < workctr::kKinds; ++k) { out.counts[k] = workctr::t_n[k]; }
    out.priced = workctr::t_priced;
    out.units = gamework::Used();
    gamework::End();
    return out;
}
void CheckPassiveSame(const PassiveRun& normal, const PassiveRun& captured)
{
    REQUIRE(normal.tape_clean);
    REQUIRE(captured.tape_clean);
    CHECK(boardid::BoardsEqual(normal.board, captured.board));
    CHECK(normal.counts == captured.counts);
    CHECK(normal.priced == captured.priced);
    CHECK(normal.units == captured.units);
}
}  // namespace

TEST_CASE("passive breakpoint records: nested plain draw keeps scoring timing and declines unsupported replay")
{
    const PassiveFlags flags;
    GameState s = PassiveBoard({"Island", "Island", "Mountain", "Mountain", "Mountain"});
    s.players[0].hand.push_back(PassiveCard("Ponder", 1));
    s.players[0].hand.push_back(PassiveCard("Preordain", 2));
    s.players[0].hand.push_back(PassiveCard("Lightning Bolt", 3));
    const auto root = PassiveCasts({"Ponder"});
    const auto continuation = PassiveCasts({"Preordain", "Lightning Bolt"});
    const PassiveRun normal = RunPassive(s, root, continuation, false);
    const PassiveRun captured = RunPassive(s, root, continuation, true);
    CheckPassiveSame(normal, captured);
    CHECK(captured.board.spells_cast_this_turn == 3);
    CHECK(captured.board.players[1].life == 17);
    REQUIRE(captured.records.actions.size() == 2);
    CHECK(captured.records.actions[0].card_name.str() == "Preordain");
    CHECK(captured.records.actions[1].card_name.str() == "Lightning Bolt");
    // The old recorder would open an INLINE site-0 resolution during Preordain;
    // scoring defers it. We observed scoring; this payload must never claim replay completeness.
    CHECK_FALSE(captured.records.complete);
    CHECK_FALSE(captured.records.all_bp_events_closed);
    CHECK((captured.records.closure_limits & TurnSolver::PassiveBreakpointRecords::DeferredOrNestedOrdering) != 0);
    CHECK((captured.records.closure_limits & TurnSolver::PassiveBreakpointRecords::IncompleteActionRecords) != 0);
}

TEST_CASE("passive breakpoint records: Recruiter acquisition captures the fetched creature without changing payment")
{
    const PassiveFlags flags;
    GameState s = PassiveBoard({"Island", "Island", "Mountain", "Mountain", "Mountain"});
    s.players[0].hand.push_back(PassiveCard("Imperial Recruiter", 1));
    s.players[0].library = Library{};
    s.players[0].library.push_back(PassiveCard("Tavern Scoundrel", 500));
    for (int i = 0; i < 8; ++i) { s.players[0].library.push_back(PassiveCard("Island", 600 + i)); }
    auto root = PassiveCasts({"Imperial Recruiter"});
    root.actions[0].tutor_target = "Tavern Scoundrel";
    const auto continuation = PassiveCasts({"Tavern Scoundrel"});
    const PassiveRun normal = RunPassive(s, root, continuation, false, {"Tavern Scoundrel"});
    const PassiveRun captured = RunPassive(s, root, continuation, true, {"Tavern Scoundrel"});
    CheckPassiveSame(normal, captured);
    CHECK(captured.board.spells_cast_this_turn == 2);
    int taverns = 0;
    for (const Permanent& p : captured.board.battlefield)
    { if (p.card.m_number == 500 && p.card.m_name.str() == "Tavern Scoundrel") { ++taverns; } }
    CHECK(taverns == 1);
    REQUIRE(captured.records.actions.size() == 1);
    CHECK(captured.records.actions[0].card_name.str() == "Tavern Scoundrel");
    CHECK(captured.records.actions[0].rec_bp_ord == 0);
    CHECK(captured.records.complete);
}

TEST_CASE("passive breakpoint records: a continuation land stays after its cast and has a replay record")
{
    const PassiveFlags flags;
    GameState s = PassiveBoard({"Island", "Mountain"});
    s.players[0].lands_played_this_turn = 0;
    s.players[0].hand.push_back(PassiveCard("Ponder", 1));
    s.players[0].hand.push_back(PassiveCard("Lightning Bolt", 2));
    s.players[0].hand.push_back(PassiveCard("Mountain", 500));
    const auto root = PassiveCasts({"Ponder"});
    auto continuation = PassiveCasts({"Lightning Bolt"});
    continuation.land_to_play = "Mountain";
    continuation.land_slot = -1;   // existing searched after-casts land position
    const PassiveRun normal = RunPassive(s, root, continuation, false);
    const PassiveRun captured = RunPassive(s, root, continuation, true);
    CheckPassiveSame(normal, captured);
    CHECK(captured.board.players[1].life == 17);
    CHECK(captured.board.players[0].lands_played_this_turn == 1);
    REQUIRE(captured.records.actions.size() == 2);
    CHECK(captured.records.actions[0].kind == Action::Kind::CastFromHand);
    CHECK(captured.records.actions[0].card_name.str() == "Lightning Bolt");
    CHECK(captured.records.actions[1].kind == Action::Kind::PlayLand);
    CHECK(captured.records.actions[1].card_name.str() == "Mountain");
    CHECK(captured.records.actions[1].rec_bp_ord == 0);
    CHECK(captured.records.complete);
}

namespace
{
PassiveRun RunPassiveEvents(const GameState& source, const TurnSolver::Plan& root,
                            const std::vector<TurnSolver::Plan>& continuations, bool capture)
{
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    PassiveRun out;
    out.board = source;
    TurnSolver::RouteBpTape tape;
    tape.outs = continuations;
    tape.by_plan.assign(continuations.size(), 1);
    tape.site.assign(continuations.size(), 1);
    std::vector<std::string> tutors;
    {
        TurnSolver::RouteTapeScope choices(2, &tape, &tutors);
        if (capture) { out.records = TurnSolver::ApplyPlanWithPassiveRecords(out.board, root, true); }
        else { TurnSolver::ApplyPlan(out.board, root, true); }
        out.tape_clean = choices.Clean();
    }
    for (int k = 0; k < workctr::kKinds; ++k) { out.counts[k] = workctr::t_n[k]; }
    out.priced = workctr::t_priced;
    out.units = gamework::Used();
    gamework::End();
    return out;
}
GameState PassiveHunts()
{
    GameState s = PassiveBoard({"Island", "Island", "Island", "Island", "Mountain", "Mountain"});
    s.players[0].hand.push_back(PassiveCard("Treasure Hunt", 1));
    s.players[0].hand.push_back(PassiveCard("Treasure Hunt", 2));
    s.players[0].library = Library{};
    // Each Hunt stops after one nonland; no library-order guess or extra search is needed.
    for (int i = 0; i < 8; ++i)
    { s.players[0].library.push_back(PassiveCard("Lightning Bolt", 500 + i)); }
    return s;
}
void CheckHuntEvent(const TurnSolver::PassiveBreakpointEvent& event, std::size_t occurrence,
                    int main_ordinal, std::vector<std::size_t> path,
                    std::vector<std::size_t> record_path, std::size_t begin, std::size_t end,
                    int seen = -1, bool eligible = false)
{
    CHECK(event.origin == TurnSolver::PassiveBreakpointOrigin::TreasureHunt);
    CHECK(event.site == 1);
    CHECK(event.occurrence == occurrence);
    CHECK(event.site_occurrence == occurrence);
    CHECK(event.main_ordinal == main_ordinal);
    CHECK(event.path == path);
    CHECK(event.record_path == record_path);
    CHECK(event.has_record_sink);
    CHECK(event.action_begin == begin);
    CHECK(event.action_end == end);
    // The test uses an unchanged base plan; the route is already selected before apply.
    CHECK(event.seen_before == seen);
    CHECK(event.eligible == eligible);
    CHECK(event.resolved_by_plan);
    CHECK(event.decision_returned);
    CHECK(event.closed);
}
}

TEST_CASE("passive breakpoint events: one all-empty event is represented independently of actions")
{
    const PassiveFlags flags;
    const auto root = PassiveCasts({"Treasure Hunt"});
    const auto empty = PassiveCasts({});
    const GameState s = PassiveHunts();
    const auto ordinary = RunPassiveEvents(s, root, {empty}, false);
    const auto captured = RunPassiveEvents(s, root, {empty}, true);
    CheckPassiveSame(ordinary, captured);
    CHECK(captured.records.actions.empty());
    REQUIRE(captured.records.events.size() == 1);
    CheckHuntEvent(captured.records.events[0], 0, 0, {0}, {}, 0, 0);
    CHECK_FALSE(captured.records.all_bp_events_closed);
}

TEST_CASE("passive breakpoint events: an entirely empty phase retains both actual empty events")
{
    const PassiveFlags flags;
    const auto root = PassiveCasts({"Treasure Hunt", "Treasure Hunt"});
    const auto empty = PassiveCasts({});
    const GameState s = PassiveHunts();
    const auto ordinary = RunPassiveEvents(s, root, {empty, empty}, false);
    const auto captured = RunPassiveEvents(s, root, {empty, empty}, true);
    CheckPassiveSame(ordinary, captured);
    CHECK(captured.board.spells_cast_this_turn == 2);
    CHECK(captured.records.actions.empty());
    REQUIRE(captured.records.events.size() == 2);
    CheckHuntEvent(captured.records.events[0], 0, 0, {0}, {}, 0, 0);
    CheckHuntEvent(captured.records.events[1], 1, 1, {1}, {}, 0, 0);
    CHECK(captured.records.events[0].class_on == captured.records.events[1].class_on);
    CHECK(captured.records.complete);
    CHECK_FALSE(captured.records.all_bp_events_closed);
    CHECK(captured.records.closure_limits == TurnSolver::PassiveBreakpointRecords::ExecutorTimingNotVerified);
}

TEST_CASE("passive breakpoint events: a populated event followed by empty retains the trailing event")
{
    const PassiveFlags flags;
    const auto root = PassiveCasts({"Treasure Hunt", "Treasure Hunt"});
    const GameState s = PassiveHunts();
    const std::vector<TurnSolver::Plan> selected{PassiveCasts({"Lightning Bolt"}), PassiveCasts({})};
    const auto ordinary = RunPassiveEvents(s, root, selected, false);
    const auto captured = RunPassiveEvents(s, root, selected, true);
    CheckPassiveSame(ordinary, captured);
    CHECK(captured.board.spells_cast_this_turn == 3);
    CHECK(captured.board.players[1].life == 17);
    REQUIRE(captured.records.actions.size() == 1);
    CHECK(captured.records.actions[0].rec_bp_ord == 0);
    REQUIRE(captured.records.events.size() == 2);
    CheckHuntEvent(captured.records.events[0], 0, 0, {0}, {}, 0, 1);
    CheckHuntEvent(captured.records.events[1], 1, 1, {1}, {}, 1, 1);
    CHECK_FALSE(captured.records.all_bp_events_closed);
}

TEST_CASE("passive breakpoint events: empty before populated keeps the populated event ordinal")
{
    const PassiveFlags flags;
    const auto root = PassiveCasts({"Treasure Hunt", "Treasure Hunt"});
    const GameState s = PassiveHunts();
    const std::vector<TurnSolver::Plan> selected{PassiveCasts({}), PassiveCasts({"Lightning Bolt"})};
    const auto ordinary = RunPassiveEvents(s, root, selected, false);
    const auto captured = RunPassiveEvents(s, root, selected, true);
    CheckPassiveSame(ordinary, captured);
    REQUIRE(captured.records.actions.size() == 1);
    CHECK(captured.records.actions[0].rec_bp_ord == 1);
    REQUIRE(captured.records.events.size() == 2);
    CheckHuntEvent(captured.records.events[0], 0, 0, {0}, {}, 0, 0);
    CheckHuntEvent(captured.records.events[1], 1, 1, {1}, {}, 0, 1);
    CHECK_FALSE(captured.records.all_bp_events_closed);
}

TEST_CASE("passive breakpoint events: nested draw has an exact parent and action sink path")
{
    const PassiveFlags flags;
    GameState s = PassiveHunts();
    const auto root = PassiveCasts({"Treasure Hunt"});
    const std::vector<TurnSolver::Plan> selected{PassiveCasts({"Treasure Hunt"}), PassiveCasts({"Lightning Bolt"})};
    const auto ordinary = RunPassiveEvents(s, root, selected, false);
    const auto captured = RunPassiveEvents(s, root, selected, true);
    CheckPassiveSame(ordinary, captured);
    REQUIRE(captured.records.events.size() == 2);
    CheckHuntEvent(captured.records.events[0], 0, 0, {0}, {}, 0, 1);
    CheckHuntEvent(captured.records.events[1], 1, 0, {0, 1}, {0}, 0, 1);
    REQUIRE(captured.records.actions.size() == 1);
    REQUIRE(captured.records.actions[0].breakpoint_casts.size() == 1);
    CHECK(captured.records.actions[0].breakpoint_casts[0].card_name.str() == "Lightning Bolt");
    CHECK_FALSE(captured.records.all_bp_events_closed);
}

TEST_CASE("passive breakpoint events: observed phase transports empty event metadata without replay authorization")
{
    const PassiveFlags flags;
    GameState source = PassiveHunts();
    source.players[1].life = 3;
    source.players[0].hand.push_back(PassiveCard("Lightning Bolt", 3));
    auto root = PassiveCasts({"Treasure Hunt", "Treasure Hunt", "Lightning Bolt"});
    // Fixed explicit EMPTY at both actual site-1 occurrences. No route/provider
    // callback is active at phase entry, so the ordinary context guard is exercised.
    root.bp_choice = TurnSolver::kBpEmptyChoice;
    root.bp_all = true;
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    GameState ordinary = source;
    TurnSolver::ApplyPlan(ordinary, root, true);
    std::array<long long, workctr::kKinds> counts{};
    for (int k = 0; k < workctr::kKinds; ++k) { counts[k] = workctr::t_n[k]; }
    const auto priced = workctr::t_priced;
    const auto units = gamework::Used();
    gamework::End();
    TurnSolver::ClearPerGameCaches();
    gamework::Begin(0);
    GameState captured = source;
    TurnSolver::ObservedContinuation trail;
    TurnSolver::ObserveAppliedPlanForTest(captured, root, true, &trail);
    CHECK(boardid::BoardsEqual(ordinary, captured));
    for (int k = 0; k < workctr::kKinds; ++k) { CHECK(counts[k] == workctr::t_n[k]); }
    CHECK(priced == workctr::t_priced);
    CHECK(units == gamework::Used());
    gamework::End();
    REQUIRE(trail.Complete());   // actual terminal simulation, never executor replay closure
    REQUIRE(trail.phases.size() == 1);
    const auto& phase = trail.phases.front();
    REQUIRE(phase.breakpoint_events.size() == 2);
    CheckHuntEvent(phase.breakpoint_events[0], 0, 0, {0}, {}, 0, 0, 0, true);
    CheckHuntEvent(phase.breakpoint_events[1], 1, 1, {1}, {}, 0, 0, 1, true);
    CHECK_FALSE(phase.all_bp_events_closed);
    CHECK(phase.breakpoint_closure_limits == TurnSolver::PassiveBreakpointRecords::ExecutorTimingNotVerified);
    CHECK_FALSE(phase.phase.verified);
}
