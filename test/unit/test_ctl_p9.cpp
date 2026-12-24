// P9: THE REGENERATION SHIELD (CR 701.15; docs/design/control-decks-integration-plan.md P9). A shield set up by
// "Regenerate [permanent]" replaces the NEXT destruction this turn (a destroy, or a lethal-damage death, CR 704.5g):
// the permanent is tapped, all damage is removed and it leaves combat. For EITHER player, in or out of combat. Never a
// toughness-0 death (704.5f), and never under "can't be regenerated" (701.15c). Every case below fails on the base
// (no shield state exists there) and passes with the P9 core.
#include <doctest/doctest.h>
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include <initializer_list>
#include <string>
#include <vector>

namespace {

void P9LoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState P9Fresh(std::uint8_t ctrl_block = 0)
{
    P9LoadDb();
    Decklist deck;
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(forest != nullptr);
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(forest->card); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.ctrl_block = ctrl_block;
    return s;
}

// A synthetic creature (a name no card has, so no card definition applies).
int P9Creature(GameState& s, const std::string& name, int pw, int tg, int number, int controller,
               std::initializer_list<Keyword> kws = {})
{
    Card c;
    c.m_name = "P9 " + name;
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = tg;
    c.m_number = number;
    for (Keyword k : kws) { c.AddKeyword(k); }
    Permanent p;
    p.card = c;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

Permanent* P9Find(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int P9Destroy(GameState& s, const std::vector<int>& numbers, bool may_regenerate = true)
{
    std::vector<DestroyedTogether> gone;
    std::vector<Permanent> unearth_left;
    const int n = DestroyRemoveTogether(s, numbers, "P9 test", gone, unearth_left, /*sba=*/false, may_regenerate);
    DestroyFireTogether(s, s.active_player_index, gone, unearth_left);
    return n;
}

constexpr std::uint8_t kP9Rule = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::Rule);

CombatDamageResult P9Combat(GameState& s, const std::vector<int>& atk_idx, const std::vector<std::vector<int>>& blocks)
{
    ctrlblock::Plan plan;
    plan.by_atk = blocks;
    ctrlblock::ForcePlanForTest(&plan);
    const CombatDamageResult r = ResolveCombatDamage(s, atk_idx, 0, false);
    ctrlblock::ForcePlanForTest(nullptr);
    return r;
}

}  // namespace

TEST_CASE("P9 shield: GrantRegenShield stacks (saturating at 3) and reports a gone target")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 0);
    CHECK(P9Find(s, 101)->RegenShields() == 0);
    CHECK(GrantRegenShield(s, 101));
    CHECK(P9Find(s, 101)->RegenShields() == 1);
    CHECK(GrantRegenShield(s, 101));
    CHECK(GrantRegenShield(s, 101));
    CHECK(GrantRegenShield(s, 101));
    CHECK(P9Find(s, 101)->RegenShields() == 3);
    CHECK_FALSE(GrantRegenShield(s, 999));   // not on the battlefield: the ability does nothing (CR 608.2b)
}

TEST_CASE("P9 shield: a destroy is replaced -- tapped, damage removed, kept; the next destroy kills (CR 701.15a)")
{
    GameState s = P9Fresh();
    P9Creature(s, "their bear", 2, 2, 201, 1);   // the NON-active player's creature: shields are for both players
    P9Find(s, 201)->damage = 1;
    REQUIRE(GrantRegenShield(s, 201));
    CHECK(P9Destroy(s, { 201 }) == 0);
    Permanent* q = P9Find(s, 201);
    REQUIRE(q != nullptr);
    CHECK(q->tapped);
    CHECK(q->damage == 0);
    CHECK(q->RegenShields() == 0);
    CHECK(P9Destroy(s, { 201 }) == 1);   // no shield left
    CHECK(P9Find(s, 201) == nullptr);
}

TEST_CASE("P9 shield: \"can't be regenerated\" skips it; indestructible saves without using it (CR 701.15c, 702.12b)")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 0);
    P9Creature(s, "wall", 0, 4, 102, 0, { Keyword::Indestructible });
    REQUIRE(GrantRegenShield(s, 101));
    REQUIRE(GrantRegenShield(s, 102));
    {
        GameState t = s;
        CHECK(P9Destroy(t, { 101, 102 }, /*may_regenerate=*/false) == 1);   // Wrath of God
        CHECK(P9Find(t, 101) == nullptr);
        REQUIRE(P9Find(t, 102) != nullptr);
        CHECK(P9Find(t, 102)->RegenShields() == 1);   // indestructible: not destroyed, so no shield used
        CHECK_FALSE(P9Find(t, 102)->tapped);
    }
    {
        GameState t = s;
        CantBeRegeneratedScope nr(true);
        CHECK(RegenerationBlocked());
        CHECK_FALSE(RegenShieldUp(*P9Find(t, 101)));
        CHECK_FALSE(SurvivesDestroy(t, *P9Find(t, 101)));
    }
    CHECK_FALSE(RegenerationBlocked());   // the scope ended
    CHECK(SurvivesDestroyPredict(s, *P9Find(s, 101)));
    CHECK(P9Find(s, 101)->RegenShields() == 1);   // the prediction used nothing
}

