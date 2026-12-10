#include <doctest/doctest.h>
#include "core/LifeChanges.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "core/EffectHandler.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

namespace
{
constexpr const char* kLockFixture = "Life lock primitive fixture";
Card LockCard(int number)
{
    static const bool registered = []
    {
        auto& db = CardDatabase::Instance();
        db.LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        const CardDefinition* base = db.Lookup("Arbor Elf");
        REQUIRE(base != nullptr);
        const CardDefinition copy = *base;
        db.Register(kLockFixture, [copy]
        {
            CardDefinition d = copy;
            d.card.m_name = kLockFixture;
            d.card.RehashName();
            d.params.controller_life_cant_change = true;
            return d;
        });
        return true;
    }();
    REQUIRE(registered);
    Card c = CardDatabase::Instance().Lookup(kLockFixture)->card;
    c.m_number = number;
    return c;
}
GameState LockedBoard(int controller = 0)
{
    GameState s;
    s.active_player_index = 0;
    s.players[0].life = 20;
    s.players[1].life = 20;
    Permanent p;
    p.card = LockCard(71);
    p.controller_index = controller;
    s.battlefield.push_back(p);
    return s;
}
void AddPermanent(GameState& state, const char* name, int number, int controller)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = controller;
    state.battlefield.push_back(p);
}
}

TEST_CASE("life lock: live controller and removal determine protection without deck stamps")
{
    GameState s = LockedBoard();
    CHECK(lifechange::LockedNow(s, 0));
    CHECK_FALSE(lifechange::LockedNow(s, 1));
    s.battlefield[0].controller_index = 1;
    CHECK_FALSE(lifechange::LockedNow(s, 0));
    CHECK(lifechange::LockedNow(s, 1));
    GameState copied = s;
    copied.battlefield.clear();
    CHECK_FALSE(lifechange::LockedNow(copied, 1));
    CHECK(lifechange::LockedNow(s, 1));
}

TEST_CASE("life lock: zero payment works and forbidden positive payment changes nothing")
{
    GameState s = LockedBoard();
    CHECK(lifechange::CanPay(s, 0, 0));
    CHECK(lifechange::PayNoEvents(s, 0, 0));
    CHECK_FALSE(lifechange::CanPay(s, 0, 1));
    CHECK_FALSE(lifechange::PayNoEvents(s, 0, 1));
    CHECK(s.players[0].life == 20);
    CHECK_FALSE(lifechange::CanPay(s, 1, -1));
    CHECK_FALSE(lifechange::CanPay(s, 1, 21));
    CHECK(lifechange::CanPay(s, 1, 20));
    CHECK(lifechange::PayNoEvents(s, 1, 20));
    CHECK(s.players[1].life == 0); // legality and the later SBA are separate
}

TEST_CASE("life lock: arithmetic reports actual change independently of event damage")
{
    GameState s = LockedBoard();
    CHECK(lifechange::ChangeNoEvents(s, 0, -7) == 0);
    CHECK(lifechange::ChangeNoEvents(s, 0, 7) == 0);
    CHECK(s.players[0].life == 20);
    CHECK(lifechange::ChangeNoEvents(s, 1, -7) == -7);
    CHECK(lifechange::ChangeNoEvents(s, 1, 4) == 4);
    CHECK(s.players[1].life == 17);
}

TEST_CASE("life lock: simultaneous snapshot survives removal while the next event reads live state")
{
    GameState s = LockedBoard(1);
    const auto event = lifechange::Snapshot(s);
    s.battlefield.clear();
    CHECK(lifechange::ChangeNoEvents(s, 1, -8, &event) == 0);
    CHECK(s.players[1].life == 20);
    CHECK(lifechange::ChangeNoEvents(s, 1, -3) == -3);
    CHECK(s.players[1].life == 17);
    CHECK(lifechange::ChangeNoEvents(s, 0, -2, &event) == -2);
}

