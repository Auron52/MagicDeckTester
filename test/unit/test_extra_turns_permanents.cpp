#include <doctest/doctest.h>
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/LandPlay.h"
#include "ai/ManaPayment.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "mtg_test_seam.h"
#include "name_only.h"
#include "core/UpkeepPriority.h"
#include "core/EffectHandler.h"

namespace {
void Load()
{
    static const bool ready = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(ready);
}
const CardDefinition& Def(const char* name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}
Card Copy(const char* name, int id)
{
    Card c = Def(name).card;
    c.m_number = id;
    return c;
}
void Put(GameState& s, const char* name, int id, bool tapped = false)
{
    Permanent p;
    p.card = Copy(name, id);
    p.owner_index = p.controller_index = 0;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}
}

TEST_CASE("Extra Turns Lens imprints a physical Snow Island and adds ordinary blue")
{
    Load();
    GameState s;
    Put(s, "Extraplanar Lens", 10);
    Put(s, "Snow-Covered Island", 11);
    Put(s, "Snow-Covered Island", 12);
    FireOwnEtbTriggers(s, 0, 0, "", 11);
    REQUIRE(s.battlefield.size() == 2);
    CHECK(s.exile.size() == 1);
    CHECK(s.exile.front().m_number == 11);
    CHECK(s.battlefield.front().lens_imprinted_land.str() == "Snow-Covered Island");
    ManaPool projected;
    AddSourceToPool(projected, s, Def("Snow-Covered Island"), -1, &s.battlefield.back());
    CHECK(projected.blue == 2);
    CHECK(projected.snow_units == 1);
    GameState paid = s;
    REQUIRE(Def("Temporal Mastery").params.miracle_cost.has_value());
    CHECK(TapForCostDirect(paid, *Def("Temporal Mastery").params.miracle_cost, false));
    CHECK(paid.battlefield.back().tapped);
    ManaPool actual;
    TapSourceIntoFloat(s, 0, s.battlefield.back(), Def("Snow-Covered Island"),
                       Color::Blue, actual, nullptr, false);
    CHECK(actual.blue == 2);
    CHECK(s.battlefield.back().tapped);
}

TEST_CASE("Extra Turns searched Lens imprint gives the rollout its future mana")
{
    Load();
    GameState s;
    s.turn_number = 4;
    for (int i = 0; i < 4; ++i) { Put(s, "Snow-Covered Island", 11 + i); }
    s.players[0].hand.push_back(Copy("Extraplanar Lens", 20));
    TurnSolver::Plan p;
    p.land_decided = true;
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = "Extraplanar Lens";
    a.chosen_x = 11;
    p.actions.push_back(a);
    TurnSolver::ApplyPlan(s, p, true);
    REQUIRE(s.exile.size() == 1);
    CHECK(s.exile.front().m_number == 11);
    int snow = 0;
    for (Permanent& perm : s.battlefield)
    {
        if (perm.card.m_name == "Snow-Covered Island") { ++snow; perm.tapped = false; }
    }
    CHECK(snow == 3);
    CHECK(AvailableManaPool(s).Total() == 6);
}

TEST_CASE("Extra Turns search stops on an opponent draw loss before another extra turn")
{
    GameState s;
    s.turn_number = 4;
    s.extra_turns_taken = 15;
    s.pending_extra_turns = 4;
    s.in_extra_turn = true;
    s.opponent_decked = true;
    const TurnSolver::SearchLine line = TurnSolver::FullSearchLine(s, 5, 8, false);
    CHECK(line.win_turn == 4);

    // Both libraries can fail on the same boundary. Our failed draw makes this
    // a loss and must also terminate before searching the pending extra turns.
    s.player_lost_on_draw = true;
    const TurnSolver::SearchLine both_decked = TurnSolver::FullSearchLine(s, 5, 8, false);
    CHECK(both_decked.win_turn == 9);
}

TEST_CASE("Extra Turns orders a mana-beneficial Lens before Stone with Horn and a turn spell")
{
    Load();
    ExtraTurnsProvider policy;
    GameState s;
    s.m_provider = &policy;
    s.turn_number = 5;
    Put(s, "Snow-Covered Island", 100, true); // imprint a land already tapped
    for (int i = 0; i < 8; ++i) { Put(s, "Snow-Covered Island", 101 + i); }
    auto cast = [&](const char* name, int id)
    {
        s.players[0].hand.push_back(Copy(name, id));
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = name;
        a.def = &Def(name);
        a.cost = a.def->card.m_mana_cost;
        if (a.def->params.lens_imprint_land) { a.chosen_x = 100; }
        return a;
    };
    const std::vector<Action> acts{
        cast("Mind Stone", 20), cast("Extraplanar Lens", 21),
        cast("Horn of Greed", 22), cast("Time Warp", 23)};
    std::vector<int> order{0, 1, 2, 3};
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, order));
    policy.ArrangeCastOrder(s, acts, order);
    CHECK(order == std::vector<int>{1, 0, 2, 3});
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, order));
    std::vector<Action> decline = acts;
    decline[1].chosen_x = 0;
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(s, decline, order));
    std::vector<int> decline_order{0, 1, 2, 3};
    policy.ArrangeCastOrder(s, decline, decline_order);
    CHECK(decline_order == std::vector<int>{0, 1, 2, 3});
    std::vector<int> no_horn{0, 1, 3};
    policy.ArrangeCastOrder(s, acts, no_horn);
    CHECK(no_horn == std::vector<int>{1, 0, 3});
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, no_horn));
    GameState before_drop = s;
    before_drop.battlefield.back().tapped = true; // seven available Islands until the drop
    std::vector<int> land_after_horn{0, 1, 2, 3};
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(before_drop, acts, {1, 0, 2, 3}));
    policy.ArrangeCastOrder(before_drop, acts, land_after_horn);
    CHECK(land_after_horn == std::vector<int>{1, 0, 2, 3});
    CHECK(TurnSolver::OrderPaysSequentially(before_drop, acts, {1, 0, 2}));
    Put(before_drop, "Snow-Covered Island", 109); // the land played after Horn
    CHECK(TurnSolver::OrderPaysSequentially(before_drop, acts, land_after_horn));
}

TEST_CASE("Extra Turns chain trial takes Emrakul and protects Ulamog's attack turn")
{
    Load();
    ExtraTurnsProvider policy;
    GameState s;
    for (int i = 0; i < 15; ++i) { Put(s, "Snow-Covered Island", 100 + i); }
    s.players[0].hand.push_back(Copy("Emrakul, the Aeons Torn", 1));
    CHECK_FALSE(policy.ExtraTurnChainFinisherPlanAllowed(s, false, false, true));
    CHECK(policy.ExtraTurnChainFinisherPlanAllowed(s, true, false, false));

    s.players[0].hand.clear();
    CHECK_FALSE(policy.ExtraTurnChainFinisherPlanAllowed(s, false, true, false));
    CHECK(policy.ExtraTurnChainFinisherPlanAllowed(s, false, true, true));
    s.pending_extra_turns = 1;
    CHECK(policy.ExtraTurnChainFinisherPlanAllowed(s, false, true, false));
}

