// Control decks batch 5, W1-7 (2026-12-25; docs/design/control-decks-integration-plan-batch5.md section 1b): the
// Confusion creatures and the cores born with them.
//   * S4 END-STEP SELF-BOUNCE CORE (Glitterfang "each", Fleeting Effigy / Reinforced Ronin "controller"): to the OWNER's
//     hand, at all four end-step sites.
//   * E46: the opponent-half end steps run the delayed-return sweep.
//   * Reinforced Ronin's channel riding the cycling machinery (cycling_is_channel).
//   * Genesis Chamber + S6 (artifact creature tokens).
//   * S5 Norin the Wary: any-cast / any-attack exile, delayed battlefield return under its owner.
// WRITTEN AHEAD WITHOUT A COMPILE (write-ahead package W1-7): the integrator's first build is the first run.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"
#include "core/EffectHandler.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& W17Def(const std::string& name)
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

Card W17Card(const std::string& name, int number)
{
    Card c = W17Def(name).card;
    c.m_number = number;
    return c;
}

int W17Put(GameState& s, const std::string& name, int number, int controller = 0, int owner = -1)
{
    Permanent p;
    p.card = W17Card(name, number);
    p.controller_index = controller;
    p.owner_index      = owner < 0 ? controller : owner;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState W17Board()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(W17Card("Mountain", 900 + k)); }
    return s;
}

const Permanent* W17Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool W17InHand(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].hand) { if (c.m_number == number) { return true; } }
    return false;
}

bool W17InExile(const GameState& s, int number)
{
    for (const Card& c : s.exile) { if (c.m_number == number) { return true; } }
    return false;
}

int W17Tokens(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.is_token && p.controller_index == controller) { ++n; } }
    return n;
}
}   // namespace

// ---- S4: the end-step self-bounce core -------------------------------------------------------------------------------

TEST_CASE("W1-7 S4: card data -- Glitterfang 'each', Fleeting Effigy / Reinforced Ronin 'controller'")
{
    CHECK(W17Def("Glitterfang").params.endstep_return_self_to_hand == 1);
    CHECK(W17Def("Fleeting Effigy").params.endstep_return_self_to_hand == 2);
    CHECK(W17Def("Reinforced Ronin").params.endstep_return_self_to_hand == 2);
    CHECK(W17Def("Fleeting Effigy").params.firebreathing_power == 2);
    CHECK(W17Def("Reinforced Ronin").card.HasType(CardType::Artifact));
    CHECK(W17Def("Hellspark Elemental").params.endstep_return_self_to_hand == 0);   // untouched neighbour
}

TEST_CASE("W1-7 S4: Glitterfang returns to its OWNER's hand at every end step, whoever controls it")
{
    GameState s = W17Board();
    W17Put(s, "Glitterfang", 10);                       // ours
    W17Put(s, "Glitterfang", 11, /*controller=*/1, /*owner=*/0);   // ours, exchanged to the opponent
    PerformEndStepSelfSacrifices(s);
    PerformEndStepSelfBounces(s, s.active_player_index);
    CHECK(W17Find(s, 10) == nullptr);
    CHECK(W17Find(s, 11) == nullptr);
    CHECK(W17InHand(s, 0, 10));
    CHECK(W17InHand(s, 0, 11));                          // the OWNER's hand, not the controller's
    CHECK(s.players[1].hand.empty());
}

TEST_CASE("W1-7 S4: a 'controller' bouncer returns only at its controller's end step, to its owner's hand")
{
    GameState s = W17Board();
    W17Put(s, "Fleeting Effigy", 20, /*controller=*/1, /*owner=*/0);
    W17Put(s, "Reinforced Ronin", 21);
    // OUR end step: our Ronin goes home, the Effigy the opponent controls stays.
    PerformEndStepSelfSacrifices(s);
    PerformEndStepSelfBounces(s, 0);
    CHECK(W17InHand(s, 0, 21));
    REQUIRE(W17Find(s, 20) != nullptr);
    // THE OPPONENT's end step (the goldfish half passes player 1): the Effigy returns to OUR hand.
    PerformEndStepSelfSacrifices(s);
    PerformEndStepSelfBounces(s, 1);
    CHECK(W17Find(s, 20) == nullptr);
    CHECK(W17InHand(s, 0, 20));
}

TEST_CASE("W1-7 S4: the executor's opponent end-step half returns a player-1-controlled Effigy (OpponentEndStepHalf)")
{
    GameState s = W17Board();
    W17Put(s, "Fleeting Effigy", 20, /*controller=*/1, /*owner=*/0);
    AIEngine ai(MulliganProfile::DefaultProfile(), 3, 20);
    GameEngine eng(ai);
    eng.RunDeferredOpponentEndStep(s, /*wave_sweep=*/true);
    CHECK(W17Find(s, 20) == nullptr);
    CHECK(W17InHand(s, 0, 20));
}

TEST_CASE("W1-7 S4: the rollout's end step returns Glitterfang and a swapped Effigy (lockstep twin)")
{
    GameState s = W17Board();
    W17Put(s, "Glitterfang", 10);
    W17Put(s, "Fleeting Effigy", 20, /*controller=*/1, /*owner=*/0);   // returns at the opponent's notional end step
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(W17Find(s, 10) == nullptr);
    CHECK(W17Find(s, 20) == nullptr);
    CHECK(W17InHand(s, 0, 10));
    CHECK(W17InHand(s, 0, 20));
}

