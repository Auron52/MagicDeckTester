#include <type_traits>
#include "mtg_test_seam.h"
#include "core/GameEngine.h"
#include "ai/AIEngine.h"
#include <doctest/doctest.h>
#include "core/LifeChanges.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "core/EffectHandler.h"
#include "runner/GoldFishRunner.h"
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
    s.battlefield[0].pay_sac_eaten = true; // a mana ability already paid its sacrifice cost
    CHECK_FALSE(lifechange::LockedNow(s, 1));
    CHECK_FALSE(lifechange::Snapshot(s).Locked(1));
    CHECK_FALSE(dmgev::ReadGainChain(s, 0).opp_life_locked);
    s.battlefield[0].pay_sac_eaten = false; // a failed payment restores its snapshot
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


TEST_CASE("life lock mana damage: zero life loss still queues nominal Tamanoa after lock removal")
{
    GameState s = LockedBoard();
    s.dmg_events_armed = true;
    s.own_death_live = true;
    AddPermanent(s, "Tamanoa", 72, 0);
    AddPermanent(s, "Vito, Thorn of the Dusk Rose", 73, 0);
    AddPermanent(s, "Ancient Tomb", 74, 0);
    dmgev::ArmedManaTap(s, 0, s.battlefield.back(), 2);
    CHECK(s.players[0].life == 20);
    CHECK((s.battlefield.back().mana_tap_mark >> dmgev::kMarkPainShift) == 2);
    CHECK(s.battlefield.back().mana_tap_life_loss == 0);
    s.battlefield.erase(s.battlefield.begin()); // a later cost removes the lock before triggers resolve
    dmgev::FlushDamageEvents(s);
    CHECK(s.players[0].life == 22);
    CHECK(s.players[1].life == 18);
    for (const Permanent& p : s.battlefield)
    { CHECK(p.mana_tap_mark == 0); CHECK(p.mana_tap_life_loss == 0); }
}

TEST_CASE("life lock mana damage: mixed history adds actual loss and flushes nominal damage")
{
    GameState s = LockedBoard();
    s.dmg_events_armed = true;
    s.own_death_live = true;
    AddPermanent(s, "Tamanoa", 72, 0);
    AddPermanent(s, "Vito, Thorn of the Dusk Rose", 73, 0);
    AddPermanent(s, "Ancient Tomb", 74, 0);
    dmgev::ArmedManaTap(s, 0, s.battlefield.back(), 2);
    s.battlefield.erase(s.battlefield.begin());
    dmgev::ArmedManaTap(s, 0, s.battlefield.back(), 2); // same source, now unlocked
    CHECK(s.players[0].life == 18);
    CHECK(s.battlefield.back().mana_tap_life_loss == 2);
    CHECK((s.battlefield.back().mana_tap_mark >> dmgev::kMarkPainShift) == 4);
    dmgev::FlushDamageEvents(s);
    CHECK(s.players[0].life == 22);
    CHECK(s.players[1].life == 16);
    CHECK(s.battlefield.back().mana_tap_life_loss == 0);
}

TEST_CASE("life lock mana damage: mixed lock history cannot manufacture a floated rescue")
{
    GameState s = LockedBoard();
    s.players[0].life = 3;
    s.dmg_events_armed = true;
    s.own_death_live = true;
    AddPermanent(s, "Tamanoa", 72, 0);
    AddPermanent(s, "Ancient Tomb", 73, 0);
    dmgev::ArmedManaTap(s, 0, s.battlefield.back(), 2);
    s.battlefield.erase(s.battlefield.begin());
    AddPermanent(s, "Tarnished Citadel", 74, 0);
    dmgev::ArmedManaTap(s, 0, s.battlefield.back(), 3);
    REQUIRE(s.players[0].life == 0);
    dmgev::FlushDamageEvents(s);
    CHECK(SelfHasLost(s)); // ordinary post-cost batch loses before its triggers
}

TEST_CASE("life lock projections: damage is nominal but each controller's life result is locked")
{
    GameState s = LockedBoard();
    AddPermanent(s, "Tamanoa", 72, 0);
    AddPermanent(s, "Vito, Thorn of the Dusk Rose", 73, 0);
    auto v = dmgev::DamageEventValue(dmgev::ReadGainChain(s, 0), 3);
    CHECK(v.life == 0); CHECK(v.opp == 0);
    s.battlefield[0].controller_index = 1;
    v = dmgev::DamageEventValue(dmgev::ReadGainChain(s, 0), 3);
    CHECK(v.life == 0); CHECK(v.opp == 0); // damage -3, own Tamanoa +3; locked opponent loses zero
}

