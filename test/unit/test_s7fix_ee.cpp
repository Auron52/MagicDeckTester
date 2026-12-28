// set7 review fixes, group `ee` (logs/duel/s7fix-ee.md): the pure parts.
//   item 1: Chandra, Torch of Defiance's +1 is ONE root decision across samples (NcK.h PostRevealLoyaltyPin);
//   item 5: the ruled fetch prune keeps the best basic beside a nonbasic one-target pick against a punisher;
//   item 6: a no-win world the pick does not win either is not a deciding cell (NcK.h RescoreTargets).
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void LoadCardsS7Ee()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardEe(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
int LoyaltyIndex(const CardDefinition& d, const std::string& effect)
{
    for (std::size_t i = 0; i < d.params.loyalty_abilities.size(); ++i)
    { if (d.params.loyalty_abilities[i].effect == effect) { return static_cast<int>(i); } }
    return -1;
}
}  // namespace

TEST_CASE("s7fix-ee item 1: Chandra's +1 keys as one decision whatever the sampled top card")
{
    LoadCardsS7Ee();
    const CardDefinition* d = CardDatabase::Instance().Lookup("Chandra, Torch of Defiance");
    REQUIRE(d != nullptr);
    const int plus1 = LoyaltyIndex(*d, "exile_top_cast_or_damage");
    REQUIRE(plus1 >= 0);
    auto plan_with = [&](int ability, const std::string& pin, int keep, int target)
    {
        TurnSolver::Plan p;
        p.land_decided = true;
        p.land_to_play = "Mountain";
        Action a;
        a.kind = Action::Kind::ActivateLoyalty;
        a.card_name = d->card.m_name;
        a.hand_index = -1;
        a.sac_source_id = 8;
        a.loyalty_ability = ability;
        a.tutor_target = pin;
        a.ponder_keep = static_cast<decltype(a.ponder_keep)>(keep);
        a.enchant_target = target;
        p.actions.push_back(a);
        return p;
    };
    // Sample A's top card is a Lightning Bolt (decline and cast variants both carry its cast option), sample B's a
    // Mountain (no option): one key, so the vote can score the +1 on every sample.
    const std::string k_decline_bolt = nck::RootKey(plan_with(plus1, "\"Lightning Bolt\" \"@burn/0/-2/-1\"", 0, 0));
    const std::string k_cast_bolt    = nck::RootKey(plan_with(plus1, "\"Lightning Bolt\" \"@burn/0/-2/-1\"", 1, 0));
    const std::string k_cast_price   = nck::RootKey(plan_with(plus1, "\"Price of Progress\" \"\"", 1, 0));
    const std::string k_mountain     = nck::RootKey(plan_with(plus1, "", 0, 0));
    CHECK(k_decline_bolt == k_mountain);
    CHECK(k_cast_bolt == k_mountain);
    CHECK(k_cast_price == k_mountain);
    CHECK(k_mountain.find(">@top") != std::string::npos);
    CHECK(nck::PostRevealLoyaltyPin(plan_with(plus1, "", 0, 0).actions.front()));
    // Another loyalty ability is not merged with the +1, and its own target still splits the key.
    for (std::size_t i = 0; i < d->params.loyalty_abilities.size(); ++i)
    {
        if (static_cast<int>(i) == plus1) { continue; }
        const std::string ko = nck::RootKey(plan_with(static_cast<int>(i), "", 0, 700008));
        CHECK(ko != k_mountain);
        CHECK(ko.find(">@top") == std::string::npos);
        CHECK_FALSE(nck::PostRevealLoyaltyPin(plan_with(static_cast<int>(i), "", 0, 700008).actions.front()));
    }
}

TEST_CASE("s7fix-ee item 5: against a punisher the ruled fetch prune keeps the best basic beside its nonbasic pick")
{
    LoadCardsS7Ee();
    using V = std::vector<std::string>;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::Ending;
    s.players[0].life = 6;
    s.players[1].life = 20;
    s.own_death_live = true;
    s.players[0].library.push_back(CardEe("Forest", 900));
    s.players[0].library.push_back(CardEe("Plains", 901));
    s.players[0].library.push_back(CardEe("Temple Garden", 902));
    // Sterling Grove {G}{W} with no land: Temple Garden pays both pips, a basic one -- no basic has the best need score,
    // so the basics rule does not front one, and the end-step crack's one-target outcome is the dual.
    s.players[0].hand.push_back(CardEe("Sterling Grove", 70));
    auto prune = [&](bool off_turn, bool pressured, bool basics_first)
    {
        std::vector<std::string> c{ "Forest", "Plains", "Temple Garden" };
        duelprov::RuledFetchPrune(s, 0, c, off_turn, pressured, nullptr, basics_first);
        return c;
    };
    // The rule off (no punisher): one target, exactly as before.
    CHECK(prune(true, true, false) == V{ "Temple Garden" });
    CHECK(prune(false, false, false) == V{ "Temple Garden" });
    // The rule live: the dual first (it fills the colours), a basic still searched beside it.
    for (const V& got : { prune(true, true, true), prune(true, false, true), prune(false, false, true) })
    {
        REQUIRE(got.size() == 2);
        CHECK(got[0] == "Temple Garden");
        CHECK((got[1] == "Forest" || got[1] == "Plains"));
    }
    // (a)(b)(c) all hold: every target stays searched, the rule or not.
    CHECK(prune(false, true, true).size() == 3);
}

TEST_CASE("s7fix-ee item 6: a no-win world the pick does not win either is not a deciding cell")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    constexpr int kNow = 1;
    // S7__MBurn__EE__00 seq 6 (EE, T1): the held Heath (pick) wins on 7 worlds; crack + Wild Growth reads no-win on worlds
    // 0 and 5 and on world 3, where nothing wins. Worlds 0 and 5 decide; world 3 does not count toward the cap.
    const std::vector<std::vector<int>> v = { { 8, 7, 6, kNoWin, 7, 7, 6, 6 },
                                              { kNoWin, 7, 6, kNoWin, 9, kNoWin, 6, 6 } };
    REQUIRE(nck::Pick(v, kMax) == 0);
    std::vector<std::vector<char>> redone(2, std::vector<char>(8, 0));
    const std::vector<char> keep = { 1, 1 };
    const auto cells = nck::RescoreTargets(v, keep, redone, kNow, kMax, 2, 2);
    REQUIRE(cells.size() == 2);
    CHECK(cells[0].c == 1);
    CHECK(cells[0].k == 0);
    CHECK(cells[1].c == 1);
    CHECK(cells[1].k == 5);
    // Three deciding no-win worlds is still over the cap.
    std::vector<std::vector<int>> v3 = v;
    v3[1][1] = kNoWin;
    CHECK(nck::RescoreTargets(v3, keep, redone, kNow, kMax, 2, 2).empty());
}