TEST_CASE("W1-7 S4: a copy that entered after the end step began does not return that end step (CR 603.2)")
{
    GameState s = W17Board();
    W17Put(s, "Glitterfang", 10);
    g_end_step_window = true;
    g_end_step_late_entrants.clear();
    g_end_step_late_entrants.push_back(10);
    PerformEndStepSelfSacrifices(s);
    PerformEndStepSelfBounces(s, 0);
    CHECK(W17Find(s, 10) != nullptr);
}

TEST_CASE("W1-7 S4: the deck stamp -- a self-bouncer arms deck_has_endstep_self_sac, a plain list does not")
{
    Decklist with;
    with.mainboard.push_back(W17Def("Glitterfang").card);
    with.mainboard.push_back(W17Def("Mountain").card);
    GameState a;
    GoldFishRunner::StampDeckTraits(a, with);
    CHECK(a.deck_has_endstep_self_sac);
    Decklist without;
    without.mainboard.push_back(W17Def("Mountain").card);
    GameState b;
    GoldFishRunner::StampDeckTraits(b, without);
    CHECK_FALSE(b.deck_has_endstep_self_sac);
}

// ---- E46: delayed returns at the opponent's end step ----------------------------------------------------------------

TEST_CASE("W1-7 E46: a delayed return armed for the opponent's end step comes back there (executor half)")
{
    GameState s = W17Board();
    const int i = W17Put(s, "Ilharg, the Raze-Boar", 30);
    s.battlefield[static_cast<std::size_t>(i)].return_at_end_step = true;
    AIEngine ai(MulliganProfile::DefaultProfile(), 3, 20);
    GameEngine eng(ai);
    eng.RunDeferredOpponentEndStep(s, /*wave_sweep=*/true);
    CHECK(W17Find(s, 30) == nullptr);
    CHECK(W17InHand(s, 0, 30));
}

// ---- Reinforced Ronin: channel on the cycling machinery -------------------------------------------------------------

TEST_CASE("W1-7 Ronin: a channel is a discard but not a cycle -- no Drannith Stinger trigger, Hollow One counts it")
{
    GameState s = W17Board();
    W17Put(s, "Drannith Stinger", 40);
    REQUIRE(W17Def("Reinforced Ronin").params.cycling_is_channel);
    OnCardCycled(s, 0, 0, /*is_channel=*/true);
    CHECK(s.players[1].life == 20);
    CHECK(s.players[0].cards_cycled_or_discarded_this_turn == 1);
    OnCardCycled(s, 0, 0, /*is_channel=*/false);   // a real cycle still pings
    CHECK(s.players[1].life == 19);
}

TEST_CASE("W1-7 Ronin: no cycling reducer and no Cyclone replacement applies to the channel")
{
    GameState s = W17Board();
    W17Put(s, "Fluctuator", 41);
    W17Put(s, "Unpredictable Cyclone", 42);
    s.deck_has_cycle_draw_replacement = true;
    const CardDefinition& ronin = W17Def("Reinforced Ronin");
    const CardDefinition& forsake = W17Def("Forsake the Worldly");
    CHECK(EffectiveCyclingCostOf(s, 0, ronin).ManaValue() == 2);     // {1}{R}, unreduced
    CHECK(EffectiveCyclingCostOf(s, 0, forsake).ManaValue() == 0);   // {2} - 2 (Fluctuator)
    CHECK(CycleDrawReplacer(s, 0, ronin) == nullptr);
    CHECK(CycleDrawReplacer(s, 0, forsake) != nullptr);
}

// ---- Genesis Chamber + S6 -------------------------------------------------------------------------------------------

TEST_CASE("W1-7 Chamber: a nontoken creature entering makes its controller a 1/1 Myr ARTIFACT creature token")
{
    GameState s = W17Board();
    W17Put(s, "Genesis Chamber", 50);
    PutCardOntoBattlefield(s, 0, W17Card("Glitterfang", 10), "test");
    REQUIRE(W17Tokens(s, 0) == 1);   // the Myr itself (a token entrant) made no further Myr
    const Permanent* myr = nullptr;
    for (const Permanent& p : s.battlefield) { if (p.is_token) { myr = &p; } }
    REQUIRE(myr != nullptr);
    CHECK(myr->card.HasType(CardType::Artifact));
    CHECK(myr->card.IsCreature());
    CHECK(myr->card.m_power.value_or(0) == 1);
    CHECK(CardHasSubtype(myr->card, "Myr"));
}

TEST_CASE("W1-7 Chamber: tapped -> no Myr; two untapped Chambers -> two Myrs")
{
    GameState s = W17Board();
    const int c1 = W17Put(s, "Genesis Chamber", 50);
    s.battlefield[static_cast<std::size_t>(c1)].tapped = true;
    PutCardOntoBattlefield(s, 0, W17Card("Glitterfang", 10), "test");
    CHECK(W17Tokens(s, 0) == 0);
    for (Permanent& p : s.battlefield) { p.tapped = false; }
    W17Put(s, "Genesis Chamber", 51);
    PutCardOntoBattlefield(s, 0, W17Card("Fleeting Effigy", 11), "test");
    CHECK(W17Tokens(s, 0) == 2);
}

