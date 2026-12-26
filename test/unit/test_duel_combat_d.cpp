// set6 review row D (duel-combat agent, 2026-12-26): the defender's race leaf (duel::DefenderLeaf / ChumpAwareTurns).
//   * MTG_DUEL_LEAF_MULTIBLOCK (default ON): each blocker may block one attacker per turn (not one blocker per turn), and
//     an attacker no creature of the other side can block (islandwalk vs an Island) is never blocked.
//   * MTG_DUEL_LEAF_BURN (default OFF, a USER-owned valuation): the attacker's public burn reach (hand count x per-card
//     face burn of its decklist) joins the race, so a chump can keep life out of burn range.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
void LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Permanent& Bod(GameState& s, int who, const std::string& name, int number, int power, int toughness,
               std::initializer_list<Keyword> kws = {})
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    for (Keyword k : kws) { p.card.AddKeyword(k); }
    p.def_absent = true;
    p.controller_index = who;
    p.owner_index = who;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

void IslandFor(GameState& s, int who, int number)
{
    Permanent p;
    p.card.m_name = "Island";
    p.card.RehashName();
    p.card.AddType(CardType::Land);
    p.card.m_subtypes.push_back("Island");
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = who;
    p.owner_index = who;
    s.battlefield.push_back(p);
}

GameState Base()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    s.active_player_index = 0;   // the attacker; DefenderLeaf scores player 1
    duel::PrepareDuelState(s);
    return s;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

struct ArmScope
{
    heurarm::Arm saved = heurarm::t_arm;
    ArmScope(heurarm::Slot a, int va, heurarm::Slot b, int vb)
    {
        heurarm::t_arm[static_cast<int>(a)] = static_cast<std::int8_t>(va);
        heurarm::t_arm[static_cast<int>(b)] = static_cast<std::int8_t>(vb);
    }
    ~ArmScope() { heurarm::t_arm = saved; }
};
}  // namespace

// Three 3/3 attackers into a defender at 5 life with two 1/1s. One chump a turn: 9 - 3 = 6 >= 5, dead next turn. Both
// 1/1s chump: 3 gets through, 2 left, dead the turn after.
TEST_CASE("duel leaf (set6 D3): every blocker can chump in the same turn")
{
    LoadCards();
    GameState s = Base();
    Bod(s, 0, "Atk", 1, 3, 3);
    Bod(s, 0, "Atk", 2, 3, 3);
    Bod(s, 0, "Atk", 3, 3, 3);
    Bod(s, 1, "Elf", 11, 1, 1);
    Bod(s, 1, "Elf", 12, 1, 1);
    s.players[1].life = 5;
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 0, heurarm::DUEL_LEAF_BURN, 0);
        const duel::LeafScore one = duel::DefenderLeaf(s);
        CHECK(one.tier == 1);
        CHECK(one.clock == 1);
    }
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 1, heurarm::DUEL_LEAF_BURN, 0);
        const duel::LeafScore all = duel::DefenderLeaf(s);
        CHECK(all.tier == 1);
        CHECK(all.clock == 2);
    }
}

// An islandwalker against a defender with an Island: the 5/5 cannot block it, so 3 a turn kills from 6 in two turns
// (the one-block race walled it with the 5/5 forever).
TEST_CASE("duel leaf (set6 D3): an attacker nothing can block is never blocked in the race")
{
    LoadCards();
    GameState s = Base();
    Bod(s, 0, "Walker", 1, 3, 3, { Keyword::Islandwalk });
    Bod(s, 1, "Wall", 11, 0, 5);
    IslandFor(s, 1, 12);
    s.players[1].life = 6;
    REQUIRE_FALSE(ctrlblock::CanBlock(s, s.battlefield[static_cast<std::size_t>(Find(s, 11))],
                                      s.battlefield[static_cast<std::size_t>(Find(s, 1))]));
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 0, heurarm::DUEL_LEAF_BURN, 0);
        CHECK(duel::DefenderLeaf(s).clock >= 1000);   // walled: never dies
    }
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 1, heurarm::DUEL_LEAF_BURN, 0);
        const duel::LeafScore r = duel::DefenderLeaf(s);
        CHECK(r.tier == 1);
        CHECK(r.clock == 2);
    }
}