TEST_CASE("Extra Turns cleanup buckets pitch surplus engines before chain spells and finishers")
{
    Load();
    ExtraTurnsProvider policy;
    GameState s;
    for (int i = 0; i < 8; ++i) { Put(s, "Snow-Covered Island", 100 + i); }
    Put(s, "Howling Mine", 200);
    Put(s, "Horn of Greed", 201);
    Put(s, "Horn of Greed", 203);
    Put(s, "Extraplanar Lens", 202);
    s.battlefield.back().lens_imprinted_land = Def("Snow-Covered Island").card.m_name;
    const char* names[] = {"Emrakul, the Aeons Torn", "Ulamog, the Ceaseless Hunger",
                           "Time Warp", "Walk the Aeons", "Horn of Greed", "Howling Mine",
                           "Extraplanar Lens", "Myriad Landscape", "Snow-Covered Island"};
    for (int i = 0; i < 9; ++i) { s.players[0].hand.push_back(NameOnly(names[i], 300 + i)); }
    const std::vector<int> order = policy.CleanupDiscardCandidates(s, nullptr);
    REQUIRE(order.size() == 9);
    CHECK(s.players[0].hand[static_cast<std::size_t>(order[0])].m_name == "Horn of Greed");
    CHECK(s.players[0].hand[static_cast<std::size_t>(order[1])].m_name == "Howling Mine");
    CHECK(s.players[0].hand[static_cast<std::size_t>(order[2])].m_name == "Extraplanar Lens");
    for (int i = 0; i < 5; ++i)
    {
        const auto& name = s.players[0].hand[static_cast<std::size_t>(order[i])].m_name;
        CHECK(name != "Emrakul, the Aeons Torn");
        CHECK(name != "Ulamog, the Ceaseless Hunger");
        CHECK(name != "Time Warp");
        CHECK(name != "Walk the Aeons");
    }

    GameState early;
    early.players[0].hand.push_back(NameOnly("Horn of Greed", 401));
    early.players[0].hand.push_back(NameOnly("Howling Mine", 402));
    early.players[0].hand.push_back(NameOnly("Horn of Greed", 403));
    early.players[0].hand.push_back(NameOnly("Howling Mine", 404));
    early.players[0].hand.push_back(NameOnly("Temporal Manipulation", 405));
    const std::vector<int> early_order = policy.CleanupDiscardCandidates(early, nullptr);
    REQUIRE(early_order.size() == 5);
    CHECK(early_order[0] == 2); // fourth engine is spare; both Mines are kept
    CHECK(early_order.back() == 4); // an extra turn is never a spare engine

    GameState horn_only;
    for (int i = 0; i < 3; ++i) { Put(horn_only, "Horn of Greed", 450 + i); }
    horn_only.players[0].hand.push_back(NameOnly("Howling Mine", 453));
    horn_only.players[0].hand.push_back(NameOnly("Horn of Greed", 454));
    const std::vector<int> horn_only_order = policy.CleanupDiscardCandidates(horn_only, nullptr);
    REQUIRE(horn_only_order.size() == 2);
    CHECK(horn_only_order[0] == 1); // keep Mine as the upgrade to three Horns

    GameState flooded_chain;
    flooded_chain.players[0].hand.push_back(NameOnly("Emrakul, the Aeons Torn", 470));
    flooded_chain.players[0].hand.push_back(NameOnly("Ulamog, the Ceaseless Hunger", 471));
    for (int i = 0; i < 6; ++i)
    { flooded_chain.players[0].hand.push_back(NameOnly("Time Warp", 472 + i)); }
    flooded_chain.players[0].hand.push_back(NameOnly("Walk the Aeons", 478));
    flooded_chain.players[0].hand.push_back(NameOnly("Expropriate", 479));
    const std::vector<int> flooded_order = policy.CleanupDiscardCandidates(flooded_chain, nullptr);
    REQUIRE(flooded_order.size() == 10);
    for (int i = 0; i < 5; ++i)
    { CHECK(flooded_order[static_cast<std::size_t>(i)] >= 2); }
    CHECK(flooded_order[5] == 1); // Ulamog and Emrakul outlast five surplus turn spells
    CHECK(flooded_order[6] == 0);
    CHECK(flooded_order.back() == 8); // retain one buyback Walk for the end of the chain

    GameState lens_to_finisher;
    for (int i = 0; i < 4; ++i) { Put(lens_to_finisher, "Snow-Covered Island", 480 + i); }
    lens_to_finisher.players[0].hand.push_back(NameOnly("Emrakul, the Aeons Torn", 484));
    lens_to_finisher.players[0].hand.push_back(NameOnly("Extraplanar Lens", 485));
    lens_to_finisher.players[0].hand.push_back(NameOnly("Howling Mine", 486));
    for (int i = 0; i < 4; ++i)
    { lens_to_finisher.players[0].hand.push_back(NameOnly("Time Warp", 487 + i)); }
    const std::vector<int> lens_order = policy.CleanupDiscardCandidates(lens_to_finisher, nullptr);
    REQUIRE(lens_order.size() == 7);
    CHECK(lens_order[0] == 6); // one spare Warp before the Lens needed for Emrakul
    CHECK(lens_order[1] == 1);
    CHECK(lens_order[2] == 2); // the first draw engine stays ahead of Lens

    GameState two_lenses;
    two_lenses.players[0].hand.push_back(NameOnly("Extraplanar Lens", 491));
    two_lenses.players[0].hand.push_back(NameOnly("Extraplanar Lens", 492));
    two_lenses.players[0].hand.push_back(NameOnly("Time Warp", 493));
    const std::vector<int> lens_copies = policy.CleanupDiscardCandidates(two_lenses, nullptr);
    REQUIRE(lens_copies.size() == 3);
    CHECK(lens_copies[0] == 1); // keep only one Lens when neither is on the board
    Put(two_lenses, "Extraplanar Lens", 494);
    const std::vector<int> lens_with_board = policy.CleanupDiscardCandidates(two_lenses, nullptr);
    CHECK(lens_with_board[0] == 0);
    CHECK(lens_with_board[1] == 1); // a board Lens makes both hand copies spare

    GameState mana;
    for (int i = 0; i < 3; ++i) { Put(mana, "Snow-Covered Island", 500 + i); }
    for (int i = 0; i < 5; ++i)
    { mana.players[0].hand.push_back(NameOnly("Snow-Covered Island", 600 + i)); }
    mana.players[0].hand.push_back(NameOnly("Time Warp", 605));
    const std::vector<int> mana_early = policy.CleanupDiscardCandidates(mana, nullptr);
    REQUIRE(mana_early.size() == 6);
    CHECK(mana_early[0] == 4); // four land drops remain protected toward seven mana
    mana.in_extra_turn = true;
    const std::vector<int> mana_early_chain = policy.CleanupDiscardCandidates(mana, nullptr);
    REQUIRE(mana_early_chain.size() == 6);
    CHECK(mana_early_chain[0] == 4); // an early miracle turn still needs its mana sources
    mana.turn_number = 5;
    const std::vector<int> mana_late = policy.CleanupDiscardCandidates(mana, nullptr);
    REQUIRE(mana_late.size() == 6);
    CHECK(mana_late[0] == 4); // four drops remain needed to reach seven
    CHECK(mana_late.back() == 5);
    GameState six_mana;
    for (int i = 0; i < 6; ++i) { Put(six_mana, "Snow-Covered Island", 700 + i); }
    for (int i = 0; i < 3; ++i)
    { six_mana.players[0].hand.push_back(NameOnly("Snow-Covered Island", 710 + i)); }
    six_mana.turn_number = 6;
    const std::vector<int> six_mana_order = policy.CleanupDiscardCandidates(six_mana, nullptr);
    REQUIRE(six_mana_order.size() == 3);
    CHECK(six_mana_order[0] == 2); // keep two even when only one more reaches seven
    Put(six_mana, "Snow-Covered Island", 706);
    const std::vector<int> seven_mana_order = policy.CleanupDiscardCandidates(six_mana, nullptr);
    REQUIRE(seven_mana_order.size() == 3);
    CHECK(seven_mana_order[0] == 2); // without Mine, reserve two drops
    Put(six_mana, "Howling Mine", 707);
    const std::vector<int> seven_mana_mine_order = policy.CleanupDiscardCandidates(six_mana, nullptr);
    REQUIRE(seven_mana_mine_order.size() == 3);
    CHECK(seven_mana_mine_order[0] == 1);
    CHECK(seven_mana_mine_order[1] == 2); // Mine draws enough to reserve one
}

TEST_CASE("Ulamog attack exiles defender library before combat damage")
{
    Load();
    GameState s;
    s.opponent_library_dealt = true;
    s.players[1].life = 21; // Ulamog's combat damage cannot win this attack.
    for (int n = 0; n < 20; ++n) { s.players[1].library.push_back(Copy("Snow-Covered Island", 100 + n)); }
    Put(s, "Ulamog, the Ceaseless Hunger", 1);
    CHECK(Def("Ulamog, the Ceaseless Hunger").params.attack_exile_defender_top == 20);
    ApplyAttackExileDefenderTop(s, 0, {}); // Present, but not declared as an attacker.
    CHECK(s.players[1].library.size() == 20);
    CHECK_FALSE(s.opponent_decked);
    ApplyAttackExileDefenderTop(s, 0, {0});
    CHECK(s.players[1].library.empty());
    CHECK(s.exile.size() == 20);
    CHECK(s.opponent_decked);
}

TEST_CASE("Extra Turns Lens may decline imprint and then adds nothing")
{
    Load();
    GameState s;
    Put(s, "Extraplanar Lens", 10);
    Put(s, "Snow-Covered Island", 11);
    FireOwnEtbTriggers(s, 0, 0, "", 0);
    CHECK(s.exile.empty());
    ManaPool projected;
    AddSourceToPool(projected, s, Def("Snow-Covered Island"), -1, &s.battlefield.back());
    CHECK(projected.blue == 1);
}

TEST_CASE("A gained opponent basic land supplies conservative colorless mana")
{
    Load();
    GameState s;
    Permanent gained;
    gained.card = Def("Opponent Basic Land").card;
    gained.owner_index = 1;
    gained.controller_index = 0;
    s.battlefield.push_back(gained);
    ManaPool projected;
    AddSourceToPool(projected, s, Def("Opponent Basic Land"), -1, &s.battlefield.front());
    CHECK(projected.colorless == 1);
    for (int i = 0; i < 4; ++i) { Put(s, "Snow-Covered Island", 100 + i); }
    CHECK(TapForCostDirect(s, Def("Time Warp").card.m_mana_cost, false));
    CHECK(s.battlefield.front().tapped);
}

TEST_CASE("Extra Turns second Lens setup credit requires current-turn mana payback")
{
    Load();
    ExtraTurnsProvider policy;
    GameState s;
    Put(s, "Extraplanar Lens", 900);
    s.battlefield.back().lens_imprinted_land = Def("Snow-Covered Island").card.m_name;
    for (int i = 0; i < 4; ++i) { Put(s, "Snow-Covered Island", 901 + i); }
    CHECK(policy.LensImprintValueBonus(s, s.battlefield[1]) < 0);
    Put(s, "Snow-Covered Island", 905);
    CHECK(policy.LensImprintValueBonus(s, s.battlefield[1]) >= 0);
}

TEST_CASE("Firebreathing enumerates Lens into Skyship Stalker off five Snow Mountains")
{
    Load();
    GameState s;
    static const FirebreathingProvider firebreathing;
    s.m_provider = &firebreathing;
    s.turn_number = 5;
    for (int i = 0; i < 5; ++i) { Put(s, "Snow-Covered Mountain", 100 + i); }
    s.players[0].hand.push_back(Copy("Extraplanar Lens", 200));
    s.players[0].hand.push_back(Copy("Skyship Stalker", 201));

    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    bool found = false;
    for (const auto& plan : plans)
    {
        int lens = -1, stalker = -1;
        for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
        {
            const Action& a = plan.actions[static_cast<std::size_t>(i)];
            if (a.card_name == "Extraplanar Lens" && a.chosen_x > 0) { lens = i; }
            if (a.card_name == "Skyship Stalker") { stalker = i; }
        }
        if (lens >= 0 && lens < stalker) { found = true; break; }
    }
    CHECK(found);
}

TEST_CASE("Lens bonus leaves out the lands that pay for the Lens itself")
{
    // Three Snow Mountains all tap for the Lens, so no land is left to earn its bonus and a Bauble beside it is not
    // payable. With a fourth the spare land makes two and the pair is on the menu.
    Load();
    static const FirebreathingProvider firebreathing;
    for (int lands = 3; lands <= 4; ++lands)
    {
        GameState s;
        s.m_provider = &firebreathing;
        s.turn_number = lands;
        s.deck_has_mana_untapper = false;   // as the runner stamps Firebreathing (the fix stands down with an untapper)
        for (int i = 0; i < lands; ++i) { Put(s, "Snow-Covered Mountain", 100 + i); }
        s.players[0].hand.push_back(Copy("Extraplanar Lens", 200));
        s.players[0].hand.push_back(Copy("Wayfarer's Bauble", 201));
        bool lens_alone = false, both = false;
        for (const auto& plan : TurnSolver::EnumerateMainPlans(s, true))
        {
            bool lens = false, bauble = false;
            for (const Action& a : plan.actions)
            {
                if (a.card_name == "Extraplanar Lens" && a.chosen_x > 0) { lens = true; }
                if (a.card_name == "Wayfarer's Bauble") { bauble = true; }
            }
            lens_alone = lens_alone || (lens && !bauble);
            both = both || (lens && bauble);
        }
        INFO("lands " << lands);
        CHECK(lens_alone);
        CHECK(both == (lands == 4));
    }
}

TEST_CASE("Extra Turns Horn draws on a played land and not a put land")
{
    Load();
    GameState s;
    Put(s, "Horn of Greed", 10);
    s.players[0].hand.push_back(Copy("Snow-Covered Island", 11));
    s.players[0].library.push_back(Copy("Time Warp", 20));
    s.players[0].library.push_back(Copy("Temporal Mastery", 21));
    LandPlayOptions o;
    REQUIRE(PlayLandFromHand(s, 0, Def("Snow-Covered Island"), o));
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.players[0].hand.front().m_number == 20);
    EnterLand(s, Def("Snow-Covered Island"), 12, true, true, LandEntryTap::Natural);
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.players[0].library.size() == 1);
}

TEST_CASE("A Mine draw that decks us stops the rollout before the next main")
{
    Load();
    GameState s;
    s.turn_number = 2;
    Put(s, "Howling Mine", 10);
    s.players[0].library.push_back(Copy("Time Warp", 20));
    CHECK_FALSE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(s.player_lost_on_draw);
    CHECK(s.players[0].hand.size() == 1);
}

TEST_CASE("Extra Turns Horn and Mine draws appear in play history")
{
    Load();
    GameState s;
    Put(s, "Horn of Greed", 10);
    Put(s, "Howling Mine", 11);
    s.players[0].hand.push_back(Copy("Snow-Covered Island", 12));
    s.players[0].library.push_back(Copy("Time Warp", 20));
    s.players[0].library.push_back(Copy("Temporal Mastery", 21));
    std::vector<std::pair<int, std::string>> draws;
    auto* old_sink = g_play_draw_sink;
    g_play_draw_sink = &draws;
    LandPlayOptions o;
    const bool played = PlayLandFromHand(s, 0, Def("Snow-Covered Island"), o);
    DrawHowlingMineCards(s, 0);
    g_play_draw_sink = old_sink;
    REQUIRE(played);
    REQUIRE(draws.size() == 2);
    CHECK(draws[0].second == "Time Warp");
    CHECK(draws[1].second == "Temporal Mastery");
}