TEST_CASE("life lock: set checks preserve totals and permit an unchanged total")
{
    GameState s = LockedBoard();
    CHECK(lifechange::SetNoEvents(s, 0, 20));
    CHECK_FALSE(lifechange::CanSet(s, 0, 1));
    CHECK_FALSE(lifechange::SetNoEvents(s, 0, 1));
    CHECK(s.players[0].life == 20);
    s.battlefield.clear();
    CHECK(lifechange::SetNoEvents(s, 0, 1));
    CHECK(s.players[0].life == 1);
}


TEST_CASE("life lock: zero remains payable below zero and removal unlocks positive payment")
{
    GameState s = LockedBoard();
    s.players[0].life = -3;
    CHECK(lifechange::CanPay(s, 0, 0));
    CHECK(lifechange::PayNoEvents(s, 0, 0));
    CHECK(s.players[0].life == -3);
    s.battlefield.clear();
    CHECK(lifechange::PayNoEvents(s, 0, 0));
    CHECK(s.players[0].life == -3);
    s.players[0].life = 20;
    CHECK(lifechange::PayNoEvents(s, 0, 2));
    CHECK(s.players[0].life == 18);
}

TEST_CASE("life lock: an unlocked simultaneous snapshot is not changed by a later entrant")
{
    GameState s = LockedBoard();
    const Permanent lock = s.battlefield.front();
    s.battlefield.clear();
    const auto event = lifechange::Snapshot(s);
    s.battlefield.push_back(lock);
    CHECK(lifechange::ChangeNoEvents(s, 0, -5, &event) == -5);
    CHECK(lifechange::ChangeNoEvents(s, 0, -2) == 0);
    CHECK(s.players[0].life == 15);
}


TEST_CASE("life lock: gain primitives do not fire gain or loss bookkeeping through a lock")
{
    GameState s = LockedBoard();
    s.dmg_events_armed = true;
    GainLife(s, 0, 5);
    CHECK(s.players[0].life == 20);
    CHECK(s.players[0].life_gained_this_turn == 0);
    s.battlefield[0].controller_index = 1;
    OpponentGainsLife(s, 0, 7);
    CHECK(s.players[1].life == 20);
    CHECK_FALSE(s.opponent_lost_life_this_turn);
    GainLife(s, 0, 3);
    CHECK(s.players[0].life == 23);
    CHECK(s.players[0].life_gained_this_turn == 3);
}

TEST_CASE("life lock: damage is dealt without life loss or Exquisite Blood triggers")
{
    GameState s = LockedBoard(1);
    AddPermanent(s, "Exquisite Blood", 72, 0);
    s.deck_has_opp_loss_lifegain = true;
    s.deck_tracks_noncombat_damage = true;
    SUBCASE("ordinary damage pipeline") { s.dmg_events_armed = false; }
    SUBCASE("damage event pipeline") { s.dmg_events_armed = true; }
    const dmgrx::SourceRef source{LockCard(73), 0, false};
    CHECK(dmgrx::ApplyDamageToPlayer(s, source, 1, 7, false) == 7);
    CHECK(s.players[1].life == 20);
    CHECK(s.players[0].life == 20);
    CHECK_FALSE(s.opponent_lost_life_this_turn);
    CHECK((s.player_dealt_damage_this_turn[1] & GameState::kDealtDamage) != 0);
    s.battlefield.erase(s.battlefield.begin());
    CHECK(dmgrx::ApplyDamageToPlayer(s, source, 1, 3, false) == 3);
    CHECK(s.players[1].life == 17);
    CHECK(s.players[0].life == 23);
    CHECK(s.opponent_lost_life_this_turn);
}

