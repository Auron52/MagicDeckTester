// SET8 FIX GROUP "floor" (logs/duel/s8fix-floor.md), item 1: Elderscale Wurm's ongoing damage floor in every PROJECTION.
// "As long as you have 7 or more life, damage that would reduce your life total to less than 7 reduces it to 7 instead."
// It used to be applied only to the opponent's real life events (DuelChannel ReplayLife). core/LifeFloor.h is now the one
// helper every projection of damage to a player asks: the development forecast's burn and the race lookahead's combat in
// our own-turn search, the race leaf (DefenderLeaf / ChumpAwareTurns), the engine's combat and burn damage to a player
// (the other side's search sees our Elderscale as the projection "Elderscale Wurm (opp)"). MTG_DUEL_LIFE_FLOOR_PROJ=0 is
// the control arm (DEFAULT ON). S8__MBurn__Stompy__02 seq 57: Stompy at 6 against Burn valued Natural Order -> Elderscale
// as a vanilla 7/7, because every world's projected burn took it below 7.
#include <doctest/doctest.h>

#include "ai/Combat.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/LifeFloor.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
void FlLoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

struct FlArm   // pin one heurarm slot for the scope
{
    heurarm::Arm saved;
    FlArm(heurarm::Slot slot, int v) : saved(heurarm::t_arm) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); }
    ~FlArm() { heurarm::t_arm = saved; }
};

GameState FlFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

Permanent& FlReal(GameState& s, const std::string& name, int number, int controller = 0)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// A vanilla creature (no definition), player 0 of its own state.
Permanent& FlBody(GameState& s, const std::string& name, int number, int power, int toughness)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int FlFind(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A side's state whose OTHER side (player 1) controls a projected Elderscale Wurm ("Elderscale Wurm (opp)").
GameState FlVsProjectedWurm(int their_life)
{
    GameState owner = FlFresh();
    owner.players[0].life = their_life;
    FlReal(owner, "Elderscale Wurm", 40);
    GameState a = FlFresh();
    duel::Project(a, duel::Snapshot(owner));
    return a;
}
}   // namespace

TEST_CASE("s8fix-floor: the floor rule and the one helper (own permanent and projection alike)")
{
    FlLoadCards();
    CHECK(CardDatabase::Instance().MaxDamageLifeFloor() == 7);
    // The rule: at or above 7, damage cannot take the total below 7; below 7 it does nothing; 0 = no floor.
    CHECK(lifefloor::ApplyFloor(10, 6, 7) == 7);
    CHECK(lifefloor::ApplyFloor(10, 2, 7) == 8);
    CHECK(lifefloor::ApplyFloor(7, 3, 7) == 7);
    CHECK(lifefloor::ApplyFloor(6, 3, 7) == 3);
    CHECK(lifefloor::ApplyFloor(10, 12, 0) == -2);
    // Our own Elderscale (player 0).
    GameState s = FlFresh();
    FlReal(s, "Elderscale Wurm", 40);
    CHECK(lifefloor::FloorOf(s, 0) == 7);
    CHECK(lifefloor::FloorOf(s, 1) == 0);
    CHECK(lifefloor::LifeAfterDamage(s, 0, 10, 12) == 7);
    CHECK(lifefloor::LifeAfterDamage(s, 1, 10, 12) == -2);   // the other side has no floor
    // The other side's projected Elderscale (no definition: read by its printed card).
    GameState a = FlVsProjectedWurm(10);
    const int wi = FlFind(a, duel::kProjBase + 40);
    REQUIRE(wi >= 0);
    CHECK(a.battlefield[static_cast<std::size_t>(wi)].controller_index == 1);
    CHECK(lifefloor::FloorOf(a, 1) == 7);
    CHECK(lifefloor::LifeAfterDamage(a, 1, 10, 5) == 7);
    // LoseLifeToDamage: the floor, then the subtraction.
    a.players[1].life = 9;
    CHECK(lifefloor::LoseLifeToDamage(a, 1, 4) == 2);
    CHECK(a.players[1].life == 7);
    CHECK(lifefloor::LoseLifeToDamage(a, 1, 4) == 0);
    CHECK(a.players[1].life == 7);
    // The control arm: the projections ignore the floor.
    FlArm off(heurarm::DUEL_LIFE_FLOOR_PROJ, 0);
    CHECK(lifefloor::LifeAfterDamage(a, 1, 10, 5) == 5);
    CHECK(lifefloor::ProjFloorOf(a, 1) == 0);
    CHECK(lifefloor::FloorOf(a, 1) == 7);   // the rule's reader itself (ReplayLife) is not levered
}

