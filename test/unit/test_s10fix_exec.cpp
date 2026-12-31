// Set10 review, executor group (logs/duel/s10fix-exec.md).
//
//  1. S10__Stompy__EE__00 seq 98-100: Enchanted Evening at 3 life cast Idyllic Tutor for Parallax Wave with exactly
//     {2}{W}{W} open and ended the turn. A tutor carries no OrderingOpaque param, so the plan ran the executor's CLEAN
//     cast loop, which never armed the deferred re-solve the rollout arms after a tutor (and a blind duel side's plan
//     without breakpoint records ran COMMITTED, so no site re-solved it at all).
//  2. S10__Stompy__Cyclone__00 seq 70: after Brainstorm showed Emrakul every K-world search chose "Unpredictable
//     Cyclone + Curator cycle", but the executor's inline breakpoint re-solve -- one SolveWithLookahead on ONE sampled
//     view -- committed no pass and played candidates.front(), the plan with the highest STATIC value.
// The fixes: on a blind duel side's real turn a breakpoint is a PHASE RE-SEARCH (AIEngine::BpReSolveRequested: the plan
// stops there and GameEngine re-enters the phase, whose search is the K-sample vote); the clean loop arms the deferred
// tutor / put site; and SolveWithLookahead's overrun guard never rolls back pass 0, so a budgeted root always commits a
// completed pass instead of falling to an unranked front().
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/MulliganProfile.h"
#include "ai/RootTrace.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelRunner.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{
void LoadS10()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardOf(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

void PutLand(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = CardOf(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}

Action CastOf(const std::string& name, int hand_index)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = d->card.m_name;
    a.def = d;
    a.hand_index = hand_index;
    a.cost = d->card.m_mana_cost;
    a.card_mv = d->card.m_mana_cost.ManaValue();
    return a;
}

int InHand(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].hand) { n += c.m_name.str() == name ? 1 : 0; }
    return n;
}

struct BlindOn
{
    long long saved;
    BlindOn() : saved(gamesetup::t_setup.blind_salt) { gamesetup::t_setup.blind_salt = 1; }
    ~BlindOn() { gamesetup::t_setup.blind_salt = saved; }
};

GameState DuelBoard()
{
    GameState s;
    s.players[0].life = 3;
    s.players[1].life = 14;
    s.turn_number = 7;
    duel::PrepareDuelState(s);
    s.active_player_index = 0;
    s.players[0].lands_played_this_turn = 1;
    return s;
}
}  // namespace

// Item 1, EE: the tutor's deferred re-solve is armed from the CLEAN loop, and on a blind duel side's real turn it is a
// phase re-search (the plan is not committed, nothing is re-solved inline on one view). Off the real turn nothing asks.
TEST_CASE("s10fix-exec: a tutor in a clean set on a blind duel real turn asks for a phase re-search")
{
    LoadS10();
    BlindOn blind;
    for (int live = 0; live <= 1; ++live)
    {
        INFO("live " << live);
        AIEngine ai(MulliganProfile::DefaultProfile(), 3, 20);
        GameEngine eng(ai);
        GameState s = DuelBoard();
        for (int k = 0; k < 5; ++k) { PutLand(s, "Plains", 60 + k); }   // {2}{W} for the Tutor, {2}{W}{W} for the Wave
        s.players[0].hand.push_back(CardOf("Idyllic Tutor", 50));
        s.players[0].library.push_back(CardOf("Parallax Wave", 100));
        for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardOf("Plains", 900 + k)); }
        TurnSolver::Plan plan;
        Action t = CastOf("Idyllic Tutor", 0);
        t.tutor_target = "Parallax Wave";
        plan.actions.push_back(t);
        MtgTestSeam::CommitPhasePlan(ai, plan, true);
        duelhook::t_real = live != 0 ? &s : nullptr;
        const long long r0 = MtgTestSeam::BpResolves(ai);
        const bool again = ai.TakeTurn(s, true, [&eng](GameState& st) { MtgTestSeam::GeResolveStack(eng, st); });
        duelhook::t_real = nullptr;
        CHECK(InHand(s, "Idyllic Tutor") == 0);
        CHECK(InHand(s, "Parallax Wave") == 1);   // the tutor resolved
        if (live != 0)
        {
            CHECK(ai.BpReSolveRequested());   // the breakpoint was reached (it was not, before: the clean loop)...
            CHECK(again);                     // ...and GameEngine re-enters the phase for the K-sample search
            CHECK(ai.CommittedLineSize() == 0);
            CHECK(MtgTestSeam::BpResolves(ai) == r0);   // no inline one-view re-solve
        }
        else
        {
            CHECK_FALSE(ai.BpReSolveRequested());
        }
    }
}