TEST_CASE("life lock: a sweeper uses protection from the same damage event")
{
    GameState s = LockedBoard();
    s.battlefield[0].owner_index = 0;
    SUBCASE("ordinary sweeper") { s.dmg_events_armed = false; }
    SUBCASE("damage event sweeper") { s.dmg_events_armed = true; }
    const CardDefinition* quake = CardDatabase::Instance().Lookup("Rolling Earthquake");
    REQUIRE(quake != nullptr);
    PerformDamageEachCreatureAndPlayer(s, 0, *quake, 2);
    CHECK_FALSE(lifechange::LockedNow(s, 0)); // the fixture's 1/1 died
    CHECK(s.players[0].life == 20); // simultaneous damage still saw its static ability
    CHECK(s.players[1].life == 20 - 2 * gamesetup::OpponentHeads());
    CHECK((s.player_dealt_damage_this_turn[0] & GameState::kDealtDamage) != 0);
    const dmgrx::SourceRef source{quake->card, 1, false};
    CHECK(dmgrx::ApplyDamageToPlayer(s, source, 0, 2, false) == 2);
    CHECK(s.players[0].life == 18); // a later event sees the resulting board
}

TEST_CASE("life lock: Purity replacement retains the original lock but Tamanoa triggers read the new board")
{
    GameState s = LockedBoard();
    s.battlefield[0].owner_index = 0;
    s.dmg_events_armed = true;
    AddPermanent(s, "Purity", 72, 0);
    const CardDefinition* quake = CardDatabase::Instance().Lookup("Rolling Earthquake");
    REQUIRE(quake != nullptr);
    SUBCASE("Purity cannot gain through the simultaneous lock")
    {
        PerformDamageEachCreatureAndPlayer(s, 0, *quake, 1);
        CHECK_FALSE(lifechange::LockedNow(s, 0));
        CHECK(s.players[0].life == 20);
        CHECK(s.players[0].life_gained_this_turn == 0);
    }
    SUBCASE("a later Tamanoa trigger can gain after the lock creature dies")
    {
        AddPermanent(s, "Tamanoa", 73, 0);
        PerformDamageEachCreatureAndPlayer(s, 0, *quake, 1);
        CHECK_FALSE(lifechange::LockedNow(s, 0));
        const int dealt = 3 + gamesetup::OpponentHeads(); // three creatures and the opposing player(s)
        CHECK(s.players[0].life == 20 + dealt);
        CHECK(s.players[0].life_gained_this_turn == dealt);
    }
}

TEST_CASE("life lock: Worldfire rechecks after exile and blocked exchanges leave toughness unchanged")
{
    GameState s = LockedBoard();
    SUBCASE("set without removing the lock")
    {
        CardParams effect;
        effect.each_player_life_becomes = 1;
        ResolveExileAllAndSetLife(s, effect);
        CHECK(s.players[0].life == 20);
        CHECK(s.players[1].life == 1);
    }
    SUBCASE("Worldfire removes its controller's lock first")
    {
        const CardDefinition* worldfire = CardDatabase::Instance().Lookup("Worldfire");
        REQUIRE(worldfire != nullptr);
        ResolveExileAllAndSetLife(s, worldfire->params);
        CHECK(s.players[0].life == 1);
        CHECK(s.players[1].life == 1);
        CHECK(s.battlefield.empty());
    }
    SUBCASE("exchange cannot partially set Tree toughness")
    {
        AddPermanent(s, "Tree of Redemption", 72, 0);
        const auto before = s.battlefield.back().card.m_toughness;
        ResolveExchangeLifeToughness(s, 0, 1);
        CHECK(s.players[0].life == 20);
        CHECK(s.battlefield.back().card.m_toughness == before);
    }
}

TEST_CASE("life lock: life-cost menus retain zero Deluge and forbid positive cycling or mana life costs")
{
    GameState s = LockedBoard();
    const CardDefinition* deluge = CardDatabase::Instance().Lookup("Toxic Deluge");
    const CardDefinition* wraith = CardDatabase::Instance().Lookup("Street Wraith");
    const CardDefinition* cost_land = CardDatabase::Instance().Lookup("Sunbaked Canyon");
    REQUIRE(deluge != nullptr);
    REQUIRE(wraith != nullptr);
    REQUIRE(cost_land != nullptr);
    CHECK(AllCreaturesMinusXLifePayable(s, 0, *deluge, 0));
    CHECK_FALSE(AllCreaturesMinusXLifePayable(s, 0, *deluge, 1));
    CHECK_FALSE(CyclingLifePayable(s, 0, *wraith));
    CHECK_FALSE(dmgev::CanPayManaTapLife(s, 0, *cost_land));
    CHECK(AllCreaturesMinusXLifePayable(s, 1, *deluge, 1));
    CHECK(CyclingLifePayable(s, 1, *wraith));
    CHECK(dmgev::CanPayManaTapLife(s, 1, *cost_land));
}