TEST_CASE("s8fix-floor: engine combat and burn damage to a player meet the floor (the other side's search)")
{
    FlLoadCards();
    // Combat: two unblocked 3/3s into a player at 9 with a projected Elderscale -- 7, not 3; the damage is still dealt.
    // (Blocks off: ctrl_block 0, so the Wurm does not block.)
    {
        GameState a = FlVsProjectedWurm(9);
        a.ctrl_block = 0;
        a.players[1].life = 9;
        FlBody(a, "A1", 1, 3, 3);
        FlBody(a, "A2", 2, 3, 3);
        const std::vector<int> atk{ FlFind(a, 1), FlFind(a, 2) };
        const CombatDamageResult r = ResolveCombatDamage(a, atk, 0, false, 2);
        CHECK(a.players[1].life == 7);
        CHECK(r.total_damage == 6);
    }
    {
        FlArm off(heurarm::DUEL_LIFE_FLOOR_PROJ, 0);
        GameState a = FlVsProjectedWurm(9);
        a.ctrl_block = 0;
        a.players[1].life = 9;
        FlBody(a, "A1", 1, 3, 3);
        FlBody(a, "A2", 2, 3, 3);
        const std::vector<int> atk{ FlFind(a, 1), FlFind(a, 2) };
        ResolveCombatDamage(a, atk, 0, false, 2);
        CHECK(a.players[1].life == 3);
    }
    // Burn: Lightning Bolt to the face of a player at 9 with a projected Elderscale -- 7, not 6.
    {
        GameState a = FlVsProjectedWurm(9);
        a.players[1].life = 9;
        const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
        REQUIRE(bolt != nullptr);
        CHECK(ResolveFixedBurnPin(a, 0, *bolt, FixedBurnPin{ 0, -2, -1 }, 3));
        CHECK(a.players[1].life == 7);
    }
}

TEST_CASE("s8fix-floor: in the duel driver's REAL state the sender keeps the raw subtraction; the owner's replay floors")
{
    FlLoadCards();
    // Flooring the sender's projection as well would hand the floor back to the owner as the message's raw remainder.
    GameState sto = FlFresh();
    sto.players[0].life = 12;
    FlReal(sto, "Elderscale Wurm", 40);
    GameState ee = FlFresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(sto));
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        lifefloor::LoseLifeToDamage(ee, 1, 10);
        CHECK(ee.players[1].life == 2);   // raw in the sender's real state
        ee.MarkPlayerDealtDamage(1, 10, /*combat=*/true);
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    REQUIRE(duel::HasLifeEvents(m));
    duel::Apply(sto, m);
    CHECK(sto.players[0].life == 7);      // the owner's replay applies the floor exactly once
}

TEST_CASE("s8fix-floor: the race lookahead's forecast burn and combat respect our floor")
{
    FlLoadCards();
    // Our Elderscale, life 10; their forecast turn burns 12, or their four 4/4s swing (the Wurm blocks one at most: 12+
    // through). The forecast side's hold-back is pinned off so the swing is certain (a floor makes its clock useless).
    auto run = [](int burn, int attackers, bool* alive)
    {
        FlArm all_in(heurarm::DUEL_LA_OPP_HOLDBACK, 0);
        GameState a = FlFresh(), b = FlFresh();
        a.players[0].life = 10;
        FlReal(a, "Elderscale Wurm", 40);
        for (int k = 0; k < attackers; ++k) { FlBody(b, "T" + std::to_string(k), 1 + k, 4, 4); }
        const duel::PublicView v = duel::Snapshot(b);
        duel::Project(a, v);
        duel::Forecast fc;
        fc.base_turn = a.turn_number;
        for (const duel::PubPerm& pp : v.perms) { fc.start.push_back(pp.perm.card.m_number); }
        duel::ForecastTurn ft;
        ft.end = v;
        ft.burn = burn;
        fc.turns = { ft };
        duel::t_lookahead = duel::LookaheadCfg{};
        duel::t_lookahead.unlimited = true;
        duel::t_lookahead.blocks = duel::Blocks::Rule;
        duel::t_lookahead.forecast = &fc;
        *alive = duel::LookaheadOpponentCombat(a);
        duel::t_lookahead = duel::LookaheadCfg{};
        return a.players[0].life;
    };
    bool alive = false;
    CHECK(run(12, 0, &alive) == 7);
    CHECK(alive);
    CHECK(run(5, 0, &alive) == 7);
    CHECK(run(2, 0, &alive) == 8);   // above the floor: plain damage
    CHECK(run(0, 4, &alive) == 7);   // the mirror's combat runs the engine's combat damage (Combat.cpp)
    CHECK(alive);
    {
        FlArm off(heurarm::DUEL_LIFE_FLOOR_PROJ, 0);
        run(12, 0, &alive);
        CHECK_FALSE(alive);
        CHECK(run(5, 0, &alive) == 5);
        run(0, 4, &alive);
        CHECK_FALSE(alive);
    }
}

TEST_CASE("s8fix-floor: the race leaf never counts a floor holder at or above its floor as dying to damage")
{
    FlLoadCards();
    // The attacker (player 0) with three 5/5s against a defender at 8 holding a projected Elderscale Wurm (7/7 trample).
    GameState a = FlVsProjectedWurm(8);
    a.active_player_index = 0;
    a.players[0].life = 20;
    a.players[1].life = 8;
    FlBody(a, "A1", 1, 5, 5);
    FlBody(a, "A2", 2, 5, 5);
    FlBody(a, "A3", 3, 5, 5);
    const duel::LeafScore on = duel::DefenderLeaf(a);
    FlArm off(heurarm::DUEL_LIFE_FLOOR_PROJ, 0);
    const duel::LeafScore was = duel::DefenderLeaf(a);
    CHECK(was < on);              // the floor makes the defender's position strictly better
    CHECK(was.tier == 1);         // without it: dead to the 15 power within the race
    CHECK(was.clock < 1000);
    CHECK((on.tier == 2 || on.clock == 1000));   // with it: never killed by damage (a win race, or no clock at all)
}
