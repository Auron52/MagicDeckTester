// Unit tests for the Planeswalkers deck, batch C1 (2026-12-24):
//   * Karn Liberated: +4 target player exiles a hand card (the opponent picks by the cleanup rule; ours is searched);
//     -3 exile target permanent (enumerated at opponent permanents under the free-turn lens); -14 not modelled.
//   * Kaya, Orzhov Usurper: +1 exile up to two cards from a single graveyard (+2 life on a creature card); -1 exile a
//     nonland permanent with mana value <= 1; -5 damage = cards the target owns in exile, and that much life.
//   * Jace, the Mind Sculptor: +2 look at the top card, may bottom it; 0 Brainstorm; -1 bounce a creature; -12 exile
//     the target's library, its hand shuffled in.
//   * Liliana of the Veil: +1 each player discards; -2 target player sacrifices a creature; -6 piles.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& C1Def(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card C1Card(const char* name, int number)
{
    Card c = C1Def(name).card;
    c.m_number = number;
    return c;
}
int C1Put(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = C1Card(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int C1PutWalker(GameState& s, const char* name, int number, int loyalty)
{
    const int i = C1Put(s, name, number);
    s.battlefield[static_cast<std::size_t>(i)].loyalty = loyalty;
    s.battlefield[static_cast<std::size_t>(i)].counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    return i;
}
GameState C1Base()
{
    C1Def("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 2412;
    return s;
}
const Permanent* C1Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int C1Ability(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
std::vector<Action> C1Activations(const GameState& s, int walker_number, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker_number && a.loyalty_ability == ability)
        { out.push_back(a); }
    }
    return out;
}
constexpr int kOpp = opponentdeck::kNumberBase;   // the opponent's card band
}  // namespace

TEST_CASE("Planeswalkers batch C1: card data")
{
    const CardDefinition& karn = C1Def("Karn Liberated");
    CHECK(karn.card.m_mana_cost.ManaValue() == 7);
    CHECK(karn.params.loyalty_start == 6);
    CHECK(C1Ability(karn, "target_player_exiles_hand_card") == 0);
    CHECK(karn.params.loyalty_abilities[0].target_player);
    CHECK(C1Ability(karn, "restart_game_unmodelled") == 2);
    const CardDefinition& kaya = C1Def("Kaya, Orzhov Usurper");
    CHECK(kaya.card.m_mana_cost.ManaValue() == 3);
    CHECK(kaya.params.loyalty_start == 3);
    CHECK(kaya.params.loyalty_abilities[0].amount == 2);
    CHECK(kaya.params.loyalty_abilities[2].target_player);
    const CardDefinition& jace = C1Def("Jace, the Mind Sculptor");
    CHECK(jace.card.m_mana_cost.blue == 2);
    CHECK(jace.params.loyalty_abilities.size() == 4);
    CHECK(jace.params.loyalty_abilities[1].delta == 0);
    CHECK(jace.params.loyalty_abilities[1].amount == 3);
    const CardDefinition& lili = C1Def("Liliana of the Veil");
    CHECK(lili.card.m_mana_cost.black == 2);
    CHECK(lili.params.loyalty_abilities[2].delta == -6);
}

TEST_CASE("Karn Liberated +4: the opponent exiles its own pick; at us the named card; owned exile counts")
{
    const CardDefinition& karn = C1Def("Karn Liberated");
    const int ab = C1Ability(karn, "target_player_exiles_hand_card");
    GameState s = C1Base();
    C1PutWalker(s, "Karn Liberated", 20, 6);
    s.players[1].hand.push_back(C1Card("Forest", kOpp + 1));
    s.players[1].hand.push_back(C1Card("Lightning Bolt", kOpp + 2));
    s.players[1].hand.push_back(C1Card("Llanowar Elves", kOpp + 3));
    ApplyLoyaltyAbility(s, 0, 20, ab, 0, std::string(), false, -1, /*player_target=*/1);
    CHECK(s.players[1].hand.size() == 2);
    CHECK(OwnedExileCount(s, 1) == 1);
    CHECK(OwnedExileCount(s, 0) == 0);
    CHECK(C1Find(s, 20)->loyalty == 10);

    GameState t = C1Base();
    C1PutWalker(t, "Karn Liberated", 20, 6);
    t.players[0].hand.push_back(C1Card("Forest", 1));
    t.players[0].hand.push_back(C1Card("Lightning Bolt", 2));
    ApplyLoyaltyAbility(t, 0, 20, ab, 0, std::string("Lightning Bolt"), false, -1, /*player_target=*/0);
    REQUIRE(t.players[0].hand.size() == 1);
    CHECK(t.players[0].hand[0].m_name == "Forest");
    CHECK(OwnedExileCount(t, 0) == 1);
}

TEST_CASE("Karn Liberated -3: exiles the pinned opponent permanent; enumerated at opponent permanents only")
{
    const CardDefinition& karn = C1Def("Karn Liberated");
    const int ab = C1Ability(karn, "exile_target_permanent");
    GameState s = C1Base();
    C1PutWalker(s, "Karn Liberated", 20, 6);
    C1Put(s, "Forest", 21, 0);
    C1Put(s, "Forest", kOpp + 1, 1);
    C1Put(s, "Forest", kOpp + 2, 1);   // identical to kOpp+1: one identity class
    C1Put(s, "Llanowar Elves", kOpp + 3, 1);
    const std::vector<Action> acts = C1Activations(s, 20, ab);
    CHECK(acts.size() == 2);   // the Forest class + the Elves; never our own Forest / Karn
    for (const Action& a : acts) { CHECK(a.enchant_target >= kOpp); }
    ApplyLoyaltyAbility(s, 0, 20, ab, kOpp + 3, std::string(), false, -1, 0);
    CHECK(C1Find(s, kOpp + 3) == nullptr);
    CHECK(OwnedExileCount(s, 1) == 1);
    CHECK(C1Find(s, 20)->loyalty == 3);
    // -14 is never enumerated and never resolves.
    const int restart = C1Ability(karn, "restart_game_unmodelled");
    GameState t = C1Base();
    C1PutWalker(t, "Karn Liberated", 20, 20);
    CHECK(C1Activations(t, 20, restart).empty());
    ApplyLoyaltyAbility(t, 0, 20, restart);
    CHECK(C1Find(t, 20)->loyalty == 20);
}

TEST_CASE("Kaya +1 exiles up to two cards from one graveyard and gains 2 on a creature; -5 reads owned exile")
{
    const CardDefinition& kaya = C1Def("Kaya, Orzhov Usurper");
    const int plus = C1Ability(kaya, "exile_from_single_graveyard_gain_if_creature");
    const int ult = C1Ability(kaya, "damage_target_player_owned_exile_gain");
    GameState s = C1Base();
    C1PutWalker(s, "Kaya, Orzhov Usurper", 20, 5);
    s.players[1].graveyard.push_back(C1Card("Llanowar Elves", kOpp + 1));
    s.players[1].graveyard.push_back(C1Card("Lightning Bolt", kOpp + 2));
    s.players[1].graveyard.push_back(C1Card("Forest", kOpp + 3));
    ApplyLoyaltyAbility(s, 0, 20, plus, 0, std::string(), false, /*count=*/2, /*player_target=*/1);
    CHECK(s.players[1].graveyard.size() == 1);
    CHECK(OwnedExileCount(s, 1) == 2);
    CHECK(s.players[0].life == 22);   // the Elves went
    CHECK(C1Find(s, 20)->loyalty == 6);
    s.battlefield[0].loyalty_activated_this_turn = false;
    ApplyLoyaltyAbility(s, 0, 20, ult, 0, std::string(), false, -1, 1);
    CHECK(s.players[1].life == 18);
    CHECK(s.players[0].life == 24);
    CHECK(C1Find(s, 20)->loyalty == 1);
}

TEST_CASE("Kaya +1 options: the opponent's graveyard at full count, ours one creature card")
{
    const CardDefinition& kaya = C1Def("Kaya, Orzhov Usurper");
    const int plus = C1Ability(kaya, "exile_from_single_graveyard_gain_if_creature");
    GameState s = C1Base();
    C1PutWalker(s, "Kaya, Orzhov Usurper", 20, 3);
    s.players[1].graveyard.push_back(C1Card("Llanowar Elves", kOpp + 1));
    s.players[1].graveyard.push_back(C1Card("Forest", kOpp + 2));
    s.players[0].graveyard.push_back(C1Card("Llanowar Elves", 3));
    const std::vector<Action> acts = C1Activations(s, 20, plus);
    REQUIRE(acts.size() == 2);
    CHECK(acts[0].player_target == 1);
    CHECK(acts[0].chosen_x == 3);   // two cards
    CHECK(acts[1].player_target == 0);
    CHECK(acts[1].chosen_x == 2);   // one creature card
}

TEST_CASE("Kaya -1 exiles a nonland permanent of mana value <= 1, never a land")
{
    const CardDefinition& kaya = C1Def("Kaya, Orzhov Usurper");
    const int ab = C1Ability(kaya, "exile_target_nonland_permanent_mv_le");
    GameState s = C1Base();
    C1PutWalker(s, "Kaya, Orzhov Usurper", 20, 3);
    C1Put(s, "Forest", kOpp + 1, 1);
    C1Put(s, "Llanowar Elves", kOpp + 2, 1);
    const std::vector<Action> acts = C1Activations(s, 20, ab);
    REQUIRE(acts.size() == 1);
    CHECK(acts[0].enchant_target == kOpp + 2);
    ApplyLoyaltyAbility(s, 0, 20, ab, kOpp + 2);
    CHECK(C1Find(s, kOpp + 2) == nullptr);
    CHECK(C1Find(s, kOpp + 1) != nullptr);
    CHECK(C1Find(s, 20)->loyalty == 2);
}

TEST_CASE("Jace +2 keeps or bottoms the top card; 0 is Brainstorm; -1 bounces to the owner's hand")
{
    const CardDefinition& jace = C1Def("Jace, the Mind Sculptor");
    const int plus = C1Ability(jace, "look_top_target_player_may_bottom");
    const int zero = C1Ability(jace, "draw_put_back_from_hand");
    const int minus = C1Ability(jace, "bounce_target_creature");
    GameState s = C1Base();
    C1PutWalker(s, "Jace, the Mind Sculptor", 20, 3);
    s.players[0].library.push_back(C1Card("Forest", 1));
    s.players[0].library.push_back(C1Card("Island", 2));
    s.players[0].library.push_back(C1Card("Lightning Bolt", 3));
    ApplyLoyaltyAbility(s, 0, 20, plus, 0, std::string(), false, /*count=*/1, /*player_target=*/0);   // bottom
    CHECK(s.players[0].library.front().m_number == 2);
    CHECK(s.players[0].library[s.players[0].library.size() - 1].m_number == 1);
    CHECK(C1Find(s, 20)->loyalty == 5);

    GameState t = C1Base();
    C1PutWalker(t, "Jace, the Mind Sculptor", 20, 3);
    for (int i = 1; i <= 5; ++i) { t.players[0].library.push_back(C1Card("Forest", i)); }
    t.players[0].hand.push_back(C1Card("Lightning Bolt", 9));
    ApplyLoyaltyAbility(t, 0, 20, zero);
    CHECK(t.players[0].hand.size() == 2);      // 1 + 3 - 2
    CHECK(t.players[0].library.size() == 4);   // 5 - 3 + 2
    CHECK(C1Find(t, 20)->loyalty == 3);

    GameState u = C1Base();
    C1PutWalker(u, "Jace, the Mind Sculptor", 20, 3);
    C1Put(u, "Llanowar Elves", kOpp + 1, 1);
    const std::vector<Action> acts = C1Activations(u, 20, minus);
    REQUIRE(acts.size() == 1);
    ApplyLoyaltyAbility(u, 0, 20, minus, kOpp + 1);
    CHECK(C1Find(u, kOpp + 1) == nullptr);
    REQUIRE(u.players[1].hand.size() == 1);
    CHECK(u.players[1].hand[0].m_number == kOpp + 1);
}

TEST_CASE("Jace -12 exiles the opponent's library and shuffles its hand in")
{
    const CardDefinition& jace = C1Def("Jace, the Mind Sculptor");
    const int ult = C1Ability(jace, "exile_library_shuffle_hand_in");
    GameState s = C1Base();
    s.opponent_library_dealt = true;
    C1PutWalker(s, "Jace, the Mind Sculptor", 20, 12);
    for (int i = 1; i <= 4; ++i) { s.players[1].library.push_back(C1Card("Forest", kOpp + i)); }
    s.players[1].hand.push_back(C1Card("Lightning Bolt", kOpp + 10));
    s.players[1].hand.push_back(C1Card("Island", kOpp + 11));
    ApplyLoyaltyAbility(s, 0, 20, ult, 0, std::string(), false, -1, 1);
    CHECK(s.players[1].hand.empty());
    CHECK(s.players[1].library.size() == 2);
    CHECK(OwnedExileCount(s, 1) == 4);
    CHECK_FALSE(s.opponent_decked);
}

// The human `sacrifice` board click of Liliana's -2 (the Consuming Vapors resolution). It is asked only when the ability
// targets US and we control two or more creatures; audit_viewer_decisions.py's STATE_GATED_TYPES entry cites this test.
TEST_CASE("Liliana -2 on ourselves in human play: the sacrifice choice is surfaced with every creature")
{
    const int edict = C1Ability(C1Def("Liliana of the Veil"), "target_player_sacrifices_creature");
    std::vector<std::vector<int>> asked;
    BounceChooser fn = [&](const GameState& st, int, const std::string&, const std::vector<int>& legal, int) -> int
    {
        std::vector<int> nums;
        for (int i : legal) { nums.push_back(st.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        asked.push_back(nums);
        return static_cast<int>(nums.size()) - 1;   // not the default (the first)
    };
    const auto run = [&](GameState& s, int target_player)
    {
        BounceChooser* const saved = g_play_sacrifice_chooser;
        g_play_sacrifice_chooser = &fn;
        ApplyLoyaltyAbility(s, 0, 20, edict, 0, std::string(), false, -1, target_player);
        g_play_sacrifice_chooser = saved;
    };

    GameState two = C1Base();
    C1PutWalker(two, "Liliana of the Veil", 20, 3);
    C1Put(two, "Birds of Paradise", 30);
    C1Put(two, "Llanowar Elves", 31);
    C1Put(two, "Llanowar Elves", kOpp + 1, 1);
    run(two, 0);
    REQUIRE(asked.size() == 1);
    CHECK(asked[0] == std::vector<int>{ 30, 31 });    // both of ours, never the opponent's
    CHECK(C1Find(two, 30) != nullptr);
    CHECK(C1Find(two, 31) == nullptr);                // the click decides
    CHECK(C1Find(two, kOpp + 1) != nullptr);
    CHECK(C1Find(two, 20)->loyalty == 1);

    asked.clear();
    GameState one = C1Base();
    C1PutWalker(one, "Liliana of the Veil", 20, 3);
    C1Put(one, "Birds of Paradise", 30);
    run(one, 0);
    CHECK(asked.empty());                             // one creature: a forced pick
    CHECK(C1Find(one, 30) == nullptr);

    GameState opp = C1Base();
    C1PutWalker(opp, "Liliana of the Veil", 20, 3);
    C1Put(opp, "Birds of Paradise", 30);
    C1Put(opp, "Birds of Paradise", kOpp + 1, 1);
    C1Put(opp, "Llanowar Elves", kOpp + 2, 1);
    run(opp, 1);
    CHECK(asked.empty());                             // the opponent chooses its own creature
    CHECK(C1Find(opp, 30) != nullptr);
}

TEST_CASE("Liliana +1: each player discards (ours pinned); -2 the opponent sacrifices; -6 piles")
{
    const CardDefinition& lili = C1Def("Liliana of the Veil");
    const int plus = C1Ability(lili, "each_player_discards_one");
    const int edict = C1Ability(lili, "target_player_sacrifices_creature");
    const int piles = C1Ability(lili, "separate_piles_target_player_sacrifices");
    GameState s = C1Base();
    C1PutWalker(s, "Liliana of the Veil", 20, 3);
    s.players[0].hand.push_back(C1Card("Forest", 1));
    s.players[0].hand.push_back(C1Card("Lightning Bolt", 2));
    s.players[1].hand.push_back(C1Card("Island", kOpp + 1));
    const std::vector<Action> acts = C1Activations(s, 20, plus);
    CHECK(acts.size() == 2);   // one per distinct hand name
    ApplyLoyaltyAbility(s, 0, 20, plus, 0, std::string("Lightning Bolt"));
    REQUIRE(s.players[0].hand.size() == 1);
    CHECK(s.players[0].hand[0].m_name == "Forest");
    CHECK(s.players[1].hand.empty());
    CHECK(C1Find(s, 20)->loyalty == 4);

    GameState t = C1Base();
    C1PutWalker(t, "Liliana of the Veil", 20, 3);
    C1Put(t, "Llanowar Elves", kOpp + 1, 1);
    ApplyLoyaltyAbility(t, 0, 20, edict, 0, std::string(), false, -1, 1);
    CHECK(C1Find(t, kOpp + 1) == nullptr);
    CHECK(C1Find(t, 20)->loyalty == 1);

    // -6 at the opponent: pile A = 1 land + 0 nonland, pile B = 2 lands + 1 nonland -> it keeps B (more lands).
    GameState u = C1Base();
    C1PutWalker(u, "Liliana of the Veil", 20, 6);
    C1Put(u, "Forest", kOpp + 1, 1);
    C1Put(u, "Forest", kOpp + 2, 1);
    C1Put(u, "Forest", kOpp + 3, 1);
    C1Put(u, "Llanowar Elves", kOpp + 4, 1);
    ApplyLoyaltyAbility(u, 0, 20, piles, 0, std::string(), false, /*count=*/1 * 64 + 0, 1);
    CHECK(C1Find(u, kOpp + 4) != nullptr);
    int lands = 0;
    for (const Permanent& p : u.battlefield) { if (p.controller_index == 1 && p.card.IsLand()) { ++lands; } }
    CHECK(lands == 2);
    // The split variants are deduplicated by outcome: L=3, N=1 -> kept (lands, nonlands) outcomes.
    GameState v = C1Base();
    C1PutWalker(v, "Liliana of the Veil", 20, 6);
    C1Put(v, "Forest", kOpp + 1, 1);
    C1Put(v, "Llanowar Elves", kOpp + 2, 1);
    const std::vector<Action> pv = C1Activations(v, 20, piles);
    // L=1, N=1: splits (0,0)->keeps B(1,1), (0,1)->keeps B(1,0), (1,0)->keeps A(1,0) dup, (1,1)->keeps A(1,1) dup.
    // (The test state routes no deck provider, so the default admits the self target too: one option, no pins.)
    int opp = 0, self = 0;
    for (const Action& a : pv)
    {
        if (a.player_target == 1) { ++opp; CHECK(a.chosen_x >= 1); }
        else { ++self; CHECK(a.chosen_x == 0); }
    }
    CHECK(opp == 2);
    CHECK(self <= 1);
}

TEST_CASE("Planeswalkers provider: batch C1 target-player prunes")
{
    PlaneswalkersProvider prov;
    GameState s = C1Base();
    const CardDefinition& karn = C1Def("Karn Liberated");
    const CardDefinition& kaya = C1Def("Kaya, Orzhov Usurper");
    const CardDefinition& jace = C1Def("Jace, the Mind Sculptor");
    const CardDefinition& lili = C1Def("Liliana of the Veil");
    CHECK(prov.OffersLoyaltyTargetPlayer(s, karn, 0, 1));
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, karn, 0, 0));
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, kaya, 2, 0));
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, jace, 3, 0));
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, lili, 1, 0));
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, lili, 2, 0));
    // Jace +2: self always; the opponent only while the free-turn rule is armed -- and (batch E, USER ruling 16) only on a
    // turn where the lock is reachable (freeturn::LockReachableThisTurn; test_planeswalkers_batch_e.cpp covers the bound).
    CHECK(prov.OffersLoyaltyTargetPlayer(s, jace, 0, 0));
    s.deck_has_free_turn = false;
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, jace, 0, 1));
    s.deck_has_free_turn = true;
    s.opponent_plays_lands = false;   // no real opponent: the lock can never hold
    CHECK_FALSE(prov.OffersLoyaltyTargetPlayer(s, jace, 0, 1));
    s.opponent_plays_lands = true;    // a real opponent with no land, no hand, no creature: locked already
    CHECK(prov.OffersLoyaltyTargetPlayer(s, jace, 0, 1) == FreeTurnsOn());
}

TEST_CASE("Planeswalkers batch C1: free-turn trait audit and the opponent-zone readers")
{
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Planeswalkers/Planeswalkers.cod"));
    CHECK(GoldFishRunner::DeckMayLockOpponent(d));
    CHECK(GoldFishRunner::DeckTouchesOpponentZones(d, false));   // Jace +2 / -12
    CHECK_FALSE(GoldFishRunner::DeckLockNeedsLandStrip(d));      // Karn +4 / Liliana +1 take hand cards
    CHECK((GoldFishRunner::DeckGraveyardReaders(d) & GyR_AllNames) != 0u);   // Kaya
}
