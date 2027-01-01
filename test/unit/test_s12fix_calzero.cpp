// s12fix-calzero (logs/duel/s12fix-calzero.md; set 11 FIX-QUEUE #30): A CALIBRATION THAT CAN LEARN NOTHING DOES NOT PAY ITS
// ROLLOUT HALF TWICE (MTG_FIT_CAL_ZERO, DEFAULT OFF; TurnSolver.cpp FitCalZeroOn). When the lazy FIT R calibration's leafless
// half sees no leaf on an exhausted budget, R is the prior whatever its rollout half costs, so that half is handed to the FIT
// block: at dpass 1 the FIT pass IS it, otherwise it runs late, unchanged.
//   1. flag default;
//   2. the mechanism on a no-win board with an exhausted budget: today the rollout half runs on credit and teaches nothing
//      (l1 = 0); with deferral it is not run, the ceiling it would run under is handed over, the enclosing ceiling is restored;
//      run late it is byte-identical (units, line) to the in-place half;
//   3. a budget with room (and an unlimited one) never defers;
//   4. a Merfolk (FIT shape) forecast game: a game in which no calibration deferred is the flag-off game exactly; one in which
//      one did is deterministic.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/MulliganProfileIO.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <cstdlib>
#include <memory>
#include <string>

void S12fixCalZeroCalibrateForTest(const GameState& state, int max_turns, SearchBudget* budget, bool allow_defer,
                                   long long out[8], std::string& sig);                                    // TurnSolver.cpp
void S12fixCalZeroRolloutHalfForTest(const GameState& state, int max_turns, SearchBudget* budget, long long lim,
                                     long long out[3], std::string& sig);                                  // TurnSolver.cpp
namespace duel
{
void DuelPlayForecastFitRForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                                 int gi, const FcFitR* seed_r, int mode, FcFitR& out_r, std::string& fp,
                                 long long& units);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& CzDef(const char* n)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(n);
    REQUIRE(d != nullptr);
    return *d;
}
// The duel sweep S1 no-win board (test_duel_sweep_s1.cpp NoWinCalibrationBoard): the opponent at 500 life, so every rollout
// runs to max_turns -- the Cyclone-forecast shape (a rollout leaf costs a full play-out).
GameState CzNoWinBoard()
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 500;
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Vampires/Vampires.cod")));
    for (int k = 0; k < 30; ++k)
    {
        Card c = CzDef(k % 2 == 0 ? "Swamp" : "Mountain").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    const char* lands[] = { "Swamp", "Swamp", "Swamp", "Mountain", "Mountain" };
    for (int k = 0; k < 5; ++k)
    {
        Permanent p;
        p.card = CzDef(lands[k]).card; p.card.m_number = 50 + k;
        p.controller_index = 0; p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    const char* hand[] = { "Vampire of the Dire Moon", "Bloodghast", "Asylum Visitor", "Markov Baron", "Falkenrath Pit Fighter" };
    for (int k = 0; k < 5; ++k)
    {
        Card c = CzDef(hand[k]).card; c.m_number = 10 + k;
        s.players[0].hand.push_back(c);
    }
    return s;
}
}   // namespace

TEST_CASE("s12fix-calzero: flag default")
{
    // A play change in one case (the FIT pass commits the calibration's search, not its warm-TT repeat): OFF until the USER's call.
    if (std::getenv("MTG_FIT_CAL_ZERO") == nullptr) { CHECK_FALSE(TurnSolver::FitCalZeroOnForTest()); }
}

