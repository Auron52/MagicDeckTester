// s12fix-cf (logs/duel/s12fix-cf.md): the addition-counterfactual cost on Enchanted Evening's turns against Unpredictable
// Cyclone (set 11 FIX-QUEUE #26).
//   1. MTG_DUEL_FC_ADD_RESUME (DEFAULT ON, a sound identity under MTG_DUEL_CTR_RESUME's per-turn cache scope): an addition
//      set whose latest additions enter at round a >= 2 resumes from its parent's snapshot at the start of round a
//      (the parent = the set without those additions; the main game when empty) instead of replaying rounds 1 .. a - 1.
//   2. MTG_DUEL_CF_ALLOW (DEFAULT OFF, a lossy re-price inert at an unlimited budget): a search reads addition-set games
//      worth at most MTG_DUEL_CF_ALLOW_MULT x its decision budget; later new sets are read without their additions and
//      flagged ([cf-allow]).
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
const CardDefinition& CfDef(const std::string& name)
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
duel::ForecastRemoval CfEntry(int num, int dest, int pos, int at = 0)
{
    duel::ForecastRemoval r;
    r.num = num;
    r.dest = static_cast<std::uint8_t>(dest);
    r.pos = pos;
    r.at = at;
    return r;
}
// A projection of ours (the other side's, player 1 of the forecast state) as Snapshot sends a non-cross-side card: vanilla.
Permanent CfProjection(const std::string& name, int owner_number)
{
    Permanent p;
    p.card = CfDef(name).card;
    p.card.m_number = duel::kProjBase + owner_number;
    p.controller_index = 1;
    p.owner_index = 1;
    p.def_absent = true;
    return p;
}
}  // namespace

TEST_CASE("s12fix-cf: flag defaults")
{
    if (std::getenv("MTG_DUEL_FC_ADD_RESUME") == nullptr) { CHECK(duel::FcAddResumeOn()); }   // sound: DEFAULT ON
    if (std::getenv("MTG_DUEL_CF_ALLOW") == nullptr) { CHECK_FALSE(duel::CfAllowOn()); }       // lossy: DEFAULT OFF
}

TEST_CASE("s12fix-cf: a set's key, its latest entry round and its parent's key")
{
    const int P = duel::kProjBase;
    // A removed land (graveyard), a hand entry, an addition at round 1 and two at round 3, in the set's (sorted) order.
    const std::vector<duel::ForecastRemoval> set = {
        CfEntry(P + 5, 0, 0), CfEntry(P + 9, 4, 0), CfEntry(P + 30, 8, (1 << 24) | 77, 1),
        CfEntry(P + 36, 8, (3 << 24) | 88, 3), CfEntry(P + 40, 8, (3 << 24) | 99, 3) };
    const std::vector<std::array<int, 3>> key = duel::FcSetKey(set);
    REQUIRE(key.size() == 5);
    CHECK(key[2] == std::array<int, 3>{ P + 30, 8, (1 << 24) | 77 });
    CHECK(duel::FcAddMaxAt(set) == 3);
    // The parent drops exactly the round-3 additions; the removal, the hand entry and the round-1 addition stay.
    const std::vector<std::array<int, 3>> parent = duel::FcAddParentKey(set, 3);
    REQUIRE(parent.size() == 3);
    CHECK(parent[0] == key[0]);
    CHECK(parent[1] == key[1]);
    CHECK(parent[2] == key[2]);
    // No addition: latest round 0, and the parent of round-3 additions of a set with only round-3 additions is the empty key
    // (the main game's store).
    CHECK(duel::FcAddMaxAt({ CfEntry(P + 5, 0, 0) }) == 0);
    CHECK(duel::FcAddParentKey({ CfEntry(P + 36, 8, (3 << 24) | 88, 3) }, 3).empty());
}

