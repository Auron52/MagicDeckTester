// S8FIX-STOMPY (set8 duel review, logs/duel/set8-review/MBurn-Stompy.md; record logs/duel/s8fix-stompy.md):
//   1. the race clock horizon of the defender's leaf (duel::LeafClockHorizon, MTG_DUEL_LEAF_CLOCK_HORIZON, DEFAULT 0 =
//      off), S8__Stompy__MBurn__00 / S8__MBurn__Stompy__00 seq 22: Fyndhorn Elves chump-blocked a Bolt-pumped 2/3
//      Monastery Swiftspear to save 2 life at 16-17 because "dead in 16 turns" beat "dead in 15".
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>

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