TEST_CASE("life lock: Vito loss is blocked without suppressing the original gain")
{
    GameState s = LockedBoard(1);
    AddPermanent(s, "Vito, Thorn of the Dusk Rose", 72, 0);
    GainLife(s, 0, 3);
    CHECK(s.players[0].life == 23);
    CHECK(s.players[1].life == 20);
    CHECK_FALSE(s.opponent_lost_life_this_turn);
}


TEST_CASE("life lock: shock entry cannot pay through an untapped pin")
{
    GameState s = LockedBoard();
    const CardDefinition* shock = CardDatabase::Instance().Lookup("Breeding Pool");
    REQUIRE(shock != nullptr);
    CHECK(LandWouldEnterTapped(s, *shock, true));
    CHECK_FALSE(LandEntryHasChoice(s, *shock));
    CHECK_FALSE(ApplyLandUntapPayment(s, *shock));
    CHECK(s.players[0].life == 20);
    EnterLand(s, *shock, 72);
    REQUIRE(s.battlefield.size() == 2);
    CHECK(s.battlefield.back().tapped);
    CHECK(s.players[0].life == 20);
    s.battlefield.erase(s.battlefield.begin());
    CHECK_FALSE(LandEntersTapped(s, *shock, true));
    CHECK(s.players[0].life == 18);
}

TEST_CASE("life lock: every typed fetch enters held and can activate after unlock")
{
    for (const char* name : {"Arid Mesa", "Windswept Heath", "Wooded Foothills",
                              "Misty Rainforest", "Scalding Tarn", "Polluted Delta",
                              "Marsh Flats", "Bloodstained Mire", "Verdant Catacombs"})
    {
        CAPTURE(name);
        GameState s = LockedBoard();
        s.game_seed = 91;
        const CardDefinition* fetch = CardDatabase::Instance().Lookup(name);
        const CardDefinition* target = CardDatabase::Instance().Lookup("Blood Crypt");
        REQUIRE(fetch != nullptr);
        REQUIRE(target != nullptr);
        REQUIRE(fetch->params.land_search_activation_cost.has_value());
        Card card = fetch->card; card.m_number = 72;
        s.players[0].hand.push_back(card);
        // Two shock targets cover every pair above; searches with no matching land must also shuffle.
        Card land = target->card; land.m_number = 73;
        s.players[0].library.push_back(land);
        land = CardDatabase::Instance().Lookup("Breeding Pool")->card; land.m_number = 74;
        s.players[0].library.push_back(land);
        LandPlayOptions opts; opts.fetch_target = "Blood Crypt";
        REQUIRE(PlayLandFromHand(s, 0, *fetch, opts));
        CHECK(s.players[0].hand.empty());
        CHECK(s.players[0].graveyard.empty());
        CHECK(s.players[0].life == 20);
        CHECK(s.search_count == 0);
        REQUIRE(s.battlefield.size() == 2);
        CHECK(s.battlefield.back().card.m_number == 72);
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 72, PermAbilityMode::SacLandSearch));
        ApplyLandSearchActivationPinned(s, 0, 1, *fetch, 0);
        CHECK(s.players[0].graveyard.empty());
        CHECK(s.search_count == 0);
        s.battlefield.erase(s.battlefield.begin());
        REQUIRE(PermAbilitySourceLive(s, 0, 72, PermAbilityMode::SacLandSearch));
        ApplyLandSearchActivationPinned(s, 0, 0, *fetch, 0);
        CHECK(s.search_count == 1);
        REQUIRE(s.players[0].graveyard.size() == 1);
        CHECK(s.players[0].graveyard.front().m_number == 72);
        CHECK(s.players[0].life <= 19);
    }
}