TEST_CASE("Extra Turns can cast Horn before its land drop")
{
    Load();
    GameState s;
    s.turn_number = 3;
    s.deck_has_landfall = true;
    for (int i = 0; i < 3; ++i) { Put(s, "Snow-Covered Island", 10 + i); }
    s.players[0].hand.push_back(Copy("Horn of Greed", 20));
    s.players[0].hand.push_back(Copy("Snow-Covered Island", 21));
    s.players[0].library.push_back(Copy("Time Warp", 22));
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.land_slot != TurnSolver::kLandSlotAfterCasts || p.land_to_play != "Snow-Covered Island")
        { continue; }
        if (p.actions.size() != 1 || p.actions.front().card_name != "Horn of Greed") { continue; }
        GameState played = s;
        TurnSolver::ApplyPlan(played, p, true);
        CHECK(played.players[0].hand.size() == 1);
        CHECK(played.players[0].hand.front().m_number == 22);
        found = true;
        break;
    }
    CHECK(found);
}

TEST_CASE("Extra Turns Mine respects tapping and opponent's additional draw")
{
    Load();
    GameState s;
    Put(s, "Howling Mine", 10, true);
    CHECK(UntappedHowlingMineCount(s) == 0);
    s.battlefield[0].tapped = false;
    Put(s, "Howling Mine", 11);
    CHECK(UntappedHowlingMineCount(s) == 2);
    s.opponent_library_dealt = true;
    s.players[1].library.push_back(Copy("Snow-Covered Island", 21));
    s.players[1].library.push_back(Copy("Time Warp", 22));
    DrawHowlingMineCards(s, 1);
    CHECK(s.players[1].hand.size() == 2);
    CHECK_FALSE(s.opponent_decked);
    DrawHowlingMineCards(s, 1);
    CHECK(s.opponent_decked);
}

TEST_CASE("Extra Turns Myriad searches zero one or two and can choose zero with shuffle")
{
    Load();
    GameState s;
    s.players[0].library.push_back(Copy("Snow-Covered Island", 21));
    s.players[0].library.push_back(Copy("Snow-Covered Island", 22));
    const LandSearchSpec spec = LandSearchSpecOf(Def("Myriad Landscape").params);
    const auto picks = LandSearchPicks(s, 0, spec);
    REQUIRE(picks.size() == 3);
    int zero = -1;
    bool one = false, two = false;
    for (int i = 0; i < static_cast<int>(picks.size()); ++i)
    {
        if (picks[i].empty()) { zero = i; }
        one |= picks[i].size() == 1;
        two |= picks[i].size() == 2;
    }
    CHECK(one); CHECK(two);
    REQUIRE(zero >= 0);
    PerformLandSearch(s, 0, spec, "Myriad Landscape", zero);
    CHECK(s.players[0].library.size() == 2);
    CHECK(s.battlefield.empty());
}

// MTG_MANA_CACHE_LENS_KEY: the payable-mana cache must key a land's Lens bonus. A Lens is no mana source, so the key
// never visited it, and a board with ONE imprinting Lens replayed its payment (two Islands tapped, one {U} left over) on
// a board with TWO (one Island pays {3} exactly): phantom mana, which let the line-keep walk "pay" Extra Turns' {Horn of
// Greed, Temporal Mastery, Walk the Aeons} off 15 mana (seeds 34000050, 45 repairs). The one-Lens solve runs first so a
// key blind to the Lens would serve its entry to the two-Lens board.
TEST_CASE("Mana cache keys the Extraplanar Lens bonus (no replay across Lens counts)")
{
    Load();
    auto board = [](bool second_imprinted)
    {
        GameState s;
        Put(s, "Extraplanar Lens", 10);
        Put(s, "Extraplanar Lens", 11);
        Put(s, "Snow-Covered Island", 12);
        Put(s, "Snow-Covered Island", 13);
        s.battlefield[0].lens_imprinted_land = s.battlefield[2].card.m_name;
        if (second_imprinted) { s.battlefield[1].lens_imprinted_land = s.battlefield[2].card.m_name; }
        return s;
    };
    ManaCost cost;
    cost.generic = 3;
    auto tapped_islands = [](const GameState& s)
    {
        int n = 0;
        for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && p.tapped) { ++n; } }
        return n;
    };
    GameState one = board(false);
    ManaPool left_one;
    REQUIRE(TapForCostBacktrack(one, cost, false, ManaPool{}, nullptr, nullptr, &left_one));
    CHECK(tapped_islands(one) == 2);
    CHECK(left_one.Total() == 1);
    GameState two = board(true);
    ManaPool left_two;
    REQUIRE(TapForCostBacktrack(two, cost, false, ManaPool{}, nullptr, nullptr, &left_two));
    CHECK(tapped_islands(two) == 1);
    CHECK(left_two.Total() == 0);
}

TEST_CASE("native opponent decking: Ulamog empties a library without an actual failed draw")
{
    Load();
    GameState state; state.triad_rules_observable = true; state.opponent_library_dealt = true;
    state.players[1].life = 100;
    for (int n = 0; n < 20; ++n) { state.players[1].library.push_back(Copy("Forest",100+n)); }
    Put(state,"Ulamog, the Ceaseless Hunger",1);
    ApplyAttackExileDefenderTop(state,0,{0});
    CHECK(state.players[1].library.empty()); CHECK(state.exile.size() == 20);
    CHECK_FALSE(state.opponent_decked); CHECK_FALSE(OpponentHasLost(state));
    opponentdeck::EndOfTurnDraw(state);
    CHECK(state.opponent_decked); CHECK(OpponentHasLost(state));

    GameState draw; draw.triad_rules_observable = true; draw.opponent_library_dealt = true;
    draw.players[1].library.push_back(Copy("Forest",201));
    CHECK(opponentdeck::ForcedDrawLethalX(draw) == 2);
    CHECK(opponentdeck::ForcedDraw(draw,1) == 1);
    CHECK_FALSE(draw.opponent_decked);
    CHECK(opponentdeck::ForcedDrawLethalX(draw) == 1);
    CHECK(opponentdeck::ForcedDraw(draw,1) == 0);
    CHECK(draw.opponent_decked);

    GameState mill; mill.triad_rules_observable = true; mill.opponent_library_dealt = true;
    mill.players[1].library.push_back(Copy("Forest",301));
    CHECK(opponentdeck::MillToGraveyard(mill,1) == 1);
    CHECK(mill.players[1].library.empty()); CHECK_FALSE(mill.opponent_decked);
}

TEST_CASE("native opponent decking: an extra turn skips the opponent failed draw in both turn hosts")
{
    Load(); HumanPlaySuppress autonomous;
    GameState initial; initial.phase = Phase::Ending; initial.turn_number = 2;
    initial.triad_rules_observable = true; initial.opponent_library_dealt = true;
    initial.players[1].life = 100; initial.players[0].life = 100;
    for (int n = 0; n < 8; ++n) { initial.players[0].library.push_back(Copy("Forest",10+n)); }
    for (int n = 0; n < 20; ++n) { initial.players[1].library.push_back(Copy("Forest",100+n)); }
    Put(initial,"Ulamog, the Ceaseless Hunger",1);
    ApplyAttackExileDefenderTop(initial,0,{0});
    initial.QueueExtraTurn(0);
    GameState upkeep = initial;
    upkeep.phase = Phase::Beginning;
    upkeep.step = Step::Upkeep;
    const auto menu = CollectUpkeepResponses(upkeep);
    const auto pass = std::find_if(menu.begin(),menu.end(),[](const UpkeepResponseChoice& choice)
    { return choice.kind == UpkeepResponseChoice::Kind::Pass; });
    REQUIRE(pass != menu.end());
    initial.scripted_upkeep_responses = std::make_shared<const UpkeepResponseScript>(UpkeepResponseScript{{*pass}});
    REQUIRE_FALSE(OpponentHasLost(initial));
    GameState actual = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    MtgTestSeam::GeRunTurnFromEnd(game,actual);
    GameState forecast = initial;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(forecast));
    for (const GameState* state : {static_cast<const GameState*>(&actual),static_cast<const GameState*>(&forecast)})
    {
        CHECK_FALSE(state->opponent_decked); CHECK_FALSE(OpponentHasLost(*state));
        CHECK(state->players[1].library.empty()); CHECK(state->players[1].hand.empty());
        CHECK(state->exile.size() == 20); CHECK(state->turn_number == 2);
    }
}

TEST_CASE("native opponent decking: post-attack foreign Eldrazi legend trigger can refill before the draw")
{
    Load(); HumanPlaySuppress autonomous;
    GameState state; state.phase = Phase::PostCombatMain; state.turn_number = 2;
    state.triad_rules_observable = true; state.opponent_library_dealt = true;
    state.deck_has_gy_shuffle = true; state.players[1].life = 100;
    for (int n = 0; n < 20; ++n) { state.players[1].library.push_back(Copy("Forest",100+n)); }
    Put(state,"Ulamog, the Ceaseless Hunger",1);
    ApplyAttackExileDefenderTop(state,0,{0});
    REQUIRE_FALSE(OpponentHasLost(state));
    Put(state,"Emrakul, the Aeons Torn",100030);
    state.battlefield.back().owner_index = 1;
    state.battlefield.back().card.m_origin_head = Card::OriginHead::Player1;
    Put(state,"Emrakul, the Aeons Torn",30);
    state.scripted_legend_keep = 2; // retain newest own object, put foreign old object in its owner's GY
    LegendRuleSbaCheckpoint(state);
    REQUIRE(NativeGraveyardPriorityPending(state));
    CHECK_FALSE(OpponentHasLost(state));
    REQUIRE(state.players[1].graveyard.size() == 1);
    CHECK(state.players[1].graveyard.front().m_number == 100030);
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    REQUIRE(game.PassUpkeepPriority(state));
    CHECK(state.stack.empty()); CHECK(state.players[1].graveyard.empty());
    REQUIRE(state.players[1].library.size() == 1);
    CHECK(state.players[1].library.front().m_number == 100030);
    CHECK(state.players[1].library.front().m_origin_head == Card::OriginHead::Player1);
    CHECK_FALSE(OpponentHasLost(state));
    opponentdeck::EndOfTurnDraw(state);
    CHECK(state.players[1].hand.size() == 1); CHECK_FALSE(OpponentHasLost(state));
    opponentdeck::EndOfTurnDraw(state);
    CHECK(OpponentHasLost(state));
}


