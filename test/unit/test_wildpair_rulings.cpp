// Unit tests for the WILD PAIR USER rulings of 2026-12-25 (docs/design/analysis-Wild Pair.md, "USER rulings of
// 2026-12-25"). Written under the CPU-free phase rule (no build, no run): syntax-checked only.
//  (c) "Dreadnoughts should only sacrifice other Dreadnoughts off Wild Pair. It should be pruned in casting because it is
//      literally strictly worse in Goldfish." -- WildPairProvider::PruneSacPowerMenu / CollectedActionAllowed
//      (MTG_WILDPAIR_DREADNOUGHT_PRUNE, default ON).
//  (d) "We should actually prune Ashen Rider's trigger to one of the opponent's permanents as long as they have some. I
//      suppose we should prioritize creatures, largest first, and then lands." -- WildPairProvider::CastTriggerTargetOrder
//      / ExileTargetTriggerOneOpponentPick (MTG_WILDPAIR_RIDER_PRUNE, default ON).
//  (a) Iona: "For Iona I don't think we need to search her colour. You can choose the best one against the opponent based
//      on cards in their deck and call it a day." / "If that locks them fully, then it is a true lock." --
//      opponentdeck::OpponentCastBlockPickColor / CountHandSidesUnderBlock, freeturn::HeadLocked / FreeTurnMayFollow.
//  Q3 storage: "we should try to prevent the need to tap other storage lands or Lotus Blooms etc. even if that costs us
//      additional counters. We should not pick a few counters from here a few from there." --
//      WildPairProvider::StorageFitCountsEveryBankedSource (MTG_WILDPAIR_STORAGE_FEWEST_BANKED, default ON).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/FreeTurns.h"
#include "core/OpponentDeck.h"
#include "runner/GoldFishRunner.h"
#include "ai/ManaPayment.h"

#include <string>
#include <vector>

