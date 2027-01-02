// DUEL FORCED MULLIGAN (manifest duel "a_force_mulligan" / "b_force_mulligan"; duel::SideConfig::fm_count;
// docs/design/duel-idea-winprob.md 6.2). The generator of the learned duel keep model's paired counterfactuals: the same
// deal with one side forced to keep its dealt 7 ("0:"), against the logged game where its policy mulliganed.
//
//   * Unset (-1) is every existing manifest: the key suffix is empty, so shared-mulligan keys are unchanged.
//   * "0:" keeps the dealt 7 on every mulligan route (shared key computed, shared key copied, the side's own thread),
//     and the three routes keep the same hand.
//   * A forced side's shared key differs from the unforced job's, so the two never share a cached mulligan.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
void LoadCardsOnce()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

int CountNumbers(const std::string& csv)
{
    if (csv.empty()) { return 0; }
    int n = 1;
    for (char ch : csv) { n += (ch == ',') ? 1 : 0; }
    return n;
}
}  // namespace

TEST_CASE("duel force_mulligan: the key suffix is empty when unset and carries the spec when set")
{
    CHECK(duel::ForceMullKey("").empty());
    CHECK(duel::ForceMullKey("0:") == "|fm=0:");
    CHECK(duel::ForceMullKey("1:17") == "|fm=1:17");
    CHECK(duel::ForceMullKey("0:") != duel::ForceMullKey("1:17"));
    duel::SideConfig c;
    CHECK(c.fm_count == -1);   // unset = the side's own keep / bottom policy
    CHECK(c.fm_bottom.empty());
}

TEST_CASE("duel force_mulligan: the spec parses with the goldfish force_mulligan parser")
{
    int n = -1;
    std::vector<int> b;
    ParseForcedMulliganSpec("0:", n, b);
    CHECK(n == 0);
    CHECK(b.empty());
    ParseForcedMulliganSpec("2:17,40", n, b);
    CHECK(n == 2);
    REQUIRE(b.size() == 2);
    CHECK(b[0] == 17);
    CHECK(b[1] == 40);
}

TEST_CASE("duel force_mulligan: \"0:\" keeps the dealt 7 on every mulligan route")
{
    LoadCardsOnce();
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    auto run = [&](const std::string& key, bool force, std::uint64_t seed_a)
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = seed_a;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 203;
        if (force) { c.a.fm_count = 0; c.a.fm_bottom.clear(); }
        const std::string fk = force ? duel::ForceMullKey("0:") : std::string();
        c.a.share_key = key.empty() ? "" : "A" + key + fk;
        c.b.share_key = key.empty() ? "" : "B" + key;
        c.game_index = 0;
        c.max_turns = 15;
        c.stop_after_round = 1;   // the mulligan is what is tested; one round is enough
        c.job = "unit-force-mull";
        return duel::RunDuel(c);
    };
    // Several seeds, so at least one of them is a hand the default policy would mulligan; every forced run keeps 7.
    for (std::uint64_t seed : { 102ULL, 104ULL, 106ULL, 108ULL })
    {
        const std::string key = "|unit-force-mull-" + std::to_string(seed);
        const duel::DuelResult computed = run(key, true, seed);   // computes and publishes (forced key)
        const duel::DuelResult copied = run(key, true, seed);     // copies the forced entry
        const duel::DuelResult own = run("", true, seed);         // the mulligan on the side's own thread
        CHECK(computed.a_cost.mull == 1);
        CHECK(copied.a_cost.mull == 2);
        CHECK(own.a_cost.mull == 0);
        CHECK(CountNumbers(computed.a_cost.hand) == 7);
        CHECK(computed.a_cost.hand == copied.a_cost.hand);
        CHECK(computed.a_cost.hand == own.a_cost.hand);
        CHECK(computed.a_digest == copied.a_digest);
        // The unforced job with the same deal never reads the forced cache entry (its key has no suffix).
        const duel::DuelResult policy = run(key, false, seed);
        CHECK(policy.a_cost.mull == 1);
    }
}
