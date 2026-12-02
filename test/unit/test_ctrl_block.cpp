// BLOCKING in control-mode replays (ai/Blocking.h; docs/design/control-scoring-mode.md 5.6.1). Each case is one rule
// from the mtg-rules skill (CR 509-510, 702.2 / 702.15 / 702.19 / 702.111), driven through the SHARED combat core
// (ResolveCombatDamage, both worlds) with a forced block declaration.
#include <doctest/doctest.h>
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include <initializer_list>
#include <string>
#include <vector>

namespace {

void CbLoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState CbFresh(std::uint8_t ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None))
{
    CbLoadDb();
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
int CbCreature(GameState& s, const std::string& name, int pw, int tg, int number, int controller,
               std::initializer_list<Keyword> kws = {})
{
    Card c;
    c.m_name = "CB " + name;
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

int CbReal(GameState& s, const std::string& name, int number, int controller)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const Permanent* CbFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

// Run one combat with the given attackers (battlefield indices) and a forced declaration (blocker numbers per attacker).
CombatDamageResult CbCombat(GameState& s, const std::vector<int>& atk_idx, const std::vector<std::vector<int>>& blocks)
{
    ctrlblock::Plan plan;
    plan.by_atk = blocks;
    ctrlblock::ForcePlanForTest(&plan);
    const CombatDamageResult r = ResolveCombatDamage(s, atk_idx, 0, false);
    ctrlblock::ForcePlanForTest(nullptr);
    return r;
}

}  // namespace

TEST_CASE("ctrl_block: off (0) never blocks, whatever is forced (Q11: goldfish games are blocker-free)")
{
    GameState s = CbFresh(0);
    const int a = CbCreature(s, "attacker", 3, 3, 101, 0);
    CbCreature(s, "wall", 0, 5, 201, 1);
    const int life = s.players[1].life;
    const CombatDamageResult r = CbCombat(s, { a }, { { 201 } });
    CHECK(r.total_damage == 3);
    CHECK(s.players[1].life == life - 3);
    CHECK(CbFind(s, 201)->damage == 0);
}

TEST_CASE("ctrl_block: a blocked attacker deals its damage to the blocker, none to the player (CR 510.1)")
{
    GameState s = CbFresh();
    const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
    CbCreature(s, "2/2", 2, 2, 201, 1);
    const int life = s.players[1].life;
    const CombatDamageResult r = CbCombat(s, { a }, { { 201 } });
    CHECK(r.total_damage == 0);
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 201) == nullptr);              // 3 damage on a 2/2: dies (SBA)
    REQUIRE(CbFind(s, 101) != nullptr);
    CHECK(CbFind(s, 101)->damage == 2);            // the blocker's damage on the attacker
    CHECK(s.players[0].graveyard.empty());
    CHECK(s.players[1].graveyard.size() == 1);     // into its OWNER's graveyard
}

TEST_CASE("ctrl_block: an even trade kills both; an unblocked attacker still connects")
{
    GameState s = CbFresh();
    const int a1 = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    const int a2 = CbCreature(s, "4/4 b", 4, 4, 102, 0);
    CbCreature(s, "2/2 blk", 2, 2, 201, 1);
    const int life = s.players[1].life;
    const CombatDamageResult r = CbCombat(s, { a1, a2 }, { { 201 }, {} });
    CHECK(r.total_damage == 4);
    CHECK(s.players[1].life == life - 4);
    CHECK(CbFind(s, 101) == nullptr);
    CHECK(CbFind(s, 201) == nullptr);
    CHECK(CbFind(s, 102) != nullptr);
}

TEST_CASE("ctrl_block: flying needs flying or reach; each blocker blocks one attacker (CR 509.1a, 702.9b)")
{
    GameState s = CbFresh();
    const int flyer = CbCreature(s, "flyer", 2, 2, 101, 0, { Keyword::Flying });
    const int ground = CbCreature(s, "ground", 2, 2, 102, 0);
    CbCreature(s, "plain", 1, 4, 201, 1);
    CbCreature(s, "reach", 1, 4, 202, 1, { Keyword::Reach });
    CbCreature(s, "bird", 1, 1, 203, 1, { Keyword::Flying });
    const Permanent& F = s.battlefield[static_cast<std::size_t>(flyer)];
    CHECK_FALSE(ctrlblock::CanBlock(s, *CbFind(s, 201), F));
    CHECK(ctrlblock::CanBlock(s, *CbFind(s, 202), F));
    CHECK(ctrlblock::CanBlock(s, *CbFind(s, 203), F));
    CHECK(ctrlblock::CanBlock(s, *CbFind(s, 203), s.battlefield[static_cast<std::size_t>(ground)]));   // a flyer blocks anything
    ctrlblock::Plan bad;
    bad.by_atk = { { 201 }, {} };
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, { flyer, ground }, bad));
    ctrlblock::Plan twice;
    twice.by_atk = { { 202 }, { 202 } };                       // one creature blocking two attackers
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, { flyer, ground }, twice));
    ctrlblock::Plan ok;
    ok.by_atk = { { 202, 203 }, { 201 } };                     // two blockers on one attacker is fine
    CHECK(ctrlblock::LegalDeclaration(s, { flyer, ground }, ok));
    // A tapped creature cannot block.
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 201) { p.tapped = true; } }
    CHECK_FALSE(ctrlblock::CanBlock(s, *CbFind(s, 201), s.battlefield[static_cast<std::size_t>(ground)]));
}