namespace
{
void LoadWpR()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DwR(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
int PutWR(GameState& s, const std::string& name, int number, bool fresh, int controller = 0)
{
    Permanent p;
    p.card              = DwR(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = fresh;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
template <typename Zone>
void ZoneWR(Zone& zone, const std::string& name, int number)
{
    Card c = DwR(name).card;
    c.m_number = number;
    zone.push_back(c);
}
Action CastWR(const std::string& name)
{
    Action a;
    a.kind       = Action::Kind::CastFromHand;
    a.card_name  = name;
    a.def        = &DwR(name);
    a.hand_index = -1;
    a.cost       = DwR(name).card.m_mana_cost;
    return a;
}
GameState FreshWR()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}
const char* const kDread = "Phyrexian Dreadnought";
const char* const kRiderR = "Ashen Rider";

bool OnBoardWR(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}
// The ranks the last champion-stream event offered (the probe-and-fan's view of the Rider's trigger).
thread_local int g_wr_last_ranks = -1;
void RecordRanksWR(int, int ranks, bool, int) { g_wr_last_ranks = ranks; }

// Enter a Rider (ours) and drain its exile trigger under `pins`, with the champion-stream probe recording the rank count.
void EnterRiderWR(GameState& s, int number, std::vector<int> pins)
{
    const int r = PutWR(s, kRiderR, number, /*fresh=*/true);
    g_prophets_champion_pins = &pins;
    g_prophets_champion_cursor = 0;
    g_champion_stream_probe = &RecordRanksWR;
    g_wr_last_ranks = -1;
    FireOwnEtbTriggers(s, 0, r, std::string(), -1);
    DrainPendingEtbBounces(s);
    g_champion_stream_probe = nullptr;
    g_prophets_champion_pins = nullptr;
    g_prophets_champion_cursor = 0;
}
}   // namespace

TEST_CASE("Wild Pair (c): the Dreadnought menu is the one fresh partner Dreadnought, with no decline")
{
    LoadWpR();
    GameState s = FreshWR();
    const int old_horror = PutWR(s, "Hunted Horror", 10, /*fresh=*/false);
    const int rhonas     = PutWR(s, "Rhonas the Indomitable", 11, false);
    const int a          = PutWR(s, kDread, 20, /*fresh=*/true);    // the cast one
    const int b          = PutWR(s, kDread, 21, /*fresh=*/true);    // fetched by Wild Pair; its trigger resolves first
    WildPairProvider wp;
    std::vector<std::vector<int>> menu{ { old_horror, rhonas }, { a }, { b }, { a, old_horror } };
    // B's trigger (entrant 21): only "sacrifice A"; the decline is dropped.
    CHECK(wp.PruneSacPowerMenu(s, 0, 21, menu));
    REQUIRE(menu.size() == 1u);
    CHECK(menu.front() == std::vector<int>{ a });
}

TEST_CASE("Wild Pair (c): with no fresh partner the Dreadnought sacrifices itself (empty menu)")
{
    LoadWpR();
    GameState s = FreshWR();
    const int old_horror = PutWR(s, "Hunted Horror", 10, false);
    const int old_dread  = PutWR(s, kDread, 12, /*fresh=*/false);   // attack-ready: never traded for a sick one
    PutWR(s, kDread, 20, true);                                     // the entrant
    WildPairProvider wp;
    std::vector<std::vector<int>> menu{ { old_horror, old_dread }, { old_dread } };
    CHECK_FALSE(wp.PruneSacPowerMenu(s, 0, 20, menu));
    CHECK(menu.empty());
}

TEST_CASE("Wild Pair (c): a Dreadnought cast is offered only when its Wild Pair trigger can fetch another")
{
    LoadWpR();
    WildPairProvider wp;
    REQUIRE(wp.RestrictsCollectedActions());
    const Action dread = CastWR(kDread);
    const Action horror = CastWR("Hunted Horror");
    {
        GameState s = FreshWR();
        ZoneWR(s.players[0].library, kDread, 30);
        CHECK_FALSE(wp.CollectedActionAllowed(s, dread, true));      // no Wild Pair anywhere
        CHECK(wp.CollectedActionAllowed(s, horror, true));           // other casts untouched
    }
    {
        GameState s = FreshWR();
        ZoneWR(s.players[0].library, kDread, 30);
        ZoneWR(s.players[0].hand, "Wild Pair", 31);
        CHECK(wp.CollectedActionAllowed(s, dread, true));            // Wild Pair castable first in the same plan
    }
    {
        GameState s = FreshWR();
        PutWR(s, "Wild Pair", 31, false);
        CHECK_FALSE(wp.CollectedActionAllowed(s, dread, false));     // no Dreadnought left to fetch
        ZoneWR(s.players[0].library, kDread, 30);
        CHECK(wp.CollectedActionAllowed(s, dread, false));
    }
}

TEST_CASE("Wild Pair (d): the Rider's target order is the opponent's creatures largest first, then its lands, then ours")
{
    LoadWpR();
    GameState s = FreshWR();
    const int our_forest = PutWR(s, "Forest", 10, false);
    const int opp_forest = PutWR(s, "Forest", 201, false, /*controller=*/1);
    const int opp_rhonas = PutWR(s, "Rhonas the Indomitable", 202, false, 1);   // 5/5
    const int opp_horror = PutWR(s, "Hunted Horror", 203, false, 1);            // 7/7 (the card itself is not protected)
    const int our_horror = PutWR(s, "Hunted Horror", 11, false);
    WildPairProvider wp;
    std::vector<int> reps{ our_forest, opp_forest, opp_rhonas, opp_horror, our_horror };
    wp.CastTriggerTargetOrder(s, 0, /*destroy=*/false, reps);
    REQUIRE(reps.size() == 5u);
    CHECK(reps[0] == opp_horror);   // largest opposing creature first
    CHECK(reps[1] == opp_rhonas);
    CHECK(reps[2] == opp_forest);   // then its land
    CHECK(reps[3] == our_forest);   // our side keeps the base order (lands before creatures)
    CHECK(reps[4] == our_horror);
    CHECK(wp.ExileTargetTriggerOneOpponentPick(s, 0));
}

TEST_CASE("Wild Pair (d): with an opposing target the Rider's trigger is ONE option -- the front -- even under a pin")
{
    LoadWpR();
    WildPairProvider wp;
    GameState s = FreshWR();
    s.m_provider = &wp;
    PutWR(s, "Forest", 201, false, 1);
    PutWR(s, "Rhonas the Indomitable", 202, false, 1);
    PutWR(s, "Forest", 10, false);
    EnterRiderWR(s, 4, { 2 });           // a stale pin for rank 2 is ignored
    CHECK(g_wr_last_ranks == 1);          // the probe-and-fan sees one option: no fan
    CHECK_FALSE(OnBoardWR(s, 202));       // the opposing creature is exiled
    CHECK(OnBoardWR(s, 201));
    CHECK(OnBoardWR(s, 10));
    CHECK(OnBoardWR(s, 4));
}

TEST_CASE("Wild Pair (d): only an opposing land -> it is the one option; no opposing target -> our side stays searched")
{
    LoadWpR();
    WildPairProvider wp;
    {
        GameState s = FreshWR();
        s.m_provider = &wp;
        PutWR(s, "Forest", 201, false, 1);
        PutWR(s, "Forest", 10, false);
        EnterRiderWR(s, 4, { 1 });
        CHECK(g_wr_last_ranks == 1);
        CHECK_FALSE(OnBoardWR(s, 201));
        CHECK(OnBoardWR(s, 10));
    }
    {
        GameState s = FreshWR();
        s.m_provider = &wp;
        PutWR(s, "Forest", 10, false);    // ours only: the Rider itself and the Forest are both searched
        EnterRiderWR(s, 4, { 1 });
        CHECK(g_wr_last_ranks == 2);
        CHECK(OnBoardWR(s, 10));          // base order: our untapped land (tier 3) before our creature (tier 4) ...
        CHECK_FALSE(OnBoardWR(s, 4));     // ... so rank 1 is the Rider itself
    }
}

// ---- (a) IONA -------------------------------------------------------------------------------------------------------
namespace
{
Card OppCardWR(const std::string& name, int number)
{
    Card c = DwR(name).card;
    c.m_number = number;
    return c;
}
// A real-opponent board whose dealt list picks RED for Iona (found by scanning the pool, so the test does not hard-code a
// slot), one opposing Mountain on the battlefield, and the given hand.
GameState IonaBoardWR(const std::vector<std::string>& hand)
{
    GameState s = FreshWR();
    s.opponent_plays_lands = true;
    s.opponent_library_dealt = true;
    bool found = false;
    for (std::size_t slot = 0; slot < opponentdeck::Pool().size() && !found; ++slot)
    {
        s.opponent_slot = static_cast<std::uint8_t>(slot);
        found = opponentdeck::OpponentCastBlockPickColor(s) == static_cast<int>(Color::Red);
    }
    REQUIRE_MESSAGE(found, "no pool list picks red");
    PutWR(s, "Mountain", opponentdeck::kNumberBase + 50, false, /*controller=*/1);
    int n = opponentdeck::kNumberBase + 60;
    for (const std::string& h : hand) { s.players[1].hand.push_back(OppCardWR(h, n++)); }
    return s;
}
}   // namespace

TEST_CASE("Wild Pair (a): Iona's colour is the one blocking the most nonland copies of the opponent's list")
{
    LoadWpR();
    CHECK(DwR("Iona, Shield of Emeria").params.opponents_cant_cast_chosen_color);
    GameState s = FreshWR();
    CHECK(opponentdeck::OpponentCastBlockPickColor(s) == -1);   // no dealt pool list
    s.opponent_plays_lands = true;
    for (std::size_t slot = 0; slot < opponentdeck::Pool().size(); ++slot)
    {
        s.opponent_slot = static_cast<std::uint8_t>(slot);
        const int k = opponentdeck::OpponentCastBlockPickColor(s);
        REQUIRE(k >= 0);
        REQUIRE(k < 5);
        const std::array<int, 5>& n = opponentdeck::NonlandColourCopies(slot);
        for (int j = 0; j < 5; ++j)
        {
            CHECK(n[static_cast<std::size_t>(k)] >= n[static_cast<std::size_t>(j)]);
            if (j < k) { CHECK(n[static_cast<std::size_t>(j)] < n[static_cast<std::size_t>(k)]); }   // ties -> WUBRG
        }
    }
    // The mask is live only while WE control an Iona.
    s.opponent_slot = 0;
    CHECK(opponentdeck::OpponentCastBlockedMask(s) == 0u);
    PutWR(s, "Iona, Shield of Emeria", 7, false);
    CHECK(opponentdeck::OpponentCastBlockedMask(s)
          == Card::Bit(static_cast<Color>(opponentdeck::OpponentCastBlockPickColor(s))));
}

TEST_CASE("Wild Pair (a): under Iona a hand of only her colour is no castable nonland -- the lock is a TRUE lock")
{
    LoadWpR();
    const std::uint32_t red = Card::Bit(Color::Red);
    {
        std::vector<Card> hand{ OppCardWR("Mountain", 1), OppCardWR("Lightning Bolt", 2) };
        CHECK(opponentdeck::CountHandSidesUnderBlock(hand, 0).nonlands == 1);
        CHECK(opponentdeck::CountHandSidesUnderBlock(hand, red).nonlands == 0);
        CHECK(opponentdeck::CountHandSidesUnderBlock(hand, Card::Bit(Color::White)).nonlands == 1);
    }
    {
        GameState s = IonaBoardWR({ "Lightning Bolt", "Lightning Bolt" });
        CHECK_FALSE(freeturn::HeadLocked(s, 1));                  // no Iona: it holds a castable Bolt
        CHECK_FALSE(freeturn::LockHolds(s));
        PutWR(s, "Iona, Shield of Emeria", 7, false);             // Iona names red: nothing castable left
        CHECK(freeturn::HeadLocked(s, 1));
        CHECK(freeturn::LockHolds(s));
    }
    {
        GameState s = IonaBoardWR({ "Lightning Bolt", "Swords to Plowshares" });
        PutWR(s, "Iona, Shield of Emeria", 7, false);
        CHECK_FALSE(freeturn::HeadLocked(s, 1));                  // the white Swords is still castable
    }
    {
        GameState s = IonaBoardWR({ "Lightning Bolt" });
        PutWR(s, "Iona, Shield of Emeria", 7, false);
        PutWR(s, "Rhonas the Indomitable", opponentdeck::kNumberBase + 70, false, 1);   // an opposing creature
        CHECK(freeturn::HeadLocked(s, 1));
        CHECK_FALSE(freeturn::LockHolds(s));                      // a creature still defeats the lock
    }
}

TEST_CASE("Wild Pair (a): the reachable-lock certificate discounts Iona's colour whenever the deck holds her")
{
    LoadWpR();
    GameState s = IonaBoardWR({ "Mountain", "Lightning Bolt" });   // a sure land + a red nonland, Iona NOT on board
    s.deck_has_free_turn = true;
    s.deck_free_turn_hand_intact = true;
    s.deck_has_opp_cast_color_block = false;
    CHECK_FALSE(freeturn::FreeTurnMayFollow(s));                  // certified: the Bolt keeps it out of the lock
    s.deck_has_opp_cast_color_block = true;                       // an Iona cast later this turn would block the Bolt
    CHECK(freeturn::FreeTurnMayFollow(s));
    s.players[1].hand.push_back(OppCardWR("Swords to Plowshares", opponentdeck::kNumberBase + 90));
    CHECK_FALSE(freeturn::FreeTurnMayFollow(s));                  // a white nonland is evidence again
}

TEST_CASE("Wild Pair (a): Iona alone gives a deck the free-turn lock trait")
{
    LoadWpR();
    Decklist deck;
    deck.mainboard.push_back(DwR("Forest").card);
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(deck));
    deck.mainboard.push_back(DwR("Iona, Shield of Emeria").card);
    CHECK(GoldFishRunner::DeckMayLockOpponent(deck));
}

// ---- Q3 STORAGE SELECTION ---------------------------------------------------------------------------------------------
TEST_CASE("Wild Pair Q3: one storage land pays the whole bill rather than a depletion counter plus a storage counter")
{
    LoadWpR();
    WildPairProvider wp;
    REQUIRE(wp.StorageFitCountsEveryBankedSource());
    REQUIRE(wp.StorageActivationAmount(FreshWR()) == StorageAmount::PlanExact);
    GameState s = FreshWR();
    s.m_provider = &wp;
    const int trees = PutWR(s, "Hollow Trees", 40, /*fresh=*/false);
    s.battlefield[static_cast<std::size_t>(trees)].storage_counters = 3;
    const int lot = PutWR(s, "Hickory Woodlot", 41, false);
    s.battlefield[static_cast<std::size_t>(lot)].counters.Add(Counter::Type::Depletion, 2);
    ManaCost bill;
    bill.generic = 2;
    bill.green = 1;
    REQUIRE(TapForCostShared(s, bill, /*for_creature=*/false, nullptr, /*honor_legacy_cco=*/true));
    // Whatever the greedy tapped first, the refit's first term (banked sources tapped) keeps the Woodlot out of it.
    const Permanent& t = s.battlefield[static_cast<std::size_t>(trees)];
    const Permanent& w = s.battlefield[static_cast<std::size_t>(lot)];
    CHECK(t.tapped);
    CHECK(t.storage_counters == 0);
    CHECK_FALSE(w.tapped);
    int dep = 0;
    for (const Counter& c : w.counters) { if (c.type == Counter::Type::Depletion) { dep = c.count; } }
    CHECK(dep == 2);
}