TEST_CASE("native combat defenders: an owned physical declaration exiles only the declared head")
{
    Load(); HumanPlaySuppress autonomous;
    GameState initial; initial.triad_rules_observable = true;
    initial.opponent_library_dealt = true; initial.opponent2_slot = 0;
    initial.players[1].life = 100;
    Put(initial,"Ulamog, the Ceaseless Hunger",7);
    for (int n = 0; n < 21; ++n)
    { initial.players[1].library.push_back(Copy("Forest",opponentdeck::kNumberBase+n)); }
    for (int n = 0; n < 20; ++n)
    {
        Card card = Copy("Forest",opponentdeck::kNumberBase2+n);
        card.m_origin_head = Card::OriginHead::Opponent2;
        initial.opponent2_library.push_back(card);
    }
    const std::vector<int> attackers{0};
    const AttackDefenderDeclarations head2{{7,2}};
    REQUIRE(AttackDefenderDeclarationsLegal(initial,0,attackers,-1,head2));
    GameState state = initial;
    const auto captured = CaptureDeclaredAttackTriggers(state,0,attackers,head2);
    REQUIRE(captured.has_value());
    for (int bad_head : {-1,3})
    {
        auto malformed = *captured; malformed.front().defender_head = bad_head;
        GameState invalid = initial;
        auto indices = attackers;
        CHECK_THROWS_AS(ApplyAnnihilatorToDeclaredHeads(invalid,0,indices,malformed),std::invalid_argument);
        CHECK_THROWS_AS(ApplyDeclaredAttackExileDefenderTop(invalid,0,malformed),std::invalid_argument);
        CHECK(invalid.battlefield.size() == initial.battlefield.size());
        CHECK(invalid.opponent2_library.size() == 20); CHECK(invalid.exile.empty());
        CHECK(indices == attackers);
    }
    state.battlefield.clear(); // source departure does not remove its triggered ability
    ApplyDeclaredAttackExileDefenderTop(state,0,*captured);
    CHECK(state.players[1].library.size() == 21);
    CHECK(state.opponent2_library.empty());
    REQUIRE(state.exile.size() == 20);
    for (int n = 0; n < 20; ++n)
    {
        CHECK(state.exile[static_cast<std::size_t>(n)].m_number == opponentdeck::kNumberBase2+n);
        CHECK(state.exile[static_cast<std::size_t>(n)].m_origin_head == Card::OriginHead::Opponent2);
    }
    CHECK_FALSE(OpponentHasLost(state));
    opponentdeck::SecondHeadDraw(state);
    CHECK(OpponentHasLost(state));
    // Reject missing, stale, duplicate and unavailable heads before any exile.
    for (const AttackDefenderDeclarations bad : {AttackDefenderDeclarations{},
        AttackDefenderDeclarations{{99,2}},AttackDefenderDeclarations{{7,3}},
        AttackDefenderDeclarations{{7,1},{7,2}}})
    {
        GameState invalid = initial;
        CHECK_FALSE(AttackDefenderDeclarationsLegal(invalid,0,attackers,-1,bad));
        CHECK_FALSE(CaptureDeclaredAttackTriggers(invalid,0,attackers,bad).has_value());
        CHECK(invalid.exile.empty()); CHECK(invalid.opponent2_library.size() == 20);
    }
    GameState solo = initial; solo.opponent2_slot = opponentdeck::kNoOpponentSlot;
    CHECK_FALSE(AttackDefenderDeclarationsLegal(solo,0,attackers,-1,head2));
    // A creature put into combat after declaration has no new trigger.
    GameState none = initial;
    const AttackDefenderDeclarations empty;
    const auto no_triggers = CaptureDeclaredAttackTriggers(none,0,attackers,empty,0);
    REQUIRE(no_triggers.has_value());
    ApplyDeclaredAttackExileDefenderTop(none,0,*no_triggers);
    CHECK(none.exile.empty());
}

TEST_CASE("native combat defenders: a definition-absent token creature is a legal physical attacker")
{
    // Terastodon's Elephants (and every token whose name has no card definition) carry the
    // def_absent lookup shortcut. That is a performance hint, never a rules property: the
    // token is a creature and remains a legal attacker and combat member (CR 506.4).
    Load(); HumanPlaySuppress autonomous;
    GameState state; state.triad_rules_observable = true;
    state.phase = Phase::Combat; state.step = Step::DeclareAttackers;
    Put(state,"Terastodon",34);
    Permanent elephant = state.battlefield.back();
    elephant.card.m_name = "3/3 Elephant Token"; elephant.card.RehashName();
    elephant.card.m_number = 1000; elephant.card.m_power = 3; elephant.card.m_toughness = 3;
    elephant.is_token = true; elephant.def_absent = true;
    state.battlefield.push_back(elephant);
    REQUIRE(state.battlefield.back().card.IsCreature());
    const std::vector<int> attackers{0,1};
    const auto declaration = DefaultAttackDefenderDeclaration(state,0,attackers);
    REQUIRE(declaration.has_value());
    CHECK(declaration->size() == 2);
    REQUIRE(MarkDeclaredAttackersForPriority(state,0,attackers));
    CHECK(static_cast<bool>(state.battlefield[1].declared_attack_member));
    RefreshDeclaredAttackMembership(state,0);
    CHECK(static_cast<bool>(state.battlefield[1].declared_attack_member));
    CHECK(RebuildDeclaredAttackersAfterPriority(state,0,{34,1000}) == attackers);
    // A permanent already consumed as a payment sacrifice is still excluded.
    GameState eaten = state; ClearDeclaredAttackMembership(eaten);
    eaten.battlefield[1].pay_sac_eaten = true;
    CHECK_FALSE(DefaultAttackDefenderDeclaration(eaten,0,attackers).has_value());
}

TEST_CASE("native combat defenders: annihilator follows each physical attacker and preserves other heads")
{
    Load(); HumanPlaySuppress autonomous;
    GameState state; state.triad_rules_observable = true;
    state.deck_has_annihilator = true; state.opponent2_slot = 0;
    // Interleave both heads ahead of our sources to exercise index repair.
    for (int n = 0; n < 6; ++n)
    {
        for (int head : {1,2})
        {
            const int number = (head == 1 ? opponentdeck::kNumberBase : opponentdeck::kNumberBase2)+n;
            Put(state,"Forest",number);
            auto& land = state.battlefield.back(); land.controller_index = land.owner_index = 1;
            land.card.m_origin_head = head == 1 ? Card::OriginHead::Player1 : Card::OriginHead::Opponent2;
        }
    }
    Put(state,"Emrakul, the Aeons Torn",7);
    Put(state,"Ulamog, the Infinite Gyre",8);
    std::vector<int> attackers{12,13};
    const AttackDefenderDeclarations declarations{{7,2},{8,1}};
    REQUIRE(AttackDefenderDeclarationsLegal(state,0,attackers,-1,declarations));
    const auto captured = CaptureDeclaredAttackTriggers(state,0,attackers,declarations);
    REQUIRE(captured.has_value());
    // One source leaves after declaration; its own trigger remains in the snapshot.
    state.battlefield.pop_back(); attackers.pop_back();
    ApplyAnnihilatorToDeclaredHeads(state,0,attackers,*captured);
    CHECK(state.opponent2_graveyard.size() == 6);
    CHECK(state.players[1].graveyard.size() == 4);
    CHECK(std::count_if(state.battlefield.begin(),state.battlefield.end(),[](const Permanent& permanent)
        { return opponentdeck::HeadControls(permanent,1); }) == 2);
    CHECK(std::none_of(state.battlefield.begin(),state.battlefield.end(),[](const Permanent& permanent)
        { return opponentdeck::HeadControls(permanent,2); }));
    REQUIRE(attackers.size() == 1);
    CHECK(state.battlefield[static_cast<std::size_t>(attackers[0])].card.m_number == 7);
    for (const Card& card : state.opponent2_graveyard)
    { CHECK(card.m_origin_head == Card::OriginHead::Opponent2); }
    // Fewer permanents belonging to the declared head never consumes its teammate's.
    GameState one; one.triad_rules_observable = true; one.deck_has_annihilator = true; one.opponent2_slot = 0;
    Put(one,"Forest",opponentdeck::kNumberBase); one.battlefield.back().controller_index = 1;
    Put(one,"Emrakul, the Aeons Torn",7);
    std::vector<int> source{1};
    const auto empty_head = CaptureDeclaredAttackTriggers(one,0,source,AttackDefenderDeclarations{{7,2}});
    REQUIRE(empty_head.has_value());
    ApplyAnnihilatorToDeclaredHeads(one,0,source,*empty_head);
    CHECK(one.battlefield.size() == 2); CHECK(one.players[1].graveyard.empty());
}


namespace
{
GameState NativeDefenderNodeBoard()
{
    GameState state; state.phase = Phase::Combat; state.step = Step::DeclareAttackers;
    state.turn_number = 2; state.triad_rules_observable = true;
    state.opponent_library_dealt = true; state.opponent2_slot = 0;
    state.players[1].life = 100;
    Put(state,"Ulamog, the Ceaseless Hunger",7);
    state.players[0].library.push_back(Copy("Forest",12));
    for (int n = 0; n < 21; ++n)
    { state.players[1].library.push_back(Copy("Forest",opponentdeck::kNumberBase+n)); }
    for (int n = 0; n < 20; ++n)
    {
        Card card = Copy("Forest",opponentdeck::kNumberBase2+n);
        card.m_origin_head = Card::OriginHead::Opponent2;
        state.opponent2_library.push_back(card);
    }
    return state;
}
}

static std::vector<AttackDefenderDeclarations> DefenderMenusForTest(
    const GameState& state, int controller, const std::vector<int>& attackers)
{
    std::vector<AttackDefenderDeclarations> result;
    AttackDefenderDeclarationCursor options(state,controller,attackers);
    AttackDefenderDeclarations current;
    while (options.Next(current)) { result.push_back(current); }
    return result;
}

TEST_CASE("native combat declaration: full owned menus preserve every physical attacker and head")
{
    Load(); HumanPlaySuppress autonomous;
    auto state = NativeDefenderNodeBoard();
    Put(state,"Arbor Elf",8);
    const auto menu = DefenderMenusForTest(state,0,{0,1});
    REQUIRE(menu.size() == 4);
    for (int a : {1,2}) for (int b : {1,2})
    {
        const AttackDefenderDeclarations wanted{{7,a},{8,b}};
        CHECK(std::find(menu.begin(),menu.end(),wanted) != menu.end());
    }
    CHECK(DefenderMenusForTest(state,0,{0,0}).empty());
    CHECK(DefenderMenusForTest(state,0,{99}).empty());
    CHECK(state.battlefield.size() == 2); CHECK(state.exile.empty());
    state.opponent2_slot = opponentdeck::kNoOpponentSlot;
    const auto solo = DefenderMenusForTest(state,0,{0,1});
    REQUIRE(solo.size() == 1);
    CHECK((solo.front() == AttackDefenderDeclarations{{7,1},{8,1}}));
    // The policy path and cursor use linear storage: never materialize 2^70 products.
    auto many = NativeDefenderNodeBoard();
    std::vector<int> attackers{0};
    for (int n = 0; n < 69; ++n)
    { Put(many,"Arbor Elf",100+n); attackers.push_back(static_cast<int>(many.battlefield.size())-1); }
    AttackDefenderDeclarationCursor options(many,0,attackers);
    AttackDefenderDeclarations first, next;
    REQUIRE(options.Next(first)); REQUIRE(options.Next(next));
    CHECK(first.size() == 70); CHECK(next.size() == 70);
    CHECK(first.front().defender_head == 1); CHECK(next.front().defender_head == 2);
    CHECK(next.back().defender_head == 1);
    const auto policy = TurnSolver::ChooseAttackDefenders(many,attackers,
        CombatContinuationPosition::Regular,{},0,2,nullptr,false);
    CHECK(policy == first);
}

