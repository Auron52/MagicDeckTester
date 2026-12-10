#include <doctest/doctest.h>
#include "core/LifeChanges.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

namespace
{
constexpr const char* kLockFixture = "Life lock primitive fixture";
Card LockCard(int number)
{
    static const bool registered = []
    {
        auto& db = CardDatabase::Instance();
        db.LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        const CardDefinition* base = db.Lookup("Arbor Elf");
        REQUIRE(base != nullptr);
        const CardDefinition copy = *base;
        db.Register(kLockFixture, [copy]
        {
            CardDefinition d = copy;
            d.card.m_name = kLockFixture;
            d.card.RehashName();
            d.params.controller_life_cant_change = true;
            return d;
        });
        return true;
    }();
    REQUIRE(registered);
    Card c = CardDatabase::Instance().Lookup(kLockFixture)->card;
    c.m_number = number;
    return c;
}
GameState LockedBoard(int controller = 0)
{
    GameState s;
    s.active_player_index = 0;
    s.players[0].life = 20;
    s.players[1].life = 20;
    Permanent p;
    p.card = LockCard(71);
    p.controller_index = controller;
    s.battlefield.push_back(p);
    return s;
}
}

TEST_CASE("life lock: live controller and removal determine protection without deck stamps")
{
    GameState s = LockedBoard();
    CHECK(lifechange::LockedNow(s, 0));
    CHECK_FALSE(lifechange::LockedNow(s, 1));
    s.battlefield[0].controller_index = 1;
    CHECK_FALSE(lifechange::LockedNow(s, 0));
    CHECK(lifechange::LockedNow(s, 1));
    GameState copied = s;
    copied.battlefield.clear();
    CHECK_FALSE(lifechange::LockedNow(copied, 1));
    CHECK(lifechange::LockedNow(s, 1));
}

TEST_CASE("life lock: zero payment works and forbidden positive payment changes nothing")
{
    GameState s = LockedBoard();
    CHECK(lifechange::CanPay(s, 0, 0));
    CHECK(lifechange::PayNoEvents(s, 0, 0));
    CHECK_FALSE(lifechange::CanPay(s, 0, 1));
    CHECK_FALSE(lifechange::PayNoEvents(s, 0, 1));
    CHECK(s.players[0].life == 20);
    CHECK_FALSE(lifechange::CanPay(s, 1, -1));
    CHECK_FALSE(lifechange::CanPay(s, 1, 21));
    CHECK(lifechange::CanPay(s, 1, 20));
    CHECK(lifechange::PayNoEvents(s, 1, 20));
    CHECK(s.players[1].life == 0); // legality and the later SBA are separate
}

TEST_CASE("life lock: arithmetic reports actual change independently of event damage")
{
    GameState s = LockedBoard();
    CHECK(lifechange::ChangeNoEvents(s, 0, -7) == 0);
    CHECK(lifechange::ChangeNoEvents(s, 0, 7) == 0);
    CHECK(s.players[0].life == 20);
    CHECK(lifechange::ChangeNoEvents(s, 1, -7) == -7);
    CHECK(lifechange::ChangeNoEvents(s, 1, 4) == 4);
    CHECK(s.players[1].life == 17);
}

TEST_CASE("life lock: simultaneous snapshot survives removal while the next event reads live state")
{
    GameState s = LockedBoard(1);
    const auto event = lifechange::Snapshot(s);
    s.battlefield.clear();
    CHECK(lifechange::ChangeNoEvents(s, 1, -8, &event) == 0);
    CHECK(s.players[1].life == 20);
    CHECK(lifechange::ChangeNoEvents(s, 1, -3) == -3);
    CHECK(s.players[1].life == 17);
    CHECK(lifechange::ChangeNoEvents(s, 0, -2, &event) == -2);
}

TEST_CASE("life lock: set checks preserve totals and permit an unchanged total")
{
    GameState s = LockedBoard();
    CHECK(lifechange::SetNoEvents(s, 0, 20));
    CHECK_FALSE(lifechange::CanSet(s, 0, 1));
    CHECK_FALSE(lifechange::SetNoEvents(s, 0, 1));
    CHECK(s.players[0].life == 20);
    s.battlefield.clear();
    CHECK(lifechange::SetNoEvents(s, 0, 1));
    CHECK(s.players[0].life == 1);
}


TEST_CASE("life lock: zero remains payable below zero and removal unlocks positive payment")
{
    GameState s = LockedBoard();
    s.players[0].life = -3;
    CHECK(lifechange::CanPay(s, 0, 0));
    CHECK(lifechange::PayNoEvents(s, 0, 0));
    CHECK(s.players[0].life == -3);
    s.battlefield.clear();
    CHECK(lifechange::PayNoEvents(s, 0, 0));
    CHECK(s.players[0].life == -3);
    s.players[0].life = 20;
    CHECK(lifechange::PayNoEvents(s, 0, 2));
    CHECK(s.players[0].life == 18);
}

TEST_CASE("life lock: an unlocked simultaneous snapshot is not changed by a later entrant")
{
    GameState s = LockedBoard();
    const Permanent lock = s.battlefield.front();
    s.battlefield.clear();
    const auto event = lifechange::Snapshot(s);
    s.battlefield.push_back(lock);
    CHECK(lifechange::ChangeNoEvents(s, 0, -5, &event) == -5);
    CHECK(lifechange::ChangeNoEvents(s, 0, -2) == 0);
    CHECK(s.players[0].life == 15);
}


TEST_CASE("life lock: gain primitives do not fire gain or loss bookkeeping through a lock")
{
    GameState s = LockedBoard();
    s.dmg_events_armed = true;
    GainLife(s, 0, 5);
    CHECK(s.players[0].life == 20);
    CHECK(s.players[0].life_gained_this_turn == 0);
    s.battlefield[0].controller_index = 1;
    OpponentGainsLife(s, 0, 7);
    CHECK(s.players[1].life == 20);
    CHECK_FALSE(s.opponent_lost_life_this_turn);
    GainLife(s, 0, 3);
    CHECK(s.players[0].life == 23);
    CHECK(s.players[0].life_gained_this_turn == 3);
}