TEST_CASE("life lock Browbeat: withdrawing locked response damage cannot create life")
{
    GameState s = LockedBoard(1);
    s.deck_has_tap_ping = true;
    s.phase = Phase::PostCombatMain;
    s.players[1].life = 5;
    AddPermanent(s, "Cinder Pyromancer", 72, 0);
    const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
    REQUIRE(bolt != nullptr);
    TapPingCastUntap(s, 0, *bolt);
    CHECK(s.players[1].life == 5);
    CHECK(s.OptPingsLive() == 0);
    BrowbeatFlipPrePings(s, 0, 5, false);
    CHECK(s.players[1].life == 5);
    s.battlefield.erase(s.battlefield.begin());
    s.players[1].life = 7;
    TapPingCastUntap(s, 0, *bolt);
    CHECK(s.players[1].life == 6);
    CHECK(s.OptPingsLive() == 1);
    BrowbeatFlipPrePings(s, 0, 5, false); // anticipated 5 -> restore the one real earlier loss
    CHECK(s.players[1].life == 7);
    CHECK(s.OptPingsLive() == 0);
}


TEST_CASE("pending mana life loss is future-determining even with identical nominal marks and life")
{
    GameState a = LockedBoard();
    a.dmg_events_armed = true;
    AddPermanent(a, "Ancient Tomb", 72, 0);
    dmgev::ArmedManaTap(a, 0, a.battlefield.back(), 2);
    GameState b = a;
    b.battlefield.back().mana_tap_life_loss = 2; // different historical result, same nominal damage
    CHECK(a.battlefield.back() != b.battlefield.back());
    CHECK(TurnSolver::MidTurnStateKeyOfPayment(a) != TurnSolver::MidTurnStateKeyOfPayment(b));
}


TEST_CASE("mana cache: observed life loss splits live locks and preserves pending history")
{
    (void)LockCard(71); // initialise the ordinary card data first
    static const bool registered = []
    {
        auto& db = CardDatabase::Instance();
        const CardDefinition copy = *db.Lookup("Tamanoa");
        db.Register("Mana cache non-source life lock fixture", [copy]
        {
            CardDefinition d = copy;
            d.card.m_name = "Mana cache non-source life lock fixture";
            d.card.RehashName();
            d.params = CardParams{};
            d.params.controller_life_cant_change = true;
            return d;
        });
        return true;
    }();
    REQUIRE(registered);
    GameState root;
    root.active_player_index = 0;
    root.players[0].life = root.players[1].life = 20;
    AddPermanent(root, "Mana cache non-source life lock fixture", 81, 0);
    AddPermanent(root, "Ancient Tomb", 82, 0);
    ManaCost cost;
    cost.generic = 2;
    auto pay = [&](GameState& s)
    {
        ManaPool pool;
        return TapForCostBacktrack(s, cost, false, ManaPool{}, nullptr, nullptr,
                                   nullptr, 0, -1, 0, &pool);
    };
    SUBCASE("unarmed") { root.dmg_events_armed = false; }
    SUBCASE("armed") { root.dmg_events_armed = true; }
    // The only key difference is a non-source's live lock; cold and warm replay
    // must both reproduce their own board, independently of cache fill order.
    for (int locked : {1, 0, 1, 0})
    {
        GameState s = root;
        s.battlefield[0].def_absent = locked == 0;
        REQUIRE(pay(s));
        CHECK(s.players[0].life == (locked ? 20 : 18));
        if (s.dmg_events_armed)
        { CHECK(s.battlefield.back().mana_tap_life_loss == (locked ? 0 : 2)); }
    }
    if (root.dmg_events_armed)
    {
        GameState pending = root;
        pending.battlefield[0].def_absent = true;
        // A prior tap was untapped while its pending event remains. Cache replay
        // must not OR a fresh event over this history and lose nominal damage.
        dmgev::ArmedManaTap(pending, 0, pending.battlefield.back(), 2);
        REQUIRE(pay(pending));
        CHECK(pending.players[0].life == 16);
        CHECK(pending.battlefield.back().mana_tap_life_loss == 4);
        CHECK((pending.battlefield.back().mana_tap_mark >> dmgev::kMarkPainShift) == 4);
    }
}