TEST_CASE("s12fix-calzero: an exhausted calibration measures nothing; deferred, its rollout half is not run, and run late it is identical")
{
    constexpr int kMaxTurns = 12;
    constexpr long long kLimit = 4000;   // ceiling 4,000 + 25 x 4,000 = 104,000: far above this board's d1 rollout pass (~26K)
    const GameState s = CzNoWinBoard();
    long long a[8] = {}, b[8] = {}, late[3] = {};
    std::string sig_a, sig_b, sig_late;

    // TODAY (deferral not allowed): the budget is already spent, the leafless half stops at its first plan loop and counts no
    // leaf, and the rollout half still runs a full d1 rollout pass on credit -- R is the prior whatever it costs.
    TurnSolver::ClearPerGameCaches();
    SearchBudget in_place(kLimit);
    in_place.Consume(kLimit);
    S12fixCalZeroCalibrateForTest(s, kMaxTurns, &in_place, false, a, sig_a);
    MESSAGE("in place: t1 ", a[0], " h1 ", a[1], " l1 ", a[2], " cut ", a[3], " used ", in_place.Used());
    CHECK(a[2] == 0);        // no leaf: nothing to learn R from
    CHECK(a[5] == 1);        // the zero case
    CHECK(a[4] == 0);        // not deferred
    CHECK(a[3] == 0);        // not cut (the ceiling is above the pass)
    REQUIRE(a[1] > 0);       // ... yet the rollout half spent units: the waste
    CHECK(!sig_a.empty());
    CHECK(in_place.OverrunLimit() == 0);

    // DEFERRED: the same calibration stops after the leafless half and hands over the ceiling its rollout half runs under.
    TurnSolver::ClearPerGameCaches();
    SearchBudget deferred(kLimit);
    deferred.Consume(kLimit);
    const long long d0 = TurnSolver::FitCalZeroDeferredForTest();
    S12fixCalZeroCalibrateForTest(s, kMaxTurns, &deferred, true, b, sig_b);
    CHECK(TurnSolver::FitCalZeroDeferredForTest() - d0 == 1);
    CHECK(b[4] == 1);
    CHECK(b[5] == 1);
    CHECK(b[1] == 0);
    CHECK(b[2] == 0);
    CHECK(b[0] == a[0]);                                    // the leafless half is unchanged
    CHECK(deferred.Used() == kLimit + a[0]);                // only the leafless half was paid
    CHECK(b[6] == kLimit + 25 * kLimit);                    // the proportional ceiling, armed from Used() at the start
    CHECK(deferred.OverrunLimit() == 0);                    // the enclosing (disarmed) ceiling restored

    // LATE (the FIT block's route when the pass is not at depth 1): identical to the in-place half, units and line.
    S12fixCalZeroRolloutHalfForTest(s, kMaxTurns, &deferred, b[6], late, sig_late);
    CHECK(late[0] == a[1]);
    CHECK(late[1] == a[3]);
    CHECK(late[2] == a[7]);
    CHECK(sig_late == sig_a);
    CHECK(deferred.Used() == in_place.Used());
    CHECK(deferred.OverrunLimit() == 0);

    // An enclosing ceiling tighter than the proportional one is handed over as the half's ceiling, never widened.
    TurnSolver::ClearPerGameCaches();
    SearchBudget outer(kLimit);
    outer.Consume(kLimit);
    outer.SetOverrunLimit(kLimit + 40);
    S12fixCalZeroCalibrateForTest(s, kMaxTurns, &outer, true, b, sig_b);
    if (b[3] == 0)   // the leafless half itself may already trip a 40-unit ceiling; then it is a cut, never deferred
    {
        CHECK(b[4] == 1);
        CHECK(b[6] == kLimit + 40);
    }
    else
    {
        CHECK(b[4] == 0);
    }
    CHECK(outer.OverrunLimit() == kLimit + 40);
}

TEST_CASE("s12fix-calzero: a calibration with budget left, or unlimited, never defers")
{
    constexpr int kMaxTurns = 12;
    const GameState s = CzNoWinBoard();
    long long o[8] = {};
    std::string sig;

    TurnSolver::ClearPerGameCaches();
    SearchBudget unlimited(0);
    S12fixCalZeroCalibrateForTest(s, kMaxTurns, &unlimited, true, o, sig);
    CHECK(o[4] == 0);
    CHECK(o[5] == 0);
    CHECK(o[2] > 0);    // the leafless half counted leaves
    CHECK(o[1] > 0);    // and the rollout half ran

    TurnSolver::ClearPerGameCaches();
    SearchBudget roomy(1000000);
    S12fixCalZeroCalibrateForTest(s, kMaxTurns, &roomy, true, o, sig);
    CHECK(o[4] == 0);
    CHECK(o[5] == 0);
    CHECK(o[1] > 0);
}

