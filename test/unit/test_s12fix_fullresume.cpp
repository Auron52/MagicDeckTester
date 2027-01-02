// s12fix-fullresume (logs/duel/s12fix-fullresume.md): FULL RESUME IDENTITY for the development forecast's resumed games.
// MTG_DUEL_FC_FULL_RESUME (DEFAULT ON): a forecast game's turn snapshot also carries the scratch thread's whole per-game state
// (TurnSolver::SavePerGameState), a resumed game restores it, and MTG_DUEL_CTR_RESUME's per-turn cache clear is dropped. So a
// game resumed from a snapshot must be, byte for byte, the DEFAULT forecast game (MTG_DUEL_CTR_RESUME off: warm caches across
// rounds, no snapshot) -- turns fingerprint, units and play digest.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/MulliganProfileIO.h"
#include "ai/SearchBudget.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace duel
{
bool DuelFullResumeCheckForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                                int gi, const Permanent& a, std::string fp[2][2], long long units[2][2],
                                std::uint64_t digest[2][2], std::string parent_fp[2], long long parent_units[2],
                                std::uint64_t parent_digest[2]);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& FrDef(const std::string& name)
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
// A projection of ours (player 1 of the forecast state) as Snapshot sends a non-cross-side card: vanilla (s12fix-cf's fixture).
Permanent FrProjection(const std::string& name, int owner_number)
{
    Permanent p;
    p.card = FrDef(name).card;
    p.card.m_number = duel::kProjBase + owner_number;
    p.controller_index = 1;
    p.owner_index = 1;
    p.def_absent = true;
    return p;
}
}  // namespace

TEST_CASE("s12fix-fullresume: flag default")
{
    if (std::getenv("MTG_DUEL_FC_FULL_RESUME") == nullptr) { CHECK(duel::FcFullResumeOn()); }   // lossless reuse: DEFAULT ON
}

// Enchanted Evening's forecast from its kept hand (s12fix-cf's fixture), a vanilla projection of ours entering at round 2
// (case 0, resumed at the start of round 2 on the recording thread: the decision-epoch rebase) and at round 3 (case 1,
// resumed at the start of round 3 on a fresh thread). The resumed child must equal the DEFAULT forecast's child game, and
// the parent recorded under full resume must equal the parent played as the default forecast.
TEST_CASE("s12fix-fullresume: an addition game resumed from its parent's snapshot equals the DEFAULT forecast game")
{
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Permanent a = FrProjection("Unpredictable Cyclone", 901);
    bool any = false;
    for (const int gi : { 7020, 7021, 7022, 7023 })
    {
        CAPTURE(gi);
        duel::SideConfig y;
        y.name = "B";
        y.deck = &ee;
        y.profile = std::make_shared<MulliganProfile>(MulliganProfile::DefaultProfile());
        y.depth = 2;
        y.budget_ms = 20;
        y.seed = 9520000 + static_cast<std::uint64_t>(gi);
        y.game_index = gi;
        y.nc = true;
        y.nc_known = true;
        y.develop = false;
        y.race = true;
        AIEngine ai(*y.profile, y.depth, y.budget_ms);
        GameState st = GoldFishRunner::SetupGame(ee, y.seed, gi);
        GoldFishRunner::PopulateOpponentSpawns(st, gi);
        {
            GameEngine eng(ai);
            eng.BeginDuelGame(st, 15);
        }
        duel::PrepareDuelState(st);
        st.players[1].life = 20;
        std::string fp[2][2], pfp[2];
        long long units[2][2] = { { 0, 0 }, { 0, 0 } }, punits[2] = { 0, 0 };
        std::uint64_t dg[2][2] = { { 0, 0 }, { 0, 0 } }, pdg[2] = { 0, 0 };
        if (!duel::DuelFullResumeCheckForTest(y, ai, st, 3, 6300 + static_cast<std::uint64_t>(gi), gi, a, fp, units, dg, pfp,
                                              punits, pdg))
        { continue; }
        any = true;
        MESSAGE("gi=", gi, " parent units default ", punits[0], " recorded ", punits[1]);
        CHECK(!pfp[0].empty());
        CHECK(pfp[1] == pfp[0]);          // recording the snapshots does not move the game
        CHECK(punits[1] == punits[0]);
        CHECK(pdg[1] == pdg[0]);
        for (int c = 0; c < 2; ++c)
        {
            CAPTURE(c);
            MESSAGE("gi=", gi, " addition at round ", c + 2, " units default ", units[c][0], " resumed ", units[c][1]);
            CHECK(!fp[c][0].empty());
            CHECK(fp[c][1] == fp[c][0]);          // the resumed child is the default forecast's child game
            CHECK(units[c][1] == units[c][0]);    // ...unit for unit (its meter resumed where the parent's stood)
            CHECK(dg[c][1] == dg[c][0]);          // ...and digest for digest
        }
        break;
    }
    CHECK_MESSAGE(any, "no Enchanted Evening forecast lasted three rounds (or a snapshot could not be held): nothing to resume");
}