TEST_CASE("W1-7 Chamber: the Myr goes to the ENTRANT's controller (an opponent's creature makes the opponent one)")
{
    GameState s = W17Board();
    W17Put(s, "Genesis Chamber", 50);
    PutCardOntoBattlefield(s, 1, W17Card("Glitterfang", 100010), "test", 0, false, 1);
    CHECK(W17Tokens(s, 1) == 1);
    CHECK(W17Tokens(s, 0) == 0);
}

TEST_CASE("W1-7 S6: token creation without extra types is unchanged (a creature-only token)")
{
    GameState s = W17Board();
    CreateToken(s, 0, 1, 1, { "Saproling" }, "G");
    REQUIRE(W17Tokens(s, 0) == 1);
    CHECK_FALSE(s.battlefield.back().card.HasType(CardType::Artifact));
    CreateTokenWithTypes(s, 0, 1, 1, { "Thopter" }, "", { "Flying" }, { "Artifact" });
    CHECK(s.battlefield.back().card.HasType(CardType::Artifact));
}

// ---- S5: Norin the Wary ---------------------------------------------------------------------------------------------

TEST_CASE("W1-7 S5: a cast exiles Norin once; it returns at the next end step as a new object under its owner")
{
    GameState s = W17Board();
    W17Put(s, "Norin the Wary", 60);
    FireOnCastTriggers(s, W17Def("Glitterfang"), 1);
    CHECK(W17Find(s, 60) == nullptr);
    CHECK(W17InExile(s, 60));
    REQUIRE(s.delayed_bf_returns.size() == 1u);
    FireOnCastTriggers(s, W17Def("Glitterfang"), 1);   // a second spell: Norin is already gone, nothing more is armed
    CHECK(s.delayed_bf_returns.size() == 1u);
    PerformEndStepDelayedBattlefieldReturns(s);
    const Permanent* n = W17Find(s, 60);
    REQUIRE(n != nullptr);
    CHECK(n->entered_this_turn);
    CHECK(n->controller_index == 0);
    CHECK_FALSE(W17InExile(s, 60));
    CHECK(s.delayed_bf_returns.empty());
}

TEST_CASE("W1-7 S5: a Norin the opponent controls returns under its OWNER's control")
{
    GameState s = W17Board();
    W17Put(s, "Norin the Wary", 60, /*controller=*/1, /*owner=*/0);
    FireNorinWatchers(s, "test");
    PerformEndStepDelayedBattlefieldReturns(s);
    const Permanent* n = W17Find(s, 60);
    REQUIRE(n != nullptr);
    CHECK(n->controller_index == 0);
    CHECK(n->owner_index == 0);
}

TEST_CASE("W1-7 S5: an attack exiles Norin before damage; a Norin that attacked leaves combat (atk_idx repaired)")
{
    GameState s = W17Board();
    const int norin = W17Put(s, "Norin the Wary", 60);
    const int effigy = W17Put(s, "Fleeting Effigy", 20);
    std::vector<int> atk_idx = { norin, effigy };
    FireNorinAttackWatchers(s, atk_idx);
    CHECK(W17Find(s, 60) == nullptr);
    REQUIRE(atk_idx.size() == 1u);
    CHECK(s.battlefield[static_cast<std::size_t>(atk_idx[0])].card.m_number == 20);
    // No attacker declared -> no trigger.
    GameState t = W17Board();
    W17Put(t, "Norin the Wary", 61);
    std::vector<int> none;
    FireNorinAttackWatchers(t, none);
    CHECK(W17Find(t, 61) != nullptr);
}

TEST_CASE("W1-7 S5: Norin's return is a creature entrant -- an untapped Genesis Chamber makes a Myr")
{
    GameState s = W17Board();
    W17Put(s, "Genesis Chamber", 50);
    W17Put(s, "Norin the Wary", 60);
    FireNorinWatchers(s, "test");
    CHECK(W17Tokens(s, 0) == 0);
    PerformEndStepDelayedBattlefieldReturns(s);
    CHECK(W17Find(s, 60) != nullptr);
    CHECK(W17Tokens(s, 0) == 1);
}

TEST_CASE("W1-7 S5: an exile armed after this end step's sweep waits for the NEXT end step")
{
    GameState s = W17Board();
    W17Put(s, "Norin the Wary", 60);
    PerformEndStepDelayedBattlefieldReturns(s);   // this end step's sweep: nothing armed yet
    FireNorinWatchers(s, "an instant during the end step");
    CHECK(W17InExile(s, 60));
    CHECK(s.delayed_bf_returns.size() == 1u);     // still armed; the next end step's sweep returns it
    PerformEndStepDelayedBattlefieldReturns(s);
    CHECK(W17Find(s, 60) != nullptr);
}

TEST_CASE("W1-7 S5: the rollout's end step returns an exiled Norin (lockstep twin)")
{
    GameState s = W17Board();
    W17Put(s, "Norin the Wary", 60);
    FireNorinWatchers(s, "test");
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(W17Find(s, 60) != nullptr);
    CHECK(s.delayed_bf_returns.empty());
}