TEST_CASE("life lock: deck certification keeps ordinary own-loss checks live")
{
    Decklist deck; deck.mainboard.push_back(LockCard(71));
    GameState s;
    GoldFishRunner::StampDeckTraits(s, deck);
    CHECK(s.own_death_live);
    CHECK_FALSE(s.deck_reads_life_total); // the lock does not inspect the numeric total
}


TEST_CASE("life lock payment identity retains logical sacrifice and nominal damage history")
{
    GameState a = LockedBoard();
    a.dmg_events_armed = true;
    AddPermanent(a, "Ancient Tomb", 72, 0);
    const auto clean = TurnSolver::MidTurnStateKeyOfPayment(a);
    GameState b = a;
    b.battlefield[0].pay_sac_eaten = true;
    CHECK(clean != TurnSolver::MidTurnStateKeyOfPayment(b));
    b = a;
    dmgev::ArmedManaTap(b, 0, b.battlefield.back(), 2);
    REQUIRE(b.players[0].life == a.players[0].life); // actual delta zero, damage still pending
    REQUIRE(b.battlefield.back().mana_tap_life_loss == 0);
    CHECK(clean != TurnSolver::MidTurnStateKeyOfPayment(b));
    // These were the same legacy internal mask/pool. Lookup and a copied memo
    // must preserve the distinguishing state identity as data, not only a hash.
    TapBacktrackMemo memo;
    const TapBacktrackMemoKey ka{7, 9, clean};
    const TapBacktrackMemoKey kb{7, 9, TurnSolver::MidTurnStateKeyOfPayment(b)};
    memo.insert(ka);
    CHECK(memo.count(kb) == 0);
    TapBacktrackMemo copied = memo;
    copied.insert(kb);
    CHECK(copied.size() == 2);
    CHECK(memo.size() == 1);
}

TEST_CASE("life lock: lethal Fiery Gambit damage waits until all spell riders finish")
{
    GameState s = LockedBoard(1);
    s.battlefield.front().owner_index = 1;
    SUBCASE("one lock") {}
    SUBCASE("another lock survives")
    {
        Permanent p = s.battlefield.front();
        p.card.m_number = 79;
        s.battlefield.push_back(p);
    }
    s.turn_number = 4;
    s.players[0].lands_played_this_turn = 1;
    for (int n = 0; n < 3; ++n) { AddPermanent(s, "Mountain", 80 + n, 0); }
    const CardDefinition* gambit = CardDatabase::Instance().Lookup("Fiery Gambit");
    REQUIRE(gambit != nullptr);
    Card card = gambit->card; card.m_number = 72;
    s.players[0].hand.push_back(card);
    // Pick a real two-win tape, rather than mocking either resolver's flips.
    do { ++s.game_seed; }
    while (!CoinFlipResultAt(s, 72, 0, 0, true)
        || !CoinFlipResultAt(s, 72, 1, 0, true));
    GameState real = s;
    StackEntry entry; entry.source = card; entry.controller_index = 0;
    entry.enchant_target = 71; entry.chosen_x = 2;
    Target target; target.type = Target::Type::Permanent; target.permanent_index = 0;
    entry.targets.push_back(target);
    REQUIRE(EffectHandler::Resolve(real, entry, *gambit));
    CHECK(real.players[1].life == 20); // still locked during the six-damage rider
    SbaKillDeadCreatures(real, "test resolution boundary");
    Action cast; cast.kind = Action::Kind::CastFromHand; cast.card_name = card.m_name;
    cast.def = gambit; cast.hand_index = -1; cast.cost = card.m_mana_cost;
    cast.is_noncreature = true; cast.chosen_x = 2;
    TurnSolver::Plan plan; plan.actions.push_back(cast);
    TurnSolver::ApplyPlan(s, plan, true);
    for (const GameState* state : {&s, &real})
    {
        CHECK(state->players[1].life == 20);
        CHECK_FALSE(state->opponent_lost_life_this_turn);
        bool target_live = false;
        for (const Permanent& p : state->battlefield) { target_live |= p.card.m_number == 71; }
        CHECK_FALSE(target_live);
        REQUIRE(state->players[1].graveyard.size() == 1);
        CHECK(state->players[1].graveyard.front().m_number == 71);
        CHECK(CoinFlipEventIndex(*state, 72) == 2);
    }
}