TEST_CASE("native combat declaration: actual and forecast choose the head whose next draw fails")
{
    Load(); HumanPlaySuppress autonomous;
    const auto initial = NativeDefenderNodeBoard();
    const auto selected = TurnSolver::ChooseAttackDefenders(initial,{0},
        CombatContinuationPosition::Regular,{},1,2,nullptr,false);
    REQUIRE((selected == AttackDefenderDeclarations{{7,2}}));
    CHECK(initial.exile.empty()); CHECK(initial.opponent2_library.size() == 20);
    auto forecast = initial;
    {
        const greedywindow::Frame frame(1);
        const TurnSolver::MainContinuationScope context(2,false,nullptr);
        RolloutSimulateCombat(forecast);
    }
    auto actual = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0); ai.SetMaxTurns(2);
    GameEngine game(ai); MtgTestSeam::GeCombatPhase(game,actual);
    for (const GameState* state : {static_cast<const GameState*>(&actual),static_cast<const GameState*>(&forecast)})
    {
        CHECK(state->opponent2_library.empty()); CHECK(state->players[1].library.size() == 21);
        CHECK(state->exile.size() == 20); CHECK(state->players[1].life == 90);
        CHECK_FALSE(OpponentHasLost(*state));
        CHECK(state->battlefield.front().tapped);
    }
    opponentdeck::SecondHeadDraw(actual); opponentdeck::SecondHeadDraw(forecast);
    CHECK(OpponentHasLost(actual)); CHECK(OpponentHasLost(forecast));
}

TEST_CASE("native combat declaration: a staged receipt reaches main two and post-main extras never invent main two")
{
    Load(); HumanPlaySuppress autonomous;
    auto state = NativeDefenderNodeBoard(); state.players[1].life = 13;
    Put(state,"Mountain",22);
    Card staged = Copy("Lightning Bolt",30);
    staged.m_is_staged = true; staged.m_staged_expiry = state.TurnSeq();
    const auto missing = TurnSolver::ChooseAttackDefenders(state,{0},
        CombatContinuationPosition::Regular,{},1,2,nullptr,true);
    REQUIRE((missing == AttackDefenderDeclarations{{7,2}}));
    const auto regular = TurnSolver::ChooseAttackDefenders(state,{0},
        CombatContinuationPosition::Regular,{staged},1,2,nullptr,true);
    CHECK((regular == AttackDefenderDeclarations{{7,1}})); // both kill; first tie is retained
    const auto after_main = TurnSolver::ChooseAttackDefenders(state,{0},
        CombatContinuationPosition::AfterSecondMainExtra,{staged},1,2,nullptr,true);
    CHECK((after_main == AttackDefenderDeclarations{{7,2}})); // only actual failed draw wins
    auto executor_shape = state;
    executor_shape.ActivePlayer().staged_cards.push_back({staged,state.TurnSeq()});
    const auto owned_zone = TurnSolver::ChooseAttackDefenders(executor_shape,{0},
        CombatContinuationPosition::Regular,{},1,2,nullptr,true);
    CHECK(owned_zone == regular);
    const auto owned_after_main = TurnSolver::ChooseAttackDefenders(executor_shape,{0},
        CombatContinuationPosition::AfterSecondMainExtra,{},1,2,nullptr,true);
    CHECK(owned_after_main == after_main);
    CHECK(state.ActivePlayer().hand.empty()); CHECK(state.ActivePlayer().staged_cards.empty());
    REQUIRE(executor_shape.ActivePlayer().staged_cards.size() == 1);
    CHECK(executor_shape.ActivePlayer().staged_cards.front().card.m_number == 30);
}

TEST_CASE("native combat declaration: finite deepening retains a completed shallow declaration")
{
    Load(); HumanPlaySuppress autonomous;
    const auto initial = NativeDefenderNodeBoard();
    // No completed pass may be published from an already exhausted pass 0.
    SearchBudget exhausted(1); exhausted.Consume();
    int policy_subdepth = 99; bool policy_cut = false;
    const auto policy = TurnSolver::ChooseAttackDefenders(initial,{0},
        CombatContinuationPosition::Regular,{},1,2,&exhausted,false,nullptr,&policy_subdepth,&policy_cut);
    CHECK((policy == AttackDefenderDeclarations{{7,1}}));
    CHECK(policy_subdepth == -1); CHECK(policy_cut); CHECK(exhausted.Used() == 1);
    TurnSolver::ClearPerGameCaches();
    SearchBudget measure(1000000);
    const auto shallow = TurnSolver::ChooseAttackDefenders(initial,{0},
        CombatContinuationPosition::Regular,{},1,2,&measure,false);
    REQUIRE((shallow == AttackDefenderDeclarations{{7,2}}));
    bool saw_deeper_cut = false;
    for (long long units = measure.Used(); units < measure.Used()+100; ++units)
    {
        TurnSolver::ClearPerGameCaches();
        SearchBudget budget(units);
        int selected = -1; bool truncated = false;
        const auto chosen = TurnSolver::ChooseAttackDefenders(initial,{0},
            CombatContinuationPosition::Regular,{},3,2,&budget,false,nullptr,&selected,&truncated);
        CHECK(AttackDefenderDeclarationsLegal(initial,0,{0},-1,chosen));
        if (truncated && selected == 0)
        { CHECK(chosen == shallow); saw_deeper_cut = true; break; }
    }
    CHECK(saw_deeper_cut);
    CHECK(initial.stack.empty()); CHECK(initial.exile.empty());
}

TEST_CASE("native combat declaration: queued pre-main extras retain the remaining regular combat")
{
    Load(); HumanPlaySuppress autonomous;
    auto state = NativeDefenderNodeBoard();
    // A granted vigilance tag isolates suffix position from tap-readiness policy.
    state.battlefield.front().card.AddKeyword(Keyword::Vigilance);
    state.players[1].library = Library{}; state.opponent2_library = Library{};
    for (int n = 0; n < 61; ++n)
    { state.players[1].library.push_back(Copy("Forest",opponentdeck::kNumberBase+n)); }
    for (int n = 0; n < 60; ++n)
    { auto card = Copy("Forest",opponentdeck::kNumberBase2+n);
      card.m_origin_head = Card::OriginHead::Opponent2; state.opponent2_library.push_back(card); }
    state.pending_extra_combats = 1;
    const auto before = TurnSolver::ChooseAttackDefenders(state,{0},
        CombatContinuationPosition::BeforeRegularExtra,{},1,2,nullptr,false);
    const auto after = TurnSolver::ChooseAttackDefenders(state,{0},
        CombatContinuationPosition::AfterSecondMainExtra,{},1,2,nullptr,false);
    CHECK((before == AttackDefenderDeclarations{{7,2}}));
    CHECK((after == AttackDefenderDeclarations{{7,1}})); // two attacks cannot empty either library
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0); ai.SetMaxTurns(2);
    CHECK(ai.DecideAttackDefenders(state,{0},CombatContinuationPosition::BeforeRegularExtra) == before);
    auto forecast = state; forecast.pending_extra_combats = 2;
    { const greedywindow::Frame frame(1); const TurnSolver::MainContinuationScope context(2,false,nullptr);
      RolloutSimulateCombat(forecast); }
    CHECK(forecast.pending_extra_combats == 0); CHECK(forecast.exile.size() == 60);
    CHECK(forecast.opponent2_library.empty()); CHECK(forecast.players[1].library.size() == 61);
    CHECK(state.pending_extra_combats == 1); CHECK(state.exile.empty());
}

TEST_CASE("native combat declaration: actual Titan resolution owns its complete prefix context")
{
    Load(); HumanPlaySuppress autonomous;
    auto state = NativeDefenderNodeBoard(); state.deck_has_land_search = true;
    Put(state,"Primeval Titan",8);
    state.players[0].library.push_back(Copy("Mountain",14));
    state.players[0].library.push_back(Copy("Forest",15));
    // Two distinct full pairs (FF/FM) enter the searched branch, rather than
    // the trivial one-pair return. The unchosen land also funds the next draw.
    REQUIRE(LandSearchPicks(state,0,LandSearchSpecOf(Def("Primeval Titan").params)).size() >= 2);
    const auto declarations = AttackDefenderDeclarations{{7,2},{8,1}};
    const auto captured = CaptureDeclaredAttackTriggers(state,0,{0,1},declarations);
    REQUIRE(captured.has_value());
    CHECK_FALSE(TurnSolver::DecisionRootOpen());
    // Open the real current M2 search so the finite root is charged by its nested solve.
    SearchBudget budget(1000000);
    const int pin = TurnSolver::ChooseRealAttackLand(state,{0,1},false,1,2,&budget,true,
        CombatContinuationPosition::Regular,&*captured);
    CHECK(pin >= 0); CHECK_FALSE(TurnSolver::DecisionRootOpen()); CHECK(budget.Used() > 0);
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0); ai.SetMaxTurns(2); ai.SetSearchPostCombat(true);
    auto actual = state; GameEngine game(ai); MtgTestSeam::GeCombatPhase(game,actual);
    CHECK(actual.opponent2_library.empty()); CHECK(actual.players[1].library.size() == 21);
    CHECK(actual.exile.size() == 20); CHECK_FALSE(OpponentHasLost(actual));
    CHECK_FALSE(TurnSolver::DecisionRootOpen()); CHECK(state.exile.empty());
}

TEST_CASE("native combat declaration: a deferred tail admits a fresh main two with post-combat search off")
{
    Load(); HumanPlaySuppress autonomous;
    auto initial = NativeDefenderNodeBoard(); initial.players[1].life = 13;
    Put(initial,"Mountain",22); Put(initial,"Forest",23);
    initial.players[0].hand = {Copy("Arbor Elf",13),Copy("Lightning Bolt",14)};
    auto menu_state = initial; menu_state.phase = Phase::PreCombatMain;
    const auto actions = TurnSolver::CollectActionsForTest(menu_state,true);
    const auto arbor = std::find_if(actions.begin(),actions.end(),[](const auto& action)
    { return action.kind == Action::Kind::CastFromHand && action.card_name == "Arbor Elf"; });
    REQUIRE(arbor != actions.end());
    TurnSolver::Plan old_tail; old_tail.land_decided = true; old_tail.actions.push_back(*arbor);
    TurnSolver::AttachPostCombatTail(initial,std::move(old_tail));
    REQUIRE(initial.m2_tail);
    auto forecast = initial;
    { const greedywindow::Frame frame(1); const TurnSolver::MainContinuationScope context(2,false,nullptr);
      RolloutSimulateCombat(forecast); }
    auto actual = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(),1,0); ai.SetMaxTurns(2);
    GameEngine game(ai); MtgTestSeam::GeCombatPhase(game,actual);
    REQUIRE(actual.m2_tail); REQUIRE_FALSE(OpponentHasLost(actual));
    actual.phase = Phase::PostCombatMain; actual.step = Step::MainPhase;
    ai.TakeTurn(actual,false,[&](GameState& state) { MtgTestSeam::GeResolveStack(game,state); });
    for (const auto* state : {&forecast,&actual})
    {
        CHECK(OpponentHasLost(*state)); CHECK_FALSE(state->m2_tail);
        CHECK(std::any_of(state->players[0].graveyard.begin(),state->players[0].graveyard.end(),
            [](const auto& card) { return card.m_number == 14; }));
    }
    CHECK(initial.m2_tail); CHECK(initial.players[0].hand.size() == 2);
}

