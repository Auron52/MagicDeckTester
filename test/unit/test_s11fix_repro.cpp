// s11fix-repro (int13j repro concerns, 2026-12-31; logs/duel/s11fix-repro.md).
//   The end-of-opponent's-turn fetch rule's LIFE exception (duelprov::FetchLifeUnaffordable, DuelProviders.h):
//   - OpposingBoardReach counts a graveyard pinger (Grim Lavamancer, while its controller's graveyard holds two cards) and
//     a planeswalker's face-damage loyalty ability (Chandra, Torch of Defiance's +1);
//   - within the visible board's reach the point is always held; in the burn allowance band (+3 vs a life-pressure deck)
//     only while holding can save it: not when a card in hand needs this fetch's mana on our coming turn
//     (FetchManaNeededNextTurn; MTG_DUEL_EOT_LIFE_SAVE_ONLY, DEFAULT ON).
//   Shape: S10__MBurn__Cyclone__01 (int13j) end of Burn's r5 -- Cyclone at 6 with Cyclone in hand and the Tarn as its
//   fifth mana source; Burn shows Grim Lavamancer with two graveyard cards.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void R11Cards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card R11Card(const std::string& name, int number)
{
    R11Cards();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
const GenericProvider& R11Gen() { static const GenericProvider p; return p; }
// The opponent's end step, player 0 about to untap: `bf` ours (+ one held Scalding Tarn), `hand`, `opp_bf` / `opp_gy`
// theirs. No known library top.
GameState R11State(const std::vector<std::string>& bf, const std::vector<std::string>& hand,
                   const std::vector<std::string>& opp_bf, const std::vector<std::string>& opp_gy, int life,
                   int extra_tarns = 0)
{
    R11Cards();
    GameState s;
    s.m_provider = &R11Gen();
    s.active_player_index = 1;
    s.turn_number = 10;
    s.players[0].life = life;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    int num = 100;
    auto put = [&](const std::string& n, int ctl, bool tapped)
    {
        Permanent p;
        p.card = R11Card(n, num++);
        p.controller_index = ctl;
        p.owner_index = ctl;
        p.tapped = tapped;
        s.battlefield.push_back(p);
    };
    for (const std::string& n : bf) { put(n, 0, true); }
    put("Scalding Tarn", 0, false);
    for (int k = 0; k < extra_tarns; ++k) { put("Scalding Tarn", 0, false); }
    for (const std::string& n : opp_bf) { put(n, 1, false); }
    for (const std::string& n : hand) { s.players[0].hand.push_back(R11Card(n, num++)); }
    for (const std::string& n : opp_gy) { s.players[1].graveyard.push_back(R11Card(n, num++)); }
    std::vector<Card> lib;
    for (int k = 0; k < 14; ++k) { lib.push_back(R11Card(k % 3 == 0 ? "Mountain" : "Curator of Mysteries", 900 + k)); }
    s.players[0].library.assign(lib.begin(), lib.end());
    return s;
}
const std::vector<std::string> kOurLands = { "Island", "Blood Crypt", "Watery Grave" };
const std::vector<std::string> kHandR5 = { "Ulamog, the Ceaseless Hunger", "Mountain", "Brainstorm", "Xander's Lounge",
                                           "Island", "Long-Term Plans", "Unpredictable Cyclone", "Steam Vents" };
const std::vector<std::string> kBurnBoard = { "Mountain", "Mountain", "Mountain", "Grim Lavamancer" };
const std::vector<std::string> kBurnGy = { "Skewer the Critics", "Fiery Islet" };
}   // namespace

TEST_CASE("s11fix-repro: the visible reach counts Grim Lavamancer (two graveyard cards) and Chandra's +1")
{
    // Lavamancer: its 1 power without the two cards, its 2-damage ping with them.
    CHECK(duelprov::OpposingBoardReach(R11State(kOurLands, {}, kBurnBoard, {}, 20), 0) == 1);
    CHECK(duelprov::OpposingBoardReach(R11State(kOurLands, {}, kBurnBoard, { "Skewer the Critics" }, 20), 0) == 1);
    CHECK(duelprov::OpposingBoardReach(R11State(kOurLands, {}, kBurnBoard, kBurnGy, 20), 0) == 2);
    // Chandra, Torch of Defiance: +1 = 2 damage to each opponent.
    CHECK(duelprov::OpposingBoardReach(R11State(kOurLands, {}, { "Chandra, Torch of Defiance" }, {}, 20), 0) == 2);
    // Our own graveyard does not arm their Lavamancer.
    GameState s = R11State(kOurLands, {}, kBurnBoard, {}, 20);
    s.players[0].graveyard.push_back(R11Card("Brainstorm", 800));
    s.players[0].graveyard.push_back(R11Card("Ponder", 801));
    CHECK(duelprov::OpposingBoardReach(s, 0) == 1);
}

