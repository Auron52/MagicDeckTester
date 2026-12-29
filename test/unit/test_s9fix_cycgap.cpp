// s9fix-cycgap (logs/duel/s9fix-cycgap.md): Unpredictable Cyclone's own decisions against Enchanted Evening.
//   1. MTG_DUEL_FC_ADD_CF (Gap B, DEFAULT ON, a model completeness fix): a lookahead line that ADDED one of our
//      permanents since the forecast (ours, nontoken, nonland, printed noncreature, not an Aura) reads the forecast
//      replayed with it projected onto the forecast side's board from the round it entered (RemovalCounterfactual's
//      dest-8 entries, InsertForecastAdditions), so the other side's own engine may answer it.
//   2. MTG_DUEL_GAINED_EXTRA_ROUND (Gap D, DEFAULT ON, a model correction): an extra turn of ours gained DURING the
//      opponent's turn in a duel lookahead (the walk into Emrakul at their end step) follows our next ordinary turn,
//      a new round, with no opponent turn between (GameState::AdvanceTurnCounter regular_first, both worlds).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/EngineFlags.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfile.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLoadedCycgap()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

constexpr int kPC = duel::kProjBase;

GameState FreshCycgap()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

// One of OUR real permanents (its definition kept), by printed card.
Permanent& PutOwn(GameState& s, const std::string& name, int number, bool entered_this_turn = true)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Permanent p;
    p.card = d->card;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = entered_this_turn;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

struct AddFixture
{
    duel::Forecast fc;
    std::shared_ptr<duel::ForecastRemovalAlt> ra;
    std::vector<std::vector<duel::ForecastRemoval>> calls;
};

std::unique_ptr<AddFixture> MakeAddFixture()
{
    auto f = std::make_unique<AddFixture>();
    f->fc.base_turn = 3;
    duel::ForecastTurn ft;
    ft.burn = 0;
    f->fc.turns = { ft, ft, ft };
    f->fc.start_ours = { kPC + 5 };   // our permanent #5 was on the board the forecast was made against
    f->fc.start_ours_on = true;
    f->ra = std::make_shared<duel::ForecastRemovalAlt>();
    AddFixture* fx = f.get();
    f->ra->make = [fx](const std::vector<duel::ForecastRemoval>& removed)
    {
        fx->calls.push_back(removed);
        duel::ForecastTurn t;
        t.burn = 7;   // marks "the counterfactual was read"
        return std::vector<duel::ForecastTurn>{ t, t, t };
    };
    f->fc.removal = f->ra;
    return f;
}
}  // namespace

TEST_CASE("s9fix-cycgap item 1: the addition counterfactual's slot and default")
{
    CHECK(heurarm::SlotOf("MTG_DUEL_FC_ADD_CF") == heurarm::DUEL_FC_ADD_CF);
    CHECK(duel::FcAddCfOn());   // DEFAULT ON (the test environment sets no MTG_DUEL_FC_ADD_CF)
}

TEST_CASE("s9fix-cycgap item 1: which of our permanents an addition read covers")
{
    EnsureCardsLoadedCycgap();
    GameState s = FreshCycgap();
    CHECK(duel::FcAddEligible(PutOwn(s, "Unpredictable Cyclone", 7)));   // an enchantment: yes
    CHECK(!duel::FcAddEligible(PutOwn(s, "Street Wraith", 8)));          // a creature: its combat is the lookahead's own
    CHECK(!duel::FcAddEligible(PutOwn(s, "Island", 9)));                  // a land: no
    CHECK(!duel::FcAddEligible(PutOwn(s, "Utopia Sprawl", 10)));          // an Aura: it goes with its host
    {
        Permanent& t = PutOwn(s, "Unpredictable Cyclone", 11);
        t.is_token = true;
        CHECK(!duel::FcAddEligible(t));                                    // a token: no
    }
    {
        Permanent& o = PutOwn(s, "Unpredictable Cyclone", 12);
        o.controller_index = 1;
        CHECK(!duel::FcAddEligible(o));                                    // not ours
    }
    {
        // Animated by a type static (Opalescence): still PRINTED noncreature, so covered.
        Permanent& a = PutOwn(s, "Unpredictable Cyclone", 13);
        a.card.AddType(CardType::Creature);
        a.card.m_power = 5;
        a.card.m_toughness = 5;
        CHECK(duel::FcAddEligible(a));
    }
}