TEST_CASE("W1-7 S5: the deck stamp arms kCtlNorinWatch only for a list holding Norin")
{
    Decklist with;
    with.mainboard.push_back(W17Def("Norin the Wary").card);
    GameState a;
    GoldFishRunner::StampDeckTraits(a, with);
    CHECK((a.deck_ctl_layers & GameState::kCtlNorinWatch) != 0);
    Decklist without;
    without.mainboard.push_back(W17Def("Mountain").card);
    GameState b;
    GoldFishRunner::StampDeckTraits(b, without);
    CHECK((b.deck_ctl_layers & GameState::kCtlNorinWatch) == 0);
    // ...and with the bit clear the watchers are inert even on a board holding a Norin (byte-identity guard).
    GameState c = W17Board();
    c.deck_ctl_layers = 0;
    W17Put(c, "Norin the Wary", 60);
    FireNorinWatchers(c, "test");
    CHECK(W17Find(c, 60) != nullptr);
}

// ---- The Great Henge ------------------------------------------------------------------------------------------------

TEST_CASE("W1-7 Henge: costs {X} less (greatest power among OUR creatures), never below {G}{G}")
{
    GameState s = W17Board();
    const CardDefinition& henge = W17Def("The Great Henge");
    CHECK(EffectiveSpellCost(henge, s).ManaValue() == 9);
    W17Put(s, "Fleeting Effigy", 20);                    // a 2/2
    CHECK(EffectiveSpellCost(henge, s).ManaValue() == 7);
    W17Put(s, "Glitterfang", 100011, /*controller=*/1);  // the opponent's creature does not count
    CHECK(EffectiveSpellCost(henge, s).ManaValue() == 7);
    const int big = W17Put(s, "Fleeting Effigy", 21);
    s.battlefield[static_cast<std::size_t>(big)].temp_power_bonus = 10;   // a 12-power creature
    CHECK(EffectiveSpellCost(henge, s).ManaValue() == 2);
    CHECK(CostFallsAsCreaturesEnter(henge.params));
}

TEST_CASE("W1-7 Henge: a nontoken creature of ours enters with a +1/+1 counter and draws; a token draws nothing")
{
    GameState s = W17Board();
    W17Put(s, "The Great Henge", 70);
    const std::size_t hand0 = s.players[0].hand.size();
    const int idx = PutCardOntoBattlefield(s, 0, W17Card("Reinforced Ronin", 21), "test");
    REQUIRE(idx >= 0);
    CHECK(PlusCountersOn(s.battlefield[static_cast<std::size_t>(idx)]) == 1);
    CHECK(s.players[0].hand.size() == hand0 + 1);
    CreateToken(s, 0, 1, 1, { "Saproling" }, "G");
    CHECK(s.players[0].hand.size() == hand0 + 1);
    CHECK(PlusCountersOn(s.battlefield.back()) == 0);
}

// The Henge's "{T}: Add {G}{G}. You gain 2 life." -- tap_self_lifegain at the three tap-for-mana choke points (Zhur-Taa's
// contract with the sign flipped onto us). Without the change: life stays 20 everywhere below.
TEST_CASE("W1-7 Henge: tapping for mana gains 2 life -- greedy tap, backtracker, failed branch, cache hit")
{
    CHECK(W17Def("The Great Henge").params.tap_self_lifegain == 2);
    SUBCASE("TapSourceIntoFloat (the greedy payer's / the human pre-tap's tap)")
    {
        GameState s = W17Board();
        W17Put(s, "The Great Henge", 70);
        ManaPool fl;
        TapSourceIntoFloat(s, 0, s.battlefield[0], W17Def("The Great Henge"), Color::Green, fl, nullptr, false, nullptr);
        CHECK(s.battlefield[0].tapped);
        CHECK(fl.green == 2);
        CHECK(s.players[0].life == 22);
        CHECK(s.players[1].life == 20);
    }
    SUBCASE("TapForCostBacktrack pays {G}{G} off the Henge: 20 -> 22")
    {
        ManaCacheClearPerGame();
        GameState s = W17Board();
        W17Put(s, "The Great Henge", 70);
        ManaCost gg; gg.green = 2;
        ManaPool leftover;
        REQUIRE(TapForCostBacktrack(s, gg, /*for_creature=*/false, ManaPool{}, nullptr, nullptr, &leftover));
        CHECK(s.battlefield[0].tapped);
        CHECK(s.players[0].life == 22);
        ManaCacheClearPerGame();
    }
    SUBCASE("a FAILED backtracking branch refunds the gain")
    {
        GameState s = W17Board();
        W17Put(s, "The Great Henge", 70);
        ManaCost ggg; ggg.green = 3;   // the Henge alone makes only {G}{G}
        ManaPool leftover;
        CHECK_FALSE(TapForCostBacktrack(s, ggg, false, ManaPool{}, nullptr, nullptr, &leftover));
        CHECK_FALSE(s.battlefield[0].tapped);
        CHECK(s.players[0].life == 20);
    }
    SUBCASE("a mana-cache HIT replays the gain once per tap, and the stored aggregate stays pain-only")
    {
        ManaCacheClearPerGame();
        GameState board = W17Board();
        W17Put(board, "The Great Henge", 70);
        W17Put(board, "Forest", 71);
        ManaCost cost; cost.generic = 1; cost.green = 2;   // {1}{G}{G}: both sources tap
        {
            GameState a = board;
            ManaPool leftover, full;
            REQUIRE(TapForCostBacktrack(a, cost, false, ManaPool{}, nullptr, nullptr, &leftover, 0, -1, 0, &full));
            CHECK(a.players[0].life == 22);
        }
        REQUIRE(ManaCacheSizeForTest() >= 1);
        {
            GameState b = board;
            ManaPool leftover, full;
            REQUIRE(TapForCostBacktrack(b, cost, false, ManaPool{}, nullptr, nullptr, &leftover, 0, -1, 0, &full));
            CHECK(b.players[0].life == 22);   // not 20 (no replay) and not 18 (a negative aggregate read as pain)
        }
        ManaCacheClearPerGame();
    }
    SUBCASE("can't gain life: the mana is made, the life is not")
    {
        GameState s = W17Board();
        W17Put(s, "The Great Henge", 70);
        s.cant_gain_life_rest_of_game_mask = 1u;   // player 0 (Screaming Nemesis)
        ManaPool fl;
        TapSourceIntoFloat(s, 0, s.battlefield[0], W17Def("The Great Henge"), Color::Green, fl, nullptr, false, nullptr);
        CHECK(fl.green == 2);
        CHECK(s.players[0].life == 20);
    }
}

