// Recursion (2026-12-25, integrator I1b): the engine behaviour of the group-A/D cards -- Squee / Master of Death's
// upkeep returns, Krovikan Horror's end-step return at BOTH end steps, Ivory Tower after the returns, Krovikan's
// own-creature ping, Master's creature-ETB surveil, Dragonskull Summit's check-land entry, the second main detection.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/GraveyardOrder.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& RrDef(const std::string& name)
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
int g_rr = 300;
Card RrCard(const std::string& name)
{
    Card c = RrDef(name).card;
    c.m_number = g_rr++;
    return c;
}
GameState RrState()
{
    g_rr = 300;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.step = Step::Untap;
    s.game_seed = 4242;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(RrCard("Mountain")); }
    s.deck_gy_readers = GyR_GraveyardOrder | GyR_CreatureNames;
    s.deck_reads_gy_order = true;
    return s;
}
int RrPut(GameState& s, const std::string& name, bool sick = false)
{
    Permanent p;
    p.card              = RrDef(name).card;
    p.card.m_number     = g_rr++;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return p.card.m_number;
}
int CountName(const std::vector<Card>& z, const std::string& n)
{
    int k = 0;
    for (const Card& c : z) { if (c.m_name.str() == n) { ++k; } }
    return k;
}
const char* kH = "Krovikan Horror";
const char* kS = "Squee, Goblin Nabob";
const char* kMoD = "Master of Death";
} // namespace

TEST_CASE("Recursion: Squee returns at upkeep, every copy; a card that left is not returned")
{
    GameState s = RrState();
    s.players[0].graveyard = { RrCard(kS), RrCard("Mountain"), RrCard(kS) };
    const UpkeepSelfReturnSnapshot snap = SnapshotUpkeepSelfReturn(s);
    REQUIRE(snap.numbers.size() == 2u);
    // One copy leaves between the snapshot and resolution (CR 603.4): only the other returns.
    s.players[0].graveyard.erase(s.players[0].graveyard.begin());
    PerformUpkeepSelfReturn(s, snap);
    CHECK(CountName(s.players[0].hand, kS) == 1);
    CHECK(CountName(s.players[0].graveyard, kS) == 0);
    CHECK(s.players[0].life == 20);
    // The deck gate: a clear bit walks nothing.
    GameState t = RrState();
    t.deck_has_upkeep_self_return = false;
    t.players[0].graveyard = { RrCard(kS) };
    CHECK(SnapshotUpkeepSelfReturn(t).numbers.empty());
}

TEST_CASE("Recursion: Master of Death pays 1 life by default, the pin bit declines, and it cannot pay what it lacks")
{
    GameState s = RrState();
    s.players[0].graveyard = { RrCard(kMoD) };
    PerformUpkeepSelfReturn(s, SnapshotUpkeepSelfReturn(s));
    CHECK(CountName(s.players[0].hand, kMoD) == 1);
    CHECK(s.players[0].life == 19);

    GameState d = RrState();
    d.players[0].graveyard = { RrCard(kMoD) };
    d.scripted_upkeep_gy_reanimate = static_cast<std::int16_t>(1 << kRecursionPinMasterShift);
    PerformUpkeepSelfReturn(d, SnapshotUpkeepSelfReturn(d));
    CHECK(CountName(d.players[0].hand, kMoD) == 0);
    CHECK(d.players[0].life == 20);

    // Two copies: bit 13 declines the SECOND (graveyard order, bottom first) only.
    GameState two = RrState();
    two.players[0].graveyard = { RrCard(kMoD), RrCard("Mountain"), RrCard(kMoD) };
    const int top_num = two.players[0].graveyard[2].m_number;
    two.scripted_upkeep_gy_reanimate = static_cast<std::int16_t>(1 << (kRecursionPinMasterShift + 1));
    PerformUpkeepSelfReturn(two, SnapshotUpkeepSelfReturn(two));
    CHECK(CountName(two.players[0].hand, kMoD) == 1);
    REQUIRE(CountName(two.players[0].graveyard, kMoD) == 1);
    CHECK(two.players[0].graveyard.back().m_number == top_num);
    CHECK(two.players[0].life == 19);

    // At 1 life the default does not pay (paying would lose); the payment is never made at 0.
    GameState low = RrState();
    low.players[0].life = 1;
    low.players[0].graveyard = { RrCard(kMoD) };
    PerformUpkeepSelfReturn(low, SnapshotUpkeepSelfReturn(low));
    CHECK(CountName(low.players[0].hand, kMoD) == 0);
    CHECK(low.players[0].life == 1);
}

TEST_CASE("Recursion: Ivory Tower gains hand minus 4 after the upkeep returns, nothing at 4 or fewer")
{
    GameState s = RrState();
    RrPut(s, "Ivory Tower");
    for (int k = 0; k < 4; ++k) { s.players[0].hand.push_back(RrCard("Mountain")); }
    PerformUpkeepHandLifegain(s);
    CHECK(s.players[0].life == 20);   // hand 4: X = 0
    s.players[0].graveyard = { RrCard(kS), RrCard(kS) };
    PerformUpkeepSelfReturn(s, SnapshotUpkeepSelfReturn(s));
    PerformUpkeepHandLifegain(s);
    CHECK(s.players[0].life == 22);   // hand 6 after both returns
}

