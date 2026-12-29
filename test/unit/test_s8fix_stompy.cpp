// S8FIX-STOMPY (set8 duel review, logs/duel/set8-review/MBurn-Stompy.md; record logs/duel/s8fix-stompy.md):
//   1. the race clock horizon of the defender's leaf (duel::LeafClockHorizon, MTG_DUEL_LEAF_CLOCK_HORIZON, DEFAULT 0 =
//      off), S8__Stompy__MBurn__00 / S8__MBurn__Stompy__00 seq 22: Fyndhorn Elves chump-blocked a Bolt-pumped 2/3
//      Monastery Swiftspear to save 2 life at 16-17 because "dead in 16 turns" beat "dead in 15"; and the same leaf
//      refusing Merfolk's blocks against Midrange Burn (MBurn-Merfolk.md finding 1);
//   2. the end-step tutor's resolution choice is an index into a list that must not depend on the library's order
//      (opresp::OrderFreeTutorNames), S8__MBurn__Stompy__00 seq 24: Worldly Tutor took Elvish Archdruid over Priest.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void LoadS8s()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Permanent& RealS8s(GameState& s, const std::string& name, int number, int controller)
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

// S8__Stompy__MBurn__00 r2 (Burn's T2), after combat damage, in the ATTACKER's (Burn's) state: Burn's main-1 Bolt made
// Monastery Swiftspear a 2/3 (one prowess trigger) and it attacked; Stompy (player 1, at 16 before combat) either
// chump-blocked with its only mana creature, Fyndhorn Elves (16 life, the elf dead, Swiftspear marked with 1 damage), or
// took 2 (14 life, the elf alive). `life` overrides Stompy's life before combat (the short-race control below).
GameState Seq22(bool blocked, int life = 16)
{
    LoadS8s();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    s.players[0].life = 20;
    s.players[1].life = blocked ? life : life - 2;
    Permanent& sw = RealS8s(s, "Monastery Swiftspear", 10, 0);
    sw.temp_power_bonus = 1;
    sw.temp_tough_bonus = 1;
    sw.tapped = true;
    if (blocked) { sw.damage = 1; }
    else { RealS8s(s, "Fyndhorn Elves", 29, 1); }
    return s;
}

struct HorizonPin
{
    int saved = duel::t_leaf_clock_horizon;
    explicit HorizonPin(int n) { duel::t_leaf_clock_horizon = n; }
    ~HorizonPin() { duel::t_leaf_clock_horizon = saved; }
};
}  // namespace

TEST_CASE("S8 stompy 1: seq 22 -- the chump wins only on a one-turn difference fifteen turns out")
{
    const GenericProvider generic;
    const HorizonPin off(0);
    const duel::LeafScore blk = duel::DefenderLeaf(Seq22(true), &generic);
    const duel::LeafScore nob = duel::DefenderLeaf(Seq22(false), &generic);
    // THE MECHANISM (set8's [duel-block] ... chosen=1 tier=1 clock=16): Swiftspear races at its end-of-turn power 1.
    // Block: 16 life, nothing to block with -> dead in 16. No block: 14 life, the elf chumps once -> dead in 15. The elf
    // never races (Swiftspear's 2 toughness walls it): tier 1 both ways, and the clock decides before the board.
    CHECK(blk.tier == 1);
    CHECK(nob.tier == 1);
    CHECK(blk.clock == 16);
    CHECK(nob.clock == 15);
    CHECK(nob < blk);
    // The board alone favours keeping the elf (2 of material against a Swiftspear that is 1 damage smaller).
    CHECK(blk.board < nob.board);
}

TEST_CASE("S8 stompy 1: with a race clock horizon both clocks read past it and the board keeps the elf")
{
    const GenericProvider generic;
    const HorizonPin six(6);
    REQUIRE(duel::LeafClockHorizon() == 6);
    const duel::LeafScore blk = duel::DefenderLeaf(Seq22(true), &generic);
    const duel::LeafScore nob = duel::DefenderLeaf(Seq22(false), &generic);
    CHECK(blk.tier == nob.tier);
    CHECK(blk.clock == 7);
    CHECK(nob.clock == 7);
    CHECK(blk.clock2 == nob.clock2);
    CHECK(blk < nob);
    // Without the defender's provider (fetch timing, pitch, gifts, the forecast leaf) the horizon is never read.
    CHECK(duel::DefenderLeaf(Seq22(false)) < duel::DefenderLeaf(Seq22(true)));
}

TEST_CASE("S8 stompy 1: a race inside the horizon is unchanged -- at 5 life the 2 life still buy the chump")
{
    const GenericProvider generic;
    const HorizonPin six(6);
    const duel::LeafScore blk = duel::DefenderLeaf(Seq22(true, 5), &generic);   // 5 life: dead in 5
    const duel::LeafScore nob = duel::DefenderLeaf(Seq22(false, 5), &generic);  // 3 life + one chump: dead in 4
    CHECK(blk.clock == 5);
    CHECK(nob.clock == 4);
    CHECK(nob < blk);
}