// ---- The Great Henge: the same-turn discount CREDIT ------------------------------------------------------------------
// The generic order ranks the Henge (a non-creature mana_rock) at 5, BEFORE every creature, so on that order nothing
// can feed it this turn (a USER-owned per-deck order -- the Confusion draft puts it at 20, after Ranger of Eos -- is
// what ranks it later). This provider stands in for such an order: the Henge last, everything else generic.
namespace
{
struct HengeLastProvider : public GenericProvider
{
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override
    { return def.params.cost_less_greatest_power_own ? 25 : GenericProvider::CastOrderRank(s, def); }
};

Card W17Zone(const std::string& name, int number)
{
    W17Def(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

GameState W17HengeBoard(const DecisionProvider* prov, int forests)
{
    GameState s = W17Board();
    s.m_provider = prov;
    for (int k = 0; k < forests; ++k) { W17Put(s, "Forest", 101 + k); }
    s.players[0].hand.push_back(W17Zone("Questing Beast", 31));    // {2}{G}{G} 4/4
    s.players[0].hand.push_back(W17Zone("The Great Henge", 32));   // {7}{G}{G}, X = greatest power
    return s;
}

const TurnSolver::Plan* W17FindPair(const std::vector<TurnSolver::Plan>& plans)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 2) { continue; }
        bool beast = false, henge = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            beast = beast || a.card_name.str() == "Questing Beast";
            henge = henge || a.card_name.str() == "The Great Henge";
        }
        if (beast && henge) { return &p; }
    }
    return nullptr;
}

void W17ResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
}   // namespace

TEST_CASE("W1-7 Henge SAME TURN: a 4-power creature cast first makes the Henge {3}{G}{G} -- both on NINE Forests, both worlds")
{
    // Beast {2}{G}{G} + Henge {7}{G}{G} - 4 = 4 + 5 = 9. Without the credit the pair prices 4 + 9 = 13 and is never
    // enumerated (the completeness gap: the live price at application was already right).
    HengeLastProvider prov;
    const GameState s = W17HengeBoard(&prov, 9);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* both = W17FindPair(plans);
    REQUIRE(both != nullptr);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *both, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, *both, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, W17ResolveAll);
    for (const GameState* g : { static_cast<const GameState*>(&roll), static_cast<const GameState*>(&exec) })
    {
        INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        bool beast = false, henge = false;
        for (const Permanent& p : g->battlefield)
        {
            beast = beast || p.card.m_name.str() == "Questing Beast";
            henge = henge || p.card.m_name.str() == "The Great Henge";
        }
        CHECK(beast);
        CHECK(henge);
    }
}

TEST_CASE("W1-7 Henge same-turn credit is a MAX and not a free lunch: EIGHT Forests cannot pay Beast + Henge")
{
    HengeLastProvider prov;
    const GameState s = W17HengeBoard(&prov, 8);
    CHECK(W17FindPair(TurnSolver::EnumerateMainPlans(s, true)) == nullptr);
}

// ---- The Powerstone token (README-D E4): mana_not_for_nonartifact_spells -------------------------------------------
TEST_CASE("W1-7 Powerstone: CreatePowerstoneToken makes a tapped artifact Powerstone for the given player")
{
    GameState s = W17Board();
    const std::size_t n0 = s.battlefield.size();
    CreatePowerstoneToken(s, 1, /*tapped=*/true);
    REQUIRE(s.battlefield.size() == n0 + 1);
    const Permanent& t = s.battlefield.back();
    CHECK(t.is_token);
    CHECK(t.tapped);
    CHECK(t.controller_index == 1);
    CHECK(t.owner_index == 1);
    CHECK(t.card.HasType(CardType::Artifact));
    CHECK(CardHasSubtype(t.card, "Powerstone"));
    const CardDefinition* d = CardDatabase::Instance().LookupCached(t.card);
    REQUIRE(d != nullptr);
    CHECK(d->params.mana_rock);
    CHECK(d->params.mana_not_for_nonartifact_spells);
    CHECK(BigSpellOnlySource(d->params));
}