TEST_CASE("s12fix-cf: a parent must equal the child without its latest additions, projections included")
{
    const int P = duel::kProjBase;
    auto with = [](duel::ForecastRemoval r, const Permanent& p) { r.add = std::make_shared<const Permanent>(p); return r; };
    const Permanent grove = CfProjection("Sterling Grove", 30);
    Permanent grove_tapped = grove;
    grove_tapped.tapped = true;
    const Permanent cyc = CfProjection("Unpredictable Cyclone", 36);
    const duel::ForecastRemoval g1 = with(CfEntry(P + 30, 8, (1 << 24) | 77, 1), grove);
    const duel::ForecastRemoval c3 = with(CfEntry(P + 36, 8, (3 << 24) | 88, 3), cyc);
    const std::vector<duel::ForecastRemoval> child = { CfEntry(P + 5, 0, 0), g1, c3 };
    CHECK(duel::FcAddIsParent(child, { CfEntry(P + 5, 0, 0), g1 }, 3));
    CHECK_FALSE(duel::FcAddIsParent(child, { g1 }, 3));                                  // the removal is missing
    CHECK_FALSE(duel::FcAddIsParent(child, { CfEntry(P + 5, 0, 0), g1, c3 }, 3));        // the child itself
    // Same key entry (num, dest, pos, at) but a different projection (a hash collision): not the parent.
    CHECK_FALSE(duel::FcAddIsParent(child, { CfEntry(P + 5, 0, 0), with(CfEntry(P + 30, 8, (1 << 24) | 77, 1), grove_tapped) }, 3));
    // Only round-3 additions: the parent is the main game (the empty set).
    CHECK(duel::FcAddIsParent({ c3 }, {}, 3));
}

TEST_CASE("s12fix-cf: the permissive allowance admits while the search's units are under it, and always when unlimited")
{
    CHECK(duel::CfAllowAdmits(nullptr, 1000000000LL, 64));   // no decision frame: inert
    SearchBudget unlimited = SearchBudget::FromVirtualMs(0);
    CHECK(duel::CfAllowAdmits(&unlimited, 1000000000LL, 64));   // unlimited: inert (nothing unfindable at a large budget)
    SearchBudget b(90000);   // Enchanted Evening's 100 ms turn budget in units
    CHECK(duel::CfAllowAdmits(&b, 0, 64));
    CHECK(duel::CfAllowAdmits(&b, 64LL * 90000 - 1, 64));
    CHECK_FALSE(duel::CfAllowAdmits(&b, 64LL * 90000, 64));
    // Proportional to the budget: doubling it admits twice the units.
    SearchBudget b2(180000);
    CHECK(duel::CfAllowAdmits(&b2, 64LL * 90000, 64));
    CHECK_FALSE(duel::CfAllowAdmits(&b2, 128LL * 90000, 64));
}

// The identity the lever rests on: under the per-turn cache scope, the addition set game resumed from its parent's snapshot
// is the game played from the start, byte for byte (its turns' fingerprint) and unit for unit. Enchanted Evening's forecast
// from its kept hand, with vanilla projections of ours entering at rounds 2 and 3 (case 0: parent = no addition, resume at
// the start of round 3; case 1: a truncated parent {A@2} recorded with the state after its last round, child {A@2, B@3}).
TEST_CASE("s12fix-cf: an addition set resumed from its parent's snapshot equals the game from the start")
{
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Permanent a = CfProjection("Unpredictable Cyclone", 901);
    const Permanent b = CfProjection("Sterling Grove", 902);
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
        std::string fp[2][2];
        long long units[2][2] = { { 0, 0 }, { 0, 0 } };
        if (!duel::DuelAddResumeCheckForTest(y, ai, st, 3, 6100 + static_cast<std::uint64_t>(gi), gi, a, b, fp, units))
        { continue; }
        any = true;
        for (int c = 0; c < 2; ++c)
        {
            CAPTURE(c);
            MESSAGE("gi=", gi, " case ", c, " units from start ", units[c][0], " resumed ", units[c][1]);
            CHECK(!fp[c][0].empty());
            CHECK(fp[c][1] == fp[c][0]);          // the resumed child is the child from the start
            CHECK(units[c][1] == units[c][0]);    // ...and its meter resumed where the parent's stood
        }
        break;
    }
    CHECK_MESSAGE(any, "no Enchanted Evening forecast lasted three rounds: nothing to resume");
}
