// Unit tests for the WILD PAIR onboarding, integrator batch B5 (2026-12-25): the mana payer prices a damaging tap by
// its EFFECTIVE damage to us and never pays with a tap that kills us on an own-death deck.
//
//  1. THE ESTIMATE (dmgev::TapSelfDamageNow, core/DamageEvents.h) is the funnel the real tap uses: Ancient Tomb 2;
//     under Gisela 1 (half prevented, rounded up); under Serra's Emissary on Land 0; under Elderscale Wurm at 8 life 1
//     (8 -> 7), at 7 life 0, at 20 life 2. Identity (EffectiveTapSelfDamage) with the replacement stamp clear.
//  2. THE LETHAL TAP (dmgev::ManaTapKillsUs): own death live, unarmed, every mode of the tap takes us to <= 0. Gisela /
//     the Emissary / Elderscale lift it; own death not live, or the armed policy, never refuses.
//  3. THE PAYER (greedy and backtracker): at 2 life with Tomb + two Forests a {2} is paid by the Forests; with only the
//     Tomb it is NOT payable (nothing tapped, life unchanged); two Tombs at 3 life pay {2} but not {4}; under Gisela or
//     an Emissary on Land the lone Tomb pays at 2 life.
//  4. THE CACHE / MEMO CONTEXT (PaymentSelfDamageContext, PaymentLethalTapPossible): 0 where nothing applies; at
//     ordinary life two totals share a context, inside the lethal zone they split.
//
// Written under the CPU-free phase rule (no build, no run): syntax-checked only.
#include <doctest/doctest.h>

#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>

namespace
{

const char* const kB5Tomb       = "Ancient Tomb";
const char* const kB5Forest     = "Forest";
const char* const kB5Gisela     = "Gisela, Blade of Goldnight";
const char* const kB5Elderscale = "Elderscale Wurm";
const char* const kB5Emissary   = "Serra's Emissary";

constexpr int kB5Land     = static_cast<int>(CardType::Land);
constexpr int kB5Creature = static_cast<int>(CardType::Creature);

void LoadWp5()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw5(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

// The Wild Pair deck's stamps: own death armed by Griselbrand (unarmed board), both replacement / protection bits.
GameState FreshWp5(int life)
{
    GameState s;
    s.active_player_index         = 0;
    s.turn_number                 = 5;
    s.game_seed                   = 1225;
    s.players[0].life             = life;
    s.players[1].life             = 20;
    s.own_death_live              = true;
    s.dmg_events_armed            = false;
    s.deck_has_damage_replacement = true;
    s.deck_has_type_protection    = true;
    return s;
}

int PutW5(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card              = Dw5(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int PutEmissary5(GameState& s, int number, int type)
{
    const int i = PutW5(s, kB5Emissary, number);
    s.battlefield[static_cast<std::size_t>(i)].SetChosenCardType(type);
    return i;
}

ManaCost Generic5(int n) { ManaCost c; c.generic = n; return c; }

}   // namespace

// ---- 1. THE ESTIMATE ------------------------------------------------------------------------------------------------

TEST_CASE("B5 estimate: Ancient Tomb's tap is priced by the damage it really deals")
{
    LoadWp5();
    const CardDefinition& tomb = Dw5(kB5Tomb);
    REQUIRE(tomb.params.tap_self_damage == 2);
    REQUIRE(tomb.params.tap_self_damage_any_mode);

    SUBCASE("no replacement: the printed 2")
    {
        GameState s = FreshWp5(20);
        PutW5(s, kB5Tomb, 1);
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == 2);
        CHECK(dmgev::TapHurtsForPricing(s, 0, tomb));
    }
    SUBCASE("Gisela: 1 (prevent half, rounded up)")
    {
        GameState s = FreshWp5(20);
        PutW5(s, kB5Gisela, 1);
        PutW5(s, kB5Tomb, 2);
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == 1);
        CHECK(dmgev::TapHurtsForPricing(s, 0, tomb));
    }
    SUBCASE("Serra's Emissary on Land: 0, and the pricing band no longer sees pain")
    {
        GameState s = FreshWp5(20);
        PutEmissary5(s, 1, kB5Land);
        PutW5(s, kB5Tomb, 2);
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == 0);
        CHECK_FALSE(dmgev::TapHurtsForPricing(s, 0, tomb));
    }
    SUBCASE("Serra's Emissary on Creature: still 2")
    {
        GameState s = FreshWp5(20);
        PutEmissary5(s, 1, kB5Creature);
        PutW5(s, kB5Tomb, 2);
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == 2);
    }
    SUBCASE("Elderscale Wurm: 8 life -> 1 (8 -> 7); 7 life -> 0; 20 life -> 2")
    {
        GameState s = FreshWp5(8);
        PutW5(s, kB5Elderscale, 1);
        PutW5(s, kB5Tomb, 2);
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == 1);
        s.players[0].life = 7;
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == 0);
        s.players[0].life = 20;
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == 2);
    }
    SUBCASE("Gisela + Elderscale at 8: prevention first (1), then the floor (8 -> 7 is above it): 1")
    {
        GameState s = FreshWp5(8);
        PutW5(s, kB5Gisela, 1);
        PutW5(s, kB5Elderscale, 2);
        PutW5(s, kB5Tomb, 3);
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == 1);
    }
    SUBCASE("stamps clear: the historical printed reads (byte-identical pricing for every other deck)")
    {
        GameState s = FreshWp5(20);
        s.deck_has_damage_replacement = false;
        s.deck_has_type_protection    = false;
        PutW5(s, kB5Gisela, 1);   // on the board, but the stamp says the deck cannot hold one: the funnel is the identity
        PutW5(s, kB5Tomb, 2);
        CHECK(dmgev::TapSelfDamageNow(s, 0, tomb) == EffectiveTapSelfDamage(s, tomb));
        CHECK(dmgev::TapHurtsForPricing(s, 0, tomb));
    }
}