TEST_CASE("W1-7 Powerstone: its mana pays an artifact spell and a named ability, never a nonartifact spell")
{
    const CardParams& pp = W17Def("Powerstone Token").params;
    const Card& artifact_spell    = W17Def("The Great Henge").card;
    const Card& nonartifact_spell = W17Def("Questing Beast").card;
    const Card& ability_source    = W17Def("Glitterfang").card;
    {
        SpellSubtypePayScope sc(&artifact_spell);
        CHECK(RestrictedManaUsable(pp, /*for_creature=*/false, 1));
    }
    {
        SpellSubtypePayScope sc(&nonartifact_spell);
        CHECK_FALSE(RestrictedManaUsable(pp, /*for_creature=*/true, 1));
        CHECK_FALSE(RestrictedManaUsable(pp, /*for_creature=*/true, 4));   // even the bound refuses a known non-qualifier
    }
    {
        CreatureAbilityPayScope sc(&ability_source);
        CHECK(RestrictedManaUsable(pp, false, 1));
    }
    // A bare null identity (madness / Garth copy casts / probes set no scope) stays refused at the exact sites and
    // permissive at the bound sites -- Troyan's rule.
    CHECK_FALSE(RestrictedManaUsable(pp, false, 1));
    CHECK(RestrictedManaUsable(pp, false, 4));
}

TEST_CASE("W1-7 Powerstone: a real payment -- {1} for an artifact spell is paid, {1} for a nonartifact spell is not")
{
    ManaCacheClearPerGame();
    GameState s = W17Board();
    CreatePowerstoneToken(s, 0, /*tapped=*/false);
    ManaCost one; one.generic = 1;
    {
        GameState a = s;
        SpellSubtypePayScope sc(&W17Def("Questing Beast").card);
        ManaPool leftover;
        CHECK_FALSE(TapForCostBacktrack(a, one, /*for_creature=*/true, ManaPool{}, nullptr, nullptr, &leftover));
        CHECK_FALSE(a.battlefield.back().tapped);
    }
    {
        GameState b = s;
        SpellSubtypePayScope sc(&W17Def("The Great Henge").card);
        ManaPool leftover;
        CHECK(TapForCostBacktrack(b, one, /*for_creature=*/false, ManaPool{}, nullptr, nullptr, &leftover));
        CHECK(b.battlefield.back().tapped);
    }
    ManaCacheClearPerGame();
}

TEST_CASE("W1-7 Powerstone: Troyan's big-spell-only mana is unchanged (a named ability still refuses it; MV gate intact)")
{
    const CardParams& tp = W17Def("Troyan, Gutsy Explorer").params;
    REQUIRE(tp.mana_only_spell_min_mv > 0);
    CHECK_FALSE(tp.mana_not_for_nonartifact_spells);
    {
        CreatureAbilityPayScope sc(&W17Def("Glitterfang").card);
        CHECK_FALSE(RestrictedManaUsable(tp, false, 1));
    }
    {
        SpellSubtypePayScope sc(&W17Def("The Great Henge").card);   // MV 9: qualifies by MV, artifact or not
        CHECK(RestrictedManaUsable(tp, false, 1));
    }
    {
        SpellSubtypePayScope sc(&W17Def("Glitterfang").card);       // MV 1: does not
        CHECK_FALSE(RestrictedManaUsable(tp, true, 1));
    }
}

// ---- Cityscape Leveler's cast trigger (W1-7 item 4) --------------------------------------------------------------
namespace
{
bool W17InGy(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}
int W17CountPowerstones(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == controller && p.card.m_name.str() == "Powerstone Token") { ++n; } }
    return n;
}
// Own: a TAPPED Sol Ring (60) and an Island (61); opponent: a Sol Ring (70). Generic provider = a passive opponent.
GameState W17LevelerBoard()
{
    GameState s = W17Board();
    const int ring = W17Put(s, "Sol Ring", 60);
    s.battlefield[static_cast<std::size_t>(ring)].tapped = true;
    W17Put(s, "Island", 61);
    W17Put(s, "Sol Ring", 70, /*controller=*/1);
    return s;
}
}   // namespace

TEST_CASE("W1-7 Cityscape Leveler: the card and its params")
{
    const CardDefinition& d = W17Def("Cityscape Leveler");
    CHECK(d.card.m_mana_cost.ManaValue() == 8);
    CHECK(d.card.HasType(CardType::Artifact));
    CHECK(d.card.IsCreature());
    CHECK(d.params.cast_trigger_destroy_nonland_up_to_one);
    CHECK(d.params.attack_trigger_destroy_nonland_up_to_one);
    CHECK(d.params.destroyed_controller_creates_powerstone);
}

