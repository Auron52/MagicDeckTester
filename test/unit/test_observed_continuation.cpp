// Passive capture only. No executor replay/proof policy is enabled by these tests.
#include <doctest/doctest.h>

#include "ai/BoardIdentity.h"
#include "ai/DecisionProviders.h"
#include "ai/GameWorkMeter.h"
#include "ai/HeuristicArm.h"
#include "ai/TranspositionTable.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/WorkCounters.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <array>
#include <memory>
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
        CHECK(MtgTestSeam::ObservedNext(engine) == 0);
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
    MtgTestSeam::SetObservedNext(engine, 1);
    const int trial_win = MtgTestSeam::RolloutFrom(engine, entry, 5, GameEngine::ResumeAt::End);
    CHECK(trial_win == 5);
    const auto& restored = MtgTestSeam::PendingObserved(engine);
    REQUIRE(restored.Complete());
    CHECK(restored.terminal == observed.terminal);
    REQUIRE(restored.phases.size() == observed.phases.size());
    CHECK(restored.phases.front().entry == observed.phases.front().entry);
    CHECK(restored.phases.front().resolution_context == observed.phases.front().resolution_context);
    CHECK(MtgTestSeam::CommittedPhases(engine) == 1);
    CHECK(MtgTestSeam::ObservedNext(engine) == 1);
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