namespace
{
constexpr const char* kDeathLock = "Searing Emperion death fixture";
Card DeathLockCard(int number)
{
    static const bool loaded = []
    {
        auto& db = CardDatabase::Instance();
        db.LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        const CardDefinition* elf = db.Lookup("Arbor Elf");
        REQUIRE(elf != nullptr);
        const CardDefinition copy = *elf;
        db.Register(kDeathLock, [copy]
        {
            CardDefinition d = copy;
            d.card.m_name = kDeathLock; d.card.RehashName();
            d.card.m_power = d.card.m_toughness = 8;
            d.params.controller_life_cant_change = true;
            return d;
        });
        return true;
    }();
    REQUIRE(loaded);
    Card c = CardDatabase::Instance().Lookup(kDeathLock)->card;
    c.m_number = number;
    return c;
}
GameState DeathBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.players[0].life = s.players[1].life = 20;
    Permanent p;
    p.card = DeathLockCard(71);
    p.controller_index = 1; p.owner_index = 0; // stolen: damage follows controller; graveyard follows owner
    p.damage = 6;
    s.battlefield.push_back(p);
    return s;
}
void RegisterBlood(GameState& s, int damage = 2)
{
    REQUIRE(!s.battlefield.empty());
    Permanent& p = s.battlefield.front();
    const int before = p.damage;
    p.damage += damage;
    const Card* source = &CardDatabase::Instance().Lookup("Searing Blood")->card;
    ApplyBurnToCreature(s, p, before, 3, 0, source);
}
void CheckPendingOnly(const GameState& s)
{
    REQUIRE(!s.battlefield.empty());
    CHECK(delayeddeath::Amount(s, s.battlefield.front().delayed_death_head) == 3);
    CHECK(s.players[0].life == 20);
    CHECK(s.players[1].life == 20);
    CHECK_FALSE(s.opponent_lost_life_this_turn);
    CHECK(s.player_dealt_damage_this_turn[1] == 0);
}
}

static_assert(std::is_trivially_copyable_v<Permanent>);

TEST_CASE("Searing death: last Emperion-like lock dies before delayed damage is delivered")
{
    GameState s = DeathBoard();
    RegisterBlood(s);
    CheckPendingOnly(s); // lethal marking is still inside the resolving burn
    SUBCASE("shared rollout death boundary")
    { CHECK(SbaKillDeadCreatures(s, "Searing Blood damage") == 1); }
    SUBCASE("real executor SBA boundary")
    {
        AIEngine e(MulliganProfile::DefaultProfile(), 3, 20);
        GameEngine ge(e);
        MtgTestSeam::GeCheckSba(ge, s);
    }
    CHECK(s.battlefield.empty());
    CHECK(s.players[1].life == 17);
    CHECK(s.players[0].life == 20);
    CHECK(s.opponent_lost_life_this_turn);
    CHECK((s.player_dealt_damage_this_turn[1] & GameState::kDealtDamage) != 0);
    REQUIRE(s.players[0].graveyard.size() == 1);
    CHECK(s.players[0].graveyard.front().m_number == 71);
    CHECK(s.players[1].graveyard.empty());
    CHECK(SbaKillDeadCreatures(s, "repeat check") == 0);
    CHECK(s.players[1].life == 17); // no duplicate delivery
}

TEST_CASE("Searing death: a second surviving lock blocks loss but delayed damage remains dealt")
{
    GameState s = DeathBoard();
    Permanent second = s.battlefield.front();
    second.card.m_number = 72; second.damage = 0;
    s.battlefield.push_back(second);
    RegisterBlood(s);
    CHECK(SbaKillDeadCreatures(s, "Searing Blood damage") == 1);
    REQUIRE(s.battlefield.size() == 1);
    CHECK(s.battlefield.front().card.m_number == 72);
    CHECK(s.players[1].life == 20);
    CHECK_FALSE(s.opponent_lost_life_this_turn);
    CHECK((s.player_dealt_damage_this_turn[1] & GameState::kDealtDamage) != 0);
}