TEST_CASE("life lock: forbidden compound search cost preserves counters and source")
{
    GameState s = LockedBoard();
    AddPermanent(s, "Arid Mesa", 72, 0);
    CardDefinition compound = *CardDatabase::Instance().Lookup("Arid Mesa");
    compound.params.land_search_activation_remove_quest = 2;
    s.battlefield.back().quest_counters = 2;
    ApplyLandSearchActivationPinned(s, 0, 1, compound, 0);
    REQUIRE(s.battlefield.size() == 2);
    CHECK(s.battlefield.back().quest_counters == 2);
    CHECK(s.players[0].graveyard.empty());
    CHECK(s.players[0].life == 20);
    CHECK(s.search_count == 0);
    // Zero is legal even while locked, including a search that finds nothing.
    compound.params.land_search_activation_life_cost = 0;
    ApplyLandSearchActivationPinned(s, 0, 1, compound, 0);
    CHECK(s.battlefield.size() == 1);
    CHECK(s.players[0].graveyard.size() == 1);
    CHECK(s.players[0].life == 20);
    CHECK(s.search_count == 1);
}

TEST_CASE("life lock: entry callbacks finish before an unaffordable fetch activation")
{
    GameState s = LockedBoard();
    s.battlefield.clear();
    s.players[0].life = 1;
    AddPermanent(s, "Rampaging Baloths", 75, 0);
    AddPermanent(s, "Suture Priest", 76, 1);
    const CardDefinition* fetch = CardDatabase::Instance().Lookup("Arid Mesa");
    REQUIRE(fetch != nullptr);
    Card card = fetch->card; card.m_number = 72;
    s.players[0].hand.push_back(card);
    card = CardDatabase::Instance().Lookup("Mountain")->card; card.m_number = 73;
    s.players[0].library.push_back(card);
    LandPlayOptions opts; opts.fetch_target = "Mountain";
    REQUIRE(PlayLandFromHand(s, 0, *fetch, opts));
    CHECK(s.players[0].life == 0); // Beast entry resolved the opponent's Priest trigger.
    CHECK(s.players[0].graveyard.empty());
    CHECK(s.search_count == 0);
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 72, PermAbilityMode::SacLandSearch));
    bool held = false;
    for (const Permanent& p : s.battlefield) { held |= p.card.m_number == 72; }
    CHECK(held);
}


TEST_CASE("life lock: real and simulated burn retain damage and suppress actual-loss triggers")
{
    GameState s = LockedBoard(1);
    SUBCASE("unarmed") { s.dmg_events_armed = false; }
    SUBCASE("armed") { s.dmg_events_armed = true; }
    AddPermanent(s, "Exquisite Blood", 75, 0);
    AddPermanent(s, "Mountain", 76, 0);
    s.deck_has_opp_loss_lifegain = true;
    s.deck_tracks_noncombat_damage = true;
    const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
    REQUIRE(bolt != nullptr);
    Card card = bolt->card; card.m_number = 72;
    s.players[0].hand.push_back(card);
    s.players[0].lands_played_this_turn = 1;
    GameState real = s;
    StackEntry entry; entry.source = card; entry.controller_index = 0;
    Target target; target.type = Target::Type::Player; target.player_index = 1;
    entry.targets.push_back(target);
    REQUIRE(EffectHandler::Resolve(real, entry, *bolt));
    Action cast; cast.kind = Action::Kind::CastFromHand; cast.card_name = card.m_name;
    cast.def = bolt; cast.hand_index = -1; cast.cost = card.m_mana_cost; cast.is_noncreature = true;
    TurnSolver::Plan plan; plan.actions.push_back(cast);
    TurnSolver::ApplyPlan(s, plan, true);
    for (const GameState* state : {&s, &real})
    {
        CHECK(state->players[1].life == 20);
        CHECK(state->players[0].life == 20);
        CHECK_FALSE(state->opponent_lost_life_this_turn);
        CHECK((state->player_dealt_damage_this_turn[1] & GameState::kDealtDamage) != 0);
    }
}