// Append to test_observed_continuation.cpp (already included by both unit targets).
// New tests deliberately run real GameEngine::MainPhase, not replay_recorded.
#include "ai/HeuristicArm.h"
namespace
{
const CoinFlipProvider& NativeCoinProvider()
{ static const CoinFlipProvider provider; return provider; }
void NativeBeginMain(GameState& state)
{
    AIEngine entry_ai(MulliganProfile::DefaultProfile(), 1, 0);
    GameEngine entry_game(entry_ai);
    MtgTestSeam::GeBeginMainPhase(entry_game, state, true);
}
GameState NativeRecruiterBoard(int recruiters = 1, bool begin = true)
{
    GameState state = ObservedBoard();
    state.m_provider = &NativeCoinProvider();
    state.players[1].life = 20;
    state.players[0].hand.clear();
    state.battlefield.clear();
    for (int i = 0; i < 3 * recruiters + 2; ++i)
    {
        Permanent p;
        p.card = ObservedCard(i < 2 ? "Island" : "Mountain", 100 + i);
        p.controller_index = p.owner_index = 0;
        state.battlefield.push_back(p);
    }
    for (int i = 0; i < recruiters; ++i)
    { state.players[0].hand.push_back(ObservedCard("Imperial Recruiter", 1 + i)); }
    state.players[0].library = Library{};
    for (int i = 0; i < recruiters; ++i)
    { state.players[0].library.push_back(ObservedCard("Tavern Scoundrel", 500 + i)); }
    for (int i = 0; i < 12; ++i)
    { state.players[0].library.push_back(ObservedCard("Island", 600 + i)); }
    if (begin) { NativeBeginMain(state); }
    return state;
}
TurnSolver::Plan NativeRecruiterPlan(bool empty, int recruiters = 1)
{
    auto plan = ObservedBolt();
    plan.searched_order = false; // actual3015 Recruiter uses the clean-set executor branch
    plan.actions.clear();
    plan.bp_choice = empty ? TurnSolver::kBpEmptyChoice : 0;
    plan.bp_all = recruiters > 1;
    plan.dig_choice = 0;
    for (int i = 0; i < recruiters; ++i)
    {
        Action action;
        const CardDefinition* def = CardDatabase::Instance().Lookup("Imperial Recruiter");
        REQUIRE(def != nullptr);
        action.kind = Action::Kind::CastFromHand;
        action.card_name = "Imperial Recruiter";
        action.def = def;
        action.cost = def->card.m_mana_cost;
        action.tutor_target = "Tavern Scoundrel";
        plan.actions.push_back(action);
    }
    return plan;
}
void CheckNativeRecruiter(bool empty, bool base_empty = false, bool explicit_order = false,
                          bool orchard = false)
{
    GameState source = NativeRecruiterBoard(1, !orchard);
    if (orchard)
    {
        source.battlefield[0].card = ObservedCard("Forbidden Orchard", 100);
        NativeBeginMain(source);
    }
    // The ordinary unpinned resolver is free to cast a payable Scoundrel.
    // Leave exactly the Recruiter's three mana to exercise a real base EMPTY.
    if (base_empty) { source.battlefield[0].tapped = source.battlefield[1].tapped = true; }
    auto plan = NativeRecruiterPlan(empty);
    if (orchard)
    {
        bool found = false;
        // The Recruiter's three mana include the Orchard, so the payer of the bare {Recruiter} taps it anyway and
        // MTG_ORCHARD_TAP_SAME_STATE folds {tap, Recruiter} into it (same board). This test needs the tap plan.
        const std::int8_t saved_ss = heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE];
        heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = 0;
        const auto offered_plans = TurnSolver::EnumerateMainPlans(source, true);
        heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = saved_ss;
        for (const auto& offered : offered_plans)
        {
            if (offered.actions.size() != 2
                || std::none_of(offered.actions.begin(), offered.actions.end(), TurnSolver::IsOrchardPreCastTap))
            { continue; }
            int recruiters = 0;
            for (const Action& a : offered.actions)
            { recruiters += a.kind == Action::Kind::CastFromHand && a.card_name == "Imperial Recruiter"; }
            if (recruiters != 1) { continue; }
            plan = offered;
            // Exact cross-route dedup keeps the selected copy of this line. Rebuild the collection's owned
            // provenance from that offered tap and its real post-trigger board to exercise native prefix replay.
            if (!plan.orchard_collection_prefix)
            {
                GameState prefix_board = source;
                REQUIRE(TurnSolver::ApplyOrchardPreCastTaps(prefix_board, plan.actions));
                auto owned = std::make_shared<TurnSolver::OrchardCollectionPrefix>();
                for (const Action& a : plan.actions)
                { if (TurnSolver::IsOrchardPreCastTap(a)) { owned->taps.push_back(a); } }
                owned->hand_numbers = TurnSolver::HandCardNumbers(prefix_board);
                owned->next_token_number = prefix_board.next_token_number;
                plan.orchard_collection_prefix = std::move(owned);
            }
            plan.land_decided = true;
            plan.bp_choice = empty ? TurnSolver::kBpEmptyChoice : 0;
            plan.dig_choice = 0;
            found = true;
            break;
        }
        REQUIRE(found);
    }
    plan.searched_order = explicit_order;
    if (base_empty) { plan.bp_choice = -1; }
    TurnSolver::ClearPerGameCaches();
    GameState scored = source;
    auto capture = TurnSolver::ObserveNativePhaseForTest(scored, plan, true);
    REQUIRE(capture.has_value());
    REQUIRE(capture->breakpoint_events.size() == 1);
    const auto& event = capture->breakpoint_events.front();
    REQUIRE(event.closed);
    REQUIRE(event.selected_plan);
    REQUIRE(event.entry);
    REQUIRE(event.exit);
    REQUIRE(event.native_context);
    REQUIRE(event.frame);
    REQUIRE(event.selected_plan->actions.size() == (empty ? 0 : 1));
    if (!empty) { REQUIRE(event.selected_plan->actions[0].card_name == "Tavern Scoundrel"); }
    CHECK_FALSE(capture->phase.verified);
    CHECK_FALSE(capture->all_bp_events_closed);
    CHECK(TurnSolver::ObservedCoinNativePhaseSupported(*capture));
    REQUIRE(capture->original_plan);
    CHECK(capture->original_plan->breakpoint_actions.empty());
    CHECK(capture->phase.plan.breakpoint_actions.size() == (empty ? 0 : 1));
    // Paired scoring arm verifies that adding event ownership did not change play.
    GameState ordinary = source;
    TurnSolver::ApplyPlan(ordinary, plan, true);
    CHECK(boardid::BoardsEqual(scored, ordinary));
    TurnSolver::ClearPerGameCaches();
    GameState real = source;
    AIEngine engine(MulliganProfile::DefaultProfile(), 1, 0);
    GameEngine game(engine);
    MtgTestSeam::CommitObservedNativePhase(engine, *capture);
    MtgTestSeam::GeMainPhase(game, real, true);
    CHECK(MtgTestSeam::ObservedNativeNodes(engine) == 1);
    CHECK(MtgTestSeam::ObservedNativeRejections(engine) == 0);
    CHECK_FALSE(MtgTestSeam::HasObservedNativePhase(engine));
    CHECK(MtgTestSeam::CommittedPhases(engine) == 0);
    CHECK(boardid::BoardsEqual(scored, real));
    // Mandatory parent work still happened even for an empty continuation.
    CHECK(real.search_count == scored.search_count);
    CHECK(real.shuffle_salt == scored.shuffle_salt);
    CHECK(real.spells_cast_this_turn == (empty ? 1 : 2));
    CHECK(real.stack.empty());
    if (orchard) { CHECK(real.next_token_number == source.next_token_number + 1); }
    bool recruited = false;
    for (const Permanent& p : real.battlefield)
    { recruited |= p.card.m_name == "Imperial Recruiter"; }
    CHECK(recruited);
    if (empty)
    {
        bool held = false;
        for (const Card& card : real.players[0].hand) { held |= card.m_name == "Tavern Scoundrel"; }
        CHECK(held);
    }
}
}