TEST_CASE("Searing death: indestructible marking and Unearth replacement are not deaths")
{
    GameState s = DeathBoard();
    SUBCASE("indestructible survives; pending later fires on sacrifice")
    {
        s.battlefield.front().temp_indestructible = true;
        RegisterBlood(s);
        CheckPendingOnly(s);
        CHECK(SbaKillDeadCreatures(s, "lethal marking") == 0);
        CheckPendingOnly(s);
        SacrificePermanentAt(s, 1, 0); // sacrifice bypasses indestructible, and now it really dies
        CHECK(s.battlefield.empty());
        CHECK(s.players[1].life == 17);
    }
    SUBCASE("Unearth exiles instead; no delayed death damage")
    {
        s.battlefield.front().unearthed = true;
        RegisterBlood(s);
        CheckPendingOnly(s);
        CHECK(SbaKillDeadCreatures(s, "lethal marking") == 1);
        CHECK(s.battlefield.empty());
        CHECK(s.players[0].graveyard.empty());
        CHECK(s.players[1].graveyard.empty());
        REQUIRE(s.exile.size() == 1);
        CHECK(s.exile.front().m_number == 71);
        CHECK(s.players[1].life == 20);
        CHECK(s.player_dealt_damage_this_turn[1] == 0);
    }
}

TEST_CASE("Searing death: later death damages last controller and uses owner's graveyard")
{
    GameState s = DeathBoard();
    s.battlefield.front().damage = 0;
    s.battlefield.front().owner_index = 1;
    RegisterBlood(s); // two damage does not kill the 8/8
    CheckPendingOnly(s);
    s.battlefield.front().controller_index = 0;
    SacrificePermanentAt(s, 0, 0);
    CHECK(s.battlefield.empty());
    CHECK(s.players[0].life == 17);
    CHECK(s.players[1].life == 20);
    CHECK_FALSE(s.opponent_lost_life_this_turn);
    REQUIRE(s.players[1].graveyard.size() == 1);
    CHECK(s.players[1].graveyard.front().m_number == 71);
}

TEST_CASE("Searing death: Crackle legacy erase delivers only real pending death damage")
{
    GameState s = DeathBoard();
    s.battlefield.front().damage = 0;
    RegisterBlood(s);
    CHECK_FALSE(CrackleApplyTargets(s, 0, 6, {0})); // no face targeted: only the marked 8/8
    CHECK(s.battlefield.empty());
    CHECK(s.players[1].life == 17);
}


namespace
{
// Only thrown by the test callbacks below while applying to an owned trial copy.
// Its payload models an owned first offer; there is no live-choice fallback.
struct ExitTrialSuspension { std::vector<int> offered; };
struct ExitTrialContext
{
    TargetChooser* target = g_play_target_chooser;
    DredgeChooser* dredge = g_dredge_chooser;
    TriggeredDrawDeferral* draws = g_triggered_draw_deferral;
    IncineratorTargetProbe* probe = g_incinerator_target_probe;
    const std::vector<int>* probe_owner = g_incinerator_probe_owner;
    int probe_depth = g_incinerator_probe_fan_depth;
    const std::vector<int>* pins = g_incinerator_pins;
    std::size_t cursor = g_incinerator_pin_cursor;
    ~ExitTrialContext()
    {
        g_play_target_chooser = target; g_dredge_chooser = dredge;
        g_triggered_draw_deferral = draws; g_incinerator_target_probe = probe;
        g_incinerator_probe_owner = probe_owner; g_incinerator_probe_fan_depth = probe_depth;
        g_incinerator_pins = pins; g_incinerator_pin_cursor = cursor;
    }
};
GameState ExitTrialBoard()
{
    (void)LockCard(710); // loads the real card database through the existing fixture
    GameState s;
    s.active_player_index = 0;
    s.players[0].life = s.players[1].life = 20;
    AddPermanent(s, "Arbor Elf", 711, 1);
    s.deck_tracks_noncombat_damage = true;
    const auto* source = CardDatabase::Instance().Lookup("Chandra's Incinerator");
    REQUIRE(source != nullptr);
    s.pending_incinerator_damage.push_back({source->card, 0, 1, 1});
    s.deck_has_turn_gods = true;
    s.dmg_events_armed = true; // Keranos' real player-damage sink requires the deck stamp.
    s.keranos_pending_nonland_hits = 2;
    const auto* land = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(land != nullptr);
    for (int i = 0; i < 6; ++i) { Card c = land->card; c.m_number = 720+i; s.players[0].library.push_back(c); }
    return s;
}
}