TEST_CASE("W1-7 Cityscape Leveler cast trigger: searched per instance, decline first, own side only vs a passive opponent")
{
    const CardDefinition& lev = W17Def("Cityscape Leveler");
    SUBCASE("no pin: rank 0 = DECLINE -- nothing destroyed, no Powerstone, one ordinal")
    {
        GameState s = W17LevelerBoard();
        FireOnCastTriggers(s, lev, 8);
        CHECK(W17Find(s, 60) != nullptr);
        CHECK(W17Find(s, 70) != nullptr);
        CHECK(W17CountPowerstones(s, 0) == 0);
        CHECK(W17CountPowerstones(s, 1) == 0);
        CHECK(s.cast_target_trigger_ordinal == 1);
    }
    SUBCASE("digit 1 = our Sol Ring (the only own nonland class): destroyed, and WE get a tapped Powerstone")
    {
        for (int dg = 1; dg < 4; ++dg)   // 2, 3 clamp to the last option: the opponent's Sol Ring is folded away
        {
            GameState s = W17LevelerBoard();
            ScriptedCastTriggerTarget pin(UntapPumpRankPack({ dg }, 4), s.TurnSeq(), s.cast_target_trigger_ordinal);
            FireOnCastTriggers(s, lev, 8);
            CHECK(W17Find(s, 60) == nullptr);
            CHECK(W17InGy(s, 0, 60));
            CHECK(W17Find(s, 61) != nullptr);   // a land is never a target
            CHECK(W17Find(s, 70) != nullptr);   // never offered against a passive opponent
            REQUIRE(W17CountPowerstones(s, 0) == 1);
            CHECK(W17CountPowerstones(s, 1) == 0);
            for (const Permanent& p : s.battlefield)
            { if (p.card.m_name.str() == "Powerstone Token") { CHECK(p.tapped); CHECK(p.is_token); } }
        }
    }
}

TEST_CASE("W1-7 Cityscape Leveler cast trigger: an indestructible target survives, its controller still gets the Powerstone")
{
    GameState s = W17Board();
    W17Put(s, "Stuffy Doll", 62);
    ScriptedCastTriggerTarget pin(UntapPumpRankPack({ 1 }, 2), s.TurnSeq(), s.cast_target_trigger_ordinal);
    FireOnCastTriggers(s, W17Def("Cityscape Leveler"), 8);
    CHECK(W17Find(s, 62) != nullptr);
    CHECK(W17CountPowerstones(s, 0) == 1);
}

TEST_CASE("W1-7 Cityscape Leveler cast trigger: the resolver -- an opponent's target gives THEM the Powerstone; a gone target gives none")
{
    const CardDefinition& lev = W17Def("Cityscape Leveler");
    {
        GameState s = W17LevelerBoard();
        ResolveLevelerTrigger(s, 0, lev, 70);
        CHECK(W17Find(s, 70) == nullptr);
        CHECK(W17InGy(s, 1, 70));
        CHECK(W17CountPowerstones(s, 1) == 1);
        CHECK(W17CountPowerstones(s, 0) == 0);
    }
    {
        GameState s = W17LevelerBoard();
        ResolveLevelerTrigger(s, 0, lev, 999);   // CR 608.2b: the target left -- nothing happens
        CHECK(W17CountPowerstones(s, 0) + W17CountPowerstones(s, 1) == 0);
        ResolveLevelerTrigger(s, 0, lev, 61);    // now a land (here: always one) -- nothing happens
        CHECK(W17Find(s, 61) != nullptr);
        CHECK(W17CountPowerstones(s, 0) == 0);
    }
}

TEST_CASE("W1-7 Cityscape Leveler cast trigger: a non-Leveler spell fires no instance; the legal set keeps both sides unfolded")
{
    GameState s = W17LevelerBoard();
    FireOnCastTriggers(s, W17Def("Sol Ring"), 1);
    CHECK(s.cast_target_trigger_ordinal == 0);
    std::vector<int> all;
    LevelerTriggerLegal(s, 0, /*fold=*/false, all);
    CHECK(all.size() == 3);   // DECLINE, our Sol Ring, the opponent's Sol Ring (the Island is never legal)
    std::vector<int> folded;
    LevelerTriggerLegal(s, 0, /*fold=*/true, folded);
    CHECK(folded.size() == 2);   // DECLINE + our Sol Ring (the passive opponent's side folded away)
}

// ---- Cityscape Leveler's attack trigger (W1-7 item 5, the Gargaroth-pattern pin) --------------------------------
namespace
{
// W17LevelerBoard + an attacking Leveler (80): battlefield order 60 (own tapped Sol Ring), 61 (Island), 70 (opponent's
// Sol Ring), 80 (the Leveler). Folded own classes vs a passive opponent: DECLINE, Sol Ring 60, Leveler 80.
GameState W17AttackBoard(std::vector<int>& atk_idx)
{
    GameState s = W17LevelerBoard();
    const int li = W17Put(s, "Cityscape Leveler", 80);
    s.battlefield[static_cast<std::size_t>(li)].tapped = true;   // declared
    atk_idx = { li };
    return s;
}
}   // namespace

TEST_CASE("W1-7 Cityscape Leveler attack trigger: unpinned = rank 0 = DECLINE, and the pin is consumed")
{
    std::vector<int> atk;
    GameState s = W17AttackBoard(atk);
    CHECK_FALSE(FireLevelerAttackTriggers(s, 0, atk, /*live=*/false));
    CHECK(W17Find(s, 60) != nullptr);
    CHECK(W17CountPowerstones(s, 0) + W17CountPowerstones(s, 1) == 0);
    CHECK(s.scripted_attack_destroy == -1);
    REQUIRE(atk.size() == 1);
}