TEST_CASE("observed native event: Recruiter deferred node pays saved Scoundrel through real main")
{ CheckNativeRecruiter(false); }
TEST_CASE("observed native event: explicit empty closes real node after mandatory Recruiter search")
{ CheckNativeRecruiter(true); }
TEST_CASE("observed native event: observed untargeted empty also closes without re-solving")
{ CheckNativeRecruiter(true, true); }
TEST_CASE("observed native event: two actual inline decisions reject the single-deferred-node adapter")
{
    // Two deferred acquisitions coalesce at end of the same root section. Hunts
    // really call the resolver twice, including when both continuations are EMPTY.
    struct NoPartition
    {
        std::int8_t node = heurarm::t_arm[heurarm::BP_NODE];
        std::int8_t partition = heurarm::t_arm[heurarm::BP_PARTITION_CANTRIP];
        NoPartition() { heurarm::t_arm[heurarm::BP_NODE] = 0; heurarm::t_arm[heurarm::BP_PARTITION_CANTRIP] = 0; }
        ~NoPartition() { heurarm::t_arm[heurarm::BP_NODE] = node; heurarm::t_arm[heurarm::BP_PARTITION_CANTRIP] = partition; }
    } no_partition;
    GameState source = NativeRecruiterBoard(2, false);
    source.players[0].hand.clear();
    source.players[0].hand.push_back(ObservedCard("Treasure Hunt", 1));
    source.players[0].hand.push_back(ObservedCard("Treasure Hunt", 2));
    auto plan = NativeRecruiterPlan(true, 2);
    const CardDefinition* hunt = CardDatabase::Instance().Lookup("Treasure Hunt");
    REQUIRE(hunt != nullptr);
    for (Action& action : plan.actions)
    {
        action.card_name = "Treasure Hunt";
        action.def = hunt;
        action.cost = hunt->card.m_mana_cost;
        action.tutor_target = "";
    }
    NativeBeginMain(source);
    GameState scored = source;
    auto capture = TurnSolver::ObserveNativePhaseForTest(scored, plan, true);
    REQUIRE(capture.has_value());
    REQUIRE(capture->breakpoint_events.size() == 2);
    for (const auto& event : capture->breakpoint_events)
    {
        CHECK(event.decision_returned);
        CHECK(event.closed);
        REQUIRE(event.selected_plan);
        CHECK(event.selected_plan->actions.empty());
    }
    CHECK_FALSE(TurnSolver::ObservedCoinNativePhaseSupported(*capture));
    // Preflight must reject before it can interpret the first empty as both calls.
    AIEngine engine(MulliganProfile::DefaultProfile(), 1, 0);
    GameEngine game(engine);
    GameState real = source;
    MtgTestSeam::CommitObservedNativePhase(engine, *capture);
    MtgTestSeam::GeMainPhase(game, real, true);
    CHECK(MtgTestSeam::ObservedNativeNodes(engine) == 0);
    CHECK(MtgTestSeam::ObservedNativeRejections(engine) == 1);
    CHECK_FALSE(MtgTestSeam::HasObservedNativePhase(engine));
}
TEST_CASE("observed native event: stale phase and extra choice context clear pending adapter")
{
    const GameState source = NativeRecruiterBoard();
    GameState scored = source;
    auto capture = TurnSolver::ObserveNativePhaseForTest(scored, NativeRecruiterPlan(true), true);
    REQUIRE(capture.has_value());
    for (bool changed_context : {false, true})
    {
        AIEngine engine(MulliganProfile::DefaultProfile(), 1, 0);
        GameEngine game(engine);
        GameState real = source;
        if (!changed_context) { ++real.coin_flip_salt; }
        MtgTestSeam::CommitObservedNativePhase(engine, *capture);
        if (changed_context)
        {
            const ScriptedTutor extra_choice(7);
            MtgTestSeam::GeMainPhase(game, real, true);
        }
        else { MtgTestSeam::GeMainPhase(game, real, true); }
        CHECK(MtgTestSeam::ObservedNativeNodes(engine) == 0);
        CHECK(MtgTestSeam::ObservedNativeRejections(engine) == 1);
        CHECK_FALSE(MtgTestSeam::HasObservedNativePhase(engine));
    }
}
TEST_CASE("observed native event: zero-event implicit declined root land is frozen separately from root scopes")
{
    GameState source = NativeRecruiterBoard(1, false);
    source.players[0].hand.clear();
    source.players[0].lands_played_this_turn = 0;
    auto root = NativeRecruiterPlan(true);
    root.actions.clear();
    root.bp_choice = -1;
    root.land_decided = false;
    NativeBeginMain(source);
    GameState scored = source;
    auto capture = TurnSolver::ObserveNativePhaseForTest(scored, root, true);
    REQUIRE(capture.has_value());
    REQUIRE(capture->original_plan);
    CHECK_FALSE(capture->original_plan->land_decided);
    CHECK(capture->phase.plan.land_decided);
    CHECK(capture->phase.plan.land_to_play.empty());
    CHECK(capture->breakpoint_events.empty());
    REQUIRE(TurnSolver::ObservedCoinNativePhaseSupported(*capture));
    AIEngine engine(MulliganProfile::DefaultProfile(), 1, 0);
    GameEngine game(engine);
    GameState real = source;
    MtgTestSeam::CommitObservedNativePhase(engine, *capture);
    MtgTestSeam::GeMainPhase(game, real, true);
    CHECK(boardid::BoardsEqual(real, scored));
    CHECK(real.players[0].lands_played_this_turn == 0);
    CHECK(MtgTestSeam::ObservedNativeNodes(engine) == 0);
    CHECK(MtgTestSeam::ObservedNativeRejections(engine) == 0);
    CHECK_FALSE(MtgTestSeam::HasObservedNativePhase(engine));
    CHECK(MtgTestSeam::CommittedPhases(engine) == 0);
}
TEST_CASE("observed native event: node checkpoint rejection discards pending event before reentry")
{
    const GameState source = NativeRecruiterBoard();
    GameState scored = source;
    auto capture = TurnSolver::ObserveNativePhaseForTest(scored, NativeRecruiterPlan(true), true);
    REQUIRE(capture.has_value());
    REQUIRE(capture->breakpoint_events.size() == 1);
    auto wrong = std::make_shared<GameState>(*capture->breakpoint_events[0].entry);
    ++wrong->coin_flip_salt;
    capture->breakpoint_events[0].entry = std::move(wrong);
    AIEngine engine(MulliganProfile::DefaultProfile(), 1, 0);
    GameEngine game(engine);
    GameState real = source;
    MtgTestSeam::CommitObservedNativePhase(engine, *capture);
    MtgTestSeam::GeMainPhase(game, real, true);
    CHECK(MtgTestSeam::ObservedNativeNodes(engine) == 0);
    CHECK(MtgTestSeam::ObservedNativeRejections(engine) == 1);
    CHECK_FALSE(MtgTestSeam::HasObservedNativePhase(engine));
    const auto rejected = MtgTestSeam::ObservedNativeRejections(engine);
    auto empty = NativeRecruiterPlan(true);
    empty.actions.clear();
    empty.bp_choice = -1;
    MtgTestSeam::CommitPhasePlan(engine, empty, true);
    MtgTestSeam::GeMainPhase(game, real, true);
    CHECK(MtgTestSeam::ObservedNativeNodes(engine) == 0);
    CHECK(MtgTestSeam::ObservedNativeRejections(engine) == rejected);
    CHECK_FALSE(MtgTestSeam::HasObservedNativePhase(engine));
}

