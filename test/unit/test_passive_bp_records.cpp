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
