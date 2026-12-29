// set9 duel review, s9fix-suspend (logs/duel/s9fix-suspend.md): the upkeep RESOLUTION nodes -- a suspended burn spell's
// target (TurnSolver::ChooseRealResolutionSuspendBurn) and a rebound card's option (...Rebound) -- score every option on
// the duel side's K joint samples and pick by nck::Pick (MTG_DUEL_SUSPEND_KVOTE, heurarm DUEL_SUSPEND_KVOTE, DEFAULT ON),
// instead of one win turn on one sample (S9__EE__MBurn__01 seq 42: the Rift Bolt hit Burn's own face). K = 1 (goldfish,
// a forecast thread, the flag off) is the single-sample node, unchanged.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace
{
const CardDefinition& SuDef(const char* name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    return *d;
}

Card SuCard(const char* name, int number)
{
    Card c = SuDef(name).card;
    c.m_number = number;
    return c;
}

void SuPut(GameState& s, const char* name, int number, int controller)
{
    Permanent p;
    p.card = SuCard(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
}

// T6 upkeep shape (the s8fix-burn2 item 2a board): three Mountains, a library of Mountains, an opposing Silvergill Adept.
GameState SuBoard(int opp_life)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 6;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = opp_life;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 3; ++k) { SuPut(s, "Mountain", 70 + k, 0); }
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(SuCard("Mountain", 40 + k)); }
    SuPut(s, "Silvergill Adept", 90, 1);
    return s;
}

int SuFaceRank(const GameState& s, const CardDefinition& d)
{
    const std::vector<FixedBurnPin> legal = FixedBurnCandidates(s, 0, d, false, true);
    for (int r = 0; r < static_cast<int>(legal.size()); ++r)
    { if (legal[static_cast<std::size_t>(r)].first == 0) { return r; } }
    return -1;
}

// Records every nck::InstallSample(k) the node makes.
std::vector<int> g_su_installs;
void SuInstall(void*, int k) { g_su_installs.push_back(k); }

struct SuSampleHook
{
    nck::SampleFn saved_fn;
    void* saved_ctx;
    SuSampleHook() : saved_fn(nck::t_sample), saved_ctx(nck::t_sample_ctx)
    {
        g_su_installs.clear();
        nck::t_sample = &SuInstall;
        nck::t_sample_ctx = nullptr;
    }
    ~SuSampleHook() { nck::t_sample = saved_fn; nck::t_sample_ctx = saved_ctx; }
};
}  // namespace

TEST_CASE("s9fix-suspend: nck::ResolutionNodeK is K on a duel side's real turn only, and the arm turns it off")
{
    const int saved_k = nck::t_k;
    const heurarm::Arm saved_arm = heurarm::t_arm;
    nck::t_k = 1;
    CHECK(nck::ResolutionNodeK() == 1);   // goldfish / a forecast thread: the single-sample node
    nck::t_k = 8;
    CHECK(nck::ResolutionNodeK() == 8);   // DEFAULT ON
    nck::t_k = 40;
    CHECK(nck::ResolutionNodeK() == 16);  // the K clamp every K site uses
    nck::t_k = 8;
    heurarm::t_arm[heurarm::DUEL_SUSPEND_KVOTE] = 0;
    CHECK(nck::ResolutionNodeK() == 1);   // the per-job control arm
    heurarm::t_arm[heurarm::DUEL_SUSPEND_KVOTE] = 1;
    CHECK(nck::ResolutionNodeK() == 8);
    CHECK(std::string(heurarm::Name(heurarm::DUEL_SUSPEND_KVOTE)) == "MTG_DUEL_SUSPEND_KVOTE");
    heurarm::t_arm = saved_arm;
    nck::t_k = saved_k;
}

