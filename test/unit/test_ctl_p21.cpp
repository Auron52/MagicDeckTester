// P21 (batch 5): the own-upkeep instant window -- Braid of Fire's cumulative-upkeep {R} payload, the end-of-upkeep clear of
// that mana before the draw step (E34), the re-trigger in Paradox Haze's additional upkeep steps (E35), and the refactor
// of the upkeep tutor menu into upkeepwin::Options (byte-identical: Hold at 0, then UpkeepTutorOptions 1..), and the
// WIDENED window (commit 5): Braid's mana spent on upkeep instants through the generic cast route, in both worlds, across
// Paradox Haze's steps, with the second step's ordinal a searched BoundaryFan digit.
// Every TEST_CASE name starts "P21 " (filter: -tc='P21*').
#include <doctest/doctest.h>
#include "mtg_test_seam.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/EngineFlags.h"
#include "ai/MulliganProfile.h"
#include "ai/TurnSolver.h"
#include "ai/UpkeepWindow.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include <string>
#include <vector>

namespace
{

void EnsureCardsP21()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP21(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP21(const std::string& name, int number)
{
    Card c = DefP21(name).card;
    c.m_number = number;
    return c;
}

Card PhP21(const std::string& name, int number)
{
    (void)DefP21(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

Permanent& PutP21(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = CardP21(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// Our turn 4, upkeep about to resolve: 20 life each, `hand` uncastable cards (Paradox Haze, no mana), ten Swamps.
GameState BaseP21(int hand)
{
    EnsureCardsP21();
    GameState s;
    s.active_player_index   = 0;
    s.turn_number           = 4;
    s.phase                 = Phase::PreCombatMain;
    s.players[0].life       = 20;
    s.players[1].life       = 20;
    s.deck_has_sac_tutor    = true;
    s.deck_has_player_auras = true;
    for (int k = 0; k < hand; ++k) { s.players[0].hand.push_back(CardP21("Paradox Haze", 500 + k)); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(PhP21("Swamp", 900 + k)); }
    return s;
}

const Permanent* FindP21(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool InHandP21(const GameState& s, int number)
{
    for (const Card& c : s.players[0].hand) { if (c.m_number == number) { return true; } }
    return false;
}

// The rank of the first Cast of `name` in the widened menu of `s` with `red` floating (-1 = none).
int CastRankP21(const GameState& board, const std::string& name, int red)
{
    GameState probe = board;
    probe.floating_mana.red = red;
    const auto menu = upkeepwin::Options(probe, /*widened=*/true);
    for (std::size_t i = 1; i < menu.size(); ++i)
    {
        if (menu[i].kind == upkeepwin::Option::Kind::Cast && menu[i].action.card_name.str() == name)
        { return static_cast<int>(i); }
    }
    return -1;
}

// The executor's upkeep through the end of that turn (the PlayOutFrom resume point the P17 tests use).
void ExecutorTurnP21(GameState& ex)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    ge.PlayOutFrom(ex, ex.turn_number, GameEngine::ResumeAt::UpkeepTail);
}

}   // namespace

TEST_CASE("P21 Braid of Fire: the parameter parses; War-Riders keeps its own payload")
{
    EnsureCardsP21();
    CHECK(DefP21("Braid of Fire").params.cumulative_upkeep_add_mana == "R");
    CHECK_FALSE(DefP21("Braid of Fire").params.cumulative_upkeep_opp_token);
    CHECK(DefP21("Varchild's War-Riders").params.cumulative_upkeep_add_mana.empty());
}

TEST_CASE("P21 Braid of Fire: each upkeep adds an age counter, then {R} per age counter")
{
    GameState s = BaseP21(0);
    PutP21(s, "Braid of Fire", 30);
    CHECK(PerformUpkeepCumulativeGifts(s) == 1);
    CHECK(FindP21(s, 30)->age_counters == 1);
    CHECK(s.floating_mana.red == 1);
    s.floating_mana = ManaPool{};
    CHECK(PerformUpkeepCumulativeGifts(s) == 2);
    CHECK(FindP21(s, 30)->age_counters == 2);
    CHECK(s.floating_mana.red == 2);
    // The opponent's Braid does nothing on our upkeep.
    GameState t = BaseP21(0);
    PutP21(t, "Braid of Fire", 31, /*controller=*/1);
    CHECK(PerformUpkeepCumulativeGifts(t) == 0);
    CHECK(t.floating_mana.Total() == 0);
    CHECK(FindP21(t, 31)->age_counters == 0);
}

TEST_CASE("P21 E34: Braid's {R} is gone before the draw step, in the rollout and the executor alike")
{
    // End of turn 3: a Braid with one age counter; nothing castable. Next upkeep: two age counters, {R}{R} floated
    // and (no instant to spend it on) emptied at the end of the upkeep step.
    GameState board = BaseP21(2);
    board.turn_number = 3;
    PutP21(board, "Braid of Fire", 30).age_counters = 1;
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(FindP21(ro, 30) != nullptr);
    CHECK(FindP21(ro, 30)->age_counters == 2);
    CHECK(ro.floating_mana.red == 0);
    GameState ex = board;
    ex.turn_number = 4;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    ge.PlayOutFrom(ex, ex.turn_number, GameEngine::ResumeAt::UpkeepTail);
    REQUIRE(FindP21(ex, 30) != nullptr);
    CHECK(FindP21(ex, 30)->age_counters == FindP21(ro, 30)->age_counters);
}

TEST_CASE("P21 E35: Paradox Haze's additional upkeep step re-triggers cumulative upkeep (k, then k+1)")
{
    GameState s = BaseP21(0);
    PutP21(s, "Braid of Fire", 30);
    PutP21(s, "Paradox Haze", 800).chosen_player = 0;
    REQUIRE(ExtraUpkeepStepsFor(s, 0) == 1);
    CHECK(PerformUpkeepCumulativeGifts(s) == 1);
    s.floating_mana = ManaPool{};   // the first step's end-of-step clear
    DothUpkeepCursor cur;
    PerformP17AdditionalUpkeepSteps(s, ExtraUpkeepStepsFor(s, 0), cur);
    CHECK(FindP21(s, 30)->age_counters == 2);   // fails without E35: the extra step never re-ran the loop
    // Nothing was cast in the extra step either, so its {R}{R} is emptied at that step's end.
    CHECK(s.floating_mana.red == 0);
}

TEST_CASE("P21 refactor: upkeepwin::Options is Hold, then UpkeepTutorOptions 1.. (byte-identical menu)")
{
    GameState s = BaseP21(0);
    s.players[0].hand.push_back(CardP21("Mystical Tutor", 600));
    for (int k = 0; k < 3; ++k) { PutP21(s, "Island", 700 + k); }
    const auto old_menu = GameEngine::UpkeepTutorOptions(s);
    const auto new_menu = upkeepwin::Options(s);
    REQUIRE(new_menu.size() == old_menu.size());
    REQUIRE(!new_menu.empty());
    CHECK(new_menu[0].kind == upkeepwin::Option::Kind::Hold);
    for (std::size_t i = 1; i < new_menu.size(); ++i)
    {
        CHECK(new_menu[i].kind == upkeepwin::Option::Kind::Tutor);
        CHECK(new_menu[i].number == old_menu[i].first);
        CHECK(new_menu[i].target == old_menu[i].second);
    }
}

TEST_CASE("P21 widened menu: Braid's floating {R} offers an upkeep Lightning Bolt, Hold first; the tutor window does not")
{
    GameState s = BaseP21(0);
    s.players[0].hand.push_back(CardP21("Lightning Bolt", 600));
    s.players[0].hand.push_back(CardP21("Lava Spike", 601));   // a sorcery: never at instant speed
    s.floating_mana.red = 1;
    const auto wide = upkeepwin::Options(s, /*widened=*/true);
    REQUIRE(!wide.empty());
    CHECK(wide[0].kind == upkeepwin::Option::Kind::Hold);   // "do nothing more" is always entry 0
    int bolts = 0, spikes = 0;
    for (std::size_t i = 1; i < wide.size(); ++i)
    {
        if (wide[i].kind != upkeepwin::Option::Kind::Cast) { continue; }
        if (wide[i].action.card_name.str() == "Lightning Bolt") { ++bolts; }
        if (wide[i].action.card_name.str() == "Lava Spike") { ++spikes; }
    }
    CHECK(bolts >= 1);
    CHECK(spikes == 0);
    // Not widened (every existing deck): the tutor window's menu, no instant casts -- byte-identical.
    for (const auto& o : upkeepwin::Options(s, /*widened=*/false)) { CHECK(o.kind != upkeepwin::Option::Kind::Cast); }
    // Nothing to pay with: the Bolt is not offered.
    s.floating_mana = ManaPool{};
    CHECK(CastRankP21(s, "Lightning Bolt", 0) == -1);
}

TEST_CASE("P21 E34: Braid's {R} is gone before the draw step, so it cannot pay a drawn miracle (rollout and executor)")
{
    // End of turn 3: a fresh Braid (age 0 -> 1 at the upkeep: {R}), one untapped Island, Temporal Mastery on top
    // (miracle {1}{U}). With E34 the {R} empties at the END of the upkeep, so the Island alone cannot pay the miracle and
    // the card stays in hand. FAILS WITHOUT E34 (8d8dc52f9): the {R} survived into the draw step and paid it.
    GameState board = BaseP21(0);
    board.turn_number = 3;
    PutP21(board, "Braid of Fire", 30);
    PutP21(board, "Island", 31);
    board.players[0].library.insert(board.players[0].library.begin(), CardP21("Temporal Mastery", 700));
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(FindP21(ro, 30)->age_counters == 1);
    CHECK(InHandP21(ro, 700));
    CHECK(ro.pending_extra_turns == 0);
    GameState ex = board;
    ex.turn_number = 4;
    ExecutorTurnP21(ex);
    CHECK(InHandP21(ex, 700));
}

TEST_CASE("P21 window: Braid's {R}{R} pays a pinned upkeep Lightning Bolt in both worlds; the rest empties before the draw")
{
    GameState board = BaseP21(0);
    board.turn_number = 3;
    PutP21(board, "Braid of Fire", 30).age_counters = 1;   // -> 2 at the upkeep: {R}{R}
    board.players[0].hand.push_back(CardP21("Lightning Bolt", 600));
    const int bolt = CastRankP21(board, "Lightning Bolt", 2);
    REQUIRE(bolt > 0);
    board.scripted_upkeep_tutor = static_cast<std::int16_t>(bolt);   // ordinal 0 of the window
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(ro.players[1].life == 17);
    CHECK_FALSE(InHandP21(ro, 600));
    CHECK(ro.floating_mana.red == 0);
    CHECK(FindP21(ro, 30)->age_counters == 2);
    CHECK(ro.scripted_upkeep_tutor == -1);   // consumed by the upkeep
    GameState ex = board;
    ex.turn_number = 4;
    ExecutorTurnP21(ex);
    CHECK(ex.players[1].life == ro.players[1].life);
    CHECK_FALSE(InHandP21(ex, 600));
}

TEST_CASE("P21 Haze + Braid: pools 1 then 2, a Bolt in each step's window; executor == rollout on the pinned two-step plan")
{
    // Step 1 floats {R} (age 1) and casts Bolt #1 (ordinal 0); its menu then offers nothing payable. Paradox Haze's
    // step 2 floats {R}{R} (age 2, E35) and its window casts Bolt #2 (ordinal 1, GameState::scripted_upkeep_plan[0]).
    GameState board = BaseP21(0);
    board.turn_number = 3;
    PutP21(board, "Braid of Fire", 30);
    PutP21(board, "Paradox Haze", 800).chosen_player = 0;
    board.players[0].hand.push_back(CardP21("Lightning Bolt", 600));
    board.players[0].hand.push_back(CardP21("Lightning Bolt", 601));
    const int b0 = CastRankP21(board, "Lightning Bolt", 1);
    GameState one = board;
    one.players[0].hand.pop_back();
    const int b1 = CastRankP21(one, "Lightning Bolt", 2);
    REQUIRE(b0 > 0);
    REQUIRE(b1 > 0);
    board.scripted_upkeep_tutor = static_cast<std::int16_t>(b0);
    board.scripted_upkeep_plan = { static_cast<std::uint16_t>(b1) };
    const long long frames0 = upkeepwin::g_frames.load(), width0 = upkeepwin::g_frame_width.load();
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(FindP21(ro, 30)->age_counters == 2);
    CHECK(ro.players[1].life == 14);   // fails without the Haze step tail (17) or without E35 (17)
    CHECK_FALSE(InHandP21(ro, 600));
    CHECK_FALSE(InHandP21(ro, 601));
    CHECK(ro.scripted_upkeep_plan.empty());   // consumed by the upkeep
    // Census (test 6): the two widened frames that took a decision were counted with their widths.
    CHECK(upkeepwin::g_frames.load() - frames0 >= 2);
    CHECK(upkeepwin::g_frame_width.load() - width0 >= 4);
    GameState ex = board;
    ex.turn_number = 4;
    ExecutorTurnP21(ex);
    CHECK(ex.players[1].life == ro.players[1].life);
    CHECK(FindP21(ex, 30)->age_counters == FindP21(ro, 30)->age_counters);
    CHECK(InHandP21(ex, 600) == InHandP21(ro, 600));
    CHECK(InHandP21(ex, 601) == InHandP21(ro, 601));
}

TEST_CASE("P21 fan: the second upkeep step's window is a searched BoundaryFan digit, never a default")
{
    GameState board = BaseP21(0);
    board.turn_number = 3;
    PutP21(board, "Braid of Fire", 30);
    PutP21(board, "Paradox Haze", 800).chosen_player = 0;
    board.players[0].hand.push_back(CardP21("Lightning Bolt", 600));
    board.players[0].hand.push_back(CardP21("Lightning Bolt", 601));
    const auto crossings = TurnSolver::UpkeepWindowBoundaryForTest(board);
    REQUIRE(crossings.size() >= 3);
    bool all_hold = false, hold_then_step2_cast = false, both_bolts = false;
    for (const auto& c : crossings)
    {
        const std::vector<int>& rec = c.first;
        REQUIRE(!rec.empty());
        CHECK(rec[0] != -2);   // ordinal 0 is recorded on every crossing (its menu offered a Bolt)
        if (c.second == 20) { all_hold = true; }
        // Hold at ordinal 0 (step 1), then a cast at a later ordinal (step 2): the second step was fanned on its own.
        if (rec[0] == 0 && rec.size() >= 2 && rec[1] > 0 && c.second < 20) { hold_then_step2_cast = true; }
        if (c.second == 14) { both_bolts = true; }
    }
    CHECK(all_hold);
    CHECK(hold_then_step2_cast);
    CHECK(both_bolts);
}

TEST_CASE("P21 byte-identity: without Braid's mana a pinned rank casts no instant (the tutor window's menu)")
{
    GameState board = BaseP21(0);
    board.turn_number = 3;
    PutP21(board, "Mountain", 31);
    board.players[0].hand.push_back(CardP21("Lightning Bolt", 600));
    board.scripted_upkeep_tutor = 1;   // no tutor in the menu: out of range -> Hold, as the tutor window always did
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(ro.players[1].life == 20);
    CHECK(InHandP21(ro, 600));
}

TEST_CASE("P21 wave 2 ships default OFF: a step whose cumulative upkeep floated nothing is not widened")
{
    // MTG_UPKEEP_WINDOW_WAVE2 unset (the shipped default): only floated mana widens a window (wave 1).
    if (UpkeepWindowWave2Enabled()) { MESSAGE("MTG_UPKEEP_WINDOW_WAVE2 is set in this environment: skipped"); return; }
    CHECK_FALSE(upkeepwin::Widened(0));
    CHECK(upkeepwin::Widened(1));
}

TEST_CASE("P21 dominance fold: more age counters on Braid of Fire dominates fewer (War-Riders keeps exact match)")
{
    // Fails without the fold: the default provider's AgeCounters axis is EqualRequired, so the two Braids' counts land in
    // their match keys and the snapshots never compare.
    auto snap = [](const std::string& card, int age)
    {
        GameState g = BaseP21(0);
        g.step = Step::Untap;   // a clean boundary (the Migloz test's shape)
        PutP21(g, card, 30).age_counters = age;
        return dominance::Build(g, DefaultProvider());
    };
    const dominance::DomSnap more = snap("Braid of Fire", 3);
    const dominance::DomSnap less = snap("Braid of Fire", 1);
    REQUIRE(more.comparable);
    REQUIRE(less.comparable);
    CHECK(dominance::Covers(more, less));
    CHECK_FALSE(dominance::Covers(less, more));
    // Varchild's War-Riders: its counters are a cost or fuel by deck, so the default stays exact match (no cover).
    const dominance::DomSnap wr3 = snap("Varchild's War-Riders", 3);
    const dominance::DomSnap wr1 = snap("Varchild's War-Riders", 1);
    REQUIRE(wr3.comparable);
    CHECK_FALSE(dominance::Covers(wr3, wr1));
}

// Integration fix (wip/ctl-integrated; the P25 hazard, a completeness defect): Arcane Denial's may-draw resolves at the
// TOP of the upkeep, so an upkeep-window option can exist only after it drew. Here the library's top card is a Lightning
// Bolt and Braid of Fire floats {R} in the upkeep window: drawing 1 (may rank 0, the provider's pick) makes "cast Bolt"
// a window option, drawing 0 (the LAST rank) does not. The tutor digit used to be outer to the may-draw digit, its width
// learned at the may-draw's last rank (1: Hold only), so the Bolt line was unfindable at any budget. The may-draw digit
// is now outer: the window's width is re-learned for every may-draw rank.
TEST_CASE("P25 completeness: an upkeep-window option that exists only at a NON-last may-draw rank is crossed")
{
    GameState board = BaseP21(0);
    board.turn_number = 3;
    PutP21(board, "Braid of Fire", 30);
    board.players[0].library.insert(board.players[0].library.begin(), CardP21("Lightning Bolt", 610));
    AddPendingUpkeepDraws(board.players[0], 0, 1);
    const std::vector<std::vector<int>> cr = TurnSolver::MayDrawTutorBoundaryForTest(board);
    REQUIRE(!cr.empty());
    bool drew_and_bolted = false, drew_and_held = false, declined = false;
    for (const std::vector<int>& c : cr)
    {
        REQUIRE(c.size() == 3u);
        CAPTURE(c[0]);
        CAPTURE(c[1]);
        CAPTURE(c[2]);
        if (c[0] == 0 && c[1] > 0 && c[2] == 17) { drew_and_bolted = true; }   // drew the Bolt, cast it in the window
        if (c[0] == 0 && c[1] == 0 && c[2] == 20) { drew_and_held = true; }
        if (c[0] == 1 && c[2] == 20) { declined = true; }                      // drew 0: nothing to cast
    }
    CHECK(drew_and_bolted);
    CHECK(drew_and_held);
    CHECK(declined);
    // Without the may-draw the Bolt never reaches the hand: no crossing casts it (the control).
    GameState none = board;
    none.players[0].pending_upkeep_may_draw = 0;
    for (const std::vector<int>& c : TurnSolver::MayDrawTutorBoundaryForTest(none)) { CHECK(c[2] == 20); }
}