// Item 2, Cyclone: a draw breakpoint on a blind duel side's real turn stops the plan (the cast after Brainstorm is not
// made) and asks for the phase re-search; the inline one-view re-solve that played front() never runs.
TEST_CASE("s10fix-exec: a draw breakpoint on a blind duel real turn is a phase re-search, not an inline one-view re-solve")
{
    LoadS10();
    BlindOn blind;
    AIEngine ai(MulliganProfile::DefaultProfile(), 3, 20);
    GameEngine eng(ai);
    GameState s = DuelBoard();
    PutLand(s, "Island", 60);
    PutLand(s, "Mountain", 61);
    s.players[0].hand.push_back(CardOf("Brainstorm", 50));
    s.players[0].hand.push_back(CardOf("Lightning Bolt", 51));
    s.players[0].hand.push_back(CardOf("Goblin Guide", 52));
    s.players[0].hand.push_back(CardOf("Mountain", 53));
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardOf(k % 2 ? "Island" : "Chain Lightning", 900 + k)); }
    TurnSolver::Plan plan;
    plan.actions.push_back(CastOf("Brainstorm", 0));
    plan.actions.push_back(CastOf("Goblin Guide", 2));
    plan.bp_choice = 0;   // a searched continuation at the Brainstorm (the sampled world's)
    MtgTestSeam::CommitPhasePlan(ai, plan, true);
    duelhook::t_real = &s;
    const long long r0 = MtgTestSeam::BpResolves(ai);
    const bool again = ai.TakeTurn(s, true, [&eng](GameState& st) { MtgTestSeam::GeResolveStack(eng, st); });
    duelhook::t_real = nullptr;
    CHECK(InHand(s, "Brainstorm") == 0);
    CHECK(ai.BpReSolveRequested());
    CHECK(again);
    CHECK(ai.CommittedLineSize() == 0);
    CHECK(MtgTestSeam::BpResolves(ai) == r0);
    // Item (d): the prepay stopped at the Brainstorm, so the Goblin Guide's {R} was not tapped ahead of the re-search
    // (the Mountain is untapped and nothing floats).
    bool mountain_untapped = false;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 0 && p.card.m_name.str() == "Mountain" && !p.tapped) { mountain_untapped = true; } }
    CHECK(mountain_untapped);
    CHECK(s.floating_mana.Total() == 0);
}

// Item 2, the solver half: a budgeted SolveWithLookahead root whose pass 0 exhausts the budget mid-pass used to roll
// the pass back and return candidates.front() with NO pass committed (the root recorder's sub_depth -1). Pass 0 now
// always completes, so the root commits a ranked pass.
TEST_CASE("s10fix-exec: a budgeted SolveWithLookahead root always commits pass 0, even past its budget")
{
    LoadS10();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.game_seed = 7071;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    PutLand(s, "Mountain", 60);
    PutLand(s, "Mountain", 61);
    PutLand(s, "Forest", 62);
    s.players[0].hand.push_back(CardOf("Lightning Bolt", 50));
    s.players[0].hand.push_back(CardOf("Goblin Guide", 51));
    s.players[0].hand.push_back(CardOf("Llanowar Elves", 52));
    s.players[0].hand.push_back(CardOf("Chain Lightning", 53));
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardOf(k % 2 ? "Mountain" : "Goblin Guide", 900 + k)); }
    std::vector<roottrace::Solve> sink;
    roottrace::t_sink = &sink;
    SearchBudget tiny(1);   // one unit: the first candidate's rollout exhausts it
    TurnSolver::ClearPerGameCaches();
    const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, true, 2, 8, &tiny, true, false, nullptr);
    roottrace::t_sink = nullptr;
    REQUIRE(sink.size() == 1);
    CHECK(sink[0].budgeted);
    CHECK(sink[0].cands.size() > 1);     // a contest, not a forced line
    CHECK(sink[0].sub_depth == 0);       // pass 0 committed (was -1: rolled back, front() played)
    CHECK(tiny.Used() > tiny.Limit());   // it really ran past the budget
    (void)p;
}