TEST_CASE("P9 shield: a lethal-damage death uses it; a toughness-0 death does not (CR 704.5g / 704.5f)")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 1);
    P9Creature(s, "shrunk", 1, 1, 102, 1);
    REQUIRE(GrantRegenShield(s, 101));
    REQUIRE(GrantRegenShield(s, 102));
    P9Find(s, 101)->damage = 3;
    P9Find(s, 102)->temp_tough_bonus = -1;   // toughness 0
    // the prediction: lethal damage with a shield survives, toughness 0 does not
    CHECK_FALSE(CounterPingSbaDead(*P9Find(s, 101), s));
    CHECK(CounterPingSbaDead(*P9Find(s, 102), s));
    CHECK(CounterPingSbaLethal(*P9Find(s, 101), s));   // the raw SBA still reads it as lethal
    CHECK(SbaKillDeadCreatures(s, "P9 test") == 1);
    Permanent* q = P9Find(s, 101);
    REQUIRE(q != nullptr);
    CHECK(q->damage == 0);
    CHECK(q->tapped);
    CHECK(q->RegenShields() == 0);
    CHECK(P9Find(s, 102) == nullptr);
}

TEST_CASE("P9 shield: a targeted destroy (Ravenous Chupacabra's ETB) is replaced")
{
    GameState s = P9Fresh();
    P9Creature(s, "their 3/3", 3, 3, 201, 1);
    REQUIRE(GrantRegenShield(s, 201));
    DestroyLargestOppCreature(s, 0);
    REQUIRE(P9Find(s, 201) != nullptr);
    CHECK(P9Find(s, 201)->tapped);
    DestroyLargestOppCreature(s, 0);
    CHECK(P9Find(s, 201) == nullptr);
}

TEST_CASE("P9 shield: a duel Destroy that crossed from the other side is never regenerated again")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 0);
    REQUIRE(GrantRegenShield(s, 101));
    CHECK(ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Destroy, { 101 }) == 1);
    CHECK(P9Find(s, 101) == nullptr);
}

TEST_CASE("P9 combat: a blocker regenerated in the first-strike step leaves combat and deals no regular damage")
{
    GameState s = P9Fresh(kP9Rule);
    const int a = P9Creature(s, "3/3 first strike", 3, 3, 101, 0, { Keyword::FirstStrike });
    P9Creature(s, "2/2", 2, 2, 201, 1);
    REQUIRE(GrantRegenShield(s, 201));   // the DEFENDER's shield
    P9Combat(s, { a }, { { 201 } });
    REQUIRE(P9Find(s, 201) != nullptr);
    CHECK(P9Find(s, 201)->tapped);
    CHECK(P9Find(s, 201)->damage == 0);
    REQUIRE(P9Find(s, 101) != nullptr);
    CHECK(P9Find(s, 101)->damage == 0);   // removed from combat: its regular-step damage is never dealt
}

TEST_CASE("P9 combat: an attacker regenerated in the first-strike step deals no regular damage")
{
    GameState s = P9Fresh(kP9Rule);
    const int a = P9Creature(s, "2/2", 2, 2, 101, 0);
    P9Find(s, 101)->entered_this_turn = false;
    P9Creature(s, "3/3 first strike", 3, 3, 201, 1, { Keyword::FirstStrike });
    REQUIRE(GrantRegenShield(s, 101));
    P9Combat(s, { a }, { { 201 } });
    REQUIRE(P9Find(s, 101) != nullptr);
    CHECK(P9Find(s, 101)->damage == 0);
    REQUIRE(P9Find(s, 201) != nullptr);
    CHECK(P9Find(s, 201)->damage == 0);
}

TEST_CASE("P9 combat: an existing shield is used before a regeneration is bought (no mana spent)")
{
    GameState s = P9Fresh(kP9Rule);
    const int a = P9Creature(s, "2/2", 2, 2, 101, 0);
    P9Find(s, 101)->entered_this_turn = false;
    P9Creature(s, "4/4", 4, 4, 201, 1);
    REQUIRE(GrantRegenShield(s, 101));
    CHECK(ctrlblock::SurvivesCombatDeath(s, *P9Find(s, 101)));
    P9Combat(s, { a }, { { 201 } });
    REQUIRE(P9Find(s, 101) != nullptr);
    CHECK(P9Find(s, 101)->RegenShields() == 0);
}

TEST_CASE("P9 keys: a shield distinguishes two otherwise identical boards (fold keys are shield-aware)")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 0);
    const std::string before = RemovalSelfTargetFoldKey(s, *P9Find(s, 101));
    REQUIRE(GrantRegenShield(s, 101));
    CHECK(RemovalSelfTargetFoldKey(s, *P9Find(s, 101)) != before);
}

TEST_CASE("P9 E17: Kami of False Hope's prevention yields to \"damage can't be prevented\" (Skullcrack; CR 615.12)")
{
    GameState s = P9Fresh();
    const int a = P9Creature(s, "3/3", 3, 3, 101, 0);
    P9Find(s, 101)->entered_this_turn = false;
    s.combat_damage_prevented_this_turn = true;   // a Kami was sacrificed this turn
    {
        GameState t = s;
        const int life = t.players[1].life;
        CHECK(CombatDamagePreventedNow(t));
        CHECK(ResolveCombatDamage(t, { a }, 0, false).total_damage == 0);
        CHECK(t.players[1].life == life);
    }
    {
        GameState t = s;
        t.damage_cant_be_prevented_this_turn = true;   // Skullcrack resolved this turn
        const int life = t.players[1].life;
        CHECK_FALSE(CombatDamagePreventedNow(t));
        CHECK(ResolveCombatDamage(t, { a }, 0, false).total_damage == 3);
        CHECK(t.players[1].life == life - 3);
    }
}