namespace {
TurnSolver::ObservedContinuation NativeOwnedTrail(const TurnSolver::ObservedPhase& phase,
                                                   const GameState& terminal)
{
    TurnSolver::ObservedContinuation trail;
    trail.provenance = TurnSolver::ObservedContinuation::Provenance::SimulatedSuffix;
    trail.win_turn = terminal.turn_number;
    trail.phases.push_back(phase);
    trail.terminal = std::make_shared<const GameState>(terminal);
    return trail;
}
}

TEST_CASE("observed suffix owner: exact native phase advances only at the completed real boundary")
{
    const GameState source = NativeRecruiterBoard();
    GameState scored = source;
    auto capture = TurnSolver::ObserveNativePhaseForTest(scored, NativeRecruiterPlan(false), true);
    REQUIRE(capture.has_value());
    REQUIRE(capture->exit);
    GameState real = source;
    AIEngine ai(MulliganProfile::DefaultProfile(), 1, 1);
    GameEngine game(ai);
    MtgTestSeam::SetPendingObserved(ai, NativeOwnedTrail(*capture, scored));
    MtgTestSeam::GeMainPhase(game, real, true);
    CHECK(MtgTestSeam::ObservedNext(ai) == 1);
    CHECK(MtgTestSeam::ObservedNativeNodes(ai) == 1);
    CHECK(MtgTestSeam::ObservedNativePhases(ai) == 1);
    CHECK(MtgTestSeam::ObservedNativeRejections(ai) == 0);
    CHECK(MtgTestSeam::CommittedPhases(ai) == 0);
    CHECK_FALSE(MtgTestSeam::ObservedTerminalEqual(ai)); // this fixture has not won
    CHECK(boardid::BoardsEqual(real, scored));
    CHECK_FALSE(MtgTestSeam::PendingObserved(ai).phases.front().phase.verified);
    CHECK_FALSE(MtgTestSeam::PendingObserved(ai).phases.front().all_bp_events_closed);
}