TEST_CASE("s9fix-cycgap item 1: a line that cast Unpredictable Cyclone reads the forecast replayed with it")
{
    EnsureCardsLoadedCycgap();
    auto f = MakeAddFixture();
    {
        // Nothing added (our #5 was there already): exactly the forecast, nothing played.
        GameState a = FreshCycgap();
        PutOwn(a, "Unpredictable Cyclone", 5, /*entered_this_turn=*/false);
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) == nullptr);
        CHECK(f->calls.empty());
    }
    {
        // A creature added (Curator cast): not covered, nothing played.
        GameState a = FreshCycgap();
        PutOwn(a, "Curator of Mysteries", 6);
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) == nullptr);
        CHECK(f->calls.empty());
    }
    GameState a = FreshCycgap();
    PutOwn(a, "Unpredictable Cyclone", 7);   // cast this turn (round k = 1)
    {
        std::vector<int> nums = { 99 };
        const std::vector<duel::ForecastTurn>* got = duel::RemovalCounterfactual(a, f->fc, &nums, nullptr);
        REQUIRE(got != nullptr);
        CHECK(got->front().burn == 7);
        CHECK(nums.empty());   // an addition is not a removal (the hook's first-round board is unchanged)
        REQUIRE(f->calls.size() == 1);
        REQUIRE(f->calls[0].size() == 1);
        const duel::ForecastRemoval& r = f->calls[0][0];
        CHECK(r.num == kPC + 7);
        CHECK(r.dest == 8);
        CHECK(r.at == 1);
        REQUIRE(r.add != nullptr);
        CHECK(r.add->controller_index == 1);   // the forecast side's opponent there
        CHECK(r.add->card.m_number == kPC + 7);
        CHECK(r.add->card.m_name.str() == "Unpredictable Cyclone (opp)");
        CHECK(r.add->card.HasType(CardType::Enchantment));
        CHECK((r.pos >> 24) == 1);
        CHECK((r.pos & 0xFFFFFF) == duel::FcAddKey(*r.add));
    }
    {
        // The same line again (another rollout reaching the same board): the cached game.
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) != nullptr);
        CHECK(f->calls.size() == 1);
        CHECK(f->ra->made.load() == 1);
    }
    {
        // A different projection (tapped) is a different key: its own game, so a cached game is a pure function of its key.
        GameState b = a;
        b.battlefield.back().tapped = true;
        CHECK(duel::RemovalCounterfactual(b, f->fc, nullptr, nullptr) != nullptr);
        CHECK(f->calls.size() == 2);
    }
    {
        // Round 2: cast in the turn just played -> it enters at round 2; cast earlier -> round 1 (the first game).
        GameState c = a;
        c.turn_number = 4;
        CHECK(duel::RemovalCounterfactual(c, f->fc, nullptr, nullptr) != nullptr);
        REQUIRE(f->calls.size() == 3);
        CHECK(f->calls[2][0].at == 2);
        GameState d = a;
        d.turn_number = 4;
        d.battlefield.back().entered_this_turn = false;
        CHECK(duel::RemovalCounterfactual(d, f->fc, nullptr, nullptr) != nullptr);
        CHECK(f->calls.size() == 3);   // the round-1 game, cached
    }
    {
        // Without the record (a hand-built forecast, or develop_alt off): no addition read.
        f->fc.start_ours_on = false;
        CHECK(duel::RemovalCounterfactual(a, f->fc, nullptr, nullptr) == nullptr);
        f->fc.start_ours_on = true;
    }
}

