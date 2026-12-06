// WP20: Creature Giving's gifts in the duel (USER 2026-12-06 Q4). Forbidden Orchard gifts when it is TAPPED (a mana
// payment, or a gift-only tap at the end of the opponent's turn) on a duel side under the tap model
// (duelhook::t_orchard_tap); the end-of-turn gift and Varchild's War-Riders' upkeep take the driver's pin
// (duelhook::t_gift_pin); CreatureGivingDuel prunes the decision to "gift" while a gift-paying enter watcher is out.
// Every helper is checked inert with the tap model off (the goldfish's every-turn model is untouched).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/duel/CreatureGivingDuel.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>

namespace
{
void EnsureCardsLoadedW20()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

int PutW20(GameState& s, const std::string& name, int controller, int number, bool tapped = false)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Permanent p;
    p.card             = d->card;
    p.card.m_number    = number;
    p.controller_index = controller;
    p.owner_index      = controller;
    p.tapped           = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState BaseW20()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}

int OppCreatures(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 1 && p.card.IsCreature()) { ++n; } }
    return n;
}

// The duel side's switch, scoped (thread-locals: restore so no other test sees it).
struct TapModelScope
{
    explicit TapModelScope(bool on) { duelhook::t_orchard_tap = on; duelhook::t_gift_pin = duelhook::GiftPin{}; }
    ~TapModelScope() { duelhook::t_orchard_tap = false; duelhook::t_gift_pin = duelhook::GiftPin{}; }
};
}   // namespace

TEST_CASE("WP20 CG duel: the gift decision is pruned to 'gift' only while a gift-paying enter watcher is out")
{
    EnsureCardsLoadedW20();
    const duelprov::OpponentProfile prof;
    const CreatureGivingDuel duel(prof);
    const CreatureGivingProvider gold;
    GameState s = BaseW20();
    PutW20(s, "Forbidden Orchard", 0, 1);
    PutW20(s, "Birds of Paradise", 0, 2);
    CHECK_FALSE(duel.DuelGiftAlwaysTaken(s, 0));   // no watcher: the decision is searched
    PutW20(s, "Soul Warden", 1, 3);                 // the OPPONENT's watcher pays the opponent, not us
    CHECK_FALSE(duel.DuelGiftAlwaysTaken(s, 0));
    for (const char* w : { "Soul Warden", "Essence Warden", "Suture Priest" })
    {
        GameState t = s;
        PutW20(t, w, 0, 4);
        CHECK_MESSAGE(duel.DuelGiftAlwaysTaken(t, 0), w);
        CHECK_FALSE(gold.DuelGiftAlwaysTaken(t, 0));   // the goldfish provider never prunes (no decision there)
    }
}

TEST_CASE("WP20 Orchard tap model: inert off a duel side (the goldfish's every-turn model is untouched)")
{
    EnsureCardsLoadedW20();
    TapModelScope scope(false);
    GameState s = BaseW20();
    PutW20(s, "Forbidden Orchard", 0, 1);
    CHECK(OrchardOnPlaySpawnLive());
    CHECK(DuelOrchardsUntapped(s, 0) == 0);
    CHECK(OrchardsUntappedBeforePayment(s, 0).empty());
    ManaCost g; g.green = 1;
    REQUIRE(TapForCostShared(s, g, /*for_creature=*/true, nullptr, true));
    CHECK(OppCreatures(s) == 0);   // a payment gifts nothing in the goldfish (its Spirit comes at turn start)
    SpawnForbiddenOrchardTokensTurnStart(s);
    CHECK(OppCreatures(s) == 1);   // the goldfish turn-start model, unchanged
}

