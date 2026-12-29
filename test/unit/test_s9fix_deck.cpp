// S9FIX-DECK (set9 duel review, logs/duel/set9-review/{EE-Merfolk,Merfolk-Stompy,MBurn-Stompy}.md; record
// logs/duel/s9fix-deck.md):
//   1. MTG_EE_TUTOR_FADING_WAVE (DEFAULT ON, a widening of the USER's EE tutor rule B): a Parallax Wave held only by
//      FADING Waves (0 fade counters, or 1 on our own turn; none in hand) no longer keeps a second Wave off the Grove /
//      Idyllic Tutor list (R13__Merfolk__EE__00 seq 73, S9__EE__Merfolk__02 seq 59);
//   2. MTG_DUEL_LEAF_MANA (DEFAULT OFF, a valuation): the race leaf's calm-board mana key -- with no pressure, a block
//      that trades away the defender's mana creatures loses to keeping them (S9__Merfolk__Stompy__02 seq 21).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& S9dDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card S9dCard(const std::string& name, int number)
{
    Card c = S9dDef(name).card;
    c.m_number = number;
    return c;
}

Permanent& S9dPut(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = S9dCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// ---- item 1 ----------------------------------------------------------------------------------------------------------
const char* const kEE    = "Enchanted Evening";
const char* const kOpal  = "Opalescence";
const char* const kWave  = "Parallax Wave";
const char* const kPres  = "Enchantress's Presence";
const char* const kGrove = "Sterling Grove";
const char* const kTutor = "Idyllic Tutor";

const Decklist& EeDeck()
{
    static const Decklist d = [] {
        Decklist k;
        int n = 1;
        for (const char* nm : { kEE, kOpal, kWave, kPres, kGrove, "Wild Growth", "Utopia Sprawl", "Exploration",
                                "Oblivion Ring", kTutor, "Forest", "Plains" })
        { k.mainboard.push_back(S9dCard(nm, n++)); }
        return k;
    }();
    return d;
}

// EE's main phase 1 (EE = player 0, its turn), 2 Forests + 2 Plains (4 mana, 2 white: rule B4 needs no mana Aura while a
// lock piece is fetchable), every enchantment in the library, one Parallax Wave on EE's battlefield with `counters`.
GameState EeBoard(int counters, int active = 0)
{
    GameState s;
    s.active_player_index = active;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = 1;
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    s.m_provider = &DetectDecisionProvider(EeDeck());
    GoldFishRunner::StampDeckTraits(s, EeDeck());
    int n = 500;
    for (const char* nm : { kEE, kOpal, kWave, kPres, kGrove, "Wild Growth", "Utopia Sprawl", "Exploration",
                            "Oblivion Ring", "Plains", "Forest" })
    { s.players[0].library.push_back(S9dCard(nm, n++)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(S9dCard("Plains", 100900 + k)); }
    S9dPut(s, "Forest", 10, 0);
    S9dPut(s, "Forest", 11, 0);
    S9dPut(s, "Plains", 30, 0);
    S9dPut(s, "Plains", 31, 0);
    S9dPut(s, kWave, 202, 0).fade_counters = counters;
    return s;
}

const CardParams& IdyllicPp() { return S9dDef(kTutor).params; }
const CardParams& GrovePp() { return *S9dDef(kGrove).activated_tutor; }

void CheckBothTutors(const GameState& s, const std::vector<std::string>& want)
{
    for (const CardParams* pp : { &GrovePp(), &IdyllicPp() })
    {
        INFO("tutor: " << std::string(pp == &GrovePp() ? "Sterling Grove" : "Idyllic Tutor"));
        CHECK(ResolveProvider(s).TutorCandidates(s, 0, *pp) == want);
    }
}

struct FadeArm
{
    heurarm::Arm saved = heurarm::t_arm;
    explicit FadeArm(int v) { heurarm::t_arm[heurarm::EE_TUTOR_FADING_WAVE] = static_cast<std::int8_t>(v); }
    ~FadeArm() { heurarm::t_arm = saved; }
};

// ---- item 2 ----------------------------------------------------------------------------------------------------------
// S9__Merfolk__Stompy__02 r2 (Merfolk's T2), after combat damage, in the ATTACKER's (Merfolk's) state, the dead removed:
// Merfolk (player 0) attacked with Kumena's Speaker #15 (2/2 beside Speaker #16); Stompy (player 1) at 17 with Elvish
// Archdruid and Fyndhorn Elves (2/2 under the Archdruid) either blocked with the Archdruid (both die: Stompy at 17 with a
// 1/1 Fyndhorn, Merfolk's lone Speaker a 1/1) or took 2 (15 life, both elves alive, two 2/2 Speakers).
GameState Seq21(bool blocked, int life = 17)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    s.players[0].life = 20;
    s.players[1].life = blocked ? life : life - 2;
    S9dPut(s, "Kumena's Speaker", 16, 0);
    S9dPut(s, "Fyndhorn Elves", 3, 1);
    if (!blocked)
    {
        S9dPut(s, "Kumena's Speaker", 15, 0).tapped = true;
        S9dPut(s, "Elvish Archdruid", 7, 1);
    }
    return s;
}

struct ManaScope
{
    bool saved = duel::t_leaf_mana;
    explicit ManaScope(bool on) { duel::t_leaf_mana = on; }
    ~ManaScope() { duel::t_leaf_mana = saved; }
};
}   // namespace