TEST_CASE("Resolution exit: first ordinary Incinerator drain can suspend without later drains")
{
    ExitTrialContext restore;
    const GameState root = ExitTrialBoard();
    GameState trial = root;
    const auto* old_draws = g_triggered_draw_deferral;
    const auto* old_pins = g_incinerator_pins;
    const auto old_cursor = g_incinerator_pin_cursor;
    int offers = 0;
    IncineratorTargetProbe probe = [&](const std::vector<int>& legal)
    { ++offers; throw ExitTrialSuspension{legal}; };
    const std::vector<int> pins;
    g_play_target_chooser = nullptr;
    bool suspended = false;
    try
    {
        // The normal exit of the INNER Noncombat scope makes the first request.
        // Both outer drains must restore context and skip effects during unwind.
        SearchPutTriggerScope put(trial);
        TriggeredDraw(trial, 0, 1, false);
        DrawTriggerFlushScope draw(trial);
        IncineratorPinScope script(pins);
        IncineratorTargetProbeScope observe(probe, pins, 0);
        NoncombatTriggerScope damage(trial);
    }
    catch (const ExitTrialSuspension& e)
    { suspended = true; CHECK_FALSE(e.offered.empty()); }
    CHECK(suspended);
    CHECK(offers == 1);
    CHECK(trial.noncombat_trigger_depth == 0);
    CHECK(trial.keranos_pending_nonland_hits == 2);
    CHECK(trial.players[0].hand.empty());
    CHECK(trial.players[0].library.size() == root.players[0].library.size());
    CHECK(trial.battlefield.front().damage == 0);
    CHECK(g_triggered_draw_deferral == old_draws);
    CHECK(g_incinerator_pins == old_pins);
    CHECK(g_incinerator_pin_cursor == old_cursor);
    CHECK(root.pending_incinerator_damage.size() == 1);
    CHECK(root.battlefield.front().damage == 0);
}

TEST_CASE("Resolution exit: first ordinary draw scope drain propagates its owned request")
{
    ExitTrialContext restore;
    const GameState root = ExitTrialBoard();
    GameState trial = root;
    int offers = 0;
    TargetChooser choose = [&](const GameState&, const CardDefinition&, int, int, int,
                               const std::vector<ChosenTarget>&) -> std::vector<ChosenTarget>
    { ++offers; throw ExitTrialSuspension{{0, 1}}; };
    g_play_target_chooser = &choose;
    bool suspended = false;
    try
    {
        NoncombatTriggerScope outer(trial);
        DrawTriggerFlushScope draw(trial);
    }
    catch (const ExitTrialSuspension& e)
    { suspended = true; CHECK(e.offered.size() == 2); }
    CHECK(suspended);
    CHECK(offers == 1);
    CHECK(trial.noncombat_trigger_depth == 0);
    CHECK(trial.pending_incinerator_damage.size() == 1);
    CHECK(trial.battlefield.front().damage == 0);
    CHECK(trial.players[1].life == root.players[1].life);
    CHECK(root.keranos_pending_nonland_hits == 2);
}

TEST_CASE("Resolution exit: SearchPut draw drains propagate and restore the outer deferral")
{
    ExitTrialContext restore;
    const GameState root = ExitTrialBoard();
    GameState trial = root;
    trial.deck_has_dredge = true;
    const auto* imp = CardDatabase::Instance().Lookup("Stinkweed Imp");
    REQUIRE(imp != nullptr);
    Card card = imp->card; card.m_number = 740;
    trial.players[0].graveyard.push_back(card);
    struct Chooser final : DredgeChooser
    {
        int calls = 0;
        int Choose(const GameState&, int, const std::vector<int>& numbers) override
        { ++calls; throw ExitTrialSuspension{numbers}; }
    } chooser;
    g_dredge_chooser = &chooser;
    TriggeredDrawDeferral outer;
    outer.state = &root;
    outer.pending.push_back({1, 2, false});
    g_triggered_draw_deferral = &outer;
    bool suspended = false;
    try
    {
        SearchPutTriggerScope put(trial);
        TriggeredDraw(trial, 0, 1, false);
    }
    catch (const ExitTrialSuspension& e)
    { suspended = true; REQUIRE(e.offered.size() == 1); CHECK(e.offered.front() == 740); }
    CHECK(suspended);
    CHECK(chooser.calls == 1);
    CHECK(g_triggered_draw_deferral == &outer);
    CHECK(outer.pending.size() == 1);
    CHECK(trial.players[0].hand.empty());
    CHECK(trial.players[0].library.size() == root.players[0].library.size());
}

