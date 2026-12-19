#include <doctest/doctest.h>
#include "ai/LandPlay.h"
#include "core/TriadPermissions.h"
#include "core/CardOrigins.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"

namespace
{
Card ExiledLand(GameState& state, const char* name, int number, Card::OriginHead owner)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const auto* def = CardDatabase::Instance().Lookup(name);
    REQUIRE(def != nullptr);
    Card card = def->card;
    card.m_number = number;
    card.m_origin_head = owner;
    state.triad_rules_observable = true;
    state.exile.push_back(card);
    state.exile_play_permissions.push_back({number, state.active_player_index, state.TurnSeq(), true});
    return card;
}
}

TEST_CASE("Triad land: exact grant uses ordinary drop and preserves foreign owner")
{
    GameState state;
    Card card = ExiledLand(state, "Forest", 110007, Card::OriginHead::Opponent2);
    Card hand = card;
    hand.m_number = 7;
    hand.m_origin_head = Card::OriginHead::Player0;
    state.players[0].hand.push_back(hand);
    const auto* def = CardDatabase::Instance().LookupCached(card);
    REQUIRE(def != nullptr);
    CHECK_FALSE(PlayLandFromExile(state, 110008, *def, {}));
    REQUIRE(PlayLandFromExile(state, card.m_number, *def, {}));
    CHECK(state.players[0].lands_played_this_turn == 1);
    REQUIRE(state.battlefield.size() == 1);
    CHECK(state.battlefield[0].card.m_number == 110007);
    CHECK(state.battlefield[0].controller_index == 0);
    CHECK(state.battlefield[0].owner_index == 1);
    CHECK(CardOwnerHead(state.battlefield[0].card, 0) == 2);
    CHECK_FALSE(static_cast<bool>(state.battlefield[0].is_token));
    CHECK_FALSE(state.battlefield[0].card.IsTokenCard());
    CHECK(state.players[0].hand.size() == 1);
    CHECK(state.players[0].hand[0].m_number == 7);
    CHECK(state.exile.empty());
    CHECK(state.exile_play_permissions.empty());
    CHECK_FALSE(PlayLandFromExile(state, card.m_number, *def, {}));
}

TEST_CASE("Triad land: stale permission and exhausted quota leave exile unchanged")
{
    GameState state;
    Card card = ExiledLand(state, "Forest", 100007, Card::OriginHead::Player1);
    const auto* def = CardDatabase::Instance().LookupCached(card);
    REQUIRE(def != nullptr);
    state.players[0].lands_played_this_turn = state.players[0].LandDropsAvailable();
    CHECK_FALSE(PlayLandFromExile(state, card.m_number, *def, {}));
    CHECK(state.exile.size() == 1);
    CHECK(state.exile_play_permissions.size() == 1);
    state.players[0].lands_played_this_turn = 0;
    ++state.turn_number;
    CHECK_FALSE(PlayLandFromExile(state, card.m_number, *def, {}));
    CHECK(state.exile.size() == 1);
    CHECK(state.exile_play_permissions.size() == 1);
}

TEST_CASE("Triad land: replacement graveyard and MDFC face retain original head")
{
    SUBCASE("Lake without Swamp goes to the second head graveyard")
    {
        GameState state;
        Card card = ExiledLand(state, "Lake of the Dead", 110007, Card::OriginHead::Opponent2);
        const auto* def = CardDatabase::Instance().LookupCached(card);
        REQUIRE(def != nullptr);
        REQUIRE(PlayLandFromExile(state, card.m_number, *def, {}));
        CHECK(state.battlefield.empty());
        CHECK(state.players[0].graveyard.empty());
        REQUIRE(state.opponent2_graveyard.size() == 1);
        CHECK(state.opponent2_graveyard[0].m_number == card.m_number);
        CHECK(CardOwnerHead(state.opponent2_graveyard[0], 0) == 2);
        CHECK(state.players[0].lands_played_this_turn == 1);
    }
    SUBCASE("spell land back face keeps physical origin")
    {
        GameState state;
        Card card = ExiledLand(state, "Turntimber Symbiosis", 100007, Card::OriginHead::Player1);
        const auto* def = CardDatabase::Instance().LookupCached(card);
        REQUIRE(def != nullptr);
        REQUIRE(PlayLandFromExile(state, card.m_number, *def, {}));
        REQUIRE(state.battlefield.size() == 1);
        CHECK(state.battlefield[0].card.IsLand());
        CHECK(state.battlefield[0].card.m_number == card.m_number);
        CHECK(CardOwnerHead(state.battlefield[0].card, 0) == 1);
        CHECK(state.battlefield[0].owner_index == 1);
    }
}

TEST_CASE("Triad land: exile is never a revealable hand card in greedy ranking")
{
    GameState state;
    Card trail = ExiledLand(state, "Game Trail", 100007, Card::OriginHead::Player1);
    Card forest = ExiledLand(state, "Forest", 110008, Card::OriginHead::Opponent2);
    const auto* trail_def = CardDatabase::Instance().LookupCached(trail);
    REQUIRE(trail_def != nullptr);
    CHECK(LandWouldEnterTapped(state, *trail_def));
    const GreedyLandPick pick = GreedyLandChoice(state);
    CHECK(pick.hand_index == -1);
    CHECK_FALSE(pick.from_top);
    CHECK(pick.exile_number == forest.m_number);
    CHECK(state.players[0].hand.empty());
    CHECK(state.exile.size() == 2);
}