TEST_CASE("native combat declaration: live per-attacker choices stay isolated from copied forecasts")
{
    Load(); HumanPlaySuppress autonomous;
    auto state = NativeDefenderNodeBoard(); Put(state,"Arbor Elf",8);
    int prompts = 0;
    AttackDefenderChooser chooser = [&](const GameState&,int number,const std::vector<int>& heads)
    { ++prompts; CHECK((heads == std::vector<int>{1,2})); return number == 7 ? 1 : 0; };
    struct HookScope
    {
        AttackDefenderChooser* saved = g_play_attack_defender_chooser;
        explicit HookScope(AttackDefenderChooser* hook)
        { g_play_hooks_installed = true; g_play_attack_defender_chooser = hook; }
        ~HookScope() { g_play_attack_defender_chooser = saved; }
    } hook(&chooser);
    CHECK_FALSE(AllPlayHooksNull());
    AIEngine ai(MulliganProfile::DefaultProfile(),0,0);
    try
    {
        RevealLogPause outer; CHECK(g_play_attack_defender_chooser == nullptr);
        { RevealLogPause inner; CHECK(g_play_attack_defender_chooser == nullptr);
          auto copy = state;
          CHECK((ai.DecideAttackDefenders(copy,{0,1},CombatContinuationPosition::Regular)
              == AttackDefenderDeclarations{{7,1},{8,1}})); }
        CHECK(prompts == 0);
        throw std::runtime_error("test exception restoration");
    }
    catch (const std::runtime_error&) {}
    CHECK(g_play_attack_defender_chooser == &chooser);
    CHECK((ai.DecideAttackDefenders(state,{0,1},CombatContinuationPosition::Regular)
        == AttackDefenderDeclarations{{7,2},{8,1}}));
    CHECK(prompts == 2); CHECK(state.exile.empty()); CHECK(state.battlefield.size() == 2);
    AttackDefenderChooser invalid = [](const GameState&,int,const std::vector<int>&) { return 99; };
    g_play_attack_defender_chooser = &invalid;
    CHECK_THROWS_AS(ai.DecideAttackDefenders(state,{0,1},CombatContinuationPosition::Regular),std::runtime_error);
    CHECK(state.exile.empty()); CHECK_FALSE(state.battlefield.front().tapped);
}

TEST_CASE("native combat declaration: a searched keep trial chooses the same failed-draw head as actual play")
{
    Load(); HumanPlaySuppress autonomous;
    auto initial = NativeDefenderNodeBoard(); initial.turn_number = 1;
    initial.phase = Phase::Ending; initial.step = Step::Cleanup;
    // Only T2 lies inside the horizon. Head1 has one successful draw after exile;
    // head2 loses on that draw. No life-total/combat kill can mask the declaration.
    TurnSolver::ClearPerGameCaches();
    AIEngine actual_ai(MulliganProfile::DefaultProfile(),1,0); actual_ai.SetMaxTurns(2);
    GameEngine actual_game(actual_ai); auto actual = initial;
    const int actual_win = actual_game.PlayOutFrom(actual,2,GameEngine::ResumeAt::NewTurn);
    REQUIRE(actual_win == 2); CHECK(actual.opponent2_library.empty());
    CHECK(actual.players[1].library.size() == 20); CHECK(actual.exile.size() == 20);
    TurnSolver::ClearPerGameCaches();
    AIEngine trial_ai(MulliganProfile::DefaultProfile(),1,0); trial_ai.SetMaxTurns(2);
    const int trial_win = trial_ai.RolloutKeepWinTurn(initial,0,2);
    CHECK(trial_win == actual_win);
    CHECK(initial.opponent2_library.size() == 20); CHECK(initial.players[1].library.size() == 21);
    CHECK(initial.exile.empty()); CHECK(initial.players[0].library.size() == 1);
}


TEST_CASE("native attack membership: declaration taps before priority and repairs only surviving members")
{
    Load(); GameState state; state.triad_rules_observable = true;
    state.phase = Phase::Combat; state.step = Step::DeclareAttackers;
    Put(state,"Forest",1); Put(state,"Arbor Elf",7); Put(state,"Arbor Elf",8);
    state.battlefield[2].temp_vigilance = true;
    const auto unchanged = state;
    CHECK_FALSE(MarkDeclaredAttackersForPriority(state,0,{1,1}));
    CHECK(state == unchanged); // invalid complete declaration cannot tap or clear an old receipt
    REQUIRE(MarkDeclaredAttackersForPriority(state,0,{1,2}));
    CHECK(state.battlefield[1].tapped); CHECK_FALSE(state.battlefield[2].tapped);
    CHECK(static_cast<bool>(state.battlefield[1].declared_attack_member)); CHECK(static_cast<bool>(state.battlefield[2].declared_attack_member));
    CHECK(state.battlefield[1].AttacksThisTurn() == 0); // this receipt does not redeclare/count an attack
    state.battlefield[1].tapped = false;
    CHECK((RebuildDeclaredAttackersAfterPriority(state,0,{7,8}) == std::vector<int>{1,2}));
    state.battlefield.erase(state.battlefield.begin());
    CHECK((RebuildDeclaredAttackersAfterPriority(state,0,{7,8}) == std::vector<int>{0,1}));
    ClearDeclaredAttackMembership(state);
    CHECK(RebuildDeclaredAttackersAfterPriority(state,0,{7,8}).empty());
}

TEST_CASE("native attack membership: blink control change phasing and type loss never rejoin an old declaration")
{
    Load(); GameState original; original.triad_rules_observable = true;
    original.phase = Phase::Combat; original.step = Step::DeclareAttackers;
    Put(original,"Arbor Elf",7); Put(original,"Eldrazi Displacer",9);
    REQUIRE(MarkDeclaredAttackersForPriority(original,0,{0}));
    auto blink = original;
    ApplyBlink(blink,0,9,7,false);
    const auto returned = std::find_if(blink.battlefield.begin(),blink.battlefield.end(),[](const auto& permanent)
    { return permanent.card.m_number == 7; });
    REQUIRE(returned != blink.battlefield.end()); CHECK(returned->entered_this_turn);
    CHECK_FALSE(static_cast<bool>(returned->declared_attack_member));
    CHECK(RebuildDeclaredAttackersAfterPriority(blink,0,{7}).empty());
    auto controlled = original;
    GainControlOfPermanent(controlled,0,1,false,"test control change");
    GainControlOfPermanent(controlled,0,0,true,"test control return");
    CHECK(RebuildDeclaredAttackersAfterPriority(controlled,0,{7}).empty());
    auto changed_type = original;
    changed_type.battlefield[0].card = Copy("Forest",7);
    RefreshDeclaredAttackMembership(changed_type,0);
    changed_type.battlefield[0].card = Copy("Arbor Elf",7);
    CHECK(RebuildDeclaredAttackersAfterPriority(changed_type,0,{7}).empty());
    auto phased = original;
    phased.battlefield[0].card = Copy("Frenetic Efreet",7);
    // Exercise the actual whole-Permanent phase-out/phase-in path using a
    // deterministic winning event; this is a primitive, not an advertised response.
    while (!CoinFlipResultAt(phased,7,0,0,true)) { ++phased.game_seed; }
    ResolveFreneticStack(phased,0,7,1);
    REQUIRE(phased.phased_out_permanents.size() == 1);
    CHECK_FALSE(static_cast<bool>(phased.phased_out_permanents.front().declared_attack_member));
    PhaseInCoinPermanents(phased,0);
    CHECK(RebuildDeclaredAttackersAfterPriority(phased,0,{7}).empty());
}

TEST_CASE("native attack membership: exact keys bind a member bit to its physical copy")
{
    Load(); GameState first; first.triad_rules_observable = true;
    first.phase = Phase::Combat; first.step = Step::DeclareAttackers;
    Put(first,"Arbor Elf",7,true); Put(first,"Arbor Elf",8,true);
    first.battlefield[0].declared_attack_member = true;
    auto second = first;
    second.battlefield[0].declared_attack_member = false;
    second.battlefield[1].declared_attack_member = true;
    CHECK_FALSE(first == second);
    for (const bool breakpoint : {false,true})
    { CHECK(TurnSolver::PriorityStateKeyForTest(first,breakpoint)
        != TurnSolver::PriorityStateKeyForTest(second,breakpoint)); }
    std::vector<std::uint64_t> a,b;
    FoldTriadRulesState(first,[&](auto value) { a.push_back(value); });
    FoldTriadRulesState(second,[&](auto value) { b.push_back(value); });
    CHECK(a != b);
    std::uint64_t ignored = 0;
    CHECK_FALSE(LandfallTargetFoldKey(first,first.battlefield[0],ignored,nullptr,true));
    CHECK(RemovalSelfTargetFoldKey(first,first.battlefield[0])
        != RemovalSelfTargetFoldKey(first,first.battlefield[1]));
    ClearDeclaredAttackMembership(first); ClearDeclaredAttackMembership(second);
    CHECK(first == second);
}