TEST_CASE("Recursion: Krovikan Horror returns only with a creature CARD directly above it")
{
    GameState s = RrState();
    s.players[0].graveyard = { RrCard(kH), RrCard(kS) };
    PerformEndStepHorrorReturns(s, 0, SnapshotEndStepHorrorReturns(s, 0), /*our_end_step=*/false);
    CHECK(CountName(s.players[0].hand, kH) == 1);

    GameState below = RrState();
    below.players[0].graveyard = { RrCard(kS), RrCard(kH) };   // the Horror on top: nothing above it
    CHECK(SnapshotEndStepHorrorReturns(below, 0).empty());

    GameState sep = RrState();
    sep.players[0].graveyard = { RrCard(kH), RrCard("Mountain"), RrCard(kS) };
    CHECK(SnapshotEndStepHorrorReturns(sep, 0).empty());

    // A chain [H, H, Squee]: both return (removing the lower leaves the upper's neighbour unchanged, and vice versa).
    GameState chain = RrState();
    chain.players[0].graveyard = { RrCard(kH), RrCard(kH), RrCard(kS) };
    PerformEndStepHorrorReturns(chain, 0, SnapshotEndStepHorrorReturns(chain, 0), false);
    CHECK(CountName(chain.players[0].hand, kH) == 2);
    CHECK(CountName(chain.players[0].graveyard, kS) == 1);

    // Without the order bit nothing is read.
    GameState off = RrState();
    off.deck_reads_gy_order = false;
    off.players[0].graveyard = { RrCard(kH), RrCard(kS) };
    CHECK(SnapshotEndStepHorrorReturns(off, 0).empty());
}

TEST_CASE("Recursion: Krovikan Horror at OUR end step -- the cleanup-discard default and the searched bit")
{
    auto make = [](int hand) {
        GameState s = RrState();
        s.players[0].graveyard = { RrCard(kH), RrCard(kS) };
        for (int k = 0; k < hand; ++k) { s.players[0].hand.push_back(RrCard("Mountain")); }
        return s;
    };
    // hand 6 + 1 = 7: no discard, accepted (accept now == accept at the opponent's end step).
    GameState a = make(6);
    PerformEndStepHorrorReturns(a, 0, SnapshotEndStepHorrorReturns(a, 0), true);
    CHECK(CountName(a.players[0].hand, kH) == 1);
    // hand 7 + 1 = 8: the default declines (it returns at the opponent's end step) ...
    GameState b = make(7);
    PerformEndStepHorrorReturns(b, 0, SnapshotEndStepHorrorReturns(b, 0), true);
    CHECK(CountName(b.players[0].hand, kH) == 0);
    PerformEndStepHorrorReturns(b, 0, SnapshotEndStepHorrorReturns(b, 0), false);
    CHECK(CountName(b.players[0].hand, kH) == 1);
    // ... and the pin bit accepts now.
    GameState c = make(7);
    c.scripted_upkeep_gy_reanimate = static_cast<std::int16_t>(1 << kRecursionPinHorrorBit);
    PerformEndStepHorrorReturns(c, 0, SnapshotEndStepHorrorReturns(c, 0), true);
    CHECK(CountName(c.players[0].hand, kH) == 1);
    // Reliquary Tower lifts the maximum: accepted.
    GameState r = make(9);
    RrPut(r, "Reliquary Tower");
    PerformEndStepHorrorReturns(r, 0, SnapshotEndStepHorrorReturns(r, 0), true);
    CHECK(CountName(r.players[0].hand, kH) == 1);
}

TEST_CASE("Recursion: Krovikan's {1} ping can kill our own creature, landing it above the sacrificed Horror")
{
    GameState s = RrState();
    const int horror = RrPut(s, kH);
    const int squee = RrPut(s, kS);
    ApplySacCreatureOutlet(s, 0, horror, horror, std::string(), SacOutletOwnPingPin(squee));
    REQUIRE(s.players[0].graveyard.size() == 2u);
    CHECK(s.players[0].graveyard[0].m_name.str() == kH);
    CHECK(s.players[0].graveyard[1].m_name.str() == kS);
    CHECK(s.players[1].life == 20);   // the ping went to Squee, not the opponent
    CHECK(SnapshotEndStepHorrorReturns(s, 0).size() == 1u);
    // Unpinned: the opponent's face.
    GameState f = RrState();
    const int h2 = RrPut(f, kH);
    ApplySacCreatureOutlet(f, 0, h2, h2);
    CHECK(f.players[1].life == 19);
}