TEST_CASE("S8 stompy 1: a winning race past the horizon flattens to the losing tier on both sides")
{
    // Our 1/1 elf races an empty board at 20 (dead in 20 of our turns) while their nothing never kills us: the old tier 2
    // (winning, clock -20) and, with the horizon, tier 1 at the capped clocks -- the same as any race nobody finishes.
    const GenericProvider generic;
    LoadS8s();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    RealS8s(s, "Fyndhorn Elves", 29, 1);
    {
        const HorizonPin off(0);
        const duel::LeafScore q = duel::DefenderLeaf(s, &generic);
        CHECK(q.tier == 2);
        CHECK(q.clock == -20);
    }
    {
        const HorizonPin six(6);
        const duel::LeafScore q = duel::DefenderLeaf(s, &generic);
        CHECK(q.tier == 1);
        CHECK(q.clock == 7);
        CHECK(q.clock2 == -7);
    }
}

// ---- The same leaf in the opposite direction: Merfolk refused good blocks against Midrange Burn (logs/duel/set8-review/
// MBurn-Merfolk.md finding 1). Vanilla bodies with the logged power/toughness (lords already applied).
namespace
{
Permanent& BodyS8s(GameState& s, const std::string& name, int number, int controller, int power, int toughness)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// S8__Merfolk__MBurn__02 r4 seq 55, in Burn's (the attacker's) state after combat damage: Grim Lavamancer 1/1 attacked
// (Burn tapped out), Chandra's Incinerator 6/6 stayed home; Merfolk (player 1, at 9) had a Vialed Tide Shaper 1/1 and a
// tapped Tide Shaper 1/1. Block: the two 1/1s trade (Merfolk 9, one Shaper left). No block: Merfolk 8, both Shapers.
GameState Seq55(bool blocked)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.players[0].life = 16;
    s.players[1].life = blocked ? 9 : 8;
    BodyS8s(s, "Incinerator", 40, 0, 6, 6);
    if (!blocked) { BodyS8s(s, "Lavamancer", 41, 0, 1, 1).tapped = true; }
    BodyS8s(s, "Tide Shaper", 1, 1, 1, 1).tapped = true;
    if (!blocked) { BodyS8s(s, "Tide Shaper 2", 2, 1, 1, 1); }
    return s;
}

// S8__Merfolk__MBurn__00 r5 seq 53, in Burn's state after combat damage: Incinerator 6/6 trample attacked into Merfolk at
// 14 with Silvergill Adept 4/3 and two Vodalian Hexcatchers 2/2 (lords applied); Burn at 17 holds three cards. Double block
// (Silvergill + Hexcatcher): Incinerator dies, so do both blockers, 1 tramples over (Merfolk 13, a 1/1 Hexcatcher left).
// No block: Merfolk 8, all three alive, Incinerator alive.
GameState Seq53(bool blocked)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 17;
    s.players[1].life = blocked ? 13 : 8;
    for (int k = 0; k < 3; ++k) { s.players[0].hand.push_back(Card{}); }
    if (blocked) { BodyS8s(s, "Hexcatcher", 2, 1, 1, 1); }
    else
    {
        BodyS8s(s, "Incinerator", 40, 0, 6, 6).tapped = true;
        BodyS8s(s, "Silvergill", 1, 1, 4, 3);
        BodyS8s(s, "Hexcatcher", 2, 1, 2, 2);
        BodyS8s(s, "Hexcatcher 2", 3, 1, 2, 2);
    }
    return s;
}

struct BurnPin
{
    duel::LeafBurn burn;
    const duel::LeafBurn* saved = duel::t_leaf_burn;
    explicit BurnPin(int atk) : burn{ atk, 0 } { duel::t_leaf_burn = &burn; }
    ~BurnPin() { duel::t_leaf_burn = saved; }
};
}  // namespace

TEST_CASE("S8 stompy 1 (Merfolk seq 55): the trade loses only on a 17-turn race clock; the horizon lets life decide")
{
    const GenericProvider generic;
    {
        const HorizonPin off(0);
        const duel::LeafScore blk = duel::DefenderLeaf(Seq55(true), &generic);
        const duel::LeafScore nob = duel::DefenderLeaf(Seq55(false), &generic);
        // Both die in 3 (the 6/6 eats a chump a turn), so clock ties. clock2 = -(my turns to kill): two 1/1s get one
        // through the Incinerator once the Lavamancer has chumped (16 life: 17 turns); one 1/1 never does (kInf).
        CHECK(blk.tier == 1);
        CHECK(nob.tier == 1);
        CHECK(blk.clock == 3);
        CHECK(nob.clock == 3);
        CHECK(nob.clock2 == -17);
        CHECK(blk.clock2 == -1000);
        CHECK(blk < nob);   // set8: no block
    }
    {
        const HorizonPin six(6);
        const duel::LeafScore blk = duel::DefenderLeaf(Seq55(true), &generic);
        const duel::LeafScore nob = duel::DefenderLeaf(Seq55(false), &generic);
        CHECK(blk.clock2 == nob.clock2);
        CHECK(blk.board == nob.board);   // a 1/1 for a 1/1
        CHECK(nob < blk);                // the life decides: 9 against 8
    }
}