TEST_CASE("native attack priority: an explicitly ordered owned queue survives source departure")
{
    Load(); HumanPlaySuppress autonomous;
    GameState state; state.triad_rules_observable = true;
    state.phase = Phase::Combat; state.step = Step::DeclareAttackers;
    state.opponent_library_dealt = true; state.opponent2_slot = 0;
    Put(state,"Emrakul, the Aeons Torn",7);
    Put(state,"Ulamog, the Ceaseless Hunger",110008);
    state.battlefield.back().card.m_origin_head = Card::OriginHead::Opponent2;
    state.battlefield.back().owner_index = 1; // foreign source controlled by us
    for (int n = 0; n < 6; ++n)
    {
        Put(state,"Forest",110100+n);
        auto& permanent = state.battlefield.back(); permanent.controller_index = permanent.owner_index = 1;
        permanent.card.m_origin_head = Card::OriginHead::Opponent2;
    }
    for (int n = 0; n < 20; ++n)
    {
        auto card = Copy("Forest",100100+n); card.m_origin_head = Card::OriginHead::Player1;
        state.players[1].library.push_back(card);
    }
    for (int n = 0; n < 21; ++n)
    {
        auto card = Copy("Forest",110200+n); card.m_origin_head = Card::OriginHead::Opponent2;
        state.opponent2_library.push_back(card);
    }
    const auto captured = CaptureDeclaredAttackTriggers(state,0,{0,1},{{7,2},{110008,1}});
    REQUIRE(captured);
    const auto entries = DeclaredAttackTriggerEntries(state,0,*captured);
    REQUIRE(entries); REQUIRE(entries->size() == 2);
    CHECK((*entries)[0].source.m_number == 7); CHECK((*entries)[0].chosen_x == 6);
    CHECK((*entries)[1].source.m_number == 110008); CHECK((*entries)[1].chosen_x == 20);
    auto opposite = state;
    REQUIRE(QueueDeclaredAttackTriggers(opposite,0,*captured,{0,1}));
    CHECK(opposite.stack.back().source.m_number == 7);
    REQUIRE(QueueDeclaredAttackTriggers(state,0,*captured,{1,0}));
    REQUIRE(state.stack.size() == 2);
    CHECK(state.stack.back().source.m_number == 110008);
    CHECK(state.stack.back().source.m_origin_head == Card::OriginHead::Opponent2);
    CHECK(state.stack.back().player_target == 1);
    CHECK(state.players[1].library.size() == 20); CHECK(state.opponent2_library.size() == 21);
    CHECK(state.opponent2_graveyard.empty()); // announcement has resolved no effect
    // Primitive LKI witness: remove both source objects, retain the captured entries.
    state.battlefield.erase(state.battlefield.begin(),state.battlefield.begin()+2);
    EffectHandler handler;
    auto resolve_one = [&]
    {
        REQUIRE_FALSE(state.stack.empty());
        const auto entry = state.stack.back(); state.stack.pop_back();
        const auto* definition = CardDatabase::Instance().LookupCached(entry.source);
        REQUIRE(definition); REQUIRE(handler.Resolve(state,entry,*definition));
    };
    resolve_one();
    CHECK(state.players[1].library.empty()); CHECK(state.opponent2_library.size() == 21);
    REQUIRE(state.exile.size() == 20);
    for (const auto& card : state.exile) { CHECK(card.m_origin_head == Card::OriginHead::Player1); }
    CHECK_FALSE(OpponentHasLost(state));
    REQUIRE(state.stack.size() == 1); CHECK(state.stack.back().source.m_number == 7);
    CHECK(state.battlefield.size() == 6); CHECK(state.opponent2_graveyard.empty());
    resolve_one();
    CHECK(state.stack.empty()); CHECK(state.battlefield.empty());
    CHECK(state.players[1].graveyard.empty()); REQUIRE(state.opponent2_graveyard.size() == 6);
    for (const auto& card : state.opponent2_graveyard)
    { CHECK(card.m_origin_head == Card::OriginHead::Opponent2); }
}

TEST_CASE("native attack priority: malformed explicit orders and captured entries do not mutate zones")
{
    Load();
    auto initial = NativeDefenderNodeBoard();
    Put(initial,"Emrakul, the Aeons Torn",8);
    const auto captured = CaptureDeclaredAttackTriggers(initial,0,{0,1},{{7,2},{8,1}});
    REQUIRE(captured);
    StackEntry lower; lower.source = Copy("Lightning Bolt",90);
    initial.stack.push_back(lower);
    for (const std::vector<int> order : {std::vector<int>{},std::vector<int>{0},
        std::vector<int>{0,0},std::vector<int>{2,0},std::vector<int>{-1,1},std::vector<int>{0,1,1}})
    {
        auto state = initial;
        CHECK_FALSE(QueueDeclaredAttackTriggers(state,0,*captured,order));
        REQUIRE(state.stack.size() == 1); CHECK(state.stack.front().source.m_number == 90);
        CHECK(state.players[1].library.size() == 21); CHECK(state.opponent2_library.size() == 20);
        CHECK(state.exile.empty()); CHECK(state.battlefield.size() == initial.battlefield.size());
    }
    for (const int head : {-1,3})
    {
        auto malformed = *captured; malformed.front().defender_head = head;
        CHECK_FALSE(DeclaredAttackTriggerEntries(initial,0,malformed));
        auto state = initial;
        CHECK_FALSE(QueueDeclaredAttackTriggers(state,0,malformed,{0,1}));
        CHECK(state.stack.size() == 1); CHECK(state.exile.empty());
    }
    auto malformed = *captured; malformed.front().exile_top = -1;
    CHECK_FALSE(DeclaredAttackTriggerEntries(initial,0,malformed));
    CHECK_FALSE(DeclaredAttackTriggerEntries(initial,1,*captured));
    EffectHandler handler;
    StackEntry bad; bad.type = StackEntry::EntryType::Triggered;
    bad.trigger_kind = StackEntry::TriggerKind::DeclaredExileTop;
    bad.source = Copy("Ulamog, the Ceaseless Hunger",7); bad.player_target = 2;
    for (const int count : {-1,0})
    {
        auto state = initial; bad.chosen_x = count;
        CHECK_FALSE(handler.Resolve(state,bad,Def("Ulamog, the Ceaseless Hunger")));
        CHECK(state.opponent2_library.size() == 20); CHECK(state.exile.empty());
    }
    bad.chosen_x = 20; bad.player_target = 3;
    CHECK_FALSE(handler.Resolve(initial,bad,Def("Ulamog, the Ceaseless Hunger")));
    CHECK(initial.opponent2_library.size() == 20); CHECK(initial.exile.empty());
}

namespace {
struct DeclaredPriorityHookScope
{
    UpkeepResponseChooser* saved = g_play_upkeep_response_chooser;
    explicit DeclaredPriorityHookScope(UpkeepResponseChooser* chooser) { g_play_upkeep_response_chooser = chooser; }
    ~DeclaredPriorityHookScope() { g_play_upkeep_response_chooser = saved; }
};
GameState DeclaredPriorityBoard()
{
    GameState state; state.triad_rules_observable = true; state.turn_number = 2;
    state.deck_tracks_attacks = true;
    state.phase = Phase::Combat; state.step = Step::DeclareAttackers;
    state.players[0].life = 100; state.players[1].life = 3;
    Put(state,"Emrakul, the Aeons Torn",7); Put(state,"Mountain",8);
    state.players[0].hand.push_back(Copy("Lightning Bolt",9));
    for (int n = 0; n != 8; ++n) { state.players[0].library.push_back(Copy("Forest",100+n)); }
    return state;
}
bool OpenDeclaredPriorityBoard(GameState& state)
{
    const auto captured = CaptureDeclaredAttackTriggers(state,0,{0},{{7,1}});
    return captured && OpenDeclaredAttackPriority(state,0,{0},*captured);
}
}

TEST_CASE("native attack responses: owned placement precedes all priority and preserves future crossing choices")
{
    Load(); auto state = DeclaredPriorityBoard(); Put(state,"Ulamog, the Ceaseless Hunger",10);
    const auto captured = CaptureDeclaredAttackTriggers(state,0,{0,2},{{7,1},{10,1}});
    REQUIRE(captured); REQUIRE(OpenDeclaredAttackPriority(state,0,{0,2},*captured));
    UpkeepResponseScript future;
    future.root_h1 = 123; future.root_h2 = 456;
    state.scripted_upkeep_responses = std::make_shared<const UpkeepResponseScript>(future);
    state.upkeep_response_cursor = 0;
    const auto future_receipt = state.scripted_upkeep_responses;
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    const auto menu = CollectUpkeepResponses(state); REQUIRE(menu.size() == 2);
    for (const auto& choice : menu) { CHECK(choice.kind == UpkeepResponseChoice::Kind::AttackTrigger); }
    CHECK_FALSE(game.PassUpkeepPriority(state));
    auto altered = state;
    altered.waiting_declared_attack_triggers.front().player_target = 2;
    CHECK(TurnSolver::PriorityStateKeyForTest(state,false) != TurnSolver::PriorityStateKeyForTest(altered,false));
    auto malformed = menu.front(); malformed.attack_trigger.chosen_x = 99;
    const auto before = state;
    CHECK(ApplyUpkeepResponsePrefix(state,game,UpkeepResponseScript{{malformed}}) == UpkeepResponseResult::Invalid);
    CHECK(state == before);
    REQUIRE(ApplyUpkeepResponsePrefix(state,game,UpkeepResponseScript{{menu.back()}}) == UpkeepResponseResult::NeedChoice);
    CHECK(state.stack.back().source.m_number == 10);
    auto current = CollectUpkeepResponses(state); REQUIRE(current.size() == 1);
    REQUIRE(ApplyUpkeepResponsePrefix(state,game,UpkeepResponseScript{{current.front()}}) == UpkeepResponseResult::NeedChoice);
    CHECK(state.stack.back().source.m_number == 7);
    current = CollectUpkeepResponses(state);
    CHECK(std::any_of(current.begin(),current.end(),[](const auto& choice)
    { return choice.kind == UpkeepResponseChoice::Kind::Spell && choice.action.cast_card_number == 9; }));
    CHECK(state.scripted_upkeep_responses == future_receipt); CHECK(state.upkeep_response_cursor == 0);
    CHECK(state.players[1].life == 3); CHECK(state.stack.size() == 2);
}