TEST_CASE("B5 funnel refactor: ReplacePlayerDamage is ReplacePlayerDamageAtLife at the current life")
{
    LoadWp5();
    GameState s = FreshWp5(9);
    PutW5(s, kB5Elderscale, 1);
    for (int amt = 0; amt <= 4; ++amt)
    {
        const dmgev::PlayerDamage a = dmgev::ReplacePlayerDamage(s, 0, amt);
        const dmgev::PlayerDamage b = dmgev::ReplacePlayerDamageAtLife(s, 0, amt, 9);
        CHECK(a.dealt == b.dealt);
        CHECK(a.life_delta == b.life_delta);
    }
    // The running total is what the floor reads: at 7 the same 2 damage changes nothing.
    CHECK(dmgev::ReplacePlayerDamageAtLife(s, 0, 2, 7).life_delta == 0);
    CHECK(dmgev::ReplacePlayerDamageAtLife(s, 0, 2, 7).dealt == 2);
}

// ---- 2. THE LETHAL TAP ----------------------------------------------------------------------------------------------

TEST_CASE("B5 lethal tap: Ancient Tomb kills us at <= 2 life only where our own death is live and nothing lifts it")
{
    LoadWp5();
    const CardDefinition& tomb = Dw5(kB5Tomb);

    GameState s = FreshWp5(2);
    PutW5(s, kB5Tomb, 1);
    CHECK(dmgev::ManaTapKillsUs(s, 0, tomb));
    s.players[0].life = 3;
    CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, tomb));
    s.players[0].life = 1;
    CHECK(dmgev::ManaTapKillsUs(s, 0, tomb));

    SUBCASE("own death not live: life is bookkeeping, never refused")
    {
        s.own_death_live = false;
        CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, tomb));
    }
    SUBCASE("armed board: the Prevent Damage policy owns it, never refused here")
    {
        s.dmg_events_armed = true;
        CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, tomb));
    }
    SUBCASE("Gisela: 1 damage -- lethal at 1 life, survivable at 2")
    {
        PutW5(s, kB5Gisela, 2);
        s.players[0].life = 2;
        CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, tomb));
        s.players[0].life = 1;
        CHECK(dmgev::ManaTapKillsUs(s, 0, tomb));
    }
    SUBCASE("Serra's Emissary on Land: no damage, never lethal")
    {
        PutEmissary5(s, 2, kB5Land);
        s.players[0].life = 1;
        CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, tomb));
    }
    SUBCASE("Elderscale Wurm: at 7+ the floor holds; below 7 it does not")
    {
        PutW5(s, kB5Elderscale, 2);
        s.players[0].life = 7;
        CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, tomb));
        s.players[0].life = 2;
        CHECK(dmgev::ManaTapKillsUs(s, 0, tomb));
    }
    SUBCASE("a source with a painless {C} mode is never refused (its free mode stays usable)")
    {
        CardDefinition painland = tomb;
        painland.params.tap_self_damage_any_mode = false;
        painland.params.produces = { Color::White, Color::Colorless };
        painland.params.tap_self_damage = 1;
        s.players[0].life = 1;
        CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, painland));
    }
    SUBCASE("a life PAYMENT is a cost (CanPayManaTapLife's), not refused here")
    {
        CardDefinition pay = tomb;
        pay.params.tap_is_life_payment = true;
        CHECK_FALSE(dmgev::ManaTapKillsUs(s, 0, pay));
    }
}