TEST_CASE("s9fix-cycgap item 1: additions enter the forecast side's board at their round")
{
    EnsureCardsLoadedCycgap();
    GameState src = FreshCycgap();
    const Permanent& cyc = PutOwn(src, "Unpredictable Cyclone", 7);
    const duel::PubPerm pp = duel::SnapshotPerm(src, cyc, 0);
    std::vector<duel::ForecastRemoval> adds(2);
    adds[0].num = kPC + 7;
    adds[0].dest = 8;
    adds[0].at = 1;
    adds[0].add = std::make_shared<const Permanent>(pp.perm);
    Permanent second = pp.perm;
    second.card.m_number = kPC + 8;
    adds[1].num = kPC + 8;
    adds[1].dest = 8;
    adds[1].at = 2;
    adds[1].add = std::make_shared<const Permanent>(second);
    GameState y = FreshCycgap();   // the forecast side's state: player 0 = it, player 1 = us
    CHECK(duel::InsertForecastAdditions(y, adds, 1) == 1);
    CHECK(y.battlefield.size() == 1);
    CHECK(y.battlefield[0].controller_index == 1);
    CHECK(y.battlefield[0].card.m_number == kPC + 7);
    CHECK(duel::InsertForecastAdditions(y, adds, 1) == 0);   // already there: never twice
    CHECK(duel::InsertForecastAdditions(y, adds, 2) == 1);
    CHECK(y.battlefield.size() == 2);
    CHECK(duel::InsertForecastAdditions(y, adds, 3) == 0);
    // A board / hand removal entry is never inserted.
    std::vector<duel::ForecastRemoval> other(1);
    other[0].num = kPC + 9;
    other[0].dest = 0;
    other[0].add = std::make_shared<const Permanent>(second);
    CHECK(duel::InsertForecastAdditions(y, other, 1) == 0);
}