TEST_CASE("Recursion: Master of Death's ETB surveil 2 is a searched look (some pin bins both, some keeps both)")
{
    bool binned_two = false, kept_two = false;
    for (int k = 0; k < 6; ++k)
    {
        GameState s = RrState();
        while (!s.players[0].library.empty()) { s.players[0].library.erase(s.players[0].library.begin()); }
        s.players[0].library.push_back(RrCard(kS));
        s.players[0].library.push_back(RrCard(kH));
        for (int j = 0; j < 5; ++j) { s.players[0].library.push_back(RrCard("Mountain")); }
        RrPut(s, kMoD);
        ScriptedTopChoice pin(k);
        FireOwnEtbTriggersBody(s, 0, static_cast<int>(s.battlefield.size()) - 1, std::string(), 0);
        const int gy = static_cast<int>(s.players[0].graveyard.size());
        CHECK(gy + static_cast<int>(s.players[0].library.size()) == 7);
        if (gy == 2) { binned_two = true; }
        if (gy == 0) { kept_two = true; }
    }
    CHECK(binned_two);
    CHECK(kept_two);
}

TEST_CASE("Recursion: Dragonskull Summit enters untapped with a Swamp or Mountain, tapped otherwise")
{
    GameState s = RrState();
    const CardDefinition& summit = RrDef("Dragonskull Summit");
    CHECK(LandWouldEnterTapped(s, summit, true, 0));
    RrPut(s, "Rakdos Carnarium");
    CHECK(LandWouldEnterTapped(s, summit, true, 0));
    RrPut(s, "Blood Crypt");
    CHECK_FALSE(LandWouldEnterTapped(s, summit, true, 0));
}

TEST_CASE("Recursion: the deck needs a main 2 (attack, then sacrifice to Krovikan); the reader bit is stamped")
{
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Recursion/Recursion.cod"));
    RrDef(kH);
    // The FULL second main is the MTG_RECURSION_M2_KROVIKAN=0 shape; the lever (default ON, Recursion I5) replaces it
    // with the restricted lethal-sacrifice main (test_recursion_buckets.cpp).
    {
        const std::int8_t prev = heurarm::t_arm[heurarm::RECURSION_M2_KROVIKAN];
        heurarm::t_arm[heurarm::RECURSION_M2_KROVIKAN] = 0;
        CHECK(GoldFishRunner::DeckUsesSecondMain(deck));
        heurarm::t_arm[heurarm::RECURSION_M2_KROVIKAN] = prev;
    }
    CHECK((GoldFishRunner::DeckGraveyardReaders(deck) & GyR_GraveyardOrder) != 0);
    // Routing: its own provider, above Goblins (Krovikan's outlet) and AntiLifegain (the fetchlands).
    CHECK(std::string(DetectDecisionProvider(deck).Name()) == "Recursion");
}

TEST_CASE("Recursion: Master of Death's binned pair -- the bin ORDER is a pin bit (kSurveilBinReverse; I4)")
{
    // For every candidate k the reverse twin bins the same cards, in reverse look order: the "bin both" candidate puts
    // Squee directly above the Horror (or not) -- an observable order. A candidate binning fewer than two is unchanged.
    std::set<std::vector<std::string>> two_orders;
    for (int k = 0; k < 6; ++k)
    {
        std::vector<std::string> fwd, rev;
        for (int r = 0; r < 2; ++r)
        {
            GameState s = RrState();
            while (!s.players[0].library.empty()) { s.players[0].library.erase(s.players[0].library.begin()); }
            s.players[0].library.push_back(RrCard(kH));
            s.players[0].library.push_back(RrCard(kS));
            for (int j = 0; j < 5; ++j) { s.players[0].library.push_back(RrCard("Mountain")); }
            RrPut(s, kMoD);
            ScriptedTopChoice pin(r == 0 ? k : (k | kSurveilBinReverse));
            FireOwnEtbTriggersBody(s, 0, static_cast<int>(s.battlefield.size()) - 1, std::string(), 0);
            std::vector<std::string>& out = r == 0 ? fwd : rev;
            for (const Card& c : s.players[0].graveyard) { out.push_back(c.m_name.str()); }
        }
        CHECK(fwd.size() == rev.size());
        if (fwd.size() == 2)
        {
            CHECK(fwd[0] == rev[1]);
            CHECK(fwd[1] == rev[0]);
            two_orders.insert(fwd);
            two_orders.insert(rev);
        }
        else { CHECK(fwd == rev); }
    }
    CHECK(two_orders.size() == 2u);
    // The enumerator twins each candidate with the bit in a graveyard-order deck (sized off the look count).
    GameState e = RrState();
    for (int j = 0; j < 3; ++j) { RrPut(e, "Watery Grave"); }
    e.players[0].hand.push_back(RrCard(kMoD));
    e.players[0].lands_played_this_turn = 1;
    std::set<int> plain, reversed;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(e, true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != kMoD) { continue; }
        const int sp = p.actions[0].scry_pin;
        if (sp >= 0 && (sp & kSurveilBinReverse) != 0) { reversed.insert(sp); } else { plain.insert(sp); }
    }
    CHECK(plain == std::set<int>{ -1, 1, 2, 3, 4 });
    // The enumerator does not offer the reverse twins yet (withdrawn in I4: every candidate twinned lost seed 9103 gi 2).
    CHECK(reversed.empty());
}