// Successor fix: a 5/5 and a 1/1 into a defender at 11 with two 0/1s. Chumping BOTH attackers on turn 1 (eager)
// throws a blocker away on the 1/1: 0, 6, 6 -> dead on turn 3. One chump a turn on the 5/5: 1, 1, 6, 6 -> turn 4. The
// multi-block race chumps a second attacker only when the turn would otherwise be lethal, so it never dies sooner
// than the one-block race.
TEST_CASE("duel leaf (set6 D3): extra chumps only when the turn is lethal")
{
    LoadCards();
    GameState s = Base();
    Bod(s, 0, "Big", 1, 5, 5);
    Bod(s, 0, "Small", 2, 1, 1);
    Bod(s, 1, "Wall", 11, 0, 1);
    Bod(s, 1, "Wall", 12, 0, 1);
    s.players[1].life = 11;
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 0, heurarm::DUEL_LEAF_BURN, 0);
        CHECK(duel::DefenderLeaf(s).clock == 4);
    }
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 1, heurarm::DUEL_LEAF_BURN, 0);
        CHECK(duel::DefenderLeaf(s).clock == 4);
    }
}

// Successor fix: a creature TAPPED now (it attacked this turn) still blocks in the race's later turns, so the
// defender's own attackers are not "unblockable" against it. Defender: one 2/2; the attacker side at 4 life with a
// tapped 3/3 and a tapped 0/4. Untapped in the race, either stops the 2/2 forever (no defender win); read as
// unblockable the 2/2 would kill in two turns and the leaf would call it a race win.
TEST_CASE("duel leaf (set6 D3): a tapped creature still blocks in the race")
{
    LoadCards();
    GameState s = Base();
    Bod(s, 0, "Atk", 1, 3, 3).tapped = true;   // both attacked this turn
    Bod(s, 0, "Wall", 2, 0, 4).tapped = true;
    Bod(s, 1, "Bear", 11, 2, 2);
    s.players[0].life = 4;
    s.players[1].life = 20;
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 1, heurarm::DUEL_LEAF_BURN, 0);
        const duel::LeafScore r = duel::DefenderLeaf(s);
        CHECK(r.tier == 1);   // no race win for the defender: the wall blocks the bear every turn
    }
}

// CEN__Stompy__MBurn__00 r3 (shape): a 3/4 attacker (a prowess-pumped Swiftspear), the defender at 6 with three 1/1
// elves, the attacker holding one card from a deck with 1.2 face burn per card. Without burn the race ties (dead on
// turn 4 either way) and the board keeps the elf; with the burn reach, not blocking leaves 3 life and dies a turn sooner.
TEST_CASE("duel leaf (set6 D2): the attacker's burn reach makes the chump findable")
{
    LoadCards();
    auto make = [](GameState& s)
    {
        s = Base();
        Bod(s, 0, "Spear", 1, 3, 4);
        Bod(s, 1, "Elf", 11, 1, 1);
        Bod(s, 1, "Elf", 12, 1, 1);
        Bod(s, 1, "Elf", 13, 1, 1);
        s.players[1].life = 6;
        Card c; c.m_name = "Hidden"; c.RehashName(); c.m_number = 40;
        s.players[0].hand.push_back(c);
    };
    GameState s;
    make(s);
    const std::vector<int> atk{ Find(s, 1) };
    duel::BlockPrune bp{ nullptr, nullptr, nullptr };
    bp.atk_burn = 120;
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 1, heurarm::DUEL_LEAF_BURN, 0);
        const ctrlblock::Plan p = duel::SearchBlocks(s, atk, 0, 1, /*unlimited=*/true, nullptr, nullptr, &bp);
        REQUIRE(p.by_atk.size() == 1);
        CHECK(p.by_atk[0].empty());
    }
    make(s);
    {
        ArmScope arm(heurarm::DUEL_LEAF_MULTIBLOCK, 1, heurarm::DUEL_LEAF_BURN, 1);
        const ctrlblock::Plan p = duel::SearchBlocks(s, atk, 0, 1, /*unlimited=*/true, nullptr, nullptr, &bp);
        REQUIRE(p.by_atk.size() == 1);
        CHECK(p.by_atk[0].size() == 1);   // one elf chumps
    }
    CHECK(duel::t_leaf_burn == nullptr);   // restored after the search
}

TEST_CASE("duel leaf (set6 D2): BurnPerCard reads the decklist's face burn")
{
    LoadCards();
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Midrange Burn/Midrange Burn.cod"));
    const int b = duel::BurnPerCard(d.mainboard);
    // Bolt, Chain, Rift Bolt, Skewer 4x3 each, Searing Blaze 4x3 (landfall), Fireblast 2x4, Magma Jet 2x2 = 72 / 60.
    CHECK(b == 120);
    const Decklist m = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod"));
    CHECK(duel::BurnPerCard(m.mainboard) == 0);
}