TEST_CASE("native attack responses: real declaration taps once and permits Bolt above unresolved annihilator")
{
    Load();
    for (const int depth : {0,1})
    {
        auto state = DeclaredPriorityBoard();
        state.phase = Phase::PreCombatMain; state.step = Step::MainPhase;
        int calls = 0;
        UpkeepResponseChooser chooser = [&](const GameState& current,const std::vector<UpkeepResponseChoice>& menu)
        {
            ++calls;
            REQUIRE(current.phase == Phase::Combat); REQUIRE(current.step == Step::DeclareAttackers);
            REQUIRE(current.battlefield.front().tapped);
            CHECK(current.battlefield.front().AttacksThisTurn() == 1);
            if (!current.waiting_declared_attack_triggers.empty())
            {
                CHECK(current.stack.empty()); CHECK(calls == 1);
                return 0;
            }
            if (calls == 2)
            {
                REQUIRE(current.stack.size() == 1);
                const auto bolt = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
                { return choice.kind == UpkeepResponseChoice::Kind::Spell && choice.action.cast_card_number == 9; });
                REQUIRE(bolt != menu.end()); return bolt->menu_rank;
            }
            const auto pass = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
            { return choice.kind == UpkeepResponseChoice::Kind::Pass; });
            REQUIRE(pass != menu.end()); return pass->menu_rank;
        };
        DeclaredPriorityHookScope hook(&chooser);
        AIEngine ai(MulliganProfile::DefaultProfile(),depth,0); ai.SetMaxTurns(2);
        GameEngine game(ai); MtgTestSeam::GeCombatPhase(game,state);
        CHECK(calls == 3); CHECK(OpponentHasLost(state));
        REQUIRE(state.stack.size() == 1);
        CHECK(state.stack.back().trigger_kind == StackEntry::TriggerKind::DeclaredAnnihilator);
        CHECK(state.stack.back().source.m_number == 7);
        CHECK(state.battlefield.front().AttacksThisTurn() == 1);
        CHECK_FALSE(static_cast<bool>(state.battlefield.front().declared_attack_member));
        CHECK(state.declared_attack_priority_numbers.empty()); CHECK(state.waiting_declared_attack_triggers.empty());
        CHECK(state.spells_cast_this_turn == 1);
    }
    // Without a viewer override, only Bolt can win this round: combat is fogged.
    // This exercises the real fresh-choice search/rebind adapter at depth 1.
    HumanPlaySuppress autonomous;
    DeclaredPriorityHookScope no_viewer(nullptr);
    auto current = DeclaredPriorityBoard(); current.combat_damage_prevented_this_turn = true;
    current.phase = Phase::PreCombatMain; current.step = Step::MainPhase;
    TurnSolver::ClearPerGameCaches();
    AIEngine searched(MulliganProfile::DefaultProfile(),1,0); searched.SetMaxTurns(2);
    GameEngine real(searched); MtgTestSeam::GeCombatPhase(real,current);
    CHECK(OpponentHasLost(current)); CHECK(current.turn_number == 2);
    CHECK(current.spells_cast_this_turn == 1);
    CHECK(std::any_of(current.players[0].graveyard.begin(),current.players[0].graveyard.end(),[](const Card& card)
    { return card.m_number == 9; }));
    // A real instant response can remove the attacking source. Its captured
    // annihilator remains pending, while that incarnation never deals damage.
    auto departed = DeclaredPriorityBoard(); departed.players[1].life = 100;
    departed.deck_has_gy_shuffle = true;
    departed.battlefield[0].card.m_origin_head = Card::OriginHead::Player0;
    departed.battlefield[1].card = Copy("Swamp",8);
    departed.players[0].hand = {Copy("Culling the Weak",11)};
    for (int n = 0; n != 6; ++n)
    {
        Put(departed,"Forest",opponentdeck::kNumberBase+n);
        auto& land = departed.battlefield.back(); land.controller_index = land.owner_index = 1;
        land.card.m_origin_head = Card::OriginHead::Player1;
    }
    bool sacrificed = false, observed_cost_trigger = false;
    UpkeepResponseChooser remove_source = [&](const GameState& board,const std::vector<UpkeepResponseChoice>& menu)
    {
        if (!board.waiting_declared_attack_triggers.empty()) { return 0; }
        if (!sacrificed)
        {
            const auto culling = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
            { return choice.kind == UpkeepResponseChoice::Kind::Spell && choice.action.cast_card_number == 11
                && choice.action.soulfire_own_targets == 7; });
            REQUIRE(culling != menu.end()); sacrificed = true; return culling->menu_rank;
        }
        if (board.stack.size() == 3)
        {
            CHECK(board.stack.back().trigger_kind == StackEntry::TriggerKind::GraveyardShuffle);
            CHECK(board.stack.front().trigger_kind == StackEntry::TriggerKind::DeclaredAnnihilator);
            CHECK(board.stack.front().source.m_number == 7); observed_cost_trigger = true;
        }
        const auto pass = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
        { return choice.kind == UpkeepResponseChoice::Kind::Pass; });
        REQUIRE(pass != menu.end()); return pass->menu_rank;
    };
    DeclaredPriorityHookScope departure_hook(&remove_source);
    AIEngine literal(MulliganProfile::DefaultProfile(),0); GameEngine departure_game(literal);
    MtgTestSeam::GeCombatPhase(departure_game,departed);
    CHECK(sacrificed); CHECK(observed_cost_trigger); CHECK(departed.stack.empty());
    CHECK(departed.players[1].life == 100); CHECK(departed.players[1].graveyard.size() == 6);
    CHECK(std::none_of(departed.battlefield.begin(),departed.battlefield.end(),[](const auto& permanent)
    { return permanent.card.m_number == 7; }));
    CHECK(std::any_of(departed.players[0].library.begin(),departed.players[0].library.end(),[](const Card& card)
    { return card.m_number == 7; }));
}

TEST_CASE("native attack responses: complete shallow search owns its prefix and rejects inherited hard cuts")
{
    Load(); HumanPlaySuppress autonomous;
    auto state = DeclaredPriorityBoard(); REQUIRE(OpenDeclaredPriorityBoard(state));
    TurnSolver::ClearPerGameCaches();
    SearchBudget tiny(1); int subdepth = -1; bool truncated = true;
    const auto selected = TurnSolver::ChooseDeclaredAttackResponses(state,CombatContinuationPosition::Regular,{},1,2,
        &tiny,false,nullptr,&subdepth,&truncated);
    REQUIRE(selected); CHECK(subdepth == 0); CHECK_FALSE(truncated); CHECK(tiny.Limit() == 1);
    REQUIRE_FALSE(selected->choices.empty());
    CHECK(selected->choices.front().kind == UpkeepResponseChoice::Kind::AttackTrigger);
    auto forecast = state; AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    CHECK(ApplyUpkeepResponsePrefix(forecast,game,*selected) == UpkeepResponseResult::Complete);
    CHECK((OpponentHasLost(forecast) || (forecast.stack.empty() && forecast.waiting_declared_attack_triggers.empty())));
    CHECK(state.stack.empty()); REQUIRE(state.waiting_declared_attack_triggers.size() == 1);
    TurnSolver::ClearPerGameCaches();
    SearchBudget hard(1); hard.SetOverrunLimit(1); hard.Consume(1);
    subdepth = 42; truncated = false;
    const auto cut = TurnSolver::ChooseDeclaredAttackResponses(state,CombatContinuationPosition::Regular,{},1,2,
        &hard,false,nullptr,&subdepth,&truncated);
    CHECK_FALSE(cut); CHECK(subdepth == -1); CHECK(truncated); CHECK(hard.OverrunLimit() == 1);
}

TEST_CASE("native attack responses: actual and forecast resolve one captured exile without redeclaring")
{
    Load(); HumanPlaySuppress autonomous;
    auto initial = NativeDefenderNodeBoard(); initial.opponent2_slot = 0xFF;
    initial.deck_tracks_attacks = true;
    UpkeepResponseScript future; future.root_h1 = 123;
    const auto receipt = std::make_shared<const UpkeepResponseScript>(future);
    initial.scripted_upkeep_responses = receipt;
    auto forecast = initial;
    { const greedywindow::Frame frame(0); const TurnSolver::MainContinuationScope context(2,false,nullptr);
      RolloutSimulateCombat(forecast); }
    auto actual = initial;
    AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
    MtgTestSeam::GeCombatPhase(game,actual);
    for (const auto* state : {&forecast,&actual})
    {
        CHECK(state->players[1].library.size() == 1); CHECK(state->exile.size() == 20);
        CHECK(state->players[1].life == 90); CHECK_FALSE(OpponentHasLost(*state));
        CHECK(state->battlefield.front().AttacksThisTurn() == 1);
        CHECK_FALSE(static_cast<bool>(state->battlefield.front().declared_attack_member));
        CHECK(state->declared_attack_priority_numbers.empty()); CHECK(state->waiting_declared_attack_triggers.empty());
        CHECK(state->stack.empty()); CHECK(state->scripted_upkeep_responses == receipt);
        CHECK(state->upkeep_response_cursor == 0);
    }
}

TEST_CASE("native attack responses: an untapped declared land stays untapped through both damage pipelines")
{
    Load();
    // The literal targeted untap is the human-play model; autonomous Triad play gives the Elf's mana to the payer.
    struct LiteralUntapModel
    {
        LiteralUntapModel() { t_literal_untap_model_for_test = 1; }
        ~LiteralUntapModel() { t_literal_untap_model_for_test = -1; }
    } literal;
    for (const bool double_strike : {false,true})
    {
        GameState state; state.triad_rules_observable = true; state.turn_number = 2;
        state.deck_tracks_attacks = true;
        state.players[0].life = state.players[1].life = 100;
        Put(state,"Emrakul, the Aeons Torn",7); Put(state,"Forest",8);
        state.battlefield[0].temp_double_strike = double_strike;
        state.battlefield[1].is_animated = true;
        Put(state,"Arbor Elf",12); Put(state,"Deeproot Pilgrimage",13);
        const std::vector<std::string> declared{"Emrakul, the Aeons Torn","Forest"};
        AttackersChooser attackers = [&](int) { return &declared; };
        struct AttackerHook
        {
            AttackersChooser* saved = g_play_attackers_chooser;
            explicit AttackerHook(AttackersChooser* hook) { g_play_attackers_chooser = hook; }
            ~AttackerHook() { g_play_attackers_chooser = saved; }
        } attacker_hook(&attackers);
        bool activated = false, resolved_untap = false;
        UpkeepResponseChooser chooser = [&](const GameState& current,const std::vector<UpkeepResponseChoice>& menu)
        {
            if (!current.waiting_declared_attack_triggers.empty()) { return 0; }
            const auto forest = std::find_if(current.battlefield.begin(),current.battlefield.end(),[](const auto& permanent)
            { return permanent.card.m_number == 8; });
            REQUIRE(forest != current.battlefield.end());
            if (!activated)
            {
                CHECK(forest->tapped);
                const auto untap = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
                { return choice.kind == UpkeepResponseChoice::Kind::Activation
                    && choice.action.sac_source_id == 12 && choice.action.sac_victim_id == 8; });
                REQUIRE(untap != menu.end()); activated = true; return untap->menu_rank;
            }
            if (!forest->tapped) { resolved_untap = true; }
            const auto pass = std::find_if(menu.begin(),menu.end(),[](const auto& choice)
            { return choice.kind == UpkeepResponseChoice::Kind::Pass; });
            REQUIRE(pass != menu.end()); return pass->menu_rank;
        };
        DeclaredPriorityHookScope hook(&chooser);
        AIEngine ai(MulliganProfile::DefaultProfile(),0); GameEngine game(ai);
        MtgTestSeam::GeCombatPhase(game,state);
        CHECK(activated); CHECK(resolved_untap); CHECK(state.stack.empty());
        const auto forest = std::find_if(state.battlefield.begin(),state.battlefield.end(),[](const auto& permanent)
        { return permanent.card.m_number == 8; });
        REQUIRE(forest != state.battlefield.end()); CHECK_FALSE(forest->tapped);
        CHECK(forest->AttacksThisTurn() == 1);
        const auto arbor = std::find_if(state.battlefield.begin(),state.battlefield.end(),[](const auto& permanent)
        { return permanent.card.m_number == 12; });
        REQUIRE(arbor != state.battlefield.end()); CHECK(arbor->tapped); CHECK(arbor->AttacksThisTurn() == 0);
        CHECK(std::count_if(state.battlefield.begin(),state.battlefield.end(),[](const auto& permanent)
        { return permanent.is_token && CardHasSubtype(permanent.card,"Merfolk"); }) == 1);
    }
}

TEST_CASE("Walk the Aeons buyback: the victims are three distinct live Islands, checked before payment")
{
    Load();
    GameState state;
    for (int id : {11, 12, 13}) { Put(state, "Island", id); }
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,12,13") == (std::vector<int>{11, 12, 13}));
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,11,12").empty());
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,12,13suffix").empty());
    CHECK(WalkBuybackVictimNumbers(state, 0, "buyback:11,12,99").empty());
    CHECK(WalkBuybackVictimNumbers(state, 1, "buyback:11,12,13").empty());
    const CardDefinition& walk = Def("Walk the Aeons");
    CHECK(CastMandatoryVictimsPresent(state, 0, walk, "buyback:11,12,13"));
    CHECK(CastMandatoryVictimsPresent(state, 0, walk, ""));               // no buyback: nothing to sacrifice
    const auto before = state.battlefield;
    CHECK_FALSE(PayWalkBuyback(state, 0, "buyback:11,11,12"));
    CHECK(state.battlefield == before);
    // A stale pin (an earlier action spent a named Island) refuses the cast before any mana is paid.
    state.battlefield.pop_back();
    CHECK_FALSE(CastMandatoryVictimsPresent(state, 0, walk, "buyback:11,12,13"));
}