TEST_CASE("S9 deck 1: the fading-Wave widening is a heurarm slot, DEFAULT ON")
{
    CHECK(heurarm::SlotOf("MTG_EE_TUTOR_FADING_WAVE") == heurarm::EE_TUTOR_FADING_WAVE);
    CHECK(eeprune::FadingWaveTutorOn());
    FadeArm off(0);
    CHECK_FALSE(eeprune::FadingWaveTutorOn());
}

TEST_CASE("S9 deck 1: seq 73 -- a 0-counter Wave no longer keeps a second Wave off the tutor list")
{
    // A live Wave (5 counters): held, so rule B lists the missing EE and Opalescence only (unchanged).
    {
        const GameState s = EeBoard(5);
        CHECK_FALSE(eeprune::WaveHeldOnlyFading(s, 0));
        CheckBothTutors(s, { kEE, kOpal });
    }
    // 0 counters: sacrificed at our next upkeep -- the Wave is listed in a missing Wave's slot (after EE, Opalescence).
    {
        const GameState s = EeBoard(0);
        CHECK(eeprune::WaveHeldOnlyFading(s, 0));
        CHECK(eeprune::CensusOf(s, 0).have_wave);   // the census itself is unchanged (B4 / Presence do not move)
        CheckBothTutors(s, { kEE, kOpal, kWave });
        // The seq 73 shape: Opalescence in hand (cast that turn) -> Enchanted Evening or a second Wave.
        GameState h = s;
        h.players[0].hand.push_back(S9dCard(kOpal, 210));
        CheckBothTutors(h, { kEE, kWave });
        // Lever off: the old rule B (Enchanted Evening only).
        FadeArm off(0);
        CheckBothTutors(h, { kEE });
    }
}

TEST_CASE("S9 deck 1: seq 59 -- 1 counter on our own turn is fading; on the opponent's turn it is not")
{
    {
        const GameState s = EeBoard(1, /*active=*/0);
        CHECK(eeprune::WaveHeldOnlyFading(s, 0));
        CheckBothTutors(s, { kEE, kOpal, kWave });
    }
    {
        const GameState s = EeBoard(1, /*active=*/1);   // its end step: our upkeep takes the counter, it lives a turn
        CHECK_FALSE(eeprune::WaveHeldOnlyFading(s, 0));
        CheckBothTutors(s, { kEE, kOpal });
    }
    {
        const GameState s = EeBoard(2, /*active=*/0);
        CHECK_FALSE(eeprune::WaveHeldOnlyFading(s, 0));
    }
}