TEST_CASE("s11fix-repro: the fetch's mana needed on our coming turn (other sources + the land drop)")
{
    // 3 other lands + a land in hand = 4: Cyclone (MV 5) needs the Tarn.
    CHECK(duelprov::FetchManaNeededNextTurn(R11State(kOurLands, kHandR5, {}, {}, 20), 0));
    // No land in hand: 3 sources, a 4-drop (Long-Term Plans is 3: castable without the Tarn) -- Cyclone is 2 away.
    CHECK_FALSE(duelprov::FetchManaNeededNextTurn(
        R11State(kOurLands, { "Unpredictable Cyclone", "Long-Term Plans", "Brainstorm" }, {}, {}, 20), 0));
    // ...but with only two other lands, Long-Term Plans (3) needs it.
    CHECK(duelprov::FetchManaNeededNextTurn(
        R11State({ "Island", "Watery Grave" }, { "Unpredictable Cyclone", "Long-Term Plans" }, {}, {}, 20), 0));
    // A second held Tarn is a source: 3 lands + the other Tarn + the land drop = 5, Cyclone castable without this one.
    CHECK_FALSE(duelprov::FetchManaNeededNextTurn(R11State(kOurLands, kHandR5, {}, {}, 20, 1), 0));
    // Ulamog / Emrakul (MV 10 / 15) are never "needed".
    CHECK_FALSE(duelprov::FetchManaNeededNextTurn(
        R11State(kOurLands, { "Ulamog, the Ceaseless Hunger", "Emrakul, the Aeons Torn" }, {}, {}, 20), 0));
}

TEST_CASE("s11fix-repro: the life exception holds only where holding can save the point (S10__MBurn__Cyclone__01 r5)")
{
    duelprov::OpponentProfile burn;
    burn.pressures_life = true;
    duelprov::OpponentProfile quiet;
    // The int13j shape: 6 life, Burn's reach 2 (Lavamancer) + 3 = 5 >= 6 - 1, but the Tarn is Cyclone's fifth source:
    // the point is paid on our turn anyway, so the rule cracks (the shuffle also comes before our draw).
    if (duelprov::EotLifeSaveOnlyOn())
    {
        CHECK_FALSE(duelprov::FetchLifeUnaffordable(R11State(kOurLands, kHandR5, kBurnBoard, kBurnGy, 6), 0, burn));
        CHECK(duelprov::EotFetchHoldOf(R11State(kOurLands, kHandR5, kBurnBoard, kBurnGy, 6), 0, burn, R11Gen())
              == duelprov::kEotCrack);
    }
    // Same board, nothing in hand that needs the Tarn: the allowance band holds.
    const std::vector<std::string> no_need = { "Ulamog, the Ceaseless Hunger", "Brainstorm", "Island" };
    CHECK(duelprov::FetchLifeUnaffordable(R11State(kOurLands, no_need, kBurnBoard, kBurnGy, 6), 0, burn));
    CHECK(duelprov::EotFetchHoldOf(R11State(kOurLands, no_need, kBurnBoard, kBurnGy, 6), 0, burn, R11Gen())
          == duelprov::kEotHoldLife);
    // Above the band (7: 6 > 5): crack, need or not.
    CHECK_FALSE(duelprov::FetchLifeUnaffordable(R11State(kOurLands, no_need, kBurnBoard, kBurnGy, 7), 0, burn));
    // Within the visible board's own reach (3: 2 <= 2): always held, even with the mana needed.
    CHECK(duelprov::FetchLifeUnaffordable(R11State(kOurLands, kHandR5, kBurnBoard, kBurnGy, 3), 0, burn));
    CHECK(duelprov::FetchLifeUnaffordable(R11State(kOurLands, kHandR5, kBurnBoard, kBurnGy, 3), 0, quiet));
    // Quiet opponent at 4 with Lavamancer armed: 3 > 2, no allowance -> crack.
    CHECK_FALSE(duelprov::FetchLifeUnaffordable(R11State(kOurLands, no_need, kBurnBoard, kBurnGy, 4), 0, quiet));
}