TEST_CASE("Resolution exit: normal completed scope exits retain all existing drains")
{
    ExitTrialContext restore;
    GameState s = ExitTrialBoard();
    g_play_target_chooser = nullptr;
    g_incinerator_target_probe = nullptr;
    g_incinerator_pins = nullptr;
    g_dredge_chooser = nullptr;
    { NoncombatTriggerScope damage(s); }
    CHECK(s.pending_incinerator_damage.empty());
    CHECK(s.noncombat_trigger_depth == 0);
    CHECK(s.battlefield.empty()); // the real trigger killed the 1/1
    s.deck_has_draw_ping = false;
    { DrawTriggerFlushScope draw(s); }
    CHECK(s.keranos_pending_nonland_hits == 0);
    CHECK(s.players[1].life == 14);
    { SearchPutTriggerScope put(s); TriggeredDraw(s, 0, 1, false); }
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.players[0].library.size() == 5);
}

TEST_CASE("Resolution exit: unwind restores batch counters without shuffling")
{
    ExitTrialContext restore;
    GameState s = ExitTrialBoard();
    s.deck_has_gy_shuffle = true;
    s.players[0].graveyard.push_back(s.players[0].library[s.players[0].library.size() - 1]);
    const auto n = s.players[0].library.size();
    const int concrete = g_concrete_defer;
    bool suspended = false;
    try
    {
        GyShuffleBatch batch(s);
        s.pending_gy_shuffles[0] = 1;
        ConcreteDeferScope float_scope(s, 0);
        throw ExitTrialSuspension{{1, 2}};
    }
    catch (const ExitTrialSuspension&) { suspended = true; }
    CHECK(suspended);
    CHECK(s.gy_shuffle_batch == 0);
    CHECK(s.pending_gy_shuffles[0] == 1);
    CHECK(s.players[0].library.size() == n);
    CHECK(s.players[0].graveyard.size() == 1);
    CHECK(g_concrete_defer == concrete);
}


TEST_CASE("life lock: Athreos payment respects the paying controller after an actual sacrifice")
{
    auto& db = CardDatabase::Instance();
    if (db.Lookup("Platinum Emperion") == nullptr)
    { db.LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json")); }
    for (int owner : {0, 1})
    {
        for (int locked : {-1, owner, 1 - owner})
        {
            CAPTURE(owner);
            CAPTURE(locked);
            GameState s;
            s.active_player_index = 0;
            s.players[0].life = 20;
            s.players[1].life = 20;
            s.deck_has_opp_loss_lifegain = true;
            AddPermanent(s, "Athreos, God of Passage", 19101, owner);
            AddPermanent(s, "Exquisite Blood", 19102, owner);
            if (locked >= 0) { AddPermanent(s, "Platinum Emperion", 19103, locked); }
            AddPermanent(s, "Ornithopter of Paradise", 19104, owner);
            SacrificePermanentAt(s, owner, static_cast<int>(s.battlefield.size()) - 1);
            const bool can_pay = locked != 1 - owner;
            CHECK(s.players[1 - owner].life == (can_pay ? 17 : 20));
            CHECK(s.players[owner].life == (can_pay && locked != owner ? 23 : 20));
            const auto count_copy = [](const std::vector<Card>& cards)
            { return std::count_if(cards.begin(), cards.end(), [](const Card& c) { return c.m_number == 19104; }); };
            CHECK(count_copy(s.players[owner].hand) == (can_pay ? 0 : 1));
            CHECK(count_copy(s.players[owner].graveyard) == (can_pay ? 1 : 0));
            CHECK(std::none_of(s.battlefield.begin(), s.battlefield.end(),
                [](const Permanent& p) { return p.card.m_number == 19104; }));
        }
    }
}