TEST_CASE("ctrl_block: menace needs two or more blockers, checked on the whole declaration (CR 702.111b)")
{
    GameState s = CbFresh();
    const int m = CbCreature(s, "menace", 3, 3, 101, 0, { Keyword::Menace });
    CbCreature(s, "x", 1, 1, 201, 1);
    CbCreature(s, "y", 1, 1, 202, 1);
    ctrlblock::Plan one;
    one.by_atk = { { 201 } };
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, { m }, one));
    const int life = s.players[1].life;
    // Two 1/1s: the attacker divides 3 freely (no damage assignment order, CR 510.1c) and kills both.
    const CombatDamageResult r = CbCombat(s, { m }, { { 201, 202 } });
    CHECK(r.total_damage == 0);
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 201) == nullptr);
    CHECK(CbFind(s, 202) == nullptr);
    REQUIRE(CbFind(s, 101) != nullptr);
    CHECK(CbFind(s, 101)->damage == 2);
}

TEST_CASE("ctrl_block: trample assigns lethal first, the rest to the player; deathtouch makes 1 lethal (CR 702.19b, 702.2c)")
{
    {
        GameState s = CbFresh();
        const int t = CbCreature(s, "trampler", 5, 5, 101, 0, { Keyword::Trample });
        CbCreature(s, "2/2", 2, 2, 201, 1);
        const int life = s.players[1].life;
        const CombatDamageResult r = CbCombat(s, { t }, { { 201 } });
        CHECK(r.total_damage == 3);
        CHECK(s.players[1].life == life - 3);
        CHECK(CbFind(s, 201) == nullptr);
    }
    {
        GameState s = CbFresh();
        const int t = CbCreature(s, "dt trampler", 5, 5, 101, 0, { Keyword::Trample, Keyword::Deathtouch });
        CbCreature(s, "4/4", 4, 4, 201, 1);
        const int life = s.players[1].life;
        const CombatDamageResult r = CbCombat(s, { t }, { { 201 } });
        CHECK(r.total_damage == 4);                 // 1 to the 4/4 is lethal with deathtouch
        CHECK(s.players[1].life == life - 4);
        CHECK(CbFind(s, 201) == nullptr);
    }
    {
        // Without trample, a big attacker's excess stays on the blocker.
        GameState s = CbFresh();
        const int a = CbCreature(s, "big", 6, 6, 101, 0);
        CbCreature(s, "1/1", 1, 1, 201, 1);
        const int life = s.players[1].life;
        CbCombat(s, { a }, { { 201 } });
        CHECK(s.players[1].life == life);
    }
}

TEST_CASE("ctrl_block: a blocked creature whose blockers are gone deals no damage unless it has trample (CR 509.1h)")
{
    GameState s = CbFresh();
    const int a = CbCreature(s, "plain", 4, 4, 101, 0);
    const int t = CbCreature(s, "trampler", 4, 4, 102, 0, { Keyword::Trample });
    const ctrlblock::Split sa = ctrlblock::AssignAttackerDamage(s, s.battlefield[static_cast<std::size_t>(a)], 4, true, {});
    CHECK(sa.to_player == 0);
    CHECK(sa.Total() == 0);
    const ctrlblock::Split st = ctrlblock::AssignAttackerDamage(s, s.battlefield[static_cast<std::size_t>(t)], 4, true, {});
    CHECK(st.to_player == 4);
    const ctrlblock::Split su = ctrlblock::AssignAttackerDamage(s, s.battlefield[static_cast<std::size_t>(a)], 4, false, {});
    CHECK(su.to_player == 4);
}