TEST_CASE("S9 deck 1: a Wave in hand, or a live Wave beside the fading one, is still held")
{
    {
        GameState s = EeBoard(0);
        s.players[0].hand.push_back(S9dCard(kWave, 211));
        CHECK_FALSE(eeprune::WaveHeldOnlyFading(s, 0));
        CheckBothTutors(s, { kEE, kOpal });
    }
    {
        GameState s = EeBoard(0);
        S9dPut(s, kWave, 212, 0).fade_counters = 4;
        CHECK_FALSE(eeprune::WaveHeldOnlyFading(s, 0));
        CheckBothTutors(s, { kEE, kOpal });
    }
    {   // the opponent's fading Wave is not ours: no Wave of ours at all -> the plain missing-piece rule
        GameState s = EeBoard(5);
        s.battlefield.back().controller_index = s.battlefield.back().owner_index = 1;
        s.battlefield.back().fade_counters = 0;
        CHECK_FALSE(eeprune::WaveHeldOnlyFading(s, 0));
        CHECK_FALSE(eeprune::CensusOf(s, 0).have_wave);
        CheckBothTutors(s, { kEE, kOpal, kWave });
    }
}

TEST_CASE("S9 deck 2: LeafCreatureMana counts fixed and scaled dorks over the survivors")
{
    GameState s;
    s.active_player_index = 0;
    S9dPut(s, "Fyndhorn Elves", 3, 1);
    S9dPut(s, "Elvish Archdruid", 7, 1);
    S9dPut(s, "Priest of Titania", 8, 1);
    S9dPut(s, "Kumena's Speaker", 15, 0);
    // Fyndhorn 1 + Archdruid (3 Elves) + Priest (3 Elves on the battlefield) = 7.
    CHECK(duel::LeafCreatureMana(s, 1) == 7);
    CHECK(duel::LeafCreatureMana(s, 0) == 0);
    // A lethally damaged Fyndhorn (still on the probe's battlefield) neither taps nor counts as an Elf.
    s.battlefield[0].damage = 5;
    CHECK(duel::LeafCreatureMana(s, 1) == 4);
}

TEST_CASE("S9 deck 2: seq 21 -- off, the static race trades the Archdruid; on, the calm board keeps the mana")
{
    CHECK(heurarm::SlotOf("MTG_DUEL_LEAF_MANA") == heurarm::DUEL_LEAF_MANA);
    CHECK_FALSE(duel::LeafManaOn());   // DEFAULT OFF (the USER's call)
    {
        const ManaScope off(false);
        const duel::LeafScore blk = duel::DefenderLeaf(Seq21(true));
        const duel::LeafScore nob = duel::DefenderLeaf(Seq21(false));
        // THE MECHANISM (set9's [duel-block] ... chosen=1 tier=1 clock=18): the lone 1/1 Speaker kills 17 in 18 turns;
        // two 2/2 Speakers kill 15 in 5. The clocks decide, so the block wins; the calm/mana keys stay 0.
        CHECK(blk.tier == 1);
        CHECK(nob.tier == 1);
        CHECK(blk.clock == 18);
        CHECK(nob.clock == 5);
        CHECK(nob < blk);
        CHECK(blk.calm == 0);
        CHECK(nob.mana == 0);
    }
    {
        const ManaScope on(true);
        REQUIRE(duel::LeafManaCalm() == 4);
        const duel::LeafScore blk = duel::DefenderLeaf(Seq21(true));
        const duel::LeafScore nob = duel::DefenderLeaf(Seq21(false));
        CHECK(blk.calm == 1);
        CHECK(nob.calm == 1);
        CHECK(blk.mana == 1);   // Fyndhorn alone
        CHECK(nob.mana == 3);   // Fyndhorn + the Archdruid's two Elves
        CHECK(blk < nob);
    }
}

TEST_CASE("S9 deck 2: under pressure the clocks still decide -- at 6 life the block stays")
{
    const ManaScope on(true);
    // No block: 4 life against two 2/2 Speakers, two chumps -> dead in 3 (not calm); block: 6 against a 1/1 -> dead in 7.
    const duel::LeafScore blk = duel::DefenderLeaf(Seq21(true, 6));
    const duel::LeafScore nob = duel::DefenderLeaf(Seq21(false, 6));
    CHECK(nob.calm == 0);
    CHECK(nob.mana == 0);
    CHECK(blk.calm == 1);
    CHECK(nob < blk);
}