TEST_CASE("S8 stompy 1 (Merfolk seq 53): the killing double block needs the burn race, not the horizon")
{
    const GenericProvider generic;
    {
        const HorizonPin off(0);
        const duel::LeafScore blk = duel::DefenderLeaf(Seq53(true), &generic);
        const duel::LeafScore nob = duel::DefenderLeaf(Seq53(false), &generic);
        // No block: Merfolk kills in 5 (the 6/6 walls the Silvergill) and dies in 5, first to attack: tier 2, clock -5.
        // Block: kills in 17, never dies: tier 2, clock -17. The faster "win" is kept.
        CHECK(nob.tier == 2);
        CHECK(nob.clock == -5);
        CHECK(blk.tier == 2);
        CHECK(blk.clock == -17);
        CHECK(blk < nob);
    }
    {
        const HorizonPin six(6);   // the horizon alone: the block's race is past it (tier 1 at 7), still no block
        CHECK(duel::DefenderLeaf(Seq53(true), &generic) < duel::DefenderLeaf(Seq53(false), &generic));
    }
    for (int n : { 0, 6 })
    {
        // MTG_DUEL_LEAF_BURN's race (any positive per-card rate shows the shape; 150 = 1.5 damage a card): Burn's three
        // cards and its draws take the no-block 8 life in 3 turns, before Merfolk's 5; the block's 13 last 6.
        const HorizonPin pin(n);
        const BurnPin burn(150);
        const duel::LeafScore blk = duel::DefenderLeaf(Seq53(true), &generic);
        const duel::LeafScore nob = duel::DefenderLeaf(Seq53(false), &generic);
        CHECK(nob.tier == 1);
        CHECK(nob.clock == 3);
        CHECK(blk.tier == 1);
        CHECK(blk.clock == 6);
        CHECK(nob < blk);
    }
}

TEST_CASE("S8 stompy 1: the burn race and the horizon together keep the elf at seq 22")
{
    const GenericProvider generic;
    const HorizonPin six(6);
    const BurnPin burn(150);
    // Burn holds four cards after the main-1 Bolt; the chump and the no-block lines both die in 4 under the burn race, and
    // the board keeps the elf.
    GameState b = Seq22(true), n = Seq22(false);
    for (int k = 0; k < 4; ++k) { b.players[0].hand.push_back(Card{}); n.players[0].hand.push_back(Card{}); }
    const duel::LeafScore blk = duel::DefenderLeaf(b, &generic);
    const duel::LeafScore nob = duel::DefenderLeaf(n, &generic);
    CHECK(blk.clock == nob.clock);
    CHECK(blk < nob);
}

// ---- Item 2: the tutor names of a resolution choice ----
namespace
{
GameState TutorState(const std::vector<std::string>& lib, const DecisionProvider& prov)
{
    LoadS8s();
    GameState s;
    s.active_player_index = 1;
    s.turn_number = 2;
    s.m_provider = &prov;
    for (int k = 0; k < 3; ++k) { RealS8s(s, "Forest", 100 + k, 0); }   // three sources: not "starving"
    int n = 200;
    for (const std::string& name : lib)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
        Card c = d->card;
        c.m_number = n++;
        s.players[0].library.push_back(c);
    }
    return s;
}
}  // namespace

TEST_CASE("S8 stompy 2: Stompy's Worldly Tutor list follows the library order; the order-free list does not")
{
    const StompyProvider stompy;
    const CardDefinition* wt = CardDatabase::Instance().Lookup("Worldly Tutor");
    LoadS8s();
    REQUIRE(wt != nullptr);
    REQUIRE(wt->params.tutor_to_top);
    const GameState a = TutorState({ "Elvish Archdruid", "Forest", "Priest of Titania", "Craterhoof Behemoth" }, stompy);
    const GameState b = TutorState({ "Priest of Titania", "Craterhoof Behemoth", "Forest", "Elvish Archdruid" }, stompy);
    // THE DEFECT: the provider appends its scaled dorks in library order, so the same index names a different card in two
    // determinisations of one library (NcBlind re-samples it per forecast before the choice is applied).
    const std::vector<std::string> ra = RankedTutorCandidates(stompy, a, 0, wt->params);
    const std::vector<std::string> rb = RankedTutorCandidates(stompy, b, 0, wt->params);
    REQUIRE(ra.size() == rb.size());
    CHECK(ra != rb);
    // THE FIX: one list for one library CONTENT, with the provider's ranking kept (the threat first).
    const std::vector<std::string> oa = opresp::OrderFreeTutorNames(a, 0, wt->params);
    const std::vector<std::string> ob = opresp::OrderFreeTutorNames(b, 0, wt->params);
    CHECK(oa == ob);
    REQUIRE(!oa.empty());
    CHECK(oa.front() == ra.front());
    CHECK(std::find(oa.begin(), oa.end(), "Priest of Titania") != oa.end());
    CHECK(std::find(oa.begin(), oa.end(), "Elvish Archdruid") != oa.end());
    // The state it reads is a copy: the real library keeps its order.
    CHECK(a.players[0].library[0].m_name.str() == "Elvish Archdruid");
}