// ---- item 2: an extra turn gained during the opponent's turn (MTG_DUEL_GAINED_EXTRA_ROUND) ----
namespace
{
// Our end step, round 3, with a library to draw from (nothing else: the transition alone is under test).
GameState CycgapEndStep()
{
    EnsureCardsLoadedCycgap();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::Ending;
    s.step = Step::End;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    const CardDefinition* d = CardDatabase::Instance().Lookup("Island");
    REQUIRE(d != nullptr);
    for (int k = 0; k < 8; ++k)
    {
        Card c = d->card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
void BackToEndStep(GameState& s)
{
    s.phase = Phase::Ending;
    s.step = Step::End;
}
// The lookahead's opponent turn (the duel hook): its FIRST call gives us an extra turn, as our walk into Emrakul at the
// opponent's end step does (duel/DuelHold.cpp Walk::EndStep -> the cast trigger's QueueExtraTurn).
int g_cg_opp_turns = 0;
bool CgGainExtraOnce(GameState& s)
{
    if (++g_cg_opp_turns == 1) { s.QueueExtraTurn(0); }
    return true;
}
bool CgCountOnly(GameState&)
{
    ++g_cg_opp_turns;
    return true;
}
struct CgHookScope
{
    explicit CgHookScope(duelhook::OppCombatFn f, int force) { duelhook::t_opp_combat = f; gainedextra::t_force = force; g_cg_opp_turns = 0; }
    ~CgHookScope() { duelhook::t_opp_combat = nullptr; gainedextra::t_force = -1; }
};
}  // namespace

TEST_CASE("s9fix-cycgap item 2: the gained-extra-turn round's slot and default")
{
    CHECK(std::string(heurarm::Name(heurarm::DUEL_GAINED_EXTRA_ROUND)) == "MTG_DUEL_GAINED_EXTRA_ROUND");
    if (std::getenv("MTG_DUEL_GAINED_EXTRA_ROUND") == nullptr) { CHECK(DuelGainedExtraRoundOn()); }   // DEFAULT ON
}

TEST_CASE("s9fix-cycgap item 2: AdvanceTurnCounter's regular_first starts the round and keeps the extra turn")
{
    GameState s;
    s.turn_number = 3;
    s.QueueExtraTurn(0);
    s.AdvanceTurnCounter(/*regular_first=*/true);
    CHECK(s.turn_number == 4);
    CHECK_FALSE(s.in_extra_turn);
    CHECK(s.pending_extra_turns == 1);
    CHECK(s.NextExtraTurnIsOurs());
    s.AdvanceTurnCounter();
    CHECK(s.turn_number == 4);
    CHECK(s.in_extra_turn);
    CHECK(s.pending_extra_turns == 0);
    CHECK(s.extra_turns_taken == 1);
    CHECK(s.TurnSeq() == 5);
}

TEST_CASE("s9fix-cycgap item 2: the lookahead -- an extra turn gained on the opponent's turn follows our next round")
{
    SUBCASE("on: round 4, then the extra turn in round 4, then the opponent's turn and round 5")
    {
        CgHookScope hook(&CgGainExtraOnce, 1);
        GameState s = CycgapEndStep();
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
        CHECK(g_cg_opp_turns == 1);
        CHECK(s.turn_number == 4);              // a win here is no longer a round-3 (this-turn) kill
        CHECK_FALSE(s.in_extra_turn);
        CHECK(s.pending_extra_turns == 1);
        BackToEndStep(s);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
        CHECK(g_cg_opp_turns == 1);             // no opponent turn before the extra turn (CR 500.7)
        CHECK(s.turn_number == 4);              // extra turns do not count (USER 2026-10-26)
        CHECK(s.in_extra_turn);
        CHECK(s.pending_extra_turns == 0);
        BackToEndStep(s);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
        CHECK(g_cg_opp_turns == 2);
        CHECK(s.turn_number == 5);
        CHECK_FALSE(s.in_extra_turn);
    }
    SUBCASE("off (=0, the A/B control): the old labelling -- the extra turn keeps round 3, then a phantom opponent turn")
    {
        CgHookScope hook(&CgGainExtraOnce, 0);
        GameState s = CycgapEndStep();
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
        CHECK(s.turn_number == 3);
        CHECK(s.in_extra_turn);
        CHECK(s.pending_extra_turns == 0);
        BackToEndStep(s);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
        CHECK(g_cg_opp_turns == 2);
        CHECK(s.turn_number == 4);
    }
    SUBCASE("unchanged: an extra turn gained on OUR turn (Emrakul cast in our main) is taken at once in the same round")
    {
        CgHookScope hook(&CgCountOnly, 1);
        GameState s = CycgapEndStep();
        s.QueueExtraTurn(0);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
        CHECK(g_cg_opp_turns == 0);
        CHECK(s.turn_number == 3);
        CHECK(s.in_extra_turn);
    }
    SUBCASE("unchanged: no duel hook (goldfish) -- nothing can be gained on the opponent's turn")
    {
        gainedextra::t_force = 1;
        GameState s = CycgapEndStep();
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
        CHECK(s.turn_number == 4);
        CHECK(s.pending_extra_turns == 0);
        gainedextra::t_force = -1;
    }
}

TEST_CASE("s9fix-cycgap item 2: the rollout twin (GameEngine::RunTurnFrom) labels the gained extra turn the same way")
{
    for (int force : { 1, 0 })
    {
        CAPTURE(force);
        AIEngine ai{ MulliganProfile::DefaultProfile(), 3, 20 };
        GameEngine ge{ ai };
        MtgTestSeam::AiSetInRollout(ai, true);   // the duel hook runs in a lookahead rollout only
        CgHookScope hook(&CgGainExtraOnce, force);
        GameState s = CycgapEndStep();
        REQUIRE(ge.AdvanceToFirstMainForTest(s));
        CHECK(g_cg_opp_turns == 1);
        if (force == 1)
        {
            CHECK(s.turn_number == 4);
            CHECK_FALSE(s.in_extra_turn);
            CHECK(s.pending_extra_turns == 1);
        }
        else
        {
            CHECK(s.turn_number == 3);
            CHECK(s.in_extra_turn);
            CHECK(s.pending_extra_turns == 0);
        }
        MtgTestSeam::AiSetInRollout(ai, false);
    }
}