// ---- 3. THE PAYER ---------------------------------------------------------------------------------------------------

TEST_CASE("B5 payer: at 2 life with Ancient Tomb and two Forests, {2} is paid by the Forests")
{
    LoadWp5();
    GameState s = FreshWp5(2);
    const int tomb = PutW5(s, kB5Tomb, 1);
    const int f1   = PutW5(s, kB5Forest, 2);
    const int f2   = PutW5(s, kB5Forest, 3);
    REQUIRE(TapForCostDirect(s, Generic5(2), false));
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(tomb)].tapped);
    CHECK(s.battlefield[static_cast<std::size_t>(f1)].tapped);
    CHECK(s.battlefield[static_cast<std::size_t>(f2)].tapped);
    CHECK(s.players[0].life == 2);
}

TEST_CASE("B5 payer: at 2 life with Ancient Tomb and one Forest, {3} is not payable (the only payment kills us)")
{
    LoadWp5();
    GameState s = FreshWp5(2);
    const int tomb = PutW5(s, kB5Tomb, 1);
    PutW5(s, kB5Forest, 2);
    CHECK_FALSE(TapForCostDirect(s, Generic5(3), false));
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(tomb)].tapped);
    CHECK(s.players[0].life == 2);
}

TEST_CASE("B5 payer: at 2 life with only Ancient Tomb, {2} is not payable -- greedy and backtracker agree")
{
    LoadWp5();
    {
        GameState s = FreshWp5(2);
        const int tomb = PutW5(s, kB5Tomb, 1);
        CHECK_FALSE(TapForCostDirect(s, Generic5(2), false));
        CHECK_FALSE(s.battlefield[static_cast<std::size_t>(tomb)].tapped);
        CHECK(s.players[0].life == 2);
    }
    {
        GameState s = FreshWp5(2);
        const int tomb = PutW5(s, kB5Tomb, 1);
        CHECK_FALSE(TapForCostBacktrack(s, Generic5(2), false, ManaPool{}));
        CHECK_FALSE(s.battlefield[static_cast<std::size_t>(tomb)].tapped);
        CHECK(s.players[0].life == 2);
    }
    SUBCASE("own death not live: the Tomb pays and life goes to 0 (bookkeeping, unchanged behaviour)")
    {
        GameState s = FreshWp5(2);
        s.own_death_live = false;
        PutW5(s, kB5Tomb, 1);
        CHECK(TapForCostDirect(s, Generic5(2), false));
        CHECK(s.players[0].life == 0);
    }
}