TEST_CASE("WP20 Orchard tap model: a tap for MANA gifts one Spirit after the committed payment")
{
    EnsureCardsLoadedW20();
    TapModelScope scope(true);
    GameState s = BaseW20();
    PutW20(s, "Forbidden Orchard", 0, 1);
    PutW20(s, "Forest", 0, 2);
    CHECK_FALSE(OrchardOnPlaySpawnLive());
    ManaCost g; g.green = 1;
    REQUIRE(TapForCostShared(s, g, /*for_creature=*/true, nullptr, true));
    // The Forest (mono) pays before the rainbow Orchard: nothing gifted.
    CHECK(OppCreatures(s) == 0);
    ManaCost u; u.blue = 1;
    REQUIRE(TapForCostShared(s, u, /*for_creature=*/true, nullptr, true));   // only the Orchard makes {U}
    CHECK(OppCreatures(s) == 1);
    // A failed payment gifts nothing (nothing untapped is left).
    CHECK_FALSE(TapForCostShared(s, u, /*for_creature=*/true, nullptr, true));
    CHECK(OppCreatures(s) == 1);
}

TEST_CASE("WP20 Orchard tap model: the end-of-opponent's-turn gift counts Orchards untapped BEFORE our untap")
{
    EnsureCardsLoadedW20();
    TapModelScope scope(true);
    GameState s = BaseW20();
    PutW20(s, "Forbidden Orchard", 0, 1);                  // untapped through their turn: may gift
    PutW20(s, "Forbidden Orchard", 0, 2, /*tapped=*/true); // tapped for mana in our last turn: cannot
    CHECK(DuelOrchardsUntapped(s, 0) == 1);
    {
        GameState t = s;   // no pin for this state: the model (every eligible Orchard gifts)
        SpawnDuelOrchardEndStepGifts(t, DuelOrchardsUntapped(s, 0));
        CHECK(OppCreatures(t) == 1);
    }
    {
        GameState t = s;   // the driver held the gift for THIS state: nothing, and the Orchard half is consumed
        duelhook::t_gift_pin = duelhook::GiftPin{ &t, 0, -1 };
        SpawnDuelOrchardEndStepGifts(t, DuelOrchardsUntapped(s, 0));
        CHECK(OppCreatures(t) == 0);
        CHECK(duelhook::t_gift_pin.orchard == -1);
    }
    {
        GameState t = s;   // a pin for ANOTHER state (the real one) does not reach a copy
        GameState other = s;
        duelhook::t_gift_pin = duelhook::GiftPin{ &other, 0, -1 };
        SpawnDuelOrchardEndStepGifts(t, DuelOrchardsUntapped(s, 0));
        CHECK(OppCreatures(t) == 1);
        duelhook::t_gift_pin = duelhook::GiftPin{};
    }
}

TEST_CASE("WP20 War-Riders: the real state's upkeep takes the driver's pay / sacrifice pin; copies ask the provider")
{
    EnsureCardsLoadedW20();
    TapModelScope scope(true);
    GameState s = BaseW20();
    PutW20(s, "Varchild's War-Riders", 0, 1);
    auto riders = [](const GameState& g)
    {
        for (const Permanent& p : g.battlefield) { if (p.controller_index == 0 && p.card.m_number == 1) { return true; } }
        return false;
    };
    {
        GameState t = s;
        duelhook::t_gift_pin = duelhook::GiftPin{ &t, -1, 0 };   // sacrifice
        PerformUpkeepCumulativeGifts(t);
        CHECK_FALSE(riders(t));
        CHECK(OppCreatures(t) == 0);
        CHECK(duelhook::t_gift_pin.real == nullptr);   // consumed by the upkeep
    }
    {
        GameState t = s;
        duelhook::t_gift_pin = duelhook::GiftPin{ &t, -1, 1 };   // pay: one age counter, one Survivor
        PerformUpkeepCumulativeGifts(t);
        CHECK(riders(t));
        CHECK(OppCreatures(t) == 1);
    }
    {
        GameState t = s;
        GameState other = s;
        duelhook::t_gift_pin = duelhook::GiftPin{ &other, -1, 0 };   // not this state's pin: the provider pays
        PerformUpkeepCumulativeGifts(t);
        CHECK(riders(t));
        CHECK(OppCreatures(t) == 1);
        CHECK(duelhook::t_gift_pin.real == &other);   // another state's pin is left standing
    }
}
