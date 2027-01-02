// s12fix-fitr (logs/duel/s12fix-fitr.md; set 11 FIX-QUEUE #29): THE FIT R CARRY (MTG_DUEL_FC_R_CARRY, DEFAULT ON since int13k-h; verify arm
// MTG_DUEL_FC_R_CARRY_VERIFY). A development forecast game of a FIT deck starts with the R its forecaster carried from the
// previous half-turn's world-0 main forecast game instead of recalibrating it (DuelRunner.cpp "THE FIT R CARRY").
//   1. flag defaults;
//   2. the TurnSolver seam: FitRSeed (apply / verify shadow), FitRGet, FitRPut, and ClearPerGameCaches forgetting a seed;
//   3. the harvest rule (FcFitRHarvest): world 0's R when its game was played and learned one, else the previous carry;
//   4. a Merfolk (FIT shape) forecast game: seeded with its own cold game's R it skips the calibration and is deterministic;
//      in verify mode it plays exactly the cold game (turns and units).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/MulliganProfileIO.h"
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
#include <optional>
#include <string>
#include <vector>

namespace duel
{
void DuelPlayForecastFitRForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                                 int gi, const FcFitR* seed_r, int mode, FcFitR& out_r, std::string& fp,
                                 long long& units);   // DuelRunner.cpp
}

TEST_CASE("s12fix-fitr: flag defaults")
{
    // int13k-h: ON (measured identical decisions at less cpu, int13k-e r3-C; USER 2027-01-02 "same decisions with less time").
    if (std::getenv("MTG_DUEL_FC_R_CARRY") == nullptr) { CHECK(duel::FcRCarryOn()); }
    if (std::getenv("MTG_DUEL_FC_R_CARRY_VERIFY") == nullptr) { CHECK_FALSE(duel::FcRCarryVerifyOn()); }
}

TEST_CASE("s12fix-fitr: the FIT R seam seeds, shadows, puts back, and is forgotten by the per-game clear")
{
    const TurnSolver::HybridLearnedState before = TurnSolver::SaveHybridLearnedState();
    const std::string key = "decks/Merfolk/Merfolk.profile.json||10510021";
    std::string k;
    double R = 0.0;
    int n = 0;

    TurnSolver::ClearPerGameCaches();
    TurnSolver::FitRGet(k, R, n);
    CHECK(k.empty());   // a cleared game has no key: its first FIT decision would calibrate

    // verify shadow: nothing the search reads changes
    TurnSolver::FitRSeed(key, 812.5, 3, /*apply=*/false);
    TurnSolver::FitRGet(k, R, n);
    CHECK(k.empty());

    // apply: the game holds the carried key, R and count, as if it had calibrated them
    TurnSolver::FitRSeed(key, 812.5, 3, /*apply=*/true);
    TurnSolver::FitRGet(k, R, n);
    CHECK(k == key);
    CHECK(R == 812.5);
    CHECK(n == 3);

    // the next game start forgets it
    TurnSolver::ClearPerGameCaches();
    TurnSolver::FitRGet(k, R, n);
    CHECK(k.empty());

    // an invalid seed is ignored (no key, no samples, no R)
    TurnSolver::FitRSeed("", 812.5, 3, true);
    TurnSolver::FitRSeed(key, 812.5, 0, true);
    TurnSolver::FitRSeed(key, 0.0, 3, true);
    TurnSolver::FitRGet(k, R, n);
    CHECK(k.empty());

    // FitRPut: the same values across an internal clear (the end-step window), no seed counted
    TurnSolver::FitRPut(key, 640.0, 5);
    TurnSolver::FitRGet(k, R, n);
    CHECK(k == key);
    CHECK(R == 640.0);
    CHECK(n == 5);

    TurnSolver::RestoreHybridLearnedState(before);
    TurnSolver::ClearPerGameCaches();
}

TEST_CASE("s12fix-fitr: the harvest keeps world 0's learned R, else the previous carry")
{
    duel::FcFitR prev;
    prev.key = "k-prev";
    prev.R = 100.0;
    prev.n = 1;

    std::optional<duel::Forecast> none;
    CHECK(duel::FcFitRHarvest(none, prev).key == "k-prev");   // no forecast this half-turn

    std::optional<duel::Forecast> fc;
    fc.emplace();   // a hand-built forecast: no lazy state, so Played() and Content() is itself
    CHECK(duel::FcFitRHarvest(fc, prev).key == "k-prev");   // its game learned no R (n = 0)

    fc->fit_r.key = "k-new";
    fc->fit_r.R = 950.0;
    fc->fit_r.n = 4;
    const duel::FcFitR h = duel::FcFitRHarvest(fc, prev);
    CHECK(h.key == "k-new");
    CHECK(h.R == 950.0);
    CHECK(h.n == 4);

    // a deferred forecast nobody read: nothing was played, so nothing is learned from it
    std::optional<duel::Forecast> lazy;
    lazy.emplace();
    lazy->lazy = std::make_shared<duel::ForecastLazy>();
    lazy->lazy->deferred = true;
    lazy->lazy->body.fit_r = fc->fit_r;   // even a body holding a value is not read before the game was played
    CHECK_FALSE(lazy->Played());
    CHECK(duel::FcFitRHarvest(lazy, prev).key == "k-prev");
    lazy->lazy->done.store(true);
    CHECK(duel::FcFitRHarvest(lazy, prev).key == "k-new");
}