TEST_CASE("B5 payer: two Ancient Tombs at 3 life pay {2} (3 -> 1) but not {4} (the second tap would kill)")
{
    LoadWp5();
    {
        GameState s = FreshWp5(3);
        PutW5(s, kB5Tomb, 1);
        PutW5(s, kB5Tomb, 2);
        REQUIRE(TapForCostDirect(s, Generic5(2), false));
        CHECK(s.players[0].life == 1);
    }
    {
        GameState s = FreshWp5(3);
        PutW5(s, kB5Tomb, 1);
        PutW5(s, kB5Tomb, 2);
        CHECK_FALSE(TapForCostBacktrack(s, Generic5(4), false, ManaPool{}));
        CHECK(s.players[0].life == 3);
    }
}

TEST_CASE("B5 payer: under Gisela or an Emissary on Land the lone Tomb pays at 2 life")
{
    LoadWp5();
    SUBCASE("Gisela: 1 damage, 2 -> 1")
    {
        GameState s = FreshWp5(2);
        PutW5(s, kB5Gisela, 1);
        PutW5(s, kB5Tomb, 2);
        REQUIRE(TapForCostDirect(s, Generic5(2), false));
        CHECK(s.players[0].life == 1);
    }
    SUBCASE("Serra's Emissary on Land: prevented, 2 stays 2")
    {
        GameState s = FreshWp5(2);
        PutEmissary5(s, 1, kB5Land);
        PutW5(s, kB5Tomb, 2);
        REQUIRE(TapForCostDirect(s, Generic5(2), false));
        CHECK(s.players[0].life == 2);
    }
    SUBCASE("Elderscale at 8: the floor, 8 -> 7")
    {
        GameState s = FreshWp5(8);
        PutW5(s, kB5Elderscale, 1);
        PutW5(s, kB5Tomb, 2);
        REQUIRE(TapForCostDirect(s, Generic5(2), false));
        CHECK(s.players[0].life == 7);
    }
}

// ---- 4. THE CACHE / MEMO CONTEXT ------------------------------------------------------------------------------------

TEST_CASE("B5 context: the lethal zone and the mana cache's self-damage context")
{
    LoadWp5();
    GameState s = FreshWp5(20);
    PutW5(s, kB5Tomb, 1);
    CHECK(dmgev::UntappedTapDamagePotential(s, 0) == 2);
    CHECK_FALSE(dmgev::PaymentLethalTapPossible(s, 0));
    s.players[0].life = 2;
    CHECK(dmgev::PaymentLethalTapPossible(s, 0));

    // Ordinary life totals share a context (the key partition is the historical one); the lethal zone splits it.
    s.players[0].life = 20;
    const std::uint64_t at20 = dmgev::PaymentSelfDamageContext(s, 0);
    s.players[0].life = 30;
    CHECK(dmgev::PaymentSelfDamageContext(s, 0) == at20);
    CHECK(at20 != 0);
    s.players[0].life = 2;
    const std::uint64_t at2 = dmgev::PaymentSelfDamageContext(s, 0);
    s.players[0].life = 3;
    CHECK(dmgev::PaymentSelfDamageContext(s, 0) != at2);
    CHECK(at2 != at20);

    SUBCASE("nothing applies: 0 (keys unchanged)")
    {
        s.own_death_live = false;
        s.deck_has_damage_replacement = false;
        CHECK(dmgev::PaymentSelfDamageContext(s, 0) == 0);
    }
    SUBCASE("armed: 0")
    {
        s.dmg_events_armed = true;
        CHECK(dmgev::PaymentSelfDamageContext(s, 0) == 0);
        CHECK_FALSE(dmgev::PaymentLethalTapPossible(s, 0));
    }
    SUBCASE("no untapped damaging source: 0")
    {
        s.battlefield[0].tapped = true;
        CHECK(dmgev::PaymentSelfDamageContext(s, 0) == 0);
        CHECK_FALSE(dmgev::PaymentLethalTapPossible(s, 0));
    }
    SUBCASE("Gisela on the board changes the context (a cached self_life of 2 must not replay as 1)")
    {
        s.players[0].life = 20;
        PutW5(s, kB5Gisela, 2);
        CHECK(dmgev::PaymentSelfDamageContext(s, 0) != at20);
    }
}