TEST_CASE("ctrl_block: a first-striking blocker kills first and takes no damage back (CR 510.4)")
{
    GameState s = CbFresh();
    const int a = CbCreature(s, "3/2", 3, 2, 101, 0);
    CbCreature(s, "fs 2/1", 2, 1, 201, 1, { Keyword::FirstStrike });
    const int life = s.players[1].life;
    CbCombat(s, { a }, { { 201 } });
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 101) == nullptr);              // died in the first-strike step
    REQUIRE(CbFind(s, 201) != nullptr);            // so it dealt nothing in the regular step
    CHECK(CbFind(s, 201)->damage == 0);
}

TEST_CASE("ctrl_block: double strike deals damage in both steps; the blocker strikes back in the regular step")
{
    GameState s = CbFresh();
    const int a = CbCreature(s, "ds 2/2", 2, 2, 101, 0, { Keyword::DoubleStrike });
    CbCreature(s, "3/3", 3, 3, 201, 1);
    const int life = s.players[1].life;
    CbCombat(s, { a }, { { 201 } });
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 201) == nullptr);              // 2 + 2 on a 3/3
    CHECK(CbFind(s, 101) == nullptr);              // the 3/3 survived the first step and dealt 3
}

TEST_CASE("ctrl_block: lifelink counts damage to creatures; a blocker's lifelink gains the defender life (CR 702.15b)")
{
    {
        GameState s = CbFresh();
        const int a = CbCreature(s, "ll 3/3", 3, 3, 101, 0, { Keyword::Lifelink });
        CbCreature(s, "1/1", 1, 1, 201, 1);
        const int own = s.players[0].life;
        CbCombat(s, { a }, { { 201 } });
        CHECK(s.players[0].life == own + 3);       // all 3 dealt to the blocker
    }
    {
        GameState s = CbFresh();
        const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
        CbCreature(s, "ll 2/2", 2, 2, 201, 1, { Keyword::Lifelink });
        const int opp = s.players[1].life;
        CbCombat(s, { a }, { { 201 } });
        CHECK(s.players[1].life == opp + 2);
    }
}

TEST_CASE("ctrl_block: deathtouch destroys, but not an indestructible creature (CR 702.2b, 702.12b)")
{
    {
        GameState s = CbFresh();
        const int a = CbCreature(s, "dt 1/1", 1, 1, 101, 0, { Keyword::Deathtouch });
        CbCreature(s, "5/5", 5, 5, 201, 1);
        CbCombat(s, { a }, { { 201 } });
        CHECK(CbFind(s, 201) == nullptr);
        CHECK(CbFind(s, 101) == nullptr);
    }
    {
        GameState s = CbFresh();
        const int a = CbCreature(s, "dt 1/1", 1, 1, 101, 0, { Keyword::Deathtouch });
        CbCreature(s, "indestructible 5/5", 5, 5, 201, 1, { Keyword::Indestructible });
        CbCombat(s, { a }, { { 201 } });
        CHECK(CbFind(s, 201) != nullptr);
    }
}

TEST_CASE("ctrl_block: a combat-damage-to-a-player trigger needs damage to the player (Maelstrom Archangel)")
{
    {
        GameState s = CbFresh();
        const int a = CbReal(s, "Maelstrom Archangel", 101, 0);
        CbCreature(s, "reach wall", 0, 8, 201, 1, { Keyword::Reach });
        CbCombat(s, { a }, { { 201 } });
        CHECK(s.free_casts_available == 0);
    }
    {
        GameState s = CbFresh();
        const int a = CbReal(s, "Maelstrom Archangel", 101, 0);
        CbCreature(s, "reach wall", 0, 8, 201, 1, { Keyword::Reach });
        CbCombat(s, { a }, { {} });
        CHECK(s.free_casts_available == 1);
    }
}

TEST_CASE("ctrl_block: landwalk and protection from everything are unblockable")
{
    GameState s = CbFresh();
    const int w = CbCreature(s, "islandwalker", 2, 2, 101, 0, { Keyword::Islandwalk });
    CbCreature(s, "blk", 1, 1, 201, 1);
    const Permanent& W = s.battlefield[static_cast<std::size_t>(w)];
    CHECK(ctrlblock::CanBlock(s, *CbFind(s, 201), W));          // the defender controls no Island
    CbReal(s, "Island", 301, 1);
    CHECK_FALSE(ctrlblock::CanBlock(s, *CbFind(s, 201), s.battlefield[static_cast<std::size_t>(w)]));
    const int pg = CbReal(s, "Progenitus", 102, 0);
    CHECK_FALSE(ctrlblock::CanBlock(s, *CbFind(s, 201), s.battlefield[static_cast<std::size_t>(pg)]));
}