// Merfolk ships the FIT play shape (value_play ladder "single"): its forecast game calibrates R at its first FIT decision.
TEST_CASE("s12fix-fitr: a FIT deck's forecast game seeded with a carried R skips the calibration; verify plays the cold game")
{
    const std::string prof_path = ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.profile.json");
    const Decklist mf = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod"));
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    bool any = false;
    for (const int gi : { 7020, 7021, 7022, 7023 })
    {
        CAPTURE(gi);
        duel::SideConfig y;
        y.name = "A";
        y.deck = &mf;
        {
            // As BatchRunner loads a job's profile: the base profile, then its value sidecar (the FIT play shape).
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

        // cold: no carry (today's forecast game)
        duel::FcFitR cold_r;
        std::string cold_fp;
        long long cold_units = 0;
        const long long c0 = TurnSolver::FitCalibrationCountForTest();
        duel::DuelPlayForecastFitRForTest(y, ai, st, 3, fseed, gi, nullptr, 1, cold_r, cold_fp, cold_units);
        const long long cold_cals = TurnSolver::FitCalibrationCountForTest() - c0;
        MESSAGE("gi=", gi, " cold: calibrations ", cold_cals, " R ", cold_r.R, " n ", cold_r.n, " units ", cold_units);
        if (cold_cals == 0 || !cold_r.Valid()) { continue; }   // this deal never reached a FIT decision
        any = true;

        // verify: the carry is only remembered; the game is the cold game, calibration included
        duel::FcFitR v_r;
        std::string v_fp;
        long long v_units = 0;
        const long long c1 = TurnSolver::FitCalibrationCountForTest();
        duel::DuelPlayForecastFitRForTest(y, ai, st, 3, fseed, gi, &cold_r, 2, v_r, v_fp, v_units);
        CHECK(TurnSolver::FitCalibrationCountForTest() - c1 == cold_cals);
        CHECK(v_fp == cold_fp);
        CHECK(v_units == cold_units);

        // apply: the first FIT decision finds R learned and skips the calibration
        duel::FcFitR a_r;
        std::string a_fp;
        long long a_units = 0;
        const long long c2 = TurnSolver::FitCalibrationCountForTest();
        const long long s2 = TurnSolver::FitRCarrySkipsForTest();
        duel::DuelPlayForecastFitRForTest(y, ai, st, 3, fseed, gi, &cold_r, 1, a_r, a_fp, a_units);
        CHECK(TurnSolver::FitCalibrationCountForTest() - c2 == 0);
        CHECK(TurnSolver::FitRCarrySkipsForTest() - s2 == 1);
        CHECK(a_r.key == cold_r.key);   // the seed reached the model it was learned by
        CHECK(a_r.n >= cold_r.n);       // and counted on from there by the game's own FIT passes
        MESSAGE("gi=", gi, " seeded: R ", a_r.R, " n ", a_r.n, " units ", a_units, " (cold ", cold_units, ")");

        // deterministic: the same seed gives the same game
        duel::FcFitR b_r;
        std::string b_fp;
        long long b_units = 0;
        duel::DuelPlayForecastFitRForTest(y, ai, st, 3, fseed, gi, &cold_r, 1, b_r, b_fp, b_units);
        CHECK(b_fp == a_fp);
        CHECK(b_units == a_units);
        CHECK(b_r.R == a_r.R);

        // a seed under another key is reset by the game's own key check: the game calibrates as the cold one
        duel::FcFitR foreign = cold_r;
        foreign.key += "|other";
        duel::FcFitR f_r;
        std::string f_fp;
        long long f_units = 0;
        const long long c3 = TurnSolver::FitCalibrationCountForTest();
        duel::DuelPlayForecastFitRForTest(y, ai, st, 3, fseed, gi, &foreign, 1, f_r, f_fp, f_units);
        CHECK(TurnSolver::FitCalibrationCountForTest() - c3 == cold_cals);
        CHECK(f_fp == cold_fp);
        CHECK(f_units == cold_units);
        break;
    }
    CHECK_MESSAGE(any, "no Merfolk forecast deal reached a FIT decision: the carry is not exercised");
}