TEST_CASE("s9fix-suspend: the suspended-burn node's K-sample vote takes the lethal face target; K = 1 is unchanged")
{
    const CardDefinition& rb = SuDef("Rift Bolt");
    const Card card = SuCard("Rift Bolt", 5);
    SuspendedCard sc;
    sc.card = card;
    sc.arrive_turn = 6;
    const std::vector<SuspendedCard> snap{ sc };
    const std::vector<SuspendedCard> rem;
    const SuspendArrivalCtx ctx{ &snap, 0, &rem };

    GameState s = SuBoard(3);   // the Bolt at the face wins at the upkeep; at the Adept nothing wins
    s.scripted_suspend_burn_cursor = 1;
    const int face = SuFaceRank(s, rb);
    REQUIRE(face >= 0);
    REQUIRE(FixedBurnCandidates(s, 0, rb, false, true).size() >= 2);

    int views = 0;
    const std::function<GameState(int)> same = [&](int) { ++views; return s; };
    {
        SuSampleHook hook;
        CHECK(TurnSolver::ChooseRealResolutionSuspendBurn(s, 0, card, 0, ctx, 2, 10, nullptr, false, 4, &same) == face);
        CHECK(views == 3);   // samples 1..3, each built once (on pass 0)
        REQUIRE_FALSE(g_su_installs.empty());
        CHECK(g_su_installs.back() == 0);   // sample 0's forecast is back in force when the node returns
        for (int k = 1; k < 4; ++k)
        { CHECK(std::find(g_su_installs.begin(), g_su_installs.end(), k) != g_su_installs.end()); }
    }
    // A sample whose target list differs (here: the Adept gone, one target) is left out, never mis-mapped.
    views = 0;
    const std::function<GameState(int)> one_short = [&](int k)
    {
        ++views;
        GameState v = s;
        if (k == 2)
        {
            for (std::size_t i = 0; i < v.battlefield.size(); ++i)
            { if (v.battlefield[i].controller_index == 1) { v.battlefield.erase(v.battlefield.begin() + static_cast<long>(i)); break; } }
        }
        return v;
    };
    {
        SuSampleHook hook;
        CHECK(TurnSolver::ChooseRealResolutionSuspendBurn(s, 0, card, 0, ctx, 2, 10, nullptr, false, 4, &one_short) == face);
        CHECK(views == 3);
    }
    // Nothing at depth 0, K or not.
    CHECK(TurnSolver::ChooseRealResolutionSuspendBurn(s, 0, card, 0, ctx, 0, 10, nullptr, false, 4, &same) == -1);
    // K = 1 (and a null sampler) is the single-sample node: the same answer, no sample built.
    views = 0;
    const int k1 = TurnSolver::ChooseRealResolutionSuspendBurn(s, 0, card, 0, ctx, 2, 10, nullptr, false, 1, &same);
    CHECK(views == 0);
    CHECK(k1 == TurnSolver::ChooseRealResolutionSuspendBurn(s, 0, card, 0, ctx, 2, 10, nullptr, false));
    CHECK(k1 == face);
}

TEST_CASE("s9fix-suspend: the suspended-burn K vote prefers the face when face damage is strictly better on every sample")
{
    // Opponent at 3 on samples 1..3 (the face kills at the upkeep), at 20 on sample 0 (nothing wins there for either
    // target). Single-sample scoring sees a tie on sample 0 and keeps rank 0; the vote counts samples won and takes the
    // face whatever its rank.
    const CardDefinition& rb = SuDef("Rift Bolt");
    const Card card = SuCard("Rift Bolt", 5);
    SuspendedCard sc;
    sc.card = card;
    sc.arrive_turn = 6;
    const std::vector<SuspendedCard> snap{ sc };
    const std::vector<SuspendedCard> rem;
    const SuspendArrivalCtx ctx{ &snap, 0, &rem };
    GameState s = SuBoard(20);
    s.scripted_suspend_burn_cursor = 1;
    const int face = SuFaceRank(s, rb);
    REQUIRE(face >= 0);
    const std::function<GameState(int)> low = [&](int) { GameState v = s; v.players[1].life = 3; return v; };
    SuSampleHook hook;
    CHECK(TurnSolver::ChooseRealResolutionSuspendBurn(s, 0, card, 0, ctx, 2, 10, nullptr, false, 4, &low) == face);
}

TEST_CASE("s9fix-suspend: the rebound node's K-sample vote scores every option and restores sample 0")
{
    const CardDefinition& cv = SuDef("Consuming Vapors");
    const Card card = SuCard("Consuming Vapors", 6);
    const std::vector<SuspendedCard> snap;
    const std::vector<SuspendedCard> rem;
    const SuspendArrivalCtx ctx{ &snap, 0, &rem };
    GameState s = SuBoard(20);
    const int width = static_cast<int>(ReboundMenu(s, 0, cv).size());
    REQUIRE(width >= 2);   // at least: cast at the opponent, decline
    int views = 0;
    const std::function<GameState(int)> same = [&](int) { ++views; return s; };
    SuSampleHook hook;
    const int rank = TurnSolver::ChooseRealResolutionRebound(s, 0, card, ctx, 2, 10, nullptr, false, 3, &same);
    CHECK(rank >= 0);
    CHECK(rank < width);
    CHECK(views == 2);
    REQUIRE_FALSE(g_su_installs.empty());
    CHECK(g_su_installs.back() == 0);
    CHECK(TurnSolver::ChooseRealResolutionRebound(s, 0, card, ctx, 0, 10, nullptr, false, 3, &same) == -1);
}
