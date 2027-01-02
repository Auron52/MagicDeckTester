// idea-reuse (docs/design/duel-idea-reuse.md): lossless / symmetry reuse across the duel's forecast games.
//   R1. THE COPY FOLD (MTG_DUEL_CF_COPY_FOLD, DEFAULT OFF; _VERIFY): addition counterfactual sets equal up to a renaming of
//       interchangeable copies of our added cards share one key and one game; the reader gets the game's output renamed
//       back (DuelChannel.h CfCopyCanonicalize / CfRemapTurns).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/MulliganProfileIO.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace duel
{
void DuelCopyFoldCheckForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns, std::uint64_t seed,
                              int gi, const Permanent& a, const Permanent& b, int at, std::uint64_t sig[2],
                              long long units[2]);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& IrDef(const std::string& name)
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
// A projection of our card `raw` (what SnapshotPerm sends: projection number, controller / owner 1 there).
Permanent IrProjection(const std::string& name, int raw)
{
    Permanent p;
    p.card = IrDef(name).card;
    p.card.m_number = duel::kProjBase + raw;
    p.controller_index = 1;
    p.owner_index = 1;
    p.def_absent = true;
    return p;
}
// An addition entry + its projection, as RemovalCounterfactual builds them.
void IrAdd(std::vector<duel::ForecastRemoval>& added, std::vector<duel::PubPerm>& proj, const std::string& name, int raw,
           int at)
{
    duel::PubPerm pp;
    pp.perm = IrProjection(name, raw);
    duel::ForecastRemoval r;
    r.num = duel::kProjBase + raw;
    r.dest = 8;
    r.at = at;
    r.pos = (at << 24) | duel::FcAddKey(pp.perm);
    added.push_back(r);
    proj.push_back(pp);
}
std::vector<std::array<int, 3>> IrKey(std::vector<duel::ForecastRemoval> v)
{
    std::sort(v.begin(), v.end(), [](const duel::ForecastRemoval& a, const duel::ForecastRemoval& b)
              { return a.num != b.num ? a.num < b.num : a.dest < b.dest; });
    return duel::FcSetKey(v);
}
}  // namespace

TEST_CASE("idea-reuse R1: the copy fold is DEFAULT OFF (its verify mode decides)")
{
    if (std::getenv("MTG_DUEL_CF_COPY_FOLD") == nullptr && std::getenv("MTG_DUEL_CF_COPY_FOLD_VERIFY") == nullptr)
    {
        CHECK_FALSE(duel::CfCopyFoldOn());
        CHECK_FALSE(duel::CfCopyFoldVerifyOn());
    }
}

TEST_CASE("idea-reuse R1: sets equal up to renamed copies get one canonical key, collision-free")
{
    // Our four Enchantress's Presence are 8, 9, 10, 11; 9 is on the forecast board (ours_present); Sterling Grove 36, 37.
    const std::vector<int> presence = { 8, 9, 10, 11 }, grove = { 36, 37 };
    const std::vector<int> present = { 9, 50 };
    auto canon = [&](std::vector<std::pair<std::string, std::pair<int, int>>> in, duel::CfRename* ren_out = nullptr)
    {
        std::vector<duel::ForecastRemoval> added;
        std::vector<duel::PubPerm> proj;
        std::vector<std::vector<int>> pools;
        for (const auto& [name, ra] : in)
        {
            IrAdd(added, proj, name, ra.first, ra.second);
            pools.push_back(name == "Sterling Grove" ? grove : presence);
        }
        const duel::CfRename ren = duel::CfCopyCanonicalize(added, proj, pools, present);
        for (std::size_t i = 0; i < added.size(); ++i) { CHECK(proj[i].perm.card.m_number == added[i].num); }
        if (ren_out != nullptr) { *ren_out = ren; }
        return IrKey(added);
    };
    // Presence #11 at round 3 and Presence #10 at round 3: both become #8 (the lowest copy the forecast does not hold).
    duel::CfRename r11, r8;
    const auto k11 = canon({ { "Enchantress's Presence", { 11, 3 } } }, &r11);
    const auto k10 = canon({ { "Enchantress's Presence", { 10, 3 } } });
    const auto k8 = canon({ { "Enchantress's Presence", { 8, 3 } } }, &r8);
    CHECK(k11 == k10);
    CHECK(k11 == k8);
    REQUIRE(k11.size() == 1);
    CHECK(k11[0][0] == duel::kProjBase + 8);
    REQUIRE(r11.size() == 1);
    CHECK(r11[0] == std::pair<int, int>{ 8, 11 });
    CHECK(r8.empty());   // already canonical: the game is the line's own
    // Two copies: the earlier round takes the lower copy; 9 (held by the forecast state) is skipped.
    const auto ka = canon({ { "Enchantress's Presence", { 11, 1 } }, { "Enchantress's Presence", { 8, 3 } } });
    const auto kb = canon({ { "Enchantress's Presence", { 10, 1 } }, { "Enchantress's Presence", { 11, 3 } } });
    CHECK(ka == kb);
    REQUIRE(ka.size() == 2);
    CHECK(ka[0][0] == duel::kProjBase + 8);    // the round-1 copy
    CHECK((ka[0][2] >> 24) == 1);
    CHECK(ka[1][0] == duel::kProjBase + 10);   // the round-3 copy (9 skipped)
    CHECK((ka[1][2] >> 24) == 3);
    // Different names never share numbers; a different round is a different set.
    const auto kc = canon({ { "Sterling Grove", { 37, 2 } }, { "Enchantress's Presence", { 11, 2 } } });
    REQUIRE(kc.size() == 2);
    CHECK(kc[0][0] == duel::kProjBase + 8);
    CHECK(kc[1][0] == duel::kProjBase + 36);
    CHECK(canon({ { "Enchantress's Presence", { 11, 2 } } }) != k11);
    // THE PARENT STAYS CANONICAL: dropping the latest round's additions leaves the parent set's own canonical key, so the
    // resume registry (FcAddParentKey) finds the parent a line actually read.
    {
        std::vector<duel::ForecastRemoval> added;
        std::vector<duel::PubPerm> proj;
        IrAdd(added, proj, "Enchantress's Presence", 11, 1);
        IrAdd(added, proj, "Enchantress's Presence", 10, 3);
        (void)duel::CfCopyCanonicalize(added, proj, { presence, presence }, present);
        const auto parent_of_child = duel::FcAddParentKey(added, 3);
        CHECK(parent_of_child == canon({ { "Enchantress's Presence", { 11, 1 } } }));
    }
}

