// W3-LDF (control decks, wave 3): the land-destruction forecast fix (DuelChannel.h ForecastRemovalAlt) and the
// opponent graveyard / hand / player-attachment state on the duel wire (DuelChannel.h ZoneView, DuelWire).
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
void EnsureCardsLoadedLdf()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Permanent& PutLdf(GameState& s, const std::string& name, int number, CardType type, int power = 0, int toughness = 0)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(type);
    if (type == CardType::Creature)
    {
        p.card.m_power = power;
        p.card.m_toughness = toughness;
    }
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState FreshLdf()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int FindLdf(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
}  // namespace

// The forecast burns us 12 with all its lands (its development); the same forecast played without its land #20 burns
// 0. Before LD-F the lookahead read the 12 whatever our line did to the land (ForecastAlt skips lands): destroying it was
// worth nothing. Now a line without the land reads the counterfactual; a line that keeps it reads exactly the forecast.
TEST_CASE("W3-LDF a line that destroyed their land reads the forecast played without it")
{
    EnsureCardsLoadedLdf();
    GameState now = FreshLdf();
    PutLdf(now, "Forest", 20, CardType::Land);
    PutLdf(now, "Mountain", 21, CardType::Land);
    PutLdf(now, "Engine", 9, CardType::Enchantment);
    const duel::PublicView v = duel::Snapshot(now);
    duel::Forecast fc;
    fc.base_turn = 3;
    for (const duel::PubPerm& pp : v.perms) { fc.start.push_back(pp.perm.card.m_number); }
    auto turn = [&](int burn)
    {
        duel::ForecastTurn ft;
        ft.end = v;
        ft.burn = burn;
        return ft;
    };
    fc.turns = { turn(12) };
    fc.alt.push_back(duel::ForecastAlt{ duel::kProjBase + 9, { turn(12) } });   // the engine alone: still 12
    fc.start_lands = { duel::kProjBase + 20, duel::kProjBase + 21 };
    std::vector<std::vector<duel::ForecastRemoval>> calls;
    auto ra = std::make_shared<duel::ForecastRemovalAlt>();
    ra->make = [&](const std::vector<duel::ForecastRemoval>& removed)
    {
        calls.push_back(removed);
        bool forest = false;
        for (const duel::ForecastRemoval& r : removed) { forest = forest || r.num == duel::kProjBase + 20; }
        return std::vector<duel::ForecastTurn>{ turn(forest ? 0 : 12) };
    };
    fc.removal = ra;
    auto line = [&](std::initializer_list<int> destroyed, std::initializer_list<int> bounced)
    {
        GameState a = FreshLdf();
        a.players[0].life = 10;
        duel::Project(a, v);
        auto take = [&](int n, bool to_hand)
        {
            const int i = FindLdf(a, duel::kProjBase + n);
            REQUIRE(i >= 0);
            Card c = a.battlefield[static_cast<std::size_t>(i)].card;
            a.battlefield.erase(a.battlefield.begin() + i);
            if (to_hand) { a.players[1].hand.push_back(c); } else { a.players[1].graveyard.push_back(c); }
        };
        for (int n : destroyed) { take(n, false); }
        for (int n : bounced) { take(n, true); }
        a.turn_number = 3;
        return a;
    };
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = &fc;
    {
        GameState a = line({}, {});
        CHECK(!duel::LookaheadOpponentCombat(a));   // every land stays: 12 burn kills us at 10
        CHECK(duel::t_lookahead.dev_land_alt_used == 0);
        CHECK(calls.empty());                       // never played: identity for a duel where no land leaves
    }
    {
        GameState a = line({ 9 }, {});
        CHECK(!duel::LookaheadOpponentCombat(a));   // the engine alone: ForecastAlt, exactly as before
        CHECK(calls.empty());
    }
    {
        GameState a = line({ 20 }, {});
        CHECK(duel::LookaheadOpponentCombat(a));    // the Forest destroyed: the counterfactual burns 0
        CHECK(a.players[0].life == 10);
        REQUIRE(calls.size() == 1);
        REQUIRE(calls[0].size() == 1);
        CHECK(calls[0][0].num == duel::kProjBase + 20);
        CHECK(calls[0][0].dest == 0);
        CHECK(duel::t_lookahead.dev_land_alt_used == 1);
    }
    {
        GameState a = line({ 20 }, {});
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(calls.size() == 1);                   // the same set: cached, not played again
        CHECK(ra->made == 1);
    }
    {
        GameState a = line({ 21 }, {});
        CHECK(!duel::LookaheadOpponentCombat(a));   // the other land: its own counterfactual (12 here)
        CHECK(calls.size() == 2);
    }
    {
        GameState a = line({}, { 20 });
        CHECK(duel::LookaheadOpponentCombat(a));    // bounced, not destroyed: a different set (it is in its hand)
        REQUIRE(calls.size() == 3);
        CHECK(calls[2][0].dest == 1);
    }
    {
        GameState a = line({ 20, 9 }, {});
        CHECK(duel::LookaheadOpponentCombat(a));    // a land AND the engine: ONE set holding both (no least-burn pick)
        REQUIRE(calls.size() == 4);
        CHECK(calls[3].size() == 2);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

TEST_CASE("W3-LDF ApplyForecastRemovals puts each removed permanent where the line put it")
{
    EnsureCardsLoadedLdf();
    GameState st = FreshLdf();
    PutLdf(st, "Forest", 20, CardType::Land);
    PutLdf(st, "Mountain", 21, CardType::Land);
    PutLdf(st, "Saproling", 1001, CardType::Creature, 1, 1).is_token = true;
    PutLdf(st, "Engine", 23, CardType::Enchantment);
    PutLdf(st, "Swamp", 24, CardType::Land);
    for (int n = 50; n < 53; ++n)
    {
        Card c;
        c.m_name = "Lib";
        c.RehashName();
        c.m_number = n;
        st.players[0].library.push_back(c);
    }
    std::vector<duel::ForecastRemoval> rm(5);
    rm[0].num = duel::kProjBase + 20;                 // destroyed
    rm[1].num = duel::kProjBase + 21; rm[1].dest = 1; // bounced
    rm[2].num = duel::kProjBase + 1001;               // a token: gone
    rm[3].num = duel::kProjBase + 23; rm[3].dest = 3; rm[3].pos = 1;   // tucked second from the top
    rm[4].num = duel::kProjBase + 24; rm[4].dest = 2; // exiled
    duel::ApplyForecastRemovals(st, rm);
    CHECK(st.battlefield.empty());
    REQUIRE(st.players[0].graveyard.size() == 1);
    CHECK(st.players[0].graveyard[0].m_number == 20);
    REQUIRE(st.players[0].hand.size() == 1);
    CHECK(st.players[0].hand[0].m_number == 21);
    CHECK(st.players[0].hand[0].m_public_known);
    REQUIRE(st.players[0].library.size() == 4);
    CHECK(st.players[0].library.RawAt(1).m_number == 23);
    REQUIRE(st.exile.size() == 1);
    CHECK(st.exile[0].m_number == 24);
}