TEST_CASE("observed suffix owner: wrong completed board clears the remaining conditional suffix")
{
    const GameState source = NativeRecruiterBoard();
    GameState scored = source;
    auto capture = TurnSolver::ObserveNativePhaseForTest(scored, NativeRecruiterPlan(false), true);
    REQUIRE(capture.has_value());
    GameState wrong = *capture->exit;
    --wrong.players[1].life;
    capture->exit = std::make_shared<const GameState>(wrong);
    GameState real = source;
    AIEngine ai(MulliganProfile::DefaultProfile(), 1, 1);
    GameEngine game(ai);
    MtgTestSeam::SetPendingObserved(ai, NativeOwnedTrail(*capture, wrong));
    MtgTestSeam::GeMainPhase(game, real, true);
    CHECK(MtgTestSeam::ObservedNativeNodes(ai) == 1);
    CHECK(MtgTestSeam::ObservedNativePhases(ai) == 0);
    CHECK(MtgTestSeam::ObservedNativeRejections(ai) == 1);
    CHECK_FALSE(MtgTestSeam::PendingObserved(ai).Complete());
    CHECK(MtgTestSeam::ObservedNext(ai) == 0);
    CHECK(boardid::BoardsEqual(real, scored)); // valid physical work is never rolled back
}

TEST_CASE("observed suffix owner: terminal equality is checked after the actual main boundary")
{
    GameState source = NativeRecruiterBoard(1, false);
    source.players[0].hand = {ObservedCard("Lightning Bolt", 7)};
    source.players[1].life = 3;
    NativeBeginMain(source);
    GameState scored = source;
    auto capture = TurnSolver::ObserveNativePhaseForTest(scored, ObservedBolt(), true);
    REQUIRE(capture.has_value());
    REQUIRE(capture->breakpoint_events.empty());
    REQUIRE(OpponentHasLost(scored));
    AIEngine ai(MulliganProfile::DefaultProfile(), 1, 1);
    GameEngine game(ai);
    GameState real = source;
    MtgTestSeam::SetPendingObserved(ai, NativeOwnedTrail(*capture, scored));
    MtgTestSeam::GeMainPhase(game, real, true);
    CHECK(MtgTestSeam::ObservedNext(ai) == 1);
    CHECK(MtgTestSeam::ObservedTerminalEqual(ai));
    CHECK(MtgTestSeam::ObservedNativeRejections(ai) == 0);
    CHECK(boardid::BoardsEqual(real, scored));
    // Game end runs after phase bookkeeping, outside the captured boundary.
    // It must retain the successful comparison rather than compare again.
    real.phase = Phase::Ending;
    REQUIRE_FALSE(boardid::BoardsEqual(real, scored));
    ai.OnGameEnd(real, real.turn_number);
    CHECK(MtgTestSeam::ObservedNext(ai) == 1);
    CHECK(MtgTestSeam::ObservedTerminalEqual(ai));
    CHECK(MtgTestSeam::ObservedNativeRejections(ai) == 0);
    CHECK(MtgTestSeam::PendingObserved(ai).Complete());
}