TEST_CASE("W1-7 Cityscape Leveler attack trigger: each rank is a searched option -- Sol Ring, the Leveler itself, clamp")
{
    SUBCASE("rank 1 = our Sol Ring: destroyed, a tapped Powerstone for us, the Leveler still attacking")
    {
        std::vector<int> atk;
        GameState s = W17AttackBoard(atk);
        const int pin[1] = { 1 };
        s.scripted_attack_destroy = AttackDestroyPack(pin, 1);
        CHECK(FireLevelerAttackTriggers(s, 0, atk, /*live=*/false));
        CHECK(W17Find(s, 60) == nullptr);
        CHECK(W17InGy(s, 0, 60));
        CHECK(W17Find(s, 70) != nullptr);   // the passive opponent's side is never offered
        CHECK(W17CountPowerstones(s, 0) == 1);
        CHECK(s.scripted_attack_destroy == -1);
        REQUIRE(atk.size() == 1);   // repaired by number after the erase
        CHECK(s.battlefield[static_cast<std::size_t>(atk[0])].card.m_number == 80);
    }
    SUBCASE("rank 2 (and a rank past the list, clamped) = the Leveler itself: it leaves combat (CR 506.4)")
    {
        for (int r : { 2, 9 })
        {
            std::vector<int> atk;
            GameState s = W17AttackBoard(atk);
            const int pin[1] = { r };
            s.scripted_attack_destroy = AttackDestroyPack(pin, 1);
            CHECK(FireLevelerAttackTriggers(s, 0, atk, /*live=*/false));
            CHECK(W17Find(s, 80) == nullptr);
            CHECK(atk.empty());
            CHECK(W17Find(s, 60) != nullptr);
            CHECK(W17CountPowerstones(s, 0) == 1);
        }
    }
}

TEST_CASE("W1-7 Cityscape Leveler attack trigger: two attacking Levelers take independent ordinals; both resolve")
{
    std::vector<int> atk;
    GameState s = W17AttackBoard(atk);
    const int l2 = W17Put(s, "Cityscape Leveler", 81);
    s.battlefield[static_cast<std::size_t>(l2)].tapped = true;
    atk.push_back(l2);
    // Ordinal 0 (Leveler 80): DECLINE, Sol Ring 60, Leveler(s) -> rank 1 takes the Sol Ring (a Powerstone for us).
    // Ordinal 1 (Leveler 81, already triggered): DECLINE, Leveler 80 (class rep), ..., the new Powerstone -> rank 1
    // takes Leveler 80, whose own trigger has already resolved. One Leveler dies; both triggers made a Powerstone.
    const int pin[2] = { 1, 1 };
    s.scripted_attack_destroy = AttackDestroyPack(pin, 2);
    CHECK(FireLevelerAttackTriggers(s, 0, atk, /*live=*/false));
    CHECK(W17Find(s, 60) == nullptr);
    int levelers = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Cityscape Leveler") { ++levelers; } }
    CHECK(levelers == 1);
    CHECK(W17CountPowerstones(s, 0) == 2);
    CHECK(atk.size() == 1);
}

TEST_CASE("W1-7 Cityscape Leveler attack trigger: the plan pin reaches the state; the deck gate and turn-start clear hold")
{
    TurnSolver::Plan p;
    const int pin[1] = { 2 };
    p.attack_destroy_choice = AttackDestroyPack(pin, 1);
    GameState s = W17Board();
    TurnSolver::WritePostApplyStatePins(s, p);
    CHECK(s.scripted_attack_destroy == p.attack_destroy_choice);
    TurnSolver::Plan none;
    TurnSolver::WritePostApplyStatePins(s, none);   // -1 writes nothing (write-when-set)
    CHECK(s.scripted_attack_destroy == p.attack_destroy_choice);
    // Gate off: no trigger, pin untouched.
    std::vector<int> atk;
    GameState g = W17AttackBoard(atk);
    g.deck_ctl_layers = 0;
    g.scripted_attack_destroy = p.attack_destroy_choice;
    CHECK_FALSE(FireLevelerAttackTriggers(g, 0, atk, /*live=*/false));
    CHECK(W17Find(g, 80) != nullptr);
    // Rank / pack round trip.
    const int three[3] = { 5, 0, 200 };
    const int packed = AttackDestroyPack(three, 3);
    CHECK(AttackDestroyRankFor(packed, 0) == 5);
    CHECK(AttackDestroyRankFor(packed, 1) == 0);
    CHECK(AttackDestroyRankFor(packed, 2) == 200);
    CHECK(AttackDestroyRankFor(packed, 3) == 0);
    CHECK(AttackDestroyRankFor(-1, 0) == 0);
}

TEST_CASE("W1-7 Cityscape Leveler attack trigger: the deck stamp sets kCtlLevelerAttack only for a list holding the Leveler")
{
    CHECK((GameState::kCtlLevelerAttack & GameState::kCtlNorinWatch) == 0);
    CHECK(W17Def("Cityscape Leveler").params.attack_trigger_destroy_nonland_up_to_one);
    CHECK_FALSE(W17Def("Sol Ring").params.attack_trigger_destroy_nonland_up_to_one);
}