// Merfolk ships the FIT play shape (value_play ladder "single"): its forecast games calibrate R lazily at their first FIT decision.
TEST_CASE("s12fix-calzero: a Merfolk forecast game is the flag-off game unless a calibration deferred, and is deterministic")
{
    const std::string prof_path = ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.profile.json");
    const Decklist mf = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod"));
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    int played = 0, deferred_games = 0;
    for (const int gi : { 7020, 7021, 7022, 7023 })
    {
        CAPTURE(gi);
        duel::SideConfig y;
        y.name = "A";
        y.deck = &mf;
        {
            auto prof = std::make_shared<MulliganProfile>(LoadDeckProfile(prof_path));
            AttachValueSidecar(*prof, prof_path);
            y.profile = prof;
        }
        y.depth = 3;
        y.budget_ms = 20;
        y.seed = 9530000 + static_cast<std::uint64_t>(gi);
        y.game_index = gi;
        y.nc = true;
        y.nc_known = true;
        y.develop = false;
        y.race = true;
        REQUIRE(y.profile->value_play.ladder == "single");
        AIEngine ai(*y.profile, y.depth, y.budget_ms);
        GameState st = GoldFishRunner::SetupGame(mf, y.seed, gi);
        GoldFishRunner::PopulateOpponentSpawns(st, gi);
        {
            GameEngine eng(ai);
            eng.BeginDuelGame(st, 15);
        }
        duel::PrepareDuelState(st);
        st.players[1].life = 20;
        const std::uint64_t fseed = 6200 + static_cast<std::uint64_t>(gi);

        duel::FcFitR r_off, r_on, r_on2;
        std::string fp_off, fp_on, fp_on2;
        long long u_off = 0, u_on = 0, u_on2 = 0;
        TurnSolver::SetFitCalZeroForTest(0);
        const long long c0 = TurnSolver::FitCalibrationCountForTest();
        duel::DuelPlayForecastFitRForTest(y, ai, st, 3, fseed, gi, nullptr, 1, r_off, fp_off, u_off);
        if (TurnSolver::FitCalibrationCountForTest() == c0) { continue; }   // this deal never reached a FIT decision
        ++played;

        TurnSolver::SetFitCalZeroForTest(1);
        const long long d0 = TurnSolver::FitCalZeroDeferredForTest();
        duel::DuelPlayForecastFitRForTest(y, ai, st, 3, fseed, gi, nullptr, 1, r_on, fp_on, u_on);
        const long long dn = TurnSolver::FitCalZeroDeferredForTest() - d0;
        duel::DuelPlayForecastFitRForTest(y, ai, st, 3, fseed, gi, nullptr, 1, r_on2, fp_on2, u_on2);
        TurnSolver::SetFitCalZeroForTest(-1);
        MESSAGE("gi=", gi, " deferred ", dn, " units off ", u_off, " on ", u_on);
        CHECK(fp_on2 == fp_on);   // deterministic
        CHECK(u_on2 == u_on);
        if (dn == 0)
        {
            CHECK(fp_on == fp_off);   // nothing deferred: byte-identical to the flag-off game
            CHECK(u_on == u_off);
            CHECK(r_on.R == r_off.R);
        }
        else
        {
            ++deferred_games;
        }
    }
    TurnSolver::SetFitCalZeroForTest(-1);
    MESSAGE("Merfolk forecast games with a FIT decision: ", played, ", with a deferred calibration: ", deferred_games);
    CHECK_MESSAGE(played > 0, "no Merfolk forecast deal reached a FIT decision");
}