TEST_CASE("observed suffix owner: finite same-main phases finish beyond the legacy reentry limit")
{
    GameState source = NativeRecruiterBoard(1, false);
    source.players[0].hand = {ObservedCard("Lightning Bolt", 7)};
    source.players[1].life = 3;
    AIEngine ai(MulliganProfile::DefaultProfile(), 1, 1);
    GameEngine game(ai);
    MtgTestSeam::GeBeginMainPhase(game, source, false);
    auto empty = ObservedBolt();
    empty.actions.clear();
    std::vector<TurnSolver::PhasePlan> plans(9, {false, empty, false});
    plans.push_back({false, ObservedBolt(), false});
    GameState scored = source;
    TurnSolver::ObservedContinuation trail;
    TurnSolver::ObserveAppliedPhasesForTest(scored, plans, &trail);
    REQUIRE(trail.Complete());
    REQUIRE(trail.phases.size() == 10);
    MtgTestSeam::SetPendingObserved(ai, trail);
    GameState real = source;
    MtgTestSeam::GeMainPhase(game, real, false);
    CHECK(MtgTestSeam::ObservedNext(ai) == 10);
    CHECK(MtgTestSeam::ObservedNativePhases(ai) == 10);
    CHECK(MtgTestSeam::ObservedNativeRejections(ai) == 0);
    CHECK(MtgTestSeam::ObservedTerminalEqual(ai));
    CHECK(boardid::BoardsEqual(real, scored));
}

TEST_CASE("observed native event: explicit cast order and clean set reach the same native host")
{ CheckNativeRecruiter(false, false, true); }

TEST_CASE("observed native event: owned Orchard prefix survives Recruiter continuation replay")
{ CheckNativeRecruiter(false, false, false, true); }

TEST_CASE("observed native event: owned Orchard prefix survives explicit empty Recruiter replay")
{ CheckNativeRecruiter(true, false, false, true); }
