// s12fix-budget (logs/duel/s12fix-budget.md): the forecast decisions' budget overrun (set 11 FIX-QUEUE #27) and the
// forecast resume's output change (#28).
//   1. MTG_DUEL_FC_CARRY_LEARNED (DEFAULT ON, live only under MTG_DUEL_CTR_RESUME): the per-turn cache scope keeps the
//      hybrid's learned cost model (the FIT pass's R) across a forecast's turns and each turn snapshot carries it, so a FIT
//      deck's forecast no longer recalibrates R at every turn.
//   2. MTG_FIT_CAL_REUSE (DEFAULT OFF until its verify count and A/B): a FIT pass at depth 1 right after the decision's R
//      calibration takes the calibration's d1 rollout line instead of searching it again.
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
#include <string>
#include <vector>

namespace duel
{
bool DuelAddResumeCheckForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                               int gi, const Permanent& a, const Permanent& b, std::string fp[2][2],
                               long long units[2][2]);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& BgDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
// A vanilla projection of the forecast subject's opponent (player 1 of the forecast state), as the s12fix-cf test builds one.
Permanent BgProjection(const std::string& name, int owner_number)
{
    Permanent p;
    p.card = BgDef(name).card;
    p.card.m_number = duel::kProjBase + owner_number;
    p.controller_index = 1;
    p.owner_index = 1;
    p.def_absent = true;
    return p;
}
bool SameLearned(const TurnSolver::HybridLearnedState& a, const TurnSolver::HybridLearnedState& b)
{
    if (a.esc_R != b.esc_R || a.emul_R != b.emul_R || a.emul_deck_R != b.emul_deck_R || a.single_R != b.single_R) { return false; }
    if (a.single_R_n != b.single_R_n || a.emul_key != b.emul_key || a.single_R_key != b.single_R_key) { return false; }
    for (int i = 0; i < 16; ++i)
    {
        if (a.emul_Rd[i] != b.emul_Rd[i] || a.emul_G[i] != b.emul_G[i] || a.emul_Rn[i] != b.emul_Rn[i] || a.emul_Gn[i] != b.emul_Gn[i])
        { return false; }
    }
    return true;
}
}  // namespace

TEST_CASE("s12fix-budget: flag defaults")
{
    if (std::getenv("MTG_DUEL_FC_CARRY_LEARNED") == nullptr) { CHECK(duel::FcCarryLearnedOn()); }   // sound fold: DEFAULT ON
    if (std::getenv("MTG_FIT_CAL_REUSE") == nullptr) { CHECK_FALSE(TurnSolver::FitCalReuseOnForTest()); }   // play change: OFF
}

// The value the per-turn scope carries: everything ClearPerGameCaches' HybridLearnedStateClear forgets, and it restores exactly.
TEST_CASE("s12fix-budget: the hybrid's learned cost model saves, is forgotten by the per-game clear, and restores")
{
    TurnSolver::HybridLearnedState v;
    v.esc_R = 11.5; v.emul_R = 7.25; v.emul_deck_R = 3.0; v.single_R = 212.75; v.single_R_n = 2;
    for (int i = 0; i < 16; ++i) { v.emul_Rd[i] = 1.0 + i; v.emul_G[i] = 2.0 + i; v.emul_Rn[i] = i; v.emul_Gn[i] = 16 - i; }
    v.emul_key = "decks/Merfolk/Merfolk.profile.json||10510021";
    v.single_R_key = "decks/Merfolk/Merfolk.profile.json||10510021";
    const TurnSolver::HybridLearnedState before = TurnSolver::SaveHybridLearnedState();
    TurnSolver::RestoreHybridLearnedState(v);
    CHECK(SameLearned(TurnSolver::SaveHybridLearnedState(), v));
    TurnSolver::ClearPerGameCaches();
    const TurnSolver::HybridLearnedState cleared = TurnSolver::SaveHybridLearnedState();
    CHECK(cleared.single_R_key.empty());   // the game key is gone: the next FIT decision would recalibrate R
    CHECK(cleared.emul_key.empty());
    CHECK(cleared.esc_R == 0.0);
    TurnSolver::RestoreHybridLearnedState(v);   // what the per-turn scope does right after its clear
    CHECK(SameLearned(TurnSolver::SaveHybridLearnedState(), v));
    TurnSolver::RestoreHybridLearnedState(before);
}

// The carry keeps the resume an identity for a FIT deck: Merfolk (value_play ladder "single", leaf "none") calibrates R at
// its first FIT decision; under the per-turn cache scope the learned R is carried into turns 2 and 3 and recorded in each
// turn snapshot, so the game resumed at turn 3 equals the game from the start (turns and units). Before the carry the scope
// recalibrated at every turn; a snapshot without R would recalibrate at the resumed turn only and its units would differ.
TEST_CASE("s12fix-budget: a FIT deck's forecast resumed from its turn snapshot equals the game from the start")
{
    const std::string prof_path = ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.profile.json");
    const Decklist mf = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod"));
    const Permanent a = BgProjection("Sterling Grove", 901);
    const Permanent b = BgProjection("Parallax Wave", 902);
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
        REQUIRE(y.profile->value_play.ladder == "single");   // the FIT shape this test is about
        AIEngine ai(*y.profile, y.depth, y.budget_ms);
        GameState st = GoldFishRunner::SetupGame(mf, y.seed, gi);
        GoldFishRunner::PopulateOpponentSpawns(st, gi);
        {
            GameEngine eng(ai);
            eng.BeginDuelGame(st, 15);
        }
        duel::PrepareDuelState(st);
        st.players[1].life = 20;
        std::string fp[2][2];
        long long units[2][2] = { { 0, 0 }, { 0, 0 } };
        const long long cal0 = TurnSolver::FitCalibrationCountForTest();
        if (!duel::DuelAddResumeCheckForTest(y, ai, st, 3, 6200 + static_cast<std::uint64_t>(gi), gi, a, b, fp, units))
        { continue; }
        const long long cals = TurnSolver::FitCalibrationCountForTest() - cal0;
        any = true;
        MESSAGE("gi=", gi, " FIT calibrations over the six forecast games: ", cals);
        WARN_MESSAGE(cals > 0, "no FIT decision ran: the carry is not exercised by this deal");
        for (int c = 0; c < 2; ++c)
        {
            CAPTURE(c);
            MESSAGE("gi=", gi, " case ", c, " units from start ", units[c][0], " resumed ", units[c][1]);
            CHECK(!fp[c][0].empty());
            CHECK(fp[c][1] == fp[c][0]);          // the resumed game is the game from the start
            CHECK(units[c][1] == units[c][0]);    // ...unit for unit (a resumed game without R would recalibrate)
        }
        break;
    }
    CHECK_MESSAGE(any, "no Merfolk forecast lasted three rounds: nothing to resume");
}