TEST_CASE("idea-reuse R1: a group the fold cannot pool is left as it is")
{
    const std::vector<int> presence = { 8, 9, 10, 11 };
    std::vector<duel::ForecastRemoval> added;
    std::vector<duel::PubPerm> proj;
    // A copy the forecast state already holds (ours_present) is never renamed, nor is the rest of its group.
    IrAdd(added, proj, "Enchantress's Presence", 11, 3);
    IrAdd(added, proj, "Enchantress's Presence", 10, 3);
    CHECK(duel::CfCopyCanonicalize(added, proj, { presence, presence }, { 10 }).empty());
    CHECK(added[0].num == duel::kProjBase + 11);
    CHECK(added[1].num == duel::kProjBase + 10);
    // An empty pool (a copy effect, a token) is left as it is.
    std::vector<duel::ForecastRemoval> a2;
    std::vector<duel::PubPerm> p2;
    IrAdd(a2, p2, "Enchantress's Presence", 11, 3);
    CHECK(duel::CfCopyCanonicalize(a2, p2, { {} }, {}).empty());
    CHECK(a2[0].num == duel::kProjBase + 11);
}

TEST_CASE("idea-reuse R1: the output is renamed back -- hits and links only, nothing else")
{
    std::vector<duel::ForecastTurn> turns(2);
    duel::ForecastEvent ev;
    ev.card.m_number = duel::kProjBase + 8;   // the forecast side's own spell: never renamed
    ev.produced = { duel::kProjBase + 8 };
    duel::ForecastHit h;
    h.number = 8;   // OUR card 8 (the canonical copy): renamed to 11
    h.link = 8;     // the exiler (the forecast side's number space): never renamed
    ev.hits.push_back(h);
    turns[0].events.push_back(ev);
    duel::ForecastHit other;
    other.number = 20;   // not renamed
    turns[1].hits_other.push_back(other);
    duel::PubPerm aura;
    aura.perm.card.m_number = duel::kProjBase + 3;
    aura.perm.aura_attached_to = 8;
    turns[1].end.perms.push_back(aura);
    duel::ForecastTurn extra;
    extra.hits_other.push_back(h);
    turns[1].extra.push_back(extra);
    duel::CfRemapTurns(turns, { { 8, 11 } });
    CHECK(turns[0].events[0].hits[0].number == 11);
    CHECK(turns[0].events[0].hits[0].link == 8);
    CHECK(turns[0].events[0].card.m_number == duel::kProjBase + 8);
    CHECK(turns[0].events[0].produced[0] == duel::kProjBase + 8);
    CHECK(turns[1].hits_other[0].number == 20);
    CHECK(turns[1].end.perms[0].perm.aura_attached_to == 11);
    CHECK(turns[1].extra[0].hits_other[0].number == 11);
}

TEST_CASE("idea-reuse R1: the fold's premise on a fixture -- a renamed copy's game is the canonical game renamed")
{
    // s12fix-cf's Enchanted Evening fixture (the forecast side is Enchanted Evening; our additions are projections). Two
    // copies of one card added at the same round: the game with the canonical copy, renamed, must equal the other copy's
    // own game (output signature and units). Not a proof for every board (DuelChannel.h: the forecast side's TT key folds
    // card numbers on a board with an attachment) -- the verify mode is the run-time check -- but the fixture pins it.
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Permanent a = IrProjection("Sterling Grove", 902);
    const Permanent b = IrProjection("Sterling Grove", 907);
    for (const int gi : { 7020, 7021 })
    {
        for (const int at : { 1, 3 })
        {
            CAPTURE(gi);
            CAPTURE(at);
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
            std::uint64_t sig[2] = { 0, 0 };
            long long units[2] = { 0, 0 };
            duel::DuelCopyFoldCheckForTest(y, ai, st, 3, 6100 + static_cast<std::uint64_t>(gi), gi, a, b, at, sig, units);
            CHECK(sig[0] == sig[1]);
            CHECK(units[0] == units[1]);
            CHECK(units[0] > 0);
        }
    }
}
